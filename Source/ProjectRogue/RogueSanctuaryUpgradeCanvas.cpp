#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueSanctuaryUpgrades.h"
#include "RogueCharacterDefinition.h"
#include "RogueAudio.h"

namespace RogueUpgradeUI
{
    const FLinearColor Ivory(.93f,.88f,.77f,1),Muted(.57f,.60f,.56f,1),Gold(.86f,.66f,.31f,1);
    const FLinearColor Reroll(.94f,.69f,.22f,1),Banish(.87f,.25f,.20f,1),Lock(.39f,.78f,.48f,1);
    FLinearColor ActionColor(FName Id) { return Id==TEXT("BlessingReroll")?Reroll:Id==TEXT("BlessingBanish")?Banish:Lock; }
}

void ARogueHUD::DrawSanctuaryDifficulty(URogueProgression* Progression)
{
    using namespace RogueUpgradeUI;
    if(!Progression) return;
    Panel(72,188,1296,640);
    Label(TEXT("+ buys a rank. − refunds what you paid."),104,212,16,Ivory,805,false,34);
    const FRogueDifficultyEffects Effects=Progression->GetDifficultyEffects();
    BeginKeywordSource(TEXT("DifficultyTotal"),TEXT("Equipment rarity"),FBox2D(FVector2D(970,207),FVector2D(1338,247)),
        TEXT("Increases the relative chance of Magic or better equipment. Does not add drops or guarantee a rarity."));
    Label(FString::Printf(TEXT("Equipment rarity +%.0f%%"),Effects.EquipmentRarityWeightBonus*100.f),1160,213,17,Gold,352,true,32);
    EndKeywordSource();
    const auto& Catalog=RogueSanctuaryUpgrades::DifficultyCatalog();
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float Y=258.f+I*104.f;
        const int32 Rank=Progression->GetDifficultySelectedRank(D.Id);
        const int32 Cost=Progression->GetDifficultyPurchaseCost(D.Id);
        const FString Reason=Progression->GetDifficultyPurchaseReason(D.Id);
        Rect(100,Y,1238,94,FLinearColor(.020f,.014f,.012f,.52f));
        Line(116,Y+93,1322,Y+93,FLinearColor(.31f,.25f,.14f,.68f));
        BeginKeywordSource(FName(*(TEXT("Difficulty_")+D.Id.ToString())),D.Name,FBox2D(FVector2D(112,Y+5),FVector2D(756,Y+88)));
        Label(D.Name,122,Y+9,19,Ivory,625,false,32,true);
        Label(D.Description,122,Y+43,13,Muted,625,false,43);
        EndKeywordSource();
        Button(FName(*(TEXT("DifficultyDown_")+D.Id.ToString())),TEXT("−"),999,Y+15,46,40,
            Progression->GetDifficultyRefundReason(D.Id).IsEmpty());
        Label(FString::Printf(TEXT("%d / %d"),Rank,D.RankCosts.Num()),1137,Y+19,23,Rank>0?Gold:Muted,156,true,37);
        Button(FName(*(TEXT("DifficultyUp_")+D.Id.ToString())),TEXT("+"),1229,Y+15,46,40,Reason.IsEmpty());
        const FString NextCost=Rank>=D.RankCosts.Num()?TEXT("Max rank"):FString::Printf(TEXT("Next: %d obols"),Cost);
        Label(NextCost,1137,Y+60,13,Cost>=0&&Progression->Obols<Cost?FLinearColor(.88f,.38f,.28f,1):Muted,310,true,26);
    }
    Label(SanctuaryUpgradeStatus.IsEmpty()?TEXT("Changes apply to your next run."):SanctuaryUpgradeStatus,
        720,792,13,SanctuaryUpgradeStatus.IsEmpty()?Muted:Gold,1216,true,28);
}

void ARogueHUD::DrawSanctuaryBlessingUpgrades(URogueProgression* Progression)
{
    using namespace RogueUpgradeUI;
    if(!Progression) return;
    const auto Characters=Progression->GetAvailableCharacters();
    const URogueCharacterDefinition* Viewed=nullptr;
    for(const auto* C:Characters) if(C&&C->CharacterId==UpgradeCharacterId) { Viewed=C;break; }
    if(!Viewed)
    {
        UpgradeCharacterId=Progression->GetActiveCharacterId();
        for(const auto* C:Characters) if(C&&C->CharacterId==UpgradeCharacterId) { Viewed=C;break; }
    }
    if(!Viewed) return;
    Panel(142,196,1156,604);
    Button(TEXT("UpgradeCharacterPrev"),TEXT("‹"),177,224,44,42,Characters.Num()>1);
    CharacterPortrait(Viewed->CharacterId,244,207,76,96);
    Label(Viewed->DisplayName.ToString(),346,213,27,Ivory,654,false,45,true);
    Label(TEXT("Buy another charge. Refilled at the start of every run."),348,262,14,Muted,820,false,32);
    Button(TEXT("UpgradeCharacterNext"),TEXT("›"),1033,224,44,42,Characters.Num()>1);
    const auto* Active=Progression->GetCharacterDefinition();
    if(Active&&Viewed->CharacterId!=Active->CharacterId)
        Label(TEXT("Playing as ")+Active->DisplayName.ToString(),1165,271,11,Muted,227,true,28);
    const auto& Catalog=RogueSanctuaryUpgrades::BlessingCatalog();
    const FName Illustrations[]={TEXT("MenuReroll"),TEXT("MenuBanish"),TEXT("MenuLock")};
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float X=174.f+I*368.f;constexpr float W=352.f;
        const FLinearColor Accent=ActionColor(D.Id);
        const int32 Capacity=Progression->GetBlessingCapacity(UpgradeCharacterId,D.Id);
        const int32 Maximum=D.BaseCapacity+D.RankCosts.Num(),Cost=Progression->GetBlessingPurchaseCost(UpgradeCharacterId,D.Id);
        const FString Reason=Progression->GetBlessingPurchaseReason(UpgradeCharacterId,D.Id);
        ArtFrame(TEXT("StonePanel"),96,11,X,324,W,411);
        Art(Illustrations[FMath::Min(I,2)],X+126,339,100,100);
        BeginKeywordSource(FName(*(TEXT("BlessingUpgrade_")+D.Id.ToString())),D.Name,FBox2D(FVector2D(X+22,440),FVector2D(X+W-22,645)));
        Label(D.Name,X+W*.5f,444,23,Accent,W-48,true,42,true);
        Label(D.Description,X+25,493,14,Ivory,W-50,false,92);
        Label(FString::Printf(TEXT("%d %s each run"),Capacity,Capacity==1?TEXT("charge"):TEXT("charges")),X+W*.5f,590,17,Ivory,W-48,true,33);
        Label(Capacity>=Maximum?TEXT("Maximum capacity"):FString::Printf(TEXT("Next: %d each run"),Capacity+1),
            X+W*.5f,628,12,Muted,W-48,true,27);
        EndKeywordSource();
        Button(FName(*(TEXT("BlessingBuy_")+D.Id.ToString())),Capacity>=Maximum?TEXT("Fully upgraded"):
            FString::Printf(TEXT("Buy +1 / %d obols"),Cost),X+22,668,W-44,41,Reason.IsEmpty(),true);
        if(!Reason.IsEmpty()&&Capacity<Maximum)Label(Reason,X+W*.5f,711,10,Muted,W-40,true,20);
    }
    Label(SanctuaryUpgradeStatus.IsEmpty()?TEXT("Permanent upgrades for the displayed character. Spending run charges does not reduce this capacity."):SanctuaryUpgradeStatus,
        720,759,12,SanctuaryUpgradeStatus.IsEmpty()?Muted:Gold,1080,true,29);

}

void ARogueHUD::HandleSanctuaryUpgradeClick(const FString& Id,URogueProgression* Progression)
{
    if(!Progression) return;
    bool Changed=false;
    if(PreparationTab==6)
    {
        if(LastDifficultyTransactionFrame==GFrameCounter) return;
        FName Upgrade;
        if(Id.StartsWith(TEXT("DifficultyUp_")))
        {
            Upgrade=FName(*Id.Mid(13));const int32 Cost=Progression->GetDifficultyPurchaseCost(Upgrade);
            Changed=Progression->PurchaseDifficultyRank(Upgrade);
            SanctuaryUpgradeStatus=Changed?FString::Printf(TEXT("Difficulty increased. Spent %d obols."),Cost):Progression->GetDifficultyPurchaseReason(Upgrade);
            if(!Changed&&SanctuaryUpgradeStatus.IsEmpty()) SanctuaryUpgradeStatus=TEXT("Purchase could not be saved. No obols were spent.");
        }
        else if(Id.StartsWith(TEXT("DifficultyDown_")))
        {
            Upgrade=FName(*Id.Mid(15));const int32 Refund=Progression->GetDifficultyRefundAmount(Upgrade);
            Changed=Progression->RefundDifficultyRank(Upgrade);
            SanctuaryUpgradeStatus=Changed?FString::Printf(TEXT("Difficulty decreased. Refunded %d obols."),Refund):Progression->GetDifficultyRefundReason(Upgrade);
            if(!Changed&&SanctuaryUpgradeStatus.IsEmpty()) SanctuaryUpgradeStatus=TEXT("Refund could not be saved. Your rank and obols are unchanged.");
        }
        if(Changed) LastDifficultyTransactionFrame=GFrameCounter;
    }
    else if(PreparationTab==7)
    {
        if(Id==TEXT("UpgradeCharacterPrev")||Id==TEXT("UpgradeCharacterNext"))
        {
            const auto Characters=Progression->GetAvailableCharacters();
            if(!Characters.IsEmpty())
            {
                int32 Index=Characters.IndexOfByPredicate([&](const auto* C){return C&&C->CharacterId==UpgradeCharacterId;});
                Index=(FMath::Max(0,Index)+(Id==TEXT("UpgradeCharacterNext")?1:Characters.Num()-1))%Characters.Num();
                if(Characters[Index]) { UpgradeCharacterId=Characters[Index]->CharacterId;SanctuaryUpgradeStatus.Reset();Changed=true; }
            }
        }
        else if(Id.StartsWith(TEXT("BlessingBuy_")))
        {
            const FName Upgrade(*Id.Mid(12));Changed=Progression->PurchaseBlessingCapacity(UpgradeCharacterId,Upgrade);
            SanctuaryUpgradeStatus=Changed?TEXT("Permanent capacity increased. Charges restore when this character begins a run."):
                Progression->GetBlessingPurchaseReason(UpgradeCharacterId,Upgrade);
            if(!Changed&&SanctuaryUpgradeStatus.IsEmpty()) SanctuaryUpgradeStatus=TEXT("Purchase could not be saved. No obols were spent.");
        }
    }
    if(Changed) FRogueAudio::Play(this,TEXT("Menu"));
}
