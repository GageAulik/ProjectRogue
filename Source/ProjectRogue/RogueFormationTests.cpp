#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueEnemyFormations.h"
#include "RogueWorldProjection.h"
#include "RogueEncounterDirector.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueWaterTerrain.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueRunReport.h"
#include "RogueWarningSigil.h"
#include "RogueEnvironmentLayout.h"
#include "RogueRingValidationGeometry.h"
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
        int32 AnalyticSingleRing(float Width)
        {
            // Retain independent single-circle math/motion coverage. Production
            // double-band spawning is exercised in the placement/scheduler tests.
            const int32 Count=RogueEnemyFormations::RingMemberCount(Width);
            const float Radius=RogueEnemyFormations::RingInitialRadius(Width);const FVector Anchor=Hero->GetActorLocation();
            for(int32 Slot=0;Slot<Count;++Slot)
            {
                const float Angle=Slot*2.f*PI/Count;
                auto* E=Enemy(ARogueEnemy::ShieldSkeletonKind,Anchor+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Radius);
                E->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,Anchor,FVector::ForwardVector,Slot,Count,Radius,1.f,0.f,1);
            }
            return Count;
        }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldDurabilityTest,"ProjectRogue.Encounters.ShieldDurabilityRequiresMoreHitsFromEverySource",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldDurabilityTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode||!W.Hero)return false;
    // The two natural enclosure times, with explicit reproducible loadouts:
    // level-1 spear / level-8 spear plus two Common damage upgrades;
    // Common Ember Fan ranks 1 / 3; Legion ranks 1 / 3 at run levels 6 / 20.
    struct FCase{float Time,Weapon,Spell,Summon;};
    const FCase Cases[]={{180.f,20.f*.56f,32.f,12.7f*1.2f},{540.f,34.f*.56f*1.6f,60.f,19.f*1.6f}};
    for(const auto& C:Cases)
    {
        W.Mode->RunTime=C.Time;
        const float Scaling=(1.f+C.Time/650.f)*RogueEncounterDirector::DurabilityForStage(13,C.Time/W.Mode->RunDuration);
        for(int32 Source=0;Source<3;++Source)
        {
            const float Damage=Source==0?C.Weapon:Source==1?C.Spell:C.Summon;
            auto* Body=W.Enemy(ARogueEnemy::ShieldSkeletonKind);
            Body->Initialize(ARogueEnemy::ShieldSkeletonKind,1.f+C.Time/650.f);
            Body->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,FVector::ZeroVector,FVector::ForwardVector,0,12,800.f);
            const float Health=Body->Health;
            const int32 OldHits=FMath::CeilToInt(110.f*Scaling/Damage),ExpectedHits=FMath::CeilToInt(Body->MaxShield/Damage);
            TestTrue(TEXT("Shield tuning adds several hits beyond the reduced weapon baseline"),ExpectedHits>=OldHits+2);
            int32 Hits=0;
            while(Body->Shield>0.f&&Hits<1000)
            {
                TestTrue(TEXT("An intact shield continues blocking its formation slot"),Body->BlocksPlayerMovement()&&Body->HasActiveFormation());
                FRogueDamageHit Hit;Hit.Amount=Damage;Hit.Type=Source==1?ERogueDamageType::Fire:ERogueDamageType::Physical;
                Hit.SourceId=Source==0?TEXT("Weapon.Spear"):Source==1?TEXT("Power.EmberFan"):TEXT("Summon.AsphodelLegion");
                Hit.bFromSummon=Source==2;Hit.bAllowEcho=Hit.bAllowEquipmentProcs=Hit.bAllowStatus=false;
                Body->TakeTypedHit(Hit);++Hits;
            }
            TestEqual(TEXT("Real pool damage reaches the predicted break hit"),Hits,ExpectedHits);
            TestTrue(TEXT("The earned break preserves health and stagger while releasing only its slot"),
                Body->Health==Health&&!Body->BlocksPlayerMovement()&&!Body->HasActiveFormation()&&Body->GetShieldBreakStaggerRemaining()>.8f);
            AddInfo(FString::Printf(TEXT("Shield break t=%.0fs source=%d damage=%.3f old=%d new=%d shield=%.3f"),C.Time,Source,Damage,OldHits,Hits,Body->MaxShield));
            Body->Destroy();W.Mode->Enemies.Remove(Body);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFormationMotionTest,"ProjectRogue.Encounters.AnchoredRingsWallsSpiralsAndPersistentGaps",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFormationMotionTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode)return false;
    const int32 RingCount=RogueEnemyFormations::RingMemberCount(1500.f);
    TestTrue(TEXT("Normal view reserves enough real shields to seal its offscreen arrival"),RingCount>=75&&RingCount<120);
    TArray<FBox2D> PoseBounds;
    const auto& ShieldSpec=W.Mode->EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind];
    for(FName Id:{ShieldSpec.AnimationProfileId.IsNone()?ShieldSpec.SpriteName:ShieldSpec.AnimationProfileId,FName(TEXT("ShieldSkeletonShield"))})
    {
        const auto* Profile=URogueAnimationProfile::Resolve(Id);
        if(!TestNotNull(TEXT("Offscreen validation resolves the actual shipped body and shield animation profiles"),Profile))return false;
        const float Canvas=ShieldSpec.SpriteWidth*1.18f;
        for(const auto& Clip:Profile->Clips)for(int32 Frame=Clip.Value.FirstFrame;Frame<Clip.Value.FirstFrame+Clip.Value.FrameCount;++Frame)
        {
            const auto Layout=Profile->GetFrameLayout(Frame);
            for(float Facing:{-1.f,1.f})
            {
                FBox2D Bounds(ForceInit);
                for(float X:{float(Layout.UVMin.X),float(Layout.UVMax.X)})for(float Y:{float(Layout.UVMin.Y),float(Layout.UVMax.Y)})
                    Bounds+=FVector2D((X-Layout.Anchor.X)*Canvas*Profile->Columns*Facing,
                        (Y-Layout.Anchor.Y)*Canvas*Profile->Rows+RogueWorldProjection::ScreenDirection(FVector(0,0,2)).Y);
                PoseBounds.Add(Bounds);
            }
        }
    }
    for(float Width:{760.f,1100.f,1500.f,2200.f,4000.f})
    {
        const int32 Count=RogueEnemyFormations::RingMemberCount(Width);
        const float Radius=RogueEnemyFormations::RingInitialRadius(Width);
        TestTrue(TEXT("The initial chord cannot admit a player between intact real bodies"),2.f*Radius*FMath::Sin(PI/Count)<=84.1f);
        const float Minimum=RogueEnemyFormations::RingMinimumRadius(Count,30.f);
        TestTrue(TEXT("Exact minimum-radius chord leaves collision bodies and separation room"),2.f*Minimum*FMath::Sin(PI/Count)>=67.99f&&Minimum<Radius);
        for(float Aspect:{16.f/9.f,16.f/10.f,4.f/3.f,21.f/9.f,9.f/16.f})
        {
            const int32 AspectCount=RogueEnemyFormations::RingMemberCount(Width,30.f,Aspect);
            TestTrue(TEXT("Portrait and ultrawide views also reserve a sealed initial ring"),2.f*RogueEnemyFormations::RingInitialRadius(Width,Aspect)*FMath::Sin(PI/AspectCount)<=84.1f);
            for(int32 Angle=0;Angle<360;Angle+=5)
            {
                const FVector P=FVector(1,0,0).RotateAngleAxis(float(Angle),FVector::UpVector)*RogueEnemyFormations::RingInitialRadius(Width,Aspect);
                const FVector2D Projected=RogueWorldProjection::ScreenDirection(P);
                // Inspect every authored body/shield pose and facing independently
                // of the planner margin. HUD bars separately cull at screen edges.
                bool AnyPoseVisible=false;
                for(const FBox2D& Bounds:PoseBounds)
                    AnyPoseVisible|=Projected.X+Bounds.Min.X<=Width*.5f&&Projected.X+Bounds.Max.X>=-Width*.5f&&
                        Projected.Y+Bounds.Min.Y<=Width*.5f/Aspect&&Projected.Y+Bounds.Max.Y>=-Width*.5f/Aspect;
                TestFalse(TEXT("Every full body and shield animation pose starts outside the viewport at each angle, zoom and aspect"),AnyPoseVisible);
            }
        }
    }
    W.Mode->MaximumEnemies=360;
    const auto FlatPlan=RogueRingValidation::FinishPending(W.Mode,[&]{return RogueEnemyFormations::PlanTerrainRing(W.Mode,W.Hero->GetActorLocation(),1500.f,30.f,16.f/9.f);});
    if(!TestTrue(TEXT("A complete flat double ring provides an actual atomic spawn budget"),FlatPlan.IsValid()&&!FlatPlan->Frames.IsEmpty()&&FlatPlan->RingCounts.Num()==2))return false;
    W.Mode->MaximumEnemies=0;
    TestEqual(TEXT("A disabled enemy population never admits a partial ring transaction"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing),0);
    W.Mode->MaximumEnemies=180;
    // A nonzero starting position catches a ring incorrectly anchored to the world origin.
    W.Hero->SetActorLocation(FVector(230,-410,0));
    const int32 Spawned=W.AnalyticSingleRing(1500.f);
    TestEqual(TEXT("Analytic single-circle fixture configures every offscreen angular slot"),Spawned,RingCount);
    auto Ring=W.Live();if(Ring.Num()!=RingCount)return false;
    TMap<int32,float> Angles;const FVector Center=W.Hero->GetActorLocation();
    for(auto* E:Ring){const auto F=E->GetFormationSnapshot();Angles.Add(F.Slot,FMath::Atan2(E->GetActorLocation().Y-Center.Y,E->GetActorLocation().X-Center.X));TestTrue(TEXT("Every spawned actor captures the initial player position, is wholly offscreen and refuses pursuit recycling"),F.Anchor.Equals(Center)&&F.SpawnAnchor.Equals(Center)&&RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-Center,1500.f)&&!E->CanRelocateForPursuit());}
    const float InitialRadius=Ring[0]->GetFormationSnapshot().Radius;W.Advance(10.f);
    TestTrue(TEXT("The arrival wall advances at a slow capped radial speed"),Ring[0]->GetFormationSnapshot().Radius<InitialRadius-115.f&&Ring[0]->GetFormationSnapshot().Radius>InitialRadius-125.f);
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
    // Keep the gameplay clock monotonic so warning reservations from the shield
    // fixture expire normally instead of becoming artificial future deadlines.
    W.Clear();W.Mode->RunTime+=2.f;TestEqual(TEXT("A bat wave has several complete arms"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::BatWhirl),15);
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
            CouldContact|=E->GetCloseMeleePhase()==2&&FVector::Dist2D(E->CloseMeleeOrigin,W.Hero->GetActorLocation())<=E->GetCloseMeleeRange()+.1f;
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
    TestTrue(TEXT("Curved pursuit damages only on a committed close swipe's release"),ContactOnly);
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
    // Earlier wave members may already have struck, departed and retired offscreen.
    // A new live approach isolates this transition from that valid lifecycle.
    auto* ContactBat=W.Enemy(ARogueEnemy::WhirlBatKind,W.Hero->GetActorLocation());
    if(!TestTrue(TEXT("The close bat fixture is alive and has not begun departure"),IsValid(ContactBat)&&!ContactBat->bDead&&
        !ContactBat->IsActorBeingDestroyed()&&ContactBat->GetFormationSnapshot().DepartureAge<0.f&&W.Hero->Health>0.f))return false;
    ContactBat->Tick(0.f);TestEqual(TEXT("The close bat fixture immediately releases its contact strike"),ContactBat->GetCloseMeleePhase(),2);
    TestTrue(TEXT("An immediate close swipe starts a peel-away departure instead of piling bats on the player"),ContactBat->GetFormationSnapshot().Phase==ERogueEnemyFormationPhase::Departure);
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
        TestTrue(TEXT("Arriving beside the player immediately deals contact damage"),W.Hero->Health<Health);
        TestEqual(TEXT("The flying enemy starts directly on its close strike"),E->GetCloseMeleePhase(),2);
        const float After=W.Hero->Health;E->Tick(.1f);TestEqual(TEXT("Swipe recovery prevents a hit every frame"),W.Hero->Health,After);
        TestTrue(TEXT("The close swipe uses a real attack pose"),E->Sprite->GetAnimationState()==ERogueAnimationState::Attack);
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
    TestTrue(TEXT("The hound orbits and tightens before committing"),FVector::Dist2D(E->GetActorLocation(),Start)>60.f&&E->HoundOrbitAge>=ARogueEnemy::HoundOrbitDuration);
    TestTrue(TEXT("A lunge is preceded by a full ground warning"),E->GetHoundPhase()==ERogueHoundPhase::Telegraph&&E->TelegraphRemaining>.6f);
    TestEqual(TEXT("Orbiting and warning cause no remote damage"),W.Hero->Health,Health);
    const FVector Locked=E->TelegraphTarget;W.Hero->SetActorLocation(FVector(700,500,0));W.Advance(.25f);
    TestTrue(TEXT("The lunge does not track the player after commitment"),E->TelegraphTarget.Equals(Locked));
    W.Advance(.5f);TestTrue(TEXT("The hound releases the warned lunge"),E->GetHoundPhase()==ERogueHoundPhase::Lunge);
    W.Advance(.6f);TestTrue(TEXT("A missed lunge exposes a recovery opening"),E->GetHoundPhase()==ERogueHoundPhase::Recovery);
    const FVector Recovery=E->GetActorLocation();W.Advance(.2f);TestTrue(TEXT("Recovery is stationary rather than another chase attack"),E->GetActorLocation().Equals(Recovery));

    W.Clear();W.Hero->SetActorLocation(FVector::ZeroVector);
    auto* Earlier=W.Enemy(9,FVector(400,0,0));Earlier->AttackCountdown=0.f;Earlier->Tick(.05f);
    TestTrue(TEXT("A hunter within its actual lunge range starts engaging instead of waiting to reach 350 units"),Earlier->GetHoundPhase()==ERogueHoundPhase::Orbit);
    float WarningDelay=.05f;
    while(WarningDelay<2.2f&&Earlier->GetHoundPhase()!=ERogueHoundPhase::Telegraph)
    {Earlier->Tick(.05f);WarningDelay+=.05f;}
    TestTrue(TEXT("An available hunter gives its warning within two seconds of engagement"),Earlier->GetHoundPhase()==ERogueHoundPhase::Telegraph&&WarningDelay<=2.f);
    TestTrue(TEXT("Faster engagement preserves the full seven-tenths-second warning"),Earlier->TelegraphRemaining>=.69f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHeroContactSweepTest,"ProjectRogue.Encounters.HeroPassThroughSweepsRespectContactRules",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHeroContactSweepTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode||!W.Hero)return false;
    // Sweep tests now exercise a previously warned charge. Ordinary bodies are
    // harmless until their separate committed melee animation releases.
    auto* E=W.Enemy(3,FVector::ZeroVector);E->MoveSpeed=0.f;E->ChargeRemaining=1.f;
    const FVector From(-300,0,0),To(300,0,0);
    W.Hero->SetActorLocation(To);
    const float Before=W.Hero->Health;
    E->TryContactHeroAlongMovement(From,To);
    TestTrue(TEXT("Crossing an active charge registers even when both endpoints are outside contact"),W.Hero->Health<Before);
    TestTrue(TEXT("Contact does not block or move the player"),W.Hero->GetActorLocation().Equals(To));
    TestTrue(TEXT("Crossing uses the existing charge contact cooldown"),FMath::IsNearlyEqual(E->ContactCountdown,.8f));
    const float After=W.Hero->Health;
    auto* Second=W.Enemy(3,FVector::ZeroVector);Second->ChargeRemaining=1.f;
    Second->TryContactHeroAlongMovement(From,To);
    TestEqual(TEXT("Post-hit protection prevents a crowd from applying every overlapping hit at once"),W.Hero->Health,After);
    W.Hero->ResetForRun();const float ResetHealth=W.Hero->Health;
    E->TryContactHeroAlongMovement(From,To);
    TestEqual(TEXT("Enemy contact cooldown is enforced even after hero immunity is cleared"),W.Hero->Health,ResetHealth);

    E->ContactCountdown=0.f;
    E->TryContactHeroAlongMovement(From+FVector(0,100,0),To+FVector(0,100,0));
    TestEqual(TEXT("A nearby nonintersecting path is safe"),W.Hero->Health,ResetHealth);
    W.Hero->TryDodge();
    TestTrue(TEXT("The dodge fixture has active invulnerability"),W.Hero->HasDodgeInvulnerability());
    E->TryContactHeroAlongMovement(From,To);
    TestEqual(TEXT("A dodge can pass through an enemy without taking damage"),W.Hero->Health,ResetHealth);
    W.Hero->ResetForRun();E->ContactCountdown=0.f;
    W.Mode->Phase=ERoguePhase::Paused;E->TryContactHeroAlongMovement(From,To);
    TestEqual(TEXT("Paused movement checks cannot apply contact damage"),W.Hero->Health,ResetHealth);
    W.Mode->Phase=ERoguePhase::Playing;W.Mode->bVictoryPending=true;E->TryContactHeroAlongMovement(From,To);
    TestEqual(TEXT("Safe victory collection has no contact damage"),W.Hero->Health,ResetHealth);
    W.Mode->bVictoryPending=false;

    for(int32 Kind:{ARogueEnemy::ShieldSkeletonKind,ARogueEnemy::MinibossKind,9,4,5})
    {
        W.Clear();W.Hero->ResetForRun();auto* Protected=W.Enemy(Kind,FVector::ZeroVector);
        if(Kind==9)Protected->HoundPhase=ERogueHoundPhase::Orbit;
        if(Kind==4)Protected->EliteRecoveryRemaining=1.f;
        if(Kind==5)Protected->WardenRecoveryRemaining=1.f;
        const float ProtectedHealth=W.Hero->Health;
        Protected->TryContactHeroAlongMovement(From,To);
        TestEqual(TEXT("Special enemies retain their no-incidental-contact phases"),W.Hero->Health,ProtectedHealth);
        if(Kind==9)
        {
            Protected->HoundPhase=ERogueHoundPhase::Lunge;Protected->ChargeRemaining=.2f;
            Protected->TryContactHeroAlongMovement(From,To);
            TestTrue(TEXT("The same hound becomes dangerous during its committed lunge"),W.Hero->Health<ProtectedHealth);
        }
    }

    // Exercise the production hero loop without ticking the enemy: this used
    // to miss contact entirely when the player crossed between enemy updates.
    for(float FrameTime:{1.f/60.f,.1f,.25f})
    {
        W.Clear();W.Hero->ResetForRun();W.Hero->SetActorLocation(FVector(-100,0,0));
        W.Hero->SetMoveInput(FVector2D(1,0));
        auto* Stationary=W.Enemy(3,FVector::ZeroVector);Stationary->MoveSpeed=0.f;Stationary->ChargeRemaining=1.f;
        Stationary->Health=Stationary->MaxHealth=100000.f;
        const float StartHealth=W.Hero->Health;
        for(int32 Step=0;Step<120&&W.Hero->GetActorLocation().X<100.f;++Step)W.Hero->Tick(FrameTime);
        TestTrue(TEXT("Normal walking still passes completely through the enemy"),W.Hero->GetActorLocation().X>=100.f);
        TestTrue(TEXT("Real hero movement registers the active charge at normal, low and hitch frame rates"),W.Hero->Health<StartHealth);
    }

    // Movement integrates the first .1 seconds of a hitch. Its contact checks
    // must use that interval's immunity, not only the timers after the hitch.
    W.Clear();W.Hero->ResetForRun();W.Hero->SetActorLocation(FVector(-70,0,0));
    W.Hero->SetMoveInput(FVector2D(1,0));auto* HitchEnemy=W.Enemy(3,FVector::ZeroVector);HitchEnemy->ChargeRemaining=1.f;
    HitchEnemy->MoveSpeed=0.f;const float BeforeHitch=W.Hero->Health;
    W.Hero->TryDodge();W.Hero->Tick(.3f);
    TestTrue(TEXT("A hitch-frame dodge still physically crosses the enemy"),W.Hero->GetActorLocation().X>52.f);
    TestEqual(TEXT("The protected part of a hitch-frame dodge takes no contact damage"),W.Hero->Health,BeforeHitch);
    TestFalse(TEXT("The hitch does not extend dodge immunity beyond its actual duration"),W.Hero->HasDodgeInvulnerability());
    TestFalse(TEXT("No general immunity leaks into the next frame after the full hitch elapses"),W.Hero->IsInvulnerable());
    W.Hero->SetMoveInput(FVector2D(-1,0));W.Hero->Tick(.1f);
    TestTrue(TEXT("Walking back into the enemy after the expired dodge is dangerous"),W.Hero->Health<BeforeHitch);

    W.Clear();W.Hero->ResetForRun();W.Hero->SetActorLocation(FVector(1000,0,0));
    W.Hero->SetMoveInput(FVector2D(1,0));W.Hero->TryDodge();W.Hero->Tick(.25f);
    TestTrue(TEXT("The expiry fixture retains only the final dodge grace interval"),!W.Hero->IsDodging()&&W.Hero->HasDodgeInvulnerability());
    W.Hero->SetActorLocation(FVector::ZeroVector);
    // A small rear footprint is exited before the .02-second grace ends; the
    // forward footprint is entered .05 seconds into the same .1-second frame.
    auto* GraceEnemy=W.Enemy(3,FVector(-24,0,0));GraceEnemy->CollisionRadius=1.f;GraceEnemy->MoveSpeed=0.f;GraceEnemy->ChargeRemaining=1.f;
    auto* AfterGraceEnemy=W.Enemy(3,FVector(25.f+W.Hero->GetEffectiveMoveSpeed()*.05f,0,0));
    AfterGraceEnemy->CollisionRadius=1.f;AfterGraceEnemy->MoveSpeed=0.f;AfterGraceEnemy->ChargeRemaining=1.f;
    const float BeforeGraceFrame=W.Hero->Health;W.Hero->Tick(.1f);
    TestEqual(TEXT("The protected movement portion does not consume rear-enemy contact"),GraceEnemy->ContactCountdown,0.f);
    TestTrue(TEXT("The vulnerable portion after grace expiry registers contact within the same frame"),AfterGraceEnemy->ContactCountdown>0.f&&W.Hero->Health<BeforeGraceFrame);
    TestFalse(TEXT("Expired dodge grace stays expired after an ordinary contact hit"),W.Hero->HasDodgeInvulnerability());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldMeleeTest,"ProjectRogue.Encounters.ShieldMeleeWarnsRechecksContactAndRecovers",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldMeleeTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode)return false;
    auto* E=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector(0,-45,0));
    const float Health=W.Hero->Health;W.Advance(.05f);
    TestTrue(TEXT("Touching a skeleton immediately deals one shield melee hit"),W.Hero->Health<Health&&E->GetCloseMeleePhase()==2);
    bool Warning=false;for(TActorIterator<ARogueWarningSigil> It(W.World);It;++It)
        Warning|=!It->IsActorBeingDestroyed()&&It->GetCaster()==E;
    TestTrue(TEXT("Immediate shield contact has no anticipation timer or ground warning"),E->TelegraphRemaining==0.f&&!Warning);
    const float After=W.Hero->Health;W.Advance(.2f);
    TestEqual(TEXT("Shield recovery cannot repeat damage each frame"),W.Hero->Health,After);
    TestTrue(TEXT("The shield retains its planted follow-through"),E->ShieldMeleeRecoveryRemaining>.5f);
    const FVector Recovery=E->GetActorLocation();W.Hero->SetActorLocation(FVector(300,0,0));W.Advance(.2f);
    TestTrue(TEXT("Shield follow-through does not slide toward an escaped target"),E->GetActorLocation().Equals(Recovery));
    E->TakeHit(E->Shield*2.f,false);W.Hero->ResetForRun();W.Hero->Stats.MaxHealth=W.Hero->Health=10000.f;
    W.Hero->SetActorLocation(E->GetActorLocation()+FVector(0,45,0));const float BeforeStagger=W.Hero->Health;
    W.Advance(.3f);TestTrue(TEXT("A broken shield still staggers and cannot strike during its break response"),E->ShieldBreakStaggerRemaining>.5f&&W.Hero->Health==BeforeStagger);
    E->Initialize(ARogueEnemy::ShieldSkeletonKind,1.f);
    E->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,E->GetActorLocation()-FVector(800,0,0),FVector::ForwardVector,0,12,800.f);
    W.Hero->SetActorLocation(E->GetActorLocation()+FVector(0,45,0));const float BeforeRing=W.Hero->Health;
    W.Advance(.05f);bool RingWarning=false;
    for(TActorIterator<ARogueWarningSigil> It(W.World);It;++It)
        RingWarning|=!It->IsActorBeingDestroyed()&&(It->GetCaster()==E||(It->GetShape()==ERogueWarningShape::Ring&&!It->GetCaster()));
    TestTrue(TEXT("An intact formation shield keeps collision and immediate contact without ground indicators"),
        E->BlocksPlayerMovement()&&E->TelegraphRemaining==0.f&&!RingWarning&&W.Hero->Health<BeforeRing);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldBlockingTest,"ProjectRogue.Encounters.ShieldCollisionWalkingDodgeBlinkAndSealedRings",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldBlockingTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode||!W.Hero)return false;
    const FVector Start(-100,0,0),End(100,0,0);
    for(int32 Kind=0;Kind<=ARogueEnemy::WhirlBatKind;++Kind)
    {
        W.Clear();auto* E=W.Enemy(Kind,FVector::ZeroVector);
        const FVector Result=RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Start,End,24.f,false);
        if(Kind==ARogueEnemy::ShieldSkeletonKind)
        {
            TestTrue(TEXT("Only a living intact large shield blocks the full swept segment"),Result.X<-53.f&&Result.X>-56.f);
            E->TakeHit(E->Shield+1.f,false);
            TestTrue(TEXT("Breaking the shield opens its collision immediately while its body lives"),!E->bDead&&RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Start,End).Equals(End,.01f));
            E->Initialize(Kind,1.f);E->bDead=true;
            TestTrue(TEXT("A dead shield owner cannot leave an invisible collider"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Start,End).Equals(End,.01f));
            E->Destroy();
        }
        else TestTrue(TEXT("Every other enemy kind retains pass-through movement"),Result.Equals(End,.01f));
    }
    W.Clear();auto* Shield=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector::ZeroVector);
    const FVector Sliding=RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,FVector(-75,0,0),FVector(30,95,0));
    TestTrue(TEXT("Diagonal input slides along a shield instead of sticking"),Sliding.Y>65.f&&Sliding.Size2D()>=54.f);
    const FVector Overlap(-30,0,0),Outside(-90,0,0);
    TestTrue(TEXT("An existing overlap can always move outward without a forced teleport"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Overlap,Outside).Equals(Outside,.01f));
    W.Hero->SetActorLocation(FVector::ZeroVector);
    TestTrue(TEXT("A moving shield stops before pushing into the player"),Shield->ResolveEnemyMovement(FVector(80,0,0),FVector(-80,0,0)).X>=54.f);

    // A champion's surviving escort is a physical shield even though it is not
    // part of a ring. Exercise both movement directions with the actual actors.
    {
        const auto SmallRing=[&]()
        {
            TArray<ARogueEnemy*> Members;
            for(int32 Slot=0;Slot<8;++Slot)
            {
                const float Angle=Slot*2.f*PI/8.f;
                // Stay above the analytic fixture's 300-unit stopping radius.
                auto* E=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*400.f);
                E->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,FVector::ZeroVector,FVector::ForwardVector,Slot,8,400.f,1.f,0.f,9101);
                Members.Add(E);
            }
            return Members;
        };
        W.Clear();W.Hero->SetActorLocation(FVector(10000,0,0));
        auto Members=SmallRing();auto* Escort=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector(337.7,0,0));
        Escort->ConfigureFormation(ERogueEnemyFormationRole::ShieldWall,Escort->GetActorLocation(),FVector::ForwardVector,0,1,0.f,1.f,0.f,9102);
        TArray<FVector> Before;for(auto* E:Members)Before.Add(E->GetActorLocation());
        const FVector EscortStart=Escort->GetActorLocation();
        W.Mode->RunTime+=.1f;Members[0]->Tick(.1f);
        bool AllHeld=true;for(int32 I=0;I<Members.Num();++I)AllHeld&=Members[I]->GetActorLocation().Equals(Before[I],.001f);
        TestTrue(TEXT("An intact escort pauses every ring slot atomically before the bodies overlap"),
            Escort->BlocksPlayerMovement()&&!Escort->IsIntactShieldRingMember()&&AllHeld&&
            FVector::Dist2D(Members[0]->GetActorLocation(),EscortStart)>=62.f);
        TestTrue(TEXT("Ring contact never relocates the blocking escort"),Escort->GetActorLocation().Equals(EscortStart,.001f));
        Escort->TakeHit(Escort->Shield+1.f,false);
        W.Mode->RunTime+=.1f;Members[0]->Tick(.1f);
        TestTrue(TEXT("Breaking that escort's shield releases contraction while the same body remains alive"),
            !Escort->bDead&&!Escort->BlocksPlayerMovement()&&Members[0]->GetActorLocation().X<Before[0].X-.5f&&Escort->GetActorLocation().Equals(EscortStart,.001f));

        W.Clear();W.Hero->SetActorLocation(FVector::ZeroVector);Members=SmallRing();
        Escort=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector(530,0,0));Escort->MoveSpeed=1000.f;
        const FVector RingStart=Members[0]->GetActorLocation();
        for(int32 Step=0;Step<4;++Step){W.Mode->RunTime+=.1f;Escort->Tick(.1f);}
        TestTrue(TEXT("A pursuing non-ring shield cannot walk through a stationary intact ring"),
            Escort->GetActorLocation().X<530.f&&Escort->GetActorLocation().X>=RingStart.X+61.9f&&Members[0]->GetActorLocation().Equals(RingStart,.001f));
        TestTrue(TEXT("A long escort sweep cannot tunnel through the same ring shield"),
            Escort->ResolveEnemyMovement(FVector(530,0,0),FVector(300,0,0)).X>=RingStart.X+61.9f);
        Escort->SetActorLocation(FVector(430,0,0));Escort->MoveSpeed=120.f;W.Hero->SetActorLocation(FVector(10000,0,0));
        const FVector OverlappingStart=Escort->GetActorLocation();W.Mode->RunTime+=.1f;Escort->Tick(.1f);
        TestTrue(TEXT("An already overlapping escort can walk outward without a forced relocation"),
            Escort->GetActorLocation().X>OverlappingStart.X&&FVector::Dist2D(Escort->GetActorLocation(),OverlappingStart)<=12.01f&&
            Members[0]->GetActorLocation().Equals(RingStart,.001f));
        TestTrue(TEXT("An overlapping escort cannot move farther into the ring body"),
            Escort->ResolveEnemyMovement(FVector(430,0,0),FVector(390,0,0)).Equals(FVector(430,0,0),.01f));
        Escort->Destroy();W.Mode->Enemies.Remove(Escort);
        auto* Ordinary=W.Enemy(0,FVector(500,0,0));Ordinary->MoveSpeed=1500.f;W.Hero->SetActorLocation(FVector::ZeroVector);
        W.Mode->RunTime+=.1f;Ordinary->Tick(.1f);
        TestTrue(TEXT("Ordinary nonblocking enemies retain their existing pass-through movement across a ring"),
            !Ordinary->BlocksPlayerMovement()&&Ordinary->GetActorLocation().X<RingStart.X-20.f&&Members[0]->GetActorLocation().Equals(RingStart,.001f));
    }

    for(float FrameTime:{1.f/60.f,.1f,.3f})for(int32 Travel=0;Travel<3;++Travel)
    {
        W.Clear();W.Hero->ResetForRun();W.Hero->SetActorLocation(FVector(-90,0,0));W.Hero->SetMoveInput(FVector2D(1,0));
        W.Hero->bBlinkDodge=Travel==2;
        Shield=W.Enemy(ARogueEnemy::ShieldSkeletonKind,FVector::ZeroVector);Shield->MoveSpeed=0.f;
        if(Travel>0)W.Hero->TryDodge();
        // Dodge deliberately rearms the basic attack. Suppress it afterward so
        // the long hitch fixture cannot randomly break its own wall with crits.
        W.Hero->AttackCountdown=10000.f;
        const float InitialShield=Shield->Shield;
        const FString Case=FString::Printf(TEXT("character=%s movement=%s dt=%.6f"),
            *W.Mode->Progression->GetActiveCharacterId().ToString(),Travel==0?TEXT("walk"):Travel==1?TEXT("dodge"):TEXT("blink"),FrameTime);
        for(int32 Step=0;Step<30;++Step)W.Hero->Tick(FrameTime);
        TestEqual(*FString::Printf(TEXT("The movement-only fixture retains its intact shield [%s]"),*Case),Shield->Shield,InitialShield);
        TestTrue(*FString::Printf(TEXT("Production movement cannot cross an intact shield [%s position=%s shield=%.2f]"),
            *Case,*W.Hero->GetActorLocation().ToString(),Shield->Shield),W.Hero->GetActorLocation().X<=-54.f&&W.Hero->GetActorLocation().X>-90.f);
        Shield->TakeHit(Shield->Shield+1.f,false);
        for(int32 Step=0;Step<120&&W.Hero->GetActorLocation().X<90.f;++Step)W.Hero->Tick(FrameTime);
        TestTrue(*FString::Printf(TEXT("The same movement passes the broken shield while its body lives [%s position=%s]"),
            *Case,*W.Hero->GetActorLocation().ToString()),W.Hero->GetActorLocation().X>=90.f&&!Shield->bDead);
    }

    W.Clear();W.Hero->ResetForRun();W.Hero->SetActorLocation(FVector::ZeroVector);W.Mode->MaximumEnemies=360;
    const int32 Count=RogueEnemyFormations::RingMemberCount(1500.f);
    TestEqual(TEXT("The analytic single-circle collision fixture configures every requested shield"),W.AnalyticSingleRing(1500.f),Count);
    auto Ring=W.Live();if(Ring.Num()!=Count)return false;
    const float Initial=Ring[0]->GetFormationSnapshot().Radius;
    bool AllArrivalPathsBlocked=true;
    for(int32 Sample=0;Sample<Count*2;++Sample)
    {
        const float Angle=FMath::Atan2(Ring[0]->GetActorLocation().Y,Ring[0]->GetActorLocation().X)+Sample*PI/Count;
        const FVector Destination=FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(Initial+200.f);
        AllArrivalPathsBlocked&=RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,FVector::ZeroVector,Destination,24.f,false).Size2D()<Initial;
    }
    TestTrue(TEXT("Every shield and every between-shield arrival direction blocks a full dash/blink sweep"),AllArrivalPathsBlocked);
    W.Advance(3.f);
    const FVector BeforeBlock=Ring[0]->GetActorLocation();const FVector Outward=BeforeBlock.GetSafeNormal2D();
    W.Hero->SetActorLocation(BeforeBlock-Outward*54.1f);W.Advance(.1f);
    const float HeldRadius=Ring[0]->GetFormationSnapshot().Radius;
    bool WholeRingHeld=true;for(auto* E:Ring)WholeRingHeld&=FMath::IsNearlyEqual(E->GetFormationSnapshot().Radius,HeldRadius,.001f);
    TestTrue(TEXT("A player at the inner shield edge stops the complete contraction without overlap or drifting slots"),WholeRingHeld&&Ring[0]->GetActorLocation().Equals(BeforeBlock,.01f)&&FVector::Dist2D(BeforeBlock,W.Hero->GetActorLocation())>=54.f);
    W.Hero->SetActorLocation(FVector::ZeroVector);
    for(auto* E:Ring){E->CancelSpecialAttack();E->ShieldMeleeRecoveryRemaining=0.f;E->AttackCountdown=1000.f;}
    auto* Terrain=W.World->SpawnActor<ARogueArena>();Terrain->ClearGeometry();Terrain->bSanctuary=false;
    Terrain->DecorationSeed=0;
    while(RogueWaterTerrain::HasRiver(-1,Terrain->DecorationSeed)||RogueWaterTerrain::HasRiver(0,Terrain->DecorationSeed)||RogueWaterTerrain::HasRiver(1,Terrain->DecorationSeed))++Terrain->DecorationSeed;
    auto& ObstacleChunk=Terrain->Chunks.FindOrAdd(Terrain->GetLogicalChunk(BeforeBlock));
    ObstacleChunk.Blockers.Add({FVector2D(BeforeBlock-Outward*50.2f),20.f,true});
    W.Advance(.1f);bool TerrainHoldsAll=true;
    for(auto* E:Ring)TerrainHoldsAll&=FMath::IsNearlyEqual(E->GetFormationSnapshot().Radius,HeldRadius,.001f)&&ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,Terrain);
    TestTrue(TEXT("A terrain obstruction pauses the whole continuous ring instead of dropping or rerouting a slot"),TerrainHoldsAll);
    Terrain->Destroy();
    // Simulate an aged intact group without spending 120 seconds in the fixture.
    for(auto* E:Ring)E->Formation.Age=120.f;
    W.Advance(.1f);bool StillSealed=true;
    for(auto* E:Ring)StillSealed&=E->IsIntactShieldRingMember()&&E->GetFormationSnapshot().Phase==ERogueEnemyFormationPhase::Active;
    TestTrue(TEXT("An intact enclosure never expires into a free exit"),StillSealed);
    auto* Broken=Ring[0];const FVector GapDirection=Broken->GetActorLocation().GetSafeNormal2D();
    Broken->TakeHit(Broken->Shield+1.f,false);
    const FVector ThroughGap=GapDirection*(Initial+200.f);
    TestTrue(TEXT("Breaking one actual shield makes a traversable gap immediately"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,FVector::ZeroVector,ThroughGap,24.f,false).Equals(ThroughGap,.01f));
    W.Advance(.1f);int32 Survivors=0;for(auto* E:Ring)Survivors+=E->IsIntactShieldRingMember();
    TestEqual(TEXT("The other slots persist and do not renumber or refill the opening"),Survivors,Count-1);
    const int32 Kills=W.Mode->Kills;W.Hero->SetActorLocation(ThroughGap.GetSafeNormal2D()*6000.f);W.Advance(.1f);
    bool Released=true;for(auto* E:Ring)Released&=!E->HasActiveFormation()&&!E->bDead;
    TestTrue(TEXT("After a real breach and distant offscreen escape, surviving identities resume pursuit without kill rewards"),Released&&W.Mode->Kills==Kills);

    // Use the actual production column art and collision specification. A rank
    // can flank scenery only when the real player cannot cross that wider link.
    W.Clear();auto* ColumnArena=W.World->SpawnActor<ARogueArena>();ColumnArena->SetActorTickEnabled(false);
    ColumnArena->ClearGeometry();ColumnArena->bSanctuary=false;ColumnArena->DecorationSeed=0;
    while(RogueWaterTerrain::HasRiver(-1,ColumnArena->DecorationSeed)||RogueWaterTerrain::HasRiver(0,ColumnArena->DecorationSeed)||RogueWaterTerrain::HasRiver(1,ColumnArena->DecorationSeed))++ColumnArena->DecorationSeed;
    RogueEnvironmentLayout::FProp Column;bool FoundColumn=false;
    for(int32 Seed=0;Seed<128&&!FoundColumn;++Seed)
        for(const auto& Prop:RogueEnvironmentLayout::Generate(FIntPoint::ZeroValue,Seed,{}).Props)
            if(Prop.Kind==TEXT("Column")){Column=Prop;FoundColumn=true;break;}
    if(!TestTrue(TEXT("The terrain-link fixture finds a real production column specification"),FoundColumn))return false;
    const FVector Left(-70,0,0),Right(70,0,0);
    auto* LeftShield=W.Enemy(ARogueEnemy::ShieldSkeletonKind,Left);auto* RightShield=W.Enemy(ARogueEnemy::ShieldSkeletonKind,Right);
    TestTrue(TEXT("Close shoulder spacing remains valid on clear ground"),RogueEnemyFormations::IsRingLinkSealed(ColumnArena,Left,Left+FVector(84,0,0),30.f));
    TestTrue(TEXT("Motion can flex to a forty-unit body gap that remains narrower than the player"),RogueEnemyFormations::IsRingLinkSealed(ColumnArena,Left,Left+FVector(100,0,0),30.f));
    TestFalse(TEXT("Clear ground cannot exceed the bounded closed motion gap"),RogueEnemyFormations::IsRingLinkSealed(ColumnArena,Left,Left+FVector(101,0,0),30.f));
    TestFalse(TEXT("The wide column-sized link is rejected before its terrain exists"),RogueRingValidation::ClosedLink(ColumnArena,Left,Right,30.f));
    const auto CrossLink=[&](float X)
    {
        const FVector From(X,-160,0),To(X,160,0);
        const FVector Ground=ARogueArena::ResolveMovement(From,To,24.f,ColumnArena);
        return RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,From,Ground,24.f,false).Equals(To,.01f);
    };
    TestTrue(TEXT("The real player could cross the unsealed wide link"),CrossLink(0.f));
    TestNotNull(TEXT("The fixture renders the actual column rather than a fabricated wall"),ColumnArena->Prop(Column.Kind,FVector::ZeroVector,Column.Size.X,Column.Size.Y));
    auto& ColumnChunk=ColumnArena->Chunks.FindOrAdd(ColumnArena->GetLogicalChunk(FVector::ZeroVector));
    ColumnChunk.Blockers.Add({FVector2D::ZeroVector,Column.BlockerRadius,RogueEnemyFormations::BlocksFlight(Column.Kind)});
    TestTrue(TEXT("Flanking shield bodies remain separate and clear of the actual column"),
        ARogueArena::IsPositionClear(Left,LeftShield->CollisionRadius+3.f,ColumnArena)&&
        ARogueArena::IsPositionClear(Right,RightShield->CollisionRadius+3.f,ColumnArena)&&
        FVector::Dist2D(Left,Right)>LeftShield->CollisionRadius+RightShield->CollisionRadius);
    TestTrue(TEXT("The column permits a wider link only when it seals the full player crossing"),RogueRingValidation::ClosedLink(ColumnArena,Left,Right,30.f));
    bool CrossingsBlocked=true;for(int32 X=-70;X<=70;X+=2)CrossingsBlocked&=!CrossLink(float(X));
    TestTrue(TEXT("Actual terrain plus physical shields block every sampled crossing across the wider column link"),CrossingsBlocked);
    TestFalse(TEXT("Terrain cannot permit an unbounded gap"),RogueEnemyFormations::IsRingLinkSealed(ColumnArena,FVector(-86,0,0),FVector(86,0,0),30.f));
    ColumnChunk.Blockers.Reset();
    TestTrue(TEXT("Removing the actual column collision restores passage and invalidates the wide formation link"),
        CrossLink(0.f)&&!RogueRingValidation::ClosedLink(ColumnArena,Left,Right,30.f));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldTerrainAvailabilityTest,"ProjectRogue.Encounters.CompleteShieldRingAvailableOnStreamedTerrain",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldTerrainAvailabilityTest::RunTest(const FString&)
{
    RogueFormationTests::FWorld W;if(!W.Mode||!W.Hero)return false;
    W.Clear();W.Mode->RunSeed=170218;W.Mode->MaximumEnemies=360;W.Hero->SetActorLocation(FVector::ZeroVector);
    auto* Terrain=W.World->SpawnActor<ARogueArena>();Terrain->SetActorTickEnabled(false);Terrain->SetSanctuary(false);
    const int32 Expected=RogueEnemyFormations::RingReservationCount(1500.f);
    int32 Attempts=0,Spawned=0;FVector Position=FVector::ZeroVector;
    // Follow the generated road with production ground collision and streaming.
    // Only reachable positions are tested; no cleared terrain or teleported ring slots.
    const FVector Goals[]={FVector(3072,0,0),FVector::ZeroVector,FVector(-3072,0,0),FVector::ZeroVector,
        FVector(0,3072,0),FVector::ZeroVector,FVector(0,-3072,0),FVector::ZeroVector};
    for(const FVector Goal:Goals)
    {
        if(Spawned>0)break;
        for(int32 Step=0;Step<768&&Spawned==0;++Step)
        {
            if(Step%16==0)
            {
                ++Attempts;Terrain->RefreshStreaming(Position,true);
                Spawned=RogueRingValidation::FinishPending(W.Mode,[&]{return W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing);});
                if(Spawned>0)break;
                TestEqual(TEXT("A failed real-terrain ring attempt leaves no partial actors"),W.Mode->Enemies.Num(),0);
            }
            const FVector Aim=ARogueArena::FindGroundSteeringTarget(Position,Goal,24.f,Terrain);
            const FVector Next=ARogueArena::ResolveMovement(Position,Position+(Aim-Position).GetSafeNormal2D()*16.f,24.f,Terrain);
            if(Next.Equals(Position,.01f)||FVector::Dist2D(Position,Goal)<20.f)break;
            Position=Next;W.Hero->SetActorLocation(Position);Terrain->RefreshStreaming(Position,false);
        }
    }
    AddInfo(FString::Printf(TEXT("Complete ring placed %d of %d members after %d reachable production-terrain attempts, at %.1f, %.1f."),Spawned,Expected,Attempts,Position.X,Position.Y));
    TestTrue(TEXT("Both complete circular bands fit the reserved production budget"),Spawned>0&&Spawned<=Expected&&Spawned<=360);
    if(Spawned<=0)return false;
    const auto Path=W.Mode->Enemies[0]->GetFormationSnapshot().TerrainPath;
    bool AllValid=Path.IsValid()&&Path->RingStarts.Num()==2&&Path->RingCounts.Num()==2&&Path->RingStarts[0]==0&&
        Path->RingCounts[0]>=3&&Path->RingCounts[1]>=3&&Path->RingStarts[1]==Path->RingCounts[0]&&Path->RingCounts[0]+Path->RingCounts[1]==Spawned;
    for(ARogueEnemy* E:W.Mode->Enemies)
        AllValid&=E->IsIntactShieldRingMember()&&E->BlocksPlayerMovement()&&E->GetFormationSnapshot().MemberCount==Spawned&&
            ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,Terrain)&&
            RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-Position,1500.f);
    TestTrue(TEXT("Every production member starts physical on clear ground, with its complete sprite outside the view"),AllValid);
    return true;
}
#endif
