#include "RoguePickup.h"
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
#include "Engine/Texture2D.h"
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
    RarityBadge->SetVisibility(false);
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

void ARoguePickup::InitializeExperience(int32 Amount)
{
    ExperienceAmount = FMath::Max(1, Amount);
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

void ARoguePickup::InitializeObols(int32 Amount)
{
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
    Sprite->SetSprite(URogueProgression::GetItemIconName(Item), bNamed ? 126.f : 116.f, bNamed ? 126.f : 116.f);
    Sprite->SetTint(FLinearColor::White);
    ConfigureHalo(URogueProgression::RarityColor(Item.Rarity) * .48f, 90.f);
    RarityBadge->SetVisibility(bNamed);
    if(bNamed)
    {
        RarityBadge->SetSprite(Item.Rarity==ERogueRarity::Legendary ? TEXT("LegendaryMark") : TEXT("UniqueMark"),24,24);
        RarityBadge->SetRelativeLocation(FVector(45,-55,42));
        RarityBadge->SetTint(URogueProgression::RarityColor(Item.Rarity));
    }
}

void ARoguePickup::InitializeHeart(float Fraction)
{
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

bool ARoguePickup::TryCollect()
{
    if (bConsumed || !Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing) return false;
    if (Kind==ERoguePickupKind::OdynLightning && (Mode->bVictoryPending || Mode->bInSanctuary)) return false;
    ARogueHero* Hero = Mode->Hero;
    if(Kind==ERoguePickupKind::Obol)
    {
        if(!Mode->Obols || !Mode->Obols->Collect(ObolRecordId,this))return false;
        bConsumed=true;Destroy();return true;
    }
    if (Kind == ERoguePickupKind::Heart && Hero->Health >= Hero->Stats.MaxHealth - .01f) return false;
    if (Kind == ERoguePickupKind::Experience && ExperienceRecordId > 0)
    {
        if (!Mode->Expedition || !Mode->Expedition->CollectExperience(ExperienceRecordId)) return false;
        bConsumed = true; Destroy();
        return true;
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
        Hero->Health = FMath::Min(Hero->Stats.MaxHealth,
            Before + Hero->Stats.MaxHealth * HealingFraction * Hero->Stats.HealthPickupMultiplier);
        URogueCombatTextSubsystem::AddHealing(this,Hero->GetActorLocation(),Hero->Health-Before);
        FRogueAudio::Play(Mode, TEXT("Health"));
        Mode->Announce(FString::Printf(TEXT("HEART OF LIFE  •  +%.0f health"), Hero->Health - Before), 1.6f);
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
    if (!Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing || bConsumed) return;
    Age += DeltaSeconds;
    // Animated coins own their measured pivot. A separate bob would fight each
    // spin-frame transform and make the coin jump vertically at frame changes.
    if (Kind != ERoguePickupKind::Obol)
    {
        const float Height = Kind==ERoguePickupKind::Experience && IsUsingExperienceArt()?
            RogueExperience::GetTiers()[ExperienceTier].Height:Sprite->GetSpriteHeight();
        Sprite->SetRelativeLocation(RogueWorldProjection::FootOffset(Height)+FVector(0,0,FMath::Sin(Age*3.4f)*3.f));
    }
    if (Kind == ERoguePickupKind::Experience || Kind==ERoguePickupKind::OdynLightning) CrystalArt->SetRelativeLocation(Sprite->GetRelativeLocation());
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
