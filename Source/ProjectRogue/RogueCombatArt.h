#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"

// Measured regions in the unmodified original 1254-square RGBA atlas.
namespace RogueCombatArt
{
    inline UTexture2D* Texture(int32 Cell=0)
    {
        if(Cell>=4)
        {
            static TWeakObjectPtr<UTexture2D> Wayfarer;
            if(!Wayfarer.IsValid()) Wayfarer=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Wayfarer/T_WayfarerEffects.T_WayfarerEffects"));
            return Wayfarer.Get();
        }
        static TWeakObjectPtr<UTexture2D> Cached;
        if (!Cached.IsValid()) Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Pursuit/T_CombatAccents.T_CombatAccents"));
        return Cached.Get();
    }
    inline void Region(int32 Cell,FVector2D& UV,FVector2D& Size)
    {
        if(Cell>=4)
        {
            const int32 Frame=FMath::Clamp(Cell-4,0,7);
            UV=FVector2D((Frame%4)*.25,(Frame/4)*.5)+FVector2D(2./1774.,2./887.);
            Size=FVector2D(.25,.5)-FVector2D(4./1774.,4./887.);
            return;
        }
        static const int32 Rects[4][4]={{60,60,568,568},{644,267,1223,370},{88,696,540,1151},{692,705,1170,1173}};
        const int32* R=Rects[FMath::Clamp(Cell,0,3)];
        UV=FVector2D(R[0]/1254.,R[1]/1254.);
        Size=FVector2D((R[2]-R[0])/1254.,(R[3]-R[1])/1254.);
    }
}
