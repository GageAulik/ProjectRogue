#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RoguePowerScrolls.h"
#include "RogueExperience.h"
#include "RoguePickup.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSpriteComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMinibossTest,"ProjectRogue.Encounters.AsterionScheduleAttacksAndSingleReward",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMinibossTest::RunTest(const FString& Parameters)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated encounter world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
    // The independent reward schedule has its own test. This fixture begins
    // after the first champion so it can isolate Asterion's arrival and combat.
    Mode->PowerScrolls->AwardEncounterReward(0,FVector(500,0,0));
    Arena->SetSanctuary(true);Hero->Camera->SetOrthoWidth(1500);Hero->SetActorLocation(FVector::ZeroVector);
    Mode->SpawnCountdown=10000.f;Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0.f;
    Mode->RunTime=270.f;Mode->TickEncounterDirector(0.f);
    TestFalse(TEXT("Earlier scheduled formations cannot advance Asterion's clock"),Mode->HasActiveMiniboss());
    Mode->RunTime=299.f;Mode->TickEncounterDirector(0.f);
    TestFalse(TEXT("Named encounter waits for its five-minute cue"),Mode->HasActiveMiniboss());
    const FVector Far(1200,0,0);auto* Prior=Mode->SpawnEnemy(3,&Far);Prior->TelegraphRemaining=1.f;
    Mode->RunTime=300.f;Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("A committed earlier attack cannot defer the independently scheduled arrival"),Mode->HasActiveMiniboss());
    Prior->CancelSpecialAttack();Mode->RunTime=301.1f;Mode->TickEncounterDirector(0.f);
    ARogueEnemy* Bull=Mode->Miniboss;
    if(!TestNotNull(TEXT("The real scheduler creates Asterion"),Bull))return false;
    TestTrue(TEXT("Distinct miniboss has a visible terrain-clear arrival and full introduction"),Bull->Kind==12&&Hero->IsPointInCombatView(Bull->GetActorLocation(),65.f)&&
        FVector::Dist2D(Hero->GetActorLocation(),Bull->GetActorLocation())>=Mode->GetWardenArrivalMinimumDistance()&&
        Arena->ResolveMovement(Bull->GetActorLocation(),Bull->GetActorLocation(),Bull->CollisionRadius,Mode).Equals(Bull->GetActorLocation(),.5f)&&Bull->MinibossRecoveryRemaining==2.4f);
    TestTrue(TEXT("Arrival does not delete or reward an existing ordinary enemy"),IsValid(Prior)&&!Prior->bDead&&Mode->Kills==0);
    const float InitialHealth=Bull->Health;Bull->TakeHit(10.f,false);
    TestEqual(TEXT("Introduction remains vulnerable without a damage gate"),Bull->Health,InitialHealth-10.f);
    TestEqual(TEXT("Asterion uses the existing elite XP tier distribution"),RogueExperience::ExpectedAmount(12),RogueExperience::ExpectedAmount(4));
    Mode->NextMajorAttackTime=Mode->NextMinorAttackTime=0.f;
    TestTrue(TEXT("The named encounter cannot permanently disable another living enemy's attacks"),Mode->TryBeginEnemyAttack(Prior,1.f,true));
    Mode->RunTime=310.f;Mode->TickEncounterDirector(0.f);
    TestEqual(TEXT("A reserved encounter cannot spawn twice"),Mode->Miniboss.Get(),Bull);

    Bull->SetActorLocation(FVector::ZeroVector);Hero->SetActorLocation(FVector(240,0,0));Hero->Stats.MaxHealth=Hero->Health=1000.f;
    Bull->MinibossRecoveryRemaining=Bull->AttackCountdown=0.f;Mode->NextMajorAttackTime=Mode->NextMinorAttackTime=0.f;
    Bull->Tick(.01f);
    TestTrue(TEXT("Hornbreaker captures a real warning and cannot teleport while committed"),Bull->TelegraphRemaining>1.f&&Bull->MinibossAttack==0&&!Bull->CanRelocateForPursuit());
    const FVector Aim=Bull->MinibossAim;Hero->SetActorLocation(FVector(240,240,0));Bull->Tick(.1f);
    TestTrue(TEXT("Moving after the tell cannot rotate the warned charge"),Bull->MinibossAim.Equals(Aim));
    const float WarningLeft=Bull->TelegraphRemaining;Mode->Phase=ERoguePhase::Paused;Bull->Tick(10.f);
    TestEqual(TEXT("Pause holds the full warning clock"),Bull->TelegraphRemaining,WarningLeft);Mode->Phase=ERoguePhase::Playing;
    const FVector Offset(-30000,15000,0),OldOrigin=Bull->MinibossOrigin;
    Bull->ApplyWorldOffset(Offset,true);Hero->ApplyWorldOffset(Offset,true);
    TestTrue(TEXT("World rebasing preserves the captured origin and direction"),Bull->MinibossOrigin.Equals(OldOrigin+Offset)&&Bull->MinibossAim.Equals(Aim));
    Bull->ApplyWorldOffset(-Offset,true);Hero->ApplyWorldOffset(-Offset,true);
    Hero->SetActorLocation(FVector(240,0,0));
    FRogueSummonRequest Request;Request.MaxHealth=500;Request.Duration=30;Request.SourceId=TEXT("AsphodelLegion");
    if(!TestEqual(TEXT("Normal director creates an allied test victim"),Mode->Summons->SummonBurst(Request,1),1))return false;
    ARogueSummon* Ally=nullptr;for(ARogueSummon* Candidate:Mode->Summons->GetPool())if(Candidate->IsActive())Ally=Candidate;
    if(!TestNotNull(TEXT("Active ally"),Ally))return false;Ally->SetActorLocation(FVector(310,0,0));
    Bull->Tick(2.f);for(int32 I=0;I<14;++I)Bull->Tick(.05f);
    TestTrue(TEXT("Charge hits the hero and ally once each, then exposes the attacker"),
        FMath::IsNearlyEqual(Hero->Health,1000.f-Bull->ContactDamage*1.35f,.01f)&&FMath::IsNearlyEqual(Ally->Health,500.f-Bull->ContactDamage*1.35f,.01f)&&Bull->MinibossRecoveryRemaining>0.f);
    Bull->Sprite->PlayAnimation(ERogueAnimationState::Idle,true);
    const float Remaining=Bull->MinibossRecoveryRemaining,HP=Bull->Health;
    TestTrue(TEXT("Recovery pursuit reuses the same injured actor and attack sequence"),Bull->RelocateForPursuit(FVector(800,0,0))&&Bull->Health==HP&&Bull->MinibossRecoveryRemaining==Remaining&&Bull->MinibossPattern==1);
    Bull->SetActorLocation(FVector::ZeroVector);Hero->Health=1000;Hero->SetActorLocation(FVector(100,0,0));Ally->Health=500;Ally->SetActorLocation(FVector(250,0,0));
    Bull->MinibossRecoveryRemaining=Bull->AttackCountdown=0.f;Mode->RunTime+=10.f;Bull->Tick(.01f);
    TestTrue(TEXT("Second attack is a distinct expanding stomp warning"),Bull->MinibossAttack==1&&Bull->TelegraphRemaining>1.f);
    Bull->Tick(2.f);for(int32 I=0;I<22;++I)Bull->Tick(.05f);
    TestTrue(TEXT("Inner circle stays safe and expanding ring hits an ally only once"),Hero->Health==1000&&FMath::IsNearlyEqual(Ally->Health,500.f-Bull->ContactDamage*1.1f,.01f));

    Arena->SetSanctuary(false);Arena->RefreshStreaming(FVector::ZeroVector,true);
    FVector ChargeStart,ChargeTarget;bool FoundBlocker=false;
    for(int32 X=-1000;X<=1000&&!FoundBlocker;X+=25)for(int32 Y=-1000;Y<=1000&&!FoundBlocker;Y+=25)
    {
        const FVector P(X,Y,0),A=P-FVector(160,0,0),B=P+FVector(160,0,0);
        if(!ARogueArena::ResolveMovement(P,P,58.f,Mode).Equals(P,.5f)&&ARogueArena::ResolveMovement(A,A,58.f,Mode).Equals(A,.5f)&&
            ARogueArena::ResolveMovement(B,B,24.f,Mode).Equals(B,.5f)&&!ARogueHero::HasClearMeleePath(Mode,A,B,3.f))
        {ChargeStart=A;ChargeTarget=B;FoundBlocker=true;}
    }
    TestTrue(TEXT("A real streamed terrain blocker exists for the charge safety fixture"),FoundBlocker);
    if(FoundBlocker)
    {
        Bull->SetActorLocation(ChargeStart);Hero->SetActorLocation(ChargeTarget);Hero->Health=1000;
        Bull->MinibossPattern=0;Bull->MinibossRecoveryRemaining=Bull->AttackCountdown=0.f;Mode->RunTime+=10.f;
        Bull->Tick(.01f);Bull->Tick(2.f);for(int32 I=0;I<14;++I)Bull->Tick(.05f);
        TestTrue(TEXT("A terrain-blocked charge stops early, cannot hit through the wall, and enters recovery"),
            FVector::Dist2D(ChargeStart,Bull->GetActorLocation())<400.f&&Hero->Health==1000.f&&Bull->MinibossRecoveryRemaining>0.f&&
            ARogueArena::ResolveMovement(Bull->GetActorLocation(),Bull->GetActorLocation(),58.f,Mode).Equals(Bull->GetActorLocation(),.5f));
    }
    Arena->SetSanctuary(true);Hero->SetActorLocation(FVector::ZeroVector);

    // The deadline can deliver the Warden while preserving the living miniboss.
    // Later rewards are isolated here; the full coexistence test keeps all alive.
    Mode->PowerScrolls->AwardEncounterReward(2,FVector(500,0,0));
    Mode->PowerScrolls->AwardEncounterReward(3,FVector(500,0,0));
    Mode->RunTime=Mode->RunDuration;Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("Final Warden arrives while preserving the living miniboss"),IsValid(Mode->Boss)&&Mode->HasActiveMiniboss()&&Mode->Miniboss==Bull&&!Bull->bDead&&!Bull->IsActorBeingDestroyed());
    const int32 Kills=Mode->Kills,Obols=Mode->RunObols;const int64 GroundObols=Mode->Obols->GetOutstandingAmount();Bull->DefeatByOdynLightning();
    TestTrue(TEXT("Normal miniboss death grants one kill and drops thirty obols without ending the run"),Mode->Kills==Kills+1&&Mode->RunObols==Obols&&Mode->Obols->GetOutstandingAmount()==GroundObols+30&&Mode->Phase==ERoguePhase::Playing&&!Mode->bVictoryPending);
    int32 Items=0;for(TActorIterator<ARoguePickup> It(World);It;++It)if(It->bEquipment&&!It->IsActorBeingDestroyed())++Items;
    TestEqual(TEXT("Designated Asterion replaces his equipment offering"),Items,0);
    TestTrue(TEXT("Asterion's unique combat reward is recorded but remains uncollected"),Mode->PowerScrolls->IsEncounterDefeated(1)&&Mode->PowerScrolls->GetCollectedCount()==0);
    const int64 XP=Mode->Expedition->GetOutstandingExperience();Bull->TakeHit(100000,false);Bull->DefeatByOdynLightning();
    TestTrue(TEXT("Repeated defeat cannot duplicate rewards or XP"),Mode->Kills==Kills+1&&Mode->RunObols==Obols&&Mode->Obols->GetOutstandingAmount()==GroundObols+30&&Mode->Expedition->GetOutstandingExperience()==XP&&XP>0);
    const auto* Warden=Mode->Boss.Get();Mode->RunTime+=7.f;Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("Miniboss collection recovery cannot replace or remove the final boss"),IsValid(Warden)&&Mode->Boss.Get()==Warden&&!Warden->bDead);

    Mode->EndRun(false);Mode->ReturnToPreparation();Mode->RunDuration=90.f;Mode->StartRun();Arena->SetSanctuary(true);Mode->SpawnCountdown=10000;
    Mode->PowerScrolls->AwardEncounterReward(0,FVector(500,0,0));
    Mode->RunTime=27.f;Mode->TickEncounterDirector(0.f);TestFalse(TEXT("Short diagnostics also reserve a separate arrival beat"),Mode->HasActiveMiniboss());
    Mode->RunTime=30.f;Mode->TickEncounterDirector(0.f);TestTrue(TEXT("Five-minute encounter timing scales proportionally to short runs"),Mode->HasActiveMiniboss());
    return true;
}
#endif
