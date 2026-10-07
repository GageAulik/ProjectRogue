#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueWeaponBalance.h"
#include "RogueNumberFormatting.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueProjectile.h"
#include "RogueCombatTypes.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueVFX.h"
#include "RogueArena.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Internationalization/Regex.h"

namespace RoguePowerTests
{
    struct FWorld
    {
        UWorld* World=nullptr; ARogueGameMode* Mode=nullptr;
        FWorld()
        {
            const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
            FWorldContext& C=GEngine->CreateNewWorldContext(EWorldType::Game);C.SetCurrentWorld(World);
            UGameInstance* GI=NewObject<UGameInstance>(GEngine);C.OwningGameInstance=GI;World->SetGameInstance(GI);
            World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
            World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
            ARogueHero* Hero=World->SpawnActor<ARogueHero>();
            World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
            Mode->Progression=NewObject<URogueProgression>(GI);Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));
            Mode->StartRun();Mode->RunRandom.Initialize(7331);
        }
        ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
        void Give(FName Id,int Rank=1,ERogueRarity Q=ERogueRarity::Common)
        {const int I=URogueDivinity::FindPower(Id);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Q;}
    };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerChoicesTest,"ProjectRogue.Divinity.EligibleRarityChoicesAndIndependentRanks",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerChoicesTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();const auto& Defs=D->GetDefinitions();
    TestTrue(TEXT("Mastery catalog appends to the 61 legacy entries"),Defs.Num()>61);TSet<FName> Ids;int SchoolCounts[9]={};int LegendaryCounts[9]={};
    for(int32 Index=0;Index<Defs.Num();++Index){const auto& P=Defs[Index];Ids.Add(P.Id);if(Index<61){++SchoolCounts[P.SchoolIndex];if(P.bLegendaryOnly)++LegendaryCounts[P.SchoolIndex];}TestFalse(TEXT("Every power has an explanation"),P.Description.IsEmpty());}
    TestEqual(TEXT("No repeated power IDs"),Ids.Num(),Defs.Num());
    for(int S=0;S<9;++S){TestEqual(TEXT("Each school has its full catalog"),SchoolCounts[S],S==6?10:S==8?8:S==1?7:6);TestEqual(TEXT("Distinct legendary signatures"),LegendaryCounts[S],S==6?2:1);}
    TestTrue(TEXT("Skeleton foundation works at the first choice"),D->IsEligible(D->FindPower(TEXT("AsphodelLegion")))) ;
    TestTrue(TEXT("Ghost foundation works at the first choice"),D->IsEligible(D->FindPower(TEXT("ShadesOfStyx"))));
    TestTrue(TEXT("Chaining works at the first choice"),D->IsEligible(D->FindPower(TEXT("Ricochet"))));
    TestFalse(TEXT("Summon support needs an army"),D->IsEligible(D->FindPower(TEXT("GravePact"))));
    TestFalse(TEXT("Legendary army requires its foundation"),D->IsEligible(D->FindPower(TEXT("ArmyOfForgotten"))));
    bool SawUnique=false,SawLegend=false;
    for(int N=0;N<1200;++N)
    {
        M->BoonRanks.Init(0,Defs.Num());M->BoonRarities.Init(ERogueRarity::Common,Defs.Num());M->Level=15;
        W.Give(TEXT("AsphodelLegion"),3,ERogueRarity::Unique);W.Give(TEXT("GravePact"));
        D->GenerateChoices();TSet<int> Choices;
        for(int Slot=0;Slot<M->BoonChoices.Num();++Slot)
        {
            const int I=M->BoonChoices[Slot];Choices.Add(I);TestTrue(TEXT("Offer satisfies prerequisites"),D->IsEligible(I));
            TestTrue(TEXT("Offer quality never downgrades"),int(M->BoonChoiceRarities[Slot])>=int(M->BoonRarities[I]));
            if(!Defs[I].bRepeatable&&M->BoonRank(I)>=Defs[I].MaxRank)TestTrue(TEXT("Max-rank offer must improve quality"),int(M->BoonChoiceRarities[Slot])>int(M->BoonRarities[I]));
            SawUnique|=M->BoonChoiceRarities[Slot]==ERogueRarity::Unique;SawLegend|=M->BoonChoiceRarities[Slot]==ERogueRarity::Legendary;
        }
        TestEqual(TEXT("No duplicate cards"),Choices.Num(),M->BoonChoices.Num());
    }
    TestTrue(TEXT("Unique and Legendary offers occur naturally"),SawUnique&&SawLegend);
    const int Farsight=D->FindPower(TEXT("Farsight"));M->BoonRanks[Farsight]=3;M->BoonRarities[Farsight]=ERogueRarity::Magic;
    M->BoonChoices={Farsight};M->BoonChoiceRarities={ERogueRarity::Unique};M->Phase=ERoguePhase::ChoosingBoon;
    TestTrue(TEXT("Higher quality improves a capped power"),D->AcquireChoice(0));TestEqual(TEXT("Rank stays capped"),M->BoonRank(Farsight),3);
    TestTrue(TEXT("Rarity upgrade retained"),M->BoonRarities[Farsight]==ERogueRarity::Unique);
    TestFalse(TEXT("A consumed choice cannot apply twice"),D->AcquireChoice(0));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSpearRicochetOffersTest,"ProjectRogue.Divinity.SpearRicochetRejectsNoOpRarityOffers",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSpearRicochetOffersTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* P=M->Progression.Get();
    const int32 Ricochet=D->FindPower(TEXT("Ricochet")),Farsight=D->FindPower(TEXT("Farsight"));
    M->Phase=ERoguePhase::Preparation;P->Obols=10000;
    TestTrue(TEXT("Isolated fixture buys a lock"),P->PurchaseBlessingCapacity(P->GetActiveCharacterId(),TEXT("BlessingLock")));
    TestTrue(TEXT("Isolated fixture buys a reroll"),P->PurchaseBlessingCapacity(P->GetActiveCharacterId(),TEXT("BlessingReroll")));
    D->StartRunChoices();M->Phase=ERoguePhase::ChoosingBoon;
    W.Give(TEXT("Ricochet"),2);M->BoonChoices={Ricochet};M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("The third earned spear jump remains a valid acquisition"),D->IsEligible(Ricochet)&&D->AcquireChoice(0));
    TestTrue(TEXT("The final rank preserves the acquired rarity and grants all three jumps"),D->GetRank(TEXT("Ricochet"))==3&&D->GetRarity(TEXT("Ricochet"))==ERogueRarity::Common);
    FRogueStats Before;D->ApplyStats(Before);TestEqual(TEXT("Three earned ranks supply three real jumps"),Before.ChainCount,3);
    M->BoonChoices={Ricochet};M->BoonChoiceRarities={ERogueRarity::Legendary};
    const int32 Locks=D->GetChoiceCharges(TEXT("BlessingLock"));
    TestFalse(TEXT("Max-rank spear Ricochet cannot be locked as a meaningless rarity offer"),D->LockChoice(0));
    TestEqual(TEXT("Rejected no-op lock spends no charge"),D->GetChoiceCharges(TEXT("BlessingLock")),Locks);
    TestFalse(TEXT("A stale rarity-only callback cannot promote the capped spear passive"),D->AcquireChoice(0));
    TestTrue(TEXT("Rejected acquisition preserves ownership and its original rarity"),D->GetRank(TEXT("Ricochet"))==3&&D->GetRarity(TEXT("Ricochet"))==ERogueRarity::Common);
    TestTrue(TEXT("Reroll replaces the stale no-op card with usable upgrades"),D->RerollChoices());
    TestTrue(TEXT("Reroll contains no capped spear Ricochet and remains selectable"),!M->BoonChoices.IsEmpty()&&!M->BoonChoices.Contains(Ricochet));
    for(int32 Generation=0;Generation<32;++Generation)
    {
        D->GenerateChoices();
        TestTrue(TEXT("Ordinary generation excludes rarity-only spear Ricochet"),!M->BoonChoices.IsEmpty()&&!M->BoonChoices.Contains(Ricochet));
    }
    // Exhaust everything except one real rarity improvement. This exercises the
    // small-pool fallback instead of relying on the random draft to hide the bug.
    for(int32 Index=0;Index<D->GetDefinitions().Num();++Index)
    {M->BoonRanks[Index]=D->GetDefinitions()[Index].MaxRank;M->BoonRarities[Index]=ERogueRarity::Legendary;}
    // An unowned Moon Scythe keeps its uncapped Lunar Volley out of this
    // deliberately finite fallback fixture without inventing a rank ceiling.
    W.Give(TEXT("MoonScythe"),0);
    M->BoonRarities[Ricochet]=ERogueRarity::Common;M->BoonRarities[Farsight]=ERogueRarity::Unique;
    for(int32 Seed=1;Seed<=32;++Seed)
    {
        M->RunRandom.Initialize(Seed);D->GenerateChoices();
        TestTrue(TEXT("Small-pool fallback offers only the remaining meaningful improvement"),M->BoonChoices.Num()==1&&M->BoonChoices[0]==Farsight&&M->BoonChoiceRarities[0]==ERogueRarity::Legendary);
    }
    for(FName Character:{FName(TEXT("StyxWolf")),FName(TEXT("Atalanta")),FName(TEXT("Hecate"))})
    {
        M->Phase=ERoguePhase::Preparation;P->SelectCharacter(Character);M->Hero->RefreshStats();
        TestTrue(TEXT("Sword, bow and staff retain their existing max-rank Ricochet eligibility"),D->IsEligible(Ricochet));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePanCatalogTest,"ProjectRogue.Divinity.PanEligibilityQualityAndStableCatalog",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePanCatalogTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();const auto& Defs=D->GetDefinitions();
    TestEqual(TEXT("Pan appends a ninth school"),D->GetSchoolNames().Num(),9);
    TestEqual(TEXT("Existing final power retains its index"),D->FindPower(TEXT("StolenTime")),51);
    TestEqual(TEXT("Existing summon foundation retains its index"),D->FindPower(TEXT("AsphodelLegion")),36);
    TestEqual(TEXT("Titan is appended without moving any former gift"),D->FindPower(TEXT("TitansReach")),52);
    TestEqual(TEXT("Titan icon avoids old school emblem indices"),Defs[52].IconIndex,89);
    const FName Pan[]={TEXT("AlphaPack"),TEXT("Thornlash"),TEXT("BirdSwarm"),TEXT("StoneWard"),TEXT("WildGrowth"),TEXT("PackBond"),TEXT("LivingStone"),TEXT("WildConcord")};
    for(int32 I=0;I<UE_ARRAY_COUNT(Pan);++I)
    {
        const int32 Index=D->FindPower(Pan[I]);
        if(!TestEqual(TEXT("Each Pan power has a stable appended index"),Index,53+I))continue;
        TestEqual(TEXT("Every Pan gift belongs to Pan"),Defs[Index].SchoolIndex,8);
        TestEqual(TEXT("Pan icons use the new atlas block"),Defs[Index].IconIndex,80+I);
        for(int32 Rank=1;Rank<=Defs[Index].MaxRank;++Rank)for(ERogueRarity Quality:{ERogueRarity::Common,ERogueRarity::Magic,ERogueRarity::Rare,ERogueRarity::Unique,ERogueRarity::Legendary})
        {
            M->BoonRanks.Init(0,Defs.Num());M->BoonRarities.Init(ERogueRarity::Common,Defs.Num());
            M->BoonRanks[Index]=Rank-1;M->BoonChoices={Index};M->BoonChoiceRarities={Quality};
            const FString Description=D->DescribeChoice(0);
            TestTrue(TEXT("Every new rank and quality has an actual numerical preview"),Description.Contains(TEXT("Next: "))&&!Description.EndsWith(TEXT("Next: "))&&!Description.Contains(TEXT("nan"))&&!Description.Contains(TEXT("Unknown")));
        }
    }
    M->BoonRanks.Init(0,Defs.Num());M->BoonRarities.Init(ERogueRarity::Common,Defs.Num());M->Level=10;
    const auto Eligible=[&](FName Id){return D->IsEligible(D->FindPower(Id));};
    for(int32 I=0;I<4;++I)TestTrue(TEXT("Each active Pan foundation works without kills or other gifts"),Eligible(Pan[I]));
    for(int32 I=4;I<8;++I)TestFalse(TEXT("Support gifts require a useful foundation"),Eligible(Pan[I]));
    W.Give(TEXT("AlphaPack"));
    TestTrue(TEXT("Wolf pack unlocks Pan and Hades summon support"),Eligible(TEXT("PackBond"))&&Eligible(TEXT("GravePact"))&&Eligible(TEXT("UnfinishedBusiness")));
    TestFalse(TEXT("Area support is not offered for wolves alone"),Eligible(TEXT("WildGrowth")));
    W.Give(TEXT("PackBond"));TestFalse(TEXT("One active plus one support cannot qualify for Concord"),Eligible(TEXT("WildConcord")));
    W.Give(TEXT("StoneWard"));TestTrue(TEXT("Owned rocks unlock their regeneration and radius support"),Eligible(TEXT("LivingStone"))&&Eligible(TEXT("WildGrowth")));
    M->Level=9;TestFalse(TEXT("Legendary Pan still requires the level threshold"),Eligible(TEXT("WildConcord")));
    M->Level=10;TestTrue(TEXT("Two active Pan powers qualify at level ten"),Eligible(TEXT("WildConcord")));
    const int32 Concord=D->FindPower(TEXT("WildConcord"));M->BoonChoices={Concord};M->BoonChoiceRarities={ERogueRarity::Legendary};M->Phase=ERoguePhase::ChoosingBoon;
    TestTrue(TEXT("Concord is acquired through the real choice API"),D->AcquireChoice(0));
    TestFalse(TEXT("Legendary capstone cannot be applied twice"),D->AcquireChoice(0)||Eligible(TEXT("WildConcord")));
    TestEqual(TEXT("Capstone does not grant unowned vines"),D->GetRank(TEXT("Thornlash")),0);
    TestEqual(TEXT("Capstone does not grant unowned birds"),D->GetRank(TEXT("BirdSwarm")),0);
    const int32 Titan=D->FindPower(TEXT("TitansReach"));
    for(int32 Rank=1;Rank<=3;++Rank)
    {
        M->BoonRanks[Titan]=Rank-1;M->BoonRarities[Titan]=ERogueRarity::Common;M->BoonChoices={Titan};M->BoonChoiceRarities={ERogueRarity::Common};
        TestTrue(TEXT("Titan preview promises exact ordinary rank increments"),D->DescribeChoice(0).Contains(FString::Printf(TEXT("Next: +%d%% basic attack range"),Rank*20)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDivineRuntimeTest,"ProjectRogue.Divinity.RuntimePowersArmiesAndPause",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDivineRuntimeTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    W.Give(TEXT("Rend"),2);W.Give(TEXT("Winterbite"));W.Give(TEXT("Farsight"));W.Give(TEXT("Ricochet"));
    FRogueStats S;D->ApplyStats(S);TestTrue(TEXT("Spear Ricochet supplies a projectile jump while Farsight preserves melee damage and range"),S.BasicAttackDamageMultiplier>1.f&&S.Damage==18.f&&S.AttackInterval==.72f&&S.PrimaryAttackRangeMultiplier>1.f&&S.ChainCount==1&&S.ChainRange==360.f);
    FRogueProjectileOptions O;D->ConfigurePrimaryProjectile(O);TestTrue(TEXT("Melee receives bleed and chill without a meaningless flight-speed bonus"),O.BleedDamagePerSecond>0&&O.SlowFraction>0&&O.SpeedMultiplier==1.f);
    const FVector P(100,0,0);auto* E=M->SpawnEnemy(0,&P);E->Health=E->MaxHealth=500;
    W.Give(TEXT("Thunderbolt"));const float Before=E->Health;D->Tick(.01f);TestTrue(TEXT("Lightning deals actual enemy damage"),E->Health<Before);
    W.Give(TEXT("IonSparks"));
    const FVector SparkTarget(220,0,0);auto* Neighbor=M->SpawnEnemy(0,&SparkTarget);Neighbor->Health=Neighbor->MaxHealth=500;
    E->TakeHit(10000.f,false);const float BeforeSpark=Neighbor->Health;
    D->OnPrimaryHit(E,80.f,true);D->Tick(.2f);
    TestTrue(TEXT("Critical killing blows can spark to another living enemy"),Neighbor->Health<BeforeSpark);
    const float Remaining=D->GetCooldownRemaining(TEXT("Thunderbolt"));
    for(ERoguePhase Phase:{ERoguePhase::Playing,ERoguePhase::Paused,ERoguePhase::ChoosingBoon,ERoguePhase::Interacting})
    {
        M->Phase=Phase;M->ToggleRunOverview();TestTrue(TEXT("Overview opens above every active modal"),M->bRunOverviewOpen&&M->Phase==ERoguePhase::Paused);
        D->Tick(10.f);TestEqual(TEXT("Power cooldown remains frozen in overview"),D->GetCooldownRemaining(TEXT("Thunderbolt")),Remaining);
        M->ToggleRunOverview();TestTrue(TEXT("Overview restores exact previous phase"),M->Phase==Phase&&!M->bRunOverviewOpen);
    }
    M->Phase=ERoguePhase::Playing;
    W.Give(TEXT("AsphodelLegion"));W.Give(TEXT("ShadesOfStyx"));W.Give(TEXT("OssuaryArchers"));W.Give(TEXT("GraveCaptain"));
    D->Tick(.8f);M->Summons->TickComponent(1.f,LEVELTICK_All,nullptr);const auto Army=M->Summons->GetSnapshot();
    TestTrue(TEXT("Both armies raise immediately without kills"),Army.Warriors>0&&Army.Ghosts>0&&Army.Archers>0&&Army.Captains>0);
    TestTrue(TEXT("Every requested formation coexists without a separate capacity ceiling"),Army.ActiveCount==Army.Capacity&&Army.PoolCount>=Army.ActiveCount);
    const int Kills=M->Kills,Loot=M->RunLoot.Num();const int64 XP=M->Experience;
    for(ARogueSummon* Ally:M->Summons->GetPool())if(Ally&&Ally->IsActive())Ally->ReceiveDamage(100000.f);
    TestTrue(TEXT("Ally deaths grant no enemy rewards"),M->Kills==Kills&&M->Experience==XP&&M->RunLoot.Num()==Loot);
    W.Give(TEXT("SoulHarvest"));for(int I=0;I<5;++I)D->OnEnemyKilled(P,false,false,false);
    TestEqual(TEXT("Five owned kills remain below the soul threshold"),D->GetSoulCount(),0);
    D->OnEnemyKilled(P,false,false,false);TestEqual(TEXT("Six owned kills earn a soul"),D->GetSoulCount(),1);
    W.Give(TEXT("Seafoam"));M->Hero->Health=40;D->Tick(.01f);TestTrue(TEXT("Healing works with no new kills"),M->Hero->Health>40);
    W.Give(TEXT("Aegis"),3,ERogueRarity::Legendary);TestTrue(TEXT("Damage mitigation is actual and bounded"),D->ModifyIncomingDamage(100)<100&&D->ModifyIncomingDamage(100)>=35);
    W.Give(TEXT("Stormchain"));const float Old=D->GetValue(TEXT("Stormchain"));W.Give(TEXT("Stormchain"),1,ERogueRarity::Unique);TestTrue(TEXT("Stormchain quality has meaningful strength"),D->GetValue(TEXT("Stormchain"))>Old);
    M->EndRun(false);M->ReturnToPreparation();TestEqual(TEXT("No allies survive return to sanctuary"),M->Summons->GetSnapshot().ActiveCount,0);TestEqual(TEXT("Soul ledger resets"),D->GetSoulCount(),0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFoundationOffersTest,"ProjectRogue.Divinity.CharacterFoundationsAndMeleeDescriptions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFoundationOffersTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Atalanta")),FName(TEXT("Hecate")),FName(TEXT("StyxWolf"))})
    {
        // ReturnToPreparation deliberately rejects active runs. End the isolated fixture
        // first so every iteration actually selects and tests the requested character.
        M->EndRun(false);
        M->ReturnToPreparation();
        TestTrue(TEXT("Character selected in safe sanctuary"),M->Progression->SelectCharacter(Character));
        M->StartRun();
        const bool bMelee=Character==TEXT("FallenHoplite")||Character==TEXT("StyxWolf");
        auto* D=M->Divinity.Get();
        for(int32 Seed=0;Seed<24;++Seed)
        {
            M->RunRandom.Initialize(Seed);M->Level=2+Seed%3;
            D->GenerateChoices(Character==TEXT("Hecate")?ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp);
            TestEqual(TEXT("Foundations retain three different player choices"),TSet<int32>(M->BoonChoices).Num(),3);
            bool bFoundation=false;
            for(int32 I:M->BoonChoices)
            {
                const FName Id=D->GetDefinitions()[I].Id;
                bFoundation|=bMelee?Id==TEXT("Rend"):Character==TEXT("Atalanta")?Id==TEXT("Ricochet"):Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx");
                TestTrue(TEXT("Reserved offers obey ordinary eligibility"),D->IsEligible(I));
                TestEqual(TEXT("Offering a foundation never grants it"),M->BoonRank(I),0);
            }
            TestTrue(TEXT("Every early choice includes an unowned character foundation"),bFoundation);
        }
        const int32 Silver=D->FindPower(TEXT("SilverVolley"));
        const FString Text=D->DescribeEffect(Silver);
        TestTrue(TEXT("Silver describes the same basic-attack Echo for every weapon"),Text.Contains(TEXT("basic attacks Echo once"))&&Text.Contains(TEXT("Echo damage")));
        FRogueAffixRoll Roll;Roll.Type=ERogueAffix::ExtraProjectiles;Roll.Value=1;
        const FString AffixText=URogueProgression::DescribeAffix(Roll,M->Progression->GetPrimaryWeapon());
        TestTrue(TEXT("Legacy extra-projectile equipment describes its universal Echo conversion"),AffixText.Contains(TEXT("Basic attacks and Powers Echo once"))&&AffixText.Contains(TEXT("+5 percentage points")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSilverVolleyAcquisitionTest,"ProjectRogue.Divinity.SilverVolleyRanksQualityGearPreviewAndMeleeVisuals",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSilverVolleyAcquisitionTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* P=M->Progression.Get();
    const int32 Silver=D->FindPower(TEXT("SilverVolley"));
    TestFalse(TEXT("Silver fixture does not access a persistent profile"),P->IsPersistentProfile());
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf")),FName(TEXT("Atalanta")),FName(TEXT("Hecate"))})
    for(ERogueRarity Quality:{ERogueRarity::Common,ERogueRarity::Magic,ERogueRarity::Rare,ERogueRarity::Unique,ERogueRarity::Legendary})
    {
        M->EndRun(false);M->ReturnToPreparation();P->SelectCharacter(Character);M->StartRun();
        const float BaseEcho=M->Hero->Stats.EchoDamageBonus;
        const float BaseCycle=M->Hero->GetCombatStats().AttackInterval;
        for(int Rank=1;Rank<=3;++Rank)
        {
            TestEqual(TEXT("Silver preview enables exactly one Echo at every rank and rarity"),D->PreviewSilverVolleyAttackBonus(Rank,Quality),1);
            M->BoonChoices={Silver};M->BoonChoiceRarities={Quality};M->Phase=ERoguePhase::ChoosingBoon;
            TestTrue(TEXT("Silver card declares reduced secondary damage"),D->DescribeChoice(0).Contains(TEXT("damage")));
            M->ChooseBoon(0);
            TestEqual(TEXT("Real acquisition agrees with the one-Echo preview"),D->GetSilverVolleyAttackBonus(),1);
            TestTrue(TEXT("Silver enables the same basic-attack Echo for every weapon"),M->Hero->Stats.bBasicAttackEcho&&M->Hero->Stats.MeleeEchoCount==1);
            const float ExpectedEcho=BaseEcho+.02f*Rank*D->QualityMultiplier(Quality);
            TestTrue(TEXT("Silver ranks and rarity improve Echo damage by their exact quality-scaled amounts"),FMath::IsNearlyEqual(M->Hero->Stats.EchoDamageBonus,ExpectedEcho,.001f));
            TestTrue(TEXT("Silver leaves the primary attack cycle unchanged"),FMath::IsNearlyEqual(M->Hero->GetCombatStats().AttackInterval,BaseCycle,.001f));
            TestEqual(TEXT("Silver does not create additional simultaneous projectiles"),M->Hero->Stats.ProjectileCount,1);
            M->ChooseBoon(0);M->Hero->RefreshStats();M->Hero->RefreshStats();
            TestTrue(TEXT("Consumed choices and refreshes never duplicate an Echo or its damage bonus"),M->Hero->Stats.MeleeEchoCount==1&&M->Hero->Stats.ProjectileCount==1&&FMath::IsNearlyEqual(M->Hero->Stats.EchoDamageBonus,ExpectedEcho,.001f));
        }
        if(Quality!=ERogueRarity::Legendary)
        {
            M->BoonChoices={Silver};M->BoonChoiceRarities={ERogueRarity::Legendary};M->Phase=ERoguePhase::ChoosingBoon;M->ChooseBoon(0);
            TestEqual(TEXT("A capped-rank Legendary promotion retains one Echo"),D->GetSilverVolleyAttackBonus(),1);
            TestTrue(TEXT("A capped-rank Legendary promotion improves Echo damage"),FMath::IsNearlyEqual(M->Hero->Stats.EchoDamageBonus,BaseEcho+.06f*D->QualityMultiplier(ERogueRarity::Legendary),.001f));
        }
        TestFalse(TEXT("Maximum rank and rarity exhaust Silver offers"),D->IsEligible(Silver));
    }
    M->EndRun(false);M->ReturnToPreparation();M->StartRun();
    TestEqual(TEXT("New runs clear Silver bonuses"),D->GetSilverVolleyAttackBonus(),0);
    W.Give(TEXT("SilverVolley"),3,ERogueRarity::Common);
    TestEqual(TEXT("Synthetic old-rank fixtures receive bounded totals"),D->GetSilverVolleyAttackBonus(),1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUnlimitedMeleeRewardsTest,"ProjectRogue.Divinity.UnlimitedMeleeRewardConversionsAndRangedIdentity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueUnlimitedMeleeRewardsTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* P=M->Progression.Get();
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf")),FName(TEXT("Hecate")),FName(TEXT("Atalanta"))})
    {
        M->Phase=ERoguePhase::Preparation;P->SelectCharacter(Character);M->Hero->RefreshStats();M->Phase=ERoguePhase::Playing;
        const bool bMelee=M->Hero->IsMeleeWeapon();
        for(int32 Rank=1;Rank<=3;++Rank)for(ERogueRarity Rarity:{ERogueRarity::Common,ERogueRarity::Legendary})
        {
            M->BoonRanks.Init(0,D->GetDefinitions().Num());D->Reset();
            W.Give(TEXT("Ricochet"),Rank,Rarity);W.Give(TEXT("Farsight"),Rank,Rarity);
            const float Value=Rank*D->QualityMultiplier(Rarity);
            FRogueStats Stats;Stats.Damage=100.f;Stats.AttackInterval=.9f;
            Stats.Pierce=4;Stats.ChainCount=2;Stats.ChainRange=450.f;Stats.ChainDamageRetention=.6f;
            D->ApplyStats(Stats);
            FRogueProjectileOptions Options;D->ConfigurePrimaryProjectile(Options);
            TestTrue(TEXT("Farsight preserves the same explicit range bonus for every weapon"),FMath::IsNearlyEqual(Stats.PrimaryAttackRangeMultiplier,1.f+.05f*Value,.001f));
            TestEqual(TEXT("Power conversion never changes ranged pierce or basic attack count"),Stats.Pierce,4);
            TestEqual(TEXT("Power conversion never grants hidden extra attacks"),Stats.ProjectileCount,1);
            if(bMelee)
            {
                const bool bSpear=M->Hero->GetActiveWeapon()==ERogueWeapon::Spear;
                TestTrue(TEXT("Farsight retains basic damage while only Sword converts Ricochet to damage"),Stats.Damage==100.f&&FMath::IsNearlyEqual(Stats.BasicAttackDamageMultiplier,1.f+(bSpear?.025f:.04f)*Value,.001f));
                M->Hero->Stats=Stats;
                TestTrue(TEXT("The basic-only multiplier is consumed once by actual combat stats"),FMath::IsNearlyEqual(M->Hero->GetCombatStats().Damage,
                    ARogueHero::ApplyWeaponProfile(Stats,M->Hero->GetActiveWeapon()).Damage*Stats.BasicAttackDamageMultiplier,.001f));
                TestTrue(TEXT("Only Sword converts Ricochet to six percent attack speed per rank"),FMath::IsNearlyEqual(Stats.AttackInterval,bSpear?.9f:.9f/(1.f+.06f*Rank),.001f));
                TestTrue(TEXT("Spear receives real Ricochet jumps; Sword keeps its existing projectile budgets"),Stats.ChainCount==(bSpear?2+Rank:2)&&Stats.ChainRange==450.f&&FMath::IsNearlyEqual(Stats.ChainDamageRetention,bSpear?FMath::Min(.80f,.65f+.015f*Value):.6f,.001f)&&Options.SpeedMultiplier==1.f);
                const FString RicochetText=D->DescribePower(D->FindPower(TEXT("Ricochet")));
                TestTrue(TEXT("Ricochet wording reflects the active weapon's actual behavior"),bSpear?RicochetText.Contains(TEXT("every third basic attack"))&&RicochetText.Contains(TEXT("jumps"))&&!RicochetText.Contains(TEXT("Attack speed")):RicochetText.Contains(TEXT("Attack speed")));
            }
            else
            {
                TestTrue(TEXT("Ranged powers retain jump and range scaling with the owned Ricochet retention buff"),Stats.ChainCount==2+Rank&&FMath::IsNearlyEqual(Stats.ChainRange,450.f+45.f*Value,.001f)&&FMath::IsNearlyEqual(Stats.ChainDamageRetention,FMath::Min(.80f,.65f+.04f*Value),.001f));
                TestTrue(TEXT("Ranged powers retain flight speed and gain no melee damage or speed conversion"),FMath::IsNearlyEqual(Options.SpeedMultiplier,1.f+.10f*Value,.001f)&&Stats.Damage==100.f&&Stats.AttackInterval==.9f);
            }
        }
    }
    struct FConvertedTalent {const TCHAR* Character;const TCHAR* Id;float Damage;float Speed;float Range;};
    const FConvertedTalent Converted[]={
        {TEXT("FallenHoplite"),TEXT("Hoplite.BronzeDiscipline"),5,0,0},
        {TEXT("FallenHoplite"),TEXT("Hoplite.BronzeHorizon"),0,4,12},
        {TEXT("StyxWolf"),TEXT("StyxWolf.ExilesDiscipline"),4,0,0},
        {TEXT("StyxWolf"),TEXT("StyxWolf.CrescentPractice"),3,0,8},
        {TEXT("StyxWolf"),TEXT("StyxWolf.HuntersSweep"),0,0,0},
        {TEXT("StyxWolf"),TEXT("StyxWolf.LongFang"),0,0,12}
    };
    for(const FConvertedTalent& Talent:Converted)
    {
        M->Phase=ERoguePhase::Preparation;P->SelectCharacter(Talent.Character);
        P->Equipped.Init(FGuid(),P->GetEquipmentSlotCount());P->TalentRanks.Init(0,P->GetTalents().Num());
        const FRogueStats Before=P->CalculateStats({});const int32 Index=P->FindTalentIndex(Talent.Id);
        if(!TestTrue(TEXT("Each representative live melee talent has its stable ID"),P->TalentRanks.IsValidIndex(Index)))continue;
        P->TalentRanks[Index]=1;const FRogueStats After=P->CalculateStats({});
        TestTrue(FString::Printf(TEXT("Saved melee talent %s grants its current damage, speed and range bonuses"),Talent.Id),
            FMath::IsNearlyEqual(After.Damage*After.BasicAttackDamageMultiplier,Before.Damage*Before.BasicAttackDamageMultiplier*(1.f+Talent.Damage/100.f),.001f)&&
            FMath::IsNearlyEqual(After.AttackInterval,Before.AttackInterval/(1.f+Talent.Speed/100.f),.001f)&&
            FMath::IsNearlyEqual(After.PrimaryAttackRangeMultiplier,Before.PrimaryAttackRangeMultiplier+Talent.Range/100.f,.001f));
        TestTrue(TEXT("Converted talents do not retain obsolete melee target-count or falloff rewards"),After.Pierce==Before.Pierce&&After.ChainCount==Before.ChainCount&&After.ChainRange==Before.ChainRange&&After.ChainDamageRetention==Before.ChainDamageRetention);
    }
    M->Phase=ERoguePhase::Preparation;P->SelectCharacter(TEXT("Atalanta"));
    P->Equipped.Init(FGuid(),P->GetEquipmentSlotCount());P->TalentRanks.Init(0,P->GetTalents().Num());
    const FRogueStats BowBefore=P->CalculateStats({});P->TalentRanks[P->FindTalentIndex(TEXT("Atalanta.HuntersRelay"))]=1;
    const FRogueStats BowAfter=P->CalculateStats({});
    TestTrue(TEXT("The existing ranged keystone still grants chains and retention with its damage drawback"),BowAfter.ChainCount==BowBefore.ChainCount+2&&FMath::IsNearlyEqual(BowAfter.ChainDamageRetention,FMath::Min(.75f,BowBefore.ChainDamageRetention),.001f)&&FMath::IsNearlyEqual(BowAfter.Damage*BowAfter.BasicAttackDamageMultiplier,BowBefore.Damage*BowBefore.BasicAttackDamageMultiplier*.85f,.001f));
    TestFalse(TEXT("Conversion validation never attaches a persistent profile"),P->IsPersistentProfile());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUncappedAreaTest,"ProjectRogue.Divinity.AreaPulsesTargetedVinePathsAndBirds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueUncappedAreaTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    for(TActorIterator<ARogueArena> It(W.World);It;++It)It->SetSanctuary(true);
    M->Hero->SetActorLocation(FVector::ZeroVector);M->Hero->SetManualAim(true,FVector(1000,0,0));
    M->Hero->Stats=FRogueStats();M->LootChance=0;
    TArray<ARogueEnemy*> Crowd;
    for(int32 I=0;I<390;++I)
    {
        auto* Enemy=W.World->SpawnActor<ARogueEnemy>(FVector(55+(I%26)*3,-21+(I/26)*3,0),FRotator::ZeroRotator);
        Enemy->Initialize(0,1.f);Enemy->Health=Enemy->MaxHealth=1000.f;
        M->Enemies.Add(Enemy);Crowd.Add(Enemy);
    }
    M->Enemies.Add(Crowd[0]);
    auto Reset=[&]()
    {
        M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());D->Reset();
        for(ARogueEnemy* Enemy:Crowd)Enemy->Health=1000.f;
    };
    Reset();W.Give(TEXT("StaticField"));D->Tick(.01f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("The traveling core waits for its first timed pulse"),Enemy->Health,1000.f);
    D->Tick(.35f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("The first storm pulse hits every unique enemy beyond 384 once"),Enemy->Health,970.f);
    Reset();W.Give(TEXT("Thornlash"));D->Tick(.3f);
    const auto Vines=D->GetPanSnapshot().Vines;int32 VineVictims=0;
    for(ARogueEnemy* Enemy:Crowd)
    {
        bool Crossed=false;
        for(const auto& Vine:Vines){float Fraction=0.f;Crossed|=ARogueProjectile::SegmentHitsCircle(Vine.Start,Vine.End,Enemy->GetActorLocation(),24.f+Enemy->CollisionRadius,Fraction);}
        TestEqual(TEXT("Growing targeted vines pierce every physically crossed enemy once"),Enemy->Health,Crossed?955.f:1000.f);VineVictims+=Crossed?1:0;
    }
    TestTrue(TEXT("Vines preserve collateral without granting a global fan hit"),VineVictims>Vines.Num()&&VineVictims<Crowd.Num());
    TArray<float> BeforeVineTick;for(auto* Enemy:Crowd)BeforeVineTick.Add(Enemy->Health);
    D->Tick(.05f);for(int32 I=0;I<Crowd.Num();++I)TestEqual(TEXT("Continuing targeted paths cannot strike an earlier victim twice"),Crowd[I]->Health,BeforeVineTick[I]);
    Reset();W.Give(TEXT("BirdSwarm"));D->Tick(1.f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("A fixed aura pulse includes every unique enemy beyond 384"),Enemy->Health,990.4f);
    M->Phase=ERoguePhase::Paused;D->Tick(5.f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("Uncapped aura coverage still respects pause"),Enemy->Health,990.4f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerSlotCapTest,"ProjectRogue.Divinity.SixPowerCapAndUnlimitedPassives",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerSlotCapTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    TestEqual(TEXT("Innate weapon begins outside acquired slots"),D->GetAcquiredPowerCount(),0);
    for(FName Id:{FName(TEXT("Thunderbolt")),FName(TEXT("BloodNova")),FName(TEXT("FrostNova")),FName(TEXT("AsphodelLegion")),FName(TEXT("EmberFan")),FName(TEXT("CinderTrail"))})W.Give(Id);
    TestEqual(TEXT("Summon power consumes one slot, never one per minion"),D->GetAcquiredPowerCount(),6);
    for(FName Id:{FName(TEXT("Aegis")),FName(TEXT("Rend")),FName(TEXT("Winterbite")),FName(TEXT("FleetFoot")),FName(TEXT("QuickHands")),FName(TEXT("Bulwark")),FName(TEXT("RimeWard"))})
    {W.Give(Id);TestEqual(TEXT("Additional passive never consumes a power slot"),D->GetAcquiredPowerCount(),6);}
    TestFalse(TEXT("Independent on-hit attack cannot evade the cap"),D->IsEligible(D->FindPower(TEXT("IonSparks"))));
    TestTrue(TEXT("Dodge enhancement remains a passive outside the power cap"),D->IsEligible(D->FindPower(TEXT("GlacialTrail"))));
    TestTrue(TEXT("Owned power ranks remain eligible at cap"),D->IsEligible(D->FindPower(TEXT("Thunderbolt"))));
    TestTrue(TEXT("Attached upgrades remain eligible at cap"),D->IsEligible(D->FindPower(TEXT("Stormchain"))));
    const int32 Seventh=D->FindPower(TEXT("GraniteRing"));
    M->BoonChoices={Seventh};M->BoonChoiceRarities={ERogueRarity::Legendary};M->Phase=ERoguePhase::ChoosingBoon;
    TestFalse(TEXT("Stale or scripted seventh-power offer is rejected at acquisition"),D->AcquireChoice(0));
    TestEqual(TEXT("Rejected grant never mutates rank"),M->BoonRank(Seventh),0);
    for(int32 Seed=0;Seed<160;++Seed)
    {
        M->RunRandom.Initialize(Seed);D->GenerateChoices();
        TestTrue(TEXT("A capped build still receives useful options"),M->BoonChoices.Num()>0);
        for(int32 Index:M->BoonChoices)TestTrue(TEXT("All generated and fallback offers respect the cap"),D->GetCategory(D->GetDefinitions()[Index].Id)!=ERoguePowerCategory::Power||M->BoonRank(Index)>0);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWeaponPowerUpgradeTest,"ProjectRogue.Divinity.InnateWeaponTracksAndMasteryGates",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWeaponPowerUpgradeTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* P=M->Progression.Get();
    struct FDamageCase {FName Character;FName Upgrade;};
    const FDamageCase DamageCases[]={
        {FName(TEXT("FallenHoplite")),FName(TEXT("Spear.TemperedPoint"))},
        {FName(TEXT("Atalanta")),FName(TEXT("Bow.DrawStrength"))},
        {FName(TEXT("Hecate")),FName(TEXT("Staff.RunicFocus"))},
        {FName(TEXT("StyxWolf")),FName(TEXT("Sword.HonedEdge"))}};
    for(const FDamageCase& C:DamageCases)
    {
        M->Phase=ERoguePhase::Preparation;
        TestTrue(TEXT("Playable character can be selected for baseline weapon tuning"),P->SelectCharacter(C.Character));
        M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
        const FRogueStats Base=P->GetCharacterDefinition()->BaseStats;
        TestTrue(TEXT("Every playable character receives a further thirty-percent basic-attack reduction"),FMath::IsNearlyEqual(Base.BasicAttackDamageMultiplier,.8f*.7f));
        const float Bonus=C.Upgrade==TEXT("Sword.HonedEdge")?.20f:.30f;
        W.Give(C.Upgrade,1,ERogueRarity::Common);FRogueStats Common=Base;D->ApplyStats(Common);
        TestTrue(TEXT("Sword gains twenty percent while other weapon upgrades retain thirty percent"),FMath::IsNearlyEqual(Common.BasicAttackDamageMultiplier,Base.BasicAttackDamageMultiplier*(1.f+Bonus),.001f));
        TestEqual(TEXT("Weapon-damage upgrades do not alter the damage budget used by Powers and summons"),Common.Damage,Base.Damage);
        TestTrue(TEXT("Common weapon-damage copy matches its bonus"),D->DescribePower(D->FindPower(C.Upgrade)).Contains(C.Upgrade==TEXT("Sword.HonedEdge")?TEXT("+20%"):TEXT("+30%")));
        W.Give(C.Upgrade,1,ERogueRarity::Rare);FRogueStats Rare=Base;D->ApplyStats(Rare);
        TestTrue(TEXT("A Rare weapon-damage rank follows the existing rarity multiplier"),FMath::IsNearlyEqual(Rare.BasicAttackDamageMultiplier,Base.BasicAttackDamageMultiplier*(1.f+Bonus*1.45f),.001f));
        TestTrue(TEXT("Rare weapon copy rounds damage percentages while effects retain precision"),D->DescribePower(D->FindPower(C.Upgrade)).Contains(C.Upgrade==TEXT("Sword.HonedEdge")?TEXT("+29%"):TEXT("+44%")));
    }
    const float Quality[]={1.f,1.2f,1.45f,1.75f,2.1f};
    for(int32 Rarity=0;Rarity<UE_ARRAY_COUNT(Quality);++Rarity)
    {
        const ERogueRarity Q=static_cast<ERogueRarity>(Rarity);
        M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
        W.Give(TEXT("QuickHands"),1,Q);FRogueStats Speed;D->ApplyStats(Speed);
        const float SpeedPercent=10.f*Quality[Rarity];
        TestTrue(TEXT("Quick Hands starts at ten percent and scales through every rarity"),FMath::IsNearlyEqual(Speed.AttackInterval,.72f/(1.f+SpeedPercent/100.f),.00001f));
        TestTrue(TEXT("Quick Hands copy uses whole percentages"),D->DescribePower(D->FindPower(TEXT("QuickHands"))).Contains(TEXT("+")+RogueNumberFormatting::Whole(SpeedPercent)+TEXT("%")));
        M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
        W.Give(TEXT("TitansReach"),1,Q);FRogueStats Reach;D->ApplyStats(Reach);
        const float ReachPercent=20.f*Quality[Rarity];
        TestTrue(TEXT("Titan's Reach starts at twenty percent and scales through every rarity"),FMath::IsNearlyEqual(Reach.PrimaryAttackRangeMultiplier,1.f+ReachPercent/100.f,.001f));
        TestTrue(TEXT("Titan's Reach copy uses whole percentages"),D->DescribePower(D->FindPower(TEXT("TitansReach"))).Contains(TEXT("+")+RogueNumberFormatting::Whole(ReachPercent)+TEXT("%")));
    }
    M->Phase=ERoguePhase::Preparation;TestTrue(TEXT("Spear fixture returns to Fallen Hoplite"),P->SelectCharacter(TEXT("FallenHoplite")));
    M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    TestTrue(TEXT("Spear's free upgrade is initially offered"),D->IsEligible(D->FindPower(TEXT("Spear.TemperedPoint"))));
    TestFalse(TEXT("Bow upgrade is excluded from spear offers"),D->IsEligible(D->FindPower(TEXT("Bow.DrawStrength"))));
    FRogueStats Before;D->ApplyStats(Before);W.Give(TEXT("Spear.TemperedPoint"));W.Give(TEXT("Spear.LongHaft"));W.Give(TEXT("Spear.Flurry"));
    FRogueStats After;D->ApplyStats(After);
    TestTrue(TEXT("Real spear upgrades change damage, geometry and cadence"),After.BasicAttackDamageMultiplier>Before.BasicAttackDamageMultiplier&&After.PrimaryAttackRangeMultiplier>Before.PrimaryAttackRangeMultiplier&&After.AttackInterval<Before.AttackInterval);
    TestEqual(TEXT("Weapon upgrades spend no acquired slots"),D->GetAcquiredPowerCount(),0);
    M->Level=12;W.Give(TEXT("EmberFan"),3);
    const int32 Might=D->FindPower(TEXT("PowerMight.EmberFan")),Breadth=D->FindPower(TEXT("PowerReach.EmberFan"));
    TestFalse(TEXT("Advanced specialization requires real permanent mastery"),D->IsEligible(Might));
    auto& State=const_cast<FRogueQuestSaveData&>(M->Progression->GetQuestState());
    FRogueQuestProgress First;First.Id=RogueQuests::MasteryQuestId(TEXT("EmberFan"),1);First.bCompleted=First.bRewarded=true;State.Progress.Add(First);
    TestTrue(TEXT("Mastery I unlocks potency at required parent rank"),D->IsEligible(Might));
    FRogueQuestProgress Second;Second.Id=RogueQuests::MasteryQuestId(TEXT("EmberFan"),2);Second.bCompleted=Second.bRewarded=true;State.Progress.Add(Second);
    TestTrue(TEXT("Mastery II reveals the alternative specialization"),D->IsEligible(Breadth));
    W.Give(TEXT("PowerMight.EmberFan"));
    TestFalse(TEXT("One run cannot stack both mutually exclusive specializations"),D->IsEligible(Breadth));
    TestTrue(TEXT("Potency has the advertised actual tradeoff"),D->GetPowerDamageMultiplier(TEXT("EmberFan"))>1.f&&D->GetPowerAreaMultiplier(TEXT("EmberFan"))<1.f);
    TestEqual(TEXT("Specialization upgrades its parent without another slot"),D->GetAcquiredPowerCount(),1);
    D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());
    TestEqual(TEXT("Run reset clears weapon and power allocations"),D->GetAcquiredPowerCount(),0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCinderTrailMovementTest,"ProjectRogue.Divinity.CinderTrailDistanceCadenceOverlapAndLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCinderTrailMovementTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* Hero=M->Hero.Get();
    const auto Reset=[&]()
    {
        D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
        M->Phase=ERoguePhase::Playing;Hero->SetActorLocation(FVector::ZeroVector);Hero->Stats=FRogueStats();W.Give(TEXT("CinderTrail"));
    };
    Reset();const auto Profile=D->GetCinderTrailProfile();
    const auto Walk=[&](int32 Steps)
    {
        Reset();D->Tick(0.f);
        for(int32 Step=1;Step<=Steps;++Step){Hero->SetActorLocation(FVector(380.f*Step/Steps,0,0));D->Tick(2.f/Steps);}
        return D->GetCinderTrailSnapshot();
    };
    const auto Coarse=Walk(10),Fine=Walk(80);
    TestTrue(TEXT("A short walk leaves a few separated fire patches instead of dense repeated flames"),Coarse.Num()>=4&&Coarse.Num()<=6);
    TestTrue(TEXT("Ordinary patches keep light footprint overlap without crowding their centers"),Profile.Spacing>Profile.Radius&&Profile.Spacing<Profile.Radius*2.f);
    TestEqual(TEXT("Movement-distance spacing is independent of frame rate"),Fine.Num(),Coarse.Num());
    for(int32 Index=0;Index<FMath::Min(Fine.Num(),Coarse.Num());++Index)
    {
        TestTrue(TEXT("Different tick rates place the same trail patches"),Fine[Index].Position.Equals(Coarse[Index].Position,.02f));
        if(Index)TestTrue(TEXT("Consecutive fire patches overlap enough to read as one trail"),FVector::Dist2D(Fine[Index-1].Position,Fine[Index].Position)<Fine[Index].Radius*2.f);
    }
    M->Phase=ERoguePhase::Paused;const auto Paused=D->GetCinderTrailSnapshot();D->Tick(10.f);
    TestEqual(TEXT("Menus freeze fire lifetime"),D->GetCinderTrailSnapshot()[0].Age,Paused[0].Age);
    M->Phase=ERoguePhase::Playing;const FVector Shift(32768,-32768,0);Hero->ApplyWorldOffset(Shift,false);D->ApplyWorldOffset(Shift);
    TestTrue(TEXT("World rebasing keeps a captured ground patch aligned"),D->GetCinderTrailSnapshot()[0].Position.Equals(Paused[0].Position+Shift,.01f));
    D->Tick(0.f);TestEqual(TEXT("World rebasing does not paint a false trail"),D->GetCinderTrailSnapshot().Num(),Paused.Num());
    D->Tick(8.f);TestEqual(TEXT("Standing still lets the entire trail expire without replenishment"),D->GetCinderTrailSnapshot().Num(),0);

    Reset();const FVector TargetPosition(20,0,0);auto* Enemy=M->SpawnEnemy(0,&TargetPosition);Enemy->Health=Enemy->MaxHealth=10000.f;M->Enemies.Add(Enemy);
    D->Tick(0.f);const float FirstDamage=10000.f-Enemy->Health;
    for(int32 Step=0;Step<8;++Step){Hero->SetActorLocation(FVector(Step%2?0:Profile.Spacing,0,0));D->Tick(0.f);}
    TestTrue(TEXT("Overlap fixture contains several simultaneous patches"),D->GetCinderTrailSnapshot().Num()>3);
    const float BeforeTick=Enemy->Health;D->Tick(Profile.TickInterval);
    TestTrue(TEXT("Overlapping patches and duplicate enemy entries deal one damage packet per tick"),FMath::IsNearlyEqual(BeforeTick-Enemy->Health,FirstDamage,.001f));
    const float AfterTick=Enemy->Health;D->Tick(.01f);TestEqual(TEXT("Fire cannot deal damage on every rendering frame"),Enemy->Health,AfterTick);

    const auto RankOne=D->GetCinderTrailProfile();W.Give(TEXT("CinderTrail"),3,ERogueRarity::Legendary);const auto RankThree=D->GetCinderTrailProfile();
    TestTrue(TEXT("Cinder ranks improve patch size, persistence, damage and tick period"),RankThree.Radius>RankOne.Radius&&RankThree.Lifetime>RankOne.Lifetime&&RankThree.DamagePerTick>RankOne.DamagePerTick&&RankThree.TickInterval<RankOne.TickInterval);
    W.Give(TEXT("PowerReach.CinderTrail"));const auto Breadth=D->GetCinderTrailProfile();
    TestTrue(TEXT("Breadth extends trail lifetime and width with its damage tradeoff"),Breadth.Lifetime>RankThree.Lifetime&&Breadth.Radius>RankThree.Radius&&Breadth.DamagePerTick<RankThree.DamagePerTick&&Breadth.TickInterval<RankThree.TickInterval);

    Reset();Hero->Stats.MoveSpeed=10000;D->Tick(0.f);
    for(int32 Step=0;Step<120;++Step){Hero->AddActorWorldOffset(FVector(100,0,0));D->Tick(.01f);}
    TestTrue(TEXT("High-speed movement has a bounded live patch budget"),D->GetCinderTrailSnapshot().Num()<=64);
    D->Reset();TestEqual(TEXT("Run reset clears trail state"),D->GetCinderTrailSnapshot().Num(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMasteryGroundPowerTest,"ProjectRogue.Divinity.GroundPowersStayAnchoredAndWaveHitsOnce",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMasteryGroundPowerTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    M->Hero->SetActorLocation(FVector::ZeroVector);M->Hero->SetManualAim(true,FVector(1000,0,0));
    auto Spawn=[&](FVector Position){auto* Enemy=M->SpawnEnemy(0,&Position);Enemy->Health=Enemy->MaxHealth=10000;return Enemy;};
    ARogueEnemy* Inside=Spawn(FVector(40,0,0));ARogueEnemy* Distant=Spawn(FVector(1000,0,0));
    W.Give(TEXT("CinderTrail"));D->Tick(.01f);
    TestTrue(TEXT("New fire patch deals real damage"),Inside->Health<10000);
    const float Initial=Inside->Health;M->Hero->SetActorLocation(FVector(1000,0,0));D->Tick(.51f);
    TestTrue(TEXT("Existing ground patch damages enemies at captured position"),Inside->Health<Initial);
    TestEqual(TEXT("Ground patch does not chase its moving owner"),Distant->Health,10000.f);
    M->Phase=ERoguePhase::Paused;const float Paused=Inside->Health;D->Tick(8.f);TestEqual(TEXT("Ground effects pause in menus"),Inside->Health,Paused);
    M->Phase=ERoguePhase::Playing;D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());M->Hero->SetActorLocation(FVector::ZeroVector);
    W.Give(TEXT("FaultLine"));Inside->Health=10000;D->Tick(.3f);const float Once=Inside->Health;
    TestTrue(TEXT("Earth fissure deals damage in its advancing lane"),Once<10000);
    D->Tick(.1f);TestEqual(TEXT("Same fissure never repeatedly hits the same enemy"),Inside->Health,Once);
    D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());W.Give(TEXT("FrozenSpikes"));Inside->Health=10000;
    D->Tick(.1f);TestEqual(TEXT("Ice eruption waits for its visible warning"),Inside->Health,10000.f);
    D->Tick(.4f);TestTrue(TEXT("Ice eruption resolves after warning"),Inside->Health<10000);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWeaponUpgradeDamageTest,"ProjectRogue.Divinity.WeaponUpgradeDamageIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWeaponUpgradeDamageTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* Hero=M->Hero.Get();
    Hero->Stats=FRogueStats();Hero->Stats.ExecuteDamageMultiplier=1.15f;
    const auto EnemyAt=[&](FVector Position)
    {
        auto* Enemy=M->SpawnEnemy(0,&Position);Enemy->MaxHealth=10000.f;Enemy->Health=2000.f;
        Enemy->PhysicalResistance=0.f;Enemy->TypeResistances=FRogueDamageTypeValues();Enemy->Shield=0.f;
        return Enemy;
    };
    auto* Target=EnemyAt(FVector(100,0,0));
    const auto Damage=[&](FName Source,ERogueDamageDelivery Delivery,bool Summon=false)
    {
        Target->Health=2000.f;FRogueDamageHit Hit;Hit.Amount=100.f;Hit.SourceId=Source;Hit.Delivery=Delivery;Hit.bFromSummon=Summon;
        Target->TakeTypedHitFrom(FVector::ZeroVector,Hit);return 2000.f-Target->Health;
    };
    const float OriginalSpell=Damage(TEXT("Power.EmberFan"),ERogueDamageDelivery::Area);
    W.Give(TEXT("Spear.Impale"));
    FRogueStats Aggregate;D->ApplyStats(Aggregate);
    TestEqual(TEXT("Impale never changes the general execute pool"),Aggregate.ExecuteDamageMultiplier,1.f);
    TestTrue(TEXT("Impale adds its twenty percent only to the low-health spear weapon hit"),FMath::IsNearlyEqual(Damage(TEXT("Weapon.Spear"),ERogueDamageDelivery::Weapon|ERogueDamageDelivery::Melee),135.f,.001f));
    TestTrue(TEXT("Independent powers retain exactly their previous execute damage"),FMath::IsNearlyEqual(Damage(TEXT("Power.EmberFan"),ERogueDamageDelivery::Area),OriginalSpell,.001f));
    TestTrue(TEXT("Other weapon damage cannot receive Impale"),FMath::IsNearlyEqual(Damage(TEXT("Weapon.Staff"),ERogueDamageDelivery::Weapon|ERogueDamageDelivery::Projectile),115.f,.001f));
    TestTrue(TEXT("Summon attacks never receive either weapon execute bonus"),FMath::IsNearlyEqual(Damage(TEXT("Summon.AsphodelLegion"),ERogueDamageDelivery::Summon|ERogueDamageDelivery::Melee,true),100.f,.001f));
    TestTrue(TEXT("Even spear-attributed DOT cannot receive Impale"),FMath::IsNearlyEqual(Damage(TEXT("Weapon.Spear"),ERogueDamageDelivery::Weapon|ERogueDamageDelivery::DamageOverTime),100.f,.001f));

    M->Phase=ERoguePhase::Preparation;TestTrue(TEXT("Staff damage fixture selects its real weapon family"),M->Progression->SelectCharacter(TEXT("Hecate")));M->StartRun();
    Hero=M->Hero.Get();Hero->SetActorLocation(FVector::ZeroVector);Hero->Stats=FRogueStats();
    Hero->Stats.Damage=100.f;Hero->Stats.BasicAttackDamageMultiplier=1.4f;Hero->Stats.DamageTypeBonuses.Magic=.5f;Hero->Stats.CritChance=0.f;
    W.Give(TEXT("Staff.Resonance"));W.Give(TEXT("SilverVolley"),2);
    auto* Direct=EnemyAt(FVector(200,0,0));auto* Nearby=EnemyAt(FVector(200,80,0));
    const float DirectBefore=Direct->Health,NearbyBefore=Nearby->Health;
    FRogueProjectileOptions Options;D->ConfigurePrimaryProjectile(Options);
    const FRogueStats Attack=Hero->GetCombatStats();
    auto* Shot=ARogueProjectile::SpawnBounded(W.World,FVector::ZeroVector);
    if(!TestNotNull(TEXT("Real staff projectile can be created"),Shot))return false;
    // Reduced native splash leaves the nearby target outside the ordinary blast,
    // while still inside Resonance's radius.
    Shot->InitializeWeapon(FVector::ForwardVector,Attack.Damage,0,ERogueWeapon::Staff,.25f,900.f,0.f,false,true);
    Shot->ConfigureOptions(Options);Shot->Tick(.4f);
    const float ExpectedBolt=100.f*1.4f*1.45f*1.5f;
    TestTrue(TEXT("Actual staff hit contains the weapon profile, basic bonus and one magic bonus, with no Silver main-hit bonus"),FMath::IsNearlyEqual(DirectBefore-Direct->Health,ExpectedBolt,.005f));
    TestTrue(TEXT("Resonance is exactly one quarter of the real staff hit with typed bonus applied once"),FMath::IsNearlyEqual(NearbyBefore-Nearby->Health,ExpectedBolt*.25f,.005f));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMoonlitRenewalTest,"ProjectRogue.Divinity.MoonlitRenewalRanksRarityAndContinuousHealing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMoonlitRenewalTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* P=M->Progression.Get();auto* Hero=M->Hero.Get();
    M->Phase=ERoguePhase::Preparation;P->SelectCharacter(TEXT("StyxWolf"));M->StartRun();M->MaximumEnemies=0;
    const FName Id=TEXT("Sword.MoonDance");const int32 Index=D->FindPower(Id);
    if(!TestTrue(TEXT("The existing upgrade identity remains available"),Index!=INDEX_NONE))return false;
    TestEqual(TEXT("The new displayed name preserves the sword upgrade"),D->GetDefinitions()[Index].Name,FString(TEXT("Moonlit Renewal")));
    TestEqual(TEXT("The existing two-rank limit remains"),D->GetDefinitions()[Index].MaxRank,2);
    TestEqual(TEXT("Sword Mastery I still gates this upgrade"),D->GetMasteryRequirement(Id),RogueQuests::MasteryQuestId(D->GetWeaponPowerId(ERogueWeapon::Sword),1));
    M->Level=8;
    TestFalse(TEXT("A sword alone does not bypass mastery"),D->IsEligible(Index));
    auto& State=const_cast<FRogueQuestSaveData&>(P->GetQuestState());FRogueQuestProgress Mastery;
    Mastery.Id=D->GetMasteryRequirement(Id);Mastery.bCompleted=Mastery.bRewarded=true;State.Progress.Add(Mastery);
    TestTrue(TEXT("Sword Mastery I retains eligibility"),D->IsEligible(Index));
    const FRogueStats Base=Hero->Stats;
    W.Give(TEXT("Sword.MeasuredCuts"));FRogueStats Measured=Base;D->ApplyStats(Measured);
    TestTrue(TEXT("Common Measured Cuts adds exactly ten percent attack speed"),FMath::IsNearlyEqual(Measured.AttackInterval,Base.AttackInterval/1.1f,.00001f));
    M->BoonRanks.Init(0,D->GetDefinitions().Num());
    for(int32 Rarity=0;Rarity<5;++Rarity)for(int32 Rank:{1,2})
    {
        W.Give(Id,Rank,static_cast<ERogueRarity>(Rarity));Hero->RefreshStats();
        const float PerSecond=.1f*(Rarity+1)*Rank;
        TestTrue(TEXT("Regeneration copy retains meaningful decimal rates"),D->DescribePower(Index).Contains(FString::Printf(TEXT("+%.1f per second"),PerSecond)));
        for(int32 FPS:{30,120})
        {
            Hero->Health=20.f;
            for(int32 Frame=0;Frame<2*FPS;++Frame)D->Tick(1.f/FPS);
            TestTrue(TEXT("Each owned rank regenerates continuously at its rarity rate, independent of frame rate"),FMath::IsNearlyEqual(Hero->Health,20.f+2.f*PerSecond,.001f));
        }
        const float Damage=Hero->Stats.BasicAttackDamageMultiplier;
        D->OnHeroDodge(FVector::ZeroVector,FVector(100,0,0));
        TestEqual(TEXT("Moonlit Renewal never arms the former dodge damage bonus"),Hero->Stats.BasicAttackDamageMultiplier,Damage);
        Hero->RefreshStats();TestEqual(TEXT("Stat rebuilding cannot add the removed damage effect"),Hero->Stats.BasicAttackDamageMultiplier,Base.BasicAttackDamageMultiplier);
    }
    Hero->Health=20.f;M->Phase=ERoguePhase::Paused;D->Tick(10.f);TestEqual(TEXT("Pause never regenerates Life"),Hero->Health,20.f);
    M->Phase=ERoguePhase::ChoosingBoon;D->Tick(10.f);TestEqual(TEXT("Choice menus never regenerate Life"),Hero->Health,20.f);
    M->Phase=ERoguePhase::Playing;M->bInSanctuary=true;D->Tick(10.f);TestEqual(TEXT("Sanctuary time never regenerates Life"),Hero->Health,20.f);M->bInSanctuary=false;
    Hero->Health=Hero->Stats.MaxHealth-.05f;D->Tick(1.f);TestEqual(TEXT("Regeneration stops at Maximum Life"),Hero->Health,Hero->Stats.MaxHealth);
    const FGuid PreviousRun=M->RunId;
    M->EndRun(false);M->ReturnToPreparation();M->StartRun();
    TestTrue(TEXT("The normal end, sanctuary and embark flow starts a new run"),M->Phase==ERoguePhase::Playing&&M->RunId!=PreviousRun);
    TestEqual(TEXT("The new run clears Moonlit Renewal ownership"),D->GetRank(Id),0);
    Hero->Health=20.f;D->Tick(2.f);TestEqual(TEXT("A new run cannot retain regeneration from previous ranks"),Hero->Health,20.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWholeNumberDisplayTest,"ProjectRogue.UI.WholeDamageAndPercentagesPreservePrecision",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWholeNumberDisplayTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Positive and negative halves round away from zero"),RogueNumberFormatting::Whole(14.5)+TEXT(" / ")+RogueNumberFormatting::Whole(-14.5),FString(TEXT("15 / -15")));
    TestEqual(TEXT("Small values never expose negative zero"),RogueNumberFormatting::SignedWhole(-.1),FString(TEXT("+0")));
    TestEqual(TEXT("Percentage comparisons match their displayed endpoints"),RogueNumberFormatting::WholeComparison(5.4,7.6,TEXT("%")),FString(TEXT("+3%  (5% → 8%)")));
    const FRogueAffixRoll Fractional{ERogueAffix::CritChance,2.6f};
    TestEqual(TEXT("The shared gear and talent affix formatter rounds percentage bonuses"),URogueProgression::DescribeAffix(Fractional),FString(TEXT("Critical hit chance +3%")));
    TestEqual(TEXT("Formatting cannot mutate the saved roll"),Fractional.Value,2.6f);
    TestEqual(TEXT("Drawbacks retain their sign"),URogueProgression::DescribeAffix({ERogueAffix::Strength,-2.6f}),FString(TEXT("Basic attack damage -3%")));
    TestEqual(TEXT("Cooldown benefits retain their negative sign"),URogueProgression::DescribeAffix({ERogueAffix::Cooldown,2.6f}),FString(TEXT("Power cooldown and dodge recharge -3%")));
    TestTrue(TEXT("Fractional Echo bonuses use the same whole percentage display"),URogueProgression::DescribeAffix({ERogueAffix::ExtraProjectiles,.5f}).Contains(TEXT("+3 percentage points")));
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FRegexPattern DecimalPercent(TEXT("[0-9]+\\.[0-9]+%"));
    const FRegexPattern DecimalDamage(TEXT("[0-9]+\\.[0-9]+ (?:physical |magic |fire |lightning |ice |earth |burning |bleed )?(?:damage|bleed/sec)"));
    for(int32 Rarity=0;Rarity<5;++Rarity)for(int32 Index=0;Index<D->GetDefinitions().Num();++Index)
    {
        const FName Id=D->GetDefinitions()[Index].Id;W.Give(Id,1,static_cast<ERogueRarity>(Rarity));
        const FString Description=D->DescribePower(Index);
        FRegexMatcher PercentMatch(DecimalPercent,Description),DamageMatch(DecimalDamage,Description);
        TestFalse(*FString::Printf(TEXT("%s has whole percentages at rarity %d"),*Id.ToString(),Rarity),PercentMatch.FindNext());
        TestFalse(*FString::Printf(TEXT("%s has whole damage at rarity %d"),*Id.ToString(),Rarity),DamageMatch.FindNext());
        M->BoonRanks[Index]=0;
    }
    const auto& Talents=URogueProgression::GetTalents();
    for(int32 Index=0;Index<Talents.Num();++Index)
    {
        FRegexMatcher Match(DecimalPercent,URogueProgression::DescribeTalentRank(Index,Talents[Index].MaxRank));
        TestFalse(*FString::Printf(TEXT("Talent %s has whole percentages"),*Talents[Index].Id.ToString()),Match.FindNext());
    }
    return true;
}
#endif
