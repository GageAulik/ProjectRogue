#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSpriteComponent.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueVFX.h"
#include "RogueRunReport.h"
#include "EngineUtils.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"

namespace RogueWardenProjectileArt
{
    // Measured from the unchanged generated 1254-square source. Core diameter
    // matches the 32-unit danger footprint; only the short left wake is decorative.
    constexpr float WorldPerPixel=32.f/608.f;
    constexpr float Width=974.f*WorldPerPixel,Height=634.f*WorldPerPixel;
    const FVector2D UVMin(190./1254.,318./1254.),UVSize(974./1254.,634./1254.);
    const FVector2D CoreAnchor(665./974.,316./634.);
    FVector CoreLocal()
    {return FVector((CoreAnchor.X-.5)*100.f,(CoreAnchor.Y-.5)*100.f,0);}

    UTexture2D* Texture()
    {
        static TWeakObjectPtr<UTexture2D> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/WardenProjectile/T_WardenSoulBolt.T_WardenSoulBolt"));
        return Cached.Get();
    }
}

ARogueCombatEffect::ARogueCombatEffect()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("EffectSprite"));
    Sprite->SetupAttachment(RootComponent);
}

void ARogueCombatEffect::Initialize(FLinearColor Color, float Diameter, float Duration, bool bExpand, bool bGround)
{
    Size = Diameter;
    Lifetime = Remaining = FMath::Max(0.05f, Duration);
    bExpanding = bExpand;
    Sprite->SetSprite(TEXT("Rune"), Size, Size);
    Sprite->SetTint(Color);
    if (bGround)
    {
        Sprite->SetRelativeRotation(FRotator::ZeroRotator);
        Sprite->SetRelativeLocation(FVector(0.f, 0.f, 5.f));
    }
}

void ARogueCombatEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const ARogueGameMode* Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this));
    if (Mode && Mode->Phase != ERoguePhase::Playing) return;
    Remaining -= DeltaSeconds;
    if (Remaining <= 0.f) { Destroy(); return; }
    const float Scale = bExpanding ? FMath::Lerp(0.18f, 1.f, 1.f - Remaining / Lifetime) : 1.f;
    Sprite->SetRelativeScale3D(FVector(Size / 100.f * Scale, Size / 100.f * Scale, 1.f));
}

ARogueProjectile::ARogueProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("ProjectileSprite"));
    Sprite->SetupAttachment(RootComponent);
    SpellSprite = CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("SpellSprite"));
    SpellSprite->SetupAttachment(RootComponent);
    SpellSprite->SetVisibility(false);
}

void ARogueProjectile::BeginPlay()
{
    Super::BeginPlay();
    Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this));
}

void ARogueProjectile::Initialize(const FVector& Direction, float InDamage, int32 InPierce, bool bInHostile,
    float InSpeed, float InBleedDamage, bool bCritical)
{
    if(bWardenSoulVisual)SpellSprite->SetMaterialParent(nullptr);
    bWardenSoulVisual=false;SpellSprite->SetTranslucentSortPriority(0);
    SpellPowerId=NAME_None; SpellAge=0.f; SpellFrame=-1; bReplacePhysicalSprite=false;
    SpellSprite->SetVisibility(false); Sprite->SetVisibility(true);
    Velocity = Direction.GetSafeNormal2D() * InSpeed;
    Damage = FMath::Max(0.f, InDamage);
    BleedDamage = FMath::Max(0.f, InBleedDamage);
    DamageSourceId = bInHostile ? FName(TEXT("Enemy.Projectile")) : URogueRunReport::WeaponSource(ERogueWeapon::Spear);
    SecondaryBleedSourceId = NAME_None;
    SecondaryBleedDamage = 0.f;
    PierceRemaining = FMath::Clamp(InPierce, 0, 12);
    bHostile = bInHostile;
    bCriticalHit = bCritical;
    LineageHits = MakeShared<TSet<TWeakObjectPtr<ARogueEnemy>>>();
    RemainingLife = bHostile ? 5.f : 2.f;
    DistanceTraveled = 0.f;
    MaximumTravelDistance = bHostile ? 1800.f : 1500.f;
    Radius = bHostile ? 16.f : 14.f;
    Sprite->SetSprite(bHostile ? FName(TEXT("Orb")) : FName(TEXT("Spear")), bHostile ? 35.f : 88.f, bHostile ? 35.f : 36.f);
    Sprite->SetTint(bHostile ? FLinearColor(1.8f, 0.35f, 0.1f) : (bCritical ? FLinearColor(1.7f, 1.3f, 0.2f) : FLinearColor(0.4f, 1.4f, 1.8f)));
    if (!bHostile)
    {
        // Keep the pixel silhouette upright while aligning its long axis with projected travel.
        Sprite->SetRelativeLocation(FVector(0.f, 0.f, 32.f));
        UpdatePhysicalFacing();
    }
}

void ARogueProjectile::SetAppearance(FName Name, float Width, float Height, bool bGround)
{
    Sprite->SetSprite(Name, Width, Height);
    if (bGround)
    {
        Sprite->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
        // Enemy arrows use this path too; their aim must remain legible independently of ally rules.
        Sprite->SetWorldRotation(ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing::Travel,
            FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y, Velocity.X))));
    }
}

void ARogueProjectile::InitializeWeapon(const FVector& Direction, float InDamage, int32 InPierce, ERogueWeapon Weapon,
    float AreaMultiplier, float TravelRange, float InBleedDamage, bool bCritical, bool bMagical, FName EffectId, float PrimaryRangeMultiplier)
{
    const FRogueWeaponProfile Profile = ARogueHero::GetWeaponProfile(Weapon);
    WeaponKind = Weapon;
    Initialize(Direction, InDamage, InPierce, false, Profile.ProjectileSpeed, InBleedDamage, bCritical);
    DamageSourceId = URogueRunReport::WeaponSource(Weapon);
    MaximumTravelDistance = FMath::Max(100.f, TravelRange);
    RemainingLife = MaximumTravelDistance / FMath::Max(1.f, Profile.ProjectileSpeed) + 0.1f;
    const float Coverage=FMath::Sqrt(FMath::Clamp(PrimaryRangeMultiplier,.25f,5.f));
    SplashRadius = Profile.SplashRadius * FMath::Max(0.25f, AreaMultiplier) * Coverage;
    bMagicalDamage = bMagical;
    SpecialEffectId = EffectId;
    SplashDamageMultiplier = EffectId == TEXT("EmberBurst") ? .75f : .55f;
    if (EffectId == TEXT("EmberBurst")) SplashRadius *= 1.4f;
    if (Weapon == ERogueWeapon::Bow)
    {
        Radius=FMath::Clamp(14.f*Coverage,7.f,36.f);
        SetAppearance(TEXT("Arrow"), 80.f*Coverage, Radius*2.f, true);
    }
    else if (Weapon == ERogueWeapon::Staff)
    {
        SetAppearance(TEXT("Stone"), 44.f*Coverage, 44.f*Coverage);
        Sprite->SetTint(bCritical ? FLinearColor(1.7f, 1.3f, 0.25f) : FLinearColor(1.25f, 1.0f, 0.6f));
        Radius = 20.f*Coverage;
    }
    if (bMagical) Sprite->SetTint(FLinearColor(.72f, .42f, 1.15f));
    if (EffectId == TEXT("StyxBleed")) Sprite->SetTint(FLinearColor(.8f,.28f,.4f));
    else if (EffectId == TEXT("MoonChill")) Sprite->SetTint(FLinearColor(.45f,.8f,1.15f));
    else if (EffectId == TEXT("EmberBurst")) Sprite->SetTint(FLinearColor(1.25f,.45f,.18f));
    else if (EffectId == TEXT("DawnNova")) Sprite->SetTint(FLinearColor(1.2f,.95f,.4f));
    else if (EffectId == TEXT("ArtemisVolley")) Sprite->SetTint(FLinearColor(.55f,1.1f,.75f));
    else if (EffectId == TEXT("HecateHex")) Sprite->SetTint(FLinearColor(.85f,.35f,1.1f));
    if(!EffectId.IsNone()) SetSpellVisual(EffectId,bMagical);
    else if(bMagical) SetSpellVisual(TEXT("HexPulse"),true);
    UpdatePhysicalFacing();
}

void ARogueProjectile::UpdatePhysicalFacing()
{
    if (bHostile) return;
    const float Heading = FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y, Velocity.X));
    Sprite->SetWorldRotation(ARogueVFXSystem::GetFacingRotation(
        WeaponKind == ERogueWeapon::Staff ? ERogueVFXFacing::Upright : ERogueVFXFacing::Travel, Heading));
}

void ARogueProjectile::SetDamageSource(FName InSource)
{
    DamageSourceId=InSource;
    const bool bWarden=bHostile&&InSource.ToString().StartsWith(TEXT("Enemy.Warden."));
    if(bWarden)
    {
        bWardenSoulVisual=true;SpellPowerId=TEXT("WardenSoulBolt");SpellAge=0.f;SpellFrame=0;bReplacePhysicalSprite=true;
        SpellSprite->StopFlipbook();
        SpellSprite->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/WardenProjectile/M_WardenSoulBolt.M_WardenSoulBolt")));
        SpellSprite->SetArt(RogueWardenProjectileArt::Texture(),RogueWardenProjectileArt::UVMin,
            RogueWardenProjectileArt::UVSize,RogueWardenProjectileArt::Width,RogueWardenProjectileArt::Height);
        SpellSprite->SetTranslucentSortPriority(80); // Always below cast warnings (90), above bodies.
        UpdateWardenSoulVisual(0.f);
    }
    else if(bWardenSoulVisual)
    {
        bWardenSoulVisual=false;SpellPowerId=NAME_None;bReplacePhysicalSprite=false;
        SpellSprite->SetVisibility(false);SpellSprite->SetMaterialParent(nullptr);SpellSprite->SetTranslucentSortPriority(0);
        Sprite->SetVisibility(true);
    }
}

FVector ARogueProjectile::GetWardenVisualCoreLocation() const
{
    return SpellSprite->GetComponentTransform().TransformPosition(RogueWardenProjectileArt::CoreLocal());
}

void ARogueProjectile::UpdateWardenSoulVisual(float Dt)
{
    if(!bWardenSoulVisual)return;
    SpellAge+=FMath::Max(0.f,Dt);
    const bool bHasArt=SpellSprite->GetArtTexture()!=nullptr;
    // Hostile projectiles are essential combat information, independent of the
    // optional effects strength slider and the new environmental lighting switch.
    SpellSprite->SetVisibility(bHasArt);Sprite->SetVisibility(!bHasArt);
    const float Pulse=.97f+.03f*FMath::Sin(SpellAge*8.f);
    SpellSprite->SetTint(FLinearColor(Pulse,Pulse,Pulse,1.f));
    const FQuat Rotation=ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing::Travel,
        FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y,Velocity.X)));
    SpellSprite->SetWorldRotation(Rotation);
    const FVector CoreOffset=Rotation.RotateVector(FVector((RogueWardenProjectileArt::CoreAnchor.X-.5)*RogueWardenProjectileArt::Width,
        (RogueWardenProjectileArt::CoreAnchor.Y-.5)*RogueWardenProjectileArt::Height,0));
    // Clear opaque ground along the view ray, preserving the projected hit center.
    const float HalfDiagonal=FMath::Sqrt(FMath::Square(RogueWardenProjectileArt::Width)+FMath::Square(RogueWardenProjectileArt::Height))*.5f;
    const FVector Clearance=RogueWorldProjection::TowardCamera()*((HalfDiagonal*RogueWorldProjection::Up().Z+2.f)/RogueWorldProjection::TowardCamera().Z);
    SpellSprite->SetWorldLocation(GetActorLocation()+Clearance-CoreOffset);
}

void ARogueProjectile::SetSpellVisual(FName PowerId,bool bReplace)
{
    SpellPowerId=PowerId; bReplacePhysicalSprite=bReplace; SpellAge=0.f; SpellFrame=-1;
    UTexture2D* Texture=ARogueVFXSystem::SchoolTexture(ARogueVFXSystem::SchoolForPower(PowerId));
    const float Width=WeaponKind==ERogueWeapon::Staff?95.f:110.f;
    const float Height=WeaponKind==ERogueWeapon::Staff?64.f:35.f;
    FVector2D UV,UVSize; ARogueVFXSystem::GetFrameRegion(ARogueVFXSystem::SchoolForPower(PowerId),0,0,UV,UVSize);
    SpellSprite->SetArt(Texture,UV,UVSize,Width*UVSize.X*8.f,Height*UVSize.Y*4.f);
    SpellSprite->SetRelativeLocation(FVector(0,0,32));
    UpdateSpellVisual(0.f);
}
void ARogueProjectile::UpdateSpellVisual(float Dt)
{
    if(bWardenSoulVisual){UpdateWardenSoulVisual(Dt);return;}
    if(SpellPowerId.IsNone() || bHostile) return;
    SpellAge+=FMath::Max(0.f,Dt);
    const int32 Frame=FMath::FloorToInt(SpellAge*20.f)%8;
    if(Frame!=SpellFrame)
    {
        SpellFrame=Frame; FVector2D UV,UVSize;
        ARogueVFXSystem::GetFrameRegion(ARogueVFXSystem::SchoolForPower(SpellPowerId),0,Frame,UV,UVSize);
        SpellSprite->SetUV(UV,UVSize);
    }
    const float Strength=FMath::Clamp(ARogueHero::EffectsStrength(this),0.f,1.f);
    const bool bVisible=Strength>0.f && SpellSprite->GetArtTexture() && (!Mode || !Mode->Hero || Mode->Hero->IsPointInCombatView(GetActorLocation(),-100.f));
    SpellSprite->SetVisibility(bVisible);
    Sprite->SetVisibility(!bReplacePhysicalSprite || !bVisible);
    SpellSprite->SetTint(FLinearColor(1,1,1,bReplacePhysicalSprite?FMath::Lerp(.6f,1.f,Strength):Strength*.65f));
    const auto Facing=ARogueVFXSystem::GetRowFacing(ARogueVFXSystem::SchoolForPower(SpellPowerId),0);
    SpellSprite->SetWorldRotation(ARogueVFXSystem::GetFacingRotation(Facing,
        FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y,Velocity.X))));
}

ARogueProjectile* ARogueProjectile::SpawnBounded(UWorld* World, FVector Position)
{
    if (!World) return nullptr;
    int32 Count = 0;
    for (TActorIterator<ARogueProjectile> It(World); It; ++It)
        if (!It->IsActorBeingDestroyed() && ++Count >= 384) return nullptr;
    return World->SpawnActor<ARogueProjectile>(Position, FRotator::ZeroRotator);
}

void ARogueProjectile::ConfigureOptions(const FRogueProjectileOptions& InOptions)
{
    Options = InOptions;
    Options.ChainCount = FMath::Clamp(Options.ChainCount,0,8);
    Options.ChainRange = FMath::Clamp(Options.ChainRange,50.f,900.f);
    Options.ChainRetention = FMath::Clamp(Options.ChainRetention,.1f,1.f);
    Options.SplitCount = FMath::Clamp(Options.SplitCount,0,3);
    Options.SplitDamageMultiplier = FMath::Clamp(Options.SplitDamageMultiplier,.1f,.75f);
    ChainsRemaining=Options.ChainCount;
    Damage *= FMath::Clamp(Options.DamageMultiplier,.1f,5.f);
    Velocity *= FMath::Clamp(Options.SpeedMultiplier,.3f,3.f);
    BleedDamage += FMath::Max(0.f,Options.BleedDamagePerSecond);
    RemainingLife = FMath::Min(8.f,(MaximumTravelDistance + ChainsRemaining * Options.ChainRange)/FMath::Max(1.f,static_cast<float>(Velocity.Size2D()))+.5f);
}

bool ARogueProjectile::HasHit(ARogueEnemy* Enemy) const
{
    return HitEnemies.Contains(Enemy) || (LineageHits && LineageHits->Contains(Enemy));
}

bool ARogueProjectile::TryChain(const FVector& Impact)
{
    if (ChainsRemaining<=0 || !Mode || Mode->Phase != ERoguePhase::Playing) return false;
    ARogueEnemy* Best=nullptr; float Distance=FMath::Square(Options.ChainRange);
    for (ARogueEnemy* Enemy:Mode->Enemies)
    {
        if (!IsValid(Enemy)||Enemy->bDead||HasHit(Enemy)||
            (Mode->Hero && !Mode->Hero->IsPointInCombatView(Enemy->GetActorLocation(),5.f))) continue;
        const float Candidate=FVector::DistSquared2D(Impact,Enemy->GetActorLocation());
        if(Candidate<Distance) {Best=Enemy;Distance=Candidate;}
    }
    if(!Best) return false;
    --ChainsRemaining; ++ChainIndex; ChainTarget=Best;
    ARogueVFXSystem::Trail(this,ARogueVFXSystem::SchoolForPower(SpellPowerId.IsNone()?FName(TEXT("Ricochet")):SpellPowerId),Impact,(Best->GetActorLocation()-Impact).GetSafeNormal2D(),38.f);
    MaximumTravelDistance += Options.ChainRange;
    Damage*=Options.ChainRetention; BleedDamage*=Options.ChainRetention; SecondaryBleedDamage*=Options.ChainRetention;
    Velocity=(Best->GetActorLocation()-Impact).GetSafeNormal2D()*Velocity.Size2D();
    SetActorLocation(Impact);
    UpdatePhysicalFacing();
    UpdateSpellVisual(0.f);
    return true;
}

void ARogueProjectile::SplitAt(const FVector& Impact)
{
    if(bSplitTriggered||Options.SplitCount<=0||!Mode||Mode->Phase!=ERoguePhase::Playing) return;
    bSplitTriggered=true;
    for(int32 Index=0;Index<Options.SplitCount;++Index)
    {
        ARogueProjectile* Child=SpawnBounded(GetWorld(),Impact);
        if(!Child) break;
        const float Angle=(Index-(Options.SplitCount-1)*.5f)*32.f;
        const FVector Direction=Velocity.GetSafeNormal2D().RotateAngleAxis(Angle,FVector::UpVector);
        Child->InitializeWeapon(Direction,Damage*Options.SplitDamageMultiplier,0,WeaponKind,1.f,360.f,0.f,bCriticalHit,bMagicalDamage);
        FRogueProjectileOptions ChildOptions; ChildOptions.bPrimary=false;ChildOptions.bAllowProcs=false;ChildOptions.bSummon=Options.bSummon;
        Child->ConfigureOptions(ChildOptions);
        Child->SetDamageSource(DamageSourceId);
        if(!SpellPowerId.IsNone()) Child->SetSpellVisual(SpellPowerId,bReplacePhysicalSprite);
        Child->LineageHits=LineageHits;
    }
}

void ARogueProjectile::ApplyWeaponDebuff(ARogueEnemy* Enemy)
{
    if (!Enemy || Enemy->bDead) return;
    if (SpecialEffectId == TEXT("MoonChill")) Enemy->ApplySlow(.25f, 1.5f);
    else if (SpecialEffectId == TEXT("HecateHex")) Enemy->ApplyHex(4.f);
    if(Options.SlowFraction>0.f) Enemy->ApplySlow(Options.SlowFraction,Options.SlowDuration);
    if(Options.bPrimary && Mode && Mode->Hero)
    {
        if(Mode->Hero->HasKeystone(TEXT("Hecate.HexDominion"))) Enemy->ApplyHex(4.f);
        if(ChainIndex>0 && Mode->Hero->HasKeystone(TEXT("Atalanta.MoonboundArrows"))) Enemy->ApplySlow(.25f,2.f);
    }
}

void ARogueProjectile::ApplySplash(const FVector& Impact, ARogueEnemy* DirectTarget)
{
    if (SplashRadius <= 0.f || !Mode || Mode->Phase != ERoguePhase::Playing) return;
    ARogueVFXSystem::PlayPower(this,SpecialEffectId.IsNone()?(bMagicalDamage?FName(TEXT("HexPulse")):FName(TEXT("Stone"))):SpecialEffectId,Impact,SplashRadius,Velocity.GetSafeNormal2D());
    const TArray<TObjectPtr<ARogueEnemy>> Targets = Mode->Enemies;
    for (ARogueEnemy* Enemy : Targets)
    {
        if (!IsValid(Enemy) || Enemy->bDead || Enemy == DirectTarget || HitEnemies.Contains(Enemy) || SplashHitEnemies.Contains(Enemy)) continue;
        if (FVector::DistSquared2D(Impact, Enemy->GetActorLocation()) > FMath::Square(SplashRadius + Enemy->CollisionRadius)) continue;
        SplashHitEnemies.Add(Enemy);
        Enemy->TakeHit(Damage * SplashDamageMultiplier, !bMagicalDamage, BleedDamage * SplashDamageMultiplier, Options.bSummon,
            DamageSourceId, SecondaryBleedSourceId, SecondaryBleedDamage * SplashDamageMultiplier,bCriticalHit);
        ApplyWeaponDebuff(Enemy);
    }
}

bool ARogueProjectile::SegmentHitsCircle(const FVector& Start, const FVector& End, const FVector& Center, float Radius, float& OutFraction)
{
    const FVector2D Offset(Start.X - Center.X, Start.Y - Center.Y);
    const FVector2D Segment(End.X - Start.X, End.Y - Start.Y);
    // UE world vectors are double precision. Keep the quadratic in that precision:
    // float products around 250,000,000,000 lose precision before subtraction.
    const double C = Offset.SizeSquared() - static_cast<double>(Radius) * Radius;
    if (C <= 0.f) { OutFraction = 0.f; return true; }
    const double A = Segment.SizeSquared();
    if (A <= SMALL_NUMBER) return false;
    const double B = FVector2D::DotProduct(Offset, Segment);
    const double Discriminant = B * B - A * C;
    if (Discriminant < 0.f) return false;
    const double Fraction = (-B - FMath::Sqrt(Discriminant)) / A;
    if (Fraction < 0.f || Fraction > 1.f) return false;
    OutFraction = static_cast<float>(Fraction);
    return true;
}

void ARogueProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Mode || Mode->Phase != ERoguePhase::Playing)
    {
        // Settings and camera changes still update presentation while simulation is frozen.
        UpdateSpellVisual(0.f);
        return;
    }
    RemainingLife -= DeltaSeconds;
    if (RemainingLife <= 0.f) { Destroy(); return; }
    const FVector Start = GetActorLocation();
    if(ChainTarget.IsValid() && !ChainTarget->bDead)
        Velocity=(ChainTarget->GetActorLocation()-Start).GetSafeNormal2D()*Velocity.Size2D();
    UpdatePhysicalFacing();
    UpdateSpellVisual(DeltaSeconds);
    const float Travel = FMath::Min(static_cast<float>(Velocity.Size2D()) * DeltaSeconds, FMath::Max(0.f, MaximumTravelDistance - DistanceTraveled));
    const FVector End = Start + Velocity.GetSafeNormal2D() * Travel;
    TrailCountdown -= DeltaSeconds;
    if (!bHostile && (!SpellPowerId.IsNone() || ChainIndex > 0 || WeaponKind == ERogueWeapon::Bow) && TrailCountdown <= 0.f && ARogueHero::EffectsStrength(this) > 0.f)
    {
        TrailCountdown = WeaponKind == ERogueWeapon::Bow ? .085f : .1f;
        // A small wake marks actual travelled space; it never draws a beam to a future chain target.
        ARogueVFXSystem::Trail(this,ARogueVFXSystem::SchoolForPower(SpellPowerId.IsNone()?FName(TEXT("Ricochet")):SpellPowerId),Start,Velocity.GetSafeNormal2D(),WeaponKind == ERogueWeapon::Bow ? 18.f : 24.f);
    }
    DistanceTraveled += Travel;
    if (bHostile)
    {
        float Fraction = 0.f;
        float HeroFraction=2.f;
        if(Mode->Hero) SegmentHitsCircle(Start,End,Mode->Hero->GetActorLocation(),Radius+24.f,HeroFraction);
        ARogueSummon* AllyHit=nullptr;float AllyFraction=HeroFraction;
        if(Mode->Summons) for(ARogueSummon* Ally:Mode->Summons->GetPool())
        {
            if(IsValid(Ally)&&Ally->IsActive()&&SegmentHitsCircle(Start,End,Ally->GetActorLocation(),Radius+Ally->GetCollisionRadius(),Fraction)&&Fraction<AllyFraction)
            {AllyHit=Ally;AllyFraction=Fraction;}
        }
        if(AllyHit) {AllyHit->ReceiveDamage(Damage);Destroy();return;}
        if (Mode->Hero && HeroFraction <= 1.f)
        {
            Mode->Hero->ReceiveDamage(Damage, DamageSourceId);
            Destroy();
            return;
        }
    }
    else
    {
        struct FImpact { ARogueEnemy* Enemy; float Fraction; };
        TArray<FImpact, TInlineAllocator<16>> Impacts;
        for (ARogueEnemy* Enemy : Mode->Enemies)
        {
            if (!IsValid(Enemy) || Enemy->bDead || HasHit(Enemy)) continue;
            float Fraction = 0.f;
            if (SegmentHitsCircle(Start, End, Enemy->GetActorLocation(), Radius + Enemy->CollisionRadius, Fraction))
                Impacts.Add({Enemy, Fraction});
        }
        Impacts.Sort([](const FImpact& A, const FImpact& B) { return A.Fraction < B.Fraction; });
        for (const FImpact& Impact : Impacts)
        {
            if (!IsValid(Impact.Enemy) || Impact.Enemy->bDead || Mode->Phase != ERoguePhase::Playing) continue;
            HitEnemies.Add(Impact.Enemy);
            if(LineageHits) LineageHits->Add(Impact.Enemy);
            const FVector ImpactPosition = FMath::Lerp(Start, End, Impact.Fraction);
            const FName ImpactId=!SpellPowerId.IsNone()?SpellPowerId:(WeaponKind==ERogueWeapon::Bow?FName(TEXT("Bow")):
                WeaponKind==ERogueWeapon::Staff?FName(TEXT("Stone")):FName(TEXT("Spear")));
            if (Options.bPrimary && !Options.bSummon)
                ARogueVFXSystem::WeaponImpact(this,WeaponKind,ImpactPosition,bCriticalHit);
            else ARogueVFXSystem::Impact(this,ARogueVFXSystem::SchoolForPower(ImpactId),ImpactPosition,bCriticalHit?55.f:36.f);
            const float BeforeHealth=Impact.Enemy->Health;
            ApplyWeaponDebuff(Impact.Enemy);
            // Use this flight segment's approach, including after a chain redirect.
            // Backtrack outside an overlapping target so its shield sees the incoming side.
            const FVector AttackOrigin=ImpactPosition-Velocity.GetSafeNormal2D()*(Radius+Impact.Enemy->CollisionRadius+1.f);
            Impact.Enemy->TakeHitFrom(AttackOrigin, Damage, !bMagicalDamage, BleedDamage, Options.bSummon, DamageSourceId, SecondaryBleedSourceId, SecondaryBleedDamage,bCriticalHit);
            ApplySplash(ImpactPosition, Impact.Enemy);
            if(Mode->Divinity && Options.bPrimary && Options.bAllowProcs)
                Mode->Divinity->OnPrimaryHit(Impact.Enemy,FMath::Max(0.f,BeforeHealth-Impact.Enemy->Health),bCriticalHit);
            SplitAt(ImpactPosition);
            if(PierceRemaining>0) {--PierceRemaining;continue;}
            if(TryChain(ImpactPosition))
            {
                DistanceTraveled -= Travel * (1.f - Impact.Fraction);
                return;
            }
            Destroy();return;
        }
    }
    SetActorLocation(End);
    if (DistanceTraveled >= MaximumTravelDistance) Destroy();
}
