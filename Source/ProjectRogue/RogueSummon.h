#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueCombatTypes.h"
#include "RogueSummon.generated.h"

class URogueSpriteComponent;
class ARogueEnemy;
class ARogueGameMode;
class URogueArtSpriteComponent;

/** An ally never enters the enemy reward path. Inactive bodies return to their director's pool. */
UCLASS()
class PROJECTROGUE_API ARogueSummon : public AActor
{
    GENERATED_BODY()
public:
    ARogueSummon();
    virtual void Tick(float DeltaSeconds) override;
    virtual void ApplyWorldOffset(const FVector& Offset,bool bWorldShift) override;
    void Activate(const FRogueSummonRequest& Request, ARogueGameMode* InMode, int32 FormationIndex);
    void Deactivate();
    void RefreshStats(const FRogueSummonRequest& Request);
    const FRogueSummonRequest& GetBaseRequest() const { return BaseSpec; }
    void ReceiveDamage(float Damage);
    void Heal(float Amount);
    bool IsActive() const { return bActive; }
    bool IsAvailable() const { return !bActive && !bDying; }
    FName GetSourceId() const { return Spec.SourceId; }
    ERogueSummonKind GetKind() const { return Spec.Kind; }
    bool IsPackLeader() const { return bPackLeader; }
    bool IsPackwardenBound() const { return bPackwardenBound; }
    void SetPackLeader(bool bLeader);
    float GetCollisionRadius() const { return 20.f; }
    float GetRemainingLifetime() const { return Remaining; }
    float GetFullDuration() const { return Spec.Duration; }
    int32 GetRegroupCount() const { return RegroupCount; }
    int32 GetRoutePointCount() const { return Route.Num(); }
    float GetAttackDamage() const { return Spec.Damage; }
    UPROPERTY(BlueprintReadOnly) float Health = 0.f;
    UPROPERTY(BlueprintReadOnly) float MaxHealth = 0.f;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> BondMark;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> AscensionSprite;
    int32 GetAscensionBranch() const;
    int32 GetAscensionAttackCount() const { return AscensionAttackCount; }
    float GetAscensionAttackAge() const { return AscensionAge; }
private:
    friend class FRogueCombatTextHealingTest;
    friend class FRogueChainsAndSummonsTest;
    friend class FRogueSummonNavigationTest;
    friend class FRogueEliteTacticsTest;
    friend class FRogueSummonReleaseLifecycleTest;
    friend class FRogueGroundEvolutionTest;
    friend class FRogueAscensionCompanionTest;
    friend class FRogueHoundAscensionRecoveryTest;
    friend class FRogueOverdriveCompanionTest;
    friend class FRogueFullAuditFastSummonEchoTest;
    friend class FRogueFullAuditEchoLifecycleTest;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    FRogueSummonRequest Spec;
    FRogueSummonRequest BaseSpec;
    FRogueSummonRequest EffectiveRequest(const FRogueSummonRequest& Request) const;
    TWeakObjectPtr<ARogueEnemy> Target;
    int32 SlotIndex = 0;
    float Remaining = 0.f;
    float DeathRemaining = 0.f;
    float AttackRemaining = 0.f;
    float WindupRemaining = 0.f;
    bool bActive = false;
    bool bDying = false;
    bool bPackLeader = false;
    bool bPackwardenBound = false;
    bool bVisualLeader = false;
    int32 EvolutionAttackCount=0;
    struct FAttackEcho
    {
        TWeakObjectPtr<ARogueEnemy> Target;
        FVector Origin=FVector::ZeroVector,Aim=FVector::ForwardVector;
        float Remaining=.2f,Damage=0.f;
        FRogueSummonRequest AttackSpec;
    };
    TArray<FAttackEcho> AttackEchoes;
    bool HasEvolution(const TCHAR* Key) const;
    void QueueAttackEcho(ARogueEnemy* Enemy,const FVector& Aim,float Damage);
    void ReleaseAttackEcho(const FAttackEcho& Echo);
    void TickEvolutionEcho(float DeltaSeconds);
    void TickCombatStep(float DeltaSeconds);
    void RefreshWolfPresentation();
    TArray<FVector> Route;
    FVector RouteGoal = FVector::ZeroVector;
    FVector AttackAim = FVector::ForwardVector;
    TWeakObjectPtr<ARogueEnemy> UnreachableTarget;
    float TargetRemaining=0.f,RouteRemaining=0.f,StuckRemaining=0.f,RegroupRemaining=0.f,RejectRemaining=0.f;
    int32 RegroupCount=0;
    void BeginDeath();
    ARogueEnemy* AcquireTarget() const;
    void ReleaseAttack();
    bool TryRegroup(const FVector& Home);
    FVector GroundGoal(const FVector& Goal,float DeltaSeconds);
    bool ReleaseAscensionAttack();
    bool TickAscension(float Dt);
    void UpdateAscensionPresentation(float Dt);
    void SynchronizeAscensionNavigation();
    void ClearAscension();
    void ClearAscensionVisuals();
    FName AscensionVisualKey(int32 Index) const;
    void ApplyAscensionHit(ARogueEnemy* Enemy,FVector Origin,float Damage,bool bSecondary=false);
    void SweepAscension(FVector Start,FVector End,float Radius,float Damage,int32 Piece=0);
    float AscensionCoverage() const;
    float AscensionDamage() const;
    float AscensionRange() const;
    int32 AscensionAttackCount=0,AscensionPhase=0,AscensionBranch=0,KnownAscensionBranch=0;
    float AscensionAge=0.f,AscensionDuration=0.f,AscensionAnimationAge=0.f,AscensionCapturedDamage=0.f;
    FRogueStatusPayload AscensionCapturedStatus;
    FVector AscensionOrigin=FVector::ZeroVector,AscensionDestination=FVector::ZeroVector,AscensionPrevious=FVector::ZeroVector;
    FVector AscensionVisualPrevious=FVector::ZeroVector;
    TSet<TWeakObjectPtr<ARogueEnemy>> AscensionHits;
    TMap<int32,TSet<TWeakObjectPtr<ARogueEnemy>>> AscensionPieceHits;
    TArray<FVector> AscensionTargets;
    TArray<FVector> AscensionPiecePositions;
    TArray<TWeakObjectPtr<ARogueEnemy>> AscensionTargetActors;
    TWeakObjectPtr<ARogueEnemy> AscensionPrey;
    struct FAscensionEcho { TWeakObjectPtr<ARogueEnemy> Target; FVector Origin; float Damage=0.f,Remaining=.2f; };
    TArray<FAscensionEcho> AscensionEchoes;
};
