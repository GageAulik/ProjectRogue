#pragma once
#include "CoreMinimal.h"
#include "RogueArtSpriteComponent.h"

namespace RogueEnvironmentArt
{
    enum class ESet : uint8 { Architecture, Nature, Stations };
    PROJECTROGUE_API const TCHAR* TexturePath(ESet Set);
    PROJECTROGUE_API int32 CellCount(ESet Set);
    PROJECTROGUE_API FRogueArtRegion Region(ESet Set,int32 Cell);
    PROJECTROGUE_API FVector2D ArtSize(ESet Set,int32 Cell,float MaxWidth,float MaxHeight);
    // Uses measured paint bounds, true alpha and original aspect. Caller places by Region.Anchor.
    PROJECTROGUE_API FVector2D Configure(URogueArtSpriteComponent* Component,ESet Set,int32 Cell,
        float MaxWidth,float MaxHeight,FLinearColor Tint=FLinearColor::White);
}
