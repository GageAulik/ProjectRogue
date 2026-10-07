#pragma once
#include "CoreMinimal.h"

/** One restrained palette and carved setting for every player choice. */
namespace RogueSelectionStyle
{
    // Shared by cursor hover and click audio: these hit regions absorb input
    // without advertising an available action.
    inline bool IsActionableHit(FName Id)
    {
        if(Id.IsNone())return false;
        const FString Name=Id.ToString();
        return Id!=TEXT("TalentDetails")&&Id!=TEXT("GearDragBlock")&&Id!=TEXT("KeywordBlock")&&
            Id!=TEXT("KeywordShield")&&Id!=TEXT("KeywordChildShield")&&
            !Name.StartsWith(TEXT("KeywordScroll"))&&!Name.EndsWith(TEXT("ScrollArea"));
    }
    inline const FLinearColor Ivory(.93f,.86f,.69f,1.f);
    inline const FLinearColor Muted(.57f,.60f,.56f,1.f);
    inline const FLinearColor Bronze(.70f,.48f,.23f,1.f);
    inline const FLinearColor Gold(.93f,.71f,.36f,1.f);
    inline const FLinearColor Recess(.012f,.026f,.031f,.97f);
    inline const FLinearColor Success(.49f,.76f,.65f,1.f);
    inline const FLinearColor Shadow(.004f,.008f,.011f,1.f);
}
