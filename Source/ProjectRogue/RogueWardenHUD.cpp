#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void ARogueHUD::DrawWardenWarnings(ARogueGameMode* Game)
{
    if(!Game || Game->Phase!=ERoguePhase::Playing || Game->bRunOverviewOpen || !PlayerOwner) return;
    // Ground telegraphs are rendered exclusively by ARogueWarningSigil.
    if(const ARogueEnemy* Bull=Game->Miniboss;IsValid(Bull)&&!Bull->bDead)
    {
        const FLinearColor Copper(1.f,.64f,.28f,1.f);
        // Floating outlined lettering and a slim engraved rail leave the scene
        // visible. Measured title height also reserves room at enlarged text size.
        const auto NameplateLabel=[&](const FString& Text,float Y,float Size,FLinearColor Color,bool Display)
        {
            for(const FVector2D Offset:{FVector2D(-1,0),FVector2D(1,0),FVector2D(0,-1),FVector2D(0,1)})
                Label(Text,720+Offset.X,Y+Offset.Y,Size,FLinearColor(.003f,.004f,.006f,.96f),620,true,42,Display);
            return Label(Text,720,Y,Size,Color,620,true,42,Display);
        };
        const float HeaderTop=54.f+ObjectiveHeaderOffset(Game);
        const bool Desert=Bull->Kind==ARogueEnemy::ScorpionMinibossKind;
        const float TitleHeight=NameplateLabel(Desert?TEXT("THE SCORPION KING"):TEXT("ASTERION, THE EXILED BULL"),HeaderTop,17,Copper,true);
        const float RailY=HeaderTop+TitleHeight+8.f;
        ArtFrame(TEXT("Button"),24,6,488,RailY-3,464,12,FLinearColor(.91f,.76f,.58f,1));
        Rect(493,RailY,454,6,FLinearColor(.13f,.055f,.025f,1.f));
        Rect(493,RailY,454*FMath::Clamp(Bull->Health/FMath::Max(1.f,Bull->MaxHealth),0.f,1.f),6,FLinearColor(.71f,.22f,.08f,1.f));
        NameplateLabel(Desert?Bull->GetDunesAttackName():Bull->GetMinibossAttackName(),RailY+17,12,FLinearColor(.97f,.92f,.81f,1.f),false);
    }
}
