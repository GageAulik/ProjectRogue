#include "RogueHUD.h"
#include "RogueNumberFormatting.h"
#include "RogueProgression.h"
#include "Misc/ScopeExit.h"

void ARogueHUD::DrawForge(URogueProgression* Progression)
{
    const FLinearColor Ivory(.93f,.86f,.69f,1),Muted(.55f,.56f,.51f,1),Gold(.83f,.58f,.25f,1),Green(.23f,.8f,.47f,1);
    bGearReadOnly=false; bGearForge=true;
    URogueProgression* View=EquipmentView(); if(!View) return;
    DrawGearCollection(ForgeTab==1?Progression:View); ArtFrame(TEXT("StonePanel"),96,13,816,192,552,623);
    BeginKeywordSource(TEXT("Forge"),TEXT("Forge"),FBox2D(FVector2D(816,192),FVector2D(1368,815)));
    ON_SCOPE_EXIT {EndKeywordSource();};
    Label(TEXT("HEPHAESTUS' FORGE"),1092,211,17,Gold,496,true,31,true);
    Button(TEXT("ForgeReforgeTab"),TEXT("REFORGE"),846,253,238,35,true,ForgeTab==0);
    Button(TEXT("ForgeSalvageTab"),TEXT("SALVAGE"),1100,253,238,35,true,ForgeTab==1);
    if(ForgeTab==1) { DrawSalvage(Progression); return; }
    if(View->HasPendingReroll()) AnvilItemId=View->GetPendingReroll().ItemId;
    const int32 Index=View->FindItemIndex(AnvilItemId);
    const FRogueItem* Item=View->Inventory.IsValidIndex(Index)?&View->Inventory[Index]:nullptr;
    const FBox2D Anvil=RogueGearLayout::Anvil();
    EquipmentSymbol(0,996,294,192,152);
    if(bGearDragging)
    {
        const int32 Drag=View->FindItemIndex(GearDragItem);
        const bool bEligible=View->Inventory.IsValidIndex(Drag)&&!View->Inventory[Drag].bLocked&&!View->Inventory[Drag].Affixes.IsEmpty()&&!View->HasPendingReroll();
        Border(Anvil.Min.X,Anvil.Min.Y,Anvil.GetSize().X,Anvil.GetSize().Y,bEligible?Green:FLinearColor(.85f,.2f,.18f,1),1.5f);
    }
    if(Item)
    {
        const FBox2D B(FVector2D(1054,303),FVector2D(1126,375));
        Rect(1054,303,72,72,FLinearColor(.01f,.014f,.013f,.88f)); Icon(URogueProgression::GetItemIconName(*Item),1058,307,64);
        Border(1054,303,72,72,URogueProgression::RarityColor(Item->Rarity),1.4f);
        GearRegions.Add({B,Item->Id,INDEX_NONE,TEXT("AnvilItem")});
        AddHitBox(UIOrigin+B.Min*UIScale,B.GetSize()*UIScale,TEXT("AnvilItem"),true);
        Label(Item->Name,1092,443,20,URogueProgression::RarityColor(Item->Rarity),476,true,40,true);
    }
    else
    {
        Label(TEXT("Drag an item onto the anvil"),1092,464,24,Ivory,448,true,80,true);
        Label(TEXT("Choose gear from the shared collection.\nPlacing it here costs nothing."),1092,557,17,Muted,446,true,86);
        Label(TEXT("Reforge one modifier, as often as you wish, for obols."),1092,718,15,Gold,452,true,56);
        return;
    }
    if(View->HasPendingReroll())
    {
        const FRoguePendingReroll& Pending=View->GetPendingReroll();
        Label(FString::Printf(TEXT("%d obols paid  /  Choose one result"),Pending.PaidCost),1092,486,13,Muted,456,true,29);
        for(int32 I=0;I<2;++I)
        {
            const float X=842+I*253.f; ArtFrame(TEXT("StonePanel"),96,9,X,529,247,166);
            Label(I?TEXT("NEW OFFER"):TEXT("CURRENT"),X+123,548,12,I?Green:Gold,213,true,30,true);
            Label(URogueProgression::DescribeAffix(I?Pending.NewRoll:Pending.OldRoll,View->GetPrimaryWeapon()),X+20,591,20,Ivory,207,false,85);
            Button(I?TEXT("AcceptNewRoll"):TEXT("KeepOldRoll"),I?TEXT("ACCEPT NEW"):TEXT("KEEP CURRENT"),X,733,247,44,true,I==1);
        }
        Label(TEXT("This choice is saved. No additional charge."),1092,702,12,Muted,464,true,25); return;
    }
    if(!Item->Affixes.IsValidIndex(CraftAffix)) CraftAffix=Item->Affixes.IsValidIndex(Item->RerollSlot)?Item->RerollSlot:0;
    Button(TEXT("RemoveAnvil"),TEXT("REMOVE"),1224,401,116,30);
    Button(TEXT("ForgePool"),bCraftPoolOpen?TEXT("MODIFIERS"):TEXT("OUTCOMES"),846,401,136,30,!Item->Affixes.IsEmpty(),bCraftPoolOpen);
    Label(Item->RerollSlot==INDEX_NONE?TEXT("Choose the one modifier this item will reforge."):
        FString::Printf(TEXT("Bound to modifier %d  /  %d paid attempts"),Item->RerollSlot+1,Item->RerollCount),1092,490,12,Muted,468,true,35);
    if(!bCraftPoolOpen)
    {
        for(int32 I=0;I<Item->Affixes.Num();++I)
            Button(FName(*FString::Printf(TEXT("Affix%d"),I)),URogueProgression::DescribeAffix(Item->Affixes[I],View->GetPrimaryWeapon()),846,536+I*39.f,492,34,Item->RerollSlot==INDEX_NONE||Item->RerollSlot==I,CraftAffix==I);
    }
    else
    {
        const auto Options=View->GetRerollOptions(Index,CraftAffix); int64 Total=0;
        for(const auto& O:Options) Total+=FMath::Max(0,O.Weight);
        constexpr int32 PerPage=5; const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Options.Num(),PerPage)); CraftPoolPage=FMath::Clamp(CraftPoolPage,0,Pages-1);
        for(int32 R=0;R<PerPage;++R)
        {
            const int32 I=CraftPoolPage*PerPage+R; if(!Options.IsValidIndex(I)) break;
            const auto& O=Options[I]; const float Y=532+R*28.f;
            Label(URogueProgression::AffixName(O.Type,View->GetPrimaryWeapon()),848,Y,14,Ivory,268,false,26);
            FRogueAffixRoll Low;Low.Type=O.Type;Low.Value=O.Minimum;
            FRogueAffixRoll High;High.Type=O.Type;High.Value=O.Maximum;
            Low=URogueProgression::ResolveAffixForWeapon(Low,View->GetPrimaryWeapon());
            High=URogueProgression::ResolveAffixForWeapon(High,View->GetPrimaryWeapon());
            const FString Range=FString::Printf(TEXT("%s - %s"),*RogueNumberFormatting::Whole(Low.Value),*RogueNumberFormatting::Whole(High.Value));
            Label(FString::Printf(TEXT("%s   %.0f%%"),*Range,Total?100.f*O.Weight/Total:0),1230,Y,13,Green,214,true,26);
        }
        Button(TEXT("ForgePoolPrev"),TEXT("<"),846,677,43,27,CraftPoolPage>0);
        Label(FString::Printf(TEXT("Pool %d / %d"),CraftPoolPage+1,Pages),1092,680,11,Muted,140,true,24);
        Button(TEXT("ForgePoolNext"),TEXT(">"),1295,677,43,27,CraftPoolPage+1<Pages);
    }
    const FString Reason=View->GetRerollLockReason(Index,CraftAffix);
    Label(Reason.IsEmpty()?TEXT("Pay once, then keep your modifier or accept the new roll."):Reason,846,711,13,Reason.IsEmpty()?Muted:Gold,492,false,37);
    Button(TEXT("BeginReroll"),FString::Printf(TEXT("REFORGE  /  %d OBOLS"),View->GetRerollCost(Index)),846,755,492,39,Reason.IsEmpty(),true);
}
