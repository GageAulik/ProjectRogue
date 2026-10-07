#include "RoguePickup.h"
#include "RogueLootScarcity.h"
#include "RogueWorldProjection.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueAudio.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueExperience.h"
#include "RoguePowerScrolls.h"
#include "RoguePowerScrollArt.h"
#include "RogueDivineSparkArt.h"
#include "RogueCausewayArt.h"
#include "RogueMaps.h"
#include "RogueDivinity.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"

ARoguePickup::ARoguePickup()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("PickupSprite"));
    Sprite->SetupAttachment(RootComponent);
    CrystalArt = CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("ExperienceCrystalArt"));
    CrystalArt->SetupAttachment(RootComponent);
    CrystalArt->SetVisibility(false);
    Halo = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("PickupHalo"));
    Halo->SetupAttachment(RootComponent);
    RarityBadge = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("RarityBadge"));
    RarityBadge->SetupAttachment(RootComponent);
    EquipmentBeam=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EquipmentBeam"));
    EquipmentBeam->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    if(Plane.Succeeded())EquipmentBeam->SetStaticMesh(Plane.Object);
    EquipmentBeam->SetMobility(EComponentMobility::Movable);
    EquipmentBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    EquipmentBeam->SetGenerateOverlapEvents(false);EquipmentBeam->SetCastShadow(false);
    EquipmentBeam->bReceivesDecals=false;
    EquipmentBeam->SetRelativeRotation(RogueWorldProjection::BillboardRotation());
    EquipmentBeam->SetRelativeScale3D(FVector(EquipmentBeamWidth/100.f,EquipmentBeamHeight/100.f,1.f));
    EquipmentBeam->SetRelativeLocation(RogueWorldProjection::FootOffset(EquipmentBeamHeight));
    EquipmentBeam->SetVisibility(false);
    RarityBadge->SetVisibility(false);
    DivineSparkShield=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DivineSparkShield"));
    DivineSparkShield->SetupAttachment(RootComponent);
    if(Plane.Succeeded())DivineSparkShield->SetStaticMesh(Plane.Object);
    DivineSparkShield->SetMobility(EComponentMobility::Movable);
    DivineSparkShield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DivineSparkShield->SetGenerateOverlapEvents(false);DivineSparkShield->SetCastShadow(false);
    DivineSparkShield->bReceivesDecals=false;DivineSparkShield->SetTranslucentSortPriority(45);
    DivineSparkShield->SetVisibility(false);
}

void ARoguePickup::BeginPlay()
{
    Super::BeginPlay();
    Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this));
    if(Mode&&Mode->Phase==ERoguePhase::Playing)
    {
        // A flying enemy can die over water. Keep its ground rewards reachable
        // on the nearest bank or stone crossing without changing their value.
        const FVector Position=GetActorLocation();
        FVector Ground=ARogueArena::ResolveMovement(Position,Position,0.f,this);
        Ground.Z=Position.Z;SetActorLocation(Ground);
    }
}

void ARoguePickup::EndPlay(const EEndPlayReason::Type Reason)
{
    EquipmentBeam->SetVisibility(false);DivineSparkShield->SetVisibility(false);
    if (Mode && Mode->Expedition) Mode->Expedition->RemoveRarePickupMarker(this);
    Super::EndPlay(Reason);
}

void ARoguePickup::ConfigureHalo(FLinearColor Color, float Size)
{
    Halo->SetSprite(TEXT("Rune"), Size, Size);
    Halo->SetRelativeRotation(FRotator::ZeroRotator);
    Halo->SetRelativeLocation(FVector(0, 0, 1));
    Halo->SetTint(Color);
}

void ARoguePickup::ConfigureEquipmentBeam()
{
    if(!EquipmentBeamMaterial)
    {
        if(auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Scarcity/M_EquipmentPickupBeam.M_EquipmentPickupBeam")))
        {
            EquipmentBeamMaterial=UMaterialInstanceDynamic::Create(Parent,this);
            EquipmentBeam->SetMaterial(0,EquipmentBeamMaterial);
        }
    }
    if(EquipmentBeamMaterial)EquipmentBeamMaterial->SetVectorParameterValue(TEXT("Tint"),URogueProgression::RarityColor(Item.Rarity));
    // Only the small item bobs. The beam begins at the real ground point.
    EquipmentBeam->SetRelativeLocation(RogueWorldProjection::FootOffset(EquipmentBeamHeight));
    UpdateEquipmentBeamVisibility();
}

void ARoguePickup::UpdateEquipmentBeamVisibility()
{
    const bool bRunEnded=Mode&&(Mode->Phase==ERoguePhase::Victory||Mode->Phase==ERoguePhase::Defeat||Mode->Phase==ERoguePhase::Preparation);
    EquipmentBeam->SetVisibility(Kind==ERoguePickupKind::Equipment&&!bConsumed&&!bRunEnded&&EquipmentBeamMaterial!=nullptr);
}

void ARoguePickup::InitializeExperience(int64 Amount)
{
    EquipmentBeam->SetVisibility(false);
    ExperienceAmount = FMath::Max(int64(1), Amount);
    Kind = ERoguePickupKind::Experience; bEquipment = false;
    RarityBadge->SetVisibility(false);
    ExperienceTier = RogueExperience::TierIndexForAmount(ExperienceAmount);
    const FRogueExperienceTier& Tier = RogueExperience::GetTiers()[ExperienceTier];
    Sprite->SetSprite(TEXT("XP"), 84.f, 96.f); // Original padded fallback silhouette.
    Sprite->SetTint(Tier.Color);
    UTexture2D* Texture = LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Pursuit/T_ExperienceCrystals.T_ExperienceCrystals"));
    const FVector2D UVMin(double(Tier.SourceRect.Min.X)/RogueExperience::ArtWidth,double(Tier.SourceRect.Min.Y)/RogueExperience::ArtHeight);
    const FVector2D UVSize(double(Tier.SourceRect.Width())/RogueExperience::ArtWidth,double(Tier.SourceRect.Height())/RogueExperience::ArtHeight);
    const float ArtWidth=Tier.Height*Tier.SourceRect.Width()/Tier.SourceRect.Height();
    UMaterialInterface* CrystalMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Pursuit/M_ExperienceCrystal.M_ExperienceCrystal"));
    CrystalArt->SetMaterialParent(CrystalMaterial);
    CrystalArt->SetArt(Texture,UVMin,UVSize,ArtWidth,Tier.Height,Tier.Color);
    // Every tier uses the same measured crystal proportions. The legacy
    // crystal remains a readable tier-colored fallback for an unavailable import.
    const bool bImported = Texture && CrystalMaterial && Cast<UMaterialInstanceDynamic>(CrystalArt->GetMaterial(0));
    const float Height=bImported?Tier.Height:Sprite->GetSpriteHeight();
    Sprite->SetRelativeLocation(RogueWorldProjection::FootOffset(Height));
    CrystalArt->SetVisibility(bImported);
    CrystalArt->SetRelativeLocation(Sprite->GetRelativeLocation());
    Sprite->SetVisibility(!bImported);
    ConfigureHalo(FLinearColor(Tier.Color.R*.09f,Tier.Color.G*.09f,Tier.Color.B*.09f,1.f),28.f);
}

bool ARoguePickup::IsUsingExperienceArt() const
{
    return Kind == ERoguePickupKind::Experience && CrystalArt && CrystalArt->IsVisible() &&
        CrystalArt->GetArtTexture() && Cast<UMaterialInstanceDynamic>(CrystalArt->GetMaterial(0));
}

void ARoguePickup::ActivateExperience(int64 Amount,int64 RecordId,const FVector& Position)
{
    bConsumed=false;bMagnetized=false;bGlobalMagnet=false;AttractionSpeed=120.f;Age=0.f;
    ExperienceRecordId=RecordId;
    EquipmentRecordId=ObolRecordId=PowerScrollRecordId=DivineSparkRecordId=0;
    FVector Ground=ARogueArena::ResolveMovement(Position,Position,0.f,this);
    Ground.Z=Position.Z;SetActorLocation(Ground);
    InitializeExperience(Amount);
    SetActorHiddenInGame(false);SetActorTickEnabled(true);
}

void ARoguePickup::DeactivateExperience()
{
    bConsumed=true;bMagnetized=false;bGlobalMagnet=false;
    ExperienceRecordId=0;
    SetActorHiddenInGame(true);SetActorTickEnabled(false);
}

void ARoguePickup::InitializeObols(int32 Amount)
{
    EquipmentBeam->SetVisibility(false);
    Kind=ERoguePickupKind::Obol;bEquipment=false;ObolAmount=FMath::Max(1,Amount);
    CrystalArt->SetVisibility(false);RarityBadge->SetVisibility(false);Sprite->SetVisibility(true);
    const float Size=ObolAmount>=30?52.f:ObolAmount>=5?44.f:36.f;
    Sprite->SetSprite(TEXT("ObolCoin"),Size,Size);
    Sprite->SetAnimationProfile(TEXT("ObolCoin"));
    Sprite->PlayAnimation(ERogueAnimationState::Idle);
    Sprite->SetTint(FLinearColor::White);
    ConfigureHalo(FLinearColor(.18f,.095f,.015f,1.f),Size*.85f);
}

void ARoguePickup::InitializeEquipment(const FRogueItem& InItem)
{
    Item = InItem; Kind = ERoguePickupKind::Equipment; bEquipment = true;
    CrystalArt->SetVisibility(false); Sprite->SetVisibility(true);
    const bool bNamed=Item.Rarity>=ERogueRarity::Unique;
    const float ArtSize=RogueLootScarcity::EquipmentVisualSize(bNamed);
    Sprite->SetSprite(URogueProgression::GetItemIconName(Item), ArtSize, ArtSize);
    Sprite->SetTint(FLinearColor::White);
    ConfigureHalo(URogueProgression::RarityColor(Item.Rarity) * .48f, 45.f);
    ConfigureEquipmentBeam();
    RarityBadge->SetVisibility(bNamed);
    if(bNamed)
    {
        RarityBadge->SetSprite(Item.Rarity==ERogueRarity::Legendary ? TEXT("LegendaryMark") : TEXT("UniqueMark"),12,12);
        RarityBadge->SetRelativeLocation(FVector(22.5f,-27.5f,21.f));
        RarityBadge->SetTint(URogueProgression::RarityColor(Item.Rarity));
    }
}

void ARoguePickup::InitializeHeart(float Fraction)
{
    EquipmentBeam->SetVisibility(false);
    Kind = ERoguePickupKind::Heart; bEquipment = false;
    CrystalArt->SetVisibility(false); Sprite->SetVisibility(true);
    RarityBadge->SetVisibility(false);
    HealingFraction = FMath::Clamp(Fraction, .01f, 1.f);
    Sprite->SetSprite(TEXT("Heart"), 55.f, 60.f);
    Sprite->SetTint(FLinearColor::White);
    ConfigureHalo(FLinearColor(.4f, .045f, .065f), 62.f);
    if (Mode && Mode->Expedition) Mode->Expedition->UpdateRarePickupMarker(this);
}

void ARoguePickup::InitializeMagnet()
{
    EquipmentBeam->SetVisibility(false);
    Kind = ERoguePickupKind::Magnet; bEquipment = false;
    CrystalArt->SetVisibility(false); Sprite->SetVisibility(true);
    RarityBadge->SetVisibility(false);
    Sprite->SetSprite(TEXT("Magnet"), 60.f, 66.f);
    Sprite->SetTint(FLinearColor::White);
    ConfigureHalo(FLinearColor(.1f, .26f, .5f), 72.f);
    if (Mode && Mode->Expedition) Mode->Expedition->UpdateRarePickupMarker(this);
}

bool ARoguePickup::GetOdynIconUV(FVector2D& Min,FVector2D& Size)
{
    Min=FVector2D(76./1536.,777./1024.);
    Size=FVector2D(129./1536.,213./1024.); return true;
}

void ARoguePickup::InitializeOdynLightning()
{
    EquipmentBeam->SetVisibility(false);
    Kind=ERoguePickupKind::OdynLightning; bEquipment=false;
    RarityBadge->SetVisibility(false);
    Sprite->SetSprite(TEXT("LegendaryMark"),58.f,66.f); Sprite->SetTint(FLinearColor(.7f,.85f,1.f));
    FVector2D Min,Size;
    UTexture2D* Texture=GetOdynIconUV(Min,Size)?LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Wayfarer/T_WayfarerSymbols.T_WayfarerSymbols")):nullptr;
    CrystalArt->SetMaterialParent(nullptr);
    CrystalArt->SetArt(Texture,Min,Size,64.f*129.f/213.f,64.f,FLinearColor::White);
    CrystalArt->SetRelativeLocation(Sprite->GetRelativeLocation());
    Sprite->SetVisibility(Texture==nullptr); CrystalArt->SetVisibility(Texture!=nullptr);
    ConfigureHalo(FLinearColor(.12f,.22f,.42f),70.f);
    if (Mode && Mode->Expedition) Mode->Expedition->UpdateRarePickupMarker(this);
}

void ARoguePickup::AttractGlobally()
{
    if (Kind != ERoguePickupKind::Experience && Kind != ERoguePickupKind::Obol) return;
    bGlobalMagnet = true; bMagnetized = true;
    AttractionSpeed = FMath::Max(AttractionSpeed, 280.f);
}

void ARoguePickup::InitializePowerScroll(int64 RewardId)
{
    EquipmentBeam->SetVisibility(false);
    Kind=ERoguePickupKind::PowerScroll;PowerScrollRecordId=RewardId;bEquipment=false;
    bMagnetized=false;bGlobalMagnet=false;RarityBadge->SetVisibility(false);
    constexpr float Height=86.f;
    Sprite->SetSprite(TEXT("LegendaryMark"),Height,Height);Sprite->SetTint(FLinearColor(1.f,.78f,.35f));
    UTexture2D* Texture=RoguePowerScrollArt::Texture();
    CrystalArt->SetMaterialParent(nullptr);
    CrystalArt->SetArt(Texture,RoguePowerScrollArt::UVMin(),RoguePowerScrollArt::UVSize(),Height*RoguePowerScrollArt::Aspect(),Height);
    CrystalArt->SetRelativeLocation(RogueWorldProjection::FootOffset(Height));
    Sprite->SetRelativeLocation(CrystalArt->GetRelativeLocation());
    CrystalArt->SetVisibility(Texture!=nullptr);Sprite->SetVisibility(Texture==nullptr);
    ConfigureHalo(FLinearColor(.09f,.19f,.20f,1.f),72.f);
}

void ARoguePickup::InitializeDivineSpark(int64 RewardId)
{
    EquipmentBeam->SetVisibility(false);Kind=ERoguePickupKind::DivineSpark;DivineSparkRecordId=RewardId;bEquipment=false;
    bMagnetized=bGlobalMagnet=false;RarityBadge->SetVisibility(false);
    constexpr float Height=58.f;
    Sprite->SetSprite(TEXT("LegendaryMark"),Height,Height);Sprite->SetTint(FLinearColor(1.f,.78f,.35f));
    const auto Form=RogueAscensionArt::EForm::DivineSpark;
    const bool bChalice=Mode&&RogueMaps::IsCauseway(Mode->GetActiveMapId());
    const FVector2D Size=bChalice?RogueCausewayArt::Configure(CrystalArt,TEXT("Chalice"),Height):
        RogueAscensionArt::Configure(CrystalArt,Form,Height,Height,0);
    const bool bArtReady=!Size.IsNearlyZero();
    if(!bChalice)CrystalArt->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,RogueAscensionArt::Region(Form).Anchor));
    Sprite->SetRelativeLocation(CrystalArt->GetRelativeLocation());
    CrystalArt->SetVisibility(bArtReady);Sprite->SetVisibility(!bArtReady);
    ConfigureHalo(FLinearColor(.24f,.12f,.035f,1.f),62.f);
    if(!DivineSparkShieldMaterial)if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Evolutions/M_DivineSparkBubble.M_DivineSparkBubble")))
    {DivineSparkShieldMaterial=UMaterialInstanceDynamic::Create(Material,this);DivineSparkShield->SetMaterial(0,DivineSparkShieldMaterial);}
    SparkShieldDropRemaining=0.f;bSparkShielded=false;
    SetDivineSparkShielded(!Mode||!Mode->Divinity||!Mode->Divinity->CanCollectDivineSpark(RewardId));
}

void ARoguePickup::SetDivineSparkShielded(bool bShielded)
{
    if(Kind!=ERoguePickupKind::DivineSpark)return;
    if(bSparkShielded&&!bShielded)SparkShieldDropRemaining=.35f;
    if(bShielded)SparkShieldDropRemaining=0.f;
    bSparkShielded=bShielded;UpdateDivineSparkShield();
}

void ARoguePickup::UpdateDivineSparkShield()
{
    const bool Visible=Kind==ERoguePickupKind::DivineSpark&&!bConsumed&&DivineSparkShieldMaterial&&
        (bSparkShielded||SparkShieldDropRemaining>0.f);
    DivineSparkShield->SetVisibility(Visible);if(!Visible)return;
    // Match the player Rime Ward's camera-facing shell and draw priority.
    // The objective-only gold material remains readable above the scene depth.
    const float Drop=bSparkShielded?1.f:FMath::Clamp(SparkShieldDropRemaining/.35f,0.f,1.f);
    DivineSparkShield->SetRelativeRotation(RogueWorldProjection::BillboardRotation());
    DivineSparkShield->SetRelativeScale3D(FVector(.85f,.86f*Drop,1.f));
    DivineSparkShield->SetRelativeLocation(RogueWorldProjection::Up()*(43.f*Drop)+RogueWorldProjection::TowardCamera()*90.f);
    DivineSparkShieldMaterial->SetScalarParameterValue(TEXT("Formation"),Drop);
    DivineSparkShieldMaterial->SetScalarParameterValue(TEXT("DetailStrength"),.2f);
    DivineSparkShieldMaterial->SetScalarParameterValue(TEXT("Phase"),Age*.5f);
}

bool ARoguePickup::TryCollect()
{
    if (bConsumed || !Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing) return false;
    if (Kind==ERoguePickupKind::OdynLightning && (Mode->bVictoryPending || Mode->bInSanctuary)) return false;
    ARogueHero* Hero = Mode->Hero;
    if(Kind==ERoguePickupKind::DivineSpark)
    {
        if(!Mode->Divinity||!Mode->Divinity->CollectDivineSpark(DivineSparkRecordId,this))return false;
        bConsumed=true;Destroy();return true;
    }
    if(Kind==ERoguePickupKind::PowerScroll)
    {
        // Reserving opens the draft; only its valid selection consumes this reward.
        return Mode->BeginPowerScrollChoice(PowerScrollRecordId);
    }
    if(Kind==ERoguePickupKind::Obol)
    {
        if(!Mode->Obols || !Mode->Obols->Collect(ObolRecordId,this))return false;
        bConsumed=true;Destroy();return true;
    }
    if (Kind == ERoguePickupKind::Heart && Hero->Health >= Hero->Stats.MaxHealth - .01f) return false;
    if (Kind == ERoguePickupKind::Experience && !Mode->CanAddExperience(ExperienceAmount)) return false;
    if (Kind == ERoguePickupKind::Experience && ExperienceRecordId > 0)
    {
        // The ledger retires this presentation before awarding XP (which may open a menu).
        // Do not destroy it here: it belongs to the reusable XP presentation pool.
        return Mode->Expedition && Mode->Expedition->CollectExperience(ExperienceRecordId);
    }
    if (Kind == ERoguePickupKind::Equipment && EquipmentRecordId > 0)
    {
        if (!Mode->Expedition || !Mode->Expedition->CollectEquipment(EquipmentRecordId)) return false;
        bConsumed = true; Destroy();
        return true;
    }
    bConsumed = true;
    Destroy(); // Claim before awarding: experience can immediately open a level-up menu.
    switch (Kind)
    {
    case ERoguePickupKind::Experience:
        FRogueAudio::Play(Mode, TEXT("XP"));
        Mode->AddExperience(ExperienceAmount);
        break;
    case ERoguePickupKind::Equipment:
        FRogueAudio::Play(Mode, TEXT("Loot"));
        Mode->CollectItem(Item);
        break;
    case ERoguePickupKind::Heart:
    {
        const float Before = Hero->Health;
        Hero->RestoreLife(Hero->Stats.MaxHealth * HealingFraction * Hero->Stats.HealthPickupMultiplier,TEXT("Pickup.Heart"));
        FRogueAudio::Play(Mode, TEXT("Health"));
        Mode->Announce(FString::Printf(TEXT("HEART OF LIFE  •  +%.1f Life"), Hero->Health - Before), 1.6f);
        break;
    }
    case ERoguePickupKind::Magnet:
    {
        if(Mode->Expedition)Mode->Expedition->ActivateMagnet();
        else if(Mode->Obols)Mode->Obols->AttractAll();
        FRogueAudio::Play(Mode, TEXT("Magnet"));
        Mode->Announce(TEXT("CALL OF THE STYX  •  Lost shards and obols return"), 2.5f);
        break;
    }
    case ERoguePickupKind::OdynLightning:
        Mode->InvokeOdynLightning();
        break;
    }
    return true;
}

void ARoguePickup::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateEquipmentBeamVisibility();
    if (!Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing || bConsumed) return;
    Age += DeltaSeconds;
    SparkShieldDropRemaining=FMath::Max(0.f,SparkShieldDropRemaining-DeltaSeconds);
    UpdateDivineSparkShield();
    // Animated coins own their measured pivot. A separate bob would fight each
    // spin-frame transform and make the coin jump vertically at frame changes.
    if (Kind != ERoguePickupKind::Obol)
    {
        const float Height = Kind==ERoguePickupKind::Experience && IsUsingExperienceArt()?
            RogueExperience::GetTiers()[ExperienceTier].Height:Sprite->GetSpriteHeight();
        Sprite->SetRelativeLocation(RogueWorldProjection::FootOffset(Height)+FVector(0,0,FMath::Sin(Age*3.4f)*3.f));
    }
    if (Kind == ERoguePickupKind::Experience || Kind==ERoguePickupKind::OdynLightning || Kind==ERoguePickupKind::PowerScroll) CrystalArt->SetRelativeLocation(Sprite->GetRelativeLocation());
    if(Kind==ERoguePickupKind::DivineSpark)
    {
        if(RogueMaps::IsCauseway(Mode->GetActiveMapId()))
        {
            RogueCausewayArt::Pose(CrystalArt,TEXT("Chalice"),0);
            CrystalArt->AddRelativeLocation(FVector(0,0,FMath::Sin(Age*3.4f)*3.f));
        }
        else
        {
            const auto Form=RogueAscensionArt::EForm::DivineSpark;
            const int32 Frame=FMath::FloorToInt(Age*RogueAscensionArt::FramesPerSecond(Form))%RogueAscensionArt::FrameCount(Form);
            RogueAscensionArt::ApplyFrame(CrystalArt,Form,Frame);
            const FVector Scale=CrystalArt->GetRelativeScale3D();
            CrystalArt->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Scale.X*100.f,Scale.Y*100.f,RogueAscensionArt::Region(Form,Frame).Anchor)+FVector(0,0,FMath::Sin(Age*3.4f)*3.f));
        }
    }
    if(Kind==ERoguePickupKind::PowerScroll || Kind==ERoguePickupKind::DivineSpark)
    {
        // Deliberate proximity collection only: pickup-radius bonuses, magnets and
        // victory attraction never move or claim power rewards.
        if(FVector::DistSquared2D(GetActorLocation(),Mode->Hero->GetActorLocation())<FMath::Square(URoguePowerScrolls::CollectionDistance))TryCollect();
        return;
    }
    if (Kind == ERoguePickupKind::Heart && Mode->Hero->Health >= Mode->Hero->Stats.MaxHealth - .01f)
    {
        bMagnetized = false; // A full-health hero leaves a heart available for later.
        return;
    }
    const FVector PlayerLocation = Mode->Hero->GetActorLocation();
    FVector Position = GetActorLocation();
    const float Distance = FVector::Dist2D(Position, PlayerLocation);
    const float Radius = Kind == ERoguePickupKind::Experience || Kind == ERoguePickupKind::Obol ? 230.f : Kind == ERoguePickupKind::Equipment ? 190.f : 95.f;
    if (Distance < Radius * FMath::Max(.1f, Mode->Hero->Stats.PickupRadiusMultiplier)) bMagnetized = true;
    if (bMagnetized)
    {
        AttractionSpeed = FMath::Min(bGlobalMagnet ? 2200.f : 1150.f, AttractionSpeed + DeltaSeconds * 3400.f);
        const float Travel = FMath::Min(Distance, AttractionSpeed * DeltaSeconds);
        Position += (PlayerLocation - Position).GetSafeNormal2D() * Travel;
        SetActorLocation(Position);
    }
    if (FVector::DistSquared2D(Position, PlayerLocation) < FMath::Square(38.f)) TryCollect();
    if (!bConsumed && Mode->Expedition) Mode->Expedition->UpdateRarePickupMarker(this);
}
