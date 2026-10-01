#include "RogueWorldInteraction.h"
#include "RogueCrossroadsArt.h"
#include "RogueScarcityArt.h"
#include "RogueDunesArt.h"
#include "RogueDunesWorld.h"
#include "RogueCausewayWorld.h"
#include "RogueCausewayArt.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueEnvironmentArt.h"
#include "RogueEnvironmentLighting.h"
#include "RogueLightingSubsystem.h"
#include "RogueWorldProjection.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/RendererSettings.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ARogueWorldInteractable::ARogueWorldInteractable()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval=.1f;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SiteRoot"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("SiteSprite"));
    Sprite->SetupAttachment(RootComponent);
    Halo = CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("SiteHalo"));
    Halo->SetupAttachment(RootComponent);
    Art=CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("SiteArt"));
    Art->SetupAttachment(RootComponent);
    Flame=CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("SiteFlame"));
    Flame->SetupAttachment(RootComponent);
    GroundShadow=CreateDefaultSubobject<URogueGroundComponent>(TEXT("SiteGroundShadow"));
    GroundShadow->SetupAttachment(RootComponent);
    GroundShadow->SetMobility(EComponentMobility::Movable);
    GroundShadow->SetVisibility(false);
    GroundShadow->ComponentTags.Add(TEXT("EnvironmentContactShadow"));
}

void ARogueWorldInteractable::Initialize(FIntPoint Id, ERogueWorldSite InKind, bool bUsed)
{
    SiteId = Id; Kind = InKind;
    SetActorHiddenInGame(false);
    const bool bTemple = Kind == ERogueWorldSite::TempleTrial || Kind == ERogueWorldSite::RelicGuardian;
    const bool bShrine = Kind == ERogueWorldSite::Shrine || Kind == ERogueWorldSite::SurvivalTrial;
    const bool bAltar=Kind==ERogueWorldSite::CursedAltar;
    const bool bTreasure=Kind==ERogueWorldSite::Treasure;
    LocalLightRadius=0.f;
    Sprite->SetSprite(Kind == ERogueWorldSite::Treasure ? TEXT("Loot") :
        bTemple ? TEXT("Gate") : bShrine ? TEXT("Shrine") : TEXT("Tomb"),
        bTemple ? 210.f : bShrine ? 180.f : 150.f, bTemple ? 225.f : bShrine ? 195.f : 150.f);
    const FLinearColor Color = Kind == ERogueWorldSite::Treasure ? FLinearColor(1.f, .8f, .34f) :
        Kind == ERogueWorldSite::Shrine ? FLinearColor(.4f, 1.f, .82f) : FLinearColor(1.f, .22f, .25f);
    PropColor=bAltar?FLinearColor(1.f,.78f,.78f):FLinearColor::White;
    Sprite->SetTint(PropColor);
    Sprite->SetVisibility(bTreasure);
    Art->SetVisibility(false); Flame->SetVisibility(false); Flame->StopFlipbook();
    const float Phase=float(ARogueArena::ChunkSeed(SiteId)&0xffffu)/65536.f*.8f;
    VisualTime=Phase; FeedbackRemaining=0.f; bCompletedOutcome=false; bInteractionFocused=false;
    {
        const auto Set=Kind==ERogueWorldSite::BurialTrial?RogueEnvironmentArt::ESet::Architecture:RogueEnvironmentArt::ESet::Stations;
        const int32 Cell=bTreasure?6:bTemple?0:bAltar?7:bShrine?2:4;
        const FVector2D Size=RogueEnvironmentArt::Configure(Art,Set,Cell,bTemple?235.f:bShrine?205.f:170.f,
            bTemple?260.f:bShrine?225.f:180.f,PropColor);
        const float Width=Size.X,Height=Size.Y;
        const FRogueArtRegion PropRegion=RogueEnvironmentArt::Region(Set,Cell);
        ShadowUVMin=PropRegion.UVMin;ShadowUVSize=PropRegion.UVSize;ShadowAnchor=PropRegion.Anchor;ShadowArtSize=Size;
        const FVector GroundClearance=RogueWorldProjection::GroundClearanceOffset(Height,PropRegion.Anchor);
        Art->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Width,Height,PropRegion.Anchor)+GroundClearance);
        if(bTemple||bShrine||bAltar)
        {
            UTexture2D* Motion=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Refinement/T_EnvironmentMotion.T_EnvironmentMotion"));
            const int32 Row=bTemple?3:bAltar?0:Kind==ERogueWorldSite::SurvivalTrial?2:1;
            const float FlameW=Width*.32f,FlameH=Height*(bTemple?.33f:.28f);
            EffectColor=bAltar?FLinearColor(1.f,.45f,.4f):FLinearColor::White;
            const FVector Up=RogueWorldProjection::Up(),Front=RogueWorldProjection::TowardCamera();
            // Same measured attachment points as their sanctuary counterparts.
            const FVector2D Point=bTemple?FVector2D(.535f,.675f):FVector2D(.45f,.48f);
            const FVector Attachment=bAltar?Up*(Height*.67f):
                RogueWorldProjection::Right()*((Point.X-PropRegion.Anchor.X)*Width)+Up*((PropRegion.Anchor.Y-Point.Y)*Height);
            const FVector Foot=GroundClearance+Attachment+Front;
            const FRogueArtRegion MotionRegion=URogueArtSpriteComponent::EnvironmentFrameRegion(Row);
            Flame->SetArt(Motion,MotionRegion.UVMin,MotionRegion.UVSize,FlameW,FlameH,EffectColor);
            Flame->SetRelativeLocation(Foot+URogueArtSpriteComponent::AnchorOffset(FlameW,FlameH,MotionRegion.Anchor));
            Flame->SetEnvironmentFlipbook(Row,bTemple?8.f:10.f,Phase);
            LocalLightColor=bTemple?FLinearColor(.12f,.64f,1.f):bAltar?FLinearColor(1.f,.24f,.12f):
                Kind==ERogueWorldSite::SurvivalTrial?FLinearColor(.58f,.24f,1.f):FLinearColor(.22f,1.f,.62f);
            LocalLightRadius=bTemple?360.f:320.f;
        }
    }
    if(Kind==ERogueWorldSite::FruitTree)
    {
        const auto R=RogueCrossroadsArt::Configure(Art,1,270.f,FVector::ZeroVector);
        ShadowUVMin=R.UVMin;ShadowUVSize=R.UVSize;ShadowAnchor=R.Anchor;ShadowArtSize=RogueCrossroadsArt::Dimensions(1,270.f);
        HaloColor=FLinearColor(.38f,.58f,.18f);
    }
    if(Kind==ERogueWorldSite::AmbrosialSpring)
    {
        const float Height=150.f,Width=Height*RogueScarcityArt::SpringAspect();
        ShadowUVMin=RogueScarcityArt::SpringUVMin();ShadowUVSize=RogueScarcityArt::SpringUVSize();
        ShadowAnchor=RogueScarcityArt::SpringAnchor();ShadowArtSize=FVector2D(Width,Height);
        Art->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Scarcity/M_ItemPixel32.M_ItemPixel32")));
        Art->SetArt(RogueScarcityArt::SpringTexture(),ShadowUVMin,ShadowUVSize,Width,Height,FLinearColor::White);
        if(auto* Material=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
        {Material->SetScalarParameterValue(TEXT("Grid"),64.f);Material->SetScalarParameterValue(TEXT("Fit"),1.f);
            Material->SetScalarParameterValue(TEXT("LightingReceive"),1.f);}
        Art->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Width,Height,ShadowAnchor)+
            RogueWorldProjection::GroundClearanceOffset(Height,ShadowAnchor));
    }
    if(RogueDunesWorld::IsDiscovery(Kind))
    {
        const FName Name=Kind==ERogueWorldSite::DuneObelisk?TEXT("DuneObelisk"):
            Kind==ERogueWorldSite::DuneOracle?TEXT("DuneOracle"):TEXT("DuneTreasury");
        const auto R=RogueDunesArt::Region(Name);
        const FVector2D Size=RogueDunesArt::Configure(Art,Name,Kind==ERogueWorldSite::DuneVault?250.f:190.f,
            Kind==ERogueWorldSite::DuneObelisk?220.f:180.f);
        if(!Size.IsNearlyZero())
        {
            ShadowUVMin=R.UVMin;ShadowUVSize=R.UVSize;ShadowAnchor=R.Anchor;ShadowArtSize=Size;
            Art->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,R.Anchor)+
                RogueWorldProjection::GroundClearanceOffset(Size.Y,R.Anchor));
        }
        Flame->SetVisibility(false);Flame->StopFlipbook();LocalLightRadius=0.f;
    }
    if(RogueCausewayWorld::IsDiscovery(Kind))
    {
        const FName Name=Kind==ERogueWorldSite::MemorialBrazier?TEXT("MemorialBrazier"):
            Kind==ERogueWorldSite::FuneraryAlcove?TEXT("FuneraryAlcove"):TEXT("CausewayBell");
        const auto Region=RogueCausewayArt::Region(Name,0);
        const FVector2D Size=RogueCausewayArt::Configure(Art,Name,Kind==ERogueWorldSite::CausewayGuardian?205.f:180.f);
        if(!Size.IsNearlyZero())
        {
            ShadowUVMin=Region.UVMin;ShadowUVSize=Region.UVSize;ShadowAnchor=Region.Anchor;ShadowArtSize=Size;
            const FVector Clearance=RogueWorldProjection::GroundClearanceOffset(Size.Y,Region.Anchor);
            Art->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Region.Anchor)+Clearance);
            if(Kind==ERogueWorldSite::MemorialBrazier)
            {
                // The imported vessel is unlit. Its activated spectral flame
                // uses the existing measured low-resolution motion atlas.
                UTexture2D* Motion=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Refinement/T_EnvironmentMotion.T_EnvironmentMotion"));
                const auto FireRegion=URogueArtSpriteComponent::EnvironmentFrameRegion(3);
                const float FlameW=Size.X*.42f,FlameH=Size.Y*.38f;
                EffectColor=FLinearColor(.5f,.83f,1.f);
                Flame->SetArt(Motion,FireRegion.UVMin,FireRegion.UVSize,FlameW,FlameH,EffectColor);
                Flame->SetRelativeLocation(Clearance+RogueWorldProjection::Up()*(Size.Y*.68f)+RogueWorldProjection::TowardCamera()+
                    URogueArtSpriteComponent::AnchorOffset(FlameW,FlameH,FireRegion.Anchor));
                Flame->SetEnvironmentFlipbook(3,8.f,Phase);
                LocalLightColor=FLinearColor(.18f,.55f,1.f);LocalLightRadius=280.f;
            }
        }
    }
    // An analytic ring stays thin and antialiased at every zoom. Keep this
    // treatment local to world-site focus; combat and pickup glyphs are unchanged.
    UMaterialInterface* HaloMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_SiteHalo.M_SiteHalo"));
    bHasHaloMaterial=HaloMaterial!=nullptr;
    Halo->SetMaterialParent(HaloMaterial);
    // The procedural material reads raw plane UVs and needs no texture atlas.
    Halo->SetRelativeScale3D(FVector(1.75f,1.75f,1.f));
    Halo->SetRelativeRotation(FRotator::ZeroRotator);
    // Atlas foot anchors sit near the frontmost painted step. Center the visual
    // marker on the usable platform instead, without moving this site's actor,
    // interaction distance, objective zone or saved logical position.
    const float PlatformLift=bTemple?.15f:bShrine?.14f:bAltar?.07f:bTreasure?.06f:.13f;
    const FVector GroundBack=RogueWorldProjection::Forward().GetSafeNormal2D();
    const float Projection=FMath::Max(.1f,float(FVector::DotProduct(GroundBack,RogueWorldProjection::Up())));
    const float ArtHeight=Art->GetRelativeScale3D().Y*100.f;
    Halo->SetRelativeLocation(GroundBack*(ArtHeight*PlatformLift/Projection)+FVector(0,0,1));
    Halo->SetTranslucentSortPriority(0);
    Halo->SetComponentTickEnabled(false);
    HaloColor=Kind==ERogueWorldSite::AmbrosialSpring ? FLinearColor(.55f,.72f,.28f) : Kind == ERogueWorldSite::FruitTree ? FLinearColor(.38f,.58f,.18f) : Kind == ERogueWorldSite::RelicGuardian ? FLinearColor(.9f,.35f,.04f) :
        Kind == ERogueWorldSite::SurvivalTrial ? FLinearColor(.25f,.3f,.7f) : Color;
    if(RogueCausewayWorld::IsDiscovery(Kind))HaloColor=Kind==ERogueWorldSite::FuneraryAlcove?FLinearColor(.72f,.51f,.24f):FLinearColor(.24f,.58f,.83f);
    Halo->SetTint(HaloColor*.28f);
    Halo->SetVisibility(bHasHaloMaterial);
    RefreshPresentationVisibility();
    UpdateGroundSorting();
    bConsumed = false;
    if(bUsed) {SetConsumed();FeedbackRemaining=0.f;Halo->SetVisibility(false);}
    UpdateShadow();
    UpdateLocalLight();
}

void ARogueWorldInteractable::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(bShadowLightingEnabled!=RogueEnvironmentLighting::Enabled())UpdateShadow();
    const ARogueGameMode* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(!Mode||Mode->Phase!=ERoguePhase::Playing||!IsValid(Mode->Hero)) return;
    if(FVector::DistSquared2D(GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(2100.f)) return;
    UpdateGroundSorting();
    VisualTime+=DeltaSeconds;
    if(Kind==ERogueWorldSite::FruitTree)
        Art->SetRelativeRotation(URogueArtSpriteComponent::BillboardRotation()+FRotator(0,0,.6f*FMath::Sin(VisualTime*1.2f)));
    if(bConsumed)
    {
        FeedbackRemaining=FMath::Max(0.f,FeedbackRemaining-DeltaSeconds);
        Halo->SetVisibility(bHasHaloMaterial&&(FeedbackRemaining>0.f||bCompletedOutcome));
        if(FeedbackRemaining>0.f) Halo->SetTint(FLinearColor(.35f,.85f,.58f)*(.3f+FeedbackRemaining*.5f));
        else if(bCompletedOutcome) Halo->SetTint(FLinearColor(.10f,.24f,.18f));
        return;
    }
    const bool Near=IsInteractionFocused() && FVector::DistSquared2D(GetActorLocation(),Mode->Hero->GetActorLocation())<=FMath::Square(InteractionRadius);
    const float Pulse=1.f+.07f*FMath::Sin(VisualTime*4.f);
    Sprite->SetTint(PropColor*(Near?1.12f:1.f));
    Art->SetTint(PropColor*(Near?1.12f:1.f));
    Flame->SetTint(EffectColor*(Near?1.12f:1.f));
    Halo->SetTint(HaloColor*(Near?.70f:.28f)*Pulse);
}

void ARogueWorldInteractable::UpdateGroundSorting()
{
    const FVector Foot=GetActorLocation();
    const auto* Settings=GetDefault<URendererSettings>();
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);
    const FVector View=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():Foot+RogueWorldProjection::CameraLocation();
    const auto Sort=[&](URogueArtSpriteComponent* Component,float ForegroundBias)
    {
        if(!Component||!Component->IsRegistered())return;
        float Offset=0.f;
        if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByDistance)
            Offset=(Foot-View).Size()-(Component->Bounds.Origin-View).Size();
        else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)
            Offset=FVector::DotProduct(Foot-Component->Bounds.Origin,Settings->TranslucentSortAxis);
        else Offset=FVector::DotProduct(Foot-Component->Bounds.Origin,RogueWorldProjection::Forward());
        Offset-=ForegroundBias;
        if(!FMath::IsNearlyEqual(Component->TranslucencySortDistanceOffset,Offset,.01f))Component->SetTranslucencySortDistanceOffset(Offset);
    };
    Sort(Art,0.f);Sort(Flame,1.5f);
}

void ARogueWorldInteractable::SetOutcome(bool bCompleted)
{
    bInteractionFocused=false;
    bConsumed = true;
    bCompletedOutcome=bCompleted; FeedbackRemaining=bCompleted?1.2f:0.f;
    Halo->SetVisibility(bHasHaloMaterial&&bCompleted);
    Halo->SetTint(FLinearColor(.10f,.24f,.18f));
    const FLinearColor BodyTint=bCompleted?FLinearColor(.64f,.75f,.66f,1.f):FLinearColor(.50f,.45f,.45f,1.f);
    Sprite->SetTint(BodyTint);
    Art->SetTint(BodyTint);
    FLinearColor FireTint=EffectColor*(bCompleted?.65f:.40f); FireTint.A=1.f;
    Flame->SetTint(FireTint);
    RefreshPresentationVisibility();
    UpdateLocalLight();
}

void ARogueWorldInteractable::SetConsumed()
{
    bInteractionFocused=false;
    bConsumed = true;
    FeedbackRemaining=.9f; bCompletedOutcome=false;
    Halo->SetVisibility(bHasHaloMaterial);
    Sprite->SetTint(FLinearColor(.55f,.61f,.58f,1.f));
    Art->SetTint(FLinearColor(.55f,.61f,.58f,1.f));
    FLinearColor FireTint=EffectColor*.45f; FireTint.A=1.f;
    if(Kind==ERogueWorldSite::MemorialBrazier)
    {Sprite->SetTint(PropColor);Art->SetTint(PropColor);FireTint=EffectColor;}
    Flame->SetTint(FireTint);
    RefreshPresentationVisibility();
    UpdateLocalLight();
}

void ARogueWorldInteractable::UpdateShadow()
{
    FRogueArtRegion Region;Region.UVMin=ShadowUVMin;Region.UVSize=ShadowUVSize;Region.Anchor=ShadowAnchor;
    bShadowLightingEnabled=RogueEnvironmentLighting::Enabled();
    const bool Ready=RogueEnvironmentLighting::ConfigureShadow(GroundShadow,Art,Region,FVector::ZeroVector,ShadowArtSize,
        FVector::ZeroVector,FVector2D(ShadowArtSize.X*.6f,ShadowArtSize.X*.35f));
    GroundShadow->SetVisibility(bShadowLightingEnabled&&Ready&&IsUsingImportedBody());
}

void ARogueWorldInteractable::UpdateLocalLight()
{
    const FVector Emitter=GetActorLocation()+FVector(0,0,65.f);
    const float Strength=Kind==ERogueWorldSite::MemorialBrazier?(bConsumed?.64f:0.f):(bConsumed?.24f:.64f);
    URogueLightingSubsystem::AddLight(Flame,Flame->GetComponentTransform().InverseTransformPosition(Emitter),LocalLightColor,
        FMath::Max(40.f,LocalLightRadius),LocalLightRadius>0.f?Strength:0.f,.09f);
}

bool ARogueWorldInteractable::IsUsingImportedBody() const
{
    return Art && Art->GetArtTexture() &&
        Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)) && Art->IsVisible();
}

bool ARogueWorldInteractable::HasVisibleBody() const
{
    return !IsHidden() && ((Sprite && Sprite->IsVisible()) || IsUsingImportedBody());
}

void ARogueWorldInteractable::RefreshPresentationVisibility()
{
    const bool bImported = Art && Art->GetArtTexture() &&
        Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0));
    Art->SetVisibility(bImported);
    Sprite->SetVisibility(!bImported);
    const bool bHasFlame = Kind==ERogueWorldSite::TempleTrial || Kind==ERogueWorldSite::RelicGuardian ||
        Kind==ERogueWorldSite::Shrine || Kind==ERogueWorldSite::SurvivalTrial || Kind==ERogueWorldSite::CursedAltar ||
        (Kind==ERogueWorldSite::MemorialBrazier&&bConsumed);
    Flame->SetVisibility(bHasFlame && Flame->GetArtTexture() && Cast<UMaterialInstanceDynamic>(Flame->GetMaterial(0)));
}

FString ARogueWorldInteractable::GetVisualDiagnostic() const
{
    return FString::Printf(TEXT("%s | state=%s | body=%s | texture=%s | material=%s | flame=%s"),
        *GetSiteName(),bConsumed?TEXT("used"):TEXT("fresh"),IsUsingImportedBody()?TEXT("imported"):HasVisibleBody()?TEXT("fallback"):TEXT("missing"),
        *GetNameSafe(Art?Art->GetArtTexture():nullptr),*GetNameSafe(Art?Art->GetMaterial(0):nullptr),
        Flame&&Flame->IsVisible()?TEXT("visible"):TEXT("hidden"));
}

FString ARogueWorldInteractable::GetSiteName() const
{
    switch (Kind)
    {
    case ERogueWorldSite::AmbrosialSpring: return TEXT("Ambrosial Spring");
    case ERogueWorldSite::DuneTreasury: return TEXT("Buried Treasury");
    case ERogueWorldSite::DuneObelisk: return TEXT("Broken Sun Obelisk");
    case ERogueWorldSite::DuneVault: return TEXT("Vault of the Buried Sun");
    case ERogueWorldSite::DuneOracle: return TEXT("Oracle of the Dunes");
    case ERogueWorldSite::MemorialBrazier: return TEXT("Memorial Brazier");
    case ERogueWorldSite::FuneraryAlcove: return TEXT("Sealed Funerary Alcove");
    case ERogueWorldSite::CausewayGuardian: return TEXT("Bell of the Silent Watch");
    case ERogueWorldSite::FruitTree: return TEXT("Fruit Tree");
    case ERogueWorldSite::TempleTrial: return TEXT("Temple of the Bronze Watch");
    case ERogueWorldSite::SurvivalTrial: return TEXT("Hecate's Vigil");
    case ERogueWorldSite::BurialTrial: return TEXT("The Unquiet Burial Ground");
    case ERogueWorldSite::RelicGuardian: return TEXT("Vault of the Forgotten Gods");
    default: break;
    }
    return Kind == ERogueWorldSite::Treasure ? TEXT("Forgotten Reliquary") :
        Kind == ERogueWorldSite::Shrine ? TEXT("Shrine of the Crossroads") : TEXT("Altar of the Blood Oath");
}

FString ARogueWorldInteractable::GetInteractionAction() const
{
    switch(Kind)
    {
    case ERogueWorldSite::AmbrosialSpring: return TEXT("Choose a lasting gift");
    case ERogueWorldSite::DuneTreasury: return TEXT("Challenge the buried watch");
    case ERogueWorldSite::DuneObelisk: return TEXT("Restore the inscription");
    case ERogueWorldSite::DuneVault: return TEXT("Inspect the buried vault");
    case ERogueWorldSite::DuneOracle: return TEXT("Choose an offering");
    case ERogueWorldSite::MemorialBrazier: return TEXT("Light the memorial flame");
    case ERogueWorldSite::FuneraryAlcove: return TEXT("Break the funerary seal");
    case ERogueWorldSite::CausewayGuardian: return TEXT("Summon the Silent Watch");
    case ERogueWorldSite::FruitTree: return TEXT("Inspect the fruit");
    case ERogueWorldSite::Treasure: return TEXT("Open reliquary");
    case ERogueWorldSite::Shrine: return TEXT("Choose one of three blessings");
    case ERogueWorldSite::CursedAltar: return TEXT("Inspect blood oath");
    case ERogueWorldSite::RelicGuardian: return TEXT("Inspect sealed vault");
    default: return TEXT("View trial");
    }
}

FVector ARogueWorldInteractable::GetPromptAnchor() const
{
    const USceneComponent* Visual=Art && Art->IsVisible()?static_cast<const USceneComponent*>(Art.Get()):Sprite.Get();
    FVector Top=Visual?Visual->GetComponentTransform().TransformPosition(FVector(0,-50,0)):GetActorLocation()+FVector(0,0,80);
    const FVector Right=RogueWorldProjection::Right();
    Top-=Right*FVector::DotProduct(Top-GetActorLocation(),Right);
    return Top;
}
