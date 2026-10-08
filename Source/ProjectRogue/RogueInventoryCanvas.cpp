#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueGameMode.h"
#include "RogueCharacterDefinition.h"
#include "RogueEquipmentArtRegions.h"
#include "RogueSelectionStyle.h"

namespace RogueEquipmentUI
{
    const FLinearColor Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold;
    const FLinearColor Teal(.23f,.8f,.47f,1), Red(.88f,.25f,.22f,1);
}

const TArray<int32>& ARogueHUD::VisibleInventory(URogueProgression* Progression) const
{
    if(!Progression) { CachedVisibleItems.Reset(); CachedInventoryCount=INDEX_NONE; return CachedVisibleItems; }
    if(CachedInventoryCount==Progression->Inventory.Num()&&CachedFilter==InventoryFilter&&CachedSort==InventorySort
        &&CachedRarity==InventoryRarity&&bCachedFavorites==bFavoritesOnly) return CachedVisibleItems;
    CachedInventoryCount=Progression->Inventory.Num(); CachedFilter=InventoryFilter; CachedSort=InventorySort;
    CachedRarity=InventoryRarity; bCachedFavorites=bFavoritesOnly;
    CachedVisibleItems=Progression->GetInventoryView(static_cast<ERogueInventorySort>(InventorySort),InventoryFilter-1,InventoryRarity-1,bFavoritesOnly);
    return CachedVisibleItems;
}

void ARogueHUD::EquipmentSymbol(int32 Index,float X,float Y,float W,float H,FLinearColor Tint)
{
    FVector2D UV,Span; if(!RogueEquipmentArt::InterfaceUV(Index,UV,Span)) return;
    const float Size=FMath::Min(W,H);
    ArtRegion(TEXT("EquipmentInterface"),UV,Span,X+(W-Size)*.5f,Y+(H-Size)*.5f,Size,Size,Tint);
}

void ARogueHUD::DrawItemDetails(const FRogueItem& Item,float X,float Y,float W,const FString& Caption)
{
    Label(Caption,X,Y,12,RogueEquipmentUI::Muted,W,false,28,true);
    Icon(URogueProgression::GetItemIconName(Item),X,Y+30,72);
    Label(Item.Name,X+88,Y+34,20,URogueProgression::RarityColor(Item.Rarity),W-88,false,70,true);
    const URogueProgression* View=EquipmentView();
    Label(View?URogueProgression::DescribeItem(Item,View->GetPrimaryWeapon()):URogueProgression::DescribeItem(Item),X,Y+120,15,RogueEquipmentUI::Ivory,W,false,220);
}

void ARogueHUD::DrawGearCollection(URogueProgression* View)
{
    using namespace RogueEquipmentUI;
    ArtFrame(TEXT("StonePanel"),96,13,72,192,718,623);
    Label(TEXT("SHARED COLLECTION"),104,211,19,Gold,470,false,34,true);
    const auto& Visible=VisibleInventory(View);
    Label(FString::Printf(TEXT("%d items"),Visible.Num()),710,216,12,Muted,108,true,25);
    static const TCHAR* Filters[]={TEXT("All gear"),TEXT("Weapons"),TEXT("Armor"),TEXT("Boots"),TEXT("Necklaces"),TEXT("Belts"),TEXT("Gloves"),TEXT("Rings"),TEXT("Head")};
    static const TCHAR* Rarities[]={TEXT("All rarities"),TEXT("Common"),TEXT("Magic"),TEXT("Rare"),TEXT("Unique"),TEXT("Legendary")};
    static const TCHAR* Sorts[]={TEXT("Newest"),TEXT("Rarity"),TEXT("Slot"),TEXT("Name"),TEXT("Level")};
    Button(TEXT("FilterItems"),Filters[FMath::Clamp(InventoryFilter,0,8)],104,253,155,31,true,InventoryFilter!=0);
    Button(TEXT("RarityItems"),Rarities[FMath::Clamp(InventoryRarity,0,5)],267,253,159,31,true,InventoryRarity!=0);
    Button(TEXT("SortItems"),Sorts[FMath::Clamp(InventorySort,0,4)],434,253,153,31);
    Button(TEXT("FavoritesOnly"),bFavoritesOnly?TEXT("Favorites"):TEXT("All / favorites"),595,253,161,31,true,bFavoritesOnly);
    const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Visible.Num(),RogueGearLayout::PerPage));
    ItemPage=FMath::Clamp(ItemPage,0,Pages-1);
    for(int32 Cell=0;Cell<RogueGearLayout::PerPage;++Cell)
    {
        const FBox2D B=RogueGearLayout::Cell(Cell); const FVector2D P=B.Min;
        const int32 Position=ItemPage*RogueGearLayout::PerPage+Cell;
        if(!Visible.IsValidIndex(Position))
        {
            Rect(P.X,P.Y,74,74,FLinearColor::Black);
            TalentFrame(false,true,false,P.X,P.Y,74,FLinearColor(.27f,.19f,.085f,1));
            continue;
        }
        SelectionFrame(P.X,P.Y,74,74,false,false,true,RogueSelectionStyle::Bronze,3.f);
        const int32 Index=Visible[Position]; const FRogueItem& Item=View->Inventory[Index];
        const bool bCompatible=IsSalvageOpen()?Profile()->GetSalvageItemReason(Item.Id).IsEmpty():View->IsItemCompatible(Index), bHover=RogueGearLayout::Contains(B,Pointer);
        Icon(URogueProgression::GetItemIconName(Item),P.X+6,P.Y+6,62,bCompatible?FLinearColor::White:FLinearColor(.17f,.17f,.17f,.70f));
        Border(P.X+2,P.Y+2,70,70,bCompatible?URogueProgression::RarityColor(Item.Rarity)*.68f:Muted*.22f,1.2f);
        SelectionFrame(P.X,P.Y,74,74,bHover,SelectedItemId==Item.Id,true,
            bCompatible?URogueProgression::RarityColor(Item.Rarity):Muted,3.f,false);
        if(View->IsItemEquipped(Index))
        { Rect(P.X+5,P.Y+48,20,23,FLinearColor(0,0,0,.88f)); Label(TEXT("E"),P.X+15,P.Y+48,10,Teal,18,true,23); }
        if(Item.bFavorite) Label(TEXT("*"),P.X+9,P.Y+2,16,Gold,16,true,22);
        if(Item.bLocked) { Rect(P.X+49,P.Y+49,22,22,FLinearColor(0,0,0,.8f)); EquipmentSymbol(9,P.X+49,P.Y+49,22,22); }
        const FName Hit(*FString::Printf(TEXT("GearItem%d"),Index));
        GearRegions.Add({B,Item.Id,INDEX_NONE,Hit});
        AddHitBox(UIOrigin+P*UIScale,FVector2D(74,74)*UIScale,Hit,true);
    }
    if(Visible.IsEmpty()) Label(TEXT("No items match these filters."),432,477,22,Muted,560,true,70,true);
    Button(TEXT("PrevItems"),TEXT("<"),108,716,44,31,ItemPage>0);
    Label(FString::Printf(TEXT("%d / %d"),ItemPage+1,Pages),220,720,13,Muted,120,true,26);
    Button(TEXT("NextItems"),TEXT(">"),286,716,44,31,ItemPage+1<Pages);
    Line(108,706,756,706,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.55f),1);
    Label(IsSalvageOpen()?TEXT("Hover to inspect  /  Wheel: pages"):bGearForge?TEXT("Drag to anvil  /  L: lock  /  F: favorite"):bGearReadOnly?TEXT("Inspect equipment  /  Wheel: pages"):
        TEXT("Right-click: equip  /  Drag to a slot"),352,716,11,Muted,406,false,29);
    SelectedItem=View->FindItemIndex(SelectedItemId);
    const FRogueItem* Selected=View->Inventory.IsValidIndex(SelectedItem)?&View->Inventory[SelectedItem]:nullptr;
    const FRogueGearRegion* Hover=IsSalvageOpen()?GearRegionAt(Pointer):nullptr;
    const int32 HoverIndex=Hover?View->FindItemIndex(Hover->ItemId):INDEX_NONE;
    const FRogueItem* Summary=View->Inventory.IsValidIndex(HoverIndex)?&View->Inventory[HoverIndex]:Selected;
    FString SummaryText=Summary?Summary->Name:TEXT("Select an item to inspect it");
    if(IsSalvageOpen()&&Summary)
    {
        const FString Reason=Profile()->GetSalvageItemReason(Summary->Id);
        SummaryText+=Reason.IsEmpty()?FString::Printf(TEXT("  /  +%d obols"),Profile()->GetSalvageValue(Profile()->FindItemIndex(Summary->Id))):TEXT("  /  ")+Reason;
    }
    Label(SummaryText,108,754,IsSalvageOpen()?12:13,Summary?URogueProgression::RarityColor(Summary->Rarity):Muted,bGearReadOnly||IsSalvageOpen()||bGearForge?640:290,false,46,!IsSalvageOpen());
    if(!bGearReadOnly&&!IsSalvageOpen()&&!bGearForge)
    {
        Button(TEXT("GoForge"),TEXT("TO FORGE"),400,762,126,33,Selected&&!Selected->bLocked&&!Selected->Affixes.IsEmpty()&&!View->HasPendingReroll());
        Button(TEXT("Salvage"),TEXT("OPEN SALVAGE"),544,762,212,33);
    }
}

void ARogueHUD::DrawGearCharacterHeader(URogueProgression* View,float X,float W,bool bCompact)
{
    using namespace RogueEquipmentUI;
    const float C=X+W*.5f; const URogueCharacterDefinition* Character=View->GetCharacterDefinition();
    Label(bCompact?TEXT("HEPHAESTUS' FORGE"):TEXT("CHARACTER LOADOUT"),X+30,211,17,Gold,W-60,false,31,true);
    Button(TEXT("GearPrevHero"),TEXT("<"),X+30,260,36,38);
    Button(TEXT("GearNextHero"),TEXT(">"),X+W-66,260,36,38);
    if(bCompact)
    {
        CharacterPortrait(InspectedCharacterId,X+72,246,54,48);
        Label(Character?Character->DisplayName.ToString():TEXT("The exile"),C+18,249,21,Ivory,W-205,true,38,true);
    }
    else
    {
        CharacterPortrait(InspectedCharacterId,X+86,247,74,72);
        Label(Character?Character->DisplayName.ToString():TEXT("The exile"),X+178,257,23,Ivory,W-264,false,38,true);
        Label(Profile()->GetActiveCharacterId()==InspectedCharacterId?TEXT("Current character"):TEXT("Browsing loadout"),X+178,296,11,Muted,W-264,false,25);
        Line(X+30,335,X+W-30,335,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.55f),1);
    }
}

void ARogueHUD::DrawGearSlots(URogueProgression* View)
{
    using namespace RogueEquipmentUI;
    ArtFrame(TEXT("StonePanel"),96,13,816,192,552,623);
    DrawGearCharacterHeader(View,816,552,false);
    EquipmentSymbol(1,937,424,310,310,FLinearColor(.31f,.27f,.19f,.42f));
    for(int32 S=0;S<URogueProgression::GetEquipmentSlotCount();++S)
    {
        const FBox2D B=RogueGearLayout::Slot(S); const FVector2D P=B.Min;
        const FRogueItem* Item=View->GetEquippedItemAtSlot(S); const bool bHover=RogueGearLayout::Contains(B,Pointer);
        SelectionFrame(P.X,P.Y,72,72,bHover,false,true,RogueSelectionStyle::Bronze,3.f);
        if(Item) Icon(URogueProgression::GetItemIconName(*Item),P.X+4,P.Y+4,64);
        else if(S==8) Icon(TEXT("CorinthianHelm"),P.X+10,P.Y+10,52,FLinearColor(.35f,.35f,.35f,.65f));
        else EquipmentSymbol(S>=6?8:S+2,P.X+10,P.Y+10,52,52,FLinearColor(.45f,.45f,.42f,.8f));
        FLinearColor Frame=Item?URogueProgression::RarityColor(Item->Rarity):Gold*.55f;
        if(bGearDragging)
        {
            const int32 Index=View->FindItemIndex(GearDragItem);
            if(View->CanEquipItem(Index,S)) Frame=Teal; else if(bHover) Frame=Red;
        }
        else if(bHover) Frame=Gold;
        SelectionFrame(P.X,P.Y,72,72,bHover,false,true,Frame,3.f,false);
        if(Item&&Item->bLocked) EquipmentSymbol(9,P.X+47,P.Y+47,22,22);
        Label(URogueProgression::EquipmentSlotName(S),P.X+36,P.Y+76,11,S>=6&&RingReplacementSlot==S?Gold:Muted,142,true,26);
        const FName Hit(*FString::Printf(TEXT("GearSlot%d"),S));
        GearRegions.Add({B,Item?Item->Id:FGuid(),S,Hit}); AddHitBox(UIOrigin+P*UIScale,FVector2D(72,72)*UIScale,Hit,true);
    }
    Label(TEXT("Select Ring 1 or Ring 2 for item comparisons."),1092,785,10,Muted,488,true,24);
}

void ARogueHUD::DrawInventory(URogueProgression* Progression)
{
    bGearReadOnly=Mode()&&Mode()->bRunOverviewOpen; bGearForge=false;
    URogueProgression* View=EquipmentView(); if(!View) return; DrawGearCollection(View); DrawGearSlots(View);
}

void ARogueHUD::DrawGearOverlay()
{
    if(!IsGearOpen()) { GearTooltipBounds=FBox2D(ForceInit); return; }
    URogueProgression* View=IsSalvageOpen()?Profile():EquipmentView(); if(!View) return;
    if(bKeywordInspect&&!bKeywordAwaitingSource)
    {
        if(FrozenKeywordGearRegion.ItemId.IsValid())DrawGearTooltip(View,FrozenKeywordGearRegion);
        return;
    }
    if(GearStatusTime>0)
    { Rect(330,820,780,31,FLinearColor(0,0,0,.92f)); Label(GearStatus,720,824,13,RogueEquipmentUI::Gold,744,true,25); }
    if(IsSalvageOpen()&&(bSalvageHammer||ConfirmSalvageItemId.IsValid()))
    { GearTooltipBounds=FBox2D(ForceInit); TooltipItemId.Invalidate(); return; }
    if(bGearDragging)
    {
        GearTooltipBounds=FBox2D(ForceInit); const int32 I=View->FindItemIndex(GearDragItem);
        if(View->Inventory.IsValidIndex(I))
        { Rect(Pointer.X-31,Pointer.Y-31,62,62,FLinearColor(0,0,0,.76f)); Icon(URogueProgression::GetItemIconName(View->Inventory[I]),Pointer.X-30,Pointer.Y-30,60,FLinearColor(1,1,1,.85f)); }
        return;
    }
    if(RogueGearLayout::Contains(GearTooltipBounds,Pointer)&&TooltipItemId.IsValid())
        if(const FRogueGearRegion* Region=GearRegions.FindByPredicate([&](const FRogueGearRegion& R){return R.ItemId==TooltipItemId;}))
        { DrawGearTooltip(View,*Region); AddHitBox(UIOrigin+GearTooltipBounds.Min*UIScale,GearTooltipBounds.GetSize()*UIScale,TEXT("GearTooltip"),true,50); return; }
    if(const FRogueGearRegion* Region=GearRegionAt(Pointer); Region&&Region->ItemId.IsValid())
    { DrawGearTooltip(View,*Region); AddHitBox(UIOrigin+GearTooltipBounds.Min*UIScale,GearTooltipBounds.GetSize()*UIScale,TEXT("GearTooltip"),true,50); return; }
    GearTooltipBounds=FBox2D(ForceInit); TooltipItemId.Invalidate(); TooltipScroll=0; TooltipMaxScroll=0;
}
