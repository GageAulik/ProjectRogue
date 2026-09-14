#include "RogueEnemyFormations.h"
#include "RogueEnemy.h"
#include "RogueQuestTracker.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueSpriteComponent.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueRunReport.h"
#include "RogueWorldProjection.h"
#include "RogueRotation.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

bool RogueEnemyFormations::BlocksFlight(FName Kind)
{
    // Low natural ground clutter can be overflown. Architecture and tall trees retain collision.
    return Kind!=TEXT("Rock")&&Kind!=TEXT("RockB")&&Kind!=TEXT("Shrub")&&Kind!=TEXT("Grass")&&
        Kind!=TEXT("Flowers")&&Kind!=TEXT("Pebbles")&&Kind!=TEXT("Roots")&&Kind!=TEXT("Rubble")&&
        Kind!=TEXT("Reeds")&&Kind!=TEXT("Bank");
}

float RogueEnemyFormations::ViewAspect(const UObject* WorldContext)
{
    int32 Width=0,Height=0;if(auto* PC=UGameplayStatics::GetPlayerController(WorldContext,0))PC->GetViewportSize(Width,Height);
    return Width>0&&Height>0?float(Width)/Height:16.f/9.f;
}

float RogueEnemyFormations::RingInitialRadius(float ViewWidth,float Aspect)
{
    ViewWidth=FMath::Max(100.f,FMath::IsFinite(ViewWidth)?ViewWidth:1500.f);Aspect=FMath::Max(.1f,FMath::IsFinite(Aspect)?Aspect:16.f/9.f);
    // Enclose the expanded viewport's furthest corner in ground coordinates. Margins cover
    // the entire animated canvas, feet, shield, and overhead bar, not just the actor origin.
    const float HalfWidth=ViewWidth*.5f+64.f;
    const float HalfHeight=(ViewWidth*.5f/Aspect+160.f)/RogueWorldProjection::Down().Size2D();
    return FMath::Sqrt(HalfWidth*HalfWidth+HalfHeight*HalfHeight)+24.f;
}

bool RogueEnemyFormations::RingFootprintOutsideView(FVector RelativePosition,float ViewWidth,float Aspect)
{
    const FVector2D Screen=RogueWorldProjection::ScreenDirection(RelativePosition);
    return FMath::Abs(Screen.X)>ViewWidth*.5f+64.f||FMath::Abs(Screen.Y)>ViewWidth*.5f/FMath::Max(.1f,Aspect)+160.f;
}

int32 RogueEnemyFormations::RingMemberCount(float ViewWidth,float BodyRadius)
{
    const float DenseRadius=FMath::Clamp((FMath::IsFinite(ViewWidth)?ViewWidth:1500.f)*.41f,480.f,760.f);
    return FMath::Clamp(FMath::RoundToInt(2.f*PI*DenseRadius/(2.f*FMath::Max(1.f,BodyRadius)+20.f)),24,60);
}

float RogueEnemyFormations::RingMinimumRadius(int32 MemberCount,float BodyRadius)
{
    // Exact chord spacing matters for dense rings; circumference/count slightly underestimates it.
    return FMath::Max(300.f,(2.f*BodyRadius+8.f)/(2.f*FMath::Sin(PI/FMath::Max(3,MemberCount))));
}

namespace
{
    float RingApproachSpeed(const FRogueEnemyFormationSnapshot& F,float BodyRadius)
    {return FMath::Clamp((F.InitialRadius-RogueEnemyFormations::RingMinimumRadius(F.MemberCount,BodyRadius))/52.f,12.f,36.f);}
    float RingDepartureTime(const FRogueEnemyFormationSnapshot& F,float BodyRadius)
    {return 2.5f+FMath::Max(0.f,F.InitialRadius-RogueEnemyFormations::RingMinimumRadius(F.MemberCount,BodyRadius))/RingApproachSpeed(F,BodyRadius)+35.f;}
}

ERogueEnemyFormationPhase RogueEnemyFormations::PhaseAt(ERogueEnemyFormationRole Role,float Age)
{
    const bool Bat=Role==ERogueEnemyFormationRole::BatSpiral;
    const bool Ring=Role==ERogueEnemyFormationRole::ShieldRing;
    const float Arrival=Bat?3.f:2.5f,Departure=Bat?70.f:Ring?95.f:30.f,Released=Bat?85.f:Ring?105.f:35.f;
    if(Age<Arrival)return ERogueEnemyFormationPhase::Arrival;
    if(Age<Departure)return ERogueEnemyFormationPhase::Active;
    return Age<Released?ERogueEnemyFormationPhase::Departure:ERogueEnemyFormationPhase::Released;
}

FVector RogueEnemyFormations::TargetAt(const FRogueEnemyFormationSnapshot& F,float Age,float BodyRadius)
{
    const FVector Side(-F.Forward.Y,F.Forward.X,0);
    if(F.Role==ERogueEnemyFormationRole::ShieldRing)
    {
        const float MinimumRadius=RingMinimumRadius(F.MemberCount,BodyRadius);
        const float Radius=FMath::Max(MinimumRadius,F.InitialRadius-FMath::Max(0.f,Age-2.5f)*RingApproachSpeed(F,BodyRadius))+FMath::Max(0.f,Age-RingDepartureTime(F,BodyRadius))*12.f;
        const float Angle=FMath::Atan2(F.Forward.Y,F.Forward.X)+2.f*PI*F.Slot/FMath::Max(1,F.MemberCount);
        return F.Anchor+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Radius;
    }
    if(F.Role==ERogueEnemyFormationRole::ShieldWall||F.Role==ERogueEnemyFormationRole::WallArcher)
    {
        const float Across=(F.Slot-(F.MemberCount-1)*.5f)*(F.Role==ERogueEnemyFormationRole::WallArcher?145.f:78.f);
        const float Forward=F.InitialRadius-FMath::Max(0.f,Age-2.5f)*38.f+(F.Role==ERogueEnemyFormationRole::WallArcher?190.f:0.f);
        return F.Anchor+F.Forward*Forward+Side*Across;
    }
    if(F.Role==ERogueEnemyFormationRole::BatSpiral)
    {
        // Staggered spawn arms only. Live flyers steer independently toward the moving hero.
        constexpr int32 Arms=3;
        const int32 Depth=F.Slot/Arms;
        const float Radius=F.InitialRadius+Depth*65.f;
        const float Angle=FMath::Atan2(F.Forward.Y,F.Forward.X)+(F.Slot%Arms)*2.f*PI/Arms+
            Depth*.42f+F.PhaseOffset*.12f;
        return F.Anchor+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Radius;
    }
    return F.Target;
}

void ARogueEnemy::ConfigureFormation(ERogueEnemyFormationRole InRole,FVector Anchor,FVector Forward,int32 Slot,int32 Count,
    float InitialRadius,float Rotation,float PhaseOffset,int32 GroupId)
{
    Formation=FRogueEnemyFormationSnapshot(); Formation.Role=InRole; Formation.Anchor=Formation.SpawnAnchor=Anchor;
    Formation.Forward=Forward.GetSafeNormal2D();if(Formation.Forward.IsNearlyZero())Formation.Forward=FVector::ForwardVector;
    Formation.Slot=FMath::Max(0,Slot);Formation.MemberCount=FMath::Max(1,Count);Formation.InitialRadius=FMath::Max(200.f,InitialRadius);
    Formation.Rotation=RogueRotation::CounterClockwiseSign;Formation.PhaseOffset=PhaseOffset;Formation.GroupId=GroupId;
    Formation.bActive=InRole!=ERogueEnemyFormationRole::None;Formation.Phase=ERogueEnemyFormationPhase::Arrival;
    Formation.Target=InRole==ERogueEnemyFormationRole::HoundPack?GetActorLocation():RogueEnemyFormations::TargetAt(Formation,0,CollisionRadius);
    Formation.Radius=FVector::Dist2D(Formation.Anchor,Formation.Target);
    HoundOrbitAge=-PhaseOffset;HoundOrbitAngle=FMath::Atan2(GetActorLocation().Y-Anchor.Y,GetActorLocation().X-Anchor.X);
}

void ARogueEnemy::ReleaseFormation()
{ Formation.bActive=false;Formation.Phase=ERogueEnemyFormationPhase::Released; }

bool ARogueEnemy::TickFormationMovement(float Dt,FVector& Direction)
{
    if(!Formation.bActive)return false;
    Formation.Age+=Dt;Formation.Phase=RogueEnemyFormations::PhaseAt(Formation.Role,Formation.Age);
    if(Formation.Role==ERogueEnemyFormationRole::ShieldRing)
    {
        const float Departure=RingDepartureTime(Formation,CollisionRadius);
        Formation.Phase=Formation.Age<2.5f?ERogueEnemyFormationPhase::Arrival:Formation.Age<Departure?ERogueEnemyFormationPhase::Active:
            Formation.Age<Departure+10.f?ERogueEnemyFormationPhase::Departure:ERogueEnemyFormationPhase::Released;
    }
    if(Formation.Role==ERogueEnemyFormationRole::BatSpiral&&Formation.DepartureAge>=0.f)Formation.Phase=ERogueEnemyFormationPhase::Departure;
    if(Formation.Role==ERogueEnemyFormationRole::BatSpiral)
    {
        const float Departure=Formation.DepartureAge>=0.f?Formation.DepartureAge:70.f;
        if(Formation.Age>Departure+4.f&&Mode&&Mode->Hero&&!Mode->Hero->IsPointInCombatView(GetActorLocation(),-180.f))
        {Destroy();return true;}
    }
    else if(Formation.Phase==ERogueEnemyFormationPhase::Released) {ReleaseFormation();return false;}
    if(Formation.Role==ERogueEnemyFormationRole::HoundPack)return false;
    if(Formation.Role==ERogueEnemyFormationRole::BatSpiral)
    {
        if(!Mode||!Mode->Hero){Direction=FVector::ZeroVector;return true;}
        const bool Departing=Formation.Phase==ERogueEnemyFormationPhase::Departure||Formation.Phase==ERogueEnemyFormationPhase::Released;
        // The hero changes the desired heading, never the flyer's position or velocity budget.
        // Departure keeps the last approach center so an escaped player cannot tow the peel-away.
        if(!Departing)Formation.Anchor=Mode->Hero->GetActorLocation();
        const FVector Relative=GetActorLocation()-Formation.Anchor;
        Formation.Radius=Relative.Size2D();Formation.Angle=FMath::Atan2(Relative.Y,Relative.X);
        FVector Outward=Relative.GetSafeNormal2D();if(Outward.IsNearlyZero())Outward=Formation.Forward;
        const FVector Tangent=RogueRotation::CounterClockwiseTangent(Outward);
        const float Bend=FMath::SmoothStep(90.f,650.f,Formation.Radius);
        const float Stagger=.94f+.03f*(Formation.Slot%3);
        const FVector Desired=(Departing?Outward*.78f+Tangent*.5f:
            -Outward*FMath::Lerp(1.f,.35f,Bend)+Tangent*(.9f*Bend*Stagger)).GetSafeNormal2D();
        const float StepDt=FMath::Clamp(Dt,0.f,.1f);
        if(Formation.FlightDirection.IsNearlyZero())Formation.FlightDirection=Desired;
        else
        {
            const float Current=FMath::Atan2(Formation.FlightDirection.Y,Formation.FlightDirection.X);
            const float Wanted=FMath::Atan2(Desired.Y,Desired.X);
            const float Heading=Current+FMath::Clamp(FMath::FindDeltaAngleRadians(Current,Wanted),-4.f*StepDt,4.f*StepDt);
            Formation.FlightDirection=FVector(FMath::Cos(Heading),FMath::Sin(Heading),0);
        }
        Formation.Target=GetActorLocation()+Formation.FlightDirection*200.f;
        Direction=StepDt>0.f?Formation.FlightDirection:FVector::ZeroVector;
        return true;
    }
    // Shield rings retain their spawn-time world center; only rebasing translates that anchor.
    Formation.Target=RogueEnemyFormations::TargetAt(Formation,Formation.Age,CollisionRadius);
    const FVector Offset=Formation.Target-Formation.Anchor;
    Formation.Radius=Offset.Size2D();Formation.Angle=FMath::Atan2(Offset.Y,Offset.X);
    const FVector Steering=IsFlyingKind(Kind)?Formation.Target:ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Formation.Target,CollisionRadius,this);
    const FVector Delta=Steering-GetActorLocation();
    Direction=Delta.GetSafeNormal2D()*FMath::Clamp(Delta.Size2D()/55.f,0.f,IsFlyingKind(Kind)?1.35f:1.f);
    if(Formation.Role==ERogueEnemyFormationRole::WallArcher&&TelegraphRemaining>0.f)Direction=FVector::ZeroVector;
    if(Kind==ShieldSkeletonKind&&(TelegraphRemaining>0.f||ShieldMeleeRecoveryRemaining>0.f))Direction=FVector::ZeroVector;
    return true;
}

void ARogueEnemy::TickHoundBehavior(float Dt,const FVector& ToHero,FVector& Direction)
{
    const float Distance=ToHero.Size2D();
    if(HoundPhase==ERogueHoundPhase::Recovery)
    {
        HoundRecoveryRemaining=FMath::Max(0.f,HoundRecoveryRemaining-Dt);Direction=FVector::ZeroVector;
        if(HoundRecoveryRemaining<=0.f){HoundPhase=ERogueHoundPhase::Approach;HoundOrbitAge=0.f;}
        return;
    }
    if(HoundPhase==ERogueHoundPhase::Lunge)
    {
        ChargeRemaining=FMath::Max(0.f,ChargeRemaining-Dt);Direction=ChargeDirection*3.5f;
        if(ChargeRemaining<=0.f){HoundPhase=ERogueHoundPhase::Recovery;HoundRecoveryRemaining=1.15f;Direction=FVector::ZeroVector;}
        return;
    }
    if(HoundPhase==ERogueHoundPhase::Telegraph)
    {
        Direction=FVector::ZeroVector;TelegraphRemaining=FMath::Max(0.f,TelegraphRemaining-Dt);
        if(TelegraphRemaining<=0.f)
        {
            ChargeDirection=(TelegraphTarget-GetActorLocation()).GetSafeNormal2D();
            if(ChargeDirection.IsNearlyZero())ChargeDirection=FVector::ForwardVector;
            ChargeRemaining=FVector::Dist2D(GetActorLocation(),TelegraphTarget)/FMath::Max(1.f,MoveSpeed*3.5f);
            HoundPhase=ERogueHoundPhase::Lunge;CompleteWarningCast(true);
        }
        return;
    }
    if(Distance>350.f) {HoundPhase=ERogueHoundPhase::Approach;Direction=(ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Mode->Hero->GetActorLocation(),CollisionRadius,this)-GetActorLocation()).GetSafeNormal2D();return;}
    if(HoundPhase==ERogueHoundPhase::Approach)
    {HoundPhase=ERogueHoundPhase::Orbit;HoundOrbitAngle=FMath::Atan2(-ToHero.Y,-ToHero.X);}
    HoundOrbitAge+=Dt;HoundOrbitAngle+=RogueRotation::CounterClockwise(Dt*.85f);
    const float Radius=FMath::Lerp(285.f,115.f,FMath::Clamp(HoundOrbitAge/3.4f,0.f,1.f));
    const FVector Target=Mode->Hero->GetActorLocation()+FVector(FMath::Cos(HoundOrbitAngle),FMath::Sin(HoundOrbitAngle),0)*Radius;
    if(Formation.Role==ERogueEnemyFormationRole::HoundPack){Formation.Target=Target;Formation.Radius=Radius;Formation.Angle=HoundOrbitAngle;}
    Direction=(ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Target,CollisionRadius,this)-GetActorLocation()).GetSafeNormal2D();
    if(HoundOrbitAge>=3.4f&&AttackCountdown<=0.f&&Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f)&&Mode->TryBeginEnemyAttack(this,.7f,false))
    {
        TelegraphRemaining=.7f;
        FVector Aim=ToHero.GetSafeNormal2D();if(Aim.IsNearlyZero())Aim=FVector::ForwardVector;
        TelegraphTarget=GetActorLocation()+Aim*FMath::Clamp(Distance,55.f,430.f);HoundPhase=ERogueHoundPhase::Telegraph;
        BeginWarningCast();AddLaneWarning(GetActorLocation(),TelegraphTarget,CollisionRadius,TelegraphRemaining,FLinearColor(1.f,.35f,.08f),true);
        AttackCountdown=4.8f;Direction=FVector::ZeroVector;
    }
}

void ARogueEnemy::TickShieldMelee(float Dt,const FVector& ToHero,FVector& Direction)
{
    if(ShieldBreakStaggerRemaining>0.f){Direction=FVector::ZeroVector;return;}
    if(ShieldMeleeRecoveryRemaining>0.f)
    {ShieldMeleeRecoveryRemaining=FMath::Max(0.f,ShieldMeleeRecoveryRemaining-Dt);Direction=FVector::ZeroVector;return;}
    const float Reach=CollisionRadius+24.f;
    if(TelegraphRemaining>0.f)
    {
        Direction=FVector::ZeroVector;TelegraphRemaining=FMath::Max(0.f,TelegraphRemaining-Dt);
        if(TelegraphRemaining<=0.f)
        {
            CompleteWarningCast();
            // Recheck actual contact at release: stepping out of the local warning dodges the blow.
            if(ToHero.SizeSquared2D()<FMath::Square(Reach))
                Mode->Hero->ReceiveDamage(ContactDamage*(IsRallied()?1.3f:1.f),DamageSource(TEXT("Melee")));
            else if(Mode->Summons)
                if(ARogueSummon* Ally=Mode->Summons->FindNearestAlly(GetActorLocation(),CollisionRadius+20.f))
                    Ally->ReceiveDamage(ContactDamage*(IsRallied()?1.3f:1.f));
            ShieldMeleeRecoveryRemaining=.75f;AttackCountdown=1.4f;
        }
        return;
    }
    const bool NearHero=ToHero.SizeSquared2D()<FMath::Square(Reach+14.f);
    const bool NearAlly=Mode->Summons&&Mode->Summons->FindNearestAlly(GetActorLocation(),CollisionRadius+34.f);
    if(AttackCountdown<=0.f&&(NearHero||NearAlly)&&Mode->TryBeginEnemyAttack(this,.5f,false))
    {
        TelegraphRemaining=.5f;TelegraphTarget=GetActorLocation();BeginWarningCast();
        AddWarning(GetActorLocation(),Reach,TelegraphRemaining,FLinearColor(1.f,.43f,.12f));Direction=FVector::ZeroVector;
    }
}

FVector ARogueEnemy::ResolveEnemyMovement(FVector From,FVector To) const
{
    const auto Resolve=[&](FVector End)
    {
        const FVector Result=IsFlyingKind(Kind)?ARogueArena::ResolveFlyingMovement(From,End,CollisionRadius,this):ARogueArena::ResolveMovement(From,End,CollisionRadius,this);
        if(!ARogueArena::IsPositionClear(Result,CollisionRadius,this,IsFlyingKind(Kind)))return From;
        if(Formation.bActive&&Formation.Role==ERogueEnemyFormationRole::ShieldRing&&Mode)
            for(const ARogueEnemy* Other:Mode->Enemies)if(IsValid(Other)&&Other!=this&&!Other->bDead&&Other->HasActiveFormation()&&Other->GetFormationSnapshot().GroupId==Formation.GroupId)
                if(FVector::DistSquared2D(Result,Other->GetActorLocation())<FMath::Square(CollisionRadius+Other->CollisionRadius)&&
                    FVector::DistSquared2D(Result,Other->GetActorLocation())<FVector::DistSquared2D(From,Other->GetActorLocation()))return From;
        return Result;
    };
    FVector Result=Resolve(To);
    const FVector Desired=To-From;
    // Follow a short local side-step around a blocker, retaining the assigned slot target.
    if(Formation.bActive&&Desired.SizeSquared2D()>1.f&&FVector::DotProduct(Result-From,Desired)<Desired.SizeSquared2D()*.35f)
    {
        const float Turn=Formation.Slot%2?55.f:-55.f;
        for(float Sign:{1.f,-1.f})
        {
            const FVector Alternative=Resolve(From+Desired.RotateAngleAxis(Turn*Sign,FVector::UpVector));
            if(FVector::DistSquared2D(Alternative,Formation.Target)<FVector::DistSquared2D(Result,Formation.Target))Result=Alternative;
        }
    }
    return Result;
}

void ARogueEnemy::UpdateShieldVisual()
{
    if(!ShieldSprite)return;
    const bool Visible=Kind==ShieldSkeletonKind&&Shield>0.f&&!bDead;
    ShieldSprite->SetVisibility(Visible);if(!Visible)return;
    const int32 Stage=GetShieldRatio()>2.f/3.f?0:GetShieldRatio()>1.f/3.f?1:2;
    if(Stage!=ShieldVisualStage)
    {ShieldVisualStage=Stage;ShieldSprite->PlayAnimation(Stage==0?ERogueAnimationState::Idle:Stage==1?ERogueAnimationState::Hit:ERogueAnimationState::Death,true);}
    if(const auto* Profile=ShieldSprite->GetAnimationProfile())
    {
        const auto Frame=Profile->GetFrameLayout(ShieldSprite->GetFrameIndex());
        ShieldSprite->SetRelativeLocation(RogueWorldProjection::FrameCenterOffset((Frame.UVMin+Frame.UVMax)*.5,Frame.Anchor,
            ShieldSprite->GetSpriteWidth()*Profile->Columns,ShieldSprite->GetSpriteHeight()*Profile->Rows,
            Sprite->GetRelativeScale3D().X<0.f?-1.f:1.f)+RogueWorldProjection::TowardCamera()*.35f);
    }
}

void ARogueEnemy::BreakShield()
{
    ShieldBreakRetreatDirection=FVector::ZeroVector;
    if(Formation.bActive&&Formation.Role==ERogueEnemyFormationRole::ShieldRing)
    {
        const FVector Outward=(GetActorLocation()-Formation.Anchor).GetSafeNormal2D();
        const FVector Aside(-Outward.Y,Outward.X,0);
        ShieldBreakRetreatDirection=Outward*.8f+Aside*(Formation.Slot%2?.6f:-.6f);
    }
    Shield=0.f;ShieldBreakStaggerRemaining=ShieldBreakStaggerDuration;
    ReleaseFormation();CancelSpecialAttack();UpdateShieldVisual();
    if(Sprite)Sprite->PlayAnimation(ERogueAnimationState::Hit,true,ShieldBreakStaggerDuration);
}

void ARogueEnemy::ApplyDamageToPools(float Amount,FName SourceId,bool bCritical,FName SecondarySource,float SecondaryFraction)
{
    if(!FMath::IsFinite(Amount)||Amount<=0.f)return;
    if(Shield>0.f)
    {
        const float Before=Shield;Shield=FMath::Max(0.f,Shield-Amount);
        URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),Before-Shield,bCritical,true);
        if(Shield<=0.f){URogueQuestTracker::RecordShieldBreak(this);BreakShield();}else UpdateShieldVisual();
        return; // The hit that breaks the shield never spills into health.
    }
    const float Before=Health;Health=FMath::Max(0.f,Health-Amount);
    const float Actual=FMath::Clamp(Before-Health,0.f,Before);
    URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),Actual,bCritical,false);
    if(Mode&&Mode->RunReport)
    {
        Mode->RunReport->RecordDamage(SourceId,Actual*(1.f-SecondaryFraction));
        if(SecondaryFraction>0.f)Mode->RunReport->RecordDamage(SecondarySource,Actual*SecondaryFraction);
    }
}
