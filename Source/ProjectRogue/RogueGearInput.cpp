#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCharacterDefinition.h"
#include "RogueAudio.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

bool ARogueHUD::IsGearOpen() const
{
    const ARogueGameMode* Game=Mode();
    return Game && ((Game->bRunOverviewOpen&&RunOverviewTab==1)
        ||(Game->Phase==ERoguePhase::Preparation&&Game->bSanctuaryMenuOpen&&(PreparationTab==1||PreparationTab==5)));
}

URogueProgression* ARogueHUD::EquipmentView()
{
    URogueProgression* Account=Profile(); if(!Account) return nullptr;
    if(GearOwner!=Account) { GearOwner=Account; InspectedCharacterId=Account->GetActiveCharacterId(); GearView=nullptr; }
    if(InspectedCharacterId.IsNone()) InspectedCharacterId=Account->GetActiveCharacterId();
    if(!GearView||GearView->GetActiveCharacterId()!=InspectedCharacterId) RefreshEquipmentView();
    return GearView;
}

void ARogueHUD::RefreshEquipmentView(bool bRefreshHero)
{
    URogueProgression* Account=Profile(); if(!Account) { GearView=nullptr; return; }
    GearOwner=Account;
    if(InspectedCharacterId.IsNone()) InspectedCharacterId=Account->GetActiveCharacterId();
    GearView=Account->CreateCharacterView(InspectedCharacterId);
    InvalidateInventoryView(); ConfirmSalvage=INDEX_NONE;
    if(GearView) SelectedItem=GearView->FindItemIndex(SelectedItemId);
    // A shared accessory forged while browsing another character can also be
    // equipped by the active hero. Refresh from that hero's own loadout.
    if(bRefreshHero)
        if(ARogueGameMode* Game=Mode(); Game&&IsValid(Game->Hero)) Game->Hero->RefreshStats();
}

void ARogueHUD::BrowseEquipmentCharacter(int32 Direction)
{
    URogueProgression* Account=Profile(); if(!Account) return;
    const auto Characters=Account->GetAvailableCharacters(); if(Characters.IsEmpty()) return;
    const int32 Found=Characters.IndexOfByPredicate([&](const URogueCharacterDefinition* C){return C&&C->CharacterId==InspectedCharacterId;});
    const int32 Next=(FMath::Max(0,Found)+Direction+Characters.Num())%Characters.Num();
    CancelGearDrag(); InspectedCharacterId=Characters[Next]->CharacterId;
    SelectedItemId.Invalidate(); AnvilItemId.Invalidate(); TooltipItemId.Invalidate();
    ItemPage=0; CraftAffix=INDEX_NONE; CraftPoolPage=0; bCraftPoolOpen=false; GearRegions.Reset();
    RefreshEquipmentView(); FRogueAudio::Play(this,TEXT("Menu"));
}

void ARogueHUD::SelectInventoryItem(const FGuid& ItemId)
{
    URogueProgression* View=IsSalvageOpen()?Profile():EquipmentView(); SelectedItemId=ItemId;
    SelectedItem=View?View->FindItemIndex(ItemId):INDEX_NONE; ConfirmSalvage=INDEX_NONE;
    if(View&&SelectedItem!=INDEX_NONE)
    {
        if(!VisibleInventory(View).Contains(SelectedItem))
        { InventoryFilter=0; InventoryRarity=0; bFavoritesOnly=false; InvalidateInventoryView(); }
        ItemPage=FMath::Max(0,VisibleInventory(View).Find(SelectedItem)/RogueGearLayout::PerPage);
    }
}

int32 ARogueHUD::GearReplacementSlot(const FRogueItem& Item) const
{
    if(!GearView) return INDEX_NONE;
    if(Item.Slot==ERogueSlot::Ring)
    {
        // Worn rings compare with themselves; fresh rings fill an empty hand first.
        for(int32 S=6;S<8;++S) if(GearView->Equipped.IsValidIndex(S)&&GearView->Equipped[S]==Item.Id) return S;
        for(int32 S=6;S<8;++S) if(!GearView->GetEquippedItemAtSlot(S)) return S;
        return RingReplacementSlot;
    }
    return Item.Slot==ERogueSlot::Head?8:static_cast<int32>(Item.Slot);
}

const FRogueGearRegion* ARogueHUD::GearRegionAt(FVector2D Position) const
{
    return GearRegions.FindByPredicate([&](const FRogueGearRegion& Region){return RogueGearLayout::Contains(Region.Bounds,Position);});
}

void ARogueHUD::CancelGearDrag()
{
    bGearDragPending=false; bGearDragging=false; GearDragItem.Invalidate(); GearDragCharacter=NAME_None; GearDragSlot=INDEX_NONE;
}

void ARogueHUD::EquipInspectedItem(const FGuid& ItemId,int32 Slot)
{
    URogueProgression* View=EquipmentView(); URogueProgression* Account=Profile();
    if(!View||!Account||bGearReadOnly||IsSalvageOpen()) return;
    const int32 Index=View->FindItemIndex(ItemId); if(!View->Inventory.IsValidIndex(Index)) return;
    if(Slot==INDEX_NONE)
    {
        if(View->IsItemEquipped(Index)) return;
        Slot=GearReplacementSlot(View->Inventory[Index]);
    }
    const FString Reason=View->GetItemEquipLockReason(Index,Slot);
    if(!Reason.IsEmpty()) { GearStatus=Reason; GearStatusTime=4.f; return; }
    if(Account->EquipCharacterItem(InspectedCharacterId,ItemId,Slot))
    { SelectedItemId=ItemId; RefreshEquipmentView(true); GearStatus=TEXT("Equipped"); GearStatusTime=2.f; FRogueAudio::Play(this,TEXT("Menu")); }
}

bool ARogueHUD::PlaceOnAnvil(const FGuid& ItemId)
{
    URogueProgression* View=EquipmentView(); if(!View||bGearReadOnly||IsSalvageOpen()) return false;
    const int32 Index=View->FindItemIndex(ItemId); if(!View->Inventory.IsValidIndex(Index)) return false;
    const FRogueItem& Item=View->Inventory[Index];
    if(View->HasPendingReroll()) GearStatus=TEXT("Resolve the waiting forge offer first.");
    else if(Item.bLocked) GearStatus=TEXT("Unlock this item with L before forging.");
    else if(Item.Affixes.IsEmpty()) GearStatus=TEXT("This item has no rolled modifiers to reforge.");
    else
    {
        AnvilItemId=ItemId; SelectedItemId=ItemId; CraftAffix=Item.Affixes.IsValidIndex(Item.RerollSlot)?Item.RerollSlot:0;
        CraftPoolPage=0; bCraftPoolOpen=false; GearStatus=TEXT("Choose a modifier. Placing an item costs nothing."); GearStatusTime=3.f; return true;
    }
    GearStatusTime=4.f; return false;
}

void ARogueHUD::CompleteGearDrop(FVector2D Position)
{
    const FGuid Id=GearDragItem; const int32 SourceSlot=GearDragSlot;
    const bool bValid=bGearDragging&&GearDragCharacter==InspectedCharacterId&&IsGearOpen()&&!bGearReadOnly&&!IsSalvageOpen();
    CancelGearDrag(); if(!bValid) return;
    if(bGearForge&&RogueGearLayout::Contains(RogueGearLayout::Anvil(),Position)) { PlaceOnAnvil(Id); return; }
    if(!bGearForge)
        for(int32 S=0;S<URogueProgression::GetEquipmentSlotCount();++S) if(RogueGearLayout::Contains(RogueGearLayout::Slot(S),Position)) { EquipInspectedItem(Id,S); return; }
    if(SourceSlot!=INDEX_NONE&&RogueGearLayout::Contains(RogueGearLayout::Collection(),Position))
    {
        URogueProgression* View=EquipmentView();
        if(View&&View->CanUnequipSlot(SourceSlot)&&Profile()->UnequipCharacterSlot(InspectedCharacterId,SourceSlot))
        { RefreshEquipmentView(true); GearStatus=TEXT("Returned to the collection"); }
        else GearStatus=TEXT("Your primary weapon must remain equipped.");
        GearStatusTime=3.f;
    }
}

void ARogueHUD::HandleGearClick(const FString& Id)
{
    if(IsKeywordInputBlocked())return;
    if(Id==TEXT("GearTooltip")) return;
    URogueProgression* View=EquipmentView(); URogueProgression* Account=Profile(); if(!View||!Account) return;
    bGearReadOnly=Mode()&&Mode()->bRunOverviewOpen; bGearForge=!bGearReadOnly&&PreparationTab==5;
    if(!bGearReadOnly&&HandleSalvageClick(Id)) return;
    if(Id==TEXT("GearPrevHero")) { if(!bGearForge) BrowseEquipmentCharacter(-1); return; }
    if(Id==TEXT("GearNextHero")) { if(!bGearForge) BrowseEquipmentCharacter(1); return; }
    const FRogueGearRegion* Region=GearRegions.FindByPredicate([&](const FRogueGearRegion& R){return R.HitId.ToString()==Id;});
    if(Region)
    {
        const FRogueGearRegion Selected=*Region;
        if(Selected.Slot>=6) RingReplacementSlot=Selected.Slot;
        if(Selected.ItemId.IsValid())
        {
            if(IsSalvageOpen()&&bSalvageHammer) { HammerSalvageItem(Selected.ItemId); return; }
            SelectInventoryItem(Selected.ItemId);
            if(!bGearReadOnly&&!IsSalvageOpen())
            { GearDragItem=Selected.ItemId; GearDragCharacter=InspectedCharacterId; GearDragSlot=Selected.Slot; GearDragStart=Pointer; bGearDragPending=true; }
        }
        return;
    }
    if(Id==TEXT("FilterItems")) { InventoryFilter=(InventoryFilter+1)%9; ItemPage=0; }
    else if(Id==TEXT("RarityItems")) { InventoryRarity=(InventoryRarity+1)%6; ItemPage=0; }
    else if(Id==TEXT("SortItems")) { InventorySort=(InventorySort+1)%5; ItemPage=0; }
    else if(Id==TEXT("FavoritesOnly")) { bFavoritesOnly=!bFavoritesOnly; ItemPage=0; }
    else if(Id==TEXT("PrevItems")) ItemPage=FMath::Max(0,ItemPage-1);
    else if(Id==TEXT("NextItems")) ++ItemPage;
    else if(bGearReadOnly) return;
    else if(IsSalvageOpen()) return;
    else if(Id==TEXT("GoForge")) { if(PlaceOnAnvil(SelectedItemId)) { SetPreparationTab(5); SetForgeTab(0); } }
    else if(Id==TEXT("RemoveAnvil")&&!View->HasPendingReroll()) { AnvilItemId.Invalidate(); CraftAffix=INDEX_NONE; }
    else if(Id.StartsWith(TEXT("Affix"))) { CraftAffix=FCString::Atoi(*Id.Mid(5)); CraftPoolPage=0; }
    else if(Id==TEXT("ForgePool")) bCraftPoolOpen=!bCraftPoolOpen;
    else if(Id==TEXT("ForgePoolPrev")) CraftPoolPage=FMath::Max(0,CraftPoolPage-1);
    else if(Id==TEXT("ForgePoolNext")) ++CraftPoolPage;
    else if(Id==TEXT("BeginReroll"))
    {
        if(Account->BeginCharacterReroll(InspectedCharacterId,AnvilItemId,CraftAffix))
        { RefreshEquipmentView(); FRogueAudio::Play(this,TEXT("Forge")); }
    }
    else if((Id==TEXT("KeepOldRoll")||Id==TEXT("AcceptNewRoll"))&&View->HasPendingReroll())
    {
        const FRoguePendingReroll Pending=View->GetPendingReroll();
        if(Account->ResolveCharacterReroll(InspectedCharacterId,Pending.TransactionId,Id==TEXT("AcceptNewRoll")))
        { AnvilItemId=Pending.ItemId; RefreshEquipmentView(true); FRogueAudio::Play(this,TEXT("Menu")); }
    }
    InvalidateInventoryView(); TooltipScroll=0;
}

bool ARogueHUD::HandleGearInput(float DeltaTime)
{
    if(IsKeywordInputBlocked()){CancelGearDrag();return true;}
    GearStatusTime=FMath::Max(0.f,GearStatusTime-DeltaTime);
    APlayerController* PC=GetOwningPlayerController();
    if(!IsGearOpen()||!PC) { ResetSalvageMode(); CancelGearDrag(); GearRegions.Reset(); TooltipItemId.Invalidate(); GearView=nullptr; return false; }
    bGearReadOnly=Mode()->bRunOverviewOpen; bGearForge=!bGearReadOnly&&PreparationTab==5;
    if(!IsSalvageOpen()) ResetSalvageMode();
    if(bSalvageClickDrain&&!PC->IsInputKeyDown(EKeys::LeftMouseButton)) bSalvageClickDrain=false;
    if(ConfirmSalvageItemId.IsValid())
    {
        CancelGearDrag();
        if(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::RightMouseButton)||PC->WasInputKeyJustPressed(EKeys::Tab))
        { ConfirmSalvageItemId.Invalidate(); bSalvageClickDrain=true; }
        return true;
    }
    if(bSalvageHammer&&(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::RightMouseButton)))
    { ResetSalvageMode(); CancelGearDrag(); return true; }
    if(IsSalvageOpen()&&PC->WasInputKeyJustPressed(EKeys::Tab)) ResetSalvageMode();
    float MX,MY;
    if(!PC->GetMousePosition(MX,MY)) { CancelGearDrag(); return false; }
    Pointer=(FVector2D(MX,MY)-UIOrigin)/UIScale;
    if((bGearDragPending||bGearDragging)&&(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::Tab)))
    { CancelGearDrag(); return true; }
    if(bGearDragPending&&FVector2D::Distance(Pointer,GearDragStart)>6.f) { bGearDragging=true; bGearDragPending=false; }
    if((bGearDragging||bGearDragPending)&&!PC->IsInputKeyDown(EKeys::LeftMouseButton))
    { if(bGearDragging) CompleteGearDrop(Pointer); else CancelGearDrag(); }
    const bool bOverTooltip=RogueGearLayout::Contains(GearTooltipBounds,Pointer);
    const FRogueGearRegion* Region=bOverTooltip?nullptr:GearRegionAt(Pointer);
    const FGuid HoverId=Region?Region->ItemId:FGuid();
    if(!bGearReadOnly&&!IsSalvageOpen()&&!bGearDragging&&HoverId.IsValid())
    {
        URogueProgression* View=EquipmentView(); const int32 Index=View?View->FindItemIndex(HoverId):INDEX_NONE;
        if(View&&View->Inventory.IsValidIndex(Index))
        {
            if(PC->WasInputKeyJustPressed(EKeys::RightMouseButton)) EquipInspectedItem(HoverId);
            else if(PC->WasInputKeyJustPressed(EKeys::L))
            { if(Profile()->SetCharacterItemLocked(InspectedCharacterId,HoverId,!View->Inventory[Index].bLocked)) RefreshEquipmentView(); }
            else if(PC->WasInputKeyJustPressed(EKeys::F))
            { if(Profile()->SetCharacterItemFavorite(InspectedCharacterId,HoverId,!View->Inventory[Index].bFavorite)) RefreshEquipmentView(); }
        }
    }
    const int32 Wheel=PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)?-1:PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)?1:0;
    if(Wheel&&!bGearDragging)
    {
        if(TooltipMaxScroll>0&&(HoverId==TooltipItemId||RogueGearLayout::Contains(GearTooltipBounds,Pointer)))
            TooltipScroll=FMath::Clamp(TooltipScroll+Wheel*64.f,0.f,TooltipMaxScroll);
        else if(RogueGearLayout::Contains(RogueGearLayout::Collection(),Pointer)) ItemPage=FMath::Max(0,ItemPage+Wheel);
    }
    return false;
}
