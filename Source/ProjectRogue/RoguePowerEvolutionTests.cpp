#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerEvolution.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueEvolutionTests
{
struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    FWorld(FName Character=TEXT("FallenHoplite"))
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Phase=ERoguePhase::Preparation;
        Mode->Progression->SelectCharacter(Character);Mode->Progression->Obols=100000;
        for(const auto& Upgrade:RogueSanctuaryUpgrades::BlessingCatalog())for(int32 Rank=0;Rank<4;++Rank)
            Mode->Progression->PurchaseBlessingCapacity(Character,Upgrade.Id);
        Mode->StartRun();Mode->MaximumEnemies=0;Mode->RunRandom.Initialize(961638);
    }
    void Give(FName Id){Mode->BoonRanks[URogueDivinity::FindPower(Id)]=1;}
    void Clear(){Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());Mode->Divinity->StartRunChoices();}
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEvolutionCoverageTest,"ProjectRogue.Divinity.EvolutionCoverageAndStableLegacyCatalog",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEvolutionCoverageTest::RunTest(const FString& Parameters)
{
    const auto& Definitions=URogueDivinity::GetDefinitions();TMap<FName,int32> Coverage;TSet<FName> Unique;
    TestEqual(TEXT("The original behavioral choices plus Twin Moons remain available"),RoguePowerEvolution::GetDefinitions().Num(),77);
    TestEqual(TEXT("Twin Moons appends without shifting any existing catalog index"),URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons")),239);
    for(const auto& E:RoguePowerEvolution::GetDefinitions())
    {
        TestFalse(TEXT("Behavior IDs are unique"),Unique.Contains(E.Id));Unique.Add(E.Id);
        const int32 Index=URogueDivinity::FindPower(E.Id),Parent=URogueDivinity::FindPower(E.ParentId);
        if(!TestTrue(TEXT("Behavior and parent exist"),Definitions.IsValidIndex(Index)&&Definitions.IsValidIndex(Parent)))continue;
        TestTrue(TEXT("Behavior appends after the complete legacy catalog"),Index>=163);
        TestEqual(TEXT("Parent index is its actual ownership prerequisite"),Definitions[Index].Prerequisite,Parent);
        TestTrue(TEXT("Independent parent and attached child use distinct categories"),URogueDivinity::GetCategory(E.ParentId)==ERoguePowerCategory::Power&&URogueDivinity::GetCategory(E.Id)==ERoguePowerCategory::PowerUpgrade);
        TestTrue(TEXT("Early behavior has no mastery gate"),URogueDivinity::GetMasteryRequirement(E.Id).IsNone());
        TestEqual(TEXT("Behavior retains its legacy catalog rank field"),Definitions[Index].MaxRank,1);
        TestEqual(TEXT("Only Lunar Volley opts into repeated behavioral upgrades"),Definitions[Index].bRepeatable,E.Id==TEXT("PowerEvolution.MoonScythe.TwinMoons"));
        ++Coverage.FindOrAdd(E.ParentId);
    }
    int32 LegacyChild=85,PowerCount=0;
    for(int32 I=0;I<85;++I)
    {
        const auto& Parent=Definitions[I];
        if(URogueDivinity::GetCategory(Parent.Id)!=ERoguePowerCategory::Power&&Parent.Id!=TEXT("GlacialTrail"))continue;
        for(const TCHAR* Prefix:{TEXT("PowerMight."),TEXT("PowerReach.")})
        {
            const FName Child(*(FString(Prefix)+Parent.Id.ToString()));
            TestEqual(TEXT("Legacy mastery indices remain unchanged"),URogueDivinity::FindPower(Child),LegacyChild++);
        }
        if(Parent.Id==TEXT("GlacialTrail"))continue;
        ++PowerCount;TestEqual(TEXT("Every power retains two behaviors; Moon Scythe adds its simultaneous volley"),Coverage.FindRef(Parent.Id),Parent.Id==TEXT("MoonScythe")?3:2);
    }
    TestEqual(TEXT("No independent powers were added"),PowerCount,38);
    TestTrue(TEXT("Glacial Trail is a passive"),URogueDivinity::GetCategory(TEXT("GlacialTrail"))==ERoguePowerCategory::Passive);
    TestTrue(TEXT("Ordinary movement still powers Cinder Trail"),URogueDivinity::GetCategory(TEXT("CinderTrail"))==ERoguePowerCategory::Power);
    TestEqual(TEXT("Legacy Glacial upgrades describe their actual category"),URogueDivinity::GetCategoryName(TEXT("PowerMight.GlacialTrail")),FString(TEXT("Passive Upgrade")));
    FRogueQuestSaveData Legacy;Legacy.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    for(int32 Tier=1;Tier<=3;++Tier)
    {
        const FName Id=RogueQuests::MasteryQuestId(TEXT("GlacialTrail"),Tier);const auto* Quest=RogueQuests::Find(Id);
        if(!TestNotNull(TEXT("Reclassification retains every Glacial Trail mastery definition"),Quest))continue;
        FRogueQuestProgress Earned;Earned.Id=Id;Earned.Progress=Quest->Target;Earned.bCompleted=Earned.bRewarded=true;Legacy.Progress.Add(Earned);
        TestTrue(TEXT("The existing earned mastery still unlocks its child"),RogueQuests::IsCompleted(Legacy,Id));
    }
    TestEqual(TEXT("All three earned rewards survive the category correction"),RogueQuests::CompletedCount(Legacy),3);
    TestTrue(TEXT("Glacial Trail's earned permanent XP is not removed"),FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(Legacy),.0075,1.e-9));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEvolutionEligibilityTest,"ProjectRogue.Divinity.EvolutionOwnershipFixedEffectsAndChoiceControls",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEvolutionEligibilityTest::RunTest(const FString& Parameters)
{
    RogueEvolutionTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();M->Level=1;
    for(const auto& E:RoguePowerEvolution::GetDefinitions())
    {
        W.Clear();const int32 Index=D->FindPower(E.Id);
        TestFalse(TEXT("Unowned-parent upgrade cannot enter ordinary choices"),D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp));
        W.Give(E.ParentId);
        const bool NeedsElectrified=E.Id==RoguePowerEvolution::MakeId(TEXT("Thunderbolt"),TEXT("Conduction"));
        if(NeedsElectrified)
        {
            TestFalse(TEXT("Conduction is unavailable without an owned source of Electrified"),D->IsEligible(Index));
            W.Give(TEXT("StaticField"));
        }
        if(E.Id==RoguePowerEvolution::MakeId(TEXT("EmberFan"),TEXT("Flashover")))
        {TestFalse(TEXT("A fire cone without another burning source or timely repeat cannot use Flashover yet"),D->IsEligible(Index));W.Give(TEXT("CinderTrail"));}
        if(E.ParentId==TEXT("BloodNova"))
        {TestFalse(TEXT("Blood Nova needs a compatible bleed source at its opening cadence"),D->IsEligible(Index));W.Give(TEXT("Rend"));}
        if(E.Id==RoguePowerEvolution::MakeId(TEXT("FrostNova"),TEXT("Brittle"))||E.Id==RoguePowerEvolution::MakeId(TEXT("FrozenSpikes"),TEXT("Brittle")))
        {TestFalse(TEXT("A cold power needs another chill or slow source at its opening cadence"),D->IsEligible(Index));W.Give(TEXT("Winterbite"));}
        TestTrue(TEXT("Owned parent unlocks its behavior without a run-level or mastery gate"),D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp));
        TestFalse(TEXT("A scroll never offers behavioral improvements"),D->IsEligibleForChoice(Index,ERogueChoiceSource::PowerScroll));
        const int32 ParentCount=D->GetAcquiredPowerCount();
        W.Give(E.Id);
        if(D->GetDefinitions()[Index].bRepeatable)TestTrue(TEXT("Learned Lunar Volley remains eligible for another blade"),D->IsEligible(Index));
        else TestFalse(TEXT("Learned fixed effect cannot produce an empty rarity promotion"),D->IsEligible(Index));
        TestEqual(TEXT("Behavior does not consume another power slot"),D->GetAcquiredPowerCount(),ParentCount);
    }
    for(FName Parent:{FName(TEXT("EmberFan")),FName(TEXT("BloodNova")),FName(TEXT("FrostNova")),FName(TEXT("FrozenSpikes"))})
    {
        W.Clear();W.Give(Parent);
        const int32 Conditional=D->FindPower(RoguePowerEvolution::MakeId(Parent,Parent==TEXT("EmberFan")?TEXT("Flashover"):Parent==TEXT("BloodNova")?TEXT("OpenWounds"):TEXT("Brittle")));
        M->Hero->Stats.CooldownMultiplier=.25f;
        TestTrue(TEXT("Actual cooldown that repeats before status expiry makes the conditional upgrade useful"),D->IsEligible(Conditional));
        M->Hero->Stats.CooldownMultiplier=1.f;
        TestFalse(TEXT("Longer cadence without another source cannot leave a dead conditional offer"),D->IsEligible(Conditional));
        if(Parent!=TEXT("BloodNova"))
        {
            W.Give(RoguePowerEvolution::MakeId(Parent,Parent==TEXT("EmberFan")?TEXT("Backdraft"):Parent==TEXT("FrostNova")?TEXT("ColdSnap"):TEXT("SecondEruption")));
            TestTrue(TEXT("An owned timely echo also unlocks the status interaction"),D->IsEligible(Conditional));
        }
    }
    for(const FName Source:{FName(TEXT("IonSparks")),FName(TEXT("OlympianTempest"))})
    {
        W.Clear();W.Give(TEXT("Thunderbolt"));W.Give(Source);
        const int32 Conduction=D->FindPower(RoguePowerEvolution::MakeId(TEXT("Thunderbolt"),TEXT("Conduction")));
        TestFalse(TEXT("An unupgraded lightning power does not promise a missing status"),D->IsEligible(Conduction));
        W.Give(RoguePowerEvolution::MakeId(Source,Source==TEXT("IonSparks")?TEXT("Grounding"):TEXT("StormBrand")));
        TestTrue(TEXT("An owned upgraded source unlocks the status interaction"),D->IsEligible(Conduction));
    }
    W.Clear();W.Give(TEXT("EmberFan"));M->Level=5;M->Phase=ERoguePhase::ChoosingBoon;
    const int32 Upgrade=D->FindPower(RoguePowerEvolution::MakeId(TEXT("EmberFan"),TEXT("Backdraft")));
    D->GenerateChoices();M->BoonChoices={Upgrade};M->BoonChoiceRarities={ERogueRarity::Legendary};
    TestFalse(TEXT("Injected rarity promotion is rejected"),D->AcquireChoice(0));
    TestFalse(TEXT("Injected rarity cannot be locked"),D->LockChoice(0));
    M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("Behavior can be reserved with an exact lock"),D->LockChoice(0));
    D->GenerateChoices();const int32 Slot=M->BoonChoices.IndexOfByKey(Upgrade);
    TestTrue(TEXT("Lock carries the exact behavior to the next level"),Slot>=0&&D->IsChoiceLocked(Slot));
    TestTrue(TEXT("Locked behavior can be acquired once"),Slot>=0&&D->AcquireChoice(Slot));
    TestFalse(TEXT("Learned behavior stays unavailable after choice controls"),D->IsEligible(Upgrade));
    TestEqual(TEXT("Selection improves one owned power"),D->GetAcquiredPowerCount(),1);
    D->GenerateChoices();
    TestTrue(TEXT("Reroll still finds a useful alternative"),D->RerollChoices());
    for(int32 I:M->BoonChoices)TestTrue(TEXT("Reroll respects the ownership/source boundary"),D->IsEligibleForChoice(I,ERogueChoiceSource::LevelUp));
    const int32 Other=D->FindPower(RoguePowerEvolution::MakeId(TEXT("EmberFan"),TEXT("Flashover")));
    M->BoonChoices={Other};M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("An unlearned behavior can be banished"),D->BanishChoice(0));
    TestFalse(TEXT("Banish excludes the behavior"),D->IsEligible(Other));
    TestEqual(TEXT("Banish leaves the parent learned"),D->GetRank(TEXT("EmberFan")),1);
    W.Clear();W.Give(TEXT("GlacialTrail"));
    TestEqual(TEXT("Dodge passive never fills a power slot"),D->GetAcquiredPowerCount(),0);
    TestFalse(TEXT("Dodge passive is excluded from scrolls"),D->IsEligibleForChoice(D->FindPower(TEXT("GlacialTrail")),ERogueChoiceSource::PowerScroll));
    for(FName Id:{FName(TEXT("GravePact")),FName(TEXT("UnfinishedBusiness")),FName(TEXT("PackBond")),FName(TEXT("WildGrowth"))})
        TestFalse(TEXT("Unsupported shared passive is not offered"),D->IsEligible(D->FindPower(Id)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEvolutionDraftBalanceTest,"ProjectRogue.Divinity.EvolutionDraftShareAcrossCharactersAndBuilds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEvolutionDraftBalanceTest::RunTest(const FString& Parameters)
{
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {
        RogueEvolutionTests::FWorld W(Character);auto* M=W.Mode;auto* D=M->Divinity.Get();const auto& Defs=D->GetDefinitions();
        for(int32 Build=0;Build<5;++Build)
        {
            W.Clear();M->Level=12;
            if(Build==1)for(FName Id:{FName(TEXT("Thunderbolt")),FName(TEXT("StaticField")),FName(TEXT("EmberFan")),FName(TEXT("CinderTrail")),FName(TEXT("FaultLine")),FName(TEXT("MoonScythe"))})W.Give(Id);
            if(Build==2)for(FName Id:{FName(TEXT("AsphodelLegion")),FName(TEXT("ShadesOfStyx")),FName(TEXT("OssuaryArchers")),FName(TEXT("GraveCaptain")),FName(TEXT("AlphaPack")),FName(TEXT("SoulHarvest"))})W.Give(Id);
            if(Build>=3){W.Give(TEXT("Thunderbolt"));W.Give(TEXT("MoonScythe"));}
            if(Build==4)W.Give(TEXT("StaticField"));
            int32 Counts[3]={0,0,0};TSet<FName> ParentsSeen;
            for(int32 Seed=0;Seed<240;++Seed)
            {
                M->RunRandom.Initialize(3217+Seed*7919);D->GenerateChoices();
                TestEqual(TEXT("A supported build gets three usable choices"),M->BoonChoices.Num(),3);
                TestEqual(TEXT("All cards remain distinct"),TSet<int32>(M->BoonChoices).Num(),M->BoonChoices.Num());
                for(int32 Index:M->BoonChoices)
                {
                    const FName Id=Defs[Index].Id,Parent=D->GetPowerParent(Id);const auto Category=D->GetCategory(Id);
                    TestTrue(TEXT("Sampling never bypasses eligibility"),D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp));
                    const int32 Group=Category==ERoguePowerCategory::WeaponUpgrade?0:Category==ERoguePowerCategory::Passive||Parent==TEXT("GlacialTrail")?1:2;
                    ++Counts[Group];if(Group==2)ParentsSeen.Add(Parent.IsNone()?Id:Parent);
                    if(RoguePowerEvolution::Find(Id))TestTrue(TEXT("Behavior uses a fixed Common offer"),M->BoonChoiceRarities[M->BoonChoices.IndexOfByKey(Index)]==ERogueRarity::Common);
                }
            }
            const float Total=float(Counts[0]+Counts[1]+Counts[2]);
            AddInfo(FString::Printf(TEXT("Draft sample %s build%d: weapon %.1f%% / passive %.1f%% / owned power %.1f%% (%d cards)"),*Character.ToString(),Build,100*Counts[0]/Total,100*Counts[1]/Total,100*Counts[2]/Total,int32(Total)));
            if(Build==0)
            {
                TestEqual(TEXT("Before acquisitions there are no attached or independent power offers"),Counts[2],0);
                TestTrue(TEXT("Early weapon progression remains available without dominating"),Counts[0]/Total>.32f&&Counts[0]/Total<.56f);
            }
            else
            {
                if(Build==3)
                    TestTrue(TEXT("Two powers retain 20/30/50 draft weights"),Counts[2]/Total>.43f&&Counts[2]/Total<.57f&&Counts[0]/Total>.13f&&Counts[0]/Total<.27f&&Counts[1]/Total>.23f&&Counts[1]/Total<.37f);
                else
                    TestTrue(TEXT("Three or more powers use 10/30/60 draft weights"),Counts[2]/Total>.53f&&Counts[2]/Total<.67f&&Counts[0]/Total>.05f&&Counts[0]/Total<.16f&&Counts[1]/Total>.23f&&Counts[1]/Total<.37f);
                TestEqual(TEXT("Every acquired power can develop"),ParentsSeen.Num(),Build==3?2:Build==4?3:6);
            }
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerSpecializationBalanceTest,"ProjectRogue.Divinity.EarlierSpecializationGatesAndPromotionCaps",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerSpecializationBalanceTest::RunTest(const FString& Parameters)
{
    RogueEvolutionTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();W.Clear();
    const int32 Parent=D->FindPower(TEXT("EmberFan")),Pot=D->FindPower(TEXT("PowerMight.EmberFan")),Bread=D->FindPower(TEXT("PowerReach.EmberFan"));
    M->Level=8;M->BoonRanks[Parent]=2;
    TestFalse(TEXT("Earlier access never bypasses earned mastery"),D->IsEligible(Pot));
    auto& Quests=const_cast<FRogueQuestSaveData&>(M->Progression->GetQuestState());
    for(int32 Tier:{1,2}){FRogueQuestProgress P;P.Id=RogueQuests::MasteryQuestId(TEXT("EmberFan"),Tier);P.bCompleted=P.bRewarded=true;Quests.Progress.Add(P);}
    TestTrue(TEXT("Both specializations unlock at rank two and level eight"),D->IsEligible(Pot)&&D->IsEligible(Bread));
    M->Level=7;TestFalse(TEXT("Run level seven remains too early"),D->IsEligible(Pot));
    M->Level=8;M->BoonRanks[Parent]=1;TestFalse(TEXT("Parent rank one remains too early"),D->IsEligible(Pot));
    M->BoonRanks[Parent]=2;M->BoonRanks[Pot]=1;
    TestFalse(TEXT("Potency still excludes Breadth"),D->IsEligible(Bread));
    TestTrue(TEXT("Common Potency strengthens the actual parent by fifty percent"),FMath::IsNearlyEqual(D->GetPowerDamageMultiplier(TEXT("EmberFan")),1.5f*1.5f));
    M->BoonRarities[Pot]=ERogueRarity::Legendary;
    TestTrue(TEXT("Potency rarity damage and area penalty have explicit caps"),FMath::IsNearlyEqual(D->GetPowerDamageMultiplier(TEXT("EmberFan")),1.5f*1.9f)&&FMath::IsNearlyEqual(D->GetPowerAreaMultiplier(TEXT("EmberFan")),.88f));
    M->BoonRanks[Pot]=0;M->BoonRanks[Bread]=1;
    TestTrue(TEXT("Common Breadth trades five percent damage for thirty percent area and ten percent cooldown duration"),FMath::IsNearlyEqual(D->GetPowerDamageMultiplier(TEXT("EmberFan")),1.5f*.95f)&&FMath::IsNearlyEqual(D->GetPowerAreaMultiplier(TEXT("EmberFan")),1.3f)&&FMath::IsNearlyEqual(D->GetPowerTempoMultiplier(TEXT("EmberFan")),.9f));
    M->BoonRarities[Bread]=ERogueRarity::Legendary;
    TestTrue(TEXT("Breadth rarity stops at fifty percent area, twenty percent cooldown and ten percent damage loss"),FMath::IsNearlyEqual(D->GetPowerDamageMultiplier(TEXT("EmberFan")),1.5f*.9f)&&FMath::IsNearlyEqual(D->GetPowerAreaMultiplier(TEXT("EmberFan")),1.5f)&&FMath::IsNearlyEqual(D->GetPowerTempoMultiplier(TEXT("EmberFan")),.8f));
    M->Hero->Stats.IndependentPowerDamageBonus=.2f;
    TestTrue(TEXT("Independent talent damage benefits autonomous powers but never summon formations"),
        FMath::IsNearlyEqual(D->GetPowerDamageMultiplier(TEXT("Thunderbolt")),1.5f*1.2f)&&
        FMath::IsNearlyEqual(D->GetPowerDamageMultiplier(TEXT("AsphodelLegion")),1.5f)&&
        FMath::IsNearlyEqual(D->GetSummonPowerDamageMultiplier(TEXT("AsphodelLegion")),1.5f)&&
        D->GetPowerDamageMultiplier(TEXT("Rend"))==1.f&&D->GetPowerDamageMultiplier(TEXT("Weapon.Spear"))==1.f);
    for(FName Id:{FName(TEXT("IonSparks")),FName(TEXT("Riptide")),FName(TEXT("DivineReprisal")),FName(TEXT("WildHunt")),FName(TEXT("SearingBrand"))})
    {
        const auto P=RoguePowerEvolution::Specialization(Id,1.f,0.f),B=RoguePowerEvolution::Specialization(Id,0.f,1.f);
        TestTrue(TEXT("Weapon-triggered parents retain their previous specialization damage"),FMath::IsNearlyEqual(P.Damage,1.4f)&&FMath::IsNearlyEqual(B.Damage,.9f));
    }
    return true;
}
#endif
