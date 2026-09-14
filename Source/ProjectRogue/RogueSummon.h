#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueCombatTypes.h"
#include "RogueSummon.generated.h"

class URogueSpriteComponent;
class ARogueEnemy;
class ARogueGameMode;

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
private:
    friend class FRogueCombatTextHealingTest;
    friend class FRogueChainsAndSummonsTest;
    friend class FRogueSummonNavigationTest;
    friend class FRogueEliteTacticsTest;
    friend class FRogueSummonReleaseLifecycleTest;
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
};
