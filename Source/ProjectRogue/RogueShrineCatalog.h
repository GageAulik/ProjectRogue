#pragma once
#include "CoreMinimal.h"
#include "RogueTypes.h"

enum class ERogueShrineGift : uint8
{
    AresFavor, DemeterMercy, HermesPassage, PanGiantstep,
    ArtemisFarsight, HephaestusTempo, AthenaAegis, HermesSecondBreath,
    StyxIronResolve, HadesLegion, PanWildChorus, PersephoneShelter,
    ApolloHarmony, MnemosyneMemory, CharonTithe, PoseidonGathering
};
struct FRogueShrineGiftDefinition
{
    ERogueShrineGift Gift;
    FName Id;
    FString Name,Description;
    float Duration=0.f;
    float HealthCostFraction=0.f;
    int32 SchoolIndex=0;
};
namespace RogueShrines
{
    const TArray<FRogueShrineGiftDefinition>& Catalog();
    const FRogueShrineGiftDefinition* Find(int32 ChoiceId);
    TArray<int32> Offerings(FIntPoint SiteId);
    bool KeepNaturalShrine(FIntPoint Key);
}
