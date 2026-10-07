#include "RogueProjectile.h"
#include "RogueAscensionDamage.h"
#include "RogueWeaponBalance.h"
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
#include "RogueCasterProjectileArt.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "RogueRunReport.h"
#include "EngineUtils.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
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

namespace RogueMoonScytheArt
{
    // The user's unaltered 1536x1024 crescent: padded bounds, no atlas neighbors.
    const FVector2D UVMin(224./1536.,232./1024.),UVSize(1112./1536.,560./1024.);
    constexpr float Aspect=1112.f/560.f;
    UTexture2D* Texture()
    {
        static TWeakObjectPtr<UTexture2D> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_MoonScythe.T_MoonScythe"));
        return Cached.Get();
    }
    UTexture2D* AnimationTexture()
    {
        static TWeakObjectPtr<UTexture2D> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_MoonScytheAnimation.T_MoonScytheAnimation"));
        return Cached.Get();
    }
    constexpr float AnimationAspect=360.f/308.f;
    constexpr float AnimationWidthCoverage=360.f/320.f;
    void AnimationRegion(int32 Frame,FVector2D& UV,FVector2D& Size)
    {
        // The unchanged 1536x1024 sheet has shared 360x308 crops. The two rows
        // center their blade tracks at local Y288 and Y256 respectively.
        const int32 Row=Frame/4;
        UV=FVector2D(((Frame%4)*384.+12.)/1536.,(Row*512.+(Row==0?134.:102.))/1024.);
        Size=FVector2D(360./1536.,308./1024.);
    }
    // Query the path itself instead of movement resolution, which may slide
    // around a column. Flying blades cross water but cannot pass solid props.
    float ClearTravel(const UObject* Context,const FVector& Start,const FVector& Direction,float Travel,float Radius,float AlreadyTraveled)
    {
        // A cast emerges from the hero's legal footprint. Grow the terrain
        // radius at most one unit per unit traveled until the complete crescent
        // has cleared its caster; firing away from a nearby wall remains valid.
        const auto Clear=[&](float Along)
        {
            const float TerrainRadius=FMath::Min(Radius,24.f+AlreadyTraveled+Along);
            return ARogueArena::IsPositionClear(Start+Direction*Along,TerrainRadius,Context,false,true);
        };
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(Travel/6.f));float Last=0.f;
        for(int32 I=0;I<=Steps;++I)
        {
            const float Along=Travel*I/Steps;
            if(!Clear(Along))
            {
                if(I==0)return 0.f;
                float Blocked=Along;
                for(int32 Refine=0;Refine<8;++Refine)
                {
                    const float Mid=(Last+Blocked)*.5f;
                    if(Clear(Mid))Last=Mid;else Blocked=Mid;
                }
                return Last;
            }
            Last=Along;
        }
        return Travel;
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
    if(bWardenSoulVisual||bMoonScythe||bBasicWeaponVisual||bCasterProjectileVisual)SpellSprite->SetMaterialParent(nullptr);
    bCasterProjectileVisual=false;
    bBasicWeaponVisual=false;
    bMoonScythe=false;bMoonAnimationAtlas=false;
    bMoonReturnEnabled=bMoonReturning=bMoonwake=false;MoonOwner.Reset();MoonTarget.Reset();MoonVolley.Reset();MoonOutboundSpeed=420.f;
    MoonVolleyIndex=MoonOrbitPass=0;MoonVolleyCount=1;MoonApproachLane=MoonSeekRemaining=0.f;MoonPhaseTempo=1.f;
    MoonAscensionBranch=MoonAscensionPhase=0;MoonAscensionAge=MoonAltitude=0.f;
    bWardenSoulVisual=false;SpellSprite->SetTranslucentSortPriority(0);
    SpellPowerId=NAME_None; SpellAge=0.f; SpellFrame=-1; bReplacePhysicalSprite=false;
    PrimaryVisualCoverage=1.f;
    PowerLinger=0.f;bPowerLingering=bPowerSpent=false;
    SpellSprite->SetVisibility(false); Sprite->SetVisibility(true);
    Velocity = Direction.GetSafeNormal2D() * InSpeed;
    Damage = FMath::Max(0.f, InDamage);
    BleedDamage = FMath::Max(0.f, InBleedDamage);
    DamageSourceId = bInHostile ? FName(TEXT("Enemy.Projectile")) : URogueRunReport::WeaponSource(ERogueWeapon::Spear);
    SecondaryBleedSourceId = NAME_None;
    SecondaryBleedDamage = 0.f;
    PierceRemaining = FMath::Clamp(InPierce, 0, 12);
    bHostile = bInHostile;
    bPierceSummons=false;DamagedSummons.Reset();
    DamageType=bInHostile?ERogueDamageType::Magic:ERogueDamageType::Physical;
    StatusPayload=FRogueStatusPayload();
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

void ARogueProjectile::InitializeMoonScythe(const FVector& Direction,const FRogueMoonScytheProfile& Profile,int32 VolleyIndex,int32 VolleyCount)
{
    Initialize(Direction,Profile.Damage,0,false,Profile.Speed);
    bMoonScythe=true;bReplacePhysicalSprite=true;SpellPowerId=TEXT("MoonScythe");SpellFrame=0;
    DamageSourceId=URogueRunReport::PowerSource(TEXT("MoonScythe"));SetDamageType(ERogueDamageType::Magic);
    // This is an independent power, never a disguised basic weapon attack.
    Options=FRogueProjectileOptions();Options.bPrimary=false;Options.bAllowProcs=false;
    ChainsRemaining=ChainIndex=0;ChainTarget.Reset();HitEnemies.Reset();SplashHitEnemies.Reset();
    SplashRadius=0.f;SpecialEffectId=NAME_None;bSplitTriggered=false;
    Radius=FMath::Max(1.f,Profile.Radius);MaximumTravelDistance=FMath::Max(1.f,Profile.TravelRange);
    bMoonReturnEnabled=Profile.bReturnToPlayer;MoonOwner=Mode?Mode->Hero.Get():nullptr;
    MoonOutboundSpeed=FMath::Max(1.f,Profile.Speed);
    MoonAscensionBranch=Mode&&Mode->Divinity?Mode->Divinity->GetAscensionBranch(TEXT("MoonScythe")):0;
    // The profile is one fully scaled ordinary crescent (including Lunar
    // Volley's own tradeoff). Transform it once for outbound, orbit and descent.
    if(MoonAscensionBranch)Damage=RogueAscensionDamage::FromParent(Damage);
    MoonRootDamage=Damage;MoonAscensionOrigin=GetActorLocation();MoonAscensionDirection=Direction.GetSafeNormal2D();
    MoonVolleyIndex=VolleyIndex;MoonVolleyCount=FMath::Max(1,VolleyCount);
    MoonPhaseTempo=Mode&&Mode->Divinity?Mode->Divinity->GetPowerTempoMultiplier(TEXT("MoonScythe")):1.f;
    AcquireMoonTarget();
    if(MoonAscensionBranch==2)
    {
        MoonAscensionDestination=MoonTargetPoint();
        MoonAscensionPhase=2;MoonAscensionAge=0.f;
    }
    bMoonwake=Mode&&Mode->Divinity&&Mode->Divinity->HasEvolution(TEXT("MoonScythe"),TEXT("Moonwake"));
    RemainingLife=MaximumTravelDistance/MoonOutboundSpeed+.1f;MoonAnimationRate=Profile.AnimationFramesPerSecond;
    SpellSprite->StopFlipbook();
    SpellSprite->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SpellEffects/M_SpellEffects.M_SpellEffects")));
    if(UTexture2D* Texture=RogueMoonScytheArt::AnimationTexture())
    {
        bMoonAnimationAtlas=true;FVector2D UV,Size;RogueMoonScytheArt::AnimationRegion(0,UV,Size);
        // The blade track spans about 320 of the padded crop's 360 pixels.
        const float Width=Radius*2.f*RogueMoonScytheArt::AnimationWidthCoverage;
        SpellSprite->SetArt(Texture,UV,Size,Width,Width/RogueMoonScytheArt::AnimationAspect);
    }
    else if(UTexture2D* FallbackTexture=RogueMoonScytheArt::Texture())
        SpellSprite->SetArt(FallbackTexture,RogueMoonScytheArt::UVMin,RogueMoonScytheArt::UVSize,Radius*2.f,Radius*2.f/RogueMoonScytheArt::Aspect);
    else
        SpellSprite->SetArt(ARogueVFXSystem::MasteryEffectTexture(),FVector2D(82./1774.,486./887.),FVector2D(350./1774.,350./887.),Radius*2.f,Radius*2.f);
    if(auto* Material=Cast<UMaterialInstanceDynamic>(SpellSprite->GetMaterial(0)))Material->SetScalarParameterValue(TEXT("Style"),4.f);
    SpellSprite->SetTranslucentSortPriority(1);UpdateMoonScytheVisual(0.f);
}

void ARogueProjectile::UpdateMoonScytheVisual(float Dt)
{
    SpellAge+=FMath::Max(0.f,Dt);
    const int32 Frame=bMoonAnimationAtlas?FMath::FloorToInt(SpellAge*MoonAnimationRate)%8:0;
    if(Frame!=SpellFrame)
    {
        SpellFrame=Frame;FVector2D UV,Size;RogueMoonScytheArt::AnimationRegion(Frame,UV,Size);SpellSprite->SetUV(UV,Size);
    }
    // Each authored pose already shows a flat saw blade in the approved view.
    // Keep one fixed quad and pivot; the counterclockwise motion lives in the
    // frame sequence, never in a rotating or additionally foreshortened image.
    SpellSprite->SetWorldRotation(RogueWorldProjection::BillboardRotation());
    const float Height=SpellSprite->GetRelativeScale3D().Y*100.f;
    const FVector Clearance=RogueWorldProjection::GroundClearanceOffset(Height,FVector2D(.5,.5));
    SpellSprite->SetWorldLocation(GetActorLocation()+FVector(0,0,18.f+MoonAltitude)+Clearance);
    const bool HasArt=SpellSprite->GetArtTexture()!=nullptr;
    const bool Visible=HasArt&&(!Mode||!Mode->Hero||Mode->Hero->IsPointInCombatView(GetActorLocation(),-120.f));
    SpellSprite->SetVisibility(Visible);Sprite->SetVisibility(!HasArt);
    const float FadeDistance=bMoonReturning&&MoonOwner.IsValid()?FVector::Dist2D(GetActorLocation(),MoonOwner->GetActorLocation()):MaximumTravelDistance-DistanceTraveled;
    const float Fade=MoonAscensionPhase>0&&!bMoonReturning?1.f:FMath::Clamp(FadeDistance/FMath::Max(1.f,Radius),0.f,1.f);
    SpellSprite->SetTint(FLinearColor(1.f,1.f,1.f,FMath::Lerp(.4f,1.f,Fade)));
}

void ARogueProjectile::UpdateMoonReturnVelocity()
{
    if(!MoonOwner.IsValid())return;
    // Recovery outruns both sustained movement and the fastest ordinary dash.
    // Aim at the current owner every frame; no cached point can become stale
    // after a dodge, a turn or the world's shared rebase.
    const float CatchSpeed=FMath::Max3(MoonOutboundSpeed*2.f,MoonOwner->GetEffectiveMoveSpeed()+120.f,
        MoonOwner->DodgeSpeed*1.2f+120.f);
    Velocity=(MoonOwner->GetActorLocation()-GetActorLocation()).GetSafeNormal2D()*CatchSpeed;
}

void ARogueProjectile::BeginMoonReturn()
{
    if(bMoonReturning)return;
    bMoonReturning=true;Damage*=.5f;MoonTarget.Reset();MoonVolley.Reset();
    HitEnemies.Reset();SplashHitEnemies.Reset();if(LineageHits)LineageHits->Reset();
    UpdateMoonReturnVelocity();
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
    PrimaryVisualCoverage=Coverage;
    SplashRadius = Profile.SplashRadius * FMath::Max(0.25f, AreaMultiplier) * Coverage;
    bMagicalDamage = bMagical;
    DamageType=RogueDamage::TypeForSource(EffectId,!bMagical);
    SpecialEffectId = EffectId;
    SplashDamageMultiplier = EffectId == TEXT("EmberBurst") ? .75f : .55f;
    if (EffectId == TEXT("EmberBurst")) SplashRadius *= 1.4f;
    if (Weapon == ERogueWeapon::Spear)
    {
        Radius=14.f*Coverage;
        SetAppearance(TEXT("Spear"),88.f*Coverage,36.f*Coverage,true);
        Sprite->SetTint(bCritical?FLinearColor(1.15f,1.1f,.9f):FLinearColor::White);
    }
    else if (Weapon == ERogueWeapon::Bow)
    {
        Radius=FMath::Clamp(14.f*Coverage,7.f,36.f);
        SetAppearance(TEXT("Arrow"), 80.f*Coverage, Radius*2.f, true);
    }
    else if (Weapon == ERogueWeapon::Staff)
    {
        SetAppearance(TEXT("Stone"), 44.f*Coverage, 44.f*Coverage);
        Sprite->SetTint(bCritical ? FLinearColor(1.1f, .65f, 1.4f) : FLinearColor(.72f, .42f, 1.15f));
        Radius = 20.f*Coverage;
    }
    if (bMagical) Sprite->SetTint(FLinearColor(.72f, .42f, 1.15f));
    if (EffectId == TEXT("StyxBleed")) Sprite->SetTint(FLinearColor(.8f,.28f,.4f));
    else if (EffectId == TEXT("MoonChill")) Sprite->SetTint(FLinearColor(.45f,.8f,1.15f));
    else if (EffectId == TEXT("EmberBurst")) Sprite->SetTint(FLinearColor(1.25f,.45f,.18f));
    else if (EffectId == TEXT("DawnNova")) Sprite->SetTint(FLinearColor(1.2f,.95f,.4f));
    else if (EffectId == TEXT("ArtemisVolley")) Sprite->SetTint(FLinearColor(.55f,1.1f,.75f));
    else if (EffectId == TEXT("HecateHex")) Sprite->SetTint(FLinearColor(.85f,.35f,1.1f));
    // Every staff bolt uses the authored moving core rather than a gold Stone
    // placeholder, including unusual physical-staff items and low effects settings.
    if(Weapon==ERogueWeapon::Staff) SetSpellVisual(EffectId.IsNone()?FName(TEXT("HexPulse")):EffectId,true);
    else if(!EffectId.IsNone()) SetSpellVisual(EffectId,bMagical);
    else if(bMagical) SetSpellVisual(TEXT("HexPulse"),true);
    bBasicWeaponVisual=true;
    SetBasicWeaponVisual();
    UpdatePhysicalFacing();
}

void ARogueProjectile::SetBasicWeaponVisual()
{
    // Whole original sheet, measured padded crops; every projectile points right.
    static const int32 Regions[4][4]={{275,192,1028,348},{38,446,1220,586},{238,678,928,862},{275,962,1038,1120}};
    const bool Ice=SpellPowerId==TEXT("Winterbite")||SpellPowerId==TEXT("MoonChill")||SpecialEffectId==TEXT("MoonChill");
    const int32 Cell=WeaponKind==ERogueWeapon::Staff?2:WeaponKind==ERogueWeapon::Spear?1:Ice?3:0;
    const int32* R=Regions[Cell];
    static TWeakObjectPtr<UTexture2D> Texture;
    if(!Texture.IsValid())Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Host/T_BasicProjectiles.T_BasicProjectiles"));
    if(!Texture.IsValid())return;
    bReplacePhysicalSprite=true;SpellSprite->StopFlipbook();
    SpellSprite->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Host/M_BasicProjectiles.M_BasicProjectiles")));
    const float Width=(Cell==1?110.f:Cell==2?116.f:80.f)*PrimaryVisualCoverage;
    const float Aspect=float(R[2]-R[0])/float(R[3]-R[1]);
    SpellSprite->SetArt(Texture.Get(),FVector2D(R[0],R[1])/1254.,FVector2D(R[2]-R[0],R[3]-R[1])/1254.,Width,Width/Aspect);
    if(auto* Material=Cast<UMaterialInstanceDynamic>(SpellSprite->GetMaterial(0)))
        Material->SetScalarParameterValue(TEXT("GridY"),FMath::Max(4,FMath::RoundToInt(64.f/Aspect)));
    UpdateBasicWeaponVisual();
}

void ARogueProjectile::UpdateBasicWeaponVisual()
{
    if(!SpellSprite->GetArtTexture())return;
    const FQuat Rotation=ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing::Travel,
        FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y,Velocity.X)));
    SpellSprite->SetWorldRotation(Rotation);
    const FVector Size=SpellSprite->GetRelativeScale3D()*100.f;
    const float HalfDiagonal=FMath::Sqrt(Size.X*Size.X+Size.Y*Size.Y)*.5f;
    const FVector Clearance=RogueWorldProjection::TowardCamera()*((HalfDiagonal*RogueWorldProjection::Up().Z+2.f)/RogueWorldProjection::TowardCamera().Z);
    // The bolt's bright core, rather than the trailing tail, follows collision.
    const FVector Core=WeaponKind==ERogueWeapon::Staff?Rotation.RotateVector(FVector(Size.X*.29f,0,0)):FVector::ZeroVector;
    SpellSprite->SetWorldLocation(GetActorLocation()+FVector(0,0,24)+Clearance-Core);
    FLinearColor Tint=FLinearColor::White;
    const FName Accent=SpellPowerId.IsNone()?SpecialEffectId:SpellPowerId;
    if(Accent==TEXT("StyxBleed")||Accent==TEXT("Rend"))Tint=FLinearColor(1.f,.65f,.7f);
    else if(Accent==TEXT("EmberBurst"))Tint=FLinearColor(1.f,.65f,.35f);
    else if(Accent==TEXT("DawnNova"))Tint=FLinearColor(1.f,.92f,.6f);
    else if(Accent==TEXT("ArtemisVolley"))Tint=FLinearColor(.65f,1.f,.75f);
    else if(WeaponKind!=ERogueWeapon::Staff&&bMagicalDamage)Tint=FLinearColor(.88f,.7f,1.f);
    SpellSprite->SetTint(Tint);
    const bool Visible=!Mode||!Mode->Hero||Mode->Hero->IsPointInCombatView(GetActorLocation(),-120.f);
    SpellSprite->SetVisibility(Visible);Sprite->SetVisibility(false);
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
    DamageType=RogueDamage::TypeForSource(InSource,DamageType);
    const bool bWarden=bHostile&&InSource.ToString().StartsWith(TEXT("Enemy.Warden."));
    bPierceSummons=bWarden;
    if(bWarden)
    {
        bCasterProjectileVisual=false;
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

void ARogueProjectile::SetCasterProjectileVisual()
{
    // Explicit caster routing, never inferred from the generic hostile flag.
    // Archers, the Warden and friendly staff bolts retain their own artwork.
    if(!bHostile||bWardenSoulVisual)return;
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/CasterProjectile/M_EmberBolt.M_EmberBolt"));
    auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/CasterProjectile/T_EmberBolt.T_EmberBolt"));
    if(!Material||!Texture)return;
    bCasterProjectileVisual=true;bReplacePhysicalSprite=true;SpellPowerId=TEXT("CasterEmberBolt");SpellAge=0.f;SpellFrame=0;
    SpellSprite->StopFlipbook();SpellSprite->SetMaterialParent(Material);
    SpellSprite->SetArt(Texture,RogueCasterProjectileArt::UVMin(0),RogueCasterProjectileArt::UVSize(),
        RogueCasterProjectileArt::Width,RogueCasterProjectileArt::Height);
    SpellSprite->SetTranslucentSortPriority(80);
    UpdateCasterProjectileVisual(0.f);
}

FVector ARogueProjectile::GetCasterVisualCoreLocation() const
{return SpellSprite->GetComponentTransform().TransformPosition(RogueCasterProjectileArt::CoreLocal());}

void ARogueProjectile::UpdateCasterProjectileVisual(float Dt)
{
    SpellAge+=FMath::Max(0.f,Dt);
    const int32 Frame=FMath::FloorToInt(SpellAge*RogueCasterProjectileArt::FramesPerSecond)%RogueCasterProjectileArt::FrameCount;
    if(Frame!=SpellFrame){SpellFrame=Frame;SpellSprite->SetUV(RogueCasterProjectileArt::UVMin(Frame),RogueCasterProjectileArt::UVSize());}
    const FQuat Rotation=ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing::Travel,
        FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y,Velocity.X)));
    SpellSprite->SetWorldRotation(Rotation);
    const FVector CoreOffset=Rotation.RotateVector(FVector((RogueCasterProjectileArt::CoreX-RogueCasterProjectileArt::CropX-
        RogueCasterProjectileArt::CropWidth*.5f)*RogueCasterProjectileArt::WorldPerPixel,0,0));
    const float HalfDiagonal=FMath::Sqrt(FMath::Square(RogueCasterProjectileArt::Width)+FMath::Square(RogueCasterProjectileArt::Height))*.5f;
    const FVector Clearance=RogueWorldProjection::TowardCamera()*((HalfDiagonal*RogueWorldProjection::Up().Z+2.f)/RogueWorldProjection::TowardCamera().Z);
    SpellSprite->SetWorldLocation(GetActorLocation()+Clearance-CoreOffset);
    // Threat silhouettes stay visible even at the lowest optional-effects setting.
    SpellSprite->SetTint(FLinearColor::White);SpellSprite->SetVisibility(true);Sprite->SetVisibility(false);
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
    if(bBasicWeaponVisual&&!bReplace){SpellPowerId=PowerId;SetBasicWeaponVisual();return;}
    // An explicit independent spell keeps its own authored shape and animation.
    if(bBasicWeaponVisual){bBasicWeaponVisual=false;SpellSprite->SetMaterialParent(nullptr);}
    SpellPowerId=PowerId; bReplacePhysicalSprite=bReplace||WeaponKind==ERogueWeapon::Staff; SpellAge=0.f; SpellFrame=-1;
    UTexture2D* Texture=ARogueVFXSystem::SchoolTexture(ARogueVFXSystem::SchoolForPower(PowerId));
    const float Width=(WeaponKind==ERogueWeapon::Staff?95.f:110.f)*PrimaryVisualCoverage;
    const float Height=(WeaponKind==ERogueWeapon::Staff?64.f:35.f)*PrimaryVisualCoverage;
    FVector2D UV,UVSize; ARogueVFXSystem::GetFrameRegion(ARogueVFXSystem::SchoolForPower(PowerId),0,0,UV,UVSize);
    SpellSprite->SetArt(Texture,UV,UVSize,Width*UVSize.X*8.f,Height*UVSize.Y*4.f);
    SpellSprite->SetRelativeLocation(FVector(0,0,32));
    UpdateSpellVisual(0.f);
}
void ARogueProjectile::UpdateSpellVisual(float Dt)
{
    if(bMoonScythe){UpdateMoonScytheVisual(Dt);return;}
    if(bWardenSoulVisual){UpdateWardenSoulVisual(Dt);return;}
    if(bCasterProjectileVisual){UpdateCasterProjectileVisual(Dt);return;}
    if(bBasicWeaponVisual){UpdateBasicWeaponVisual();return;}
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
    // The projectile body is essential feedback; the strength setting may hide
    // optional overlays and trails, but never replace a bolt with the old pellet.
    const bool bVisible=(bReplacePhysicalSprite||Strength>0.f) && SpellSprite->GetArtTexture() && (!Mode || !Mode->Hero || Mode->Hero->IsPointInCombatView(GetActorLocation(),-100.f));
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
        if (!It->IsActorBeingDestroyed() && !It->bMoonScythe && It->DamageSourceId!=TEXT("Power.DivineReprisal") &&
            It->DamageSourceId!=TEXT("Power.WildHunt") && ++Count >= 384) return nullptr;
    return World->SpawnActor<ARogueProjectile>(Position, FRotator::ZeroRotator);
}

ARogueProjectile* ARogueProjectile::SpawnMoonScythe(UWorld* World,FVector Position)
{
    if(!World)return nullptr;
    auto* Blade=World->SpawnActor<ARogueProjectile>(Position,FRotator::ZeroRotator);
    // Reserve before initializing the complete simultaneous volley so these
    // actors never consume another power's or an enemy's bounded shot budget.
    if(Blade)Blade->bMoonScythe=true;
    return Blade;
}

void ARogueProjectile::ConfigureOptions(const FRogueProjectileOptions& InOptions)
{
    Options = InOptions;
    // Ricochet supplies its owned-only retention bonus in the hero stats; the
    // projectile must preserve that value without granting the bonus again.
    if (Options.WeaponVolley) Options.ChainRetention = FMath::Min(.80f, Options.ChainRetention);
    if(Options.bOverrideDamageType)SetDamageType(Options.DamageType);
    if(Options.StatusPayload.Effect!=ERogueStatusEffect::None)SetStatusPayload(Options.StatusPayload);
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
    if (ChainsRemaining<=0 || (Options.WeaponVolley && Options.WeaponVolley->RemainingChains<=0) || !Mode || Mode->Phase != ERoguePhase::Playing) return false;
    ARogueEnemy* Best=nullptr; float Distance=FMath::Square(Options.ChainRange);
    for (ARogueEnemy* Enemy:Mode->Enemies)
    {
        if (!IsValid(Enemy)||Enemy->bDead||HasHit(Enemy)||
            (Mode->Hero && !Mode->Hero->IsPointInCombatView(Enemy->GetActorLocation(),5.f))) continue;
        const float Candidate=FVector::DistSquared2D(Impact,Enemy->GetActorLocation());
        if(Candidate<Distance) {Best=Enemy;Distance=Candidate;}
    }
    if(!Best) return false;
    --ChainsRemaining;
    if (Options.WeaponVolley) --Options.WeaponVolley->RemainingChains;
    ++ChainIndex; ChainTarget=Best;
    ARogueVFXSystem::Trail(this,ARogueVFXSystem::SchoolForPower(SpellPowerId.IsNone()?FName(TEXT("Ricochet")):SpellPowerId),Impact,(Best->GetActorLocation()-Impact).GetSafeNormal2D(),38.f);
    MaximumTravelDistance += Options.ChainRange;
    Damage*=Options.ChainRetention; BleedDamage*=Options.ChainRetention; SecondaryBleedDamage*=Options.ChainRetention;
    StatusPayload.DPS*=Options.ChainRetention;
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
        Child->InitializeWeapon(Direction,Damage*Options.SplitDamageMultiplier,0,WeaponKind,1.f,360.f,0.f,bCriticalHit,bMagicalDamage,NAME_None,FMath::Square(PrimaryVisualCoverage));
        FRogueProjectileOptions ChildOptions; ChildOptions.bPrimary=false;ChildOptions.bAllowProcs=false;ChildOptions.bSummon=Options.bSummon;
        ChildOptions.bAllowPowerEcho=false;
        Child->ConfigureOptions(ChildOptions);
        Child->SetDamageSource(DamageSourceId);
        Child->SetDamageType(DamageType);
        // Split children share lineage and carry no status proc, preventing recursive effects.
        if(!SpellPowerId.IsNone()) Child->SetSpellVisual(SpellPowerId,bBasicWeaponVisual?false:bReplacePhysicalSprite);
        Child->LineageHits=LineageHits;
    }
}

void ARogueProjectile::ApplyWeaponDebuff(ARogueEnemy* Enemy)
{
    if (!Enemy || Enemy->bDead || Options.bSecondaryWeaponHit) return;
    if(bMoonScythe&&bMoonwake)
    {
        // Major bosses also halve ApplySlow effects in GetMovementSlow, so
        // .7 here yields the same final .35 resistance used by frost payloads.
        const float Resistance=ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.7f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f;
        Enemy->ApplySlow(.25f*Resistance,2.f);
        if (Mode && Mode->Divinity) Mode->Divinity->MarkEvolutionTarget(URogueRunReport::PowerSource(TEXT("MoonScythe")), Enemy, 2.f, .15f);
    }
    if (SpellPowerId == TEXT("DivineReprisal") && Mode && Mode->Divinity && Mode->Divinity->HasEvolution(TEXT("DivineReprisal"), TEXT("Binding")))
        Mode->Divinity->MarkEvolutionTarget(URogueRunReport::PowerSource(TEXT("DivineReprisal")), Enemy, 2.f, .15f);
    if (Options.WeaponVolley && Mode && Mode->Hero && Mode->Hero->GetCombatStats().WeaponSlowFraction > 0.f)
        Enemy->ApplySlow(FMath::Min(.4f, Mode->Hero->GetCombatStats().WeaponSlowFraction), 2.f);
    if (SpecialEffectId == TEXT("MoonChill")) Enemy->ApplySlow(.25f, 1.5f);
    else if (SpecialEffectId == TEXT("HecateHex")) Enemy->ApplyHex(4.f);
    if(Options.SlowFraction>0.f) Enemy->ApplySlow(Options.SlowFraction,Options.SlowDuration);
    if(Options.bPrimary && Mode && Mode->Hero)
    {
        if(Mode->Hero->HasKeystone(TEXT("Hecate.HexDominion"))) Enemy->ApplyHex(4.f,0.f);
        if(ChainIndex>0 && Mode->Hero->HasKeystone(TEXT("Atalanta.MoonboundArrows"))) Enemy->ApplySlow(.25f,2.f);
    }
}

FRogueDamageHit ARogueProjectile::MakeDamageHit(float Multiplier,bool bArea,const ARogueEnemy* Target) const
{
    FRogueDamageHit Hit;Hit.Amount=Damage*Multiplier;Hit.Type=DamageType;Hit.SourceId=DamageSourceId;
    Hit.Delivery=ERogueDamageDelivery::Projectile|RogueDamage::DeliveryForSource(DamageSourceId);
    if(bArea)Hit.Delivery|=ERogueDamageDelivery::Area;
    if(Options.bSummon)Hit.Delivery|=ERogueDamageDelivery::Summon;
    Hit.bFromSummon=Options.bSummon;Hit.bCritical=bCriticalHit;
    Hit.bIsEcho=Options.bIsEcho;
    Hit.bEchoWillFollow=Options.bEchoWillFollow;
    Hit.bAllowEcho=Options.bAllowPowerEcho&&!bArea&&ChainIndex==0&&!bMoonReturning&&!Options.bSecondaryWeaponHit;
    Hit.WeaponVolley=Options.WeaponVolley?Options.WeaponVolley->VolleyNumber:0;
    Hit.EquipmentVolley=Options.WeaponVolley;
    Hit.bAllowEquipmentProcs=!bArea&&(Options.bSummon||Options.bAllowProcs)&&!Options.bSecondaryWeaponHit&&
        (!Options.WeaponVolley||!Target||!Options.WeaponVolley->ProcTargets.Contains(const_cast<ARogueEnemy*>(Target)));
    Hit.BleedDPS=BleedDamage*Multiplier;Hit.SecondaryBleedSource=SecondaryBleedSourceId;
    Hit.SecondaryBleedDPS=SecondaryBleedDamage*Multiplier;Hit.Status=StatusPayload;Hit.Status.DPS*=Multiplier;
    if (Target && Options.WeaponVolley && Mode && Mode->Hero)
        Hit.Amount *= 1.f + (Target->IsBleeding() ? Mode->Hero->Stats.WeaponVsBleedingBonus : 0.f) +
            (Target->IsHexed() || Target->GetMovementSlow() > 0.f ? Mode->Hero->Stats.WeaponVsControlledBonus : 0.f);
    if(Target&&DamageSourceId==TEXT("Power.DivineReprisal")&&Hit.Status.Effect==ERogueStatusEffect::Frost)
        Hit.Status.Magnitude*=ARogueEnemy::IsMajorBossKind(Target->Kind)?.35f:ARogueEnemy::IsEliteKind(Target->Kind)?.6f:1.f;
    return Hit;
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
        Enemy->TakeTypedHit(MakeDamageHit(SplashDamageMultiplier,true,Enemy));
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
    if(bMoonScythe&&(!MoonOwner.IsValid()||MoonOwner->IsActorBeingDestroyed()||MoonOwner->Health<=0.f||
        !Mode||Mode->Hero.Get()!=MoonOwner.Get()||Mode->Phase==ERoguePhase::Preparation||
        Mode->Phase==ERoguePhase::Victory||Mode->Phase==ERoguePhase::Defeat))
    {Destroy();return;}
    if (!Mode || Mode->Phase != ERoguePhase::Playing)
    {
        // Settings and camera changes still update presentation while simulation is frozen.
        UpdateSpellVisual(0.f);
        return;
    }
    if(bMoonScythe&&DeltaSeconds>1.f/60.f)
    {
        float Left=DeltaSeconds;
        while(Left>0.f&&!IsActorBeingDestroyed()&&Mode->Phase==ERoguePhase::Playing)
        {const float Step=FMath::Min(Left,1.f/60.f);Left=FMath::Max(0.f,Left-Step);Tick(Step);}
        return;
    }
    if(TickMoonAscension(DeltaSeconds))return;
    if(bMoonScythe&&!bMoonReturning)UpdateMoonSeeking(DeltaSeconds);
    const FVector Start = GetActorLocation();
    if(bMoonReturning)
    {
        if(FVector::DistSquared2D(Start,MoonOwner->GetActorLocation())<=KINDA_SMALL_NUMBER)
        {SetActorLocation(MoonOwner->GetActorLocation());Destroy();return;}
        UpdateMoonReturnVelocity();
    }
    float MoonApproachBudget=FMath::Max(0.f,MaximumTravelDistance-DistanceTraveled);
    if(bMoonScythe&&MoonAscensionBranch==1&&!bMoonReturning&&MoonTarget.IsValid()&&!MoonTarget->bDead)
        MoonApproachBudget=FMath::Min(MoonApproachBudget,float(FVector::Dist2D(Start,MoonTarget->GetActorLocation())));
    const float AvailableTravel=bMoonReturning?FVector::Dist2D(Start,MoonOwner->GetActorLocation()):
        MoonApproachBudget;
    const float Speed=FMath::Max(1.f,float(Velocity.Size2D()));
    float SimulationDt=bMoonScythe?FMath::Min(FMath::Max(0.f,DeltaSeconds),AvailableTravel/Speed):DeltaSeconds;
    if(bMoonScythe&&!bMoonReturning)SimulationDt=FMath::Min(SimulationDt,FMath::Max(0.f,RemainingLife));
    if(ChainTarget.IsValid() && !ChainTarget->bDead)
        Velocity=(ChainTarget->GetActorLocation()-Start).GetSafeNormal2D()*Velocity.Size2D();
    UpdatePhysicalFacing();
    const float DesiredTravel = FMath::Min(static_cast<float>(Velocity.Size2D()) * SimulationDt,AvailableTravel);
    const bool bGroundSpell=SpellPowerId==TEXT("DivineReprisal")||SpellPowerId==TEXT("WildHunt");
    const float Travel=bMoonScythe&&!bMoonReturning?RogueMoonScytheArt::ClearTravel(this,Start,Velocity.GetSafeNormal2D(),DesiredTravel,Radius,DistanceTraveled):
        bGroundSpell?FMath::Clamp(ARogueHero::GetClearMeleeReach(this,Start,Velocity.GetSafeNormal2D(),DesiredTravel+FMath::Max(1.f,Radius),Radius)-FMath::Max(1.f,Radius),0.f,DesiredTravel):DesiredTravel;
    const bool bTerrainHit=((bMoonScythe&&!bMoonReturning)||bGroundSpell)&&Travel<DesiredTravel;
    if(bTerrainHit)SimulationDt=Travel/Speed;
    if(!bMoonReturning)RemainingLife-=SimulationDt;
    if(RemainingLife<=0.f&&!bMoonScythe){Destroy();return;}
    UpdateSpellVisual(SimulationDt);
    if(bTerrainHit&&Travel<=KINDA_SMALL_NUMBER)
    {
        if(!bMoonReturnEnabled){Destroy();return;}
        BeginMoonReturn();
        if(FVector::DistSquared2D(Start,MoonOwner->GetActorLocation())<=KINDA_SMALL_NUMBER)Destroy();
        else if(DeltaSeconds>KINDA_SMALL_NUMBER)Tick(DeltaSeconds);
        return;
    }
    const FVector End = Start + Velocity.GetSafeNormal2D() * Travel;
    TrailCountdown -= DeltaSeconds;
    if (!bHostile && !bMoonScythe && (!SpellPowerId.IsNone() || ChainIndex > 0 || WeaponKind == ERogueWeapon::Bow) && TrailCountdown <= 0.f && ARogueHero::EffectsStrength(this) > 0.f)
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
        // A dodged crossing is not an impact. Remove only the hero from this
        // sweep so the same segment still reaches allies behind them. Ordinary
        // hit immunity and shields retain their existing projectile behavior.
        if(Mode->Hero&&!Mode->Hero->HasDodgeInvulnerability())
            SegmentHitsCircle(Start,End,Mode->Hero->GetActorLocation(),Radius+24.f,HeroFraction);
        ARogueSummon* AllyHit=nullptr;float AllyFraction=HeroFraction;
        if(Mode->Summons) for(ARogueSummon* Ally:Mode->Summons->GetPool())
        {
            if(!IsValid(Ally)||!Ally->IsActive()||!SegmentHitsCircle(Start,End,Ally->GetActorLocation(),Radius+Ally->GetCollisionRadius(),Fraction))continue;
            if(bPierceSummons)
            {
                // Warden soul bolts keep their warned lane through an army.
                // Each ally takes one hit, including across overlapping frames;
                // allies behind the player's first impact are never hit.
                if(Fraction<=1.f&&Fraction<HeroFraction&&!DamagedSummons.Contains(Ally))
                {DamagedSummons.Add(Ally);Ally->ReceiveDamage(Damage);}
            }
            else if(Fraction<AllyFraction){AllyHit=Ally;AllyFraction=Fraction;}
        }
        if(AllyHit) {AllyHit->ReceiveDamage(Damage);Destroy();return;}
        if (Mode->Hero && HeroFraction <= 1.f)
        {
            Mode->Hero->ReceiveDamage(Damage, DamageSourceId);
            Destroy();
            return;
        }
    }
    else if(!bPowerSpent)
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
            if (!IsValid(Impact.Enemy) || Impact.Enemy->bDead || HasHit(Impact.Enemy) || Mode->Phase != ERoguePhase::Playing) continue;
            const FVector ImpactPosition = FMath::Lerp(Start, End, Impact.Fraction);
            // The spectral recovery can cross props, but a blocked blade may
            // not damage an enemy through them. Test each swept impact rather
            // than only the frame's endpoints (which can both be clear).
            if(bMoonReturning&&(!ARogueArena::IsPositionClear(ImpactPosition,Radius,this,false,true)||
                !ARogueHero::HasClearMeleePath(Mode,ImpactPosition,Impact.Enemy->GetActorLocation(),3.f)))continue;
            HitEnemies.Add(Impact.Enemy);
            if(LineageHits) LineageHits->Add(Impact.Enemy);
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
            Impact.Enemy->TakeTypedHitFrom(AttackOrigin,MakeDamageHit(1.f,false,Impact.Enemy));
            ApplySplash(ImpactPosition, Impact.Enemy);
            if(Mode->Divinity && Options.bPrimary && Options.bAllowProcs &&
                (!Options.WeaponVolley || !Options.WeaponVolley->ProcTargets.Contains(Impact.Enemy)))
            {
                if (Options.WeaponVolley) Options.WeaponVolley->ProcTargets.Add(Impact.Enemy);
                Mode->Divinity->OnPrimaryHit(Impact.Enemy,FMath::Max(0.f,BeforeHealth-Impact.Enemy->Health),bCriticalHit);
            }
            SplitAt(ImpactPosition);
            if(bMoonScythe)continue;
            if(PierceRemaining>0)
            {
                --PierceRemaining;
                if (Options.WeaponVolley)
                {
                    Damage *= RogueWeaponBalance::PierceRetention; BleedDamage *= RogueWeaponBalance::PierceRetention;
                    SecondaryBleedDamage *= RogueWeaponBalance::PierceRetention; StatusPayload.DPS *= RogueWeaponBalance::PierceRetention;
                }
                continue;
            }
            if(TryChain(ImpactPosition))
            {
                DistanceTraveled -= Travel * (1.f - Impact.Fraction);
                return;
            }
            if(PowerLinger>0.f)
            {
                bPowerSpent=bPowerLingering=true;MaximumTravelDistance=DistanceTraveled;RemainingLife=PowerLinger;
                SetActorLocation(ImpactPosition);return;
            }
            Destroy();return;
        }
    }
    SetActorLocation(End);
    if(bMoonScythe)UpdateMoonScytheVisual(0.f);
    if(bMoonScythe&&MoonAscensionBranch==1&&MoonAscensionPhase==0&&!bMoonReturning&&!bTerrainHit&&
        ((MoonTarget.IsValid()&&FVector::DistSquared2D(End,MoonTarget->GetActorLocation())<=FMath::Square(Radius+MoonTarget->CollisionRadius))||
         DistanceTraveled>=MaximumTravelDistance-KINDA_SMALL_NUMBER||RemainingLife<=0.f))
    {
        BeginMoonOrbit();
        const float Leftover=FMath::Max(0.f,DeltaSeconds-SimulationDt);if(Leftover>KINDA_SMALL_NUMBER)TickMoonAscension(Leftover);
        return;
    }
    if(bMoonScythe&&bMoonReturnEnabled&&!bMoonReturning&&
        (bTerrainHit||DistanceTraveled>=MaximumTravelDistance-KINDA_SMALL_NUMBER||RemainingLife<=0.f))
    {
        BeginMoonReturn();
        const float Leftover=FMath::Max(0.f,DeltaSeconds-SimulationDt);
        if(FVector::DistSquared2D(End,MoonOwner->GetActorLocation())<=KINDA_SMALL_NUMBER)Destroy();
        else if(Leftover>KINDA_SMALL_NUMBER)Tick(Leftover);
        return;
    }
    if(bMoonReturning)
    {
        if(Travel>=AvailableTravel-KINDA_SMALL_NUMBER)
        {SetActorLocation(MoonOwner->GetActorLocation());Destroy();}
        return;
    }
    if(DistanceTraveled>=MaximumTravelDistance-KINDA_SMALL_NUMBER&&PowerLinger>0.f)
    {
        if(!bPowerLingering){bPowerLingering=true;RemainingLife=PowerLinger;}
        return;
    }
    if (DistanceTraveled >= MaximumTravelDistance-KINDA_SMALL_NUMBER||bTerrainHit||(bMoonScythe&&RemainingLife<=0.f)) Destroy();
}
