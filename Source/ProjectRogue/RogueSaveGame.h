#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RogueTypes.h"
#include "RogueQuests.h"
#include "RogueDealer.h"
#include "RogueSaveGame.generated.h"

UCLASS()
class PROJECTROGUE_API URogueSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    static constexpr int32 CurrentVersion = 11;

    // Keep this default stable: Unreal omits properties equal to the class default.
    // Save() assigns CurrentVersion explicitly; v5 profiles expand their four equipment slots safely.
    UPROPERTY(SaveGame) int32 Version = 0;
    // Gear, obols and receipts belong to the account; loadouts and forge choices to each hero.
    UPROPERTY(SaveGame) FName ActiveCharacterId;
    UPROPERTY(SaveGame) FRogueAccountSaveData Account;
    UPROPERTY(SaveGame) TArray<FRogueCharacterSaveData> Characters;
    UPROPERTY(SaveGame) FRogueQuestSaveData Quests;
    UPROPERTY(SaveGame) FRogueDealerStock DealerStock;
};
