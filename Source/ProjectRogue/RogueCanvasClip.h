#pragma once

#include "CoreMinimal.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"

/** A bounded menu content pass; flushes keep its scissor from affecting other HUD batches. */
class FRogueCanvasClip
{
public:
    FRogueCanvasClip(UCanvas* InCanvas,FVector2D Origin,float Scale,const FBox2D& Bounds)
        : Canvas(InCanvas?InCanvas->Canvas:nullptr)
    {
        if(!Canvas) return;
        const FVector2D A=Origin+Bounds.Min*Scale,B=Origin+Bounds.Max*Scale;
        Canvas->Flush_GameThread(true);
        Canvas->SetRenderTargetScissorRect(FIntRect(FMath::CeilToInt(A.X),FMath::CeilToInt(A.Y),
            FMath::FloorToInt(B.X),FMath::FloorToInt(B.Y)));
    }
    ~FRogueCanvasClip()
    {
        if(!Canvas) return;
        Canvas->Flush_GameThread(true);
        Canvas->SetRenderTargetScissorRect(FIntRect(0,0,0,0));
    }
    FRogueCanvasClip(const FRogueCanvasClip&)=delete;
    FRogueCanvasClip& operator=(const FRogueCanvasClip&)=delete;
private:
    FCanvas* Canvas;
};
