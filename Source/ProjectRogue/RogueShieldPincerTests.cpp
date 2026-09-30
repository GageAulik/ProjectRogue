#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueEnemyFormations.h"
#include "RogueEncounterDirector.h"
#include "RogueShieldPincerSchedule.h"
#include "RogueRingValidationGeometry.h"
#include "RogueWorldProjection.h"
#include "RogueWarningSigil.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "HAL/PlatformTime.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldPincerTest,
    "ProjectRogue.Dunes.ShieldPincer.GeometryCombatAndIndependentDelivery",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldPincerTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated pincer world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* H=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();M->Hero=H;
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    M->Progression=URogueProgression::CreateTransientProfile(GI);M->Progression->RecordExpeditionVictory(TEXT("ShoresOfStyx"));
    if(!TestTrue(TEXT("Unlocked desert selected through normal flow"),M->SelectExpedition(TEXT("AshenDunes"))))return false;
    M->StartRun();H->Stats.MaxHealth=H->Health=100000.f;H->Camera->SetOrthoWidth(1500.f);
    // Open-ground geometry fixtures are independent of decoration seeds. A
    // separate section below retains real streamed desert terrain and movement.
    for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    const auto FinishPlan=[&](float Width,float Aspect)
    {
        TSharedPtr<const FRogueShieldPincerPath> Plan;
        const double Began=FPlatformTime::Seconds();int32 Attempts=0;
        do{Plan=RogueEnemyFormations::PlanShieldPincer(M,FVector::ZeroVector,Width,30.f,Aspect);++Attempts;}
        while(!Plan.IsValid()&&RogueEnemyFormations::IsShieldPincerPlanPending(M)&&Attempts<2000&&FPlatformTime::Seconds()-Began<20.0);
        AddInfo(FString::Printf(TEXT("Pincer plan width %.0f aspect %.3f: %d bounded work slices in %.1fms"),Width,Aspect,Attempts,(FPlatformTime::Seconds()-Began)*1000.0));
        return Plan;
    };
    const auto TickSchedule=[&]()
    {
        const double Began=FPlatformTime::Seconds();int32 Attempts=0;
        do{M->TickShieldPincerSchedule();++Attempts;}
        while(RogueEnemyFormations::IsShieldPincerPlanPending(M)&&Attempts<2000&&FPlatformTime::Seconds()-Began<20.0);
    };
    for(float Width:{1107.f,1500.f,2184.f})for(float Aspect:{4.f/3.f,16.f/9.f,21.f/9.f})
    {
        const auto P=FinishPlan(Width,Aspect);
        if(!TestTrue(*FString::Printf(TEXT("Complete plan at width %.0f / aspect %.3f"),Width,Aspect),P.IsValid()))continue;
        const int32 Count=P->Columns*8;
        TestTrue(TEXT("All eight equal rows exist and fit the complete-event reservation"),P->RowsPerSide==4&&P->Frames.Num()>=2&&
            P->Frames[0].Num()==Count&&Count==RogueEnemyFormations::PincerReservationCount(Width,30.f,Aspect)&&Count<=320);
        bool Outside=true,Coverage=true,Spacing=true,Topology=true;
        for(int32 Row=0;Row<8;++Row)
        {
            float MinX=BIG_NUMBER,MaxX=-BIG_NUMBER;
            for(int32 Column=0;Column<P->Columns;++Column)
            {
                const int32 Slot=Row*P->Columns+Column;const FVector Position=P->Frames[0][Slot];
                const auto Screen=RogueWorldProjection::ScreenDirection(Position);
                MinX=FMath::Min(MinX,float(Screen.X));MaxX=FMath::Max(MaxX,float(Screen.X));
                Outside&=RogueEnemyFormations::RingFootprintOutsideView(Position,Width,Aspect);
                Topology&=P->RowForSlot(Slot)==Row&&P->SideForSlot(Slot)==Row/4&&((Row<4)?Screen.Y<0:Screen.Y>0);
                if(Column>0)Spacing&=FVector::Dist2D(Position,P->Frames[0][Slot-1])>=60.f&&
                    RogueRingValidation::ClosedLink(M,Position,P->Frames[0][Slot-1],30.f);
            }
            Coverage&=MinX<-Width*.5f-1.f&&MaxX>Width*.5f+1.f;
        }
        TestTrue(TEXT("Each rank spans the view with side padding and all sprites begin offscreen"),Outside&&Coverage);
        TestTrue(TEXT("Eight original rows remain separated, ordered and shoulder to shoulder"),Topology&&Spacing);
    }
    const auto Gather=[&]()
    {TArray<ARogueEnemy*> A;for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldPincerMember())A.Add(E);
        A.Sort([](const ARogueEnemy& A,const ARogueEnemy& B){return A.GetFormationSnapshot().Slot<B.GetFormationSnapshot().Slot;});return A;};
    M->RunTime=499.99f;TickSchedule();TestTrue(TEXT("Neither pincer arrives before its own cue"),!M->ShieldPincerDelivered[0]&&!M->ShieldPincerDelivered[1]);
    M->RunTime=500.f;TickSchedule();auto Members=Gather();
    if(!TestTrue(TEXT("First cue atomically creates its complete event"),M->ShieldPincerDelivered[0]&&!Members.IsEmpty()))return false;
    const auto Initial=Members[0]->GetFormationSnapshot();const auto Path=Initial.PincerPath;
    TestEqual(TEXT("Live actors contain every original slot"),Members.Num(),8*Path->Columns);
    TestEqual(TEXT("Only the first opportunity was consumed"),int32(M->ShieldPincerDelivered[1]),0);
    const int32 Population=M->Enemies.Num();M->TickShieldPincerSchedule();
    TestEqual(TEXT("Repeated scheduling cannot duplicate the rewardless formation"),M->Enemies.Num(),Population);
    TestTrue(TEXT("No Power Scroll reward is created or consumed"),M->PowerScrolls->GetRecordCount()==6&&M->PowerScrolls->GetDefeatedEncounterCount()==0);
    bool NoWarnings=true;for(TActorIterator<ARogueWarningSigil> It(World);It;++It)if(!It->IsActorBeingDestroyed())NoWarnings=false;
    TestTrue(TEXT("Full arrival adds no ground indicators"),NoWarnings);
    const FVector Before=Members[0]->GetActorLocation();M->Phase=ERoguePhase::Paused;Members[0]->Tick(5.f);
    TestTrue(TEXT("Pause holds actual pincer positions and path age"),Members[0]->GetActorLocation().Equals(Before)&&Members[0]->GetFormationSnapshot().TerrainPathAge==Initial.TerrainPathAge);
    M->Phase=ERoguePhase::Playing;M->RunTime+=.1f;Members[0]->Tick(.1f);const float Once=Members[0]->GetFormationSnapshot().TerrainPathAge;
    Members.Last()->Tick(.1f);TestEqual(TEXT("A formation moves once per gameplay tick, not once per member"),Members[0]->GetFormationSnapshot().TerrainPathAge,Once);
    H->SetActorLocation(Right*400.f);M->RunTime+=.1f;Members[0]->Tick(.1f);
    TestTrue(TEXT("Moving the player does not recapture the wall anchor or forward axis"),Members[0]->GetFormationSnapshot().Anchor.Equals(Initial.Anchor)&&Members[0]->GetFormationSnapshot().Forward.Equals(Initial.Forward));
    const FVector Shift(32768,-16384,0),PreShift=Members[0]->GetActorLocation();
    H->ApplyWorldOffset(Shift,true);for(ARogueEnemy* E:Members)E->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("World rebasing shifts anchor and body once, preserving shared relative paths"),
        Members[0]->GetActorLocation().Equals(PreShift+Shift)&&Members[0]->GetFormationSnapshot().Anchor.Equals(Initial.Anchor+Shift)&&Members[0]->GetFormationSnapshot().PincerPath==Path);
    H->ApplyWorldOffset(-Shift,true);for(ARogueEnemy* E:Members)E->ApplyWorldOffset(-Shift,true);H->SetActorLocation(FVector::ZeroVector);
    // A straight player sweep through a central column crosses four actual
    // large shields. Breaking only one does not create an escape through all.
    const int32 Column=Path->Columns/2;ARogueEnemy* Front=Members[Column];ARogueEnemy* Back=Members[3*Path->Columns+Column];
    const FVector Inside=Front->GetActorLocation()+Down*95.f,Outside=Back->GetActorLocation()-Down*95.f;
    TestFalse(TEXT("The intact four-rank wall blocks the actual player sweep"),RogueEnemyFormations::ResolvePlayerShieldMovement(M,Inside,Outside,24,false).Equals(Outside,.1f));
    H->ResetForRun();H->SetActorLocation(Inside);H->SetMoveInput(FVector2D(-Down.X,-Down.Y));H->TryDodge();
    TestTrue(TEXT("The dodge fixture activates real dodge immunity"),H->HasDodgeInvulnerability());
    TestFalse(TEXT("Dodge immunity does not bypass intact large shield collision"),RogueEnemyFormations::ResolvePlayerShieldMovement(M,Inside,Outside,24,false).Equals(Outside,.1f));
    TSet<int32> Broken;
    for(int32 Row=0;Row<4;++Row)
    {
        auto* E=Members[Row*Path->Columns+Column];const int32 Slot=E->GetFormationSnapshot().Slot;
        E->TakeHit(E->Shield+1.f,false);Broken.Add(Slot);
        TestTrue(TEXT("Combat breaks a shield and releases its surviving owner"),!E->BlocksPlayerMovement()&&!E->bDead&&!E->IsIntactShieldPincerMember());
        if(Row==0)TestFalse(TEXT("One broken rank leaves three real blockers"),RogueEnemyFormations::ResolvePlayerShieldMovement(M,Inside,Outside,24,false).Equals(Outside,.1f));
    }
    TestTrue(TEXT("Four broken shields open the same finite-width player sweep"),RogueEnemyFormations::ResolvePlayerShieldMovement(M,Inside,Outside,24,false).Equals(Outside,.1f));
    bool OriginalSlots=true;
    for(int32 Tick=0;Tick<20;++Tick){M->RunTime+=.05f;Members[0]->Tick(.05f);}
    for(ARogueEnemy* E:Members)if(E->IsIntactShieldPincerMember())OriginalSlots&=!Broken.Contains(E->GetFormationSnapshot().Slot)&&E->GetFormationSnapshot().Anchor.Equals(Initial.Anchor);
    TestTrue(TEXT("Survivors never renumber into the earned four-slot breach"),OriginalSlots);
    auto* Victim=Members[1];const int32 KilledSlot=Victim->GetFormationSnapshot().Slot;
    Victim->TakeHit(Victim->Shield+1.f,false);Victim->TakeHit(Victim->Health+100.f,false);
    TestTrue(TEXT("Killed members also leave their original slot unfilled"),Victim->bDead&&!Victim->BlocksPlayerMovement());
    bool KilledSlotEmpty=true;for(ARogueEnemy* E:Members)if(E!=Victim&&E->IsIntactShieldPincerMember())KilledSlotEmpty&=E->GetFormationSnapshot().Slot!=KilledSlot;
    TestTrue(TEXT("Every survivor retains a distinct slot from the casualty"),KilledSlotEmpty);
    H->SetActorLocation(Right*4000.f);
    for(int32 Tick=0;Tick<620;++Tick){M->RunTime+=.1f;Members[0]->Tick(.1f);}
    bool Released=true;for(ARogueEnemy* E:Members)if(IsValid(E)&&!E->bDead)Released&=!E->IsIntactShieldPincerMember();
    TestTrue(TEXT("A completed or stalled push eventually releases all surviving shields to normal AI"),Released);
    TestTrue(TEXT("Released survivors still count in reserved pincer population"),M->GetAllocatedPincerPopulationCount()>0);
    // The late cue is independent even when the first cue was never delivered,
    // ordinary population is full and an earlier actual ring remains alive.
    M->ClearRunActors();H->ResetForRun();H->Camera->SetOrthoWidth(1500.f);H->SetActorLocation(FVector::ZeroVector);M->Phase=ERoguePhase::Playing;
    const int32 RingCount=RogueRingValidation::FinishPending(M,[&](){return M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,0);},0);
    TestTrue(TEXT("Earlier complete Closing Ring stays alive for independent delivery"),RingCount>0);
    // Move that still-living ring away from the pending pincer fixture, leaving
    // its population reservation occupied without inventing overlapping walls.
    for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())E->ApplyWorldOffset(Right*6000.f,true);
    const int32 Limit=M->GetEnemyPopulationLimit();
    for(int32 I=0;I<Limit;++I)
    {auto* E=World->SpawnActor<ARogueEnemy>(Right*10000.f,FRotator::ZeroRotator);E->Initialize(0,1.f);M->Enemies.Add(E);}
    const int32 RewardsBefore=M->PowerScrolls->GetRecordCount(),ChampionsBefore=M->PowerScrolls->GetDefeatedEncounterCount();
    M->RunTime=990.f;TickSchedule();
    TestTrue(TEXT("Second cue delivers with earlier ring and full ordinary population, regardless of first cue"),M->ShieldPincerDelivered[1]&&M->ShieldPincerExpired[0]);
    TestTrue(TEXT("Dedicated reservation never exceeds the total enemy allocation"),M->Enemies.Num()<=M->GetTotalEnemyPopulationLimit());
    TestTrue(TEXT("Late cue does not create or consume acquisition rewards"),M->PowerScrolls->GetRecordCount()==RewardsBefore&&M->PowerScrolls->GetDefeatedEncounterCount()==ChampionsBefore);
    M->ClearRunActors();TestTrue(TEXT("New-run cleanup clears both delivered/expired flags and reserved actors"),!M->ShieldPincerDelivered[0]&&!M->ShieldPincerDelivered[1]&&!M->ShieldPincerExpired[0]&&!M->ShieldPincerExpired[1]&&M->GetAllocatedPincerPopulationCount()==0);
    M->ActiveMapId=TEXT("ShoresOfStyx");M->RunTime=500.f;M->TickShieldPincerSchedule();TestTrue(TEXT("Shores never receives desert pincers"),Gather().IsEmpty()&&!M->ShieldPincerDelivered[0]);M->ActiveMapId=TEXT("AshenDunes");
    // A sanctuary-sized enclosure deliberately cannot fit the eight offscreen
    // ranks. Rejection must be atomic and expire rather than produce a late pop-in.
    auto* Arena=World->SpawnActor<ARogueArena>();Arena->SetSanctuary(true);H->SetActorLocation(FVector::ZeroVector);
    M->RunTime=500.f;TickSchedule();TestTrue(TEXT("Impossible ground placement commits no partial formation"),Gather().IsEmpty()&&!M->ShieldPincerDelivered[0]);
    M->RunTime=RogueShieldPincerSchedule::Deadline(0,M->RunDuration)+.1f;M->TickShieldPincerSchedule();
    TestTrue(TEXT("Unplaceable first cue expires without consuming or delaying the later cue"),M->ShieldPincerExpired[0]&&!M->ShieldPincerExpired[1]&&!M->ShieldPincerDelivered[1]);
    M->ClearRunActors();M->RunSeed=714;M->RunRandom.Initialize(714);Arena->SetExpeditionMap(TEXT("AshenDunes"));Arena->SetSanctuary(false);Arena->RefreshStreaming(FVector::ZeroVector,true);
    M->RunTime=500.f;TickSchedule();auto TerrainMembers=Gather();AddInfo(M->GetShieldPincerDeliveryReport());
    if(TestTrue(TEXT("Production streamed desert supports a complete pincer"),M->ShieldPincerDelivered[0]&&!TerrainMembers.IsEmpty()))
    {
        const int32 Count=TerrainMembers.Num();const auto Shared=TerrainMembers[0]->GetFormationSnapshot().PincerPath;
        Arena->RefreshStreaming(Right*8000.f,true);Arena->RefreshStreaming(FVector::ZeroVector,true);
        TestTrue(TEXT("Streaming does not recreate or erase committed members and path identities"),Gather().Num()==Count&&TerrainMembers[0]->GetFormationSnapshot().PincerPath==Shared);
        bool Clear=true;TSet<int32> Seen;
        for(int32 Step=0;Step<500;++Step)
        {
            M->RunTime+=.1f;TerrainMembers[0]->Tick(.1f);
            for(ARogueEnemy* E:TerrainMembers)if(E->IsIntactShieldPincerMember())
            {Clear&=ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,E);if(H->IsPointInCombatView(E->GetActorLocation(),0.f))Seen.Add(Shared->RowForSlot(E->GetFormationSnapshot().Slot));}
        }
        TestTrue(TEXT("Live movement stays terrain-clear while all eight ranks approach into view"),Clear&&Seen.Num()==8);
        float Nearest[2]={BIG_NUMBER,BIG_NUMBER};
        for(ARogueEnemy* E:TerrainMembers)if(E->IsIntactShieldPincerMember())
        {const int32 Side=Shared->SideForSlot(E->GetFormationSnapshot().Slot);if(Side>=0&&Side<2)Nearest[Side]=FMath::Min(Nearest[Side],float(FVector::Dist2D(E->GetActorLocation(),H->GetActorLocation())));}
        AddInfo(FString::Printf(TEXT("Streamed desert at 50s: rows=%d/8 terrain_clear=%d nearest_top=%.1f nearest_bottom=%.1f"),Seen.Num(),Clear,Nearest[0],Nearest[1]));
        TestTrue(TEXT("Both fronts actually reach threatening range before their release deadline"),Nearest[0]<160.f&&Nearest[1]<160.f);
    }
    // Delivery must remain possible while a normal-speed player explores. This
    // advances the real scheduler at 60Hz while terrain resolution and streaming
    // follow the moving hero; it does not fast-forward a stationary plan to done.
    M->ClearRunActors();H->ResetForRun();H->Camera->SetOrthoWidth(1500.f);
    H->SetActorLocation(FVector::ZeroVector);H->SetMoveInput(FVector2D(Right.X,Right.Y));
    M->Phase=ERoguePhase::Playing;M->RunTime=500.f;Arena->RefreshStreaming(H->GetActorLocation(),true);
    const FVector MovingStart=H->GetActorLocation();const float WalkingSpeed=H->GetEffectiveMoveSpeed();
    const double MovingBegan=FPlatformTime::Seconds();int32 MovingTicks=0;bool ObservedPending=false;
    while(!M->ShieldPincerDelivered[0]&&!M->ShieldPincerExpired[0]&&MovingTicks<3100&&FPlatformTime::Seconds()-MovingBegan<40.0)
    {
        constexpr float Dt=1.f/60.f;const FVector BeforeMove=H->GetActorLocation();
        H->SetActorLocation(ARogueArena::ResolveMovement(BeforeMove,BeforeMove+Right*WalkingSpeed*Dt,24.f,H));
        Arena->RefreshStreaming(H->GetActorLocation(),true);M->RunTime+=Dt;
        M->TickShieldPincerSchedule();ObservedPending|=RogueEnemyFormations::IsShieldPincerPlanPending(M);++MovingTicks;
    }
    const auto MovingMembers=Gather();
    AddInfo(FString::Printf(TEXT("Moving delivery: ticks=%d pending_observed=%d speed=%.1f actual_displacement=%.1f runtime=%.2f cpu_wall_ms=%.1f"),
        MovingTicks,ObservedPending,WalkingSpeed,FVector::Dist2D(MovingStart,H->GetActorLocation()),M->RunTime,(FPlatformTime::Seconds()-MovingBegan)*1000.0));
    AddInfo(M->GetShieldPincerDeliveryReport());
    if(TestTrue(TEXT("Normal-speed exploration still permits a complete delivery within its independent window"),M->ShieldPincerDelivered[0]&&!MovingMembers.IsEmpty()))
    {
        const auto F=MovingMembers[0]->GetFormationSnapshot();const auto Shared=F.PincerPath;
        bool Offscreen=true,WidthCovered=true;
        for(int32 Row=0;Row<8;++Row)
        {
            float MinX=BIG_NUMBER,MaxX=-BIG_NUMBER;
            for(ARogueEnemy* E:MovingMembers)if(Shared->RowForSlot(E->GetFormationSnapshot().Slot)==Row)
            {
                const FVector Relative=E->GetActorLocation()-H->GetActorLocation();
                Offscreen&=RogueEnemyFormations::RingFootprintOutsideView(Relative,1500.f,RogueEnemyFormations::ViewAspect(M));
                const auto Screen=RogueWorldProjection::ScreenDirection(Relative);MinX=FMath::Min(MinX,float(Screen.X));MaxX=FMath::Max(MaxX,float(Screen.X));
            }
            WidthCovered&=MinX<-750.f&&MaxX>750.f;
        }
        TestTrue(TEXT("Moving-player delivery still fills eight complete ranks outside the actual current view"),MovingMembers.Num()==8*Shared->Columns&&Offscreen&&WidthCovered);
        const FVector BeforeMove=H->GetActorLocation();H->SetActorLocation(ARogueArena::ResolveMovement(BeforeMove,BeforeMove+Right*WalkingSpeed*.1f,24.f,H));
        M->RunTime+=.1f;MovingMembers[0]->Tick(.1f);
        TestTrue(TEXT("After moving-player delivery the captured anchor stays fixed"),MovingMembers[0]->GetFormationSnapshot().Anchor.Equals(F.Anchor,.01f));
    }
    return true;
}
#endif
