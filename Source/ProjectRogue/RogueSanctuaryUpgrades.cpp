#include "RogueSanctuaryUpgrades.h"

const TArray<FRogueSanctuaryUpgradeDefinition>& RogueSanctuaryUpgrades::DifficultyCatalog()
{
    static const TArray<FRogueSanctuaryUpgradeDefinition> Catalog = []
    {
        TArray<FRogueSanctuaryUpgradeDefinition> Values;
        auto Add = [&](FName Id, const TCHAR* Name, const TCHAR* Description, TArray<int32> Costs,
            float Health, float Damage, float Speed, float Elites, int32 Projectiles, float Rarity, float OrdinarySpawns=1.f)
        {
            FRogueSanctuaryUpgradeDefinition D;
            D.Id=Id; D.Name=Name; D.Description=Description; D.RankCosts=MoveTemp(Costs);
            D.PerRank={Health,Damage,Speed,Elites,Projectiles,Rarity,OrdinarySpawns}; Values.Add(MoveTemp(D));
        };
        Add(TEXT("EnemyHealth"),TEXT("Unyielding Foes"),TEXT("Per rank: enemy health +20%; equipment rarity +12%."),
            {100,250,500,900,1400},1.20f,1.f,1.f,1.f,0,.12f);
        Add(TEXT("EnemyDamage"),TEXT("Cruel Blows"),TEXT("Per rank: enemy damage +12%; equipment rarity +12%."),
            {100,250,500,900,1400},1.f,1.12f,1.f,1.f,0,.12f);
        Add(TEXT("EnemySpeed"),TEXT("Relentless Pursuit"),TEXT("Per rank: enemy movement speed +4%; equipment rarity +12%."),
            {150,350,650,1050,1600},1.f,1.f,1.04f,1.f,0,.12f);
        Add(TEXT("EliteFrequency"),TEXT("Elite Legions"),TEXT("Per rank: elite frequency +20%; equipment rarity +15%."),
            {150,350,650,1050,1600},1.f,1.f,1.f,1.20f,0,.15f);
        Add(TEXT("EnemyProjectiles"),TEXT("Deadly Salvos"),TEXT("Per rank: 1 extra bolt per original enemy ranged projectile; equipment rarity +20%."),
            {250,600,1200},1.f,1.f,1.f,1.f,1,.20f);
        Add(TEXT("RestlessHost"),TEXT("Restless Host"),TEXT("Per rank: ordinary enemy spawn rate +10%; equipment rarity +12%."),
            {100,250,500,900,1400},1.f,1.f,1.f,1.f,0,.12f,1.10f);
        return Values;
    }();
    return Catalog;
}

const TArray<FRogueSanctuaryUpgradeDefinition>& RogueSanctuaryUpgrades::BlessingCatalog()
{
    static const TArray<FRogueSanctuaryUpgradeDefinition> Catalog = {
        {TEXT("BlessingReroll"),TEXT("Reroll"),TEXT("Replace unlocked blessing choices."),{100,250,500,900,1400}},
        {TEXT("BlessingBanish"),TEXT("Banish"),TEXT("Remove a power from future choices this run. Keep its learned effects."),{150,350,650,1050,1600}},
        {TEXT("BlessingLock"),TEXT("Lock"),TEXT("Keep one exact blessing offer through rerolls and the next choice of the same kind."),{200,450,800,1250,1800}}
    };
    return Catalog;
}

const FRogueSanctuaryUpgradeDefinition* RogueSanctuaryUpgrades::FindDifficulty(FName Id)
{ return DifficultyCatalog().FindByPredicate([Id](const auto& D){return D.Id==Id;}); }
const FRogueSanctuaryUpgradeDefinition* RogueSanctuaryUpgrades::FindBlessing(FName Id)
{ return BlessingCatalog().FindByPredicate([Id](const auto& D){return D.Id==Id;}); }

const TArray<int32>* RogueSanctuaryUpgrades::VersionSevenDifficultyPrices(FName Id)
{
    static const TArray<int32> HealthAndDamage={100,250,500,900,1400};
    static const TArray<int32> SpeedAndElites={150,350,650,1050,1600};
    static const TArray<int32> Projectiles={250,600,1200};
    if(Id==TEXT("EnemyHealth")||Id==TEXT("EnemyDamage")) return &HealthAndDamage;
    if(Id==TEXT("EnemySpeed")||Id==TEXT("EliteFrequency")) return &SpeedAndElites;
    if(Id==TEXT("EnemyProjectiles")) return &Projectiles;
    return nullptr;
}

void RogueSanctuaryUpgrades::AddDifficultyRank(FRogueDifficultyEffects& Result,const FRogueSanctuaryUpgradeDefinition& D,int32 Rank)
{
    Rank=FMath::Clamp(Rank,0,D.RankCosts.Num());
    Result.HealthMultiplier+=(D.PerRank.HealthMultiplier-1.f)*Rank;
    Result.DamageMultiplier+=(D.PerRank.DamageMultiplier-1.f)*Rank;
    Result.MoveSpeedMultiplier+=(D.PerRank.MoveSpeedMultiplier-1.f)*Rank;
    Result.EliteFrequencyMultiplier+=(D.PerRank.EliteFrequencyMultiplier-1.f)*Rank;
    Result.ExtraProjectiles+=D.PerRank.ExtraProjectiles*Rank;
    Result.EquipmentRarityWeightBonus+=D.PerRank.EquipmentRarityWeightBonus*Rank;
    Result.OrdinarySpawnRateMultiplier+=(D.PerRank.OrdinarySpawnRateMultiplier-1.f)*Rank;
}
