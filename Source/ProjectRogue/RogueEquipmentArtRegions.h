#pragma once
#include "CoreMinimal.h"

// Measured square regions of unchanged whole original 1254px RGBA atlases.
// Source and complete provenance: ArtSource/GearUI/regions.json.
namespace RogueEquipmentArt
{
    inline int32 ExpansionIndex(FName Name)
    {
        static const FName Names[]={
            TEXT("BronzeWarBelt"),
            TEXT("OracleSash"),
            TEXT("HuntersBelt"),
            TEXT("BronzeGauntlets"),
            TEXT("OracleWraps"),
            TEXT("ArchersGloves"),
            TEXT("SignetOfValor"),
            TEXT("MoonstoneRing"),
            TEXT("SerpentCoilRing"),
            TEXT("ObsidianBand"),
            TEXT("LaurelLoop"),
            TEXT("SpiritSeal"),
            TEXT("LaurelAmulet"),
            TEXT("GorgonCharm"),
            TEXT("RiverstoneAmulet"),
            TEXT("Lock"),
        };
        for(int32 Index=0;Index<UE_ARRAY_COUNT(Names);++Index) if(Names[Index]==Name) return Index;
        return INDEX_NONE;
    }
    inline bool ExpansionUV(FName Name,FVector2D& UV,FVector2D& Span)
    {
        const int32 Index=ExpansionIndex(Name); if(Index==INDEX_NONE) return false;
        static const FIntVector Regions[]={
            {17,9,304},
            {339,40,276},
            {639,24,294},
            {957,24,272},
            {23,312,292},
            {337,314,283},
            {648,321,277},
            {962,325,270},
            {29,622,260},
            {339,608,270},
            {643,606,276},
            {962,617,270},
            {5,891,332},
            {296,888,339},
            {618,890,333},
            {942,905,308},
        };
        const FIntVector& Region=Regions[Index];
        UV=FVector2D(Region.X,Region.Y)/1254.f; Span=FVector2D(Region.Z,Region.Z)/1254.f; return true;
    }
    inline bool InterfaceUV(int32 Index,FVector2D& UV,FVector2D& Span)
    {
        static const FIntVector Regions[]={
            {26,56,299}, // Anvil
            {326,33,294}, // CharacterSilhouette
            {652,46,269}, // WeaponSlot
            {962,57,259}, // ArmorSlot
            {56,374,228}, // BootsSlot
            {346,358,251}, // NecklaceSlot
            {648,354,269}, // BeltSlot
            {977,368,226}, // GlovesSlot
            {70,685,198}, // RingSlot
            {368,678,209}, // LockSlot
        };
        if(Index<0||Index>=UE_ARRAY_COUNT(Regions)) return false;
        const FIntVector& Region=Regions[Index];
        UV=FVector2D(Region.X,Region.Y)/1254.f; Span=FVector2D(Region.Z,Region.Z)/1254.f; return true;
    }
}
