#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RoguePlayerController.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueRunFixTests
{
    struct FWorld
    {
        UWorld* World=nullptr;
        ARogueGameMode* Game=nullptr;
        UGameInstance* Instance=nullptr;
        FWorld()
        {
            if(!GEngine)return;
            const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
                .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
            if(!World)return;
            auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
            Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
            World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
            Game=World->GetAuthGameMode<ARogueGameMode>();
            if(Game)
            {
                Game->Progression=URogueProgression::CreateTransientProfile(Instance);
                Game->Phase=ERoguePhase::Playing;Game->bInSanctuary=false;
            }
        }
        ~FWorld()
        {
            if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRunOverviewNavigationTest,"ProjectRogue.UI.RunOverviewBackFreshOpenAndReadOnly",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRunOverviewNavigationTest::RunTest(const FString& Parameters)
{
    RogueRunFixTests::FWorld W;if(!W.Game)return false;
    auto* PC=W.World->SpawnActor<ARoguePlayerController>();
    W.World->InitializeActorsForPlay(FURL());PC->ClientSetHUD(ARogueHUD::StaticClass());
    auto* HUD=Cast<ARogueHUD>(PC->GetHUD());if(!TestNotNull(TEXT("Production overview HUD"),HUD))return false;
    auto* P=W.Game->Progression.Get();const auto Ranks=P->TalentRanks;
    W.Game->ToggleRunOverview();
    TestTrue(TEXT("Opening from combat pauses and defaults to powers"),W.Game->bRunOverviewOpen&&W.Game->Phase==ERoguePhase::Paused&&HUD->GetRunOverviewTab()==0);
    HUD->NotifyHitBoxClick(TEXT("OverviewTab1"));HUD->NotifyHitBoxClick(TEXT("OverviewTab2"));
    TestEqual(TEXT("Permanent talents can open from equipment"),HUD->GetRunOverviewTab(),2);
    HUD->NotifyHitBoxClick(TEXT("OverviewBack"));
    TestTrue(TEXT("Visible Back returns to the actual parent without resuming combat"),W.Game->bRunOverviewOpen&&HUD->GetRunOverviewTab()==1&&W.Game->Phase==ERoguePhase::Paused);
    HUD->NotifyHitBoxClick(TEXT("OverviewTab2"));
    HUD->bKeywordInspect=true;
    TestTrue(TEXT("Back dismisses a held definition before navigating"),HUD->NavigateRunOverviewBack()&&!HUD->IsKeywordInspectionActive()&&HUD->GetRunOverviewTab()==2);
    TestTrue(TEXT("The next Back returns to the parent"),HUD->NavigateRunOverviewBack()&&HUD->GetRunOverviewTab()==1);
    TestFalse(TEXT("At the root, Escape is available to resume the prior phase"),HUD->NavigateRunOverviewBack());
    // Clear the deliberate held-inspector input drain before exercising clicks.
    HUD->bKeywordDrainInput=false;
    HUD->NotifyHitBoxClick(TEXT("OverviewTab2"));
    const int32 Talent=P->GetActiveTalentIndices()[0];
    const FName TalentHit(*FString::Printf(TEXT("Talent%d"),Talent));
    HUD->NotifyHitBoxClick(TalentHit);HUD->NotifyHitBoxRelease(TalentHit);
    HUD->NotifyHitBoxClick(TEXT("ReviewRespec"));HUD->NotifyHitBoxClick(TEXT("ConfirmRespec"));
    TestTrue(TEXT("Talent inspection cannot spend or reset ranks"),P->TalentRanks==Ranks&&!HUD->bConfirmRespec);
    HUD->OverviewPowerPage=4;HUD->OverviewSchool=2;HUD->BuildHoverId=TEXT("StalePower");HUD->bTalentDragging=true;
    W.Game->ToggleRunOverview();
    TestTrue(TEXT("Closing nested talents resumes combat and clears hover and drag state"),!W.Game->bRunOverviewOpen&&W.Game->Phase==ERoguePhase::Playing&&HUD->BuildHoverId.IsNone()&&!HUD->bTalentDragging);
    W.Game->ToggleRunOverview();
    TestTrue(TEXT("Fresh reopening always restores the initial page and category"),HUD->GetRunOverviewTab()==0&&HUD->OverviewSchool==0&&HUD->OverviewPowerPage==0);
    W.Game->ToggleRunOverview();W.Game->Phase=ERoguePhase::ChoosingBoon;
    W.Game->ToggleRunOverview();HUD->SetRunOverviewTab(2);W.Game->ToggleRunOverview();
    TestEqual(TEXT("Inspection cannot skip a pending level-up choice"),W.Game->Phase,ERoguePhase::ChoosingBoon);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDodgeProjectileTest,"ProjectRogue.Combat.DodgeProjectilePassThroughAndGrace",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDodgeProjectileTest::RunTest(const FString& Parameters)
{
    RogueRunFixTests::FWorld W;if(!W.Game)return false;
    auto* Hero=W.World->SpawnActor<ARogueHero>();W.Game->Hero=Hero;Hero->Mode=W.Game;
    W.World->InitializeActorsForPlay(FURL());
    Hero->Stats=FRogueStats();Hero->Health=100.f;Hero->SetActorLocation(FVector(100,0,0));
    const auto Shot=[&](FName Source=FName(TEXT("Enemy.Archer.Projectile")))
    {
        auto* P=W.World->SpawnActor<ARogueProjectile>();P->Mode=W.Game;
        P->Initialize(FVector::ForwardVector,10.f,2,true,1000.f);P->SetDamageSource(Source);return P;
    };
    Hero->TryDodge();
    TestTrue(TEXT("Real dodge starts a distinct immunity window"),Hero->IsDodging()&&Hero->HasDodgeInvulnerability());
    auto* Pass=Shot();Pass->Tick(.2f);
    TestTrue(TEXT("Ignored crossing preserves projectile trajectory and pierce"),!Pass->IsActorBeingDestroyed()&&Pass->GetActorLocation().Equals(FVector(200,0,0))&&Pass->PierceRemaining==2);
    TestEqual(TEXT("Dodged crossing deals no damage"),Hero->Health,100.f);
    W.Game->Phase=ERoguePhase::Paused;Hero->Tick(3.f);
    TestTrue(TEXT("Menus freeze dodge immunity"),Hero->HasDodgeInvulnerability());W.Game->Phase=ERoguePhase::Playing;
    Hero->Tick(Hero->DodgeDuration+.01f);Hero->SetActorLocation(FVector(100,0,0));
    TestTrue(TEXT("Grace remains after the movement animation ends"),!Hero->IsDodging()&&Hero->HasDodgeInvulnerability());
    auto* Grace=Shot();Grace->Tick(.2f);
    TestTrue(TEXT("Grace-period crossing is still not an impact"),!Grace->IsActorBeingDestroyed()&&Hero->Health==100.f);
    Hero->Tick(.08f);
    TestFalse(TEXT("Dodge immunity expires after its bounded grace"),Hero->HasDodgeInvulnerability());
    Pass->Tick(.1f);TestEqual(TEXT("A passed projectile does not create a delayed hit"),Hero->Health,100.f);
    Hero->SetActorLocation(FVector(400,0,0));Pass->Tick(.2f);
    TestTrue(TEXT("A later real intersection hits and consumes the projectile normally"),Pass->IsActorBeingDestroyed()&&Hero->Health==90.f);
    Hero->ResetForRun();Hero->SetActorLocation(FVector(100,0,0));Hero->Health=100.f;
    TestFalse(TEXT("New runs clear dodge immunity"),Hero->HasDodgeInvulnerability());
    Hero->InvulnerabilityRemaining=.55f;auto* Recovery=Shot();Recovery->Tick(.2f);
    TestTrue(TEXT("Ordinary hit recovery remains separate from dodging"),Recovery->IsActorBeingDestroyed()&&Hero->Health==100.f);
    Hero->InvulnerabilityRemaining=0.f;Hero->AbsorbRemaining=20.f;auto* Blocked=Shot();Blocked->Tick(.2f);
    TestTrue(TEXT("An actual shield block consumes the shot and shield normally"),Blocked->IsActorBeingDestroyed()&&Hero->Health==100.f&&Hero->AbsorbRemaining==10.f);
    FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::Ghost;Request.SourceId=TEXT("ShadesOfStyx");Request.MaxHealth=100.f;
    if(!TestEqual(TEXT("An ally exists behind the dodging player"),W.Game->Summons->SummonBurst(Request,1),1))return false;
    auto* Ally=W.Game->Summons->GetPool()[0].Get();Ally->SetActorLocation(FVector(250,0,0));Ally->Health=100.f;
    Hero->TryDodge();Hero->SetActorLocation(FVector(100,0,0));auto* AllyHit=Shot();AllyHit->Tick(.4f);
    TestTrue(TEXT("The same sweep can hit an ally beyond the ignored hero"),AllyHit->IsActorBeingDestroyed()&&Ally->Health==90.f&&Hero->Health==100.f);
    auto* Warden=Shot(TEXT("Enemy.Warden.SoulTithe"));Warden->Tick(.4f);
    TestTrue(TEXT("Piercing boss bolts keep travelling through a dodged hero and damage the ally"),!Warden->IsActorBeingDestroyed()&&Ally->Health==80.f&&Hero->Health==100.f);
    Warden->Tick(.1f);TestEqual(TEXT("Piercing boss bolts still damage each ally once"),Ally->Health,80.f);
    return true;
}
#endif
