#include "RogueRunReport.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "Dom/JsonObject.h"

namespace
{
void Number(FJsonObject& Object, const TCHAR* Key, double Value)
{
    if (FMath::IsFinite(Value)) Object.SetNumberField(Key, Value);
    else Object.SetField(Key, MakeShared<FJsonValueNull>());
}
FString Rarity(ERogueRarity Value) { return StaticEnum<ERogueRarity>()->GetNameStringByValue(int64(Value)).ToLower(); }
FString Id(FName Value) { return Value.IsNone() ? FString() : Value.ToString(); }

TSharedRef<FJsonObject> BuildJson(const FRogueTelemetryBuild& Build)
{
    const auto Result = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> Equipment;
    for (const auto& Entry : Build.Equipment)
    {
        const auto Row = MakeShared<FJsonObject>(); const auto& Item = Entry.Item;
        Row->SetNumberField(TEXT("slot"), Entry.Slot);
        Row->SetStringField(TEXT("slot_id"), StaticEnum<ERogueSlot>()->GetNameStringByValue(Entry.Slot));
        Row->SetStringField(TEXT("item_id"), Item.Id.ToString(EGuidFormats::DigitsWithHyphensLower));
        Row->SetStringField(TEXT("base_id"), Id(Item.BaseId)); Row->SetStringField(TEXT("named_id"), Id(Item.NamedId));
        Row->SetStringField(TEXT("special_effect_id"), Id(Item.SpecialEffectId));
        Row->SetStringField(TEXT("rarity"), Rarity(Item.Rarity)); Row->SetNumberField(TEXT("item_level"), Item.ItemLevel);
        Row->SetStringField(TEXT("weapon_id"), StaticEnum<ERogueWeapon>()->GetNameStringByValue(int64(Item.WeaponType)));
        TArray<TSharedPtr<FJsonValue>> Affixes;
        for (const auto& Roll : Item.Affixes)
        {
            const auto Affix = MakeShared<FJsonObject>();
            Affix->SetStringField(TEXT("id"), StaticEnum<ERogueAffix>()->GetNameStringByValue(int64(Roll.Type)));
            Number(*Affix, TEXT("value"), Roll.Value); Affixes.Add(MakeShared<FJsonValueObject>(Affix));
        }
        Row->SetArrayField(TEXT("affixes"), Affixes); Equipment.Add(MakeShared<FJsonValueObject>(Row));
    }
    Result->SetArrayField(TEXT("equipment"), Equipment);
    TArray<TSharedPtr<FJsonValue>> Talents;
    for (const auto& Entry : Build.Talents)
    {
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("id"), Id(Entry.Id)); Row->SetNumberField(TEXT("rank"), Entry.Rank);
        Row->SetNumberField(TEXT("max_rank"), Entry.MaxRank); Row->SetBoolField(TEXT("keystone"), Entry.bKeystone);
        Talents.Add(MakeShared<FJsonValueObject>(Row));
    }
    Result->SetArrayField(TEXT("talents"), Talents);
    TArray<TSharedPtr<FJsonValue>> Powers;
    for (const auto& Entry : Build.Powers)
    {
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("id"), Id(Entry.Id)); Row->SetStringField(TEXT("parent_id"), Id(Entry.ParentId));
        Row->SetNumberField(TEXT("rank"), Entry.Rank); Row->SetNumberField(TEXT("max_rank"), Entry.MaxRank);
        Row->SetStringField(TEXT("rarity"), Rarity(Entry.Rarity)); Row->SetStringField(TEXT("evolution_id"), Id(Entry.EvolutionId));
        Row->SetNumberField(TEXT("improvements"), Entry.Improvements);
        Powers.Add(MakeShared<FJsonValueObject>(Row));
    }
    Result->SetArrayField(TEXT("powers"), Powers);
    const auto Stats = MakeShared<FJsonObject>();
    if (Build.bStatsAvailable)
    {
        const auto& S = Build.Stats;
#define ROGUE_TELEMETRY_STAT(Key, Member) Number(*Stats, TEXT(Key), S.Member)
        ROGUE_TELEMETRY_STAT("max_health", MaxHealth); ROGUE_TELEMETRY_STAT("max_stamina", MaxStamina); ROGUE_TELEMETRY_STAT("move_speed", MoveSpeed);
        ROGUE_TELEMETRY_STAT("health_regeneration_per_second", HealthRegenerationPerSecond);
        ROGUE_TELEMETRY_STAT("damage", Damage); ROGUE_TELEMETRY_STAT("basic_attack_damage_multiplier", BasicAttackDamageMultiplier);
        ROGUE_TELEMETRY_STAT("attack_interval", AttackInterval); ROGUE_TELEMETRY_STAT("crit_chance", CritChance); ROGUE_TELEMETRY_STAT("crit_multiplier", CritMultiplier);
        ROGUE_TELEMETRY_STAT("area_multiplier", AreaMultiplier); ROGUE_TELEMETRY_STAT("primary_attack_range_multiplier", PrimaryAttackRangeMultiplier);
        ROGUE_TELEMETRY_STAT("bonus_attack_range_multiplier", BonusAttackRangeMultiplier); ROGUE_TELEMETRY_STAT("cooldown_multiplier", CooldownMultiplier);
        ROGUE_TELEMETRY_STAT("projectile_count", ProjectileCount); ROGUE_TELEMETRY_STAT("echo_damage_bonus", EchoDamageBonus); ROGUE_TELEMETRY_STAT("pierce", Pierce);
        ROGUE_TELEMETRY_STAT("weapon_bleed_fraction", WeaponBleedFraction); ROGUE_TELEMETRY_STAT("weapon_vs_bleeding_bonus", WeaponVsBleedingBonus);
        ROGUE_TELEMETRY_STAT("weapon_vs_controlled_bonus", WeaponVsControlledBonus); ROGUE_TELEMETRY_STAT("dodge_attack_damage_bonus", DodgeAttackDamageBonus);
        ROGUE_TELEMETRY_STAT("finisher_damage_bonus", FinisherDamageBonus); ROGUE_TELEMETRY_STAT("independent_power_damage_bonus", IndependentPowerDamageBonus);
        ROGUE_TELEMETRY_STAT("weapon_slow_fraction", WeaponSlowFraction); ROGUE_TELEMETRY_STAT("execute_damage_multiplier", ExecuteDamageMultiplier);
        ROGUE_TELEMETRY_STAT("kill_heal", KillHeal); ROGUE_TELEMETRY_STAT("dodge_heal", DodgeHeal); ROGUE_TELEMETRY_STAT("dodge_cost_multiplier", DodgeCostMultiplier);
        ROGUE_TELEMETRY_STAT("experience_multiplier", ExperienceMultiplier); ROGUE_TELEMETRY_STAT("pickup_radius_multiplier", PickupRadiusMultiplier);
        ROGUE_TELEMETRY_STAT("health_pickup_multiplier", HealthPickupMultiplier); ROGUE_TELEMETRY_STAT("magnet_drop_multiplier", MagnetDropMultiplier);
        ROGUE_TELEMETRY_STAT("chain_count", ChainCount); ROGUE_TELEMETRY_STAT("chain_range", ChainRange); ROGUE_TELEMETRY_STAT("chain_damage_retention", ChainDamageRetention);
        ROGUE_TELEMETRY_STAT("summon_damage_multiplier", SummonDamageMultiplier); ROGUE_TELEMETRY_STAT("summon_attack_speed_multiplier", SummonAttackSpeedMultiplier);
        ROGUE_TELEMETRY_STAT("summon_capacity_bonus", SummonCapacityBonus); ROGUE_TELEMETRY_STAT("summon_duration_multiplier", SummonDurationMultiplier);
        ROGUE_TELEMETRY_STAT("summon_health_multiplier", SummonHealthMultiplier); ROGUE_TELEMETRY_STAT("wolf_limit_override", WolfLimitOverride);
        ROGUE_TELEMETRY_STAT("wolf_damage_multiplier", WolfDamageMultiplier); ROGUE_TELEMETRY_STAT("wolf_health_multiplier", WolfHealthMultiplier);
        ROGUE_TELEMETRY_STAT("physical_damage_bonus", DamageTypeBonuses.Physical); ROGUE_TELEMETRY_STAT("magic_damage_bonus", DamageTypeBonuses.Magic);
        ROGUE_TELEMETRY_STAT("fire_damage_bonus", DamageTypeBonuses.Fire); ROGUE_TELEMETRY_STAT("lightning_damage_bonus", DamageTypeBonuses.Lightning);
        ROGUE_TELEMETRY_STAT("ice_damage_bonus", DamageTypeBonuses.Ice); ROGUE_TELEMETRY_STAT("earth_damage_bonus", DamageTypeBonuses.Earth);
#undef ROGUE_TELEMETRY_STAT
        Stats->SetBoolField(TEXT("basic_attack_echo"), S.bBasicAttackEcho);
        Stats->SetBoolField(TEXT("power_echo"), S.bPowerEcho); Stats->SetBoolField(TEXT("summon_attack_echo"), S.bSummonAttackEcho);
    }
    Result->SetObjectField(TEXT("stats"), Stats);
    Result->SetBoolField(TEXT("stats_available"), Build.bStatsAvailable);
    return Result;
}
}

FRogueTelemetryBuild URogueRunReport::CaptureTelemetryBuild(const ARogueGameMode* Mode) const
{
    FRogueTelemetryBuild Build;
    Build.Equipment = Summary.Equipment; Build.Talents = Summary.Talents; Build.Powers = Summary.Powers;
    if (Mode && Mode->Hero) { Build.Stats = Mode->Hero->GetCombatStats(); Build.bStatsAvailable = true; }
    return Build;
}

void URogueRunReport::RecordChoiceOffers(FName Source, FName RewardId, int32 Generation)
{
    const auto* Mode = RecordingMode.Get(); if (!bRecording || !Mode) return;
    const auto Data = MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Offers;
    Data->SetStringField(TEXT("source"), Id(Source)); Data->SetStringField(TEXT("reward_id"), Id(RewardId));
    Data->SetNumberField(TEXT("generation"), Generation); Data->SetNumberField(TEXT("level"), Mode->Level);
    for (int32 Slot = 0; Slot < Mode->BoonChoices.Num(); ++Slot)
    {
        const int32 Index = Mode->BoonChoices[Slot];
        if (!URogueDivinity::GetDefinitions().IsValidIndex(Index) || !Mode->BoonChoiceRarities.IsValidIndex(Slot)) continue;
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("id"), Id(URogueDivinity::GetDefinitions()[Index].Id)); Row->SetNumberField(TEXT("slot"), Slot);
        Row->SetNumberField(TEXT("old_rank"), Mode->BoonRank(Index));
        if (Mode->Divinity) Row->SetNumberField(TEXT("new_rank"), Mode->Divinity->GetOfferedRank(Slot));
        else Row->SetField(TEXT("new_rank"), MakeShared<FJsonValueNull>());
        Row->SetStringField(TEXT("old_rarity"), Mode->BoonRarities.IsValidIndex(Index) ? Rarity(Mode->BoonRarities[Index]) : FString());
        Row->SetStringField(TEXT("new_rarity"), Rarity(Mode->BoonChoiceRarities[Slot])); Offers.Add(MakeShared<FJsonValueObject>(Row));
    }
    Data->SetArrayField(TEXT("offers"), Offers);
    Telemetry.Event(Mode->RunTime, TEXT("choices_offered"), Data);
}

void URogueRunReport::RecordUpgrade(FName PowerId, FName ParentId, int32 OldRank, int32 NewRank,
    ERogueRarity OldRarity, ERogueRarity NewRarity, FName ChoiceSource, FName RewardId, int32 Slot)
{
    const auto* Mode = RecordingMode.Get(); if (!bRecording || !Mode) return;
    Telemetry.CloseWindows(Mode->RunTime, true);
    NextStatSample = 0.f;
    const auto Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("id"), Id(PowerId)); Data->SetStringField(TEXT("parent_id"), Id(ParentId));
    Data->SetStringField(TEXT("source"), Id(ChoiceSource)); Data->SetStringField(TEXT("reward_id"), Id(RewardId));
    Data->SetNumberField(TEXT("slot"), Slot); Data->SetNumberField(TEXT("level"), Mode->Level);
    Data->SetNumberField(TEXT("old_rank"), OldRank); Data->SetNumberField(TEXT("new_rank"), NewRank);
    Data->SetStringField(TEXT("old_rarity"), Rarity(OldRarity)); Data->SetStringField(TEXT("new_rarity"), Rarity(NewRarity));
    Telemetry.Event(Mode->RunTime, TEXT("upgrade_selected"), Data);
}

void URogueRunReport::RecordChoiceAction(FName Action, FName Source, FName RewardId, FName PowerId)
{
    const auto* Mode = RecordingMode.Get(); if (!bRecording || !Mode) return;
    const auto Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("source"), Id(Source)); Data->SetStringField(TEXT("reward_id"), Id(RewardId));
    Data->SetStringField(TEXT("id"), Id(PowerId)); Telemetry.Event(Mode->RunTime, Action, Data);
}

void URogueRunReport::RecordMilestone(FName Kind, FName MilestoneId, double Value, bool bBuildChanged)
{
    const auto* Mode = RecordingMode.Get(); if (!bRecording || !Mode || !FMath::IsFinite(Value)) return;
    if (bBuildChanged) { Telemetry.CloseWindows(Mode->RunTime, true); NextStatSample = 0.f; }
    const auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("id"), Id(MilestoneId));
    Data->SetNumberField(TEXT("value"), Value); Data->SetNumberField(TEXT("level"), Mode->Level);
    Telemetry.Event(Mode->RunTime, Kind, Data);
}

void URogueRunReport::RecordLoot(const FRogueItem& Item)
{
    const auto* Mode = RecordingMode.Get(); if (!bRecording || !Mode) return;
    FRogueTelemetryBuild Build; FRogueRunGearEntry Entry; Entry.Item = Item; Entry.Slot = int32(Item.Slot); Build.Equipment.Add(Entry);
    const auto Data = MakeShared<FJsonObject>();
    Data->SetObjectField(TEXT("item"), BuildJson(Build)->GetArrayField(TEXT("equipment"))[0]->AsObject());
    Telemetry.Event(Mode->RunTime, TEXT("equipment_collected"), Data);
}

void URogueRunReport::SampleTelemetryStats(const ARogueGameMode* Mode)
{
    if (!Mode || !Mode->Hero || !FMath::IsFinite(Mode->RunTime) || Mode->RunTime < NextStatSample) return;
    NextStatSample = (FMath::FloorToFloat(Mode->RunTime / FRogueTelemetryRecording::WindowSeconds) + 1.f) * FRogueTelemetryRecording::WindowSeconds;
    const auto S = Mode->Hero->GetCombatStats(); const auto Data = MakeShared<FJsonObject>();
    Number(*Data, TEXT("health"), Mode->Hero->Health); Number(*Data, TEXT("max_health"), S.MaxHealth);
    Number(*Data, TEXT("damage"), S.Damage); Number(*Data, TEXT("attack_interval"), S.AttackInterval);
    Number(*Data, TEXT("move_speed"), S.MoveSpeed); Number(*Data, TEXT("crit_chance"), S.CritChance);
    Number(*Data, TEXT("crit_multiplier"), S.CritMultiplier); Number(*Data, TEXT("area_multiplier"), S.AreaMultiplier);
    Number(*Data, TEXT("cooldown_multiplier"), S.CooldownMultiplier); Number(*Data, TEXT("summon_damage_multiplier"), S.SummonDamageMultiplier);
    Number(*Data, TEXT("summon_attack_speed_multiplier"), S.SummonAttackSpeedMultiplier);
    Number(*Data, TEXT("experience_multiplier"), S.ExperienceMultiplier); Number(*Data, TEXT("pickup_radius_multiplier"), S.PickupRadiusMultiplier);
    Data->SetNumberField(TEXT("level"), Mode->Level); Telemetry.Event(Mode->RunTime, TEXT("stats_snapshot"), Data);
}

TSharedPtr<FJsonObject> URogueRunReport::BuildTelemetryJson() const
{
    if (!Summary.bComplete) return nullptr;
    const auto Root = MakeShared<FJsonObject>(); const auto Run = MakeShared<FJsonObject>();
    Run->SetStringField(TEXT("run_id"), Summary.RunId.ToString(EGuidFormats::DigitsWithHyphensLower));
    Run->SetStringField(TEXT("map_id"), Id(Summary.MapId)); Run->SetStringField(TEXT("character_id"), Id(Summary.CharacterId));
    Run->SetNumberField(TEXT("seed"), Summary.Seed); Number(*Run, TEXT("duration_seconds"), Summary.Duration);
    Run->SetStringField(TEXT("outcome"), Summary.Outcome.ToLower()); Run->SetStringField(TEXT("completed_utc"), Summary.CompletedUtc);
    const auto* FatalHit = Summary.RecentHits.FindByPredicate([](const FRogueIncomingHit& Hit) { return Hit.bFatal; });
    Run->SetStringField(TEXT("fatal_source_id"), FatalHit ? Id(FatalHit->SourceId) : FString());
    Run->SetNumberField(TEXT("level"), Summary.Level); Run->SetNumberField(TEXT("kills"), Summary.Kills);
    Number(*Run, TEXT("damage"), Summary.TotalDamage); Number(*Run, TEXT("damage_taken"), Summary.DamageTaken);
    Number(*Run, TEXT("healing"), Summary.TotalHealing); Run->SetNumberField(TEXT("obols"), Summary.Obols);
    Run->SetNumberField(TEXT("character_experience_earned"), Summary.CharacterExperienceEarned);
    Run->SetNumberField(TEXT("character_level_before"), Summary.CharacterLevelBefore);
    Run->SetNumberField(TEXT("character_level_after"), Summary.CharacterLevelAfter);
    TArray<TSharedPtr<FJsonValue>> Difficulty;
    for (const auto& Entry : InitialDifficulty)
    {
        const auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("id"), Id(Entry.UpgradeId));
        Row->SetNumberField(TEXT("rank"), Entry.SelectedRank); Difficulty.Add(MakeShared<FJsonValueObject>(Row));
    }
    Run->SetArrayField(TEXT("difficulty"), Difficulty); Root->SetObjectField(TEXT("run"), Run);
    Root->SetObjectField(TEXT("initial_build"), BuildJson(InitialBuild)); Root->SetObjectField(TEXT("final_build"), BuildJson(FinalBuild));
    FRogueTelemetryBuild Loot;
    for (const auto& Item : Summary.Loot)
    {
        if (Loot.Equipment.Num() >= 256) break;
        FRogueRunGearEntry Entry; Entry.Item = Item; Entry.Slot = int32(Item.Slot); Loot.Equipment.Add(Entry);
    }
    Root->SetArrayField(TEXT("loot"), BuildJson(Loot)->GetArrayField(TEXT("equipment")));
    Telemetry.WriteJson(*Root);
    const auto Capture = Root->GetObjectField(TEXT("capture"));
    Capture->SetNumberField(TEXT("dropped_boss_engagements"), DroppedBossEngagements);
    Capture->SetNumberField(TEXT("dropped_loot"), FMath::Max(0, Summary.Loot.Num() - 256));
    if (DroppedBossEngagements > 0 || Summary.Loot.Num() > 256) Capture->SetBoolField(TEXT("truncated"), true);
    TArray<TSharedPtr<FJsonValue>> Healing;
    for (const auto& Entry : Summary.Healing)
    {
        const auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("source_id"), Id(Entry.SourceId));
        Number(*Row, TEXT("life"), Entry.Life); Row->SetNumberField(TEXT("applications"), Entry.Applications);
        Healing.Add(MakeShared<FJsonValueObject>(Row));
    }
    Root->SetArrayField(TEXT("healing"), Healing);
    TArray<TSharedPtr<FJsonValue>> Bosses;
    for (const auto& Entry : Summary.BossEngagements)
    {
        const auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("enemy_id"), Id(Entry.EnemyId));
        Row->SetNumberField(TEXT("instance_id"), Entry.InstanceId); Number(*Row, TEXT("first_hit_seconds"), Entry.FirstHitAt);
        if (Entry.DefeatedAt >= 0.f)
        {
            Number(*Row, TEXT("defeated_seconds"), Entry.DefeatedAt);
            Number(*Row, TEXT("duration_seconds"), FMath::Max(0.f, Entry.DefeatedAt - Entry.FirstHitAt));
        }
        else
        {
            Row->SetField(TEXT("defeated_seconds"), MakeShared<FJsonValueNull>());
            Row->SetField(TEXT("duration_seconds"), MakeShared<FJsonValueNull>());
        }
        Bosses.Add(MakeShared<FJsonValueObject>(Row));
    }
    Root->SetArrayField(TEXT("boss_engagements"), Bosses);
    return Root;
}
