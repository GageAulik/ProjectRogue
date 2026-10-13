#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RogueTypes.h"
#include "RogueSanctuaryUpgrades.h"
#include "RogueQuests.h"
#include "RogueDealer.h"
#include "RogueProgression.generated.h"

class URogueCharacterDefinition;

enum class ERogueSalvageBatch : uint8 { Common, Magic, Rare, All };

struct FRogueSalvageFilter
{
    // Same category/rarity values as GetInventoryView; -1 means all.
    int32 SlotFilter=-1;
    int32 RarityFilter=-1;
    bool bFavoritesOnly=false;
};

struct FRogueSalvageQuote
{
    FRogueSalvageFilter Filter;
    ERogueSalvageBatch Batch=ERogueSalvageBatch::All;
    TArray<FGuid> ItemIds;
    int64 Obols=0;
    FString Reason;
    bool CanSalvage() const { return Reason.IsEmpty()&&!ItemIds.IsEmpty()&&Obols>0; }
};

UCLASS()
class PROJECTROGUE_API URogueProgression : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    static URogueProgression* CreateTransientProfile(UObject* Outer);
    bool IsPersistentProfile() const { return !SaveSlot.IsEmpty(); }

    UPROPERTY(BlueprintReadOnly) TArray<FRogueItem> Inventory;
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> Equipped;
    UPROPERTY(BlueprintReadOnly) TArray<int32> TalentRanks;
    UPROPERTY(BlueprintReadOnly) int32 Obols = 0;
    UPROPERTY(BlueprintReadOnly) bool LastSaveSucceeded = true;

    const FRogueQuestSaveData& GetQuestState() const { return QuestState; }
    bool RecordQuestProgress(const FRogueQuestRunSnapshot& Snapshot,bool bFlush=false);
    bool IsExpeditionUnlocked(FName MapId) const;
    bool RecordExpeditionVictory(FName MapId);
    bool IsLocalAchievementUnlocked(FName AchievementId) const;
    int32 DeliverQuestAchievements(IRogueAchievementSink& Sink);
    const FRogueDealerStock& GetDealerStock() const { return DealerStock; }
    bool EnsureDealerStock();
    FString GetDealerPurchaseReason(int32 OfferIndex) const;
    bool PurchaseDealerOffer(int32 OfferIndex,const FGuid& ExpectedRotation);
    int32 GetDealerRefreshCost() const;
    FString GetDealerRefreshReason() const;
    bool RefreshDealerStock(const FGuid& ExpectedRotation);

    FRogueStats CalculateStats(const TArray<int32>& BoonRanks) const;
    FRogueStats CalculateStatsWithItem(int32 InventoryIndex, const TArray<int32>& BoonRanks, int32 TargetSlot = INDEX_NONE) const;
    FRogueItem GenerateItem(FRandomStream& Random, int32 ItemLevel, ERogueRarity MinimumRarity = ERogueRarity::Common, float RarityWeightBonus = 0.f) const;
    int32 GetDifficultyUnlockedRank(FName Id) const;
    int32 GetDifficultySelectedRank(FName Id) const;
    int32 GetDifficultyPurchaseCost(FName Id) const;
    FString GetDifficultyPurchaseReason(FName Id) const;
    bool PurchaseDifficultyRank(FName Id);
    int32 GetDifficultyRefundAmount(FName Id) const;
    FString GetDifficultyRefundReason(FName Id) const;
    bool RefundDifficultyRank(FName Id);
    // Compatibility query only. Rank changes must use the priced purchase/refund transactions.
    bool SelectDifficultyRank(FName Id, int32 Rank);
    FRogueDifficultyEffects GetDifficultyEffects() const;
    int32 GetBlessingCapacity(FName CharacterId, FName Id) const;
    int32 GetBlessingPurchaseCost(FName CharacterId, FName Id) const;
    FString GetBlessingPurchaseReason(FName CharacterId, FName Id) const;
    bool PurchaseBlessingCapacity(FName CharacterId, FName Id);
    bool EquipItem(int32 InventoryIndex, int32 TargetSlot = INDEX_NONE);
    bool CanEquipItem(int32 InventoryIndex, int32 TargetSlot = INDEX_NONE) const;
    FString GetItemEquipLockReason(int32 InventoryIndex, int32 TargetSlot = INDEX_NONE) const;
    FString GetItemCompatibilityReason(int32 InventoryIndex) const;
    bool IsItemCompatible(int32 InventoryIndex) const { return GetItemCompatibilityReason(InventoryIndex).IsEmpty(); }
    int32 ResolveEquipSlot(int32 InventoryIndex, int32 PreferredSlot = INDEX_NONE) const;
    bool UnequipSlot(int32 Slot);
    bool CanUnequipSlot(int32 Slot) const;
    static constexpr int32 GetEquipmentSlotCount() { return 9; }
    static ERogueSlot EquipmentSlotCategory(int32 Slot);
    static FString EquipmentSlotName(int32 Slot);
    const FRogueItem* GetEquippedItemAtSlot(int32 Slot) const;
    bool BuyTalent(int32 TalentIndex);
    bool CanBuyTalent(int32 TalentIndex) const;
    FString GetTalentLockReason(int32 TalentIndex) const;
    bool HasTalent(FName TalentId) const;
    int32 GetTalentRank(FName TalentId) const;
    int32 GetCharacterLevel(FName CharacterId = NAME_None) const;
    int64 GetCharacterExperience(FName CharacterId = NAME_None) const;
    int32 GetEarnedTalentPoints(FName CharacterId = NAME_None) const;
    int32 GetSpentTalentPoints(FName CharacterId = NAME_None) const;
    int32 GetAvailableTalentPoints(FName CharacterId = NAME_None) const;
    int32 GetEarlierTierSpentPoints(int32 Tier) const;
    int32 GetBranchSpentPoints(const FString& Branch, int32 BeforeTier = MAX_int32) const;
    static constexpr int32 GetCharacterLevelLimit() { return 50; }
    static constexpr int32 CurrentTalentRulesRevision = 1;
    static int64 GetExperienceForCharacterLevel(int32 Level);
    static int32 CharacterLevelFromExperience(int64 Experience);
    TArray<int32> GetActiveTalentIndices() const;
    int32 GetTalentAllocationCount() const;
    int32 GetTalentAllocationLimit() const { return GetEarnedTalentPoints(); }
    int32 GetKeystoneAllocationCount() const;
    // Compatibility only: keystones use the same earned-point budget as all talents.
    static constexpr int32 GetKeystoneAllocationLimit() { return GetCharacterLevelLimit(); }
    static int32 FindTalentIndex(FName TalentId);
    const URogueCharacterDefinition* GetCharacterDefinition() const;
    FName GetActiveCharacterId() const { return ActiveCharacterId; }
    bool SelectCharacter(FName CharacterId);
    bool BuyCharacterTalent(FName CharacterId, int32 TalentIndex);
    bool RespecCharacterTalents(FName CharacterId);
    // Detached snapshots never switch the owner's active character or write a save.
    // Recreate after a successful owner transaction; item actions resolve fresh GUIDs.
    URogueProgression* CreateCharacterView(FName CharacterId);
    bool EquipCharacterItem(FName CharacterId, const FGuid& ItemId, int32 TargetSlot = INDEX_NONE);
    bool UnequipCharacterSlot(FName CharacterId, int32 Slot);
    bool SetCharacterItemFavorite(FName CharacterId, const FGuid& ItemId, bool bFavorite);
    bool SetCharacterItemLocked(FName CharacterId, const FGuid& ItemId, bool bLocked);
    bool SalvageCharacterItem(FName CharacterId, const FGuid& ItemId);
    bool BeginCharacterReroll(FName CharacterId, const FGuid& ItemId, int32 AffixIndex);
    bool ResolveCharacterReroll(FName CharacterId, const FGuid& TransactionId, bool bAcceptNew);
    static TArray<const URogueCharacterDefinition*> GetAvailableCharacters();
    static bool IsCharacterDefinitionUsable(const URogueCharacterDefinition& Definition);
    int32 GetRespecCost() const;
    int32 GetRespecRefund() const;
    bool RespecTalents();
    int32 GetSalvageValue(int32 InventoryIndex) const;
    bool SalvageItem(int32 InventoryIndex);
    bool IsItemEquipped(int32 InventoryIndex) const;
    bool IsItemEquippedByAnyCharacter(int32 InventoryIndex) const;
    bool CanSalvageItem(int32 InventoryIndex) const;
    FString GetSalvageItemReason(const FGuid& ItemId) const;
    // The UI stores the precise GUID while confirming a Unique/Legendary item.
    bool SalvageItemById(const FGuid& ItemId,bool bConfirmHighRarity=false,FString* OutReason=nullptr);
    FRogueSalvageQuote GetSalvageQuote(const FRogueSalvageFilter& Filter,ERogueSalvageBatch Batch) const;
    bool SalvageQuotedItems(const FRogueSalvageQuote& Quote,FString* OutReason=nullptr);
    bool SetItemFavorite(int32 InventoryIndex, bool bFavorite);
    bool SetItemLocked(int32 InventoryIndex, bool bLocked);
    int32 FindItemIndex(const FGuid& ItemId) const;
    TArray<int32> GetInventoryView(ERogueInventorySort Sort = ERogueInventorySort::Newest, int32 SlotFilter = -1,
        int32 RarityFilter = -1, bool bFavoritesOnly = false) const;
    int32 GetRerollCost(int32 InventoryIndex) const;
    // Pool remains available when unaffordable. An empty lock reason means the purchase is valid now.
    TArray<FRogueRerollOption> GetRerollOptions(int32 InventoryIndex, int32 AffixIndex) const;
    FString GetRerollLockReason(int32 InventoryIndex, int32 AffixIndex) const;
    bool BeginReroll(int32 InventoryIndex, int32 AffixIndex);
    bool HasPendingReroll() const { return PendingReroll.TransactionId.IsValid(); }
    bool HasAnyPendingReroll() const;
    const FRoguePendingReroll& GetPendingReroll() const { return PendingReroll; }
    bool ResolveReroll(const FGuid& TransactionId, bool bAcceptNew);
    bool AwardRun(const FGuid& RunId, int32 Currency, const TArray<FRogueItem>& Loot,
        int64 CharacterExperienceEarned = 0, FName RunCharacterId = NAME_None,
        float SurvivalSeconds=0.f,int32 Kills=0,bool bVictory=false);
    bool Save();
    const FRogueItem* GetEquippedItem(ERogueSlot Slot) const;
    bool HasEquippedEffect(FName EffectId) const;

    static const TArray<FRogueBoonDefinition>& GetBoons();
    static const TArray<FRogueTalentDefinition>& GetTalents();
    static FString DescribeTalentRank(int32 TalentIndex, int32 Rank);
    static FString DescribeItem(const FRogueItem& Item);
    static FString DescribeItem(const FRogueItem& Item, ERogueWeapon ViewedWeapon);
    ERogueWeapon GetPrimaryWeapon() const;
    static FString SlotName(ERogueSlot Slot);
    static FString RarityName(ERogueRarity Rarity);
    static FLinearColor RarityColor(ERogueRarity Rarity);
    static FString WeaponName(ERogueWeapon Weapon);
    static FName GetItemIconName(const FRogueItem& Item);
    static FString AffixName(ERogueAffix Type, ERogueWeapon ViewedWeapon = ERogueWeapon::Bow);
    static FString DescribeAffix(const FRogueAffixRoll& Roll, ERogueWeapon ViewedWeapon = ERogueWeapon::Bow);
    static FRogueAffixRoll ResolveAffixForWeapon(const FRogueAffixRoll& Roll, ERogueWeapon ViewedWeapon);
    // The legacy definition type remains stable; this catalog includes accessories.
    static const TArray<FRogueNamedWeaponDefinition>& GetNamedEquipment();
    static const TArray<FRogueNamedWeaponDefinition>& GetNamedWeapons();
    FRogueItem GenerateNamedItem(FRandomStream& Random, int32 ItemLevel, FName NamedId) const;

private:
    void ResetProfile();
    bool LoadProfile();
    bool CanManageLoadout() const;
    FRogueStats CalculateStatsForLoadout(const TArray<int32>& BoonRanks, const FRogueItem* OverrideItem, int32 OverrideSlot = INDEX_NONE) const;
    bool ApplyCharacterChange(FName CharacterId, TFunctionRef<bool(URogueProgression&)> Operation);
    void StoreActiveCharacter();
    void RestoreCharacter(const FRogueCharacterSaveData& Data);
    FRogueCharacterSaveData CreateCharacterProfile(const URogueCharacterDefinition& Definition) const;
    void RebuildTalentRanks();
    void PrepareDealerRunRefresh(const FGuid& RunId,float SurvivalSeconds,int32 Kills,bool bVictory);
    bool CommitSalvageItems(const TArray<FGuid>& ItemIds,int64 ExpectedObols,FString* OutReason);

    UPROPERTY() TObjectPtr<URogueCharacterDefinition> CharacterDefinition;
    UPROPERTY() TArray<FRogueCharacterSaveData> CharacterProfiles;
    UPROPERTY() TArray<FRogueCharacterSaveData> PreviewProfiles;
    UPROPERTY() TArray<FRogueTalentPurchase> TalentPurchases;
    UPROPERTY() int64 CharacterExperience = 0;
    UPROPERTY() FRoguePendingReroll PendingReroll;
    UPROPERTY() TArray<FRogueSanctuaryUpgradeRank> DifficultyUpgrades;
    UPROPERTY() TArray<FRogueSanctuaryUpgradeRank> BlessingUpgrades;
    UPROPERTY() FRogueQuestSaveData QuestState;
    UPROPERTY() FRogueDealerStock DealerStock;
    FName ActiveCharacterId;

    // An empty slot is deliberately nonpersistent; NewObject in tests cannot touch a player's save.
    FString SaveSlot;
    TSet<FGuid> RewardedRuns;
    bool bSaveBlocked = false;

    friend class FRogueStatsTest;
    friend class FRogueLootTest;
    friend class FRogueSaveTest;
    friend class FRogueLoadoutTest;
    friend class FRogueTalentGraphTest;
    friend class FRogueCharacterFoundationTest;
    friend class FRogueCraftingTest;
    friend class FRogueNamedGearTest;
    friend class FRogueScarcityItemCatalogTest;
    friend class FRogueCurrentProfileTest;
    friend class FRogueEquipmentExpansionTest;
    friend class FRogueEquipmentMigrationTest;
    friend class FRogueHelmIntegrationTest;
    friend class URogueBalanceSubsystem;
    friend class URogueScarcityVisualAudit;
    friend class FRogueWolfFoundationTest;
    friend class FRogueSanctuaryUpgradeTest;
    friend class FRogueRestlessHostTest;
    friend class FRogueSanctuaryUpgradeMigrationTest;
    friend class FRogueDifficultyRefundMigrationTest;
    friend class FRogueDifficultyRunLockTest;
    friend class FRogueCharacterLevelTest;
    friend class FRogueRankedTalentTest;
    friend class FRogueHistoricalTalentRanksTest;
    friend class FRogueTalentLevelMigrationTest;
    friend class FRogueCharacterExperienceMigrationTest;
    friend class FRogueCopiedProfileMigrationAudit;
    friend class FRogueFullAuditCopiedProfileRoundTripTest;
    friend class FRogueSharedInventoryTest;
    friend class FRogueSharedInventoryMigrationTest;
    friend class FRogueQuestPersistenceTest;
    friend class URogueQuestBoardAudit;
    friend class URogueUnifiedUIAuditSubsystem;
    friend class URogueQuestMasteryAudit;
    friend class FRogueAshenProgressionTest;
    friend class FRogueCausewaySavedBoardsTest;
    friend class FRogueQuestTerminalRetryTest;
    friend class FRogueDealerTransactionTest;
    friend class FRogueDealerPersistenceTest;
    friend class FRogueDealerRefreshTest;
    friend class FRogueSalvageTransactionsTest;
};
