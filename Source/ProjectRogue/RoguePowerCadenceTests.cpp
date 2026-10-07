#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RoguePowerUpgrades.h"
#include "RoguePowerAscension.h"
#include "RogueNumberFormatting.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueCadenceTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Phase=ERoguePhase::Preparation;
        Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();Mode->MaximumEnemies=0;Mode->Level=20;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();Mode->Hero->Stats=FRogueStats();Mode->Phase=ERoguePhase::Playing;
    }
    void Clear()
    {
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();Mode->Hero->Stats=FRogueStats();Mode->Phase=ERoguePhase::Playing;Mode->bRunOverviewOpen=false;
    }
    bool Buy(FName Id,ERogueRarity Quality=ERogueRarity::Common)
    {
        Mode->Phase=ERoguePhase::ChoosingBoon;Mode->BoonChoices={URogueDivinity::FindPower(Id)};Mode->BoonChoiceRarities={Quality};
        return Mode->Divinity->AcquireChoice(0);
    }
    void Give(FName Id,int32 Rank=1,ERogueRarity Quality=ERogueRarity::Common)
    {const int32 I=URogueDivinity::FindPower(Id);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Quality;}
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerCadencePreviewTest,"ProjectRogue.Divinity.CadencePreviewAndRealTiming",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerCadencePreviewTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FName Thunder=TEXT("Thunderbolt"),Swift=TEXT("PowerUpgrade.Thunderbolt.Cadence");
    W.Give(Thunder);M->Hero->Stats.CooldownMultiplier=.7f;
    M->BoonChoices={D->FindPower(Thunder)};M->BoonChoiceRarities={ERogueRarity::Rare};
    const auto Ranks=M->BoonRanks;const auto Rarities=M->BoonRarities;const int32 Seed=M->RunRandom.GetCurrentSeed();
    const float Before=D->GetPowerCadenceSeconds(Thunder),Next=D->GetPowerCadenceSeconds(Thunder,Thunder,2,ERogueRarity::Rare);
    const FString Preview=D->DescribeChoice(0);
    TestTrue(TEXT("Parent damage and rarity purchase visibly shortens its actual interval"),Next<Before&&Preview.Contains(RogueNumberFormatting::SecondsComparison(Before,Next)));
    TestTrue(TEXT("Preview is pure, including cadence investment and random draft state"),Ranks==M->BoonRanks&&Rarities==M->BoonRarities&&Seed==M->RunRandom.GetCurrentSeed()&&D->GetPowerCadenceInvestment(Thunder)==0.);
    TestTrue(TEXT("The previewed parent purchase commits"),W.Buy(Thunder,ERogueRarity::Rare));
    TestTrue(TEXT("Committed cadence equals preview"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Thunder),Next,.00001f));
    M->Phase=ERoguePhase::Playing;D->Tick(.01f);
    TestTrue(TEXT("Actual automatic cast schedules the previewed interval"),FMath::IsNearlyEqual(D->GetCooldownRemaining(Thunder),Next,.0001f));
    const float SpeedNext=D->GetPowerCadenceSeconds(Thunder,Swift,1,ERogueRarity::Rare);
    TestTrue(TEXT("Dedicated speed upgrade commits as well as general investment"),W.Buy(Swift,ERogueRarity::Rare));
    TestTrue(TEXT("Dedicated speed plus investment is applied exactly once"),SpeedNext<Next&&FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Thunder),SpeedNext,.00001f));
    W.Clear();W.Give(TEXT("BirdSwarm"));
    const FName BirdDamage=TEXT("PowerUpgrade.BirdSwarm.Strength");
    const float BirdNext=D->GetPowerCadenceSeconds(TEXT("BirdSwarm"),BirdDamage,1,ERogueRarity::Common);
    TestTrue(TEXT("Bird damage investment commits"),W.Buy(BirdDamage));M->Phase=ERoguePhase::Playing;
    D->Tick(BirdNext-.002f);TestEqual(TEXT("Flock waits until its improved period"),D->GetPanSnapshot().BirdPulseCount,0);
    D->Tick(.003f);TestEqual(TEXT("Flock actually pulses at the damage upgrade's faster cadence"),D->GetPanSnapshot().BirdPulseCount,1);
    W.Clear();W.Give(TEXT("AsphodelLegion"));
    const FName SummonDamage=TEXT("PowerUpgrade.AsphodelLegion.Strength");M->Hero->Stats.SummonAttackSpeedMultiplier=1.5f;
    const float SummonNext=D->GetPowerCadenceSeconds(TEXT("AsphodelLegion"),SummonDamage,1,ERogueRarity::Rare);
    TestTrue(TEXT("Summon damage investment commits"),W.Buy(SummonDamage,ERogueRarity::Rare));M->Phase=ERoguePhase::Playing;
    D->Tick(.81f);M->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
    ARogueSummon* Warrior=nullptr;
    for(TActorIterator<ARogueSummon> It(W.World);It;++It)if(It->IsActive()&&It->GetSourceId()==TEXT("AsphodelLegion")){Warrior=*It;break;}
    if(TestNotNull(TEXT("The invested power has a live summon"),Warrior))
        TestTrue(TEXT("Live summon attack rate inherits damage purchase once"),FMath::IsNearlyEqual(Warrior->GetBaseRequest().AttackInterval/1.5f,SummonNext,.0001f));
    TestTrue(TEXT("Useful interval precision survives close timings"),RogueNumberFormatting::SecondsComparison(.301f,.299f).Contains(TEXT("0.301s → 0.299s")));
    W.Clear();W.Give(TEXT("FleetFoot"));W.Give(TEXT("QuickHands"));M->Hero->RefreshStats();
    const FName Stolen=TEXT("StolenTime");const float StolenNext=D->GetPowerCadenceSeconds(Stolen,Stolen,1,ERogueRarity::Legendary);
    M->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices(ERogueChoiceSource::PowerScroll);
    TestTrue(TEXT("Stolen Time still acquires through its real source"),W.Buy(Stolen,ERogueRarity::Legendary));M->Hero->RefreshStats();
    TestTrue(TEXT("Acquisition preview applies Stolen Time global cooldown once"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Stolen),StolenNext,.00001f));
    TestEqual(TEXT("Legendary acquisition grants no investment"),D->GetPowerCadenceImprovementCount(Stolen),int64(0));
    W.Clear();W.Give(TEXT("SoulHarvest"));W.Give(TEXT("PowerReach.SoulHarvest"),1,ERogueRarity::Legendary);
    M->Hero->Stats.SummonDurationMultiplier=2.f;
    TestTrue(TEXT("Harvest lifetime preview includes both source specialization and owner duration"),
        D->DescribePower(D->FindPower(TEXT("SoulHarvest"))).Contains(TEXT("for 30s")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerCadenceChoicesTest,"ProjectRogue.Divinity.CadenceMeaningfulOffersAndControls",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerCadenceChoicesTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FName Parent=TEXT("Thunderbolt"),Upgrade=TEXT("PowerUpgrade.Thunderbolt.Cadence");const int32 I=D->FindPower(Upgrade);
    TestFalse(TEXT("Meaningful predicate cannot bypass parent ownership"),D->HasMeaningfulUpgrade(I,ERogueRarity::Legendary));
    M->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices(ERogueChoiceSource::PowerScroll);
    TestTrue(TEXT("Initial acquisition succeeds through Scroll source"),W.Buy(Parent));
    TestEqual(TEXT("Acquisition is not cadence investment"),D->GetPowerCadenceImprovementCount(Parent),int64(0));
    TestEqual(TEXT("Acquisition is not Evolution progress"),D->GetEvolutionImprovementCount(Parent),0);
    D->ChoiceCharges.Add(TEXT("BlessingLock"),4);D->ChoiceCharges.Add(TEXT("BlessingReroll"),4);
    M->BoonChoices={I};M->BoonChoiceRarities={ERogueRarity::Common};TestTrue(TEXT("Offer can be locked"),D->LockChoice(0));
    D->GenerateChoices();D->RerollChoices();
    TestEqual(TEXT("Locking and rerolling grant no investment"),D->GetPowerCadenceImprovementCount(Parent),int64(0));
    TestTrue(TEXT("Committed locked upgrade counts exactly once"),W.Buy(Upgrade));
    TestEqual(TEXT("Exactly one purchase was recorded"),D->GetPowerCadenceImprovementCount(Parent),int64(1));
    TestFalse(TEXT("Double confirmation cannot buy a cleared draft"),D->AcquireChoice(0));
    W.Give(Parent,0);TestFalse(TEXT("Stale owned child cannot bypass missing parent"),W.Buy(Upgrade));W.Give(Parent);
    TestEqual(TEXT("Rejected actions do not change investment"),D->GetPowerCadenceImprovementCount(Parent),int64(1));
    TestTrue(TEXT("A small but real offensive interval improvement remains eligible"),D->HasMeaningfulUpgrade(I,ERogueRarity::Common));
    W.Give(Upgrade,3,ERogueRarity::Legendary);TestFalse(TEXT("A max-rank max-rarity card remains a no-op"),D->HasMeaningfulUpgrade(I,ERogueRarity::Legendary));
    const float Period=D->GetPowerCadenceSeconds(Parent);
    TestTrue(TEXT("Shared passive remains available"),W.Buy(TEXT("QuickHands")));
    TestEqual(TEXT("Shared passive does not invest in an unrelated power"),D->GetPowerCadenceSeconds(Parent),Period);
    TestEqual(TEXT("Shared passive remains outside Evolution"),D->GetEvolutionImprovementCount(TEXT("QuickHands")),0);
    W.Clear();W.Give(Parent);
    const float PendingNext=D->GetPowerCadenceSeconds(Parent,Upgrade,1,ERogueRarity::Common);
    D->Timers.Add(Parent,D->GetPowerCadenceSeconds(Parent)*.75f);
    D->Timers.Add(TEXT("RespiteHealing"),21.f);D->Timers.Add(TEXT("FrostNova"),2.f);
    TestTrue(TEXT("Upgrade during a pending cast commits"),W.Buy(Upgrade));
    TestTrue(TEXT("Pending cast retains exactly its earned progress at the new interval"),FMath::IsNearlyEqual(D->GetCooldownRemaining(Parent),PendingNext*.75f,.00001f));
    TestEqual(TEXT("Purchase does not advance another power's clock"),D->GetCooldownRemaining(TEXT("FrostNova")),2.f);
    TestEqual(TEXT("Purchase does not accelerate protected healing"),D->GetCooldownRemaining(TEXT("RespiteHealing")),21.f);
    W.Clear();W.Give(TEXT("BirdSwarm"));D->BirdAccumulator=.4f;
    const FName BirdDamage=TEXT("PowerUpgrade.BirdSwarm.Strength");
    const float BirdNext=D->GetPowerCadenceSeconds(TEXT("BirdSwarm"),BirdDamage,1,ERogueRarity::Common);
    TestTrue(TEXT("Pending flock upgrade commits"),W.Buy(BirdDamage));
    TestTrue(TEXT("Pending flock pulse preserves its completed fraction"),FMath::IsNearlyEqual(D->GetPanSnapshot().BirdTickRemaining,.6f*BirdNext,.00001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAllPowerCadenceTest,"ProjectRogue.Divinity.AllPowerCadenceInvestmentsAndRarity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAllPowerCadenceTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();int32 Parents=0;
    for(const auto& Definition:D->GetDefinitions())
    {
        if(D->GetCategory(Definition.Id)!=ERoguePowerCategory::Power)continue;
        ++Parents;W.Clear();W.Give(Definition.Id);
        // All 38 sources have a real period: cast, pulse, summon attack, weapon
        // trigger average, or orbit. Each attached family's purchase must shorten it.
        for(const auto& Upgrade:RoguePowerUpgrades::GetDefinitions())
        {
            if(Upgrade.ParentId!=Definition.Id)continue;
            const float Before=D->GetPowerCadenceSeconds(Definition.Id);
            const float Expected=D->GetPowerCadenceSeconds(Definition.Id,Upgrade.Id,1,ERogueRarity::Rare);
            M->BoonChoices={D->FindPower(Upgrade.Id)};M->BoonChoiceRarities={ERogueRarity::Rare};
            const FString Preview=D->DescribeChoice(0);
            TestTrue(*FString::Printf(TEXT("%s has a visible faster attached-upgrade interval"),*Upgrade.Id.ToString()),Before>0.f&&Expected<Before&&Preview.Contains(RogueNumberFormatting::SecondsComparison(Before,Expected)));
            TestTrue(*FString::Printf(TEXT("%s commits"),*Upgrade.Id.ToString()),W.Buy(Upgrade.Id,ERogueRarity::Rare));
            TestTrue(TEXT("Every committed family exactly matches its pure preview"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Definition.Id),Expected,.00001f));
            W.Give(Upgrade.Id,Upgrade.MaxRank,ERogueRarity::Rare);
            const float BeforeRarity=D->GetPowerCadenceSeconds(Definition.Id);
            const float RarityNext=D->GetPowerCadenceSeconds(Definition.Id,Upgrade.Id,Upgrade.MaxRank,ERogueRarity::Legendary);
            TestTrue(TEXT("A rarity-only promotion shortens timing"),RarityNext<BeforeRarity&&W.Buy(Upgrade.Id,ERogueRarity::Legendary));
            TestTrue(TEXT("Rarity-only commit matches its preview"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Definition.Id),RarityNext,.00001f));
        }
        TestEqual(TEXT("All child investment keeps one acquired slot"),D->GetAcquiredPowerCount(),1);
    }
    TestEqual(TEXT("Complete independent power coverage"),Parents,38);
    W.Clear();W.Give(TEXT("WarCry"));const float WarBefore=D->GetPowerCadenceSeconds(TEXT("WarCry"));
    TestTrue(TEXT("Timed passive improves its own repeat period"),W.Buy(TEXT("WarCry"))&&D->GetPowerCadenceSeconds(TEXT("WarCry"))<WarBefore);
    TestEqual(TEXT("Timed passive never becomes Evolution-eligible"),D->GetEvolutionImprovementCount(TEXT("WarCry")),0);
    W.Clear();M->Hero->RefreshStats();const FName Weapon=D->GetWeaponPowerId(M->Hero->GetActiveWeapon());
    const FName WeaponDamage=TEXT("Spear.TemperedPoint");
    const float WeaponNext=D->GetPowerCadenceSeconds(Weapon,WeaponDamage,1,ERogueRarity::Rare);
    TestTrue(TEXT("Weapon damage attachment also invests in its own attack interval"),W.Buy(WeaponDamage,ERogueRarity::Rare));M->Hero->RefreshStats();
    TestTrue(TEXT("Weapon preview matches refreshed combat timing"),FMath::IsNearlyEqual(M->Hero->GetCombatStats().AttackInterval,WeaponNext,.00001f));
    TestEqual(TEXT("Weapon upgrade grants no acquired slot"),D->GetAcquiredPowerCount(),0);
    TestEqual(TEXT("Weapon upgrade grants no Evolution progress"),D->GetEvolutionImprovementCount(WeaponDamage),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUncappedCadenceTest,"ProjectRogue.Divinity.UncappedCadenceAcrossEvolutionAndRunReset",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueUncappedCadenceTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FName Moon=TEXT("MoonScythe"),Volley=TEXT("PowerEvolution.MoonScythe.TwinMoons");W.Give(Moon);
    for(int32 Purchase=1;Purchase<=24;++Purchase)
    {
        const float Before=D->GetPowerCadenceSeconds(Moon),Expected=D->GetPowerCadenceSeconds(Moon,Volley,Purchase,ERogueRarity::Common);
        M->BoonChoices={D->FindPower(Volley)};M->BoonChoiceRarities={ERogueRarity::Common};
        TestTrue(TEXT("Repeated count card shows a new real interval"),D->DescribeChoice(0).Contains(RogueNumberFormatting::SecondsComparison(Before,Expected)));
        TestTrue(TEXT("Repeated upgrade remains purchasable beyond three"),W.Buy(Volley));
        TestTrue(TEXT("Each repeat stays faster before and after Evolution"),Expected<Before&&FMath::IsNearlyEqual(D->GetMoonScytheProfile().Cooldown,Expected,.00001f));
        TestEqual(TEXT("Uncapped purchase count retains every commit"),D->GetPowerCadenceImprovementCount(Moon),int64(Purchase));
        TestEqual(TEXT("Evolution threshold remains three"),D->GetEvolutionImprovementCount(Moon),FMath::Min(3,Purchase));
        if(Purchase==3)
        {
            const auto Options=RoguePowerAscension::ForParent(Moon);D->DivineSparkCount=1;M->bInSanctuary=false;M->bRunOverviewOpen=true;M->Phase=ERoguePhase::Paused;
            TestTrue(TEXT("Three ordinary improvements still permit real Evolution"),Options.Num()>0&&D->TryAscend(Options[0]->Id));
            TestEqual(TEXT("Evolution spends exactly one Spark"),D->GetDivineSparkCount(),0);
            M->bRunOverviewOpen=false;
        }
    }
    const float OldMoon=D->GetPowerCadenceSeconds(Moon);W.Give(TEXT("FrostNova"));
    TestTrue(TEXT("Another owned power upgrades independently"),W.Buy(TEXT("FrostNova")));
    TestEqual(TEXT("Other-parent investment never accelerates Moon Scythe"),D->GetPowerCadenceSeconds(Moon),OldMoon);
    D->Reset();
    TestEqual(TEXT("Run reset clears cadence investment"),D->GetPowerCadenceImprovementCount(Moon),int64(0));
    TestEqual(TEXT("Run reset clears cadence weight"),D->GetPowerCadenceInvestment(Moon),0.);
    TestEqual(TEXT("Run reset clears Evolution separately"),D->GetEvolutionImprovementCount(Moon),0);
    W.Clear();W.Give(TEXT("SearingBrand"));D->PowerCadenceInvestment.Add(TEXT("SearingBrand"),8.);
    const FName Potency=TEXT("PowerMight.SearingBrand");
    const float BrandBefore=D->GetPowerCadenceSeconds(TEXT("SearingBrand"));
    const float BrandNext=D->GetPowerCadenceSeconds(TEXT("SearingBrand"),Potency,1,ERogueRarity::Legendary);
    TestTrue(TEXT("Even a late slower-recovery specialization nets a real cadence improvement"),BrandNext<BrandBefore);
    const FString BrandDescription=D->DescribeMasteryAt(Potency,1,ERogueRarity::Legendary);
    TestTrue(TEXT("Potency preview distinguishes its base penalty from faster final recovery"),
        BrandDescription.Contains(TEXT("base recovery time +42%"))&&BrandDescription.Contains(TEXT("shortens the final recovery")));
    D->RecordPowerCadenceImprovement(Potency,1,ERogueRarity::Legendary);W.Give(Potency,1,ERogueRarity::Legendary);
    TestTrue(TEXT("Specialization drawback compensation preview matches commit"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(TEXT("SearingBrand")),BrandNext,.00001f));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSwordCadenceExceptionsTest,"ProjectRogue.Divinity.SwordDamageReachDoNotImproveCadence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSwordCadenceExceptionsTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    M->Progression->SelectCharacter(TEXT("StyxWolf"));M->Hero->ResetForRun();
    const FName Parent=D->GetWeaponPowerId(ERogueWeapon::Sword);
    for(FName Id:{FName(TEXT("Sword.HonedEdge")),FName(TEXT("Sword.WideArc"))})
    {
        W.Clear();M->Hero->RefreshStats();
        const float Baseline=M->Hero->GetCombatStats().AttackInterval;
        const int32 Index=D->FindPower(Id),Maximum=D->GetDefinitions()[Index].MaxRank;
        for(int32 Rank=1;Rank<=Maximum;++Rank)
        {
            const auto Before=M->Hero->GetCombatStats();
            M->BoonChoices={Index};M->BoonChoiceRarities={ERogueRarity::Common};
            TestEqual(TEXT("Damage and reach purchase previews preserve basic timing"),D->GetPowerCadenceSeconds(Parent,Id,Rank,ERogueRarity::Common),Baseline);
            TestFalse(TEXT("Exempt upgrade never advertises a cadence gain"),D->DescribeChoice(0).Contains(TEXT("Time between basic attacks")));
            TestTrue(TEXT("Each real damage or reach purchase remains meaningful"),W.Buy(Id));
            M->Hero->RefreshStats();
            const auto After=M->Hero->GetCombatStats();
            TestEqual(TEXT("Initial and later exempt purchases preserve live attack interval"),After.AttackInterval,Baseline);
            TestTrue(TEXT("The stated damage or reach actually improves"),Id==TEXT("Sword.HonedEdge")?After.Damage>Before.Damage:After.PrimaryAttackRangeMultiplier>Before.PrimaryAttackRangeMultiplier);
        }
        TestEqual(TEXT("Rarity-only preview also keeps attack timing"),D->GetPowerCadenceSeconds(Parent,Id,Maximum,ERogueRarity::Legendary),Baseline);
        TestTrue(TEXT("Rarity-only damage or reach upgrade remains selectable"),W.Buy(Id,ERogueRarity::Legendary));
        M->Hero->RefreshStats();
        TestEqual(TEXT("Rarity promotion does not accelerate the weapon"),M->Hero->GetCombatStats().AttackInterval,Baseline);
        TestEqual(TEXT("No hidden cadence investment was recorded"),D->GetPowerCadenceImprovementCount(Parent),int64(0));
        const float MeasuredNext=D->GetPowerCadenceSeconds(Parent,TEXT("Sword.MeasuredCuts"),1,ERogueRarity::Common);
        TestTrue(TEXT("Measured Cuts retains its explicit attack-speed benefit"),W.Buy(TEXT("Sword.MeasuredCuts"))&&MeasuredNext<Baseline);
        M->Hero->RefreshStats();
        TestTrue(TEXT("Measured Cuts preview still matches real timing"),FMath::IsNearlyEqual(M->Hero->GetCombatStats().AttackInterval,MeasuredNext,.00001f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHopliteInnateRegenerationTest,"ProjectRogue.Combat.HopliteInnateRegenerationIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHopliteInnateRegenerationTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* Hero=M->Hero.Get();auto* Profile=M->Progression.Get();
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {
        W.Clear();Profile->SelectCharacter(Character);Profile->Equipped.Init(FGuid(),URogueProgression::GetEquipmentSlotCount());
        Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());Hero->ResetForRun();
        const float Expected=Profile->GetCharacterDefinition()->BaseStats.HealthRegenerationPerSecond+(Character==TEXT("FallenHoplite")?.5f:0.f);
        TestEqual(TEXT("Only the Hoplite gains exactly half a Life per second over his authored baseline"),Hero->Stats.HealthRegenerationPerSecond,Expected);
        for(int32 FPS:{30,60,144})
        {
            Hero->ResetForRun();Hero->Health=20.f;M->Phase=ERoguePhase::Playing;
            for(int32 Frame=0;Frame<FPS*4;++Frame)Hero->Tick(1.f/FPS);
            TestTrue(TEXT("Character regeneration is fractional and independent of frame rate"),FMath::IsNearlyEqual(Hero->Health,20.f+4.f*Expected,.001f));
        }
        Hero->Stats.HealthRegenerationPerSecond+=.2f;Hero->Health=20.f;Hero->Tick(1.f);
        TestTrue(TEXT("Other regeneration additions remain additive to the character baseline"),FMath::IsNearlyEqual(Hero->Health,20.f+Expected+.2f,.001f));
        M->Phase=ERoguePhase::Paused;const float BeforePause=Hero->Health;Hero->Tick(3.f);
        TestEqual(TEXT("Regeneration does not run while paused"),Hero->Health,BeforePause);
        M->Phase=ERoguePhase::Playing;Hero->Health=0;Hero->Tick(2.f);TestEqual(TEXT("Innate regeneration cannot revive a dead hero"),Hero->Health,0.f);
        Hero->Health=Hero->Stats.MaxHealth-.1f;Hero->Tick(2.f);TestEqual(TEXT("Regeneration stops at maximum Life"),Hero->Health,Hero->Stats.MaxHealth);
        Hero->RefreshStats();Hero->RefreshStats();TestEqual(TEXT("Repeated stat rebuilds never compound innate regeneration"),Hero->Stats.HealthRegenerationPerSecond,Expected);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRicochetRetentionTest,"ProjectRogue.Divinity.RicochetOwnedProjectileRetention",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRicochetRetentionTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Atalanta")),FName(TEXT("Hecate")),FName(TEXT("StyxWolf"))})
    {
        M->Progression->SelectCharacter(Character);M->Hero->ResetForRun();
        for(float Initial:{.4f,.75f})for(int32 Rank:{0,1,3})for(auto Quality:{ERogueRarity::Common,ERogueRarity::Legendary})
        {
            W.Clear();W.Give(TEXT("Ricochet"),Rank,Quality);FRogueStats Stats;Stats.ChainDamageRetention=Initial;
            D->ApplyStats(Stats);const bool Sword=Character==TEXT("StyxWolf");
            const float Expected=Sword?Initial:FMath::Min(Rank>0?.8f:.75f,Initial+.015f*Rank*D->QualityMultiplier(Quality)+(Rank>0?.05f:0.f));
            TestTrue(TEXT("Spear, bow and staff gain five points only while owned; sword behavior stays unchanged"),FMath::IsNearlyEqual(Stats.ChainDamageRetention,Expected,.00001f));
            if(!Sword)TestEqual(TEXT("Ricochet never accelerates projectile weapons"),Stats.AttackInterval,FRogueStats().AttackInterval);
            else TestTrue(TEXT("Sword retains its existing attack-speed alternative"),FMath::IsNearlyEqual(Stats.AttackInterval,FRogueStats().AttackInterval/(1.f+.06f*Rank),.00001f));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerCadenceFrameRateTest,"ProjectRogue.Divinity.CadenceFrameRateAndPauseInvariance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerCadenceFrameRateTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();TArray<int32> Counts;
    for(int32 Rate:{15,60,120})
    {
        W.Clear();W.Give(TEXT("BirdSwarm"));
        // Stress accumulated progression well beyond one pulse per frame. Real
        // purchase accounting is exercised separately by the complete catalog
        // and repeatable-track tests; this fixture isolates the delivery clock.
        D->PowerCadenceInvestment.Add(TEXT("BirdSwarm"),99.);
        for(int32 Frame=0;Frame<Rate*10;++Frame)D->Tick(1.f/float(Rate));
        const int32 Count=D->GetPanSnapshot().BirdPulseCount;Counts.Add(Count);
        TestTrue(*FString::Printf(TEXT("%d Hz delivers every earned pulse"),Rate),FMath::Abs(Count-1000)<=1);
        M->Phase=ERoguePhase::Paused;D->Tick(4.f);
        TestEqual(TEXT("Pause never earns or releases combat pulses"),D->GetPanSnapshot().BirdPulseCount,Count);
    }
    TestTrue(TEXT("Low and high frame rates agree to endpoint rounding"),FMath::Abs(Counts[0]-Counts[1])<=1&&FMath::Abs(Counts[1]-Counts[2])<=1);
    return true;
}
#endif
