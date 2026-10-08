#include "RogueProgression.h"
#include "RogueNumberFormatting.h"
#include "RogueScarcityItems.h"
#include "RogueWeaponBalance.h"
#include "RogueMovementBalance.h"
#include "RogueItemArt.h"
#include "RogueDivinity.h"

#include "RogueGameMode.h"
#include "RogueCharacterDefinition.h"
#include "RogueSaveGame.h"
#include "RogueLegacyTalents.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace RogueProgression
{
    constexpr int32 SlotCount = URogueProgression::GetEquipmentSlotCount();
    constexpr int32 CategoryCount = 8;
    constexpr int32 AffixCount = static_cast<int32>(ERogueAffix::EarthDamage)+1;
    constexpr int32 MaximumItemLevel = 20;
    constexpr int32 MaximumObols = 1000000000;

    bool CommitProfile(URogueSaveGame* Data,const FString& Slot)
    {
        TArray<uint8> Bytes;
        if(!Data||!UGameplayStatics::SaveGameToMemory(Data,Bytes)) return false;
#if PLATFORM_WINDOWS
        // The Windows generic save system uses Saved/SaveGames/<slot>.sav. Write
        // and verify a sibling first, then replace in one filesystem operation.
        // A failed commit leaves the old balance and rank ledger together.
        if(Slot.IsEmpty()||FPaths::GetCleanFilename(Slot)!=Slot||Slot.Contains(TEXT(":"))) return false;
        const FString StagedSlot=Slot+TEXT("_commit_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        TArray<uint8> Verified;
        bool Success=UGameplayStatics::SaveDataToSlot(Bytes,StagedSlot,0)&&
            UGameplayStatics::LoadDataFromSlot(Verified,StagedSlot,0)&&Verified==Bytes;
        if(Success)
        {
            const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames"));
            const FString StagedPath=Directory/(StagedSlot+TEXT(".sav"));
            const FString TargetPath=Directory/(Slot+TEXT(".sav"));
            Success=MoveFileExW(*StagedPath,*TargetPath,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
        }
        if(UGameplayStatics::DoesSaveGameExist(StagedSlot,0)) UGameplayStatics::DeleteGameInSlot(StagedSlot,0);
        return Success;
#else
        return UGameplayStatics::SaveDataToSlot(Bytes,Slot,0);
#endif
    }

    bool IsValidSlot(ERogueSlot Slot) { return static_cast<uint8>(Slot) < CategoryCount; }
    bool IsValidRarity(ERogueRarity Rarity) { return static_cast<uint8>(Rarity) <= 4; }
    int32 AffixLimit(ERogueRarity Rarity) { return FMath::Min(2, static_cast<int32>(Rarity)); }
    int32 RerollPrice(const FRogueItem& Item, int32 PreviousAttempts)
    {
        return static_cast<int32>(FMath::Min<int64>(MaximumObols,
            20 + int64(Item.ItemLevel) * 3 + int64(static_cast<uint8>(Item.Rarity)) * 15 + int64(PreviousAttempts) * 25));
    }

    struct FItemBase
    {
        FName Id;
        const TCHAR* Name;
        ERogueSlot Slot;
        ERogueWeapon Weapon;
        float DamagePerLevel;
        ERogueAffix Stat;
        float Flat;
        float PerLevel;
        ERogueAffix SecondaryStat;
        float SecondaryFlat;
    };

    const TArray<FItemBase>& ItemBases()
    {
        static const TArray<FItemBase> Bases = {
            { TEXT("HopliteSpear"), TEXT("Hoplite Spear"), ERogueSlot::Weapon, ERogueWeapon::Spear, 2.f, ERogueAffix::Strength, 0, 0, ERogueAffix::Strength, 0 },
            { TEXT("AshSpear"), TEXT("Ash Spear"), ERogueSlot::Weapon, ERogueWeapon::Spear, 1.f, ERogueAffix::AttackSpeed, 8, 0, ERogueAffix::Strength, 0 },
            { TEXT("HuntingBow"), TEXT("Hunting Bow"), ERogueSlot::Weapon, ERogueWeapon::Bow, 2.f, ERogueAffix::Strength, 0, 0, ERogueAffix::Strength, 0 },
            { TEXT("CretanBow"), TEXT("Cretan Bow"), ERogueSlot::Weapon, ERogueWeapon::Bow, 1.f, ERogueAffix::CritChance, 5, 0, ERogueAffix::Strength, 0 },
            { TEXT("StoneStaff"), TEXT("Lithic Staff"), ERogueSlot::Weapon, ERogueWeapon::Staff, 2.f, ERogueAffix::Strength, 0, 0, ERogueAffix::Strength, 0 },
            { TEXT("OracleStaff"), TEXT("Oracle's Staff"), ERogueSlot::Weapon, ERogueWeapon::Staff, 1.f, ERogueAffix::Area, 12, 0, ERogueAffix::Strength, 0 },
            { TEXT("BronzeCuirass"), TEXT("Bronze Cuirass"), ERogueSlot::Armor, ERogueWeapon::Spear, 0, ERogueAffix::MaxHealth, 10, 3, ERogueAffix::Strength, 0 },
            { TEXT("LinenCuirass"), TEXT("Linen Cuirass"), ERogueSlot::Armor, ERogueWeapon::Spear, 0, ERogueAffix::MaxHealth, 6, 2, ERogueAffix::MoveSpeed, 5 },
            { TEXT("GuardianScale"), TEXT("Guardian Scale"), ERogueSlot::Armor, ERogueWeapon::Spear, 0, ERogueAffix::MaxHealth, 8, 2, ERogueAffix::Stamina, 10 },
            { TEXT("StygianSandals"), TEXT("Stygian Sandals"), ERogueSlot::Boots, ERogueWeapon::Spear, 0, ERogueAffix::MoveSpeed, 3, 1, ERogueAffix::Strength, 0 },
            { TEXT("PilgrimSandals"), TEXT("Pilgrim Sandals"), ERogueSlot::Boots, ERogueWeapon::Spear, 0, ERogueAffix::MoveSpeed, 2, .6f, ERogueAffix::Stamina, 12 },
            { TEXT("BronzeGreaves"), TEXT("Bronze Greaves"), ERogueSlot::Boots, ERogueWeapon::Spear, 0, ERogueAffix::MoveSpeed, 1, .5f, ERogueAffix::MaxHealth, 20 },
            { TEXT("LaurelAmulet"), TEXT("Laurel Amulet"), ERogueSlot::Amulet, ERogueWeapon::Spear, 0, ERogueAffix::Stamina, 5, 1, ERogueAffix::Strength, 0 },
            { TEXT("GorgonCharm"), TEXT("Gorgon Charm"), ERogueSlot::Amulet, ERogueWeapon::Spear, 0, ERogueAffix::Stamina, 3, .5f, ERogueAffix::CritChance, 3 },
            { TEXT("RiverstoneAmulet"), TEXT("Riverstone Amulet"), ERogueSlot::Amulet, ERogueWeapon::Spear, 0, ERogueAffix::MaxHealth, 10, 2, ERogueAffix::Strength, 0 },
            { TEXT("BronzeWarBelt"), TEXT("Bronze War Belt"), ERogueSlot::Belt, ERogueWeapon::Spear, 0, ERogueAffix::MaxHealth, 10, 2, ERogueAffix::Strength, 3 },
            { TEXT("OracleSash"), TEXT("Oracle Sash"), ERogueSlot::Belt, ERogueWeapon::Spear, 0, ERogueAffix::Stamina, 10, 1, ERogueAffix::Cooldown, 2 },
            { TEXT("HuntersBelt"), TEXT("Hunter's Belt"), ERogueSlot::Belt, ERogueWeapon::Spear, 0, ERogueAffix::Stamina, 6, 1, ERogueAffix::MoveSpeed, 3 },
            { TEXT("BronzeGauntlets"), TEXT("Bronze Gauntlets"), ERogueSlot::Gloves, ERogueWeapon::Spear, 0, ERogueAffix::AttackSpeed, 4, .2f, ERogueAffix::Strength, 3 },
            { TEXT("OracleWraps"), TEXT("Oracle Wraps"), ERogueSlot::Gloves, ERogueWeapon::Spear, 0, ERogueAffix::SummonDamage, 6, .5f, ERogueAffix::Cooldown, 2 },
            { TEXT("ArchersGloves"), TEXT("Archer's Gloves"), ERogueSlot::Gloves, ERogueWeapon::Spear, 0, ERogueAffix::CritDamage, 6, .4f, ERogueAffix::CritChance, 2 },
            { TEXT("SignetOfValor"), TEXT("Signet of Valor"), ERogueSlot::Ring, ERogueWeapon::Spear, 0, ERogueAffix::Strength, 3, .3f, ERogueAffix::MaxHealth, 5 },
            { TEXT("MoonstoneRing"), TEXT("Moonstone Ring"), ERogueSlot::Ring, ERogueWeapon::Spear, 0, ERogueAffix::ChainDamageRetention, 2, .1f, ERogueAffix::Stamina, 5 },
            { TEXT("SerpentCoilRing"), TEXT("Serpent Coil Ring"), ERogueSlot::Ring, ERogueWeapon::Spear, 0, ERogueAffix::Stamina, 5, .5f, ERogueAffix::CritChance, 2 },
            { TEXT("ObsidianBand"), TEXT("Obsidian Band"), ERogueSlot::Ring, ERogueWeapon::Spear, 0, ERogueAffix::CritDamage, 5, .4f, ERogueAffix::Strength, 2 },
            { TEXT("LaurelLoop"), TEXT("Laurel Loop"), ERogueSlot::Ring, ERogueWeapon::Spear, 0, ERogueAffix::Cooldown, 2, .1f, ERogueAffix::MaxHealth, 8 },
            { TEXT("SpiritSeal"), TEXT("Spirit Seal"), ERogueSlot::Ring, ERogueWeapon::Spear, 0, ERogueAffix::SummonHealth, 8, .5f, ERogueAffix::SummonDamage, 4 },
            { TEXT("ExilesSword"), TEXT("Exile's Sword"), ERogueSlot::Weapon, ERogueWeapon::Sword, 1.1f, ERogueAffix::Strength, 4, 0, ERogueAffix::CritChance, 0 },
            { TEXT("RiversteelSword"), TEXT("Riversteel Sword"), ERogueSlot::Weapon, ERogueWeapon::Sword, .8f, ERogueAffix::AttackSpeed, 8, 0, ERogueAffix::Strength, 0 },
            { TEXT("CorinthianHelm"), TEXT("Corinthian Helm"), ERogueSlot::Head, ERogueWeapon::Spear, 0, ERogueAffix::MaxHealth, 8, 1, ERogueAffix::PhysicalDamage, 4 },
            { TEXT("OracleHood"), TEXT("Oracle's Hood"), ERogueSlot::Head, ERogueWeapon::Spear, 0, ERogueAffix::MagicDamage, 4, .3f, ERogueAffix::Cooldown, 2 },
            { TEXT("LaurelCirclet"), TEXT("Laurel Circlet"), ERogueSlot::Head, ERogueWeapon::Spear, 0, ERogueAffix::IceDamage, 4, .3f, ERogueAffix::Stamina, 8 },
            { TEXT("WolfguardHelm"), TEXT("Wolfguard Helm"), ERogueSlot::Head, ERogueWeapon::Spear, 0, ERogueAffix::EarthDamage, 4, .3f, ERogueAffix::MaxHealth, 8 }
        };
        return Bases;
    }

    const FItemBase* FindBase(FName Id)
    {
        return ItemBases().FindByPredicate([Id](const FItemBase& Base) { return Base.Id == Id; });
    }

    bool IsCompatible(ERogueSlot Slot, ERogueAffix Type)
    {
        if(Type>=ERogueAffix::PhysicalDamage&&Type<=ERogueAffix::EarthDamage)
            return Slot==ERogueSlot::Weapon||Slot==ERogueSlot::Head||Slot==ERogueSlot::Amulet||Slot==ERogueSlot::Ring;
        if(Type==ERogueAffix::PrimaryAttackRange) return Slot==ERogueSlot::Weapon || Slot==ERogueSlot::Amulet || Slot==ERogueSlot::Ring || Slot==ERogueSlot::Gloves;
        const bool bChain = Type == ERogueAffix::ChainCount || Type == ERogueAffix::ChainRange || Type == ERogueAffix::ChainDamageRetention;
        const bool bSummon = Type >= ERogueAffix::SummonDamage && Type <= ERogueAffix::SummonHealth;
        if ((Slot == ERogueSlot::Weapon || Slot == ERogueSlot::Amulet || Slot == ERogueSlot::Ring) && (bChain || bSummon)) { return true; }
        if (Slot == ERogueSlot::Armor && (Type == ERogueAffix::SummonHealth || Type == ERogueAffix::SummonCapacity)) { return true; }
        if (Slot == ERogueSlot::Boots && Type == ERogueAffix::SummonDuration) { return true; }
        switch (Slot)
        {
        case ERogueSlot::Weapon:
            return Type == ERogueAffix::Strength || Type == ERogueAffix::AttackSpeed ||
                Type == ERogueAffix::CritChance || Type == ERogueAffix::CritDamage ||
                Type == ERogueAffix::ExtraProjectiles || Type == ERogueAffix::Pierce || Type == ERogueAffix::Area;
        case ERogueSlot::Head:
            return Type==ERogueAffix::MaxHealth||Type==ERogueAffix::Stamina||Type==ERogueAffix::Cooldown||Type==ERogueAffix::CritChance||Type==ERogueAffix::SummonHealth;
        case ERogueSlot::Armor:
            return Type == ERogueAffix::Strength || Type == ERogueAffix::Stamina || Type == ERogueAffix::MaxHealth;
        case ERogueSlot::Boots:
            return Type == ERogueAffix::Stamina || Type == ERogueAffix::MaxHealth ||
                Type == ERogueAffix::MoveSpeed || Type == ERogueAffix::Cooldown;
        case ERogueSlot::Amulet:
        case ERogueSlot::Ring:
            return Type == ERogueAffix::Strength || Type == ERogueAffix::Stamina || Type == ERogueAffix::MaxHealth ||
                Type == ERogueAffix::CritChance || Type == ERogueAffix::CritDamage ||
                Type == ERogueAffix::Area || Type == ERogueAffix::Cooldown;
        case ERogueSlot::Belt:
            return Type == ERogueAffix::Strength || Type == ERogueAffix::Stamina || Type == ERogueAffix::MaxHealth ||
                Type == ERogueAffix::Cooldown || Type == ERogueAffix::SummonHealth;
        case ERogueSlot::Gloves:
            return Type == ERogueAffix::Strength || Type == ERogueAffix::AttackSpeed || Type == ERogueAffix::CritChance ||
                Type == ERogueAffix::CritDamage || Type == ERogueAffix::Pierce || Type == ERogueAffix::SummonDamage || Type == ERogueAffix::SummonAttackSpeed;
        }
        return false;
    }

    FIntPoint RollRange(ERogueAffix Type, int32 Level)
    {
        if(Type>=ERogueAffix::PhysicalDamage&&Type<=ERogueAffix::EarthDamage) return FIntPoint(4,8+Level/2);
        switch (Type)
        {
        case ERogueAffix::Strength: return FIntPoint(2 + Level, 5 + 2 * Level);
        case ERogueAffix::Stamina: return FIntPoint(10 + 2 * Level, 20 + 3 * Level);
        case ERogueAffix::MaxHealth: return FIntPoint(10 + 2 * Level, 25 + 4 * Level);
        case ERogueAffix::AttackSpeed: return FIntPoint(5, 10 + Level);
        case ERogueAffix::MoveSpeed: return FIntPoint(3, 6 + Level / 2);
        case ERogueAffix::CritChance: return FIntPoint(2, 4 + Level / 3);
        case ERogueAffix::CritDamage: return FIntPoint(5, 10 + Level);
        case ERogueAffix::ExtraProjectiles: return FIntPoint(1, 1);
        case ERogueAffix::Pierce: return FIntPoint(1, 1);
        case ERogueAffix::Area: return FIntPoint(5, 10 + Level);
        case ERogueAffix::Cooldown: return FIntPoint(3, 5 + Level / 3);
        case ERogueAffix::ChainCount: return FIntPoint(1, 1);
        case ERogueAffix::ChainRange: return FIntPoint(8, 12 + Level);
        case ERogueAffix::ChainDamageRetention: return FIntPoint(2, 4 + Level / 3);
        case ERogueAffix::SummonDamage: return FIntPoint(8, 14 + Level);
        case ERogueAffix::SummonAttackSpeed: return FIntPoint(5, 8 + Level);
        case ERogueAffix::SummonCapacity: return FIntPoint(1, 1);
        case ERogueAffix::SummonDuration: return FIntPoint(10, 15 + Level);
        case ERogueAffix::SummonHealth: return FIntPoint(10, 20 + 2 * Level);
        case ERogueAffix::PrimaryAttackRange: return FIntPoint(10, 15 + Level / 2);
        }
        return FIntPoint(0, 0);
    }

    int32 EquivalentRerollValue(const FRogueItem& Item, const FRogueAffixRoll& Old, ERogueAffix CandidateType)
    {
        if (CandidateType == Old.Type) return FMath::RoundToInt(Old.Value);
        if (Item.Slot != ERogueSlot::Weapon || (Item.WeaponType != ERogueWeapon::Spear && Item.WeaponType != ERogueWeapon::Sword)) return INDEX_NONE;
        const FRogueAffixRoll Before = URogueProgression::ResolveAffixForWeapon(Old, Item.WeaponType);
        const FRogueAffixRoll Unit = URogueProgression::ResolveAffixForWeapon({CandidateType, 1.f}, Item.WeaponType);
        if (Before.Type != Unit.Type || FMath::IsNearlyZero(Unit.Value)) return INDEX_NONE;
        const float Equivalent = Before.Value / Unit.Value;
        const int32 Value = FMath::RoundToInt(Equivalent);
        return FMath::IsNearlyEqual(Equivalent, float(Value)) ? Value : INDEX_NONE;
    }

    void RollAffixes(FRogueItem& Item, FRandomStream& Random)
    {
        TArray<ERogueAffix> Pool;
        for (int32 Index = 0; Index < AffixCount; ++Index)
        {
            const ERogueAffix Type = static_cast<ERogueAffix>(Index);
            const bool bDeadMeleeRoll=Item.Slot==ERogueSlot::Weapon && (Item.WeaponType==ERogueWeapon::Spear||Item.WeaponType==ERogueWeapon::Sword) && Type==ERogueAffix::ChainRange;
            if (!bDeadMeleeRoll && IsCompatible(Item.Slot, Type) && (Type != ERogueAffix::ExtraProjectiles || Item.Rarity >= ERogueRarity::Rare)) { Pool.Add(Type); }
        }
        for (int32 Index = 0; Index < AffixLimit(Item.Rarity) && !Pool.IsEmpty(); ++Index)
        {
            int32 Weight = 0; for (ERogueAffix Type : Pool) { Weight += Type == ERogueAffix::ExtraProjectiles ? 1 : 10; }
            int32 Roll = Random.RandRange(1, Weight), Chosen = 0;
            for (; Chosen < Pool.Num() - 1; ++Chosen)
            {
                Roll -= Pool[Chosen] == ERogueAffix::ExtraProjectiles ? 1 : 10;
                if (Roll <= 0) { break; }
            }
            FRogueAffixRoll Affix; Affix.Type = Pool[Chosen];
            const FIntPoint Range = RollRange(Affix.Type, Item.ItemLevel);
            Affix.Value = static_cast<float>(Random.RandRange(Range.X, Range.Y));
            Item.Affixes.Add(Affix); Pool.RemoveAt(Chosen);
        }
    }

    bool IsValidItem(const FRogueItem& Item)
    {
        if (!Item.Id.IsValid() || Item.Name.IsEmpty() || Item.Name.Len() > 128 ||
            !IsValidSlot(Item.Slot) || !IsValidRarity(Item.Rarity) ||
            Item.ItemLevel < 1 || Item.ItemLevel > MaximumItemLevel || Item.Affixes.Num() != AffixLimit(Item.Rarity))
        {
            return false;
        }
        if (static_cast<uint8>(Item.WeaponType) > static_cast<uint8>(ERogueWeapon::Sword)) { return false; }
        if(Item.BaseId.IsNone()&&Item.Slot>=ERogueSlot::Belt) { return false; }
        if (!Item.BaseId.IsNone())
        {
            const FItemBase* Base = FindBase(Item.BaseId);
            if (!Base || Base->Slot != Item.Slot || Base->Weapon != Item.WeaponType) { return false; }
        }
        if (Item.Rarity >= ERogueRarity::Unique)
        {
            const auto* Named = URogueProgression::GetNamedEquipment().FindByPredicate([&](const FRogueNamedWeaponDefinition& D) { return D.Id == Item.NamedId; });
            if (!Named || Named->BaseId != Item.BaseId || Named->Rarity != Item.Rarity ||
                Named->SpecialEffectId != Item.SpecialEffectId || Item.Name != Named->Name) { return false; }
        }
        else if (!Item.NamedId.IsNone() || !Item.SpecialEffectId.IsNone()) { return false; }
        if (Item.RerollCount < 0 || (Item.RerollCount == 0 && Item.RerollSlot != INDEX_NONE) ||
            (Item.RerollCount > 0 && !Item.Affixes.IsValidIndex(Item.RerollSlot))) { return false; }
        TSet<ERogueAffix> Seen;
        for (const FRogueAffixRoll& Roll : Item.Affixes)
        {
            if (static_cast<uint8>(Roll.Type) >= AffixCount || !IsCompatible(Item.Slot, Roll.Type) ||
                Seen.Contains(Roll.Type) || !FMath::IsFinite(Roll.Value))
            {
                return false;
            }
            const FIntPoint Range = RollRange(Roll.Type, Item.ItemLevel);
            if (Roll.Value < Range.X || Roll.Value > Range.Y || !FMath::IsNearlyEqual(Roll.Value, FMath::RoundToFloat(Roll.Value)) ||
                (Roll.Type == ERogueAffix::ExtraProjectiles && Item.Rarity < ERogueRarity::Rare))
            {
                return false;
            }
            Seen.Add(Roll.Type);
        }
        return true;
    }

    bool IsEmptyPending(const FRoguePendingReroll& Pending)
    {
        return !Pending.TransactionId.IsValid() && !Pending.ItemId.IsValid() && Pending.AffixIndex == INDEX_NONE &&
            Pending.OldRoll.Type == ERogueAffix::Strength && Pending.OldRoll.Value == 0 &&
            Pending.NewRoll.Type == ERogueAffix::Strength && Pending.NewRoll.Value == 0 && Pending.PaidCost == 0;
    }

    bool IsValidPending(const FRogueCharacterSaveData& Data,const TArray<FRogueItem>& Inventory)
    {
        const auto& P = Data.PendingReroll;
        if (!P.TransactionId.IsValid()) { return IsEmptyPending(P); }
        const FRogueItem* Item = Inventory.FindByPredicate([&](const FRogueItem& I) { return I.Id == P.ItemId; });
        if (!Item || !Item->Affixes.IsValidIndex(P.AffixIndex) || Item->RerollSlot != P.AffixIndex || Item->RerollCount < 1 ||
            P.PaidCost != RerollPrice(*Item, Item->RerollCount - 1)) { return false; }
        const FRogueAffixRoll& Old = Item->Affixes[P.AffixIndex];
        if (Old.Type != P.OldRoll.Type || Old.Value != P.OldRoll.Value ||
            (Old.Type == P.NewRoll.Type && Old.Value == P.NewRoll.Value)) { return false; }
        FRogueItem Proposed = *Item; Proposed.Affixes[P.AffixIndex] = P.NewRoll;
        return IsValidItem(Proposed);
    }

    bool IsValidLoadout(const TArray<FRogueItem>& Inventory, const TArray<FGuid>& Equipped)
    {
        if (Equipped.Num() != SlotCount) { return false; }
        TMap<FGuid, ERogueSlot> Items;
        for (const FRogueItem& Item : Inventory)
        {
            if (!IsValidItem(Item) || Items.Contains(Item.Id)) { return false; }
            Items.Add(Item.Id, Item.Slot);
        }
        TSet<FGuid> Worn;
        for (int32 Index = 0; Index < SlotCount; ++Index)
        {
            const FGuid& Id = Equipped[Index];
            if (Id.IsValid())
            {
                const ERogueSlot* Slot = Items.Find(Id);
                if (!Slot || *Slot != URogueProgression::EquipmentSlotCategory(Index) || Worn.Contains(Id)) { return false; }
                Worn.Add(Id);
            }
        }
        return true;
    }

    bool IsValidRewardLedger(const TArray<FGuid>& RewardedRuns)
    {
        TSet<FGuid> Runs;
        for (const FGuid& Run : RewardedRuns)
        {
            if (!Run.IsValid() || Runs.Contains(Run)) { return false; }
            Runs.Add(Run);
        }
        return true;
    }

    bool IsValidUpgrades(const TArray<FRogueSanctuaryUpgradeRank>& Ranks, bool bDifficulty)
    {
        TSet<FName> Seen;
        for (const auto& Rank : Ranks)
        {
            const auto* Definition = bDifficulty ? RogueSanctuaryUpgrades::FindDifficulty(Rank.UpgradeId) : RogueSanctuaryUpgrades::FindBlessing(Rank.UpgradeId);
            if (!Definition || Seen.Contains(Rank.UpgradeId) || Rank.Rank < 1 || Rank.Rank > Definition->RankCosts.Num() ||
                Rank.SelectedRank < 0 || Rank.SelectedRank > Rank.Rank || (!bDifficulty && Rank.SelectedRank != 0)) return false;
            if(bDifficulty)
            {
                if(Rank.SelectedRank!=Rank.Rank||Rank.PaidCosts.Num()!=Rank.Rank) return false;
                int64 Investment=0;
                for(int32 Paid:Rank.PaidCosts)
                {
                    if(Paid<0||Paid>MaximumObols) return false;
                    Investment+=Paid;
                    if(Investment>MaximumObols) return false;
                }
            }
            else if(!Rank.PaidCosts.IsEmpty()) return false;
            Seen.Add(Rank.UpgradeId);
        }
        return true;
    }

    bool MigrateDifficultyPurchases(FRogueAccountSaveData& Account)
    {
        TSet<FName> Seen;
        TArray<FRogueSanctuaryUpgradeRank> Retained;
        int64 RefundedBalance=Account.Obols;
        if(RefundedBalance<0||RefundedBalance>MaximumObols) return false;
        for(const auto& Old:Account.DifficultyUpgrades)
        {
            const auto* Prices=RogueSanctuaryUpgrades::VersionSevenDifficultyPrices(Old.UpgradeId);
            if(!Prices||Seen.Contains(Old.UpgradeId)||Old.Rank<1||Old.Rank>Prices->Num()||
                Old.SelectedRank<0||Old.SelectedRank>Old.Rank||!Old.PaidCosts.IsEmpty()) return false;
            Seen.Add(Old.UpgradeId);
            FRogueSanctuaryUpgradeRank New;
            New.UpgradeId=Old.UpgradeId; New.Rank=New.SelectedRank=Old.SelectedRank;
            for(int32 Index=0;Index<Old.Rank;++Index)
            {
                if(Index<New.Rank) New.PaidCosts.Add((*Prices)[Index]);
                else RefundedBalance+=(*Prices)[Index];
            }
            if(RefundedBalance>MaximumObols) return false;
            if(New.Rank>0) Retained.Add(MoveTemp(New));
        }
        Account.Obols=static_cast<int32>(RefundedBalance);
        Account.DifficultyUpgrades=MoveTemp(Retained);
        return true;
    }

    bool MigrateLegacyTalents(URogueSaveGame& Data)
    {
        int64 Refund=Data.Account.Obols;
        if(Refund<0||Refund>MaximumObols) return false;
        const auto& Ids=RogueLegacyTalents::Ids();
        for(const auto& Character:Data.Characters)
        {
            // These are historical v5-v8 validation rules, not limits on new builds.
            if(Character.TalentPurchases.Num()>30||Character.CharacterExperience!=0) return false;
            TSet<int32> Owned, Oaths;
            int32 Keystones=0;
            for(const auto& Purchase:Character.TalentPurchases)
            {
                const int32 Index=Ids.IndexOfByKey(Purchase.TalentId);
                if(Index==INDEX_NONE||RogueLegacyTalents::CharacterForIndex(Index)!=Character.CharacterId||
                    Owned.Contains(Index)||Purchase.Rank!=1||Purchase.RulesRevision!=0||Purchase.PaidCost<0||Purchase.PaidCost>MaximumObols) return false;
                if(Index%20>=18)
                {
                    const int32 Oath=Index/20;
                    if(++Keystones>2||Oaths.Contains(Oath)) return false;
                    Oaths.Add(Oath);
                }
                Owned.Add(Index); Refund+=Purchase.PaidCost;
                if(Refund>MaximumObols) return false; // Preserve the original rather than silently lose a refund.
            }
            TSet<int32> Connected;
            bool Advanced;
            do
            {
                Advanced=false;
                for(int32 Index:Owned)
                {
                    const auto Parents=RogueLegacyTalents::Parents(Index);
                    if(!Connected.Contains(Index)&&(Parents.IsEmpty()||Parents.ContainsByPredicate([&](int32 Parent){return Connected.Contains(Parent);})))
                    { Connected.Add(Index); Advanced=true; }
                }
            } while(Advanced);
            if(Connected.Num()!=Owned.Num()) return false;
        }
        Data.Account.Obols=static_cast<int32>(Refund);
        for(auto& Character:Data.Characters) { Character.TalentPurchases.Reset(); Character.CharacterExperience=0; }
        return true;
    }

    int64 VersionTwelveCharacterExperienceForLevel(int32 Level)
    {
        const int64 Steps=Level-1;
        return 100*Steps+25*Steps*(Steps-1)/2;
    }

    bool MigrateCharacterExperience(URogueSaveGame& Data)
    {
        // v9-v12 stored XP on the original curve. Keep levels, talent points and
        // proportional progress; reject invalid old totals before rescaling them.
        const int32 Limit=URogueProgression::GetCharacterLevelLimit();
        const int64 OldCap=VersionTwelveCharacterExperienceForLevel(Limit);
        for(auto& Character:Data.Characters)
        {
            const int64 OldXP=Character.CharacterExperience;
            if(OldXP<0||OldXP>OldCap) return false;
            int32 Level=1;
            while(Level<Limit&&OldXP>=VersionTwelveCharacterExperienceForLevel(Level+1)) ++Level;
            const int64 NewFloor=URogueProgression::GetExperienceForCharacterLevel(Level);
            if(Level==Limit) { Character.CharacterExperience=NewFloor; continue; }
            const int64 OldFloor=VersionTwelveCharacterExperienceForLevel(Level);
            const int64 OldWidth=VersionTwelveCharacterExperienceForLevel(Level+1)-OldFloor;
            const int64 NewWidth=URogueProgression::GetExperienceForCharacterLevel(Level+1)-NewFloor;
            Character.CharacterExperience=NewFloor+(OldXP-OldFloor)*NewWidth/OldWidth;
        }
        return true;
    }

    bool IsValidCharacterProfile(const FRogueCharacterSaveData& Data,const TArray<FRogueItem>* SharedInventory=nullptr)
    {
        const auto& Inventory=SharedInventory?*SharedInventory:Data.Inventory;
        const URogueCharacterDefinition* Definition = URogueCharacterConfiguration::FindDefinition(Data.CharacterId);
        if (!Definition || Data.CharacterExperience<0||Data.CharacterExperience>URogueProgression::GetExperienceForCharacterLevel(50)||
            !IsValidLoadout(Inventory, Data.Equipped) || !IsValidPending(Data,Inventory) || !IsValidUpgrades(Data.BlessingUpgrades, false)) { return false; }
        const FRogueItem* Weapon = Inventory.FindByPredicate([&](const FRogueItem& I) { return I.Id == Data.Equipped[0]; });
        if (!Weapon || Weapon->WeaponType != Definition->PrimaryWeapon) { return false; }
        TSet<FName> Owned, Oaths;
        int32 Spent=0;
        const auto& Talents = URogueProgression::GetTalents();
        for (const FRogueTalentPurchase& Purchase : Data.TalentPurchases)
        {
            const int32 Index = URogueProgression::FindTalentIndex(Purchase.TalentId);
            if (Index == INDEX_NONE || Talents[Index].CharacterId != Data.CharacterId || Owned.Contains(Purchase.TalentId) ||
                Purchase.PaidCost!=0||Purchase.Rank<1||Purchase.Rank>Talents[Index].MaxRank||
                Purchase.RulesRevision<0||Purchase.RulesRevision>URogueProgression::CurrentTalentRulesRevision) { return false; }
            Spent+=Purchase.Rank;
            if(Spent>URogueProgression::CharacterLevelFromExperience(Data.CharacterExperience)) return false;
            Owned.Add(Purchase.TalentId);
            const FName Group = Talents[Index].ExclusiveGroup;
            if (!Group.IsNone() && Oaths.Contains(Group)) { return false; }
            if (!Group.IsNone()) { Oaths.Add(Group); }
        }
        // Historical v9 allocations keep their earned ranks through the layout revision.
        // Current-rule receipts require earlier-tier points and every arrow source at max rank.
        TSet<FName> Connected;
        for(const auto& Purchase:Data.TalentPurchases)
            if(Purchase.RulesRevision==0) Connected.Add(Purchase.TalentId);
        bool Advanced;
        do
        {
            Advanced=false;
            for(const auto& Purchase:Data.TalentPurchases)
            {
                if(Connected.Contains(Purchase.TalentId)) continue;
                const auto& Talent=Talents[URogueProgression::FindTalentIndex(Purchase.TalentId)];
                int32 EarlierPoints=0;
                for(const auto& Other:Data.TalentPurchases)
                {
                    const auto& Prior=Talents[URogueProgression::FindTalentIndex(Other.TalentId)];
                    if(Connected.Contains(Other.TalentId)&&Prior.Tier<Talent.Tier) EarlierPoints+=Other.Rank;
                }
                const bool SourcesComplete=!Talent.PrerequisiteIds.ContainsByPredicate([&](FName Parent)
                {
                    const int32 ParentIndex=URogueProgression::FindTalentIndex(Parent);
                    const auto* Source=Data.TalentPurchases.FindByPredicate([&](const auto& P){return P.TalentId==Parent;});
                    return ParentIndex==INDEX_NONE||!Source||!Connected.Contains(Parent)||Source->Rank<Talents[ParentIndex].MaxRank;
                });
                if(SourcesComplete&&EarlierPoints>=Talent.RequiredPointsSpent) { Connected.Add(Purchase.TalentId); Advanced=true; }
            }
        } while(Advanced);
        return Connected.Num()==Owned.Num();
    }

    bool MigrateSharedInventory(URogueSaveGame& Data)
    {
        // v5-v9 forbade duplicate GUIDs across characters. Validate that original
        // ownership before moving exact item records; never silently choose one
        // conflicting record or mint replacement IDs during migration.
        if(!Data.Account.Inventory.IsEmpty()) return false;
        TSet<FGuid> Seen;
        for(const auto& Character:Data.Characters)
        {
            if(!IsValidCharacterProfile(Character)) return false;
            for(const auto& Item:Character.Inventory)
            {
                if(Seen.Contains(Item.Id)) return false;
                Seen.Add(Item.Id);Data.Account.Inventory.Add(Item);
            }
        }
        for(auto& Character:Data.Characters) Character.Inventory.Reset();
        Data.Version=URogueSaveGame::CurrentVersion;
        return true;
    }

    bool IsValidProfile(const URogueSaveGame& Data)
    {
        if ((Data.Version != URogueSaveGame::CurrentVersion) || Data.ActiveCharacterId.IsNone() || Data.Characters.IsEmpty() ||
            Data.Account.Obols < 0 || Data.Account.Obols > MaximumObols || !IsValidRewardLedger(Data.Account.RewardedRuns) ||
            !IsValidUpgrades(Data.Account.DifficultyUpgrades, true)||!RogueQuests::IsValidState(Data.Quests)||!RogueDealer::IsValidStock(Data.DealerStock)) { return false; }
        for(const auto& Offer:Data.DealerStock.Offers)if(!IsValidItem(Offer.Item))return false;
        TSet<FName> Characters;
        TSet<FGuid> PendingTransactions;
        TSet<FGuid> PendingItems;
        for (const FRogueCharacterSaveData& Character : Data.Characters)
        {
            if (!Character.Inventory.IsEmpty()||!IsValidCharacterProfile(Character,&Data.Account.Inventory) || Characters.Contains(Character.CharacterId)) { return false; }
            Characters.Add(Character.CharacterId);
            if (Character.PendingReroll.TransactionId.IsValid())
            {
                if (PendingTransactions.Contains(Character.PendingReroll.TransactionId)||PendingItems.Contains(Character.PendingReroll.ItemId)) { return false; }
                PendingTransactions.Add(Character.PendingReroll.TransactionId);
                PendingItems.Add(Character.PendingReroll.ItemId);
            }
        }
        return Characters.Contains(Data.ActiveCharacterId) && URogueCharacterConfiguration::FindDefinition(Data.ActiveCharacterId) != nullptr;
    }

    float BaseBonus(const FRogueItem& Item)
    {
        const int32 Level = FMath::Clamp(Item.ItemLevel, 1, MaximumItemLevel);
        switch (Item.Slot)
        {
        case ERogueSlot::Weapon: return 2.f * Level;
        case ERogueSlot::Armor: return 10.f + 3.f * Level;
        case ERogueSlot::Boots: return 3.f + Level;
        case ERogueSlot::Amulet: return 5.f + Level;
        }
        return 0.f;
    }

    FString AffixDescription(ERogueAffix Type, float Value, ERogueWeapon ViewedWeapon = ERogueWeapon::Bow)
    {
        const FRogueAffixRoll Effective = URogueProgression::ResolveAffixForWeapon({Type, Value}, ViewedWeapon);
        Type = Effective.Type; Value = Effective.Value;
        const bool bPercentage=Type!=ERogueAffix::Stamina&&Type!=ERogueAffix::MaxHealth&&Type!=ERogueAffix::Pierce&&
            Type!=ERogueAffix::ChainCount&&Type!=ERogueAffix::SummonCapacity;
        const FString Amount = bPercentage?RogueNumberFormatting::Whole(Value):
            FMath::IsNearlyEqual(Value,FMath::RoundToFloat(Value),.001f)?FString::Printf(TEXT("%.0f"),Value):FString::Printf(TEXT("%.1f"),Value);
        const FString SignedAmount = bPercentage?RogueNumberFormatting::SignedWhole(Value):Value>=0.f?TEXT("+")+Amount:Amount;
        const FString RecoveryAmount = RogueNumberFormatting::SignedWhole(-Value);
        const bool bSingular = FMath::IsNearlyEqual(FMath::Abs(Value), 1.f, .001f);
        const TCHAR* Plural = bSingular ? TEXT("") : TEXT("s");
        if(Type>=ERogueAffix::PhysicalDamage&&Type<=ERogueAffix::EarthDamage)
            return FString::Printf(TEXT("%s %s%%"),*URogueProgression::AffixName(Type,ViewedWeapon),*SignedAmount);
        if (Type == ERogueAffix::ExtraProjectiles)
        {
            const float EchoPoints = Value * 5.f;
            const FString EchoAmount = RogueNumberFormatting::SignedWhole(EchoPoints);
            return FString::Printf(TEXT("Basic attacks and Powers Echo once. Echo damage %s percentage points"), *EchoAmount);
        }
        switch (Type)
        {
        case ERogueAffix::Strength: return FString::Printf(TEXT("Basic attack damage %s%%"), *SignedAmount);
        case ERogueAffix::Stamina: return FString::Printf(TEXT("%s Stamina (%s dodge recharge)"), *SignedAmount, Value < 0.f ? TEXT("slower") : TEXT("faster"));
        case ERogueAffix::MaxHealth: return FString::Printf(TEXT("%s maximum health"), *SignedAmount);
        case ERogueAffix::AttackSpeed: return FString::Printf(TEXT("Attack speed bonus %s%% (diminishing returns above +20%%; no gameplay maximum)"), *SignedAmount);
        case ERogueAffix::MoveSpeed: return FString::Printf(TEXT("Movement speed %s%%"), *SignedAmount);
        case ERogueAffix::CritChance: return FString::Printf(TEXT("Critical hit chance %s%%"), *SignedAmount);
        case ERogueAffix::CritDamage: return FString::Printf(TEXT("Critical hit damage %s%%"), *SignedAmount);
        case ERogueAffix::Pierce: return FString::Printf(TEXT("%s %s pierced per projectile"), *SignedAmount, bSingular ? TEXT("enemy") : TEXT("enemies"));
        case ERogueAffix::Area: return FString::Printf(TEXT("Attack and spell radius %s%%"), *SignedAmount);
        case ERogueAffix::Cooldown: return FString::Printf(TEXT("Power cooldown and dodge recharge %s%%"), *RecoveryAmount);
        case ERogueAffix::ChainCount: return FString::Printf(TEXT("%s chain jump%s per projectile"), *SignedAmount, Plural);
        case ERogueAffix::ChainRange: return FString::Printf(TEXT("Chain jump distance %s%%"), *SignedAmount);
        case ERogueAffix::ChainDamageRetention: return FString::Printf(TEXT("Damage kept per chain %s%% (75%% maximum)"), *SignedAmount);
        case ERogueAffix::SummonDamage: return FString::Printf(TEXT("Summon damage %s%%"), *SignedAmount);
        case ERogueAffix::SummonAttackSpeed: return FString::Printf(TEXT("Summon attack speed %s%%"), *SignedAmount);
        case ERogueAffix::SummonCapacity: return FString::Printf(TEXT("Maintain %s Bound Shade%s"), *Amount, bSingular ? TEXT("") : TEXT("s"));
        case ERogueAffix::SummonDuration: return FString::Printf(TEXT("Summon lifetime %s%%"), *SignedAmount);
        case ERogueAffix::SummonHealth: return FString::Printf(TEXT("Summon health %s%%"), *SignedAmount);
        case ERogueAffix::PrimaryAttackRange: return FString::Printf(TEXT("Basic attack range %s%%"), *SignedAmount);
        }
        return TEXT("Unknown modifier");
    }


}

void URogueProgression::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ResetProfile();
    const FString CommandLine(FCommandLine::Get());
    const bool bIsTest = IsRunningCommandlet() || FApp::IsUnattended() ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueArtPreview")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueArtPreviewAudit")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueEnvironmentAudit")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueSanctuaryAudit")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueDunesVisualAudit")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueDunesLateAudit")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueCausewayPressureAudit")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RogueShieldPincerVisualAudit")) ||
        CommandLine.Contains(TEXT("Automation"), ESearchCase::IgnoreCase) ||
        CommandLine.Contains(TEXT("RogueSmoke"), ESearchCase::IgnoreCase);
    if (!bIsTest)
    {
        SaveSlot = TEXT("ProjectRogue_Profile_02");
        LastSaveSucceeded = LoadProfile();
    }
}

void URogueProgression::ResetProfile()
{
    Obols = 0;
    DifficultyUpgrades.Reset();
    BlessingUpgrades.Reset();
    QuestState=FRogueQuestSaveData();QuestState.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    RogueQuests::InitializeBoards(QuestState);DealerStock=FRogueDealerStock();
    RewardedRuns.Reset();
    CharacterProfiles.Reset();
    PreviewProfiles.Reset();
    const URogueCharacterDefinition* Definition = URogueCharacterConfiguration::GetDefaultDefinition();
    FRogueCharacterSaveData First = CreateCharacterProfile(*Definition);
    if (First.CharacterId.IsNone())
    {
        Definition = GetDefault<URogueCharacterDefinition>();
        First = CreateCharacterProfile(*Definition);
    }
    CharacterDefinition = const_cast<URogueCharacterDefinition*>(Definition);
    Inventory=MoveTemp(First.Inventory);
    CharacterProfiles.Add(First);
    RestoreCharacter(First);
}

URogueProgression* URogueProgression::CreateTransientProfile(UObject* Outer)
{
    URogueProgression* Profile = NewObject<URogueProgression>(Outer ? Outer : GetTransientPackage());
    Profile->ResetProfile();
    return Profile;
}

const URogueCharacterDefinition* URogueProgression::GetCharacterDefinition() const
{
    return CharacterDefinition ? CharacterDefinition.Get() : URogueCharacterConfiguration::GetDefaultDefinition();
}

TArray<const URogueCharacterDefinition*> URogueProgression::GetAvailableCharacters()
{
    auto Definitions=URogueCharacterConfiguration::GetDefinitions();
    Definitions.RemoveAll([](const URogueCharacterDefinition* Definition){return !Definition||!Definition->bAvailableInCampfire;});
    return Definitions;
}

FRogueCharacterSaveData URogueProgression::CreateCharacterProfile(const URogueCharacterDefinition& Definition) const
{
    FRogueCharacterSaveData Data;
    if (!IsCharacterDefinitionUsable(Definition)) { return Data; }
    Data.CharacterId = Definition.CharacterId;
    Data.Equipped.Init(FGuid(), RogueProgression::SlotCount);
    for (const FRogueStartingEquipment& Starting : Definition.StartingEquipment)
    {
        const auto* Base = RogueProgression::FindBase(Starting.BaseId);
        if (!Base) { return FRogueCharacterSaveData(); }
        FRogueItem Item;
        Item.Id = FGuid::NewGuid(); Item.Name = Starting.Name; Item.BaseId = Base->Id;
        Item.Slot = Base->Slot; Item.WeaponType = Base->Weapon;
        Data.Inventory.Add(Item);
        if (Starting.bEquip)
        {
            FGuid& EquippedId = Data.Equipped[static_cast<int32>(Item.Slot)];
            if (EquippedId.IsValid()) { return FRogueCharacterSaveData(); }
            EquippedId = Item.Id;
        }
    }
    // A character definition must select an actual starting weapon, avoiding a hidden fallback loadout.
    if (!Data.Equipped[0].IsValid() || !RogueProgression::IsValidCharacterProfile(Data)) { return FRogueCharacterSaveData(); }
    return Data;
}

bool URogueProgression::IsCharacterDefinitionUsable(const URogueCharacterDefinition& Definition)
{
    if (!Definition.IsDefinitionValid()) { return false; }
    TSet<ERogueSlot> EquippedSlots;
    for (const FRogueStartingEquipment& Starting : Definition.StartingEquipment)
    {
        const auto* Base = RogueProgression::FindBase(Starting.BaseId);
        if (!Base || (Base->Slot == ERogueSlot::Weapon && Base->Weapon != Definition.PrimaryWeapon)) { return false; }
        if (Starting.bEquip)
        {
            if (EquippedSlots.Contains(Base->Slot)) { return false; }
            EquippedSlots.Add(Base->Slot);
        }
    }
    return EquippedSlots.Contains(ERogueSlot::Weapon);
}

void URogueProgression::RebuildTalentRanks()
{
    TalentRanks.Init(0, GetTalents().Num());
    for (const FRogueTalentPurchase& Purchase : TalentPurchases)
    {
        const int32 Index = FindTalentIndex(Purchase.TalentId);
        if (TalentRanks.IsValidIndex(Index) && GetTalents()[Index].CharacterId == ActiveCharacterId) { TalentRanks[Index] = Purchase.Rank; }
    }
}

void URogueProgression::RestoreCharacter(const FRogueCharacterSaveData& Data)
{
    ActiveCharacterId = Data.CharacterId;
    CharacterDefinition = const_cast<URogueCharacterDefinition*>(URogueCharacterConfiguration::FindDefinition(ActiveCharacterId));
    Equipped = Data.Equipped; TalentPurchases = Data.TalentPurchases;
    CharacterExperience=Data.CharacterExperience;
    PendingReroll = Data.PendingReroll;
    BlessingUpgrades = Data.BlessingUpgrades;
    RebuildTalentRanks();
}

void URogueProgression::StoreActiveCharacter()
{
    if(ActiveCharacterId.IsNone()) return;
    FRogueCharacterSaveData Data;
    Data.CharacterId = ActiveCharacterId; Data.Equipped = Equipped; Data.TalentPurchases = TalentPurchases;
    Data.CharacterExperience=CharacterExperience;
    Data.PendingReroll = PendingReroll;
    Data.BlessingUpgrades = BlessingUpgrades;
    if (FRogueCharacterSaveData* Existing = CharacterProfiles.FindByPredicate([this](const FRogueCharacterSaveData& Other)
        { return Other.CharacterId == ActiveCharacterId; })) { *Existing = MoveTemp(Data); }
    else { CharacterProfiles.Add(MoveTemp(Data)); }
}

bool URogueProgression::SelectCharacter(FName CharacterId)
{
    if (bSaveBlocked || !CanManageLoadout()) { return false; }
    const URogueCharacterDefinition* Definition = URogueCharacterConfiguration::FindDefinition(CharacterId);
    if (!Definition) { return false; }
    if (CharacterId == ActiveCharacterId) { return true; }
    if (HasAnyPendingReroll()) { return false; }
    const FRogueCharacterSaveData* Found = CharacterProfiles.FindByPredicate([CharacterId](const FRogueCharacterSaveData& Other)
        { return Other.CharacterId == CharacterId; });
    FRogueCharacterSaveData Next = Found ? *Found : CreateCharacterProfile(*Definition);
    TArray<FRogueItem> NextInventory=Inventory;
    NextInventory.Append(Next.Inventory);Next.Inventory.Reset();
    if (Next.CharacterId.IsNone() || !RogueProgression::IsValidCharacterProfile(Next,&NextInventory)) { return false; }
    StoreActiveCharacter();
    const auto PreviousProfiles = CharacterProfiles;
    const auto PreviousInventory=Inventory;
    const FName PreviousId = ActiveCharacterId;
    Inventory=MoveTemp(NextInventory);
    RestoreCharacter(Next);
    StoreActiveCharacter();
    if (Save()) { return true; }
    CharacterProfiles = PreviousProfiles;
    Inventory=PreviousInventory;
    if(const auto* Previous=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& D) { return D.CharacterId == PreviousId; })) RestoreCharacter(*Previous);
    return false;
}

bool URogueProgression::HasAnyPendingReroll() const
{
    if(HasPendingReroll()) return true;
    return CharacterProfiles.ContainsByPredicate([this](const FRogueCharacterSaveData& C)
    { return C.CharacterId!=ActiveCharacterId&&C.PendingReroll.TransactionId.IsValid(); });
}

URogueProgression* URogueProgression::CreateCharacterView(FName CharacterId)
{
    const auto* Definition=URogueCharacterConfiguration::FindDefinition(CharacterId);
    if(!Definition||!GetGameInstance()) return nullptr;
    // Refresh the active loadout in the detached snapshot too: salvage must see
    // items equipped by every character, including the currently played one.
    StoreActiveCharacter();
    FRogueCharacterSaveData Snapshot;
    if(CharacterId==ActiveCharacterId)
    {
        Snapshot.CharacterId=ActiveCharacterId; Snapshot.Equipped=Equipped;
        Snapshot.TalentPurchases=TalentPurchases; Snapshot.PendingReroll=PendingReroll;
        Snapshot.CharacterExperience=CharacterExperience;
        Snapshot.BlessingUpgrades=BlessingUpgrades;
    }
    else if(const auto* Existing=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==CharacterId;})) Snapshot=*Existing;
    else
    {
        auto* Preview=PreviewProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==CharacterId;});
        if(!Preview) { Preview=&PreviewProfiles.Add_GetRef(CreateCharacterProfile(*Definition)); }
        Snapshot=*Preview;
    }
    if(Snapshot.CharacterId.IsNone()) return nullptr;
    auto* View=NewObject<URogueProgression>(GetGameInstance());
    View->CharacterProfiles=CharacterProfiles; View->Obols=Obols; View->RewardedRuns=RewardedRuns;
    View->Inventory=Inventory;View->Inventory.Append(Snapshot.Inventory);Snapshot.Inventory.Reset();
    View->DifficultyUpgrades=DifficultyUpgrades;
    View->QuestState=QuestState;View->DealerStock=DealerStock;
    View->RestoreCharacter(Snapshot); View->bSaveBlocked=bSaveBlocked; View->LastSaveSucceeded=LastSaveSucceeded;
    return View;
}

bool URogueProgression::ApplyCharacterChange(FName CharacterId,TFunctionRef<bool(URogueProgression&)> Operation)
{
    if(bSaveBlocked||!CanManageLoadout()) return false;
    URogueProgression* Working=CreateCharacterView(CharacterId);
    if(!Working||!Operation(*Working)) return false;
    Working->StoreActiveCharacter();
    const auto* Changed=Working->CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==CharacterId;});
    if(!Changed||!RogueProgression::IsValidCharacterProfile(*Changed,&Working->Inventory)) return false;
    StoreActiveCharacter();
    const auto PreviousProfiles=CharacterProfiles; const auto PreviousInventory=Inventory; const int32 PreviousObols=Obols;
    if(auto* Existing=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==CharacterId;})) *Existing=*Changed;
    else CharacterProfiles.Add(*Changed);
    Obols=Working->Obols;
    Inventory=Working->Inventory;
    if(CharacterId==ActiveCharacterId) RestoreCharacter(*Changed);
    auto* Candidate=NewObject<URogueSaveGame>(); Candidate->Version=URogueSaveGame::CurrentVersion;
    Candidate->Characters=CharacterProfiles; Candidate->ActiveCharacterId=ActiveCharacterId;
    Candidate->Account.Obols=Obols; Candidate->Account.RewardedRuns=RewardedRuns.Array();
    Candidate->Account.Inventory=Inventory;
    Candidate->Account.DifficultyUpgrades=DifficultyUpgrades;
    Candidate->Quests=QuestState;Candidate->DealerStock=DealerStock;
    if(RogueProgression::IsValidProfile(*Candidate)&&Save()) return true;
    CharacterProfiles=PreviousProfiles; Inventory=PreviousInventory; Obols=PreviousObols;
    RestoreCharacter(*CharacterProfiles.FindByPredicate([this](const FRogueCharacterSaveData& C){return C.CharacterId==ActiveCharacterId;}));
    LastSaveSucceeded=false;
    return false;
}

bool URogueProgression::EquipCharacterItem(FName Character,const FGuid& Id,int32 Slot)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.EquipItem(P.FindItemIndex(Id),Slot);}); }
bool URogueProgression::UnequipCharacterSlot(FName Character,int32 Slot)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.UnequipSlot(Slot);}); }
bool URogueProgression::SetCharacterItemFavorite(FName Character,const FGuid& Id,bool Value)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.SetItemFavorite(P.FindItemIndex(Id),Value);}); }
bool URogueProgression::SetCharacterItemLocked(FName Character,const FGuid& Id,bool Value)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.SetItemLocked(P.FindItemIndex(Id),Value);}); }
bool URogueProgression::SalvageCharacterItem(FName Character,const FGuid& Id)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.SalvageItem(P.FindItemIndex(Id));}); }
bool URogueProgression::BeginCharacterReroll(FName Character,const FGuid& Id,int32 AffixIndex)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.BeginReroll(P.FindItemIndex(Id),AffixIndex);}); }
bool URogueProgression::ResolveCharacterReroll(FName Character,const FGuid& Id,bool Accept)
{ return ApplyCharacterChange(Character,[&](URogueProgression& P){return P.ResolveReroll(Id,Accept);}); }

bool URogueProgression::LoadProfile()
{
    if (SaveSlot.IsEmpty()) { return true; }
    // A fresh profile commits its chosen roots before the journal is first seen.
    if (!UGameplayStatics::DoesSaveGameExist(SaveSlot, 0)) { return Save(); }
    URogueSaveGame* Data = Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
    const int32 OriginalVersion=Data?Data->Version:0;
    const int32 OriginalBoardRevision=Data?Data->Quests.BoardRevision:0;
    const bool bBoardMigration=Data&&OriginalBoardRevision>=0&&OriginalBoardRevision<RogueQuests::CurrentBoardRevision;
    const bool bMigration=OriginalVersion>=5 && OriginalVersion<=URogueSaveGame::CurrentVersion &&
        (OriginalVersion<URogueSaveGame::CurrentVersion||bBoardMigration);
    if(OriginalVersion==5)
    {
        for(auto& Character:Data->Characters)
        {
            if(Character.Equipped.Num()!=4||Character.Inventory.ContainsByPredicate([](const FRogueItem& I){return static_cast<uint8>(I.Slot)>=4;}))
            { Data=nullptr; break; }
            Character.Equipped.SetNum(RogueProgression::SlotCount);
        }
    }
    if(Data&&OriginalVersion>=6&&OriginalVersion<=11)
    {
        for(auto& Character:Data->Characters)
        {
            if(Character.Equipped.Num()!=8) { Data=nullptr; break; }
            // Append head after Ring 2. Existing saved positions never shift.
            Character.Equipped.SetNum(RogueProgression::SlotCount);
        }
    }
    if(Data&&OriginalVersion>=5&&OriginalVersion<=7&&!RogueProgression::MigrateDifficultyPurchases(Data->Account)) Data=nullptr;
    if(Data&&OriginalVersion>=5&&OriginalVersion<=8)
    {
        if(!RogueProgression::MigrateLegacyTalents(*Data)) Data=nullptr;
    }
    // Shared-inventory migration validates talent budgets on the current curve.
    if(Data&&OriginalVersion>=9&&OriginalVersion<=12)
    {
        if(!RogueProgression::MigrateCharacterExperience(*Data)) Data=nullptr;
        else Data->Version=URogueSaveGame::CurrentVersion;
    }
    if(Data&&OriginalVersion>=5&&OriginalVersion<=9&&!RogueProgression::MigrateSharedInventory(*Data)) Data=nullptr;
    if(Data&&OriginalVersion>=5&&OriginalVersion<=URogueSaveGame::CurrentVersion)
    {
        if(!RogueQuests::MigrateState(Data->Quests)) Data=nullptr;
        else Data->Version=URogueSaveGame::CurrentVersion;
    }
    if (!Data || !RogueProgression::IsValidProfile(*Data))
    {
        bSaveBlocked = true;
        LastSaveSucceeded = false;
        UE_LOG(LogTemp, Error, TEXT("ProjectRogue profile could not be read or has an unsupported version. Original save is preserved; this session cannot overwrite it."));
        return false;
    }
    if(bMigration)
    {
        TArray<uint8> Original,Existing,Verify;
        FString BackupSlot=SaveSlot+FString::Printf(TEXT("_v%d_backup"),OriginalVersion);
        if(OriginalVersion==URogueSaveGame::CurrentVersion&&bBoardMigration)BackupSlot+=FString::Printf(TEXT("_quest_boards_v%d"),OriginalBoardRevision);
        bool bBackedUp=UGameplayStatics::LoadDataFromSlot(Original,SaveSlot,0),bNeedsBackupWrite=true;
        if(bBackedUp&&UGameplayStatics::DoesSaveGameExist(BackupSlot,0))
        {
            bBackedUp=UGameplayStatics::LoadDataFromSlot(Existing,BackupSlot,0);
            if(bBackedUp&&Existing!=Original) BackupSlot+=TEXT("_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
            else if(bBackedUp) bNeedsBackupWrite=false;
        }
        bBackedUp=bBackedUp&&(!bNeedsBackupWrite||UGameplayStatics::SaveDataToSlot(Original,BackupSlot,0))&&
            UGameplayStatics::LoadDataFromSlot(Verify,BackupSlot,0)&&Verify==Original;
        if(!bBackedUp||!RogueProgression::CommitProfile(Data,SaveSlot))
        {
            bSaveBlocked=true; LastSaveSucceeded=false;
            UE_LOG(LogTemp,Error,TEXT("ProjectRogue profile migration could not be saved safely. Existing profile and backup files are protected; this session cannot overwrite them."));
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("ProjectRogue profile migrated to v%d; exact v%d backup: %s"),URogueSaveGame::CurrentVersion,OriginalVersion,*BackupSlot);
    }
    CharacterProfiles = Data->Characters;
    Inventory=Data->Account.Inventory;
    PreviewProfiles.Reset();
    RestoreCharacter(*CharacterProfiles.FindByPredicate([Data](const FRogueCharacterSaveData& Character) { return Character.CharacterId == Data->ActiveCharacterId; }));
    Obols = Data->Account.Obols;
    DifficultyUpgrades = Data->Account.DifficultyUpgrades;
    QuestState=Data->Quests;DealerStock=Data->DealerStock;
    RewardedRuns.Reset();
    for (const FGuid& Run : Data->Account.RewardedRuns) { RewardedRuns.Add(Run); }
    bSaveBlocked = false;
    LastSaveSucceeded = true;
    return true;
}

bool URogueProgression::Save()
{
    if (bSaveBlocked) { LastSaveSucceeded = false; return false; }
    // Smoke tests and automation run entirely in memory unless a test explicitly assigns its own unique slot.
    if (SaveSlot.IsEmpty()) { LastSaveSucceeded = true; return true; }
    URogueSaveGame* Data = Cast<URogueSaveGame>(UGameplayStatics::CreateSaveGameObject(URogueSaveGame::StaticClass()));
    if (!Data) { LastSaveSucceeded = false; return false; }
    Data->Version = URogueSaveGame::CurrentVersion;
    StoreActiveCharacter();
    Data->ActiveCharacterId = ActiveCharacterId;
    Data->Characters = CharacterProfiles;
    Data->Account.Obols = Obols;
    Data->Account.Inventory = Inventory;
    Data->Account.RewardedRuns = RewardedRuns.Array();
    Data->Account.DifficultyUpgrades = DifficultyUpgrades;
    Data->Quests=QuestState;Data->DealerStock=DealerStock;
    LastSaveSucceeded = RogueProgression::IsValidProfile(*Data) && RogueProgression::CommitProfile(Data, SaveSlot);
    return LastSaveSucceeded;
}

bool URogueProgression::CanManageLoadout() const
{
    const UWorld* World = GetWorld();
    const ARogueGameMode* Mode = World ? Cast<ARogueGameMode>(World->GetAuthGameMode()) : nullptr;
    return !Mode || Mode->Phase == ERoguePhase::Preparation;
}

ERogueSlot URogueProgression::EquipmentSlotCategory(int32 Slot)
{
    return Slot==8?ERogueSlot::Head:Slot==7?ERogueSlot::Ring:static_cast<ERogueSlot>(Slot);
}

FString URogueProgression::EquipmentSlotName(int32 Slot)
{
    if(Slot==6) return TEXT("Ring 1");
    if(Slot==7) return TEXT("Ring 2");
    return Slot>=0&&Slot<GetEquipmentSlotCount()?SlotName(EquipmentSlotCategory(Slot)):TEXT("Unknown");
}

int32 URogueProgression::ResolveEquipSlot(int32 InventoryIndex,int32 PreferredSlot) const
{
    if(!Inventory.IsValidIndex(InventoryIndex)||Equipped.Num()!=RogueProgression::SlotCount) return INDEX_NONE;
    const FRogueItem& Item = Inventory[InventoryIndex];
    if(PreferredSlot!=INDEX_NONE)
        return PreferredSlot>=0&&PreferredSlot<RogueProgression::SlotCount&&EquipmentSlotCategory(PreferredSlot)==Item.Slot?PreferredSlot:INDEX_NONE;
    if(Item.Slot==ERogueSlot::Head) return 8;
    if(Item.Slot!=ERogueSlot::Ring) return RogueProgression::IsValidSlot(Item.Slot)?static_cast<int32>(Item.Slot):INDEX_NONE;
    const int32 Worn=Equipped.Find(Item.Id);
    if(Worn!=INDEX_NONE) return Worn;
    return !Equipped[6].IsValid()?6:!Equipped[7].IsValid()?7:6;
}

bool URogueProgression::EquipItem(int32 InventoryIndex,int32 TargetSlot)
{
    if (!CanEquipItem(InventoryIndex,TargetSlot)) { return false; }
    const FRogueItem& Item = Inventory[InventoryIndex];
    const int32 Slot=ResolveEquipSlot(InventoryIndex,TargetSlot),Other=Equipped.Find(Item.Id);
    if(Other==Slot) return true;
    const auto Previous=Equipped;
    if(Other!=INDEX_NONE) Equipped[Other]=Equipped[Slot]; // Moving a worn ring swaps the two identities.
    Equipped[Slot] = Item.Id;
    if (Save()) { return true; }
    Equipped = Previous; StoreActiveCharacter(); return false;
}

FString URogueProgression::GetItemCompatibilityReason(int32 InventoryIndex) const
{
    if (!Inventory.IsValidIndex(InventoryIndex) || !RogueProgression::IsValidItem(Inventory[InventoryIndex])) { return TEXT("Select a valid item."); }
    const FRogueItem& Item = Inventory[InventoryIndex];
    if (Item.Slot == ERogueSlot::Weapon && Item.WeaponType != GetCharacterDefinition()->PrimaryWeapon)
    { return FString::Printf(TEXT("%s uses %s weapons."), *GetCharacterDefinition()->DisplayName.ToString(), *WeaponName(GetCharacterDefinition()->PrimaryWeapon)); }
    return FString();
}

FString URogueProgression::GetItemEquipLockReason(int32 InventoryIndex,int32 TargetSlot) const
{
    if (bSaveBlocked) { return TEXT("Your profile is protected because it could not be loaded safely."); }
    if (!CanManageLoadout()) { return TEXT("Equipment can only be changed in the sanctuary."); }
    const FString Compatibility=GetItemCompatibilityReason(InventoryIndex);
    if(!Compatibility.IsEmpty()) return Compatibility;
    if(ResolveEquipSlot(InventoryIndex,TargetSlot)==INDEX_NONE) return TEXT("This item does not fit that equipment slot.");
    return FString();
}

bool URogueProgression::CanEquipItem(int32 InventoryIndex,int32 TargetSlot) const
{
    return GetItemEquipLockReason(InventoryIndex,TargetSlot).IsEmpty();
}

bool URogueProgression::CanUnequipSlot(int32 Slot) const
{
    return !bSaveBlocked&&CanManageLoadout()&&Slot>0&&Equipped.IsValidIndex(Slot)&&Equipped[Slot].IsValid();
}

bool URogueProgression::UnequipSlot(int32 Slot)
{
    if(!CanUnequipSlot(Slot)) return false;
    const FGuid Previous=Equipped[Slot]; Equipped[Slot].Invalidate();
    if(Save()) return true;
    Equipped[Slot]=Previous; StoreActiveCharacter(); return false;
}

TArray<int32> URogueProgression::GetActiveTalentIndices() const
{
    TArray<int32> Indices;
    const auto& Talents = GetTalents();
    for (int32 I = 0; I < Talents.Num(); ++I) { if (Talents[I].CharacterId == ActiveCharacterId) { Indices.Add(I); } }
    return Indices;
}

int64 URogueProgression::GetExperienceForCharacterLevel(int32 Level)
{
    // Level 1 starts at zero XP. Each next-level cost grows gently by 6.7%.
    static const TArray<int64> Thresholds=[]()
    {
        TArray<int64> Result; Result.SetNumZeroed(GetCharacterLevelLimit());
        for(int32 CurrentLevel=1;CurrentLevel<GetCharacterLevelLimit();++CurrentLevel)
            Result[CurrentLevel]=Result[CurrentLevel-1]+FMath::RoundToInt64(200.0*FMath::Pow(1.067,CurrentLevel-1));
        return Result;
    }();
    return Thresholds[FMath::Clamp(Level,1,GetCharacterLevelLimit())-1];
}

int32 URogueProgression::CharacterLevelFromExperience(int64 Experience)
{
    int32 Result=1;
    while(Result<GetCharacterLevelLimit()&&Experience>=GetExperienceForCharacterLevel(Result+1)) ++Result;
    return Result;
}

int64 URogueProgression::GetCharacterExperience(FName CharacterId) const
{
    if(CharacterId.IsNone()||CharacterId==ActiveCharacterId) return CharacterExperience;
    if(const auto* Data=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==CharacterId;})) return Data->CharacterExperience;
    return 0;
}

int32 URogueProgression::GetCharacterLevel(FName CharacterId) const
{
    if(CharacterId.IsNone()) CharacterId=ActiveCharacterId;
    return URogueCharacterConfiguration::FindDefinition(CharacterId)?CharacterLevelFromExperience(GetCharacterExperience(CharacterId)):0;
}

int32 URogueProgression::GetEarnedTalentPoints(FName CharacterId) const { return GetCharacterLevel(CharacterId); }

int32 URogueProgression::GetSpentTalentPoints(FName CharacterId) const
{
    const TArray<FRogueTalentPurchase>* Purchases=&TalentPurchases;
    if(!CharacterId.IsNone()&&CharacterId!=ActiveCharacterId)
    {
        const auto* Data=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==CharacterId;});
        if(!Data) return 0;
        Purchases=&Data->TalentPurchases;
    }
    int32 Spent=0;
    for(const auto& Purchase:*Purchases) Spent+=Purchase.Rank;
    return Spent;
}

int32 URogueProgression::GetAvailableTalentPoints(FName CharacterId) const
{ return FMath::Max(0,GetEarnedTalentPoints(CharacterId)-GetSpentTalentPoints(CharacterId)); }

int32 URogueProgression::GetEarlierTierSpentPoints(int32 Tier) const
{
    int32 Count=0;
    for(int32 Index:GetActiveTalentIndices())
        if(GetTalents()[Index].Tier<Tier&&TalentRanks.IsValidIndex(Index)) Count+=TalentRanks[Index];
    return Count;
}

int32 URogueProgression::GetBranchSpentPoints(const FString& Branch,int32 BeforeTier) const
{
    int32 Count=0;
    for(int32 Index:GetActiveTalentIndices())
    {
        const auto& Talent=GetTalents()[Index];
        if(Talent.Branch==Branch&&Talent.Tier<BeforeTier&&TalentRanks.IsValidIndex(Index)) Count+=TalentRanks[Index];
    }
    return Count;
}

int32 URogueProgression::GetTalentAllocationCount() const { return GetSpentTalentPoints(); }

int32 URogueProgression::GetKeystoneAllocationCount() const
{
    int32 Count=0;
    for(int32 Index:GetActiveTalentIndices()) if(GetTalents()[Index].bKeystone&&GetTalentRank(GetTalents()[Index].Id)>0) ++Count;
    return Count;
}

bool URogueProgression::BuyTalent(int32 TalentIndex)
{
    if(!CanBuyTalent(TalentIndex)) return false;
    const auto Previous=TalentPurchases;
    const auto& Talent=GetTalents()[TalentIndex];
    auto* Purchase=TalentPurchases.FindByPredicate([&](const FRogueTalentPurchase& P){return P.TalentId==Talent.Id;});
    if(Purchase) { ++Purchase->Rank; Purchase->RulesRevision=CurrentTalentRulesRevision; }
    else { FRogueTalentPurchase Added; Added.TalentId=Talent.Id; Added.Rank=1; Added.RulesRevision=CurrentTalentRulesRevision; TalentPurchases.Add(Added); }
    RebuildTalentRanks();
    if(Save()) return true;
    TalentPurchases=Previous; RebuildTalentRanks(); StoreActiveCharacter(); return false;
}

bool URogueProgression::BuyCharacterTalent(FName CharacterId,int32 TalentIndex)
{ return ApplyCharacterChange(CharacterId,[&](URogueProgression& P){return P.BuyTalent(TalentIndex);}); }

bool URogueProgression::RespecCharacterTalents(FName CharacterId)
{ return ApplyCharacterChange(CharacterId,[](URogueProgression& P){return P.RespecTalents();}); }

int32 URogueProgression::FindTalentIndex(FName TalentId)
{ return GetTalents().IndexOfByPredicate([TalentId](const FRogueTalentDefinition& Talent){return Talent.Id==TalentId;}); }

int32 URogueProgression::GetTalentRank(FName TalentId) const
{
    const int32 Index=FindTalentIndex(TalentId);
    return TalentRanks.IsValidIndex(Index)&&GetTalents()[Index].CharacterId==ActiveCharacterId?TalentRanks[Index]:0;
}

bool URogueProgression::HasTalent(FName TalentId) const { return GetTalentRank(TalentId)>0; }

FString URogueProgression::GetTalentLockReason(int32 TalentIndex) const
{
    if(bSaveBlocked) return TEXT("Profile unavailable. Your original save is protected.");
    if(!CanManageLoadout()) return TEXT("Talents can only be learned in the sanctuary.");
    const auto& Talents=GetTalents();
    if(!Talents.IsValidIndex(TalentIndex)||TalentRanks.Num()!=Talents.Num()) return TEXT("This talent is unavailable.");
    const auto& Talent=Talents[TalentIndex];
    if(Talent.CharacterId!=ActiveCharacterId) return TEXT("This talent belongs to another character.");
    if(GetTalentRank(Talent.Id)>=Talent.MaxRank) return TEXT("Max rank.");
    if(!Talent.ExclusiveGroup.IsNone())
    {
        for(const auto& Other:Talents)
            if(Other.Id!=Talent.Id&&HasTalent(Other.Id)&&Other.ExclusiveGroup==Talent.ExclusiveGroup)
                return FString::Printf(TEXT("Choose this or %s. Reset talents to change your choice."),*Other.Name);
    }
    const int32 EarlierPoints=GetEarlierTierSpentPoints(Talent.Tier);
    if(EarlierPoints<Talent.RequiredPointsSpent)
        return FString::Printf(TEXT("Spend %d more points in earlier tiers."),Talent.RequiredPointsSpent-EarlierPoints);
    for(FName SourceId:Talent.PrerequisiteIds)
    {
        const int32 SourceIndex=FindTalentIndex(SourceId);
        if(SourceIndex==INDEX_NONE) return TEXT("This talent is unavailable.");
        const auto& Source=Talents[SourceIndex];
        if(GetTalentRank(SourceId)<Source.MaxRank)
            return FString::Printf(TEXT("Requires %s at max rank (%d/%d)."),*Source.Name,GetTalentRank(SourceId),Source.MaxRank);
    }
    if(GetAvailableTalentPoints()<=0) return TEXT("No talent points available. Gain a character level to earn another.");
    return FString();
}

bool URogueProgression::CanBuyTalent(int32 TalentIndex) const { return GetTalentLockReason(TalentIndex).IsEmpty(); }

// Kept as an obol-refund query for old callers. New talent ranks never purchase or refund obols.
int32 URogueProgression::GetRespecRefund() const { return 0; }

int32 URogueProgression::GetRespecCost() const { return 10*GetSpentTalentPoints(); }

bool URogueProgression::RespecTalents()
{
    if(bSaveBlocked||!CanManageLoadout()||TalentRanks.Num()!=GetTalents().Num()||GetSpentTalentPoints()<=0) return false;
    const int32 Cost=GetRespecCost();
    if(Obols<Cost) return false;
    const auto Previous=TalentPurchases;
    const int32 PreviousObols=Obols;
    TalentPurchases.Reset(); RebuildTalentRanks(); Obols-=Cost;
    if(Save()) return true;
    TalentPurchases=Previous; Obols=PreviousObols; RebuildTalentRanks(); StoreActiveCharacter(); return false;
}

bool URogueProgression::IsItemEquipped(int32 InventoryIndex) const
{
    return Inventory.IsValidIndex(InventoryIndex)&&Equipped.Contains(Inventory[InventoryIndex].Id);
}

bool URogueProgression::IsItemEquippedByAnyCharacter(int32 InventoryIndex) const
{
    if(!Inventory.IsValidIndex(InventoryIndex)) return false;
    const FGuid Id=Inventory[InventoryIndex].Id;
    return Equipped.Contains(Id)||CharacterProfiles.ContainsByPredicate([&](const FRogueCharacterSaveData& C)
    {return C.CharacterId!=ActiveCharacterId&&C.Equipped.Contains(Id);});
}

int32 URogueProgression::GetSalvageValue(int32 InventoryIndex) const
{
    if (!Inventory.IsValidIndex(InventoryIndex) || IsItemEquippedByAnyCharacter(InventoryIndex) || !RogueProgression::IsValidItem(Inventory[InventoryIndex])) { return 0; }
    const FRogueItem& Item = Inventory[InventoryIndex];
    if (Item.bFavorite || Item.bLocked || (HasPendingReroll() && PendingReroll.ItemId == Item.Id)||
        CharacterProfiles.ContainsByPredicate([&](const FRogueCharacterSaveData& C)
        {return C.CharacterId!=ActiveCharacterId&&C.PendingReroll.TransactionId.IsValid()&&C.PendingReroll.ItemId==Item.Id;})) { return 0; }
    return (Item.ItemLevel + 2) * (static_cast<int32>(Item.Rarity) + 1);
}

bool URogueProgression::CanSalvageItem(int32 InventoryIndex) const
{
    return Inventory.IsValidIndex(InventoryIndex)&&GetSalvageItemReason(Inventory[InventoryIndex].Id).IsEmpty();
}

bool URogueProgression::SalvageItem(int32 InventoryIndex)
{
    // Legacy transaction API retains its confirmation contract; the new hammer
    // explicitly uses SalvageItemById and supplies the high-rarity confirmation.
    return Inventory.IsValidIndex(InventoryIndex)&&SalvageItemById(Inventory[InventoryIndex].Id,true);
}

FString URogueProgression::GetSalvageItemReason(const FGuid& ItemId) const
{
    if(bSaveBlocked)return TEXT("Your profile is protected because it could not be loaded safely.");
    if(!CanManageLoadout())return TEXT("Salvage is available only in the sanctuary.");
    const int32 Index=FindItemIndex(ItemId);
    if(!ItemId.IsValid()||!Inventory.IsValidIndex(Index)||!RogueProgression::IsValidItem(Inventory[Index]))return TEXT("This item is unavailable.");
    // Never resolve an ambiguous GUID to whichever duplicate happens to come first.
    for(int32 Other=0;Other<Inventory.Num();++Other)if(Other!=Index&&Inventory[Other].Id==ItemId)return TEXT("This item is unavailable.");
    const FRogueItem& Item=Inventory[Index];
    if(IsItemEquippedByAnyCharacter(Index))return TEXT("Unequip this item from every character before salvaging.");
    if(Item.bLocked)return TEXT("Unlock this item before salvaging.");
    if(Item.bFavorite)return TEXT("Remove this item's favorite mark before salvaging.");
    if((HasPendingReroll()&&PendingReroll.ItemId==ItemId)||CharacterProfiles.ContainsByPredicate([&](const FRogueCharacterSaveData& Character)
        {return Character.CharacterId!=ActiveCharacterId&&Character.PendingReroll.TransactionId.IsValid()&&Character.PendingReroll.ItemId==ItemId;}))
        return TEXT("Resolve this item's reforge result before salvaging.");
    const int32 Value=GetSalvageValue(Index);
    if(Value<=0)return TEXT("This item is unavailable.");
    if(Obols<0||int64(Obols)+Value>RogueProgression::MaximumObols)return TEXT("Not enough room for the full obol reward.");
    return FString();
}

bool URogueProgression::SalvageItemById(const FGuid& ItemId,bool bConfirmHighRarity,FString* OutReason)
{
    const FString Reason=GetSalvageItemReason(ItemId);
    if(!Reason.IsEmpty()){if(OutReason)*OutReason=Reason;return false;}
    const int32 Index=FindItemIndex(ItemId);
    if(Inventory[Index].Rarity>=ERogueRarity::Unique&&!bConfirmHighRarity)
    {if(OutReason)*OutReason=TEXT("Confirm this individual Unique or Legendary item before salvaging.");return false;}
    return CommitSalvageItems({ItemId},GetSalvageValue(Index),OutReason);
}

FRogueSalvageQuote URogueProgression::GetSalvageQuote(const FRogueSalvageFilter& Filter,ERogueSalvageBatch Batch) const
{
    FRogueSalvageQuote Quote;Quote.Filter=Filter;Quote.Batch=Batch;
    if(Filter.SlotFilter<-1||Filter.SlotFilter>=RogueProgression::CategoryCount||Filter.RarityFilter<-1||
        Filter.RarityFilter>int32(ERogueRarity::Legendary)||int32(Batch)>int32(ERogueSalvageBatch::All))
    {Quote.Reason=TEXT("This salvage filter is unavailable.");return Quote;}
    // The complete filtered collection is considered. Pagination and ordering
    // never change which GUIDs belong to the batch, and higher rarities cannot
    // enter even an All batch or a forged high-rarity filter.
    TMap<FGuid,int32> IdentityCounts;
    for(const FRogueItem& Item:Inventory)++IdentityCounts.FindOrAdd(Item.Id);
    for(int32 Index=0;Index<Inventory.Num();++Index)
    {
        const FRogueItem& Item=Inventory[Index];
        if(IdentityCounts.FindRef(Item.Id)!=1)continue;
        if(Item.Rarity>ERogueRarity::Rare||(Batch!=ERogueSalvageBatch::All&&int32(Item.Rarity)!=int32(Batch))||
            (Filter.SlotFilter>=0&&int32(Item.Slot)!=Filter.SlotFilter)||
            (Filter.RarityFilter>=0&&int32(Item.Rarity)!=Filter.RarityFilter)||(Filter.bFavoritesOnly&&!Item.bFavorite))continue;
        const int32 Value=GetSalvageValue(Index);
        if(Value<=0)continue;
        Quote.ItemIds.Add(Item.Id);Quote.Obols+=Value;
    }
    if(bSaveBlocked)Quote.Reason=TEXT("Your profile is protected because it could not be loaded safely.");
    else if(!CanManageLoadout())Quote.Reason=TEXT("Salvage is available only in the sanctuary.");
    else if(Quote.ItemIds.IsEmpty())Quote.Reason=TEXT("No eligible items match these filters.");
    else if(Obols<0||int64(Obols)+Quote.Obols>RogueProgression::MaximumObols)Quote.Reason=TEXT("Not enough room for the full obol reward.");
    return Quote;
}

bool URogueProgression::SalvageQuotedItems(const FRogueSalvageQuote& Quote,FString* OutReason)
{
    const FRogueSalvageQuote Current=GetSalvageQuote(Quote.Filter,Quote.Batch);
    if(!Current.CanSalvage()){if(OutReason)*OutReason=Current.Reason;return false;}
    const TSet<FGuid> Ids(Quote.ItemIds);
    bool bMatches=Quote.CanSalvage()&&Quote.Obols==Current.Obols&&Ids.Num()==Quote.ItemIds.Num()&&Ids.Num()==Current.ItemIds.Num();
    for(const FGuid& Id:Current.ItemIds)bMatches&=Ids.Contains(Id);
    if(!bMatches){if(OutReason)*OutReason=TEXT("The collection changed. Review the salvage selection again.");return false;}
    return CommitSalvageItems(Quote.ItemIds,Quote.Obols,OutReason);
}

bool URogueProgression::CommitSalvageItems(const TArray<FGuid>& ItemIds,int64 ExpectedObols,FString* OutReason)
{
    const auto Reject=[&](const FString& Reason){if(OutReason)*OutReason=Reason;return false;};
    if(ItemIds.IsEmpty()||ExpectedObols<=0)return Reject(TEXT("No eligible items are selected."));
    TSet<FGuid> Ids;int64 Total=0;
    for(const FGuid& Id:ItemIds)
    {
        if(Ids.Contains(Id))return Reject(TEXT("This salvage selection is unavailable."));
        const FString Reason=GetSalvageItemReason(Id);if(!Reason.IsEmpty())return Reject(Reason);
        Ids.Add(Id);Total+=GetSalvageValue(FindItemIndex(Id));
    }
    if(Total!=ExpectedObols)return Reject(TEXT("The salvage reward changed. Review the selection again."));
    if(int64(Obols)+Total>RogueProgression::MaximumObols)return Reject(TEXT("Not enough room for the full obol reward."));
    const auto PreviousInventory=Inventory;
    const auto PreviousProfiles=CharacterProfiles;
    const int32 PreviousObols=Obols;
    Inventory.RemoveAll([&](const FRogueItem& Item){return Ids.Contains(Item.Id);});
    Obols=static_cast<int32>(int64(Obols)+Total);
    if(Save()){if(OutReason)OutReason->Reset();return true;}
    // Save may have refreshed the active character record. Restore the entire
    // in-memory transaction as well as item order and currency after failure.
    Inventory=PreviousInventory;CharacterProfiles=PreviousProfiles;Obols=PreviousObols;
    LastSaveSucceeded=false;
    return Reject(TEXT("Salvage could not be saved. Your items and obols are unchanged."));
}

int32 URogueProgression::FindItemIndex(const FGuid& ItemId) const
{
    return Inventory.IndexOfByPredicate([&](const FRogueItem& Item) { return Item.Id == ItemId; });
}

bool URogueProgression::SetItemFavorite(int32 Index, bool bFavorite)
{
    if (bSaveBlocked || !CanManageLoadout() || !Inventory.IsValidIndex(Index)) { return false; }
    const bool Previous = Inventory[Index].bFavorite;
    Inventory[Index].bFavorite = bFavorite;
    if (Save()) { return true; }
    Inventory[Index].bFavorite = Previous; StoreActiveCharacter(); return false;
}

bool URogueProgression::SetItemLocked(int32 Index, bool bLocked)
{
    if (bSaveBlocked || !CanManageLoadout() || !Inventory.IsValidIndex(Index)) { return false; }
    const bool Previous = Inventory[Index].bLocked;
    Inventory[Index].bLocked = bLocked;
    if (Save()) { return true; }
    Inventory[Index].bLocked = Previous; StoreActiveCharacter(); return false;
}

TArray<int32> URogueProgression::GetInventoryView(ERogueInventorySort Sort, int32 SlotFilter, int32 RarityFilter, bool bFavoritesOnly) const
{
    TArray<int32> Result;
    for (int32 Index = 0; Index < Inventory.Num(); ++Index)
    {
        const FRogueItem& Item = Inventory[Index];
        if ((SlotFilter < 0 || static_cast<int32>(Item.Slot) == SlotFilter) &&
            (RarityFilter < 0 || static_cast<int32>(Item.Rarity) == RarityFilter) && (!bFavoritesOnly || Item.bFavorite)) { Result.Add(Index); }
    }
    Result.Sort([&](int32 A, int32 B)
    {
        const FRogueItem& Left = Inventory[A]; const FRogueItem& Right = Inventory[B];
        if (Sort == ERogueInventorySort::Rarity && Left.Rarity != Right.Rarity) { return Left.Rarity > Right.Rarity; }
        if (Sort == ERogueInventorySort::Slot && Left.Slot != Right.Slot) { return Left.Slot < Right.Slot; }
        if (Sort == ERogueInventorySort::Name && Left.Name != Right.Name) { return Left.Name < Right.Name; }
        if (Sort == ERogueInventorySort::Level && Left.ItemLevel != Right.ItemLevel) { return Left.ItemLevel > Right.ItemLevel; }
        return A > B; // Stable acquisition-order tie break; sorting never mutates saved item indices.
    });
    return Result;
}

int32 URogueProgression::GetRerollCost(int32 Index) const
{
    return Inventory.IsValidIndex(Index) && RogueProgression::IsValidItem(Inventory[Index]) && !Inventory[Index].Affixes.IsEmpty() ?
        RogueProgression::RerollPrice(Inventory[Index], Inventory[Index].RerollCount) : 0;
}

TArray<FRogueRerollOption> URogueProgression::GetRerollOptions(int32 Index, int32 AffixIndex) const
{
    TArray<FRogueRerollOption> Result;
    if (!Inventory.IsValidIndex(Index)) { return Result; }
    const FRogueItem& Item = Inventory[Index];
    if (!RogueProgression::IsValidItem(Item) || !Item.Affixes.IsValidIndex(AffixIndex) ||
        (Item.RerollSlot != INDEX_NONE && Item.RerollSlot != AffixIndex)) { return Result; }
    for (int32 TypeIndex = 0; TypeIndex < RogueProgression::AffixCount; ++TypeIndex)
    {
        const ERogueAffix Type = static_cast<ERogueAffix>(TypeIndex);
        if(Item.Slot==ERogueSlot::Weapon && (Item.WeaponType==ERogueWeapon::Spear||Item.WeaponType==ERogueWeapon::Sword) && Type==ERogueAffix::ChainRange) { continue; }
        if (!RogueProgression::IsCompatible(Item.Slot, Type) || (Type == ERogueAffix::ExtraProjectiles && Item.Rarity < ERogueRarity::Rare)) { continue; }
        bool bDuplicate = false;
        for (int32 Other = 0; Other < Item.Affixes.Num(); ++Other)
        { if (Other != AffixIndex && Item.Affixes[Other].Type == Type) { bDuplicate = true; break; } }
        if (bDuplicate) { continue; }
        const FIntPoint Range = RogueProgression::RollRange(Type, Item.ItemLevel);
        const auto& Old = Item.Affixes[AffixIndex];
        const int32 ExcludedValue = RogueProgression::EquivalentRerollValue(Item, Old, Type);
        if (Range.X == Range.Y && ExcludedValue == Range.X) { continue; }
        FRogueRerollOption Option; Option.Type = Type; Option.Minimum = Range.X; Option.Maximum = Range.Y;
        Option.Weight = Type == ERogueAffix::ExtraProjectiles ? 1 : 10;
        Result.Add(Option);
    }
    return Result;
}

FString URogueProgression::GetRerollLockReason(int32 Index, int32 AffixIndex) const
{
    if (bSaveBlocked) { return TEXT("Your profile is protected because it could not be loaded safely."); }
    if (!CanManageLoadout()) { return TEXT("Visit the sanctuary forge to reroll modifiers."); }
    if (HasAnyPendingReroll()) { return TEXT("Keep or replace the pending modifier before paying for another roll."); }
    if (!Inventory.IsValidIndex(Index) || !RogueProgression::IsValidItem(Inventory[Index])) { return TEXT("Select a valid item."); }
    const FRogueItem& Item = Inventory[Index];
    if (Item.bLocked) { return TEXT("Unlock this item before crafting."); }
    if (!Item.Affixes.IsValidIndex(AffixIndex)) { return TEXT("Choose an ordinary modifier. Bases and special powers cannot be rerolled."); }
    if (Item.RerollSlot != INDEX_NONE && Item.RerollSlot != AffixIndex) { return TEXT("This item's first paid roll permanently selected a different modifier slot."); }
    if (GetRerollOptions(Index, AffixIndex).IsEmpty()) { return TEXT("No compatible replacement is available."); }
    const int32 Price = GetRerollCost(Index);
    if (Obols < Price) { return FString::Printf(TEXT("Requires %d more obols."), Price - Obols); }
    return FString();
}

bool URogueProgression::BeginReroll(int32 Index, int32 AffixIndex)
{
    if (!GetRerollLockReason(Index, AffixIndex).IsEmpty()) { return false; }
    const auto Options = GetRerollOptions(Index, AffixIndex);
    FRoguePendingReroll Offer; Offer.TransactionId = FGuid::NewGuid();
    FRandomStream Random(static_cast<int32>(Offer.TransactionId.A ^ Offer.TransactionId.C));
    int32 TotalWeight = 0; for (const auto& Option : Options) { TotalWeight += Option.Weight; }
    int32 Roll = Random.RandRange(1, TotalWeight), Choice = 0;
    for (; Choice < Options.Num() - 1; ++Choice) { Roll -= Options[Choice].Weight; if (Roll <= 0) { break; } }
    const auto& Option = Options[Choice];
    const FRogueItem Previous = Inventory[Index];
    Offer.ItemId = Previous.Id; Offer.AffixIndex = AffixIndex; Offer.OldRoll = Previous.Affixes[AffixIndex];
    Offer.NewRoll.Type = Option.Type;
    // Fixed-family melee weapons also exclude a converted modifier with the
    // same effect. Shared accessories keep their distinct ranged meanings.
    const int32 ExcludedValue = RogueProgression::EquivalentRerollValue(Previous, Offer.OldRoll, Option.Type);
    const bool bExcludeValue = ExcludedValue >= Option.Minimum && ExcludedValue <= Option.Maximum;
    int32 Value = Random.RandRange(Option.Minimum, Option.Maximum - (bExcludeValue ? 1 : 0));
    if (bExcludeValue && Value >= ExcludedValue) { ++Value; }
    Offer.NewRoll.Value = float(Value); Offer.PaidCost = GetRerollCost(Index);
    Inventory[Index].RerollSlot = AffixIndex;
    Inventory[Index].RerollCount = static_cast<int32>(FMath::Min<int64>(MAX_int32, int64(Previous.RerollCount) + 1));
    Obols -= Offer.PaidCost; PendingReroll = Offer;
    if (Save()) { return true; }
    // An uncommitted offer must never spend currency or lock the chosen slot.
    Obols += Offer.PaidCost; Inventory[Index] = Previous; PendingReroll = FRoguePendingReroll(); StoreActiveCharacter();
    return false;
}

bool URogueProgression::ResolveReroll(const FGuid& TransactionId, bool bAcceptNew)
{
    if (bSaveBlocked || !CanManageLoadout() || !HasPendingReroll() || PendingReroll.TransactionId != TransactionId) { return false; }
    const int32 Index = FindItemIndex(PendingReroll.ItemId);
    if (!Inventory.IsValidIndex(Index) || !Inventory[Index].Affixes.IsValidIndex(PendingReroll.AffixIndex)) { return false; }
    const FRoguePendingReroll Previous = PendingReroll;
    if (bAcceptNew) { Inventory[Index].Affixes[Previous.AffixIndex] = Previous.NewRoll; }
    PendingReroll = FRoguePendingReroll();
    if (Save()) { return true; }
    Inventory[Index].Affixes[Previous.AffixIndex] = Previous.OldRoll; PendingReroll = Previous; StoreActiveCharacter();
    return false;
}

bool URogueProgression::AwardRun(const FGuid& RunId,int32 Currency,const TArray<FRogueItem>& Loot,int64 ExperienceEarned,FName RunCharacterId,float SurvivalSeconds,int32 Kills,bool bVictory)
{
    if(bSaveBlocked||!RunId.IsValid()||Currency<0||ExperienceEarned<0) return false;
    if(RewardedRuns.Contains(RunId))
    {
        // Retry persistence without repeating either XP, currency, or equipment.
        if(!LastSaveSucceeded) Save();
        return false;
    }
    if(RunCharacterId.IsNone()) RunCharacterId=ActiveCharacterId;
    const auto* Definition=URogueCharacterConfiguration::FindDefinition(RunCharacterId);
    if(!Definition) return false;
    StoreActiveCharacter();
    const auto* Existing=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==RunCharacterId;});
    FRogueCharacterSaveData Recipient=Existing?*Existing:CreateCharacterProfile(*Definition);
    if(Recipient.CharacterId.IsNone()) return false;
    TArray<FRogueItem> RewardInventory=Inventory;
    RewardInventory.Append(Recipient.Inventory);Recipient.Inventory.Reset();
    TSet<FGuid> KnownItems;
    for(const auto& Item:RewardInventory) KnownItems.Add(Item.Id);
    for(const auto& Item:Loot)
    {
        if(!RogueProgression::IsValidItem(Item)) return false;
        if(!KnownItems.Contains(Item.Id)) { RewardInventory.Add(Item); KnownItems.Add(Item.Id); }
    }
    const int64 Cap=GetExperienceForCharacterLevel(GetCharacterLevelLimit());
    if(Recipient.CharacterExperience<0||Recipient.CharacterExperience>Cap) return false;
    Recipient.CharacterExperience+=FMath::Min(ExperienceEarned,Cap-Recipient.CharacterExperience);
    Inventory=MoveTemp(RewardInventory);
    if(auto* Target=CharacterProfiles.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==RunCharacterId;})) *Target=Recipient;
    else CharacterProfiles.Add(Recipient);
    if(RunCharacterId==ActiveCharacterId) RestoreCharacter(Recipient);
    Obols=static_cast<int32>(FMath::Clamp<int64>(int64(Obols)+Currency,0,RogueProgression::MaximumObols));
    RewardedRuns.Add(RunId);
    PrepareDealerRunRefresh(RunId,SurvivalSeconds,Kills,bVictory);
    Save(); // Earned rewards remain in memory on a disk failure and the receipt prevents duplicates.
    return true;
}

const FRogueItem* URogueProgression::GetEquippedItem(ERogueSlot Slot) const
{
    return RogueProgression::IsValidSlot(Slot)?GetEquippedItemAtSlot(Slot==ERogueSlot::Head?8:static_cast<int32>(Slot)):nullptr;
}

const FRogueItem* URogueProgression::GetEquippedItemAtSlot(int32 Index) const
{
    if(!Equipped.IsValidIndex(Index)||Index>=GetEquipmentSlotCount()||!Equipped[Index].IsValid()) return nullptr;
    return Inventory.FindByPredicate([&](const FRogueItem& Item){return Item.Id==Equipped[Index]&&Item.Slot==EquipmentSlotCategory(Index);});
}

FRogueStats URogueProgression::CalculateStats(const TArray<int32>& BoonRanks) const
{
    return CalculateStatsForLoadout(BoonRanks, nullptr);
}

FRogueStats URogueProgression::CalculateStatsWithItem(int32 InventoryIndex, const TArray<int32>& BoonRanks,int32 TargetSlot) const
{
    const int32 Resolved=ResolveEquipSlot(InventoryIndex,TargetSlot);
    const FRogueItem* Candidate=Resolved!=INDEX_NONE&&IsItemCompatible(InventoryIndex)?&Inventory[InventoryIndex]:nullptr;
    return CalculateStatsForLoadout(BoonRanks,Candidate,Resolved);
}

FRogueStats URogueProgression::CalculateStatsForLoadout(const TArray<int32>& BoonRanks, const FRogueItem* OverrideItem,int32 OverrideSlot) const
{
    // Retained call signature for UI/combat integration; run effects belong to the power component.
    (void)BoonRanks;
    FRogueStats Stats = GetCharacterDefinition()->BaseStats;
    // Gate the innate benefit by stable character identity, not the shared
    // definition constructor that Hecate, Atalanta and Keiana also inherit.
    if(GetCharacterDefinition()->CharacterId==TEXT("FallenHoplite"))Stats.HealthRegenerationPerSecond+=.5f;
    const FRogueItem* Weapon = OverrideItem && OverrideItem->Slot == ERogueSlot::Weapon ? OverrideItem : GetEquippedItem(ERogueSlot::Weapon);
    const ERogueWeapon WeaponType = Weapon ? Weapon->WeaponType : GetCharacterDefinition()->PrimaryWeapon;
    float Bonuses[RogueProgression::AffixCount] = {};
    float MovementDrawbacks = 0.f;
    float AttackSpeedDrawbacks = 0.f;
    const auto Add = [&](ERogueAffix Type, float Value)
    {
        const FRogueAffixRoll Effective = ResolveAffixForWeapon({Type, Value}, WeaponType);
        Type = Effective.Type; Value = Effective.Value;
        const int32 Index = static_cast<int32>(Type);
        if (Index >= 0 && Index < RogueProgression::AffixCount && FMath::IsFinite(Value))
        {
            Bonuses[Index] += Value;
            if (Type == ERogueAffix::MoveSpeed && Value < 0.f) MovementDrawbacks += Value;
            if (Type == ERogueAffix::AttackSpeed && Value < 0.f) AttackSpeedDrawbacks += Value;
        }
    };
    TSet<FGuid> Counted;
    TSet<FName> EquippedEffects;
    for (int32 Slot = 0; Slot < RogueProgression::SlotCount; ++Slot)
    {
        const FRogueItem* Item=GetEquippedItemAtSlot(Slot);
        if(OverrideItem&&Slot==OverrideSlot) Item=OverrideItem;
        else if(OverrideItem&&Item&&Item->Id==OverrideItem->Id) Item=GetEquippedItemAtSlot(OverrideSlot);
        if (!Item || (Item->Slot == ERogueSlot::Weapon && Item->WeaponType != GetCharacterDefinition()->PrimaryWeapon)) { continue; }
        if(Counted.Contains(Item->Id)) continue;
        Counted.Add(Item->Id);
        if (!Item->SpecialEffectId.IsNone()) EquippedEffects.Add(Item->SpecialEffectId);
        if (const RogueProgression::FItemBase* Base = RogueProgression::FindBase(Item->BaseId))
        {
            Stats.Damage += Base->DamagePerLevel * Item->ItemLevel;
            Add(Base->Stat, Base->Flat + Base->PerLevel * Item->ItemLevel);
            Add(Base->SecondaryStat, Base->SecondaryFlat);
        }
        else
        {
            // An absent catalog ID is the exact v1 implicit base, retained for existing equipment.
            const float LegacyBaseBonus = RogueProgression::BaseBonus(*Item);
            switch (Item->Slot)
            {
            case ERogueSlot::Weapon: Stats.Damage += LegacyBaseBonus; break;
            case ERogueSlot::Armor: Add(ERogueAffix::MaxHealth, LegacyBaseBonus); break;
            case ERogueSlot::Boots: Add(ERogueAffix::MoveSpeed, LegacyBaseBonus); break;
            case ERogueSlot::Amulet: Add(ERogueAffix::Stamina, LegacyBaseBonus); break;
            }
        }
        for (const FRogueAffixRoll& Roll : Item->Affixes)
        {
            if (RogueProgression::IsCompatible(Item->Slot, Roll.Type)) { Add(Roll.Type, Roll.Value); }
        }
    }
    const auto ConditionApplies = [&](ERogueTalentCondition Condition)
    {
        switch (Condition)
        {
        case ERogueTalentCondition::Spear: return WeaponType == ERogueWeapon::Spear;
        case ERogueTalentCondition::Bow: return WeaponType == ERogueWeapon::Bow;
        case ERogueTalentCondition::Staff: return WeaponType == ERogueWeapon::Staff;
        case ERogueTalentCondition::Sword: return WeaponType == ERogueWeapon::Sword;
        case ERogueTalentCondition::ArmorEquipped: return (OverrideItem && OverrideItem->Slot == ERogueSlot::Armor) || GetEquippedItem(ERogueSlot::Armor) != nullptr;
        case ERogueTalentCondition::BootsEquipped: return (OverrideItem && OverrideItem->Slot == ERogueSlot::Boots) || GetEquippedItem(ERogueSlot::Boots) != nullptr;
        case ERogueTalentCondition::AmuletEquipped: return (OverrideItem && OverrideItem->Slot == ERogueSlot::Amulet) || GetEquippedItem(ERogueSlot::Amulet) != nullptr;
        default: return true;
        }
    };
    const auto Apply = [&](ERogueTalentEffect Effect, ERogueAffix Stat, float Value)
    {
        switch (Effect)
        {
        case ERogueTalentEffect::Stat: Add(Stat, Value); break;
        case ERogueTalentEffect::ExecuteDamage: Stats.ExecuteDamageMultiplier += Value; break;
        case ERogueTalentEffect::KillHeal: Stats.KillHeal += Value; break;
        case ERogueTalentEffect::DodgeHeal: Stats.DodgeHeal += Value; break;
        case ERogueTalentEffect::DodgeCost: Stats.DodgeCostMultiplier -= 1.f - Value; break;
        case ERogueTalentEffect::Experience: Stats.ExperienceMultiplier += Value; break;
        case ERogueTalentEffect::PickupRadius: Stats.PickupRadiusMultiplier += Value; break;
        case ERogueTalentEffect::HealthPickup: Stats.HealthPickupMultiplier += Value; break;
        case ERogueTalentEffect::MagnetDrop: Stats.MagnetDropMultiplier += Value; break;
        case ERogueTalentEffect::WeaponBleed: Stats.WeaponBleedFraction += Value; break;
        case ERogueTalentEffect::WeaponVsBleeding: Stats.WeaponVsBleedingBonus += Value; break;
        case ERogueTalentEffect::WeaponVsControlled: Stats.WeaponVsControlledBonus += Value; break;
        case ERogueTalentEffect::DodgeAttackDamage: Stats.DodgeAttackDamageBonus += Value; break;
        case ERogueTalentEffect::FinisherDamage: Stats.FinisherDamageBonus += Value; break;
        case ERogueTalentEffect::IndependentPowerDamage: Stats.IndependentPowerDamageBonus += Value; break;
        case ERogueTalentEffect::MeleeEcho:
            Stats.bBasicAttackEcho = true;
            Stats.EchoDamageBonus += Value / 100.f;
            break;
        case ERogueTalentEffect::PowerEcho:
            Stats.bPowerEcho = true;
            Stats.EchoDamageBonus += Value / 100.f;
            break;
        case ERogueTalentEffect::WeaponSlow: Stats.WeaponSlowFraction += Value; break;
        case ERogueTalentEffect::SummonEcho: Stats.bSummonAttackEcho = true; break;
        case ERogueTalentEffect::EchoDamage: Stats.EchoDamageBonus += Value / 100.f; break;
        case ERogueTalentEffect::RuntimeKeystone: break; // Conditional effects use HasTalent at their gameplay trigger.
        }
    };
    const auto& Talents = GetTalents();
    for (int32 Index = 0; Index < Talents.Num(); ++Index)
    {
        if (!TalentRanks.IsValidIndex(Index) || TalentRanks[Index] <= 0) { continue; }
        const FRogueTalentDefinition& Talent = Talents[Index];
        if (Talent.CharacterId != ActiveCharacterId) { continue; }
        const int32 Rank=TalentRanks[Index];
        const auto RankedValue=[Rank](ERogueTalentEffect Effect,float Value)
        { return Effect==ERogueTalentEffect::DodgeCost?FMath::Max(0.f,1.f-(1.f-Value)*Rank):Value*Rank; };
        if (Talent.Modifiers.IsEmpty()) { Apply(Talent.Effect, Talent.Stat, RankedValue(Talent.Effect,Talent.Value)); }
        else for (const FRogueTalentModifier& Modifier : Talent.Modifiers)
        {
            if (ConditionApplies(Modifier.Condition)) { Apply(Modifier.Effect, Modifier.Stat, RankedValue(Modifier.Effect,Modifier.Value)); }
        }
    }
    // Run powers are applied once by the live power component, never by permanent progression.
    const auto Bonus = [&](ERogueAffix Type) { return Bonuses[static_cast<int32>(Type)]; };
    Stats.DamageTypeBonuses.Physical=Bonus(ERogueAffix::PhysicalDamage)/100.f;
    Stats.DamageTypeBonuses.Magic=Bonus(ERogueAffix::MagicDamage)/100.f;
    Stats.DamageTypeBonuses.Fire=Bonus(ERogueAffix::FireDamage)/100.f;
    Stats.DamageTypeBonuses.Lightning=Bonus(ERogueAffix::LightningDamage)/100.f;
    Stats.DamageTypeBonuses.Ice=Bonus(ERogueAffix::IceDamage)/100.f;
    Stats.DamageTypeBonuses.Earth=Bonus(ERogueAffix::EarthDamage)/100.f;
    Stats.MaxHealth = FMath::Clamp(Stats.MaxHealth + Bonus(ERogueAffix::MaxHealth), 25.f, 5000.f);
    Stats.MaxStamina = FMath::Clamp(Stats.MaxStamina + Bonus(ERogueAffix::Stamina), 35.f, 500.f);
    Stats.BasicAttackDamageMultiplier *= 1.f + FMath::Clamp(Bonus(ERogueAffix::Strength), -75.f, 900.f) / 100.f;
    RogueMovementBalance::AddSustained(Stats, (Bonus(ERogueAffix::MoveSpeed) - MovementDrawbacks) / 100.f);
    RogueMovementBalance::AddSustained(Stats, MovementDrawbacks / 100.f);
    Stats.AttackInterval = FMath::Max(RogueWeaponBalance::TechnicalIntervalSafeguard, Stats.AttackInterval / (1.f + RogueWeaponBalance::PermanentAttackSpeed(Bonus(ERogueAffix::AttackSpeed) - AttackSpeedDrawbacks, AttackSpeedDrawbacks) / 100.f));
    Stats.CritChance = FMath::Clamp(Stats.CritChance + Bonus(ERogueAffix::CritChance) / 100.f, 0.f, .75f);
    Stats.CritMultiplier = FMath::Min(4.f, Stats.CritMultiplier + Bonus(ERogueAffix::CritDamage) / 100.f);
    // Keep the serialized ExtraProjectiles identity, but reinterpret every
    // positive point as one enabling source plus five additive Echo points.
    // Several sources may improve the same Echo; none can create a second one.
    const float ExtraAttackRolls=FMath::Max(0.f,Bonus(ERogueAffix::ExtraProjectiles));
    if(ExtraAttackRolls>0.f)
    {Stats.bBasicAttackEcho=true;Stats.bPowerEcho=true;Stats.EchoDamageBonus+=.05f*ExtraAttackRolls;}
    Stats.MeleeEchoCount=Stats.bBasicAttackEcho?1:0;
    Stats.ProjectileCount=1;
    Stats.Pierce = FMath::Clamp(Stats.Pierce + FMath::RoundToInt(Bonus(ERogueAffix::Pierce)), 0, 6);
    Stats.AreaMultiplier = FMath::Clamp(Stats.AreaMultiplier * (1.f + Bonus(ERogueAffix::Area) / 100.f), .35f, 3.f);
    Stats.PrimaryAttackRangeMultiplier = FMath::Clamp(Stats.PrimaryAttackRangeMultiplier + Bonus(ERogueAffix::PrimaryAttackRange) / 100.f, .25f, 5.f);
    Stats.CooldownMultiplier = FMath::Clamp(Stats.CooldownMultiplier * (1.f - Bonus(ERogueAffix::Cooldown) / 100.f), .35f, 1.f);
    Stats.ExecuteDamageMultiplier = FMath::Clamp(Stats.ExecuteDamageMultiplier, 1.f, 3.f);
    Stats.KillHeal = FMath::Clamp(Stats.KillHeal, 0.f, .5f);
    Stats.DodgeHeal = FMath::Clamp(Stats.DodgeHeal, 0.f, .5f);
    Stats.DodgeCostMultiplier = FMath::Clamp(Stats.DodgeCostMultiplier, -1.f, 2.f);
    Stats.ExperienceMultiplier = FMath::Clamp(Stats.ExperienceMultiplier, .5f, 3.f);
    Stats.PickupRadiusMultiplier = FMath::Clamp(Stats.PickupRadiusMultiplier, .5f, 3.f);
    Stats.HealthPickupMultiplier = FMath::Clamp(Stats.HealthPickupMultiplier, .25f, 3.f);
    Stats.MagnetDropMultiplier = FMath::Clamp(Stats.MagnetDropMultiplier, .25f, 3.f);
    Stats.ChainCount = FMath::Clamp(Stats.ChainCount + FMath::RoundToInt(Bonus(ERogueAffix::ChainCount)), 0, 8);
    Stats.ChainRange = FMath::Clamp(Stats.ChainRange * (1.f + Bonus(ERogueAffix::ChainRange) / 100.f), 50.f, 900.f);
    Stats.ChainDamageRetention = FMath::Clamp(Stats.ChainDamageRetention + Bonus(ERogueAffix::ChainDamageRetention) / 100.f, .1f, .75f);
    Stats.SummonDamageMultiplier = FMath::Max(.05f, Stats.SummonDamageMultiplier * (1.f + Bonus(ERogueAffix::SummonDamage) / 100.f));
    Stats.SummonAttackSpeedMultiplier = FMath::Max(.05f, Stats.SummonAttackSpeedMultiplier * (1.f + Bonus(ERogueAffix::SummonAttackSpeed) / 100.f));
    Stats.SummonCapacityBonus = FMath::Max(0, Stats.SummonCapacityBonus + FMath::RoundToInt(Bonus(ERogueAffix::SummonCapacity)));
    Stats.SummonDurationMultiplier = FMath::Max(.05f, Stats.SummonDurationMultiplier * (1.f + Bonus(ERogueAffix::SummonDuration) / 100.f));
    Stats.SummonHealthMultiplier = FMath::Max(.05f, Stats.SummonHealthMultiplier * (1.f + Bonus(ERogueAffix::SummonHealth) / 100.f));
    if (WeaponType == ERogueWeapon::Sword && EquippedEffects.Contains(TEXT("Earthsplitter")))
    {
        Stats.BasicAttackDamageMultiplier *= 1.6f;
        Stats.BonusAttackRangeMultiplier *= 1.6f;
        Stats.AttackInterval *= 1.4f;
    }
    if (EquippedEffects.Contains(TEXT("PackwardensBond")))
    {
        Stats.WolfLimitOverride = 2;
        Stats.WolfDamageMultiplier = 2.f;
        Stats.WolfHealthMultiplier = 2.5f;
    }
    return Stats;
}

FRogueItem URogueProgression::GenerateItem(FRandomStream& Random, int32 ItemLevel, ERogueRarity MinimumRarity, float RarityWeightBonus) const
{
    FRogueItem Item;
    Item.Id = FGuid::NewGuid();
    Item.ItemLevel = FMath::Clamp(ItemLevel, 1, RogueProgression::MaximumItemLevel);
    Item.Slot = static_cast<ERogueSlot>(Random.RandRange(0, RogueProgression::CategoryCount-1));
    TArray<const RogueProgression::FItemBase*> Bases;
    for (const auto& Base : RogueProgression::ItemBases()) { if (Base.Slot == Item.Slot) { Bases.Add(&Base); } }
    const auto* SelectedBase = Bases[Random.RandHelper(Bases.Num())];
    Item.BaseId = SelectedBase->Id;
    Item.WeaponType = SelectedBase->Weapon;
    const int32 RarityRoll = Random.RandRange(0, 9999);
    Item.Rarity = RarityRoll < 5500 ? ERogueRarity::Common : RarityRoll < 9000 ? ERogueRarity::Magic :
        RarityRoll < 9900 ? ERogueRarity::Rare : RarityRoll < 9990 ? ERogueRarity::Unique : ERogueRarity::Legendary;
    if (FMath::IsFinite(RarityWeightBonus) && RarityWeightBonus > 0.f)
    {
        // Reuse the original draw: zero bonus leaves the complete historical RNG path untouched.
        const double Multiplier=1.0+FMath::Clamp(double(RarityWeightBonus),0.0,100.0);
        const double Pick=(double(RarityRoll)/10000.0)*(5500.0+4500.0*Multiplier);
        Item.Rarity=Pick<5500.0?ERogueRarity::Common:Pick<5500.0+3500.0*Multiplier?ERogueRarity::Magic:
            Pick<5500.0+4400.0*Multiplier?ERogueRarity::Rare:Pick<5500.0+4490.0*Multiplier?ERogueRarity::Unique:ERogueRarity::Legendary;
    }
    Item.Rarity = static_cast<ERogueRarity>(FMath::Max(static_cast<int32>(Item.Rarity), FMath::Clamp(static_cast<int32>(MinimumRarity), 0, 4)));
    if (Item.Rarity >= ERogueRarity::Unique)
    {
        TArray<FName> Catalog;
        for (const auto& Named : GetNamedEquipment()) { if (Named.Rarity == Item.Rarity) { Catalog.Add(Named.Id); } }
        return GenerateNamedItem(Random, Item.ItemLevel, Catalog[Random.RandHelper(Catalog.Num())]);
    }
    static const TCHAR* Prefixes[] = {TEXT("Weathered"), TEXT("Blessed"), TEXT("Heroic")};
    Item.Name = FString::Printf(TEXT("%s %s"), Prefixes[static_cast<int32>(Item.Rarity)], SelectedBase->Name);
    RogueProgression::RollAffixes(Item, Random);
    return Item;
}

const TArray<FRogueNamedWeaponDefinition>& URogueProgression::GetNamedEquipment()
{
    static const TArray<FRogueNamedWeaponDefinition> Definitions = []
    {
        TArray<FRogueNamedWeaponDefinition> Result;
        const auto Add = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Base, ERogueRarity Rarity, const TCHAR* Effect, const TCHAR* Description)
        {
            FRogueNamedWeaponDefinition D; D.Id = Id; D.Name = Name; D.BaseId = Base; D.Rarity = Rarity;
            D.SpecialEffectId = Effect; D.EffectDescription = Description; Result.Add(D);
        };
        Add(TEXT("StyxThorn"), TEXT("Styx Thorn"), TEXT("AshSpear"), ERogueRarity::Unique, TEXT("StyxBleed"),
            TEXT("Hits cause bleeding for 30% of basic attack damage each second for 3s. More hits refresh it; works with Rend."));
        Add(TEXT("Moonstring"), TEXT("Moonstring"), TEXT("CretanBow"), ERogueRarity::Unique, TEXT("MoonChill"),
            TEXT("Arrows slow enemies by 25% for 1.5s."));
        Add(TEXT("EmberOfHecate"), TEXT("Ember of Hecate"), TEXT("OracleStaff"), ERogueRarity::Unique, TEXT("EmberBurst"),
            TEXT("Staff blast radius +40%. Nearby enemies take 75% basic attack damage instead of 55%."));
        Add(TEXT("AegisOfDawn"), TEXT("Aegis of Dawn"), TEXT("HopliteSpear"), ERogueRarity::Legendary, TEXT("DawnNova"),
            TEXT("Every sixth basic attack releases a 180-radius burst for 100% basic attack damage."));
        Add(TEXT("ArtemisLastLight"), TEXT("Artemis' Last Light"), TEXT("CretanBow"), ERogueRarity::Legendary, TEXT("ArtemisVolley"),
            TEXT("Every fourth basic attack Echoes once after 0.2s. That Echo gains +20 percentage points of damage (70% before other Echo bonuses). Echoes cannot trigger other effects."));
        Add(TEXT("HecatesJudgment"), TEXT("Hecate's Judgment"), TEXT("OracleStaff"), ERogueRarity::Legendary, TEXT("HecateHex"),
            TEXT("Hits curse enemies for 4s, making them take 20% more damage. Curses do not stack."));
        Add(TEXT("FerrymansFang"), TEXT("Ferryman's Fang"), TEXT("RiversteelSword"), ERogueRarity::Unique, TEXT("StyxBleed"),
            TEXT("Hits cause bleeding for 30% of basic attack damage each second for 3s. More hits refresh it; works with Rend."));
        Add(TEXT("OathOfTheLost"), TEXT("Oath of the Lost"), TEXT("ExilesSword"), ERogueRarity::Legendary, TEXT("DawnNova"),
            TEXT("Every sixth basic attack releases a 180-radius burst for 100% basic attack damage."));
        Add(TEXT("Earthsplitter"), TEXT("Earthsplitter"), TEXT("RiversteelSword"), ERogueRarity::Unique, TEXT("Earthsplitter"),
            TEXT("Basic attacks deal 60% more damage and reach 60% farther. Sword sweeps 20 degrees wider. Attack cycles take 40% longer."));
        Add(TEXT("PackwardensBond"), TEXT("Packwarden's Bond"), TEXT("GorgonCharm"), ERogueRarity::Unique, TEXT("PackwardensBond"),
            TEXT("Maintain 2 bonded Alpha wolves from the start of each run. Those wolves deal 100% more damage and have 150% more health. Other wolves and summons are unaffected."));
        for(const auto& Item:RogueScarcityItems::Catalog())
            Add(*Item.Id.ToString(),Item.Name,*Item.BaseId.ToString(),Item.Rarity,*Item.Id.ToString(),Item.Description);
        return Result;
    }();
    return Definitions;
}

const TArray<FRogueNamedWeaponDefinition>& URogueProgression::GetNamedWeapons()
{
    static const TArray<FRogueNamedWeaponDefinition> Weapons = []
    {
        TArray<FRogueNamedWeaponDefinition> Result;
        for (const auto& Named : GetNamedEquipment())
            if (const auto* Base = RogueProgression::FindBase(Named.BaseId); Base && Base->Slot == ERogueSlot::Weapon) Result.Add(Named);
        return Result;
    }();
    return Weapons;
}

bool URogueProgression::HasEquippedEffect(FName EffectId) const
{
    if (EffectId.IsNone()) return false;
    for (int32 Slot = 0; Slot < GetEquipmentSlotCount(); ++Slot)
        if (const FRogueItem* Item = GetEquippedItemAtSlot(Slot); Item && Item->SpecialEffectId == EffectId) return true;
    return false;
}

FRogueItem URogueProgression::GenerateNamedItem(FRandomStream& Random, int32 ItemLevel, FName NamedId) const
{
    const auto* Named = GetNamedEquipment().FindByPredicate([&](const FRogueNamedWeaponDefinition& D) { return D.Id == NamedId; });
    if (!Named) { return FRogueItem(); }
    const auto* Base = RogueProgression::FindBase(Named->BaseId);
    if (!Base) { return FRogueItem(); }
    FRogueItem Item; Item.Id = FGuid::NewGuid(); Item.Name = Named->Name; Item.NamedId = Named->Id;
    Item.BaseId = Base->Id; Item.WeaponType = Base->Weapon; Item.Slot = Base->Slot; Item.Rarity = Named->Rarity;
    Item.SpecialEffectId = Named->SpecialEffectId; Item.ItemLevel = FMath::Clamp(ItemLevel, 1, RogueProgression::MaximumItemLevel);
    RogueProgression::RollAffixes(Item, Random);
    return Item;
}

const TArray<FRogueBoonDefinition>& URogueProgression::GetBoons()
{
    return URogueDivinity::GetDefinitions();
}

FString URogueProgression::DescribeItem(const FRogueItem& Item)
{
    return DescribeItem(Item, Item.Slot == ERogueSlot::Weapon ? Item.WeaponType : ERogueWeapon::Bow);
}

ERogueWeapon URogueProgression::GetPrimaryWeapon() const
{
    return CharacterDefinition ? CharacterDefinition->PrimaryWeapon : ERogueWeapon::Spear;
}

FString URogueProgression::DescribeItem(const FRogueItem& Item, ERogueWeapon ViewedWeapon)
{
    FString Base;
    if (const RogueProgression::FItemBase* Definition = RogueProgression::FindBase(Item.BaseId))
    {
        TArray<FString> Properties;
        if (Definition->DamagePerLevel > 0.f) { Properties.Add(FString::Printf(TEXT("+%s base damage"), *RogueNumberFormatting::Whole(Definition->DamagePerLevel * Item.ItemLevel))); }
        const float Primary = Definition->Flat + Definition->PerLevel * Item.ItemLevel;
        if (Primary > 0.f) { Properties.Add(RogueProgression::AffixDescription(Definition->Stat, Primary, ViewedWeapon)); }
        if (Definition->SecondaryFlat > 0.f) { Properties.Add(RogueProgression::AffixDescription(Definition->SecondaryStat, Definition->SecondaryFlat, ViewedWeapon)); }
        Base = TEXT("Base: ") + FString::Join(Properties, TEXT("; "));
    }
    else
    {
        switch (Item.Slot)
        {
        case ERogueSlot::Weapon: Base = FString::Printf(TEXT("Base: +%.0f damage"), RogueProgression::BaseBonus(Item)); break;
        case ERogueSlot::Armor: Base = TEXT("Base: ") + RogueProgression::AffixDescription(ERogueAffix::MaxHealth, RogueProgression::BaseBonus(Item), ViewedWeapon); break;
        case ERogueSlot::Boots: Base = TEXT("Base: ") + RogueProgression::AffixDescription(ERogueAffix::MoveSpeed, RogueProgression::BaseBonus(Item), ViewedWeapon); break;
        case ERogueSlot::Amulet: Base = TEXT("Base: ") + RogueProgression::AffixDescription(ERogueAffix::Stamina, RogueProgression::BaseBonus(Item), ViewedWeapon); break;
        }
    }
    const FString Kind = Item.Slot == ERogueSlot::Weapon ? WeaponName(Item.WeaponType) : SlotName(Item.Slot);
    FString Description = FString::Printf(TEXT("%s\n%s %s | Level %d\n%s"), *Item.Name, *RarityName(Item.Rarity), *Kind, Item.ItemLevel, *Base);
    for (const FRogueAffixRoll& Roll : Item.Affixes) { Description += TEXT("\n") + RogueProgression::AffixDescription(Roll.Type, Roll.Value, ViewedWeapon); }
    if (const auto* Named = GetNamedEquipment().FindByPredicate([&](const FRogueNamedWeaponDefinition& D) { return D.Id == Item.NamedId; }))
    { Description += TEXT("\nPower: ") + Named->EffectDescription; }
    if (Item.RerollCount > 0) { Description += FString::Printf(TEXT("\nForge: modifier %d | %d paid reroll%s"), Item.RerollSlot + 1, Item.RerollCount, Item.RerollCount == 1 ? TEXT("") : TEXT("s")); }
    return Description;
}

FString URogueProgression::AffixName(ERogueAffix Type, ERogueWeapon ViewedWeapon)
{
    Type = ResolveAffixForWeapon({Type, 1.f}, ViewedWeapon).Type;
    if (Type == ERogueAffix::ExtraProjectiles) { return TEXT("Echo"); }
    static const TCHAR* Names[] = { TEXT("Basic attack damage"), TEXT("Stamina"), TEXT("Maximum health"), TEXT("Attack speed"),
        TEXT("Movement speed"), TEXT("Critical hit chance"), TEXT("Critical hit damage"), TEXT("Extra projectiles"),
        TEXT("Enemies pierced"), TEXT("Attack and spell radius"), TEXT("Power cooldown and dodge recharge"), TEXT("Chain jumps"), TEXT("Chain jump distance"),
        TEXT("Damage kept per chain"), TEXT("Summon damage"), TEXT("Summon attack speed"), TEXT("Passive Bound Shades"),
        TEXT("Summon lifetime"), TEXT("Summon health"), TEXT("Basic attack range"),
        TEXT("Physical damage"),TEXT("Magic damage"),TEXT("Fire damage"),TEXT("Lightning damage"),TEXT("Ice damage"),TEXT("Earth damage") };
    return static_cast<uint8>(Type) < UE_ARRAY_COUNT(Names) ? Names[static_cast<uint8>(Type)] : TEXT("Unknown modifier");
}

FString URogueProgression::DescribeAffix(const FRogueAffixRoll& Roll, ERogueWeapon ViewedWeapon)
{
    return RogueProgression::AffixDescription(Roll.Type, Roll.Value, ViewedWeapon);
}

FRogueAffixRoll URogueProgression::ResolveAffixForWeapon(const FRogueAffixRoll& Roll, ERogueWeapon ViewedWeapon)
{
    FRogueAffixRoll Result = Roll;
    if (ViewedWeapon == ERogueWeapon::Sword || ViewedWeapon == ERogueWeapon::Spear)
    {
        switch (Roll.Type)
        {
        case ERogueAffix::Pierce: Result.Type = ERogueAffix::Strength; Result.Value *= 6.f; break;
        case ERogueAffix::ChainCount: Result.Type = ERogueAffix::AttackSpeed; Result.Value *= 6.f; break;
        case ERogueAffix::ChainRange: Result.Type = ERogueAffix::PrimaryAttackRange; break;
        case ERogueAffix::ChainDamageRetention: Result.Type = ERogueAffix::Strength; break;
        default: break;
        }
    }
    return Result;
}

FString URogueProgression::WeaponName(ERogueWeapon Weapon)
{
    switch (Weapon)
    {
    case ERogueWeapon::Spear: return TEXT("Spear");
    case ERogueWeapon::Bow: return TEXT("Bow");
    case ERogueWeapon::Staff: return TEXT("Staff");
    case ERogueWeapon::Sword: return TEXT("Sword");
    }
    return TEXT("Unknown");
}

FName URogueProgression::GetItemIconName(const FRogueItem& Item)
{
    if (!Item.NamedId.IsNone()) { return Item.NamedId; }
    if (RogueItemArt::HasIcon(Item.BaseId)) return Item.BaseId;
    switch (Item.Slot)
    {
    case ERogueSlot::Weapon:
        if (Item.WeaponType == ERogueWeapon::Sword) return TEXT("ExilesSword");
        return Item.WeaponType == ERogueWeapon::Bow ? FName(TEXT("BowIcon")) :
            (Item.WeaponType == ERogueWeapon::Staff ? FName(TEXT("StaffIcon")) : FName(TEXT("SpearIcon")));
    case ERogueSlot::Armor: return TEXT("ArmorIcon");
    case ERogueSlot::Boots: return TEXT("BootsIcon");
    case ERogueSlot::Amulet: return TEXT("AmuletIcon");
    }
    return TEXT("Loot");
}

FString URogueProgression::SlotName(ERogueSlot Slot)
{
    switch (Slot)
    {
    case ERogueSlot::Weapon: return TEXT("Weapon");
    case ERogueSlot::Armor: return TEXT("Armor");
    case ERogueSlot::Boots: return TEXT("Boots");
    case ERogueSlot::Amulet: return TEXT("Necklace");
    case ERogueSlot::Belt: return TEXT("Belt");
    case ERogueSlot::Gloves: return TEXT("Gloves");
    case ERogueSlot::Ring: return TEXT("Ring");
    case ERogueSlot::Head: return TEXT("Head");
    }
    return TEXT("Unknown");
}

FString URogueProgression::RarityName(ERogueRarity Rarity)
{
    switch (Rarity)
    {
    case ERogueRarity::Common: return TEXT("Common");
    case ERogueRarity::Magic: return TEXT("Magic");
    case ERogueRarity::Rare: return TEXT("Rare");
    case ERogueRarity::Unique: return TEXT("Unique");
    case ERogueRarity::Legendary: return TEXT("Legendary");
    }
    return TEXT("Unknown");
}

FLinearColor URogueProgression::RarityColor(ERogueRarity Rarity)
{
    switch (Rarity)
    {
    case ERogueRarity::Common: return FLinearColor(.72f, .75f, .72f);
    case ERogueRarity::Magic: return FLinearColor(.3f, .7f, 1.f);
    case ERogueRarity::Rare: return FLinearColor(1.f, .76f, .25f);
    case ERogueRarity::Unique: return FLinearColor(1.f, .38f, .075f);
    case ERogueRarity::Legendary: return FLinearColor(1.f, .12f, .16f);
    }
    return FLinearColor::White;
}
