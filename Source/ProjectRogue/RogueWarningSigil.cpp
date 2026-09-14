#include "RogueWarningSigil.h"
#include "RogueArtSpriteComponent.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

ARogueWarningSigil::ARogueWarningSigil()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("WarningRoot"));
    Art=CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("WarningArt"));
    Art->SetupAttachment(RootComponent);
    Art->SetRelativeRotation(FRotator::ZeroRotator);
    Art->SetRelativeLocation(FVector(0,0,12));
    Art->TranslucencySortPriority=90;
    SetCanBeDamaged(false);
}
ARogueWarningSigil* ARogueWarningSigil::Spawn(UWorld* World,FVector Position,float Radius,float Duration,FLinearColor Color)
{return SpawnShape(World,Position,FVector::ForwardVector,ERogueWarningShape::Circle,Radius,0,0,0,0,Duration,Color);}
ARogueWarningSigil* ARogueWarningSigil::SpawnCone(UWorld* World,FVector Origin,FVector Facing,float Radius,float HalfAngle,float Duration,FLinearColor Color)
{return SpawnShape(World,Origin,Facing,ERogueWarningShape::Cone,Radius,0,0,0,HalfAngle,Duration,Color);}
ARogueWarningSigil* ARogueWarningSigil::SpawnLane(UWorld* World,FVector Start,FVector End,float HalfWidth,float Duration,FLinearColor Color,bool bRoundedEnds)
{return SpawnShape(World,(Start+End)*.5f,End-Start,bRoundedEnds?ERogueWarningShape::Capsule:ERogueWarningShape::Lane,HalfWidth,0,FVector::Dist2D(Start,End)*.5f,HalfWidth,0,Duration,Color);}
ARogueWarningSigil* ARogueWarningSigil::SpawnRing(UWorld* World,FVector Center,float InnerRadius,float OuterRadius,float Duration,FLinearColor Color)
{return SpawnShape(World,Center,FVector::ForwardVector,ERogueWarningShape::Ring,OuterRadius,InnerRadius,0,0,0,Duration,Color);}
ARogueWarningSigil* ARogueWarningSigil::SpawnShape(UWorld* World,FVector Position,FVector Facing,ERogueWarningShape Kind,float Radius,float Inner,float Length,float Width,float Angle,float Duration,FLinearColor Color)
{
    if(!World||Radius<=0.f||Duration<=0.f)return nullptr;
    int32 Count=0;for(TActorIterator<ARogueWarningSigil> It(World);It;++It)if(!It->IsActorBeingDestroyed()&&++Count>=128)return nullptr;
    Facing=Facing.GetSafeNormal2D();if(Facing.IsNearlyZero())Facing=FVector::ForwardVector;
    auto* Result=World->SpawnActor<ARogueWarningSigil>(Position,FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Facing.Y,Facing.X)),0));
    if(!Result)return nullptr;
    Result->Shape=Kind;Result->WarningRadius=Radius;Result->InnerRadius=FMath::Clamp(Inner,0.f,Radius);
    Result->HalfLength=Length;Result->HalfWidth=Width;Result->HalfAngle=Angle;
    Result->Remaining=Result->InitialDuration=Duration;
    const float Brightest=FMath::Max3(Color.R,Color.G,Color.B);
    Result->WarningColor=Brightest>1.f?Color/Brightest:Color;
    Result->WarningColor.A=1.f;
    const bool Lane=Kind==ERogueWarningShape::Lane||Kind==ERogueWarningShape::Capsule;
    const float ExtentX=Lane?Length+(Kind==ERogueWarningShape::Capsule?Width:0):Radius;
    const float ExtentY=Lane?Width:Radius;
    const float W=(ExtentX+3.f)*2.f,H=(ExtentY+3.f)*2.f;
    UMaterialInterface* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_HostileWarning.M_HostileWarning"));
    Result->bAnalytic=Parent!=nullptr;
    if(Parent)Result->Art->SetMaterialParent(Parent);
    // Geometry is the asset: never display the old rune when the required material is absent.
    Result->Art->SetRelativeScale3D(FVector(W/100.f,H/100.f,1.f));
    Result->Art->SetTint(Result->WarningColor);
    if(!Parent)UE_LOG(LogTemp,Error,TEXT("Required hostile warning material M_HostileWarning is missing"));
    Result->Art->SetRelativeRotation(FRotator::ZeroRotator);
    if(auto* Material=Cast<UMaterialInstanceDynamic>(Result->Art->GetMaterial(0)))
    {
        Material->SetScalarParameterValue(TEXT("ShapeKind"),int32(Kind));
        Material->SetVectorParameterValue(TEXT("ShapeFacing"),FLinearColor(Facing.X,Facing.Y,0,0));
        Material->SetScalarParameterValue(TEXT("Width"),W);Material->SetScalarParameterValue(TEXT("Height"),H);
        Material->SetScalarParameterValue(TEXT("Radius"),Radius);Material->SetScalarParameterValue(TEXT("InnerRadius"),Inner);
        Material->SetScalarParameterValue(TEXT("HalfLength"),Length);Material->SetScalarParameterValue(TEXT("HalfWidth"),Width);
        Material->SetScalarParameterValue(TEXT("HalfAngle"),FMath::DegreesToRadians(Angle));
        Material->SetScalarParameterValue(TEXT("Progress"),0.f);
    }
    Result->Art->SetVisibility(Result->HasImportedArt());
    return Result;
}
bool ARogueWarningSigil::HasImportedArt() const
{return Art&&Art->GetStaticMesh()&&Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0))&&bAnalytic;}
ARogueEnemy* ARogueWarningSigil::GetCaster() const {return Caster.Get();}
bool ARogueWarningSigil::ContainsPoint(const FVector& WorldPoint) const
{
    const FVector P=GetActorTransform().InverseTransformPosition(WorldPoint);const float R=P.Size2D();
    if(Shape==ERogueWarningShape::Lane)return FMath::Abs(P.X)<=HalfLength&&FMath::Abs(P.Y)<=HalfWidth;
    if(Shape==ERogueWarningShape::Capsule)return FMath::Square(FMath::Max(0.,FMath::Abs(P.X)-HalfLength))+FMath::Square(P.Y)<=FMath::Square(HalfWidth);
    if(Shape==ERogueWarningShape::Ring)return R>=InnerRadius&&R<=WarningRadius;
    if(Shape==ERogueWarningShape::Cone)return R<=WarningRadius&&(R<=.001f||P.X/R>=FMath::Cos(FMath::DegreesToRadians(HalfAngle)));
    return R<=WarningRadius;
}
void ARogueWarningSigil::BindCast(ARogueEnemy* Source,uint32 Serial,float Duration)
{
    Caster=Source;CastSerial=Serial;bBound=true;InitialDuration=FMath::Max(.001f,Duration);
    if(Source)AddTickPrerequisiteActor(Source);
    RefreshMaterial();
}
float ARogueWarningSigil::GetRemainingTime() const
{
    if(bBound&&Caster.IsValid())
    {
        if(Presentation==ERogueWarningPresentation::Cast)return FMath::Max(0.f,Caster->TelegraphRemaining);
        if(Presentation==ERogueWarningPresentation::Active)return Caster->GetWarningActiveRemaining();
    }
    return Remaining;
}
float ARogueWarningSigil::GetCastProgress() const
{
    if(Presentation!=ERogueWarningPresentation::Cast)return 1.f;
    return FMath::Clamp(1.f-GetRemainingTime()/InitialDuration,0.f,1.f);
}
void ARogueWarningSigil::CompleteCast(bool bPersistent,ERogueWarningActiveStyle Style)
{
    if(Presentation!=ERogueWarningPresentation::Cast)return;
    Presentation=bPersistent?ERogueWarningPresentation::Active:ERogueWarningPresentation::Released;
    ActiveStyle=Style;
    // A short cosmetic completion frame makes the full footprint visible at the
    // real release; no attack, damage, or recovery clock waits for this frame.
    Remaining=ReleaseHold=.08f;bJustCompleted=true;
    RefreshMaterial();
}
FVector2D ARogueWarningSigil::GetActiveRadialBand() const
{
    if(Caster.IsValid()&&ActiveStyle==ERogueWarningActiveStyle::StompWave)
        return FVector2D(FMath::Max(InnerRadius,Caster->GetMinibossPreviousWaveRadius()-23.f),
            FMath::Min(WarningRadius,Caster->GetMinibossWaveRadius()+23.f));
    return FVector2D(InnerRadius,WarningRadius);
}
bool ARogueWarningSigil::IsPointFilled(const FVector& WorldPoint) const
{
    if(!ContainsPoint(WorldPoint))return false;
    const FVector P=GetActorTransform().InverseTransformPosition(WorldPoint);
    if(Presentation==ERogueWarningPresentation::Active&&ReleaseHold<=0.f)
    {
        if(ActiveStyle==ERogueWarningActiveStyle::StompWave)
        {const auto Band=GetActiveRadialBand();return P.Size2D()>=Band.X&&P.Size2D()<=Band.Y;}
        if(ActiveStyle==ERogueWarningActiveStyle::ChargeHead&&Caster.IsValid())
            return FVector::DistSquared2D(WorldPoint,Caster->GetActorLocation())<=FMath::Square(HalfWidth);
        return true;
    }
    const float Progress=GetCastProgress();
    if(Progress<=0.f)return false;
    if(Shape==ERogueWarningShape::Lane||Shape==ERogueWarningShape::Capsule)
    {const float Extent=HalfLength+(Shape==ERogueWarningShape::Capsule?HalfWidth:0.f);return P.X<=FMath::Lerp(-Extent,Extent,Progress);}
    return P.Size2D()<=FMath::Lerp(Shape==ERogueWarningShape::Ring?InnerRadius:0.f,WarningRadius,Progress);
}
void ARogueWarningSigil::RefreshMaterial()
{
    if(auto* Material=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        Material->SetScalarParameterValue(TEXT("Progress"),GetCastProgress());
        const bool bMoving=Presentation==ERogueWarningPresentation::Active&&ReleaseHold<=0.f;
        Material->SetScalarParameterValue(TEXT("ActiveStyle"),bMoving?int32(ActiveStyle):0.f);
        const auto Band=GetActiveRadialBand();
        Material->SetScalarParameterValue(TEXT("WaveInner"),Band.X);
        Material->SetScalarParameterValue(TEXT("WaveOuter"),Band.Y);
        const FVector Head=Caster.IsValid()?Caster->GetActorLocation():GetActorLocation();
        Material->SetVectorParameterValue(TEXT("HeadPosition"),FLinearColor(Head.X,Head.Y,Head.Z,0));
    }
}
void ARogueWarningSigil::Tick(float Dt)
{
    Super::Tick(Dt);
    const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(bBound&&(!Caster.IsValid()||Caster->bDead||Caster->IsActorBeingDestroyed()||Caster->GetWarningCastSerial()!=CastSerial))
    {Destroy();return;}
    if(Mode&&Mode->Phase!=ERoguePhase::Playing)
    {
        if(Mode->Phase==ERoguePhase::Preparation||Mode->Phase==ERoguePhase::Victory||Mode->Phase==ERoguePhase::Defeat)Destroy();
        return;
    }
    Dt=FMath::Max(0.f,Dt);
    // Do not consume the completion frame with the same large/stuttering tick
    // that released the ability before the renderer has seen its full fill.
    if(bJustCompleted){bJustCompleted=false;RefreshMaterial();return;}
    if(Presentation==ERogueWarningPresentation::Released)
    {Remaining-=Dt;if(Remaining<=0.f){Destroy();return;}}
    else if(Presentation==ERogueWarningPresentation::Active)
    {if(GetRemainingTime()<=0.f){Destroy();return;}ReleaseHold=FMath::Max(0.f,ReleaseHold-Dt);}
    else if(!bBound)
    {Remaining-=Dt;if(Remaining<=0.f){Destroy();return;}}
    RefreshMaterial();
}
