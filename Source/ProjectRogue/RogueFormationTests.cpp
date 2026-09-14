#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueEnemyFormations.h"
#include "RogueWorldProjection.h"
#include "RogueEncounterDirector.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueRunReport.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueFormationTests
{
    struct FWorld
    {
        UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
        FWorld()
        {
            if(!GEngine)return;
            const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
                .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
            if(!World)return;
            auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
            auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
            World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return;
            Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
            World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Mode||!Hero)return;
            Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
            Mode->SetActorTickEnabled(false);Hero->SetActorTickEnabled(false);Hero->SetActorLocation(FVector::ZeroVector);
            Hero->Camera->SetOrthoWidth(1500.f);Hero->Stats.MaxHealth=Hero->Health=10000.f;
            // Motion assertions use a flat fixture; production terrain remains covered separately.
            for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        }
        ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
        ARogueEnemy* Enemy(int32 Kind,FVector Position=FVector(300,0,0))
        {auto* E=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);E->Initialize(Kind,1.f);Mode->Enemies.Add(E);return E;}
        void Advance(float Seconds)
        {for(int32 Step=0;Step<FMath::CeilToInt(Seconds/.05f);++Step){Mode->RunTime+=.05f;for(auto* E:Live())E->Tick(.05f);}}
        TArray<ARogueEnemy*> Live()const
        {TArray<ARogueEnemy*> Out;for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())Out.Add(E);return Out;}
        void Clear(){for(auto* E:Live())E->Destroy();Mode->Enemies.Reset();}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldFormationTest,"ProjectRogue.Encounters.ShieldPoolsBreakAndAllDamageSources",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldFormationTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode||!W.Hero)return false;
    TestFalse(TEXT("Shield tests never attach a persistent profile"),W.Mode->Progression->IsPersistentProfile());
    auto* E=W.Enemy(ARogueEnemy::ShieldSkeletonKind);const float FullHealth=E->Health;
    auto* Text=W.World->GetSubsystem<URogueCombatTextSubsystem>();const int32 LabelsBefore=Text?Text->GetEvents().Num():0;
    TestTrue(TEXT("Shield skeleton starts with a separate full durability pool"),E->Shield>0&&E->Shield==E->MaxShield);
    W.Mode->RunReport->BeginRun(W.Mode);
    const float Before=E->Shield;E->TakeHit(11.f,false,0.f,false,TEXT("Power.Test"),NAME_None,0.f,true);
    TestEqual(TEXT("Magic impact consumes shield only"),E->Shield,Before-11.f);TestEqual(TEXT("Intact shield preserves all health"),E->Health,FullHealth);
    E->TakeHitFrom(FVector::ZeroVector,7.f,true,0.f,true,TEXT("Summon.Test"));
    TestEqual(TEXT("Physical summon impact also consumes shield before health"),E->Shield,Before-18.f);
    TestEqual(TEXT("Shield damage is excluded from actual-health run reporting"),W.Mode->RunReport->GetSummary().TotalDamage,0.0);
    if(Text)TestEqual(TEXT("Normal and critical shield damage create no combat numbers"),Text->GetEvents().Num(),LabelsBefore);
    E->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,FVector::ZeroVector,FVector::ForwardVector,0,12,800.f);
    E->TakeHit(100000.f,false);
    TestTrue(TEXT("Breaking overkill has no health overflow and releases the formation slot"),E->Shield==0.f&&E->Health==FullHealth&&!E->HasActiveFormation());
    TestTrue(TEXT("Breaking the shield creates a readable stagger and hides the overlay"),E->GetShieldBreakStaggerRemaining()>.8f&&!E->ShieldSprite->IsVisible());
    const FVector StaggerPosition=E->GetActorLocation();E->Tick(.2f);
    TestTrue(TEXT("A broken ring skeleton stumbles outward while unable to attack"),E->GetActorLocation().Size2D()>StaggerPosition.Size2D()+5.f&&E->GetShieldBreakStaggerRemaining()>0.f);
    E->TakeHit(9.f,false);TestEqual(TEXT("The following hit damages exposed health"),E->Health,FullHealth-9.f);
    E->Initialize(ARogueEnemy::ShieldSkeletonKind,1.f);E->BleedPerSecond=E->Shield*4.f;E->BleedRemaining=1.f;
    E->Tick(.5f);TestEqual(TEXT("A shield-breaking bleed tick does not overflow"),E->Health,FullHealth);
    E->Tick(.05f);TestTrue(TEXT("Later bleed ticks can damage the exposed body"),E->Health<FullHealth);
    E->BleedRemaining=E->BleedPerSecond=0.f;E->Initialize(ARogueEnemy::ShieldSkeletonKind,1.f);
    TestFalse(TEXT("Odyn lightning breaks an intact shield instead of bypassing it"),E->DefeatByOdynLightning());
    TestTrue(TEXT("Lightning's breaking hit preserves body health and actor identity"),!E->bDead&&E->Shield==0.f&&E->Health==FullHealth);
    const int32 Kills=W.Mode->Kills;TestTrue(TEXT("A later lightning hit can defeat the exposed skeleton"),E->DefeatByOdynLightning());
    TestEqual(TEXT("Normal death rewards occur once"),W.Mode->Kills,Kills+1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFormationMotionTest,"ProjectRogue.Encounters.AnchoredRingsWallsSpiralsAndPersistentGaps",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFormationMotionTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode)return false;
    const int32 RingCount=RogueEnemyFormations::RingMemberCount(1500.f);
    TestEqual(TEXT("Normal view requests a dense bounded ring"),RingCount,48);
    for(float Width:{760.f,1100.f,1500.f,2200.f,4000.f})
    {
        const int32 Count=RogueEnemyFormations::RingMemberCount(Width);
        const float Radius=RogueEnemyFormations::RingInitialRadius(Width);
        TestTrue(TEXT("Arrival slots remain bounded at every zoom"),Count<=60);
        const float Minimum=RogueEnemyFormations::RingMinimumRadius(Count,30.f);
        TestTrue(TEXT("Exact minimum-radius chord leaves collision bodies and separation room"),2.f*Minimum*FMath::Sin(PI/Count)>=67.99f&&Minimum<Radius);
        for(float Aspect:{16.f/9.f,16.f/10.f,4.f/3.f,21.f/9.f,9.f/16.f})
            for(int32 Angle=0;Angle<360;Angle+=5)
            {
                const FVector P=FVector(1,0,0).RotateAngleAxis(float(Angle),FVector::UpVector)*RogueEnemyFormations::RingInitialRadius(Width,Aspect);
                const FVector2D Projected=RogueWorldProjection::ScreenDirection(P);
                // Independent bounds cover the complete104-unit sprite and its overhead bar.
                const bool Visible=FMath::Abs(Projected.X)<=Width*.5f+64.f&&FMath::Abs(Projected.Y)<=Width*.5f/Aspect+140.f;
                TestFalse(TEXT("No part of the sprite or health bar can appear at any arrival angle, zoom or aspect"),Visible);
            }
    }
    W.Mode->MaximumEnemies=RingCount-1;
    TestEqual(TEXT("An under-budget ring never becomes a sparse partial budget wave"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing),0);
    W.Mode->MaximumEnemies=180;
    // A nonzero starting position catches a ring incorrectly anchored to the world origin.
    W.Hero->SetActorLocation(FVector(230,-410,0));
    const int32 Spawned=W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing);
    TestEqual(TEXT("Open terrain receives the full offscreen 360-degree arrival"),Spawned,RingCount);
    auto Ring=W.Live();if(Ring.Num()!=RingCount)return false;
    TMap<int32,float> Angles;const FVector Center=W.Hero->GetActorLocation();
    for(auto* E:Ring){const auto F=E->GetFormationSnapshot();Angles.Add(F.Slot,FMath::Atan2(E->GetActorLocation().Y-Center.Y,E->GetActorLocation().X-Center.X));TestTrue(TEXT("Every spawned actor captures the initial player position, is wholly offscreen and refuses pursuit recycling"),F.Anchor.Equals(Center)&&F.SpawnAnchor.Equals(Center)&&RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-Center,1500.f)&&!E->CanRelocateForPursuit());}
    const float InitialRadius=Ring[0]->GetFormationSnapshot().Radius;W.Advance(10.f);
    TestTrue(TEXT("The arrival wall advances at a slow capped radial speed"),Ring[0]->GetFormationSnapshot().Radius<InitialRadius-85.f&&Ring[0]->GetFormationSnapshot().Radius>InitialRadius-95.f);
    for(auto* E:Ring)
    {const auto F=E->GetFormationSnapshot();TestTrue(TEXT("Contraction preserves the original angular slot"),FMath::Abs(FMath::FindDeltaAngleRadians(Angles[F.Slot],F.Angle))<.01f);}
    auto* Broken=Ring[3];const int32 MissingSlot=Broken->GetFormationSnapshot().Slot;const FVector FormerSlot=Broken->GetActorLocation();Broken->TakeHit(Broken->Shield*10.f,false);
    W.Advance(.8f);TestTrue(TEXT("Breaking the shield visibly vacates the slot during the safe stagger"),FVector::Dist2D(Broken->GetActorLocation(),FormerSlot)>75.f&&Broken->GetShieldBreakStaggerRemaining()>0.f);
    const FVector GapDirection=(FormerSlot-Center).GetSafeNormal2D();
    const FVector CameraLocation=W.Hero->Camera->GetRelativeLocation();
    TMap<int32,float> LastRadii;for(auto* E:Ring)if(E->HasActiveFormation())LastRadii.Add(E->GetFormationSnapshot().Slot,E->GetFormationSnapshot().Radius);
    bool CentersStayFixed=true,SlotsStayFixed=true,RadiiKeepClosing=true,GapsStayOpen=true;
    for(int32 Step=0;Step<44;++Step)
    {
        // Reposition within the enclosure, change direction, then leave through the broken slot.
        const FVector PlayerOffset=Step<12?FVector(450,0,0):Step<24?FVector(350,350,0):
            GapDirection*FMath::Lerp(500.f,1600.f,float(Step-24)/19.f);
        W.Hero->SetActorLocation(Center+PlayerOffset);
        if(Step==12){W.Hero->Camera->SetRelativeLocation(CameraLocation+FVector(300,-200,0));W.Hero->Camera->SetOrthoWidth(2200.f);}
        W.Advance(.05f);
        for(auto* E:Ring)if(E->HasActiveFormation())
        {
            const auto F=E->GetFormationSnapshot();const FVector RelativeTarget=F.Target-Center;
            CentersStayFixed&=F.Anchor.Equals(Center,.001f)&&F.SpawnAnchor.Equals(Center,.001f);
            SlotsStayFixed&=FMath::Abs(FMath::FindDeltaAngleRadians(Angles[F.Slot],F.Angle))<.001f&&
                FMath::Abs(FMath::FindDeltaAngleRadians(Angles[F.Slot],FMath::Atan2(RelativeTarget.Y,RelativeTarget.X)))<.001f;
            RadiiKeepClosing&=F.Radius<LastRadii[F.Slot]-.1f;
            GapsStayOpen&=F.Slot!=MissingSlot;LastRadii[F.Slot]=F.Radius;
        }
    }
    W.Hero->Camera->SetRelativeLocation(CameraLocation);W.Hero->Camera->SetOrthoWidth(1500.f);
    TestTrue(TEXT("Every ring center stays at the captured world position through player relocation, direction changes, escape and camera movement"),CentersStayFixed);
    TestTrue(TEXT("The enclosing targets keep their original angles and continue contracting after the player escapes"),SlotsStayFixed&&RadiiKeepClosing&&FVector::Dist2D(W.Hero->GetActorLocation(),Center)>Ring[0]->GetFormationSnapshot().Radius+500.f);
    int32 Remaining=0;for(auto* E:Ring)if(E->HasActiveFormation())
    {++Remaining;TestTrue(TEXT("All survivors share the fixed center without refilling the broken slot"),GapsStayOpen&&E->GetFormationSnapshot().Slot!=MissingSlot&&E->GetFormationSnapshot().Anchor.Equals(Center));}
    TestEqual(TEXT("Exactly one persistent formation opening remains"),Remaining,RingCount-1);
    W.Advance(67.f);
    float MinimumPairDistance=MAX_flt;
    for(auto* A:Ring)if(A->HasActiveFormation())
    {
        TestTrue(TEXT("The dense wall holds its minimum radius instead of releasing into a pile"),FMath::IsNearlyEqual(A->GetFormationSnapshot().Radius,RogueEnemyFormations::RingMinimumRadius(RingCount,A->CollisionRadius),.05f));
        for(auto* B:Ring)if(A!=B&&B->HasActiveFormation())MinimumPairDistance=FMath::Min(MinimumPairDistance,float(FVector::Dist2D(A->GetActorLocation(),B->GetActorLocation())));
    }
    TestTrue(TEXT("The anchored minimum-radius wall keeps collision bodies separated"),MinimumPairDistance>=59.9f);
    auto* Survivor=Ring[0];const auto Before=Survivor->GetFormationSnapshot();const FVector Shift(1536,-3072,0);
    W.Mode->ApplyWorldOffset(Shift,true);W.Hero->SetActorLocation(W.Hero->GetActorLocation()+Shift);for(auto* E:Ring)E->ApplyWorldOffset(Shift,true);
    const auto After=Survivor->GetFormationSnapshot();
    TestTrue(TEXT("World rebasing translates the center, original origin and slot target exactly"),After.Anchor.Equals(Before.Anchor+Shift)&&After.Target.Equals(Before.Target+Shift)&&After.SpawnAnchor.Equals(Before.SpawnAnchor+Shift)&&After.Slot==Before.Slot);
    W.Hero->SetActorLocation(W.Hero->GetActorLocation()+FVector(-1800,2400,0));W.Advance(.25f);
    bool RebasedRingStaysFixed=true;for(auto* E:Ring)if(E->HasActiveFormation())
    {
        const auto F=E->GetFormationSnapshot();
        RebasedRingStaysFixed&=F.Anchor.Equals(Center+Shift,.001f)&&F.SpawnAnchor.Equals(Center+Shift,.001f)&&
            FMath::Abs(FMath::FindDeltaAngleRadians(Angles[F.Slot],F.Angle))<.001f&&F.Slot!=MissingSlot;
    }
    TestTrue(TEXT("Further player movement after world rebasing cannot move the fixed ring or refill its gap"),RebasedRingStaysFixed);
    W.Mode->MaximumEnemies=W.Mode->Enemies.Num()+3;TestEqual(TEXT("Budget pressure never replaces a live formation"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::BatWhirl),0);
    TestTrue(TEXT("Reserved actors survive a rejected wave"),IsValid(Survivor)&&!Survivor->bDead);W.Mode->MaximumEnemies=180;
    W.Clear();W.Hero->SetActorLocation(Center);W.Mode->RunTime=RogueEncounterDirector::SkeletonArcherUnlockTime;
    TestTrue(TEXT("The separate shield wall includes its archer support"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldCompany)>=8);
    int32 Walls=0,Archers=0;for(auto* E:W.Live()){Walls+=E->GetFormationSnapshot().Role==ERogueEnemyFormationRole::ShieldWall;Archers+=E->GetFormationSnapshot().Role==ERogueEnemyFormationRole::WallArcher;}
    TestEqual(TEXT("Wall keeps five distinct front-line slots"),Walls,5);TestEqual(TEXT("Wall keeps two rear archers"),Archers,2);
    W.Clear();W.Mode->RunTime=0.f;TestEqual(TEXT("A bat wave has several complete arms"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::BatWhirl),15);
    auto Bats=W.Live();if(Bats.Num()!=15)return false;TSet<int32> RadiusBands;float InitialBatMean=0.f;
    for(auto* E:Bats){const float Radius=FVector::Dist2D(E->GetActorLocation(),W.Hero->GetActorLocation());RadiusBands.Add(FMath::FloorToInt(Radius/100.f));InitialBatMean+=Radius;}
    TestTrue(TEXT("Approaching streams begin at staggered distances"),RadiusBands.Num()>=3);
    const float StationaryHealth=W.Hero->Health;int32 CurvedSamples=0,CounterclockwiseSamples=0;float StationaryScreenTurn=0.f;
    bool BoundedSteps=true;
    for(int32 Step=0;Step<60;++Step)
    {
        TMap<int32,FVector> BeforePositions;for(auto* E:Bats)BeforePositions.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());
        W.Advance(.05f);
        for(auto* E:Bats)
        {
            const FVector BeforePosition=BeforePositions[E->GetFormationSnapshot().Slot],AfterPosition=E->GetActorLocation();
            const FVector2D From=RogueWorldProjection::ScreenDirection(BeforePosition-W.Hero->GetActorLocation());
            const FVector2D To=RogueWorldProjection::ScreenDirection(AfterPosition-W.Hero->GetActorLocation());
            // Screen Y points down: negative projected angular change is visibly counterclockwise.
            const float Turn=FMath::FindDeltaAngleRadians(FMath::Atan2(From.Y,From.X),FMath::Atan2(To.Y,To.X));
            if(FVector::DistSquared2D(BeforePosition,AfterPosition)>.01f){++CurvedSamples;CounterclockwiseSamples+=Turn<-.0001f;StationaryScreenTurn-=Turn;}
            BoundedSteps&=FVector::Dist2D(BeforePosition,AfterPosition)<=E->MoveSpeed*1.35f*.05f+.1f;
        }
    }
    float ApproachedMean=0.f;for(auto* E:Bats)ApproachedMean+=FVector::Dist2D(E->GetActorLocation(),W.Hero->GetActorLocation());
    TestTrue(TEXT("Actual stationary-target flight advances inward along a visible counterclockwise curve"),CurvedSamples>300&&CounterclockwiseSamples>=CurvedSamples*.95f&&StationaryScreenTurn/Bats.Num()>.15f&&ApproachedMean<InitialBatMean-150.f*Bats.Num());
    TestEqual(TEXT("The distant curved approach deals no remote damage"),W.Hero->Health,StationaryHealth);
    // Move and turn at normal running speed. A pursuer can fall farther behind during a turn;
    // its velocity must remain its own rather than inheriting the player's displacement.
    bool ContactOnly=true,IndependentDirections=false;TMap<int32,FVector> PreviousDirections;
    int32 SmoothSamples=0,SmoothTurns=0;
    for(int32 Step=0;Step<120;++Step)
    {
        TMap<int32,FVector> BeforePositions;for(auto* E:Bats)BeforePositions.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());
        const FVector RunningDirection=Step<40?FVector(1,0,0):Step<80?FVector(0,1,0):FVector(-1,0,0);
        W.Hero->SetActorLocation(W.Hero->GetActorLocation()+RunningDirection*378.f*.05f);
        const float BeforeHealth=W.Hero->Health;W.Advance(.05f);bool CouldContact=false;TSet<int32> Headings;
        for(auto* E:Bats)
        {
            const int32 Slot=E->GetFormationSnapshot().Slot;const FVector BeforePosition=BeforePositions[Slot],AfterPosition=E->GetActorLocation();
            const FVector Motion=AfterPosition-BeforePosition,Direction=Motion.GetSafeNormal2D();
            BoundedSteps&=Motion.Size2D()<=E->MoveSpeed*1.35f*.05f+.1f;
            CouldContact|=FVector::Dist2D(FMath::ClosestPointOnSegment(W.Hero->GetActorLocation(),BeforePosition,AfterPosition),W.Hero->GetActorLocation())<=E->CollisionRadius+24.1f;
            if(!Direction.IsNearlyZero())
            {
                Headings.Add(FMath::FloorToInt(FMath::Atan2(Direction.Y,Direction.X)*6.f/PI));
                if(const FVector* Previous=PreviousDirections.Find(Slot))
                {
                    ++SmoothSamples;SmoothTurns+=FVector::DotProduct(*Previous,Direction)>.94f;
                }
                PreviousDirections.Add(Slot,Direction);
            }
        }
        if(Step<20)IndependentDirections|=Headings.Num()>=3;
        ContactOnly&=W.Hero->Health==BeforeHealth||CouldContact;
    }
    TestTrue(TEXT("Moving and turning the player preserves independent bat velocities without carrying the swarm"),BoundedSteps&&IndependentDirections);
    TestTrue(TEXT("Actual flight headings adjust gradually through running direction changes"),SmoothSamples>600&&SmoothTurns>=SmoothSamples*.95f);
    TestTrue(TEXT("Curved pursuit damages only when an actual movement segment reaches the player"),ContactOnly);
    TMap<int32,FVector> BeforeTeleport;for(auto* E:Bats)BeforeTeleport.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());
    W.Hero->SetActorLocation(W.Hero->GetActorLocation()+FVector(5000,0,0));
    bool NoInstantTranslation=true;for(auto* E:Bats)NoInstantTranslation&=E->GetActorLocation().Equals(BeforeTeleport[E->GetFormationSnapshot().Slot],.001f);
    W.Advance(.05f);bool BoundedTeleport=true;
    for(auto* E:Bats)BoundedTeleport&=FVector::Dist2D(E->GetActorLocation(),BeforeTeleport[E->GetFormationSnapshot().Slot])<=E->MoveSpeed*1.35f*.05f+.1f;
    TestTrue(TEXT("A large player teleport changes the pursuit goal without instantly translating any bat or increasing its speed"),NoInstantTranslation&&BoundedTeleport);
    W.Advance(1.5f);TMap<int32,FVector> BeforeRetarget;for(auto* E:Bats)BeforeRetarget.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());
    W.Advance(.05f);int32 Pursuing=0,Retargeted=0;
    for(auto* E:Bats)if(E->GetFormationSnapshot().Phase!=ERogueEnemyFormationPhase::Departure)
    {
        ++Pursuing;const FVector Motion=(E->GetActorLocation()-BeforeRetarget[E->GetFormationSnapshot().Slot]).GetSafeNormal2D();
        Retargeted+=FVector::DotProduct(Motion,(W.Hero->GetActorLocation()-E->GetActorLocation()).GetSafeNormal2D())>.15f;
    }
    TestTrue(TEXT("After steering settles, surviving pursuers converge on the player's new position instead of the original wave center"),Pursuing>0&&Retargeted==Pursuing);
    const FVector BatRebase(3072,-1536,0);W.Mode->ApplyWorldOffset(BatRebase,true);W.Hero->SetActorLocation(W.Hero->GetActorLocation()+BatRebase);
    TMap<int32,FVector> AfterRebase;for(auto* E:Bats){E->ApplyWorldOffset(BatRebase,true);AfterRebase.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());}
    W.Advance(.05f);bool SmoothRebase=true;for(auto* E:Bats)SmoothRebase&=FVector::Dist2D(E->GetActorLocation(),AfterRebase[E->GetFormationSnapshot().Slot])<=E->MoveSpeed*1.35f*.05f+.1f;
    TestTrue(TEXT("World rebasing preserves bounded independent flight"),SmoothRebase);
    Bats[0]->SetActorLocation(W.Hero->GetActorLocation());Bats[0]->Tick(0.f);TestTrue(TEXT("Actual contact starts a peel-away departure instead of piling bats on the player"),Bats[0]->GetFormationSnapshot().Phase==ERogueEnemyFormationPhase::Departure);
    TestTrue(TEXT("Low rocks can be overflown but architecture retains collision"),!RogueEnemyFormations::BlocksFlight(TEXT("Rock"))&&RogueEnemyFormations::BlocksFlight(TEXT("Column"))&&RogueEnemyFormations::BlocksFlight(TEXT("Tomb")));
    // Sequential projection can return the original point at a seam between overlapping circles.
    auto* Terrain=W.World->SpawnActor<ARogueArena>();Terrain->bSanctuary=true;Terrain->SanctuaryBlockers.Reset();
    Terrain->SanctuaryBlockers.Add({FVector2D(0,0),80.f,true});Terrain->SanctuaryBlockers.Add({FVector2D(150,0),80.f,true});
    const FVector Seam(50,0,0);
    TestTrue(TEXT("Fixture reproduces a false-clear sequential projection"),ARogueArena::ResolveMovement(Seam,Seam,20.f,Terrain).Equals(Seam));
    TestFalse(TEXT("Direct formation clearance rejects an overlapping-blocker seam"),ARogueArena::IsPositionClear(Seam,20.f,Terrain));
    TestFalse(TEXT("Flight retains architecture collision at the same seam"),ARogueArena::IsPositionClear(Seam,20.f,Terrain,true));
    for(auto& Blocker:Terrain->SanctuaryBlockers)Blocker.bBlocksFlight=false;
    TestTrue(TEXT("Flight crosses the low-prop fixture while ground movement still blocks"),ARogueArena::IsPositionClear(Seam,20.f,Terrain,true)&&!ARogueArena::IsPositionClear(Seam,20.f,Terrain));
    W.Clear();W.Hero->SetActorLocation(FVector::ZeroVector);Terrain->SanctuaryBlockers.Reset();Terrain->SanctuaryBlockers.Add({FVector2D(300,80),32.f,true});
    auto* ObstructedBat=W.Enemy(ARogueEnemy::WhirlBatKind,FVector(300,0,0));bool FlightClear=true;const float BlockerHealth=W.Hero->Health;
    for(int32 Step=0;Step<20;++Step)
    {
        W.Hero->SetActorLocation(W.Hero->GetActorLocation()+FVector(0,378.f*.05f,0));W.Advance(.05f);
        FlightClear&=ARogueArena::IsPositionClear(ObstructedBat->GetActorLocation(),ObstructedBat->CollisionRadius,Terrain,true);
    }
    TestTrue(TEXT("Curved pursuit still routes every bat step through tall-architecture collision"),FlightClear&&W.Hero->Health==BlockerHealth);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFlyingContactTest,"ProjectRogue.Encounters.FlyingEnemiesAttackOnlyAtContact",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFlyingContactTest::RunTest(const FString&)
{
    for(int32 Kind:{6,ARogueEnemy::WhirlBatKind})
    {
        RogueFormationTests::FWorld W;if(!W.Mode)return false;auto* E=W.Enemy(Kind,FVector(0,-220,0));E->MoveSpeed=0.f;E->AttackCountdown=0.f;
        const float Health=W.Hero->Health;W.Advance(5.f);
        TestEqual(TEXT("A flying enemy held outside contact distance deals no damage"),W.Hero->Health,Health);
        TestTrue(TEXT("Flying enemies do not animate a remote attack or create a ranged cast"),E->TelegraphRemaining==0.f&&E->Sprite->GetAnimationState()!=ERogueAnimationState::Attack);
        E->FireOrb(FVector::ForwardVector);int32 Hostile=0;
        for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(It->IsHostileProjectile()&&!It->IsActorBeingDestroyed())++Hostile;
        TestEqual(TEXT("Even an accidental ranged helper call cannot fire for a flying kind"),Hostile,0);
        E->SetActorLocation(W.Hero->GetActorLocation());E->Tick(.01f);
        TestTrue(TEXT("Actually reaching the player causes contact damage"),W.Hero->Health<Health);
        const float After=W.Hero->Health;E->Tick(.1f);TestEqual(TEXT("Contact cooldown prevents a hit every frame"),W.Hero->Health,After);
        TestTrue(TEXT("Contact starts a real attack pose"),E->Sprite->GetAnimationState()==ERogueAnimationState::Attack);
        const int32 Kills=W.Mode->Kills;E->TakeHit(10000.f,false);
        TestTrue(TEXT("Flying actors remain targetable and award ordinary death rewards"),E->bDead&&W.Mode->Kills==Kills+1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHoundBehaviorTest,"ProjectRogue.Encounters.HoundsTightenWarnLungeAndRecover",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHoundBehaviorTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode)return false;auto* E=W.Enemy(9,FVector(0,-260,0));E->AttackCountdown=0.f;
    const FVector Start=E->GetActorLocation();const float Health=W.Hero->Health;
    for(int32 I=0;I<160&&E->GetHoundPhase()!=ERogueHoundPhase::Telegraph;++I)W.Advance(.05f);
    TestTrue(TEXT("The hound orbits and tightens before committing"),FVector::Dist2D(E->GetActorLocation(),Start)>60.f&&E->HoundOrbitAge>=3.4f);
    TestTrue(TEXT("A lunge is preceded by a full ground warning"),E->GetHoundPhase()==ERogueHoundPhase::Telegraph&&E->TelegraphRemaining>.6f);
    TestEqual(TEXT("Orbiting and warning cause no remote damage"),W.Hero->Health,Health);
    const FVector Locked=E->TelegraphTarget;W.Hero->SetActorLocation(FVector(700,500,0));W.Advance(.25f);
    TestTrue(TEXT("The lunge does not track the player after commitment"),E->TelegraphTarget.Equals(Locked));
    W.Advance(.5f);TestTrue(TEXT("The hound releases the warned lunge"),E->GetHoundPhase()==ERogueHoundPhase::Lunge);
    W.Advance(.6f);TestTrue(TEXT("A missed lunge exposes a recovery opening"),E->GetHoundPhase()==ERogueHoundPhase::Recovery);
    const FVector Recovery=E->GetActorLocation();W.Advance(.2f);TestTrue(TEXT("Recovery is stationary rather than another chase attack"),E->GetActorLocation().Equals(Recovery));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldMeleeTest,"ProjectRogue.Encounters.ShieldMeleeWarnsRechecksContactAndRecovers",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldMeleeTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode)return false;
    auto* E=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector(0,-45,0));E->AttackCountdown=0.f;
    const float Health=W.Hero->Health;W.Advance(.05f);
    TestTrue(TEXT("Touching a skeleton begins a local half-second warning"),E->TelegraphRemaining>=.49f&&E->TelegraphTarget.Equals(E->GetActorLocation()));
    W.Advance(.2f);TestEqual(TEXT("Contact during windup never deals early damage"),W.Hero->Health,Health);
    W.Hero->SetActorLocation(FVector(300,0,0));W.Advance(.35f);
    TestEqual(TEXT("Leaving contact before release dodges the blow"),W.Hero->Health,Health);
    TestTrue(TEXT("The missed blow has a stationary recovery"),E->ShieldMeleeRecoveryRemaining>.6f);
    const FVector Recovery=E->GetActorLocation();W.Advance(.2f);TestTrue(TEXT("Recovery does not slide back into contact"),E->GetActorLocation().Equals(Recovery));
    W.Advance(2.f);W.Hero->SetActorLocation(E->GetActorLocation()+FVector(0,45,0));E->AttackCountdown=0.f;W.Advance(.05f);
    TestTrue(TEXT("A second blow warns again"),E->TelegraphRemaining>.4f);W.Advance(.55f);
    TestTrue(TEXT("Remaining in contact at release deals melee damage"),W.Hero->Health<Health);
    const float After=W.Hero->Health;W.Advance(.2f);TestEqual(TEXT("Recovery has no incidental repeated contact hit"),W.Hero->Health,After);
    W.Advance(2.f);W.Hero->SetActorLocation(E->GetActorLocation()+FVector(0,45,0));E->AttackCountdown=0.f;W.Advance(.05f);
    E->TakeHit(E->Shield*2.f,false);TestTrue(TEXT("Breaking the shield cancels a committed melee warning"),E->TelegraphRemaining==0.f&&E->ShieldBreakStaggerRemaining>.8f);
    return true;
}
#endif
