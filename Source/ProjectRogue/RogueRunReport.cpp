#include "RogueRunReport.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformProperties.h"
#include "Dom/JsonObject.h"

namespace
{
FString SpacedName(FString Text)
{
    Text.ReplaceInline(TEXT("."), TEXT(" - "));
    FString Result;
    for (int32 Index = 0; Index < Text.Len(); ++Index)
    {
        const TCHAR C = Text[Index];
        if (Index > 0 && FChar::IsUpper(C) && FChar::IsLower(Text[Index - 1])) Result.AppendChar(TEXT(' '));
        Result.AppendChar(C);
    }
    return Result;
}
FString ItemLine(const FRogueItem& Item)
{
    FString Result = FString::Printf(TEXT("%s [%s, item level %d]"), *Item.Name,
        *URogueProgression::RarityName(Item.Rarity), Item.ItemLevel);
    if (!Item.SpecialEffectId.IsNone()) Result += TEXT(" | effect: ") + Item.SpecialEffectId.ToString();
    for (const FRogueAffixRoll& Roll : Item.Affixes) Result += TEXT(" | ") + URogueProgression::DescribeAffix(Roll);
    return Result;
}
}

FName URogueRunReport::WeaponSource(ERogueWeapon Weapon)
{
    return FName(*(TEXT("Weapon.") + URogueProgression::WeaponName(Weapon)));
}
FName URogueRunReport::PowerSource(FName PowerId) { return FName(*(TEXT("Power.") + PowerId.ToString())); }
FName URogueRunReport::SummonSource(FName FormationId) { return FName(*(TEXT("Summon.") + FormationId.ToString())); }
FName URogueRunReport::EffectSource(FName EffectId) { return FName(*(TEXT("Effect.") + EffectId.ToString())); }

ERogueDamageCategory URogueRunReport::SourceCategory(FName SourceId)
{
    const FString Id = SourceId.ToString();
    if (Id.StartsWith(TEXT("Weapon."))) return ERogueDamageCategory::Weapon;
    if (Id.StartsWith(TEXT("Power."))) return ERogueDamageCategory::Power;
    if (Id.StartsWith(TEXT("Summon."))) return ERogueDamageCategory::Summon;
    return ERogueDamageCategory::Effect;
}
FString URogueRunReport::CategoryName(ERogueDamageCategory Category)
{
    switch (Category)
    {
    case ERogueDamageCategory::Weapon: return TEXT("Weapon");
    case ERogueDamageCategory::Power: return TEXT("Power");
    case ERogueDamageCategory::Summon: return TEXT("Summons");
    default: return TEXT("Other effects");
    }
}
FString URogueRunReport::DescribeSource(FName SourceId)
{
    if(SourceId==TEXT("Pickup.Heart"))return TEXT("Heart of Life");
    if(SourceId==TEXT("Objective.AmbrosialSpring"))return TEXT("Ambrosial Spring regeneration");
    if(SourceId==TEXT("Shrine.DemeterMercy"))return TEXT("Demeter's Mercy");
    if(SourceId==TEXT("Talent.KillRecovery"))return TEXT("Kill recovery talents");
    if(SourceId==TEXT("Talent.DodgeRecovery"))return TEXT("Dodge recovery");
    if(SourceId==TEXT("Power.BloodNova.BloodPrice"))return TEXT("Blood Price");
    if(SourceId==TEXT("Power.Deluge.Sanctuary"))return TEXT("Calm Waters");
    if(SourceId==TEXT("Power.SacredGround.Mercy"))return TEXT("Mercy");
    if(SourceId==TEXT("Power.UnbrokenOath.Respite"))return TEXT("Respite");
    if(SourceId==TEXT("Power.FuneralRites.Communion"))return TEXT("Communion");
    if(SourceId==TEXT("Weapon.Bow"))return TEXT("Shoot Arrow");
    if(SourceId==TEXT("Weapon.Spear"))return TEXT("Spear Thrust");
    if(SourceId==TEXT("Weapon.Staff"))return TEXT("Staff Bolt");
    if(SourceId==TEXT("Weapon.Sword"))return TEXT("Sword Slash");
    if(SourceId==TEXT("Pickup.OdynLightningBolt")) return TEXT("Odyn's Lightning Bolt");
    if (SourceId.IsNone()) return TEXT("Unattributed damage");
    FString Id = SourceId.ToString();
    const bool bSummon = Id.RemoveFromStart(TEXT("Summon."));
    const bool bPower = Id.RemoveFromStart(TEXT("Power."));
    Id.RemoveFromStart(TEXT("Weapon."));
    Id.RemoveFromStart(TEXT("Effect."));
    if (bPower || bSummon)
    {
        const int32 Index = URogueDivinity::FindPower(FName(*Id));
        if (URogueDivinity::GetDefinitions().IsValidIndex(Index))
            return URogueDivinity::GetDefinitions()[Index].Name + (bSummon ? TEXT(" (allies)") : TEXT(""));
    }
    for (const FRogueTalentDefinition& Talent : URogueProgression::GetTalents())
        if (Talent.Id.ToString() == Id) return Talent.Name;
    for(const auto& Item:URogueProgression::GetNamedEquipment())
        if(Item.Id.ToString()==Id)return Item.Name;
    Id.RemoveFromStart(TEXT("Enemy."));
    if (Id.StartsWith(TEXT("Warden."))) Id.ReplaceInline(TEXT("Warden."), TEXT("Stygian Warden - "));
    if (Id.StartsWith(TEXT("Asterion."))) Id.ReplaceInline(TEXT("Asterion."), TEXT("Asterion - "));
    if (Id.StartsWith(TEXT("Talos."))) Id.ReplaceInline(TEXT("Talos."), TEXT("Talos - "));
    return SpacedName(Id);
}

void URogueRunReport::BeginRun(const ARogueGameMode* Mode)
{
    Summary = FRogueRunSummary();
    HistoryBySource.Reset();
    Telemetry.Reset(); InitialBuild = FRogueTelemetryBuild(); FinalBuild = FRogueTelemetryBuild();
    InitialDifficulty.Reset(); DroppedBossEngagements = 0; NextStatSample = 0.f;
    bRecording = Mode != nullptr;
    RecordingMode=Mode;
    if (!Mode) return;
    Summary.RunId = Mode->RunId;
    Summary.MapId = Mode->GetActiveMapId();
    Summary.Seed = Mode->RunSeed;
    Summary.Version = TEXT("0.7.0-chronicle");
    if (GConfig)
    {
        FString ConfiguredVersion;
        if (GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), ConfiguredVersion, GGameIni) && !ConfiguredVersion.IsEmpty())
            Summary.Version = ConfiguredVersion;
    }
    Summary.Platform = FPlatformProperties::PlatformName();
    CaptureBuild(Mode);
    InitialBuild = CaptureTelemetryBuild(Mode);
    if (Mode->Progression)
        for (const auto& Definition : RogueSanctuaryUpgrades::DifficultyCatalog())
        {
            FRogueSanctuaryUpgradeRank& Entry = InitialDifficulty.AddDefaulted_GetRef();
            Entry.UpgradeId = Definition.Id;
            Entry.SelectedRank = Mode->Progression->GetDifficultySelectedRank(Definition.Id);
        }
    Summary.CharacterLevelBefore = Mode->RunCharacterLevelBefore;
    const auto Data = MakeShared<FJsonObject>();
    Data->SetNumberField(TEXT("level"), Mode->Level);
    Telemetry.Event(0.f, TEXT("run_started"), Data);
}

void URogueRunReport::RecordDamage(FName SourceId, double ActualHpLost,ERogueDamageType Type,ERogueDamageDelivery Delivery,
    FName TargetCategory,float ShieldDamage,float Overkill,int32 Critical)
{
    if (bRecording)
        if (const auto* Mode = RecordingMode.Get())
        {
            SampleTelemetryStats(Mode);
            Telemetry.Damage(Mode->RunTime, SourceId, ActualHpLost, Type, Delivery, TargetCategory, ShieldDamage, Overkill, Critical);
        }
    if (!bRecording || !FMath::IsFinite(ActualHpLost) || ActualHpLost <= 0.f) return;
    if (SourceId.IsNone()) SourceId = TEXT("Effect.Unattributed");
    FRogueDamageEntry* Existing = Summary.Damage.FindByPredicate([SourceId](const FRogueDamageEntry& Entry) { return Entry.SourceId == SourceId; });
    if (!Existing)
    {
        FRogueDamageEntry& Added = Summary.Damage.AddDefaulted_GetRef();
        Added.SourceId = SourceId;
        Added.Name = DescribeSource(SourceId);
        Added.Category = SourceCategory(SourceId);
        Existing = &Added;
    }
    Existing->Damage += ActualHpLost;
    Existing->DamageByType.FindOrAdd(Type)+=ActualHpLost;
    Summary.DamageByType.FindOrAdd(Type)+=ActualHpLost;
    for(ERogueDamageDelivery Tag:{ERogueDamageDelivery::Melee,ERogueDamageDelivery::Projectile,ERogueDamageDelivery::Area,
        ERogueDamageDelivery::Summon,ERogueDamageDelivery::Weapon,ERogueDamageDelivery::DamageOverTime})
        if(EnumHasAnyFlags(Delivery,Tag))Existing->DamageByDelivery.FindOrAdd(Tag)+=ActualHpLost;
    ++Existing->Hits;
    Summary.TotalDamage += ActualHpLost;
    if(const int32* Index=HistoryBySource.Find(SourceId))
        {
            auto* History=&Summary.PowerHistory[*Index];
            if(History->EvolvedAt>=0.f)History->AfterDamage+=ActualHpLost;else History->BeforeDamage+=ActualHpLost;
            if(const auto* Mode=RecordingMode.Get())History->DamageByMinute.FindOrAdd(FMath::FloorToInt(Mode->RunTime/60.f))+=ActualHpLost;
        }
}

void URogueRunReport::RecordPowerPurchase(FName ParentId,bool bAcquisition,float RunTime)
{
    if(!bRecording||ParentId.IsNone()||!FMath::IsFinite(RunTime))return;
    auto* Entry=Summary.PowerHistory.FindByPredicate([&](const auto& E){return E.ParentId==ParentId;});
    if(!Entry)
    {
        const int32 Index=Summary.PowerHistory.Num();Entry=&Summary.PowerHistory.AddDefaulted_GetRef();Entry->ParentId=ParentId;
        HistoryBySource.Add(PowerSource(ParentId),Index);HistoryBySource.Add(SummonSource(ParentId),Index);
    }
    if(bAcquisition){if(Entry->AcquiredAt<0.f)Entry->AcquiredAt=RunTime;}
    else ++Entry->Improvements;
}
void URogueRunReport::RecordEvolution(FName ParentId,FName EvolutionId,float RunTime)
{
    const auto* Definition=RoguePowerAscension::Find(EvolutionId);
    if(!bRecording||!Definition||Definition->ParentId!=ParentId||!FMath::IsFinite(RunTime))return;
    auto* Entry=Summary.PowerHistory.FindByPredicate([&](const auto& E){return E.ParentId==ParentId;});
    if(!Entry)
    {
        const int32 Index=Summary.PowerHistory.Num();Entry=&Summary.PowerHistory.AddDefaulted_GetRef();Entry->ParentId=ParentId;
        HistoryBySource.Add(PowerSource(ParentId),Index);HistoryBySource.Add(SummonSource(ParentId),Index);
    }
    if(!Entry->EvolutionId.IsNone())return;
    Entry->EvolutionId=EvolutionId;Entry->EvolutionName=Definition->Name;Entry->EvolvedAt=RunTime;
    Entry->ImprovementsAtEvolution=Entry->Improvements;
    Telemetry.CloseWindows(RunTime, true);
    NextStatSample = 0.f;
    const auto Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("parent_id"), ParentId.ToString()); Data->SetStringField(TEXT("evolution_id"), EvolutionId.ToString());
    Data->SetNumberField(TEXT("improvements"), Entry->Improvements);
    Telemetry.Event(RunTime, TEXT("evolution_selected"), Data);
}
void URogueRunReport::RecordBossHit(uint32 InstanceId,FName EnemyId,float RunTime,bool bDefeated)
{
    if(!bRecording||!FMath::IsFinite(RunTime))return;
    auto* Entry=Summary.BossEngagements.FindByPredicate([&](const auto& E){return E.InstanceId==InstanceId;});
    if(!Entry)
    {
        if (Summary.BossEngagements.Num() >= 128) { ++DroppedBossEngagements; return; }
        Entry=&Summary.BossEngagements.AddDefaulted_GetRef();Entry->InstanceId=InstanceId;Entry->EnemyId=EnemyId;Entry->FirstHitAt=RunTime;
        const auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("id"), EnemyId.ToString());
        Data->SetNumberField(TEXT("instance_id"), InstanceId); Telemetry.Event(RunTime, TEXT("boss_engaged"), Data);
    }
    if(bDefeated&&Entry->DefeatedAt<0.f)
    {
        Entry->DefeatedAt=RunTime;
        const auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("id"), EnemyId.ToString());
        Data->SetNumberField(TEXT("instance_id"), InstanceId); Telemetry.Event(RunTime, TEXT("boss_defeated"), Data);
    }
}

void URogueRunReport::RecordIncoming(FName SourceId, float ActualHpLost, float RunTime, bool bFatal)
{
    if (!bRecording || !FMath::IsFinite(ActualHpLost) || !FMath::IsFinite(RunTime) || ActualHpLost <= 0.f) return;
    FRogueIncomingHit Hit;
    Hit.SourceId = SourceId;
    Hit.Name = DescribeSource(SourceId);
    Hit.Damage = ActualHpLost;
    Hit.Time = FMath::Max(0.f, RunTime);
    Hit.bFatal = bFatal;
    Summary.DamageTaken += ActualHpLost;
    if(SourceId.ToString().StartsWith(TEXT("Enemy.Warden.")))++Summary.WardenHitsTaken;
    if(SourceId.ToString().StartsWith(TEXT("Enemy.Asterion.")))++Summary.AsterionHitsTaken;
    if(SourceId.ToString().StartsWith(TEXT("Enemy.Talos.")))++Summary.TalosHitsTaken;
    Summary.RecentHits.RemoveAll([&Hit](const FRogueIncomingHit& Older) { return Older.Time < Hit.Time - 10.f; });
    Summary.RecentHits.Add(Hit);
    while (Summary.RecentHits.Num() > 12) Summary.RecentHits.RemoveAt(0);
    if (bFatal) Summary.CauseOfDeath = Hit.Name;
    const auto Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("source_id"), SourceId.ToString()); Data->SetNumberField(TEXT("damage"), ActualHpLost);
    Data->SetBoolField(TEXT("fatal"), bFatal);
    Telemetry.Event(Hit.Time, TEXT("incoming_damage"), Data);
}

void URogueRunReport::RecordHealing(FName SourceId,float ActualLifeRestored)
{
    if(!bRecording||!FMath::IsFinite(ActualLifeRestored)||ActualLifeRestored<=0.f)return;
    if(SourceId.IsNone())SourceId=TEXT("Effect.Healing");
    FRogueHealingEntry* Entry=Summary.Healing.FindByPredicate([SourceId](const auto& E){return E.SourceId==SourceId;});
    if(!Entry)
    {
        Entry=&Summary.Healing.AddDefaulted_GetRef();Entry->SourceId=SourceId;Entry->Name=DescribeSource(SourceId);
    }
    Entry->Life+=ActualLifeRestored;++Entry->Applications;Summary.TotalHealing+=ActualLifeRestored;
}

void URogueRunReport::CaptureBuild(const ARogueGameMode* Mode)
{
    if (!Mode) return;
    Summary.PrimaryAttackDescription=Mode->Hero?Mode->Hero->GetPrimaryAttackDescription():FString();
    Summary.Equipment.Reset(); Summary.Talents.Reset(); Summary.Powers.Reset();
    const URogueProgression* Profile=Mode->Progression;
    if(Profile&&!Mode->RunCharacterId.IsNone()&&Profile->GetActiveCharacterId()!=Mode->RunCharacterId)
        Profile=Mode->Progression->CreateCharacterView(Mode->RunCharacterId);
    if (Profile)
    {
        Summary.CharacterId = Profile->GetActiveCharacterId();
        if (const URogueCharacterDefinition* Character = Profile->GetCharacterDefinition())
        {
            Summary.CharacterName = Character->DisplayName.ToString();
            Summary.PortraitId = Character->SpriteName;
        }
        for (int32 Slot = 0; Slot < URogueProgression::GetEquipmentSlotCount(); ++Slot)
            if (const FRogueItem* Item = Profile->GetEquippedItemAtSlot(Slot))
            {
                FRogueRunGearEntry& Entry = Summary.Equipment.AddDefaulted_GetRef();
                Entry.Slot = Slot; Entry.SlotName = URogueProgression::EquipmentSlotName(Slot);
                Entry.Item = *Item; Entry.Description = URogueProgression::DescribeItem(*Item,Profile->GetPrimaryWeapon());
            }
        const auto& Definitions = URogueProgression::GetTalents();
        for (int32 Index : Profile->GetActiveTalentIndices())
        {
            if (!Definitions.IsValidIndex(Index) || !Profile->TalentRanks.IsValidIndex(Index) || Profile->TalentRanks[Index] <= 0) continue;
            const auto& Definition = Definitions[Index];
            FRogueRunTalentEntry& Entry = Summary.Talents.AddDefaulted_GetRef();
            Entry.Id = Definition.Id; Entry.Name = Definition.Name;
            Entry.Rank = Profile->GetTalentRank(Definition.Id); Entry.MaxRank=Definition.MaxRank;
            Entry.Description=URogueProgression::DescribeTalentRank(Index,Entry.Rank); Entry.bKeystone = Definition.bKeystone;
        }
    }
    const auto& Powers = URogueDivinity::GetDefinitions();
    for (int32 Index = 0; Index < Powers.Num(); ++Index)
    {
        if (Mode->BoonRank(Index) <= 0) continue;
        const auto& Definition = Powers[Index];
        FRogueRunPowerEntry& Entry = Summary.Powers.AddDefaulted_GetRef();
        Entry.Id = Definition.Id; Entry.Name = Definition.Name; Entry.Deity = Definition.Deity;
        Entry.Description = Mode->Divinity ? Mode->Divinity->DescribePower(Index) : Definition.Description;
        Entry.Rank = Mode->BoonRank(Index); Entry.MaxRank = Definition.MaxRank;
        Entry.bRepeatable=Definition.bRepeatable;
        Entry.Rarity = Mode->BoonRarities.IsValidIndex(Index) ? Mode->BoonRarities[Index] : ERogueRarity::Common;
        Entry.ParentId = URogueDivinity::GetPowerParent(Definition.Id);
        if (URogueDivinity::GetCategory(Definition.Id) == ERoguePowerCategory::Power) Entry.ParentId = Definition.Id;
        if (Mode->Divinity)
        {
            Entry.EvolutionId = Mode->Divinity->GetAscensionId(Entry.ParentId);
            if (const auto* History = Summary.PowerHistory.FindByPredicate([&](const auto& Row) { return Row.ParentId == Entry.ParentId; }))
                Entry.Improvements = int32(FMath::Min<int64>(History->Improvements, MAX_int32));
        }
    }
}

void URogueRunReport::FinishRun(const ARogueGameMode* Mode, bool bVictory)
{
    if (!bRecording || !Mode) return;
    // Freeze before any later result/lobby actions can mutate a run-owned field.
    bRecording = false;
    Summary.bComplete = true;
    Summary.bVictory = bVictory;
    Summary.bAbandoned = !bVictory && Summary.CauseOfDeath.IsEmpty() && Mode->Hero && Mode->Hero->Health > 0.f;
    Summary.Outcome = bVictory ? TEXT("Victory") : Summary.bAbandoned ? TEXT("Retreated") : TEXT("Defeat");
    Summary.CompletedUtc = FDateTime::UtcNow().ToIso8601();
    Summary.Duration = FMath::Max(0.f, Mode->RunTime);
    Summary.Level = Mode->Level; Summary.Kills = Mode->Kills; Summary.Obols = Mode->RunObols;
    Summary.CharacterExperienceEarned=Mode->RunCharacterExperienceEarned;
    Summary.CharacterLevelBefore=Mode->RunCharacterLevelBefore; Summary.CharacterLevelAfter=Mode->RunCharacterLevelAfter;
    Summary.Loot = Mode->RunLoot;
    Summary.ShieldRingAttempts=Mode->RingAttempts;Summary.ShieldRingsSpawned=Mode->RingsSpawned;
    Summary.ShieldRingFirstDue=Mode->RingFirstDueTime;Summary.ShieldRingLastAttempt=Mode->RingLastAttemptTime;
    Summary.ShieldRingLastSpawn=Mode->RingLastSpawnTime;Summary.ShieldRingLastResult=Mode->RingLastReason.ToString();
    Summary.ShieldPincerDelivery=Mode->GetShieldPincerDeliveryReport();
    Summary.RecentHits.RemoveAll([this](const FRogueIncomingHit& Hit) { return Hit.Time < Summary.Duration - 10.f; });
    Summary.Damage.Sort([](const FRogueDamageEntry& A, const FRogueDamageEntry& B)
    {
        return A.Damage == B.Damage ? A.Name < B.Name : A.Damage > B.Damage;
    });
    CaptureBuild(Mode);
    FinalBuild = CaptureTelemetryBuild(Mode);
    Telemetry.CloseWindows(Summary.Duration);
    const auto Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("outcome"), Summary.Outcome.ToLower());
    Telemetry.Event(Summary.Duration, TEXT("run_finished"), Data);
}

FString URogueRunReport::BuildReportText() const
{
    if (!Summary.bComplete) return TEXT("No completed run report is available.");
    FString Result = FString::Printf(TEXT("CHRONICLES OF STYX - PLAYTEST REPORT\nVersion: %s | Platform: %s\nRun ID: %s\nRun seed: %d\nCompleted UTC: %s\nCharacter: %s [%s]\nOutcome: %s | Time: %02d:%02d | Level: %d | Kills: %d\nObols recovered: %d | Equipment recovered: %d\nDamage dealt: %.0f | Damage taken: %.0f\n"),
        *Summary.Version, *Summary.Platform, *Summary.RunId.ToString(), Summary.Seed, *Summary.CompletedUtc,
        *Summary.CharacterName, *Summary.CharacterId.ToString(), *Summary.Outcome,
        FMath::FloorToInt(Summary.Duration / 60.f), FMath::FloorToInt(Summary.Duration) % 60,
        Summary.Level, Summary.Kills, Summary.Obols, Summary.Loot.Num(), Summary.TotalDamage, Summary.DamageTaken);
    Result+=FString::Printf(TEXT("Expedition: %s [%s]\n"),Summary.MapId==TEXT("MourningCauseway")?TEXT("The Mourning Causeway"):Summary.MapId==TEXT("AshenDunes")?TEXT("The Ashen Dunes"):TEXT("The Shores of Styx"),*Summary.MapId.ToString());
    Result+=FString::Printf(TEXT("Character XP earned: %lld | Character level: %d to %d\n"),
        Summary.CharacterExperienceEarned,Summary.CharacterLevelBefore,Summary.CharacterLevelAfter);
    if (!Summary.CauseOfDeath.IsEmpty()) Result += TEXT("Final damage source: ") + Summary.CauseOfDeath + TEXT("\n");
    Result+=FString::Printf(TEXT("\nSHIELD RING DELIVERY\nEncounters spawned: %d | Placement attempts: %d | Last result: %s\nFirst due: %.1fs | Last attempt: %.1fs | Last spawn: %.1fs (-1 means none)\n"),
        Summary.ShieldRingsSpawned,Summary.ShieldRingAttempts,*Summary.ShieldRingLastResult,
        Summary.ShieldRingFirstDue,Summary.ShieldRingLastAttempt,Summary.ShieldRingLastSpawn);
    Result+=Summary.ShieldPincerDelivery;
    Result+=FString::Printf(TEXT("\nLIFE RESTORED (actual recovery; excludes full-Life overflow and capacity increases)\nTotal: +%.1f Life\n"),Summary.TotalHealing);
    if(Summary.Healing.IsEmpty())Result+=TEXT("No healing received.\n");
    for(const auto& Entry:Summary.Healing)
        Result+=FString::Printf(TEXT("%s [%s]: +%.1f Life\n"),*Entry.Name,*Entry.SourceId.ToString(),Entry.Life);
    Result += TEXT("\nDAMAGE CONTRIBUTIONS (actual enemy health lost)\n");
    if (Summary.Damage.IsEmpty()) Result += TEXT("No damage recorded.\n");
    for (const auto& Entry : Summary.Damage)
        Result += FString::Printf(TEXT("%s | %s [%s]: %.0f (%.0f%%)\n"), *CategoryName(Entry.Category), *Entry.Name,
            *Entry.SourceId.ToString(), Entry.Damage, Summary.TotalDamage > 0.0 ? Entry.Damage / Summary.TotalDamage * 100.0 : 0.0);
    Result += TEXT("\nDAMAGE TYPES (one type per damage event)\n");
    for(ERogueDamageType Type:{ERogueDamageType::Physical,ERogueDamageType::Magic,ERogueDamageType::Fire,
        ERogueDamageType::Lightning,ERogueDamageType::Ice,ERogueDamageType::Earth})
        if(const double* Damage=Summary.DamageByType.Find(Type))Result+=FString::Printf(TEXT("%s: %.0f\n"),*RogueDamage::TypeName(Type),*Damage);
    Result += TEXT("\nRECENT INCOMING DAMAGE (last 10 seconds, up to 12 hits)\n");
    for (const auto& Hit : Summary.RecentHits)
        Result += FString::Printf(TEXT("%02d:%05.2f | %s: %.0f%s\n"), FMath::FloorToInt(Hit.Time / 60.f),
            FMath::Fmod(Hit.Time, 60.f), *Hit.Name, Hit.Damage, Hit.bFatal ? TEXT(" [fatal]") : TEXT(""));
    Result += TEXT("\nFINAL EQUIPMENT\n");
    if(!Summary.PrimaryAttackDescription.IsEmpty()) Result+=TEXT("Primary attack: ")+Summary.PrimaryAttackDescription+TEXT("\n\n");
    for (const auto& Entry : Summary.Equipment) Result += Entry.SlotName + TEXT(": ") + Entry.Description + TEXT("\n\n");
    Result += TEXT("\nSELECTED TALENTS\n");
    if (Summary.Talents.IsEmpty()) Result += TEXT("No talents allocated.\n");
    for (const auto& Entry : Summary.Talents)
        Result += FString::Printf(TEXT("%s [%s] - rank %d/%d%s\n%s\n"), *Entry.Name, *Entry.Id.ToString(), Entry.Rank,Entry.MaxRank,
            Entry.bKeystone ? TEXT(" (keystone)") : TEXT(""),*Entry.Description);
    Result += TEXT("\nACQUIRED POWERS\n");
    if (Summary.Powers.IsEmpty()) Result += TEXT("No powers acquired.\n");
    for (const auto& Entry : Summary.Powers)
        Result += FString::Printf(TEXT("%s: %s [%s] - %s, %s\n"), *Entry.Deity, *Entry.Name, *Entry.Id.ToString(),
            *(Entry.bRepeatable?FString::Printf(TEXT("rank %d (repeatable)"),Entry.Rank):FString::Printf(TEXT("rank %d/%d"),Entry.Rank,Entry.MaxRank)),*URogueProgression::RarityName(Entry.Rarity));
    Result+=TEXT("\nPOWER INVESTMENT AND EVOLUTIONS (times in seconds; -1 means unrecorded)\n");
    for(const auto& Entry:Summary.PowerHistory)
    {
        Result+=FString::Printf(TEXT("%s [%s]: acquired %.1fs; %lld improvements\n"),*DescribeSource(PowerSource(Entry.ParentId)),*Entry.ParentId.ToString(),Entry.AcquiredAt,Entry.Improvements);
        if(!Entry.EvolutionId.IsNone())Result+=FString::Printf(TEXT("Evolution: %s [%s] at %.1fs after %lld improvements; damage before %.0f, after %.0f\n"),
            *Entry.EvolutionName,*Entry.EvolutionId.ToString(),Entry.EvolvedAt,Entry.ImprovementsAtEvolution,Entry.BeforeDamage,Entry.AfterDamage);
        TArray<int32> Minutes;Entry.DamageByMinute.GetKeys(Minutes);Minutes.Sort();
        for(int32 Minute:Minutes)Result+=FString::Printf(TEXT("  %d:%02d-%d:%02d: %.0f damage\n"),Minute,0,Minute+1,0,Entry.DamageByMinute.FindRef(Minute));
    }
    Result+=TEXT("\nBOSS ENGAGEMENTS (first damaging hit to defeat; unfinished encounters show no duration)\n");
    for(const auto& Entry:Summary.BossEngagements)
        Result+=FString::Printf(TEXT("%s: first hit %.1fs; %s\n"),*Entry.EnemyId.ToString(),Entry.FirstHitAt,
            *(Entry.DefeatedAt<0.f?FString(TEXT("not defeated")):FString::Printf(TEXT("defeated %.1fs; duration %.1fs"),Entry.DefeatedAt,Entry.DefeatedAt-Entry.FirstHitAt)));
    Result+=TEXT("Evolution damage windows group the parent's actual damage by hit time, including attacks already in flight. They are not isolated branch-only DPS.\n");
    Result += TEXT("\nRECOVERED EQUIPMENT\n");
    for (const auto& Item : Summary.Loot) Result += ItemLine(Item) + TEXT("\n");
    Result += TEXT("\nThe seed identifies this run; movement and timing affect outcomes, so it is not a replay.\nDamage includes mitigation and excludes overkill. Passive stat bonuses stay attributed to the attacks they modify.\n\nPLAYTEST NOTES\nWhat happened:\nWhat I expected:\n");
    return Result;
}
