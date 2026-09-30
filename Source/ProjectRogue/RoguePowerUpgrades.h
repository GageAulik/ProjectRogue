#pragma once
#include "CoreMinimal.h"
#include "RogueTypes.h"

// Ordinary numerical upgrades. The legacy PowerEvolution IDs remain fixed
// behavioral choices; none of the entries here grants an independent power.
namespace RoguePowerUpgrades
{
struct FEffect
{
    FName Stat;
    float CommonIncrement=0.f;
    FString Label;
    bool bPercent=true;
};
struct FDefinition
{
    FName Id,ParentId;
    FString Name,Description,Source;
    TArray<FEffect> Effects;
    int32 MaxRank=3;
};
struct FBaseline
{
    FName ParentId;
    // Zero means retain the caller's existing component, not zero damage.
    float SourceDamage=0.f;
    float LegacyConstant=0.f,LegacyRankCoefficient=0.f;
    FString Unit,Source,Qualification;
};
FName MakeId(FName Parent,const TCHAR* Key);
const TArray<FDefinition>& GetDefinitions();
const FDefinition* Find(FName Id);
const TArray<FBaseline>& GetBaselines();
const FBaseline* FindBaseline(FName Parent);
float Value(const FDefinition& Definition,FName Stat,int32 Rank,ERogueRarity Rarity);
FString Describe(FName Id,int32 Rank,ERogueRarity Rarity);
// Normalized Common parent curve, before rarity or purchased upgrades.
float RankGrowth(FName Parent,int32 Rank);
float BaseDamage(FName Parent,int32 Rank,ERogueRarity Rarity,float CommonRankGrowth);
}
