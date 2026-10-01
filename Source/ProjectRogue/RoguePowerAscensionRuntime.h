#pragma once

#include "CoreMinimal.h"

class URogueDivinity;
class ARogueEnemy;

/** A committed transformed cast. Geometry, damage and clocks are independent of VFX availability. */
struct FRogueAscensionCastSnapshot
{
    FName PowerId;
    int32 Branch=0,Parts=0,DeliveredHits=0;
    float Age=0.f,Duration=0.f,SourceDamage=0.f;
    FVector Origin=FVector::ZeroVector;
};

struct FRoguePowerAscensionRuntime
{
    // Damage/Radius use existing pre-specialization units unless bAlreadyScaled.
    bool Begin(URogueDivinity* Owner,FName PowerId,FVector Origin,FVector End,float Radius,float Damage,
        float Slow=0.f,float Bleed=0.f,bool bHex=false,ARogueEnemy* Target=nullptr,bool bAlreadyScaled=false);
    void Tick(URogueDivinity* Owner,float DeltaSeconds);
    void Reset(URogueDivinity* Owner);
    void RescaleCadence(FName Id,float Ratio)
    {if(float* Clock=PersistentClocks.Find(Id);Clock&&*Clock>0.f)*Clock*=Ratio;}
    void ApplyWorldOffset(const FVector& Offset);
    bool ContainsFootprint(FName Id,FVector Position) const;
    TArray<FRogueAscensionCastSnapshot> GetSnapshots() const;
    int32 GetDeliveredHitCount() const { return DeliveredHitCount; }
    int32 GetCommittedCastCount() const { return CommittedCastCount; }
    bool IsResolving() const { return bResolving; }

private:
    enum class EPath:uint8 { Point,Line,Arc,Spiral,Orbit,Beam,ExpandingRing,ContractingRing,Tracking };
    struct FPart
    {
        FName Key,Form;
        FVector From=FVector::ZeroVector,To=FVector::ZeroVector,Position=FVector::ZeroVector,Anchor=FVector::ZeroVector;
        float Start=0.f,Duration=.4f,Radius=30.f,DamageScale=1.f,Height=0.f,Arc=0.f,Angle=0.f;
        // Group preserves named-upgrade phases; HitGroup identifies a contact
        // phase. Thornlash paths share a phase so crossings cannot multiply it.
        int32 Group=0,HitGroup=0,RequiredHitGroup=INDEX_NONE;
        EPath Path=EPath::Point;
        bool bFollowHero=false,bLink=false,bHarmless=false,bDelivered=false,bReturn=false,bSecondary=false,bCanEcho=true;
        bool bSeek=false,bEndpointOnly=false,bLockOnRelease=false,bReleased=false;
        float SeekRange=600.f;
        TWeakObjectPtr<ARogueEnemy> Target;
        TWeakObjectPtr<ARogueEnemy> SourceTarget;
        TWeakObjectPtr<ARogueEnemy> ExcludedTarget;
    };
    struct FCast
    {
        FName Id;
        int32 Branch=0,BleedingTargets=0,DeliveredHits=0,PulseCount=0;
        FVector Origin=FVector::ZeroVector,End=FVector::ZeroVector,HeroStart=FVector::ZeroVector;
        float Age=0.f,Duration=0.f,Radius=0.f,Damage=0.f,Slow=0.f,Bleed=0.f,StatusDPS=0.f,StatusDuration=3.f;
        double StormTimeRemainder=0.0;
        bool bHex=false,bFinish=true,bAllowEcho=true;
        TWeakObjectPtr<ARogueEnemy> SourceTarget;
        TArray<FPart> Parts;
        TMap<int32,TSet<TWeakObjectPtr<ARogueEnemy>>> Hits;
        TMap<TWeakObjectPtr<ARogueEnemy>,TMap<int32,float>> StormPulseStrength;
        TSet<int32> NamedEchoGroups;
        TMap<TWeakObjectPtr<ARogueEnemy>,float> CapturedDamage;
    };
    TArray<FCast> Casts;
    TMap<FName,float> PersistentClocks;
    uint32 Sequence=0;
    int32 DeliveredHitCount=0,CommittedCastCount=0;
    bool bResolving=false;
    FCast* ActiveCast=nullptr;
    uint32 ResetGeneration=0;
    void Build(URogueDivinity* Owner,FCast& Cast,ARogueEnemy* Target);
    void Deliver(URogueDivinity* Owner,FCast& Cast,FPart& Part,FVector Before,FVector Position);
    void Finish(URogueDivinity* Owner,FCast& Cast);
    void TickPersistent(URogueDivinity* Owner,float DeltaSeconds);
    void Visual(URogueDivinity* Owner,const FCast& Cast,const FPart& Part,FVector Position,float Progress,bool bActive);
};
