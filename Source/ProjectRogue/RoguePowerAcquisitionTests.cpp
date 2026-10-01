#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerScrolls.h"
#include "RoguePowerScrollMarkerLayout.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePowerAcquisitionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize(FName Character=TEXT("Hecate"))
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
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->Progression->SelectCharacter(Character);Mode->StartRun();
        Mode->MaximumEnemies=0;Mode->LootChance=Mode->EliteLootChance=0;
        Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0;
        Mode->RunRandom.Initialize(9466);
        return Mode->PowerScrolls&&Mode->Divinity;
    }
    ARoguePickup* Approach(int64 Id)
    {
        auto* Ledger=Mode->PowerScrolls.Get();
        Hero->SetActorLocation(Ledger->GetLocalPosition(Id)+FVector(180,0,0));Arena->RefreshStreaming(Hero->GetActorLocation(),true);
        Ledger->RefreshPresentation();auto* Pickup=Ledger->GetActor(Id);
        if(Pickup)Hero->SetActorLocation(Pickup->GetActorLocation());return Pickup;
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerAcquisitionFlowTest,"ProjectRogue.PowerScrolls.AllFourHeroesActualSixAcquisitionsAndSeparateWeapon",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerAcquisitionFlowTest::RunTest(const FString& Parameters)
{
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
    const FName Upgrades[]={TEXT("Spear.TemperedPoint"),TEXT("Staff.RunicFocus"),TEXT("Bow.DrawStrength"),TEXT("Sword.HonedEdge")};
    for(int32 CharacterIndex=0;CharacterIndex<4;++CharacterIndex)
    {
        RoguePowerAcquisitionTests::FWorld F;if(!TestTrue(TEXT("Isolated opening for ")+Characters[CharacterIndex].ToString(),F.Initialize(Characters[CharacterIndex])))return false;
        auto* Mode=F.Mode;auto* D=Mode->Divinity.Get();auto* Ledger=Mode->PowerScrolls.Get();
        const auto Weapon=F.Hero->GetActiveWeapon();const auto& Definitions=D->GetDefinitions();
        TestEqual(TEXT("Every character begins with zero acquired powers"),D->GetAcquiredPowerCount(),0);
        TestTrue(TEXT("Every character retains a free weapon attack"),!D->GetWeaponPowerId(Weapon).IsNone());
        Mode->AddExperience(FMath::CeilToInt(Mode->ExperienceForNext/.75));
        if(!TestTrue(TEXT("The opening XP threshold gives an ordinary upgrade draft"),Mode->Phase==ERoguePhase::ChoosingBoon&&D->GetChoiceSource()==ERogueChoiceSource::LevelUp))return false;
        for(int32 Index:Mode->BoonChoices)TestTrue(TEXT("Opening level offers cannot introduce independent powers"),D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp)&&
            (D->GetCategory(Definitions[Index].Id)!=ERoguePowerCategory::Power||Mode->BoonRank(Index)>0));
        const int32 Upgrade=D->FindPower(Upgrades[CharacterIndex]);
        if(!TestTrue(TEXT("Its weapon upgrade remains eligible before any power scroll"),D->IsEligibleForChoice(Upgrade,ERogueChoiceSource::LevelUp)))return false;
        Mode->BoonChoices={Upgrade};Mode->BoonChoiceRarities={ERogueRarity::Common};Mode->ChooseBoon(0);
        TestEqual(TEXT("Actual level selection advances the separate weapon"),Mode->BoonRank(Upgrade),1);
        TestEqual(TEXT("Weapon advancement does not acquire a power"),D->GetAcquiredPowerCount(),0);
        TestEqual(TEXT("Weapon advancement does not spend a scroll"),Ledger->GetCollectedCount(),0);
        TSet<FName> Acquired;
        for(int32 Reward=0;Reward<6;++Reward)
        {
            int64 Id=0;
            if(Reward<2)Id=Ledger->GetExplorationRewardId(Reward);
            else
            {
                Id=Ledger->GetEncounterRewardId(Reward-2);
                TestTrue(TEXT("Each designated encounter contributes its one reward"),Ledger->AwardEncounterReward(Reward-2,F.Hero->GetActorLocation()+FVector(400,0,0)));
            }
            ARoguePickup* Pickup=F.Approach(Id);if(!TestNotNull(TEXT("An earned scroll materializes for physical collection"),Pickup))return false;
            Mode->Experience=1;F.Hero->Health=F.Hero->Stats.MaxHealth*.4f;
            const float Health=F.Hero->Health;const int32 Level=Mode->Level;const int64 XP=Mode->Experience;
            if(!TestTrue(TEXT("The actual pickup opens the acquisition menu"),Pickup->TryCollect()&&Mode->ActivePowerScrollId==Id&&Mode->Phase==ERoguePhase::ChoosingBoon))return false;
            TestTrue(TEXT("Draft has one to three options"),Mode->BoonChoices.Num()>0&&Mode->BoonChoices.Num()<=3);
            TSet<int32> Unique;
            for(int32 Index:Mode->BoonChoices)
            {
                Unique.Add(Index);
                TestTrue(TEXT("Every physical pickup card is an eligible unowned independent power"),D->IsEligibleForChoice(Index,ERogueChoiceSource::PowerScroll)&&Mode->BoonRank(Index)==0&&D->GetCategory(Definitions[Index].Id)==ERoguePowerCategory::Power);
            }
            TestEqual(TEXT("Acquisition options are distinct"),Unique.Num(),Mode->BoonChoices.Num());
            const FName Selected=Definitions[Mode->BoonChoices[0]].Id;
            Mode->ChooseBoon(0);Acquired.Add(Selected);
            TestTrue(TEXT("Selection consumes its exact reward and returns to play"),Ledger->IsConsumed(Id)&&Mode->ActivePowerScrollId==0&&Mode->Phase==ERoguePhase::Playing);
            TestEqual(TEXT("Each selection fills exactly one slot"),D->GetAcquiredPowerCount(),Reward+1);
            TestEqual(TEXT("Each selection consumes exactly one opportunity"),Ledger->GetCollectedCount(),Reward+1);
            TestEqual(TEXT("Scroll selection does not award run XP"),Mode->Experience,XP);
            TestEqual(TEXT("Scroll selection does not grant a run level"),Mode->Level,Level);
            TestTrue(TEXT("Scroll selection does not perform level-up healing"),FMath::IsNearlyEqual(F.Hero->Health,Health,.001f));
            Mode->ChooseBoon(0);TestEqual(TEXT("Repeated selection input cannot grant another power"),D->GetAcquiredPowerCount(),Reward+1);
            TestTrue(TEXT("The selected weapon remains unchanged"),F.Hero->GetActiveWeapon()==Weapon);
            TestEqual(TEXT("Its upgrade progression remains intact"),Mode->BoonRank(Upgrade),1);
        }
        TestEqual(TEXT("The complete acquired build has six distinct powers"),Acquired.Num(),6);
        TArray<FRoguePowerScrollMarker> Markers;Ledger->GetMarkers(Markers);TestEqual(TEXT("All collected rewards remove all markers"),Markers.Num(),0);
        Mode->GrantRunLevels(2);
        for(int32 Pending=0;Pending<2;++Pending)
        {
            if(!TestTrue(TEXT("Bonus levels use the ordinary upgrade draft"),Mode->Phase==ERoguePhase::ChoosingBoon&&D->GetChoiceSource()==ERogueChoiceSource::LevelUp))return false;
            for(int32 Index:Mode->BoonChoices)TestTrue(TEXT("Every bonus-level option respects acquired ownership"),D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp));
            Mode->ChooseBoon(0);
        }
        TestEqual(TEXT("Both bonus levels leave the six-power budget unchanged"),D->GetAcquiredPowerCount(),6);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerAcquisitionQueueTest,"ProjectRogue.PowerScrolls.CancelReopenDeferredXPAndOverlappingRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerAcquisitionQueueTest::RunTest(const FString& Parameters)
{
    RoguePowerAcquisitionTests::FWorld F;if(!TestTrue(TEXT("Isolated queued acquisition world"),F.Initialize()))return false;
    auto* M=F.Mode;auto* D=M->Divinity.Get();auto* Ledger=M->PowerScrolls.Get();const int64 FirstId=Ledger->GetExplorationRewardId(0);
    auto* Scroll=F.Approach(FirstId);if(!TestNotNull(TEXT("First physical scroll"),Scroll))return false;
    auto* XP=F.World->SpawnActor<ARoguePickup>(F.Hero->GetActorLocation(),FRotator::ZeroRotator);XP->InitializeExperience(FMath::CeilToInt(M->ExperienceForNext/.75));
    if(!TestTrue(TEXT("Scroll pickup wins the first simultaneous collection"),Scroll->TryCollect()))return false;
    const TArray<int32> Draft=M->BoonChoices;const TArray<ERogueRarity> Rarities=M->BoonChoiceRarities;const int32 Seed=M->RunRandom.GetCurrentSeed();
    TestFalse(TEXT("The simultaneous XP pickup waits rather than overwriting the draft"),XP->TryCollect());
    TestFalse(TEXT("Waiting XP is not consumed"),XP->IsConsumed());
    M->CancelPowerScrollChoice();
    TestTrue(TEXT("Cancel safely returns to play with the scroll unspent"),M->Phase==ERoguePhase::Playing&&Ledger->IsAvailable(FirstId)&&D->GetAcquiredPowerCount()==0);
    F.Hero->SetActorLocation(Scroll->GetActorLocation()+FVector(140,0,0));Ledger->RefreshPresentation();F.Hero->SetActorLocation(Scroll->GetActorLocation());
    if(!TestTrue(TEXT("Re-entering the pickup opens its stored draft"),Scroll->TryCollect()))return false;
    TestTrue(TEXT("Reopening preserves exact card IDs and rarities"),M->BoonChoices==Draft&&M->BoonChoiceRarities==Rarities);
    TestEqual(TEXT("Closing and reopening provides no free reroll"),M->RunRandom.GetCurrentSeed(),Seed);
    M->CancelPowerScrollChoice();
    TestTrue(TEXT("Deferred physical XP now collects normally"),XP->TryCollect());
    TestTrue(TEXT("The deferred level opens an upgrade draft"),M->Phase==ERoguePhase::ChoosingBoon&&D->GetChoiceSource()==ERogueChoiceSource::LevelUp);
    TestFalse(TEXT("A scroll cannot overwrite the pending ordinary level"),M->BeginPowerScrollChoice(FirstId));
    M->ChooseBoon(0);F.Hero->SetActorLocation(Scroll->GetActorLocation()+FVector(140,0,0));Ledger->RefreshPresentation();F.Hero->SetActorLocation(Scroll->GetActorLocation());
    if(!TestTrue(TEXT("Original scroll survives the intervening level"),Scroll->TryCollect()))return false;
    TestTrue(TEXT("Eligible stored options are retained after that level"),M->BoonChoices==Draft&&M->BoonChoiceRarities==Rarities);
    const int64 SecondId=Ledger->GetEncounterRewardId(0);
    Ledger->AwardEncounterReward(0,F.Hero->GetActorLocation());Ledger->RefreshPresentation();
    TestFalse(TEXT("An overlapping second reward cannot overwrite an active scroll"),M->BeginPowerScrollChoice(SecondId));
    M->ChooseBoon(0);
    TestTrue(TEXT("The second reward is still available after the first resolves"),Ledger->IsAvailable(SecondId));
    if(!TestTrue(TEXT("The overlapping second reward opens next"),M->BeginPowerScrollChoice(SecondId)))return false;
    M->ChooseBoon(0);
    TestEqual(TEXT("Two rewards are consumed through two separate selections"),Ledger->GetCollectedCount(),2);
    TestEqual(TEXT("The intervening ordinary level adds no third independent power"),D->GetAcquiredPowerCount(),2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollMarkerLayoutTest,"ProjectRogue.PowerScrolls.EdgeMarkersHideAndStayAtScreenEdge",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollMarkerLayoutTest::RunTest(const FString& Parameters)
{
    for(const FIntPoint Resolution:{FIntPoint(1600,900),FIntPoint(1920,1080),FIntPoint(1440,1080)})
    {
        const float Scale=FMath::Min(Resolution.X/1440.f,Resolution.Y/900.f);
        const FVector2D Origin((Resolution.X-1440*Scale)*.5f,(Resolution.Y-900*Scale)*.5f);
        const FBox2D View(-Origin/Scale,(FVector2D(Resolution)-Origin)/Scale);
        const FVector2D Center=View.GetCenter();
        TArray<FBox2D> Occupied={FBox2D(FVector2D(1200,0),FVector2D(1440,275)),FBox2D(FVector2D(640,0),FVector2D(800,83)),
            FBox2D(FVector2D(8,0),FVector2D(580,110)),FBox2D(FVector2D(350,735),FVector2D(1090,865)),FBox2D(FVector2D(70,870),FVector2D(1370,900))};
        FBox2D Bounds;
        TestFalse(TEXT("Visible pickup has no edge marker"),RoguePowerScrollMarkerLayout::Place(Center,View,62,Occupied,Bounds));
        TestFalse(TEXT("A pickup exactly on screen boundary is still visible"),RoguePowerScrollMarkerLayout::Place(FVector2D(View.Max.X,Center.Y),View,62,Occupied,Bounds));
        const FVector2D Directions[]={FVector2D(1,-1),FVector2D(1,-1),FVector2D(1,-1),FVector2D(0,-1),FVector2D(0,1),FVector2D(-1,0)};
        for(int32 I=0;I<6;++I)
        {
            const float Extent=I<2?62:46;
            const FVector2D Target=Center+Directions[I].GetSafeNormal()*10000.f;
            if(!TestTrue(TEXT("Every uncollected destination fits despite overlapping directions"),RoguePowerScrollMarkerLayout::Place(Target,View,Extent,Occupied,Bounds)))return false;
            TestTrue(TEXT("The full icon remains within the actual viewport"),View.IsInsideOrOn(Bounds.Min)&&View.IsInsideOrOn(Bounds.Max));
            TestTrue(TEXT("Every icon has comfortable screen margins"),Bounds.Min.X>=View.Min.X+17.9&&Bounds.Min.Y>=View.Min.Y+17.9&&Bounds.Max.X<=View.Max.X-17.9&&Bounds.Max.Y<=View.Max.Y-5.9);
            FVector2D Baseline;RoguePowerScrollMarkerLayout::Point(FMath::Atan2(Target.Y-Center.Y,Target.X-Center.X),View,Extent,{},Baseline);
            TestTrue(TEXT("HUD avoidance keeps the marker close to its stable screen edge"),FVector2D::Distance(Baseline,Bounds.GetCenter())<=24.01);
            TestTrue(TEXT("Marker remains on the edge facing its destination"),FVector2D::DotProduct(Bounds.GetCenter()-Center,Target-Center)>0);
            TestTrue(TEXT("Combat reward uses the smaller footprint"),Bounds.GetSize().Equals(FVector2D(Extent),.01));
        }
        TArray<FBox2D> FullyCovered={View};
        TestFalse(TEXT("A fully obstructed edge fails safely without overlapping the HUD"),RoguePowerScrollMarkerLayout::Place(Center+FVector2D(10000,0),View,46,FullyCovered,Bounds));
    }
    return true;
}
#endif

