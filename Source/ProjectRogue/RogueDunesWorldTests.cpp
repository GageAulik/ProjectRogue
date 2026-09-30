#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueDunesWorld.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueExpedition.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "RogueEnvironmentLayout.h"
#include "RogueArtSpriteComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueDunesWorldTests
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
        // Unlock persistence has separate tests. Exercise this map's production world
        // paths with a deliberately isolated, already-active expedition.
        Mode->ActiveMapId=TEXT("AshenDunes");Arena->SetExpeditionMap(TEXT("AshenDunes"));Arena->SetSanctuary(false);
        Mode->Expedition->Reset();Mode->Expedition->RefreshPresentation();
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=0;
        return Mode->Expedition&&Mode->PowerScrolls;
    }
    void Visit(FIntPoint Key)
    {
        Hero->SetActorLocation(FVector(double(Key.X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
            double(Key.Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0));
        Arena->RefreshStreaming(Hero->GetActorLocation(),true);Mode->Expedition->RefreshPresentation();
    }
    ~FWorld()
    {if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesTerrainTest,"ProjectRogue.Dunes.World.LayoutRoutesStreamingAndMapIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesTerrainTest::RunTest(const FString& Parameters)
{
    RogueDunesWorldTests::FWorld F;if(!TestTrue(TEXT("Isolated Dunes world"),F.Initialize()))return false;
    TestFalse(TEXT("The test cannot save a player profile"),F.Mode->Progression->IsPersistentProfile());
    // Far from the dry river, the diagonal branch repeats on both sides of
    // logical zero; negative remainders must not make a whole half-plane open.
    for(int32 Period:{-1000,-100,-30,30,100,1000})
    {
        const double Y=double(Period)*3072.0;
        TestTrue(TEXT("Far negative and positive branch centers remain open"),RogueDunesWorld::IsOpenRoute({0,Y},714));
        TestTrue(TEXT("Both edges of a far branch remain open"),RogueDunesWorld::IsOpenRoute({0,Y-100},714)&&RogueDunesWorld::IsOpenRoute({0,Y+100},714));
        TestFalse(TEXT("Far logical terrain outside a branch remains available for scenery"),RogueDunesWorld::IsOpenRoute({0,Y+1000},714));
    }
    for(int32 Seed:{714,1897,-40291})
    {
        F.Hero->SetActorLocation(FVector::ZeroVector);F.Mode->RunSeed=Seed;F.Arena->SetSanctuary(false);
        const uint32 Initial=F.Arena->GetChunkLayoutSignature(FIntPoint::ZeroValue);
        TestEqual(TEXT("Streaming remains bounded"),F.Arena->GetActiveChunkCount(),25);
        for(const auto& Spec:RogueDunesWorld::Sites())
        {
            F.Visit(Spec.Key);
            ERogueWorldSite Kind;FVector Relative;
            TestTrue(TEXT("Map-specific site definition"),F.Mode->Expedition->DescribeCurrentSite(Spec.Key,Kind,Relative)&&Kind==Spec.Kind);
            TestTrue(TEXT("Every discovery has a walkable center"),ARogueArena::IsPositionClear(F.Hero->GetActorLocation(),48,F.Mode));
            for(int32 Step=-8;Step<=8;++Step)
                TestTrue(TEXT("Discovery courtyard keeps its encounter footprint clear"),ARogueArena::IsPositionClear(F.Hero->GetActorLocation()+FVector(Step*64,0,0),48,F.Mode));
        }
        F.Visit({14,14});F.Visit({0,0});
        TestEqual(TEXT("Unloading and reconstruction preserve layout"),F.Arena->GetChunkLayoutSignature(FIntPoint::ZeroValue),Initial);
        TArray<FIntPoint> Keys;F.Arena->GetActiveChunkKeys(Keys);
        for(const auto& Key:Keys)TestTrue(TEXT("Dunes stays inside the existing scenery budget"),F.Arena->GetChunkRenderedPieceCount(Key)<=RogueEnvironmentLayout::MaximumRenderedPieces);
        for(int32 Step=-30;Step<=30;++Step)
        {
            const FVector P(Step*64,0,0);
            TestTrue(TEXT("Cardinal exploration routes stay clear"),ARogueArena::IsPositionClear(P,48,F.Mode));
        }
        TestTrue(TEXT("The desert does not retain invisible Shores water"),ARogueArena::IsWaterPathClear({-5000,80,0},{5000,80,0},48,F.Mode));
    }
    FVector Pillar;bool FoundPillar=false;
    for(const auto& Pair:F.Arena->Chunks)
        for(const auto& Scenery:Pair.Value.Scenery)
            if(Scenery.Component.IsValid()&&Scenery.Component->ComponentHasTag(TEXT("DuneColumn")))
            {Pillar=Scenery.Foot;FoundPillar=true;break;}
    if(TestTrue(TEXT("Dunes provides visible solid pillars for boss cover"),FoundPillar))
    {
        TestFalse(TEXT("An intact pillar supplies real terrain cover"),ARogueArena::IsPositionClear(Pillar,20,F.Mode));
        TestEqual(TEXT("A captured column lane removes its pillar once"),F.Arena->BreakDunesColumnsAlongLine(Pillar-FVector(10,0,0),Pillar+FVector(10,0,0),4),1);
        TestTrue(TEXT("Broken cover leaves a walkable route"),ARogueArena::IsPositionClear(Pillar,20,F.Mode));
        // Include every loaded column so early placement reservations as well
        // as the final slot are exercised, independent of TMap iteration order.
        F.Arena->BreakDunesColumnsAlongLine({-5000,0,0},{5000,0,0},5000.f);
        const auto ScenerySnapshot=[&]()
        {
            TArray<FString> Snapshot;
            for(const auto& Pair:F.Arena->Chunks)
            {
                Snapshot.Add(FString::Printf(TEXT("Chunk:%d,%d:%u"),Pair.Key.X,Pair.Key.Y,Pair.Value.Signature));
                for(const auto& Scenery:Pair.Value.Scenery)
                    if(auto* Component=Scenery.Component.Get())
                        Snapshot.Add(FString::Printf(TEXT("%s|%s|%s|%s"),*Scenery.Foot.ToString(),*Scenery.Size.ToString(),
                            *Component->GetUVMin().ToString(),*Component->GetUVSize().ToString()));
            }
            Snapshot.Sort();return FString::Join(Snapshot,TEXT("\n"));
        };
        const FString SurvivingLayout=ScenerySnapshot();
        F.Visit({14,14});F.Visit({0,0});
        TestTrue(TEXT("Destroyed cover stays destroyed after streaming"),ARogueArena::IsPositionClear(Pillar,20,F.Mode));
        TestEqual(TEXT("Destroyed columns do not reroll surviving scenery or chunk signatures on reload"),ScenerySnapshot(),SurvivingLayout);
        F.Arena->SetSanctuary(true);F.Arena->SetSanctuary(false);
        TestFalse(TEXT("A fresh expedition restores its terrain cover"),ARogueArena::IsPositionClear(Pillar,20,F.Mode));
    }
    F.Arena->SetExpeditionMap(TEXT("ShoresOfStyx"));F.Arena->SetSanctuary(false);
    TestFalse(TEXT("Switching back restores the original map selection"),F.Arena->IsAshenDunesMap());
    ERogueWorldSite Kind;FVector Relative;
    TestTrue(TEXT("Shores retains its original starting reliquary"),F.Mode->Expedition->DescribeCurrentSite({0,0},Kind,Relative)&&Kind==ERogueWorldSite::Treasure);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesDiscoveriesTest,"ProjectRogue.Dunes.World.DiscoveryCostsVaultAndDurableRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesDiscoveriesTest::RunTest(const FString& Parameters)
{
    RogueDunesWorldTests::FWorld F;if(!TestTrue(TEXT("Isolated discovery world"),F.Initialize()))return false;
    auto* E=F.Mode->Expedition.Get();
    F.Visit({3,2});E->Interact();
    TestTrue(TEXT("The vault discloses its three-obelisk requirement"),E->GetChoices().Num()==1&&!E->GetChoices()[0].bAvailable);
    E->Choose(0);TestFalse(TEXT("A locked vault cannot activate"),E->HasActiveEncounter());E->Cancel();
    for(FIntPoint Key:{FIntPoint(1,2),FIntPoint(-2,1),FIntPoint(1,-2)})
    {
        F.Visit(Key);E->Interact();E->Choose(0);
        const int32 Restored=E->GetDunesObeliskCount();E->Choose(0);E->Interact();E->Choose(0);
        TestEqual(TEXT("Repeated callbacks cannot restore an obelisk twice"),E->GetDunesObeliskCount(),Restored);
    }
    TestTrue(TEXT("All three inscriptions unlock the vault"),E->IsDunesVaultUnlocked());
    F.Visit({0,2});F.Hero->Health=10;E->Interact();
    TestTrue(TEXT("Oracle sacrifices require more than 10 Life"),E->GetChoices().Num()==2&&!E->GetChoices()[0].bAvailable&&!E->GetChoices()[1].bAvailable);
    E->Choose(0);TestEqual(TEXT("An unaffordable offering does not consume Life"),F.Hero->Health,10.f);E->Cancel();
    F.Hero->Health=50;const float Capacity=F.Hero->Stats.MaxHealth;
    E->RefreshPresentation();E->Interact();E->Choose(0);
    TestEqual(TEXT("Oracle pays exactly 10 Life without healing"),F.Hero->Health,40.f);
    TestEqual(TEXT("Oracle grants the disclosed capacity"),F.Hero->Stats.MaxHealth,Capacity+10.f);
    E->Choose(0);TestEqual(TEXT("Oracle cannot charge twice"),F.Hero->Health,40.f);
    F.Visit({-1,-2});const float Pickup=F.Hero->Stats.PickupRadiusMultiplier;E->Interact();E->Choose(1);
    TestTrue(TEXT("Other Oracle gift grants pickup range"),FMath::IsNearlyEqual(F.Hero->Stats.PickupRadiusMultiplier,Pickup+.25f));
    TestEqual(TEXT("Second offering also costs exactly 10 Life"),F.Hero->Health,30.f);
    F.Visit({3,2});E->Interact();E->Choose(0);
    TestTrue(TEXT("Unlocked vault activates its guarded encounter"),E->HasActiveEncounter());
    TArray<ARogueEnemy*> Guards;
    for(ARogueEnemy* Enemy:F.Mode->Enemies)if(E->IsEncounterEnemy(Enemy))Guards.Add(Enemy);
    TestEqual(TEXT("Vault has five guards"),Guards.Num(),5);
    for(auto* Enemy:Guards)
    {
        TestTrue(TEXT("Vault guards belong to the new ordinary roster"),Enemy->Kind>=15&&Enemy->Kind<=19);
        for(int32 Hit=0;Hit<30&&!Enemy->bDead;++Hit)Enemy->TakeHit(1000000,false);
    }
    E->Tick(.1f);
    ERogueEncounterState State;
    TestTrue(TEXT("Real guard kills complete the vault"),E->GetEncounterState({3,2},State)&&State==ERogueEncounterState::Completed);
    TestEqual(TEXT("Vault creates one limited equipment reward"),E->GetPendingRewardCount(),1);
    const int64 Coins=F.Mode->Obols->GetOutstandingAmount();E->Choose(0);
    TestEqual(TEXT("Completion cannot pay twice"),F.Mode->Obols->GetOutstandingAmount(),Coins);
    F.Hero->SetActorLocation(F.Hero->GetActorLocation()+FVector(60000,0,0));F.Arena->RebaseIfNeeded();
    F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true);E->RefreshPresentation();
    TestEqual(TEXT("The uncollected reward survives unloading and rebasing"),E->GetPendingRewardCount(),1);
    F.Visit({3,2});E->Interact();TestFalse(TEXT("A completed reconstructed vault cannot reopen"),E->HasChoice());
    F.Visit({1,2});E->Interact();TestFalse(TEXT("Consumed obelisks survive rebasing"),E->HasChoice());
    E->Reset();F.Hero->RefreshStats();E->RefreshPresentation();
    TestEqual(TEXT("Run reset clears obelisk progress"),E->GetDunesObeliskCount(),0);
    TestEqual(TEXT("Run reset removes Oracle capacity"),F.Hero->Stats.MaxHealth,Capacity);
    TestEqual(TEXT("Run reset clears uncollected rewards"),E->GetPendingRewardCount(),0);
    return true;
}
#endif
