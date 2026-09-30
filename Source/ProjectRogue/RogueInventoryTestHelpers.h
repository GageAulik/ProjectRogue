#pragma once

#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSaveGame.h"

namespace RogueInventoryFixtures
{
// Test-only reconstruction of genuine pre-v10 ownership. Runtime never writes
// shared items into character records. Existing starter IDs stay with their
// equipped owner; spare gear belongs to the fixture's active character.
inline void PopulateLegacyInventories(URogueSaveGame& Save,const TArray<FRogueItem>& Shared)
{
    for(auto& Character:Save.Characters) { Character.Inventory.Reset(); if(Save.Version>=6&&Save.Version<=9)Character.Equipped.SetNum(8); }
    for(const auto& Item:Shared)
    {
        auto* Owner=Save.Characters.FindByPredicate([&](const auto& C)
        {return C.Equipped.Contains(Item.Id)||C.PendingReroll.ItemId==Item.Id;});
        if(!Owner) Owner=Save.Characters.FindByPredicate([&](const auto& C){return C.CharacterId==Save.ActiveCharacterId;});
        if(Owner) Owner->Inventory.Add(Item);
    }
    Save.Account.Inventory.Reset();
}
}
#endif
