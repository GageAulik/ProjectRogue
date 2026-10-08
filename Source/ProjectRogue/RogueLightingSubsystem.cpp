#include "RogueLightingSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueWorldProjection.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SceneView.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CoreDelegates.h"

static TAutoConsoleVariable<int32> CVarRogueLighting(TEXT("rogue.Lighting.Enabled"),1,
    TEXT("Stylized ground/sprite lighting and perceived shadows. 0 restores the previous presentation."));

bool FRogueLightingView::Intersects(const FVector& Position,float Radius,float Margin) const
{
    // Receiver lighting uses world XY. Project its ground footprint, not a
    // player-distance circle or the elevated flame's sprite center.
    const FVector Delta=FVector(Position.X,Position.Y,0)-Center;
    return FMath::Abs(FVector::DotProduct(Delta,Right))<=HalfSize.X+Radius*Right.Size2D()+Margin&&
        FMath::Abs(FVector::DotProduct(Delta,Up))<=HalfSize.Y+Radius*Up.Size2D()+Margin;
}
float FRogueLightingView::Coverage(const FVector& Position,float Radius) const
{
    const FVector Delta=FVector(Position.X,Position.Y,0)-Center;
    const FVector2D P(FVector::DotProduct(Delta,Right),FVector::DotProduct(Delta,Up));
    const FVector2D Extent(FMath::Max(1.f,Radius*float(Right.Size2D())),FMath::Max(1.f,Radius*float(Up.Size2D())));
    const double Width=FMath::Max(0.,FMath::Min(HalfSize.X,P.X+Extent.X)-FMath::Max(-HalfSize.X,P.X-Extent.X));
    const double Height=FMath::Max(0.,FMath::Min(HalfSize.Y,P.Y+Extent.Y)-FMath::Max(-HalfSize.Y,P.Y-Extent.Y));
    return Width*Height/(4.*Extent.X*Extent.Y);
}

FRogueLightingView URogueLightingSubsystem::CurrentView() const
{
    FRogueLightingView View;View.Right=RogueWorldProjection::Right();View.Up=RogueWorldProjection::Up();
    const auto* Mode=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    const auto* Hero=Mode?Mode->Hero.Get():nullptr;
    const auto* Camera=Hero?Hero->Camera.Get():nullptr;
    if(Camera)
    {
        View.Center=Camera->GetComponentLocation();View.Right=Camera->GetRightVector();View.Up=Camera->GetUpVector();
        View.HalfSize.X=Camera->OrthoWidth*.5;
    }
    if(const auto* PC=GetWorld()->GetFirstPlayerController())
    {
        // Use the actual constrained player viewport. This includes letterbox,
        // zoom and camera shake without changing the camera or combat targeting.
        const ULocalPlayer* Player=PC->GetLocalPlayer();FSceneViewProjectionData Projection;
        if(Player&&Player->ViewportClient&&Player->GetProjectionData(Player->ViewportClient->Viewport,Projection))
        {
            const FIntRect Rect=Projection.GetConstrainedViewRect();
            View.Center=Projection.ViewOrigin;
            if(PC->PlayerCameraManager)
            {
                const FRotationMatrix Rotation(PC->PlayerCameraManager->GetCameraRotation());
                View.Right=Rotation.GetUnitAxis(EAxis::Y);View.Up=Rotation.GetUnitAxis(EAxis::Z);
            }
            if(FMath::Abs(Projection.ProjectionMatrix.M[0][0])>SMALL_NUMBER)
                View.HalfSize.X=1./FMath::Abs(Projection.ProjectionMatrix.M[0][0]);
            if(Rect.Width()>0&&Rect.Height()>0)View.HalfSize.Y=View.HalfSize.X*Rect.Height()/Rect.Width();
            return View;
        }
        int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
        if(Width>0&&Height>0){View.HalfSize.Y=View.HalfSize.X*Height/Width;return View;}
    }
    View.HalfSize.Y=View.HalfSize.X*9./16.;return View;
}

bool URogueLightingSubsystem::HasPersistentLight(const USceneComponent* Source) const
{
    for(const auto& Slot:PersistentSlots)if(Slot.Component.Get()==Source&&Slot.Blend>0.f)return true;
    return false;
}

void URogueLightingSubsystem::SelectPersistentLights(const FRogueLightingView& View,float DeltaTime)
{
    struct FCandidate { int32 Index;float Score;uint32 StableId; };
    TArray<FCandidate,TInlineAllocator<64>> Candidates;
    VisibleCandidateCount=0;
    TSet<const USceneComponent*> Eligible;
    for(int32 I=0;I<Sources.Num();++I)
    {
        const FSource& S=Sources[I];const auto* C=S.Component.Get();
        if(!C||S.Intensity<=0.f||!C->IsVisible()||C->bHiddenInGame||
            (C->GetOwner()&&(C->GetOwner()->IsHidden()||C->GetOwner()->IsActorBeingDestroyed())))continue;
        const FVector P=C->GetComponentTransform().TransformPosition(S.Offset);
        if(!View.Intersects(P,S.Radius,FRogueLightingView::PreloadMargin))continue;
        Eligible.Add(C);
        const float Coverage=View.Coverage(P,S.Radius);
        if(Coverage>0.f)++VisibleCandidateCount;
        // Visible influence wins before preload-only sources; brightness and
        // area settle overload, never closeness to the player. Retained slots
        // have hysteresis to avoid flickering at an equal-importance boundary.
        const float Importance=S.Intensity*FMath::Square(S.Radius)*FMath::Max(.01f,Coverage);
        Candidates.Add({I,(Coverage>0.f?1000000.f:0.f)+Importance*(HasPersistentLight(C)?1.2f:1.f),C->GetUniqueID()});
    }
    Candidates.Sort([](const FCandidate& A,const FCandidate& B){return A.Score==B.Score?A.StableId<B.StableId:A.Score>B.Score;});
    TSet<const USceneComponent*> Wanted;
    for(int32 I=0;I<FMath::Min(MaximumPersistentLights,Candidates.Num());++I)Wanted.Add(Sources[Candidates[I].Index].Component.Get());
    const float Step=FMath::Clamp(DeltaTime,0.f,.1f)/.18f;
    for(auto& Slot:PersistentSlots)
    {
        const auto* C=Slot.Component.Get();
        if(!C||!Eligible.Contains(C)){Slot=FPersistentSlot();continue;}
        Slot.Blend=FMath::Clamp(Slot.Blend+(Wanted.Contains(C)?Step:-Step),0.f,1.f);
        if(Slot.Blend<=0.f)Slot=FPersistentSlot();
    }
    for(int32 I=0;I<FMath::Min(MaximumPersistentLights,Candidates.Num());++I)
    {
        auto* C=Sources[Candidates[I].Index].Component.Get();if(HasPersistentLight(C))continue;
        for(auto& Slot:PersistentSlots)if(!Slot.Component.IsValid())
        {Slot.Component=C;Slot.Blend=FMath::Max(.001f,Step);break;}
    }
}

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
    for(auto& Slot:PersistentSlots)Slot=FPersistentSlot();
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
    if(!IsEnabled()){VisibleCandidateCount=0;return;}
    SelectPersistentLights(CurrentView(),DeltaTime);
    static const TArray<FName> PositionNames=[](){TArray<FName> Names;for(int32 I=0;I<MaximumLights;++I)Names.Add(FName(*FString::Printf(TEXT("LightPosition%d"),I)));return Names;}();
    static const TArray<FName> ColorNames=[](){TArray<FName> Names;for(int32 I=0;I<MaximumLights;++I)Names.Add(FName(*FString::Printf(TEXT("LightColor%d"),I)));return Names;}();
    for(int32 Slot=0;Slot<MaximumLights;++Slot)
    {
        FVector P=FVector::ZeroVector;FLinearColor Color=FLinearColor::Black;float Radius=1,Intensity=0;
        if(Slot<MaximumPersistentLights)
        {
            const auto& Selected=PersistentSlots[Slot];const auto* Component=Selected.Component.Get();
            const FSource* Source=Component?Sources.FindByPredicate([Component](const FSource& S){return S.Component.Get()==Component;}):nullptr;
            if(Source)
            {
                const FSource& S=*Source;P=Component->GetComponentTransform().TransformPosition(S.Offset);Color=S.Color;Radius=S.Radius;
                Intensity=S.Intensity*Selected.Blend*(1.f+S.Flicker*(.65f*FMath::Sin(Clock*4.1f+S.Phase)+.35f*FMath::Sin(Clock*7.3f+S.Phase*2.f)));
            }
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
