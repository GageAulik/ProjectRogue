#include "RogueEnemyFormations.h"
#include "RogueCausewaySchedule.h"
#include "RogueEnemy.h"
#include "RogueQuestTracker.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueSpriteComponent.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueRunReport.h"
#include "RogueEvolutionDamageAudit.h"
#include "RogueWorldProjection.h"
#include "RogueRotation.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"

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
    // Both shield layers use a 103.84-unit square animation canvas with a 60/64
    // foot anchor. Its full projected bounds are +/-51.92 horizontally and 98.64
    // above the actor, including the two-unit ground lift. Leave at least eight
    // units of clear space, rather than reserving an extra enemy height above it.
    const float HalfWidth=ViewWidth*.5f+60.f;
    const float HalfHeight=(ViewWidth*.5f/Aspect+112.f)/RogueWorldProjection::Down().Size2D();
    return FMath::Sqrt(HalfWidth*HalfWidth+HalfHeight*HalfHeight)+16.f;
}

bool RogueEnemyFormations::RingFootprintOutsideView(FVector RelativePosition,float ViewWidth,float Aspect)
{
    const FVector2D Screen=RogueWorldProjection::ScreenDirection(RelativePosition);
    const float HalfHeight=ViewWidth*.5f/FMath::Max(.1f,Aspect);
    // Elevated canvases extend 98.64 units above their feet; contact shadows
    // extend 14.19 below. Include both and eight units of clear screen space.
    return FMath::Abs(Screen.X)>ViewWidth*.5f+60.f||Screen.Y< -HalfHeight-23.f||Screen.Y>HalfHeight+107.f;
}

float RogueEnemyFormations::RingShoulderSpacing(float BodyRadius)
{
    // A close rank must still have room to contract without intersecting real bodies.
    // Twenty-four units leaves half a player diameter at arrival, never a walkable seam.
    return 2.f*FMath::Max(1.f,BodyRadius)+24.f;
}

bool RogueEnemyFormations::IsRingLinkSealed(const UObject* WorldContext,FVector A,FVector B,float BodyRadius)
{
    if(A.ContainsNaN()||B.ContainsNaN()||!FMath::IsFinite(BodyRadius)||BodyRadius<=0.f)return false;
    const float Distance=FVector::Dist2D(A,B),Shoulders=RingShoulderSpacing(BodyRadius);
    // Moving neighbors can flex slightly around scenery while the wall stays
    // physically closed: a 40-unit body gap is eight units narrower than the
    // player's diameter. The placement planner still starts ranks at 84 units
    // and continually relaxes them toward that preferred shoulder spacing.
    if(Distance<=2.f*BodyRadius+40.f)return true;
    if(Distance>Shoulders*2.f)return false;

    // Samples are no more than four units apart, so every point on the link
    // lies within two units of one sample. Shrinking the actual 24-unit player
    // clearance by 3.1 covers that neighborhood plus motion between the
    // quarter-frame checks (at most six units per frame). Enlarging the
    // test radius would instead certify thin corridors the player could use.
    constexpr float SealedPlayerRadius=24.f-3.1f;
    const float ShieldCoverageSquared=FMath::Square(BodyRadius+SealedPlayerRadius);
    const float PhysicalBodyGapSquared=FMath::Square(BodyRadius+3.f);
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(Distance/4.f));
    bool bTerrainInBodyGap=false;
    for(int32 Step=0;Step<=Steps;++Step)
    {
        const FVector Point=FMath::Lerp(A,B,float(Step)/Steps);
        const float FromA=FVector::DistSquared2D(Point,A),FromB=FVector::DistSquared2D(Point,B);
        const bool bCoveredByShield=FromA<=ShieldCoverageSquared||FromB<=ShieldCoverageSquared;
        const bool bBetweenBodies=FromA>PhysicalBodyGapSquared&&FromB>PhysicalBodyGapSquared;
        const bool bCoveredByTerrain=(!bCoveredByShield||bBetweenBodies)&&
            !ARogueArena::IsPositionClear(Point,SealedPlayerRadius,WorldContext);
        if(!bCoveredByShield&&!bCoveredByTerrain)return false;
        bTerrainInBodyGap|=bBetweenBodies&&bCoveredByTerrain;
    }
    // On clear ground keep the tight rank even while the expanded shields
    // alone overlap. Scenery must occupy the physical gap to permit a detour.
    return bTerrainInBodyGap;
}

int32 RogueEnemyFormations::RingMemberCount(float ViewWidth,float BodyRadius,float Aspect)
{
    const float Radius=RingInitialRadius(ViewWidth,Aspect);
    const float Spacing=RingShoulderSpacing(BodyRadius);
    return FMath::Max(3,FMath::CeilToInt(PI/FMath::Asin(FMath::Min(.99f,Spacing/(2.f*Radius)))));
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
}

ERogueEnemyFormationPhase RogueEnemyFormations::PhaseAt(ERogueEnemyFormationRole Role,float Age)
{
    if(Role==ERogueEnemyFormationRole::FuneralProcession)return ERogueEnemyFormationPhase::Active;
    const bool Bat=Role==ERogueEnemyFormationRole::BatSpiral;
    const bool Ring=Role==ERogueEnemyFormationRole::ShieldRing;
    if(Ring)return ERogueEnemyFormationPhase::Active;
    if(Role==ERogueEnemyFormationRole::ShieldPincer)return Age<60.f?ERogueEnemyFormationPhase::Active:ERogueEnemyFormationPhase::Released;
    const float Arrival=Bat?3.f:2.5f,Departure=Bat?70.f:Ring?95.f:30.f,Released=Bat?85.f:Ring?105.f:35.f;
    if(Age<Arrival)return ERogueEnemyFormationPhase::Arrival;
    if(Age<Departure)return ERogueEnemyFormationPhase::Active;
    return Age<Released?ERogueEnemyFormationPhase::Departure:ERogueEnemyFormationPhase::Released;
}

FVector RogueEnemyFormations::TargetAt(const FRogueEnemyFormationSnapshot& F,float Age,float BodyRadius)
{
    const FVector Side(-F.Forward.Y,F.Forward.X,0);
    if(F.Role==ERogueEnemyFormationRole::FuneralProcession)
    {
        // PhaseOffset is the fixed scheduled start on the run clock. Both ranks
        // keep their original slots and leave the central boss court open.
        constexpr int32 Columns=RogueCausewaySchedule::ProcessionColumns;
        const float Progress=FMath::Clamp(Age/FMath::Max(1.f,1500.f-F.PhaseOffset),0.f,1.f);
        const float Distance=FMath::Lerp(F.InitialRadius,500.f,Progress)+(F.Slot/Columns)*78.f;
        return F.Anchor+F.Forward*Distance+Side*((F.Slot%Columns-(Columns-1)*.5f)*78.f);
    }
    if(F.Role==ERogueEnemyFormationRole::ShieldPincer&&F.PincerPath.IsValid()&&F.PincerPath->Frames.Num()>=2&&F.PincerPath->Frames[0].IsValidIndex(F.Slot))
        return F.Anchor+FMath::Lerp(F.PincerPath->Frames[0][F.Slot],F.PincerPath->Frames[1][F.Slot],FMath::Clamp(Age/F.PincerPath->SecondsPerFrame,0.f,1.f));
    if(F.Role==ERogueEnemyFormationRole::ShieldRing)
    {
        const float MinimumRadius=RingMinimumRadius(F.MemberCount,BodyRadius);
        const float Radius=FMath::Max(MinimumRadius,F.InitialRadius-FMath::Max(0.f,Age)*RingApproachSpeed(F,BodyRadius));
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
    Formation.bActive=InRole!=ERogueEnemyFormationRole::None;Formation.Phase=RogueEnemyFormations::PhaseAt(InRole,0.f);
    Formation.Target=InRole==ERogueEnemyFormationRole::HoundPack?GetActorLocation():RogueEnemyFormations::TargetAt(Formation,0,CollisionRadius);
    Formation.Radius=FVector::Dist2D(Formation.Anchor,Formation.Target);
    HoundOrbitAge=-PhaseOffset;HoundOrbitAngle=FMath::Atan2(GetActorLocation().Y-Anchor.Y,GetActorLocation().X-Anchor.X);
    if(Mode)Mode->InvalidateFormationBlockers();
}

void ARogueEnemy::ReleaseFormation()
{ Formation.bActive=false;Formation.Phase=ERogueEnemyFormationPhase::Released;if(Mode)Mode->InvalidateFormationBlockers(); }

void ARogueEnemy::SetTerrainRingPath(TSharedPtr<const FRogueShieldRingPath> Path)
{
    Formation.TerrainPath=MoveTemp(Path);Formation.Target=GetActorLocation();
    Formation.Radius=FVector::Dist2D(Formation.Anchor,Formation.Target);
}

void ARogueEnemy::TickShieldRingMovement(float Dt)
{
    if(!Mode||!Mode->Hero||Formation.LastMotionTime==Mode->RunTime)return;
    TArray<ARogueEnemy*,TInlineAllocator<128>> Members;
    float Slowest=1.f;bool bPaused=false;
    for(ARogueEnemy* Other:Mode->Enemies)
        if(IsValid(Other)&&Other->IsIntactShieldRingMember()&&Other->Formation.GroupId==Formation.GroupId)
        {
            Members.Add(Other);Slowest=FMath::Min(Slowest,1.f-Other->GetMovementSlow());
            bPaused|=Other->TelegraphRemaining>0.f||Other->ShieldMeleeRecoveryRemaining>0.f;
        }
    const bool bBreached=Members.Num()<Formation.MemberCount;
    float OuterRadius=0.f;
    for(const ARogueEnemy* Other:Members)OuterRadius=FMath::Max(OuterRadius,Other->Formation.Radius);
    // A real breach remains open throughout escape. Far away, release surviving
    // actors to existing pursuit; never award kills, replace them or move the anchor.
    const float ViewWidth=Mode->Hero->Camera?Mode->Hero->Camera->OrthoWidth:1500.f;
    bool bEscaped=bBreached&&FVector::Dist2D(Mode->Hero->GetActorLocation(),Formation.Anchor)>OuterRadius+ViewWidth*1.5f;
    if(bEscaped)for(const ARogueEnemy* Other:Members)
        bEscaped&=RogueEnemyFormations::RingFootprintOutsideView(Other->GetActorLocation()-Mode->Hero->GetActorLocation(),ViewWidth,RogueEnemyFormations::ViewAspect(this));
    if(bEscaped){for(ARogueEnemy* Other:Members)Other->ReleaseFormation();return;}

    const auto Path=Formation.TerrainPath;
    const float OldAge=Formation.Age,Age=OldAge+FMath::Max(0.f,Dt);
    const float ActiveTime=FMath::Clamp(Dt,0.f,.1f);
    // Production's two bands use their shared path and per-band topology.
    // The analytic single-circle branch remains for isolated formation fixtures.
    const float Radius=Path.IsValid()||bPaused?Formation.Radius:FMath::Max(RogueEnemyFormations::RingMinimumRadius(Formation.MemberCount,CollisionRadius),
        Formation.Radius-ActiveTime*RingApproachSpeed(Formation,CollisionRadius)*Slowest);
    const float PathAge=Formation.TerrainPathAge+(bPaused?0.f:ActiveTime*Slowest);
    TArray<FVector,TInlineAllocator<128>> Targets;Targets.Reserve(Members.Num());
    TArray<ARogueEnemy*,TInlineAllocator<128>> OtherSolidShields;
    for(ARogueEnemy* Other:Mode->Enemies)
        if(IsValid(Other)&&Other->BlocksPlayerMovement()&&
            (!Other->IsIntactShieldRingMember()||Other->Formation.GroupId!=Formation.GroupId))
            OtherSolidShields.Add(Other);
    bool bCanMove=true;
    for(const ARogueEnemy* Other:Members)
    {
        FVector Target;
        if(Path.IsValid()&&!Path->Frames.IsEmpty())
        {
            const float Frame=FMath::Clamp(PathAge/Path->SecondsPerFrame,0.f,float(Path->Frames.Num()-1));
            const int32 A=FMath::FloorToInt(Frame),B=FMath::Min(A+1,Path->Frames.Num()-1);
            Target=Other->Formation.Anchor+FMath::Lerp(Path->Frames[A][Other->Formation.Slot],Path->Frames[B][Other->Formation.Slot],Frame-A);
        }
        else
        {
            const float Angle=FMath::Atan2(Other->Formation.Forward.Y,Other->Formation.Forward.X)+2.f*PI*Other->Formation.Slot/Other->Formation.MemberCount;
            Target=Other->Formation.Anchor+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Radius;
        }
        const FVector From=Other->GetActorLocation();Targets.Add(Target);
        const FVector Ground=ARogueArena::ResolveMovement(From,Target,Other->CollisionRadius,Other);
        const FVector Safe=RogueEnemyFormations::StopBeforeCircle(From,Target,Mode->Hero->GetActorLocation(),Other->CollisionRadius+24.f);
        bCanMove&=Ground.Equals(Target,.01f)&&Safe.Equals(Target,.01f)&&ARogueArena::IsPositionClear(Target,Other->CollisionRadius,Other);
        // Independently scheduled enclosures keep their own anchors and slots.
        // Their shared frames may stop, but cannot pass through another rank
        // or an intact shield escort moving through the same ground.
        for(const ARogueEnemy* Blocker:OtherSolidShields)
            if(!RogueEnemyFormations::StopBeforeCircle(From,Target,Blocker->GetActorLocation(),Other->CollisionRadius+Blocker->CollisionRadius+2.f).Equals(Target,.01f))
            {bCanMove=false;break;}
    }
    for(int32 Index=0;Index<Members.Num();++Index)
    {
        ARogueEnemy* Other=Members[Index];auto& F=Other->Formation;
        F.LastMotionTime=Mode->RunTime;F.Age=Age;F.Phase=ERogueEnemyFormationPhase::Active;
        if(bCanMove){Other->SetActorLocation(Targets[Index]);F.Radius=Path.IsValid()?FVector::Dist2D(F.Anchor,Targets[Index]):Radius;F.TerrainPathAge=PathAge;}
        F.Target=Other->GetActorLocation();
        F.Angle=FMath::Atan2(F.Target.Y-F.Anchor.Y,F.Target.X-F.Anchor.X);
    }
}

bool ARogueEnemy::TickFormationMovement(float Dt,FVector& Direction)
{
    if(!Formation.bActive)return false;
    if(Formation.Role==ERogueEnemyFormationRole::FuneralProcession)
    {
        // These physical actors tick at any distance. The target follows the
        // run clock; actual movement is swept and speed-bounded even after a
        // hitch, obstruction, slow or origin rebase. There is no near-view snap.
        Formation.Age=Mode?FMath::Max(0.f,Mode->RunTime-Formation.PhaseOffset):Formation.Age+FMath::Max(0.f,Dt);
        Formation.Phase=ERogueEnemyFormationPhase::Active;
        Formation.Target=RogueEnemyFormations::TargetAt(Formation,Formation.Age,CollisionRadius);
        Formation.Radius=FVector::Dist2D(Formation.Anchor,Formation.Target);
        const FVector From=GetActorLocation();
        // Route toward the permanent slot before applying this frame's travel
        // budget. A sub-unit step alone cannot see (or turn around) a coping
        // gap, and a lateral escape can temporarily lead away from the slot.
        const FVector Steering=ARogueArena::FindGroundSteeringTarget(From,Formation.Target,CollisionRadius,this);
        const FVector Delta=Steering-From;
        const float Speed=FMath::Max(0.f,Formation.InitialRadius-500.f)/FMath::Max(1.f,1500.f-Formation.PhaseOffset);
        const FVector Step=Delta.GetClampedToMaxSize(Speed*FMath::Max(0.f,Dt)*(1.f-GetMovementSlow()));
        SetActorLocation(ResolveEnemyMovement(From,From+Step));
        bCausewayMoving=!GetActorLocation().Equals(From,.01f);
        if(TelegraphRemaining<=0.f&&CausewayActiveRemaining<=0.f)
        {Sprite->SetWorldFacing(-Formation.Forward);EliteFacing=-Formation.Forward;}
        Direction=FVector::ZeroVector;
        return true;
    }
    if(IsIntactShieldRingMember())
    {TickShieldRingMovement(Dt);Direction=FVector::ZeroVector;return Formation.bActive;}
    if(IsIntactShieldPincerMember())
    {TickShieldPincerMovement(Dt);Direction=FVector::ZeroVector;return Formation.bActive;}
    Formation.Age+=Dt;Formation.Phase=RogueEnemyFormations::PhaseAt(Formation.Role,Formation.Age);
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
    if(Distance>HoundEngagementRange) {HoundPhase=ERogueHoundPhase::Approach;Direction=(ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Mode->Hero->GetActorLocation(),CollisionRadius,this)-GetActorLocation()).GetSafeNormal2D();return;}
    if(HoundPhase==ERogueHoundPhase::Approach)
    {HoundPhase=ERogueHoundPhase::Orbit;HoundOrbitAngle=FMath::Atan2(-ToHero.Y,-ToHero.X);}
    HoundOrbitAge+=Dt;HoundOrbitAngle+=RogueRotation::CounterClockwise(Dt*.85f);
    const float Radius=FMath::Lerp(285.f,115.f,FMath::Clamp(HoundOrbitAge/HoundOrbitDuration,0.f,1.f));
    const FVector Target=Mode->Hero->GetActorLocation()+FVector(FMath::Cos(HoundOrbitAngle),FMath::Sin(HoundOrbitAngle),0)*Radius;
    if(Formation.Role==ERogueEnemyFormationRole::HoundPack){Formation.Target=Target;Formation.Radius=Radius;Formation.Angle=HoundOrbitAngle;}
    Direction=(ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Target,CollisionRadius,this)-GetActorLocation()).GetSafeNormal2D();
    if(HoundOrbitAge>=HoundOrbitDuration&&AttackCountdown<=0.f&&Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f)&&Mode->TryBeginEnemyAttack(this,.7f,false))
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
    // Damage and cadence are shared with the independent contact channel. Keep
    // the shield's existing planted recovery without a second damage path.
    if(ShieldBreakStaggerRemaining>0.f||ShieldMeleeRecoveryRemaining>0.f)Direction=FVector::ZeroVector;
}

FVector ARogueEnemy::ResolveEnemyMovement(FVector From,FVector To) const
{
    const auto Resolve=[&](FVector End)
    {
        FVector Result=IsFlyingKind(Kind)?ARogueArena::ResolveFlyingMovement(From,End,CollisionRadius,this):ARogueArena::ResolveMovement(From,End,CollisionRadius,this);
        if(BlocksPlayerMovement()&&Mode&&Mode->Hero)
            Result=RogueEnemyFormations::StopBeforeCircle(From,Result,Mode->Hero->GetActorLocation(),CollisionRadius+24.f);
        // Rings move atomically and cannot yield individual slots. A solid
        // escort must respect the same clearance from its side of the contact;
        // ordinary pass-through enemies retain their existing soft separation.
        if(BlocksPlayerMovement()&&!IsIntactShieldRingMember()&&!IsIntactShieldPincerMember()&&Mode)
            for(const auto& Weak:Mode->GetIntactFormationBlockers())
            {
                const ARogueEnemy* Other=Weak.Get();
                if(IsValid(Other)&&Other!=this&&(Other->IsIntactShieldRingMember()||Other->IsIntactShieldPincerMember()))
                    Result=RogueEnemyFormations::StopBeforeCircle(From,Result,Other->GetActorLocation(),CollisionRadius+Other->CollisionRadius+2.f);
            }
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
    // Only the slow Causeway procession needs sub-unit detours. Other escorts
    // retain their existing settling behavior beside atomic shield rings.
    const bool bCanDetour=Formation.Role==ERogueEnemyFormationRole::FuneralProcession?
        !Desired.IsNearlyZero(.0001f):Desired.SizeSquared2D()>1.f;
    if(Formation.bActive&&bCanDetour&&FVector::DotProduct(Result-From,Desired)<Desired.SizeSquared2D()*.35f)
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
    if(Formation.bActive&&(Formation.Role==ERogueEnemyFormationRole::ShieldRing||Formation.Role==ERogueEnemyFormationRole::ShieldPincer))
    {
        const FVector Outward=(GetActorLocation()-Formation.Anchor).GetSafeNormal2D();
        const FVector Aside(-Outward.Y,Outward.X,0);
        ShieldBreakRetreatDirection=Outward*.8f+Aside*(Formation.Slot%2?.6f:-.6f);
    }
    Shield=0.f;ShieldBreakStaggerRemaining=ShieldBreakStaggerDuration;
    ReleaseFormation();CancelSpecialAttack();UpdateShieldVisual();
    if(Sprite)Sprite->PlayAnimation(ERogueAnimationState::Hit,true,ShieldBreakStaggerDuration);
}

void ARogueEnemy::ApplyDamageToPools(float Amount,FName SourceId,bool bCritical,FName SecondarySource,float SecondaryFraction,
    ERogueDamageType Type,ERogueDamageDelivery Delivery)
{
    if(!FMath::IsFinite(Amount)||Amount<=0.f)return;
    const FName TelemetryTarget=IsMajorBossKind(Kind)?TEXT("boss"):IsEliteKind(Kind)?TEXT("elite"):TEXT("ordinary");
    const FName BossId=Kind==AeacusKind?FName(TEXT("Aeacus")):Kind==TalosKind?FName(TEXT("Talos")):Kind==5?FName(TEXT("Warden")):Kind==MinibossKind?FName(TEXT("Asterion")):FName(TEXT("Scorpion"));
    if(Shield>0.f)
    {
        const float Before=Shield;Shield=FMath::Max(0.f,Shield-Amount);
        URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),Before-Shield,bCritical,true);
        if(Mode&&Mode->RunReport)
        {
            if(IsMajorBossKind(Kind)&&Before>Shield)Mode->RunReport->RecordBossHit(GetUniqueID(),BossId,Mode->RunTime,false);
            Mode->RunReport->RecordDamage(SourceId,0.f,Type,Delivery,TelemetryTarget,(Before-Shield)*(1.f-SecondaryFraction),0.f,bCritical?1:0);
            if(SecondaryFraction>0.f)Mode->RunReport->RecordDamage(SecondarySource,0.f,Type,Delivery,TelemetryTarget,(Before-Shield)*SecondaryFraction,0.f,bCritical?1:0);
        }
#if WITH_DEV_AUTOMATION_TESTS
        if(RogueEvolutionDamageAudit::Observer)
        {
            RogueEvolutionDamageAudit::FEvent Event;
            Event.Enemy=this;Event.SourceId=SourceId;Event.SecondarySource=SecondarySource;
            Event.ResolvedDamage=Amount;Event.ShieldLost=Before-Shield;Event.SecondaryFraction=SecondaryFraction;
            Event.Type=Type;Event.Delivery=Delivery;Event.bCritical=bCritical;
            RogueEvolutionDamageAudit::Observer(Event);
        }
#endif
        if(Shield<=0.f){URogueQuestTracker::RecordShieldBreak(this);BreakShield();}else UpdateShieldVisual();
        return; // The hit that breaks the shield never spills into health.
    }
    // Burst may reach the next threshold, but each phase must actually release
    // its first complete pattern. There is no timer gate or deferred damage.
    // Also hold the next phase's floor between damage callbacks and its tick.
    const float WardenFloor=Kind!=5?0.f:WardenPhase==1?MaxHealth*(bWardenPhasePatternComplete?.33f:.66f):
        WardenPhase==2?(bWardenPhasePatternComplete?1.f:MaxHealth*.33f):bWardenPhasePatternComplete?0.f:1.f;
    const float PhaseFloor=Kind==AeacusKind?GetCausewayPhaseDamageFloor():Kind==TalosKind?GetDunesPhaseDamageFloor():WardenFloor;
    const bool bPreciseBoss=Kind==TalosKind||Kind==AeacusKind;
    const double Before=bPreciseBoss?GetPreciseHealth():double(Health);
    double Actual=0.;
    if(bPreciseBoss)
    {
        // A multi-million float pool can absorb small hits without changing its
        // displayed value. Preserve the rounding difference, not blocked damage:
        // phase-floor excess is discarded immediately and can never be banked.
        const double After=FMath::Max(FMath::Min(Before,double(PhaseFloor)),Before-double(Amount));
        Health=float(After);HealthRoundingRemainder=double(Health)-After;
        HealthRoundingSnapshot=Health;HealthRoundingMaxSnapshot=MaxHealth;
        Actual=FMath::Clamp(Before-After,0.,Before);
    }
    else
    {
        const float DisplayBefore=Health;
        Health=FMath::Max(FMath::Min(Health,PhaseFloor),Health-Amount);
        Actual=FMath::Clamp(DisplayBefore-Health,0.f,DisplayBefore);
    }
    URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),float(Actual),bCritical,false,
        EnumHasAnyFlags(Delivery,ERogueDamageDelivery::DamageOverTime));
    if(Mode&&Mode->RunReport)
    {
        if(IsMajorBossKind(Kind)&&Actual>0.f)
            Mode->RunReport->RecordBossHit(GetUniqueID(),BossId,Mode->RunTime,Health<=0.f);
        const float Overkill=float(FMath::Max(0.,double(Amount)-FMath::Max(0.,Before)));
        const double PrimaryActual=bPreciseBoss?Actual*(1.-double(SecondaryFraction)):double(float(Actual)*(1.f-SecondaryFraction));
        const double SecondaryActual=bPreciseBoss?Actual*double(SecondaryFraction):double(float(Actual)*SecondaryFraction);
        Mode->RunReport->RecordDamage(SourceId,PrimaryActual,Type,Delivery,TelemetryTarget,0.f,Overkill*(1.f-SecondaryFraction),bCritical?1:0);
        if(SecondaryFraction>0.f)Mode->RunReport->RecordDamage(SecondarySource,SecondaryActual,Type,Delivery,TelemetryTarget,0.f,Overkill*SecondaryFraction,bCritical?1:0);
    }
#if WITH_DEV_AUTOMATION_TESTS
    if(RogueEvolutionDamageAudit::Observer)
    {
        RogueEvolutionDamageAudit::FEvent Event;
        Event.Enemy=this;Event.SourceId=SourceId;Event.SecondarySource=SecondarySource;
        Event.ResolvedDamage=Amount;Event.ActualHpLost=Actual;Event.SecondaryFraction=SecondaryFraction;
        Event.Overkill=FMath::Max(0.,double(Amount)-FMath::Max(0.,double(Before)));
        Event.Type=Type;Event.Delivery=Delivery;Event.bKilled=Before>0.f&&Health<=0.f;Event.bCritical=bCritical;
        RogueEvolutionDamageAudit::Observer(Event);
    }
#endif
}
