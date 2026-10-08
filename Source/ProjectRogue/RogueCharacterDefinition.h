#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RogueTypes.h"
#include "RogueCharacterDefinition.generated.h"

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueStartingEquipment
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName BaseId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bEquip = false;
};

/** One playable identity with a dedicated primary weapon family. */
UCLASS(BlueprintType)
class PROJECTROGUE_API URogueCharacterDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    URogueCharacterDefinition();
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName CharacterId = TEXT("FallenHoplite");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
    /** Catalog visibility for future/prototype heroes; existing heroes remain available. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAvailableInCampfire = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(MultiLine=true)) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FRogueStats BaseStats;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) ERogueWeapon PrimaryWeapon = ERogueWeapon::Spear;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FRogueStartingEquipment> StartingEquipment;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName SpriteName = TEXT("Hero");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName AnimationProfileId = TEXT("Hoplite");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bPrimaryIsMagical = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName DodgeAbilityId = TEXT("Roll");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName SignatureAbilityId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="16", ClampMax="300")) float VisualWidth = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="16", ClampMax="300")) float VisualHeight = 100.f;
    bool IsDefinitionValid() const;
};

UCLASS()
class PROJECTROGUE_API URogueHecateDefinition : public URogueCharacterDefinition
{
    GENERATED_BODY()
public:
    URogueHecateDefinition();
};

UCLASS()
class PROJECTROGUE_API URogueAtalantaDefinition : public URogueCharacterDefinition
{
    GENERATED_BODY()
public:
    URogueAtalantaDefinition();
};

UCLASS()
class PROJECTROGUE_API URogueStyxWolfDefinition : public URogueCharacterDefinition
{
    GENERATED_BODY()
public:
    URogueStyxWolfDefinition();
};

/** Optional data assets in DefaultGame.ini; an empty list uses the native current hero. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTROGUE_API URogueCharacterConfiguration : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere) TArray<TSoftObjectPtr<URogueCharacterDefinition>> CharacterDefinitions;
    UPROPERTY(Config, EditAnywhere) FName DefaultCharacterId = TEXT("FallenHoplite");
    static TArray<const URogueCharacterDefinition*> GetDefinitions();
    static const URogueCharacterDefinition* FindDefinition(FName Id);
    static const URogueCharacterDefinition* GetDefaultDefinition();
};
