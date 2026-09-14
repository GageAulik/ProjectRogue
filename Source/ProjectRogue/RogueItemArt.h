#pragma once
#include "CoreMinimal.h"
#include "RogueEquipmentArtRegions.h"

/** Stable base/named IDs select original whole-sheet artwork everywhere an item appears. */
namespace RogueItemArt
{
    inline int32 WolfRelicIndex(FName Name)
    {
        if(Name==TEXT("ExilesSword") || Name==TEXT("RiversteelSword")) return 0;
        if(Name==TEXT("FerrymansFang")) return 1;
        if(Name==TEXT("OathOfTheLost")) return 2;
        return INDEX_NONE;
    }
    inline int32 VariantIndex(FName Name)
    {
        static const TArray<FName> Names={TEXT("HopliteSpear"),TEXT("AshSpear"),TEXT("HuntingBow"),TEXT("CretanBow"),
            TEXT("StoneStaff"),TEXT("OracleStaff"),TEXT("BronzeCuirass"),TEXT("LinenCuirass"),TEXT("GuardianScale"),
            TEXT("StygianSandals"),TEXT("PilgrimSandals"),TEXT("BronzeGreaves"),TEXT("LaurelAmulet"),TEXT("GorgonCharm"),TEXT("RiverstoneAmulet"),TEXT("LootSatchel")};
        return Names.IndexOfByKey(Name);
    }
    inline bool IsVariant(FName Name) { return VariantIndex(Name)!=INDEX_NONE; }
    inline const TCHAR* TexturePath(FName Name=NAME_None)
    {
        if(Name==TEXT("Earthsplitter")) return TEXT("/Game/Art/Ascendant/T_Earthsplitter.T_Earthsplitter");
        if(Name==TEXT("PackwardensBond")) return TEXT("/Game/Art/Ascendant/T_PackwardensBond.T_PackwardensBond");
        if(WolfRelicIndex(Name)!=INDEX_NONE) return TEXT("/Game/Art/Wayfarer/T_WolfRelics.T_WolfRelics");
        if(RogueEquipmentArt::ExpansionIndex(Name)!=INDEX_NONE) return TEXT("/Game/Art/GearUI/T_EquipmentExpansion.T_EquipmentExpansion");
        return IsVariant(Name)?TEXT("/Game/Art/Refinement/T_EquipmentVariants.T_EquipmentVariants"):TEXT("/Game/Art/T_RogueRelics.T_RogueRelics");
    }
    inline bool GetUV(FName Name, FVector2D& UV, FVector2D& UVSize)
    {
        if(Name==TEXT("Earthsplitter") || Name==TEXT("PackwardensBond"))
        {
            UV=FVector2D::ZeroVector; UVSize=FVector2D(1,1); return true;
        }
        const int32 Wolf=WolfRelicIndex(Name);
        if(Wolf!=INDEX_NONE)
        {
            // Measured square source regions retain aspect and exclude neighboring icons.
            // ArtSource/Wayfarer/WolfRelicRegions.json records bounds and source hash.
            static const int32 Regions[3][3]={{663,5,591},{0,607,647},{621,615,633}};
            UV=FVector2D(Regions[Wolf][0]/1254.0,Regions[Wolf][1]/1254.0);
            UVSize=FVector2D(Regions[Wolf][2]/1254.0,Regions[Wolf][2]/1254.0);
            return true;
        }
        if(RogueEquipmentArt::ExpansionUV(Name,UV,UVSize)) return true;
        const int32 Variant=VariantIndex(Name);
        if(Variant!=INDEX_NONE)
        {
            UV=FVector2D((Variant%4)*.25f,(Variant/4)*.25f); UVSize=FVector2D(.25f,.25f);
            return true;
        }
        static const TArray<FName> Names={TEXT("StyxThorn"),TEXT("Moonstring"),TEXT("EmberOfHecate"),
            TEXT("AegisOfDawn"),TEXT("ArtemisLastLight"),TEXT("HecatesJudgment")};
        const int32 Cell=Names.IndexOfByKey(Name);
        if(Cell==INDEX_NONE) return false;
        UV=FVector2D((Cell%3)/3.f,(Cell/3)/2.f); UVSize=FVector2D(1.f/3.f,.5f);
        return true;
    }
    inline bool HasIcon(FName Name) { FVector2D UV,Span; return GetUV(Name,UV,Span); }
}
