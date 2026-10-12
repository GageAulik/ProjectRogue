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

    const UMeshComponent* LivingEnemyBody(const ARogueEnemy* Enemy)
    {
        return IsValid(Enemy)&&!Enemy->bDead&&Enemy->Health>0.f?Enemy->GetVisibleBodyComponent():nullptr;
    }

    bool Anchor(const AActor* Actor,const UMeshComponent* Body,float Ratio,FVector& Top)
    {
        Top=FVector::ZeroVector;
        if(!IsValid(Actor)||Actor->IsHidden()||Actor->IsActorBeingDestroyed()||!IsValid(Body)||
            !Body->IsRegistered()||!Body->IsVisible()||Body->bHiddenInGame||Ratio<=0.f)return false;
        if(const auto* Enemy=Cast<ARogueEnemy>(Actor))return Enemy->GetVisibleBodyOverheadAnchor(Top);
        // Existing hero/summon profiles retain their authored plane anchor.
        Top=Body->GetComponentTransform().TransformPosition(FVector(0,-50,0));
        const FVector ScreenRight=RogueWorldProjection::Right();
        Top-=ScreenRight*FVector::DotProduct(Top-Actor->GetActorLocation(),ScreenRight);
        return !Top.ContainsNaN();
    }
}

void ARogueHUD::DrawOverheadHealthBars(ARogueGameMode* Game)
{
    if(!Game||!Canvas||!PlayerOwner||Game->bRunOverviewOpen||Game->bSanctuaryMenuOpen) return;
    if(Game->bInSanctuary&&!Game->bArtPreview)return;
    if(Game->Phase!=ERoguePhase::Playing&&Game->Phase!=ERoguePhase::Preparation) return;

    const float Scale=FMath::Clamp(UIScale,.65f,2.5f);
    const float Edge=FMath::Max(1.f,FMath::RoundToFloat(Scale));
    const float Height=FMath::Max(3.f,FMath::RoundToFloat(4.f*Scale));
    const float Gap=FMath::RoundToFloat(5.f*Scale);
    const FLinearColor Outline(.008f,.010f,.008f,.96f),Empty(.055f,.060f,.050f,.94f);
    const FLinearColor EnemyRed(.73f,.045f,.045f,1),AllyGreen(.16f,.70f,.27f,1);
    const auto DrawUnit=[&](const AActor* Actor,const UMeshComponent* Sprite,float Ratio,FLinearColor Color,float Width)
    {
        FVector Top;
        if(!RogueHealthBars::Anchor(Actor,Sprite,Ratio,Top))return;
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
        const UMeshComponent* VisibleSprite=RogueHealthBars::LivingEnemyBody(Enemy);
        if(!VisibleSprite)continue;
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
#include "RogueCausewayArt.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

namespace
{
    struct FHealthBarWorld
    {
        UWorld* World=nullptr;
        FHealthBarWorld()
        {
            if(!GEngine)return;
            const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
                .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
            if(World)GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        }
        ~FHealthBarWorld()
        {if(World){World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
    };
}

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOverheadBodySelectionTest,"ProjectRogue.UI.OverheadVisibleBodySelection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOverheadBodySelectionTest::RunTest(const FString& Parameters)
{
    FHealthBarWorld W;if(!TestNotNull(TEXT("Isolated health-bar world"),W.World))return false;
    auto* Enemy=W.World->SpawnActor<ARogueEnemy>();if(!Enemy)return false;
    using namespace RogueHealthBars;
    const auto AddArt=[&]()
    {
        auto* Art=NewObject<URogueArtSpriteComponent>(Enemy);
        Art->SetupAttachment(Enemy->GetRootComponent());Art->RegisterComponent();return Art;
    };
    TestTrue(TEXT("Legacy artwork still supplies its health bar"),LivingEnemyBody(Enemy)==Enemy->Sprite.Get());
    Enemy->DunesArt=AddArt();Enemy->Sprite->SetVisibility(false);
    TestTrue(TEXT("A visible Dunes replacement supplies the health bar"),LivingEnemyBody(Enemy)==Enemy->DunesArt.Get());
    Enemy->CausewayArt=AddArt();Enemy->DunesArt->SetVisibility(false);
    TestTrue(TEXT("A visible Causeway replacement supplies the health bar without a kind whitelist"),
        Enemy->Kind==0&&LivingEnemyBody(Enemy)==Enemy->CausewayArt.Get());
    Enemy->CausewayArt->SetHiddenInGame(true);Enemy->Sprite->SetVisibility(true);
    TestTrue(TEXT("Hidden-in-game replacement cannot displace a visible fallback"),LivingEnemyBody(Enemy)==Enemy->Sprite.Get());
    Enemy->CausewayArt->SetHiddenInGame(false);Enemy->CausewayArt->UnregisterComponent();
    TestTrue(TEXT("Unregistered replacement cannot leave a detached bar"),LivingEnemyBody(Enemy)==Enemy->Sprite.Get());
    Enemy->CausewayArt->RegisterComponent();Enemy->Sprite->SetVisibility(false);
    Enemy->SetActorHiddenInGame(true);
    TestNull(TEXT("Hidden owners have no visible body"),LivingEnemyBody(Enemy));
    Enemy->SetActorHiddenInGame(false);Enemy->bDead=true;
    TestNull(TEXT("Visible death artwork has no health bar"),LivingEnemyBody(Enemy));
    Enemy->bDead=false;Enemy->Health=0.f;
    TestNull(TEXT("Zero Life hides the bar before death cleanup"),LivingEnemyBody(Enemy));
    Enemy->Health=Enemy->MaxHealth;Enemy->CausewayArt->SetVisibility(false);
    Enemy->ShieldSprite->SetVisibility(true);
    TestNull(TEXT("A shield overlay cannot stand in for a missing body"),LivingEnemyBody(Enemy));
    Enemy->CausewayArt->SetVisibility(true);
    TestTrue(TEXT("Reactivated artwork is selected without stale cached component state"),LivingEnemyBody(Enemy)==Enemy->CausewayArt.Get());
    Enemy->Destroy();TestNull(TEXT("Destroyed owners cannot retain a bar"),LivingEnemyBody(Enemy));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayOverheadAnchorTest,"ProjectRogue.Causeway.OverheadBarsStableAcrossPosesAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayOverheadAnchorTest::RunTest(const FString& Parameters)
{
    FHealthBarWorld W;if(!TestNotNull(TEXT("Isolated Causeway anchor world"),W.World))return false;
    for(int32 Kind=ARogueEnemy::OathboundHopliteKind;Kind<=ARogueEnemy::AeacusKind;++Kind)
    {
        auto* Enemy=W.World->SpawnActor<ARogueEnemy>();if(!Enemy)return false;
        Enemy->SetActorLocation(FVector(320,180,0));Enemy->Initialize(Kind,1.f);
        const UMeshComponent* Body=RogueHealthBars::LivingEnemyBody(Enemy);
        if(!TestTrue(TEXT("Every ordinary, champion and boss uses its real Causeway body"),
            Body&&Body==Enemy->CausewayArt.Get()&&!Enemy->Sprite->IsVisible()))return false;
        const auto* Sheet=RogueCausewayArt::Sheet(Enemy->GetCausewayArtName());
        if(!TestNotNull(TEXT("Production body has measured animation data"),Sheet))return false;
        FVector Standing;
        if(!TestTrue(TEXT("Living Causeway body has a renderable overhead anchor"),RogueHealthBars::Anchor(Enemy,Body,.5f,Standing)))return false;
        const auto& StandingFrame=Sheet->Frames[0];
        const FVector CanvasTop=Body->GetComponentTransform().TransformPosition(FVector(0,-50,0));
        const double Padding=(StandingFrame.MinY-StandingFrame.Y)/StandingFrame.H*FMath::Abs(Body->GetComponentScale().Y)*100.;
        TestTrue(TEXT("Bar excludes measured transparent padding above the standing silhouette"),
            FMath::IsNearlyEqual(FVector::DotProduct(CanvasTop-Standing,RogueWorldProjection::Up()),Padding,.001));
        TestTrue(TEXT("Overhead anchor is centered on the logical actor and above its feet"),
            FMath::IsNearlyZero(FVector::DotProduct(Standing-Enemy->GetActorLocation(),RogueWorldProjection::Right()),.001)&&
            FVector::DotProduct(Standing-Enemy->GetActorLocation(),RogueWorldProjection::Up())>0.f);
        for(int32 Frame=0;Frame<Sheet->Count;++Frame)for(const float Facing:{-1.f,1.f})
        {
            RogueCausewayArt::Pose(Enemy->CausewayArt,Enemy->GetCausewayArtName(),Frame,Facing);
            FVector PoseTop;
            TestTrue(TEXT("Each pose retains the same renderable bar anchor"),
                RogueHealthBars::Anchor(Enemy,RogueHealthBars::LivingEnemyBody(Enemy),.5f,PoseTop)&&PoseTop.Equals(Standing,.001));
        }
        const FVector Shift(30720,-15360,0);Enemy->ApplyWorldOffset(Shift,true);
        FVector Shifted;RogueHealthBars::Anchor(Enemy,RogueHealthBars::LivingEnemyBody(Enemy),.5f,Shifted);
        TestTrue(TEXT("Rebasing shifts the overhead anchor exactly once"),Shifted.Equals(Standing+Shift,.001));
        Enemy->Destroy();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOverheadPoolLifecycleTest,"ProjectRogue.UI.OverheadHiddenDeadAndSummonPoolReuse",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOverheadPoolLifecycleTest::RunTest(const FString& Parameters)
{
    FHealthBarWorld W;if(!TestNotNull(TEXT("Isolated health-bar lifecycle world"),W.World))return false;
    auto* Hero=W.World->SpawnActor<ARogueHero>();auto* Ally=W.World->SpawnActor<ARogueSummon>();
    auto* Mode=W.World->SpawnActor<ARogueGameMode>();if(!Hero||!Ally||!Mode)return false;
    Mode->Phase=ERoguePhase::Playing;
    FVector Top;
    TestTrue(TEXT("Hero retains its existing overhead geometry"),RogueHealthBars::Anchor(Hero,Hero->Sprite,1.f,Top));
    TestFalse(TEXT("An empty bar cannot draw a detached minimum fill"),RogueHealthBars::Anchor(Hero,Hero->Sprite,0.f,Top));
    Hero->Sprite->SetHiddenInGame(true);
    TestFalse(TEXT("A hidden-in-game sprite cannot retain a bar"),RogueHealthBars::Anchor(Hero,Hero->Sprite,1.f,Top));
    FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::SkeletonWarrior;Request.MaxHealth=100.f;Request.Duration=20.f;
    Ally->Activate(Request,Mode,0);
    const auto VisibleAlly=[&]()
    {
        return Ally->IsActive()&&Ally->Health>0.f&&RogueHealthBars::Anchor(Ally,Ally->Sprite,
            RogueHealthBars::VisibleRatio(Ally->Health,Ally->MaxHealth,Ally->GetRemainingLifetime(),Ally->GetFullDuration()),Top);
    };
    TestTrue(TEXT("Activated summon retains its health-and-lifetime bar"),VisibleAlly());
    Ally->Deactivate();TestFalse(TEXT("Pooled body leaves no overhead bar"),VisibleAlly());
    TestFalse(TEXT("Pooled owner is rejected even if its old fill remains positive"),RogueHealthBars::Anchor(Ally,Ally->Sprite,1.f,Top));
    Request.Kind=ERogueSummonKind::GraveCaptain;Request.MaxHealth=200.f;Request.Duration=30.f;
    Ally->Activate(Request,Mode,1);
    TestTrue(TEXT("The same body gets its bar back when reused for a different summon"),VisibleAlly());
    TestEqual(TEXT("Pool reuse restores the new health and lifetime ratio"),
        RogueHealthBars::VisibleRatio(Ally->Health,Ally->MaxHealth,Ally->GetRemainingLifetime(),Ally->GetFullDuration()),1.f);
    Ally->ReceiveDamage(200.f);
    TestFalse(TEXT("A dying summon no longer displays its bar"),VisibleAlly());
    return true;
}
#endif
