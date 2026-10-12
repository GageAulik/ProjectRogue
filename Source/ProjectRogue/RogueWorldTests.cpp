#if WITH_DEV_AUTOMATION_TESTS

#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueEncounterDirector.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RogueWorldInteraction.h"
#include "RoguePlayerController.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyTestFixture.h"
#include "RogueExperience.h"
#include "RogueShrineCatalog.h"
#include "RogueRunReport.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

namespace RogueWorldTests
{
/** A real authority world, without initializing a game-instance save subsystem or a viewport. */
struct FWorldFixture
{
    UWorld* World = nullptr;
    ARogueGameMode* Mode = nullptr;
    ARogueHero* Hero = nullptr;
    ARogueArena* Arena = nullptr;
    TArray<RogueLobbyTestFixture::FPlacedProp> LobbyProps;
    FString InitializationError;

    bool Initialize(bool bAllowAudio=false,bool bUseSavedLobby=false)
    {
        if (!GEngine) return false;
        const UWorld::InitializationValues Settings = UWorld::InitializationValues().AllowAudioPlayback(bAllowAudio)
            .RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false)
            .CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
        if (!World) return false;
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World);
        UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
        Context.OwningGameInstance = Instance;
        World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode = ARogueGameMode::StaticClass();
        if (!World->SetGameMode(FURL())) return false;
        Mode = World->GetAuthGameMode<ARogueGameMode>();
        if(bUseSavedLobby&&!RogueLobbyTestFixture::CloneSavedProps(World,LobbyProps,InitializationError))return false;
        Hero = World->SpawnActor<ARogueHero>();
        Arena = World->SpawnActor<ARogueArena>();
        if (!Mode || !Hero || !Arena) return false;
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        // BeginPlay resolves the actual authority mode for Hero/Arena. Assign an in-memory profile
        // afterwards: an uninitialized subsystem has no save slot and cannot read/write player saves.
        URogueProgression* Profile = NewObject<URogueProgression>(Instance);
        Profile->Equipped.Init(FGuid(), URogueProgression::GetEquipmentSlotCount());
        Profile->TalentRanks.Init(0, URogueProgression::GetTalents().Num());
        Mode->Progression = Profile;
        Mode->Hero = Hero;
        Mode->LootChance = 0.f;
        Hero->SetActorLocation(RogueLobbyLayout::Arrival());
        Hero->ResetForRun();
        return true;
    }

    ~FWorldFixture()
    {
        if (World)
        {
            // UE 5.8 EndPlay also begins teardown, routes actor/subsystem shutdown and clears BegunPlay.
            World->EndPlay(EEndPlayReason::Quit);
            World->DestroyWorld(false);
            if (GEngine) GEngine->DestroyWorldContext(World);
        }
    }
};

TArray<FString> GeometrySnapshot(const ARogueArena* Arena)
{
    TInlineComponentArray<UStaticMeshComponent*> Components;
    Arena->GetComponents(Components);
    TArray<FString> Result;
    for (const UStaticMeshComponent* Component : Components)
    {
        if (!IsValid(Component) || !Component->IsRegistered()) continue;
        FString Appearance = Component->GetStaticMesh() ? Component->GetStaticMesh()->GetPathName() : TEXT("No mesh");
        if (const URogueSpriteComponent* Sprite = Cast<URogueSpriteComponent>(Component))
            Appearance += TEXT("|") + Sprite->SpriteName.ToString() + TEXT("|") + Sprite->SpriteTint.ToString();
        if (const URogueGroundComponent* Ground = Cast<URogueGroundComponent>(Component))
            Appearance += FString::Printf(TEXT("|%s|%d|%.3f"), *Ground->GroundTint.ToString(), Ground->bTextured, Ground->Tiling);
        // Ignore allocation-dependent component names and material instance IDs. The visible asset,
        // tint and world transform define the terrain the player should find on returning.
        Result.Add(Appearance + TEXT("|") + Component->GetComponentTransform().ToString());
    }
    Result.Sort();
    return Result;
}

TArray<FVector> CollisionSnapshot(ARogueArena* Arena, const FVector& ChunkCorner, int32& ChangedQueries)
{
    TArray<FVector> Result;
    ChangedQueries = 0;
    // Sample several neighboring chunks: shrine-only chunks intentionally have no blockers.
    for (int32 X = 32 - ARogueArena::ChunkSize; X < ARogueArena::ChunkSize * 2; X += 64)
    {
        for (int32 Y = 32 - ARogueArena::ChunkSize; Y < ARogueArena::ChunkSize * 2; Y += 64)
        {
            const FVector To = ChunkCorner + FVector(X, Y, 0.f);
            const FVector Resolved = ARogueArena::ResolveMovement(To - FVector(20.f, 0.f, 0.f), To, 24.f, Arena);
            if (!Resolved.Equals(To, 0.01f)) ++ChangedQueries;
            Result.Add(Resolved);
        }
    }
    return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSanctuaryWorldTest, "ProjectRogue.World.SanctuaryInteractionsAndRunTransitions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueStreamedWorldTest, "ProjectRogue.World.StreamingDeterminismBoundsAndRebasing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueSanctuaryWorldTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture Fixture;
    const bool Initialized=Fixture.Initialize(false,true);
    if (!TestTrue(TEXT("Authority world begins play with saved lobby actors: ")+Fixture.InitializationError,Initialized)) return false;
    ARogueGameMode* Mode = Fixture.Mode;
    ARogueHero* Hero = Fixture.Hero;
    ARogueArena* Arena = Fixture.Arena;
    TestTrue(TEXT("The fixture uses Unreal's actual authority game mode"), Fixture.World->GetAuthGameMode() == Mode);
    TestTrue(TEXT("First arrival is a walkable sanctuary"), Mode->bInSanctuary && Arena->bSanctuary && Mode->Phase == ERoguePhase::Preparation && !Mode->bSanctuaryMenuOpen);
    TestTrue(TEXT("Preparation applies the fixed reference width and 16:9 lobby frame"),Hero->Camera->bConstrainAspectRatio&&
        FMath::IsNearlyEqual(Hero->Camera->AspectRatio,RogueLobbyLayout::CameraAspect,.001f)&&
        FMath::IsNearlyEqual(Hero->Camera->OrthoWidth,RogueLobbyLayout::CameraWidth,.01f));
    const auto CheckAuthoredScene=[&,this](const TCHAR* Stage,bool bVisible)
    {
        const FString Prefix=FString(Stage)+TEXT(": ");
        TestEqual(Prefix+TEXT("the saved scene supplies eleven runtime prop actors"),Fixture.LobbyProps.Num(),11);
        int32 Visuals=0;
        for(const auto& Entry:Fixture.LobbyProps)
        {
            auto* Prop=Entry.Actor.Get();
            if(!TestNotNull(Prefix+TEXT("saved prop remains alive"),Prop))continue;
            TestTrue(Prefix+TEXT("saved placement survives the gameplay lifecycle: ")+Prop->LayerId.ToString(),
                Prop->GetActorTransform().Equals(Entry.SavedTransform,.02));
            TestEqual(Prefix+TEXT("prop visibility follows sanctuary state: ")+Prop->LayerId.ToString(),!Prop->IsHidden(),bVisible);
            TestTrue(Prefix+TEXT("independently owned body stays registered with its authored material"),
                Prop->Body&&Prop->Body->GetOwner()==Prop&&Prop->Body->IsRegistered()&&Prop->Body->GetStaticMesh()&&Prop->Body->GetMaterial(0));
            ++Visuals;
            if(Prop->bGoldenLight)
            {
                TestTrue(Prefix+TEXT("Golden Light retains its separately registered ground ring"),
                    Prop->GoldenGround&&Prop->GoldenGround->IsRegistered()&&Prop->GoldenGround->GetMaterial(0));
                ++Visuals;
            }
        }
        TestEqual(Prefix+TEXT("the saved scene retains all twelve visual components"),Visuals,12);
    };
    CheckAuthoredScene(TEXT("Initial sanctuary"),true);
    int32 SupportFloors=0;
    TInlineComponentArray<UProceduralMeshComponent*> Geometry(Arena);
    for(auto* Component:Geometry)if(Component->ComponentHasTag(TEXT("SanctuaryFloor")))
    {
        ++SupportFloors;
        TestTrue(TEXT("Authored sanctuary has registered physical floor triangles"),
            Component->IsRegistered()&&Component->ContainsPhysicsTriMeshData(true)&&
            Component->GetCollisionEnabled()==ECollisionEnabled::QueryOnly);
    }
    TestEqual(TEXT("Authored scenery has one independent physical floor"),SupportFloors,1);
    const FVector SafeBoundary = ARogueArena::ResolveMovement(FVector::ZeroVector, FVector(9000.f, -9000.f, 0.f), 24.f, Hero);
    TestTrue(TEXT("Sanctuary keeps the full hero on its authored finite floor"),ARogueArena::IsPositionClear(SafeBoundary,24.f,Hero));
    TestFalse(TEXT("The finite lobby cannot reach a requested point in the void"),SafeBoundary.Equals(FVector(9000.f,-9000.f,0.f),.01f));
    const float InitialHealth = Hero->Health;
    const float InitialStamina = Hero->Stamina;
    Hero->ReceiveDamage(1000.f);
    Hero->TryDodge();
    TestEqual(TEXT("The sanctuary cannot damage the hero"), Hero->Health, InitialHealth);
    TestEqual(TEXT("Combat dodge cannot consume stamina in the sanctuary"), Hero->Stamina, InitialStamina);
    const FVector BeforeWalk = Hero->GetActorLocation();
    Hero->SetMoveInput(FVector2D(1.f, 0.f));
    Hero->Tick(0.04f);
    TestTrue(TEXT("Movement works before starting a run"), Hero->GetActorLocation().X > BeforeWalk.X);
    Mode->Tick(0.1f);
    TestEqual(TEXT("Walking around the sanctuary does not advance run time"), Mode->RunTime, 0.f);
    TestEqual(TEXT("No enemy waves spawn in preparation"), Mode->Enemies.Num(), 0);

    Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));Mode->Tick(0.f);
    TestFalse(TEXT("Walking up to the central keystone cannot open Destinations"),Mode->bSanctuaryMenuOpen);
    Mode->InteractSanctuary();
    TestTrue(TEXT("Deliberate keystone interaction opens Destinations while preparation remains active"),
        Mode->bSanctuaryMenuOpen&&Mode->IsPoolDestinationSession()&&Mode->Phase==ERoguePhase::Preparation);
    Mode->CloseSanctuaryMenu();Mode->Tick(0.f);
    TestFalse(TEXT("Cancelling beside the keystone cannot reopen the menu"),Mode->bSanctuaryMenuOpen);
    for (int32 Index = 1; Index < RogueLobbyLayout::StationCount; ++Index)
    {
        Hero->SetActorLocation(RogueLobbyLayout::StationApproach(Index));
        Mode->Tick(0.f);
        TestEqual(FString::Printf(TEXT("Station %d receives nearby interaction focus"), Index), Mode->SanctuaryFocus, Index);
        FRogueInteractionPrompt Prompt;
        TestTrue(TEXT("The compact interaction prompt states the current action"),Mode->GetFocusedInteraction(Prompt)&&Mode->GetSanctuaryPrompt().Contains(Prompt.Action));
        Mode->InteractSanctuary();
        TestTrue(TEXT("Interacting opens the station menu"), Mode->bSanctuaryMenuOpen);
        const FVector BeforeMenuWalk = Hero->GetActorLocation();
        Hero->SetMoveInput(FVector2D(1.f, 0.f));
        Hero->Tick(0.1f);
        TestTrue(TEXT("Open menus prevent the hero from walking away"), Hero->GetActorLocation().Equals(BeforeMenuWalk));
        Mode->CloseSanctuaryMenu();
        TestFalse(TEXT("Closing a station returns control to the courtyard"), Mode->bSanctuaryMenuOpen);
    }
    Hero->SetActorLocation(RogueLobbyLayout::ToWorld(5000,5000));
    Mode->Tick(0.f);
    Mode->InteractSanctuary();
    TestEqual(TEXT("Standing away from stations clears focus"), Mode->SanctuaryFocus, -1);
    TestFalse(TEXT("Interacting in empty space does not open a station"), Mode->bSanctuaryMenuOpen);

    Mode->StartRun();
    TestTrue(TEXT("Embarking switches both gameplay and terrain to a run"), Mode->Phase == ERoguePhase::Playing && !Mode->bInSanctuary && !Arena->bSanctuary);
    CheckAuthoredScene(TEXT("During expedition"),false);
    TestTrue(TEXT("Embarking restores the independent expedition aspect and preference-derived width"),!Hero->Camera->bConstrainAspectRatio&&
        FMath::IsNearlyEqual(Hero->Camera->OrthoWidth,RogueWorldProjection::CameraWidthFromPreference(1030.f),.01f));
    Arena->RefreshStreaming(Hero->GetActorLocation(), true);
    TestEqual(TEXT("The initial run fully loads a five-by-five terrain window"), Arena->GetActiveChunkCount(), 25);
    Hero->Stats.ExperienceMultiplier = 1.2f;
    Mode->ExperienceForNext = 1000;
    for (int32 Index = 0; Index < 5; ++Index) Mode->AddExperience(1);
    TestEqual(TEXT("Reduced XP and fractional bonuses accumulate across individual pickups"), Mode->Experience, int64(4));

    Hero->SetActorLocation(FVector(26000,27000,0));
    Arena->RefreshStreaming(Hero->GetActorLocation(),true);
    const int32 BeforeRebase=Arena->RebaseCount;
    Arena->RebaseIfNeeded();
    TestTrue(TEXT("The authored-scene fixture exercises an actual expedition origin rebase"),Arena->RebaseCount>BeforeRebase);
    CheckAuthoredScene(TEXT("After expedition origin rebase"),false);

    const FVector EnemyPosition(180.f, 0.f, 0.f);
    ARogueEnemy* Enemy = Mode->SpawnEnemy(0, &EnemyPosition);
    ARogueProjectile* Projectile = Fixture.World->SpawnActor<ARogueProjectile>();
    ARoguePickup* Pickup = Fixture.World->SpawnActor<ARoguePickup>();
    Mode->EndRun(false);
    Mode->ReturnToPreparation();
    TestTrue(TEXT("Finishing a run restores the sanctuary state"), Mode->bInSanctuary && Arena->bSanctuary && Mode->Phase == ERoguePhase::Preparation);
    CheckAuthoredScene(TEXT("Returned sanctuary"),true);
    TestTrue(TEXT("Normal return restores the authored 16:9 lobby frame without changing expedition preferences"),Hero->Camera->bConstrainAspectRatio&&
        FMath::IsNearlyEqual(Hero->Camera->AspectRatio,RogueLobbyLayout::CameraAspect,.001f)&&
        FMath::IsNearlyEqual(Hero->Camera->OrthoWidth,RogueLobbyLayout::CameraWidth,.01f));
    TestTrue(TEXT("The hero returns to the courtyard arrival point"), Hero->GetActorLocation().Equals(RogueLobbyLayout::Arrival()));
    TestEqual(TEXT("Returning clears streamed run chunks"), Arena->GetActiveChunkCount(), 0);
    TestTrue(TEXT("Returning destroys combat actors"), Enemy->IsActorBeingDestroyed() && Projectile->IsActorBeingDestroyed() && Pickup->IsActorBeingDestroyed());
    TestEqual(TEXT("Returning empties the enemy registry"), Mode->Enemies.Num(), 0);
    Mode->StartRun();
    Mode->AddExperience(1);
    TestEqual(TEXT("The next run starts without accumulated experience, fractions or an unsaved multiplier"), Mode->Experience, int64(0));
    return true;
}

bool FRogueStreamedWorldTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture Fixture;
    if (!TestTrue(TEXT("Authority world for terrain verification"), Fixture.Initialize())) return false;
    ARogueGameMode* Mode = Fixture.Mode;
    ARogueHero* Hero = Fixture.Hero;
    ARogueArena* Arena = Fixture.Arena;
    Mode->StartRun();
    Arena->RefreshStreaming(FVector::ZeroVector, true);
    TestTrue(TEXT("Positions on both sides of the origin share the centered starting chunk"), Arena->GetLogicalChunk(FVector(-1.f, -1.f, 0.f)) == FIntPoint::ZeroValue);
    TestTrue(TEXT("The positive edge of the starting chunk enters its neighbor"), Arena->GetLogicalChunk(FVector(768.f, 768.f, 0.f)) == FIntPoint(1, 1));
    TestTrue(TEXT("The negative edge of the starting chunk stays inside it"), Arena->GetLogicalChunk(FVector(-768.f, -768.f, 0.f)) == FIntPoint::ZeroValue);
    TestTrue(TEXT("Crossing below the negative edge enters negative coordinates"), Arena->GetLogicalChunk(FVector(-769.f, -769.f, 0.f)) == FIntPoint(-1, -1));
    const uint32 Seed = ARogueArena::ChunkSeed(FIntPoint(-13, 21), 714);
    TestEqual(TEXT("A logical coordinate produces the same seed repeatedly"), ARogueArena::ChunkSeed(FIntPoint(-13, 21), 714), Seed);
    TestTrue(TEXT("Changing the world seed changes generation for that coordinate"), ARogueArena::ChunkSeed(FIntPoint(-13, 21), 715) != Seed);

    const FVector VisitCenter(4.f * ARogueArena::ChunkSize, -5.f * ARogueArena::ChunkSize, 0.f);
    const FVector VisitCorner = VisitCenter - FVector(768.f, 768.f, 0.f);
    Arena->RefreshStreaming(VisitCenter, true);
    const TArray<FString> OriginalGeometry = RogueWorldTests::GeometrySnapshot(Arena);
    int32 OriginalBlockedQueries = 0;
    const TArray<FVector> OriginalCollision = RogueWorldTests::CollisionSnapshot(Arena, VisitCorner, OriginalBlockedQueries);
    TestTrue(TEXT("The original visit contains actual renderable terrain"), OriginalGeometry.Num() > 100);
    TestTrue(TEXT("Movement probes encounter real generated column blockers"), OriginalBlockedQueries > 0);

    int32 MaximumPieces = 0;
    int32 MaximumRegisteredComponents = 0;
    for (int32 Jump = 0; Jump < 100; ++Jump)
    {
        const float Sign = Jump % 2 == 0 ? 1.f : -1.f;
        const FVector Position(Sign * (Jump + 10) * ARogueArena::ChunkSize + 321.f,
            ((Jump % 7) - 3) * 5.f * ARogueArena::ChunkSize + 123.f, 0.f);
        Arena->RefreshStreaming(Position, true);
        TestEqual(TEXT("Every completed stream keeps exactly 25 active chunks"), Arena->GetActiveChunkCount(), 25);
        MaximumPieces = FMath::Max(MaximumPieces, Arena->GetActivePieceCount());
        MaximumRegisteredComponents = FMath::Max(MaximumRegisteredComponents, RogueWorldTests::GeometrySnapshot(Arena).Num());
    }
    TestTrue(TEXT("One hundred distant jumps keep active terrain below 1200 pieces"), MaximumPieces < 1200);
    TestTrue(TEXT("Unloaded chunks do not leave registered render components behind"), MaximumRegisteredComponents < 1200);
    AddInfo(FString::Printf(TEXT("100 stream jumps: max active pieces=%d, max registered meshes=%d"), MaximumPieces, MaximumRegisteredComponents));
    Arena->RefreshStreaming(VisitCenter, true);
    const TArray<FString> ReturnedGeometry = RogueWorldTests::GeometrySnapshot(Arena);
    TestTrue(TEXT("Returning to unloaded chunks reproduces the same geometry and appearance"), OriginalGeometry == ReturnedGeometry);
    int32 ReturnedBlockedQueries = 0;
    const TArray<FVector> ReturnedCollision = RogueWorldTests::CollisionSnapshot(Arena, VisitCorner, ReturnedBlockedQueries);
    TestEqual(TEXT("Returning reproduces the same number of blocked movement probes"), ReturnedBlockedQueries, OriginalBlockedQueries);
    bool bSameCollision = OriginalCollision.Num() == ReturnedCollision.Num();
    for (int32 Index = 0; bSameCollision && Index < OriginalCollision.Num(); ++Index)
        bSameCollision = OriginalCollision[Index].Equals(ReturnedCollision[Index], 0.001f);
    TestTrue(TEXT("Returning reproduces each movement response, independent of load order"), bSameCollision);

    const FVector FarPosition(14000.f, -13000.f, 0.f);
    Arena->RefreshStreaming(FarPosition, true);
    const FVector ResolvedFar = ARogueArena::ResolveMovement(FarPosition - FVector(20.f, 0.f, 0.f), FarPosition, 24.f, Hero);
    TestTrue(TEXT("Run movement remains available far beyond the original arena boundaries"), ResolvedFar.X > 10000.f && ResolvedFar.Y < -10000.f && FVector::DistSquared2D(ResolvedFar, FarPosition) < FMath::Square(250.f));

    Hero->SetActorLocation(FVector(26000.f, 27000.f, 0.f));
    Arena->RefreshStreaming(Hero->GetActorLocation(), true);
    const FIntPoint LogicalBeforeRebase = Arena->GetLogicalChunk(Hero->GetActorLocation());
    const FVector EnemyPosition = Hero->GetActorLocation() + FVector(150.f, -120.f, 0.f);
    Mode->RunTime=FMath::Max(Mode->RunTime,RogueEncounterDirector::SkeletonArcherUnlockTime);
    ARogueEnemy* Enemy = Mode->SpawnEnemy(7, &EnemyPosition);
    if (!TestNotNull(TEXT("Enemy for the rebasing check"), Enemy)) return false;
    Enemy->TelegraphRemaining = 1.f;
    Enemy->TelegraphTarget = Hero->GetActorLocation() + FVector(-30.f, 80.f, 0.f);
    const FVector EnemySeparation = Enemy->GetActorLocation() - Hero->GetActorLocation();
    const FVector AimSeparation = Enemy->TelegraphTarget - Hero->GetActorLocation();
    const int32 PreviousRebases = Arena->RebaseCount;
    Arena->RebaseIfNeeded();
    TestTrue(TEXT("Crossing the local precision threshold triggers an origin rebase"), Arena->RebaseCount > PreviousRebases);
    TestTrue(TEXT("Rebasing preserves the hero's logical terrain coordinate"), Arena->GetLogicalChunk(Hero->GetActorLocation()) == LogicalBeforeRebase);
    TestTrue(TEXT("Rebasing brings the hero back near the local origin"), FMath::Abs(Hero->GetActorLocation().X) < 4096.f && FMath::Abs(Hero->GetActorLocation().Y) < 4096.f);
    TestTrue(TEXT("Rebasing preserves relative enemy positions"), (Enemy->GetActorLocation() - Hero->GetActorLocation()).Equals(EnemySeparation, 0.01f));
    TestTrue(TEXT("Rebasing preserves an attack's locked aim relative to the hero"), (Enemy->TelegraphTarget - Hero->GetActorLocation()).Equals(AimSeparation, 0.01f));
    TestEqual(TEXT("Rebasing preserves the active terrain window"), Arena->GetActiveChunkCount(), 25);
    Mode->EndRun(false);
    Mode->ReturnToPreparation();
    TestTrue(TEXT("Returning from distant terrain resets the logical origin"), Arena->LogicalOrigin == FIntPoint::ZeroValue);
    TestTrue(TEXT("Returning from distant terrain restores the courtyard arrival position"), Hero->GetActorLocation().Equals(RogueLobbyLayout::Arrival()));
    TestTrue(TEXT("Returning from distant terrain clears the active attacker"), Enemy->IsActorBeingDestroyed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMagnetWorldTest, "ProjectRogue.World.MagnetLedgerTravelPauseAndHearts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueMagnetWorldTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!TestTrue(TEXT("World for pickup lifecycle"),F.Initialize(true))) return false;
    F.Mode->StartRun();
    auto* Ledger=F.Mode->Expedition.Get();
    F.Mode->MaximumExperiencePickups=32;
    for(int32 I=0;I<32;++I) Ledger->SpawnExperience(FVector(1000,I*5,0),1);
    Ledger->RefreshPresentation();
    const int64 NearId=Ledger->SpawnExperience(F.Hero->GetActorLocation(),1);
    Ledger->RefreshPresentation();
    bool NearVisible=false;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It)
        NearVisible|=!It->IsActorBeingDestroyed() && It->ExperienceRecordId==NearId;
    TestTrue(TEXT("A full visual pool immediately makes room for a new nearby shard"),NearVisible);
    TestEqual(TEXT("Excess reachable idle crystals consolidate to the normal field size"),Ledger->GetExperienceRecordCount(),32);
    TestEqual(TEXT("Replacing an idle visual retains every raw XP reward"),Ledger->GetOutstandingExperience(),int64(33));
    TestEqual(TEXT("Replacing an idle visual preserves the actor cap"),Ledger->GetActiveShardCount(),32);
    Ledger->Reset();
    int64 Expected=0;
    for(int32 I=0;I<500;++I)
    {
        const int32 Value=RogueExperience::GetTiers()[I%RogueExperience::TierCount].Amount; Expected+=Value;
        Ledger->SpawnExperience(FVector(I<30?500:120000+I*40,200,0),Value);
    }
    Ledger->RefreshPresentation();
    const int32 CrystalsAfterConsolidation=Ledger->GetExperienceRecordCount();
    TestEqual(TEXT("A below-cap local field and unproven unloaded terrain retain separate records"),CrystalsAfterConsolidation,500);
    TestEqual(TEXT("Remote overflow cannot shrink the thirty local crystals"),Ledger->GetActiveShardCount(),30);
    TestEqual(TEXT("Recorded XP includes remote drops"),Ledger->GetOutstandingExperience(),Expected);
    TestTrue(TEXT("Only nearby shards need an actor"),Ledger->GetActiveShardCount()>0 && Ledger->GetActiveShardCount()<=32);
    F.Hero->SetActorLocation(FVector(26000,27000,0));
    F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true);
    F.Arena->RebaseIfNeeded();
    Ledger->RefreshPresentation();
    TestEqual(TEXT("Walking away virtualizes old shards without deleting XP"),Ledger->GetActiveShardCount(),0);
    TestEqual(TEXT("Origin rebasing preserves all outstanding XP"),Ledger->GetOutstandingExperience(),Expected);
    const int32 CrystalsBeforeMagnet=Ledger->GetExperienceRecordCount();
    TestEqual(TEXT("Magnet claims every existing crystal, including unloaded terrain"),Ledger->ActivateMagnet(),CrystalsBeforeMagnet);
    TestEqual(TEXT("A second magnet does not duplicate claimed shards"),Ledger->ActivateMagnet(),0);
    Ledger->SpawnExperience(FVector(900000,0,0),7);
    Ledger->RefreshPresentation();
    TestEqual(TEXT("Magnet does not award XP before physical arrivals"),F.Mode->Experience,int64(0));
    TestTrue(TEXT("Magnet flights obey the active actor cap"),Ledger->GetActiveShardCount()<=32);
    ARoguePickup* Flight=nullptr;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It) if(It->IsGloballyAttracted()&&!It->IsActorBeingDestroyed()){Flight=*It;break;}
    if(!TestNotNull(TEXT("A magnetized shard enters from offscreen"),Flight)) return false;
    TestEqual(TEXT("A materialized crystal preserves its ledger value's tier"),Flight->ExperienceTier,RogueExperience::TierIndexForAmount(Flight->ExperienceAmount));
    const uint64 XPNotesBefore=FRogueAudio::GetXPDiagnostics(F.Mode).RequestedEvents;
    const FVector BeforePause=Flight->GetActorLocation();
    F.Mode->TogglePause(); Flight->Tick(1.f); Ledger->Tick(1.f);
    TestTrue(TEXT("Pause freezes shard flight"),Flight->GetActorLocation().Equals(BeforePause));
    TestFalse(TEXT("Pause prevents collecting XP"),Flight->TryCollect());
    F.Mode->TogglePause();
    int64 AwardedRunXP=0; int32 LastLevel=F.Mode->Level;
    bool SawLevelPause=false; int32 Peak=0;
    for(int32 Frame=0;Frame<3600 && Ledger->GetMagnetPendingCount()>0;++Frame)
    {
        if(F.Mode->Phase==ERoguePhase::ChoosingBoon)
        {
            SawLevelPause=true;
            const int64 Count=Ledger->GetCollectedShardCount();
            Ledger->Tick(.1f);
            TestEqual(TEXT("Level choices pause the XP stream"),Ledger->GetCollectedShardCount(),Count);
            F.Mode->ChooseBoon(0);
            // This test measures reduced run XP, independent of randomly offered XP boons.
            F.Hero->Stats.ExperienceMultiplier=1.f;
        }
        Ledger->Tick(1.f/60);
        TArray<ARoguePickup*> Pickups;
        for(TActorIterator<ARoguePickup> It(F.World);It;++It) if(!It->IsActorBeingDestroyed()) Pickups.Add(*It);
        for(ARoguePickup* P:Pickups) P->Tick(1.f/60);
        while(LastLevel<F.Mode->Level) { AwardedRunXP+=LastLevel==1?6:6+LastLevel*2; ++LastLevel; }
        Peak=FMath::Max(Peak,Ledger->GetActiveShardCount());
    }
    TestTrue(TEXT("A mass collection safely opens and resumes level choices"),SawLevelPause);
    TestEqual(TEXT("Every claimed shard arrives exactly once"),Ledger->GetCollectedShardCount(),int64(500));
    TestEqual(TEXT("Every actual crystal arrival requests one pickup note, including combined crystals"),FRogueAudio::GetXPDiagnostics(F.Mode).RequestedEvents-XPNotesBefore,uint64(CrystalsBeforeMagnet));
    TestEqual(TEXT("All magnet flights finish"),Ledger->GetMagnetPendingCount(),0);
    TestEqual(TEXT("Future XP is left on the map"),Ledger->GetOutstandingExperience(),int64(7));
    TestEqual(TEXT("Collected run XP is reduced once and conserved across levels"),AwardedRunXP+F.Mode->Experience,Expected*3/4);
    TestTrue(TEXT("500 flights never exceed 32 simultaneous actors"),Peak<=32);
    while(F.Mode->Phase==ERoguePhase::ChoosingBoon) F.Mode->ChooseBoon(0);
    ARoguePickup* Heart=F.World->SpawnActor<ARoguePickup>(); Heart->InitializeHeart();
    TestEqual(TEXT("Ordinary hearts use the reduced fifteen-percent default"),Heart->HealingFraction,.15f);
    F.Hero->Health=F.Hero->Stats.MaxHealth;
    TestFalse(TEXT("Full health leaves hearts available"),Heart->TryCollect());
    F.Hero->Health=F.Hero->Stats.MaxHealth*.9f;
    TestTrue(TEXT("An injured hero can collect a heart"),Heart->TryCollect());
    TestEqual(TEXT("Healing cannot exceed maximum health"),F.Hero->Health,F.Hero->Stats.MaxHealth);
    TestFalse(TEXT("A claimed heart cannot heal twice"),Heart->TryCollect());
    ARoguePickup* SecondHeart=F.World->SpawnActor<ARoguePickup>(); SecondHeart->InitializeHeart();
    F.Hero->Health=F.Hero->Stats.MaxHealth*.25f;
    const float ExpectedHeartHealth=FMath::Min(F.Hero->Stats.MaxHealth,
        F.Hero->Health+F.Hero->Stats.MaxHealth*.15f*F.Hero->Stats.HealthPickupMultiplier);
    TestTrue(TEXT("A default heart still heals through its real collection path"),SecondHeart->TryCollect());
    TestTrue(TEXT("Heart healing uses only its configured pickup multiplier, without recurrent-heal tuning"),FMath::IsNearlyEqual(F.Hero->Health,ExpectedHeartHealth,.001f));
    F.Mode->EndRun(false); F.Mode->ReturnToPreparation();
    TestEqual(TEXT("The next expedition cannot inherit uncollected XP"),Ledger->GetExperienceRecordCount(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWorldOfferTest, "ProjectRogue.World.OffersCostsPersistenceAndReset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueWorldOfferTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!TestTrue(TEXT("World for site interactions"),F.Initialize())) return false;
    F.Mode->StartRun(); auto* Ledger=F.Mode->Expedition.Get();
    F.Mode->ChestGearChance=0;
    auto Visit=[&](FIntPoint Key)
    {
        ERogueWorldSite Kind; FVector Local; URogueExpedition::DescribeSite(Key,Kind,Local);
        F.Hero->SetActorLocation(FVector(Key.X*1536,Key.Y*1536,0)+Local);
        F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true); Ledger->RefreshPresentation();
        F.Mode->InteractWorld();
    };
    Visit(FIntPoint::ZeroValue);
    TestTrue(TEXT("Chest opens a disclosed reward choice"),F.Mode->HasRunInteractionChoice() && F.Mode->GetRunInteractionChoices().Num()==1);
    const FVector Before=F.Hero->GetActorLocation(); const float Time=F.Mode->RunTime;
    F.Hero->SetMoveInput(FVector2D(1,0)); F.Hero->Tick(.5f); F.Mode->Tick(.5f);
    TestTrue(TEXT("Offer pauses hero movement and run time"),Before.Equals(F.Hero->GetActorLocation()) && Time==F.Mode->RunTime);
    F.Mode->CancelWorldInteraction();
    TestEqual(TEXT("Leaving an offer does not consume it"),Ledger->GetUsedSiteCount(),0);
    F.Mode->InteractWorld(); F.Mode->ChooseWorldInteraction(0);
    const int64 Obols=F.Mode->Obols->GetOutstandingAmount();
    TestTrue(TEXT("Chest drops currency and six individual shards without crediting uncollected coins"),Obols>0 && F.Mode->RunObols==0 && Ledger->GetExperienceRecordCount()==6);
    F.Mode->ChooseWorldInteraction(0);
    TestEqual(TEXT("Repeated choice cannot duplicate ground currency"),F.Mode->Obols->GetOutstandingAmount(),Obols);
    F.Hero->SetActorLocation(FVector(-18000,-18000,0)); F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true); Ledger->RefreshPresentation();
    Visit(FIntPoint::ZeroValue);
    TestFalse(TEXT("Consumed chest stays consumed after unloading and revisiting"),F.Mode->HasRunInteractionChoice());
    Visit(FIntPoint(1,0));
    TestEqual(TEXT("Divine shrine offers three distinct blessings"),F.Mode->GetRunInteractionChoices().Num(),3);
    F.Mode->CancelWorldInteraction();
    ARogueWorldInteractable* RemovedShrine=nullptr;
    for(TActorIterator<ARogueWorldInteractable> It(F.World);It;++It)
        if(It->SiteId==FIntPoint(1,0)&&!It->IsActorBeingDestroyed()) {RemovedShrine=*It;break;}
    if(!TestNotNull(TEXT("Fresh shrine has a body actor"),RemovedShrine)) return false;
    TestTrue(TEXT("Fresh shrine is visibly rendered before interaction"),RemovedShrine->HasVisibleBody());
    RemovedShrine->Destroy();Ledger->RefreshPresentation();
    ARogueWorldInteractable* RebuiltShrine=nullptr;
    for(TActorIterator<ARogueWorldInteractable> It(F.World);It;++It)
        if(It->SiteId==FIntPoint(1,0)&&!It->IsActorBeingDestroyed()) {RebuiltShrine=*It;break;}
    TestTrue(TEXT("A destroyed streamed shrine is reconstructed immediately with a visible body"),RebuiltShrine&&RebuiltShrine!=RemovedShrine&&RebuiltShrine->HasVisibleBody());
    F.Mode->InteractWorld();
    TestEqual(TEXT("Reconstructed shrine still offers its unclaimed blessings"),F.Mode->GetRunInteractionChoices().Num(),3);
    const float Damage=F.Hero->Stats.Damage;
    F.Mode->ChooseWorldInteraction(0);
    TestTrue(TEXT("Ares applies the stated damage increase"),FMath::IsNearlyEqual(F.Hero->Stats.Damage,Damage*1.2f));
    TestTrue(TEXT("Used shrine stays visibly present and loses its interaction focus"),RebuiltShrine&&RebuiltShrine->HasVisibleBody()&&RebuiltShrine->bConsumed&&!RebuiltShrine->IsInteractionFocused());
    F.Hero->SetActorLocation(FVector(-18000,-18000,0));F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true);Ledger->RefreshPresentation();
    Visit(FIntPoint(1,0));
    TestFalse(TEXT("Used shrine stays used after terrain unload and revisit"),F.Mode->HasRunInteractionChoice());
    bool ReturnedShrineVisible=false;
    for(TActorIterator<ARogueWorldInteractable> It(F.World);It;++It)
        if(It->SiteId==FIntPoint(1,0)&&!It->IsActorBeingDestroyed()) ReturnedShrineVisible=It->bConsumed&&It->HasVisibleBody();
    TestTrue(TEXT("Revisited consumed shrine retains its recognizable body"),ReturnedShrineVisible);
    F.Mode->TogglePause(); Ledger->Tick(100);
    TestFalse(TEXT("Paused time does not expire a blessing"),Ledger->GetBlessingText().IsEmpty());
    F.Mode->TogglePause(); Ledger->Tick(61);
    TestTrue(TEXT("Blessing expires and restores stats"),FMath::IsNearlyEqual(F.Hero->Stats.Damage,Damage));
    Visit(FIntPoint(0,1));
    F.Hero->Health=1;
    TestFalse(TEXT("Blood oath is unavailable when its cost would kill the hero"),F.Mode->GetRunInteractionChoices()[0].bAvailable);
    F.Mode->ChooseWorldInteraction(0);
    TestEqual(TEXT("Unavailable choice never charges health"),F.Hero->Health,1.f);
    F.Hero->Health=F.Hero->Stats.MaxHealth;
    const float Health=F.Hero->Health; const int32 EnemyCount=F.Mode->Enemies.Num();
    F.Mode->ChooseWorldInteraction(0);
    TestEqual(TEXT("Blood oath charges exactly 10 current Life"),F.Hero->Health,Health-10.f);
    TestEqual(TEXT("Blood oath summons five attackers"),F.Mode->Enemies.Num(),EnemyCount+5);
    bool FoundReward=false;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It) if(It->Kind==ERoguePickupKind::Equipment) FoundReward|=It->Item.Rarity!=ERogueRarity::Common;
    TestTrue(TEXT("Blood oath's generated equipment meets the promised rarity"),FoundReward);
    F.Mode->EndRun(false); F.Mode->ReturnToPreparation(); F.Mode->StartRun();
    TestEqual(TEXT("New run resets consumed site records"),Ledger->GetUsedSiteCount(),0);
    Visit(FIntPoint::ZeroValue);
    TestTrue(TEXT("New expedition can open the starting chest again"),F.Mode->HasRunInteractionChoice());
    F.Mode->CancelWorldInteraction();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTargetExperienceTest,"ProjectRogue.World.TargetedFinalCrystalCollection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueTargetExperienceTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!F.Initialize(true)) return false;
    F.Mode->StartRun();F.Mode->ExperienceForNext=1000;F.Hero->Stats.ExperienceMultiplier=1.f;
    auto* Ledger=F.Mode->Expedition.Get();
    const int64 Ordinary=Ledger->SpawnExperience(FVector(18000,0,0),1);
    const int64 Final=Ledger->SpawnExperience(FVector(19000,0,0),75);
    TestFalse(TEXT("Unknown crystal IDs cannot attract a reward"),Ledger->AttractExperience(Final+100));
    TestTrue(TEXT("A final crystal can be attracted without a global magnet"),Ledger->AttractExperience(Final));
    TestTrue(TEXT("Repeated targeting is idempotent"),Ledger->AttractExperience(Final));
    TestEqual(TEXT("Only the requested crystal is marked for flight"),Ledger->GetMagnetPendingCount(),1);
    TestEqual(TEXT("Targeting is not immediate XP credit"),F.Mode->Experience,int64(0));
    const uint64 AudioBefore=FRogueAudio::GetXPDiagnostics(F.Mode).RequestedEvents;
    for(int32 Frame=0;Frame<180&&Ledger->IsExperiencePending(Final);++Frame)
    {
        Ledger->Tick(1.f/60);
        TArray<ARoguePickup*> Pickups;
        for(TActorIterator<ARoguePickup> It(F.World);It;++It) if(!It->IsActorBeingDestroyed()) Pickups.Add(*It);
        for(ARoguePickup* Pickup:Pickups) Pickup->Tick(1.f/60);
    }
    TestFalse(TEXT("Final crystal is removed exactly once after its physical arrival"),Ledger->IsExperiencePending(Final));
    TestTrue(TEXT("Unrelated distant XP is not swept into final collection"),Ledger->IsExperiencePending(Ordinary));
    TestEqual(TEXT("A top-tier crystal credits 75 percent of its value and retains the fraction"),F.Mode->Experience,int64(56));
    TestEqual(TEXT("One high-value final crystal produces one pickup note"),FRogueAudio::GetXPDiagnostics(F.Mode).RequestedEvents-AudioBefore,uint64(1));
    TestFalse(TEXT("A collected crystal cannot be paid twice"),Ledger->CollectExperience(Final));
    TestEqual(TEXT("Exactly one ordinary XP remains in the ledger"),Ledger->GetOutstandingExperience(),int64(1));
    TestTrue(TEXT("The remaining ordinary crystal can still be collected"),Ledger->CollectExperience(Ordinary));
    TestEqual(TEXT("The final crystal's quarter-point combines with the next ordinary pickup"),F.Mode->Experience,int64(57));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDropFrequencyTest, "ProjectRogue.World.RareGearAndConsumableDrops", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueDropFrequencyTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!TestTrue(TEXT("World for drop distribution"),F.Initialize())) return false;
    F.Mode->StartRun(); F.Mode->LootChance=GetDefault<ARogueGameMode>()->LootChance;
    F.Mode->RunRandom.Initialize(917326);
    // Exercise EnemyDefeated and the real pickup actors, rather than drawing
    // directly from the chance helper. Larger samples distinguish scarcity from
    // both disabled drops and the previous rates. This fixed-seed sample expects
    // 37.5 ordinary gear and 135 elite gear; four-sigma ranges are 12–63
    // and 89–181, well below the old expectations of 250 and 900. XP stays in
    // the logical ledger without world ticks; the fixture destroys every drop.
    constexpr int32 OrdinaryKills=20000;
    constexpr int32 EliteKills=2000;
    const FVector Far(150000,0,0); ARogueEnemy* Enemy=F.Mode->SpawnEnemy(0,&Far);
    if(!TestNotNull(TEXT("Ordinary enemy for real drop callbacks"),Enemy))return false;
    for(int32 Kill=0;Kill<OrdinaryKills;++Kill) F.Mode->EnemyDefeated(Enemy);
    int32 Gear=0,Hearts=0,Magnets=0;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It)
    { Gear+=It->Kind==ERoguePickupKind::Equipment; Hearts+=It->Kind==ERoguePickupKind::Heart; Magnets+=It->Kind==ERoguePickupKind::Magnet; }
    const auto InBinomialBounds=[](int32 Count,int32 Trials,double Chance)
    {
        const double Mean=double(Trials)*Chance;
        const double Margin=4.0*FMath::Sqrt(Mean*(1.0-Chance))+1.0;
        return Count>0 && Count>=FMath::FloorToInt(FMath::Max(0.0,Mean-Margin)) && Count<=FMath::CeilToInt(Mean+Margin);
    };
    // These design targets deliberately do not read the production constants:
    // accidentally reverting a default must fail even if its helper agrees.
    TestTrue(TEXT("Regular enemy gear follows the 0.1875 percent scarcity target within four standard deviations"),InBinomialBounds(Gear,OrdinaryKills,.001875));
    TestTrue(TEXT("Hearts follow the equalized 0.07 percent target within four standard deviations"),InBinomialBounds(Hearts,OrdinaryKills,.0007));
    TestTrue(TEXT("Magnets follow the equalized 0.07 percent target within four standard deviations"),InBinomialBounds(Magnets,OrdinaryKills,.0007));
    TestEqual(TEXT("Scarcity preserves the existing 15 percent Maximum Life heart restoration"),GetDefault<ARogueGameMode>()->HeartHealingFraction,.15f);
    const int32 BeforeEliteGear=Gear;
    Enemy->Kind=4;
    for(int32 Kill=0;Kill<EliteKills;++Kill) F.Mode->EnemyDefeated(Enemy);
    Gear=0; for(TActorIterator<ARoguePickup> It(F.World);It;++It) Gear+=It->Kind==ERoguePickupKind::Equipment;
    TestTrue(TEXT("Other elites follow the 6.75 percent gear target within four standard deviations"),InBinomialBounds(Gear-BeforeEliteGear,EliteKills,.0675));
    AddInfo(FString::Printf(TEXT("%d regular kills: %d gear, %d hearts, %d magnets; %d other elites: %d gear"),OrdinaryKills,BeforeEliteGear,Hearts,Magnets,EliteKills,Gear-BeforeEliteGear));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEncounterLifecycleTest, "ProjectRogue.World.AuthoredTrialsRewardsRebaseAndReset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueEncounterLifecycleTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!TestTrue(TEXT("World for authored encounters"),F.Initialize())) return false;
    auto* Ledger=F.Mode->Expedition.Get();
    auto Find=[&](ERogueWorldSite Desired)
    {
        for(int32 Y=-40;Y<=40;++Y) for(int32 X=-40;X<=40;++X)
        {
            ERogueWorldSite Kind; FVector Position;
            if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Position) && Kind==Desired) return FIntPoint(X,Y);
        }
        AddError(TEXT("Expected deterministic trial site was not found")); return FIntPoint::ZeroValue;
    };
    auto Visit=[&](FIntPoint Key)
    {
        ERogueWorldSite Kind; FVector Local; URogueExpedition::DescribeSite(Key,Kind,Local);
        F.Hero->SetActorLocation(FVector((Key.X-F.Arena->LogicalOrigin.X)*1536.,(Key.Y-F.Arena->LogicalOrigin.Y)*1536.,0)+Local);
        F.Arena->RebaseIfNeeded();
        F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true); Ledger->RefreshPresentation();
    };
    for(ERogueWorldSite Kind : {ERogueWorldSite::TempleTrial,ERogueWorldSite::SurvivalTrial,ERogueWorldSite::BurialTrial,ERogueWorldSite::RelicGuardian})
    {
        F.Mode->StartRun(); F.Mode->EliteLootChance=0.f;
        const FIntPoint Key=Find(Kind); Visit(Key);
        F.Mode->InteractWorld();
        if(!TestTrue(TEXT("A discovered trial discloses its available choice"),F.Mode->HasRunInteractionChoice() && F.Mode->GetRunInteractionChoices().Num()==1)) return false;
        const float BeforeHealth=F.Hero->Health;
        F.Mode->ChooseWorldInteraction(0);
        TestTrue(TEXT("Accepted trial activates a visible objective"),Ledger->HasActiveEncounter() && !Ledger->GetObjectiveText().IsEmpty());
        if(Kind==ERogueWorldSite::BurialTrial)
            TestEqual(TEXT("Burial trial pays exactly 10 current Life once"),F.Hero->Health,BeforeHealth-10.f);
        const float Progress=Ledger->GetObjectiveProgress();
        F.Mode->TogglePause(); Ledger->Tick(100.f);
        TestEqual(TEXT("Pause freezes trial progress"),Ledger->GetObjectiveProgress(),Progress);
        F.Mode->TogglePause();
        if(Kind==ERogueWorldSite::SurvivalTrial) Ledger->Tick(35.1f);
        else
        {
            TArray<ARogueEnemy*> Guardians;
            for(ARogueEnemy* Enemy:F.Mode->Enemies) if(Ledger->IsEncounterEnemy(Enemy)) Guardians.Add(Enemy);
            TestEqual(TEXT("The trial spawns its promised guardian count"),Guardians.Num(),Kind==ERogueWorldSite::TempleTrial?1:3);
            for(ARogueEnemy* Enemy:Guardians) Enemy->TakeHit(1000000.f,false);
            Ledger->Tick(.1f);
        }
        ERogueEncounterState State;
        TestTrue(TEXT("Completing the objective records success"),Ledger->GetEncounterState(Key,State) && State==ERogueEncounterState::Completed);
        TestFalse(TEXT("A completed trial releases the active objective"),Ledger->HasActiveEncounter());
        const int64 Paid=F.Mode->Obols->GetOutstandingAmount();
        TestTrue(TEXT("Successful trial drops obols without crediting them"),Paid>=18 && F.Mode->RunObols==0);
        F.Mode->ChooseWorldInteraction(0); Ledger->Tick(2.f);
        TestEqual(TEXT("Repeated callbacks cannot duplicate trial payout"),F.Mode->Obols->GetOutstandingAmount(),Paid);
        if(Kind==ERogueWorldSite::RelicGuardian)
        {
            TestEqual(TEXT("Relic vault stores exactly one persistent item reward"),Ledger->GetPendingRewardCount(),1);
            F.Hero->SetActorLocation(F.Hero->GetActorLocation()+FVector(60000,0,0));
            F.Arena->RebaseIfNeeded(); F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true); Ledger->RefreshPresentation();
            TestEqual(TEXT("Unloading and rebasing preserve an uncollected vault item"),Ledger->GetPendingRewardCount(),1);
            Visit(Key);
            ARoguePickup* Reward=nullptr;
            for(TActorIterator<ARoguePickup> It(F.World);It;++It) if(It->EquipmentRecordId>0 && !It->IsActorBeingDestroyed()) {Reward=*It;break;}
            if(!TestNotNull(TEXT("Returning presents the vault reward again"),Reward)) return false;
            TestTrue(TEXT("Vault gear is a named orange or red weapon"),Reward->Item.Rarity>=ERogueRarity::Unique && !Reward->Item.NamedId.IsNone());
            const int32 LootBefore=F.Mode->RunLoot.Num();
            TestTrue(TEXT("The returned reward can be collected"),Reward->TryCollect());
            TestFalse(TEXT("Collected vault reward cannot duplicate"),Reward->TryCollect());
            TestEqual(TEXT("Exactly one item enters run loot"),F.Mode->RunLoot.Num(),LootBefore+1);
            TestEqual(TEXT("Collected reward leaves the logical ledger"),Ledger->GetPendingRewardCount(),0);
        }
        Visit(Key); F.Mode->InteractWorld();
        TestFalse(TEXT("A completed streamed site cannot restart"),F.Mode->HasRunInteractionChoice());
        F.Mode->EndRun(false); F.Mode->ReturnToPreparation();
        TestFalse(TEXT("Next run clears trial outcomes"),Ledger->GetEncounterState(Key,State));
    }
    F.Mode->StartRun(); F.Mode->EliteLootChance=0.f;
    const FIntPoint FinalVault=Find(ERogueWorldSite::RelicGuardian); Visit(FinalVault);
    F.Mode->InteractWorld(); F.Mode->ChooseWorldInteraction(0);
    TArray<ARogueEnemy*> FinalGuardians;
    for(ARogueEnemy* Enemy:F.Mode->Enemies) if(Ledger->IsEncounterEnemy(Enemy)) FinalGuardians.Add(Enemy);
    for(ARogueEnemy* Enemy:FinalGuardians) Enemy->TakeHit(1000000.f,false);
    TestFalse(TEXT("Final guardian completes the trial immediately, without waiting for another playing tick"),Ledger->HasActiveEncounter());
    const FVector WardenPosition=F.Hero->GetActorLocation()+FVector(400,0,0);
    ARogueEnemy* Warden=F.Mode->SpawnEnemy(5,&WardenPosition);
    if(!TestNotNull(TEXT("Warden for same-frame finish"),Warden)) return false;
    // This fixture tests reward completion after the boss's required patterns.
    Warden->WardenPhase=3;Warden->bWardenPhasePatternComplete=true;
    Warden->TakeHit(1000000.f,false);
    TestTrue(TEXT("Same-frame Warden death opens the safe collection window"),F.Mode->bVictoryPending);
    for(int32 Step=0;Step<1200&&F.Mode->bVictoryPending;++Step)
    {
        if(F.Mode->Phase==ERoguePhase::ChoosingBoon) {F.Mode->ChooseBoon(0);continue;}
        F.Mode->Tick(1.f/60.f);
        for(TActorIterator<ARoguePickup> It(F.World);It;++It) if(!It->IsActorBeingDestroyed()) It->Tick(1.f/60.f);
    }
    TestEqual(TEXT("Final crystal collection and choices end in victory"),F.Mode->Phase,ERoguePhase::Victory);
    TestTrue(TEXT("Victory secures the earned named vault weapon before freezing pickups"),F.Mode->RunLoot.ContainsByPredicate([](const FRogueItem& Item){return Item.Rarity>=ERogueRarity::Unique;}));
    TestEqual(TEXT("Secured vault reward cannot be collected again"),Ledger->GetPendingRewardCount(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEncounterFailureTest, "ProjectRogue.World.TrialBudgetAbandonmentAndMissingGuardians", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueEncounterFailureTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!TestTrue(TEXT("World for trial failure cases"),F.Initialize())) return false;
    F.Mode->StartRun(); auto* Ledger=F.Mode->Expedition.Get();
    FIntPoint Key=FIntPoint::ZeroValue; FVector Relative=FVector::ZeroVector; bool Found=false;
    for(int32 Y=-15;Y<=15 && !Found;++Y) for(int32 X=-15;X<=15 && !Found;++X)
    { ERogueWorldSite Kind; if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Relative)&&Kind==ERogueWorldSite::TempleTrial) { Key=FIntPoint(X,Y); Found=true; } }
    if(!TestTrue(TEXT("Temple found"),Found)) return false;
    F.Hero->SetActorLocation(FVector(Key.X*1536.,Key.Y*1536.,0)+Relative);
    F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true); Ledger->RefreshPresentation();
    F.Mode->MaximumEnemies=0;
    F.Mode->InteractWorld(); F.Mode->ChooseWorldInteraction(0); Ledger->Tick(2.f);
    TestTrue(TEXT("An enemy budget shortage waits instead of awarding a free trial"),Ledger->HasActiveEncounter()&&F.Mode->RunObols==0&&Ledger->GetObjectiveProgress()==0.f);
    F.Mode->MaximumEnemies=180; Ledger->Tick(1.f);
    TestEqual(TEXT("A waiting guardian spawns when budget returns"),F.Mode->Enemies.Num(),1);
    const FVector Center=F.Hero->GetActorLocation();
    F.Hero->SetActorLocation(Center+FVector(650,0,0)); Ledger->Tick(3.f);
    TestTrue(TEXT("Leaving the marked grounds gives a return warning"),Ledger->GetObjectiveText().Contains(TEXT("Return")));
    F.Mode->TogglePause(); Ledger->Tick(100.f);
    TestTrue(TEXT("Pause freezes the return grace period"),Ledger->HasActiveEncounter());
    F.Mode->TogglePause(); Ledger->Tick(5.1f);
    ERogueEncounterState State;
    TestTrue(TEXT("Leaving for eight playing seconds abandons the trial"),Ledger->GetEncounterState(Key,State)&&State==ERogueEncounterState::Abandoned);
    TestEqual(TEXT("Abandonment pays no reward"),F.Mode->RunObols,0);
    F.Hero->SetActorLocation(Center); Ledger->RefreshPresentation(); F.Mode->InteractWorld();
    TestFalse(TEXT("Returning cannot restart the failed attempt"),F.Mode->HasRunInteractionChoice());
    F.Mode->EndRun(false); F.Mode->ReturnToPreparation(); F.Mode->StartRun();
    F.Hero->SetActorLocation(Center); F.Arena->RefreshStreaming(Center,true); Ledger->RefreshPresentation();
    F.Mode->InteractWorld(); F.Mode->ChooseWorldInteraction(0);
    for(ARogueEnemy* Enemy:F.Mode->Enemies) if(Ledger->IsEncounterEnemy(Enemy)) Enemy->Destroy();
    Ledger->Tick(.1f);
    TestTrue(TEXT("Destroying a guardian outside combat fails instead of rewarding"),Ledger->GetEncounterState(Key,State)&&State==ERogueEncounterState::Abandoned&&F.Mode->RunObols==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueNearbyInteractionTest,"ProjectRogue.World.StableNearbyInteractionPrompts",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueNearbyInteractionTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    const bool Initialized=F.Initialize(false,true);
    if(!TestTrue(TEXT("Interaction fixture loads saved authored services: ")+F.InitializationError,Initialized)) return false;
    FRogueInteractionPrompt Prompt;
    for(int32 I=0;I<RogueLobbyLayout::StationCount;++I)
    {
        F.Hero->SetActorLocation(ARogueLobbyProp::ServiceApproach(F.Mode,I)); F.Mode->RefreshInteractionFocus();
        if(!TestTrue(TEXT("Every sanctuary station has a nearby prompt"),F.Mode->GetFocusedInteraction(Prompt))) continue;
        TestFalse(TEXT("Prompt identifies the service"),Prompt.ObjectName.IsEmpty());
        TestFalse(TEXT("Prompt states the action"),Prompt.Action.IsEmpty());
        TestTrue(TEXT("Station metadata identifies its actual placed service actor"),Prompt.TargetId==FName(RogueLobbyLayout::Stations()[I].Id)&&Prompt.WorldPosition.Equals(ARogueLobbyProp::ServiceFoot(F.Mode,I),.01));
        TestTrue(TEXT("Station prompt sits above its displayed object"),Prompt.WorldAnchor.Z>Prompt.WorldPosition.Z);
        TestTrue(TEXT("Legacy text uses the controller's actual interaction key"),F.Mode->GetSanctuaryPrompt().StartsWith(ARoguePlayerController::GetInteractKey().GetDisplayName().ToString()));
        TestTrue(TEXT("The lobby row contains the focused action"),F.Mode->GetSanctuaryPrompt().Contains(Prompt.Action));
        F.Mode->InteractSanctuary();
        TestTrue(TEXT("The focused station opens its menu"),F.Mode->bSanctuaryMenuOpen);
        TestFalse(TEXT("Nearby prompt hides while a station menu is open"),F.Mode->GetFocusedInteraction(Prompt));
        F.Mode->CloseSanctuaryMenu();
    }
    auto* MovedService=ARogueLobbyProp::FindForService(F.World,TEXT("Forge"));
    if(!TestNotNull(TEXT("The saved forge is an independently editable service actor"),MovedService))return false;
    const FTransform SavedForge=MovedService->GetActorTransform();
    MovedService->AddActorWorldOffset(FVector(83,-47,0));MovedService->RefreshArt();
    F.Hero->SetActorLocation(MovedService->GetInteractionPosition());F.Mode->SanctuaryFocus=INDEX_NONE;
    F.Mode->RefreshInteractionFocus();
    TestTrue(TEXT("Moving a placed service moves the real focus point and prompt without rewriting the layout"),
        F.Mode->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("Forge")&&
        Prompt.WorldPosition.Equals(MovedService->GetActorLocation(),.01)&&
        Prompt.WorldAnchor.Equals(MovedService->GetPromptAnchor(),.01));
    MovedService->SetActorTransform(SavedForge);MovedService->RefreshArt();
    F.Hero->SetActorLocation(RogueLobbyLayout::ToWorld(5000,5000));
    TestFalse(TEXT("A stale sanctuary focus is hidden immediately outside range"),F.Mode->GetFocusedInteraction(Prompt));
    F.Mode->InteractSanctuary(); TestFalse(TEXT("A stale station cannot activate from out of range"),F.Mode->bSanctuaryMenuOpen);
    F.Mode->RefreshInteractionFocus(); TestEqual(TEXT("Empty courtyard clears station focus"),F.Mode->SanctuaryFocus,INDEX_NONE);

    F.Mode->StartRun(); auto* Ledger=F.Mode->Expedition.Get();
    F.Arena->RefreshStreaming(FVector::ZeroVector,true); Ledger->RefreshPresentation();
    ARogueWorldInteractable* Reliquary=nullptr; ARogueWorldInteractable* Shrine=nullptr;
    for(TActorIterator<ARogueWorldInteractable> It(F.World);It;++It)
    {
        if(It->SiteId==FIntPoint::ZeroValue) Reliquary=*It;
        else if(It->SiteId==FIntPoint(1,0)) Shrine=*It;
        else It->SetConsumed();
    }
    if(!TestNotNull(TEXT("The streamed reliquary exists"),Reliquary) || !TestNotNull(TEXT("The streamed shrine exists"),Shrine)) return false;
    // Bring two genuine registered sites into one interaction radius. Keep all
    // other sites exhausted so actor iteration order cannot hide selection bugs.
    Reliquary->SetActorLocation(FVector(-70,0,0)); Shrine->SetActorLocation(FVector(70,0,0));
    F.Hero->SetActorLocation(FVector(-5,0,0)); F.Mode->RefreshInteractionFocus();
    if(!TestTrue(TEXT("A nearby run site produces a prompt"),F.Mode->GetFocusedInteraction(Prompt))) return false;
    const FName ReliquaryId=Prompt.TargetId; const FString ReliquaryName=Prompt.ObjectName;
    TestTrue(TEXT("Nearest site initially gains focus"),Ledger->GetFocusedSite()==Reliquary);
    F.Hero->SetActorLocation(FVector(20,0,0));
    for(int32 I=0;I<12;++I) F.Mode->RefreshInteractionFocus();
    TestTrue(TEXT("A closer neighbor does not steal an available focus"),Ledger->GetFocusedSite()==Reliquary);
    TestTrue(TEXT("Only the displayed object receives the stronger focus halo"),Reliquary->IsInteractionFocused() && !Shrine->IsInteractionFocused());
    F.Mode->InteractWorld();
    TestEqual(TEXT("Interaction opens exactly the displayed object's choices"),F.Mode->GetRunInteractionTitle(),ReliquaryName);
    TestFalse(TEXT("Prompt hides while the run choice is open"),F.Mode->GetFocusedInteraction(Prompt));
    F.Mode->CancelWorldInteraction();
    TestTrue(TEXT("Cancel retains a still-usable focused site"),Ledger->GetFocusedSite()==Reliquary);
    F.Hero->SetActorLocation(FVector(165,0,0));
    TestFalse(TEXT("Out-of-range focus never leaves a stale prompt"),F.Mode->GetFocusedInteraction(Prompt));
    TestTrue(TEXT("Rejected focus clears all output metadata"),Prompt.TargetId.IsNone() && Prompt.ObjectName.IsEmpty());
    F.Mode->InteractWorld();
    TestFalse(TEXT("The key press cannot silently activate a different nearby object"),F.Mode->HasRunInteractionChoice());
    F.Mode->RefreshInteractionFocus();
    TestTrue(TEXT("Next focus update selects the newly nearby shrine"),Ledger->GetFocusedSite()==Shrine);
    TestFalse(TEXT("Previous object's focus halo clears"),Reliquary->IsInteractionFocused());
    F.Mode->Phase=ERoguePhase::Paused;
    TestFalse(TEXT("Paused gameplay hides nearby prompts"),F.Mode->GetFocusedInteraction(Prompt));
    F.Mode->Phase=ERoguePhase::Playing; F.Mode->bRunOverviewOpen=true;
    TestFalse(TEXT("Build overview hides nearby prompts"),F.Mode->GetFocusedInteraction(Prompt));
    F.Mode->bRunOverviewOpen=false;
    Shrine->SetConsumed();
    TestFalse(TEXT("Exhausting an object hides its prompt immediately"),F.Mode->GetFocusedInteraction(Prompt));
    F.Mode->RefreshInteractionFocus();
    TestTrue(TEXT("No usable object remains within the shrine radius"),Ledger->GetFocusedSite()==nullptr);
    F.Hero->SetActorLocation(FVector(-60,0,0)); F.Mode->RefreshInteractionFocus();
    TestTrue(TEXT("Returning reacquires the unspent reliquary"),F.Mode->GetFocusedInteraction(Prompt) && Prompt.TargetId==ReliquaryId);
    F.Mode->InteractWorld(); F.Mode->ChooseWorldInteraction(0);
    TestEqual(TEXT("The selected reward consumes the site once"),Ledger->GetUsedSiteCount(),1);
    TestFalse(TEXT("Consumed reward sites cannot advertise another interaction"),F.Mode->GetFocusedInteraction(Prompt));
    const int32 Obols=F.Mode->RunObols; F.Mode->InteractWorld(); F.Mode->ChooseWorldInteraction(0);
    TestEqual(TEXT("Repeated interaction cannot repeat the reward"),F.Mode->RunObols,Obols);

    F.Mode->EndRun(false); F.Mode->ReturnToPreparation(); F.Mode->StartRun();
    Reliquary=nullptr;
    for(TActorIterator<ARogueWorldInteractable> It(F.World);It;++It) if(!It->IsActorBeingDestroyed() && It->SiteId==FIntPoint::ZeroValue) {Reliquary=*It;break;}
    if(!TestNotNull(TEXT("A fresh run restores the reliquary"),Reliquary)) return false;
    F.Hero->SetActorLocation(Reliquary->GetActorLocation()); F.Mode->RefreshInteractionFocus();
    if(!TestTrue(TEXT("Fresh-run site focus is available"),F.Mode->GetFocusedInteraction(Prompt))) return false;
    const FRogueInteractionPrompt Before=Prompt; const FVector Offset(-32768,32768,0);
    F.Hero->ApplyWorldOffset(Offset,true); Reliquary->ApplyWorldOffset(Offset,true);
    TestTrue(TEXT("Rebasing retains focus on the same logical object"),F.Mode->GetFocusedInteraction(Prompt) && Prompt.TargetId==Before.TargetId);
    TestTrue(TEXT("Prompt anchor follows the rebased object"),Prompt.WorldAnchor.Equals(Before.WorldAnchor+Offset,.01f));
    Reliquary->Destroy();
    TestFalse(TEXT("Unloading a focused actor immediately hides its prompt"),F.Mode->GetFocusedInteraction(Prompt));
    F.Mode->InteractWorld(); TestFalse(TEXT("An unloaded object cannot be activated"),F.Mode->HasRunInteractionChoice());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShrineDistributionTest,"ProjectRogue.World.ShrineRaritySpacingAndOfferDiversity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShrineDistributionTest::RunTest(const FString& Parameters)
{
    int32 OldCount=0,NewCount=0;bool Spaced=true,ThreeDistinct=true,FreeChoice=true;TSet<int32> Seen;
    for(int32 X=-128;X<128;++X) for(int32 Y=-128;Y<128;++Y)
    {
        if(FMath::Abs(X)+FMath::Abs(Y)<4) continue;
        const FIntPoint Key(X,Y);const uint32 Seed=ARogueArena::ChunkSeed(Key,1897);
        const bool Old=Seed%192!=0&&Seed%32!=3&&Seed%32!=11&&Seed%32!=19&&Seed%8<3&&(Seed>>7)%3==1;
        OldCount+=Old;ERogueWorldSite Kind;FVector Position;
        if(!URogueExpedition::DescribeSite(Key,Kind,Position)||Kind!=ERogueWorldSite::Shrine) continue;
        ++NewCount;
        for(FIntPoint Step:{FIntPoint(1,0),FIntPoint(0,1)})
        {ERogueWorldSite Neighbor;FVector P;Spaced&=!URogueExpedition::DescribeSite(Key+Step,Neighbor,P)||Neighbor!=ERogueWorldSite::Shrine;}
        const auto Offers=RogueShrines::Offerings(Key);TSet<int32> Unique;bool Free=false;
        for(int32 Id:Offers)
        {
            Unique.Add(Id);Seen.Add(Id);const auto* Gift=RogueShrines::Find(Id);
            Free|=Gift&&Gift->Duration>0&&Gift->LifeCost==0;
        }
        ThreeDistinct&=Offers.Num()==3&&Unique.Num()==3&&Offers==RogueShrines::Offerings(Key);FreeChoice&=Free;
    }
    TestTrue(TEXT("Natural shrine frequency is approximately half the previous fixed distribution"),NewCount>OldCount*.46&&NewCount<OldCount*.58);
    TestTrue(TEXT("Natural shrines never occupy cardinal-adjacent logical chunks"),Spaced);
    TestTrue(TEXT("Each shrine offers three deterministic distinct rewards and an unconditional free choice"),ThreeDistinct&&FreeChoice);
    TestEqual(TEXT("Natural shrines expose all sixteen distinct catalog rewards"),Seen.Num(),16);
    ERogueWorldSite Tutorial;FVector P;
    TestTrue(TEXT("The deliberate nearby learning shrine remains"),URogueExpedition::DescribeSite(FIntPoint(1,0),Tutorial,P)&&Tutorial==ERogueWorldSite::Shrine);
    AddInfo(FString::Printf(TEXT("65,511 nonintro chunks: baseline %d shrines, spaced revision %d (%.1f%% retained)"),OldCount,NewCount,100.f*NewCount/FMath::Max(1,OldCount)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShrineRewardsTest,"ProjectRogue.World.ShrineRewardsFreeRefreshAndConsumption",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShrineRewardsTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;if(!F.Initialize()) return false;F.Mode->StartRun();
    auto* Ledger=F.Mode->Expedition.Get();F.Mode->RunObols=0;F.Mode->ExperienceForNext=100000;
    const FRogueStats Base=F.Hero->Stats;F.Hero->TryDodge();const int32 Charges=F.Hero->GetDodgeCharges();
    auto Visit=[&](int32 Wanted)
    {
        for(int32 X=-14;X<=14;++X) for(int32 Y=-14;Y<=14;++Y)
        {
            const FIntPoint Key(X,Y);ERogueWorldSite Kind;FVector P;
            if(Ledger->UsedSites.Contains(Key)||!URogueExpedition::DescribeSite(Key,Kind,P)||Kind!=ERogueWorldSite::Shrine||!RogueShrines::Offerings(Key).Contains(Wanted)) continue;
            F.Hero->SetActorLocation(FVector(double(Key.X-F.Arena->LogicalOrigin.X)*1536,double(Key.Y-F.Arena->LogicalOrigin.Y)*1536,0)+P);
            F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true);Ledger->RefreshPresentation();F.Mode->InteractWorld();return F.Mode->HasRunInteractionChoice();
        }
        return false;
    };
    if(!TestTrue(TEXT("An unused shrine presents healing at zero obols"),Visit(int32(ERogueShrineGift::DemeterMercy))))return false;
    const int32 BeforeUnavailable=Ledger->GetUsedSiteCount();
    auto Choices=F.Mode->GetRunInteractionChoices();
    const auto* Unavailable=Choices.FindByPredicate([](const auto& C){return C.ChoiceId==int32(ERogueShrineGift::DemeterMercy);});
    TestTrue(TEXT("Free healing still requires missing health"),Unavailable&&!Unavailable->bAvailable&&!Unavailable->CostText.IsEmpty());
    F.Mode->ChooseWorldInteraction(int32(ERogueShrineGift::DemeterMercy));
    TestTrue(TEXT("Declining useless healing leaves the shrine and currency unchanged"),Ledger->GetUsedSiteCount()==BeforeUnavailable&&F.Mode->RunObols==0);
    F.Mode->CancelWorldInteraction();
    if(!TestTrue(TEXT("An unused shrine presents gathering without ground loot"),Visit(int32(ERogueShrineGift::PoseidonGathering))))return false;
    Choices=F.Mode->GetRunInteractionChoices();
    Unavailable=Choices.FindByPredicate([](const auto& C){return C.ChoiceId==int32(ERogueShrineGift::PoseidonGathering);});
    TestTrue(TEXT("Free gathering still needs something to collect"),Unavailable&&!Unavailable->bAvailable&&!Unavailable->CostText.IsEmpty());
    F.Mode->ChooseWorldInteraction(int32(ERogueShrineGift::PoseidonGathering));
    TestEqual(TEXT("Empty gathering does not consume the shrine"),Ledger->GetUsedSiteCount(),BeforeUnavailable);
    F.Mode->CancelWorldInteraction();
    const int64 CoinId=F.Mode->SpawnObols(F.Hero->GetActorLocation()+FVector(30000,0,0),7);
    if(!Visit(int32(ERogueShrineGift::PoseidonGathering)))return false;
    Choices=F.Mode->GetRunInteractionChoices();
    const auto* Gathering=Choices.FindByPredicate([](const auto& C){return C.ChoiceId==int32(ERogueShrineGift::PoseidonGathering);});
    TestTrue(TEXT("Uncollected coins alone make free gathering useful"),Ledger->GetExperienceRecordCount()==0&&Gathering&&Gathering->bAvailable&&Gathering->CostText.IsEmpty());
    F.Mode->ChooseWorldInteraction(int32(ERogueShrineGift::PoseidonGathering));F.Mode->Obols->RefreshPresentation();
    const auto* Coin=F.Mode->Obols->GetActor(CoinId);
    TestTrue(TEXT("Free gathering starts actual coin flight without crediting it early"),Coin&&Coin->IsGloballyAttracted()&&F.Mode->RunObols==0&&F.Mode->Obols->GetOutstandingAmount()==7);
    Ledger->SpawnExperience(FVector(30000,0,0),25);
    for(int32 Id=0;Id<RogueShrines::Catalog().Num();++Id)
    {
        if(!TestTrue(TEXT("A real streamed shrine offers the selected catalog reward"),Visit(Id))) return false;
        const auto& Gift=RogueShrines::Catalog()[Id];
        if(Gift.Gift==ERogueShrineGift::DemeterMercy) F.Hero->Health=F.Hero->Stats.MaxHealth*.4f;
        const auto CatalogChoices=F.Mode->GetRunInteractionChoices();const auto* Choice=CatalogChoices.FindByPredicate([Id](const auto& C){return C.ChoiceId==Id;});
        if(!TestTrue(TEXT("Every applicable catalog offering is available at zero obols with its duration"),F.Mode->RunObols==0&&Choice&&Choice->bAvailable&&!Choice->DurationText.IsEmpty())) return false;
        TestTrue(TEXT("Only a retained Life sacrifice needs an offering cost line"),Gift.LifeCost>0?!Choice->CostText.IsEmpty():Choice->CostText.IsEmpty());
        const int32 Obols=F.Mode->RunObols,Used=Ledger->GetUsedSiteCount();const float Health=F.Hero->Health;
        const int64 GroundObols=F.Mode->Obols->GetOutstandingAmount();
        F.Mode->ChooseWorldInteraction(Id);
        TestTrue(TEXT("A blessing restores gameplay and consumes exactly one shrine"),F.Mode->Phase==ERoguePhase::Playing&&Ledger->GetUsedSiteCount()==Used+1);
        TestEqual(TEXT("No Crossroads offering deducts or automatically credits obols"),F.Mode->RunObols,Obols);
        TestEqual(TEXT("Charon's reward drops exactly twenty-two collectible obols"),F.Mode->Obols->GetOutstandingAmount(),GroundObols+(Gift.Gift==ERogueShrineGift::CharonTithe?22:0));
        if(Gift.Duration>0) TestEqual(TEXT("Timed gift uses its exact authored duration"),Ledger->GetBlessingRemaining(Id),Gift.Duration);
        if(Gift.Gift==ERogueShrineGift::DemeterMercy) TestTrue(TEXT("Mercy restores 20 Life without Maximum Life scaling"),FMath::IsNearlyEqual(F.Hero->Health,FMath::Min(Base.MaxHealth,Health+20.f),.001f));
        if(Gift.Gift==ERogueShrineGift::CharonTithe) TestEqual(TEXT("The flat 10 Life offering is paid once, rather than blocked by a ward"),F.Hero->Health,Health-10.f);
        if(Gift.Gift==ERogueShrineGift::PoseidonGathering) TestTrue(TEXT("Gathering claims existing logical XP for real flight"),Ledger->GetMagnetPendingCount()>0);
        const int32 Paid=F.Mode->RunObols;const int64 Dropped=F.Mode->Obols->GetOutstandingAmount();const float AfterHealth=F.Hero->Health;F.Mode->ChooseWorldInteraction(Id);
        TestTrue(TEXT("Duplicate choice cannot repeat rewards, health sacrifice or exhaustion"),F.Mode->RunObols==Paid&&F.Mode->Obols->GetOutstandingAmount()==Dropped&&F.Hero->Health==AfterHealth&&Ledger->GetUsedSiteCount()==Used+1);
        TArray<FRogueMinimapMarker> Markers;Ledger->QueryMinimap(F.Hero->GetActorLocation(),600,Markers);
        TestTrue(TEXT("A consumed blessing shrine remains marked and unavailable"),Markers.ContainsByPredicate([&](const auto& M){return M.Kind==ERogueMinimapKind::Shrine&&M.bConsumed&&!M.bAvailable&&FVector::DistSquared2D(M.WorldPosition,F.Hero->GetActorLocation())<1;}));
    }
    TestTrue(TEXT("Area blessings share the additive area pool for Pan and large melee"),FMath::IsNearlyEqual(F.Hero->Stats.AreaMultiplier,Base.AreaMultiplier+.6f,.001f));
    TestTrue(TEXT("Basic attack range blessings retain their additive reach"),FMath::IsNearlyEqual(F.Hero->Stats.PrimaryAttackRangeMultiplier,Base.PrimaryAttackRangeMultiplier+.45f,.001f));
    TestTrue(TEXT("Free damage and attack speed offerings retain their damage tradeoff"),FMath::IsNearlyEqual(F.Hero->Stats.Damage,Base.Damage*1.2f*.92f,.001f)&&FMath::IsNearlyEqual(F.Hero->Stats.AttackInterval,Base.AttackInterval/1.2f,.001f));
    TestTrue(TEXT("Movement and pickup offerings retain both movement drawbacks"),FMath::IsNearlyEqual(F.Hero->Stats.MoveSpeed,Base.MoveSpeed*(1.f+.10f-.06f-.12f),.001f)&&FMath::IsNearlyEqual(F.Hero->Stats.PickupRadiusMultiplier,Base.PickupRadiusMultiplier*1.5f,.001f));
    TestTrue(TEXT("The dodge offering retains its recharge improvement"),FMath::IsNearlyEqual(F.Hero->Stats.DodgeCostMultiplier,Base.DodgeCostMultiplier-.2f,.001f));
    TestTrue(TEXT("Free summon offerings retain damage and two passive Bound Shades"),FMath::IsNearlyEqual(F.Hero->Stats.SummonDamageMultiplier,Base.SummonDamageMultiplier*1.25f*1.12f,.001f)&&F.Hero->Stats.SummonCapacityBonus==Base.SummonCapacityBonus+2);
    TestTrue(TEXT("Free summon offerings retain attack speed, health and lifetime"),FMath::IsNearlyEqual(F.Hero->Stats.SummonAttackSpeedMultiplier,Base.SummonAttackSpeedMultiplier*1.25f,.001f)&&FMath::IsNearlyEqual(F.Hero->Stats.SummonHealthMultiplier,Base.SummonHealthMultiplier*1.4f,.001f)&&FMath::IsNearlyEqual(F.Hero->Stats.SummonDurationMultiplier,Base.SummonDurationMultiplier*1.25f*1.4f,.001f));
    TestTrue(TEXT("The free XP offering retains its collection multiplier"),FMath::IsNearlyEqual(F.Hero->Stats.ExperienceMultiplier,Base.ExperienceMultiplier*1.3f,.001f));
    TestTrue(TEXT("Defense and its disclosed vulnerability drawback combine once"),FMath::IsNearlyEqual(Ledger->ModifyIncomingDamage(100),100*.82f*.7f*1.08f,.001f));
    TestEqual(TEXT("Shrines never refill spent dodge charges"),F.Hero->GetDodgeCharges(),Charges);
    F.Mode->TogglePause();const float Remaining=Ledger->GetBlessingRemaining(0);Ledger->Tick(100);
    TestEqual(TEXT("All blessing clocks stop in menus"),Ledger->GetBlessingRemaining(0),Remaining);F.Mode->TogglePause();
    Ledger->Tick(10);const float Damage=F.Hero->Stats.Damage;
    if(!Visit(0)) return false;F.Mode->ChooseWorldInteraction(0);
    TestTrue(TEXT("A duplicate blessing refreshes time without multiplying its strength"),Ledger->GetBlessingRemaining(0)==60&&FMath::IsNearlyEqual(F.Hero->Stats.Damage,Damage));
    Ledger->Tick(100);
    TestTrue(TEXT("Expiry removes every temporary bonus and drawback"),Ledger->GetBlessingDetails().IsEmpty()&&FMath::IsNearlyEqual(F.Hero->Stats.Damage,Base.Damage)&&FMath::IsNearlyEqual(F.Hero->Stats.PrimaryAttackRangeMultiplier,Base.PrimaryAttackRangeMultiplier)&&Ledger->ModifyIncomingDamage(100)==100);
    if(!Visit(14)) return false;F.Hero->Health=1;const int32 Before=F.Mode->RunObols,Used=Ledger->GetUsedSiteCount();
    F.Mode->ChooseWorldInteraction(14);
    TestTrue(TEXT("A lethal health sacrifice cannot consume the shrine or pay currency"),F.Mode->RunObols==Before&&F.Hero->Health==1&&Ledger->GetUsedSiteCount()==Used);
    F.Mode->CancelWorldInteraction();return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFlatWorldLifeTest,"ProjectRogue.World.FlatLifeCostsAndDemeterMercy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFlatWorldLifeTest::RunTest(const FString& Parameters)
{
    RogueWorldTests::FWorldFixture F;
    if(!TestTrue(TEXT("Flat Life offerings use an isolated authority world"),F.Initialize()))return false;
    auto Restart=[&]
    {
        if(F.Mode->Phase==ERoguePhase::Interacting)F.Mode->CancelWorldInteraction();
        if(F.Mode->Phase==ERoguePhase::Playing||F.Mode->Phase==ERoguePhase::ChoosingBoon)F.Mode->EndRun(false);
        F.Mode->ReturnToPreparation();F.Mode->StartRun();F.Mode->ExperienceForNext=100000;
    };
    auto Open=[&](ERogueWorldSite Wanted,int32 ChoiceId)
    {
        for(int32 X=-14;X<=14;++X)for(int32 Y=-14;Y<=14;++Y)
        {
            const FIntPoint Key(X,Y);ERogueWorldSite Kind;FVector Position;
            if(!URogueExpedition::DescribeSite(Key,Kind,Position)||Kind!=Wanted)continue;
            if(Kind==ERogueWorldSite::Shrine&&!RogueShrines::Offerings(Key).Contains(ChoiceId))continue;
            F.Hero->SetActorLocation(FVector(double(Key.X-F.Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
                double(Key.Y-F.Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0)+Position);
            F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true);F.Mode->Expedition->RefreshPresentation();F.Mode->InteractWorld();
            return F.Mode->HasRunInteractionChoice();
        }
        return false;
    };
    for(float Maximum:{40.f,400.f})
    {
        for(ERogueWorldSite Kind:{ERogueWorldSite::Shrine,ERogueWorldSite::CursedAltar,ERogueWorldSite::BurialTrial,ERogueWorldSite::FruitTree})
        {
            Restart();F.Hero->Stats.MaxHealth=Maximum;F.Hero->Health=30.f;
            const int32 ChoiceId=Kind==ERogueWorldSite::Shrine?int32(ERogueShrineGift::CharonTithe):0;
            if(!TestTrue(TEXT("A real site opens its Life-sacrifice offer"),Open(Kind,ChoiceId)))return false;
            auto Choices=F.Mode->GetRunInteractionChoices();
            const auto* Offer=Choices.FindByPredicate([ChoiceId](const auto& C){return C.ChoiceId==ChoiceId;});
            if(!TestTrue(TEXT("Every Life sacrifice displays a flat signed -10 Life cost at either Maximum Life"),Offer&&Offer->bAvailable&&Offer->Description.StartsWith(TEXT("-10 Life:"))))return false;
            const int32 Used=F.Mode->Expedition->GetUsedSiteCount(),Level=F.Mode->Level,Enemies=F.Mode->Enemies.Num();
            const int64 Obols=F.Mode->Obols->GetOutstandingAmount();
            for(float Life:{0.f,9.9f,10.f})
            {
                F.Hero->Health=Life;Choices=F.Mode->GetRunInteractionChoices();
                Offer=Choices.FindByPredicate([ChoiceId](const auto& C){return C.ChoiceId==ChoiceId;});
                TestTrue(TEXT("Current Life at or below ten disables every sacrifice"),Offer&&!Offer->bAvailable);
                F.Mode->ChooseWorldInteraction(ChoiceId);
                TestTrue(TEXT("A stale lethal choice cannot spend Life, consume the site or grant its rewards"),F.Hero->Health==Life&&F.Mode->Expedition->GetUsedSiteCount()==Used&&F.Mode->Level==Level&&F.Mode->Enemies.Num()==Enemies&&F.Mode->Obols->GetOutstandingAmount()==Obols&&F.Mode->HasRunInteractionChoice());
            }
            F.Hero->Health=10.25f;F.Mode->ChooseWorldInteraction(ChoiceId);
            TestEqual(TEXT("Every sacrifice deducts exactly ten current Life regardless of Maximum Life"),F.Hero->Health,.25f);
            TestEqual(TEXT("The accepted sacrifice consumes exactly one site"),F.Mode->Expedition->GetUsedSiteCount(),Used+1);
            const int64 RewardObols=F.Mode->Obols->GetOutstandingAmount();const int32 RewardEnemies=F.Mode->Enemies.Num();
            F.Mode->ChooseWorldInteraction(ChoiceId);
            TestTrue(TEXT("Repeated sacrifice callbacks cannot charge twice or duplicate rewards"),F.Hero->Health==.25f&&F.Mode->Expedition->GetUsedSiteCount()==Used+1&&F.Mode->Obols->GetOutstandingAmount()==RewardObols&&F.Mode->Enemies.Num()==RewardEnemies);
            if(Kind==ERogueWorldSite::FruitTree)
            {
                TestTrue(TEXT("The apple still awards exactly one ordinary run level"),F.Mode->Level==Level+1&&F.Mode->Phase==ERoguePhase::ChoosingBoon);
                F.Mode->ChooseBoon(0);TestEqual(TEXT("Resolving the apple's run-level upgrade does not heal"),F.Hero->Health,.25f);
            }
        }
        Restart();F.Hero->Stats.MaxHealth=Maximum;F.Hero->Health=Maximum;
        const int32 Mercy=int32(ERogueShrineGift::DemeterMercy);
        if(!TestTrue(TEXT("A real shrine offers Demeter's Mercy"),Open(ERogueWorldSite::Shrine,Mercy)))return false;
        auto Choices=F.Mode->GetRunInteractionChoices();const auto* Offer=Choices.FindByPredicate([Mercy](const auto& C){return C.ChoiceId==Mercy;});
        TestTrue(TEXT("Mercy states the flat twenty-Life restoration and is disabled at full Life"),Offer&&!Offer->bAvailable&&Offer->Description==TEXT("Restore +20 Life now. Cannot exceed Maximum Life."));
        const int32 Used=F.Mode->Expedition->GetUsedSiteCount();F.Mode->ChooseWorldInteraction(Mercy);
        TestTrue(TEXT("Full-Life Mercy remains unused without granting healing"),F.Hero->Health==Maximum&&F.Mode->Expedition->GetUsedSiteCount()==Used&&F.Mode->RunReport->GetSummary().TotalHealing==0.0);
        F.Hero->Health=5.f;F.Hero->Stats.HealthPickupMultiplier=10.f;
        F.Mode->ChooseWorldInteraction(Mercy);
        TestEqual(TEXT("Mercy restores flat twenty Life without Maximum Life or heart-modifier scaling"),F.Hero->Health,25.f);
        TestEqual(TEXT("Mercy reports exactly the actual twenty Life restored"),F.Mode->RunReport->GetSummary().TotalHealing,20.0);
        F.Mode->ChooseWorldInteraction(Mercy);
        TestTrue(TEXT("A consumed Mercy cannot heal twice"),F.Hero->Health==25.f&&F.Mode->Expedition->GetUsedSiteCount()==Used+1&&F.Mode->RunReport->GetSummary().TotalHealing==20.0);
    }
    Restart();const float Maximum=F.Hero->Stats.MaxHealth;F.Hero->Health=Maximum-5.f;
    const int32 Mercy=int32(ERogueShrineGift::DemeterMercy);
    if(!Open(ERogueWorldSite::Shrine,Mercy))return false;
    F.Mode->ChooseWorldInteraction(Mercy);
    TestEqual(TEXT("Mercy's twenty-Life gift clamps to the missing five Life"),F.Hero->Health,Maximum);
    TestEqual(TEXT("Mercy excludes unused restoration from the report"),F.Mode->RunReport->GetSummary().TotalHealing,5.0);
    return true;
}

#endif
