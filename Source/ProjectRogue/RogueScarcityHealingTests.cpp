#if WITH_DEV_AUTOMATION_TESTS
#include "RogueHero.h"
#include "RogueHealingBalance.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RoguePickup.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityHealingTest,"ProjectRogue.Scarcity.FractionalHealingBudgetsLevelsAndHearts",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityHealingTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    auto* Profile=NewObject<URogueProgression>(Instance);Mode->Progression=Profile;Mode->Hero=Hero;Hero->Mode=Mode;
    Profile->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();
    TestFalse(TEXT("Healing fixture cannot write the human profile"),Profile->IsPersistentProfile());
    auto Reset=[&]()
    {
        Mode->Phase=ERoguePhase::Playing;Mode->bVictoryPending=false;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->Divinity->Reset();Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Health=50.f;
        Hero->AttackCountdown=10000.f;Mode->RunReport->BeginRun(Mode);
    };
    Reset();Hero->RestoreLife(.1f,TEXT("Test.Decimal"));
    TestTrue(TEXT("A tenth restores a tenth, not zero or one whole Life"),FMath::IsNearlyEqual(Hero->Health,50.1f,.0001f));
    Hero->RestoreLife(-1.f,TEXT("Test.Decimal"));Hero->RestoreLife(std::numeric_limits<float>::quiet_NaN(),TEXT("Test.Decimal"));
    TestTrue(TEXT("Negative and nonfinite values cannot alter Life"),FMath::IsNearlyEqual(Hero->Health,50.1f,.0001f));
    Mode->Phase=ERoguePhase::Paused;Hero->RestoreLife(9.f,TEXT("Test.Decimal"));
    TestTrue(TEXT("Paused healing is rejected"),FMath::IsNearlyEqual(Hero->Health,50.1f,.0001f));
    Mode->Phase=ERoguePhase::Playing;Hero->Health=0;Hero->RestoreLife(9.f,TEXT("Test.Decimal"));
    TestEqual(TEXT("Healing cannot resurrect the hero"),Hero->Health,0.f);
    for(int32 FPS:{30,60,144})
    {
        Reset();Hero->Stats.MaxHealth=5000;Hero->Health=4000;
        for(int32 Frame=0;Frame<FPS*100;++Frame)Hero->RestoreLife(.1f/FPS,TEXT("Objective.AmbrosialSpring"));
        TestTrue(FString::Printf(TEXT("100s at %dfps restores exactly ten Life, including high-health float precision"),FPS),FMath::IsNearlyEqual(Hero->Health,4010.f,.001f));
        TestTrue(TEXT("Report conserves actual fractional restoration"),FMath::IsNearlyEqual(Mode->RunReport->GetSummary().TotalHealing,10.,.001));
    }
    Reset();Hero->Health=99.8f;Hero->RestoreLife(1.f,TEXT("Test.Overheal"));Hero->RestoreLife(1.f,TEXT("Test.Overheal"));
    TestEqual(TEXT("Healing stops at Maximum Life"),Hero->Health,100.f);
    TestTrue(TEXT("Report excludes overflow and full-Life attempts"),FMath::IsNearlyEqual(Mode->RunReport->GetSummary().TotalHealing,.2,.0001));
    Reset();Hero->Stats.KillHeal=100;
    for(int I=0;I<540;++I)Hero->ReceiveKill();
    TestEqual(TEXT("540 simultaneous kills share one half-Life maximum recovery"),Hero->Health,50.5f);
    Mode->Phase=ERoguePhase::Paused;Hero->Tick(100);Mode->Phase=ERoguePhase::Playing;Hero->ReceiveKill();
    TestEqual(TEXT("Pause cannot expire the kill recovery cooldown"),Hero->Health,50.5f);
    Hero->Tick(7.9f);Hero->ReceiveKill();TestEqual(TEXT("Kill recovery cannot trigger early"),Hero->Health,50.5f);
    Hero->Tick(.11f);Hero->ReceiveKill();TestEqual(TEXT("A later eligible kill restores only the bounded amount"),Hero->Health,51.f);
    Reset();Hero->Stats.DodgeHeal=100;Hero->TryDodge();
    TestEqual(TEXT("A successful dodge heals no more than half a Life"),Hero->Health,50.5f);
    Hero->DodgeRemaining=0;Hero->DodgeCharges=1;Hero->TryDodge();
    TestEqual(TEXT("Even forced charge refresh cannot bypass the twelve-second healing budget"),Hero->Health,50.5f);
    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("Seafoam"))]=3;Hero->Stats.CooldownMultiplier=.01f;
    Mode->Divinity->Tick(.01f);const float FirstSeafoam=Hero->Health;
    TestTrue(TEXT("Rank-three common Seafoam restores exactly three tenths"),FMath::IsNearlyEqual(FirstSeafoam,50.3f,.0001f));
    for(int I=0;I<540;++I)Mode->Divinity->Tick(.01f);
    TestEqual(TEXT("Cooldown stat and repeated divinity dispatch cannot multiply Seafoam healing"),Hero->Health,FirstSeafoam);
    Hero->Tick(20.01f);Mode->Divinity->Tick(.01f);
    TestTrue(TEXT("Seafoam becomes eligible after its real twenty-second healing budget"),FMath::IsNearlyEqual(Hero->Health,50.6f,.0001f));
    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("CrimsonFeast"))]=3;
    for(int I=0;I<540;++I)Mode->Divinity->OnEnemyKilled(FVector::ZeroVector,true,false,false);
    TestTrue(TEXT("540 bleeding deaths award one Crimson Feast recovery, not one per target"),FMath::IsNearlyEqual(Hero->Health,50.3f,.0001f));
    const auto* Crimson=Mode->RunReport->GetSummary().Healing.FindByPredicate([](const auto& E){return E.SourceId==TEXT("Power.CrimsonFeast");});
    TestTrue(TEXT("Crimson Feast has its own actual healing attribution"),Crimson&&Crimson->Applications==1&&FMath::IsNearlyEqual(Crimson->Life,.3,.0001));
    Reset();Hero->RefreshStats();const float Maximum=Hero->Stats.MaxHealth;Hero->Health=40;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("Bulwark"))]=1;Hero->RefreshStats();
    TestTrue(TEXT("A Maximum Life upgrade grows capacity without healing"),Hero->Stats.MaxHealth>Maximum&&Hero->Health==40.f);
    Hero->RefreshStats();TestEqual(TEXT("Repeated stat rebuilds cannot heal"),Hero->Health,40.f);
    Reset();Mode->GrantRunLevels(1);
    TestEqual(TEXT("Earning a level does not heal before choosing"),Hero->Health,50.f);
    TestTrue(TEXT("An ordinary level still offers an upgrade"),Mode->Phase==ERoguePhase::ChoosingBoon&&!Mode->BoonChoices.IsEmpty());
    Mode->ChooseBoon(0);TestEqual(TEXT("Choosing a level upgrade does not heal"),Hero->Health,50.f);
    Reset();const auto& Definitions=URogueDivinity::GetDefinitions();
    for(int I=0;I<Definitions.Num();++I){Mode->BoonRanks[I]=Definitions[I].MaxRank;Mode->BoonRarities[I]=ERogueRarity::Legendary;}
    // Leave the repeatable Lunar Volley track unavailable in this finite pool.
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("MoonScythe"))]=0;
    Mode->GrantRunLevels(1);
    TestTrue(TEXT("An exhausted level pool returns to gameplay without a healing fallback"),Mode->Phase==ERoguePhase::Playing&&Hero->Health==50.f);
    Reset();Hero->Stats.MaxHealth=200;Hero->Health=50;Hero->Stats.HealthPickupMultiplier=1.5f;
    auto* Heart=World->SpawnActor<ARoguePickup>();Heart->InitializeHeart();
    TestTrue(TEXT("Heart remains collectible through its actual reward path"),Heart->TryCollect());
    TestEqual(TEXT("Requested heart exception retains fifteen percent and original talent multiplier"),Hero->Health,95.f);
    TestFalse(TEXT("Heart cannot be claimed twice"),Heart->TryCollect());
    TestTrue(TEXT("Heart restoration is attributed separately"),Mode->RunReport->GetSummary().Healing.ContainsByPredicate([](const auto& E){return E.SourceId==TEXT("Pickup.Heart")&&FMath::IsNearlyEqual(E.Life,45.,.001);}));
    Hero->ResetForRun();TestEqual(TEXT("A new run still starts at full Life"),Hero->Health,Hero->Stats.MaxHealth);
    TestTrue(TEXT("A new run clears healing cooldowns and rounding remainder"),Hero->HealingCooldowns.IsEmpty()&&Hero->HealingRoundingRemainder==0.0);
    return true;
}
#endif
