#include "RogueHUD.h"
#include "RogueNumberFormatting.h"
#include "RogueProgression.h"
#include "RogueSelectionStyle.h"
#include "Misc/ScopeExit.h"

void ARogueHUD::DrawForge(URogueProgression* Progression)
{
    const auto Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold,Green=RogueSelectionStyle::Success;
    bGearReadOnly=false; bGearForge=true;
    URogueProgression* View=EquipmentView(); if(!View) return;
    DrawGearCollection(ForgeTab==1?Progression:View); ArtFrame(TEXT("StonePanel"),96,13,816,192,552,623);
    BeginKeywordSource(TEXT("Forge"),TEXT("Forge"),FBox2D(FVector2D(816,192),FVector2D(1368,815)));
    ON_SCOPE_EXIT {EndKeywordSource();};
    Label(TEXT("HEPHAESTUS' FORGE"),846,211,17,Gold,492,false,31,true);
    Button(TEXT("ForgeReforgeTab"),TEXT("REFORGE"),846,253,238,35,true,ForgeTab==0);
    Button(TEXT("ForgeSalvageTab"),TEXT("SALVAGE"),1100,253,238,35,true,ForgeTab==1);
    if(ForgeTab==1) { DrawSalvage(Progression); return; }
    if(View->HasPendingReroll()) AnvilItemId=View->GetPendingReroll().ItemId;
    const int32 Index=View->FindItemIndex(AnvilItemId);
    const FRogueItem* Item=View->Inventory.IsValidIndex(Index)?&View->Inventory[Index]:nullptr;
    const FBox2D Anvil=RogueGearLayout::Anvil();
    Rect(Anvil.Min.X,Anvil.Min.Y,Anvil.GetSize().X,Anvil.GetSize().Y,FLinearColor::Black);
    EquipmentSymbol(0,850,307,104,101);
    if(bGearDragging)
    {
        const int32 Drag=View->FindItemIndex(GearDragItem);
        const bool bEligible=View->Inventory.IsValidIndex(Drag)&&!View->Inventory[Drag].bLocked&&!View->Inventory[Drag].Affixes.IsEmpty()&&!View->HasPendingReroll();
        Border(Anvil.Min.X,Anvil.Min.Y,Anvil.GetSize().X,Anvil.GetSize().Y,bEligible?Green:FLinearColor(.85f,.2f,.18f,1),1.5f);
    }
    if(Item)
    {
        const FBox2D B(FVector2D(866,310),FVector2D(938,382));
        ThemeFrame(ERogueUIFrameRole::Slot,866,310,72,72);
        Icon(URogueProgression::GetItemIconName(*Item),870,314,64);
        ThemeSlotRim(866,310,72,URogueProgression::RarityColor(Item->Rarity));
        GearRegions.Add({B,Item->Id,INDEX_NONE,TEXT("AnvilItem")});
        AddHitBox(UIOrigin+B.Min*UIScale,B.GetSize()*UIScale,TEXT("AnvilItem"),true);
        Label(Item->Name,974,309,20,URogueProgression::RarityColor(Item->Rarity),346,false,68,true);
        Label(FString::Printf(TEXT("%s  /  Item level %d"),*URogueProgression::RarityName(Item->Rarity),Item->ItemLevel),974,383,12,Muted,346,false,29);
    }
    else
    {
        Label(TEXT("Place an item"),974,321,23,Ivory,342,false,43,true);
        Label(TEXT("Drag gear from the shared collection onto the anvil."),974,364,14,Muted,342,false,51);
        Line(846,439,1338,439,Gold.CopyWithNewOpacity(.5f),1);
        Label(TEXT("1. Choose a modifier"),846,472,19,Ivory,492,false,38,true);
        Label(TEXT("The first reforge binds that modifier for future attempts."),846,517,14,Muted,492,false,62);
        Label(TEXT("2. Keep or replace"),846,607,19,Ivory,492,false,38,true);
        Label(TEXT("Pay for one new roll, then keep the current modifier or accept the new result."),846,652,14,Muted,492,false,73);
        Label(TEXT("Placing an item costs nothing."),846,762,13,Gold,492,false,31);
        return;
    }
    if(View->HasPendingReroll())
    {
        const FRoguePendingReroll& Pending=View->GetPendingReroll();
        Line(846,430,1338,430,Gold.CopyWithNewOpacity(.5f),1);
        Label(FString::Printf(TEXT("%d obols paid  /  Choose one result"),Pending.PaidCost),846,446,13,Gold,492,false,31);
        for(int32 I=0;I<2;++I)
        {
            const float X=846+I*254.f; ArtFrame(TEXT("StonePanel"),96,9,X,490,238,207);
            Label(I?TEXT("NEW ROLL"):TEXT("CURRENT"),X+119,510,12,I?Green:Gold,198,true,31,true);
            Label(URogueProgression::DescribeAffix(I?Pending.NewRoll:Pending.OldRoll,View->GetPrimaryWeapon()),X+20,558,17,Ivory,198,false,117);
            Button(I?TEXT("AcceptNewRoll"):TEXT("KeepOldRoll"),I?TEXT("ACCEPT NEW"):TEXT("KEEP CURRENT"),X,750,238,44,true,I==1);
        }
        Label(TEXT("Saved choice  /  No additional charge"),1092,710,12,Muted,492,true,30); return;
    }
    if(!Item->Affixes.IsValidIndex(CraftAffix)) CraftAffix=Item->Affixes.IsValidIndex(Item->RerollSlot)?Item->RerollSlot:0;
    Button(TEXT("RemoveAnvil"),TEXT("REMOVE"),1222,428,116,31);
    Button(TEXT("ForgePool"),bCraftPoolOpen?TEXT("MODIFIERS"):TEXT("OUTCOMES"),846,428,186,31,!Item->Affixes.IsEmpty(),bCraftPoolOpen);
    Label(Item->RerollSlot==INDEX_NONE?TEXT("Choose a modifier to reforge."):
        FString::Printf(TEXT("Bound to modifier %d  /  %d paid attempts"),Item->RerollSlot+1,Item->RerollCount),846,477,12,Muted,492,false,38);
    if(!bCraftPoolOpen)
    {
        for(int32 I=0;I<Item->Affixes.Num();++I)
            Button(FName(*FString::Printf(TEXT("Affix%d"),I)),URogueProgression::DescribeAffix(Item->Affixes[I],View->GetPrimaryWeapon()),846,523+I*40.f,492,35,Item->RerollSlot==INDEX_NONE||Item->RerollSlot==I,CraftAffix==I);
    }
    else
    {
        const auto Options=View->GetRerollOptions(Index,CraftAffix); int64 Total=0;
        for(const auto& O:Options) Total+=FMath::Max(0,O.Weight);
        constexpr int32 PerPage=5; const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Options.Num(),PerPage)); CraftPoolPage=FMath::Clamp(CraftPoolPage,0,Pages-1);
        for(int32 R=0;R<PerPage;++R)
        {
            const int32 I=CraftPoolPage*PerPage+R; if(!Options.IsValidIndex(I)) break;
            const auto& O=Options[I]; const float Y=523+R*30.f;
            if(R%2==0)Rect(846,Y-2,492,28,Gold.CopyWithNewOpacity(.055f));
            Label(URogueProgression::AffixName(O.Type,View->GetPrimaryWeapon()),852,Y,13,Ivory,284,false,28);
            FRogueAffixRoll Low;Low.Type=O.Type;Low.Value=O.Minimum;
            FRogueAffixRoll High;High.Type=O.Type;High.Value=O.Maximum;
            Low=URogueProgression::ResolveAffixForWeapon(Low,View->GetPrimaryWeapon());
            High=URogueProgression::ResolveAffixForWeapon(High,View->GetPrimaryWeapon());
            const FString Range=FString::Printf(TEXT("%s - %s"),*RogueNumberFormatting::Whole(Low.Value),*RogueNumberFormatting::Whole(High.Value));
            Label(FString::Printf(TEXT("%s   %.0f%%"),*Range,Total?100.f*O.Weight/Total:0),1238,Y,12,Green,190,true,28);
        }
        if(Pages>1)Button(TEXT("ForgePoolPrev"),TEXT("<"),846,677,43,27,CraftPoolPage>0);
        Label(FString::Printf(TEXT("Pool %d / %d"),CraftPoolPage+1,Pages),1092,680,11,Muted,140,true,24);
        if(Pages>1)Button(TEXT("ForgePoolNext"),TEXT(">"),1295,677,43,27,CraftPoolPage+1<Pages);
    }
    const FString Reason=View->GetRerollLockReason(Index,CraftAffix);
    Label(Reason.IsEmpty()?TEXT("One paid roll. Keep the current modifier or accept the new one."):Reason,846,711,13,Reason.IsEmpty()?Muted:Gold,492,false,37);
    Button(TEXT("BeginReroll"),FString::Printf(TEXT("REFORGE  /  %d OBOLS"),View->GetRerollCost(Index)),846,755,492,39,Reason.IsEmpty(),true);
}
