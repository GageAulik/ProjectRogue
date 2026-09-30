#pragma once
#include "CoreMinimal.h"

// Major run-only transformations. Legacy PowerEvolution.* entries remain
// ordinary upgrades with their existing catalog/save identities.
namespace RoguePowerAscension
{
struct FDefinition
{
    FName Id,ParentId;
    FString Name,Description;
    int32 Branch=0;
};
const TArray<FDefinition>& GetDefinitions();
const FDefinition* Find(FName Id);
TArray<const FDefinition*> ForParent(FName Parent);
bool SupportsParent(FName Parent);
}
