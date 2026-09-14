#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueEncounterDirector.h"
#include "RogueRunReport.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueVFX.h"
#include "RogueRotation.h"
#include "RogueWarningSigil.h"
#include "RogueWardenPatterns.h"
#include "RogueSummonNavigation.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"

ARogueEnemy::ARogueEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("EnemySprite"));
    Sprite->SetupAttachment(RootComponent);
    ShieldSprite=CreateDefaultSubobject<URogueSpriteComponent>(TEXT("ShieldSprite"));
    ShieldSprite->SetupAttachment(RootComponent);
    ShieldSprite->SetVisibility(false);
    ShieldSprite->SetComponentTickEnabled(false);
    SetCanBeDamaged(false);
}

void ARogueEnemy::BeginPlay()
{
    Super::BeginPlay();
    Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this));
}

void ARogueEnemy::Initialize(int32 InKind, float DifficultyScale)
{
    ResetMinibossApproach();
    Kind = FMath::Clamp(InKind, 0, WhirlBatKind);
    const FRogueEnemySpec Spec = Mode && Mode->EnemyArchetypes.IsValidIndex(Kind) ? Mode->EnemyArchetypes[Kind] : FRogueEnemySpec();
    const float Progress=Mode ? Mode->RunTime/FMath::Max(5.f,Mode->RunDuration) : 0.f;
    const FRogueDifficultyEffects Challenge=Mode?Mode->RunDifficulty:FRogueDifficultyEffects();
    MaxHealth = FMath::Max(1.f, Spec.BaseHealth * DifficultyScale * RogueEncounterDirector::DurabilityForStage(Kind,Progress) * Challenge.HealthMultiplier);
    Health = MaxHealth;
    MaxShield=Kind==ShieldSkeletonKind?FMath::Max(1.f,Spec.BaseShield*DifficultyScale*RogueEncounterDirector::DurabilityForStage(Kind,Progress)*Challenge.HealthMultiplier):0.f;
    Shield=MaxShield; ShieldBreakStaggerRemaining=0.f; ShieldBreakRetreatDirection=FVector::ZeroVector; ShieldMeleeRecoveryRemaining=0.f; ShieldVisualStage=INDEX_NONE;
    MoveSpeed = FMath::Max(0.f, Spec.MoveSpeed) * FMath::Min(1.35f, 0.9f + DifficultyScale * 0.1f) * Challenge.MoveSpeedMultiplier;
    ContactDamage = FMath::Max(0.f, Spec.ContactDamage) * FMath::Min(1.65f, 0.9f + DifficultyScale * 0.1f)*RogueEncounterDirector::DamageForStage(Kind,Progress) * Challenge.DamageMultiplier;
    CollisionRadius = FMath::Max(1.f, Spec.Radius);
    PhysicalResistance = FMath::Clamp(Spec.PhysicalResistance, 0.f, 0.95f);
    const float Size = FMath::Max(1.f, Spec.SpriteWidth);
    // Authored animation cells are square; preserve their pixel proportions and existing height.
    Sprite->SetSprite(Spec.SpriteName, Size * 1.18f, Size * 1.18f);
    Sprite->SetAnimationProfile(Spec.AnimationProfileId.IsNone() ? Spec.SpriteName : Spec.AnimationProfileId);
    if(Kind==ShieldSkeletonKind)
    {
        ShieldSprite->SetSprite(TEXT("ShieldSkeletonShield"),Size*1.18f,Size*1.18f);
        ShieldSprite->SetAnimationProfile(TEXT("ShieldSkeletonShield"));
        ShieldSprite->SetComponentTickEnabled(false);
        ShieldSprite->SetTranslucentSortPriority(0);
    }
    UpdateShieldVisual();
    BaseTint = FLinearColor::White;
    if (IsEliteKind(Kind)) BaseTint = Kind==4?FLinearColor(1.2f,.95f,.55f):Kind==10?FLinearColor(1.25f,.62f,.45f):FLinearColor(.72f,1.05f,1.25f);
    if (Kind==MinibossKind) BaseTint=FLinearColor(1.12f,.78f,.48f);
    EliteFacing=Mode&&Mode->Hero?(Mode->Hero->GetActorLocation()-GetActorLocation()).GetSafeNormal2D():FVector::ForwardVector;
    if(EliteFacing.IsNearlyZero()) EliteFacing=FVector::ForwardVector;
    Sprite->SetTint(BaseTint);
    AttackCountdown = Mode ? Mode->RunRandom.FRandRange(0.7f, 2.5f) : 1.5f;
    if (Kind == 5) { AttackCountdown = 2.4f; WardenRecoveryRemaining = 2.4f; }
    if (Kind==MinibossKind) {AttackCountdown=2.4f;MinibossRecoveryRemaining=2.4f;MinibossOrigin=GetActorLocation();}
    if(Kind==WhirlBatKind&&Mode&&Mode->Hero)
    {
        const FVector Offset=GetActorLocation()-Mode->Hero->GetActorLocation();
        ConfigureFormation(ERogueEnemyFormationRole::BatSpiral,Mode->Hero->GetActorLocation(),Offset.GetSafeNormal2D(),0,1,
            FMath::Max(300.f,float(Offset.Size2D())),RogueRotation::CounterClockwiseSign,0.f,-int32(GetUniqueID()));
    }
}

void ARogueEnemy::TakeHit(float Amount, bool bPhysical, float BleedDamagePerSecond, bool bFromSummon,
    FName SourceId, FName SecondaryBleedSource, float SecondaryBleedDPS, bool bCritical)
{
    if (bDead || IsActorBeingDestroyed() || !Mode || Mode->Phase != ERoguePhase::Playing || Mode->bVictoryPending || Amount <= 0.f) return;
    // Physical resistance is separate from the Shield Skeleton's shield pool below.
    if (bPhysical) Amount *= 1.f - PhysicalResistance;
    if (HexRemaining > 0.f) Amount *= 1.f + HexDamageBonus;
    if (!bFromSummon && Mode->Hero && Health < MaxHealth * 0.35f) Amount *= FMath::Max(1.f, Mode->Hero->Stats.ExecuteDamageMultiplier);
    bLastHitFromSummon = bFromSummon;
    ApplyDamageToPools(Amount,SourceId,bCritical);
    HitFlashRemaining = 0.10f;
    // Repeated damage refreshes the flash without pinning the pose to frame zero.
    if(!HasCommittedAttack()&&ShieldBreakStaggerRemaining<=0.f) Sprite->PlayAnimation(ERogueAnimationState::Hit, false);
    if (BleedDamagePerSecond > 0.f)
    {
        if (Mode->Hero && Mode->Hero->HasKeystone(TEXT("Hoplite.BloodHarvest"))) BleedDamagePerSecond *= 1.25f;
        if (BleedDamagePerSecond >= BleedPerSecond)
        {
            bBleedFromSummon = bFromSummon;
            BleedSourceId = SourceId;
            BleedSecondarySourceId = SecondaryBleedSource;
            // Blood Harvest scales both portions equally, preserving source attribution.
            const float HarvestScale = Mode->Hero && Mode->Hero->HasKeystone(TEXT("Hoplite.BloodHarvest")) ? 1.25f : 1.f;
            BleedSecondaryFraction = SecondaryBleedSource.IsNone() ? 0.f : FMath::Clamp(
                SecondaryBleedDPS * HarvestScale / FMath::Max(.001f,BleedDamagePerSecond),0.f,1.f);
        }
        BleedPerSecond = FMath::Max(BleedPerSecond, BleedDamagePerSecond);
        BleedRemaining = 3.f;
    }
    if (Health <= 0.f) Die();
}

void ARogueEnemy::ApplySlow(float Fraction, float Duration)
{
    if (bDead) return;
    SlowFraction = FMath::Max(SlowFraction, FMath::Clamp(Fraction, 0.f, 0.75f));
    SlowRemaining = FMath::Max(SlowRemaining, Duration);
}

void ARogueEnemy::ApplyHex(float Duration, float Vulnerability)
{
    if (bDead || !Mode || Mode->Phase != ERoguePhase::Playing) return;
    HexDamageBonus = FMath::Max(HexRemaining > 0.f ? HexDamageBonus : 0.f, FMath::Clamp(Vulnerability, 0.f, .6f));
    HexRemaining = FMath::Max(HexRemaining, Duration);
}

void ARogueEnemy::Die()
{
    if (bDead) return;
    bDead = true;
    ReleaseFormation();UpdateShieldVisual();
    CancelSpecialAttack();
    Sprite->PlayAnimation(ERogueAnimationState::Death, true);
    Sprite->SetTint(BaseTint);
    DeathRemaining = Sprite->GetAnimationDuration(ERogueAnimationState::Death) + .25f;
    FRogueAudio::Play(this, TEXT("EnemyDeath"));
    if (Mode && Mode->Hero) Mode->Hero->ReceiveKill(this);
    if (Mode && Mode->Divinity) Mode->Divinity->OnEnemyKilled(GetActorLocation(), IsBleeding(), IsHexed(), bLastHitFromSummon);
    if (Mode) Mode->EnemyDefeated(this);
}

void ARogueEnemy::ApplyWorldOffset(const FVector& InOffset, bool bWorldShift)
{
    Super::ApplyWorldOffset(InOffset, bWorldShift);
    TelegraphTarget += InOffset;
    WardenOrigin += InOffset;
    WardenPassagePoint += InOffset;
    for (FVector& Seal : WardenSeals) Seal += InOffset;
    EliteOrigin+=InOffset;for(FVector& Center:EliteLaneCenters) Center+=InOffset;
    MinibossOrigin+=InOffset;
    ResetMinibossApproach();
    Formation.Anchor+=InOffset; Formation.SpawnAnchor+=InOffset; Formation.Target+=InOffset;
}

bool ARogueEnemy::PointInCone(const FVector& Origin, const FVector& Direction, const FVector& Point, float Range, float HalfAngleDegrees)
{
    const FVector Delta = Point - Origin;
    if (Delta.SizeSquared2D() > FMath::Square(Range)) return false;
    if (Delta.SizeSquared2D() < SMALL_NUMBER) return true;
    return FVector::DotProduct(Delta.GetSafeNormal2D(), Direction.GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));
}

void ARogueEnemy::FireOrb(const FVector& Direction, float Speed, FName Appearance, FName SourceId)
{
    if(IsFlyingKind(Kind)) return; // Flying enemies only damage through physical contact.
    const int32 Extra=Mode?FMath::Clamp(Mode->RunDifficulty.ExtraProjectiles,0,3):0;
    for(int32 Shot=0;Shot<=Extra;++Shot)
    {
        // Extra projectiles form an evenly spaced fan; the warning uses this same spread.
        const FVector ShotDirection=Direction.RotateAngleAxis((Shot-Extra*.5f)*6.f,FVector::UpVector);
        if(ARogueProjectile* Orb=ARogueProjectile::SpawnBounded(GetWorld(),GetActorLocation()+ShotDirection*(CollisionRadius+15.f)))
        {
            Orb->Initialize(ShotDirection, ContactDamage * 1.2f*(IsRallied()?1.3f:1.f), 0, true, Speed);
            Orb->SetDamageSource(SourceId.IsNone() ? DamageSource(TEXT("Volley")) : SourceId);
            if (Appearance == TEXT("Arrow")) Orb->SetAppearance(Appearance, 76.f, 30.f, true);
        }
    }
}

void ARogueEnemy::TickSpecialAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection)
{
    const float Distance = ToHero.Size2D();
    const bool bVisible = Mode->Hero->IsPointInCombatView(GetActorLocation(), 25.f);
    AttackCountdown -= DeltaSeconds;
    if(IsFlyingKind(Kind)) return;
    if (Kind != 5 && IsValid(Mode->Boss) && !Mode->Boss->bDead) { CancelSpecialAttack(); return; }
    if (Mode->HasActiveMiniboss() && Mode->Miniboss!=this) {CancelSpecialAttack();return;}
    if(Kind==ShieldSkeletonKind) {TickShieldMelee(DeltaSeconds,ToHero,MoveDirection);return;}
    if(Kind==MinibossKind) {TickMinibossAttack(DeltaSeconds,ToHero,MoveDirection);return;}
    if(IsEliteKind(Kind)) {TickEliteAttack(DeltaSeconds,ToHero,MoveDirection);return;}
    if (Kind == 9)
    {
        TickHoundBehavior(DeltaSeconds,ToHero,MoveDirection);
        return;
    }
    else if (Kind == 2 || Kind == 7)
    {
        if (bVisible && Distance < (Kind == 7 ? 220.f : 190.f)) MoveDirection *= -1.f;
        else if (bVisible && Distance < (Kind == 7 ? 360.f : 330.f)) MoveDirection = FVector::ZeroVector;
        if (TelegraphRemaining > 0.f)
        {
            MoveDirection = FVector::ZeroVector;
            TelegraphRemaining -= DeltaSeconds;
            if (TelegraphRemaining <= 0.f)
            {
                CompleteWarningCast();
                const FVector Aim = (TelegraphTarget - GetActorLocation()).GetSafeNormal2D();
                if (Kind == 7)
                    for (int32 Shot = -1; Shot <= 1; ++Shot) FireOrb(Aim.RotateAngleAxis(Shot * 9.f, FVector::UpVector), 510.f, TEXT("Arrow"));
                else FireOrb(Aim, 330.f);
                AttackCountdown = Kind == 7 ? 3.5f : 2.7f;
            }
        }
        else if (AttackCountdown <= 0.f && bVisible && Mode->TryBeginEnemyAttack(this,Kind == 7 ? .85f : .65f,false))
        {
            TelegraphRemaining = Kind == 7 ? 0.85f : 0.65f;
            BeginWarningCast();
            TelegraphTarget = Mode->Hero->GetActorLocation();
            const FVector Aim=ToHero.GetSafeNormal2D();
            if(Kind==7)for(int32 Shot=-1;Shot<=1;++Shot)
                AddProjectileWarning(Aim.RotateAngleAxis(Shot*9.f,FVector::UpVector),TelegraphRemaining,FLinearColor(1.f,.28f,.07f));
            else AddProjectileWarning(Aim,TelegraphRemaining,FLinearColor(1.f,.28f,.07f));
            MoveDirection = FVector::ZeroVector;
        }
    }
    else if (Kind == 3 || Kind == 4 || Kind == 6 || Kind == 10)
    {
        if (Kind == 6 && ChargeRemaining <= 0.f && TelegraphRemaining <= 0.f && AttackCountdown > 0.f && Distance < 350.f)
            MoveDirection = ToHero.GetSafeNormal2D().RotateAngleAxis(70.f, FVector::UpVector);
        if (ChargeRemaining > 0.f)
        {
            MoveDirection = ChargeDirection * (Kind == 6 ? 4.f : 4.5f);
            ChargeRemaining = FMath::Max(0.f, ChargeRemaining - DeltaSeconds);
        }
        else if (TelegraphRemaining > 0.f)
        {
            MoveDirection = FVector::ZeroVector;
            TelegraphRemaining -= DeltaSeconds;
            if (TelegraphRemaining <= 0.f)
            {
                ChargeDirection = (TelegraphTarget - GetActorLocation()).GetSafeNormal2D();
                ChargeRemaining = Kind == 10 ? 0.75f : (Kind == 6 ? 0.5f : 0.6f);
                CompleteWarningCast(true);
                AttackCountdown = IsEliteKind(Kind) ? 3.f : 3.8f;
            }
        }
        else if (AttackCountdown <= 0.f && bVisible && Distance > 95.f &&
            Mode->TryBeginEnemyAttack(this,Kind == 10 ? 1.05f : .85f,true))
        {
            TelegraphRemaining = Kind == 10 ? 1.05f : 0.85f;
            BeginWarningCast();
            TelegraphTarget = Mode->Hero->GetActorLocation();
            const FVector Direction = ToHero.GetSafeNormal2D();
            const float Travel = MoveSpeed * (Kind == 6 ? 4.f : 4.5f) * (Kind == 10 ? 0.75f : (Kind == 6 ? 0.5f : 0.6f));
            AddLaneWarning(GetActorLocation(),GetActorLocation()+Direction*Travel,CollisionRadius,TelegraphRemaining,FLinearColor(1.f,.25f,.06f),true);
            MoveDirection = FVector::ZeroVector;
        }
    }
    else if (Kind == 8)
    {
        if (bVisible && Distance < 220.f) MoveDirection *= 0.15f;
        if (TelegraphRemaining > 0.f)
        {
            MoveDirection = FVector::ZeroVector;
            TelegraphRemaining -= DeltaSeconds;
            if (TelegraphRemaining <= 0.f)
            {
                CompleteWarningCast();
                const FVector Direction = (TelegraphTarget - GetActorLocation()).GetSafeNormal2D();
                if (!Mode->Hero->IsInvulnerable() && PointInCone(GetActorLocation(), Direction, Mode->Hero->GetActorLocation(), 325.f, 32.f))
                {
                    Mode->Hero->ReceiveDamage(ContactDamage*(IsRallied()?1.3f:1.f),DamageSource(TEXT("Gaze")));
                    Mode->Hero->ApplySlow(0.25f, 1.8f);
                }
                AttackCountdown = 4.1f;
            }
        }
        else if (AttackCountdown <= 0.f && bVisible && Distance < 300.f && Mode->TryBeginEnemyAttack(this,1.f,true))
        {
            TelegraphRemaining = 1.f;
            BeginWarningCast();
            TelegraphTarget = Mode->Hero->GetActorLocation();
            const FVector Aim = ToHero.GetSafeNormal2D();
            const FLinearColor PoisonColor(0.5f, 1.4f, 0.2f);
            AddConeWarning(GetActorLocation(),Aim,325.f,32.f,TelegraphRemaining,PoisonColor);
            MoveDirection = FVector::ZeroVector;
        }
    }
    else if (Kind == 11)
    {
        if (bVisible && Distance < 210.f) MoveDirection *= -1.f;
        else if (bVisible && Distance < 360.f) MoveDirection = FVector::ZeroVector;
        if (TelegraphRemaining > 0.f)
        {
            MoveDirection = FVector::ZeroVector;
            TelegraphRemaining -= DeltaSeconds;
            if (TelegraphRemaining <= 0.f)
            {
                CompleteWarningCast();
                if (BossPattern % 2 == 0)
                {
                    for (int32 Side = -1; Side <= 1; Side += 2)
                    {
                        const FVector Position = GetActorLocation() + FVector(Side * 120.f, 0.f, 0.f);
                        Mode->SpawnEnemy(0, &Position);
                    }
                }
                else
                    for (int32 Shot = 0; Shot < 8; ++Shot) FireOrb(ToHero.GetSafeNormal2D().RotateAngleAxis(Shot * 45.f, FVector::UpVector), 290.f);
                ++BossPattern;
                AttackCountdown = 5.5f;
            }
        }
        else if (AttackCountdown <= 0.f && bVisible && Mode->TryBeginEnemyAttack(this,1.05f,true))
        {
            TelegraphRemaining = 1.05f;
            BeginWarningCast();
            if (BossPattern % 2 == 0)
                for (int32 Side = -1; Side <= 1; Side += 2) AddWarning(GetActorLocation() + FVector(Side * 120.f, 0.f, 0.f), 60.f, TelegraphRemaining);
            else AddWarning(GetActorLocation(), 95.f, TelegraphRemaining);
            MoveDirection = FVector::ZeroVector;
        }
    }
    else if (Kind == 5) TickWardenAttack(DeltaSeconds, ToHero, MoveDirection);
}

FName ARogueEnemy::DamageSource(const TCHAR* Attack) const
{
    static const TCHAR* Names[] = {TEXT("Shade"),TEXT("Shield"),TEXT("Spirit"),TEXT("Beast"),TEXT("BronzeRevenant"),
        TEXT("Warden"),TEXT("Harpy"),TEXT("Archer"),TEXT("Gorgon"),TEXT("Hound"),TEXT("Minotaur"),TEXT("Oracle"),TEXT("Asterion"),TEXT("ShieldSkeleton"),TEXT("WhirlBat")};
    return FName(*FString::Printf(TEXT("Enemy.%s.%s"),Names[FMath::Clamp(Kind,0,WhirlBatKind)],Attack));
}

void ARogueEnemy::CancelSpecialAttack(bool bSuccessfulRelease)
{
    ResetMinibossApproach();
    if(!bSuccessfulRelease&&Kind==9&&(HoundPhase==ERogueHoundPhase::Telegraph||HoundPhase==ERogueHoundPhase::Lunge))
    {HoundPhase=ERogueHoundPhase::Recovery;HoundRecoveryRemaining=1.15f;}
    TelegraphRemaining = ChargeRemaining = EliteActiveRemaining = MinibossActiveRemaining = 0.f;
    MinibossHitVictims.Reset();
    if(bSuccessfulRelease)CompleteWarningCast();
    else
    {
        ++WarningCastSerial;
        for(auto& Warning:AttackWarnings)if(Warning.IsValid())Warning->Destroy();
        AttackWarnings.Reset();
    }
    WardenSeals.Reset();
    WardenVolleyDirections.Reset();
    WardenVolleyIndex=0;
    bWardenNextVolleyPending=false;
    if(!bSuccessfulRelease)
    {
        for(auto& Projectile:WardenProjectiles)if(Projectile.IsValid())Projectile->Destroy();
        WardenProjectiles.Reset();
    }
    EliteLaneCenters.Reset();
}

bool ARogueEnemy::DefeatByOdynLightning()
{
    if (bDead || IsActorBeingDestroyed() || !Mode || Mode->Phase!=ERoguePhase::Playing || Mode->bVictoryPending) return false;
    if(Shield>0.f) {ApplyDamageToPools(Shield,TEXT("Pickup.OdynLightningBolt"));return false;}
    ApplyDamageToPools(FMath::Max(0.f,Health),TEXT("Pickup.OdynLightningBolt")); bLastHitFromSummon=false;
    Die();
    return true;
}

bool ARogueEnemy::CanRelocateForPursuit() const
{
    if (bDead || IsActorBeingDestroyed() || !Mode || Mode->Phase!=ERoguePhase::Playing || Mode->bVictoryPending) return false;
    if (HasCommittedAttack()||HasActiveFormation()||ShieldBreakStaggerRemaining>0.f||Kind==9&&HoundPhase!=ERogueHoundPhase::Approach) return false;
    return !Sprite || Sprite->GetAnimationState()!=ERogueAnimationState::Attack || Sprite->IsAnimationFinished();
}

bool ARogueEnemy::RelocateForPursuit(const FVector& Position)
{
    if (!CanRelocateForPursuit()) return false;
    ++WarningCastSerial;
    for(auto& Warning:AttackWarnings)if(Warning.IsValid())Warning->Destroy();
    AttackWarnings.Reset();
    // Apply the same translation path used by world rebasing: cached origins
    // move with the body, while health, status timers, phase, attack cooldowns,
    // ownership and the original actor identity remain untouched.
    ApplyWorldOffset(Position-GetActorLocation(),false);
    return true;
}

void ARogueEnemy::BeginWarningCast()
{
    ++WarningCastSerial;
    WarningCastDuration=TelegraphRemaining;
    for(auto& Warning:AttackWarnings)if(Warning.IsValid())Warning->Destroy();
    AttackWarnings.Reset();
}
void ARogueEnemy::TrackWarning(ARogueWarningSigil* Warning)
{
    if(!Warning)return;
    AttackWarnings.RemoveAll([](const TWeakObjectPtr<AActor>& W){return !W.IsValid();});
    Warning->BindCast(this,WarningCastSerial,WarningCastDuration);
    AttackWarnings.Add(Warning);
}
void ARogueEnemy::CompleteWarningCast(bool bPersistent)
{
    ERogueWarningActiveStyle Style=ERogueWarningActiveStyle::Full;
    if(bPersistent&&Kind==MinibossKind&&MinibossAttack==1)Style=ERogueWarningActiveStyle::StompWave;
    else if(bPersistent&&(Kind==MinibossKind||Kind==3||Kind==6||Kind==9))Style=ERogueWarningActiveStyle::ChargeHead;
    for(auto& Warning:AttackWarnings)if(auto* Effect=Cast<ARogueWarningSigil>(Warning.Get()))Effect->CompleteCast(bPersistent,Style);
}
void ARogueEnemy::AddWarning(const FVector& Location,float Radius,float Duration,FLinearColor Color)
{TrackWarning(ARogueWarningSigil::Spawn(GetWorld(),Location,Radius,Duration,Color));}
void ARogueEnemy::AddConeWarning(FVector Origin,FVector Facing,float Radius,float HalfAngle,float Duration,FLinearColor Color)
{TrackWarning(ARogueWarningSigil::SpawnCone(GetWorld(),Origin,Facing,Radius,HalfAngle,Duration,Color));}
void ARogueEnemy::AddLaneWarning(FVector Start,FVector End,float HalfWidth,float Duration,FLinearColor Color,bool bRoundedEnds)
{TrackWarning(ARogueWarningSigil::SpawnLane(GetWorld(),Start,End,HalfWidth,Duration,Color,bRoundedEnds));}
void ARogueEnemy::AddRingWarning(FVector Center,float InnerRadius,float OuterRadius,float Duration,FLinearColor Color)
{TrackWarning(ARogueWarningSigil::SpawnRing(GetWorld(),Center,InnerRadius,OuterRadius,Duration,Color));}
void ARogueEnemy::AddProjectileWarning(FVector Direction,float Duration,FLinearColor Color,float PreviewLength)
{
    const int32 Extra=Mode?FMath::Clamp(Mode->RunDifficulty.ExtraProjectiles,0,3):0;
    for(int32 Shot=0;Shot<=Extra;++Shot)
    {
        const FVector Aim=Direction.RotateAngleAxis((Shot-Extra*.5f)*6.f,FVector::UpVector).GetSafeNormal2D();
        const FVector Start=GetActorLocation()+Aim*(CollisionRadius+15.f);
        // These are the initial projectile trajectories, not an instantaneous
        // area strike. The width is the hostile projectile's physical radius.
        AddLaneWarning(Start,Start+Aim*PreviewLength,16.f,Duration,Color);
    }
}

FString ARogueEnemy::GetWardenAttackName() const
{
    if (Kind != 5 || bDead) return FString();
    if (WardenRecoveryRemaining > 0.f) return FString::Printf(TEXT("Phase %d / The Warden is exposed"),WardenPhase);
    if (TelegraphRemaining <= 0.f) return FString::Printf(TEXT("Phase %d / The ferryman watches"),WardenPhase);
    const TCHAR* Name = WardenAttack == 0 ? TEXT("Grave Seals / Leave the marked ground") :
        WardenAttack == 1 ? TEXT("Soul Tithe / Find the open passage") :
        WardenAttack == 2 ? TEXT("Ferryman's Wake / Move beside the Warden") :
        WardenAttack == 3 ? TEXT("River of Souls / Follow the opening") : TEXT("Oarbreaker / Leave the marked lanes");
    return FString::Printf(TEXT("Phase %d / %s"),WardenPhase,Name);
}

void ARogueEnemy::BeginWardenWarning(int32 Attack, const FVector& ToHero)
{
    if(Kind!=5||!Mode||!Mode->Hero)return;
    CancelSpecialAttack();
    WardenAttack = Attack;
    WardenOrigin = GetActorLocation();
    WardenAim = ToHero.GetSafeNormal2D();
    if (WardenAim.IsNearlyZero()) WardenAim = FVector::ForwardVector;
    TelegraphTarget = Mode->Hero->GetActorLocation();
    const auto Walkable=[this](const FVector& From,const FVector& To)
    {return RogueSummonNavigation::ClearSegment(From,To,24.f,this);};
    const float WalkBudget=FMath::Max(0.f,Mode->Hero->GetEffectiveMoveSpeed())*.85f;
    WardenPassagePoint=RogueWardenPatterns::FindPassagePoint(WardenOrigin,TelegraphTarget,WalkBudget,Walkable);
    WardenPassageAim=(WardenPassagePoint-WardenOrigin).GetSafeNormal2D();
    if(WardenPassageAim.IsNearlyZero())WardenPassageAim=WardenAim;
    if(Attack==RogueWardenPatterns::AimedBurst)
    {
        const auto Volley=RogueWardenPatterns::BuildVolley(Attack,WardenPhase,0,WardenAim,WardenPassageAim,Mode->RunDifficulty.ExtraProjectiles);
        bool bEscape=false;
        for(float Radius:{100.f,180.f,260.f,340.f})
        {
            if(Radius>WalkBudget)continue;
            for(int32 Step=0;Step<12&&!bEscape;++Step)
            {
                const FVector Candidate=TelegraphTarget+FVector::ForwardVector.RotateAngleAxis(-Step*30.f,FVector::UpVector)*Radius;
                if(!Walkable(TelegraphTarget,Candidate))continue;
                bool bClear=true;
                for(FVector Direction:Volley.Directions)
                {
                    float Fraction=0.f;
                    if(ARogueProjectile::SegmentHitsCircle(WardenOrigin+Direction*(CollisionRadius+15.f),WardenOrigin+Direction*1800.f,Candidate,48.f,Fraction)){bClear=false;break;}
                }
                if(bClear){bEscape=true;break;}
            }
            if(bEscape)break;
        }
        // Narrow banks/bridges must never turn an aimed fan into an unavoidable
        // wall. Use the ring's protected current lane if no walking escape fits.
        if(!bEscape){WardenAttack=Attack=RogueWardenPatterns::Tithe;}
    }
    TelegraphRemaining = RogueWardenPatterns::WarningDuration(Attack,WardenPhase,0);
    BeginWarningCast();
    FRogueAudio::Play(this,Attack==0?TEXT("WardenSealWarn"):Attack==1?TEXT("WardenTitheWarn"):TEXT("WardenWakeWarn"));
    const FLinearColor WarningColor(.72f,.20f,.055f);
    if (Attack == 0)
    {
        WardenSeals.Add(TelegraphTarget);
        if (WardenPhase >= 3)
        {
            const FVector Side(-WardenAim.Y,WardenAim.X,0);
            WardenSeals.Add(TelegraphTarget+Side*325.f+WardenAim*80.f);
            WardenSeals.Add(TelegraphTarget-Side*325.f+WardenAim*80.f);
        }
        for (const FVector& Seal : WardenSeals) AddWarning(Seal,WardenPhase>=3?145.f:165.f,TelegraphRemaining,WarningColor);
    }
    else if(Attack==RogueWardenPatterns::Wake)
    {
        AddConeWarning(WardenOrigin,WardenAim,620.f,34.f,TelegraphRemaining,WarningColor);
    }
    else PrepareWardenVolley();
}

void ARogueEnemy::PrepareWardenVolley()
{
    const auto Volley=RogueWardenPatterns::BuildVolley(WardenAttack,WardenPhase,WardenVolleyIndex,
        WardenAim,WardenPassageAim,Mode?Mode->RunDifficulty.ExtraProjectiles:0);
    WardenVolleyDirections.Reset();WardenVolleySpeed=Volley.Speed;
    const FLinearColor Color(.9f,.25f,.08f);
    for(FVector Direction:Volley.Directions)
    {
        const FVector Start=WardenOrigin+Direction*(CollisionRadius+15.f);
        const int32 Before=AttackWarnings.Num();
        AddLaneWarning(Start,Start+Direction*720.f,16.f,TelegraphRemaining,Color);
        // A saturated global warning budget may omit a ray, but must never
        // leave a damaging boss projectile without its promised windup.
        if(AttackWarnings.Num()>Before)WardenVolleyDirections.Add(Direction);
    }
}

void ARogueEnemy::ReleaseWardenAttack()
{
    if(Kind!=5||!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||bDead||Mode->bVictoryPending)return;
    const auto InAttack = [this](FVector Position,float Radius)
    {
        if (WardenAttack == 2) return PointInCone(WardenOrigin,WardenAim,Position,620.f+Radius,34.f);
        const float SealRadius = WardenPhase>=3 ? 145.f : 165.f;
        for (const FVector& Seal : WardenSeals)
            if (FVector::DistSquared2D(Position,Seal)<=FMath::Square(SealRadius+Radius)) return true;
        return false;
    };
    if (WardenAttack==RogueWardenPatterns::Tithe||WardenAttack==RogueWardenPatterns::Spiral||WardenAttack==RogueWardenPatterns::AimedBurst)
    {
        WardenProjectiles.RemoveAll([](const auto& Weak){return !Weak.IsValid()||Weak->IsActorBeingDestroyed();});
        const FName Source=DamageSource(WardenAttack==RogueWardenPatterns::Tithe?TEXT("SoulTithe"):
            WardenAttack==RogueWardenPatterns::Spiral?TEXT("RiverOfSouls"):TEXT("Oarbreaker"));
        for (const FVector& Direction:WardenVolleyDirections)
        {
            if(auto* Orb=ARogueProjectile::SpawnBounded(GetWorld(),WardenOrigin+Direction*(CollisionRadius+15.f)))
            {
                // Directions already contain difficulty multishot. Do not apply
                // FireOrb's spread again or fill the authored escape passage.
                Orb->Initialize(Direction,ContactDamage*1.2f,0,true,WardenVolleySpeed);
                Orb->SetDamageSource(Source);WardenProjectiles.Add(Orb);
            }
        }
        ARogueVFXSystem::Impact(this,ERogueVFXSchool::Hades,WardenOrigin,190.f);
        CompleteWarningCast();
        ++WardenVolleyIndex;
        if(WardenVolleyIndex<RogueWardenPatterns::VolleyCount(WardenAttack,WardenPhase))
        {
            TelegraphRemaining=RogueWardenPatterns::WarningDuration(WardenAttack,WardenPhase,WardenVolleyIndex);
            // Keep the completed warning's full release frame visible. Starting
            // the next cast here would destroy it before the renderer sees 100%.
            bWardenNextVolleyPending=true;return;
        }
    }
    else
    {
        const FName Source = DamageSource(WardenAttack == 0 ? TEXT("GraveSeal") : TEXT("FerrymanWake"));
        const float Damage = ContactDamage*(WardenAttack==0 ? 1.35f : 1.2f);
        if (InAttack(Mode->Hero->GetActorLocation(),24.f)) Mode->Hero->ReceiveDamage(Damage,Source);
        if (Mode->Summons)
            for (ARogueSummon* Ally : Mode->Summons->GetPool())
                if (IsValid(Ally) && Ally->IsActive() && InAttack(Ally->GetActorLocation(),Ally->GetCollisionRadius())) Ally->ReceiveDamage(Damage);
        if (WardenAttack == 0)
            for (const FVector& Seal : WardenSeals) ARogueVFXSystem::Impact(this,ERogueVFXSchool::Hades,Seal,WardenPhase>=3?290.f:330.f);
        else ARogueVFXSystem::Link(this,TEXT("ShadesOfStyx"),WardenOrigin,WardenOrigin+WardenAim*620.f,140.f);
    }
    CancelSpecialAttack(true);
    ++BossPattern;
    // No contact damage or second cast in this opening; melee and army builds can retaliate.
    WardenRecoveryRemaining = WardenPhase==1 ? 1.9f : WardenPhase==2 ? 1.6f : 1.35f;
    AttackCountdown = WardenRecoveryRemaining;
}

void ARogueEnemy::TickWardenAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection)
{
    const int32 DesiredPhase = RogueEncounterDirector::WardenPhaseForHealth(Health/FMath::Max(1.f,MaxHealth));
    if (DesiredPhase > WardenPhase)
    {
        CancelSpecialAttack();
        WardenPhase = DesiredPhase;
        BossPattern = DesiredPhase==2 ? 2 : 0;
        WardenRecoveryRemaining = 1.f;
        AttackCountdown = WardenRecoveryRemaining;
        Mode->Announce(WardenPhase == 2 ? TEXT("WARDEN / The broken oar awakens") : TEXT("WARDEN / The river demands its final tithe"),3.f);
        FRogueAudio::Play(this,TEXT("WardenPhase"));
        ARogueVFXSystem::Impact(this,ERogueVFXSchool::Hades,GetActorLocation(),250.f);
    }
    if (WardenRecoveryRemaining > 0.f)
    {
        WardenRecoveryRemaining = FMath::Max(0.f,WardenRecoveryRemaining-DeltaSeconds);
        MoveDirection = FVector::ZeroVector;
        return;
    }
    if(bWardenNextVolleyPending)
    {
        bWardenNextVolleyPending=false;
        MoveDirection=FVector::ZeroVector;
        BeginWarningCast();PrepareWardenVolley();return;
    }
    if (TelegraphRemaining > 0.f)
    {
        MoveDirection = FVector::ZeroVector;
        TelegraphRemaining -= DeltaSeconds;
        if (TelegraphRemaining <= 0.f) ReleaseWardenAttack();
        return;
    }
    const float Distance = ToHero.Size2D();
    if (Distance < 280.f) MoveDirection *= .15f;
    if (AttackCountdown <= 0.f && Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f))
    {
        const int32 Attack = RogueWardenPatterns::AttackForBeat(WardenPhase,BossPattern);
        BeginWardenWarning(Attack,ToHero);
        MoveDirection = FVector::ZeroVector;
    }
}

void ARogueEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bDead)
    {
        if (!Mode || Mode->Phase == ERoguePhase::Playing || Mode->Phase == ERoguePhase::Defeat || Mode->Phase == ERoguePhase::Victory)
        {
            DeathRemaining -= DeltaSeconds;
            if (DeathRemaining <= 0.f) Destroy();
        }
        return;
    }
    if (!Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing || Mode->bVictoryPending) return;
    ContactCountdown = FMath::Max(0.f, ContactCountdown - DeltaSeconds);
    ShieldBreakStaggerRemaining=FMath::Max(0.f,ShieldBreakStaggerRemaining-DeltaSeconds);
    RallyRemaining=FMath::Max(0.f,RallyRemaining-DeltaSeconds);
    HitFlashRemaining = FMath::Max(0.f, HitFlashRemaining - DeltaSeconds);
    HexRemaining = FMath::Max(0.f, HexRemaining - DeltaSeconds);
    if (HexRemaining <= 0.f) HexDamageBonus = 0.f;
    if (SlowRemaining > 0.f)
    {
        SlowRemaining -= DeltaSeconds;
        if (SlowRemaining <= 0.f) SlowFraction = 0.f;
    }
    if (BleedRemaining > 0.f)
    {
        const float BleedingTime = FMath::Min(DeltaSeconds, BleedRemaining);
        BleedRemaining -= DeltaSeconds;
        BleedTickCountdown -= DeltaSeconds;
        ApplyDamageToPools(BleedPerSecond*BleedingTime*(HexRemaining>0.f?1.f+HexDamageBonus:1.f),
            BleedSourceId,false,BleedSecondarySourceId,BleedSecondaryFraction);
        if (BleedTickCountdown <= 0.f) { HitFlashRemaining = 0.08f; BleedTickCountdown = 0.5f; }
        if (Health <= 0.f) { bLastHitFromSummon = bBleedFromSummon; Die(); return; }
        if (BleedRemaining <= 0.f) BleedPerSecond = 0.f;
    }
    const FLinearColor Status = HexRemaining > 0.f ? FLinearColor(.85f,.5f,1.2f) :
        SlowRemaining > 0.f ? FLinearColor(.5f,.85f,1.2f) : IsRallied()?FLinearColor(.65f,1.1f,1.35f):BaseTint;
    const FLinearColor Feedback = HitFlashRemaining > 0.f ? FLinearColor(1.35f,1.25f,.9f) : Status;
    Sprite->SetTint(TelegraphRemaining > 0.f ? FLinearColor(1.8f,.35f,.15f) :
        FMath::Lerp(BaseTint, Feedback, ARogueHero::EffectsStrength(this)));

    FVector Position = GetActorLocation();
    const FVector ToHero = Mode->Hero->GetActorLocation() - Position;
    const FVector PursuitTarget=IsFlyingKind(Kind)?Mode->Hero->GetActorLocation():ARogueArena::FindGroundSteeringTarget(Position,Mode->Hero->GetActorLocation(),CollisionRadius,this);
    FVector Direction = (PursuitTarget-Position).GetSafeNormal2D();
    const float PreviousTelegraph = TelegraphRemaining;
    TickSpecialAttack(DeltaSeconds, ToHero, Direction);
    bOwnsMovementThisTick=TickFormationMovement(DeltaSeconds,Direction)||Kind==9;
    if(IsActorBeingDestroyed())return;
    if(ShieldBreakStaggerRemaining>0.f) {Direction=ShieldBreakRetreatDirection;bOwnsMovementThisTick=true;}
    if (PreviousTelegraph <= 0.f && TelegraphRemaining > 0.f)
    {
        Sprite->SetWorldFacing(ToHero);
        // Release frame 2 of 4 starts when the full ground warning expires.
        const float ReleaseFraction = Sprite->GetAttackReleaseTime(1.f);
        Sprite->PlayAnimation(ERogueAnimationState::Attack, true, TelegraphRemaining / FMath::Max(.1f, ReleaseFraction));
    }
    if (Mode->Phase != ERoguePhase::Playing) return;
    // The miniboss owns its terrain-stopped charge and has no incidental
    // contact damage during its approach, warning or exposed recovery.
    if(Kind==MinibossKind) return;
    if (TelegraphRemaining <= 0.f && ChargeRemaining <= 0.f)
    {
        if (!bOwnsMovementThisTick&&!IsFlyingKind(Kind)&&Kind != 5 && !IsEliteKind(Kind) && Mode->Summons)
            if (ARogueSummon* Ally = Mode->Summons->FindNearestAlly(Position, 220.f))
                if (FVector::DistSquared2D(Position, Ally->GetActorLocation()) < ToHero.SizeSquared2D())
                    Direction = (ARogueArena::FindGroundSteeringTarget(Position,Ally->GetActorLocation(),CollisionRadius,this)-Position).GetSafeNormal2D();
        FVector Separation = FVector::ZeroVector;
        for (ARogueEnemy* Other : Mode->Enemies)
        {
            if (!IsValid(Other) || Other == this || Other->bDead) continue;
            FVector Away = Position - Other->GetActorLocation();
            const float RequiredDistance = CollisionRadius + Other->CollisionRadius + 8.f;
            const float SquaredDistance = Away.SizeSquared2D();
            if (SquaredDistance < RequiredDistance * RequiredDistance)
            {
                if(SquaredDistance<1.f)Away=FVector(1,0,0).RotateAngleAxis((GetUniqueID()%17)*21.17f,FVector::UpVector);
                Separation += Away.GetSafeNormal2D() * (1.f - FMath::Sqrt(SquaredDistance) / RequiredDistance);
            }
        }
        Direction = (Direction + Separation * (bOwnsMovementThisTick?.45f:1.8f)).GetClampedToMaxSize(IsFlyingKind(Kind)?1.35f:1.f);
    }
    if(Kind==9&&HoundPhase==ERogueHoundPhase::Recovery||
        Kind==ShieldSkeletonKind&&(TelegraphRemaining>0.f||ShieldMeleeRecoveryRemaining>0.f))Direction=FVector::ZeroVector;
    if(ShieldBreakStaggerRemaining>0.f)Direction=ShieldBreakRetreatDirection;
    if (Kind == 5 && WardenRecoveryRemaining > 0.f) Direction = FVector::ZeroVector;
    if(IsEliteKind(Kind)&&(TelegraphRemaining>0.f||EliteRecoveryRemaining>0.f||EliteActiveRemaining>0.f)) Direction=FVector::ZeroVector;
    const float BossSlowScale = Kind == 5 ? 0.5f : 1.f;
    const float MotionSpeed=ShieldBreakStaggerRemaining>0.f?110.f:MoveSpeed*(IsRallied()?1.35f:1.f)*(1.f-SlowFraction*BossSlowScale);
    const FVector Displacement = Direction * MotionSpeed * FMath::Min(DeltaSeconds, 0.1f);
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Displacement.Size2D() / 18.f));
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        Position = ResolveEnemyMovement(Position, Position + Displacement / Steps);
        const bool bContactAllowed = (Kind != 5 || (WardenRecoveryRemaining <= 0.f && TelegraphRemaining <= 0.f))&&
            (!IsEliteKind(Kind)||(TelegraphRemaining<=0.f&&EliteRecoveryRemaining<=0.f&&EliteActiveRemaining<=0.f))&&
            Kind!=ShieldSkeletonKind&&ShieldBreakStaggerRemaining<=0.f&&(Kind!=9||HoundPhase==ERogueHoundPhase::Lunge);
        if (bContactAllowed && !IsFlyingKind(Kind) && ContactCountdown <= 0.f && Mode->Summons)
            if (ARogueSummon* Ally = Mode->Summons->FindNearestAlly(Position, CollisionRadius + 20.f))
            {
                Ally->ReceiveDamage(ContactDamage*(IsRallied()?1.3f:1.f));
                ContactCountdown = .8f;
                if (TelegraphRemaining <= 0.f && ChargeRemaining <= 0.f)
                {
                    Sprite->SetWorldFacing(Ally->GetActorLocation()-Position);
                    Sprite->PlayAnimation(ERogueAnimationState::Attack, true, .38f);
                }
            }
        if (bContactAllowed && ContactCountdown <= 0.f && FVector::DistSquared2D(Position, Mode->Hero->GetActorLocation()) < FMath::Square(CollisionRadius + 24.f))
        {
            if (TelegraphRemaining <= 0.f && ChargeRemaining <= 0.f)
            {
                Sprite->SetWorldFacing(ToHero);
                Sprite->PlayAnimation(ERogueAnimationState::Attack, true, .38f);
            }
            Mode->Hero->ReceiveDamage(ContactDamage*(IsRallied()?1.3f:1.f),DamageSource(ChargeRemaining>0.f ? TEXT("Charge") : TEXT("Contact")));
            ContactCountdown = 0.8f;
            if(Kind==WhirlBatKind&&Formation.Role==ERogueEnemyFormationRole::BatSpiral&&Formation.DepartureAge<0.f)
            {Formation.DepartureAge=Formation.Age;Formation.DepartureRadius=FVector::Dist2D(Position,Formation.Anchor);Formation.Phase=ERogueEnemyFormationPhase::Departure;}
        }
    }
    SetActorLocation(Position);
    if(Shield>0.f&&ShieldSprite) {ShieldSprite->SetFacing(Sprite->GetRelativeScale3D().X);ShieldSprite->SetTint(Sprite->SpriteTint);UpdateShieldVisual();}
}
