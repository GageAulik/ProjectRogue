#include "RogueRunReport.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformProperties.h"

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
    case ERogueDamageCategory::Power: return TEXT("Divine power");
    case ERogueDamageCategory::Summon: return TEXT("Summons");
    default: return TEXT("Other effects");
    }
}
FString URogueRunReport::DescribeSource(FName SourceId)
{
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
    Id.RemoveFromStart(TEXT("Enemy."));
    if (Id.StartsWith(TEXT("Warden."))) Id.ReplaceInline(TEXT("Warden."), TEXT("Stygian Warden - "));
    if (Id.StartsWith(TEXT("Asterion."))) Id.ReplaceInline(TEXT("Asterion."), TEXT("Asterion - "));
    return SpacedName(Id);
}

void URogueRunReport::BeginRun(const ARogueGameMode* Mode)
{
    Summary = FRogueRunSummary();
    bRecording = Mode != nullptr;
    if (!Mode) return;
    Summary.RunId = Mode->RunId;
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
}

void URogueRunReport::RecordDamage(FName SourceId, float ActualHpLost)
{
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
    ++Existing->Hits;
    Summary.TotalDamage += ActualHpLost;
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
    Summary.RecentHits.RemoveAll([&Hit](const FRogueIncomingHit& Older) { return Older.Time < Hit.Time - 10.f; });
    Summary.RecentHits.Add(Hit);
    while (Summary.RecentHits.Num() > 12) Summary.RecentHits.RemoveAt(0);
    if (bFatal) Summary.CauseOfDeath = Hit.Name;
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
        Entry.Rarity = Mode->BoonRarities.IsValidIndex(Index) ? Mode->BoonRarities[Index] : ERogueRarity::Common;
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
    Summary.RecentHits.RemoveAll([this](const FRogueIncomingHit& Hit) { return Hit.Time < Summary.Duration - 10.f; });
    Summary.Damage.Sort([](const FRogueDamageEntry& A, const FRogueDamageEntry& B)
    {
        return A.Damage == B.Damage ? A.Name < B.Name : A.Damage > B.Damage;
    });
    CaptureBuild(Mode);
}

FString URogueRunReport::BuildReportText() const
{
    if (!Summary.bComplete) return TEXT("No completed run report is available.");
    FString Result = FString::Printf(TEXT("CHRONICLES OF STYX - PLAYTEST REPORT\nVersion: %s | Platform: %s\nRun ID: %s\nRun seed: %d\nCompleted UTC: %s\nCharacter: %s [%s]\nOutcome: %s | Time: %02d:%02d | Level: %d | Kills: %d\nObols recovered: %d | Equipment recovered: %d\nDamage dealt: %.1f | Damage taken: %.1f\n"),
        *Summary.Version, *Summary.Platform, *Summary.RunId.ToString(), Summary.Seed, *Summary.CompletedUtc,
        *Summary.CharacterName, *Summary.CharacterId.ToString(), *Summary.Outcome,
        FMath::FloorToInt(Summary.Duration / 60.f), FMath::FloorToInt(Summary.Duration) % 60,
        Summary.Level, Summary.Kills, Summary.Obols, Summary.Loot.Num(), Summary.TotalDamage, Summary.DamageTaken);
    Result+=FString::Printf(TEXT("Character XP earned: %lld | Character level: %d to %d\n"),
        Summary.CharacterExperienceEarned,Summary.CharacterLevelBefore,Summary.CharacterLevelAfter);
    if (!Summary.CauseOfDeath.IsEmpty()) Result += TEXT("Final damage source: ") + Summary.CauseOfDeath + TEXT("\n");
    Result += TEXT("\nDAMAGE CONTRIBUTIONS (actual enemy health lost)\n");
    if (Summary.Damage.IsEmpty()) Result += TEXT("No damage recorded.\n");
    for (const auto& Entry : Summary.Damage)
        Result += FString::Printf(TEXT("%s | %s [%s]: %.1f (%.1f%%)\n"), *CategoryName(Entry.Category), *Entry.Name,
            *Entry.SourceId.ToString(), Entry.Damage, Summary.TotalDamage > 0.0 ? Entry.Damage / Summary.TotalDamage * 100.0 : 0.0);
    Result += TEXT("\nRECENT INCOMING DAMAGE (last 10 seconds, up to 12 hits)\n");
    for (const auto& Hit : Summary.RecentHits)
        Result += FString::Printf(TEXT("%02d:%05.2f | %s: %.1f%s\n"), FMath::FloorToInt(Hit.Time / 60.f),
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
    if (Summary.Powers.IsEmpty()) Result += TEXT("No divine powers acquired.\n");
    for (const auto& Entry : Summary.Powers)
        Result += FString::Printf(TEXT("%s: %s [%s] - rank %d/%d, %s\n"), *Entry.Deity, *Entry.Name, *Entry.Id.ToString(), Entry.Rank, Entry.MaxRank, *URogueProgression::RarityName(Entry.Rarity));
    Result += TEXT("\nRECOVERED EQUIPMENT\n");
    for (const auto& Item : Summary.Loot) Result += ItemLine(Item) + TEXT("\n");
    Result += TEXT("\nThe seed identifies this run; movement and timing affect outcomes, so it is not a replay.\nDamage includes mitigation and excludes overkill. Passive stat bonuses stay attributed to the attacks they modify.\n\nPLAYTEST NOTES\nWhat happened:\nWhat I expected:\n");
    return Result;
}
