#include "RogueArena.h"
#include "RogueEnemyFormations.h"
#include "RogueArtPreviewSubsystem.h"
#include "RogueArtPreviewProjection.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueExpedition.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueEnvironmentArt.h"
#include "RogueEnvironmentLayout.h"
#include "RogueEnvironmentLighting.h"
#include "RogueLightingSubsystem.h"
#include "RogueWorldProjection.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyProp.h"
#include "RogueWaterTerrain.h"
#include "RogueDunesWorld.h"
#include "RogueCausewayWorld.h"
#include "Components/SceneComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/RendererSettings.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "SceneView.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace RogueTerrain
{
    // Retain the decorative foreground study for a later polish pass. Normal
    // world scenery still fades when it obscures the player or an interaction.
    constexpr bool bLobbyParallaxEnabled = false;
    TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ARogueArena>> Arenas;

    AActor* HeroFor(const ARogueArena* Arena)
    {
        if (!Arena || !Arena->GetWorld()) { return nullptr; }
        const ARogueGameMode* Mode = Arena->GetWorld()->GetAuthGameMode<ARogueGameMode>();
        if (Mode && IsValid(Mode->Hero)) { return Mode->Hero.Get(); }
        return UGameplayStatics::GetPlayerPawn(Arena, 0);
    }

    bool InWindow(FIntPoint Coordinate, FIntPoint Center)
    {
        return FMath::Abs(Coordinate.X - Center.X) <= ARogueArena::StreamRadius &&
            FMath::Abs(Coordinate.Y - Center.Y) <= ARogueArena::StreamRadius;
    }
}

URogueGroundComponent::URogueGroundComponent()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (Plane.Succeeded()) { SetStaticMesh(Plane.Object); }
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCastShadow(false);
}

void URogueGroundComponent::OnRegister()
{
    Super::OnRegister();
    const bool Dunes=Surface==TEXT("Desert");
    const bool Causeway=Surface==TEXT("CausewayStone")||Surface==TEXT("CausewayWater")||Surface==TEXT("CausewayMist");
    if(Causeway)
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/MourningCauseway/Environment/M_%s.M_%s"),*Surface.ToString(),*Surface.ToString());
        if(auto* Parent=LoadObject<UMaterialInterface>(nullptr,*Path))
        {
            auto* Material=UMaterialInstanceDynamic::Create(Parent,this);
            Material->SetVectorParameterValue(TEXT("Tint"),GroundTint);
            if(const auto* Arena=Cast<ARogueArena>(GetOwner()))
            {
                const FVector Offset=Arena->ToLogicalPosition(FVector::ZeroVector);
                Material->SetVectorParameterValue(TEXT("WorldOriginOffset"),FLinearColor(Offset.X,Offset.Y,0,0));
            }
            SetMaterial(0,Material);
            if(Surface==TEXT("CausewayMist"))SetTranslucentSortPriority(-110);
        }
        return;
    }
    const bool Overlay=bTextured&&Surface!=TEXT("Water")&&GetRelativeLocation().Z>=-2.6f;
    UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, bTextured ?
        (Dunes?TEXT("/Game/Art/AshenDunes/M_DesertGround.M_DesertGround"):Surface==TEXT("Water")?TEXT("/Game/Art/Environment/M_StyxWater.M_StyxWater"):
        Overlay?TEXT("/Game/Art/Environment/M_EnvironmentOverlay.M_EnvironmentOverlay"):
        TEXT("/Game/Art/Environment/M_EnvironmentGround.M_EnvironmentGround")) : TEXT("/Game/Art/M_RogueFlat.M_RogueFlat"));
    if (Parent)
    {
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, this);
        Material->SetVectorParameterValue(TEXT("Tint"), GroundTint);
        Material->SetScalarParameterValue(TEXT("Tiling"), Tiling);
        if(Dunes)
        {
            // Desert sand and riverbed are translucent. Keep both beneath
            // actors and foot shadows, including actors with negative depth keys.
            SetTranslucentSortPriority(Overlay?-80:-100);
            Material->SetScalarParameterValue(TEXT("EdgeFeather"),Overlay?.12f:0.f);
        }
        if(bTextured&&!Dunes)
        {
            const FString Name=Surface==TEXT("Water")?TEXT("Riverbed"):Surface.ToString();
            const FString Path=FString::Printf(TEXT("/Game/Art/Environment/T_%s.T_%s"),*Name,*Name);
            if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path))Material->SetTextureParameterValue(TEXT("GroundTexture"),Texture);
            Material->SetScalarParameterValue(TEXT("WorldUVScale"),1.f/384.f);
            if(Overlay){Material->SetScalarParameterValue(TEXT("EdgeFeather"),.12f);SetTranslucentSortPriority(-80);}
        }
        SetMaterial(0, Material);
    }
}

void ARogueArena::SetExpeditionMap(FName MapId)
{
    if(ExpeditionMapId==MapId)return;
    ExpeditionMapId=MapId;
    BrokenDunesColumns.Reset();
    // SetSanctuary(false) must rebuild when switching an already active expedition.
    if(!bSanctuary)ClearGeometry();
}

ARogueArena::ARogueArena()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("ArenaRoot"));
}

void ARogueArena::BeginPlay()
{
    Super::BeginPlay();
    RogueTerrain::Arenas.Add(GetWorld(), this);
    // Older maps contain serialized arena instance components. Runtime geometry replaces them.
    ClearGeometry();
    SetActorTransform(FTransform::Identity);
    if(URogueArtPreviewSubsystem::IsPreviewWorld(GetWorld())){SetActorHiddenInGame(true);SetActorTickEnabled(false);return;}
    SetSanctuary(true);
}

void ARogueArena::EndPlay(const EEndPlayReason::Type Reason)
{
    const TWeakObjectPtr<UWorld> WorldKey(GetWorld());
    const TWeakObjectPtr<ARogueArena>* Registered = RogueTerrain::Arenas.Find(WorldKey);
    if (Registered && Registered->Get() == this) { RogueTerrain::Arenas.Remove(WorldKey); }
    ClearGeometry();
    Super::EndPlay(Reason);
}

void ARogueArena::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateScenery(DeltaSeconds);
    if (bSanctuary) { UpdateLobbyAmbient(DeltaSeconds);return; }
    RebaseIfNeeded();
    if (AActor* Hero = RogueTerrain::HeroFor(this)) { RefreshStreaming(Hero->GetActorLocation()); }
}

void ARogueArena::Track(UStaticMeshComponent* Component)
{
    if (BuildingChunk) { BuildingChunk->Components.Add(Component); }
    else { Pieces.Add(Component); }
}

void ARogueArena::ClearGeometry()
{
    Tags.Remove(TEXT("LobbyAuthoredActive"));
    Tags.Remove(TEXT("LobbyDimensionalNativeActive"));
    Tags.Remove(TEXT("LobbyConcept03Active"));
    Tags.Remove(TEXT("LobbyConcept03Flat"));
    Tags.Remove(TEXT("LobbyConcept03Layered"));
    Tags.Remove(TEXT("LobbyConcept03FlatFallback"));
    BuildingChunk = nullptr;
    // Enumerate owned components as well as tracking arrays to remove geometry serialized by old maps.
    TInlineComponentArray<UStaticMeshComponent*> Existing(this);
    for (UStaticMeshComponent* Component : Existing)
    {
        if (!IsValid(Component)) { continue; }
        RemoveInstanceComponent(Component);
        Component->DestroyComponent();
    }
    TInlineComponentArray<USceneComponent*> SceneComponents(this);
    for(auto* Component:SceneComponents)if(IsValid(Component)&&Component->IsA<UProceduralMeshComponent>()&&Component->ComponentHasTag(TEXT("LobbyArchitecture")))
    {RemoveInstanceComponent(Component);Component->DestroyComponent();}
    for(auto* Component:SceneComponents)if(IsValid(Component)&&Component->ComponentHasTag(TEXT("LobbyIdlePivot")))
    {RemoveInstanceComponent(Component);Component->DestroyComponent();}
    Pieces.Reset();
    SanctuaryScenery.Reset();SanctuaryBlockers.Reset();
    LobbyIdleHeroes.Reset();LobbyParticles.Reset();LobbyFire.Reset();LobbyWater.Reset();LobbyClock=0.f;LobbyFireFrame=INDEX_NONE;
    Chunks.Reset();
    PendingChunks.Reset();
    LastCenter = FIntPoint(MAX_int32, MAX_int32);
}

void ARogueArena::BuildArena()
{
    if (!GetWorld()) { return; }
    Modify();
    ClearGeometry();
    SetActorTransform(FTransform::Identity);
    bSanctuary = true;
    LogicalOrigin = FIntPoint::ZeroValue;
    RebaseCount = 0;
    BuildSanctuary();
}

void ARogueArena::SetSanctuary(bool bEnabled)
{
    const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    const bool SameSeed=bEnabled||!Mode||DecorationSeed==Mode->RunSeed;
    if (bSanctuary == bEnabled && SameSeed && (bEnabled ? Tags.Contains(TEXT("LobbyAuthoredActive")) : Chunks.Num() > 0)) { return; }
    ClearGeometry();
    bSanctuary = bEnabled;
    for(TActorIterator<ARogueLobbyProp> It(GetWorld());It;++It)It->SetLobbyActive(bEnabled);
    BrokenDunesColumns.Reset();
    if(!bEnabled&&Mode)DecorationSeed=Mode->RunSeed;
    LogicalOrigin = FIntPoint::ZeroValue;
    RebaseCount = 0;
    SetActorTransform(FTransform::Identity);
    if (bSanctuary) { BuildSanctuary(); }
    else
    {
        const AActor* Hero = RogueTerrain::HeroFor(this);
        RefreshStreaming(Hero ? Hero->GetActorLocation() : FVector::ZeroVector, true);
    }
}

UStaticMeshComponent* ARogueArena::Ground(FVector Position, FVector2D Size, FLinearColor Color, bool bTextured, float Tiling,FName Surface)
{
    URogueGroundComponent* Mesh = NewObject<URogueGroundComponent>(this);
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetRelativeLocation(Position);
    Mesh->SetRelativeScale3D(FVector(Size.X / 100.f, Size.Y / 100.f, 1.f));
    Mesh->GroundTint = Color;
    Mesh->bTextured = bTextured;
    Mesh->Tiling = Tiling;
    Mesh->Surface=Surface;
    AddInstanceComponent(Mesh);
    Mesh->RegisterComponent();
    Track(Mesh);
    return Mesh;
}

float ARogueArena::AnimationPhase(const FVector& Position) const
{
    const FIntPoint Key=GetLogicalChunk(Position);
    const FVector Local=Position-FVector(double(Key.X-LogicalOrigin.X)*ChunkSize,double(Key.Y-LogicalOrigin.Y)*ChunkSize,0);
    const uint32 Hash=ChunkSeed(Key,DecorationSeed)^uint32(FMath::RoundToInt(Local.X))*0x45d9f3bu^uint32(FMath::RoundToInt(Local.Y))*0x27d4eb2du;
    return float(Hash&0xffffu)/65536.f*.8f;
}

URogueArtSpriteComponent* ARogueArena::AmbientMotion(int32 Row,FVector FootPosition,float Width,float Height,float Phase,FLinearColor Tint)
{
    auto* Motion=NewObject<URogueArtSpriteComponent>(this);
    Motion->SetupAttachment(RootComponent);
    UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Refinement/T_EnvironmentMotion.T_EnvironmentMotion"));
    const FRogueArtRegion Region=URogueArtSpriteComponent::EnvironmentFrameRegion(Row);
    Motion->SetArt(Texture,Region.UVMin,Region.UVSize,Width,Height,Tint);
    Motion->SetRelativeLocation(FootPosition+URogueArtSpriteComponent::AnchorOffset(Width,Height,Region.Anchor));
    Motion->SetEnvironmentFlipbook(Row,Row==3?8.f:10.f,Phase);
    Motion->ComponentTags.Add(TEXT("AmbientMotion"));
    AddInstanceComponent(Motion); Motion->RegisterComponent(); Track(Motion);
    return Motion;
}

UStaticMeshComponent* ARogueArena::Prop(FName Name, FVector Position, float Width, float Height, FLinearColor Tint)
{
    using ESet=RogueEnvironmentArt::ESet;
    struct FEntry { ESet Set;int32 Cell; };
    static const TMap<FName,FEntry> Entries={
        {TEXT("Gate"),{ESet::Stations,0}},{TEXT("Armory"),{ESet::Stations,1}},{TEXT("Shrine"),{ESet::Stations,2}},
        {TEXT("Anvil"),{ESet::Stations,3}},{TEXT("Archive"),{ESet::Stations,4}},{TEXT("Offerings"),{ESet::Stations,5}},
        {TEXT("Arch"),{ESet::Architecture,0}},{TEXT("Column"),{ESet::Architecture,1}},{TEXT("BrokenColumn"),{ESet::Architecture,2}},
        {TEXT("Stele"),{ESet::Architecture,3}},{TEXT("Tomb"),{ESet::Architecture,4}},{TEXT("Amphora"),{ESet::Architecture,5}},
        {TEXT("Urns"),{ESet::Architecture,5}},{TEXT("Bench"),{ESet::Architecture,6}},{TEXT("Rubble"),{ESet::Architecture,7}},
        {TEXT("Wall"),{ESet::Architecture,8}},{TEXT("Stairs"),{ESet::Architecture,9}},{TEXT("Statue"),{ESet::Architecture,10}},
        {TEXT("Brazier"),{ESet::Architecture,11}},{TEXT("Candles"),{ESet::Architecture,12}},
        {TEXT("LowWall"),{ESet::Architecture,13}},{TEXT("Plinth"),{ESet::Architecture,14}},
        {TEXT("Tree"),{ESet::Nature,0}},{TEXT("TreeB"),{ESet::Nature,1}},{TEXT("DeadTree"),{ESet::Nature,2}},
        {TEXT("Roots"),{ESet::Nature,3}},{TEXT("Rock"),{ESet::Nature,4}},{TEXT("RockB"),{ESet::Nature,5}},
        {TEXT("Shrub"),{ESet::Nature,6}},{TEXT("Grass"),{ESet::Nature,7}},{TEXT("Bank"),{ESet::Nature,8}},
        {TEXT("Reeds"),{ESet::Nature,9}},{TEXT("Branch"),{ESet::Nature,10}},{TEXT("BranchB"),{ESet::Nature,11}},
        {TEXT("Vine"),{ESet::Nature,12}},{TEXT("Canopy"),{ESet::Nature,13}},{TEXT("Pebbles"),{ESet::Nature,14}},
        {TEXT("Flowers"),{ESet::Nature,15}}};
    const FEntry* Entry=Entries.Find(Name);
    if(!Entry)return nullptr;
    auto* Mesh=NewObject<URogueArtSpriteComponent>(this);Mesh->SetupAttachment(RootComponent);
    FVector2D Size=RogueEnvironmentArt::Configure(Mesh,Entry->Set,Entry->Cell,Width,Height,Tint);
    FRogueArtRegion Region=RogueEnvironmentArt::Region(Entry->Set,Entry->Cell);
    if(Name==TEXT("Arch"))
    {
        // Preserve the actual approved painting, including its measured two-pier ground anchor.
        Size=FVector2D(FMath::Min(Width,Height));Region.UVMin={0,0};Region.UVSize={1,1};Region.Anchor=RogueArtPreviewProjection::FootUV();
        Mesh->SetArt(LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/ArtPreview/T_ObliqueArch.T_ObliqueArch")),{0,0},{1,1},Size.X,Size.Y,Tint);
        Mesh->ComponentTags.Add(TEXT("ApprovedObliqueArch"));
    }
    if(Size.IsNearlyZero())
    {
        UE_LOG(LogTemp,Error,TEXT("Environment scenery unavailable: %s (%s)"),*Name.ToString(),RogueEnvironmentArt::TexturePath(Entry->Set));
        Mesh->DestroyComponent();return nullptr;
    }
    const FVector GroundClearance=RogueWorldProjection::GroundClearanceOffset(Size.Y,Region.Anchor);
    const FVector RenderPosition=Position+URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Region.Anchor)+GroundClearance;
    Mesh->SetRelativeLocation(RenderPosition);
    Mesh->ComponentTags.Add(Name);Mesh->ComponentTags.Add(TEXT("EnvironmentArt"));
    AddInstanceComponent(Mesh);Mesh->RegisterComponent();Track(Mesh);
    FScenery Scenery;Scenery.Component=Mesh;Scenery.Foot=Position;Scenery.BasePosition=Mesh->GetRelativeLocation();Scenery.Size=Size;Scenery.Tint=Tint;
    (BuildingChunk?BuildingChunk->Scenery:SanctuaryScenery).Add(Scenery);
    if(Name==TEXT("Arch"))
    {
        for(const FVector2D UV:{RogueArtPreviewProjection::LeftFoot(),RogueArtPreviewProjection::RightFoot()})
        {
            const FVector Offset=(RogueArtPreviewProjection::GroundFoot(UV)-RogueArtPreviewProjection::GroundAnchor())*(Size.X/480.f);
            auto* Shadow=AddContactShadow(Position+Offset,Size.X*.19f,Size.X*.13f);
            FScenery& Stored=(BuildingChunk?BuildingChunk->Scenery:SanctuaryScenery).Last();
            if(!Stored.Shadow.IsValid())
            {
                Stored.Shadow=Shadow;Stored.ShadowFootOffset=Offset;Stored.ShadowBaseSize={Size.X*.19f,Size.X*.13f};
            }
            else Stored.SecondFootShadow=Shadow;
        }
    }
    else if(RogueEnvironmentLayout::HasContactShadow(Name))
    {
        FScenery& Stored=(BuildingChunk?BuildingChunk->Scenery:SanctuaryScenery).Last();
        Stored.ShadowBaseSize={Size.X*.62f,FMath::Min(85.f,Size.X*.40f)};
        Stored.Shadow=AddContactShadow(Position,Stored.ShadowBaseSize.X,Stored.ShadowBaseSize.Y);
    }
    ConfigureSceneryShadow((BuildingChunk?BuildingChunk->Scenery:SanctuaryScenery).Last(),Region);
    const FVector Up=RogueWorldProjection::Up(),TowardCamera=RogueWorldProjection::TowardCamera();
    URogueArtSpriteComponent* Motion=nullptr;
    if(Name==TEXT("Gate"))
    {
        // Measured in the revised station region: the portal rests inside the
        // opening, above the front steps, rather than at the old frame's base.
        const FVector PortalFoot=RogueWorldProjection::Right()*((.535f-Region.Anchor.X)*Size.X)+Up*((Region.Anchor.Y-.675f)*Size.Y);
        Motion=AmbientMotion(3,Position+GroundClearance+PortalFoot+TowardCamera,Size.X*.32f,Size.Y*.33f,AnimationPhase(Position));
        const FVector Emitter=GetActorTransform().TransformPosition(Position+FVector(0,0,75));
        URogueLightingSubsystem::AddLight(Motion,Motion->GetComponentTransform().InverseTransformPosition(Emitter),
            FLinearColor(.12f,.64f,1.f),350.f,.66f,.06f);
    }
    else if(Name==TEXT("Brazier")||Name==TEXT("Shrine")||Name==TEXT("Candles"))
    {
        const bool Candle=Name==TEXT("Candles"),Altar=Name==TEXT("Shrine");
        const int32 Row=Altar?2:Tint.B>Tint.R*1.2f?2:(Tint.G>Tint.R*1.08f&&Tint.B>Tint.R*.8f)?1:0;
        const FVector FlameFoot=Altar?RogueWorldProjection::Right()*((.45f-Region.Anchor.X)*Size.X)+Up*((Region.Anchor.Y-.48f)*Size.Y):Up*(Size.Y*(Candle?.76f:.78f));
        Motion=AmbientMotion(Row,Position+GroundClearance+FlameFoot+TowardCamera,
            Size.X*(Candle?.25f:Altar?.30f:.52f),Size.Y*(Candle?.28f:Altar?.26f:.42f),AnimationPhase(Position));
        const FLinearColor LightColor=Row==2?FLinearColor(.62f,.24f,1.f):Row==1?
            FLinearColor(.24f,1.f,.63f):FLinearColor(1.f,.48f,.13f);
        const FVector Emitter=GetActorTransform().TransformPosition(Position+FVector(0,0,Candle?15.f:65.f));
        URogueLightingSubsystem::AddLight(Motion,Motion->GetComponentTransform().InverseTransformPosition(Emitter),
            LightColor,Candle?145.f:Altar?345.f:285.f,Candle?.28f:.64f,Candle?.10f:.14f);
    }
    (BuildingChunk?BuildingChunk->Scenery:SanctuaryScenery).Last().Motion=Motion;
    return Mesh;
}

UStaticMeshComponent* ARogueArena::AddContactShadow(FVector Position,float Width,float Depth)
{
    UMaterialInterface* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/ArtPreview/M_ArtPreviewShadow.M_ArtPreviewShadow"));
    if(!Parent)return nullptr;
    auto* Mesh=Ground(Position+FVector(0,0,.25f),FVector2D(Width,Depth),FLinearColor::Black);
    auto* MID=UMaterialInstanceDynamic::Create(Parent,Mesh);MID->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.009f,.015f,.013f,.38f));
    Mesh->SetMaterial(0,MID);Mesh->SetTranslucentSortPriority(-20);Mesh->ComponentTags.Add(TEXT("EnvironmentContactShadow"));
    return Mesh;
}

void ARogueArena::ConfigureSceneryShadow(FScenery& Scenery,const FRogueArtRegion& Region)
{
    Scenery.ShadowUVMin=Region.UVMin;Scenery.ShadowUVSize=Region.UVSize;Scenery.ShadowAnchor=Region.Anchor;
    Scenery.bShadowLightingEnabled=RogueEnvironmentLighting::Enabled();
    // Flame atlases are not solid prop silhouettes. The bonfire keeps its
    // low log/stone contact shadow instead of projecting all eight fire cells.
    if(auto* Shadow=Scenery.Shadow.Get();Shadow&&Shadow->ComponentHasTag(TEXT("LobbyContactShadow")))
    {Scenery.bDirectionalShadow=false;Scenery.ShadowOpacity=-1.f;return;}
    Scenery.bDirectionalShadow=RogueEnvironmentLighting::ConfigureShadow(Scenery.Shadow.Get(),Scenery.Component.Get(),
        Region,Scenery.Foot,Scenery.Size,Scenery.Foot+Scenery.ShadowFootOffset,Scenery.ShadowBaseSize);
    Scenery.ShadowOpacity=-1.f;
    // The arch retains its two existing component slots for deterministic chunk
    // budgets. Its complete alpha silhouette replaces both contact blobs.
    if(auto* Second=Scenery.SecondFootShadow.Get())Second->SetVisibility(!Scenery.bDirectionalShadow);
}

void ARogueArena::BuildSanctuary()
{
    BuildLobbyFloor();
    BuildSanctuaryUpgrades();
    // Saved level actors own the selected background and separate props.
    // Rebuilding terrain never regenerates or repositions those actors.
}

void ARogueArena::AddLobbyForeground()
{
    const FVector Right=RogueWorldProjection::Right(),Back=RogueWorldProjection::Forward().GetSafeNormal2D();
    struct FLayer {FName Kind;float X,Y,Z,Width,Height,Rate;};
    const FLayer ForegroundLayers[]={
        // The two near branches can actually cross the screen center while the
        // player remains inside the courtyard; elevated outer canopies frame it.
        {TEXT("Branch"),-470,-20,70,580,350,.10f},{TEXT("BranchB"),450,-25,60,580,350,.14f},
        {TEXT("Canopy"),-860,-530,90,590,640,.17f},{TEXT("Vine"),850,-480,180,350,580,.12f}};
    for(const auto& L:ForegroundLayers)
    {
        UStaticMeshComponent* Piece=Prop(L.Kind,Right*L.X+Back*L.Y+FVector(0,0,L.Z),L.Width,L.Height,FLinearColor(.56f,.64f,.58f));
        if(!Piece||SanctuaryScenery.IsEmpty())continue;
        FScenery& S=SanctuaryScenery.Last();S.Parallax=L.Rate;
        Piece->SetTranslucentSortPriority(50);Piece->SetCullDistance(0);
        Piece->ComponentTags.Add(TEXT("LobbyParallax"));
    }
}

uint32 ARogueArena::ChunkSeed(FIntPoint Coordinate, int32 Seed)
{
    // Unsigned arithmetic gives defined wrapping for negative logical coordinates on every platform.
    uint32 Hash = static_cast<uint32>(Coordinate.X) * 0x8da6b343u;
    Hash ^= static_cast<uint32>(Coordinate.Y) * 0xd8163841u;
    Hash ^= static_cast<uint32>(Seed) * 0xcb1ab31fu;
    Hash ^= Hash >> 16;
    Hash *= 0x7feb352du;
    Hash ^= Hash >> 15;
    Hash *= 0x846ca68bu;
    Hash ^= Hash >> 16;
    return Hash;
}

FIntPoint ARogueArena::GetLogicalChunk(const FVector& Position) const
{
    return FIntPoint(FMath::FloorToInt((Position.X + ChunkSize * .5) / ChunkSize) + LogicalOrigin.X,
        FMath::FloorToInt((Position.Y + ChunkSize * .5) / ChunkSize) + LogicalOrigin.Y);
}

void ARogueArena::BuildChunk(FIntPoint Coordinate)
{
    if(IsCausewayMap()){BuildCausewayChunk(Coordinate);return;}
    if(IsAshenDunesMap()){BuildDunesChunk(Coordinate);return;}
    if(Chunks.Contains(Coordinate))return;
    FChunk& Chunk=Chunks.Add(Coordinate);BuildingChunk=&Chunk;
    const FVector Center(double(Coordinate.X-LogicalOrigin.X)*ChunkSize,double(Coordinate.Y-LogicalOrigin.Y)*ChunkSize,0);
    ERogueWorldSite SiteKind=ERogueWorldSite::Treasure;FVector SitePosition=FVector::ZeroVector;
    const bool bHasSite=URogueExpedition::DescribeSite(Coordinate,SiteKind,SitePosition);
    const int32 SiteComponents=RogueEnvironmentLayout::SiteComponentReservation(bHasSite,bHasSite&&URogueExpedition::IsTrial(SiteKind));
    TArray<RogueEnvironmentLayout::FReservation> Reserved;
    // Neighboring trial clearings cross chunk edges: reserve their entire footprint
    // before optional decoration so streaming cannot introduce obstacles mid-event.
    for(int32 Y=-1;Y<=1;++Y)for(int32 X=-1;X<=1;++X)
    {
        ERogueWorldSite Kind;FVector Position;
        if(!URogueExpedition::DescribeSite(Coordinate+FIntPoint(X,Y),Kind,Position))continue;
        const FVector2D Local(Position.X+X*ChunkSize,Position.Y+Y*ChunkSize);
        Reserved.Add({Local,URogueExpedition::IsTrial(Kind)?640.f:245.f});
        if(X==0&&Y==0&&!URogueExpedition::IsTrial(Kind))
            for(int32 Step=1;Step<=4;++Step)Reserved.Add({FVector2D(Local.X*(1.f-Step*.25f),Local.Y),105.f});
    }
    const auto Layout=RogueEnvironmentLayout::Generate(Coordinate,DecorationSeed,Reserved,SiteComponents);
    Chunk.Signature=Layout.Signature;
    constexpr float FloorWidth=ChunkSize+2.f;
    Ground(Center+FVector(0,0,-3),{FloorWidth,FloorWidth},FLinearColor(.44f,.48f,.44f),true,1.f,TEXT("Paving"));
    Ground(Center+FVector(0,0,-1.5f),{FloorWidth,230},FLinearColor(.56f,.57f,.50f),true,1.f,TEXT("Path"));
    Ground(Center+FVector(0,0,-1.4f),{230,FloorWidth},FLinearColor(.56f,.57f,.50f),true,1.f,TEXT("Path"));
    if(Layout.bRiver)
    {
        // Deep water follows the same logical strip used by collision. Raised
        // stone crossings are the only ground route between its banks.
        Ground(Center+FVector(Layout.RiverX,0,-.9f),{280,FloorWidth},FLinearColor(.18f,.34f,.35f),true,1.f,TEXT("Water"));
        if(auto* Bridge=Ground(Center+FVector(Layout.RiverX,0,-.4f),{355,240},FLinearColor(.66f,.65f,.57f),true,1.f,TEXT("Path")))
        {
            Bridge->ComponentTags.Add(TEXT("RiverBridge"));
            if(auto* Material=Cast<UMaterialInstanceDynamic>(Bridge->GetMaterial(0)))Material->SetScalarParameterValue(TEXT("EdgeFeather"),0.f);
        }
        for(int32 Side:{-1,1})for(int32 I:{-1,1})
            Prop(Side<0?TEXT("Reeds"):TEXT("Bank"),Center+FVector(Layout.RiverX+Side*170.f,I*490.f,0),Side<0?100:180,Side<0?140:110);
    }
    if(!Layout.Clearing.IsNearlyZero())
        Ground(Center+FVector(Layout.Clearing,-1.f),{440,440},FLinearColor(.46f,.49f,.44f),true,1.f,Layout.Theme==2||Layout.Theme==4?TEXT("Earth"):TEXT("Court"));
    for(const auto& P:Layout.Props)
    {
        if(Chunk.Components.Num()+RogueEnvironmentLayout::SceneryComponentCost(P.Kind)+SiteComponents>RogueEnvironmentLayout::MaximumRenderedPieces)continue;
        const FVector Position=Center+FVector(P.Position,0);
        if(Prop(P.Kind,Position,P.Size.X,P.Size.Y)&&P.BlockerRadius>0)
            Chunk.Blockers.Add({FVector2D(Position),P.BlockerRadius,RogueEnemyFormations::BlocksFlight(P.Kind)});
    }
    if(bHasSite)
    {
        const FVector EventCenter=Center+SitePosition;
        if(SiteKind==ERogueWorldSite::FruitTree)Chunk.Blockers.Add({FVector2D(EventCenter),29.f,false});
        Ground(EventCenter+FVector(0,0,-.6f),{320,285},FLinearColor(.58f,.57f,.49f),true,1.f,TEXT("Court"));
        if(URogueExpedition::IsTrial(SiteKind))
        {
            Ground(EventCenter+FVector(0,0,-.5f),{720,720},FLinearColor(.49f,.48f,.46f),true,1.f,TEXT("Court"));
            for(int32 Mark=0;Mark<12;++Mark)
            {
                const float Angle=Mark*PI/6.f;
                if(auto* Candle=Prop(TEXT("Candles"),EventCenter+FVector(FMath::Cos(Angle)*600,FMath::Sin(Angle)*600,0),28,38,
                    SiteKind==ERogueWorldSite::BurialTrial?FLinearColor(.65f,.73f,1.f):FLinearColor(1.f,.86f,.61f)))
                    Candle->ComponentTags.Add(TEXT("TrialBoundary"));
            }
            // Grounded details stay on the outside of the open encounter circle.
            Prop(TEXT("BrokenColumn"),EventCenter+FVector(-490,-430,0),90,125);
            Prop(TEXT("BrokenColumn"),EventCenter+FVector(490,-430,0),90,125);
        }
    }
    ensureMsgf(Chunk.Components.Num()<=RogueEnvironmentLayout::MaximumRenderedPieces,TEXT("Chunk %d,%d exceeded deterministic environment component budget: %d"),Coordinate.X,Coordinate.Y,Chunk.Components.Num());
    BuildingChunk=nullptr;
}

void ARogueArena::RemoveChunk(FIntPoint Coordinate)
{
    FChunk Removed;
    if (!Chunks.RemoveAndCopyValue(Coordinate, Removed)) { return; }
    for (const TWeakObjectPtr<UStaticMeshComponent>& Weak : Removed.Components)
    {
        if (UStaticMeshComponent* Component = Weak.Get())
        {
            RemoveInstanceComponent(Component);
            Component->DestroyComponent();
        }
    }
}

void ARogueArena::UpdateScenery(float DeltaSeconds)
{
    const double Started=FPlatformTime::Seconds();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    const AActor* Hero=RogueTerrain::HeroFor(this);
    if(!PC||!PC->PlayerCameraManager||!Hero)return;
    const FVector HeroPosition=Hero->GetActorLocation(),View=PC->PlayerCameraManager->GetCameraLocation();
    const FVector CameraForward=PC->PlayerCameraManager->GetCameraRotation().Vector();
    const FVector Right=RogueWorldProjection::Right(),Up=RogueWorldProjection::Up();
    const URendererSettings* Settings=GetDefault<URendererSettings>();
    int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
    if(Width<=0||Height<=0)return;
    const ULocalPlayer* LocalPlayer=PC->GetLocalPlayer();FSceneViewProjectionData Projection;
    if(!LocalPlayer||!LocalPlayer->ViewportClient||!LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport,Projection))return;
    const FMatrix ViewProjection=Projection.ComputeViewProjectionMatrix();
    const FIntRect ViewRect=Projection.GetConstrainedViewRect();
    const auto Project=[&](const FVector& P,FVector2D& Screen){return FSceneView::ProjectWorldToScreen(P,ViewRect,ViewProjection,Screen);};
    // One projection matrix for the whole scenery batch; rebuilding the player
    // projection for each of four corners on every prop was avoidable CPU work.
    int32 Evaluated=0,Projected=0;
    const FVector2D Center(Width*.5,Height*.5),CentralRadius(Width*.18,Height*.23);
    FVector2D HeroScreen;const bool HasHero=Project(HeroPosition+FVector(0,0,40),HeroScreen);
    // Native furniture reveals only a compact body-sized screen patch. The
    // raw rest of the complete object remains opaque at a service approach.
    const FVector NativeHeroCenterWorld=HeroPosition+FVector(0,0,60);
    FVector2D NativeHeroScreen=FVector2D::ZeroVector,NativeHeroRight=FVector2D::ZeroVector,NativeHeroUp=FVector2D::ZeroVector;
    const bool HasNativeHero=Project(NativeHeroCenterWorld,NativeHeroScreen)&&
        Project(NativeHeroCenterWorld+Right*35.f,NativeHeroRight)&&
        Project(NativeHeroCenterWorld+Up*51.f,NativeHeroUp);
    const FVector2D NativeHeroHalf(HasNativeHero?FMath::Abs(NativeHeroRight.X-NativeHeroScreen.X):0.,
        HasNativeHero?FMath::Abs(NativeHeroUp.Y-NativeHeroScreen.Y):0.);
    const auto* HeroPawn=Cast<ARogueHero>(Hero);
    const FVector NativeHeroPlane=HeroPawn&&HeroPawn->Sprite?HeroPawn->Sprite->GetComponentLocation():HeroPosition+FVector(0,0,2);
    const FLinearColor NativeHeroUV=HasNativeHero?FLinearColor((NativeHeroScreen.X-ViewRect.Min.X)/ViewRect.Width(),(NativeHeroScreen.Y-ViewRect.Min.Y)/ViewRect.Height(),
        NativeHeroHalf.X/ViewRect.Width(),NativeHeroHalf.Y/ViewRect.Height()):FLinearColor(.5f,.5f,.001f,.001f);
    FRogueInteractionPrompt Interaction;FVector2D InteractionScreen;
    const auto* Mode=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    const bool HasInteraction=Mode&&Mode->GetFocusedInteraction(Interaction)&&Project(Interaction.WorldAnchor,InteractionScreen);
    const auto Update=[&](FScenery& S)
    {
        auto* Mesh=S.Component.Get();if(!Mesh)return;++Evaluated;
        const bool Parallax=S.Parallax>0;
        const bool LobbyBackdrop=Mesh->ComponentHasTag(TEXT("LobbyCavernWall"));
        const bool LobbyArt=Mesh->ComponentHasTag(TEXT("LobbyArt"));
        const bool NativeFurniture=Mesh->ComponentHasTag(TEXT("LobbyDimensionalNative"));
        const FVector ParallaxOffset=Parallax?FVector(HeroPosition.X,HeroPosition.Y,0)*S.Parallax:FVector::ZeroVector;
        if(Parallax)Mesh->SetRelativeLocation(S.BasePosition+ParallaxOffset);
        const FVector Foot=S.Foot+ParallaxOffset;
        if(!Parallax)
        {
            float SortOffset=0;
            if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByDistance)
                SortOffset=(Foot-View).Size()-(Mesh->Bounds.Origin-View).Size();
            else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)
                SortOffset=FVector::DotProduct(Foot-Mesh->Bounds.Origin,Settings->TranslucentSortAxis);
            else SortOffset=FVector::DotProduct(Foot-Mesh->Bounds.Origin,CameraForward);
            if(!FMath::IsNearlyEqual(Mesh->TranslucencySortDistanceOffset,SortOffset,.01f))Mesh->SetTranslucencySortDistanceOffset(SortOffset);
            if(auto* Motion=S.Motion.Get())
            {
                float MotionOffset=0;
                if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByDistance)
                    MotionOffset=(Foot-View).Size()-(Motion->Bounds.Origin-View).Size()-1.5f;
                else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)
                    MotionOffset=FVector::DotProduct(Foot-Motion->Bounds.Origin,Settings->TranslucentSortAxis)-1.5f;
                else MotionOffset=FVector::DotProduct(Foot-Motion->Bounds.Origin,CameraForward)-1.5f;
                if(!FMath::IsNearlyEqual(Motion->TranslucencySortDistanceOffset,MotionOffset,.01f))Motion->SetTranslucencySortDistanceOffset(MotionOffset);
            }
        }
        float Target=1.f;S.ScreenBounds=FBox2D(ForceInit);
        if(Parallax||FVector::DistSquared2D(Foot,HeroPosition)<FMath::Square(1500.f))
        {
            ++Projected;
            const FVector Position=Mesh->GetComponentLocation();
            for(int32 Corner=0;Corner<4;++Corner)
            {
                FVector2D Screen;
                if(Project(Position+Right*((Corner&1?.5f:-.5f)*S.Size.X)+Up*((Corner&2?.5f:-.5f)*S.Size.Y),Screen))S.ScreenBounds+=Screen;
            }
            if(!NativeFurniture)
            {
                if(Parallax)Target=RogueEnvironmentLayout::RevealOpacity(S.ScreenBounds,Center,CentralRadius,.08f);
                const bool ArtInFront=LobbyArt&&FVector::DotProduct(Mesh->GetComponentLocation()-HeroPosition,CameraForward)<-1.f;
                if(!LobbyBackdrop&&HasHero&&(Parallax||ArtInFront||(S.Size.Y>150&&FVector::DotProduct(HeroPosition-Foot,CameraForward)>0)))
                    Target=FMath::Min(Target,RogueEnvironmentLayout::RevealOpacity(S.ScreenBounds,HeroScreen,{Width*.05,Height*.09},Parallax?.08f:.28f));
                if(!LobbyBackdrop&&HasInteraction&&(Parallax||FVector::DotProduct(Interaction.WorldPosition-Foot,CameraForward)>0))
                    Target=FMath::Min(Target,RogueEnvironmentLayout::RevealOpacity(S.ScreenBounds,InteractionScreen,{Width*.10,Height*.12},Parallax?.08f:.28f));
            }
        }
        if(NativeFurniture)
        {
            S.Opacity=1.f;
            const bool Intersects=HasNativeHero&&S.ScreenBounds.bIsValid&&
                NativeHeroScreen.X+NativeHeroHalf.X>=S.ScreenBounds.Min.X&&NativeHeroScreen.X-NativeHeroHalf.X<=S.ScreenBounds.Max.X&&
                NativeHeroScreen.Y+NativeHeroHalf.Y>=S.ScreenBounds.Min.Y&&NativeHeroScreen.Y-NativeHeroHalf.Y<=S.ScreenBounds.Max.Y;
            const bool InFront=FVector::DotProduct(Mesh->GetComponentLocation()-NativeHeroPlane,CameraForward)<-1.f;
            if(auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
            {
                MID->SetVectorParameterValue(TEXT("NativeHeroUV"),NativeHeroUV);
                MID->SetScalarParameterValue(TEXT("NativeHeroReveal"),Intersects&&InFront?1.f:0.f);
                MID->SetScalarParameterValue(TEXT("NativeHeroOpacity"),.28f);
            }
        }
        else S.Opacity=RogueEnvironmentLayout::EaseOpacity(S.Opacity,Target,DeltaSeconds);
        FLinearColor Tint=S.Tint;Tint.A*=S.Opacity;
        if(!Mesh->GetArtTint().Equals(Tint,.0001f))Mesh->SetTint(Tint);
        if(auto* Motion=S.Motion.Get())
        {
            FLinearColor Flame=Motion->GetArtTint();
            if(!FMath::IsNearlyEqual(Flame.A,S.Opacity,.0001f)){Flame.A=S.Opacity;Motion->SetTint(Flame);}
        }
        if(auto* Shadow=S.Shadow.Get())
        {
            if(S.bShadowLightingEnabled!=RogueEnvironmentLighting::Enabled())
            {
                FRogueArtRegion Region;Region.UVMin=S.ShadowUVMin;Region.UVSize=S.ShadowUVSize;Region.Anchor=S.ShadowAnchor;
                ConfigureSceneryShadow(S,Region);
            }
            if(!FMath::IsNearlyEqual(S.ShadowOpacity,Tint.A,.0001f))
            {
                RogueEnvironmentLighting::SetOpacity(Shadow,Tint.A,S.bDirectionalShadow);
                RogueEnvironmentLighting::SetOpacity(S.SecondFootShadow.Get(),Tint.A,false);
                S.ShadowOpacity=Tint.A;
            }
        }
    };
    for(auto& S:SanctuaryScenery)Update(S);
    for(auto& Pair:Chunks)for(auto& S:Pair.Value.Scenery)Update(S);
    SceneryUpdateStats.LastMilliseconds=(FPlatformTime::Seconds()-Started)*1000.;
    SceneryUpdateStats.MaximumMilliseconds=FMath::Max(SceneryUpdateStats.MaximumMilliseconds,SceneryUpdateStats.LastMilliseconds);
    ++SceneryUpdateStats.Samples;
    SceneryUpdateStats.MeanMilliseconds+=(SceneryUpdateStats.LastMilliseconds-SceneryUpdateStats.MeanMilliseconds)/double(SceneryUpdateStats.Samples);
    SceneryUpdateStats.EvaluatedProps=Evaluated;SceneryUpdateStats.ProjectedProps=Projected;
}

uint32 ARogueArena::GetChunkLayoutSignature(FIntPoint Coordinate) const
{
    const FChunk* Chunk=Chunks.Find(Coordinate);return Chunk?Chunk->Signature:0;
}
void ARogueArena::GetParallaxSnapshots(TArray<FRogueParallaxSnapshot>& Out) const
{
    Out.Reset();
    for(const auto& S:SanctuaryScenery)if(S.Parallax>0&&S.Component.IsValid())
        Out.Add({S.BasePosition,S.Component->GetComponentLocation(),S.Opacity,S.Parallax,S.ScreenBounds});
}
int32 ARogueArena::GetForegroundFadeCount() const
{
    int32 Count=0;
    for(const auto& S:SanctuaryScenery)if(S.Parallax>0&&S.Opacity<.9f&&S.Component.IsValid())++Count;
    return Count;
}
int32 ARogueArena::GetChunkRenderedPieceCount(FIntPoint Coordinate) const
{
    const FChunk* Chunk=Chunks.Find(Coordinate);return Chunk?Chunk->Components.Num():0;
}
bool ARogueArena::GetSceneryWorldAnchor(FName Tag,FVector& Out) const
{
    for(TActorIterator<ARogueLobbyProp> It(GetWorld());It;++It)
        if(It->bInteractionOwner&&It->bVisibleInLobby&&It->Body&&It->Body->ComponentHasTag(Tag))
        {Out=It->GetPromptAnchor();return true;}
    for(const auto& S:SanctuaryScenery)
    {
        const auto* Mesh=S.Component.Get();if(!Mesh||!Mesh->ComponentHasTag(Tag))continue;
        Out=Mesh->GetComponentTransform().TransformPosition(FVector(0,-50,0));
        // Prompt text stays centered over the actual ground anchor even for
        // asymmetric painted silhouettes (rather than over a canopy or sword).
        Out+=RogueWorldProjection::Right()*FVector::DotProduct(S.Foot-Out,RogueWorldProjection::Right());
        return true;
    }
    return false;
}

void ARogueArena::RefreshStreaming(const FVector& Position, bool bImmediate)
{
    if (bSanctuary || !GetWorld()) { return; }
    const FIntPoint Center = GetLogicalChunk(Position);
    if (Center != LastCenter || bImmediate)
    {
        LastCenter = Center;
        TArray<FIntPoint> OldCoordinates;
        Chunks.GetKeys(OldCoordinates);
        for (const FIntPoint& Coordinate : OldCoordinates)
        {
            if (!RogueTerrain::InWindow(Coordinate, Center)) { RemoveChunk(Coordinate); }
        }
        PendingChunks.Reset();
        for (int32 Y = -StreamRadius; Y <= StreamRadius; ++Y)
        {
            for (int32 X = -StreamRadius; X <= StreamRadius; ++X)
            {
                const FIntPoint Coordinate = Center + FIntPoint(X, Y);
                if (!Chunks.Contains(Coordinate)) { PendingChunks.Add(Coordinate); }
            }
        }
        PendingChunks.Sort([Center](const FIntPoint& A, const FIntPoint& B)
        {
            const FIntPoint DA = A - Center, DB = B - Center;
            const int32 DistanceA = DA.X * DA.X + DA.Y * DA.Y;
            const int32 DistanceB = DB.X * DB.X + DB.Y * DB.Y;
            if (DistanceA != DistanceB) { return DistanceA < DistanceB; }
            return A.Y != B.Y ? A.Y < B.Y : A.X < B.X;
        });
    }
    const int32 Budget = bImmediate ? PendingChunks.Num() : FMath::Min(2, PendingChunks.Num());
    for (int32 Index = 0; Index < Budget; ++Index) { BuildChunk(PendingChunks[Index]); }
    if (Budget > 0) { PendingChunks.RemoveAt(0, Budget, EAllowShrinking::No); }
}

FVector ARogueArena::ResolveMovement(const FVector& From, const FVector& To, float Radius, const UObject* WorldContext)
{ return ResolveMovementInternal(From,To,Radius,WorldContext,false); }

FVector ARogueArena::ResolveFlyingMovement(const FVector& From,const FVector& To,float Radius,const UObject* WorldContext)
{ return ResolveMovementInternal(From,To,Radius,WorldContext,true); }

bool ARogueArena::IsWaterPathClear(const FVector& From,const FVector& To,float Radius,const UObject* WorldContext)
{
    UWorld* World=WorldContext?WorldContext->GetWorld():nullptr;
    const auto* Entry=World?RogueTerrain::Arenas.Find(World):nullptr;
    const auto* Arena=Entry?Entry->Get():nullptr;
    if(!IsValid(Arena)||Arena->bSanctuary||Arena->IsAshenDunesMap())return true;
    const FVector Origin(double(Arena->LogicalOrigin.X)*ChunkSize,double(Arena->LogicalOrigin.Y)*ChunkSize,0);
    if(Arena->IsCausewayMap())return RogueCausewayWorld::IsSegmentClear(From+Origin,To+Origin,Radius);
    return RogueWaterTerrain::IsSegmentClear(From+Origin,To+Origin,Radius,Arena->DecorationSeed);
}

bool ARogueArena::IsExperienceMergePathClear(const FVector& From,const FVector& To) const
{
    // One short proof for the chosen pair, never a path search for every candidate.
    // Unloaded props cannot be proven clear; leave those rewards in their logical ledger.
    const double Distance=FVector::Dist2D(From,To);
    if(Distance>600.01||!IsWaterPathClear(From,To,12.f,this))return false;
    const int32 Steps=FMath::Max(1,FMath::CeilToInt32(Distance/20.0));
    for(int32 Step=0;Step<=Steps;++Step)
    {
        const FVector Point=FMath::Lerp(From,To,double(Step)/Steps);
        if(!bSanctuary&&!Chunks.Contains(GetLogicalChunk(Point)))return false;
        if(!IsPositionClear(Point,12.f,this))return false;
    }
    return true;
}

FVector ARogueArena::FindGroundSteeringTarget(const FVector& From,const FVector& Goal,float Radius,const UObject* WorldContext)
{
    UWorld* World=WorldContext?WorldContext->GetWorld():nullptr;
    const auto* Entry=World?RogueTerrain::Arenas.Find(World):nullptr;
    const auto* Arena=Entry?Entry->Get():nullptr;
    if(!IsValid(Arena)||Arena->bSanctuary||Arena->IsAshenDunesMap())return Goal;
    const FVector Origin(double(Arena->LogicalOrigin.X)*ChunkSize,double(Arena->LogicalOrigin.Y)*ChunkSize,0);
    if(Arena->IsCausewayMap())return RogueCausewayWorld::SteeringTarget(From+Origin,Goal+Origin,Radius)-Origin;
    return RogueWaterTerrain::SteeringTarget(From+Origin,Goal+Origin,Radius,Arena->DecorationSeed)-Origin;
}

bool ARogueArena::IsPositionClear(const FVector& Position,float Radius,const UObject* WorldContext,bool bFlying,bool bIgnoreWater)
{
    UWorld* World=WorldContext?WorldContext->GetWorld():nullptr;
    if(World)if(const auto* Preview=World->GetSubsystem<URogueArtPreviewSubsystem>())
        if(Preview->IsReady())return Preview->ResolveMovement(Position,Position,Radius).Equals(Position,.01f);
    const TWeakObjectPtr<ARogueArena>* Entry=World?RogueTerrain::Arenas.Find(World):nullptr;
    const ARogueArena* Arena=Entry?Entry->Get():nullptr;
    if(!IsValid(Arena))return true;
    Radius=FMath::Max(0.f,Radius);
    const auto Clear=[&](const TArray<FBlocker>& Blockers)
    {
        for(const FBlocker& Blocker:Blockers)
            if((!bFlying||Blocker.bBlocksFlight)&&FVector2D::DistSquared(FVector2D(Position),Blocker.Center)<
                FMath::Square(FMath::Max(0.f,Radius+Blocker.Radius-.01f)))return false;
        return true;
    };
    if(Arena->bSanctuary)
    {
        return RogueLobbyLayout::IsWalkable(Position,Radius)&&
            RogueLobbyLayout::IsArchitectureClear(Position,Radius)&&Clear(Arena->SanctuaryBlockers)&&
            ARogueLobbyProp::IsPositionClear(World,Position,Radius);
    }
    const FVector Origin(double(Arena->LogicalOrigin.X)*ChunkSize,double(Arena->LogicalOrigin.Y)*ChunkSize,0);
    if(Arena->IsCausewayMap())
    {if(!RogueCausewayWorld::IsWalkable(Position+Origin,Radius))return false;}
    else if(!Arena->IsAshenDunesMap()&&!bFlying&&!bIgnoreWater&&RogueWaterTerrain::IsBlocked(Position+Origin,Radius,Arena->DecorationSeed))return false;
    const FIntPoint Key=Arena->GetLogicalChunk(Position);
    for(int32 Y=-1;Y<=1;++Y)for(int32 X=-1;X<=1;++X)
        if(const FChunk* Chunk=Arena->Chunks.Find(Key+FIntPoint(X,Y)))if(!Clear(Chunk->Blockers))return false;
    return true;
}

FVector ARogueArena::ResolveMovementInternal(const FVector& From,const FVector& To,float Radius,const UObject* WorldContext,bool bFlying)
{
    FVector Out(To.X, To.Y, 0);
    UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    if(World)if(const auto* Preview=World->GetSubsystem<URogueArtPreviewSubsystem>())
        if(Preview->IsReady())return Preview->ResolveMovement(From,To,Radius);
    const TWeakObjectPtr<ARogueArena>* Entry = World ? RogueTerrain::Arenas.Find(World) : nullptr;
    ARogueArena* Arena = Entry ? Entry->Get() : nullptr;
    if (!Arena) { return Out; }
    Radius = FMath::Max(0.f, Radius);
    if (Arena->bSanctuary)
    {
        // Resolve the same authored floor used by rendering and pool activation.
        // Short segments avoid tunnelling through service footprints on a long frame.
        const FVector Start=RogueLobbyLayout::ClampToFloor(From,Radius);
        const FVector Goal=RogueLobbyLayout::ClampToFloor(Out,Radius);
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(Start,Goal)/22.f));
        const FVector Step=(Goal-Start)/Steps;
        Out=Start;
        for(int32 Index=0;Index<Steps;++Index)
        {
            const FVector Before=Out;
            Out=RogueLobbyLayout::ClampToFloor(Out+Step,Radius);
            for(int32 Pass=0;Pass<2;++Pass)
                Out=RogueLobbyLayout::ClampToFloor(ARogueLobbyProp::ResolveContacts(World,Out,Radius),Radius);
            for(int32 Pass=0;Pass<2;++Pass)for(const FBlocker& Blocker:Arena->SanctuaryBlockers)
            {
                if(bFlying&&!Blocker.bBlocksFlight)continue;
                FVector2D Delta=FVector2D(Out)-Blocker.Center;const float Distance=Radius+Blocker.Radius;
                if(Delta.SizeSquared()>=FMath::Square(Distance))continue;
                if(Delta.IsNearlyZero())Delta=FVector2D(RogueWorldProjection::Down().GetSafeNormal2D());
                const FVector2D Resolved=Blocker.Center+Delta.GetSafeNormal()*Distance;
                Out=RogueLobbyLayout::ClampToFloor(FVector(Resolved,0),Radius);
            }
            // An edge and a nearby solid can constrain the same candidate.
            // Retain the last valid point instead of leaving residual overlap.
            if(!IsPositionClear(Out,Radius,Arena,bFlying)&&IsPositionClear(Before,Radius,Arena,bFlying))
            {
                const FVector XSlide(Out.X,Before.Y,0),YSlide(Before.X,Out.Y,0);
                const bool XClear=IsPositionClear(XSlide,Radius,Arena,bFlying),YClear=IsPositionClear(YSlide,Radius,Arena,bFlying);
                if(XClear&&YClear)Out=FVector::DistSquared(XSlide,Goal)<FVector::DistSquared(YSlide,Goal)?XSlide:YSlide;
                else Out=XClear?XSlide:YClear?YSlide:Before;
            }
        }
        return Out;
    }
    const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(From, To) / 22.f), 1, 128);
    const FVector Step = (Out - FVector(From.X, From.Y, 0)) / Steps;
    Out = FVector(From.X, From.Y, 0);
    const FVector Origin(double(Arena->LogicalOrigin.X)*ChunkSize,double(Arena->LogicalOrigin.Y)*ChunkSize,0);
    for (int32 Index = 0; Index < Steps; ++Index)
    {
        const FVector Before=Out;
        Out=Arena->IsCausewayMap()?RogueCausewayWorld::ResolveSegment(Out+Origin,Out+Step+Origin,Radius)-Origin:
            (bFlying||Arena->IsAshenDunesMap())?Out+Step:RogueWaterTerrain::ResolveSegment(Out+Origin,Out+Step+Origin,Radius,Arena->DecorationSeed)-Origin;
        const FIntPoint Key = Arena->GetLogicalChunk(Out);
        for (int32 Y = -1; Y <= 1; ++Y)
        {
            for (int32 X = -1; X <= 1; ++X)
            {
                const FChunk* Chunk = Arena->Chunks.Find(Key + FIntPoint(X, Y));
                if (!Chunk) { continue; }
                for (const FBlocker& Blocker : Chunk->Blockers)
                {
                    if(bFlying&&!Blocker.bBlocksFlight)continue;
                    FVector2D Delta(Out.X - Blocker.Center.X, Out.Y - Blocker.Center.Y);
                    const float MinimumDistance = Radius + Blocker.Radius;
                    if (Delta.SizeSquared() >= FMath::Square(MinimumDistance)) { continue; }
                    if (Delta.IsNearlyZero()) { Delta = FVector2D(1, 0); }
                    Delta = Delta.GetSafeNormal() * MinimumDistance;
                    Out.X = Blocker.Center.X + Delta.X;
                    Out.Y = Blocker.Center.Y + Delta.Y;
                }
            }
        }
        if(Arena->IsCausewayMap())Out=RogueCausewayWorld::ResolveSegment(Before+Origin,Out+Origin,Radius)-Origin;
        else if(!bFlying&&!Arena->IsAshenDunesMap())Out=RogueWaterTerrain::ResolveSegment(Before+Origin,Out+Origin,Radius,Arena->DecorationSeed)-Origin;
    }
    return Out;
}

void ARogueArena::RebaseIfNeeded()
{
    if (bSanctuary || !GetWorld()) { return; }
    AActor* Hero = RogueTerrain::HeroFor(this);
    if (!Hero) { return; }
    const FVector Position = Hero->GetActorLocation();
    if (FMath::Abs(Position.X) <= 24576.f && FMath::Abs(Position.Y) <= 24576.f) { return; }
    const FIntPoint Shift(FMath::RoundToInt(Position.X / ChunkSize), FMath::RoundToInt(Position.Y / ChunkSize));
    const FVector Offset(-static_cast<double>(Shift.X) * ChunkSize, -static_cast<double>(Shift.Y) * ChunkSize, 0);
    // This arena uses a manual local rebase, so the global world-origin
    // delegate cannot move transient light positions for us.
    if(auto* Lighting=GetWorld()->GetSubsystem<URogueLightingSubsystem>())Lighting->ShiftTransientLights(Offset);
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        // This is a manual local rebase, not UWorld's global scene-origin shift.
        // false sends each primitive's new transform to the renderer; true assumes
        // the render scene was shifted elsewhere and leaves stationary proxies stale.
        // Hidden lobby actors keep their saved local room coordinates while
        // expedition actors and streamed chunks move through logical space.
        if (*It != this&&!It->IsA<ARogueLobbyProp>()) { It->ApplyWorldOffset(Offset, false); }
    }
    for (auto& Pair : Chunks)
    {
        for (const TWeakObjectPtr<UStaticMeshComponent>& Weak : Pair.Value.Components)
        {
            if (UStaticMeshComponent* Component = Weak.Get())
            {
                Component->AddRelativeLocation(Offset);
                // Causeway textures use logical coordinates so an origin shift
                // moves their geometry without making the stone or river swim.
                if(IsCausewayMap())if(auto* Material=Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0)))
                    Material->SetVectorParameterValue(TEXT("WorldOriginOffset"),FLinearColor(
                        double(LogicalOrigin.X+Shift.X)*ChunkSize,double(LogicalOrigin.Y+Shift.Y)*ChunkSize,0,0));
            }
        }
        for (FBlocker& Blocker : Pair.Value.Blockers) { Blocker.Center += FVector2D(Offset.X, Offset.Y); }
        for(FScenery& Scenery:Pair.Value.Scenery){Scenery.Foot+=Offset;Scenery.BasePosition+=Offset;}
    }
    for (UStaticMeshComponent* Component : Pieces)
    {
        if (IsValid(Component)) { Component->AddRelativeLocation(Offset); }
    }
    LogicalOrigin += Shift;
    ++RebaseCount;
}

int32 ARogueArena::GetActivePieceCount() const
{
    int32 Count = 0;
    for (const UStaticMeshComponent* Component : Pieces) { if (IsValid(Component)) { ++Count; } }
    for (const auto& Pair : Chunks)
    {
        for (const TWeakObjectPtr<UStaticMeshComponent>& Component : Pair.Value.Components) { if (Component.IsValid()) { ++Count; } }
    }
    return Count;
}

int32 ARogueArena::GetAmbientAnimationCount() const
{
    int32 Count=0;
    TInlineComponentArray<URogueArtSpriteComponent*> Art(this);
    for(const URogueArtSpriteComponent* Component:Art) if(IsValid(Component)&&Component->IsFlipbookActive()) ++Count;
    return Count;
}
