#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

struct FRogueInputBindingDefinition
{
    FName Action;
    FString Label;
    FString Description;
    FKey DefaultKey;
};

/** Keyboard preferences share the user's settings file, never a character save. */
class PROJECTROGUE_API FRogueInputBindings
{
public:
    static const TArray<FRogueInputBindingDefinition>& GetDefinitions();
    static FKey GetKey(FName Action);
    static FString GetKeyLabel(FName Action);
    static bool TrySetKey(FName Action, FKey Key, FString& OutError);
    static void RestoreDefaults();

    // Pure validation is also used while loading settings, so malformed or
    // conflicting stored bindings cannot remove the safe keyboard layout.
    static bool ValidateKey(FName Action, FKey Key, const TMap<FName,FKey>& Bindings, FString& OutError);
};
