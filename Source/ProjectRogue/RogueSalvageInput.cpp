#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueGameMode.h"
#include "RogueAudio.h"

bool ARogueHUD::IsSalvageOpen() const
{
    const ARogueGameMode* Game=Mode();
    return Game&&Game->Phase==ERoguePhase::Preparation&&Game->bSanctuaryMenuOpen&&PreparationTab==5&&ForgeTab==1;
}

void ARogueHUD::ResetSalvageMode()
{
    bSalvageHammer=false; ConfirmSalvageItemId.Invalidate(); bSalvageClickDrain=false;
}

void ARogueHUD::SetForgeTab(int32 Tab)
{
    ResetSalvageMode(); CancelGearDrag(); ClearKeywordInspection();
    ForgeTab=FMath::Clamp(Tab,0,1); TooltipItemId.Invalidate(); TooltipScroll=0;
    GearTooltipBounds=FBox2D(ForceInit); GearRegions.Reset(); InvalidateInventoryView();
}

void ARogueHUD::FinishSalvageMutation()
{
    URogueProgression* Account=Profile(); if(!Account) return;
    CancelGearDrag(); ConfirmSalvageItemId.Invalidate();
    if(Account->FindItemIndex(SelectedItemId)==INDEX_NONE) SelectedItemId.Invalidate();
    if(Account->FindItemIndex(AnvilItemId)==INDEX_NONE) { AnvilItemId.Invalidate(); CraftAffix=INDEX_NONE; bCraftPoolOpen=false; }
    TooltipItemId.Invalidate(); TooltipScroll=0; TooltipMaxScroll=0; GearTooltipBounds=FBox2D(ForceInit); GearRegions.Reset();
    RefreshEquipmentView();
    ItemPage=FMath::Clamp(ItemPage,0,FMath::Max(0,FMath::DivideAndRoundUp(VisibleInventory(Account).Num(),RogueGearLayout::PerPage)-1));
    FRogueAudio::Play(this,TEXT("Forge"));
}

void ARogueHUD::HammerSalvageItem(const FGuid& ItemId)
{
    if(!IsSalvageOpen()||!bSalvageHammer||bSalvageClickDrain||LastSalvageActionFrame==GFrameCounter) return;
    URogueProgression* Account=Profile(); if(!Account) return;
    const int32 Index=Account->FindItemIndex(ItemId); if(!Account->Inventory.IsValidIndex(Index)) return;
    GearStatus=Account->GetSalvageItemReason(ItemId); GearStatusTime=4.f;
    if(!GearStatus.IsEmpty()) return;
    CancelGearDrag();
    const FRogueItem& Item=Account->Inventory[Index];
    if(Item.Rarity==ERogueRarity::Unique||Item.Rarity==ERogueRarity::Legendary)
    { ConfirmSalvageItemId=ItemId; ClearKeywordInspection(); bSalvageClickDrain=true; return; }
    LastSalvageActionFrame=GFrameCounter;
    const int32 Value=Account->GetSalvageValue(Index);
    if(Account->SalvageItemById(ItemId,false,&GearStatus))
    { FinishSalvageMutation(); GearStatus=FString::Printf(TEXT("Salvaged item. +%d obols."),Value); }
    bSalvageClickDrain=true;
}

bool ARogueHUD::HandleSalvageClick(const FString& Id)
{
    URogueProgression* Account=Profile(); if(!Account) return false;
    if(ConfirmSalvageItemId.IsValid())
    {
        if(Id==TEXT("CancelSalvageItem")) { ConfirmSalvageItemId.Invalidate(); bSalvageClickDrain=true; }
        else if(Id==TEXT("ConfirmSalvageItem")&&LastSalvageActionFrame!=GFrameCounter)
        {
            LastSalvageActionFrame=GFrameCounter;
            const FGuid ItemId=ConfirmSalvageItemId;
            const int32 Value=Account->GetSalvageValue(Account->FindItemIndex(ItemId));
            if(Account->SalvageItemById(ItemId,true,&GearStatus))
            { FinishSalvageMutation(); GearStatus=FString::Printf(TEXT("Salvaged item. +%d obols."),Value); }
            else ConfirmSalvageItemId.Invalidate();
            GearStatusTime=4.f; bSalvageClickDrain=true;
        }
        return true;
    }
    if(Id==TEXT("Salvage")) { SetPreparationTab(5); SetForgeTab(1); return true; }
    if(PreparationTab!=5) return false;
    if(Id==TEXT("ForgeReforgeTab")) { SetForgeTab(0); return true; }
    if(Id==TEXT("ForgeSalvageTab")) { SetForgeTab(1); return true; }
    if(!IsSalvageOpen()) return false;
    if(Id==TEXT("SalvageHammer"))
    { bSalvageHammer=!bSalvageHammer; CancelGearDrag(); TooltipItemId.Invalidate(); return true; }
    ERogueSalvageBatch Batch;
    if(Id==TEXT("SalvageCommon")) Batch=ERogueSalvageBatch::Common;
    else if(Id==TEXT("SalvageMagic")) Batch=ERogueSalvageBatch::Magic;
    else if(Id==TEXT("SalvageRare")) Batch=ERogueSalvageBatch::Rare;
    else if(Id==TEXT("SalvageAll")) Batch=ERogueSalvageBatch::All;
    else return false;
    if(bSalvageClickDrain||LastSalvageActionFrame==GFrameCounter) return true;
    FRogueSalvageFilter Filter; Filter.SlotFilter=InventoryFilter-1; Filter.RarityFilter=InventoryRarity-1; Filter.bFavoritesOnly=bFavoritesOnly;
    const FRogueSalvageQuote Quote=Account->GetSalvageQuote(Filter,Batch);
    LastSalvageActionFrame=GFrameCounter; GearStatusTime=4.f;
    if(Account->SalvageQuotedItems(Quote,&GearStatus))
    { FinishSalvageMutation(); GearStatus=FString::Printf(TEXT("Salvaged %d items. +%lld obols."),Quote.ItemIds.Num(),Quote.Obols); }
    bSalvageClickDrain=true;
    return true;
}
