#pragma once

#include "CoreMinimal.h"

/** Presentation-only treatments. This does not change texture density or the camera. */
enum class ERogueLobbyPixelTreatment : uint8 { Untreated, Subtle, Coarse };

struct FRogueLobbyPixelGrid
{
    FIntPoint Viewport = FIntPoint::ZeroValue;
    int32 CellPixels = 1;
    int32 HorizontalCells = 0;
    FVector2D CellWorldUnits = FVector2D::ZeroVector;
};

namespace RogueLobbyPixel
{
    // The camera maintains horizontal FOV. Width-derived integral cells preserve
    // comparable world coarseness on ultrawide displays and exact square pixels.
    inline FRogueLobbyPixelGrid Grid(FIntPoint Viewport, ERogueLobbyPixelTreatment Treatment, float OrthoWidth)
    {
        FRogueLobbyPixelGrid Result;
        if (Viewport.X <= 0 || Viewport.Y <= 0) return Result;
        Result.Viewport = Viewport;
        const int32 TargetColumns = Treatment == ERogueLobbyPixelTreatment::Subtle ? 640 : 384;
        Result.CellPixels = Treatment == ERogueLobbyPixelTreatment::Untreated ? 1 : FMath::Max(1, FMath::RoundToInt(float(Viewport.X) / TargetColumns));
        Result.HorizontalCells = FMath::DivideAndRoundUp(Viewport.X, Result.CellPixels);
        const double Width = FMath::IsFinite(OrthoWidth) && OrthoWidth > 0.f ? OrthoWidth : 1500.;
        // Camera image-plane world units, rather than the foreshortened ground XY.
        const double WorldPerCell = Width * Result.CellPixels / Viewport.X;
        Result.CellWorldUnits = FVector2D(WorldPerCell, WorldPerCell);
        return Result;
    }

    inline FVector2D SampleUV(FVector2D UV, const FRogueLobbyPixelGrid& Grid)
    {
        if (Grid.Viewport.X <= 0 || Grid.Viewport.Y <= 0) return FVector2D(.5, .5);
        const FVector2D Size(Grid.Viewport), Center = Size * .5;
        const double Cell = FMath::Max(1, Grid.CellPixels);
        FVector2D Sample;
        Sample.X = (FMath::FloorToDouble((UV.X * Size.X - Center.X) / Cell) + .5) * Cell + Center.X;
        Sample.Y = (FMath::FloorToDouble((UV.Y * Size.Y - Center.Y) / Cell) + .5) * Cell + Center.Y;
        // Partial cells at the viewport edges sample within this view, never an
        // adjacent editor view or allocated scene-texture padding.
        return FVector2D(FMath::Clamp(Sample.X, .5, Size.X - .5) / Size.X,
                         FMath::Clamp(Sample.Y, .5, Size.Y - .5) / Size.Y);
    }

    inline bool ShouldApply(ERogueLobbyPixelTreatment Treatment, bool bPreparation, bool bInLobby, bool bArtPreview, bool bOpeningBlocked, FIntPoint Viewport)
    {
        return Treatment != ERogueLobbyPixelTreatment::Untreated && bPreparation && bInLobby && !bArtPreview && !bOpeningBlocked
            && Viewport.X > 0 && Viewport.Y > 0;
    }

    inline const TCHAR* Name(ERogueLobbyPixelTreatment Treatment)
    {
        return Treatment == ERogueLobbyPixelTreatment::Subtle ? TEXT("Subtle") : Treatment == ERogueLobbyPixelTreatment::Coarse ? TEXT("Coarse") : TEXT("Untreated");
    }
}
