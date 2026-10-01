#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerUpgrades.h"
#include "RoguePowerEvolution.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueNumberFormatting.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace RogueOrdinaryTests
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
        Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->Progression->Obols=100000;
        for(const auto& Upgrade:RogueSanctuaryUpgrades::BlessingCatalog())for(int32 I=0;I<4;++I)Mode->Progression->PurchaseBlessingCapacity(TEXT("FallenHoplite"),Upgrade.Id);
        Mode->StartRun();Mode->MaximumEnemies=0;Mode->Level=20;Clear();
    }
    void Clear()
    {
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();Mode->Hero->Stats=FRogueStats();Mode->Hero->Stats.Damage=18.f;
        Mode->Hero->Health=Mode->Hero->Stats.MaxHealth;Mode->Phase=ERoguePhase::Playing;if(Mode->Summons)Mode->Summons->Reset();
    }
    void Give(FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {const int32 I=URogueDivinity::FindPower(Id);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Rarity;}
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
FString CSV(FString Value){Value.ReplaceInline(TEXT("\""),TEXT("\"\""));return TEXT("\"")+Value+TEXT("\"");}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOrdinaryCatalogTest,"ProjectRogue.Divinity.OrdinaryUpgradeCatalogAndSignedProfiles",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOrdinaryCatalogTest::RunTest(const FString& Parameters)
{
    const auto& Catalog=URogueDivinity::GetDefinitions();TMap<FName,int32> Coverage,DeliveryCoverage;TSet<FName> Unique;
    TestEqual(TEXT("Two ordinary families for each of 38 independent powers"),RoguePowerUpgrades::GetDefinitions().Num(),76);
    TestEqual(TEXT("All independent components have a numerical record"),RoguePowerUpgrades::GetBaselines().Num(),38);
    TestEqual(TEXT("Legacy Twin Moons index stays stable"),URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons")),239);
    for(const auto& D:RoguePowerUpgrades::GetDefinitions())
    {
        TestFalse(TEXT("Unique ordinary identity"),Unique.Contains(D.Id));Unique.Add(D.Id);++Coverage.FindOrAdd(D.ParentId);
        const int32 I=URogueDivinity::FindPower(D.Id),P=URogueDivinity::FindPower(D.ParentId);
        if(!TestTrue(TEXT("Ordinary entries append after every saved legacy identity"),I>=240&&Catalog.IsValidIndex(P)))continue;
        TestEqual(TEXT("Actual parent ownership prerequisite"),Catalog[I].Prerequisite,P);
        TestTrue(TEXT("Ordinary upgrade is not a Power Scroll acquisition"),URogueDivinity::GetCategory(D.Id)==ERoguePowerCategory::PowerUpgrade);
        TestTrue(TEXT("Existing masteries do not gate the new ordinary tracks"),URogueDivinity::GetMasteryRequirement(D.Id).IsNone());
        TestTrue(TEXT("Every track describes real effects"),!D.Effects.IsEmpty()&&!D.Description.IsEmpty()&&!D.Source.IsEmpty());
        if(D.Effects.ContainsByPredicate([](const RoguePowerUpgrades::FEffect& E){return E.Stat!=TEXT("DamagePercent")&&E.Stat!=TEXT("DamageFlat");}))++DeliveryCoverage.FindOrAdd(D.ParentId);
        for(int32 R=1;R<=D.MaxRank;++R)for(int32 Q=0;Q<5;++Q)for(const auto& E:D.Effects)
        {
            const auto Rarity=ERogueRarity(Q);const float Expected=E.CommonIncrement*R*URogueDivinity::QualityMultiplier(Rarity);
            TestTrue(TEXT("Signed linear rank and own-rarity scaling"),FMath::IsNearlyEqual(RoguePowerUpgrades::Value(D,E.Stat,R,Rarity),Expected));
            TestTrue(TEXT("Description preserves rounded signed values"),RoguePowerUpgrades::Describe(D.Id,R,Rarity).Contains(RogueNumberFormatting::SignedWhole(Expected*(E.bPercent?100.f:1.f))));
            if(E.Stat==TEXT("DamageFlat")&&Expected<0.f)
                TestTrue(TEXT("Worst negative track leaves Common rank-one component positive"),RoguePowerUpgrades::BaseDamage(D.ParentId,1,ERogueRarity::Common,1.f)+Expected>0.f);
        }
    }
    for(const auto& D:Catalog)if(URogueDivinity::GetCategory(D.Id)==ERoguePowerCategory::Power)
    {
        TestEqual(TEXT("Every independent power receives exactly two missing families"),Coverage.FindRef(D.Id),2);
        TestNotNull(TEXT("Every independent power has a numerical baseline or explicit exception"),RoguePowerUpgrades::FindBaseline(D.Id));
        int32 Behaviors=0;for(const auto& E:RoguePowerEvolution::GetDefinitions())if(E.ParentId==D.Id)++Behaviors;
        // Potency/Breadth are alternatives within one specialization family;
        // legacy rank/stat improvements belong to their matching numerical
        // family, rather than inflating this count once per catalog card.
        const int32 Families=Coverage.FindRef(D.Id)+Behaviors+1;
        TestTrue(TEXT("Four to six distinct ordinary families per power"),Families>=4&&Families<=6);
        TestTrue(TEXT("Each power adds a real delivery/timing family beside its existing tactical behaviors"),DeliveryCoverage.FindRef(D.Id)>=1&&Behaviors>=2);
    }
    TestEqual(TEXT("Unknown baseline remains caller-owned"),RoguePowerUpgrades::BaseDamage(TEXT("Unknown"),1,ERogueRarity::Legendary,1.f),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOrdinaryRuntimeTest,"ProjectRogue.Divinity.OrdinaryUpgradeOwnershipRuntimeAndNumericalLedger",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOrdinaryRuntimeTest::RunTest(const FString& Parameters)
{
    using namespace RogueOrdinaryTests;FWorld W;auto* D=W.Mode->Divinity.Get();
    FString Ledger=TEXT("kind,parent,entry,rank,rarity,value,unit,display,source,qualification\n");
    const TCHAR* RarityNames[]={TEXT("Common"),TEXT("Magic"),TEXT("Rare"),TEXT("Unique"),TEXT("Legendary")};
    for(const auto& U:RoguePowerUpgrades::GetDefinitions())
    {
        W.Clear();const int32 I=URogueDivinity::FindPower(U.Id);
        TestFalse(TEXT("No ordinary upgrade without its parent"),D->IsEligible(I));
        W.Give(U.ParentId);TestTrue(TEXT("Parent-first ordinary upgrade is eligible"),D->IsEligibleForChoice(I,ERogueChoiceSource::LevelUp));
        TestFalse(TEXT("Ordinary upgrades never spend a Power Scroll"),D->IsEligibleForChoice(I,ERogueChoiceSource::PowerScroll));
        for(int32 R=1;R<=U.MaxRank;++R)for(int32 Q=0;Q<5;++Q)
        {
            W.Give(U.Id,R,ERogueRarity(Q));
            for(const auto& E:U.Effects)
            {
                const float Expected=E.CommonIncrement*R*URogueDivinity::QualityMultiplier(ERogueRarity(Q));
                TestTrue(TEXT("Runtime helper equals signed profile"),FMath::IsNearlyEqual(D->GetPowerUpgradeValue(U.ParentId,E.Stat),Expected));
                W.Give(U.ParentId,1,ERogueRarity::Legendary);
                TestTrue(TEXT("Parent rarity never multiplies upgrade rarity"),FMath::IsNearlyEqual(D->GetPowerUpgradeValue(U.ParentId,E.Stat),Expected));
                W.Give(U.ParentId);
                Ledger+=FString::Printf(TEXT("upgrade,%s,%s,%d,%s,%.6f,%s,%s,%s,%s\n"),*U.ParentId.ToString(),*U.Id.ToString(),R,RarityNames[Q],D->GetPowerUpgradeValue(U.ParentId,E.Stat),*CSV(E.Stat.ToString()),*CSV(RogueNumberFormatting::SignedWhole(Expected*(E.bPercent?100.f:1.f))+(E.bPercent?TEXT("%"):TEXT(""))),*CSV(U.Source),*CSV(TEXT("Upgrade rarity; additive ranks; existing fixed behaviors unchanged")));
            }
            TestEqual(TEXT("Ranked upgrades never consume additional power slots"),D->GetAcquiredPowerCount(),1);
        }
        TestFalse(TEXT("Maximum rank Legendary has no empty further offer"),D->IsEligible(I));
        W.Give(U.ParentId,0);TestEqual(TEXT("Stale child ownership cannot act without its parent"),D->GetPowerUpgradeValue(U.ParentId,U.Effects[0].Stat),0.f);
    }
    for(const auto& B:RoguePowerUpgrades::GetBaselines())
    {
        W.Clear();const auto& Parent=URogueDivinity::GetDefinitions()[URogueDivinity::FindPower(B.ParentId)];
        for(int32 R=1;R<=Parent.MaxRank;++R)for(int32 Q=0;Q<5;++Q)
        {
            W.Give(B.ParentId,R,ERogueRarity(Q));const float Growth=RoguePowerUpgrades::RankGrowth(B.ParentId,R);
            float Raw=D->GetPowerBaseDamage(B.ParentId,Growth);
            if(B.SourceDamage>0.f)
            {
                TestTrue(TEXT("Mapped raw baseline follows normalized Common curve and parent rarity once"),FMath::IsNearlyEqual(Raw,B.SourceDamage*Growth*URogueDivinity::QualityMultiplier(ERogueRarity(Q)),.001f));
                TestTrue(TEXT("Preview and runtime baseline are identical"),FMath::IsNearlyEqual(Raw,D->GetPowerBaseDamageAt(B.ParentId,R,ERogueRarity(Q),Growth)));
            }
            else
            {
                TestEqual(TEXT("Retained component signals caller fallback"),Raw,0.f);
                Raw=B.LegacyConstant+B.LegacyRankCoefficient*R*URogueDivinity::QualityMultiplier(ERogueRarity(Q));
                if(B.Unit.Contains(TEXT("hero level")))Raw*=B.ParentId==TEXT("FuneralRites")?1.015f:10.45f;
                if(B.ParentId==TEXT("ProcessionOfStyx"))Raw*=1.15f;
            }
            TestTrue(TEXT("Every declared baseline is positive and finite"),FMath::IsFinite(Raw)&&Raw>0.f);
            const FString Display=B.ParentId==TEXT("IonSparks")?RogueNumberFormatting::Whole(100.f*Raw)+TEXT("% of captured hit"):RogueNumberFormatting::Whole(Raw);
            Ledger+=FString::Printf(TEXT("component,%s,%s,%d,%s,%.6f,%s,%s,%s,%s\n"),*B.ParentId.ToString(),B.SourceDamage>0.f?TEXT("mapped"):TEXT("retained"),R,RarityNames[Q],Raw,*CSV(B.Unit),*CSV(Display),*CSV(B.Source),*CSV(B.Qualification+TEXT(" Raw before hero/source modifiers, statuses and criticals; retained level-dependent examples use hero level 1.")));
        }
    }
    W.Clear();W.Give(TEXT("StoneWard"));W.Give(TEXT("PowerUpgrade.StoneWard.Force"),2,ERogueRarity::Rare);
    TestTrue(TEXT("Flat upgrade rarity stays separate from Common parent"),FMath::IsNearlyEqual(D->GetPowerBaseDamage(TEXT("StoneWard")),39.5f));
    W.Give(TEXT("StoneWard"),1,ERogueRarity::Legendary);
    TestTrue(TEXT("Flat amount is not multiplied by parent rarity"),FMath::IsNearlyEqual(D->GetPowerBaseDamage(TEXT("StoneWard")),67.f));
    const float OrbitBefore=D->GetStoneWardOrbitSpeed();W.Give(TEXT("PowerUpgrade.StoneWard.Speed"),3,ERogueRarity::Rare);
    TestTrue(TEXT("Orbit consumer uses ordinary speed"),FMath::IsNearlyEqual(D->GetStoneWardOrbitSpeed()/OrbitBefore,2.0875f));
    TestEqual(TEXT("Orbit upgrade never exceeds rank-one count"),D->GetStoneWardCount(),2);
    W.Clear();W.Give(TEXT("BirdSwarm"));D->Tick(.51f);TestEqual(TEXT("Unupgraded bird cadence remains one second"),D->GetPanSnapshot().BirdPulseCount,0);
    W.Give(TEXT("PowerUpgrade.BirdSwarm.Cadence"),3,ERogueRarity::Legendary);D->Tick(.11f);
    TestEqual(TEXT("Purchased bird cadence changes real pulse timing"),D->GetPanSnapshot().BirdPulseCount,1);
    W.Clear();W.Give(TEXT("AsphodelLegion"));D->Tick(.81f);W.Mode->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
    ARogueSummon* Warrior=nullptr;
    for(TActorIterator<ARogueSummon> It(W.World);It;++It)if(It->IsActive()&&It->GetSourceId()==TEXT("AsphodelLegion")){Warrior=*It;break;}
    if(TestNotNull(TEXT("Maintained warrior exists"),Warrior))
    {
        const auto Before=Warrior->GetBaseRequest();W.Give(TEXT("PowerUpgrade.AsphodelLegion.Strength"),2,ERogueRarity::Rare);W.Give(TEXT("PowerUpgrade.AsphodelLegion.Cadence"),2,ERogueRarity::Rare);
        D->Tick(.81f);W.Mode->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);const auto After=Warrior->GetBaseRequest();
        TestTrue(TEXT("Live summon damage receives its own upgrade once"),FMath::IsNearlyEqual(After.Damage/Before.Damage,1.87f,.001f));
        TestTrue(TEXT("Live summon cadence receives its own upgrade once"),FMath::IsNearlyEqual(After.AttackInterval/Before.AttackInterval,1.f/1.435f,.001f));
    }
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Diagnostics");IFileManager::Get().MakeDirectory(*Folder,true);
    const FString Path=Folder/TEXT("PowerNumericalLedger.csv");TestTrue(TEXT("Export the complete shared numerical matrix"),FFileHelper::SaveStringToFile(Ledger,*Path));AddInfo(Path);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOrdinaryChoiceControlsTest,"ProjectRogue.Divinity.OrdinaryUpgradeChoiceControlsAndExhaustion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOrdinaryChoiceControlsTest::RunTest(const FString& Parameters)
{
    RogueOrdinaryTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();const FName Parent=TEXT("TidalWave"),Upgrade=TEXT("PowerUpgrade.TidalWave.Agony");
    const int32 I=URogueDivinity::FindPower(Upgrade);W.Give(Parent);M->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();
    M->BoonChoices={I};M->BoonChoiceRarities={ERogueRarity::Rare};
    TestTrue(TEXT("Ordinary ranked card can be locked with exact rarity"),D->LockChoice(0));D->GenerateChoices();
    const int32 Slot=M->BoonChoices.IndexOfByKey(I);
    TestTrue(TEXT("Lock persists exact ordinary card"),Slot>=0&&D->IsChoiceLocked(Slot)&&M->BoonChoiceRarities[Slot]==ERogueRarity::Rare);
    TestTrue(TEXT("Locked ordinary card is authoritatively acquired"),Slot>=0&&D->AcquireChoice(Slot));
    TestEqual(TEXT("Acquisition adds a rank to the attached track"),D->GetRank(Upgrade),1);
    TestTrue(TEXT("Acquisition preserves the upgrade's offered rarity"),D->GetRarity(Upgrade)==ERogueRarity::Rare);
    TestEqual(TEXT("Ordinary acquisition retains its one parent slot"),D->GetAcquiredPowerCount(),1);
    D->GenerateChoices();TestTrue(TEXT("Reroll finds legal owned-power improvements"),D->RerollChoices());
    for(int32 Candidate:M->BoonChoices)TestTrue(TEXT("Rerolled cards satisfy the same source predicate"),D->IsEligibleForChoice(Candidate,ERogueChoiceSource::LevelUp));
    const int32 Speed=URogueDivinity::FindPower(TEXT("PowerUpgrade.TidalWave.Speed"));M->BoonChoices={Speed};M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("An ordinary upgrade can be banished"),D->BanishChoice(0));TestFalse(TEXT("Banished upgrade stays unavailable"),D->IsEligible(Speed));
    M->BoonChoices={I};M->BoonChoiceRarities={ERogueRarity::Rare};W.Give(Parent,0);
    TestFalse(TEXT("Stale card cannot bypass a lost parent"),D->AcquireChoice(0));
    // Keep the repeatable Lunar Volley track outside this exhausted finite pool.
    W.Clear();const TArray<FName> Owned={TEXT("Thunderbolt"),TEXT("StaticField"),TEXT("FrostNova"),TEXT("TidalWave"),TEXT("EmberFan"),TEXT("StoneWard")};
    for(const auto& Definition:URogueDivinity::GetDefinitions())
    {
        const auto Category=URogueDivinity::GetCategory(Definition.Id);const FName P=URogueDivinity::GetPowerParent(Definition.Id);
        if(Category==ERoguePowerCategory::Power&&!Owned.Contains(Definition.Id))continue;
        if(Category==ERoguePowerCategory::PowerUpgrade&&URogueDivinity::GetCategory(P)==ERoguePowerCategory::Power&&!Owned.Contains(P))continue;
        W.Give(Definition.Id,Definition.MaxRank,ERogueRarity::Legendary);
    }
    W.Give(Upgrade,2,ERogueRarity::Common);M->Phase=ERoguePhase::ChoosingBoon;
    for(int32 Seed=0;Seed<4;++Seed)
    {
        M->RunRandom.Initialize(831+Seed);D->GenerateChoices();
        TestEqual(TEXT("Near exhaustion retains the single meaningful ordinary promotion"),M->BoonChoices.Num(),1);
        if(M->BoonChoices.Num()==1){TestEqual(TEXT("Fallback never substitutes an unowned power"),M->BoonChoices[0],I);TestTrue(TEXT("Promotion improves rarity without adding an illegal third rank"),D->GetOfferedRank(0)==2&&M->BoonChoiceRarities[0]!=ERogueRarity::Common);}
    }
    W.Give(Upgrade,2,ERogueRarity::Legendary);D->GenerateChoices();TestTrue(TEXT("Fully exhausted level draft produces no fake upgrade"),M->BoonChoices.IsEmpty());
    D->GenerateChoices(ERogueChoiceSource::PowerScroll);M->BoonChoices={I};M->BoonChoiceRarities={ERogueRarity::Legendary};
    TestFalse(TEXT("Injected ordinary card cannot spend a scroll"),D->AcquireChoice(0));
    return true;
}
#endif
