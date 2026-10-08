#include "RogueEnemy.h"
#include "RogueCausewayCorpses.h"
#include "RogueMaps.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueCausewayArt.h"
#include "RogueWorldProjection.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueEncounterDirector.h"
#include "RogueRunReport.h"
#include "RoguePassageBalance.h"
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

const UMeshComponent* ARogueEnemy::GetVisibleBodyComponent() const
{
    if(IsHidden()||IsActorBeingDestroyed())return nullptr;
    const auto Visible=[](const UMeshComponent* Body)
    {return IsValid(Body)&&Body->IsRegistered()&&Body->IsVisible()&&!Body->bHiddenInGame;};
    if(Visible(CausewayArt))return CausewayArt;
    if(Visible(DunesArt))return DunesArt;
    return Visible(Sprite)?Sprite.Get():nullptr;
}

float ARogueEnemy::GetVisibleBodyStandingWidth() const
{
    const UMeshComponent* Body=GetVisibleBodyComponent();
    if(!Body)return 0.f;
    if(Body==CausewayArt.Get())
        if(const auto* Sheet=RogueCausewayArt::Sheet(GetCausewayArtName()))
        {
            const auto& Standing=Sheet->Frames[0];
            return CausewayArtSize.X*(Standing.MaxX-Standing.MinX)/Standing.W;
        }
    if(Body==DunesArt.Get())return GetDunesStandingWidth();
    return Sprite?Sprite->GetSpriteWidth():0.f;
}

bool ARogueEnemy::GetVisibleBodyOverheadAnchor(FVector& Top) const
{
    Top=FVector::ZeroVector;
    const UMeshComponent* Body=GetVisibleBodyComponent();
    if(!Body)return false;
    float LocalTop=-50.f;
    if(Body==CausewayArt.Get())
        if(const auto* Sheet=RogueCausewayArt::Sheet(GetCausewayArtName()))
        {
            // Anchor to the standing silhouette, not transparent canvas padding
            // reserved for raised weapons. The fixed first pose prevents bar bobbing.
            const auto& Standing=Sheet->Frames[0];
            LocalTop=((Standing.MinY-Standing.Y)/Standing.H-.5f)*100.f;
        }
    Top=Body->GetComponentTransform().TransformPosition(FVector(0,LocalTop,0));
    const FVector ScreenRight=RogueWorldProjection::Right();
    Top-=ScreenRight*FVector::DotProduct(Top-GetActorLocation(),ScreenRight);
    return !Top.ContainsNaN();
}

void ARogueEnemy::BeginPlay()
{
    Super::BeginPlay();
    Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this));
    if(RootComponent)SeparationTransformHandle=RootComponent->TransformUpdated.AddWeakLambda(this,
        [this](USceneComponent*,EUpdateTransformFlags,ETeleportType)
        {if(IsValid(Mode))Mode->NotifyEnemySeparationMoved(this);});
    if(Mode)Mode->InvalidateEnemySeparation();
}

void ARogueEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
    if(RootComponent)RootComponent->TransformUpdated.Remove(SeparationTransformHandle);
    if(IsValid(Mode))Mode->InvalidateEnemySeparation();
    CancelDunesAttack();
    CancelCausewayAttack();
    Super::EndPlay(Reason);
}

void ARogueEnemy::Initialize(int32 InKind, float DifficultyScale)
{
    ResetMinibossApproach();
    Kind = FMath::Clamp(InKind, 0, AeacusKind);
    DunesLateVariant=ERogueDunesLateVariant::None;
    const FRogueEnemySpec Spec = Mode && Mode->EnemyArchetypes.IsValidIndex(Kind) ? Mode->EnemyArchetypes[Kind] : IsCausewayKind(Kind)?RogueCausewayCombat::Archetype(Kind):FRogueEnemySpec();
    const float Progress=Mode ? Mode->RunTime/FMath::Max(5.f,Mode->RunDuration) : 0.f;
    const FRogueDifficultyEffects Challenge=Mode?Mode->RunDifficulty:FRogueDifficultyEffects();
    const float HealthScale=DifficultyScale*(Mode?RoguePassageBalance::HealthGrowth(Mode->GetActiveMapId(),Progress):1.f);
    MaxHealth = FMath::Max(1.f, Spec.BaseHealth * HealthScale * RogueEncounterDirector::DurabilityForStage(Kind,Progress) * Challenge.HealthMultiplier);
    const bool bDunesOrdinary=Mode&&Mode->IsAshenDunes()&&((Kind>=DuneHopliteKind&&Kind<=SandboundShadeKind)||Kind==ShieldSkeletonKind);
    if(bDunesOrdinary)MaxHealth*=RogueMaps::OrdinaryHealth(Progress);
    Health = MaxHealth;
    HealthRoundingRemainder=0.;HealthRoundingSnapshot=Health;HealthRoundingMaxSnapshot=MaxHealth;
    MaxShield=Kind==ShieldSkeletonKind?FMath::Max(1.f,Spec.BaseShield*HealthScale*RogueEncounterDirector::DurabilityForStage(Kind,Progress)*Challenge.HealthMultiplier):0.f;
    if(bDunesOrdinary)MaxShield*=RogueMaps::OrdinaryHealth(Progress);
    Shield=MaxShield; ShieldBreakStaggerRemaining=0.f; ShieldBreakRetreatDirection=FVector::ZeroVector; ShieldMeleeRecoveryRemaining=0.f; ShieldVisualStage=INDEX_NONE;
    CloseMeleeImpactRemaining=CloseMeleeRecoveryRemaining=CloseMeleeCooldownRemaining=0.f;
    bCloseMeleeOwnsVisual=false;CloseMeleeOrigin=GetActorLocation();CloseMeleeAim=FVector::ForwardVector;
    MoveSpeed = FMath::Max(0.f, Spec.MoveSpeed) * FMath::Min(1.35f, 0.9f + DifficultyScale * 0.1f) * Challenge.MoveSpeedMultiplier;
    ContactDamage = FMath::Max(0.f, Spec.ContactDamage) * FMath::Min(1.65f, 0.9f + DifficultyScale * 0.1f)*RogueEncounterDirector::DamageForStage(Kind,Progress) * Challenge.DamageMultiplier;
    if(bDunesOrdinary)ContactDamage*=1.1f;
    CollisionRadius = FMath::Max(1.f, Spec.Radius);
    if(Mode)Mode->InvalidateEnemySeparation();
    PhysicalResistance = FMath::Clamp(Spec.PhysicalResistance, 0.f, 0.95f);
    TypeResistances=Spec.TypeResistances;
    Burning=Electrified=Frost=Decay=FActiveStatus();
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
    if (Kind == 5) { WardenPhase=1;bWardenPhasePatternComplete=false;BossPattern=0;AttackCountdown = 2.4f; WardenRecoveryRemaining = 2.4f; }
    if (Kind==MinibossKind) {AttackCountdown=2.4f;MinibossRecoveryRemaining=2.4f;MinibossOrigin=GetActorLocation();}
    InitializeDunes();
    InitializeCauseway(DifficultyScale);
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
    FRogueDamageHit Hit=RogueDamage::LegacyHit(Amount,bPhysical,SourceId,bFromSummon);
    Hit.BleedDPS=BleedDamagePerSecond;Hit.SecondaryBleedSource=SecondaryBleedSource;Hit.SecondaryBleedDPS=SecondaryBleedDPS;
    Hit.bCritical=bCritical;TakeTypedHit(Hit);
}

float ARogueEnemy::GetResistance(ERogueDamageType Type) const
{
    return FMath::Clamp(TypeResistances.Get(Type)+(Type==ERogueDamageType::Physical?PhysicalResistance:0.f),-1.f,.95f);
}

void ARogueEnemy::TakeTypedHitFrom(const FVector& AttackOrigin,const FRogueDamageHit& Hit)
{
    FRogueDamageHit Directed=Hit;
    if(Hit.Type==ERogueDamageType::Physical)Directed.Amount*=GetCausewayArmorMultiplier(AttackOrigin);
    if(Hit.Type==ERogueDamageType::Physical&&IsShieldRaised()&&PointInCone(GetActorLocation(),EliteFacing,AttackOrigin,100000.f,EliteShieldHalfAngle))
        Directed.Amount*=.35f;
    TakeTypedHit(Directed);
}

void ARogueEnemy::TakeTypedHit(const FRogueDamageHit& InHit)
{
    FRogueDamageHit Hit=InHit;
    if(bDead||IsActorBeingDestroyed()||!Mode||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending||!FMath::IsFinite(Hit.Amount)||Hit.Amount<=0.f)return;
    if(Hit.bIsEcho)
    {
        // Echoes are damage-only descendants. Sanitize at the common damage
        // boundary so every delivery path obeys the same no-recursion contract.
        Hit.bAllowEquipmentProcs=false;Hit.bAllowStatus=false;Hit.bAllowEcho=false;Hit.BleedDPS=0.f;
        Hit.SecondaryBleedSource=NAME_None;Hit.SecondaryBleedDPS=0.f;Hit.Status=FRogueStatusPayload();
    }
    const double LifeBeforeItemHit=GetPreciseHealth();const float ShieldBeforeItemHit=Shield;
    const bool bBleedingBeforeItemHit=IsBleeding(),bBurningBeforeItemHit=Burning.Remaining>0.f;
    if(Mode->Hero)Mode->Hero->NamedItemState.ModifyHit(Mode,this,Hit);
    if(Mode->Divinity)Mode->Divinity->QueuePowerHitEcho(this,Hit);
    const bool bPeriodic=EnumHasAnyFlags(Hit.Delivery,ERogueDamageDelivery::DamageOverTime);
    const float Bonus=!Hit.bTypeBonusApplied&&Mode->Hero?Mode->Hero->Stats.DamageTypeBonuses.Get(Hit.Type):0.f;
    const float ShockBonus=Hit.Type==ERogueDamageType::Lightning&&Electrified.Remaining>0.f?Electrified.Magnitude:0.f;
    float Amount=RogueDamage::ResolveAmount(Hit.Amount,Bonus,GetResistance(Hit.Type),ShockBonus);
    if(Mode->Divinity)Amount*=Mode->Divinity->GetEvolutionTargetDamageMultiplier(Hit.SourceId,this);
    if(HexRemaining>0.f)Amount*=1.f+HexDamageBonus;
    if(IsDunesCoreExposed())Amount*=1.3f;
    if(!bPeriodic&&!Hit.bFromSummon&&Mode->Hero&&Health<MaxHealth*.35f)
    {
        float ExecuteMultiplier=Mode->Hero->Stats.ExecuteDamageMultiplier;
        // Impale belongs to the innate spear attack, not the shared execute pool.
        if(Mode->Divinity&&Mode->Hero->GetActiveWeapon()==ERogueWeapon::Spear&&Hit.SourceId==URogueRunReport::WeaponSource(ERogueWeapon::Spear)&&EnumHasAnyFlags(Hit.Delivery,ERogueDamageDelivery::Weapon))
            ExecuteMultiplier+=.20f*Mode->Divinity->GetValue(TEXT("Spear.Impale"));
        Amount*=FMath::Max(1.f,ExecuteMultiplier);
    }
    bLastHitFromSummon=Hit.bFromSummon;
    const bool bShielded=Shield>0.f;
    ApplyDamageToPools(Amount,Hit.SourceId,Hit.bCritical&&!bPeriodic,NAME_None,0.f,Hit.Type,Hit.Delivery);
    if(!bPeriodic)
    {
        HitFlashRemaining=.10f;
        if(!HasCommittedAttack()&&ShieldBreakStaggerRemaining<=0.f)Sprite->PlayAnimation(ERogueAnimationState::Hit,false);
    }
    // Preserve the existing strongest bleed. Its stored DPS includes its physical type bonus once.
    if(!bPeriodic&&Hit.BleedDPS>0.f)
    {
        const float HarvestScale=Mode->Hero&&Mode->Hero->HasKeystone(TEXT("Hoplite.BloodHarvest"))?1.25f:1.f;
        const float PhysicalScale=Mode->Hero?FMath::Max(0.f,1.f+Mode->Hero->Stats.DamageTypeBonuses.Physical):1.f;
        const float BleedDPS=Hit.BleedDPS*HarvestScale*PhysicalScale;
        if(BleedDPS>=BleedPerSecond)
        {
            bBleedFromSummon=Hit.bFromSummon;BleedSourceId=Hit.SourceId;BleedSecondarySourceId=Hit.SecondaryBleedSource;
            BleedSecondaryFraction=Hit.SecondaryBleedSource.IsNone()?0.f:FMath::Clamp(Hit.SecondaryBleedDPS/FMath::Max(.001f,Hit.BleedDPS),0.f,1.f);
        }
        BleedPerSecond=FMath::Max(BleedPerSecond,BleedDPS);BleedRemaining=3.f;
    }
    // A shield-breaking hit cannot immediately poison, freeze, or shock the protected body.
    if(!bPeriodic&&!bShielded&&Health>0.f&&Hit.bAllowStatus)ApplyStatus(Hit.Status,Hit.SourceId,Hit.bFromSummon);
    if(Health<=0.f)Die(Hit.bIsEcho);
    if(Mode->Hero)Mode->Hero->NamedItemState.AfterHit(Mode,this,Hit,LifeBeforeItemHit,ShieldBeforeItemHit,bBleedingBeforeItemHit,bBurningBeforeItemHit);
}

void ARogueEnemy::ApplyStatus(const FRogueStatusPayload& Payload,FName SourceId,bool bFromSummon)
{
    if(bDead||Shield>0.f||!Mode||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending||!FMath::IsFinite(Payload.Duration)||Payload.Duration<=0.f)return;
    const float Chance=FMath::IsFinite(Payload.Chance)?FMath::Clamp(Payload.Chance,0.f,1.f):0.f;
    if(Chance<=0.f||(Chance<1.f&&Mode->RunRandom.FRand()>=Chance))return;
    FActiveStatus* Active=nullptr;
    switch(Payload.Effect)
    {
    case ERogueStatusEffect::Burning:Active=&Burning;break;case ERogueStatusEffect::Electrified:Active=&Electrified;break;
    case ERogueStatusEffect::Frost:Active=&Frost;break;case ERogueStatusEffect::Decay:Active=&Decay;break;default:return;
    }
    const float Duration=FMath::Clamp(Payload.Duration,.05f,12.f);
    const bool Periodic=Payload.Effect==ERogueStatusEffect::Burning||Payload.Effect==ERogueStatusEffect::Decay;
    const ERogueDamageType Type=Payload.Effect==ERogueStatusEffect::Burning?ERogueDamageType::Fire:ERogueDamageType::Magic;
    const float Bonus=Mode->Hero?Mode->Hero->Stats.DamageTypeBonuses.Get(Type):0.f;
    const float DPS=FMath::IsFinite(Payload.DPS)?FMath::Max(0.f,Payload.DPS)*FMath::Max(0.f,1.f+Bonus):0.f;
    const float Limit=Payload.Effect==ERogueStatusEffect::Electrified?.3f:(IsMajorBossKind(Kind)?.25f:.65f);
    const float Magnitude=FMath::IsFinite(Payload.Magnitude)?FMath::Clamp(Payload.Magnitude,0.f,Limit):0.f;
    const float Strength=Periodic?DPS:Magnitude,Previous=Periodic?Active->DPS:Active->Magnitude;
    if(Strength<=0.f)return;
    // A weaker, unrelated source cannot extend or steal a stronger source's credited effect.
    if(Active->Remaining>0.f&&Strength<Previous&&Active->SourceId!=SourceId)return;
    if(Active->Remaining<=0.f||Strength>=Previous)
    {Active->DPS=DPS;Active->Magnitude=Magnitude;Active->SourceId=SourceId;Active->bFromSummon=bFromSummon;}
    Active->Remaining=FMath::Max(Active->Remaining,Duration);
}

float ARogueEnemy::GetStatusRemaining(ERogueStatusEffect Effect) const
{
    switch(Effect)
    {case ERogueStatusEffect::Burning:return Burning.Remaining;case ERogueStatusEffect::Electrified:return Electrified.Remaining;
    case ERogueStatusEffect::Frost:return Frost.Remaining;case ERogueStatusEffect::Decay:return Decay.Remaining;default:return 0.f;}
}

void ARogueEnemy::TickStatuses(float DeltaSeconds)
{
    if(!FMath::IsFinite(DeltaSeconds)||DeltaSeconds<=0.f)return;
    auto TickDamage=[&](FActiveStatus& Active,ERogueDamageType Type)
    {
        if(bDead||Active.Remaining<=0.f)return;
        const float Duration=FMath::Min(DeltaSeconds,Active.Remaining);
        Active.Remaining=FMath::Max(0.f,Active.Remaining-DeltaSeconds);
        FRogueDamageHit Hit;Hit.Amount=Active.DPS*Duration;Hit.Type=Type;Hit.SourceId=Active.SourceId;
        Hit.bFromSummon=Active.bFromSummon;Hit.bTypeBonusApplied=true;Hit.bAllowStatus=false;
        Hit.Delivery=RogueDamage::DeliveryForSource(Active.SourceId)|ERogueDamageDelivery::DamageOverTime;
        TakeTypedHit(Hit);
    };
    TickDamage(Burning,ERogueDamageType::Fire);TickDamage(Decay,ERogueDamageType::Magic);
    Electrified.Remaining=FMath::Max(0.f,Electrified.Remaining-DeltaSeconds);
    Frost.Remaining=FMath::Max(0.f,Frost.Remaining-DeltaSeconds);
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

void ARogueEnemy::Die(bool bSuppressGameplayKillEffects)
{
    if (bDead) return;
    const bool bRewards=HasCausewayRewards();
    if(bRewards&&IsCausewayKind(Kind)&&!IsEliteKind(Kind)&&!IsMajorBossKind(Kind)&&Kind!=GraveCantorKind&&Kind!=EclipseHierophantKind)
        RogueCausewayCorpses::Record(Mode,Kind,GetActorLocation());
    bDead = true;
    ReleaseFormation();UpdateShieldVisual();
    CancelSpecialAttack();
    Sprite->PlayAnimation(ERogueAnimationState::Death, true);
    Sprite->SetTint(BaseTint);
    DeathRemaining = Sprite->GetAnimationDuration(ERogueAnimationState::Death) + .25f;
    FRogueAudio::Play(this, TEXT("EnemyDeath"));
    // Echoes receive ordinary defeat/loot credit, but remain damage-only:
    // their killing blows cannot heal, generate resources, spread statuses,
    // or start another gameplay proc through the on-kill hooks.
    if (!bSuppressGameplayKillEffects&&bRewards)
    {
        if (Mode && Mode->Hero) Mode->Hero->ReceiveKill(this);
        if (Mode && Mode->Divinity) Mode->Divinity->OnEnemyKilled(GetActorLocation(), IsBleeding(), IsHexed(), bLastHitFromSummon);
    }
    if (Mode&&bRewards) Mode->EnemyDefeated(this);
}

void ARogueEnemy::ApplyWorldOffset(const FVector& InOffset, bool bWorldShift)
{
    Super::ApplyWorldOffset(InOffset, bWorldShift);
    if(bDivineSparkGuard)DivineSparkGuardHome+=InOffset;
    // World offsets bypass SceneComponent::TransformUpdated. Pursuit uses this
    // same path, so update the broad phase immediately for both translations.
    if(IsValid(Mode))Mode->NotifyEnemySeparationMoved(this);
    TelegraphTarget += InOffset;
    CloseMeleeOrigin+=InOffset;
    DunesPreviousVisualLocation+=InOffset;
    DunesOrigin+=InOffset;DunesEnd+=InOffset;
    for(auto& Footprint:DunesFootprints){Footprint.A+=InOffset;if(Footprint.Shape!=2)Footprint.B+=InOffset;}
    CausewayOrigin+=InOffset;CausewayEnd+=InOffset;CausewayPreviousVisualLocation+=InOffset;
    for(auto& Footprint:CausewayFootprints){Footprint.A+=InOffset;if(Footprint.Shape!=ERogueCausewayShape::Cone)Footprint.B+=InOffset;}
    for(auto& Shot:CausewayShots)Shot.Origin+=InOffset;
    for(auto& Point:CausewaySummonPoints)Point+=InOffset;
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
    if(IsFlyingKind(Kind)) return; // Flyers use a visible close swipe, never a ranged shot.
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
            else if(Kind==2||Kind==11) Orb->SetCasterProjectileVisual();
        }
    }
}

void ARogueEnemy::TickSpecialAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection)
{
    if(IsCausewayConstruct()){MoveDirection=FVector::ZeroVector;TickCausewayConstruct(DeltaSeconds);return;}
    const float Distance = ToHero.Size2D();
    const bool bVisible = Mode->Hero->IsPointInCombatView(GetActorLocation(), 25.f);
    AttackCountdown -= DeltaSeconds;
    // Contact has its own cadence. A ranged cast, charge, or recovery must keep
    // progressing even when an immediate nearby strike is eligible this frame.
    TickCloseMelee(DeltaSeconds,MoveDirection);
    if(Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending)return;
    if(IsCausewayKind(Kind)){TickCausewayAttack(DeltaSeconds,ToHero,MoveDirection);return;}
    if(IsFlyingKind(Kind)) return;
    if(IsDunesKind(Kind)){TickDunesAttack(DeltaSeconds,ToHero,MoveDirection);return;}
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
    if(IsCausewayKind(Kind))return FName(*FString::Printf(TEXT("Enemy.%s.%s"),*RogueCausewayCombat::Name(Kind).ToString(),Attack));
    static const TCHAR* Names[] = {TEXT("Shade"),TEXT("Shield"),TEXT("Spirit"),TEXT("Beast"),TEXT("BronzeRevenant"),
        TEXT("Warden"),TEXT("Harpy"),TEXT("Archer"),TEXT("Gorgon"),TEXT("Hound"),TEXT("Minotaur"),TEXT("Oracle"),TEXT("Asterion"),TEXT("ShieldSkeleton"),TEXT("WhirlBat"),TEXT("DuneHoplite"),TEXT("SandScorpion"),TEXT("EmberLamia"),TEXT("BronzeSentinel"),TEXT("SandboundShade"),
        TEXT("SpearCommander"),TEXT("ScorpionKing"),TEXT("OracleLamia"),TEXT("BronzeGuardian"),TEXT("Talos")};
    return FName(*FString::Printf(TEXT("Enemy.%s.%s"),Names[FMath::Clamp(Kind,0,TalosKind)],Attack));
}

void ARogueEnemy::CancelSpecialAttack(bool bSuccessfulRelease)
{
    ResetMinibossApproach();
    CancelDunesAttack();
    CancelCausewayAttack();
    bCloseMeleeOwnsVisual=false;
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
        WardenProjectiles.Reset();
    }
    EliteLaneCenters.Reset();
}

bool ARogueEnemy::DefeatByOdynLightning()
{
    if (bDead || IsActorBeingDestroyed() || !Mode || Mode->Phase!=ERoguePhase::Playing || Mode->bVictoryPending) return false;
    if(Shield>0.f) {ApplyDamageToPools(Shield,TEXT("Pickup.OdynLightningBolt"),false,NAME_None,0.f,ERogueDamageType::Lightning,ERogueDamageDelivery::Area);return false;}
    ApplyDamageToPools(FMath::Max(0.f,Health),TEXT("Pickup.OdynLightningBolt"),false,NAME_None,0.f,ERogueDamageType::Lightning,ERogueDamageDelivery::Area); bLastHitFromSummon=false;
    if(Health>0.f)return false;
    Die();
    return true;
}

bool ARogueEnemy::CanRelocateForPursuit() const
{
    if (bDead || IsActorBeingDestroyed() || !Mode || Mode->Phase!=ERoguePhase::Playing || Mode->bVictoryPending) return false;
    if(IsCausewayRooted()||bDivineSparkGuard)return false;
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
    if(Mode&&Mode->Divinity)Mode->Divinity->ResetStoneContactHistoryForEnemy(this);
    return true;
}

void ARogueEnemy::BeginWarningCast()
{
    bCloseMeleeOwnsVisual=false;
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
    if(bPersistent&&Kind==10)Style=ERogueWarningActiveStyle::FissureLane;
    else if(bPersistent&&Kind==MinibossKind&&MinibossAttack==1)Style=ERogueWarningActiveStyle::StompWave;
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
    bWardenPhasePatternComplete=true;
    CancelSpecialAttack(true);
    ++BossPattern;
    // No contact damage or second cast in this opening; melee and army builds can retaliate.
    WardenRecoveryRemaining = WardenPhase==1 ? 1.9f : WardenPhase==2 ? 1.4f : 1.15f;
    AttackCountdown = WardenRecoveryRemaining;
}

void ARogueEnemy::TickWardenAttack(float DeltaSeconds, const FVector& ToHero, FVector& MoveDirection)
{
    const int32 DesiredPhase = Health<=MaxHealth*.33f?3:Health<=MaxHealth*.66f?2:1;
    if (DesiredPhase > WardenPhase && bWardenPhasePatternComplete)
    {
        CancelSpecialAttack();
        ++WardenPhase;
        bWardenPhasePatternComplete=false;
        BossPattern = WardenPhase==2 ? 2 : 0;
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

bool ARogueEnemy::CanDealBodyContact() const
{
    // This swept-body channel belongs only to already-warned moving attacks.
    // Ordinary close strikes use their independent immediate-contact channel.
    return !bDead&&!IsActorBeingDestroyed()&&ShieldBreakStaggerRemaining<=0.f&&
        ChargeRemaining>0.f&&(Kind==3||Kind==9&&HoundPhase==ERogueHoundPhase::Lunge);
}

void ARogueEnemy::TryContactHeroAlongMovement(const FVector& From,const FVector& To)
{
    TryContactHeroAt(GetActorLocation(),From,To);
}

void ARogueEnemy::TryContactHeroAt(const FVector& EnemyPosition,const FVector& HeroFrom,const FVector& HeroTo)
{
    if (!Mode || Mode->Phase!=ERoguePhase::Playing || Mode->bVictoryPending || !Mode->Hero ||
        Mode->Hero->Health<=0.f || !CanDealBodyContact() || ContactCountdown>0.f) return;
    const FVector FlatEnemy(EnemyPosition.X,EnemyPosition.Y,0.f);
    const FVector FlatFrom(HeroFrom.X,HeroFrom.Y,0.f),FlatTo(HeroTo.X,HeroTo.Y,0.f);
    if (FMath::PointDistToSegmentSquared(FlatEnemy,FlatFrom,FlatTo)>=FMath::Square(CollisionRadius+24.f)) return;
    if(!ARogueHero::HasClearMeleePath(this,EnemyPosition,HeroTo,3.f))return;
    // ReceiveDamage remains authoritative for dodge and post-hit immunity. The
    // same cooldown applies whether the enemy or the hero crossed the contact area.
    Mode->Hero->ReceiveDamage(ContactDamage*(IsRallied()?1.3f:1.f),
        DamageSource(TEXT("Charge")));
    ContactCountdown=.8f;
    if (Kind==WhirlBatKind && Formation.Role==ERogueEnemyFormationRole::BatSpiral && Formation.DepartureAge<0.f)
    {
        Formation.DepartureAge=Formation.Age;
        Formation.DepartureRadius=FVector::Dist2D(EnemyPosition,Formation.Anchor);
        Formation.Phase=ERogueEnemyFormationPhase::Departure;
    }
}

void ARogueEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bDead)
    {
        UpdateDunesArt(DeltaSeconds);
        UpdateCausewayArt(DeltaSeconds);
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
        const float PrimaryScale=Mode->Divinity?Mode->Divinity->GetEvolutionTargetDamageMultiplier(BleedSourceId,this):1.f;
        const float SecondaryScale=Mode->Divinity?Mode->Divinity->GetEvolutionTargetDamageMultiplier(BleedSecondarySourceId,this):1.f;
        const float CombinedScale=(1.f-BleedSecondaryFraction)*PrimaryScale+BleedSecondaryFraction*SecondaryScale;
        const float ScaledSecondaryFraction=CombinedScale>0.f?BleedSecondaryFraction*SecondaryScale/CombinedScale:0.f;
        ApplyDamageToPools(BleedPerSecond*BleedingTime*(HexRemaining>0.f?1.f+HexDamageBonus:1.f)*CombinedScale,
            BleedSourceId,false,BleedSecondarySourceId,ScaledSecondaryFraction,ERogueDamageType::Physical,
            RogueDamage::DeliveryForSource(BleedSourceId)|ERogueDamageDelivery::DamageOverTime);
        if (BleedTickCountdown <= 0.f) { HitFlashRemaining = 0.08f; BleedTickCountdown = 0.5f; }
        if (Health <= 0.f) { bLastHitFromSummon = bBleedFromSummon; Die(); return; }
        if (BleedRemaining <= 0.f) BleedPerSecond = 0.f;
    }
    TickStatuses(DeltaSeconds);
    if(bDead)return;
    const FLinearColor Status = Burning.Remaining>0.f?FLinearColor(1.3f,.65f,.22f):Decay.Remaining>0.f?FLinearColor(.55f,1.05f,.45f):Electrified.Remaining>0.f?FLinearColor(.75f,.95f,1.3f):Frost.Remaining>0.f?FLinearColor(.5f,.85f,1.2f):HexRemaining > 0.f ? FLinearColor(.85f,.5f,1.2f) :
        SlowRemaining > 0.f ? FLinearColor(.5f,.85f,1.2f) : IsRallied()?FLinearColor(.65f,1.1f,1.35f):BaseTint;
    const FLinearColor Feedback = HitFlashRemaining > 0.f ? FLinearColor(1.35f,1.25f,.9f) : Status;
    Sprite->SetTint(TelegraphRemaining > 0.f && !IsCausewayKind(Kind) ? FLinearColor(1.8f,.35f,.15f) :
        FMath::Lerp(BaseTint, Feedback, ARogueHero::EffectsStrength(this)));
    if(IsCausewayKind(Kind)&&TelegraphRemaining<=0.f&&HitFlashRemaining<=0.f)
    {
        if(HasCausewayCoordinatedGuard())Sprite->SetTint(FLinearColor(.7f,1.f,1.2f));
    }

    FVector Position = GetActorLocation();
    if(bDivineSparkGuard)
    {
        const double HomeDistance=FVector::DistSquared2D(Position,DivineSparkGuardHome);
        if(HomeDistance>FMath::Square(1200.))bDivineSparkReturningHome=true;
        else if(HomeDistance<FMath::Square(450.))bDivineSparkReturningHome=false;
    }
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
    if(Kind==2||Kind==7||Kind==11)UpdateDunesArt(DeltaSeconds);
    if (Mode->Phase != ERoguePhase::Playing) return;
    if(bDivineSparkGuard&&bDivineSparkReturningHome&&!HasCommittedAttack()&&
        CausewayRecoveryRemaining<=0.f&&DunesRecoveryRemaining<=0.f&&ShieldBreakStaggerRemaining<=0.f)
    {
        // These map patterns own their ordinary motion inside TickSpecialAttack.
        // Replace that frame's pursuit step with a swept walk home, preserving
        // completed attacks, recovery, statuses and the independent close strike.
        const FVector HomeTarget=IsFlyingKind(Kind)?DivineSparkGuardHome:
            ARogueArena::FindGroundSteeringTarget(Position,DivineSparkGuardHome,CollisionRadius,this);
        Direction=(HomeTarget-Position).GetSafeNormal2D();
        const FVector Next=ResolveEnemyMovement(Position,Position+Direction*MoveSpeed*(1.f-GetMovementSlow())*FMath::Min(.1f,DeltaSeconds));
        SetActorLocation(Next);bCausewayMoving=bDunesMoving=!Next.Equals(Position,.01f);
        if(FVector::DistSquared2D(Next,DivineSparkGuardHome)<FMath::Square(450.))bDivineSparkReturningHome=false;
        Sprite->SetWorldFacing(Direction);EliteFacing=Direction;
    }
    if(IsIntactShieldRingMember()||IsIntactShieldPincerMember())
    {
        // The group already moved atomically. Individual separation or sidesteps
        // would open a walkable seam between otherwise intact shields.
        if(TelegraphRemaining<=0.f)Sprite->SetWorldFacing(Mode->Hero->GetActorLocation()-GetActorLocation());
        UpdateDunesArt(DeltaSeconds);
        if(ShieldSprite){ShieldSprite->SetFacing(Sprite->GetRelativeScale3D().X);ShieldSprite->SetTint(Sprite->SpriteTint);UpdateShieldVisual();}
        return;
    }
    // Miniboss and desert movement stays owned by their main patterns. Their
    // separate immediate close strike has already run above without moving them.
    if(IsCausewayKind(Kind)){UpdateCausewayArt(DeltaSeconds);return;}
    if(Kind==MinibossKind||IsDunesKind(Kind)) {UpdateDunesArt(DeltaSeconds);return;}
    if (TelegraphRemaining <= 0.f && ChargeRemaining <= 0.f)
    {
        if (!bOwnsMovementThisTick&&!IsFlyingKind(Kind)&&Kind != 5 && !IsEliteKind(Kind) && Mode->Summons)
            if (ARogueSummon* Ally = Mode->Summons->FindNearestAlly(Position, 220.f))
                if (FVector::DistSquared2D(Position, Ally->GetActorLocation()) < ToHero.SizeSquared2D())
                    Direction = (ARogueArena::FindGroundSteeringTarget(Position,Ally->GetActorLocation(),CollisionRadius,this)-Position).GetSafeNormal2D();
        const FVector Separation=Mode->GetEnemySeparation(this,Position);
        Direction = (Direction + Separation * (bOwnsMovementThisTick?.45f:1.8f)).GetClampedToMaxSize(IsFlyingKind(Kind)?1.35f:1.f);
    }
    if(Kind==9&&HoundPhase==ERogueHoundPhase::Recovery||
        Kind==ShieldSkeletonKind&&(TelegraphRemaining>0.f||ShieldMeleeRecoveryRemaining>0.f))Direction=FVector::ZeroVector;
    if(ShieldBreakStaggerRemaining>0.f)Direction=ShieldBreakRetreatDirection;
    if (Kind == 5 && WardenRecoveryRemaining > 0.f) Direction = FVector::ZeroVector;
    if(IsEliteKind(Kind)&&(TelegraphRemaining>0.f||EliteRecoveryRemaining>0.f||EliteActiveRemaining>0.f)) Direction=FVector::ZeroVector;
    const float EffectiveSlow=GetMovementSlow();
    const float MotionSpeed=ShieldBreakStaggerRemaining>0.f?110.f:MoveSpeed*(IsRallied()?1.35f:1.f)*(1.f-EffectiveSlow);
    const FVector Displacement = Direction * MotionSpeed * FMath::Min(DeltaSeconds, 0.1f);
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Displacement.Size2D() / 18.f));
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        Position = ResolveEnemyMovement(Position, Position + Displacement / Steps);
        const bool bContactAllowed = CanDealBodyContact();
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
        TryContactHeroAt(Position,Mode->Hero->GetActorLocation(),Mode->Hero->GetActorLocation());
    }
    SetActorLocation(Position);
    if(Kind==ShieldSkeletonKind&&bDunesHasArt)UpdateDunesArt(DeltaSeconds);
    if(Shield>0.f&&ShieldSprite) {ShieldSprite->SetFacing(Sprite->GetRelativeScale3D().X);ShieldSprite->SetTint(Sprite->SpriteTint);UpdateShieldVisual();}
}
