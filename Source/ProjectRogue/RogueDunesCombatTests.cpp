#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
struct FDunesCombatWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    FDunesCombatWorld()
    {
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Arena->SetSanctuary(true);Mode->Phase=ERoguePhase::Playing;Hero->Stats.MaxHealth=Hero->Health=100000.f;
        Hero->SetActorLocation(FVector(230,0,0));
    }
    ~FDunesCombatWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    ARogueEnemy* Enemy(int32 Kind)
    {auto* E=World->SpawnActor<ARogueEnemy>(FVector::ZeroVector,FRotator::ZeroRotator);E->Initialize(Kind,1.f);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesCombatTest,"ProjectRogue.AshenDunes.RosterAndTalosPhases",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesCombatTest::RunTest(const FString& Parameters)
{
    FDunesCombatWorld W;
    for(int32 Kind=ARogueEnemy::DuneHopliteKind;Kind<=ARogueEnemy::TalosKind;++Kind)
    {
        auto* E=W.Enemy(Kind);TestEqual(TEXT("Append-only desert kind survives initialization"),E->Kind,Kind);
        E->DunesRecoveryRemaining=0.f;E->BeginDunesWarning();
        if(!TestTrue(TEXT("Each new enemy commits a full visible warning"),E->TelegraphRemaining>=.85f&&E->AttackWarnings.Num()>0&&E->HasCommittedAttack()))return false;
        TestFalse(TEXT("Pattern enemies never deal invisible body-contact damage"),E->CanDealBodyContact());
        TestFalse(TEXT("Committed attacks cannot be recycled near the player"),E->CanRelocateForPursuit());
        const auto Before=E->DunesFootprints;const FVector Aim=E->DunesAim;
        W.Hero->SetActorLocation(FVector(230,180,0));E->Tick(.1f);
        TestTrue(TEXT("Captured attacks do not track a dodge"),E->DunesAim.Equals(Aim)&&E->DunesFootprints[0].A.Equals(Before[0].A));
        const float Remaining=E->TelegraphRemaining;W.Mode->Phase=ERoguePhase::Paused;E->Tick(5.f);
        TestEqual(TEXT("Pause preserves the warning clock"),E->TelegraphRemaining,Remaining);W.Mode->Phase=ERoguePhase::Playing;
        const FVector ShapePoint=Before[0].Shape==2?Before[0].A+Before[0].B*80.f:Before[0].Shape==1?(Before[0].A+Before[0].B)*.5f:Before[0].A;
        // This fixture offsets one actor, not the sanctuary's fixed +/-590
        // bounds. Cone combat containment also asks the live terrain for cover;
        // test its captured cone geometry independently of that unmoved room.
        const bool BeforeRebaseHit=Before[0].Shape==2?
            ARogueEnemy::PointInCone(Before[0].A,Before[0].B,ShapePoint,Before[0].Radius,Before[0].HalfAngle):E->DunesContainsPoint(ShapePoint);
        E->UpdateDunesArt(0.f);
        if(E->DunesArt)TestTrue(TEXT("Dunes body sorting uses the shared actor layer and a finite foot offset"),
            E->DunesArt->TranslucencySortPriority==0&&FMath::IsFinite(E->DunesArt->TranslucencySortDistanceOffset));
        const FVector Shift(30000,-16000,0);E->ApplyWorldOffset(Shift,true);E->UpdateDunesArt(0.f);
        if(E->DunesArt)TestTrue(TEXT("Large world offsets cannot put Dunes bodies beneath ground or shadows"),
            E->DunesArt->TranslucencySortPriority==0&&FMath::IsFinite(E->DunesArt->TranslucencySortDistanceOffset));
        const auto& Shifted=E->DunesFootprints[0];
        const bool AfterRebaseHit=Shifted.Shape==2?
            ARogueEnemy::PointInCone(Shifted.A,Shifted.B,ShapePoint+Shift,Shifted.Radius,Shifted.HalfAngle):E->DunesContainsPoint(ShapePoint+Shift);
        TestEqual(*FString::Printf(TEXT("Enemy offset preserves captured footprint geometry for kind %d"),Kind),AfterRebaseHit,BeforeRebaseHit);
        if(Shifted.Shape==2)TestFalse(TEXT("Cone still respects the unmoved sanctuary bounds"),E->DunesContainsPoint(ShapePoint+Shift));
        TestTrue(TEXT("Rebasing moves captured footprints without changing direction"),E->DunesFootprints[0].A.Equals(Before[0].A+Shift)&&E->DunesAim.Equals(Aim));E->ApplyWorldOffset(-Shift,true);
        E->Tick(2.f);TestTrue(TEXT("Warning releases into a distinct active interval"),E->DunesActiveRemaining>0.f);
        E->CancelSpecialAttack();TestFalse(TEXT("Cancel removes committed danger"),E->HasCommittedAttack());
        TestEqual(TEXT("Cancel removes all tracked warnings"),E->AttackWarnings.Num(),0);TestEqual(TEXT("Cancel removes owned projectile references"),E->DunesProjectiles.Num(),0);
        E->Destroy();W.Hero->SetActorLocation(FVector(230,0,0));
    }
    auto* Talos=W.Enemy(ARogueEnemy::TalosKind);Talos->DunesRecoveryRemaining=0.f;
    for(int32 Phase=1;Phase<=3;++Phase)
    {
        Talos->Health=Talos->MaxHealth*(Phase==1?1.f:Phase==2?.6f:.3f);
        TSet<int32> Attacks;
        for(int32 Pattern=0;Pattern<4;++Pattern)
        {
            Talos->CancelSpecialAttack();Talos->DunesPattern=Pattern;Talos->BeginDunesWarning();Attacks.Add(Talos->DunesAttack);
            TestEqual(TEXT("Health thresholds advance the boss phase"),Talos->GetDunesPhase(),Phase);
            const int32 Steps=Talos->DunesStepCount;
            for(int32 I=0;I<Steps;++I)
            {
                TestTrue(TEXT("Each combination step retains a full warning"),Talos->TelegraphRemaining>=1.19f);
                Talos->Tick(2.f);Talos->Tick(.4f);
            }
            TestTrue(TEXT("Every completed pattern exposes the core"),Talos->IsDunesCoreExposed()&&Talos->DunesRecoveryRemaining>=2.5f);
        }
        TestTrue(TEXT("Each phase includes multiple distinct attacks"),Attacks.Num()>=2);
    }
    const float Before=Talos->Health;Talos->TakeHit(10.f,false);
    TestTrue(TEXT("Exposed core increases actual damage by thirty percent"),FMath::IsNearlyEqual(Before-Talos->Health,13.f,.01f));
    Talos->CancelSpecialAttack();TestFalse(TEXT("Cancel ends core vulnerability"),Talos->IsDunesCoreExposed());
    auto* BurstBoss=W.Enemy(ARogueEnemy::TalosKind);BurstBoss->DunesRecoveryRemaining=0;
    BurstBoss->ApplyDamageToPools(BurstBoss->MaxHealth*100.f,TEXT("Test.Burst"));
    TestTrue(TEXT("Opening burst cannot skip the first phase"),FMath::IsNearlyEqual(BurstBoss->Health,BurstBoss->MaxHealth*.66f,.01f));
    BurstBoss->BeginDunesWarning();TestEqual(TEXT("Reaching a damage floor still requires its phase pattern"),BurstBoss->DunesPhase,1);
    BurstBoss->CancelSpecialAttack();TestFalse(TEXT("Cancelling does not satisfy phase coverage"),BurstBoss->bDunesPhasePatternComplete);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesWarningsTest,"ProjectRogue.AshenDunes.WarningGeometryAndSafeLanes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesWarningsTest::RunTest(const FString& Parameters)
{
    FDunesCombatWorld W;auto* Talos=W.Enemy(ARogueEnemy::TalosKind);
    Talos->Health=Talos->MaxHealth*.3f;Talos->DunesPhase=3;Talos->DunesPattern=0;Talos->BeginDunesWarning();
    TestEqual(TEXT("Final phase introduces expanding furnace rings"),Talos->DunesAttack,3);
    for(int32 Step=0;Step<3;++Step)
    {
        const float Radius=210.f+Step*140.f;
        TestFalse(TEXT("Ring keeps its forward opening safe"),Talos->DunesContainsPoint(Talos->DunesOrigin+Talos->DunesAim*Radius));
        TestFalse(TEXT("Ring keeps its opposite opening safe"),Talos->DunesContainsPoint(Talos->DunesOrigin-Talos->DunesAim*Radius));
        TestFalse(TEXT("Ring center remains safe without a dodge"),Talos->DunesContainsPoint(Talos->DunesOrigin));
        for(int32 X=-600;X<=600;X+=31)for(int32 Y=-600;Y<=600;Y+=31)
        {
            const FVector P(X,Y,0);bool Warned=false;
            for(auto& Ref:Talos->AttackWarnings)if(auto* Sigil=Cast<ARogueWarningSigil>(Ref.Get()))Warned|=Sigil->ContainsPoint(P);
            if(Warned!=Talos->DunesContainsPoint(P)){AddError(TEXT("Ring warning and damage footprint disagree"));return false;}
        }
        Talos->Tick(2.f);Talos->Tick(.4f);
    }
    Talos->CancelSpecialAttack();Talos->DunesPattern=1;Talos->BeginDunesWarning();
    TestEqual(TEXT("Falling columns have three separate warned lanes"),Talos->DunesFootprints.Num(),3);
    if(Talos->DunesFootprints.Num()==3)
    {
        const FVector Gap=(Talos->DunesFootprints[0].A+Talos->DunesFootprints[0].B+Talos->DunesFootprints[1].A+Talos->DunesFootprints[1].B)*.25f;
        TestFalse(TEXT("Column lanes leave a walkable gap"),Talos->DunesContainsPoint(Gap));
    }
    // Full warning allocation is required. Saturation cancels rather than
    // releasing an invisible or incompletely marked attack.
    Talos->CancelSpecialAttack();TArray<ARogueWarningSigil*> Fill;
    for(int32 I=0;I<127;++I)if(auto* Sigil=ARogueWarningSigil::Spawn(W.World,FVector(3000+I*3,0,0),10,10,FLinearColor::Red))Fill.Add(Sigil);
    Talos->DunesPattern=0;Talos->BeginDunesWarning();
    TestFalse(TEXT("Warning saturation cannot produce an unmarked ring"),Talos->HasCommittedAttack());
    for(auto* Sigil:Fill)Sigil->Destroy();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesBoltTest,"ProjectRogue.AshenDunes.CurvedVolleyPreviewAndLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesBoltTest::RunTest(const FString& Parameters)
{
    FDunesCombatWorld W;auto* Lamia=W.Enemy(ARogueEnemy::EmberLamiaKind);Lamia->BeginDunesWarning();
    TestEqual(TEXT("Ordinary Lamia still fires three distinct curved paths"),Lamia->DunesShotDirections.Num(),3);
    TestTrue(TEXT("Cover may shorten previews without adding flight segments"),Lamia->DunesFootprints.Num()>0&&Lamia->DunesFootprints.Num()<=3*ARogueDunesBolt::Segments);
    int32 FootprintIndex=0,VisibleRibbons=0,ClippedRibbons=0;
    for(int32 Shot=0;Shot<Lamia->DunesShotDirections.Num();++Shot)
    {
        const FVector Direction=Lamia->DunesShotDirections[Shot],Start=Lamia->GetActorLocation()+Direction*(Lamia->CollisionRadius+18.f);
        const float Bend=(Shot%2?1.f:-1.f)*85.f;
        for(int32 Segment=0;Segment<ARogueDunesBolt::Segments;++Segment)
        {
            if(!Lamia->DunesFootprints.IsValidIndex(FootprintIndex)){AddError(TEXT("A captured volley is missing its complete pre-cover preview"));return false;}
            const auto& Preview=Lamia->DunesFootprints[FootprintIndex];
            auto* Warning=Cast<ARogueWarningSigil>(Lamia->AttackWarnings[FootprintIndex++].Get());
            const FVector A=ARogueDunesBolt::CurvePoint(Start,Direction,Bend,Segment*ARogueDunesBolt::Duration/ARogueDunesBolt::Segments);
            const FVector B=ARogueDunesBolt::CurvePoint(Start,Direction,Bend,(Segment+1)*ARogueDunesBolt::Duration/ARogueDunesBolt::Segments);
            TestTrue(TEXT("Captured preview retains the projectile's committed polyline start"),Preview.A.Equals(A,.01f));
            TestTrue(TEXT("Cover can only shorten the original segment, never bend it"),FMath::ClosestPointOnSegment(Preview.B,A,B).Equals(Preview.B,.01f));
            TestEqual(TEXT("Projectile preview includes the player's real collision allowance"),Preview.Radius,ARogueDunesBolt::Radius+24.f);
            TestEqual(TEXT("Projectile previews use swept-circle geometry"),int32(Preview.Shape),3);
            TestNotNull(TEXT("Each footprint retains its native warning for AI and lifecycle"),Warning);
            if(Warning)
            {
                VisibleRibbons+=Warning->Art->IsVisible()?1:0;
                TestEqual(TEXT("Exactly the first segment owns a continuous ribbon"),Warning->IsDunesVisualLeader(),Segment==0);
                const FVector Along=(B-A).GetSafeNormal2D(),Across(-Along.Y,Along.X,0);
                bool Matches=true;
                for(int32 X=-45;X<=170;X+=13)for(int32 Y=-45;Y<=45;Y+=11)
                {
                    const FVector Point=A+Along*X+Across*Y;float Fraction=0;
                    Matches&=Warning->ContainsPoint(Point)==ARogueProjectile::SegmentHitsCircle(Preview.A,Preview.B,Point,ARogueDunesBolt::Radius+24.f,Fraction);
                }
                TestTrue(TEXT("Warning matches actual projectile/hero collision through caps and bends"),Matches);
            }
            if(!ARogueHero::HasClearMeleePath(Lamia,A,B,ARogueDunesBolt::Radius))
            {
                ++ClippedRibbons;
                if(FVector::DistSquared2D(A,Preview.B)>.01f)
                    TestTrue(TEXT("Last visible projectile center stops on clear ground before cover"),ARogueHero::HasClearMeleePath(Lamia,A,Preview.B,ARogueDunesBolt::Radius));
                TestFalse(TEXT("The unshortened segment really is blocked by terrain"),ARogueHero::HasClearMeleePath(Lamia,A,B,ARogueDunesBolt::Radius));
                break;
            }
            TestTrue(TEXT("A clear segment is previewed in full"),Preview.B.Equals(B,.01f));
        }
    }
    TestEqual(TEXT("No preview continues after first cover or leaks into another shot"),FootprintIndex,Lamia->DunesFootprints.Num());
    TestEqual(TEXT("Three continuous paths replace the separate segment quads"),VisibleRibbons,3);
    TestTrue(TEXT("Sanctuary boundary actually exercises terrain-clipped previews"),ClippedRibbons>0);
    Lamia->ReleaseDunesAttack();
    for(auto& Ref:Lamia->AttackWarnings)if(auto* Warning=Cast<ARogueWarningSigil>(Ref.Get()))
    {
        TestEqual(TEXT("Projectile warning releases without active ground damage"),int32(Warning->GetPresentation()),int32(ERogueWarningPresentation::Released));
        TestEqual(TEXT("Projectile launch does not flash a false ground impact"),Warning->GetActiveImpactStrength(),0.f);
    }
    const FVector Aim=FVector::ForwardVector,Origin(0,500,0);
    TestTrue(TEXT("Curve bends away from the direct chord"),ARogueDunesBolt::CurvePoint(Origin,Aim,85.f,1.2f).Y>Origin.Y+80.f);
    TestTrue(TEXT("Curve terminates at the captured forward endpoint"),ARogueDunesBolt::CurvePoint(Origin,Aim,85.f,ARogueDunesBolt::Duration).Equals(Origin+Aim*ARogueDunesBolt::Speed*ARogueDunesBolt::Duration,.01f));
    auto* Bolt=ARogueDunesBolt::Spawn(Lamia,Origin,Aim,85,10,TEXT("Enemy.OracleLamia.EmberWeave"));
    TestNotNull(TEXT("Bounded curved projectile spawns"),Bolt);if(!Bolt)return false;
    W.Mode->Phase=ERoguePhase::Paused;Bolt->Tick(4);TestTrue(TEXT("Paused projectile does not expire or move"),!Bolt->IsActorBeingDestroyed()&&Bolt->GetActorLocation().Equals(Origin));
    W.Mode->Phase=ERoguePhase::Playing;Bolt->Tick(.2f);const FVector Before=Bolt->GetActorLocation();
    const FVector Shift(30000,-20000,0);Bolt->ApplyWorldOffset(Shift,true);Bolt->Tick(.1f);
    TestTrue(TEXT("Rebased projectile continues its captured local curve"),FVector::Dist2D(Bolt->GetActorLocation(),Before+Shift)<60.f);
    Bolt->Tick(4);TestTrue(TEXT("Projectile has a bounded gameplay lifetime"),Bolt->IsActorBeingDestroyed());
    W.Hero->ReceiveDamage(1.f,TEXT("Test.Immunity"));const float ProtectedLife=W.Hero->Health;
    auto* Passing=ARogueDunesBolt::Spawn(Lamia,W.Hero->GetActorLocation()-FVector(60,0,0),Aim,0,10,TEXT("Enemy.OracleLamia.EmberWeave"));
    if(Passing){Passing->Tick(.4f);TestTrue(TEXT("Invulnerable contact neither damages nor deletes a projectile"),W.Hero->Health==ProtectedLife&&!Passing->IsActorBeingDestroyed());Passing->Destroy();}
    auto* Final=ARogueDunesBolt::Spawn(Lamia,Origin,Aim,0,10,TEXT("Enemy.OracleLamia.EmberWeave"));W.Mode->Phase=ERoguePhase::Victory;
    if(Final){Final->Tick(.01f);TestTrue(TEXT("Victory removes hostile projectiles immediately"),Final->IsActorBeingDestroyed());}W.Mode->Phase=ERoguePhase::Playing;
    // Cover was exercised by the preview checks above. Isolate source lifetime
    // from the sanctuary's scenery and any earlier rebase-only terrain state.
    W.Arena->Destroy();
    TestTrue(TEXT("Owner-death flight has a clear terrain path"),ARogueHero::HasClearMeleePath(Lamia,Origin,Origin+Aim*60.f,ARogueDunesBolt::Radius));
    auto* Owned=ARogueDunesBolt::Spawn(Lamia,Origin,Aim,0,10,TEXT("Enemy.OracleLamia.EmberWeave"));Lamia->bDead=true;
    if(Owned)
    {
        Owned->Tick(.1f);
        TestFalse(TEXT("Owner death preserves a released shot on clear ground"),Owned->IsActorBeingDestroyed());
        TestTrue(TEXT("Released shot continues its captured direction after owner death"),Owned->GetActorLocation().Equals(Origin+Aim*30.f,.01f));
        Owned->Destroy();
    }
    return true;
}
#endif
