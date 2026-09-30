#pragma once
#include "CoreMinimal.h"

class ARogueGameMode;

struct FRoguePowerTooltipSection
{
    FString Heading;
    FString Detail;
};

struct FRoguePowerTooltipContent
{
    FString Title;
    FString Metadata;
    TArray<FRoguePowerTooltipSection> Sections;
    FString SearchableText() const;
};

/** Read-only build presentation: every effect comes from the live run. */
namespace RoguePowerTooltip
{
    PROJECTROGUE_API FRoguePowerTooltipContent Describe(const ARogueGameMode* Game,FName Id);
    PROJECTROGUE_API FBox2D Place(const FBox2D& Source,FVector2D Size,FVector2D View=FVector2D(1440,900));
}
