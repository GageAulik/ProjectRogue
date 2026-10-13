#include "RogueDealer.h"
#include "RogueProgression.h"
#include "Misc/ConfigCacheIni.h"

namespace RogueDealer
{
FConfig Config()
{
    FConfig Result;
    if(GConfig)
    {
        const TCHAR* Section=TEXT("ShadyDealer");
        GConfig->GetInt(Section,TEXT("StockCount"),Result.StockCount,GGameIni);
        GConfig->GetInt(Section,TEXT("RefreshCostObols"),Result.RefreshCostObols,GGameIni);
        GConfig->GetInt(Section,TEXT("MinimumItemLevel"),Result.MinimumItemLevel,GGameIni);
        GConfig->GetInt(Section,TEXT("MaximumItemLevel"),Result.MaximumItemLevel,GGameIni);
        GConfig->GetInt(Section,TEXT("LevelSpread"),Result.LevelSpread,GGameIni);
        GConfig->GetFloat(Section,TEXT("PricePerItemLevel"),Result.PricePerItemLevel,GGameIni);
        GConfig->GetFloat(Section,TEXT("MinimumSurvivalSeconds"),Result.MinimumSurvivalSeconds,GGameIni);
        GConfig->GetInt(Section,TEXT("MinimumKills"),Result.MinimumKills,GGameIni);
        const TCHAR* Names[]={TEXT("Common"),TEXT("Magic"),TEXT("Rare"),TEXT("Unique"),TEXT("Legendary")};
        for(int32 I=0;I<5;++I)
        {
            GConfig->GetInt(Section,*(FString(Names[I])+TEXT("Weight")),Result.RarityWeights[I],GGameIni);
            GConfig->GetInt(Section,*(FString(Names[I])+TEXT("Price")),Result.BasePrices[I],GGameIni);
            Result.RarityWeights[I]=FMath::Clamp(Result.RarityWeights[I],0,1000000);
            Result.BasePrices[I]=FMath::Clamp(Result.BasePrices[I],1,10000000);
        }
    }
    Result.StockCount=FMath::Clamp(Result.StockCount,1,6);
    Result.RefreshCostObols=FMath::Clamp(Result.RefreshCostObols,1,1000000000);
    Result.MinimumItemLevel=FMath::Clamp(Result.MinimumItemLevel,1,20);
    Result.MaximumItemLevel=FMath::Clamp(Result.MaximumItemLevel,Result.MinimumItemLevel,20);
    Result.LevelSpread=FMath::Clamp(Result.LevelSpread,0,10);
    Result.PricePerItemLevel=FMath::IsFinite(Result.PricePerItemLevel)?FMath::Clamp(Result.PricePerItemLevel,0.f,2.f):.07f;
    Result.MinimumSurvivalSeconds=FMath::IsFinite(Result.MinimumSurvivalSeconds)?FMath::Clamp(Result.MinimumSurvivalSeconds,60.f,900.f):120.f;
    Result.MinimumKills=FMath::Clamp(Result.MinimumKills,1,10000);
    return Result;
}

ERogueRarity PickRarity(FRandomStream& Random,const FConfig& Settings)
{
    int64 Total=0;for(int32 Weight:Settings.RarityWeights)Total+=FMath::Clamp(Weight,0,1000000);
    if(Total<=0)return ERogueRarity::Common;
    const int64 Roll=Random.RandRange(0,int32(Total)-1);
    int64 Upper=0;for(int32 I=0;I<5;++I){Upper+=FMath::Clamp(Settings.RarityWeights[I],0,1000000);if(Roll<Upper)return static_cast<ERogueRarity>(I);}
    return ERogueRarity::Common;
}

int32 Price(const FRogueItem& Item,const FConfig& Settings)
{
    const int32 Base=FMath::Clamp(Settings.BasePrices[FMath::Clamp(int32(Item.Rarity),0,4)],1,10000000);
    const float Growth=FMath::IsFinite(Settings.PricePerItemLevel)?FMath::Clamp(Settings.PricePerItemLevel,0.f,2.f):.07f;
    return int32(FMath::Clamp<int64>(FMath::RoundToInt64(double(Base)*(1.+FMath::Max(0,Item.ItemLevel-1)*Growth)),1,1000000000));
}

bool Qualifies(float SurvivalSeconds,int32 Kills,bool bVictory,const FConfig& Settings)
{
    return FMath::IsFinite(SurvivalSeconds)&&SurvivalSeconds>=Settings.MinimumSurvivalSeconds&&
        (bVictory||Kills>=Settings.MinimumKills);
}

bool IsValidStock(const FRogueDealerStock& Stock)
{
    if(!Stock.RotationId.IsValid())return Stock.Offers.IsEmpty()&&!Stock.LastRefreshRunId.IsValid();
    if(Stock.Offers.IsEmpty()||Stock.Offers.Num()>6)return false;
    TSet<FGuid> Ids;
    for(const auto& Offer:Stock.Offers)
    {
        if(!Offer.Item.Id.IsValid()||Ids.Contains(Offer.Item.Id)||Offer.Price<=0||Offer.Price>1000000000||
            Offer.Item.ItemLevel<1||Offer.Item.ItemLevel>20||Offer.Item.Name.IsEmpty()||Offer.Item.BaseId.IsNone()||
            int32(Offer.Item.Rarity)>int32(ERogueRarity::Legendary))return false;
        Ids.Add(Offer.Item.Id);
    }
    return true;
}

FRogueDealerStock GenerateStock(const URogueProgression& Profile,FRandomStream& Random,int32 CharacterLevel,const FConfig& Settings)
{
    FRogueDealerStock Result;Result.RotationId=FGuid::NewGuid();
    const int32 Center=FMath::Clamp(1+(CharacterLevel-1)/3,Settings.MinimumItemLevel,Settings.MaximumItemLevel);
    for(int32 I=0;I<FMath::Clamp(Settings.StockCount,1,6);++I)
    {
        const ERogueRarity Rarity=PickRarity(Random,Settings);
        const int32 Level=Random.RandRange(FMath::Max(Settings.MinimumItemLevel,Center-Settings.LevelSpread),
            FMath::Min(Settings.MaximumItemLevel,Center+Settings.LevelSpread));
        FRogueItem Item;
        if(Rarity>=ERogueRarity::Unique)
        {
            TArray<FName> Named;for(const auto& Definition:URogueProgression::GetNamedEquipment())
                if(Definition.Rarity==Rarity)Named.Add(Definition.Id);
            if(Named.IsEmpty())return FRogueDealerStock();
            Item=Profile.GenerateNamedItem(Random,Level,Named[Random.RandHelper(Named.Num())]);
        }
        else
        {
            // Use production item generation and its affix/base rules. Reject
            // its independent rarity promotion so dealer weights remain exact.
            for(int32 Attempt=0;Attempt<128;++Attempt)
            {Item=Profile.GenerateItem(Random,Level,Rarity);if(Item.Rarity==Rarity)break;}
            if(Item.Rarity!=Rarity)return FRogueDealerStock();
        }
        FRogueDealerOffer Offer;Offer.Item=MoveTemp(Item);Offer.Price=Price(Offer.Item,Settings);Result.Offers.Add(MoveTemp(Offer));
    }
    return IsValidStock(Result)?Result:FRogueDealerStock();
}
}
