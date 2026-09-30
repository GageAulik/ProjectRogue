#pragma once
#include "CoreMinimal.h"

// Append-only behavioral upgrades. These are single decisions, not additional
// acquired powers or rarity-scaled stat ranks.
namespace RoguePowerEvolution
{
struct FDefinition
{
    FName Id;
    FName ParentId;
    FString Name;
    FString Description;
};

FName MakeId(FName Parent,const TCHAR* Key);
const TArray<FDefinition>& GetDefinitions();
const FDefinition* Find(FName Id);
// Shared by live offers and reachability checks. RepeatPeriod is the parent's
// current cooldown; callers considering future ownership use the default.
bool MeetsCapabilities(FName Id,TFunctionRef<int32(FName)> Rank,float RepeatPeriod=MAX_flt);
FString CapabilityRequirementText(FName Id);
struct FSpecializationProfile { float Damage=1.f, Area=1.f, Tempo=1.f; };
bool UsesWeaponCadence(FName Parent);
FSpecializationProfile Specialization(FName Parent,float Potency,float Breadth);
}
