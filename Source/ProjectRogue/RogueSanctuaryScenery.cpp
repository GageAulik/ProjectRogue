#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueCharacterDefinition.h"
#include "RogueEnvironmentArt.h"
#include "RogueLightingSubsystem.h"
#include "RogueLobbyLayout.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneComponent.h"
#include "Engine/RendererSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

UStaticMeshComponent* ARogueArena::LobbySolid(const TCHAR* Shape,FVector Position,FVector Size,FLinearColor Tint,FRotator Rotation)
{
    auto* Mesh=NewObject<UStaticMeshComponent>(this);Mesh->SetupAttachment(RootComponent);
    const FString Path=FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Shape,Shape);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
    Mesh->SetRelativeLocation(Position);Mesh->SetRelativeRotation(Rotation);
    Mesh->SetRelativeScale3D(Size/100.f);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);Mesh->bReceivesDecals=false;
    auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbyStone.M_LobbyStone"));
    if(Parent)
    {
        auto* MID=UMaterialInstanceDynamic::Create(Parent,Mesh);
        MID->SetVectorParameterValue(TEXT("Tint"),Tint);Mesh->SetMaterial(0,MID);
    }
    Mesh->ComponentTags.Add(TEXT("LobbyArchitecture"));
    AddInstanceComponent(Mesh);Mesh->RegisterComponent();Track(Mesh);return Mesh;
}

void ARogueArena::BuildLobbyFloor()
{
    using namespace RogueLobbyLayout;
    // A finite constructed refuge over the dark river; geometry and movement
    // use one shared footprint. The stepped base gives the floor real depth.
    const FRotator PlanRotation(0,45,0);
    LobbySolid(TEXT("Cylinder"),{0,0,-44},{1640,1640,72},FLinearColor(.27f,.30f,.38f));
    LobbySolid(TEXT("Cylinder"),{0,0,-5},{1600,1600,10},FLinearColor(.82f,.88f,1.f));
    LobbySolid(TEXT("Cube"),ToWorld(170,845,-54),{740,690,70},FLinearColor(.27f,.32f,.42f),PlanRotation);
    LobbySolid(TEXT("Cube"),ToWorld(170,845,-13),{740,690,10},FLinearColor(.70f,.78f,.91f),PlanRotation);
    auto* Court=Ground({0,0,.15f},{1600,1600},FLinearColor::White);
    if(auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbyCourt.M_LobbyCourt")))
        Court->SetMaterial(0,UMaterialInstanceDynamic::Create(Parent,Court));
    Court->ComponentTags.Add(TEXT("SanctuaryFloor"));Court->SetTranslucentSortPriority(-90);

    // The rear perimeter reads as broken temple architecture, with quiet gaps
    // for service silhouettes. The lower court stays open toward the river.
    for(int32 I=0;I<18;++I)
    {
        const float Angle=FMath::DegreesToRadians(165.f+I*12.f);
        const float R=790.f;const FVector Foot=ToWorld(FMath::Cos(Angle)*R,FMath::Sin(Angle)*R);
        const FRotator Tangent(0,45.f-FMath::RadiansToDegrees(Angle)-90.f,0);
        LobbySolid(TEXT("Cube"),Foot+FVector(0,0,22),{150,28,44},FLinearColor(.38f,.44f,.55f),Tangent);
        LobbySolid(TEXT("Cube"),Foot+FVector(0,0,46),{156,36,8},FLinearColor(.61f,.69f,.81f),Tangent);
    }
    // Broad stairs have restrained alternating treads, dark risers and side
    // masonry. Their world footprint remains safely walkable at the hero plane.
    for(int32 Step=0;Step<6;++Step)
    {
        const float Y=704.f+Step*20.f;
        LobbySolid(TEXT("Cube"),ToWorld(170,Y,2.f-Step*1.4f),{520,20,8},
            Step%2?FLinearColor(.80f,.86f,.98f):FLinearColor(.65f,.72f,.86f),PlanRotation);
    }
    LobbySolid(TEXT("Cube"),ToWorld(-116,932,12),{36,440,24},FLinearColor(.58f,.66f,.81f),PlanRotation);
    LobbySolid(TEXT("Cube"),ToWorld(456,932,12),{36,440,24},FLinearColor(.58f,.66f,.81f),PlanRotation);
    LobbySolid(TEXT("Cube"),ToWorld(170,1168,8),{592,40,16},FLinearColor(.44f,.52f,.67f),PlanRotation);
    for(int32 Side=0;Side<2;++Side)for(int32 I=0;I<12;++I)
    {
        const FVector Foot=ToWorld(Side?456.f:-116.f,714.f+I*40.f);
        SanctuaryBlockers.Add({FVector2D(Foot),18.f});
    }
    for(int32 I=0;I<15;++I)
    {const FVector Foot=ToWorld(-110.f+I*40.f,1168.f);SanctuaryBlockers.Add({FVector2D(Foot),20.f});}
    auto* Water=Ground(ToWorld(170,980,.25f),{520,320},FLinearColor::White);
    Water->SetRelativeRotation(PlanRotation);Water->ComponentTags.Add(TEXT("DescentGate"));
    if(auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbyWater.M_LobbyWater")))
    {
        auto* MID=UMaterialInstanceDynamic::Create(Parent,Water);Water->SetMaterial(0,MID);LobbyWater=MID;
    }
    Water->SetTranslucentSortPriority(-80);
    // No trees, scattered menu props or decorative foreground parallax in the
    // authored lobby. Existing expedition construction is independent.
}

URogueArtSpriteComponent* ARogueArena::LobbyProp(FName Asset,FName Tag,FVector Foot,FVector2D NativeSize,FVector2D Anchor,FLinearColor LightColor,float LightRadius)
{
    const FString TexturePath=FString::Printf(TEXT("/Game/Art/Lobby/T_Lobby_%s.T_Lobby_%s"),*Asset.ToString(),*Asset.ToString());
    auto* Texture=LoadObject<UTexture2D>(nullptr,*TexturePath);
    if(!Texture){UE_LOG(LogTemp,Error,TEXT("Lobby art missing: %s"),*TexturePath);return nullptr;}
    const FVector2D Size=NativeSize*RogueLobbyLayout::WorldUnitsPerNativePixel;
    auto* Body=NewObject<URogueArtSpriteComponent>(this);Body->SetupAttachment(RootComponent);
    Body->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbySprite.M_LobbySprite")));
    Body->SetArt(Texture,{0,0},{1,1},Size.X,Size.Y);
    Body->SetRelativeLocation(Foot+RogueWorldProjection::AnchorOffset(Size.X,Size.Y,Anchor)+RogueWorldProjection::GroundClearanceOffset(Size.Y,Anchor));
    Body->ComponentTags.Add(Tag);Body->ComponentTags.Add(TEXT("LobbyArt"));
    AddInstanceComponent(Body);Body->RegisterComponent();Track(Body);
    FScenery S;S.Component=Body;S.Foot=Foot;S.BasePosition=Body->GetRelativeLocation();S.Size=Size;
    S.ShadowBaseSize={Size.X*.62f,FMath::Min(92.f,Size.X*.38f)};
    S.Shadow=AddContactShadow(Foot,S.ShadowBaseSize.X,S.ShadowBaseSize.Y);
    FRogueArtRegion Region;Region.UVMin={0,0};Region.UVSize={1,1};Region.Anchor=Anchor;
    ConfigureSceneryShadow(S,Region);
    if(LightRadius>0)
    {
        const FString GlowPath=FString::Printf(TEXT("/Game/Art/Lobby/T_Lobby_%sEmission.T_Lobby_%sEmission"),*Asset.ToString(),*Asset.ToString());
        if(auto* GlowTexture=LoadObject<UTexture2D>(nullptr,*GlowPath))
        {
            auto* Glow=NewObject<URogueArtSpriteComponent>(this);Glow->SetupAttachment(RootComponent);
            Glow->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbyEmission.M_LobbyEmission")));
            Glow->SetArt(GlowTexture,{0,0},{1,1},Size.X,Size.Y);
            Glow->SetRelativeLocation(Body->GetRelativeLocation()+RogueWorldProjection::TowardCamera());
            Glow->ComponentTags.Add(TEXT("LobbyEmission"));
            AddInstanceComponent(Glow);Glow->RegisterComponent();Track(Glow);S.Motion=Glow;
        }
        URogueLightingSubsystem::AddLight(Body,Body->GetComponentTransform().InverseTransformPosition(Foot+FVector(0,0,70)),
            LightColor,LightRadius,.55f,Asset==TEXT("Forge")||Asset==TEXT("Dealer")?.09f:.025f);
    }
    SanctuaryScenery.Add(S);return Body;
}

void ARogueArena::BuildSanctuaryUpgrades()
{
    using namespace RogueLobbyLayout;
    struct FArt { const TCHAR* Asset;const TCHAR* LegacyTag;FVector2D Size;float AnchorY;FLinearColor Light;float Radius; };
    const FArt Art[]={
        {TEXT("Armory"),TEXT("Armory"),{72,88},.95454545f,FLinearColor::Black,0},
        {TEXT("TalentShrine"),TEXT("Shrine"),{64,88},.95454545f,{.20f,.69f,.50f},250},
        {TEXT("Forge"),TEXT("Anvil"),{96,64},.9375f,{1.f,.42f,.12f},330},
        {TEXT("DifficultyShrine"),TEXT("DifficultyLight"),{48,48},.91666667f,{1.f,.67f,.23f},250},
        {TEXT("BlessingAltar"),TEXT("BlessingAltar"),{64,64},.9375f,{1.f,.64f,.28f},250},
        {TEXT("Dealer"),TEXT("Dealer"),{96,96},.95833333f,{1.f,.55f,.19f},270},
        {TEXT("AchievementMirror"),TEXT("Quests"),{64,96},.95833333f,{.35f,.54f,.85f},240}
    };
    const int32 Indices[]={1,2,4,5,6,7,8};
    for(int32 I=0;I<UE_ARRAY_COUNT(Art);++I)
    {
        const auto& A=Art[I];const int32 Station=Indices[I];const FVector Foot=StationFoot(Station);
        if(auto* Body=LobbyProp(A.Asset,A.LegacyTag,Foot,A.Size,{.5,A.AnchorY},A.Light,A.Radius))
            Body->ComponentTags.Add(FName(Stations()[Station].Id));
        SanctuaryBlockers.Add({FVector2D(Foot),Stations()[Station].BlockerRadius});
    }
    const FVector2D Columns[]={{-680,-390},{690,-230},{-685,365},{630,450},{125,-640}};
    for(const auto& P:Columns)
    {
        const FVector Foot=ToWorld(P.X,P.Y);
        LobbyProp(TEXT("Column"),TEXT("LobbyColumn"),Foot,{48,104},{.5,.96153846});
        SanctuaryBlockers.Add({FVector2D(Foot),38.f});
    }
    // Reuse all eight approved campfire frames, including the second atlas row.
    const FVector FireFoot=StationFoot(3);const FVector2D FireAnchor(.5,.95);
    auto* Fire=NewObject<URogueArtSpriteComponent>(this);Fire->SetupAttachment(RootComponent);
    Fire->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbyEmission.M_LobbyEmission")));
    Fire->SetArt(LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Lobby/T_Lobby_Campfire.T_Lobby_Campfire")),{0,0},{.25,.5},160,160);
    Fire->SetRelativeLocation(FireFoot+RogueWorldProjection::AnchorOffset(160,160,FireAnchor)+RogueWorldProjection::GroundClearanceOffset(160,FireAnchor));
    Fire->ComponentTags.Add(TEXT("Archive"));Fire->ComponentTags.Add(TEXT("Memorial"));Fire->ComponentTags.Add(TEXT("LobbyCampfire"));
    AddInstanceComponent(Fire);Fire->RegisterComponent();Track(Fire);LobbyFire=Fire;
    FScenery FireScenery;FireScenery.Component=Fire;FireScenery.Foot=FireFoot;FireScenery.BasePosition=Fire->GetRelativeLocation();FireScenery.Size={160,160};
    FireScenery.ShadowBaseSize={100,56};FireScenery.Shadow=AddContactShadow(FireFoot,100,56);
    if(auto* Shadow=FireScenery.Shadow.Get())Shadow->ComponentTags.Add(TEXT("LobbyContactShadow"));
    SanctuaryScenery.Add(FireScenery);
    SanctuaryBlockers.Add({FVector2D(FireFoot),Stations()[3].BlockerRadius});
    URogueLightingSubsystem::AddLight(Fire,Fire->GetComponentTransform().InverseTransformPosition(FireFoot+FVector(0,0,50)),{1.f,.49f,.15f},440,.85f,.12f);

    // Approved playable bodies remain at gameplay presentation size. Independent
    // idle poses make the world campfire a gathering place, with no preview commit.
    int32 HeroIndex=0;
    const FVector2D Seats[]={{-145,45},{145,45},{-100,-70},{100,-70}};
    for(const auto* Definition:URogueCharacterConfiguration::GetDefinitions())
    {
        if(!Definition||!Definition->bAvailableInCampfire||HeroIndex>=UE_ARRAY_COUNT(Seats))continue;
        const auto Seat=Seats[HeroIndex++];const FVector Foot=FireFoot+ToWorld(Seat.X,Seat.Y);
        auto* Pivot=NewObject<USceneComponent>(this);Pivot->SetupAttachment(RootComponent);Pivot->SetRelativeLocation(Foot);
        Pivot->ComponentTags.Add(TEXT("LobbyIdlePivot"));AddInstanceComponent(Pivot);Pivot->RegisterComponent();
        auto* Idle=NewObject<URogueSpriteComponent>(this);Idle->SetupAttachment(Pivot);
        Idle->SetSprite(Definition->SpriteName,Definition->VisualWidth,Definition->VisualHeight);
        Idle->SetAnimationProfile(Definition->AnimationProfileId);Idle->SetTint(FLinearColor(.85f,.82f,.78f));
        Idle->SetFacing(Seat.X<0?1.f:-1.f);Idle->ComponentTags.Add(TEXT("LobbyIdleHero"));
        AddInstanceComponent(Idle);Idle->RegisterComponent();Idle->SetComponentTickEnabled(false);Track(Idle);
        if(auto* MID=Cast<UMaterialInstanceDynamic>(Idle->GetMaterial(0)))MID->SetScalarParameterValue(TEXT("LightingReceive"),1.f);
        Idle->PlayAnimation(ERogueAnimationState::Idle,true);Idle->AdvanceAnimation(HeroIndex*.23f);
        LobbyIdleHeroes.Add({Idle,AddContactShadow(Foot,68,40),Foot,Definition->CharacterId});
    }
    if(auto* ParticleParent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lobby/M_LobbyParticles.M_LobbyParticles")))
    {
        for(int32 I=0;I<24;++I)
        {
            const bool Smoke=I>=16;const FVector Foot=I<12||Smoke?FireFoot:StationFoot(4);
            auto* Particle=NewObject<UStaticMeshComponent>(this);Particle->SetupAttachment(RootComponent);
            Particle->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
            Particle->SetRelativeRotation(RogueWorldProjection::BillboardRotation());
            Particle->SetRelativeScale3D(FVector(Smoke?.32f:.08f,Smoke?.32f:.08f,1));
            Particle->SetCollisionEnabled(ECollisionEnabled::NoCollision);Particle->SetCastShadow(false);
            auto* ParticleMID=UMaterialInstanceDynamic::Create(ParticleParent,Particle);
            ParticleMID->SetScalarParameterValue(TEXT("Kind"),Smoke?1.f:0.f);
            ParticleMID->SetVectorParameterValue(TEXT("NativeGrid"),FLinearColor(Smoke?8.f:2.f,Smoke?8.f:2.f,0,0));
            ParticleMID->SetScalarParameterValue(TEXT("Seed"),float(I)*.731f);
            Particle->SetMaterial(0,ParticleMID);
            Particle->ComponentTags.Add(TEXT("LobbyParticle"));AddInstanceComponent(Particle);Particle->RegisterComponent();Track(Particle);
            LobbyParticles.Add({Particle,Foot,float(I)*.173f,Smoke});
        }
    }
    UpdateLobbyAmbient(0.f);
}

void ARogueArena::UpdateLobbyAmbient(float DeltaSeconds)
{
    LobbyClock=FMath::Fmod(LobbyClock+FMath::Max(0.f,DeltaSeconds),4096.f);
    const int32 Frame=FMath::FloorToInt(LobbyClock*8.f)%8;
    if(auto* Fire=LobbyFire.Get();Fire&&Frame!=LobbyFireFrame)
    {Fire->SetUV({double(Frame%4)/4,double(Frame/4)/2},{.25,.5});LobbyFireFrame=Frame;}
    const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(auto* Water=LobbyWater.Get())
    {
        Water->SetScalarParameterValue(TEXT("Clock"),LobbyClock);
        const float Activity=Mode?Mode->IsDescentPoolDeparturePending()?Mode->GetDescentPoolDepartureProgress():Mode->IsInsideDescentPool()?.28f:0.f:0.f;
        Water->SetScalarParameterValue(TEXT("WaterActivity"),Activity);
    }
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);
    const FVector View=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():RogueWorldProjection::CameraLocation();
    const auto* Settings=GetDefault<URendererSettings>();
    const auto Sort=[&](UStaticMeshComponent* Mesh,const FVector& Foot)
    {
        float Offset=(Foot-View).Size()-(Mesh->Bounds.Origin-View).Size();
        if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)Offset=FVector::DotProduct(Foot-Mesh->Bounds.Origin,Settings->TranslucentSortAxis);
        else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByProjectedZ)Offset=FVector::DotProduct(Foot-Mesh->Bounds.Origin,RogueWorldProjection::Forward());
        Mesh->SetTranslucencySortDistanceOffset(Offset);
    };
    for(const auto& Idle:LobbyIdleHeroes)if(auto* Sprite=Idle.Sprite.Get())
    {
        const bool Visible=!Mode||!Mode->Progression||Mode->Progression->GetActiveCharacterId()!=Idle.Character;
        Sprite->SetVisibility(Visible);if(auto* Shadow=Idle.Shadow.Get())Shadow->SetVisibility(Visible);
        if(Visible){Sprite->AdvanceAnimation(DeltaSeconds);Sort(Sprite,Idle.Foot);}
    }
    for(auto& S:SanctuaryScenery)if(auto* Glow=S.Motion.Get();Glow&&Glow->ComponentHasTag(TEXT("LobbyEmission")))
    {
        const float Pulse=.91f+.09f*FMath::Sin(FMath::FloorToFloat(LobbyClock*8.f)/8.f*3.7f+S.Foot.X*.009f);
        Glow->SetTint(FLinearColor(Pulse,Pulse,Pulse,S.Opacity));
    }
    for(const auto& P:LobbyParticles)if(auto* Mesh=P.Mesh.Get())
    {
        const float Cycle=P.bSmoke?3.5f:2.3f;
        const float T=FMath::Fmod(LobbyClock+P.Phase,Cycle)/Cycle;
        const float X=FMath::RoundToFloat((FMath::Sin(P.Phase*17.f)*28.f+FMath::Sin(T*4.f+P.Phase)*T*24.f)/4.f)*4.f;
        const float Y=FMath::RoundToFloat((50.f+T*(P.bSmoke?180.f:130.f))/4.f)*4.f;
        Mesh->SetRelativeLocation(P.Foot+RogueWorldProjection::Right()*X+RogueWorldProjection::Up()*Y+RogueWorldProjection::TowardCamera()*4);
        if(auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
        {
            MID->SetVectorParameterValue(TEXT("Tint"),P.bSmoke?FLinearColor(.24f,.23f,.27f,.16f*(1.f-T)):
                FLinearColor(1.f,.48f+.3f*(1.f-T),.12f,(1.f-T)*.8f));
            MID->SetScalarParameterValue(TEXT("Clock"),LobbyClock+P.Phase);
        }
        Sort(Mesh,P.Foot);
    }
}
