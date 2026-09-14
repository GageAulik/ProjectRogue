#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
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
    TestEqual(TEXT("61 distinct implemented powers"),Defs.Num(),61);TSet<FName> Ids;int SchoolCounts[9]={};int LegendaryCounts[9]={};
    for(const auto& P:Defs){Ids.Add(P.Id);++SchoolCounts[P.SchoolIndex];if(P.bLegendaryOnly)++LegendaryCounts[P.SchoolIndex];TestFalse(TEXT("Every power has an explanation"),P.Description.IsEmpty());}
    TestEqual(TEXT("No repeated power IDs"),Ids.Num(),61);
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
            if(M->BoonRank(I)>=Defs[I].MaxRank)TestTrue(TEXT("Max-rank offer must improve quality"),int(M->BoonChoiceRarities[Slot])>int(M->BoonRarities[I]));
            SawUnique|=M->BoonChoiceRarities[Slot]==ERogueRarity::Unique;SawLegend|=M->BoonChoiceRarities[Slot]==ERogueRarity::Legendary;
        }
        TestEqual(TEXT("No duplicate cards"),Choices.Num(),M->BoonChoices.Num());
    }
    TestTrue(TEXT("Unique and Legendary offers occur naturally"),SawUnique&&SawLegend);
    const int Ricochet=D->FindPower(TEXT("Ricochet"));M->BoonRanks[Ricochet]=3;M->BoonRarities[Ricochet]=ERogueRarity::Magic;
    M->BoonChoices={Ricochet};M->BoonChoiceRarities={ERogueRarity::Unique};M->Phase=ERoguePhase::ChoosingBoon;
    TestTrue(TEXT("Higher quality improves a capped power"),D->AcquireChoice(0));TestEqual(TEXT("Rank stays capped"),M->BoonRank(Ricochet),3);
    TestTrue(TEXT("Rarity upgrade retained"),M->BoonRarities[Ricochet]==ERogueRarity::Unique);
    TestFalse(TEXT("A consumed choice cannot apply twice"),D->AcquireChoice(0));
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
        TestTrue(TEXT("Titan preview promises exact ordinary rank increments"),D->DescribeChoice(0).Contains(FString::Printf(TEXT("Next: +%d%% basic attack range"),Rank*25)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDivineRuntimeTest,"ProjectRogue.Divinity.RuntimePowersArmiesAndPause",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDivineRuntimeTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    W.Give(TEXT("Rend"),2);W.Give(TEXT("Winterbite"));W.Give(TEXT("Farsight"));W.Give(TEXT("Ricochet"));
    FRogueStats S;D->ApplyStats(S);TestTrue(TEXT("Melee power conversions provide basic damage, attack speed and range without obsolete target rewards"),S.BasicAttackDamageMultiplier>1.f&&S.Damage==18.f&&S.AttackInterval<.72f&&S.PrimaryAttackRangeMultiplier>1.f&&S.ChainCount==0&&S.ChainRange==360.f);
    FRogueProjectileOptions O;D->ConfigurePrimaryProjectile(O);TestTrue(TEXT("Melee receives bleed and chill without a meaningless flight-speed bonus"),O.BleedDamagePerSecond>0&&O.SlowFraction>0&&O.SpeedMultiplier==1.f);
    const FVector P(100,0,0);auto* E=M->SpawnEnemy(0,&P);E->Health=E->MaxHealth=500;
    W.Give(TEXT("Thunderbolt"));const float Before=E->Health;D->Tick(.01f);TestTrue(TEXT("Lightning deals actual enemy damage"),E->Health<Before);
    const float Remaining=D->GetCooldownRemaining(TEXT("Thunderbolt"));
    W.Give(TEXT("IonSparks"));
    const FVector SparkTarget(220,0,0);auto* Neighbor=M->SpawnEnemy(0,&SparkTarget);Neighbor->Health=Neighbor->MaxHealth=500;
    E->TakeHit(10000.f,false);const float BeforeSpark=Neighbor->Health;
    D->OnPrimaryHit(E,80.f,true);
    TestTrue(TEXT("Critical killing blows can spark to another living enemy"),Neighbor->Health<BeforeSpark);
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
    TestTrue(TEXT("Actor count remains below capacity"),Army.ActiveCount<=Army.Capacity&&Army.PoolCount<=24);
    const int Kills=M->Kills,XP=M->Experience,Loot=M->RunLoot.Num();
    for(ARogueSummon* Ally:M->Summons->GetPool())if(Ally&&Ally->IsActive())Ally->ReceiveDamage(100000.f);
    TestTrue(TEXT("Ally deaths grant no enemy rewards"),M->Kills==Kills&&M->Experience==XP&&M->RunLoot.Num()==Loot);
    W.Give(TEXT("SoulHarvest"));for(int I=0;I<4;++I)D->OnEnemyKilled(P,false,false,false);
    TestEqual(TEXT("Four owned kills earn a soul"),D->GetSoulCount(),1);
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
            D->GenerateChoices();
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
        TestTrue(TEXT("Power language matches actual weapon"),bMelee?Text.Contains(TEXT("basic attacks")):Text.Contains(TEXT("projectile")));
        FRogueAffixRoll Roll;Roll.Type=ERogueAffix::ExtraProjectiles;Roll.Value=1;
        TestTrue(TEXT("Equipment language follows the viewed character"),URogueProgression::DescribeAffix(Roll,M->Progression->GetPrimaryWeapon()).Contains(bMelee?TEXT("basic attack per cycle"):TEXT("projectile")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSilverVolleyAcquisitionTest,"ProjectRogue.Divinity.SilverVolleyRanksQualityGearPreviewAndMeleeVisuals",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSilverVolleyAcquisitionTest::RunTest(const FString& Parameters)
{
    RoguePowerTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* P=M->Progression.Get();
    const int32 Silver=D->FindPower(TEXT("SilverVolley"));
    if(!TestTrue(TEXT("Silver Volley exists in the live catalog"),Silver!=INDEX_NONE))return false;
    TestFalse(TEXT("Acquisition fixture never reads or writes a human save"),P->IsPersistentProfile());
    M->EndRun(false);M->ReturnToPreparation();
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf")),FName(TEXT("Atalanta")),FName(TEXT("Hecate"))})
    {
        if(!TestTrue(TEXT("The real character loadout is selected"),P->SelectCharacter(Character)))continue;
        const bool bMelee=Character==TEXT("FallenHoplite")||Character==TEXT("StyxWolf");
        for(int32 WithGear=0;WithGear<=1;++WithGear)
        {
            if(WithGear)
            {
                const FRogueItem* EquippedWeapon=P->GetEquippedItem(ERogueSlot::Weapon);
                if(!TestNotNull(TEXT("A compatible starter weapon exists for the gear fixture"),EquippedWeapon))continue;
                // Detached test loot: use the real weapon base and a legal Rare +1 affix,
                // then equip it through the actual sanctuary transaction.
                FRogueItem Gear=*EquippedWeapon;Gear.Id=FGuid::NewGuid();Gear.Rarity=ERogueRarity::Rare;
                Gear.Affixes.Reset();FRogueAffixRoll Extra;Extra.Type=ERogueAffix::ExtraProjectiles;Extra.Value=1;Gear.Affixes.Add(Extra);
                FRogueAffixRoll Strength;Strength.Type=ERogueAffix::Strength;Strength.Value=2+Gear.ItemLevel;Gear.Affixes.Add(Strength);
                const int32 ItemIndex=P->Inventory.Add(Gear);
                if(!TestTrue(TEXT("Extra-attack gear is equipped through the real loadout API"),P->EquipItem(ItemIndex)))continue;
            }
            for(ERogueRarity Quality:{ERogueRarity::Common,ERogueRarity::Magic,ERogueRarity::Rare,ERogueRarity::Unique,ERogueRarity::Legendary})
            {
                M->StartRun();M->Hero->SetActorLocation(FVector::ZeroVector);
                const int32 Baseline=1+WithGear;
                const int32 Grant=Quality==ERogueRarity::Unique||Quality==ERogueRarity::Legendary?2:1;
                TestEqual(TEXT("Common, Magic and Rare grant one; Unique and Legendary grant two"),D->SilverVolleyAttacksPerRank(Quality),Grant);
                TestEqual(TEXT("Weapon and equipped affix establish the preview's starting total"),M->Hero->Stats.ProjectileCount,Baseline);
                const float BaseCycle=M->Hero->GetCombatStats().AttackInterval*(bMelee?Baseline:1);
                for(int32 Rank=1;Rank<=3;++Rank)
                {
                    const int32 BeforeCount=Baseline+(Rank-1)*Grant;
                    M->Phase=ERoguePhase::ChoosingBoon;M->BoonChoices={Silver};M->BoonChoiceRarities={Quality};
                    const FString Preview=D->DescribeChoice(0);
                    TestTrue(TEXT("The next-rank card states this pick's exact one- or two-attack gain"),
                        Preview.Contains(FString::Printf(TEXT("Next: +%d"),Grant)));
                    TestTrue(TEXT("The card's before/after count includes the actual weapon and gear"),
                        Preview.Contains(FString::Printf(TEXT("%d -> %d %s"),BeforeCount,BeforeCount+Grant,bMelee?TEXT("attacks per cycle"):TEXT("projectiles per volley"))));
                    TestEqual(TEXT("The shared preview agrees with this acquisition's cumulative bonus"),D->PreviewSilverVolleyAttackBonus(Rank,Quality),Rank*Grant);
                    M->ChooseBoon(0);
                    TestTrue(TEXT("Each real rank grants exactly its selected rarity's increment"),
                        M->Phase==ERoguePhase::Playing&&D->GetRank(TEXT("SilverVolley"))==Rank&&D->GetRarity(TEXT("SilverVolley"))==Quality&&
                        D->GetSilverVolleyAttackBonus()==Rank*Grant&&M->Hero->Stats.ProjectileCount==BeforeCount+Grant);
                    M->ChooseBoon(0);M->Hero->RefreshStats();M->Hero->RefreshStats();
                    TestEqual(TEXT("Consumed offers and repeated refreshes cannot add another attack"),M->Hero->Stats.ProjectileCount,BeforeCount+Grant);
                    TestTrue(TEXT("Melee divides its full cycle by the total while ranged keeps its volley interval"),
                        FMath::IsNearlyEqual(M->Hero->GetCombatStats().AttackInterval,BaseCycle/(bMelee?BeforeCount+Grant:1),.00001f));
                }
                auto* Effects=ARogueVFXSystem::Get(W.World);Effects->Reset();
                const int32 Accepted=Effects->GetSnapshot().Accepted;
                D->OnPrimaryVolley(FVector::ForwardVector,1);
                TestTrue(TEXT("Silver-only melee emits no decorative arrow fan; ranged keeps its cast accent"),
                    bMelee?Effects->GetSnapshot().Accepted==Accepted&&Effects->GetSnapshot().ActiveCount==0:Effects->GetSnapshot().Accepted>Accepted);
                if(Quality!=ERogueRarity::Legendary)
                {
                    const int32 Count=M->Hero->Stats.ProjectileCount;
                    const float Interval=M->Hero->GetCombatStats().AttackInterval;
                    FRogueProjectileOptions Before;D->ConfigurePrimaryProjectile(Before);
                    M->Phase=ERoguePhase::ChoosingBoon;M->BoonChoices={Silver};M->BoonChoiceRarities={ERogueRarity::Legendary};
                    const FString Preview=D->DescribeChoice(0);
                    TestTrue(TEXT("Capped-rank quality previews explicitly add zero attacks"),
                        Preview.Contains(TEXT("Next: Rarity upgrade; attack count unchanged."))&&Preview.Contains(FString::Printf(TEXT("%d -> %d"),Count,Count)));
                    M->ChooseBoon(0);FRogueProjectileOptions After;D->ConfigurePrimaryProjectile(After);
                    TestTrue(TEXT("A quality-only promotion improves damage without retroactive count or cadence grants"),
                        D->GetRank(TEXT("SilverVolley"))==3&&D->GetRarity(TEXT("SilverVolley"))==ERogueRarity::Legendary&&
                        M->Hero->Stats.ProjectileCount==Count&&M->Hero->GetCombatStats().AttackInterval==Interval&&After.DamageMultiplier>Before.DamageMultiplier);
                }
                TestFalse(TEXT("Maximum rank and quality cannot produce another Silver Volley grant"),D->IsEligible(Silver));
                M->EndRun(false);M->ReturnToPreparation();
            }
        }
    }
    M->StartRun();const int32 MixedBaseline=M->Hero->Stats.ProjectileCount;
    const ERogueRarity MixedQuality[]={ERogueRarity::Common,ERogueRarity::Rare,ERogueRarity::Unique};
    const int32 MixedBonus[]={1,2,4};
    for(int32 I=0;I<3;++I)
    {
        M->Phase=ERoguePhase::ChoosingBoon;M->BoonChoices={Silver};M->BoonChoiceRarities={MixedQuality[I]};
        TestEqual(TEXT("Mixed-rarity preview preserves previously earned per-rank grants"),D->PreviewSilverVolleyAttackBonus(I+1,MixedQuality[I]),MixedBonus[I]);
        M->ChooseBoon(0);
        TestTrue(TEXT("Common, Rare, Unique earn cumulative bonuses 1, 2, 4 instead of retroactively doubling earlier ranks"),
            D->GetSilverVolleyAttackBonus()==MixedBonus[I]&&M->Hero->Stats.ProjectileCount==MixedBaseline+MixedBonus[I]);
    }
    M->Phase=ERoguePhase::ChoosingBoon;M->BoonChoices={Silver};M->BoonChoiceRarities={ERogueRarity::Legendary};M->ChooseBoon(0);
    TestEqual(TEXT("Unique to Legendary at maximum rank leaves the mixed bonus at four"),D->GetSilverVolleyAttackBonus(),4);
    FRogueStats Capped;Capped.ProjectileCount=10;D->ApplyStats(Capped);
    TestEqual(TEXT("All earned grants still respect the shared eleven-attack cap"),Capped.ProjectileCount,11);
    M->EndRun(false);M->ReturnToPreparation();M->StartRun();
    TestEqual(TEXT("Starting another run clears every remembered rank grant"),D->GetSilverVolleyAttackBonus(),0);
    // Synthetic direct-rank fixtures have no acquisition history. A promotion must
    // freeze their old-quality fallback before replacing the effective quality.
    W.Give(TEXT("SilverVolley"),3,ERogueRarity::Common);M->Hero->RefreshStats();
    TestEqual(TEXT("Unrecorded Common ranks have a deterministic one-per-rank fallback"),D->GetSilverVolleyAttackBonus(),3);
    M->Phase=ERoguePhase::ChoosingBoon;M->BoonChoices={Silver};M->BoonChoiceRarities={ERogueRarity::Legendary};M->ChooseBoon(0);
    TestTrue(TEXT("A synthetic capped quality promotion freezes old fallback grants before changing quality"),
        D->GetRarity(TEXT("SilverVolley"))==ERogueRarity::Legendary&&D->GetSilverVolleyAttackBonus()==3);
    M->EndRun(false);M->ReturnToPreparation();M->StartRun();W.Give(TEXT("SilverVolley"),2,ERogueRarity::Unique);
    TestEqual(TEXT("Unrecorded Unique ranks have a deterministic two-per-rank fallback"),D->GetSilverVolleyAttackBonus(),4);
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
                TestTrue(TEXT("Melee Ricochet and Farsight grant their exact basic-only damage bonus once"),Stats.Damage==100.f&&FMath::IsNearlyEqual(Stats.BasicAttackDamageMultiplier,1.f+.04f*Value,.001f));
                M->Hero->Stats=Stats;
                TestTrue(TEXT("The basic-only multiplier is consumed once by actual combat stats"),FMath::IsNearlyEqual(M->Hero->GetCombatStats().Damage,
                    ARogueHero::ApplyWeaponProfile(Stats,M->Hero->GetActiveWeapon()).Damage*Stats.BasicAttackDamageMultiplier,.001f));
                TestTrue(TEXT("Melee Ricochet grants six percent attack speed per rank"),FMath::IsNearlyEqual(Stats.AttackInterval,.9f/(1.f+.06f*Rank),.001f));
                TestTrue(TEXT("Melee powers leave all unused projectile budgets unchanged"),Stats.ChainCount==2&&Stats.ChainRange==450.f&&Stats.ChainDamageRetention==.6f&&Options.SpeedMultiplier==1.f);
            }
            else
            {
                TestTrue(TEXT("Ranged powers retain original jump, range and damage-retention scaling"),Stats.ChainCount==2+Rank&&FMath::IsNearlyEqual(Stats.ChainRange,450.f+45.f*Value,.001f)&&FMath::IsNearlyEqual(Stats.ChainDamageRetention,.6f+.04f*Value,.001f));
                TestTrue(TEXT("Ranged powers retain flight speed and gain no melee damage or speed conversion"),FMath::IsNearlyEqual(Options.SpeedMultiplier,1.f+.10f*Value,.001f)&&Stats.Damage==100.f&&Stats.AttackInterval==.9f);
            }
        }
    }
    struct FConvertedTalent {const TCHAR* Character;const TCHAR* Id;float Damage;float Speed;float Range;};
    const FConvertedTalent Converted[]={
        {TEXT("FallenHoplite"),TEXT("Hoplite.BronzeDiscipline"),6,0,0},
        {TEXT("FallenHoplite"),TEXT("Hoplite.BronzeHorizon"),0,6,12},
        {TEXT("StyxWolf"),TEXT("StyxWolf.ExilesDiscipline"),6,0,0},
        {TEXT("StyxWolf"),TEXT("StyxWolf.CrescentPractice"),4,0,15},
        {TEXT("StyxWolf"),TEXT("StyxWolf.HuntersSweep"),0,6,0},
        {TEXT("StyxWolf"),TEXT("StyxWolf.LongFang"),0,0,25}
    };
    for(const FConvertedTalent& Talent:Converted)
    {
        M->Phase=ERoguePhase::Preparation;P->SelectCharacter(Talent.Character);
        P->Equipped.Init(FGuid(),P->GetEquipmentSlotCount());P->TalentRanks.Init(0,P->GetTalents().Num());
        const FRogueStats Before=P->CalculateStats({});const int32 Index=P->FindTalentIndex(Talent.Id);
        if(!TestTrue(TEXT("Each representative live melee talent has its stable ID"),P->TalentRanks.IsValidIndex(Index)))continue;
        P->TalentRanks[Index]=1;const FRogueStats After=P->CalculateStats({});
        TestTrue(TEXT("Saved melee talents now grant exact damage, speed and range bonuses"),
            FMath::IsNearlyEqual(After.Damage,Before.Damage*(1.f+Talent.Damage/100.f),.001f)&&
            FMath::IsNearlyEqual(After.AttackInterval,Before.AttackInterval/(1.f+Talent.Speed/100.f),.001f)&&
            FMath::IsNearlyEqual(After.PrimaryAttackRangeMultiplier,Before.PrimaryAttackRangeMultiplier+Talent.Range/100.f,.001f));
        TestTrue(TEXT("Converted talents do not retain obsolete melee target-count or falloff rewards"),After.Pierce==Before.Pierce&&After.ChainCount==Before.ChainCount&&After.ChainRange==Before.ChainRange&&After.ChainDamageRetention==Before.ChainDamageRetention);
    }
    M->Phase=ERoguePhase::Preparation;P->SelectCharacter(TEXT("Atalanta"));
    P->Equipped.Init(FGuid(),P->GetEquipmentSlotCount());P->TalentRanks.Init(0,P->GetTalents().Num());
    const FRogueStats BowBefore=P->CalculateStats({});P->TalentRanks[P->FindTalentIndex(TEXT("Atalanta.HuntersRelay"))]=1;
    const FRogueStats BowAfter=P->CalculateStats({});
    TestTrue(TEXT("The existing ranged keystone still grants chains and retention with its damage drawback"),BowAfter.ChainCount==BowBefore.ChainCount+2&&FMath::IsNearlyEqual(BowAfter.ChainDamageRetention,BowBefore.ChainDamageRetention+.15f,.001f)&&FMath::IsNearlyEqual(BowAfter.Damage,BowBefore.Damage*.85f,.001f));
    TestFalse(TEXT("Conversion validation never attaches a persistent profile"),P->IsPersistentProfile());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUncappedAreaTest,"ProjectRogue.Divinity.AreaPulsesVinesAndBirdsHitEveryValidTarget",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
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
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("An untargeted radial burst hits every unique enemy beyond forty"),Enemy->Health,974.f);
    Reset();W.Give(TEXT("Thornlash"));D->Tick(.3f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("An aimed vine hits every unique enemy beyond ninety-six once per cast"),Enemy->Health,970.f);
    D->Tick(.05f);for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("A continuing vine cannot strike an earlier victim twice"),Enemy->Health,970.f);
    Reset();W.Give(TEXT("BirdSwarm"));D->Tick(1.f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("A fixed aura pulse includes every unique enemy beyond 384"),Enemy->Health,992.f);
    M->Phase=ERoguePhase::Paused;D->Tick(5.f);
    for(ARogueEnemy* Enemy:Crowd)TestEqual(TEXT("Uncapped aura coverage still respects pause"),Enemy->Health,992.f);
    return true;
}
#endif
