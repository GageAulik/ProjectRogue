#pragma once
#include "CoreMinimal.h"
#include "RogueTypes.h"
#include "RogueDealer.generated.h"

class URogueProgression;

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueDealerOffer
{
    GENERATED_BODY()
    UPROPERTY(SaveGame,BlueprintReadOnly) FRogueItem Item;
    UPROPERTY(SaveGame,BlueprintReadOnly) int32 Price=0;
    UPROPERTY(SaveGame,BlueprintReadOnly) bool bSold=false;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueDealerStock
{
    GENERATED_BODY()
    UPROPERTY(SaveGame,BlueprintReadOnly) FGuid RotationId;
    UPROPERTY(SaveGame,BlueprintReadOnly) TArray<FRogueDealerOffer> Offers;
    UPROPERTY(SaveGame,BlueprintReadOnly) FGuid LastRefreshRunId;
};

namespace RogueDealer
{
struct FConfig
{
    int32 StockCount=6;
    int32 RarityWeights[5]={6000,3300,650,45,5};
    int32 BasePrices[5]={70,150,350,1800,4200};
    int32 RefreshCostObols=50;
    int32 MinimumItemLevel=1,MaximumItemLevel=20,LevelSpread=2;
    float PricePerItemLevel=.07f;
    float MinimumSurvivalSeconds=120.f;
    int32 MinimumKills=40;
};
PROJECTROGUE_API FConfig Config();
PROJECTROGUE_API ERogueRarity PickRarity(FRandomStream& Random,const FConfig& Settings);
PROJECTROGUE_API int32 Price(const FRogueItem& Item,const FConfig& Settings);
PROJECTROGUE_API bool Qualifies(float SurvivalSeconds,int32 Kills,bool bVictory,const FConfig& Settings);
PROJECTROGUE_API bool IsValidStock(const FRogueDealerStock& Stock);
PROJECTROGUE_API FRogueDealerStock GenerateStock(const URogueProgression& Profile,FRandomStream& Random,int32 CharacterLevel,const FConfig& Settings);
}
