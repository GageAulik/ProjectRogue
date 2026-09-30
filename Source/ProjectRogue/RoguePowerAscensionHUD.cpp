#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueBlessingLayout.h"
#include "Engine/Canvas.h"
#include "Misc/App.h"

void ARogueHUD::DrawEvolutionNotice(ARogueGameMode* Game)
{
    if(!Game||!Game->Divinity||Game->bInSanctuary||Game->Phase==ERoguePhase::Victory||Game->Phase==ERoguePhase::Defeat)return;
    const FString Notice=Game->Divinity->GetEvolutionNotice();if(Notice.IsEmpty())return;
    // Draw after all modal screens. Its separate clock/queue cannot be replaced
    // by a combat announcement or hidden underneath consecutive level choices.
    const float Y=Game->Phase==ERoguePhase::ChoosingBoon?143.f:12.f;
    Panel(240,Y,960,44,true);
    Label(Notice,720,Y+8,12,FLinearColor(1.f,.86f,.42f),922,true,30);
    Game->Divinity->TickEvolutionNotice(FMath::Clamp(float(FApp::GetDeltaTime()),0.f,.1f));
}

void ARogueHUD::DrawEvolutionChoices(ARogueGameMode* Game)
{
    auto* Powers=Game?Game->Divinity.Get():nullptr;if(!Powers)return;
    const FLinearColor Ivory(.93f,.86f,.69f),Gold(.94f,.75f,.34f),Muted(.65f,.65f,.60f);
    DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Canvas->SizeY);
    ArtRegion(TEXT("BlessingHeader"),FVector2D(24.f/2171.f,140.f/724.f),FVector2D(2124.f/2171.f,368.f/724.f),
        340,5,760,760.f*368.f/2124.f);
    Label(TEXT("DIVINE EVOLUTION"),720,47,27,Ivory,590,true,43,true);
    Label(FString::Printf(TEXT("Divine Sparks available: %d"),Powers->GetDivineSparkCount()),720,101,15,Gold,500,true,28);
    Button(TEXT("EvolutionBack"),TEXT("BACK  [ESC]"),100,837,245,42);
    const auto Eligible=Powers->GetEligibleEvolutionPowers();
    const auto& Definitions=URogueDivinity::GetDefinitions();
    if(!SelectedEvolutionParent.IsNone()&&!Powers->IsEvolutionEligible(SelectedEvolutionParent))SelectedEvolutionParent=NAME_None;
    if(Powers->GetDivineSparkCount()<=0||Eligible.IsEmpty())
    {
        Label(TEXT("Upgrade a power three times, then spend a Divine Spark."),720,333,24,Ivory,940,true,94);
        Label(TEXT("Your Spark is kept until you choose an Evolution."),720,452,17,Muted,900,true,70);
        return;
    }
    if(SelectedEvolutionParent.IsNone())
    {
        Label(TEXT("CHOOSE AN ELIGIBLE POWER"),720,178,23,Ivory,950,true,48,true);
        Label(TEXT("Three upgrades completed. Spend one Divine Spark to evolve."),720,224,14,Muted,950,true,30);
        // Six owned powers fit without random filtering or a hidden fourth offer.
        for(int32 I=0;I<Eligible.Num();++I)
        {
            const int32 Index=URogueDivinity::FindPower(Eligible[I]);if(!Definitions.IsValidIndex(Index))continue;
            const float X=185+(I%2)*548,Y=267+(I/2)*169;
            Panel(X,Y,520,148,true);DiamondPowerIcon(Definitions[Index].IconIndex,X+24,Y+30,78);
            Label(Definitions[Index].Name,X+119,Y+21,22,Ivory,369,false,47,true);
            Label(TEXT("Eligible for Evolution"),X+119,Y+71,14,Gold,369,false,30);
            Button(FName(*(TEXT("EvolutionParent.")+Eligible[I].ToString())),TEXT("CHOOSE"),X+325,Y+105,175,31);
        }
        return;
    }
    const int32 ParentIndex=URogueDivinity::FindPower(SelectedEvolutionParent);
    const auto Branches=RoguePowerAscension::ForParent(SelectedEvolutionParent);
    Label(Definitions[ParentIndex].Name+TEXT(" / choose one Evolution"),720,147,17,Gold,1020,true,37);
    for(int32 I=0;I<Branches.Num();++I)
    {
        const auto& Branch=*Branches[I];const FBox2D Card=RogueBlessingLayout::CardBounds(I,Branches.Num());
        const float X=Card.Min.X;
        ArtRegion(TEXT("BlessingNeutral"),FVector2D::ZeroVector,FVector2D(1,1),Card.Min.X,Card.Min.Y,Card.GetSize().X,Card.GetSize().Y);
        DiamondPowerIcon(Definitions[ParentIndex].IconIndex,X+153,188,98);
        Label(Branch.Name,X+202,326,23,Gold,288,true,77,true);
        Label(TEXT("Evolution / Divine Spark × 1"),X+202,430,14,Ivory,288,true,42);
        Rect(X+58,491,288,1,FLinearColor(.23f,.20f,.16f,1));
        Label(Branch.Description,X+58,510,16,Ivory,288,false,234);
        Button(FName(*(TEXT("EvolutionSelect.")+Branch.Id.ToString())),TEXT("EVOLVE"),X+91,760,222,43);
    }
    Label(TEXT("Keeps your learned upgrades. Uses the same power slot."),825,847,13,Muted,800,true,35);
}
