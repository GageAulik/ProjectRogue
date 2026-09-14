#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueEnemyFormations.h"
#include "RogueEnemy.generated.h"

class ARogueGameMode;
class URogueSpriteComponent;
class ARogueWarningSigil;

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueEnemySpec
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SpriteName = TEXT("Shade");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName AnimationProfileId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float BaseHealth = 30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float MoveSpeed = 145.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float ContactDamage = 9.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float Radius = 28.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float SpriteWidth = 84.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", ClampMax="0.95")) float PhysicalResistance = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float BaseShield = 0.f;
};

UCLASS()
class PROJECTROGUE_API ARogueEnemy : public AActor
{
    GENERATED_BODY()
public:
    static constexpr float EliteShieldHalfAngle=65.f;
    static constexpr float EliteBashRange=270.f;
    static constexpr float EliteBashHalfAngle=48.f;
    static constexpr float EliteLaneHalfLength=330.f;
    static constexpr float EliteLaneHalfWidth=45.f;
    static constexpr float EliteRallyRadius=320.f;
    static constexpr int32 MinibossKind=12;
    static constexpr int32 ShieldSkeletonKind=13;
    static constexpr int32 WhirlBatKind=14;
    static constexpr float ShieldBreakStaggerDuration=.9f;
    static constexpr float AsterionChargeLength=480.f;
    static constexpr float AsterionChargeHalfWidth=62.f;
    static constexpr float AsterionStompInnerRadius=140.f;
    static constexpr float AsterionStompOuterRadius=390.f;
    ARogueEnemy();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override;
    UPROPERTY(BlueprintReadOnly) float Health = 35.f;
    UPROPERTY(BlueprintReadOnly) float MaxHealth = 35.f;
    UPROPERTY(BlueprintReadOnly) float Shield = 0.f;
    UPROPERTY(BlueprintReadOnly) float MaxShield = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 Kind = 0;
    UPROPERTY(BlueprintReadOnly) float CollisionRadius = 28.f;
    UPROPERTY(BlueprintReadOnly) float TelegraphRemaining = 0.f;
    UPROPERTY(BlueprintReadOnly) FVector TelegraphTarget = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) bool bDead = false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> ShieldSprite;
    void Initialize(int32 InKind, float DifficultyScale);
    void TakeHit(float Amount, bool bPhysical = true, float BleedDamagePerSecond = 0.f, bool bFromSummon = false,
        FName SourceId = NAME_None, FName SecondaryBleedSource = NAME_None, float SecondaryBleedDPS = 0.f, bool bCritical = false);
    void TakeHitFrom(const FVector& AttackOrigin, float Amount, bool bPhysical = true, float BleedDamagePerSecond = 0.f, bool bFromSummon = false,
        FName SourceId = NAME_None, FName SecondaryBleedSource = NAME_None, float SecondaryBleedDPS = 0.f, bool bCritical = false);
    static bool IsFlyingKind(int32 EnemyKind) { return EnemyKind==6||EnemyKind==WhirlBatKind; }
    float GetShieldRatio() const { return MaxShield>0.f?Shield/MaxShield:0.f; }
    float GetShieldBreakStaggerRemaining() const { return ShieldBreakStaggerRemaining; }
    float GetShieldMeleeRecoveryRemaining() const { return ShieldMeleeRecoveryRemaining; }
    void ConfigureFormation(ERogueEnemyFormationRole Role,FVector Anchor,FVector Forward,int32 Slot,int32 MemberCount,
        float InitialRadius=800.f,float Rotation=1.f,float PhaseOffset=0.f,int32 GroupId=0);
    FRogueEnemyFormationSnapshot GetFormationSnapshot() const { return Formation; }
    bool HasActiveFormation() const { return Formation.bActive; }
    void ReleaseFormation();
    ERogueHoundPhase GetHoundPhase() const { return HoundPhase; }
    bool IsShieldRaised() const;
    FVector GetEliteFacing() const { return EliteFacing; }
    FVector GetEliteOrigin() const { return EliteOrigin; }
    const TArray<FVector>& GetEliteLaneCenters() const { return EliteLaneCenters; }
    float GetEliteActiveRemaining() const { return EliteActiveRemaining; }
    float GetEliteRecoveryRemaining() const { return EliteRecoveryRemaining; }
    FString GetEliteAttackName() const;
    bool IsRallied() const;
    void ApplySlow(float Fraction, float Duration);
    float GetSlowFraction() const { return SlowFraction; }
    float GetSlowRemaining() const { return SlowRemaining; }
    void ApplyHex(float Duration, float Vulnerability = .2f);
    bool IsBleeding() const { return BleedRemaining > 0.f || BleedPerSecond > 0.f; }
    bool IsHexed() const { return HexRemaining > 0.f; }
    static bool IsEliteKind(int32 EnemyKind) { return EnemyKind == 4 || EnemyKind == 10 || EnemyKind == 11 || EnemyKind == MinibossKind; }
    static bool IsMajorBossKind(int32 EnemyKind) { return EnemyKind == 5 || EnemyKind == MinibossKind; }
    bool HasCommittedAttack() const { return TelegraphRemaining>0.f || ChargeRemaining>0.f || EliteActiveRemaining>0.f || MinibossActiveRemaining>0.f; }
    int32 GetMinibossAttackId() const { return MinibossAttack; }
    FVector GetMinibossOrigin() const { return MinibossOrigin; }
    FVector GetMinibossAim() const { return MinibossAim; }
    float GetMinibossActiveRemaining() const { return MinibossActiveRemaining; }
    float GetMinibossRecoveryRemaining() const { return MinibossRecoveryRemaining; }
    float GetMinibossWaveRadius() const { return MinibossWaveRadius; }
    float GetMinibossPreviousWaveRadius() const { return MinibossPreviousWaveRadius; }
    uint32 GetWarningCastSerial() const { return WarningCastSerial; }
    float GetWarningActiveRemaining() const { return FMath::Max3(ChargeRemaining,EliteActiveRemaining,MinibossActiveRemaining); }
    FString GetMinibossAttackName() const;
    static bool PointInCone(const FVector& Origin, const FVector& Direction, const FVector& Point, float Range, float HalfAngleDegrees);
    int32 GetWardenPhase() const { return WardenPhase; }
    FString GetWardenAttackName() const;
    float GetWardenRecoveryRemaining() const { return WardenRecoveryRemaining; }
    int32 GetWardenAttackId() const { return WardenAttack; }
    const TArray<FVector>& GetWardenSeals() const { return WardenSeals; }
    FVector GetWardenOrigin() const { return WardenOrigin; }
    FVector GetWardenAim() const { return WardenAim; }
    FVector GetWardenPassagePoint() const { return WardenPassagePoint; }
    int32 GetWardenVolleyIndex() const { return WardenVolleyIndex; }
    void CancelSpecialAttack(bool bSuccessfulRelease=false);
    bool CanRelocateForPursuit() const;
    bool RelocateForPursuit(const FVector& Position);
    bool DefeatByOdynLightning();
private:
    friend class URogueSanctuaryAuditSubsystem;
    friend class FRogueWeaponsAndEnemiesTest;
    friend class FRogueAnimationTest;
    friend class FRogueCasterAndRelicsTest;
    friend class FRogueChainsAndSummonsTest;
    friend class FRogueEncounterCombatTest;
    friend class FRogueWardenPatternsTest;
    friend class URogueWardenAudit;
    friend class URogueLightingValidationSubsystem;
    friend class FRogueRunDamageAttributionTest;
    friend class FRoguePursuitTest;
    friend class FRogueEnemyReactionTest;
    friend class FRogueEliteTacticsTest;
    friend class FRogueMinibossTest;
    friend class FRogueWarningCastTest;
    friend class FRogueShieldFormationTest;
    friend class FRogueFormationMotionTest;
    friend class FRogueFlyingContactTest;
    friend class FRogueArcherSpawnGateTest;
    friend class FRogueArcherCommanderGateTest;
    friend class URogueFormationAudit;
    friend class FRogueHoundBehaviorTest;
    friend class FRogueShieldMeleeTest;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    float MoveSpeed = 110.f;
    float ContactDamage = 9.f;
    float PhysicalResistance = 0.f;
    float ShieldBreakStaggerRemaining=0.f;
    FVector ShieldBreakRetreatDirection=FVector::ZeroVector;
    float ShieldMeleeRecoveryRemaining=0.f;
    int32 ShieldVisualStage=INDEX_NONE;
    FRogueEnemyFormationSnapshot Formation;
    ERogueHoundPhase HoundPhase=ERogueHoundPhase::Approach;
    float HoundOrbitAge=0.f,HoundOrbitAngle=0.f,HoundRecoveryRemaining=0.f;
    bool bOwnsMovementThisTick=false;
    float ContactCountdown = 0.f;
    float AttackCountdown = 2.f;
    float SlowRemaining = 0.f;
    float SlowFraction = 0.f;
    float BleedRemaining = 0.f;
    float BleedPerSecond = 0.f;
    FName BleedSourceId;
    FName BleedSecondarySourceId;
    float BleedSecondaryFraction = 0.f;
    float BleedTickCountdown = 0.5f;
    float HitFlashRemaining = 0.f;
    float HexRemaining = 0.f;
    float HexDamageBonus = 0.f;
    bool bLastHitFromSummon = false;
    bool bBleedFromSummon = false;
    float DeathRemaining = 0.f;
    float ChargeRemaining = 0.f;
    FVector ChargeDirection = FVector::ZeroVector;
    FLinearColor BaseTint = FLinearColor::White;
    int32 BossPattern = 0;
    int32 WardenPhase = 1;
    int32 WardenAttack = 0;
    float WardenRecoveryRemaining = 0.f;
    FVector WardenOrigin = FVector::ZeroVector;
    FVector WardenAim = FVector::ForwardVector;
    FVector WardenPassagePoint = FVector::ZeroVector;
    FVector WardenPassageAim = FVector::ForwardVector;
    int32 WardenVolleyIndex=0;
    bool bWardenNextVolleyPending=false;
    float WardenVolleySpeed=340.f;
    TArray<FVector> WardenVolleyDirections;
    TArray<TWeakObjectPtr<AActor>> WardenProjectiles;
    TArray<FVector> WardenSeals;
    TArray<TWeakObjectPtr<AActor>> AttackWarnings;
    uint32 WarningCastSerial=0;
    float WarningCastDuration=0.f;
    FVector EliteFacing = FVector::ForwardVector;
    FVector EliteOrigin = FVector::ZeroVector;
    TArray<FVector> EliteLaneCenters;
    float EliteActiveRemaining = 0.f;
    float EliteRecoveryRemaining = 0.f;
    float ElitePulseRemaining = 0.f;
    float RallyRemaining = 0.f;
    TWeakObjectPtr<ARogueEnemy> RallySource;
    int32 CommanderReinforcements = 0;
    int32 MinibossAttack=0;
    int32 MinibossPattern=0;
    float MinibossActiveRemaining=0.f;
    float MinibossRecoveryRemaining=0.f;
    float MinibossWaveRadius=0.f;
    float MinibossPreviousWaveRadius=0.f;
    FVector MinibossOrigin=FVector::ZeroVector;
    FVector MinibossAim=FVector::ForwardVector;
    TSet<TWeakObjectPtr<AActor>> MinibossHitVictims;
    TArray<FVector> MinibossApproachRoute;
    FVector MinibossApproachGoal=FVector::ZeroVector;
    float MinibossApproachRepathRemaining=0.f;
    void ResetMinibossApproach();
    void TickMinibossApproach(float DeltaSeconds);
    void TickMinibossAttack(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection);
    void BeginMinibossWarning();
    void ReleaseMinibossAttack();
    void FinishMinibossAttack();
    void TickEliteAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection);
    void ReleaseEliteAttack();
    void PulseEliteEffect();
    void TickWardenAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection);
    void BeginWardenWarning(int32 Attack, const FVector& ToHero);
    void ReleaseWardenAttack();
    void PrepareWardenVolley();
    void AddWarning(const FVector& Location, float Radius, float Duration, FLinearColor Color=FLinearColor(1.f,.25f,.06f));
    void AddConeWarning(FVector Origin,FVector Facing,float Radius,float HalfAngle,float Duration,FLinearColor Color);
    void AddLaneWarning(FVector Start,FVector End,float HalfWidth,float Duration,FLinearColor Color,bool bRoundedEnds=false);
    void AddRingWarning(FVector Center,float InnerRadius,float OuterRadius,float Duration,FLinearColor Color);
    void AddProjectileWarning(FVector Direction,float Duration,FLinearColor Color,float PreviewLength=650.f);
    void BeginWarningCast();
    void TrackWarning(ARogueWarningSigil* Warning);
    void CompleteWarningCast(bool bPersistent=false);
    FName DamageSource(const TCHAR* Attack) const;
    void Die();
    void FireOrb(const FVector& Direction, float Speed = 330.f, FName Appearance = TEXT("Orb"), FName SourceId = NAME_None);
    void TickSpecialAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection);
    bool TickFormationMovement(float DeltaSeconds,FVector& MoveDirection);
    void TickHoundBehavior(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection);
    void TickShieldMelee(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection);
    FVector ResolveEnemyMovement(FVector From,FVector To) const;
    void ApplyDamageToPools(float Amount,FName SourceId,bool bCritical=false,FName SecondarySource=NAME_None,float SecondaryFraction=0.f);
    void BreakShield();
    void UpdateShieldVisual();
};
