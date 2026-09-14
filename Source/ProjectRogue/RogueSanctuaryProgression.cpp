#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"

namespace
{
    int32 OwnedRank(const TArray<FRogueSanctuaryUpgradeRank>& Ranks,FName Id)
    {
        const auto* Found=Ranks.FindByPredicate([Id](const auto& R){return R.UpgradeId==Id;});
        return Found?Found->Rank:0;
    }
    void AddRank(TArray<FRogueSanctuaryUpgradeRank>& Ranks,FName Id)
    {
        if(auto* Found=Ranks.FindByPredicate([Id](const auto& R){return R.UpgradeId==Id;})) ++Found->Rank;
        else { FRogueSanctuaryUpgradeRank Rank; Rank.UpgradeId=Id; Rank.Rank=1; Ranks.Add(Rank); }
    }
}

int32 URogueProgression::GetDifficultyUnlockedRank(FName Id) const
{ return RogueSanctuaryUpgrades::FindDifficulty(Id)?OwnedRank(DifficultyUpgrades,Id):0; }

int32 URogueProgression::GetDifficultySelectedRank(FName Id) const
{ return GetDifficultyUnlockedRank(Id); }

int32 URogueProgression::GetDifficultyPurchaseCost(FName Id) const
{
    const auto* D=RogueSanctuaryUpgrades::FindDifficulty(Id);
    const int32 Rank=GetDifficultyUnlockedRank(Id);
    return D&&D->RankCosts.IsValidIndex(Rank)?D->RankCosts[Rank]:INDEX_NONE;
}

FString URogueProgression::GetDifficultyPurchaseReason(FName Id) const
{
    if(!RogueSanctuaryUpgrades::FindDifficulty(Id)) return TEXT("Unknown difficulty upgrade.");
    if(bSaveBlocked) return TEXT("The profile cannot be saved.");
    if(!CanManageLoadout()) return TEXT("Return to the sanctuary to buy upgrades.");
    const int32 Cost=GetDifficultyPurchaseCost(Id);
    if(Cost<0) return TEXT("Max rank.");
    if(Obols<Cost) return TEXT("Not enough obols.");
    return FString();
}

bool URogueProgression::PurchaseDifficultyRank(FName Id)
{
    if(!GetDifficultyPurchaseReason(Id).IsEmpty()) return false;
    const auto Previous=DifficultyUpgrades; const int32 PreviousObols=Obols;
    const int32 Price=GetDifficultyPurchaseCost(Id);
    Obols-=Price; AddRank(DifficultyUpgrades,Id);
    auto& Row=*DifficultyUpgrades.FindByPredicate([Id](const auto& R){return R.UpgradeId==Id;});
    Row.SelectedRank=Row.Rank; Row.PaidCosts.Add(Price);
    if(Save()) return true;
    DifficultyUpgrades=Previous; Obols=PreviousObols; return false;
}

int32 URogueProgression::GetDifficultyRefundAmount(FName Id) const
{
    if(!RogueSanctuaryUpgrades::FindDifficulty(Id)) return INDEX_NONE;
    const auto* Row=DifficultyUpgrades.FindByPredicate([Id](const auto& R){return R.UpgradeId==Id;});
    return Row&&Row->Rank>0&&Row->PaidCosts.Num()==Row->Rank?Row->PaidCosts.Last():INDEX_NONE;
}

FString URogueProgression::GetDifficultyRefundReason(FName Id) const
{
    if(!RogueSanctuaryUpgrades::FindDifficulty(Id)) return TEXT("Unknown difficulty upgrade.");
    if(bSaveBlocked) return TEXT("The profile cannot be saved.");
    if(!CanManageLoadout()) return TEXT("Return to the sanctuary to remove upgrades.");
    if(GetDifficultyUnlockedRank(Id)<=0) return TEXT("No rank to remove.");
    const int32 Refund=GetDifficultyRefundAmount(Id);
    if(Refund<0) return TEXT("The upgrade's purchase record is unavailable.");
    if(int64(Obols)+Refund>1000000000LL) return TEXT("Not enough room for the full obol refund.");
    return FString();
}

bool URogueProgression::RefundDifficultyRank(FName Id)
{
    if(!GetDifficultyRefundReason(Id).IsEmpty()) return false;
    const auto Previous=DifficultyUpgrades; const int32 PreviousObols=Obols;
    Obols+=GetDifficultyRefundAmount(Id);
    const int32 Index=DifficultyUpgrades.IndexOfByPredicate([Id](const auto& R){return R.UpgradeId==Id;});
    auto& Row=DifficultyUpgrades[Index]; --Row.Rank; Row.SelectedRank=Row.Rank; Row.PaidCosts.Pop();
    if(Row.Rank==0) DifficultyUpgrades.RemoveAt(Index);
    if(Save()) return true;
    DifficultyUpgrades=Previous; Obols=PreviousObols; return false;
}

bool URogueProgression::SelectDifficultyRank(FName Id,int32 Rank)
{
    return !bSaveBlocked&&CanManageLoadout()&&RogueSanctuaryUpgrades::FindDifficulty(Id)&&Rank==GetDifficultyUnlockedRank(Id);
}

FRogueDifficultyEffects URogueProgression::GetDifficultyEffects() const
{
    FRogueDifficultyEffects Result;
    for(const auto& Row:DifficultyUpgrades)
        if(const auto* D=RogueSanctuaryUpgrades::FindDifficulty(Row.UpgradeId))
            RogueSanctuaryUpgrades::AddDifficultyRank(Result,*D,Row.Rank);
    return Result;
}

int32 URogueProgression::GetBlessingCapacity(FName CharacterId,FName Id) const
{
    const auto* D=RogueSanctuaryUpgrades::FindBlessing(Id);
    if(!D || !URogueCharacterConfiguration::FindDefinition(CharacterId)) return 0;
    if(CharacterId==ActiveCharacterId) return D->BaseCapacity+OwnedRank(BlessingUpgrades,Id);
    const auto* Character=CharacterProfiles.FindByPredicate([CharacterId](const auto& Row){return Row.CharacterId==CharacterId;});
    return D->BaseCapacity+(Character?OwnedRank(Character->BlessingUpgrades,Id):0);
}

int32 URogueProgression::GetBlessingPurchaseCost(FName CharacterId,FName Id) const
{
    const auto* D=RogueSanctuaryUpgrades::FindBlessing(Id);
    if(!D || !URogueCharacterConfiguration::FindDefinition(CharacterId)) return INDEX_NONE;
    const int32 Rank=GetBlessingCapacity(CharacterId,Id)-D->BaseCapacity;
    return D->RankCosts.IsValidIndex(Rank)?D->RankCosts[Rank]:INDEX_NONE;
}

FString URogueProgression::GetBlessingPurchaseReason(FName CharacterId,FName Id) const
{
    if(!RogueSanctuaryUpgrades::FindBlessing(Id) || !URogueCharacterConfiguration::FindDefinition(CharacterId)) return TEXT("Unknown blessing upgrade or character.");
    if(bSaveBlocked) return TEXT("The profile cannot be saved.");
    if(!CanManageLoadout()) return TEXT("Return to the sanctuary to buy upgrades.");
    const int32 Cost=GetBlessingPurchaseCost(CharacterId,Id);
    if(Cost<0) return TEXT("All ranks unlocked.");
    if(Obols<Cost) return TEXT("Not enough obols.");
    return FString();
}

bool URogueProgression::PurchaseBlessingCapacity(FName CharacterId,FName Id)
{
    if(!GetBlessingPurchaseReason(CharacterId,Id).IsEmpty()) return false;
    if(CharacterId!=ActiveCharacterId)
        return ApplyCharacterChange(CharacterId,[Id](URogueProgression& Profile){return Profile.PurchaseBlessingCapacity(Profile.ActiveCharacterId,Id);});
    const auto Previous=BlessingUpgrades; const int32 PreviousObols=Obols;
    Obols-=GetBlessingPurchaseCost(CharacterId,Id); AddRank(BlessingUpgrades,Id);
    if(Save()) return true;
    BlessingUpgrades=Previous; Obols=PreviousObols; StoreActiveCharacter(); return false;
}
