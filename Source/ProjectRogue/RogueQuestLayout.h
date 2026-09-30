#pragma once

#include "CoreMinimal.h"

/** Logical canvas geometry shared by quest rendering, pointer hits and visual audits. */
namespace RogueQuestLayout
{
    constexpr int32 Columns=7,Rows=7;
    constexpr float Left=128.f,Top=330.f,ColumnStep=66.f,RowStep=65.f,TileSize=61.f;

    inline bool IsCell(FIntPoint Cell)
    {
        return Cell.X>=0&&Cell.X<Columns&&Cell.Y>=0&&Cell.Y<Rows;
    }

    inline FBox2D TileBounds(FVector2D Cell)
    {
        const FVector2D At(Left+Cell.X*ColumnStep,Top+Cell.Y*RowStep);
        return FBox2D(At,At+FVector2D(TileSize,TileSize));
    }

    inline FBox2D TileBounds(FIntPoint Cell)
    {
        return TileBounds(FVector2D(Cell.X,Cell.Y));
    }

    inline FVector2D TileCenter(FIntPoint Cell) { return TileBounds(Cell).GetCenter(); }
    inline FBox2D BoardBounds() { return FBox2D(FVector2D(Left,Top),FVector2D(Left+6*ColumnStep+TileSize,Top+6*RowStep+TileSize)); }
    inline FBox2D SuggestionBounds() { return FBox2D(FVector2D(108,784),FVector2D(621,809)); }
}
