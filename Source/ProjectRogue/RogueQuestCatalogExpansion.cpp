#include "RogueQuests.h"
#include "RogueDivinity.h"
#include "RogueRunReport.h"

namespace RogueQuests
{
void ExpandCatalog(TArray<FRogueQuestDefinition>& Entries)
{
    using M=ERogueQuestMetric;using S=ERogueQuestScope;
    const auto Add=[&](FName Id,const FString& Title,const FString& Description,M Metric,int64 Target,int32 Category=0,S Scope=S::BestRun)->FRogueQuestDefinition&
    {
        auto& D=Entries.AddDefaulted_GetRef();D.Id=Id;D.Title=Title;D.Description=Description;
        D.Story=TEXT("An earned place in the chronicles of the underworld.");D.Metric=Metric;D.Target=Target;D.Scope=Scope;
        D.MapId=TEXT("ShoresOfStyx");D.CategoryIndex=Category;D.CharacterId=CategoryCharacter(Category);D.Icon=TEXT("Laurel");D.ObolReward=20;
        D.AchievementId=FName(*(TEXT("STYX_")+Id.ToString().Replace(TEXT("."),TEXT("_")).ToUpper()));return D;
    };
    const auto Require=[](FRogueQuestDefinition& D,M Metric,int64 Minimum,int64 Maximum=MAX_int64)
    {D.Requirements.Add({Metric,Minimum,Maximum});};
    const auto Victory=[&](FName Id,const TCHAR* Title,const TCHAR* Objective,int32 Ranks,int32 Category=0)->FRogueQuestDefinition&
    {
        auto& D=Add(Id,Title,Objective,M::WardenVictories,1,Category);D.bRequireFinished=true;D.Icon=TEXT("Boss");
        Require(D,M::DifficultyRanks,Ranks);return D;
    };

    // Challenges span deliberate build decisions, execution, and long-term play.
    Add(TEXT("Shores.LegionBreaker"),TEXT("Legion Breaker"),TEXT("Defeat 25,000 enemies across descents on the Shores of Styx."),M::Kills,25000,0,S::Cumulative);
    Add(TEXT("Shores.EndlessHost"),TEXT("The Endless Host"),TEXT("Defeat 100,000 enemies across descents on the Shores of Styx."),M::Kills,100000,0,S::Cumulative);
    Add(TEXT("Shores.FerrymanFortune"),TEXT("The Ferryman's Fortune"),TEXT("Collect 10,000 ground obols across descents on the Shores of Styx."),M::CollectedObols,10000,0,S::Cumulative).Icon=TEXT("Loot");
    Add(TEXT("Shores.TrialVeteran"),TEXT("Answers in Stone"),TEXT("Complete 75 trials across descents on the Shores of Styx."),M::TrialsCompleted,75,0,S::Cumulative).Icon=TEXT("Arch");
    Add(TEXT("Shores.EliteHunter"),TEXT("The Proud Fall"),TEXT("Defeat 250 elite enemies across descents on the Shores of Styx."),M::Elites,250,0,S::Cumulative).Icon=TEXT("Elite");
    Add(TEXT("Shores.RelicSeeker"),TEXT("Echoes in Bronze"),TEXT("Collect 25 pieces of named equipment across descents on the Shores of Styx."),M::NamedGear,25,0,S::Cumulative).Icon=TEXT("AmuletIcon");
    Add(TEXT("Shores.DeepMemory"),TEXT("A Deep Memory"),TEXT("Reach run level 60 in one descent on the Shores of Styx."),M::RunLevel,60);
    Add(TEXT("Shores.UnbrokenCompany"),TEXT("An Unbroken Company"),TEXT("Have 18 active summons at once on the Shores of Styx."),M::ActiveSummons,18).Icon=TEXT("Spirit");
    auto& TrialRun=Add(TEXT("Shores.ThreeTrialsOneRun"),TEXT("Three Sealed Roads"),TEXT("Complete 3 trials and defeat the Stygian Warden in one descent with at least 5 difficulty ranks."),M::TrialsCompleted,3);
    TrialRun.bRequireFinished=true;Require(TrialRun,M::DifficultyRanks,5);Require(TrialRun,M::WardenVictories,1);TrialRun.Icon=TEXT("Arch");
    Victory(TEXT("Shores.BurdenFive"),TEXT("A Heavier Passage"),TEXT("Defeat the Stygian Warden with at least 5 difficulty ranks."),5);
    Victory(TEXT("Shores.BurdenTen"),TEXT("Against the Current"),TEXT("Defeat the Stygian Warden with at least 10 difficulty ranks."),10);
    Victory(TEXT("Shores.BurdenFifteen"),TEXT("The River's Defiance"),TEXT("Defeat the Stygian Warden with at least 15 difficulty ranks."),15);
    Victory(TEXT("Shores.BurdenTwenty"),TEXT("A Weight of Souls"),TEXT("Defeat the Stygian Warden with at least 20 difficulty ranks."),20);
    auto& Narrow=Victory(TEXT("Shores.ThreePowers"),TEXT("Three Chosen Gifts"),TEXT("Defeat the Stygian Warden with at least 5 difficulty ranks and no more than 3 acquired powers throughout the descent. Passives and the free weapon power are allowed."),5);
    Require(Narrow,M::AcquiredPowers,0,3);
    auto& Solitary=Victory(TEXT("Shores.OnePower"),TEXT("One Unwavering Gift"),TEXT("Defeat the Stygian Warden with at least 10 difficulty ranks and no more than 1 acquired power throughout the descent. Passives and the free weapon power are allowed."),10);
    Require(Solitary,M::AcquiredPowers,0,1);
    auto& Weapon=Victory(TEXT("Shores.WeaponOnly"),TEXT("Mortal Resolve"),TEXT("Defeat the Stygian Warden with at least 5 difficulty ranks without acquiring a power. Passives and the free weapon power are allowed."),5);
    Require(Weapon,M::AcquiredPowers,0,0);Weapon.Icon=TEXT("SpearIcon");
    auto& Clean=Victory(TEXT("Shores.CleanWarden"),TEXT("Beyond the River's Reach"),TEXT("Defeat the Stygian Warden with at least 5 difficulty ranks without losing Life to its attacks."),5);
    Require(Clean,M::WardenHitsTaken,0,0);
    auto& CleanHard=Victory(TEXT("Shores.CleanWardenTen"),TEXT("The Untouched Passage"),TEXT("Defeat the Stygian Warden with at least 10 difficulty ranks without losing Life to its attacks."),10);
    Require(CleanHard,M::WardenHitsTaken,0,0);
    auto& Both=Victory(TEXT("Shores.CleanGuardians"),TEXT("Neither Horn nor Oar"),TEXT("Defeat Asterion and the Stygian Warden in one descent with at least 10 difficulty ranks, without losing Life to either boss."),10);
    Require(Both,M::Minibosses,1);Require(Both,M::WardenHitsTaken,0,0);Require(Both,M::AsterionHitsTaken,0,0);
    auto& Lean=Victory(TEXT("Shores.LeanVictory"),TEXT("Nothing Borrowed"),TEXT("Defeat the Stygian Warden with at least 5 difficulty ranks without taking fruit or using a landmark."),5);
    Require(Lean,M::FruitPicked,0,0);Require(Lean,M::SitesUsed,0,0);
    auto& NoSummons=Victory(TEXT("Shores.AloneAtLast"),TEXT("Alone at the Crossing"),TEXT("Defeat the Stygian Warden with at least 10 difficulty ranks without summoning an ally."),10);
    Require(NoSummons,M::ActiveSummons,0,0);
    auto& Endure=Victory(TEXT("Shores.FragileVictory"),TEXT("A Careful Crossing"),TEXT("Defeat the Stygian Warden with at least 10 difficulty ranks while losing no more than 100 Life to enemy attacks during the entire descent."),10);
    Require(Endure,M::DamageTaken,0,100);
    auto& Relentless=Add(TEXT("Shores.TenHardVictories"),TEXT("The River Remembers"),TEXT("Defeat the Stygian Warden in 10 descents with at least 10 difficulty ranks."),M::WardenVictories,10,0,S::Cumulative);
    Relentless.bRequireFinished=true;Require(Relentless,M::DifficultyRanks,10);Relentless.Icon=TEXT("Boss");

    // Every character has execution and build feats beyond its original story counters.
    const TCHAR* Prefixes[]={TEXT(""),TEXT("Hoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("Keiana")};
    for(int32 Category=1;Category<=4;++Category)
    {
        const FString Character=CategoryTitle(Category),Prefix=Prefixes[Category];
        auto& Hard=Victory(FName(*(Prefix+TEXT(".HardPassage"))),TEXT("A Passage Earned"),*FString::Printf(TEXT("Defeat the Stygian Warden as %s with at least 10 difficulty ranks."),*Character),10,Category);
        Hard.Story=TEXT("A familiar path becomes a greater test.");
        auto& CleanCharacter=Victory(FName(*(Prefix+TEXT(".Untouched"))),TEXT("A Step Beyond"),*FString::Printf(TEXT("Defeat the Stygian Warden as %s with at least 5 difficulty ranks without losing Life to its attacks."),*Character),5,Category);
        Require(CleanCharacter,M::WardenHitsTaken,0,0);
        auto& Restricted=Victory(FName(*(Prefix+TEXT(".Focused"))),TEXT("An Unwavering Purpose"),*FString::Printf(TEXT("Defeat the Stygian Warden as %s with at least 10 difficulty ranks and no more than 2 acquired powers throughout the descent. Passives and the free weapon power are allowed."),*Character),10,Category);
        Require(Restricted,M::AcquiredPowers,0,2);
        auto& Trials=Add(FName(*(Prefix+TEXT(".TrialJourney"))),TEXT("Every Road Answered"),FString::Printf(TEXT("Complete 3 trials and defeat the Stygian Warden as %s in one descent with at least 5 difficulty ranks."),*Character),M::TrialsCompleted,3,Category);
        Trials.bRequireFinished=true;Require(Trials,M::DifficultyRanks,5);Require(Trials,M::WardenVictories,1);Trials.Icon=TEXT("Arch");
    }

    const auto Mastery=[&](FName PowerId,const FString& Name,FName Source,FName Icon)
    {
        for(int32 Tier=1;Tier<=3;++Tier)
        {
            int64 Target=Tier==1?50000:Tier==2?250000:750000;
            int32 Share=Tier==2?20:40;
            // Trigger frequency limits a reactive source's available damage budget.
            // Keep its hard-run execution requirements instead of requiring impossible output.
            if(PowerId==TEXT("UnbrokenOath")){Target=Tier==1?5000:Tier==2?20000:75000;Share=5;}
            else if(PowerId==TEXT("SearingBrand")){Target=Tier==1?15000:Tier==2?60000:180000;Share=Tier==2?15:20;}
            else if(PowerId==TEXT("Retaliation")||PowerId==TEXT("IonSparks")||PowerId==TEXT("FuneralRites"))
            {Target=Tier==1?25000:Tier==2?125000:400000;Share=Tier==2?20:25;}
            const FString Numeral=Tier==1?TEXT("I"):Tier==2?TEXT("II"):TEXT("III");
            const FString Number=FText::AsNumber(Target).ToString();
            FString Objective=FString::Printf(TEXT("Deal %s damage with %s in one descent"),*Number,*Name);
            if(Tier==1)Objective+=TEXT(" and survive at least 5 minutes.");
            if(Tier==2)Objective+=FString::Printf(TEXT(" with at least 5 difficulty ranks. Finish the descent with this source dealing at least %d%% of your total damage."),Share);
            if(Tier==3)Objective+=FString::Printf(TEXT(" with at least 10 difficulty ranks. Defeat the Stygian Warden with this source dealing at least %d%% of your total damage."),Share);
            auto& D=Add(MasteryQuestId(PowerId,Tier),Name+TEXT(" Mastery ")+Numeral,Objective,M::Damage,Target,5);
            D.DamageSource=Source;D.MasteryPowerId=PowerId;D.MasteryTier=Tier;D.Icon=Icon;D.ObolReward=Tier==1?15:Tier==2?20:30;
            D.bInitiallyRevealed=Tier==1;D.Story=TEXT("Mastery is measured in the mark one chosen art leaves upon the dead.");
            if(Tier==1)Require(D,M::SurvivalSeconds,300);
            if(Tier>=2){D.bRequireFinished=true;Require(D,M::DifficultyRanks,Tier==2?5:10);D.MinimumSourceSharePercent=Share;}
            if(Tier==3)Require(D,M::WardenVictories,1);
        }
    };
    // Stable weapon IDs match combat telemetry; weapon powers do not consume a slot.
    Mastery(TEXT("Weapon.Bow"),TEXT("Shoot Arrow"),TEXT("Weapon.Bow"),TEXT("BowIcon"));
    Mastery(TEXT("Weapon.Spear"),TEXT("Spear Thrust"),TEXT("Weapon.Spear"),TEXT("SpearIcon"));
    Mastery(TEXT("Weapon.Staff"),TEXT("Staff Bolt"),TEXT("Weapon.Staff"),TEXT("StaffIcon"));
    Mastery(TEXT("Weapon.Sword"),TEXT("Sword Slash"),TEXT("Weapon.Sword"),TEXT("SpearIcon"));
    const TSet<FName> Summons={TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),TEXT("SoulHarvest"),TEXT("ArmyOfForgotten"),TEXT("ProcessionOfStyx"),TEXT("AlphaPack")};
    for(const auto& Power:URogueDivinity::GetDefinitions())
    {
        // Glacial Trail changed to a passive, but its earned mastery receipts,
        // permanent XP and attached specializations retain their saved IDs.
        if(URogueDivinity::GetCategory(Power.Id)!=ERoguePowerCategory::Power&&Power.Id!=TEXT("GlacialTrail"))continue;
        const FName Source=Summons.Contains(Power.Id)?URogueRunReport::SummonSource(Power.Id):URogueRunReport::PowerSource(Power.Id);
        Mastery(Power.Id,Power.Name,Source,Power.Id==TEXT("AlphaPack")?FName(TEXT("Hound")):FName(TEXT("Shrine")));
    }
}
}
