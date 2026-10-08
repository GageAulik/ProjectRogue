#include "RogueHUD.h"
#include "RogueDealer.h"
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
FBox2D Card(int32 Index)
{
    const FVector2D Position(92.f+(Index%3)*270.f,294.f+(Index/3)*235.f);
    return FBox2D(Position,Position+FVector2D(250,219));
}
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
    Panel(72,192,824,650);
    if(!Progression->EnsureDealerStock())
    {
        Label(TEXT("The dealer's stock could not be saved. Try again before purchasing."),720,365,18,Ivory,1050,true,64);
        return;
    }
    const FRogueDealerStock& Stock=Progression->GetDealerStock();
    if(DealerViewedRotation!=Stock.RotationId)
    {DealerViewedRotation=Stock.RotationId;DealerSelectedOffer=0;DealerStatus.Reset();TooltipScroll=0;}
    if(!DealerCharacterView||DealerCharacterView->GetActiveCharacterId()!=DealerCharacterId||
        DealerViewRotation!=Stock.RotationId||DealerViewObols!=Progression->Obols||DealerViewItemCount!=Progression->Inventory.Num())RefreshDealerView(Progression);
    if(!DealerCharacterView)return;
    if(Stock.Offers.IsEmpty())
    {
        Label(TEXT("No offers are available."),484,355,20,Muted,730,true,64);
        return;
    }
    DealerSelectedOffer=FMath::Clamp(DealerSelectedOffer,0,Stock.Offers.Num()-1);
    Label(TEXT("AVAILABLE OFFERS"),108,214,19,Gold,752,false,34,true);
    Label(TEXT("Purchases go to the shared collection."),108,256,13,Muted,752,false,28);
    Panel(918,192,430,91);
    Label(TEXT("COMPARE LOADOUT"),1133,207,12,Gold,378,true,25,true);
    const auto* Character=DealerCharacterView->GetCharacterDefinition();
    Button(TEXT("DealerCharacterPrev"),TEXT("‹"),934,241,36,30);
    Label(Character?Character->DisplayName.ToString():DealerCharacterId.ToString(),1133,240,19,Ivory,302,true,32,true);
    Button(TEXT("DealerCharacterNext"),TEXT("›"),1296,241,36,30);
    for(int32 I=0;I<Stock.Offers.Num();++I)
    {
        const auto& Offer=Stock.Offers[I];const auto& Item=Offer.Item;
        const FBox2D Bounds=Card(I);const float X=Bounds.Min.X,Y=Bounds.Min.Y,W=Bounds.GetSize().X;
        const FLinearColor Rarity=Progression->RarityColor(Item.Rarity);
        ArtFrame(TEXT("StonePanel"),96,8,X,Y,W,Bounds.GetSize().Y);
        if(I==DealerSelectedOffer)Border(X+4,Y+4,W-8,Bounds.GetSize().Y-8,Gold,2);
        PixelIconFrame(X+12,Y+13,72,I==DealerSelectedOffer);
        Icon(URogueProgression::GetItemIconName(Item),X+16,Y+17,64,Offer.bSold?FLinearColor(.48f,.48f,.48f,1):FLinearColor::White);
        Label(Item.Name,X+16,Y+100,16,Rarity,W-32,false,67,true);
        const FString Category=Item.Slot==ERogueSlot::Weapon?Progression->WeaponName(Item.WeaponType):Progression->SlotName(Item.Slot);
        Label(Progression->RarityName(Item.Rarity)+TEXT("\n")+Category,X+98,Y+17,12,Muted,W-114,false,51);
        Label(FString::Printf(TEXT("Level %d"),Item.ItemLevel),X+98,Y+72,11,Muted,W-114,false,25);
        AddHitBox(UIOrigin+Bounds.Min*UIScale,FVector2D(W,175)*UIScale,FName(*FString::Printf(TEXT("DealerSelect_%d"),I)),true,2);
        const FString Reason=Progression->GetDealerPurchaseReason(I);
        Button(FName(*FString::Printf(TEXT("DealerBuy_%d"),I)),Offer.bSold?TEXT("Sold"):
            FString::Printf(TEXT("Buy · %d obols"),Offer.Price),X+15,Y+178,W-30,30,Reason.IsEmpty(),I==DealerSelectedOffer);
    }
    const auto& Selected=Stock.Offers[DealerSelectedOffer];
    if(Selected.Item.Slot==ERogueSlot::Ring)
    {
        Button(TEXT("DealerRing1"),TEXT("Ring 1"),934,799,192,34,true,DealerRingReplacementSlot==6);
        Button(TEXT("DealerRing2"),TEXT("Ring 2"),1140,799,192,34,true,DealerRingReplacementSlot==7);
    }
    Line(108,767,860,767,Gold.CopyWithNewOpacity(.45f),1);
    Label(DealerStatus.IsEmpty()?TEXT("Stock refreshes after a completed descent with enough progress. No paid refresh."):DealerStatus,
        108,784,13,DealerStatus.IsEmpty()?Muted:Gold,752,false,46);
    // Preserve all normal equipment-menu state while using its authoritative
    // comparison and correctly targeted ring-replacement helper.
    TGuardValue<TObjectPtr<URogueProgression>> ViewGuard(GearView,DealerCharacterView);
    TGuardValue<int32> RingGuard(RingReplacementSlot,DealerRingReplacementSlot);
    TGuardValue<bool> ReadOnlyGuard(bGearReadOnly,true);
    TGuardValue<FName> CharacterGuard(KeywordCharacter,DealerCharacterId);
    TGuardValue<ERogueWeapon> WeaponGuard(KeywordWeapon,DealerCharacterView->GetPrimaryWeapon());
    FRogueGearRegion Region;Region.Bounds=Card(DealerSelectedOffer);Region.ItemId=Selected.Item.Id;
    Region.Slot=Selected.Item.Slot==ERogueSlot::Ring?DealerRingReplacementSlot:INDEX_NONE;
    DrawGearTooltip(DealerCharacterView,Region,Selected.bSold?TEXT("Purchased offer"):TEXT("Dealer offer"));
}

void ARogueHUD::HandleDealerClick(const FString& Id,URogueProgression* Progression)
{
    if(!Progression||IsKeywordInputBlocked())return;
    if(Id==TEXT("DealerCharacterPrev")||Id==TEXT("DealerCharacterNext"))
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
    float MX=0,MY=0;if(PC->GetMousePosition(MX,MY)&&UIScale>0.f)Pointer=(FVector2D(MX,MY)-UIOrigin)/UIScale;
    const int32 Wheel=PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)?-1:PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)?1:0;
    if(Wheel&&RogueGearLayout::Contains(GearTooltipBounds,Pointer))
        TooltipScroll=FMath::Clamp(TooltipScroll+Wheel*64.f,0.f,TooltipMaxScroll);
    // Keep the ordinary gear-input path from clearing this inspection tooltip
    // on every frame. Escape and Tab still reach the normal menu close path.
    return true;
}
