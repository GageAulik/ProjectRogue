#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerScrolls.h"
#include "RogueCausewayWorld.h"
#include "Engine/World.h"

namespace RogueScarcityObjective
{
// A dedicated run-only identity cannot alias a naturally generated site's chunk.
const FIntPoint SiteId(MAX_int32,MIN_int32);
}

FVector URogueExpedition::ScarcityToLogical(const FVector& Position) const
{return ToLogical(Position)+ScarcityEngineOffset;}
FVector URogueExpedition::ScarcityToLocal(const FVector& Position) const
{return Position-ScarcityToLogical(FVector::ZeroVector);}

void URogueExpedition::ResetScarcityObjective()
{
    if(auto* Actor=ScarcityActor.Get())Actor->Destroy();
    ScarcityActor.Reset();ScarcityLogicalRoute.Reset();
    bScarcityObjectiveStarted=bScarcityObjectivePlaced=false;ScarcityChoice=INDEX_NONE;
    ScarcityLogicalPosition=ScarcitySpawnLogical=ScarcityEngineOffset=FVector::ZeroVector;
}

void URogueExpedition::StartScarcityObjective()
{
    // Start is idempotent within one descent; only expedition Reset can clear a claim.
    if(bScarcityObjectiveStarted||!Mode||!Mode->Hero||Mode->bInSanctuary)return;
    bScarcityObjectiveStarted=true;
    ScarcitySpawnLogical=ScarcityToLogical(Mode->Hero->GetActorLocation());
    PlaceScarcityObjective();RefreshScarcityObjective();
}

bool URogueExpedition::PlaceScarcityObjective()
{
    if(bScarcityObjectivePlaced)return true;
    if(!bScarcityObjectiveStarted||!Mode||!Mode->PowerScrolls||!Mode->Hero)return false;
    if(Arena&&Arena->IsCausewayMap())
    {
        ScarcityLogicalPosition=RogueCausewayWorld::ProgressionPosition(FVector(4608,1080,0));
        RogueCausewayWorld::Route(ScarcitySpawnLogical,ScarcityLogicalPosition,ScarcityLogicalRoute,URoguePowerScrolls::GroundRadius);
        bScarcityObjectivePlaced=RogueCausewayWorld::IsWalkable(ScarcityLogicalPosition,URoguePowerScrolls::GroundRadius);
        return bScarcityObjectivePlaced;
    }
    const FVector LaneOrigin(FMath::RoundToDouble(ScarcitySpawnLogical.X/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,
        FMath::RoundToDouble(ScarcitySpawnLogical.Y/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,0);
    const FVector Directions[]={FVector(1,0,0),FVector(0,1,0),FVector(-1,0,0),FVector(0,-1,0)};
    const uint32 Seed=ARogueArena::ChunkSeed(FIntPoint::ZeroValue,Mode->RunSeed^0x41b205);
    // Try the unused cardinal exploration directions first. The permanent central
    // walkways cross rivers at bridges, even before the destination is streamed.
    TArray<int32> Order;
    for(int32 Pass=0;Pass<2;++Pass)for(int32 I=0;I<4;++I)
    {
        const int32 Direction=(int32(Seed%4)+I)%4;bool bShared=false;
        for(int32 J=0;J<URoguePowerScrolls::ExplorationCount;++J)
        {
            const FVector Scroll=Mode->PowerScrolls->GetLogicalPosition(Mode->PowerScrolls->GetExplorationRewardId(J));
            bShared|=FVector::DotProduct((Scroll-LaneOrigin).GetSafeNormal2D(),Directions[Direction])>.9f;
        }
        if(bShared==(Pass==1))Order.Add(Direction);
    }
    for(const int32 Direction:Order)for(int32 Distance=6;Distance<=9;++Distance)
    {
        TArray<FVector> Route;Route.Add(ScarcitySpawnLogical);
        if(!LaneOrigin.Equals(ScarcitySpawnLogical,.01))Route.Add(LaneOrigin);
        for(int32 Step=1;Step<=Distance;++Step)Route.Add(LaneOrigin+Directions[Direction]*(Step*ARogueArena::ChunkSize));
        bool bSeparated=true;
        for(int32 J=0;J<URoguePowerScrolls::ExplorationCount;++J)
            bSeparated&=FVector::DistSquared2D(Route.Last(),Mode->PowerScrolls->GetLogicalPosition(Mode->PowerScrolls->GetExplorationRewardId(J)))>=FMath::Square(ARogueArena::ChunkSize*2.f);
        if(!bSeparated)continue;
        bool bReachable=true;
        for(int32 Step=1;Step<Route.Num();++Step)
            if(!Mode->PowerScrolls->IsGroundSegmentClear(ScarcityToLocal(Route[Step-1])+ScarcityEngineOffset,ScarcityToLocal(Route[Step])+ScarcityEngineOffset))
            {bReachable=false;break;}
        if(!bReachable)continue;
        ScarcityLogicalPosition=Route.Last();ScarcityLogicalRoute=MoveTemp(Route);bScarcityObjectivePlaced=true;return true;
    }
    // A blocked candidate never becomes a false marker on an isolated piece of land.
    // Presentation retries the alternative checked routes if placement was obstructed.
    return false;
}

void URogueExpedition::ApplyScarcityWorldOffset(const FVector& Offset,bool bWorldShift)
{if(bWorldShift)ScarcityEngineOffset-=Offset;}

FVector URogueExpedition::GetScarcityObjectivePosition() const
{return ScarcityToLocal(ScarcityLogicalPosition);}
ARogueWorldInteractable* URogueExpedition::GetScarcityObjectiveActor() const
{auto* Actor=ScarcityActor.Get();return IsValid(Actor)&&!Actor->IsActorBeingDestroyed()?Actor:nullptr;}

bool URogueExpedition::GetScarcityMarker(FVector& OutPosition) const
{
    if(!bScarcityObjectivePlaced||ScarcityChoice!=INDEX_NONE||!Mode||Mode->bInSanctuary)return false;
    OutPosition=GetScarcityObjectivePosition();return true;
}

bool URogueExpedition::GetScarcityRoute(TArray<FVector>& OutLocalPoints) const
{
    OutLocalPoints.Reset();if(!bScarcityObjectivePlaced)return false;
    for(const FVector& P:ScarcityLogicalRoute)OutLocalPoints.Add(ScarcityToLocal(P));return true;
}

void URogueExpedition::RefreshScarcityObjective()
{
    if(!bScarcityObjectiveStarted||!Mode||!Mode->Hero||!Mode->GetWorld()||Mode->bInSanctuary)return;
    if(!PlaceScarcityObjective())return;
    const FVector Position=GetScarcityObjectivePosition();
    const double Distance=FVector::DistSquared2D(Position,Mode->Hero->GetActorLocation());
    auto* Actor=GetScarcityObjectiveActor();
    if(Actor&&Distance>FMath::Square(2100.f)){Actor->Destroy();ScarcityActor.Reset();Actor=nullptr;}
    if(Actor||Distance>FMath::Square(1900.f))return;
    // Check the real loaded destination again. Actor loss never loses its reward.
    // The terrain's procedural coordinate frame follows arena LogicalOrigin;
    // an engine origin shift changes actor locations but not those terrain keys.
    if(!ARogueArena::IsPositionClear(Position+ScarcityEngineOffset,URoguePowerScrolls::GroundRadius,Mode))return;
    Actor=Mode->GetWorld()->SpawnActor<ARogueWorldInteractable>(Position,FRotator::ZeroRotator);
    if(!Actor)return;
    Actor->Initialize(RogueScarcityObjective::SiteId,ERogueWorldSite::AmbrosialSpring,ScarcityChoice!=INDEX_NONE);
    ScarcityActor=Actor;
}

void URogueExpedition::ApplyScarcityChoice(int32 ChoiceId)
{
    if(ScarcityChoice!=INDEX_NONE||!bScarcityObjectivePlaced||!Mode||!Mode->Hero||(ChoiceId!=0&&ChoiceId!=1))return;
    ScarcityChoice=ChoiceId;
    // A capacity reward changes capacity alone, including on older RefreshStats paths.
    const float Before=Mode->Hero->Health;
    Mode->Hero->RefreshStats();Mode->Hero->Health=Before;
    Mode->Announce(ChoiceId==0?TEXT("AMBROSIAL SPRING  /  +1 Life regeneration per second this run."):
        TEXT("AMBROSIAL SPRING  /  +20 Maximum Life this run. Current Life stays the same."),4.f);
}

void URogueExpedition::TickScarcityObjective(float DeltaSeconds)
{
    if(ScarcityChoice!=0||!Mode||!Mode->Hero||Mode->bInSanctuary||Mode->Phase!=ERoguePhase::Playing||Mode->Hero->Health<=0.f)return;
    // RestoreLife retains sub-tenth frame contributions rather than rounding each tick.
    Mode->Hero->RestoreLife(ScarcityRegeneration*FMath::Max(0.f,DeltaSeconds),TEXT("Objective.AmbrosialSpring"));
}
