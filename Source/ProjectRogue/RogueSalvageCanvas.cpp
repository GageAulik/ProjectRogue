#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueGameMode.h"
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
    const FLinearColor Ivory(.93f,.86f,.69f,1),Muted(.55f,.56f,.51f,1),Gold(.83f,.58f,.25f,1),Green(.23f,.8f,.47f,1);
    Button(TEXT("SalvageHammer"),bSalvageHammer?TEXT("HAMMER ACTIVE"):TEXT("SALVAGE BY HAND"),846,310,492,66,true,bSalvageHammer);
    DrawSalvageHammer(862,326,36);
    Label(bSalvageHammer?TEXT("Click items to salvage. Esc or right-click puts the hammer away."):
        TEXT("Take the hammer, then click individual items to salvage them."),846,386,13,Muted,492,false,44);
    FRogueSalvageFilter Filter; Filter.SlotFilter=InventoryFilter-1; Filter.RarityFilter=InventoryRarity-1; Filter.bFavoritesOnly=bFavoritesOnly;
    const ERogueSalvageBatch Batches[]={ERogueSalvageBatch::Common,ERogueSalvageBatch::Magic,ERogueSalvageBatch::Rare,ERogueSalvageBatch::All};
    const TCHAR* Ids[]={TEXT("SalvageCommon"),TEXT("SalvageMagic"),TEXT("SalvageRare"),TEXT("SalvageAll")};
    const TCHAR* Names[]={TEXT("COMMON"),TEXT("MAGIC"),TEXT("RARE"),TEXT("SALVAGE ALL")};
    for(int32 I=0;I<4;++I)
    {
        const FRogueSalvageQuote Quote=Account->GetSalvageQuote(Filter,Batches[I]);
        const float Y=442+I*62.f;
        Button(Ids[I],FString::Printf(TEXT("%s  /  %d %s"),Names[I],Quote.ItemIds.Num(),Quote.ItemIds.Num()==1?TEXT("ITEM"):TEXT("ITEMS")),846,Y,326,44,Quote.CanSalvage(),I==3);
        Label(FString::Printf(TEXT("+%lld obols"),Quote.Obols),1258,Y+11,14,Quote.CanSalvage()?Green:Muted,156,true,28);
    }
    Label(TEXT("Uses your current filters across every page."),846,700,13,Gold,492,false,28);
    Label(TEXT("Legendary and Unique: hammer only, with confirmation.\nEquipped, locked, favorite and waiting forge items are protected."),846,736,12,Muted,492,false,59);
}

void ARogueHUD::DrawSalvageOverlay()
{
    if(!IsSalvageOpen()) return;
    const FLinearColor Ivory(.93f,.86f,.69f,1),Muted(.55f,.56f,.51f,1),Gold(.83f,.58f,.25f,1),Green(.23f,.8f,.47f,1);
    URogueProgression* Account=Profile(); if(!Account) return;
    if(ConfirmSalvageItemId.IsValid())
    {
        const int32 Index=Account->FindItemIndex(ConfirmSalvageItemId);
        if(!Account->Inventory.IsValidIndex(Index)) { ConfirmSalvageItemId.Invalidate(); bSalvageClickDrain=true; return; }
        const FRogueItem& Item=Account->Inventory[Index];
        ClearKeywordInspection();
        DrawRect(FLinearColor(0,0,0,.83f),0,0,Canvas->SizeX,Canvas->SizeY);
        AddHitBox(FVector2D::ZeroVector,FVector2D(Canvas->SizeX,Canvas->SizeY),TEXT("SalvageModalBlock"),true,200);
        Rect(414,250,612,390,FLinearColor(.008f,.012f,.015f,.99f));
        ArtFrame(TEXT("StonePanel"),96,18,410,246,620,398);
        Label(TEXT("SALVAGE THIS ITEM?"),720,274,24,Gold,544,true,45,true);
        Icon(URogueProgression::GetItemIconName(Item),684,333,72);
        Label(Item.Name,720,417,23,URogueProgression::RarityColor(Item.Rarity),536,true,52,true);
        Label(URogueProgression::RarityName(Item.Rarity),720,471,15,URogueProgression::RarityColor(Item.Rarity),536,true,30,true);
        const FString Reason=Account->GetSalvageItemReason(Item.Id);
        Label(Reason.IsEmpty()?FString::Printf(TEXT("Permanently destroys this item. Grants +%d obols."),Account->GetSalvageValue(Index)):Reason,
            720,514,15,Reason.IsEmpty()?Ivory:Muted,536,true,49,false,true);
        // Modal hitboxes have priority over both the full-screen blocker and collection.
        Button(TEXT("CancelSalvageItem"),TEXT("KEEP ITEM"),442,578,260,40);
        Button(TEXT("ConfirmSalvageItem"),TEXT("SALVAGE ITEM"),738,578,260,40,Reason.IsEmpty(),true);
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
