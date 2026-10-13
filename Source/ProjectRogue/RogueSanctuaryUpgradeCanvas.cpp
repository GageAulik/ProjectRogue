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
    const auto RowText=[&](const FString& Value,float X,float CenterY,float Size,FLinearColor Color,float Width,float Height,bool Centered,bool Display)
    {
        while(Size>10.f&&(MeasureLabel(Value,Size,Display)>Width||MeasureLineHeight(Size,Display)>Height))Size-=.5f;
        Label(Value,X,CenterY-MeasureLineHeight(Size,Display)*.5f,Size,Color,Width,Centered,Height,Display);
    };
    Panel(72,188,1296,640);
    RowText(TEXT("CHALLENGE YOUR NEXT DESCENT"),100,225,20,Ivory,805,32,false,true);
    const FRogueDifficultyEffects Effects=Progression->GetDifficultyEffects();
    BeginKeywordSource(TEXT("DifficultyTotal"),TEXT("Equipment rarity"),FBox2D(FVector2D(970,207),FVector2D(1338,247)),
        TEXT("Increases the relative chance of Magic or better equipment. Does not add drops or guarantee a rarity."));
    RowText(FString::Printf(TEXT("Equipment rarity +%.0f%%"),Effects.EquipmentRarityWeightBonus*100.f),1162,225,17,Gold,352,32,true,false);
    EndKeywordSource();
    const auto& Catalog=RogueSanctuaryUpgrades::DifficultyCatalog();
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float Y=254.f+I*88.f;
        const int32 Rank=Progression->GetDifficultySelectedRank(D.Id);
        const int32 Cost=Progression->GetDifficultyPurchaseCost(D.Id);
        const FString Reason=Progression->GetDifficultyPurchaseReason(D.Id);
        SelectionFrame(100,Y,1238,82,false,Rank>0,true,Gold,4.f);
        BeginKeywordSource(FName(*(TEXT("Difficulty_")+D.Id.ToString())),D.Name,FBox2D(FVector2D(124,Y+9),FVector2D(954,Y+73)));
        RowText(D.Name,124,Y+23,19,Ivory,830,27,false,true);
        RowText(D.Description,124,Y+58,13,Muted,830,26,false,false);
        EndKeywordSource();
        Button(FName(*(TEXT("DifficultyDown_")+D.Id.ToString())),TEXT("−"),1010,Y+10,46,40,
            Progression->GetDifficultyRefundReason(D.Id).IsEmpty());
        RowText(FString::Printf(TEXT("%d / %d"),Rank,D.RankCosts.Num()),1162,Y+30,23,Rank>0?Gold:Muted,156,30,true,false);
        Button(FName(*(TEXT("DifficultyUp_")+D.Id.ToString())),TEXT("+"),1268,Y+10,46,40,Reason.IsEmpty());
        const FString NextCost=Rank>=D.RankCosts.Num()?TEXT("Max rank"):FString::Printf(TEXT("Next: %d obols"),Cost);
        RowText(NextCost,1162,Y+58,13,Cost>=0&&Progression->Obols<Cost?FLinearColor(.88f,.38f,.28f,1):Muted,288,22,true,false);
    }
    RowText(SanctuaryUpgradeStatus.IsEmpty()?TEXT("Changes apply to your next run."):SanctuaryUpgradeStatus,
        720,801,13,SanctuaryUpgradeStatus.IsEmpty()?Muted:Gold,1216,26,true,false);
}

void ARogueHUD::DrawSanctuaryBlessingUpgrades(URogueProgression* Progression)
{
    using namespace RogueUpgradeUI;
    if(!Progression) return;
    const auto CardText=[&](const FString& Value,float X,float CenterY,float Size,FLinearColor Color,float Width,float Height,bool Display)
    {
        while(Size>10.f&&(MeasureLabel(Value,Size,Display)>Width||MeasureLineHeight(Size,Display)>Height))Size-=.5f;
        Label(Value,X,CenterY-MeasureLineHeight(Size,Display)*.5f,Size,Color,Width,true,Height,Display);
    };
    const auto Characters=Progression->GetAvailableCharacters();
    const URogueCharacterDefinition* Viewed=nullptr;
    for(const auto* C:Characters) if(C&&C->CharacterId==UpgradeCharacterId) { Viewed=C;break; }
    if(!Viewed)
    {
        UpgradeCharacterId=Progression->GetActiveCharacterId();
        for(const auto* C:Characters) if(C&&C->CharacterId==UpgradeCharacterId) { Viewed=C;break; }
    }
    if(!Viewed) return;
    Panel(142,196,1156,642);
    Button(TEXT("UpgradeCharacterPrev"),TEXT("‹"),177,224,44,42,Characters.Num()>1);
    CharacterPortrait(Viewed->CharacterId,244,207,76,96);
    CardText(Viewed->DisplayName.ToString(),720,237,27,Ivory,620,44,true);
    CardText(TEXT("Charges refill at the start of every run."),720,280,14,Muted,650,28,false);
    Button(TEXT("UpgradeCharacterNext"),TEXT("›"),1219,224,44,42,Characters.Num()>1);
    const auto* Active=Progression->GetCharacterDefinition();
    if(Active&&Viewed->CharacterId!=Active->CharacterId)
        CardText(TEXT("Playing as ")+Active->DisplayName.ToString(),1165,280,11,Muted,227,26,false);
    const auto& Catalog=RogueSanctuaryUpgrades::BlessingCatalog();
    const FName Illustrations[]={TEXT("MenuReroll"),TEXT("MenuBanish"),TEXT("MenuLock")};
    constexpr float W=264.f,Gap=52.f,Inset=30.f;
    const float StartX=720.f-(Catalog.Num()*W+FMath::Max(0,Catalog.Num()-1)*Gap)*.5f;
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float X=StartX+I*(W+Gap);
        const FLinearColor Accent=ActionColor(D.Id);
        const int32 Capacity=Progression->GetBlessingCapacity(UpgradeCharacterId,D.Id);
        const int32 Maximum=D.BaseCapacity+D.RankCosts.Num(),Cost=Progression->GetBlessingPurchaseCost(UpgradeCharacterId,D.Id);
        const FString Reason=Progression->GetBlessingPurchaseReason(UpgradeCharacterId,D.Id);
        ThemeFrame(ERogueUIFrameRole::Panel,X,316,W,474,false,false,true,Accent);
        Art(Illustrations[FMath::Min(I,2)],X+100,338,64,64);
        BeginKeywordSource(FName(*(TEXT("BlessingUpgrade_")+D.Id.ToString())),D.Name,FBox2D(FVector2D(X+Inset,424),FVector2D(X+W-Inset,682)));
        CardText(D.Name,X+W*.5f,444,22,Accent,W-Inset*2,40,true);
        float DescriptionSize=13.f;
        while(DescriptionSize>10.f&&MeasureKeywordTextHeight(D.Description,W-Inset*2,DescriptionSize,false)>114.f)DescriptionSize-=.5f;
        Label(D.Description,X+Inset,480,DescriptionSize,Ivory,W-Inset*2,false,114);
        CardText(FString::Printf(TEXT("%d %s each run"),Capacity,Capacity==1?TEXT("charge"):TEXT("charges")),X+W*.5f,621,16,Ivory,W-Inset*2,32,false);
        CardText(Capacity>=Maximum?TEXT("Maximum capacity"):FString::Printf(TEXT("Next: %d each run"),Capacity+1),
            X+W*.5f,659,12,Muted,W-Inset*2,25,false);
        EndKeywordSource();
        Button(FName(*(TEXT("BlessingBuy_")+D.Id.ToString())),Capacity>=Maximum?TEXT("Fully upgraded"):
            FString::Printf(TEXT("Buy +1 / %d obols"),Cost),X+Inset,704,W-Inset*2,43,Reason.IsEmpty(),true);
        if(!Reason.IsEmpty()&&Capacity<Maximum)CardText(Reason,X+W*.5f,769,10,Muted,W-Inset*2,22,false);
    }
    CardText(SanctuaryUpgradeStatus.IsEmpty()?TEXT("Permanent upgrades for the displayed character. Spending run charges does not reduce this capacity."):SanctuaryUpgradeStatus,
        720,812,12,SanctuaryUpgradeStatus.IsEmpty()?Muted:Gold,1080,24,false);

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
