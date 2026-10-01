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
    Art->TranslucencySortPriority=-10; // Ground warnings stay below bodies on both maps.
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
void ARogueWarningSigil::StyleDunesCast(const TArray<TWeakObjectPtr<AActor>>& Warnings,ERogueDunesWarningStyle Style,int32 SegmentsPerRibbon)
{
    if(Style==ERogueDunesWarningStyle::None)return;
    const int32 GroupSize=Style==ERogueDunesWarningStyle::Rings?Warnings.Num():
        Style==ERogueDunesWarningStyle::Volley?FMath::Max(1,SegmentsPerRibbon):1;
    for(int32 Start=0;Start<Warnings.Num();Start+=FMath::Max(1,GroupSize))
    {
        TArray<ARogueWarningSigil*> Group;
        for(int32 Index=Start;Index<FMath::Min(Start+GroupSize,Warnings.Num());++Index)
            if(auto* Warning=Cast<ARogueWarningSigil>(Warnings[Index].Get()))Group.Add(Warning);
        if(Group.IsEmpty())continue;
        bool bCompatible=true;
        for(auto* Warning:Group)bCompatible&=(Warning->Shape==Group[0]->Shape&&FMath::IsNearlyEqual(Warning->HalfWidth,Group[0]->HalfWidth));
        // Shader has a bounded sixteen-segment union. Single-footprint fallback
        // remains fully warned if a future attack exceeds that authored budget.
        if(Group.Num()>16||!bCompatible)
        {for(auto* Warning:Group)Warning->SetDunesVisual(Style,{Warning});}
        else Group[0]->SetDunesVisual(Style,Group);
    }
}
void ARogueWarningSigil::SetDunesVisual(ERogueDunesWarningStyle Style,const TArray<ARogueWarningSigil*>& Group)
{
    const TCHAR* ParentPath=bCustomActivePresentation?
        TEXT("/Game/Art/MourningCauseway/Warnings/M_CausewayRibbonWarning.M_CausewayRibbonWarning"):
        TEXT("/Game/Art/AshenDunes/M_DunesWarning.M_DunesWarning");
    auto* Parent=LoadObject<UMaterialInterface>(nullptr,ParentPath);
    if(!Parent){UE_LOG(LogTemp,Error,TEXT("Required ribbon warning material %s is missing"),ParentPath);return;}
    DunesStyle=Style;bDunesVisualFollower=false;bAnalytic=true;Art->SetMaterialParent(Parent);
    Art->SetTranslucentSortPriority(-10); // Above terrain, below actors and scenery.
    const bool bLane=Shape==ERogueWarningShape::Lane||Shape==ERogueWarningShape::Capsule;
    const bool bUnion=bLane;
    TArray<FVector4> Segments;
    FVector2D Minimum(TNumericLimits<double>::Max(),TNumericLimits<double>::Max()),Maximum(-TNumericLimits<double>::Max(),-TNumericLimits<double>::Max());
    FVector2D Center=FVector2D::ZeroVector;
    if(bUnion)
    {
        for(auto* Warning:Group)
        {
            const FVector A=GetActorTransform().InverseTransformPosition(Warning->GetActorTransform().TransformPosition(FVector(-Warning->HalfLength,0,0)));
            const FVector B=GetActorTransform().InverseTransformPosition(Warning->GetActorTransform().TransformPosition(FVector(Warning->HalfLength,0,0)));
            Segments.Add(FVector4(A.X,A.Y,B.X,B.Y));
            const FVector Across=FVector(-(B-A).Y,(B-A).X,0).GetSafeNormal2D()*HalfWidth;
            if(Shape==ERogueWarningShape::Capsule)
            {
                Minimum.X=FMath::Min3(Minimum.X,A.X-HalfWidth,B.X-HalfWidth);Minimum.Y=FMath::Min3(Minimum.Y,A.Y-HalfWidth,B.Y-HalfWidth);
                Maximum.X=FMath::Max3(Maximum.X,A.X+HalfWidth,B.X+HalfWidth);Maximum.Y=FMath::Max3(Maximum.Y,A.Y+HalfWidth,B.Y+HalfWidth);
            }
            else for(const FVector& Point:{A+Across,A-Across,B+Across,B-Across})
            {Minimum.X=FMath::Min(Minimum.X,Point.X);Minimum.Y=FMath::Min(Minimum.Y,Point.Y);Maximum.X=FMath::Max(Maximum.X,Point.X);Maximum.Y=FMath::Max(Maximum.Y,Point.Y);}
        }
        Center=(Minimum+Maximum)*.5;
    }
    const float ExtentX=bUnion?(Maximum.X-Minimum.X)*.5f:bLane?HalfLength+(Shape==ERogueWarningShape::Capsule?HalfWidth:0):WarningRadius;
    const float ExtentY=bUnion?(Maximum.Y-Minimum.Y)*.5f:bLane?HalfWidth:WarningRadius;
    const float Width=(ExtentX+3.f)*2.f,Height=(ExtentY+3.f)*2.f;
    Art->SetRelativeLocation(FVector(Center.X,Center.Y,12));Art->SetRelativeScale3D(FVector(Width/100.f,Height/100.f,1.f));
    const FVector Facing=GetActorForwardVector();
    if(auto* Material=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        Material->SetScalarParameterValue(TEXT("ShapeKind"),int32(Shape));
        Material->SetVectorParameterValue(TEXT("ShapeFacing"),FLinearColor(Facing.X,Facing.Y,0,0));
        Material->SetScalarParameterValue(TEXT("Width"),Width);Material->SetScalarParameterValue(TEXT("Height"),Height);
        Material->SetScalarParameterValue(TEXT("Radius"),WarningRadius);Material->SetScalarParameterValue(TEXT("InnerRadius"),InnerRadius);
        Material->SetScalarParameterValue(TEXT("HalfLength"),HalfLength);Material->SetScalarParameterValue(TEXT("HalfWidth"),HalfWidth);
        Material->SetScalarParameterValue(TEXT("HalfAngle"),FMath::DegreesToRadians(HalfAngle));
        Material->SetScalarParameterValue(TEXT("DunesStyle"),int32(Style));
        Material->SetScalarParameterValue(TEXT("SegmentCount"),Segments.Num());
        Material->SetScalarParameterValue(TEXT("RoundedEnds"),Shape==ERogueWarningShape::Capsule?1.f:0.f);
        Material->SetScalarParameterValue(TEXT("RibbonLength"),FMath::Max(1.f,ExtentX*2.f));
        for(int32 Index=0;Index<Segments.Num();++Index)
        {
            const auto& Segment=Segments[Index];
            Material->SetVectorParameterValue(*FString::Printf(TEXT("Segment%d"),Index),FLinearColor(Segment.X-Center.X,Segment.Y-Center.Y,Segment.Z-Center.X,Segment.W-Center.Y));
        }
    }
    DunesVisualSegmentCount=Segments.Num();
    DunesVisualGroup.Reset();for(auto* Warning:Group)DunesVisualGroup.Add(Warning);
    // Draw only one union, avoiding additive alpha and internal rectangle ends.
    for(auto* Warning:Group)if(Warning!=this)
    {Warning->DunesStyle=Style;Warning->bDunesVisualFollower=true;Warning->Art->SetVisibility(false);}
    Art->SetVisibility(HasImportedArt());RefreshMaterial();
}
bool ARogueWarningSigil::ContainsDunesPresentationPoint(const FVector& WorldPoint) const
{
    if(bDunesVisualFollower)return false;
    if(DunesVisualGroup.IsEmpty())return ContainsPoint(WorldPoint);
    for(const auto& Warning:DunesVisualGroup)if(Warning.IsValid()&&Warning->ContainsPoint(WorldPoint))return true;
    return false;
}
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
void ARogueWarningSigil::ShowActiveImpact()
{
    if(Presentation!=ERogueWarningPresentation::Active)return;
    ActiveImpactRemaining=.16f;bJustImpacted=true;
    RefreshMaterial();
}
void ARogueWarningSigil::SetActivePresentation(FLinearColor Color,float FillOpacity,float EdgeOpacity,float ImpactScale)
{
    bCustomActivePresentation=true;
    const float Brightest=FMath::Max3(Color.R,Color.G,Color.B);
    ActiveColor=Brightest>1.f?Color/Brightest:Color;ActiveColor.A=1.f;
    ActiveFillOpacity=FMath::Clamp(FillOpacity,0.f,1.f);
    ActiveEdgeOpacity=FMath::Clamp(EdgeOpacity,0.f,1.f);
    ActiveImpactScale=FMath::Clamp(ImpactScale,0.f,1.f);
    if(bDunesVisualFollower)return;
    if(DunesStyle!=ERogueDunesWarningStyle::None)
    {
        TArray<ARogueWarningSigil*> Group;
        for(const auto& Warning:DunesVisualGroup)if(Warning.IsValid())Group.Add(Warning.Get());
        if(Group.IsEmpty())Group.Add(this);
        // Rebuild all captured union parameters on the new parent. This calls
        // RefreshMaterial once, without re-entering this opt-in method.
        SetDunesVisual(DunesStyle,Group);return;
    }
    auto* Parent=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/MourningCauseway/Warnings/M_CausewayWarning.M_CausewayWarning"));
    if(!Parent){UE_LOG(LogTemp,Error,TEXT("Required Causeway warning material M_CausewayWarning is missing"));return;}
    Art->SetMaterialParent(Parent);bAnalytic=true;
    RestoreShapeMaterialParameters();Art->SetVisibility(HasImportedArt());
    RefreshMaterial();
}
void ARogueWarningSigil::RestoreShapeMaterialParameters()
{
    // Parent swaps replace the dynamic material instance. Restore the same
    // captured shape and display dimensions used by SpawnShape before styling.
    if(auto* Material=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        const FVector Facing=GetActorForwardVector(),Scale=Art->GetRelativeScale3D();
        Material->SetScalarParameterValue(TEXT("ShapeKind"),int32(Shape));
        Material->SetVectorParameterValue(TEXT("ShapeFacing"),FLinearColor(Facing.X,Facing.Y,0,0));
        Material->SetScalarParameterValue(TEXT("Width"),Scale.X*100.f);
        Material->SetScalarParameterValue(TEXT("Height"),Scale.Y*100.f);
        Material->SetScalarParameterValue(TEXT("Radius"),WarningRadius);
        Material->SetScalarParameterValue(TEXT("InnerRadius"),InnerRadius);
        Material->SetScalarParameterValue(TEXT("HalfLength"),HalfLength);
        Material->SetScalarParameterValue(TEXT("HalfWidth"),HalfWidth);
        Material->SetScalarParameterValue(TEXT("HalfAngle"),FMath::DegreesToRadians(HalfAngle));
    }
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
    if(bDunesVisualFollower)return;
    // Existing warnings retain their exact impact tint. Opted-in support and
    // hostile fields keep their authored hue while an actual impact lifts fill.
    Art->SetTint(bCustomActivePresentation&&Presentation==ERogueWarningPresentation::Active?ActiveColor:
        FMath::Lerp(WarningColor,FLinearColor(1.f,.94f,.70f),FMath::Clamp(GetActiveImpactStrength(),0.f,1.f)));
    if(auto* Material=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        if(bCustomActivePresentation)
        {
            Material->SetScalarParameterValue(TEXT("CustomActivePresentation"),1.f);
            Material->SetVectorParameterValue(TEXT("ActiveColor"),ActiveColor);
            Material->SetScalarParameterValue(TEXT("ActiveFillOpacity"),ActiveFillOpacity);
            Material->SetScalarParameterValue(TEXT("ActiveEdgeOpacity"),ActiveEdgeOpacity);
        }
        Material->SetScalarParameterValue(TEXT("Progress"),GetCastProgress());
        const bool bMoving=Presentation==ERogueWarningPresentation::Active&&
            (ReleaseHold<=0.f||ActiveStyle==ERogueWarningActiveStyle::FissureLane);
        Material->SetScalarParameterValue(TEXT("ActiveStyle"),bMoving?int32(ActiveStyle):0.f);
        Material->SetScalarParameterValue(TEXT("ImpactStrength"),GetActiveImpactStrength());
        Material->SetScalarParameterValue(TEXT("Presentation"),int32(Presentation));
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
    if(bJustImpacted)bJustImpacted=false;
    else ActiveImpactRemaining=FMath::Max(0.f,ActiveImpactRemaining-Dt);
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
