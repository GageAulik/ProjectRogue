#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSummonNavigation.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueObolLedger.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueSpriteComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueCompanionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();Mode->MaximumEnemies=100;
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;
        Arena->SetSanctuary(true);Hero->Camera->SetOrthoWidth(1500.f);Hero->SetActorLocation(FVector::ZeroVector);
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    ARogueEnemy* Enemy(FVector P,int32 Kind=0)
    {auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Initialize(Kind,1);E->Health=E->MaxHealth=1000;Mode->Enemies.Add(E);return E;}
    void HealthyHero(FVector P)
    {Hero->ResetForRun();Hero->Stats.MaxHealth=1000;Hero->Health=1000;Hero->SetActorLocation(P);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSummonNavigationTest,"ProjectRogue.Companions.RoutesRetargetRegroupAndUncappedMelee",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSummonNavigationTest::RunTest(const FString& Parameters)
{
    const auto Clear=[](const FVector& A,const FVector& B)
    {const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,B)/10.f));for(int32 I=0;I<=Steps;++I){const FVector P=FMath::Lerp(A,B,float(I)/Steps);if(P.X>=40&&P.X<=100&&FMath::Abs(P.Y)<180) return false;}return true;};
    TArray<FVector> Route;
    TestTrue(TEXT("Bounded local route goes around a wall instead of sliding against it forever"),RogueSummonNavigation::FindRoute(FVector::ZeroVector,FVector(240,0,0),Clear,Route));
    FVector Previous=FVector::ZeroVector;bool AllClear=!Route.IsEmpty();float Distance=0;
    for(const FVector& P:Route){AllClear&=Clear(Previous,P);Distance+=FVector::Dist2D(Previous,P);Previous=P;}
    TestTrue(TEXT("Every route edge is clear and reaches the exact goal through a real detour"),AllClear&&Previous.Equals(FVector(240,0,0))&&Distance>400&&Route.Num()<=226);
    const auto Enclosed=[](const FVector&,const FVector&){return false;};
    TestFalse(TEXT("An unreachable destination returns a bounded failure"),RogueSummonNavigation::FindRoute(FVector::ZeroVector,FVector(240,0,0),Enclosed,Route));
    TestTrue(TEXT("Failed routing cannot leave stale waypoints"),Route.IsEmpty());

    RogueCompanionTests::FWorld W;FRogueSummonRequest Request;Request.SourceId=TEXT("AsphodelLegion");Request.MaxHealth=100;Request.Duration=30;Request.Damage=20;Request.AttackRange=200;
    auto* Ally=W.World->SpawnActor<ARogueSummon>();Ally->Activate(Request,W.Mode,0);Ally->Health=37;Ally->Remaining=12.5f;Ally->AttackRemaining=2.3f;
    Ally->SetActorLocation(FVector(1600,0,0));Ally->WindupRemaining=.2f;
    TestFalse(TEXT("A committed ally attack cannot relocate"),Ally->TryRegroup(FVector(120,0,0)));
    Ally->WindupRemaining=0;
    TestTrue(TEXT("A separated ground ally finds a clear regroup position"),Ally->TryRegroup(FVector(120,0,0)));
    TestTrue(TEXT("Regroup preserves identity health lifetime and attack cooldown"),Ally->Health==37&&Ally->Remaining==12.5f&&Ally->AttackRemaining==2.3f&&Ally->GetRegroupCount()==1&&W.Mode->Kills==0&&W.Mode->RunObols==0);
    Ally->Route={FVector(10,20,0),FVector(40,50,0)};Ally->RouteGoal=FVector(40,50,0);const FVector Offset(4000,-3000,0);
    Ally->ApplyWorldOffset(Offset,true);
    TestTrue(TEXT("World rebasing translates cached routes without resetting ally state"),Ally->Route[0].Equals(FVector(10,20,0)+Offset)&&Ally->RouteGoal.Equals(FVector(40,50,0)+Offset)&&Ally->Remaining==12.5f);
    W.Mode->Phase=ERoguePhase::Paused;const float Life=Ally->Remaining;Ally->Tick(10);
    TestEqual(TEXT("Paused menus freeze lifetime and navigation"),Ally->Remaining,Life);W.Mode->Phase=ERoguePhase::Playing;
    Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;Ally->Route.Reset();
    TArray<ARogueEnemy*> Victims;for(int32 I=0;I<10;++I) Victims.Add(W.Enemy(FVector(140,0,0).RotateAngleAxis(-35.f+I*7.f,FVector::UpVector)));
    auto* Behind=W.Enemy(FVector(-100,0,0));Ally->Target=Victims[0];Ally->ReleaseAttack();
    bool HitAll=true;for(auto* E:Victims) HitAll&=E->Health==980;
    TestTrue(TEXT("A ground melee release hits all ten eligible targets once with no count cap"),HitAll&&Behind->Health==1000);
    Request.Kind=ERogueSummonKind::GraveCaptain;Ally->RefreshStats(Request);Ally->ReleaseAttack();
    HitAll=true;for(ARogueEnemy* Victim:Victims) HitAll&=Victim->Health==960.f;
    TestTrue(TEXT("Captain melee hits all ten valid targets at the same full base damage"),HitAll&&Behind->Health==1000.f);

    // Use a real streamed blocker to check targeting, independent of the pure route fixture.
    W.Arena->SetSanctuary(false);W.Arena->RefreshStreaming(FVector::ZeroVector,true);FVector Block;bool Found=false;
    for(int32 Y=-1000;Y<=1000&&!Found;Y+=20) for(int32 X=-1000;X<=1000&&!Found;X+=20)
    {const FVector P(X,Y,0);if(!ARogueArena::ResolveMovement(P,P,20,W.Mode).Equals(P,8.f)&&!ARogueHero::HasClearMeleePath(W.Mode,P+FVector(-100,0,0),P+FVector(100,0,0),3.f)&&RogueSummonNavigation::ClearSegment(P+FVector(-100,0,0),P+FVector(-100,250,0),20,W.Mode)&&RogueSummonNavigation::ClearSegment(P+FVector(100,0,0),P+FVector(100,20,0),20,W.Mode)){Block=P;Found=true;}}
    TestTrue(TEXT("Streamed terrain supplies a real obstacle for reachable retargeting"),Found);
    if(Found)
    {
        for(ARogueEnemy* E:W.Mode->Enemies) if(IsValid(E)) E->Destroy();W.Mode->Enemies.Reset();
        Ally->SetActorLocation(Block+FVector(-100,0,0));W.Hero->SetActorLocation(Ally->GetActorLocation());
        auto* Blocked=W.Enemy(Block+FVector(100,0,0));auto* Reachable=W.Enemy(Block+FVector(-100,250,0));
        TestTrue(TEXT("Blocked target cannot be struck through terrain"),!ARogueHero::HasClearMeleePath(W.Mode,Ally->GetActorLocation(),Blocked->GetActorLocation(),3.f));
        TestTrue(TEXT("Ground ally chooses a clear opponent instead of a blocked opponent"),Ally->AcquireTarget()==Reachable);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEliteTacticsTest,"ProjectRogue.Encounters.DirectionalShieldLanesCommanderAndRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEliteTacticsTest::RunTest(const FString& Parameters)
{
    RogueCompanionTests::FWorld W;W.HealthyHero(FVector(200,0,0));auto* Shield=W.Enemy(FVector::ZeroVector,4);Shield->EliteFacing=FVector::ForwardVector;
    Shield->TakeHitFrom(FVector(200,0,0),100,true,0,false,TEXT("Weapon.Spear"));TestEqual(TEXT("Frontal shield reduces a direct physical hit"),Shield->Health,965.f);
    Shield->TakeHitFrom(FVector(-200,0,0),100,true);TestEqual(TEXT("Flanking bypasses the directional shield"),Shield->Health,865.f);
    Shield->TakeHitFrom(FVector(200,0,0),100,false);TestEqual(TEXT("Magic bypasses the physical shield"),Shield->Health,765.f);
    Shield->EliteRecoveryRemaining=1;Shield->TakeHitFrom(FVector(200,0,0),100,true);TestEqual(TEXT("Exposed recovery admits full damage from the front"),Shield->Health,665.f);
    Shield->EliteRecoveryRemaining=0;Shield->AttackCountdown=0;W.Mode->RunTime=100;FVector Move;
    Shield->TickSpecialAttack(.01f,W.Hero->GetActorLocation()-Shield->GetActorLocation(),Move);
    TestTrue(TEXT("Defender warns before its bash and commits facing"),Shield->TelegraphRemaining>1&&Shield->EliteFacing.Equals(FVector::ForwardVector,.01));
    const float Before=W.Hero->Health;Shield->TickSpecialAttack(1.2f,W.Hero->GetActorLocation(),Move);
    TestTrue(TEXT("Bash releases after warning with a real exposed recovery"),W.Hero->Health<Before&&Shield->EliteRecoveryRemaining>1.5f&&!Shield->IsShieldRaised());
    auto* Controller=W.Enemy(FVector::ZeroVector,10);Controller->AttackCountdown=0;W.HealthyHero(FVector(200,0,0));
    Controller->TickSpecialAttack(.01f,W.Hero->GetActorLocation(),Move);
    TestEqual(TEXT("Shared attack reservation prevents overlapping elite warnings"),Controller->TelegraphRemaining,0.f);
    W.Mode->RunTime+=10;Controller->TickSpecialAttack(.01f,W.Hero->GetActorLocation(),Move);
    TestTrue(TEXT("Controller records two fixed hazard lanes"),Controller->TelegraphRemaining>1.2f&&Controller->EliteLaneCenters.Num()==2);
    if(Controller->EliteLaneCenters.Num()!=2) return false;
    const FVector Lane=Controller->EliteLaneCenters[0];Controller->TickSpecialAttack(1.4f,W.Hero->GetActorLocation(),Move);Controller->TickSpecialAttack(.01f,W.Hero->GetActorLocation(),Move);
    TestEqual(TEXT("Space between the lanes remains safe"),W.Hero->Health,1000.f);
    W.Hero->SetActorLocation(Lane);Controller->TickSpecialAttack(.51f,Lane,Move);
    TestTrue(TEXT("Active lane deals damage only after its warning"),W.Hero->Health<1000&&Controller->EliteActiveRemaining>0&&!Controller->CanRelocateForPursuit());
    const FVector Offset(1000,2000,0);Controller->ApplyWorldOffset(Offset,true);
    TestTrue(TEXT("Rebase preserves the hazard's world relationship"),Controller->EliteLaneCenters[0].Equals(Lane+Offset));
    Controller->CancelSpecialAttack();TestTrue(TEXT("Cancellation clears active lanes and warning state"),Controller->EliteActiveRemaining==0&&Controller->EliteLaneCenters.IsEmpty());
    auto* Commander=W.Enemy(FVector::ZeroVector,11);auto* Soldier=W.Enemy(FVector(100,0,0));W.HealthyHero(FVector(400,0,0));W.Mode->RunTime+=10;Commander->AttackCountdown=0;
    Commander->TickSpecialAttack(.01f,W.Hero->GetActorLocation(),Move);Commander->TickSpecialAttack(1.2f,W.Hero->GetActorLocation(),Move);Commander->TickSpecialAttack(.01f,W.Hero->GetActorLocation(),Move);
    TestTrue(TEXT("Commander rallies existing ordinary troops without healing them"),Soldier->IsRallied()&&Soldier->Health==1000&&Commander->EliteActiveRemaining>0);
    const float Active=Commander->EliteActiveRemaining;W.Mode->Phase=ERoguePhase::Paused;Commander->Tick(3);TestEqual(TEXT("Pause freezes elite effects"),Commander->EliteActiveRemaining,Active);W.Mode->Phase=ERoguePhase::Playing;
    for(int32 I=0;I<8;++I) Commander->ReleaseEliteAttack();TestTrue(TEXT("Commander reinforcements are bounded for its entire life"),Commander->CommanderReinforcements<=6);
    const int32 Kills=W.Mode->Kills,Obols=W.Mode->RunObols;const int64 GroundObols=W.Mode->Obols->GetOutstandingAmount();Commander->TakeHit(100000,false);Commander->TakeHit(100000,false);Commander->DefeatByOdynLightning();
    TestTrue(TEXT("Killing commander ends its aura and drops fourteen obols exactly once"),!Soldier->IsRallied()&&W.Mode->Kills==Kills+1&&W.Mode->RunObols==Obols&&W.Mode->Obols->GetOutstandingAmount()==GroundObols+14);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWolfBondTest,"ProjectRogue.Companions.NecklaceMaintainsBondedPairAndAllowsOtherWolves",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWolfBondTest::RunTest(const FString& Parameters)
{
    RogueCompanionTests::FWorld W;auto* P=W.Mode->Progression.Get();FRandomStream Random(61319);const FRogueItem Bond=P->GenerateNamedItem(Random,1,TEXT("PackwardensBond"));P->Inventory.Add(Bond);
    TestTrue(TEXT("The actual named necklace equips through ordinary gear rules"),Bond.NamedId==TEXT("PackwardensBond")&&P->EquipItem(P->FindItemIndex(Bond.Id)));
    W.Hero->RefreshStats();auto* D=W.Mode->Summons.Get();W.Mode->Divinity->Tick(.81f);D->TickComponent(.81f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("The necklace maintains its bonded pair without requiring Alpha Pack"),D->GetSnapshot().Wolves,2);
    FRogueSummonRequest Wolf;Wolf.Kind=ERogueSummonKind::AlphaWolf;Wolf.SourceId=TEXT("AlphaPack");Wolf.Damage=10;Wolf.MaxHealth=40;Wolf.Duration=30;
    FRogueSummonRequest Ghost=Wolf;Ghost.Kind=ERogueSummonKind::Ghost;Ghost.SourceId=TEXT("ShadesOfStyx");
    D->Maintain(Wolf.SourceId,Wolf,6);D->Maintain(Ghost.SourceId,Ghost,3);
    D->TickComponent(.81f,LEVELTICK_All,nullptr);D->TickComponent(.81f,LEVELTICK_All,nullptr);
    TestTrue(TEXT("The bonded pair, a larger Alpha formation and Hades summons all coexist"),D->GetSnapshot().Wolves==8&&D->GetSnapshot().Ghosts==3&&D->GetSnapshot().AlphaLeaders==1);
    bool Stats=true;for(ARogueSummon* Ally:D->GetPool()) if(IsValid(Ally)&&Ally->IsActive())
    {
        const bool Bonded=Ally->GetSourceId()==TEXT("PackwardensBond");const auto& Base=Ally->GetBaseRequest();
        Stats&=FMath::IsNearlyEqual(Ally->GetAttackDamage(),Base.Damage*(Bonded?2.f:1.f),.01f)&&
            FMath::IsNearlyEqual(Ally->MaxHealth,Base.MaxHealth*(Bonded?2.5f:1.f),.01f)&&FMath::IsNearlyEqual(Ally->GetFullDuration(),Base.Duration,.01f);
    }
    TestTrue(TEXT("Only the bonded pair gains the necklace's damage and health; lifetime and other summons are unchanged"),Stats);
    TestEqual(TEXT("Another six temporary wolves are accepted with no population limit"),D->SummonBurst(Wolf,6),6);
    TestEqual(TEXT("Temporary wolves add to every maintained wolf"),D->GetSnapshot().Wolves,14);
    return true;
}
#endif
