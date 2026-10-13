#include "RogueHUD.h"
#include "RogueDealer.h"
#include "RogueDealerLayout.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueGameMode.h"
#include "RogueAudio.h"
#include "RogueSelectionStyle.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace RogueDealerUI
{
const FLinearColor Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold;
}

void ARogueHUD::RefreshDealerView(URogueProgression* Progression)
{
    if(!Progression){DealerCharacterView=nullptr;return;}
    if(DealerCharacterId.IsNone())DealerCharacterId=Progression->GetActiveCharacterId();
    DealerCharacterView=Progression->CreateCharacterView(DealerCharacterId);
    if(!DealerCharacterView)return;
    // This detached inspection collection adds the revealed offers solely for
    // the established stat/affix comparison helpers. It never saves or equips.
    for(const auto& Offer:Progression->GetDealerStock().Offers)
        if(DealerCharacterView->FindItemIndex(Offer.Item.Id)==INDEX_NONE)DealerCharacterView->Inventory.Add(Offer.Item);
    DealerViewObols=Progression->Obols;DealerViewItemCount=Progression->Inventory.Num();
    DealerViewRotation=Progression->GetDealerStock().RotationId;
}

void ARogueHUD::DrawSanctuaryDealer(URogueProgression* Progression)
{
    using namespace RogueDealerUI;
    if(!Progression)return;
    const auto DrawPanel=[&](const FBox2D& B){Panel(B.Min.X,B.Min.Y,B.GetSize().X,B.GetSize().Y);};
    const auto DrawButton=[&](FName Id,const FString& Text,const FBox2D& B,bool bEnabled=true,bool bPrimary=false)
    {Button(Id,Text,B.Min.X,B.Min.Y,B.GetSize().X,B.GetSize().Y,bEnabled,bPrimary);};
    const auto CenteredLine=[&](const FString& Text,const FBox2D& B,float Size,FLinearColor Color,bool bDisplay=false)
    {
        while(Size>11.f&&(MeasureLabel(Text,Size,bDisplay)>B.GetSize().X-4.f||MeasureLineHeight(Size,bDisplay)>B.GetSize().Y))Size-=.5f;
        Label(Text,B.GetCenter().X,B.GetCenter().Y-MeasureLineHeight(Size,bDisplay)*.5f,Size,Color,B.GetSize().X,true,B.GetSize().Y,bDisplay);
    };
    DrawPanel(RogueDealerLayout::OffersPanel());
    if(!Progression->EnsureDealerStock())
    {
        Label(TEXT("The dealer's stock could not be saved. Try again before purchasing."),484,350,18,Ivory,728,true,110);
        return;
    }
    const FRogueDealerStock& Stock=Progression->GetDealerStock();
    if(DealerViewedRotation!=Stock.RotationId)
    {
        // A successful manual refresh has already updated its detached view.
        // Keep that receipt, but replace the quote only when new offers draw.
        const bool bJustCommitted=DealerCharacterView&&DealerViewRotation==Stock.RotationId;
        DealerViewedRotation=Stock.RotationId;DealerSelectedOffer=0;TooltipScroll=0;
        if(!bJustCommitted)DealerStatus.Reset();
    }
    if(!DealerCharacterView||DealerCharacterView->GetActiveCharacterId()!=DealerCharacterId||
        DealerViewRotation!=Stock.RotationId||DealerViewObols!=Progression->Obols||DealerViewItemCount!=Progression->Inventory.Num())RefreshDealerView(Progression);
    if(!DealerCharacterView)return;
    if(Stock.Offers.IsEmpty())
    {
        Label(TEXT("No offers are available."),484,355,20,Muted,730,true,64);
        return;
    }
    DealerSelectedOffer=FMath::Clamp(DealerSelectedOffer,0,Stock.Offers.Num()-1);
    Label(TEXT("AVAILABLE OFFERS"),96,210,19,Gold,328,false,34,true);
    const FString RefreshReason=Progression->GetDealerRefreshReason();
    if(!RefreshReason.IsEmpty())Label(RefreshReason,440,214,12,Gold,432,false,32);
    Label(TEXT("Purchases go to the shared collection."),96,254,13,Muted,776,false,29);
    DrawPanel(RogueDealerLayout::ComparisonHeader());
    CenteredLine(TEXT("COMPARE LOADOUT"),FBox2D(FVector2D(942,204),FVector2D(1344,228)),12,Gold,true);
    const auto* Character=DealerCharacterView->GetCharacterDefinition();
    Button(TEXT("DealerCharacterPrev"),TEXT("‹"),934,234,36,36);
    CenteredLine(Character?Character->DisplayName.ToString():DealerCharacterId.ToString(),
        FBox2D(FVector2D(982,234),FVector2D(1304,270)),19,Ivory,true);
    Button(TEXT("DealerCharacterNext"),TEXT("›"),1316,234,36,36);
    for(int32 I=0;I<Stock.Offers.Num();++I)
    {
        const auto& Offer=Stock.Offers[I];const auto& Item=Offer.Item;
        const FBox2D Bounds=RogueDealerLayout::Card(I,ReadingScale),Buy=RogueDealerLayout::Purchase(I,ReadingScale);
        const float X=Bounds.Min.X,Y=Bounds.Min.Y,W=Bounds.GetSize().X;
        const FLinearColor Rarity=Progression->RarityColor(Item.Rarity);
        const bool bSelected=I==DealerSelectedOffer,bHover=RogueGearLayout::Contains(Bounds,Pointer);
        ThemeFrame(ERogueUIFrameRole::Panel,X,Y,W,Bounds.GetSize().Y,bHover,bSelected,true,Rarity);
        ThemeFrame(ERogueUIFrameRole::Slot,X+16,Y+16,64,64);
        Icon(URogueProgression::GetItemIconName(Item),X+20,Y+20,56,Offer.bSold?FLinearColor(.48f,.48f,.48f,1):FLinearColor::White);
        ThemeSlotRim(X+16,Y+16,64,Rarity,bSelected||bHover);
        Label(Item.Name,X+16,Y+96,16,Rarity,W-32,false,Buy.Min.Y-(Y+96)-8.f,true);
        const FString Category=Item.Slot==ERogueSlot::Weapon?Progression->WeaponName(Item.WeaponType):Progression->SlotName(Item.Slot);
        const float MetaHeight=Label(Progression->RarityName(Item.Rarity)+TEXT("\n")+Category,X+92,Y+16,12,Muted,W-108,false,48);
        Label(FString::Printf(TEXT("Level %d"),Item.ItemLevel),X+92,Y+20+MetaHeight,11,Muted,W-108,false,26);
        // Selecting the offer cannot consume its distinct purchase button.
        AddHitBox(UIOrigin+Bounds.Min*UIScale,FVector2D(W,Buy.Min.Y-Y-4.f)*UIScale,FName(*FString::Printf(TEXT("DealerSelect_%d"),I)),true,2);
        const FString Reason=Progression->GetDealerPurchaseReason(I);
        DrawButton(FName(*FString::Printf(TEXT("DealerBuy_%d"),I)),Offer.bSold?TEXT("Sold"):
            FString::Printf(TEXT("Buy · %d obols"),Offer.Price),Buy,Reason.IsEmpty(),bSelected);
    }
    const auto& Selected=Stock.Offers[DealerSelectedOffer];
    if(Selected.Item.Slot==ERogueSlot::Ring)
    {
        DrawButton(TEXT("DealerRing1"),TEXT("Ring 1"),RogueDealerLayout::Ring(0),true,DealerRingReplacementSlot==6);
        DrawButton(TEXT("DealerRing2"),TEXT("Ring 2"),RogueDealerLayout::Ring(1),true,DealerRingReplacementSlot==7);
    }
    Line(96,768,872,768,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.55f),1);
    const auto Settings=RogueDealer::Config();
    const FString FreeRefresh=FString::Printf(TEXT("Free after a descent lasting %s s, with %d kills or victory."),
        *FString::SanitizeFloat(Settings.MinimumSurvivalSeconds,0),Settings.MinimumKills);
    const FBox2D Message=RogueDealerLayout::StockMessage();
    Label(DealerStatus.IsEmpty()?FreeRefresh:DealerStatus,Message.Min.X,Message.Min.Y,12,DealerStatus.IsEmpty()?Muted:Gold,
        Message.GetSize().X,false,Message.GetSize().Y);
    DrawButton(TEXT("DealerRefresh"),FString::Printf(TEXT("Refresh · %d obols"),Progression->GetDealerRefreshCost()),
        RogueDealerLayout::Refresh(),RefreshReason.IsEmpty());
    // Preserve all normal equipment-menu state while using its authoritative
    // comparison and correctly targeted ring-replacement helper.
    TGuardValue<TObjectPtr<URogueProgression>> ViewGuard(GearView,DealerCharacterView);
    TGuardValue<int32> RingGuard(RingReplacementSlot,DealerRingReplacementSlot);
    TGuardValue<bool> ReadOnlyGuard(bGearReadOnly,true);
    TGuardValue<FName> CharacterGuard(KeywordCharacter,DealerCharacterId);
    TGuardValue<ERogueWeapon> WeaponGuard(KeywordWeapon,DealerCharacterView->GetPrimaryWeapon());
    FRogueGearRegion Region;Region.Bounds=RogueDealerLayout::Card(DealerSelectedOffer,ReadingScale);Region.ItemId=Selected.Item.Id;
    Region.Slot=Selected.Item.Slot==ERogueSlot::Ring?DealerRingReplacementSlot:INDEX_NONE;
    DrawGearTooltip(DealerCharacterView,Region,Selected.bSold?TEXT("Purchased offer"):TEXT("Dealer offer"));
}

void ARogueHUD::HandleDealerClick(const FString& Id,URogueProgression* Progression)
{
    if(!Progression||IsKeywordInputBlocked())return;
    if(Id==TEXT("DealerRefresh"))
    {
        const int32 Cost=Progression->GetDealerRefreshCost();
        if(Progression->RefreshDealerStock(DealerViewedRotation))
        {
            DealerSelectedOffer=0;TooltipScroll=0;
            DealerStatus=FString::Printf(TEXT("Stock refreshed. %d obols spent."),Cost);
            RefreshDealerView(Progression);FRogueAudio::Play(this,TEXT("Menu"));
        }
        else
        {
            DealerStatus=DealerViewedRotation!=Progression->GetDealerStock().RotationId?
                TEXT("Stock changed. Review the new offers before refreshing."):Progression->GetDealerRefreshReason();
            if(DealerStatus.IsEmpty())DealerStatus=TEXT("Refresh could not be saved. Stock and obols are unchanged.");
        }
    }
    else if(Id==TEXT("DealerCharacterPrev")||Id==TEXT("DealerCharacterNext"))
    {
        const auto Characters=Progression->GetAvailableCharacters();if(Characters.IsEmpty())return;
        const int32 Found=Characters.IndexOfByPredicate([&](const auto* C){return C&&C->CharacterId==DealerCharacterId;});
        const int32 Next=(FMath::Max(0,Found)+(Id==TEXT("DealerCharacterNext")?1:Characters.Num()-1))%Characters.Num();
        DealerCharacterId=Characters[Next]->CharacterId;RefreshDealerView(Progression);TooltipScroll=0;
    }
    else if(Id==TEXT("DealerRing1")||Id==TEXT("DealerRing2"))
    {DealerRingReplacementSlot=Id==TEXT("DealerRing1")?6:7;TooltipScroll=0;}
    else if(Id.StartsWith(TEXT("DealerSelect_")))
    {
        const int32 Index=FCString::Atoi(*Id.Mid(13));
        if(Progression->GetDealerStock().Offers.IsValidIndex(Index)){DealerSelectedOffer=Index;TooltipScroll=0;}
    }
    else if(Id.StartsWith(TEXT("DealerBuy_")))
    {
        const int32 Index=FCString::Atoi(*Id.Mid(10));
        const auto& Stock=Progression->GetDealerStock();if(!Stock.Offers.IsValidIndex(Index))return;
        DealerSelectedOffer=Index;
        const FString Name=Stock.Offers[Index].Item.Name;
        if(Progression->PurchaseDealerOffer(Index,DealerViewedRotation))
        {DealerStatus=Name+TEXT(" added to your shared collection.");RefreshDealerView(Progression);FRogueAudio::Play(this,TEXT("Menu"));}
        else
        {
            DealerStatus=Progression->GetDealerPurchaseReason(Index);
            if(DealerStatus.IsEmpty())DealerStatus=TEXT("Purchase could not be saved. No obols were spent.");
        }
    }
}

bool ARogueHUD::HandleDealerInput(float DeltaTime)
{
    const auto* Game=Mode();auto* PC=GetOwningPlayerController();
    if(!Game||Game->Phase!=ERoguePhase::Preparation||!Game->bSanctuaryMenuOpen||PreparationTab!=8||!PC)return false;
    if(IsKeywordInputBlocked())return true;
    if(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::Tab))return false;
    float MX=0,MY=0;
    if(CursorAuditState>0&&UIScale>0.f)Pointer=(ScreenToCanvas(CursorAuditPosition)-UIOrigin)/UIScale;
    else if(PC->GetMousePosition(MX,MY)&&UIScale>0.f)Pointer=(ScreenToCanvas(FVector2D(MX,MY))-UIOrigin)/UIScale;
    const int32 Wheel=PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)?-1:PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)?1:0;
    if(Wheel&&RogueGearLayout::Contains(GearTooltipBounds,Pointer))
        TooltipScroll=FMath::Clamp(TooltipScroll+Wheel*64.f,0.f,TooltipMaxScroll);
    // Keep the ordinary gear-input path from clearing this inspection tooltip
    // on every frame. Escape and Tab still reach the normal menu close path.
    return true;
}
