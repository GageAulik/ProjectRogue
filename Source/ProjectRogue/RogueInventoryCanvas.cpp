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
    const float CaptionHeight=Label(Caption,X,Y,12,RogueEquipmentUI::Muted,W,false,28,true);
    const float IconTop=Y+CaptionHeight+12.f;
    ThemeFrame(ERogueUIFrameRole::Slot,X,IconTop,72,72);
    Icon(URogueProgression::GetItemIconName(Item),X+4,IconTop+4,64);
    ThemeSlotRim(X,IconTop,72,URogueProgression::RarityColor(Item.Rarity));
    const float NameHeight=Label(Item.Name,X+88,IconTop,20,URogueProgression::RarityColor(Item.Rarity),W-88,false,70,true);
    const URogueProgression* View=EquipmentView();
    Label(View?URogueProgression::DescribeItem(Item,View->GetPrimaryWeapon()):URogueProgression::DescribeItem(Item),X,IconTop+FMath::Max(72.f,NameHeight)+16.f,15,RogueEquipmentUI::Ivory,W,false,220);
}

void ARogueHUD::DrawGearCollection(URogueProgression* View)
{
    using namespace RogueEquipmentUI;
    const auto CollectionText=[&](const FString& Value,float X,float CenterY,float Size,FLinearColor Color,float Width,float Height,bool Centered,bool Display)
    {
        while(Size>9.f&&(MeasureLabel(Value,Size,Display)>Width||MeasureLineHeight(Size,Display)>Height))Size-=.5f;
        Label(Value,X,CenterY-MeasureLineHeight(Size,Display)*.5f,Size,Color,Width,Centered,Height,Display);
    };
    ArtFrame(TEXT("StonePanel"),96,13,72,192,718,623);
    CollectionText(TEXT("SHARED COLLECTION"),108,227,19,Gold,492,30,false,true);
    const auto& Visible=VisibleInventory(View);
    CollectionText(FString::Printf(TEXT("%d items"),Visible.Num()),702,227,12,Muted,108,25,true,false);
    static const TCHAR* Filters[]={TEXT("All gear"),TEXT("Weapons"),TEXT("Armor"),TEXT("Boots"),TEXT("Necklaces"),TEXT("Belts"),TEXT("Gloves"),TEXT("Rings"),TEXT("Head")};
    static const TCHAR* Rarities[]={TEXT("All rarities"),TEXT("Common"),TEXT("Magic"),TEXT("Rare"),TEXT("Unique"),TEXT("Legendary")};
    static const TCHAR* Sorts[]={TEXT("Newest"),TEXT("Rarity"),TEXT("Slot"),TEXT("Name"),TEXT("Level")};
    Button(TEXT("FilterItems"),Filters[FMath::Clamp(InventoryFilter,0,8)],108,250,156,36,true,InventoryFilter!=0);
    Button(TEXT("RarityItems"),Rarities[FMath::Clamp(InventoryRarity,0,5)],272,250,156,36,true,InventoryRarity!=0);
    Button(TEXT("SortItems"),Sorts[FMath::Clamp(InventorySort,0,4)],436,250,156,36);
    Button(TEXT("FavoritesOnly"),bFavoritesOnly?TEXT("Favorites"):TEXT("All / favorites"),600,250,156,36,true,bFavoritesOnly);
    const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Visible.Num(),RogueGearLayout::PerPage));
    ItemPage=FMath::Clamp(ItemPage,0,Pages-1);
    for(int32 Cell=0;Cell<RogueGearLayout::PerPage;++Cell)
    {
        const FBox2D B=RogueGearLayout::Cell(Cell); const FVector2D P=B.Min;
        const int32 Position=ItemPage*RogueGearLayout::PerPage+Cell;
        if(!Visible.IsValidIndex(Position))
        {
            ThemeFrame(ERogueUIFrameRole::Slot,P.X,P.Y,74,74,false,false,false);
            continue;
        }
        ThemeFrame(ERogueUIFrameRole::Slot,P.X,P.Y,74,74);
        const int32 Index=Visible[Position]; const FRogueItem& Item=View->Inventory[Index];
        const bool bCompatible=IsSalvageOpen()?Profile()->GetSalvageItemReason(Item.Id).IsEmpty():View->IsItemCompatible(Index), bHover=RogueGearLayout::Contains(B,Pointer);
        // Rarity remains recognizable even while compatibility mutes the icon.
        // Focus highlights the existing rim and never replaces its rarity hue.
        Icon(URogueProgression::GetItemIconName(Item),P.X+6,P.Y+6,62,bCompatible?FLinearColor::White:FLinearColor(.55f,.55f,.55f,1.f));
        ThemeSlotRim(P.X,P.Y,74,URogueProgression::RarityColor(Item.Rarity),bHover||SelectedItemId==Item.Id);
        if(View->IsItemEquipped(Index))
        { Rect(P.X+5,P.Y+48,20,23,FLinearColor(0,0,0,.88f)); CollectionText(TEXT("E"),P.X+15,P.Y+59.5f,10,Teal,18,19,true,false); }
        if(Item.bFavorite) CollectionText(TEXT("*"),P.X+9,P.Y+13,16,Gold,16,22,true,false);
        if(Item.bLocked) { Rect(P.X+49,P.Y+49,22,22,FLinearColor(0,0,0,.8f)); EquipmentSymbol(9,P.X+49,P.Y+49,22,22); }
        const FName Hit(*FString::Printf(TEXT("GearItem%d"),Index));
        GearRegions.Add({B,Item.Id,INDEX_NONE,Hit});
        AddHitBox(UIOrigin+P*UIScale,FVector2D(74,74)*UIScale,Hit,true);
    }
    if(Visible.IsEmpty()) Label(TEXT("No items match these filters."),432,477,22,Muted,560,true,70,true);
    if(Pages>1)
    {
        Button(TEXT("PrevItems"),TEXT("<"),108,714,44,36,ItemPage>0);
        CollectionText(FString::Printf(TEXT("%d / %d"),ItemPage+1,Pages),220,732,13,Muted,120,26,true,false);
        Button(TEXT("NextItems"),TEXT(">"),286,714,44,36,ItemPage+1<Pages);
    }
    Line(108,706,756,706,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.55f),1);
    CollectionText(IsSalvageOpen()?TEXT("Hover to inspect  /  Wheel: pages"):bGearForge?TEXT("Drag to anvil  /  L: lock  /  F: favorite"):bGearReadOnly?TEXT("Inspect equipment  /  Wheel: pages"):
        TEXT("Right-click: equip  /  Drag to a slot"),352,732,11,Muted,404,26,false,false);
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
    Label(SummaryText,108,758,IsSalvageOpen()?12:13,Summary?URogueProgression::RarityColor(Summary->Rarity):Muted,bGearReadOnly||IsSalvageOpen()||bGearForge?648:276,false,44,!IsSalvageOpen());
    if(!bGearReadOnly&&!IsSalvageOpen()&&!bGearForge)
    {
        Button(TEXT("GoForge"),TEXT("TO FORGE"),400,762,126,36,Selected&&!Selected->bLocked&&!Selected->Affixes.IsEmpty()&&!View->HasPendingReroll());
        Button(TEXT("Salvage"),TEXT("OPEN SALVAGE"),544,762,212,36);
    }
}

void ARogueHUD::DrawGearCharacterHeader(URogueProgression* View,float X,float W,bool bCompact)
{
    using namespace RogueEquipmentUI;
    const auto HeaderText=[&](const FString& Value,float TextX,float CenterY,float Size,FLinearColor Color,float Width,float Height,bool Centered,bool Display)
    {
        while(Size>10.f&&(MeasureLabel(Value,Size,Display)>Width||MeasureLineHeight(Size,Display)>Height))Size-=.5f;
        Label(Value,TextX,CenterY-MeasureLineHeight(Size,Display)*.5f,Size,Color,Width,Centered,Height,Display);
    };
    const float C=X+W*.5f; const URogueCharacterDefinition* Character=View->GetCharacterDefinition();
    HeaderText(bCompact?TEXT("HEPHAESTUS' FORGE"):TEXT("CHARACTER LOADOUT"),X+30,227,19,Gold,W-60,30,false,true);
    Button(TEXT("GearPrevHero"),TEXT("<"),X+30,264,36,42);
    Button(TEXT("GearNextHero"),TEXT(">"),X+W-66,264,36,42);
    if(bCompact)
    {
        CharacterPortrait(InspectedCharacterId,X+72,246,54,48);
        HeaderText(Character?Character->DisplayName.ToString():TEXT("The exile"),C+18,276,21,Ivory,W-205,35,true,true);
    }
    else
    {
        CharacterPortrait(InspectedCharacterId,X+86,250,74,72);
        HeaderText(Character?Character->DisplayName.ToString():TEXT("The exile"),X+178,280,23,Ivory,W-264,35,false,true);
        HeaderText(Profile()->GetActiveCharacterId()==InspectedCharacterId?TEXT("Current character"):TEXT("Browsing loadout"),X+178,313,11,Muted,W-264,22,false,false);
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
        ThemeFrame(ERogueUIFrameRole::Slot,P.X,P.Y,72,72);
        if(Item) Icon(URogueProgression::GetItemIconName(*Item),P.X+4,P.Y+4,64);
        else if(S==8) Icon(TEXT("CorinthianHelm"),P.X+10,P.Y+10,52,FLinearColor(.35f,.35f,.35f,.65f));
        else EquipmentSymbol(S>=6?8:S+2,P.X+10,P.Y+10,52,52,FLinearColor(.45f,.45f,.42f,.8f));
        const FLinearColor Frame=Item?URogueProgression::RarityColor(Item->Rarity):Muted*.55f;
        ThemeSlotRim(P.X,P.Y,72,Frame,bHover);
        if(bGearDragging)
        {
            const int32 Index=View->FindItemIndex(GearDragItem);
            // A separate inner drop cue preserves the rarity of worn gear.
            if(View->CanEquipItem(Index,S)) Border(P.X+9,P.Y+9,54,54,Teal,1.f);
            else if(bHover) Border(P.X+9,P.Y+9,54,54,Red,1.f);
        }
        if(Item&&Item->bLocked) EquipmentSymbol(9,P.X+47,P.Y+47,22,22);
        const FString SlotName=URogueProgression::EquipmentSlotName(S);
        float SlotSize=11.f;
        while(SlotSize>8.f&&(MeasureLabel(SlotName,SlotSize)>142.f||MeasureLineHeight(SlotSize)>22.f))SlotSize-=.5f;
        Label(SlotName,P.X+36,P.Y+84-MeasureLineHeight(SlotSize)*.5f,SlotSize,S>=6&&RingReplacementSlot==S?Gold:Muted,142,true,22);
        const FName Hit(*FString::Printf(TEXT("GearSlot%d"),S));
        GearRegions.Add({B,Item?Item->Id:FGuid(),S,Hit}); AddHitBox(UIOrigin+P*UIScale,FVector2D(72,72)*UIScale,Hit,true);
    }
    const FString ComparisonHint=TEXT("Select Ring 1 or Ring 2 for item comparisons.");
    float HintSize=10.f;
    // A 16px box cannot hold the minimum rasterized body line at 900p.
    // Reserve the measured line above the lower rail and below the slot names.
    while(HintSize>8.f&&(MeasureLabel(ComparisonHint,HintSize)>488.f||MeasureLineHeight(HintSize)>22.f))HintSize-=.5f;
    Label(ComparisonHint,1092,793-MeasureLineHeight(HintSize)*.5f,HintSize,Muted,488,true,22);
}

void ARogueHUD::DrawInventory(URogueProgression* Progression)
{
    bGearReadOnly=Mode()&&Mode()->bRunOverviewOpen; bGearForge=false;
    URogueProgression* View=EquipmentView(); if(!View) return; DrawGearCollection(View); DrawGearSlots(View);
}

void ARogueHUD::DrawGearOverlay()
{
    // The dealer already drew its pinned comparison. Preserve its bounds for
    // scrolling instead of clearing them as if no equipment view were open.
    const ARogueGameMode* Game=Mode();
    if(Game&&Game->Phase==ERoguePhase::Preparation&&Game->bSanctuaryMenuOpen&&PreparationTab==8)return;
    if(!IsGearOpen()) { GearTooltipBounds=FBox2D(ForceInit); return; }
    URogueProgression* View=IsSalvageOpen()?Profile():EquipmentView(); if(!View) return;
    if(bKeywordInspect&&!bKeywordAwaitingSource)
    {
        if(FrozenKeywordGearRegion.ItemId.IsValid())DrawGearTooltip(View,FrozenKeywordGearRegion);
        return;
    }
    if(GearStatusTime>0)
    {
        Rect(330,820,780,31,FLinearColor(0,0,0,.92f));
        float StatusSize=13.f;
        while(StatusSize>9.f&&(MeasureLabel(GearStatus,StatusSize)>744.f||MeasureLineHeight(StatusSize)>21.f))StatusSize-=.5f;
        Label(GearStatus,720,835.5f-MeasureLineHeight(StatusSize)*.5f,StatusSize,RogueEquipmentUI::Gold,744,true,21);
    }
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
