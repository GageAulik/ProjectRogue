#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueEnemyFormations.h"
#include "RogueDamage.h"
#include "RogueCausewayCombat.h"
#include "RogueEnemy.generated.h"

class ARogueGameMode;
class URogueSpriteComponent;
class ARogueWarningSigil;
class URogueArtSpriteComponent;
class UMeshComponent;

// Run-local variants retain their ordinary enemy kind and reward identity.
enum class ERogueDunesLateVariant : uint8 { None, ArmoredVanguard, VeteranSpellcaster };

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
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRogueDamageTypeValues TypeResistances;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float BaseShield = 0.f;
};

UCLASS()
class PROJECTROGUE_API ARogueEnemy : public AActor
{
    GENERATED_BODY()
    friend class FRogueAscensionBalanceTest;
    friend class FRogueEvolutionMaxDamageAuditTest;
    friend class FRogueBossHealthBalanceTest;
    friend class FRogueBossBalanceAuditTest;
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
    // Append-only identities: existing saved/report enemy kinds retain their numbers.
    static constexpr int32 DuneHopliteKind=15;
    static constexpr int32 SandScorpionKind=16;
    static constexpr int32 EmberLamiaKind=17;
    static constexpr int32 BronzeSentinelKind=18;
    static constexpr int32 SandboundShadeKind=19;
    static constexpr int32 SpearCommanderKind=20;
    static constexpr int32 ScorpionMinibossKind=21;
    static constexpr int32 EliteLamiaKind=22;
    static constexpr int32 BronzeGuardianKind=23;
    static constexpr int32 TalosKind=24;
    static constexpr int32 OathboundHopliteKind=25;
    static constexpr int32 SepulchralArbalistKind=26;
    static constexpr int32 WingedKeresKind=27;
    static constexpr int32 MourningIdolKind=28;
    static constexpr int32 ChainBearerKind=29;
    static constexpr int32 FuneraryColossusKind=30;
    static constexpr int32 GorgonSeerKind=31;
    static constexpr int32 PhalanxMarshalKind=32;
    static constexpr int32 GraveCantorKind=33;
    static constexpr int32 ErinysExecutionerKind=34;
    static constexpr int32 GatebreakerTitanKind=35;
    static constexpr int32 EclipseHierophantKind=36;
    static constexpr int32 OathbreakerCaptainKind=37;
    static constexpr int32 FuneralCharioteerKind=38;
    static constexpr int32 GorgonOracleKind=39;
    static constexpr int32 CerberanGatekeeperKind=40;
    static constexpr int32 AeacusKind=41;
    static bool IsDunesKind(int32 EnemyKind) {return EnemyKind>=DuneHopliteKind&&EnemyKind<=TalosKind;}
    static bool IsCausewayKind(int32 EnemyKind) {return EnemyKind>=OathboundHopliteKind&&EnemyKind<=AeacusKind;}
    static constexpr float ShieldBreakStaggerDuration=.9f;
    static constexpr float AsterionChargeLength=480.f;
    static constexpr float AsterionChargeHalfWidth=62.f;
    static constexpr float AsterionStompInnerRadius=140.f;
    static constexpr float AsterionStompOuterRadius=390.f;
    static constexpr float HoundEngagementRange=430.f;
    static constexpr float HoundOrbitDuration=1.8f;
    ARogueEnemy();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override;
    UPROPERTY(BlueprintReadOnly) float Health = 35.f;
    UPROPERTY(BlueprintReadOnly) float MaxHealth = 35.f;
    // Float presentation pools retain their existing Blueprint/UI interface.
    // Talos/Aeacus preserve sub-ULP damage in a bounded signed rounding remainder.
    double GetPreciseHealth() const
    {
        return (Kind==TalosKind||Kind==AeacusKind)&&Health==HealthRoundingSnapshot&&MaxHealth==HealthRoundingMaxSnapshot?
            double(Health)-HealthRoundingRemainder:double(Health);
    }
    UPROPERTY(BlueprintReadOnly) float Shield = 0.f;
    UPROPERTY(BlueprintReadOnly) float MaxShield = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 Kind = 0;
    UPROPERTY(BlueprintReadOnly) float CollisionRadius = 28.f;
    UPROPERTY(BlueprintReadOnly) float TelegraphRemaining = 0.f;
    UPROPERTY(BlueprintReadOnly) FVector TelegraphTarget = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) bool bDead = false;
    // Ambient enemies requested during Final Surge keep their reduced-XP identity
    // even if they survive past the Warden deadline.
    bool bFinalSurgeSpawn = false;
    // Finite local objective defenders retain their identity through retreat/rebase.
    bool bDivineSparkGuard = false;
    FVector DivineSparkGuardHome=FVector::ZeroVector;
    bool bDivineSparkReturningHome=false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> ShieldSprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> DunesArt;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> CausewayArt;
    UPROPERTY(Transient) TArray<TObjectPtr<URogueArtSpriteComponent>> DunesColumns;
    // The visible body can change independently of the enemy's stable kind.
    const UMeshComponent* GetVisibleBodyComponent() const;
    float GetVisibleBodyStandingWidth() const;
    bool GetVisibleBodyOverheadAnchor(FVector& Top) const;
    void Initialize(int32 InKind, float DifficultyScale);
    bool ConfigureDunesLateVariant(ERogueDunesLateVariant Variant);
    ERogueDunesLateVariant GetDunesLateVariant() const { return DunesLateVariant; }
    void TakeTypedHit(const FRogueDamageHit& Hit);
    void TakeTypedHitFrom(const FVector& AttackOrigin,const FRogueDamageHit& Hit);
    void ApplyStatus(const FRogueStatusPayload& Payload,FName SourceId,bool bFromSummon=false);
    float GetStatusRemaining(ERogueStatusEffect Effect) const;
    float GetResistance(ERogueDamageType Type) const;
    void TakeHit(float Amount, bool bPhysical = true, float BleedDamagePerSecond = 0.f, bool bFromSummon = false,
        FName SourceId = NAME_None, FName SecondaryBleedSource = NAME_None, float SecondaryBleedDPS = 0.f, bool bCritical = false);
    void TakeHitFrom(const FVector& AttackOrigin, float Amount, bool bPhysical = true, float BleedDamagePerSecond = 0.f, bool bFromSummon = false,
        FName SourceId = NAME_None, FName SecondaryBleedSource = NAME_None, float SecondaryBleedDPS = 0.f, bool bCritical = false);
    static bool IsFlyingKind(int32 EnemyKind) { return EnemyKind==6||EnemyKind==WhirlBatKind||EnemyKind==WingedKeresKind; }
    float GetShieldRatio() const { return MaxShield>0.f?Shield/MaxShield:0.f; }
    float GetShieldBreakStaggerRemaining() const { return ShieldBreakStaggerRemaining; }
    float GetShieldMeleeRecoveryRemaining() const { return ShieldMeleeRecoveryRemaining; }
    /** 0 idle, 2 immediate impact, 3 follow-through; contact has no windup. */
    int32 GetCloseMeleePhase() const;
    int32 GetCloseMeleeVisualPhase() const;
    float GetCloseMeleeProgress() const;
    float GetCloseMeleeRange() const;
    float GetCloseMeleeHalfAngle() const {return 70.f;}
    void ConfigureFormation(ERogueEnemyFormationRole Role,FVector Anchor,FVector Forward,int32 Slot,int32 MemberCount,
        float InitialRadius=800.f,float Rotation=1.f,float PhaseOffset=0.f,int32 GroupId=0);
    FRogueEnemyFormationSnapshot GetFormationSnapshot() const { return Formation; }
    void SetTerrainRingPath(TSharedPtr<const FRogueShieldRingPath> Path);
    void SetShieldPincerPath(TSharedPtr<const FRogueShieldPincerPath> Path);
    bool HasActiveFormation() const { return Formation.bActive; }
    bool IsFuneralProcessionMember() const { return Kind==OathboundHopliteKind&&Formation.bActive&&Formation.Role==ERogueEnemyFormationRole::FuneralProcession&&!bDead&&!IsActorBeingDestroyed(); }
    bool BlocksPlayerMovement() const { return !bDead&&!IsActorBeingDestroyed()&&(Kind==ShieldSkeletonKind&&Shield>0.f||IsFuneralProcessionMember()); }
    bool IsIntactShieldRingMember() const { return Kind==ShieldSkeletonKind&&Shield>0.f&&!bDead&&!IsActorBeingDestroyed()&&Formation.bActive&&Formation.Role==ERogueEnemyFormationRole::ShieldRing; }
    bool IsIntactShieldPincerMember() const { return BlocksPlayerMovement()&&Formation.bActive&&Formation.Role==ERogueEnemyFormationRole::ShieldPincer; }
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
    float GetMovementSlow() const { return FMath::Max(SlowFraction*(IsMajorBossKind(Kind)?.5f:1.f),Frost.Remaining>0.f?Frost.Magnitude:0.f); }
    void ApplyHex(float Duration, float Vulnerability = .2f);
    bool IsBleeding() const { return BleedRemaining > 0.f || BleedPerSecond > 0.f; }
    bool IsHexed() const { return HexRemaining > 0.f; }
    static bool IsEliteKind(int32 EnemyKind) { return EnemyKind == 4 || EnemyKind == 10 || EnemyKind == 11 || EnemyKind == MinibossKind || (EnemyKind>=SpearCommanderKind&&EnemyKind<=BronzeGuardianKind) || (EnemyKind>=OathbreakerCaptainKind&&EnemyKind<=CerberanGatekeeperKind); }
    static bool IsMajorBossKind(int32 EnemyKind) { return EnemyKind == 5 || EnemyKind == MinibossKind || EnemyKind==ScorpionMinibossKind || EnemyKind==TalosKind || EnemyKind==AeacusKind; }
    bool HasCommittedAttack() const { return TelegraphRemaining>0.f || ChargeRemaining>0.f || EliteActiveRemaining>0.f || MinibossActiveRemaining>0.f || DunesActiveRemaining>0.f || CausewayActiveRemaining>0.f; }
    int32 GetCausewayPhase() const {return CausewayPhase;}
    int32 GetCausewayAttackId() const {return CausewayAttack;}
    int32 GetCausewayAttackStep() const {return CausewayStep;}
    int32 GetCausewayVisualPose() const;
    FName GetCausewayArtName() const {return CausewayConstructRole==1?FName(TEXT("CausewayBell")):CausewayConstructRole==2?FName(TEXT("MemorialBrazier")):RogueCausewayCombat::Name(Kind);}
    FString GetCausewayAttackName() const;
    float GetCausewayRecoveryRemaining() const {return CausewayRecoveryRemaining;}
    float GetCausewayPhaseDamageFloor() const;
    bool IsCausewayGuardRaised() const;
    float GetCausewayArmorMultiplier(const FVector& AttackOrigin) const;
    bool HasCausewayCoordinatedGuard() const;
    bool IsCausewayConstruct() const {return CausewayConstructRole!=0;}
    bool IsCausewayRooted() const {return IsCausewayConstruct()||Kind==MourningIdolKind&&(TelegraphRemaining>0.f||CausewayActiveRemaining>0.f||CausewayRecoveryRemaining>0.f);}
    bool IsCausewayResurrected() const {return bCausewayResurrected;}
    bool HasCausewayRewards() const {return !IsCausewayConstruct()&&!bCausewayResurrected&&!bCausewaySummoned;}
    float GetCausewayGazeExposure() const;
    bool HasCausewayTether() const;
    bool IsCausewaySummoned() const {return bCausewaySummoned;}
    const TArray<FRogueCausewayFootprint>& GetCausewayFootprints() const {return CausewayFootprints;}
    bool CausewayContainsPoint(const FVector& Point) const;
#if WITH_DEV_AUTOMATION_TESTS
    bool DebugBeginCausewayAttack(int32 Attack,int32 Phase=0);
#endif
    float GetDunesPhaseDamageFloor() const;
    int32 GetDunesVisualPose() const;
    FVector2D GetDunesArtDimensions() const {return DunesArtSize;}
    float GetDunesStandingWidth() const;
    int32 GetDunesPhase() const {return DunesPhase;}
    int32 GetDunesAttackId() const {return DunesAttack;}
    FString GetDunesAttackName() const;
    float GetDunesRecoveryRemaining() const {return DunesRecoveryRemaining;}
    bool IsDunesCoreExposed() const {return Kind==TalosKind&&DunesRecoveryRemaining>0.f&&DunesPattern>0;}
    int32 GetMinibossAttackId() const { return MinibossAttack; }
    FVector GetMinibossOrigin() const { return MinibossOrigin; }
    FVector GetMinibossAim() const { return MinibossAim; }
    float GetMinibossActiveRemaining() const { return MinibossActiveRemaining; }
    float GetMinibossRecoveryRemaining() const { return MinibossRecoveryRemaining; }
    float GetMinibossWaveRadius() const { return MinibossWaveRadius; }
    float GetMinibossPreviousWaveRadius() const { return MinibossPreviousWaveRadius; }
    uint32 GetWarningCastSerial() const { return WarningCastSerial; }
    float GetWarningActiveRemaining() const { return FMath::Max(FMath::Max3(ChargeRemaining,EliteActiveRemaining,MinibossActiveRemaining),FMath::Max(DunesActiveRemaining,CausewayActiveRemaining)); }
    FString GetMinibossAttackName() const;
    static bool PointInCone(const FVector& Origin, const FVector& Direction, const FVector& Point, float Range, float HalfAngleDegrees);
    int32 GetWardenPhase() const { return WardenPhase; }
    bool HasCompletedWardenPhasePattern() const { return bWardenPhasePatternComplete; }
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
    // Only a previously warned charge/lunge can strike along a movement path.
    void TryContactHeroAlongMovement(const FVector& From,const FVector& To);
    bool DefeatByOdynLightning();
private:
    friend class FRogueCausewayCombatTest;
    friend class FRogueCausewayLifecycleTest;
    friend class FRogueCausewayRolesTest;
    friend class URogueCausewayVisualAudit;
    friend class FRogueFormationBlockerCacheTest;
    FDelegateHandle SeparationTransformHandle;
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
    friend class FRogueShieldPincerTest;
    friend class URogueShieldPincerVisualAudit;
    friend class FRogueFormationMotionTest;
    friend class FRogueShieldBlockingTest;
    friend class FRogueFlyingContactTest;
    friend class FRogueArcherSpawnGateTest;
    friend class FRogueArcherCommanderGateTest;
    friend class URogueFormationAudit;
    friend class FRogueHoundBehaviorTest;
    friend class FRogueShieldMeleeTest;
    friend class FRogueTypedDamageTest;
    friend class FRogueWeaponUpgradeDamageTest;
    friend class FRogueHeroContactSweepTest;
    friend class FRogueWardenPhaseMinimumTest;
    friend class FRogueObolMagnetVictoryTest;
    friend class FRogueVictoryCollectionTest;
    friend class FRogueEncounterLifecycleTest;
    friend class FRogueOdynLightningTest;
    friend class FRogueCasterProjectileArtTest;
    friend class URogueCasterProjectileVisualAudit;
    friend class FRogueDunesCombatTest;
    friend class FRogueDunesMotionLifecycleTest;
    friend class URogueDunesVisualAudit;
    friend class FRogueDunesWarningsTest;
    friend class FRogueDunesBoltTest;
    friend class FRogueEnemyCloseMeleeTest;
    friend class FRogueProjectilePersistenceTest;
    friend class FRogueDunesLateVariantTest;
    friend class URogueDunesLateAudit;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    double HealthRoundingRemainder=0.;
    float HealthRoundingSnapshot=35.f,HealthRoundingMaxSnapshot=35.f;
    float MoveSpeed = 110.f;
    float ContactDamage = 9.f;
    float PhysicalResistance = 0.f;
    FRogueDamageTypeValues TypeResistances;
    struct FActiveStatus
    {
        float Remaining=0.f,Magnitude=0.f,DPS=0.f;
        FName SourceId;
        bool bFromSummon=false;
    };
    // Fixed-size effects: no unbounded per-source stacks or recursive proc chains.
    FActiveStatus Burning,Electrified,Frost,Decay;
    void TickStatuses(float DeltaSeconds);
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
    float CloseMeleeImpactRemaining=0.f,CloseMeleeRecoveryRemaining=0.f,CloseMeleeCooldownRemaining=0.f;
    bool bCloseMeleeOwnsVisual=false;
    FVector CloseMeleeOrigin=FVector::ZeroVector,CloseMeleeAim=FVector::ForwardVector;
    bool TickCloseMelee(float DeltaSeconds,FVector& MoveDirection);
    bool CloseMeleeContains(const FVector& Point) const;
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
    bool bWardenPhasePatternComplete = false;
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
    void Die(bool bSuppressGameplayKillEffects = false);
    void FireOrb(const FVector& Direction, float Speed = 330.f, FName Appearance = TEXT("Orb"), FName SourceId = NAME_None);
    void TickSpecialAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection);
    bool TickFormationMovement(float DeltaSeconds,FVector& MoveDirection);
    void TickShieldRingMovement(float DeltaSeconds);
    void TickShieldPincerMovement(float DeltaSeconds);
    void TickHoundBehavior(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection);
    void TickShieldMelee(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection);
    FVector ResolveEnemyMovement(FVector From,FVector To) const;
    bool CanDealBodyContact() const;
    void TryContactHeroAt(const FVector& EnemyPosition,const FVector& HeroFrom,const FVector& HeroTo);
    void ApplyDamageToPools(float Amount,FName SourceId,bool bCritical=false,FName SecondarySource=NAME_None,float SecondaryFraction=0.f,
        ERogueDamageType Type=ERogueDamageType::Physical,ERogueDamageDelivery Delivery=ERogueDamageDelivery::None);
    void BreakShield();
    void UpdateShieldVisual();
    struct FDunesFootprint
    {
        FVector A=FVector::ZeroVector,B=FVector::ZeroVector;
        float Radius=0.f,HalfAngle=0.f;
        uint8 Shape=0; // circle, lane, cone; warnings and damage share these exact bounds.
    };
    TArray<FDunesFootprint> DunesFootprints;
    TArray<FVector> DunesShotDirections;
    TArray<TWeakObjectPtr<AActor>> DunesProjectiles;
    TSet<TWeakObjectPtr<AActor>> DunesHitVictims;
    int32 DunesPhase=1,DunesPattern=0,DunesAttack=0,DunesStep=0,DunesStepCount=1;
    float DunesActiveRemaining=0.f,DunesRecoveryRemaining=0.f,DunesVisualAge=0.f,DunesWindup=1.f;
    float DunesDeathAge=0.f;
    FVector DunesPreviousVisualLocation=FVector::ZeroVector;
    FVector DunesOrigin=FVector::ZeroVector,DunesAim=FVector::ForwardVector,DunesEnd=FVector::ZeroVector;
    FVector2D DunesArtSize=FVector2D(100,100);
    FName DunesArtName;
    ERogueDunesLateVariant DunesLateVariant=ERogueDunesLateVariant::None;
    int32 LastDunesArtPose=INDEX_NONE;
    TArray<FVector2D> DunesColumnSizes;
    TArray<int32> DunesColumnLanes;
    TArray<FVector2D> DunesColumnSpans;
    bool bDunesPhasePatternComplete=false,bDunesMoving=false;
    bool bDunesCharge=false,bDunesProjectileCast=false,bDunesHasArt=false;
    void InitializeDunes();
    float GetDunesVolleyBend(int32 Shot) const;
    float GetDunesVolleyAngle(int32 Shot,int32 Count) const;
    void TickDunesAttack(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection);
    void BeginDunesWarning(bool bContinue=false);
    void ReleaseDunesAttack();
    void FinishDunesAttack();
    void CancelDunesAttack();
    void UpdateDunesArt(float DeltaSeconds);
    bool DunesContainsPoint(const FVector& Point) const;
    void DamageDunesVictims();
    FVector ClipDunesLane(FVector Start,FVector End,float Radius) const;
    TArray<FRogueCausewayFootprint> CausewayFootprints;
    TArray<FRogueCausewayShot> CausewayShots;
    TArray<FVector> CausewaySummonPoints;
    TArray<TWeakObjectPtr<ARogueEnemy>> CausewayAdds;
    TArray<TWeakObjectPtr<ARogueEnemy>> CausewayConstructs;
    TWeakObjectPtr<ARogueEnemy> CausewayConstructOwner;
    TWeakObjectPtr<ARogueEnemy> CausewayTetherAnchor;
    TMap<TWeakObjectPtr<AActor>,float> CausewayGazeExposure;
    TSet<TWeakObjectPtr<AActor>> CausewayHitVictims;
    FVector CausewayOrigin=FVector::ZeroVector,CausewayAim=FVector::ForwardVector,CausewayEnd=FVector::ZeroVector;
    FVector CausewayPreviousVisualLocation=FVector::ZeroVector;
    FVector2D CausewayArtSize=FVector2D::ZeroVector;
    float CausewayWindup=1.f,CausewayActiveRemaining=0.f,CausewayActiveDuration=.25f,CausewayRecoveryRemaining=0.f;
    float CausewayVisualAge=0.f,CausewayDeathAge=0.f,CausewayDifficulty=1.f,CausewayDamageScale=1.f,CausewaySlow=0.f;
    float CausewayConstructLife=0.f;
    float CausewayTetherVisualCountdown=0.f;
    int32 CausewayConstructRole=0,CausewayResurrectionKind=INDEX_NONE;
    int32 CausewayPhase=1,CausewayPattern=0,CausewayAttack=0,CausewayStep=0,CausewayStepCount=1,CausewaySummonCount=0,LastCausewayPose=INDEX_NONE;
    bool bCausewayCharge=false,bCausewayPhaseComplete=false,bCausewayMoving=false,bCausewayHasArt=false,bCausewaySummoned=false;
    bool bCausewayResurrected=false,bCausewayResurrectionUsed=false;
    void InitializeCauseway(float Difficulty);
    void TickCausewayAttack(float Dt,const FVector& ToHero,FVector& MoveDirection);
    void BeginCausewayWarning(bool Continue=false,int32 ForcedAttack=INDEX_NONE);
    void ReleaseCausewayAttack();
    void FinishCausewayAttack();
    void CancelCausewayAttack();
    void DamageCausewayVictims();
    void SpawnCausewayAdds();
    ARogueEnemy* SpawnCausewayConstruct(int32 ConstructRole,FVector Position,float Life);
    void TickCausewayConstruct(float Dt);
    void TickCausewayGaze(float Dt);
    void TickCausewayTether(float Dt);
    void PruneCausewayConstructWarnings();
    void UpdateCausewayArt(float Dt);
};
