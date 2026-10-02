#if WITH_DEV_AUTOMATION_TESTS
#include "RogueActorShadowSubsystem.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueCausewayArt.h"
#include "RogueEnemy.h"
#include "RogueSummon.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueActorShadowGroundingTest,"ProjectRogue.Lighting.ActorShadowGroundingAndLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueActorShadowGroundingTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    IConsoleVariable* Enabled=IConsoleManager::Get().FindConsoleVariable(TEXT("rogue.Lighting.Enabled"));
    const int32 Before=Enabled?Enabled->GetInt():1;
    if(Enabled)Enabled->Set(1,ECVF_SetByCode);
    ON_SCOPE_EXIT {if(Enabled)Enabled->Set(Before,ECVF_SetByCode);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Enemy=World->SpawnActor<ARogueEnemy>();
    if(!TestNotNull(TEXT("Production enemy fixture"),Enemy))return false;
    Enemy->SetActorLocation(FVector(320,180,0));
    auto* Sprite=Enemy->Sprite.Get();Sprite->SetSprite(TEXT("Shade"),100,100);Sprite->SetAnimationProfile(TEXT("Shade"));
    FRogueActorShadow Standing,Attack;
    TestTrue(TEXT("Main living enemy has a contact shadow"),URogueActorShadowSubsystem::Describe(Sprite,Standing));
    TestTrue(TEXT("Contact stays on the logical ground anchor"),Standing.Ground.Equals(Enemy->GetActorLocation()+FVector(0,0,.65f),.001));
    Sprite->PlayAnimation(ERogueAnimationState::Attack,true);Sprite->AdvanceAnimation(.22f);Sprite->SetFacing(-1);
    TestTrue(TEXT("Attack still has a shadow"),URogueActorShadowSubsystem::Describe(Sprite,Attack));
    TestTrue(TEXT("Attack-frame expansion and facing do not stretch or slide the shadow"),Attack.Ground.Equals(Standing.Ground,.001)&&Attack.Size.Equals(Standing.Size,.001));
    Enemy->ShieldSprite->SetSprite(TEXT("ShieldSkeletonShield"),100,100);Enemy->ShieldSprite->SetAnimationProfile(TEXT("ShieldSkeletonShield"));Enemy->ShieldSprite->SetVisibility(true);
    TestFalse(TEXT("Shield overlay does not create a second shadow"),URogueActorShadowSubsystem::Describe(Enemy->ShieldSprite,Attack));
    Sprite->SetVisibility(false);TestFalse(TEXT("A hidden sprite cannot leave a detached shadow"),URogueActorShadowSubsystem::Describe(Sprite,Attack));Sprite->SetVisibility(true);
    Enemy->DunesArt=NewObject<URogueArtSpriteComponent>(Enemy);Enemy->DunesArt->SetupAttachment(Enemy->GetRootComponent());Enemy->DunesArt->RegisterComponent();
    Enemy->DunesArt->SetVisibility(true);Sprite->SetVisibility(false);
    FRogueActorShadow Dunes;
    TestTrue(TEXT("Visible replacement artwork retains the registered body shadow"),URogueActorShadowSubsystem::Describe(Sprite,Dunes));
    TestTrue(TEXT("Measured sprite anchor does not displace the logical contact shadow"),Dunes.Ground.Equals(Standing.Ground,.001));
    Enemy->DunesArt->SetRelativeScale3D(FVector(1.4,.8,1));
    URogueActorShadowSubsystem::Describe(Sprite,Attack);
    TestTrue(TEXT("Replacement attack pose does not resize the standing shadow"),Dunes.Size.Equals(Attack.Size,.001));
    Enemy->DunesArt->SetVisibility(false);
    TestFalse(TEXT("Hidden replacement and hidden legacy body leave no shadow"),URogueActorShadowSubsystem::Describe(Sprite,Attack));
    Enemy->DunesArt->DestroyComponent();Enemy->DunesArt=nullptr;Sprite->SetVisibility(true);
    Enemy->SetActorHiddenInGame(true);TestFalse(TEXT("A hidden owner cannot leave a detached shadow"),URogueActorShadowSubsystem::Describe(Sprite,Attack));Enemy->SetActorHiddenInGame(false);
    const FVector Shift(15360,-30720,0);Enemy->ApplyWorldOffset(Shift,true);
    URogueActorShadowSubsystem::Describe(Sprite,Attack);
    TestTrue(TEXT("World rebasing shifts the shadow exactly once"),Attack.Ground.Equals(Standing.Ground+Shift,.001));
    Enemy->Kind=ARogueEnemy::WhirlBatKind;
    Sprite->SetSprite(TEXT("WhirlBat"),100,100);Sprite->SetAnimationProfile(TEXT("WhirlBat"));
    FRogueActorShadow Flying;URogueActorShadowSubsystem::Describe(Sprite,Flying);
    TestTrue(TEXT("Airborne sprites have visual height without moving their gameplay owner"),Sprite->GetVisualElevation()>0&&Enemy->GetActorLocation().Equals(FVector(320,180,0)+Shift,.001));
    TestTrue(TEXT("Airborne contact shadows are smaller and fainter than grounded footprints"),Flying.Size.X<Standing.Size.X&&Flying.Opacity<Standing.Opacity);
    TestTrue(TEXT("Airborne shadow remains on the ground"),Flying.Ground.Equals(Standing.Ground+Shift,.001));
    if(Enabled)
    {
        Enabled->Set(0,ECVF_SetByCode);
        TestEqual(TEXT("Before-comparison disables visual hovering"),Sprite->GetVisualElevation(),0.f);
        TestFalse(TEXT("Before-comparison disables shadow renderer"),URogueActorShadowSubsystem::LightingEnabled());
        Enabled->Set(1,ECVF_SetByCode);
    }
    Sprite->PlayAnimation(ERogueAnimationState::Death,true);Sprite->AdvanceAnimation(10.f);
    TestFalse(TEXT("Completed death animation removes the contact shadow"),URogueActorShadowSubsystem::Describe(Sprite,Flying));
    auto* Ally=World->SpawnActor<ARogueSummon>();
    if(TestNotNull(TEXT("Production pooled summon fixture"),Ally))
    {
        Ally->Sprite->SetSprite(TEXT("SkeletonWarrior"),91,91);Ally->Sprite->SetAnimationProfile(TEXT("SkeletonWarrior"));
        TestTrue(TEXT("Summon body gets a shadow"),URogueActorShadowSubsystem::Describe(Ally->Sprite,Standing));
        Ally->BondMark->SetSprite(TEXT("Rune"),45,45);Ally->BondMark->SetVisibility(true);
        TestFalse(TEXT("Summon bond mark does not create a second shadow"),URogueActorShadowSubsystem::Describe(Ally->BondMark,Standing));
        Ally->Deactivate();TestFalse(TEXT("Pooled inactive summon leaves no shadow"),URogueActorShadowSubsystem::Describe(Ally->Sprite,Standing));
    }
    if(auto* Subsystem=World->GetSubsystem<URogueActorShadowSubsystem>())
    {
        Subsystem->RegisterSprite(Sprite);const int32 Count=Subsystem->GetRegisteredCount();Subsystem->RegisterSprite(Sprite);
        TestEqual(TEXT("Registration cannot duplicate a character shadow"),Subsystem->GetRegisteredCount(),Count);
        Subsystem->RegisterSprite(Enemy->ShieldSprite);TestEqual(TEXT("Overlay registration is rejected"),Subsystem->GetRegisteredCount(),Count);
        Sprite->UnregisterComponent();TestEqual(TEXT("Unregister removes the weak render entry"),Subsystem->GetRegisteredCount(),Count-1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayShadowGroundingTest,"ProjectRogue.Lighting.CausewayVisibleBodyGrounding",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayShadowGroundingTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Enabled=IConsoleManager::Get().FindConsoleVariable(TEXT("rogue.Lighting.Enabled"));
    const int32 Before=Enabled?Enabled->GetInt():1;if(Enabled)Enabled->Set(1,ECVF_SetByCode);
    ON_SCOPE_EXIT {if(Enabled)Enabled->Set(Before,ECVF_SetByCode);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    for(const int32 Kind:{ARogueEnemy::OathboundHopliteKind,ARogueEnemy::WingedKeresKind,
        ARogueEnemy::OathbreakerCaptainKind,ARogueEnemy::AeacusKind})
    {
        auto* Enemy=World->SpawnActor<ARogueEnemy>();if(!Enemy)return false;
        Enemy->SetActorLocation(FVector(230,140,0));Enemy->Initialize(Kind,1.f);
        if(!TestTrue(TEXT("Production Causeway body replaces its hidden legacy sprite"),
            Enemy->CausewayArt&&Enemy->GetVisibleBodyComponent()==Enemy->CausewayArt.Get()&&!Enemy->Sprite->IsVisible()))return false;
        FRogueActorShadow Standing,Pose;
        if(!TestTrue(TEXT("Visible Causeway artwork retains the registered contact shadow"),
            URogueActorShadowSubsystem::Describe(Enemy->Sprite,Standing)))return false;
        TestTrue(TEXT("Causeway contact is attached to the logical ground location"),
            Standing.Ground.Equals(Enemy->GetActorLocation()+FVector(0,0,.65f),.001));
        const float StandingWidth=Enemy->GetVisibleBodyStandingWidth();
        TestTrue(TEXT("Causeway standing silhouette supplies a nonzero shadow width"),StandingWidth>0.f);
        const auto* Sheet=RogueCausewayArt::Sheet(Enemy->GetCausewayArtName());if(!Sheet)return false;
        for(int32 Frame=0;Frame<Sheet->Count;++Frame)
        {
            RogueCausewayArt::Pose(Enemy->CausewayArt,Enemy->GetCausewayArtName(),Frame,Frame%2?-1.f:1.f);
            TestTrue(TEXT("Extended weapons and facing never stretch or slide a Causeway shadow"),
                URogueActorShadowSubsystem::Describe(Enemy->Sprite,Pose)&&
                Pose.Ground.Equals(Standing.Ground,.001)&&Pose.Size.Equals(Standing.Size,.001));
            TestEqual(TEXT("The standing width never follows changing opaque pose bounds"),Enemy->GetVisibleBodyStandingWidth(),StandingWidth);
        }
        Enemy->CausewayArt->SetHiddenInGame(true);
        TestFalse(TEXT("Hidden Causeway body cannot leave a detached contact shadow"),URogueActorShadowSubsystem::Describe(Enemy->Sprite,Pose));
        Enemy->CausewayArt->SetHiddenInGame(false);Enemy->SetActorHiddenInGame(true);
        TestFalse(TEXT("Hidden owner removes the Causeway contact shadow"),URogueActorShadowSubsystem::Describe(Enemy->Sprite,Pose));
        Enemy->SetActorHiddenInGame(false);
        const FVector Shift(30720,-15360,0);Enemy->ApplyWorldOffset(Shift,true);
        TestTrue(TEXT("Rebasing moves the Causeway shadow exactly once"),
            URogueActorShadowSubsystem::Describe(Enemy->Sprite,Pose)&&Pose.Ground.Equals(Standing.Ground+Shift,.001));
        Enemy->Destroy();
    }
    return true;
}
#endif
