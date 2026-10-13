#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueGameMode.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"

void ARogueHUD::DrawSalvageHammer(float X,float Y,float Size,FLinearColor Tint)
{
    // Small, code-native pixel cursor: bronze hammer head and ashwood handle.
    static const char* Rows[]={
        "................","..111111111111..","..123333333321..","..122222222221..",
        "..122222222221..","..111111111111..",".......141......",".......141......",
        ".......141......",".......141......",".......141......",".......141......",
        ".......141......",".......141......",".......111......","................"};
    const FLinearColor Colors[]={FLinearColor::Transparent,FLinearColor(.22f,.105f,.045f,1),
        FLinearColor(.37f,.24f,.10f,1),FLinearColor(.84f,.65f,.32f,1),FLinearColor(.57f,.33f,.12f,1)};
    const float Pixel=Size/16.f;
    for(int32 R=0;R<16;++R) for(int32 C=0;C<16;++C)
        if(Rows[R][C]!='.') Rect(X+C*Pixel,Y+R*Pixel,Pixel,Pixel,Colors[Rows[R][C]-'0']*Tint);
}

void ARogueHUD::DrawSalvage(URogueProgression* Account)
{
    if(!Account) return;
    const auto Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold,Green=RogueSelectionStyle::Success;
    Button(TEXT("SalvageHammer"),bSalvageHammer?TEXT("HAMMER ACTIVE"):TEXT("TAKE HAMMER"),846,310,492,50,true,bSalvageHammer);
    DrawSalvageHammer(888,320,30);
    Label(bSalvageHammer?TEXT("Click an item to salvage it. Right-click or Escape to stop."):
        TEXT("Salvage individual items. Unique and Legendary gear require confirmation."),846,373,13,Muted,492,false,58);
    Line(846,440,1338,440,Gold.CopyWithNewOpacity(.5f),1);
    Label(TEXT("MATCHING ITEMS"),846,453,13,Gold,268,false,29,true);
    Label(TEXT("All pages / Current filters"),1190,454,11,Muted,294,true,27);
    FRogueSalvageFilter Filter; Filter.SlotFilter=InventoryFilter-1; Filter.RarityFilter=InventoryRarity-1; Filter.bFavoritesOnly=bFavoritesOnly;
    const ERogueSalvageBatch Batches[]={ERogueSalvageBatch::Common,ERogueSalvageBatch::Magic,ERogueSalvageBatch::Rare,ERogueSalvageBatch::All};
    const TCHAR* Ids[]={TEXT("SalvageCommon"),TEXT("SalvageMagic"),TEXT("SalvageRare"),TEXT("SalvageAll")};
    const TCHAR* Names[]={TEXT("COMMON"),TEXT("MAGIC"),TEXT("RARE"),TEXT("SALVAGE ALL")};
    for(int32 I=0;I<4;++I)
    {
        const FRogueSalvageQuote Quote=Account->GetSalvageQuote(Filter,Batches[I]);
        const float Y=490+I*52.f;
        Button(Ids[I],FString::Printf(TEXT("%s  /  %d %s"),Names[I],Quote.ItemIds.Num(),Quote.ItemIds.Num()==1?TEXT("ITEM"):TEXT("ITEMS")),846,Y,326,40,Quote.CanSalvage(),I==3);
        Label(FString::Printf(TEXT("+%lld obols"),Quote.Obols),1258,Y+8,14,Quote.CanSalvage()?Green:Muted,156,true,30);
    }
    Line(846,704,1338,704,Gold.CopyWithNewOpacity(.5f),1);
    Label(TEXT("PROTECTED GEAR"),846,718,12,Gold,492,false,26,true);
    Label(TEXT("Equipped, locked, favorite and pending reforge items are kept. Salvage All excludes Unique and Legendary gear."),846,747,12,Muted,492,false,54);
}

void ARogueHUD::DrawSalvageOverlay()
{
    if(!IsSalvageOpen()) return;
    const auto Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold,Green=RogueSelectionStyle::Success;
    URogueProgression* Account=Profile(); if(!Account) return;
    if(ConfirmSalvageItemId.IsValid())
    {
        const int32 Index=Account->FindItemIndex(ConfirmSalvageItemId);
        if(!Account->Inventory.IsValidIndex(Index)) { ConfirmSalvageItemId.Invalidate(); bSalvageClickDrain=true; return; }
        const FRogueItem& Item=Account->Inventory[Index];
        ClearKeywordInspection();
        DrawRect(FLinearColor(0,0,0,.83f),0,0,Canvas->SizeX,Canvas->SizeY);
        AddHitBox(FVector2D::ZeroVector,FVector2D(Canvas->SizeX,Canvas->SizeY),TEXT("SalvageModalBlock"),true,200);
        Rect(414,222,612,450,FLinearColor::Black);
        ArtFrame(TEXT("StonePanel"),96,18,410,218,620,458);
        Label(TEXT("SALVAGE THIS ITEM?"),720,246,23,Gold,544,true,48,true);
        ThemeFrame(ERogueUIFrameRole::Slot,446,319,72,72);
        Icon(URogueProgression::GetItemIconName(Item),450,323,64);
        ThemeSlotRim(446,319,72,URogueProgression::RarityColor(Item.Rarity));
        Label(Item.Name,540,313,20,URogueProgression::RarityColor(Item.Rarity),450,false,69,true);
        Label(URogueProgression::RarityName(Item.Rarity),540,393,13,URogueProgression::RarityColor(Item.Rarity),450,false,30,true);
        Line(442,437,998,437,Gold.CopyWithNewOpacity(.5f),1);
        const FString Reason=Account->GetSalvageItemReason(Item.Id);
        Label(Reason.IsEmpty()?TEXT("Permanently removes this item from the shared collection."):Reason,
            442,459,15,Reason.IsEmpty()?Ivory:Muted,556,false,84);
        if(Reason.IsEmpty())Label(FString::Printf(TEXT("+%d obols"),Account->GetSalvageValue(Index)),720,554,18,Green,536,true,40);
        // Modal hitboxes have priority over both the full-screen blocker and collection.
        Button(TEXT("CancelSalvageItem"),TEXT("KEEP ITEM"),442,614,260,40);
        Button(TEXT("ConfirmSalvageItem"),TEXT("SALVAGE ITEM"),738,614,260,40,Reason.IsEmpty(),true);
        return;
    }
    if(bSalvageHammer && Pointer.X>=0)
    {
        FLinearColor Tint=FLinearColor::White;
        if(const FRogueGearRegion* Region=GearRegionAt(Pointer); Region&&Region->ItemId.IsValid())
            if(!Account->GetSalvageItemReason(Region->ItemId).IsEmpty()) Tint=FLinearColor(.6f,.4f,.4f,1);
        DrawSalvageHammer(Pointer.X+10,Pointer.Y+8,32,Tint);
    }
}
