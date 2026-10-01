#pragma once

#include "CoreMinimal.h"

class ARogueGameMode;

/** Immutable, origin-relative, complete terrain-safe rings sharing one motion phase. */
struct PROJECTROGUE_API FRogueShieldRingPath
{
    TArray<TArray<FVector>> Frames;
    TArray<int32> RingStarts,RingCounts;
    TArray<FVector2D> NominalRadii;
    FVector AnchorOffset=FVector::ZeroVector;
    float SecondsPerFrame=.5f;
    int32 RingForSlot(int32 Slot) const
    {
        for(int32 Ring=0;Ring<RingStarts.Num();++Ring)
            if(RingCounts.IsValidIndex(Ring)&&Slot>=RingStarts[Ring]&&Slot<RingStarts[Ring]+RingCounts[Ring])return Ring;
        return INDEX_NONE;
    }
    int32 NextSlot(int32 Slot) const
    {const int32 Ring=RingForSlot(Slot);return Ring==INDEX_NONE?Slot:RingStarts[Ring]+(Slot-RingStarts[Ring]+1)%RingCounts[Ring];}
    int32 PreviousSlot(int32 Slot) const
    {const int32 Ring=RingForSlot(Slot);return Ring==INDEX_NONE?Slot:RingStarts[Ring]+(Slot-RingStarts[Ring]+RingCounts[Ring]-1)%RingCounts[Ring];}
};

/** Two four-rank walls. Endpoints express intent; live swept steering respects cover. */
struct PROJECTROGUE_API FRogueShieldPincerPath
{
    TArray<TArray<FVector>> Frames;
    int32 Columns=0,RowsPerSide=4;
    TArray<FVector> Goals;
    FVector AnchorOffset=FVector::ZeroVector;
    float SecondsPerFrame=40.f,ReleaseAfter=60.f;
    int32 RowForSlot(int32 Slot) const {return Columns>0&&Slot>=0&&Slot<Columns*RowsPerSide*2?Slot/Columns:INDEX_NONE;}
    int32 SideForSlot(int32 Slot) const {const int32 Row=RowForSlot(Slot);return Row==INDEX_NONE?INDEX_NONE:Row/RowsPerSide;}
};

enum class ERogueEnemyFormationRole : uint8 { None, ShieldWall, ShieldRing, WallArcher, BatSpiral, HoundPack, ShieldPincer, FuneralProcession };
enum class ERogueEnemyFormationPhase : uint8 { None, Arrival, Active, Departure, Released };
enum class ERogueHoundPhase : uint8 { Approach, Orbit, Telegraph, Lunge, Recovery };

/** Each actor retains its original slot; casualties never renumber the surviving members. */
struct PROJECTROGUE_API FRogueEnemyFormationSnapshot
{
    ERogueEnemyFormationRole Role=ERogueEnemyFormationRole::None;
    ERogueEnemyFormationPhase Phase=ERogueEnemyFormationPhase::None;
    FVector Anchor=FVector::ZeroVector,SpawnAnchor=FVector::ZeroVector,Forward=FVector::ForwardVector,Target=FVector::ZeroVector;
    // Unit steering direction, independent of world origin and player displacement.
    FVector FlightDirection=FVector::ZeroVector;
    int32 GroupId=0,Slot=0,MemberCount=1;
    float InitialRadius=800.f,Radius=800.f,Angle=0.f,Age=0.f,Rotation=1.f,PhaseOffset=0.f;
    float DepartureAge=-1.f,DepartureRadius=0.f;
    // One atomic contraction per simulation tick for the entire shield ring.
    float LastMotionTime=-1.f;
    TSharedPtr<const FRogueShieldRingPath> TerrainPath;
    TSharedPtr<const FRogueShieldPincerPath> PincerPath;
    float TerrainPathAge=0.f;
    bool bActive=false;
};

namespace RogueEnemyFormations
{
    PROJECTROGUE_API float RingInitialRadius(float ViewWidth,float Aspect=16.f/9.f);
    PROJECTROGUE_API bool RingFootprintOutsideView(FVector RelativePosition,float ViewWidth,float Aspect=16.f/9.f);
    PROJECTROGUE_API float ViewAspect(const UObject* WorldContext);
    PROJECTROGUE_API float RingShoulderSpacing(float BodyRadius);
    /** Prefer 84-unit shoulders (30-unit bodies); closed movement flex reaches 100, and wider links require solid terrain. */
    PROJECTROGUE_API bool IsRingLinkSealed(const UObject* WorldContext,FVector A,FVector B,float BodyRadius);
    PROJECTROGUE_API int32 RingMemberCount(float ViewWidth,float BodyRadius=30.f,float Aspect=16.f/9.f);
    PROJECTROGUE_API int32 RingReservationCount(float ViewWidth,float BodyRadius=30.f,float Aspect=16.f/9.f);
    PROJECTROGUE_API TSharedPtr<const FRogueShieldRingPath> PlanTerrainRing(ARogueGameMode* Mode,FVector Anchor,float ViewWidth,float BodyRadius,float Aspect,int32 OpportunityId=INDEX_NONE);
    /** A pending candidate resumes on the next call; a completed rejection uses the ordinary retry cadence. */
    PROJECTROGUE_API bool IsTerrainRingPlanPending(ARogueGameMode* Mode,int32 OpportunityId=INDEX_NONE);
    /** Read-only count of unpublished complete proofs; lifecycle pruning occurs on the next planner call. */
    PROJECTROGUE_API int32 GetCachedTerrainRingPlanCount(ARogueGameMode* Mode,int32 OpportunityId=INDEX_NONE);
    PROJECTROGUE_API void CancelTerrainRingPlans(ARogueGameMode* Mode);
    PROJECTROGUE_API int32 PincerReservationCount(float ViewWidth,float BodyRadius=30.f,float Aspect=16.f/9.f);
    PROJECTROGUE_API TSharedPtr<const FRogueShieldPincerPath> PlanShieldPincer(ARogueGameMode* Mode,FVector Anchor,float ViewWidth,float BodyRadius=30.f,float Aspect=16.f/9.f);
    PROJECTROGUE_API bool IsShieldPincerPlanPending(ARogueGameMode* Mode);
    PROJECTROGUE_API void CancelShieldPincerPlans(ARogueGameMode* Mode);
    PROJECTROGUE_API float RingMinimumRadius(int32 MemberCount,float BodyRadius);
    PROJECTROGUE_API FVector TargetAt(const FRogueEnemyFormationSnapshot& Formation,float Age,float BodyRadius);
    PROJECTROGUE_API ERogueEnemyFormationPhase PhaseAt(ERogueEnemyFormationRole Role,float Age);
    PROJECTROGUE_API bool BlocksFlight(FName PropKind);
    /** Swept body collision against actual intact large shields only; immunity does not bypass it. */
    PROJECTROGUE_API FVector ResolvePlayerShieldMovement(ARogueGameMode* Mode,FVector From,FVector To,float PlayerRadius=24.f,bool bSlide=true);
    PROJECTROGUE_API FVector StopBeforeCircle(FVector From,FVector To,FVector Center,float Radius);
}
