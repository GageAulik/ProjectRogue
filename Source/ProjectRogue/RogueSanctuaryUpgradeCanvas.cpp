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
    Label(TEXT("CHALLENGE YOUR NEXT DESCENT"),104,210,20,Ivory,805,false,38,true);
    const FRogueDifficultyEffects Effects=Progression->GetDifficultyEffects();
    BeginKeywordSource(TEXT("DifficultyTotal"),TEXT("Equipment rarity"),FBox2D(FVector2D(970,207),FVector2D(1338,247)),
        TEXT("Increases the relative chance of Magic or better equipment. Does not add drops or guarantee a rarity."));
    Label(FString::Printf(TEXT("Equipment rarity +%.0f%%"),Effects.EquipmentRarityWeightBonus*100.f),1160,213,17,Gold,352,true,32);
    EndKeywordSource();
    const auto& Catalog=RogueSanctuaryUpgrades::DifficultyCatalog();
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float Y=258.f+I*86.f;
        const int32 Rank=Progression->GetDifficultySelectedRank(D.Id);
        const int32 Cost=Progression->GetDifficultyPurchaseCost(D.Id);
        const FString Reason=Progression->GetDifficultyPurchaseReason(D.Id);
        SelectionFrame(100,Y,1238,80,false,Rank>0,true,Gold,4.f);
        BeginKeywordSource(FName(*(TEXT("Difficulty_")+D.Id.ToString())),D.Name,FBox2D(FVector2D(112,Y+5),FVector2D(756,Y+76)));
        Label(D.Name,122,Y+6,19,Ivory,625,false,28,true);
        Label(D.Description,122,Y+35,13,Muted,625,false,40);
        EndKeywordSource();
        Button(FName(*(TEXT("DifficultyDown_")+D.Id.ToString())),TEXT("−"),999,Y+15,46,40,
            Progression->GetDifficultyRefundReason(D.Id).IsEmpty());
        Label(FString::Printf(TEXT("%d / %d"),Rank,D.RankCosts.Num()),1137,Y+19,23,Rank>0?Gold:Muted,156,true,37);
        Button(FName(*(TEXT("DifficultyUp_")+D.Id.ToString())),TEXT("+"),1229,Y+15,46,40,Reason.IsEmpty());
        const FString NextCost=Rank>=D.RankCosts.Num()?TEXT("Max rank"):FString::Printf(TEXT("Next: %d obols"),Cost);
        Label(NextCost,1137,Y+55,13,Cost>=0&&Progression->Obols<Cost?FLinearColor(.88f,.38f,.28f,1):Muted,310,true,23);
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
    Label(TEXT("Charges refill at the start of every run."),348,262,14,Muted,820,false,32);
    Button(TEXT("UpgradeCharacterNext"),TEXT("›"),1033,224,44,42,Characters.Num()>1);
    const auto* Active=Progression->GetCharacterDefinition();
    if(Active&&Viewed->CharacterId!=Active->CharacterId)
        Label(TEXT("Playing as ")+Active->DisplayName.ToString(),1165,271,11,Muted,227,true,28);
    const auto& Catalog=RogueSanctuaryUpgrades::BlessingCatalog();
    const FName Illustrations[]={TEXT("MenuReroll"),TEXT("MenuBanish"),TEXT("MenuLock")};
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float X=246.f+I*316.f;constexpr float W=264.f;
        const FLinearColor Accent=ActionColor(D.Id);
        const int32 Capacity=Progression->GetBlessingCapacity(UpgradeCharacterId,D.Id);
        const int32 Maximum=D.BaseCapacity+D.RankCosts.Num(),Cost=Progression->GetBlessingPurchaseCost(UpgradeCharacterId,D.Id);
        const FString Reason=Progression->GetBlessingPurchaseReason(UpgradeCharacterId,D.Id);
        SelectionFrame(X,316,W,462,false,false,true,Accent);
        Art(Illustrations[FMath::Min(I,2)],X+100,335,64,64);
        BeginKeywordSource(FName(*(TEXT("BlessingUpgrade_")+D.Id.ToString())),D.Name,FBox2D(FVector2D(X+22,425),FVector2D(X+W-22,697)));
        Label(D.Name,X+W*.5f,435,22,Accent,W-74,true,42,true);
        Label(D.Description,X+37,493,13,Ivory,W-74,false,102);
        Label(FString::Printf(TEXT("%d %s each run"),Capacity,Capacity==1?TEXT("charge"):TEXT("charges")),X+W*.5f,604,16,Ivory,W-74,true,38);
        Label(Capacity>=Maximum?TEXT("Maximum capacity"):FString::Printf(TEXT("Next: %d each run"),Capacity+1),
            X+W*.5f,650,12,Muted,W-74,true,32);
        EndKeywordSource();
        Button(FName(*(TEXT("BlessingBuy_")+D.Id.ToString())),Capacity>=Maximum?TEXT("Fully upgraded"):
            FString::Printf(TEXT("Buy +1 / %d obols"),Cost),X+37,699,W-74,41,Reason.IsEmpty(),true);
        if(!Reason.IsEmpty()&&Capacity<Maximum)Label(Reason,X+W*.5f,744,10,Muted,W-74,true,22);
    }
    Label(SanctuaryUpgradeStatus.IsEmpty()?TEXT("Permanent upgrades for the displayed character. Spending run charges does not reduce this capacity."):SanctuaryUpgradeStatus,
        720,804,12,SanctuaryUpgradeStatus.IsEmpty()?Muted:Gold,1080,true,29);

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
