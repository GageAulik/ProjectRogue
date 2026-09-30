#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePickup.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePickupPresentationTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->MaximumEnemies=0;return true;
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEquipmentBeamLifecycleTest,"ProjectRogue.Presentation.EquipmentBeamRarityAnchorAndLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEquipmentBeamLifecycleTest::RunTest(const FString& Parameters)
{
    RoguePickupPresentationTests::FWorld F;if(!TestTrue(TEXT("Isolated pickup world"),F.Initialize()))return false;
    FRandomStream Random(250926);FRogueItem Item=F.Mode->Progression->GenerateItem(Random,6);
    auto* Drop=F.World->SpawnActor<ARoguePickup>(FVector(600,0,0),FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("Pickup spawned"),Drop))return false;
    for(ERogueRarity Rarity:{ERogueRarity::Common,ERogueRarity::Magic,ERogueRarity::Rare,ERogueRarity::Unique,ERogueRarity::Legendary})
    {
        Item.Rarity=Rarity;Drop->InitializeEquipment(Item);
        auto* Material=Cast<UMaterialInstanceDynamic>(Drop->EquipmentBeam->GetMaterial(0));FLinearColor Color;
        TestTrue(TEXT("Every rarity has a visible owned beam"),Drop->EquipmentBeam->IsVisible()&&Drop->EquipmentBeam->GetOwner()==Drop);
        TestTrue(TEXT("Beam uses exactly the established rarity color"),Material&&Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")),Color)&&Color.Equals(URogueProgression::RarityColor(Rarity)));
        TestEqual(TEXT("Beam has no collision"),Drop->EquipmentBeam->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
        TestEqual(TEXT("Ground item stays small"),Drop->Sprite->GetSpriteWidth(),Rarity>=ERogueRarity::Unique?63.f:58.f);
    }
    const FVector BeamOffset=RogueWorldProjection::FootOffset(ARoguePickup::EquipmentBeamHeight);
    Drop->Tick(.17f);TestTrue(TEXT("Item bob cannot move beam ground anchor"),Drop->EquipmentBeam->GetRelativeLocation().Equals(BeamOffset));
    const FVector Shift(-4096,2300,0),Before=Drop->EquipmentBeam->GetComponentLocation();Drop->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("Beam rebases once with its owner"),Drop->EquipmentBeam->GetComponentLocation().Equals(Before+Shift,.01));
    const FVector Move(72,-31,0);Drop->SetActorLocation(Drop->GetActorLocation()+Move);
    TestTrue(TEXT("Pickup attraction cannot strand the beam"),Drop->EquipmentBeam->GetComponentLocation().Equals(Drop->GetActorLocation()+BeamOffset,.01));
    // Reinitializing an existing pickup must not keep its former equipment cue.
    Drop->InitializeExperience(1);TestFalse(TEXT("No XP beam after reuse"),Drop->EquipmentBeam->IsVisible());
    Drop->InitializeEquipment(Item);Drop->InitializeObols(1);TestFalse(TEXT("No coin beam after reuse"),Drop->EquipmentBeam->IsVisible());
    Drop->InitializeEquipment(Item);Drop->InitializeHeart();TestFalse(TEXT("No heart beam after reuse"),Drop->EquipmentBeam->IsVisible());
    Drop->InitializeEquipment(Item);Drop->InitializeMagnet();TestFalse(TEXT("No magnet beam after reuse"),Drop->EquipmentBeam->IsVisible());
    Drop->InitializeEquipment(Item);Drop->InitializeOdynLightning();TestFalse(TEXT("No lightning pickup beam after reuse"),Drop->EquipmentBeam->IsVisible());
    Drop->InitializeEquipment(Item);Drop->InitializePowerScroll(0);TestFalse(TEXT("No Power Scroll beam after reuse"),Drop->EquipmentBeam->IsVisible());
    Drop->InitializeEquipment(Item);TestTrue(TEXT("Equipment can regain its own cue"),Drop->EquipmentBeam->IsVisible());
    TestTrue(TEXT("Collection succeeds"),Drop->TryCollect());TestFalse(TEXT("Collection hides beam immediately"),Drop->EquipmentBeam->IsVisible());
    auto* EndDrop=F.World->SpawnActor<ARoguePickup>(FVector(800,0,0),FRotator::ZeroRotator);EndDrop->InitializeEquipment(Item);
    F.Mode->EndRun(false);EndDrop->Tick(0);TestFalse(TEXT("Run end clears remaining beam presentation"),EndDrop->EquipmentBeam->IsVisible());
    EndDrop->Destroy();TestFalse(TEXT("External actor removal cannot leave a visible beam"),EndDrop->EquipmentBeam->IsVisible());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEquipmentBeamStreamingTest,"ProjectRogue.Presentation.EquipmentBeamStreamingRestoresOwnedPresentation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEquipmentBeamStreamingTest::RunTest(const FString& Parameters)
{
    RoguePickupPresentationTests::FWorld F;if(!TestTrue(TEXT("Isolated streaming world"),F.Initialize()))return false;
    FRandomStream Random(250927);const FRogueItem Item=F.Mode->Progression->GenerateItem(Random,6);
    auto* Original=F.Mode->SpawnEquipmentPickup(FVector(700,0,0),Item);
    if(!TestNotNull(TEXT("Ledger pickup spawned"),Original))return false;
    const FVector Position=Original->GetActorLocation();
    F.Hero->SetActorLocation(FVector(10000,0,0));F.Mode->Expedition->RefreshPresentation();
    TestTrue(TEXT("Distant equipment unloads"),Original->IsActorBeingDestroyed());
    TestFalse(TEXT("Unloaded actor's beam is hidden"),Original->EquipmentBeam->IsVisible());
    F.Hero->SetActorLocation(Position);F.Mode->Expedition->RefreshPresentation();
    ARoguePickup* Restored=nullptr;int32 Owners=0;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It)if(!It->IsActorBeingDestroyed()&&It->Kind==ERoguePickupKind::Equipment&&It->Item.Id==Item.Id){Restored=*It;++Owners;}
    TestEqual(TEXT("Streaming creates exactly one replacement owner"),Owners,1);
    if(!TestNotNull(TEXT("Streamed replacement exists"),Restored))return false;
    TestTrue(TEXT("Recreated equipment restores the same beam and ground point"),Restored->EquipmentBeam->IsVisible()&&Restored->GetActorLocation().Equals(Position,.01));
    TestTrue(TEXT("Ledger collection succeeds"),Restored->TryCollect());
    F.Mode->Expedition->RefreshPresentation();
    TestFalse(TEXT("Collection removes restored beam"),Restored->EquipmentBeam->IsVisible());
    for(TActorIterator<ARoguePickup> It(F.World);It;++It)if(!It->IsActorBeingDestroyed()&&It->Kind==ERoguePickupKind::Equipment&&It->Item.Id==Item.Id)AddError(TEXT("Collected equipment rematerialized"));
    return true;
}
#endif
