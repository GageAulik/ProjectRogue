#include "RogueLightingSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CoreDelegates.h"

static TAutoConsoleVariable<int32> CVarRogueLighting(TEXT("rogue.Lighting.Enabled"),1,
    TEXT("Stylized ground/sprite lighting and perceived shadows. 0 restores the previous presentation."));

bool URogueLightingSubsystem::IsEnabled() { return CVarRogueLighting.GetValueOnGameThread()!=0; }
bool URogueLightingSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{ return Type==EWorldType::Game||Type==EWorldType::PIE||Type==EWorldType::GamePreview; }
void URogueLightingSubsystem::Initialize(FSubsystemCollectionBase& Dependencies)
{
    Super::Initialize(Dependencies);
    Collection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/Art/Lighting/MPC_RogueLighting.MPC_RogueLighting"));
    if(Collection)Parameters=GetWorld()->GetParameterCollectionInstance(Collection);
    RebaseHandle=FCoreDelegates::PostWorldOriginOffset.AddUObject(this,&URogueLightingSubsystem::OnRebase);
}
void URogueLightingSubsystem::Deinitialize()
{
    FCoreDelegates::PostWorldOriginOffset.Remove(RebaseHandle);
    Sources.Reset();Pulses.Reset();Parameters=nullptr;Collection=nullptr;
    Super::Deinitialize();
}
TStatId URogueLightingSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(URogueLightingSubsystem,STATGROUP_Tickables); }
float URogueLightingSubsystem::Falloff(float Distance,float Radius)
{
    const float T=FMath::Clamp(1.f-Distance/FMath::Max(1.f,Radius),0.f,1.f);
    return T*T*(3.f-2.f*T);
}
float URogueLightingSubsystem::PulseEnvelope(float Age,float Duration)
{
    if(Age<0.f||Age>=Duration||Duration<=0.f)return 0.f;
    const float In=FMath::Clamp(Age/.04f,0.f,1.f);
    const float Out=FMath::Clamp((Duration-Age)/FMath::Max(.01f,Duration-.04f),0.f,1.f);
    return In*Out*Out;
}
void URogueLightingSubsystem::AddLight(USceneComponent* Source,const FVector& Offset,FLinearColor Color,float Radius,float Intensity,float Flicker)
{
    if(!IsValid(Source)||!Source->GetWorld())return;
    auto* L=Source->GetWorld()->GetSubsystem<URogueLightingSubsystem>();if(!L)return;
    FSource* S=L->Sources.FindByPredicate([Source](const FSource& Item){return Item.Component==Source;});
    if(!S)S=&L->Sources.AddDefaulted_GetRef();
    S->Component=Source;S->Offset=Offset;S->Color=Color.GetClamped(0.f,1.f);
    S->Radius=FMath::Clamp(Radius,40.f,700.f);S->Intensity=FMath::Clamp(Intensity,0.f,1.2f);
    S->Flicker=FMath::Clamp(Flicker,0.f,.16f);S->Phase=float(Source->GetUniqueID()%997)*.17f;
}
void URogueLightingSubsystem::Pulse(const UObject* Context,FVector Position,FLinearColor Color,float Radius,float Intensity,float Duration,float Delay)
{
    if(!Context||!Context->GetWorld()||!IsEnabled())return;
    auto* L=Context->GetWorld()->GetSubsystem<URogueLightingSubsystem>();if(!L)return;
    const float Strength=ARogueHero::EffectsStrength(Context);if(Strength<=0.f)return;
    const auto* Mode=Context->GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(Mode&&Mode->Hero&&!Mode->Hero->IsPointInCombatView(Position,-Radius))return;
    // Multiple victims of one nova must not multiply light or restart its flash.
    for(const FPulse& P:L->Pulses)if(P.Age<.10f&&FVector::DistSquared2D(P.Position,Position)<FMath::Square(100.f))return;
    if(L->Pulses.Num()>=MaximumPulses)return;
    FPulse& P=L->Pulses.AddDefaulted_GetRef();P.Position=Position;P.Color=Color.GetClamped(0.f,1.f);
    P.Radius=FMath::Clamp(Radius,50.f,420.f);P.Intensity=FMath::Clamp(Intensity*Strength,0.f,.7f);
    P.Duration=FMath::Clamp(Duration,.10f,.6f);P.Age=-FMath::Clamp(Delay,0.f,3.f);
}
void URogueLightingSubsystem::OnRebase(UWorld* World,FIntVector Previous,FIntVector Current)
{
    if(World!=GetWorld())return;
    ShiftTransientLights(FVector(Previous-Current));
}
void URogueLightingSubsystem::ShiftTransientLights(const FVector& Offset)
{
    for(FPulse& P:Pulses)P.Position+=Offset;
}
void URogueLightingSubsystem::Tick(float DeltaTime)
{
    Clock+=DeltaTime;
    Sources.RemoveAllSwap([](const FSource& S){return !S.Component.IsValid();},EAllowShrinking::No);
    for(FPulse& P:Pulses)P.Age+=DeltaTime;
    Pulses.RemoveAllSwap([](const FPulse& P){return P.Age>=P.Duration;},EAllowShrinking::No);
    // Level setup can replace collection instances after subsystem initialization.
    // Always write the instance currently bound to this world's materials.
    Parameters=Collection?GetWorld()->GetParameterCollectionInstance(Collection):nullptr;
    ActiveLightCount=0;if(!Parameters)return;
    Parameters->SetScalarParameterValue(TEXT("LightingEnabled"),IsEnabled()?1.f:0.f);
    if(!IsEnabled())return;
    const auto* Mode=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    const FVector Focus=Mode&&Mode->Hero?Mode->Hero->GetActorLocation():FVector::ZeroVector;
    struct FCandidate { int32 Index;float Score;FVector Position; };
    TArray<FCandidate,TInlineAllocator<64>> Candidates;
    for(int32 I=0;I<Sources.Num();++I)
    {
        const FSource& S=Sources[I];auto* C=S.Component.Get();
        if(!C||S.Intensity<=0.f||!C->IsVisible()||(C->GetOwner()&&C->GetOwner()->IsHidden()))continue;
        const FVector P=C->GetComponentTransform().TransformPosition(S.Offset);
        const float D=FVector::DistSquared2D(P,Focus);
        if(D>FMath::Square(2400.f+S.Radius))continue;
        // Keep the bounded pool focused on lights with visible influence. A
        // few weak decorative candles must not displace a substantial torch
        // that is only slightly farther from the player.
        Candidates.Add({I,D/(FMath::Square(S.Radius)*FMath::Max(.1f,S.Intensity)),P});
    }
    Candidates.Sort([](const FCandidate& A,const FCandidate& B){return A.Score==B.Score?A.Index<B.Index:A.Score<B.Score;});
    static const FName PositionNames[]={TEXT("LightPosition0"),TEXT("LightPosition1"),TEXT("LightPosition2"),TEXT("LightPosition3"),TEXT("LightPosition4"),TEXT("LightPosition5"),TEXT("LightPosition6"),TEXT("LightPosition7"),TEXT("LightPosition8"),TEXT("LightPosition9"),TEXT("LightPosition10"),TEXT("LightPosition11")};
    static const FName ColorNames[]={TEXT("LightColor0"),TEXT("LightColor1"),TEXT("LightColor2"),TEXT("LightColor3"),TEXT("LightColor4"),TEXT("LightColor5"),TEXT("LightColor6"),TEXT("LightColor7"),TEXT("LightColor8"),TEXT("LightColor9"),TEXT("LightColor10"),TEXT("LightColor11")};
    for(int32 Slot=0;Slot<MaximumLights;++Slot)
    {
        FVector P=FVector::ZeroVector;FLinearColor Color=FLinearColor::Black;float Radius=1,Intensity=0;
        if(Slot<MaximumPersistentLights&&Candidates.IsValidIndex(Slot))
        {
            const auto& C=Candidates[Slot];const FSource& S=Sources[C.Index];P=C.Position;Color=S.Color;Radius=S.Radius;
            Intensity=S.Intensity*(1.f+S.Flicker*(.65f*FMath::Sin(Clock*4.1f+S.Phase)+.35f*FMath::Sin(Clock*7.3f+S.Phase*2.f)));
        }
        else if(Slot>=MaximumPersistentLights&&Pulses.IsValidIndex(Slot-MaximumPersistentLights))
        {
            const FPulse& Flash=Pulses[Slot-MaximumPersistentLights];P=Flash.Position;Color=Flash.Color;Radius=Flash.Radius;
            Intensity=Flash.Intensity*PulseEnvelope(Flash.Age,Flash.Duration);
        }
        if(Intensity>0.f&&IsEnabled())++ActiveLightCount;
        Parameters->SetVectorParameterValue(PositionNames[Slot],FLinearColor(P.X,P.Y,P.Z,Radius));
        Parameters->SetVectorParameterValue(ColorNames[Slot],FLinearColor(Color.R,Color.G,Color.B,Intensity));
    }
}
