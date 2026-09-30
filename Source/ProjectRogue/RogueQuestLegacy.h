#pragma once
#include "CoreMinimal.h"

// Frozen revision-zero thresholds; never derive legacy validation from live tuning.
namespace RogueQuestLegacy
{
inline int64 Target(FName Id)
{
    struct FEntry { const TCHAR* Id; int64 Target; };
    static const FEntry Entries[]={
        {TEXT("Shores.FirstDescent"),1},
        {TEXT("Shores.FirstFifty"),50},
        {TEXT("Shores.FirstCoins"),25},
        {TEXT("Shores.TwoMinutes"),120},
        {TEXT("Shores.RunLevelFive"),5},
        {TEXT("Shores.ThreeGear"),3},
        {TEXT("Shores.ThreeGods"),3},
        {TEXT("Shores.ShieldRank"),10},
        {TEXT("Shores.ThirtyBats"),30},
        {TEXT("Shores.ArcherSilence"),20},
        {TEXT("Shores.ThreeLandmarks"),3},
        {TEXT("Shores.FirstTrial"),1},
        {TEXT("Shores.FiveElites"),5},
        {TEXT("Shores.Asterion"),1},
        {TEXT("Shores.FiveHundred"),500},
        {TEXT("Shores.FourAllies"),4},
        {TEXT("Shores.RareFind"),1},
        {TEXT("Shores.TenMinutes"),600},
        {TEXT("Shores.Warden"),1},
        {TEXT("Shores.ThreeReturns"),3},
        {TEXT("Shores.FruitTaken"),1},
        {TEXT("Shores.FruitRefused"),1},
        {TEXT("Hoplite.Oath"),1},
        {TEXT("Hoplite.Spear"),3000},
        {TEXT("Hoplite.Hold"),150},
        {TEXT("Hoplite.Break"),20},
        {TEXT("Hoplite.Trial"),2},
        {TEXT("Hoplite.HundredBlows"),15000},
        {TEXT("Hoplite.Asterion"),1},
        {TEXT("Hoplite.Homeward"),1},
        {TEXT("Hecate.Crossroads"),1},
        {TEXT("Hecate.Whispers"),3000},
        {TEXT("Hecate.ThreeVoices"),3},
        {TEXT("Hecate.DeadCompany"),4},
        {TEXT("Hecate.Landmarks"),5},
        {TEXT("Hecate.Judgment"),15000},
        {TEXT("Hecate.ThreeTrials"),3},
        {TEXT("Hecate.LastDoor"),1},
        {TEXT("Atalanta.Trail"),1},
        {TEXT("Atalanta.Aim"),3000},
        {TEXT("Atalanta.Bats"),40},
        {TEXT("Atalanta.Archers"),25},
        {TEXT("Atalanta.Quarry"),5},
        {TEXT("Atalanta.FarShore"),15},
        {TEXT("Atalanta.TrueArrow"),15000},
        {TEXT("Atalanta.Return"),1},
        {TEXT("Keiana.Scent"),1},
        {TEXT("Keiana.Fang"),3000},
        {TEXT("Keiana.Pursuit"),150},
        {TEXT("Keiana.Pack"),3},
        {TEXT("Keiana.Wall"),20},
        {TEXT("Keiana.Companions"),8000},
        {TEXT("Keiana.Asterion"),1},
        {TEXT("Keiana.Home"),1},
    };
    for(const auto& Entry:Entries)if(Id==Entry.Id)return Entry.Target;
    return 0;
}
constexpr int32 MetricCount=27;
constexpr int32 QuestCount=54;
}
