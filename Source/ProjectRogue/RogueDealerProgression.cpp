#include "RogueProgression.h"
#include "RogueDealer.h"
#include "RogueCharacterDefinition.h"

namespace
{
int32 DealerAccountLevel(const URogueProgression& Profile)
{
    int32 Level=1;for(const auto* Character:URogueProgression::GetAvailableCharacters())
        if(Character)Level=FMath::Max(Level,Profile.GetCharacterLevel(Character->CharacterId));
    return Level;
}
}

bool URogueProgression::EnsureDealerStock()
{
    if(DealerStock.RotationId.IsValid())return RogueDealer::IsValidStock(DealerStock);
    if(bSaveBlocked||!CanManageLoadout())return false;
    const FRogueDealerStock Previous=DealerStock;
    FRandomStream Random(FGuid::NewGuid().A);
    DealerStock=RogueDealer::GenerateStock(*this,Random,DealerAccountLevel(*this),RogueDealer::Config());
    if(DealerStock.RotationId.IsValid()&&Save())return true;
    DealerStock=Previous;return false;
}

FString URogueProgression::GetDealerPurchaseReason(int32 OfferIndex) const
{
    if(bSaveBlocked)return TEXT("Purchases are unavailable while this profile cannot be saved.");
    if(!CanManageLoadout())return TEXT("Visit the Shady Dealer in the sanctuary.");
    if(!DealerStock.RotationId.IsValid()||!DealerStock.Offers.IsValidIndex(OfferIndex))return TEXT("This offer is unavailable.");
    const FRogueDealerOffer& Offer=DealerStock.Offers[OfferIndex];
    if(Offer.bSold)return TEXT("Sold");
    if(FindItemIndex(Offer.Item.Id)!=INDEX_NONE)return TEXT("This item is already in your shared collection.");
    if(Offer.Price<=0)return TEXT("This offer is unavailable.");
    if(Obols<Offer.Price)return TEXT("Not enough obols.");
    return FString();
}

bool URogueProgression::PurchaseDealerOffer(int32 OfferIndex,const FGuid& ExpectedRotation)
{
    if(!ExpectedRotation.IsValid()||DealerStock.RotationId!=ExpectedRotation||!GetDealerPurchaseReason(OfferIndex).IsEmpty())return false;
    const int32 PreviousObols=Obols,PreviousCount=Inventory.Num();
    FRogueDealerOffer& Offer=DealerStock.Offers[OfferIndex];
    Obols-=Offer.Price;Inventory.Add(Offer.Item);Offer.bSold=true;
    if(Save())return true;
    Obols=PreviousObols;Inventory.SetNum(PreviousCount);DealerStock.Offers[OfferIndex].bSold=false;
    return false;
}

int32 URogueProgression::GetDealerRefreshCost() const
{
    return RogueDealer::Config().RefreshCostObols;
}

FString URogueProgression::GetDealerRefreshReason() const
{
    if(bSaveBlocked)return TEXT("Refresh is unavailable while this profile cannot be saved.");
    if(!CanManageLoadout())return TEXT("Visit the Shady Dealer in the sanctuary.");
    if(!DealerStock.RotationId.IsValid()||!RogueDealer::IsValidStock(DealerStock))return TEXT("The dealer's stock is unavailable.");
    const int32 Cost=GetDealerRefreshCost();
    if(Obols<Cost)return FString::Printf(TEXT("Requires %d more obols."),Cost-Obols);
    return FString();
}

bool URogueProgression::RefreshDealerStock(const FGuid& ExpectedRotation)
{
    // A quoted rotation may be paid for only once. Replayed clicks cannot
    // replace newly committed offers or spend the same quote a second time.
    if(!ExpectedRotation.IsValid()||ExpectedRotation!=DealerStock.RotationId||!GetDealerRefreshReason().IsEmpty())return false;
    const auto Settings=RogueDealer::Config();
    const FRogueDealerStock Previous=DealerStock;
    const int32 PreviousObols=Obols;
    FRandomStream Random(FGuid::NewGuid().A);
    FRogueDealerStock Next=RogueDealer::GenerateStock(*this,Random,DealerAccountLevel(*this),Settings);
    if(!Next.RotationId.IsValid())return false;
    // Manual purchases must not erase the last free run-refresh receipt.
    Next.LastRefreshRunId=Previous.LastRefreshRunId;
    DealerStock=MoveTemp(Next);Obols-=Settings.RefreshCostObols;
    if(Save())return true;
    DealerStock=Previous;Obols=PreviousObols;
    return false;
}

void URogueProgression::PrepareDealerRunRefresh(const FGuid& RunId,float SurvivalSeconds,int32 Kills,bool bVictory)
{
    const auto Settings=RogueDealer::Config();
    if(!RunId.IsValid()||DealerStock.LastRefreshRunId==RunId||!RogueDealer::Qualifies(SurvivalSeconds,Kills,bVictory,Settings))return;
    FRandomStream Random(GetTypeHash(RunId));
    FRogueDealerStock Next=RogueDealer::GenerateStock(*this,Random,DealerAccountLevel(*this),Settings);
    if(!Next.RotationId.IsValid())return;
    Next.LastRefreshRunId=RunId;DealerStock=MoveTemp(Next);
}
