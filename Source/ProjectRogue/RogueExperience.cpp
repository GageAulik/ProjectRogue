#include "RogueExperience.h"
#include "RogueEnemy.h"

const TArray<FRogueExperienceTier>& RogueExperience::GetTiers()
{
    static const TArray<FRogueExperienceTier> Tiers = {
        // One small silhouette and one size. Only tint identifies the XP tier.
        {1, TEXT("Styx Glimmer"), FLinearColor(.32f,1.25f,1.10f), 35.f,40.f,{48,316,209,703}},
        {3, TEXT("Azure Shard"), FLinearColor(.28f,.64f,1.5f), 35.f,40.f,{48,316,209,703}},
        {8, TEXT("Violet Cluster"), FLinearColor(.94f,.42f,1.4f), 35.f,40.f,{48,316,209,703}},
        {25,TEXT("Amber Prism"), FLinearColor(1.4f,.89f,.25f), 35.f,40.f,{48,316,209,703}},
        {75,TEXT("Crimson Nexus"), FLinearColor(1.45f,.28f,.38f), 35.f,40.f,{48,316,209,703}}
    };
    return Tiers;
}

const TArray<FRogueExperienceWeight>& RogueExperience::GetWeights(int32 EnemyKind)
{
    // Every ordinary kill still leaves a crystal. Rare larger crystals add only
    // 13.05 percent expected XP; elite expected XP remains within 1 percent of 12.
    static const TArray<FRogueExperienceWeight> Ordinary={{1,9540},{3,400},{8,55},{25,5},{75,0}};
    static const TArray<FRogueExperienceWeight> Elite={{1,0},{3,1000},{8,6900},{25,1900},{75,200}};
    static const TArray<FRogueExperienceWeight> Boss={{1,0},{3,0},{8,0},{25,6500},{75,3500}};
    if (EnemyKind == 5 || EnemyKind == ARogueEnemy::TalosKind) return Boss;
    return ARogueEnemy::IsEliteKind(EnemyKind) ? Elite : Ordinary;
}

int32 RogueExperience::TierIndexForAmount(int32 Amount)
{
    const auto& Tiers = GetTiers();
    for (int32 Index = Tiers.Num() - 1; Index > 0; --Index)
        if (Amount >= Tiers[Index].Amount) return Index;
    return 0;
}

int32 RogueExperience::RollAmount(FRandomStream& Random, int32 EnemyKind)
{
    const auto& Weights = GetWeights(EnemyKind);
    int32 Total = 0;
    for (const auto& Entry : Weights) Total += FMath::Max(0,Entry.Weight);
    if (Total <= 0) return 1;
    int32 Roll = Random.RandRange(1,Total);
    for (const auto& Entry : Weights)
    {
        Roll -= FMath::Max(0,Entry.Weight);
        if (Roll <= 0) return Entry.Amount;
    }
    return 1;
}

double RogueExperience::ExpectedAmount(int32 EnemyKind)
{
    double Weighted = 0.0, Total = 0.0;
    for (const auto& Entry : GetWeights(EnemyKind))
    {
        Weighted += Entry.Amount * FMath::Max(0,Entry.Weight);
        Total += FMath::Max(0,Entry.Weight);
    }
    return Total > 0.0 ? Weighted / Total : 1.0;
}
