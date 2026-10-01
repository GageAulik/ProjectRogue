#include "RogueQuests.h"

namespace RogueQuests
{
void ExpandCausewayCatalog(TArray<FRogueQuestDefinition>& Entries)
{
    using M=ERogueQuestMetric;
    const auto Add=[&](const TCHAR* Id,const TCHAR* Title,const TCHAR* Description,M Metric,int64 Target,const TCHAR* Icon,int32 Reward=15)->FRogueQuestDefinition&
    {
        auto& D=Entries.AddDefaulted_GetRef();D.Id=Id;D.Title=Title;D.Description=Description;
        D.Story=TEXT("The long road of the dead carries every oath to its final judgment.");
        D.MapId=TEXT("MourningCauseway");D.CategoryIndex=7;D.Metric=Metric;D.Target=Target;D.Icon=Icon;D.ObolReward=Reward;
        D.AchievementId=FName(*(TEXT("STYX_")+D.Id.ToString().Replace(TEXT("."),TEXT("_")).ToUpper()));return D;
    };
    Add(TEXT("Causeway.Aeacus"),TEXT("The Judge Stands Aside"),TEXT("Defeat Aeacus on the Mourning Causeway."),M::AeacusVictories,1,TEXT("Boss"),30).bRequireFinished=true;
    struct FHero {const TCHAR* Suffix;const TCHAR* Id;const TCHAR* Name;const TCHAR* Icon;};
    const FHero Heroes[]={{TEXT("Hoplite"),TEXT("FallenHoplite"),TEXT("the Fallen Hoplite"),TEXT("SpearIcon")},
        {TEXT("Hecate"),TEXT("Hecate"),TEXT("Hecate"),TEXT("StaffIcon")},
        {TEXT("Atalanta"),TEXT("Atalanta"),TEXT("Atalanta"),TEXT("BowIcon")},
        {TEXT("Keiana"),TEXT("StyxWolf"),TEXT("Keiana"),TEXT("Hound")}};
    for(const auto& Hero:Heroes)
    {
        const FString Id=FString::Printf(TEXT("Causeway.%sVictory"),Hero.Suffix),Title=FString::Printf(TEXT("Before the Judge: %s"),Hero.Name);
        const FString Description=FString::Printf(TEXT("Defeat Aeacus as %s on the Mourning Causeway."),Hero.Name);
        auto& D=Add(*Id,*Title,*Description,M::AeacusVictories,1,Hero.Icon,20);D.CharacterId=Hero.Id;D.bRequireFinished=true;
    }
    Add(TEXT("Causeway.TwentyMinutes"),TEXT("The Procession Endures"),TEXT("Survive for 20 minutes in one descent on the Mourning Causeway."),M::SurvivalSeconds,1200,TEXT("Laurel"));
    Add(TEXT("Causeway.TwentyFiveMinutes"),TEXT("Beyond the Last Bell"),TEXT("Survive for 25 minutes in one descent on the Mourning Causeway."),M::SurvivalSeconds,1500,TEXT("Laurel"),20);
    Add(TEXT("Causeway.ThirtyMinutes"),TEXT("At Judgment's Door"),TEXT("Survive for 30 minutes in one descent on the Mourning Causeway."),M::SurvivalSeconds,1800,TEXT("Gate"),25);
    Add(TEXT("Causeway.FirstBrazier"),TEXT("A Flame for the Forgotten"),TEXT("Light a memorial brazier on the Mourning Causeway."),M::CausewayBraziers,1,TEXT("Shrine"));
    Add(TEXT("Causeway.ThreeBraziers"),TEXT("Three Flames Against the Dark"),TEXT("Light all three memorial braziers in one descent on the Mourning Causeway."),M::CausewayBraziers,3,TEXT("Shrine"),20);
    Add(TEXT("Causeway.ThreeAlcoves"),TEXT("The Names Beneath the Stone"),TEXT("Open all three funerary alcoves in one descent on the Mourning Causeway."),M::CausewayAlcoves,3,TEXT("Loot"),20);
    Add(TEXT("Causeway.SilentWatch"),TEXT("The Silent Watch Ends"),TEXT("Complete the Silent Watch guardian trial on the Mourning Causeway."),M::CausewayGuardian,1,TEXT("Elite"),20);
    auto& Six=Add(TEXT("Causeway.SixScrolls"),TEXT("Six Gifts Before Judgment"),TEXT("Collect all six Power Scroll rewards and acquire six Powers in one descent on the Mourning Causeway."),M::CausewayScrolls,6,TEXT("Laurel"),20);
    Six.Requirements.Add({M::AcquiredPowers,6,MAX_int64});
    Add(TEXT("Causeway.TwoSparks"),TEXT("Two Flames of Divinity"),TEXT("Collect both Divine Sparks in one descent on the Mourning Causeway."),M::CausewaySparks,2,TEXT("Shrine"),20);
    Add(TEXT("Causeway.FourChampions"),TEXT("The Oaths Are Broken"),TEXT("Defeat all four Power Scroll champions in one descent on the Mourning Causeway."),M::CausewayChampions,4,TEXT("Elite"),20);
    auto& Hard=Add(TEXT("Causeway.BurdenFive"),TEXT("The Weight of Judgment"),TEXT("Defeat Aeacus with at least 5 difficulty ranks."),M::AeacusVictories,1,TEXT("Boss"),25);
    Hard.bRequireFinished=true;Hard.Requirements.Add({M::DifficultyRanks,5,MAX_int64});
}
}
