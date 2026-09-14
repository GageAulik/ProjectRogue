#include "RogueHero.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueWorldProjection.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueDivinity.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueSpriteComponent.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueSettings.h"
#include "RogueVFX.h"
#include "RogueRunReport.h"
#include "RogueExpedition.h"
#include "Engine/GameInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
void DivinePulse(UWorld* World, const FVector& Location, FName PowerId, float Diameter)
{
    ARogueVFXSystem::PlayPower(World,PowerId,Location,Diameter*.5f);
}
}

ARogueHero::ARogueHero()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("HeroSprite"));
    Sprite->SetupAttachment(RootComponent);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
    Camera->SetRelativeRotation(RogueWorldProjection::CameraRotation());
    Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
    Camera->OrthoWidth = 1500.f;
    Camera->bOverrideAspectRatioAxisConstraint=true;
    Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    Camera->bAutoCalculateOrthoPlanes = true;
    AutoPossessPlayer = EAutoReceiveInput::Player0;
    SetCanBeDamaged(false); // Damage is resolved by the deterministic 2D combat layer.
}

void ARogueHero::BeginPlay()
{
    Super::BeginPlay();
    Sprite->SetSprite(TEXT("Hero"), 84.f, 110.f);
    Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this));
    if (Mode) Mode->Hero = this;
    ResetForRun();
}

void ARogueHero::SetMoveInput(FVector2D Input)
{
    MoveInput = Input.GetClampedToMaxSize(1.f);
}

void ARogueHero::SetManualAim(bool bEnabled, const FVector& WorldPoint)
{
    bManualAim = bEnabled;
    const FVector Direction = (WorldPoint - GetActorLocation()).GetSafeNormal2D();
    if (bEnabled && !Direction.IsNearlyZero() && !Direction.ContainsNaN()) ManualAimDirection = Direction;
}

FVector ARogueHero::GetAimDirection() const
{
    return bManualAim ? ManualAimDirection : AttackDirection;
}

float ARogueHero::GetDodgeRechargeDuration() const
{
    return CalculateDodgeRechargeDuration(Stats, BaseDodgeRecharge);
}

float ARogueHero::CalculateDodgeRechargeDuration(const FRogueStats& InStats, float BaseSeconds)
{
    return FMath::Clamp(BaseSeconds * InStats.CooldownMultiplier * InStats.DodgeCostMultiplier *
        (100.f / FMath::Max(25.f, InStats.MaxStamina)), 1.f, 10.f);
}

float ARogueHero::GetDodgeRechargeRemaining() const
{
    return DodgeCharges >= GetMaxDodgeCharges() ? 0.f : (1.f - DodgeRechargeProgress) * GetDodgeRechargeDuration();
}

void ARogueHero::UpdateDodgeDisplay()
{
    const float Partial = DodgeCharges < GetMaxDodgeCharges() ? DodgeRechargeProgress : 0.f;
    Stamina = Stats.MaxStamina * FMath::Clamp((DodgeCharges + Partial) / GetMaxDodgeCharges(), 0.f, 1.f);
}

void ARogueHero::TickDodgeRecharge(float DeltaSeconds)
{
    if (DodgeCharges < GetMaxDodgeCharges())
    {
        DodgeRechargeProgress += FMath::Max(0.f, DeltaSeconds) / GetDodgeRechargeDuration();
        while (DodgeRechargeProgress >= 1.f && DodgeCharges < GetMaxDodgeCharges())
        {
            ++DodgeCharges;
            DodgeRechargeProgress -= 1.f;
        }
        if (DodgeCharges == GetMaxDodgeCharges()) DodgeRechargeProgress = 0.f;
    }
    UpdateDodgeDisplay();
}

float ARogueHero::GetEffectiveMoveSpeed() const
{
    return GetCombatStats().MoveSpeed * MovementPacingMultiplier * (1.f - SlowFraction);
}

void ARogueHero::Heal(float Amount)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || Health <= 0.f) return;
    const float Before=Health;
    Health = FMath::Min(Stats.MaxHealth, Health + ScaleCombatHealing(Amount));
    URogueCombatTextSubsystem::AddHealing(this,GetActorLocation(),Health-Before);
}

void ARogueHero::RefreshStats()
{
    const float PreviousMaxHealth = Stats.MaxHealth;
    if (Mode && Mode->Progression)
    {
        Stats = Mode->Progression->CalculateStats(Mode->BoonRanks);
        const URogueCharacterDefinition* Character = Mode->Progression->GetCharacterDefinition();
        if (Character)
        {
            Sprite->SetSprite(Character->SpriteName, Character->VisualWidth, Character->VisualHeight);
            FName ProfileId = Character->AnimationProfileId;
            const TCHAR* Suffix = GetActiveWeapon() == ERogueWeapon::Bow ? TEXT("Bow") :
                GetActiveWeapon() == ERogueWeapon::Staff ? TEXT("Staff") :
                GetActiveWeapon() == ERogueWeapon::Sword ? TEXT("Sword") : TEXT("Spear");
            if (!Sprite->SetAnimationProfile(FName(ProfileId.ToString() + Suffix))) Sprite->SetAnimationProfile(ProfileId);
            bMagicalPrimary = Character->bPrimaryIsMagical;
            bBlinkDodge = Character->DodgeAbilityId == TEXT("Blink");
            bSwiftStep = Character->DodgeAbilityId == TEXT("SwiftStep");
            bWolfLunge = Character->DodgeAbilityId == TEXT("WolfLunge");
            SignatureAbility = Character->SignatureAbilityId;
        }
    }
    else Sprite->SetAnimationProfile(TEXT("HopliteSpear"));
    if (Mode) Mode->ApplyWorldBonuses(Stats);
    Health = FMath::Clamp(Health + FMath::Max(0.f, Stats.MaxHealth - PreviousMaxHealth), 0.f, Stats.MaxHealth);
    UpdateDodgeDisplay();
}

void ARogueHero::ResetForRun()
{
    RefreshStats();
    Health = Stats.MaxHealth;
    DodgeCharges = GetMaxDodgeCharges();
    DodgeRechargeProgress = 0.f;
    UpdateDodgeDisplay();
    MoveInput = FVector2D::ZeroVector;
    LastDirection = RogueWorldProjection::ScreenMoveToWorld(FVector2D(0,-1));
    DodgeRemaining = 0.f;
    InvulnerabilityRemaining = 0.f;
    HitFlashRemaining = 0.f;
    AttackCountdown = 0.15f;
    AttackWindupRemaining = 0.f;
    bAttackPending = false;
    CancelMeleeCombo();
    ReleasedMeleeStrikes = LastMeleeHitCount = 0;
    VolleyCount = 0;
    AttackTarget.Reset();
    CameraImpulse = CameraImpulseTime = 0.f;
    Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
    Sprite->PlayAnimation(ERogueAnimationState::Idle, true);
    StationaryTime = DodgeBuffRemaining = AbsorbRemaining = 0.f;
    bCounterReady = bFleetReady = false;
    bWolfReprisalReady = false;
    GravehideRemaining = GravehideCooldown = 0.f;
    SlowRemaining = SlowFraction = 0.f;
    VisualTrailCountdown = 0.f;
    Sprite->SetTint(FLinearColor::White);
}

void ARogueHero::TryDodge()
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || Health <= 0.f || DodgeCharges <= 0 || IsDodging()) return;
    const FVector DodgeStart = GetActorLocation();
    --DodgeCharges;
    UpdateDodgeDisplay();
    DodgeBuffRemaining = 3.f;
    bCounterReady = HasKeystone(TEXT("Hoplite.Counterthrust"));
    bFleetReady = HasKeystone(TEXT("Atalanta.FleetReprisal"));
    bWolfReprisalReady = HasKeystone(TEXT("StyxWolf.MoonlitReprisal"));
    AbsorbRemaining = HasKeystone(TEXT("Hoplite.PhalanxOfTheFallen")) ? 25.f : 0.f;
    Heal(Stats.DodgeHeal);
    DodgeRemaining = DodgeDuration;
    InvulnerabilityRemaining = FMath::Max(InvulnerabilityRemaining, DodgeDuration + 0.07f);
    DodgeDirection = !MoveInput.IsNearlyZero() ? FVector(MoveInput.X, MoveInput.Y, 0.f).GetSafeNormal() : LastDirection;
    bAttackPending = false;
    CancelMeleeCombo();
    AttackWindupRemaining = 0.f;
    AttackCountdown = FMath::Min(AttackCountdown, DodgeDuration + .05f);
    Sprite->SetWorldFacing(DodgeDirection);
    Sprite->PlayAnimation(ERogueAnimationState::Dodge, true, DodgeDuration);
    const FName DodgeVisual=bBlinkDodge?FName(TEXT("Blink")):(bSwiftStep?FName(TEXT("SwiftStep")):FName(TEXT("Roll")));
    ARogueVFXSystem::PlayPower(this,DodgeVisual,GetActorLocation(),50.f,DodgeDirection);
    if (bBlinkDodge)
    {
        // Blink can cross a narrow prop, but never water between its endpoints.
        // Backtrack toward the origin if the requested landing overlaps a blocker.
        const FVector Start = GetActorLocation();
        for (float Distance = 300.f; Distance >= 0.f; Distance -= 12.f)
        {
            const FVector Wanted = Start + DodgeDirection * Distance;
            if(!ARogueArena::IsWaterPathClear(Start,Wanted,24.f,this))continue;
            const FVector Safe = ARogueArena::ResolveMovement(Wanted, Wanted, 24.f, this);
            if (Safe.Equals(Wanted, .5f)) { SetActorLocation(Safe); break; }
        }
        ARogueVFXSystem::PlayPower(this,DodgeVisual,GetActorLocation(),55.f,DodgeDirection);
    }
    if (bBlinkDodge && HasKeystone(TEXT("Hecate.CrossroadsFlame")))
    {
        PulseDamage(GetActorLocation(), 180.f * Stats.AreaMultiplier, GetCombatStats().Damage * .8f, false, 0.f, 0.f, 0.f, TEXT("Effect.Hecate.CrossroadsFlame"));
        DivinePulse(GetWorld(), GetActorLocation(), TEXT("CrossroadsFlame"), 360.f * Stats.AreaMultiplier);
    }
    if (Mode->Divinity) Mode->Divinity->OnHeroDodge(DodgeStart, GetActorLocation());
    FRogueAudio::Play(this, bBlinkDodge ? TEXT("Blink") : TEXT("Dodge"));
}

void ARogueHero::ReceiveDamage(float Amount, FName SourceId)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || Mode->bVictoryPending || Amount <= 0.f || IsInvulnerable()) return;
    if (Mode->Divinity) Amount = Mode->Divinity->ModifyIncomingDamage(Amount);
    if (Mode->Expedition) Amount = Mode->Expedition->ModifyIncomingDamage(Amount);
    if (GravehideRemaining > 0.f) Amount *= .75f;
    if (HasKeystone(TEXT("Hoplite.AchillesWager")) && Health < Stats.MaxHealth * .35f) Amount *= 1.2f;
    const float Absorbed = FMath::Min(AbsorbRemaining, Amount);
    AbsorbRemaining -= Absorbed;
    URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),Absorbed,false,true);
    if(Absorbed>0.f) ARogueVFXSystem::PlayPower(this,TEXT("Phalanx"),GetActorLocation(),48.f,FVector::ForwardVector,this);
    Amount -= Absorbed;
    if (Amount <= 0.f) return;
    const float ActualDamage = FMath::Min(Health, Amount);
    Health = FMath::Max(0.f, Health - Amount);
    URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),ActualDamage);
    if (ActualDamage > 0.f && Health > 0.f && GravehideCooldown <= 0.f && HasKeystone(TEXT("StyxWolf.Gravehide")))
    {
        GravehideRemaining = 2.f;
        GravehideCooldown = 6.f;
        ARogueVFXSystem::PlayPower(this, TEXT("Phalanx"), GetActorLocation(), 40.f, FVector::ForwardVector, this);
    }
    if (Mode->RunReport) Mode->RunReport->RecordIncoming(SourceId, ActualDamage, Mode->RunTime, Health <= 0.f);
    // A fatal hit resolves before reactive damage can kill the boss or heal the hero.
    if (Health > 0.f && Mode->Divinity) Mode->Divinity->OnHeroDamaged(ActualDamage);
    InvulnerabilityRemaining = 0.55f;
    HitFlashRemaining = 0.16f;
    AddCameraImpulse(.75f);
    FRogueAudio::Play(this, TEXT("Hit"));
    if (Health <= 0.f)
    {
        bAttackPending = false;
        CancelMeleeCombo();
        Sprite->PlayAnimation(ERogueAnimationState::Death, true);
        Sprite->SetTint(FLinearColor::White);
        Mode->EndRun(false);
    }
    else Sprite->PlayAnimation(ERogueAnimationState::Hit, true);
}

void ARogueHero::ApplySlow(float Fraction, float Duration)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || IsDodging()) return;
    SlowFraction = FMath::Max(SlowFraction, FMath::Clamp(Fraction, 0.f, 0.5f));
    SlowRemaining = FMath::Max(SlowRemaining, Duration);
}

void ARogueHero::ReceiveKill(ARogueEnemy* Enemy)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    float Healing = FMath::Max(0.f, Stats.KillHeal);
    if (Enemy && Enemy->IsBleeding() && HasKeystone(TEXT("Hoplite.BloodHarvest"))) Healing += 2.f;
    if (Enemy && Enemy->IsHexed() && HasKeystone(TEXT("Hecate.SoulConduit"))) Healing += 2.f;
    Heal(Healing);
}

bool ARogueHero::HasKeystone(FName Id) const
{
    return Mode && Mode->Progression && Mode->Progression->HasTalent(Id);
}

FRogueStats ARogueHero::GetCombatStats() const
{
    FRogueStats BasicStats=Stats;
    BasicStats.Damage*=BasicStats.BasicAttackDamageMultiplier;
    FRogueStats Result = ApplyWeaponProfile(BasicStats, GetActiveWeapon());
    if (HasKeystone(TEXT("Hoplite.AchillesWager")) && Health < Stats.MaxHealth * .35f) Result.Damage *= 1.4f;
    if (bCounterReady && DodgeBuffRemaining > 0.f) Result.Damage *= 1.7f;
    if (GetActiveWeapon() == ERogueWeapon::Sword)
    {
        if (bWolfReprisalReady && DodgeBuffRemaining > 0.f) Result.Damage *= 1.6f;
        if (Health < Stats.MaxHealth * .4f && HasKeystone(TEXT("StyxWolf.LastOfThePack"))) Result.AttackInterval /= 1.3f;
    }
    if (StationaryTime >= 1.f && HasKeystone(TEXT("Atalanta.HuntersPatience")))
    {
        Result.Damage *= 1.35f;
        Result.CritChance = FMath::Min(.95f, Result.CritChance + .15f);
    }
    if (DodgeBuffRemaining > 0.f && HasKeystone(TEXT("Atalanta.Windrunner")))
    {
        Result.AttackInterval = FMath::Max(.08f, Result.AttackInterval / 1.25f);
        Result.MoveSpeed *= 1.25f;
    }
    return Result;
}

ERogueWeapon ARogueHero::GetActiveWeapon() const
{
    if (Mode && Mode->Progression)
        if (const FRogueItem* Weapon = Mode->Progression->GetEquippedItem(ERogueSlot::Weapon)) return Weapon->WeaponType;
    return ERogueWeapon::Spear;
}

FName ARogueHero::GetWeaponEffect() const
{
    if (Mode && Mode->Progression)
        if (const FRogueItem* Weapon = Mode->Progression->GetEquippedItem(ERogueSlot::Weapon)) return Weapon->SpecialEffectId;
    return NAME_None;
}

float ARogueHero::EffectsStrength(const UObject* WorldContext)
{
    if (WorldContext)
        if (const UWorld* World = WorldContext->GetWorld())
            if (const UGameInstance* Instance = World->GetGameInstance())
                if (const URogueSettings* Settings = Instance->GetSubsystem<URogueSettings>()) return Settings->CombatEffectsScale;
    return .45f;
}

void ARogueHero::AddCameraImpulse(float Strength)
{
    CameraImpulse = FMath::Max(CameraImpulse, FMath::Clamp(Strength, 0.f, 1.f));
    CameraImpulseTime = 0.f;
}

FRogueWeaponProfile ARogueHero::GetWeaponProfile(ERogueWeapon Weapon)
{
    FRogueWeaponProfile Profile;
    if (Weapon == ERogueWeapon::Bow)
    {
        Profile.DamageMultiplier = 0.72f;
        Profile.IntervalMultiplier = 0.62f;
        Profile.ProjectileSpeed = 1250.f;
        Profile.BonusCriticalChance = 0.10f;
        Profile.FanDegrees = 6.f;
    }
    else if (Weapon == ERogueWeapon::Staff)
    {
        Profile.DamageMultiplier = 1.45f;
        Profile.IntervalMultiplier = 1.5f;
        Profile.ProjectileSpeed = 670.f;
        Profile.SplashRadius = 100.f;
        Profile.FanDegrees = 12.f;
    }
    else if (Weapon == ERogueWeapon::Sword)
    {
        Profile.DamageMultiplier = .9f;
        Profile.IntervalMultiplier = .85f;
    }
    return Profile;
}

FRogueStats ARogueHero::ApplyWeaponProfile(FRogueStats BaseStats, ERogueWeapon Weapon)
{
    const FRogueWeaponProfile Profile = GetWeaponProfile(Weapon);
    BaseStats.Damage *= Profile.DamageMultiplier;
    BaseStats.AttackInterval = FMath::Max(0.08f, BaseStats.AttackInterval * Profile.IntervalMultiplier);
    if (Weapon == ERogueWeapon::Spear || Weapon == ERogueWeapon::Sword)
        BaseStats.AttackInterval /= FMath::Clamp(BaseStats.ProjectileCount, 1, 11);
    BaseStats.CritChance = FMath::Min(0.95f, BaseStats.CritChance + Profile.BonusCriticalChance);
    return BaseStats;
}

float ARogueHero::GetPrimaryRangeMultiplier(const FRogueStats& AttackStats)
{
    return FMath::Clamp(AttackStats.PrimaryAttackRangeMultiplier, .25f, 5.f)*FMath::Max(.1f,AttackStats.BonusAttackRangeMultiplier);
}
float ARogueHero::GetPrimaryProjectileRange(const FRogueStats& AttackStats)
{
    return 900.f * GetPrimaryRangeMultiplier(AttackStats);
}
FRogueMeleeProfile ARogueHero::GetMeleeProfile(const FRogueStats& AttackStats, float SpeedMultiplier, ERogueWeapon Weapon)
{
    // Retained call signature for existing previews. Projectile speed and chain
    // search distance are not primary range; Farsight adds explicit range stats.
    (void)SpeedMultiplier;
    FRogueMeleeProfile Result;
    const float PrimaryRange = GetPrimaryRangeMultiplier(AttackStats);
    const float Coverage = FMath::Sqrt(PrimaryRange);
    const float AreaScale = FMath::Sqrt(FMath::Clamp(AttackStats.AreaMultiplier, .25f, 4.f));
    const bool bSword = Weapon == ERogueWeapon::Sword;
    const float OrdinaryRange=FMath::Clamp(AttackStats.PrimaryAttackRangeMultiplier,.25f,5.f);
    Result.Reach = FMath::Clamp(180.f * OrdinaryRange * AreaScale, bSword ? 85.f : 110.f, MaximumMeleeReach)*FMath::Max(.1f,AttackStats.BonusAttackRangeMultiplier);
    Result.Radius = FMath::Clamp(36.f * AreaScale * Coverage, 24.f, 180.f);
    Result.HalfAngleDegrees = bSword ? FMath::Clamp(65.f * AreaScale * Coverage, 35.f, 89.f) : 0.f;
    Result.TotalStrikes = FMath::Clamp(AttackStats.ProjectileCount, 1, 11);
    Result.FollowupInterval = AttackStats.AttackInterval;
    return Result;
}

FRogueMeleeProfile ARogueHero::GetCurrentMeleeProfile() const
{
    FRogueMeleeProfile Result = GetMeleeProfile(GetCombatStats(), 1.f, GetActiveWeapon());
    if(GetActiveWeapon()==ERogueWeapon::Sword && HasKeystone(TEXT("StyxWolf.LonePredator")))
        Result.HalfAngleDegrees=FMath::Min(89.f,Result.HalfAngleDegrees+20.f);
    if(GetActiveWeapon()==ERogueWeapon::Sword && GetWeaponEffect()==TEXT("Earthsplitter"))
        Result.HalfAngleDegrees=FMath::Min(179.f,Result.HalfAngleDegrees+10.f);
    return Result;
}

FString ARogueHero::GetPrimaryAttackDescription() const
{
    if (!IsMeleeWeapon()) return FString::Printf(TEXT("%s. %.0f travel range, independent of camera zoom. Basic attack range also broadens %s. Pierce hits first, then chains redirect to distinct targets with damage falloff."),
        GetActiveWeapon()==ERogueWeapon::Bow?TEXT("Fast arrows"):TEXT("Heavy spell bolts burst on impact"),GetPrimaryProjectileRange(GetCombatStats()),
        GetActiveWeapon()==ERogueWeapon::Bow?TEXT("arrows"):TEXT("impact splash"));
    const FRogueMeleeProfile Profile = GetCurrentMeleeProfile();
    return FString::Printf(TEXT("%s: %d evenly spaced attacks per %.3fs cycle (one every %.3fs), %.0f reach. Each attack hits every enemy in its path once at full damage. Terrain blocks attacks. Basic attack range and area increase coverage."),
        GetActiveWeapon() == ERogueWeapon::Sword ? TEXT("Sword sweep") : TEXT("Spear thrust"),
        Profile.TotalStrikes, Profile.FollowupInterval * Profile.TotalStrikes, Profile.FollowupInterval, Profile.Reach);
}

bool ARogueHero::SwordHitsTarget(const FVector& Start, const FVector& Direction, float Reach, float HalfAngleDegrees,
    const FVector& Target, float TargetRadius)
{
    const FVector Aim = Direction.GetSafeNormal2D();
    if (Aim.IsNearlyZero() || Reach <= 0.f || TargetRadius < 0.f) return false;
    const FVector Delta = Target - Start;
    const float Distance = Delta.Size2D();
    if (Distance > Reach + TargetRadius) return false;
    if (Distance <= KINDA_SMALL_NUMBER) return true;
    const float Angle = FMath::Acos(FMath::Clamp(float(FVector::DotProduct(Delta.GetSafeNormal2D(), Aim)), -1.f, 1.f));
    const float EdgeAllowance = FMath::Asin(FMath::Clamp(TargetRadius / Distance, 0.f, 1.f));
    return Angle <= FMath::DegreesToRadians(FMath::Clamp(HalfAngleDegrees, 1.f, 179.f)) + EdgeAllowance;
}

bool ARogueHero::MeleeHitsTarget(const FVector& Start, const FVector& Direction, float Reach, float Radius,
    const FVector& Target, float TargetRadius)
{
    const FVector Aim = Direction.GetSafeNormal2D();
    if (Aim.IsNearlyZero() || Reach <= 0.f || Radius <= 0.f || TargetRadius < 0.f) return false;
    // The rounded tip is included in Reach. Never extend a whole additional weapon radius past it.
    if (FVector::DotProduct((Target - Start).GetSafeNormal2D(), Aim) < 0.f) return false;
    const FVector End = Start + Aim * FMath::Max(0.f, Reach - Radius);
    float Fraction = 0.f;
    return ARogueProjectile::SegmentHitsCircle(Start, End, Target, Radius + TargetRadius, Fraction);
}

float ARogueHero::GetClearMeleeReach(const UObject* Context, const FVector& Start, const FVector& Direction,
    float Reach, float Radius)
{
    const FVector Aim = Direction.GetSafeNormal2D();
    if (Aim.IsNearlyZero() || Reach <= 0.f) return 0.f;
    const float SafeRadius = FMath::Max(1.f, Radius);
    const FVector Origin(Start.X, Start.Y, 0.f);
    const float CenterDistance = FMath::Max(0.f, Reach - SafeRadius);
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(CenterDistance / 6.f));
    float LastClear = 0.f;
    for (int32 Step = 0; Step <= Steps; ++Step)
    {
        const float Distance = CenterDistance * Step / Steps;
        const FVector Sample = Origin + Aim * Distance;
        // Query each original point. ResolveMovement across a segment may slide around a column;
        // that is valid movement but must not let a straight thrust bend around that column.
        if (!ARogueArena::ResolveMovement(Sample, Sample, SafeRadius, Context).Equals(Sample, .05f))
            return Step == 0 ? 0.f : FMath::Min(Reach, LastClear + SafeRadius);
        LastClear = Distance;
    }
    return Reach;
}

bool ARogueHero::HasClearMeleePath(const UObject* Context, const FVector& Start, const FVector& End, float Radius)
{
    const float Distance = FVector::Dist2D(Start, End);
    if (Distance <= KINDA_SMALL_NUMBER) return true;
    return GetClearMeleeReach(Context, Start, End - Start, Distance + FMath::Max(1.f, Radius), Radius) >= Distance + FMath::Max(1.f, Radius) - .05f;
}

ARogueEnemy* ARogueHero::FindMeleeEnemy(const FRogueMeleeProfile& Profile, bool bRespectAim) const
{
    if (!Mode) return nullptr;
    ARogueEnemy* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    for (ARogueEnemy* Enemy : Mode->Enemies)
    {
        if (!IsValid(Enemy) || Enemy->bDead || !IsPointInCombatView(Enemy->GetActorLocation(), 5.f)) continue;
        const FVector Delta = Enemy->GetActorLocation() - GetActorLocation();
        const double Distance = Delta.SizeSquared2D();
        if (Distance > FMath::Square(Profile.Reach + Enemy->CollisionRadius) || Distance >= BestDistance) continue;
        if (bRespectAim && FVector::DotProduct(Delta.GetSafeNormal2D(), GetAimDirection()) < 0.f) continue;
        if (!HasClearMeleePath(this, GetActorLocation(), Enemy->GetActorLocation())) continue;
        const FVector Aim = bManualAim ? ManualAimDirection : (Delta.IsNearlyZero() ? AttackDirection : Delta);
        if (Profile.HalfAngleDegrees > 0.f)
        {
            if (!SwordHitsTarget(GetActorLocation(), Aim, Profile.Reach, Profile.HalfAngleDegrees, Enemy->GetActorLocation(), Enemy->CollisionRadius)) continue;
        }
        else
        {
            const float ClearReach = GetClearMeleeReach(this, GetActorLocation(), Aim, Profile.Reach, Profile.Radius);
            if (!MeleeHitsTarget(GetActorLocation(), Aim, ClearReach, Profile.Radius, Enemy->GetActorLocation(), Enemy->CollisionRadius)) continue;
        }
        Best = Enemy;
        BestDistance = Distance;
    }
    return Best;
}

void ARogueHero::CancelMeleeCombo()
{
    MeleeFollowupsRemaining = 0;
    MeleeFollowupCountdown = 0.f;
}

void ARogueHero::ReleaseMeleeStrike(bool bFollowup)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || Health <= 0.f || !IsMeleeWeapon()) { CancelMeleeCombo(); return; }
    ARogueEnemy* Target = FindMeleeEnemy(MeleeProfile, bFollowup);
    if (bManualAim) AttackDirection = ManualAimDirection;
    if (Target)
    {
        AttackTarget = Target;
        const FVector Aim = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
        if (!bManualAim && !Aim.IsNearlyZero()) AttackDirection = Aim;
    }
    else if (bFollowup) { CancelMeleeCombo(); return; }
    const FVector Start = GetActorLocation();
    const bool bSword = GetActiveWeapon() == ERogueWeapon::Sword;
    const float Reach = bSword ? MeleeProfile.Reach : GetClearMeleeReach(this, Start, AttackDirection, MeleeProfile.Reach, MeleeProfile.Radius);
    ++ReleasedMeleeStrikes;
    LastMeleeHitCount = 0;
    const bool bCritical = Mode->RunRandom.FRand() < MeleeAttackStats.CritChance;
    const float Damage = MeleeAttackStats.Damage * (bCritical ? MeleeAttackStats.CritMultiplier : 1.f) *
        FMath::Clamp(MeleeOptions.DamageMultiplier, .1f, 5.f);
    const float WeaponBleed = MeleeEffectId == TEXT("StyxBleed") ? MeleeAttackStats.Damage * .3f : 0.f;
    const float PowerBleed = FMath::Max(0.f, MeleeOptions.BleedDamagePerSecond);
    const float WolfBleed = bSword && VolleyCount % 5 == 0 && HasKeystone(TEXT("StyxWolf.BloodMoon")) ? MeleeAttackStats.Damage * .3f : 0.f;
    Sprite->SetWorldFacing(AttackDirection);
    if (Reach > 0.f)
    {
        if (bSword && MeleeEffectId==TEXT("Earthsplitter")) ARogueVFXSystem::EarthsplitterStrike(this,Start,AttackDirection,Reach,MeleeProfile.HalfAngleDegrees,bCritical);
        else if (bSword) ARogueVFXSystem::SwordSwipe(this, Start, AttackDirection, Reach, MeleeProfile.HalfAngleDegrees, bCritical);
        else ARogueVFXSystem::MeleeThrust(this, Start, Start + AttackDirection * Reach, MeleeProfile.Radius * 2.f, bCritical);
    }
    TArray<ARogueEnemy*> Targets;
    Targets.Reserve(Mode->Enemies.Num());
    TSet<ARogueEnemy*> Seen;
    Seen.Reserve(Mode->Enemies.Num());
    for (ARogueEnemy* Enemy : Mode->Enemies)
    {
        if (!IsValid(Enemy) || Enemy->bDead || Seen.Contains(Enemy)) continue;
        Seen.Add(Enemy);
        const bool bInShape = bSword ? SwordHitsTarget(Start, AttackDirection, Reach, MeleeProfile.HalfAngleDegrees, Enemy->GetActorLocation(), Enemy->CollisionRadius) :
            MeleeHitsTarget(Start, AttackDirection, Reach, MeleeProfile.Radius, Enemy->GetActorLocation(), Enemy->CollisionRadius);
        if (bInShape &&
            HasClearMeleePath(this, Start, Enemy->GetActorLocation())) Targets.Add(Enemy);
    }
    Targets.Sort([&Start](const ARogueEnemy& A, const ARogueEnemy& B)
    {
        const double DA = FVector::DistSquared2D(Start, A.GetActorLocation()), DB = FVector::DistSquared2D(Start, B.GetActorLocation());
        return DA == DB ? A.GetUniqueID() < B.GetUniqueID() : DA < DB;
    });
    for (ARogueEnemy* Enemy : Targets)
    {
        if (Mode->Phase != ERoguePhase::Playing || Health <= 0.f) break;
        if (!IsValid(Enemy) || Enemy->bDead) continue;
        ++LastMeleeHitCount;
        const float BeforeHealth = Enemy->Health;
        if (MeleeOptions.SlowFraction > 0.f) Enemy->ApplySlow(MeleeOptions.SlowFraction, MeleeOptions.SlowDuration);
        Enemy->TakeHitFrom(Start, Damage, !bMagicalPrimary, WeaponBleed + WolfBleed + PowerBleed, false,
            URogueRunReport::WeaponSource(GetActiveWeapon()), URogueRunReport::PowerSource(TEXT("Rend")), PowerBleed,bCritical);
        // One restrained impact fan represents Earthsplitter's full attack;
        // its uncapped damage must not produce an opaque per-enemy FX carpet.
        if(MeleeEffectId!=TEXT("Earthsplitter")) ARogueVFXSystem::WeaponImpact(this, GetActiveWeapon(), Enemy->GetActorLocation(), bCritical);
        if (Mode->Divinity && MeleeOptions.bPrimary && MeleeOptions.bAllowProcs)
            Mode->Divinity->OnPrimaryHit(Enemy, FMath::Max(0.f, BeforeHealth - Enemy->Health), bCritical);
    }
    if (LastMeleeHitCount > 0) AddCameraImpulse(MeleeEffectId==TEXT("Earthsplitter")?(bCritical?.26f:.16f):(bCritical ? .20f : .08f));
}

bool ARogueHero::IsPointInCombatView(const FVector& Point, float Margin) const
{
    if (!Camera) return false;
    int32 Width = 0, Height = 0;
    if (const APlayerController* PlayerController = Cast<APlayerController>(GetController())) PlayerController->GetViewportSize(Width, Height);
    const float Aspect = Width > 0 && Height > 0 ? static_cast<float>(Width) / Height : 16.f / 9.f;
    const FVector Delta = Point - GetActorLocation();
    const float Horizontal = FVector::DotProduct(Delta, Camera->GetRightVector());
    const float Vertical = FVector::DotProduct(Delta, Camera->GetUpVector());
    const float HalfWidth = Camera->OrthoWidth * 0.5f;
    const float HalfHeight = HalfWidth / Aspect;
    return FMath::Abs(Horizontal) <= FMath::Max(30.f, HalfWidth - Margin) &&
        Vertical <= FMath::Max(30.f, HalfHeight - Margin - 35.f) &&
        Vertical >= -FMath::Max(30.f, HalfHeight - Margin - 15.f);
}

ARogueEnemy* ARogueHero::FindVisibleEnemy(const TArray<ARogueEnemy*>& Excluded) const
{
    if (!Mode) return nullptr;
    ARogueEnemy* Best = nullptr;
    const float SearchRange=IsMeleeWeapon()?TargetRange:FMath::Min(TargetRange,GetPrimaryProjectileRange(GetCombatStats()));
    float BestDistance = SearchRange * SearchRange;
    for (ARogueEnemy* Enemy : Mode->Enemies)
    {
        if (!IsValid(Enemy) || Enemy->bDead || Excluded.Contains(Enemy) || !IsPointInCombatView(Enemy->GetActorLocation())) continue;
        const float Distance = FVector::DistSquared2D(Enemy->GetActorLocation(), GetActorLocation());
        if (Distance < BestDistance) { BestDistance = Distance; Best = Enemy; }
    }
    return Best;
}

void ARogueHero::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    float ShakeScale = .35f;
    if (const UGameInstance* Instance = GetGameInstance())
        if (const URogueSettings* Settings = Instance->GetSubsystem<URogueSettings>()) ShakeScale = Settings->CameraShakeScale;
    CameraImpulseTime += DeltaSeconds;
    CameraImpulse = FMath::Max(0.f, CameraImpulse - DeltaSeconds * 6.f);
    const FVector RestLocation=-Camera->GetRelativeRotation().Vector()*2000.f;
    const FVector Shake=Camera->GetRightVector()*FMath::Sin(CameraImpulseTime*93.f)+Camera->GetUpVector()*FMath::Sin(CameraImpulseTime*71.f);
    Camera->SetRelativeLocation(RestLocation+Shake*CameraImpulse*ShakeScale*7.f);
    if (!Mode) return;
    const bool bPlaying = Mode->Phase == ERoguePhase::Playing;
    const bool bWalkingSanctuary = Mode->Phase == ERoguePhase::Preparation && Mode->bInSanctuary && !Mode->bSanctuaryMenuOpen;
    if (Health <= 0.f || Mode->Phase == ERoguePhase::Preparation)
    {
        CancelMeleeCombo();
        bAttackPending = false;
    }
    if (!bPlaying && !bWalkingSanctuary) return;
    InvulnerabilityRemaining = FMath::Max(0.f, InvulnerabilityRemaining - DeltaSeconds);
    HitFlashRemaining = FMath::Max(0.f, HitFlashRemaining - DeltaSeconds);
    SlowRemaining = FMath::Max(0.f, SlowRemaining - DeltaSeconds);
    if (SlowRemaining <= 0.f) SlowFraction = 0.f;
    if (bPlaying) TickDodgeRecharge(DeltaSeconds);
    GravehideRemaining = FMath::Max(0.f, GravehideRemaining - DeltaSeconds);
    GravehideCooldown = FMath::Max(0.f, GravehideCooldown - DeltaSeconds);
    FVector Direction(MoveInput.X, MoveInput.Y, 0.f);
    if (!Direction.IsNearlyZero()) LastDirection = Direction.GetSafeNormal();
    DodgeBuffRemaining = FMath::Max(0.f, DodgeBuffRemaining - DeltaSeconds);
    if (DodgeBuffRemaining <= 0.f) { AbsorbRemaining = 0.f; bCounterReady = bWolfReprisalReady = false; }
    const bool bDashing = IsDodging();
    if (bDashing && !bBlinkDodge) Direction = DodgeDirection;
    const FVector Start = GetActorLocation();
    // Clamp movement integration during hitches and use substeps to prevent crossing small blockers.
    const float StepTime = FMath::Min(DeltaSeconds, 0.1f);
    const FVector DesiredDisplacement = Direction * (bDashing && !bBlinkDodge ? DodgeSpeed * (bSwiftStep ? 1.2f : bWolfLunge ? 1.1f : 1.f) : GetEffectiveMoveSpeed()) * StepTime;
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(DesiredDisplacement.Size2D() / 16.f));
    FVector Position = Start;
    for (int32 Index = 0; Index < Steps; ++Index)
        Position = ARogueArena::ResolveMovement(Position, Position + DesiredDisplacement / Steps, 24.f, this);
    SetActorLocation(Position);
    StationaryTime = FVector::DistSquared2D(Start, Position) < .25f ? StationaryTime + DeltaSeconds : 0.f;
    DodgeRemaining = FMath::Max(0.f, DodgeRemaining - DeltaSeconds);
    const float FX = EffectsStrength(this);
    const FLinearColor Feedback = HitFlashRemaining > 0.f ? FLinearColor(1.25f, .5f, .5f) :
        (bDashing ? FLinearColor(.5f, .85f, 1.2f) : FLinearColor::White);
    Sprite->SetTint(FMath::Lerp(FLinearColor::White, Feedback, FX));
    if (!bPlaying) return;
    VisualTrailCountdown-=DeltaSeconds;
    if(VisualTrailCountdown<=0.f && FVector::DistSquared2D(Start,Position)>1.f &&
        (bDashing || (Mode->Divinity && (Mode->Divinity->GetRank(TEXT("FleetFoot")) || Mode->Divinity->GetSlipstreamRemaining()>0.f))))
    {
        VisualTrailCountdown=bDashing?.075f:.2f;
        ARogueVFXSystem::Trail(this,bBlinkDodge?ERogueVFXSchool::Hades:ERogueVFXSchool::Hermes,Start,(Position-Start).GetSafeNormal2D(),bDashing?36.f:22.f);
    }

    AttackCountdown -= DeltaSeconds;
    if (bAttackPending)
    {
        AttackWindupRemaining -= DeltaSeconds;
        if (AttackWindupRemaining <= 0.f)
        {
            bAttackPending = false;
            FireWeapon();
        }
    }
    if (Mode->Phase == ERoguePhase::Playing && Health > 0.f && AttackCountdown <= 0.f && !bAttackPending &&
        MeleeFollowupsRemaining == 0 && !IsDodging()) BeginWeaponAttack();
}

void ARogueHero::BeginWeaponAttack()
{
    ARogueEnemy* Target = IsMeleeWeapon() ? FindMeleeEnemy(GetCurrentMeleeProfile(), bManualAim) : FindVisibleEnemy();
    if (bManualAim && !IsMeleeWeapon())
    {
        Target = nullptr;
        const float SearchRange=FMath::Min(TargetRange,GetPrimaryProjectileRange(GetCombatStats()));
        float Nearest = SearchRange;
        for (ARogueEnemy* Enemy : Mode->Enemies)
        {
            if (!IsValid(Enemy) || Enemy->bDead || !IsPointInCombatView(Enemy->GetActorLocation())) continue;
            const float Distance = FVector::Dist2D(GetActorLocation(), Enemy->GetActorLocation());
            if (Distance < Nearest && MeleeHitsTarget(GetActorLocation(), ManualAimDirection, SearchRange, 18.f, Enemy->GetActorLocation(), Enemy->CollisionRadius))
            { Target = Enemy; Nearest = Distance; }
        }
    }
    if (!Target && !bManualAim) { AttackCountdown = .1f; return; }
    const FVector Aim = bManualAim ? ManualAimDirection : (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
    if (!Aim.IsNearlyZero()) AttackDirection = Aim;
    AttackTarget = Target;
    const ERogueWeapon Weapon = GetActiveWeapon();
    AttackCountdown = GetCombatStats().AttackInterval;
    const float BaseDuration = Weapon == ERogueWeapon::Bow ? .30f : Weapon == ERogueWeapon::Staff ? .52f : Weapon == ERogueWeapon::Sword ? .24f : .28f;
    const float Duration = FMath::Min(BaseDuration, AttackCountdown * .85f);
    AttackWindupRemaining = Sprite->GetAttackReleaseTime(Duration);
    bAttackPending = true;
    Sprite->SetWorldFacing(AttackDirection);
    Sprite->PlayAnimation(ERogueAnimationState::Attack, true, Duration);
}

void ARogueHero::FireWeapon()
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || Health <= 0.f) return;
    if (bManualAim) AttackDirection = ManualAimDirection;
    const FVector Direction = AttackDirection;
    FRogueAudio::Play(this, GetActiveWeapon() == ERogueWeapon::Bow ? TEXT("Bow") :
        GetActiveWeapon() == ERogueWeapon::Staff ? TEXT("Staff") : GetActiveWeapon()==ERogueWeapon::Sword?TEXT("Sword"):TEXT("Spear"));
    const ERogueWeapon WeaponType = GetActiveWeapon();
    const FRogueWeaponProfile Profile = GetWeaponProfile(WeaponType);
    FRogueStats AttackStats = GetCombatStats();
    const FName EffectId = GetWeaponEffect();
    ++VolleyCount;
    const bool bExtraVolley = EffectId == TEXT("ArtemisVolley") && VolleyCount % 4 == 0;
    const bool bTwinRoads = WeaponType == ERogueWeapon::Staff && VolleyCount % 4 == 0 && HasKeystone(TEXT("Hecate.TwinRoads"));
    const bool bTwinTrails = WeaponType == ERogueWeapon::Bow && VolleyCount % 4 == 0 && HasKeystone(TEXT("Atalanta.TwinTrails"));
    const bool bJudgment = WeaponType == ERogueWeapon::Spear && VolleyCount % 5 == 0 && HasKeystone(TEXT("Hoplite.PiercingJudgment"));
    if (bJudgment) AttackStats.Damage *= 1.5f;
    if (WeaponType == ERogueWeapon::Sword && SignatureAbility == TEXT("ExilesFang") && VolleyCount % 4 == 0) AttackStats.Damage *= 1.4f;
    FRogueProjectileOptions Options;
    Options.ChainCount = Stats.ChainCount;
    Options.ChainRange = Stats.ChainRange;
    Options.ChainRetention = Stats.ChainDamageRetention;
    if (Mode->Divinity) Mode->Divinity->ConfigurePrimaryProjectile(Options);
    if (SignatureAbility == TEXT("Windborne") && WeaponType == ERogueWeapon::Bow && VolleyCount % 3 == 0) ++Options.ChainCount;
    if (bFleetReady) Options.ChainCount += 2;
    const int32 Count = FMath::Clamp(Stats.ProjectileCount + (bExtraVolley ? 2 : 0) + (bTwinRoads ? 2 : 0) + (bTwinTrails ? 2 : 0), 1, 11);
    bool bFired = false;
    if (IsMeleeWeapon())
    {
        // Each independently timed strike is one primary volley. Extra attacks affect the interval,
        // never create immediate duplicate hits or a non-cancellable burst.
        MeleeAttackStats = AttackStats;
        if (bJudgment) MeleeAttackStats.BonusAttackRangeMultiplier *= 1.25f;
        MeleeAttackStats.ProjectileCount = Count;
        MeleeOptions = Options;
        MeleeEffectId = EffectId;
        MeleeProfile = GetMeleeProfile(MeleeAttackStats, Options.SpeedMultiplier, WeaponType);
        if(WeaponType==ERogueWeapon::Sword && HasKeystone(TEXT("StyxWolf.LonePredator")))
            MeleeProfile.HalfAngleDegrees=FMath::Min(89.f,MeleeProfile.HalfAngleDegrees+20.f);
        if(WeaponType==ERogueWeapon::Sword && EffectId==TEXT("Earthsplitter"))
            MeleeProfile.HalfAngleDegrees=FMath::Min(179.f,MeleeProfile.HalfAngleDegrees+10.f);
        CancelMeleeCombo();
        ReleaseMeleeStrike(false);
        bFired = true;
    }
    else for (int32 Index = 0; Index < Count; ++Index)
    {
        // Preserve the aimed center shot when adding projectiles, then alternate fan shots.
        const float Angle = Index == 0 ? 0.f : ((Index + 1) / 2) * (Index % 2 == 1 ? Profile.FanDegrees : -Profile.FanDegrees);
        const FVector ShotDirection = Direction.RotateAngleAxis(Angle, FVector::UpVector);
        ARogueProjectile* Spear = ARogueProjectile::SpawnBounded(GetWorld(), GetActorLocation() + ShotDirection * 34.f);
        if (!Spear) continue;
        bFired = true;
        const bool bCritical = Mode->RunRandom.FRand() < AttackStats.CritChance;
        const float Damage = AttackStats.Damage * (bCritical ? AttackStats.CritMultiplier : 1.f);
        const float Bleed = AttackStats.Damage * (EffectId == TEXT("StyxBleed") ? .3f : 0.f);
        Spear->InitializeWeapon(ShotDirection, Damage, Stats.Pierce + (bJudgment ? 2 : 0), WeaponType, Stats.AreaMultiplier,
            GetPrimaryProjectileRange(AttackStats), Bleed, bCritical, bMagicalPrimary, EffectId, GetPrimaryRangeMultiplier(AttackStats));
        Spear->ConfigureOptions(Options);
        if (Options.BleedDamagePerSecond > 0.f)
            Spear->SetSecondaryBleedSource(URogueRunReport::PowerSource(TEXT("Rend")), Options.BleedDamagePerSecond);
        if(!bMagicalPrimary && EffectId.IsNone() && Mode->Divinity)
        { const FName Power=Mode->Divinity->GetPrimaryVFXPower(); if(!Power.IsNone()) Spear->SetSpellVisual(Power,false); }
    }
    if (!bFired) { --VolleyCount; return; }
    bCounterReady = bFleetReady = false;
    bWolfReprisalReady = false;
    if (Mode->Divinity) Mode->Divinity->OnPrimaryVolley(AttackDirection, VolleyCount);
    if (HasKeystone(TEXT("Hoplite.CrimsonTide")) && VolleyCount % 6 == 0)
    {
        PulseDamage(GetActorLocation(), 200.f * Stats.AreaMultiplier, AttackStats.Damage * .7f, true, 0.f, 0.f, AttackStats.Damage * .2f, TEXT("Effect.Hoplite.CrimsonTide"));
        DivinePulse(GetWorld(), GetActorLocation(), TEXT("CrimsonTide"), 400.f * Stats.AreaMultiplier);
    }
    if (EffectId == TEXT("DawnNova") && VolleyCount % 6 == 0)
    {
        PulseDamage(GetActorLocation(), 180.f * Stats.AreaMultiplier, AttackStats.Damage, true, 0.f, 0.f, 0.f, TEXT("Effect.DawnNova"));
        DivinePulse(GetWorld(), GetActorLocation(), TEXT("DawnNova"), 360.f * Stats.AreaMultiplier);
        AddCameraImpulse(.3f);
    }
    if (SignatureAbility == TEXT("HexPulse") && VolleyCount % 4 == 0 && AttackTarget.IsValid() &&
        !AttackTarget->bDead && IsPointInCombatView(AttackTarget->GetActorLocation()))
    {
        const FVector Center = AttackTarget->GetActorLocation();
        PulseDamage(Center, 140.f * Stats.AreaMultiplier, AttackStats.Damage * .8f, false, .25f, 2.f, 0.f, TEXT("Effect.HexPulse"));
        DivinePulse(GetWorld(), Center, TEXT("HexPulse"), 280.f * Stats.AreaMultiplier);
        FRogueAudio::Play(this, TEXT("Hex"));
        AddCameraImpulse(.2f);
    }
}

void ARogueHero::PulseDamage(const FVector& Center, float Radius, float Damage, bool bPhysical, float Slow, float SlowDuration, float Bleed, FName SourceId)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    const TArray<TObjectPtr<ARogueEnemy>> Targets = Mode->Enemies;
    TSet<ARogueEnemy*> Hit;
    Hit.Reserve(Targets.Num());
    for (ARogueEnemy* Enemy : Targets)
    {
        if (!IsValid(Enemy) || Enemy->bDead || Mode->Phase != ERoguePhase::Playing || Hit.Contains(Enemy)) continue;
        if (FVector::DistSquared2D(Center, Enemy->GetActorLocation()) > FMath::Square(Radius + Enemy->CollisionRadius)) continue;
        Hit.Add(Enemy);
        if (Slow > 0.f) Enemy->ApplySlow(Slow, SlowDuration);
        Enemy->TakeHit(Damage, bPhysical, Bleed, false, SourceId);
    }
}

