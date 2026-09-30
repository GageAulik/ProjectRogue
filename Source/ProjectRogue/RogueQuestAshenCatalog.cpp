#include "RogueQuests.h"

namespace RogueQuests
{
void ExpandAshenCatalog(TArray<FRogueQuestDefinition>& Entries)
{
    using M=ERogueQuestMetric;
    const auto Add=[&](const TCHAR* Id,const TCHAR* Title,const TCHAR* Description,M Metric,int64 Target,const TCHAR* Icon,int32 Reward=15)->FRogueQuestDefinition&
    {
        auto& D=Entries.AddDefaulted_GetRef();D.Id=Id;D.Title=Title;D.Description=Description;
        D.Story=TEXT("Beyond the river, another chapter waits beneath the sand.");
        D.MapId=TEXT("AshenDunes");D.CategoryIndex=6;D.Metric=Metric;D.Target=Target;D.Icon=Icon;D.ObolReward=Reward;
        D.AchievementId=FName(*(TEXT("STYX_")+D.Id.ToString().Replace(TEXT("."),TEXT("_")).ToUpper()));return D;
    };
    auto& First=Add(TEXT("Ashen.Talos"),TEXT("The Bronze Heart Falls"),TEXT("Defeat Talos in the Ashen Dunes."),M::TalosVictories,1,TEXT("Boss"),30);
    First.bRequireFinished=true;First.bInitiallyRevealed=true;
    struct FHero {const TCHAR* Suffix;const TCHAR* Id;const TCHAR* Name;const TCHAR* Icon;};
    const FHero Heroes[]={{TEXT("Hoplite"),TEXT("FallenHoplite"),TEXT("the Fallen Hoplite"),TEXT("SpearIcon")},
        {TEXT("Hecate"),TEXT("Hecate"),TEXT("Hecate"),TEXT("StaffIcon")},
        {TEXT("Atalanta"),TEXT("Atalanta"),TEXT("Atalanta"),TEXT("BowIcon")},
        {TEXT("Keiana"),TEXT("StyxWolf"),TEXT("Keiana"),TEXT("Hound")}};
    for(const auto& Hero:Heroes)
    {
        const FString Id=FString::Printf(TEXT("Ashen.%sVictory"),Hero.Suffix),Title=FString::Printf(TEXT("Through the Dunes: %s"),Hero.Name),Description=FString::Printf(TEXT("Defeat Talos as %s in the Ashen Dunes."),Hero.Name);
        auto& D=Add(*Id,*Title,*Description,M::TalosVictories,1,Hero.Icon,20);D.CharacterId=Hero.Id;D.bRequireFinished=true;
    }
    auto& Treasury=Add(TEXT("Ashen.BuriedTreasury"),TEXT("Gold Beneath the Sand"),TEXT("Claim a guarded buried treasury in the Ashen Dunes."),M::DesertTreasuries,1,TEXT("Loot"));Treasury.bInitiallyRevealed=true;
    auto& Obelisks=Add(TEXT("Ashen.ThreeObelisks"),TEXT("Three Broken Seals"),TEXT("Activate all three broken obelisks in one descent through the Ashen Dunes."),M::DesertObelisks,3,TEXT("Arch"));Obelisks.bInitiallyRevealed=true;
    Add(TEXT("Ashen.OpenVault"),TEXT("The Sand Gives Way"),TEXT("Open the optional obelisk vault in the Ashen Dunes."),M::DesertVaults,1,TEXT("Gate"),20);
    Add(TEXT("Ashen.Oracle"),TEXT("A Voice in the Ruins"),TEXT("Accept a ruined oracle's offering in the Ashen Dunes."),M::DesertOracles,1,TEXT("Shrine"));
    auto& Champions=Add(TEXT("Ashen.FourChampions"),TEXT("The Dunes Answer"),TEXT("Defeat all four Power Scroll champions in one descent through the Ashen Dunes."),M::DesertChampions,4,TEXT("Elite"),20);Champions.bInitiallyRevealed=true;
    Add(TEXT("Ashen.SixPowers"),TEXT("Six Gifts in the Sand"),TEXT("Collect all six Power Scroll rewards and acquire six Powers in one descent through the Ashen Dunes."),M::AcquiredPowers,6,TEXT("Laurel"),20);
    auto& Clean=Add(TEXT("Ashen.UntouchedTalos"),TEXT("Beyond the Furnace"),TEXT("Defeat Talos without losing Life to his attacks."),M::TalosVictories,1,TEXT("Boss"),25);
    Clean.bRequireFinished=true;Clean.Requirements.Add({M::TalosHitsTaken,0,0});
    auto& Hard=Add(TEXT("Ashen.BurdenFive"),TEXT("The Desert's Defiance"),TEXT("Defeat Talos with at least 5 difficulty ranks."),M::TalosVictories,1,TEXT("Boss"),25);
    Hard.bRequireFinished=true;Hard.Requirements.Add({M::DifficultyRanks,5,MAX_int64});
}
}
