#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

namespace RogueHealthBars
{
    float VisibleRatio(float Health,float Maximum,float Remaining=0.f,float Duration=0.f)
    {
        const float HealthRatio=Maximum>0.f?FMath::Clamp(Health/Maximum,0.f,1.f):0.f;
        return Duration>0.f?FMath::Min(HealthRatio,FMath::Clamp(Remaining/Duration,0.f,1.f)):HealthRatio;
    }
}

void ARogueHUD::DrawOverheadHealthBars(ARogueGameMode* Game)
{
    if(!Game||!Canvas||!PlayerOwner||Game->bRunOverviewOpen||Game->bSanctuaryMenuOpen) return;
    if(Game->Phase!=ERoguePhase::Playing&&Game->Phase!=ERoguePhase::Preparation) return;

    const float Scale=FMath::Clamp(UIScale,.65f,2.5f);
    const float Edge=FMath::Max(1.f,FMath::RoundToFloat(Scale));
    const float Height=FMath::Max(3.f,FMath::RoundToFloat(4.f*Scale));
    const float Gap=FMath::RoundToFloat(5.f*Scale);
    const FLinearColor Outline(.008f,.010f,.008f,.96f),Empty(.055f,.060f,.050f,.94f);
    const FLinearColor EnemyRed(.73f,.045f,.045f,1),AllyGreen(.16f,.70f,.27f,1);
    const auto DrawUnit=[&](const AActor* Actor,const UMeshComponent* Sprite,float Ratio,FLinearColor Color,float Width)
    {
        if(!IsValid(Actor)||Actor->IsHidden()||!IsValid(Sprite)||!Sprite->IsVisible()||Ratio<=0.f) return;
        // The measured animation plane follows each pose's actual bounds and grounded foot
        // anchor. Its upper edge stays above the head even when the attack pose expands.
        FVector Top=Sprite->GetComponentTransform().TransformPosition(FVector(0,-50,0));
        const FVector ScreenRight=RogueWorldProjection::Right();
        Top-=ScreenRight*FVector::DotProduct(Top-Actor->GetActorLocation(),ScreenRight);
        FVector2D Screen;
        if(!PlayerOwner->ProjectWorldLocationToScreen(Top,Screen,false)) return;
        const float W=FMath::RoundToFloat(Width*Scale),H=Height+Edge*2.f;
        const float X=FMath::RoundToFloat(Screen.X-W*.5f-Edge);
        const float Y=FMath::RoundToFloat(Screen.Y-Gap-H);
        // Reject the whole bar at a screen edge instead of leaving detached fill fragments.
        if(X<0.f||Y<0.f||X+W+Edge*2.f>Canvas->SizeX||Y+H>Canvas->SizeY) return;
        DrawRect(Outline,X,Y,W+Edge*2.f,H);
        DrawRect(Empty,X+Edge,Y+Edge,W,Height);
        DrawRect(Color,X+Edge,Y+Edge,FMath::Max(1.f,FMath::RoundToFloat(W*Ratio)),Height);
    };

    for(const TObjectPtr<ARogueEnemy>& Enemy:Game->Enemies)
    {
        if(!IsValid(Enemy)||Enemy->bDead||Enemy->Health<=0.f) continue;
        const UMeshComponent* VisibleSprite=Enemy->DunesArt&&Enemy->DunesArt->IsVisible()?
            static_cast<const UMeshComponent*>(Enemy->DunesArt.Get()):static_cast<const UMeshComponent*>(Enemy->Sprite.Get());
        DrawUnit(Enemy,VisibleSprite,RogueHealthBars::VisibleRatio(Enemy->Health,Enemy->MaxHealth),EnemyRed,Enemy==Game->Boss?54.f:36.f);
    }
    if(IsValid(Game->Hero)&&Game->Hero->Health>0.f)
        DrawUnit(Game->Hero,Game->Hero->Sprite,RogueHealthBars::VisibleRatio(Game->Hero->Health,Game->Hero->Stats.MaxHealth),AllyGreen,42.f);
    if(Game->Summons)
    {
        for(const TObjectPtr<ARogueSummon>& Ally:Game->Summons->GetPool())
        {
            if(!IsValid(Ally)||!Ally->IsActive()||Ally->Health<=0.f) continue;
            const float Ratio=RogueHealthBars::VisibleRatio(Ally->Health,Ally->MaxHealth,Ally->GetRemainingLifetime(),Ally->GetFullDuration());
            DrawUnit(Ally,Ally->Sprite,Ratio,AllyGreen,34.f);
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOverheadBarsTest,"ProjectRogue.UI.OverheadHealthAndLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOverheadBarsTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("A full timed ally begins full"),RogueHealthBars::VisibleRatio(100,100,20,20),1.f);
    TestEqual(TEXT("Lifetime drains a healthy temporary ally"),RogueHealthBars::VisibleRatio(100,100,5,20),.25f);
    TestEqual(TEXT("Damage remains visible before lifetime becomes lower"),RogueHealthBars::VisibleRatio(10,100,15,20),.1f);
    TestEqual(TEXT("Indefinite allies show only health"),RogueHealthBars::VisibleRatio(40,100,0,0),.4f);
    TestEqual(TEXT("Expired allies cannot show positive fill"),RogueHealthBars::VisibleRatio(100,100,-1,20),0.f);
    TestEqual(TEXT("Invalid maximum cannot divide by zero"),RogueHealthBars::VisibleRatio(100,0),0.f);
    return true;
}
#endif
