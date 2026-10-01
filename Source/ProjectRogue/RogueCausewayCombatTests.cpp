#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCausewayCombat.h"
#include "RogueCausewayArt.h"
#include "RogueCausewayCorpses.h"
#include "RogueCausewaySchedule.h"
#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
struct FCausewayCombatWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
    FCausewayCombatWorld()
    {
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        // Isolate enemy geometry from procedural terrain; cover behavior remains
        // supplied by the same tested terrain resolver as existing chapters.
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        Mode->EnemyArchetypes.SetNum(ARogueEnemy::AeacusKind+1);
        for(int32 Kind=RogueCausewayCombat::FirstKind;Kind<=RogueCausewayCombat::LastKind;++Kind)Mode->EnemyArchetypes[Kind]=RogueCausewayCombat::Archetype(Kind);
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;Reset();
    }
    ~FCausewayCombatWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        RogueCausewayCorpses::Reset(World);
        for(TActorIterator<ARogueEnemy> It(World);It;++It)It->Destroy();Mode->Enemies.Reset();
        for(TActorIterator<ARogueDunesBolt> It(World);It;++It)It->Destroy();
        for(TActorIterator<ARogueWarningSigil> It(World);It;++It)It->Destroy();
        Mode->Phase=ERoguePhase::Playing;Mode->bVictoryPending=false;
        Hero->ResetForRun();Hero->Stats.MaxHealth=Hero->Health=100000.f;Hero->SetActorLocation(FVector(230,0,0));
    }
    ARogueEnemy* Enemy(int32 Kind)
    {auto* E=World->SpawnActor<ARogueEnemy>(FVector::ZeroVector,FRotator::ZeroRotator);E->Initialize(Kind,1.f);Mode->Enemies.Add(E);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayCombatTest,"ProjectRogue.Causeway.RosterGeometryAndCounterplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayCombatTest::RunTest(const FString& Parameters)
{
    FCausewayCombatWorld W;
    for(int32 Kind=RogueCausewayCombat::FirstKind;Kind<=RogueCausewayCombat::LastKind;++Kind)
    {
        W.Reset();auto* E=W.Enemy(Kind);
        if(Kind==ARogueEnemy::GraveCantorKind)
        {auto* Corpse=W.Enemy(ARogueEnemy::OathboundHopliteKind);Corpse->SetActorLocation(FVector(150,100,0));Corpse->TakeHit(1000000.f,false);}
        TestEqual(TEXT("Causeway preserves every append-only enemy identity"),E->Kind,Kind);
        TestFalse(TEXT("Causeway identity never reuses the Dunes combat switch"),ARogueEnemy::IsDunesKind(Kind));
        if(Kind<=ARogueEnemy::EclipseHierophantKind)TestFalse(TEXT("Veterans and apex enemies remain ordinary population identities"),ARogueEnemy::IsEliteKind(Kind)||ARogueEnemy::IsMajorBossKind(Kind));
        TestTrue(TEXT("Every new enemy has its own authored art binding key"),!E->GetCausewayArtName().IsNone());
        TestEqual(TEXT("Causeway damage attribution preserves each appended stable identity"),E->DamageSource(TEXT("Pattern")),FName(*FString::Printf(TEXT("Enemy.%s.Pattern"),*E->GetCausewayArtName().ToString())));
        TestTrue(TEXT("Every Causeway enemy loads its authored sheet and measured art binding"),E->bCausewayHasArt&&E->CausewayArt&&E->CausewayArt->IsVisible());
        if(const auto* Sheet=RogueCausewayArt::Sheet(E->GetCausewayArtName()))
        {
            TestEqual(TEXT("Ordinary, champion and boss art retain their effective canvas budgets"),Sheet->Budget,Kind==ARogueEnemy::AeacusKind?80.f:Kind>=ARogueEnemy::OathbreakerCaptainKind?64.f:48.f);
            TestEqual(TEXT("The boss has twenty-four authored poses; other enemies have sixteen"),Sheet->Count,Kind==ARogueEnemy::AeacusKind?24:16);
            for(int32 Frame=1;Frame<Sheet->Count;++Frame)
                TestTrue(TEXT("Every pose retains the same canvas dimensions and ground pivot"),Sheet->Frames[Frame].W==Sheet->Frames[0].W&&Sheet->Frames[Frame].H==Sheet->Frames[0].H&&Sheet->Frames[Frame].PivotX==Sheet->Frames[0].PivotX&&Sheet->Frames[Frame].PivotY==Sheet->Frames[0].PivotY);
            if(Kind==ARogueEnemy::AeacusKind)
            {
                // Actual idle/warning canvases start outside the texture, while
                // the release is inside it and pose7 crosses the right edge.
                // Check the MID, not only the already-correct measurement data.
                const FVector2D Canvas=E->CausewayArtSize;
                for(const int32 Frame:{0,4,6,7,0})
                {
                    RogueCausewayArt::Pose(E->CausewayArt,E->GetCausewayArtName(),Frame);
                    E->CausewayArt->SetTint(E->CausewayArt->GetArtTint());
                    E->CausewayArt->AdvanceFlipbook(.1f);
                    auto* Material=Cast<UMaterialInstanceDynamic>(E->CausewayArt->GetMaterial(0));
                    if(!TestNotNull(TEXT("Measured Causeway pose has its actual dynamic material"),Material))return false;
                    const auto& F=Sheet->Frames[Frame];
                    const float U=Material->K2_GetScalarParameterValue(TEXT("UOffset")),V=Material->K2_GetScalarParameterValue(TEXT("VOffset"));
                    const float US=Material->K2_GetScalarParameterValue(TEXT("UScale")),VS=Material->K2_GetScalarParameterValue(TEXT("VScale"));
                    TestTrue(TEXT("Measured negative origins reach the material without clamping"),
                        FMath::IsNearlyEqual(U,F.X/Sheet->Width,.000001f)&&FMath::IsNearlyEqual(V,F.Y/Sheet->Height,.000001f));
                    TestTrue(TEXT("An atlas-edge canvas retains its full sampling scale"),
                        FMath::IsNearlyEqual(US,F.W/Sheet->Width,.000001f)&&FMath::IsNearlyEqual(VS,F.H/Sheet->Height,.000001f));
                    TestTrue(TEXT("The material samples the measured ground pivot across idle, warning and release"),
                        FMath::IsNearlyEqual(U+US*F.PivotX/F.W,(F.X+F.PivotX)/Sheet->Width,.000001f)&&
                        FMath::IsNearlyEqual(V+VS*F.PivotY/F.H,(F.Y+F.PivotY)/Sheet->Height,.000001f));
                    TestTrue(TEXT("Unclamped canvas sampling preserves the current pose's foreign-pixel bounds masks"),
                        Material->K2_GetVectorParameterValue(TEXT("FrameBoundsMin")).Equals(FLinearColor(F.MinX/Sheet->Width,F.MinY/Sheet->Height,0,0),.000001f)&&
                        Material->K2_GetVectorParameterValue(TEXT("FrameBoundsMax")).Equals(FLinearColor(F.MaxX/Sheet->Width,F.MaxY/Sheet->Height,0,0),.000001f));
                    const auto Scale=E->CausewayArt->GetRelativeScale3D();
                    TestTrue(TEXT("Atlas-edge pose changes preserve the fixed physical canvas"),
                        FMath::IsNearlyEqual(float(FMath::Abs(Scale.X)*100.f),float(Canvas.X),.001f)&&
                        FMath::IsNearlyEqual(float(FMath::Abs(Scale.Y)*100.f),float(Canvas.Y),.001f));
                }
            }
        }
        else AddError(TEXT("Causeway enemy is missing measured frame data"));
        if(!TestTrue(TEXT("Every Causeway enemy can commit its distinct warned attack"),E->DebugBeginCausewayAttack(0)))return false;
        TestTrue(TEXT("Every non-contact attack has a readable cast interval"),E->TelegraphRemaining>=.85f&&E->HasCommittedAttack());
        TestEqual(TEXT("Each damage footprint has a corresponding essential warning"),E->AttackWarnings.Num(),E->CausewayFootprints.Num());
        TestFalse(TEXT("Committed Causeway casts cannot be recycled near the hero"),E->CanRelocateForPursuit());
        TestFalse(TEXT("A Causeway ability does not grant an invisible body-contact channel"),E->CanDealBodyContact());
        for(int32 I=0;I<E->CausewayFootprints.Num();++I)
        {
            const auto& F=E->CausewayFootprints[I];auto* Warning=Cast<ARogueWarningSigil>(E->AttackWarnings[I].Get());
            if(!TestNotNull(TEXT("Actual warning actor exists for every captured footprint"),Warning))return false;
            const FVector Center=F.Shape==ERogueCausewayShape::Lane||F.Shape==ERogueCausewayShape::Capsule?(F.A+F.B)*.5f:F.A;
            for(int32 X=-3;X<=3;++X)for(int32 Y=-3;Y<=3;++Y)
            {
                const FVector At=Center+FVector(X*73.f+7.f,Y*79.f+11.f,0);
                TestEqual(TEXT("Clean warning and combat helper use exactly the same center-point geometry"),Warning->ContainsPoint(At),RogueCausewayCombat::Contains(F,At));
            }
        }
        const auto Before=E->CausewayFootprints;const FVector Aim=E->CausewayAim;const uint32 Serial=E->GetWarningCastSerial();
        const float Windup=E->TelegraphRemaining;
        W.Hero->SetActorLocation(FVector(40,0,0));const float Life=W.Hero->Health;E->Tick(.001f);
        TestTrue(TEXT("Every Causeway role strikes immediately at contact during its main cast"),W.Hero->Health<Life);
        TestEqual(TEXT("Immediate contact does not replace the pending cast serial"),E->GetWarningCastSerial(),Serial);
        TestTrue(TEXT("Immediate contact preserves the main warning clock"),FMath::IsNearlyEqual(E->TelegraphRemaining,Windup-.001f,.00001f));
        TestEqual(TEXT("Contact does not steal the main cast pose"),E->GetCloseMeleeVisualPhase(),0);
        TestTrue(TEXT("A dodging hero cannot drag a captured attack after commitment"),E->CausewayAim.Equals(Aim)&&E->CausewayFootprints[0].A.Equals(Before[0].A));
        const float Paused=E->TelegraphRemaining;W.Mode->Phase=ERoguePhase::Paused;E->Tick(10.f);
        TestEqual(TEXT("Pause preserves the full Causeway cast clock"),E->TelegraphRemaining,Paused);W.Mode->Phase=ERoguePhase::Playing;
        const FVector Offset(32000,-24000,0);E->ApplyWorldOffset(Offset,true);W.Hero->AddActorWorldOffset(Offset);
        for(auto& Warning:E->AttackWarnings)if(Warning.IsValid())Warning->ApplyWorldOffset(Offset,true);
        for(int32 I=0;I<Before.Num();++I)
        {
            const auto& Old=Before[I];const auto& New=E->CausewayFootprints[I];
            TestTrue(TEXT("Rebase translates every captured footprint once"),New.A.Equals(Old.A+Offset));
            TestTrue(TEXT("Rebase preserves cone directions and translates lane endpoints"),New.B.Equals(Old.Shape==ERogueCausewayShape::Cone?Old.B:Old.B+Offset));
        }
        E->CancelSpecialAttack();TestTrue(TEXT("Cancel clears warnings and every pending Causeway release"),E->AttackWarnings.IsEmpty()&&E->CausewayFootprints.IsEmpty()&&!E->HasCommittedAttack());
    }

    // Cross the warning boundary in one Tick, as the rendered audit does. The
    // generic pre-tick warning tint previously leaked red into this release pose.
    const int32 PresentationKinds[]={ARogueEnemy::WingedKeresKind,ARogueEnemy::ChainBearerKind,
        ARogueEnemy::FuneraryColossusKind,ARogueEnemy::GatebreakerTitanKind,ARogueEnemy::EclipseHierophantKind,
        ARogueEnemy::MourningIdolKind,ARogueEnemy::AeacusKind};
    for(const int32 Kind:PresentationKinds)
    {
        W.Reset();auto* E=W.Enemy(Kind);E->DebugBeginCausewayAttack(0);
        const auto Canvas=E->CausewayArtSize;const float Radius=E->CollisionRadius;
        E->Tick(E->TelegraphRemaining+.001f);
        TestTrue(TEXT("Warning-to-release transition preserves the authored species palette"),
            E->CausewayArt->GetArtTint().Equals(RogueCausewayArt::BodyExposure(E->GetCausewayArtName()),.0001f));
        TestTrue(TEXT("Art size stays fixed when entering a release pose"),E->CausewayArtSize.Equals(Canvas));
        TestEqual(TEXT("Presentation tuning preserves the enemy collision radius"),E->CollisionRadius,Radius);
        if(Kind==ARogueEnemy::FuneraryColossusKind||Kind==ARogueEnemy::GatebreakerTitanKind||Kind==ARogueEnemy::AeacusKind)
        {
            const auto* Sheet=RogueCausewayArt::Sheet(E->GetCausewayArtName());
            const float Expected=Kind==ARogueEnemy::FuneraryColossusKind?126.f:Kind==ARogueEnemy::GatebreakerTitanKind?144.f:190.f;
            TestTrue(TEXT("Large bodies use measured presentation heights independent of fallback cell size"),
                Sheet&&FMath::IsNearlyEqual(Canvas.Y*Sheet->StandingFraction,Expected,.001f));
        }
        for(int32 I=0;I<E->AttackWarnings.Num();++I)
            if(auto* Warning=Cast<ARogueWarningSigil>(E->AttackWarnings[I].Get()))
            {
                if(Warning->GetPresentation()!=ERogueWarningPresentation::Active)continue;
                const auto Tint=Warning->Art->GetArtTint();
                if(Kind==ARogueEnemy::MourningIdolKind)TestTrue(TEXT("Active support remains spectral green"),Tint.G>Tint.R&&Tint.G>Tint.B);
                else if(Kind==ARogueEnemy::ChainBearerKind)TestTrue(TEXT("Active tether remains amber instead of a damage flash"),Tint.R>Tint.G&&Tint.G>Tint.B*2.f);
                else TestTrue(TEXT("Damage release retains the hostile warm hue instead of ivory"),Tint.R>Tint.G*2.f);
                if(E->CausewayFootprints[I].bNonDamaging)
                    TestEqual(TEXT("A nondamaging field never impersonates an impact flash"),Warning->GetActiveImpactStrength(),0.f);
            }
    }

    // The colossus exposes its rear instead of using an unavoidable full disk.
    for(int32 Scenario=0;Scenario<2;++Scenario)
    {
        W.Reset();auto* E=W.Enemy(ARogueEnemy::FuneraryColossusKind);
        E->DebugBeginCausewayAttack(0);
        W.Hero->SetActorLocation(Scenario==0?FVector(-200,0,0):FVector(200,0,0));
        const float Before=W.Hero->Health;E->Tick(E->TelegraphRemaining);
        TestEqual(TEXT("Counterplay gaps are safe while the marked footprint damages"),W.Hero->Health<Before,Scenario==1);
    }
    // Guard mitigation depends on the real attack origin and drops in recovery.
    W.Reset();auto* Guard=W.Enemy(ARogueEnemy::OathboundHopliteKind);Guard->Health=Guard->MaxHealth=10000.f;
    FRogueDamageHit Hit;Hit.Type=ERogueDamageType::Physical;Hit.Amount=100.f;Hit.SourceId=TEXT("Test.CausewayGuard");Hit.bAllowEcho=false;
    Guard->TakeTypedHitFrom(FVector(200,0,0),Hit);const float Front=10000.f-Guard->Health;Guard->Health=10000.f;
    Guard->TakeTypedHitFrom(FVector(-200,0,0),Hit);const float Rear=10000.f-Guard->Health;
    TestTrue(TEXT("The Causeway shield preserves directional flanking counterplay"),FMath::IsNearlyEqual(Front,Rear*.35f,.01f));
    Guard->CausewayRecoveryRemaining=1.f;TestFalse(TEXT("Guard recovery is an exposed damage opportunity"),Guard->IsShieldRaised());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayLifecycleTest,"ProjectRogue.Causeway.ProjectileAddsAndAeacusLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayLifecycleTest::RunTest(const FString& Parameters)
{
    FCausewayCombatWorld W;
    auto* Caster=W.Enemy(ARogueEnemy::SepulchralArbalistKind);Caster->DebugBeginCausewayAttack(0);Caster->Tick(Caster->TelegraphRemaining);
    ARogueDunesBolt* Shot=nullptr;int32 Shots=0;
    for(TActorIterator<ARogueDunesBolt> It(W.World);It;++It)if(!It->IsActorBeingDestroyed()){Shot=*It;++Shots;}
    if(!TestNotNull(TEXT("Arbalist warning releases one independent projectile"),Shot))return false;
    TestEqual(TEXT("A single arbalist does not release a hidden fan"),Shots,1);
    Caster->CancelSpecialAttack();Caster->TakeHit(1000000.f,false);
    TestTrue(TEXT("An already released Causeway projectile persists after cancellation and caster death"),Caster->bDead&&!Shot->IsActorBeingDestroyed());
    const FVector Before=Shot->GetActorLocation();W.Mode->Phase=ERoguePhase::Paused;Shot->Tick(1.f);
    TestTrue(TEXT("Pause freezes an orphaned projectile"),Shot->GetActorLocation().Equals(Before));W.Mode->Phase=ERoguePhase::Playing;
    const FVector Offset(20000,-11000,0);Shot->ApplyWorldOffset(Offset,true);W.Hero->AddActorWorldOffset(Offset);
    const float Life=W.Hero->Health;Shot->Tick(.7f);
    TestTrue(TEXT("The rebased orphaned shot follows its captured path and damages the hero"),W.Hero->Health<Life&&Shot->IsActorBeingDestroyed());

    W.Reset();auto* Cantor=W.Enemy(ARogueEnemy::GraveCantorKind);
    TestFalse(TEXT("A Cantor cannot invent an enemy when no eligible corpse exists"),Cantor->DebugBeginCausewayAttack(0));
    auto* Fallen=W.Enemy(ARogueEnemy::OathboundHopliteKind);Fallen->SetActorLocation(FVector(160,120,0));Fallen->TakeHit(1000000.f,false);
    TestTrue(TEXT("The real death path provides one nearby corpse receipt"),Fallen->bDead&&Cantor->DebugBeginCausewayAttack(0));
    auto* RivalCantor=W.Enemy(ARogueEnemy::GraveCantorKind);
    TestFalse(TEXT("A competing Cantor cannot claim the committed corpse twice"),RivalCantor->DebugBeginCausewayAttack(0));
    Cantor->Tick(Cantor->TelegraphRemaining);
    if(!TestEqual(TEXT("The warned resurrection returns exactly one enemy"),Cantor->CausewayAdds.Num(),1))return false;
    auto* Returned=Cantor->CausewayAdds[0].Get();
    if(!TestNotNull(TEXT("The resurrected body is a real targetable enemy"),Returned))return false;
    TestTrue(TEXT("Resurrection preserves the corpse's kind but explicitly suppresses all rewards"),Returned->Kind==ARogueEnemy::OathboundHopliteKind&&Returned->IsCausewayResurrected()&&!Returned->HasCausewayRewards());
    TestTrue(TEXT("The returned body starts weakened at half Life"),FMath::IsNearlyEqual(Returned->Health,Returned->MaxHealth*.5f,.001f));
    const int32 BeforeReturnedKill=W.Mode->Kills;Returned->TakeHit(1000000.f,false);
    TestEqual(TEXT("Killing a returned body cannot farm another kill reward"),W.Mode->Kills,BeforeReturnedKill);
    TestFalse(TEXT("A returned corpse cannot be resurrected recursively"),RivalCantor->DebugBeginCausewayAttack(0));
    TestFalse(TEXT("Each Cantor spends at most one resurrection attempt"),Cantor->DebugBeginCausewayAttack(0));
    Fallen=W.Enemy(ARogueEnemy::OathboundHopliteKind);Fallen->SetActorLocation(FVector(160,120,0));Fallen->TakeHit(1000000.f,false);
    TestTrue(TEXT("An unused Cantor can claim a different real corpse"),RivalCantor->DebugBeginCausewayAttack(0));RivalCantor->CancelSpecialAttack();
    auto* ThirdCantor=W.Enemy(ARogueEnemy::GraveCantorKind);
    TestFalse(TEXT("Interrupting resurrection never refunds or duplicates its receipt"),ThirdCantor->DebugBeginCausewayAttack(0));

    W.Reset();auto* Host=W.Enemy(ARogueEnemy::AeacusKind);
    for(int32 Cast=0;Cast<10;++Cast){Host->DebugBeginCausewayAttack(3,1);Host->Tick(Host->TelegraphRemaining);}
    TestEqual(TEXT("Aeacus retains at most six living finite reinforcements"),Host->CausewayAdds.Num(),6);
    for(int32 Batch=0;Batch<8;++Batch)
    {
        for(auto& Add:Host->CausewayAdds)if(Add.IsValid())Add->Destroy();
        Host->DebugBeginCausewayAttack(3,1);Host->Tick(Host->TelegraphRemaining);
    }
    TestEqual(TEXT("Replacement adds have a finite lifetime budget per caster"),Host->CausewaySummonCount,RogueCausewayCombat::MaximumSummonsPerCaster);
    for(const auto& Add:Host->CausewayAdds)if(Add.IsValid())TestTrue(TEXT("Adds retain explicit source accounting and cannot recursively summon"),Add->IsCausewaySummoned()&&!Add->HasCausewayRewards()&&(Add->Kind==ARogueEnemy::OathboundHopliteKind||Add->Kind==ARogueEnemy::WingedKeresKind));

    W.Reset();auto* Bearer=W.Enemy(ARogueEnemy::ChainBearerKind);Bearer->DebugBeginCausewayAttack(0);
    if(!TestEqual(TEXT("A Chain Bearer creates exactly one breakable anchor during its full tell"),Bearer->CausewayConstructs.Num(),1))return false;
    auto* Anchor=Bearer->CausewayConstructs[0].Get();
    if(!TestNotNull(TEXT("The tether anchor is a real independently targetable body"),Anchor))return false;
    TestTrue(TEXT("Anchors use original measured static art and have no rewards"),Anchor->IsCausewayConstruct()&&Anchor->GetCausewayArtName()==TEXT("CausewayBell")&&!Anchor->HasCausewayRewards()&&Anchor->Health>0.f);
    const FVector AnchorStart=Anchor->GetActorLocation();W.Hero->SetActorLocation(AnchorStart+FVector(20,0,0));const float BeforeAnchorContact=W.Hero->Health;Anchor->Tick(.01f);
    TestTrue(TEXT("A construct never chases or deals an unannounced contact hit"),Anchor->GetActorLocation().Equals(AnchorStart)&&W.Hero->Health==BeforeAnchorContact);
    W.Hero->SetActorLocation(AnchorStart+FVector(100,0,0));const float FreeSpeed=W.Hero->GetEffectiveMoveSpeed();Bearer->Tick(Bearer->TelegraphRemaining);
    TestTrue(TEXT("The released anchor applies a limited quarter slow within its marked reach"),Bearer->HasCausewayTether()&&FMath::IsNearlyEqual(W.Hero->GetEffectiveMoveSpeed(),FreeSpeed*.75f,.01f));
    const int32 BeforeAnchorKill=W.Mode->Kills;Anchor->TakeHit(1000000.f,false);Bearer->Tick(.001f);
    TestTrue(TEXT("Breaking the visible anchor immediately ends this tether source"),!Bearer->HasCausewayTether()&&Anchor->bDead);
    TestEqual(TEXT("A construct defeat grants no kill reward"),W.Mode->Kills,BeforeAnchorKill);
    for(const auto& Warning:Bearer->AttackWarnings)TestFalse(TEXT("A broken anchor leaves no active tether warning"),Warning.IsValid()&&!Warning->IsActorBeingDestroyed());
    W.Reset();Bearer=W.Enemy(ARogueEnemy::ChainBearerKind);Bearer->DebugBeginCausewayAttack(0);Anchor=Bearer->CausewayConstructs[0].Get();Bearer->Tick(Bearer->TelegraphRemaining);
    const FVector AnchorAt=Anchor->GetActorLocation();W.Hero->SetActorLocation(AnchorAt+FVector(261,0,0));Bearer->Tick(.01f);
    W.Hero->SetActorLocation(AnchorAt);Bearer->Tick(.01f);
    TestFalse(TEXT("Escaping the marked reach breaks the tether permanently rather than catching the hero again"),Bearer->HasCausewayTether());

    W.Reset();auto* Hierophant=W.Enemy(ARogueEnemy::EclipseHierophantKind);Hierophant->DebugBeginCausewayAttack(0);
    if(!TestEqual(TEXT("The Hierophant warns exactly two destructible crossing conductors"),Hierophant->CausewayConstructs.Num(),2))return false;
    auto* Conductor=Hierophant->CausewayConstructs[0].Get();Conductor->TakeHit(1000000.f,false);Hierophant->Tick(.01f);
    TestFalse(TEXT("Breaking one conductor removes only its own warning"),Hierophant->AttackWarnings[0].IsValid()&&!Hierophant->AttackWarnings[0]->IsActorBeingDestroyed());
    TestTrue(TEXT("The other warned crossing remains independently active"),Hierophant->AttackWarnings[1].IsValid()&&!Hierophant->AttackWarnings[1]->IsActorBeingDestroyed());
    Hierophant->CausewayConstructs[1]->TakeHit(1000000.f,false);W.Hero->SetActorLocation(FVector(230,0,0));const float BeforeCrossing=W.Hero->Health;Hierophant->Tick(Hierophant->TelegraphRemaining+.1f);
    TestEqual(TEXT("Destroying both conductors prevents every captured crossing hit"),W.Hero->Health,BeforeCrossing);
    for(int32 Cast=0;Cast<5;++Cast){Hierophant->DebugBeginCausewayAttack(0);TestTrue(TEXT("Recasting never accumulates more than two constructs"),Hierophant->CausewayConstructs.Num()<=2);}
    const auto RemainingConductors=Hierophant->CausewayConstructs;Hierophant->CancelSpecialAttack();
    for(const auto& Construct:RemainingConductors)TestFalse(TEXT("Cancellation removes every bounded pending conductor"),Construct.IsValid()&&!Construct->IsActorBeingDestroyed());

    W.Reset();auto* Gorgon=W.Enemy(ARogueEnemy::GorgonSeerKind);Gorgon->DebugBeginCausewayAttack(0);Gorgon->Tick(Gorgon->TelegraphRemaining);
    const float BeforeGaze=W.Hero->Health;Gorgon->Tick(.59f);
    TestEqual(TEXT("A gaze has a real exposure interval before its first escalating hit"),W.Hero->Health,BeforeGaze);
    Gorgon->Tick(.02f);TestTrue(TEXT("Continuous exposure earns the first gaze strike"),W.Hero->Health<BeforeGaze&&Gorgon->GetCausewayGazeExposure()>.6f);
    W.Hero->SetActorLocation(FVector(230,300,0));Gorgon->Tick(.01f);
    TestEqual(TEXT("Leaving the cone resets escalation immediately"),Gorgon->GetCausewayGazeExposure(),0.f);
    W.Hero->SetActorLocation(FVector(230,0,0));Gorgon->Tick(.2f);
    TestTrue(TEXT("Reentering starts fresh exposure instead of resuming a near-instant heavy gaze"),Gorgon->GetCausewayGazeExposure()<.21f);
    const float PausedExposure=Gorgon->GetCausewayGazeExposure();W.Mode->Phase=ERoguePhase::Paused;Gorgon->Tick(10.f);
    TestEqual(TEXT("Pause cannot accumulate gaze exposure"),Gorgon->GetCausewayGazeExposure(),PausedExposure);W.Mode->Phase=ERoguePhase::Playing;
    Gorgon->Tick(10.f);TestTrue(TEXT("The escalating gaze remains finite and ends in exposed recovery"),Gorgon->CausewayActiveRemaining<=0.f&&Gorgon->CausewayGazeExposure.IsEmpty());

    // Compare actual earned tiers with a catch-up frame. Resetting only the
    // hero between normal stages models an available damage window and keeps
    // the test independent of unrelated player attacks or movement.
    W.Reset();Gorgon=W.Enemy(ARogueEnemy::GorgonSeerKind);Gorgon->ContactDamage=100.f;
    Gorgon->DebugBeginCausewayAttack(0);Gorgon->Tick(Gorgon->TelegraphRemaining);float StagedLoss=0.f;
    for(int32 Stage=0;Stage<3;++Stage)
    {
        W.Hero->ResetForRun();W.Hero->Stats.MaxHealth=W.Hero->Health=100000.f;W.Hero->SetActorLocation(FVector(230,0,0));
        Gorgon->Tick(.6f);const float StageLoss=100000.f-W.Hero->Health;
        TestTrue(TEXT("Every gaze stage has its own meaningful damage opportunity"),StageLoss>0.f);StagedLoss+=StageLoss;
    }
    W.Reset();Gorgon=W.Enemy(ARogueEnemy::GorgonSeerKind);Gorgon->ContactDamage=100.f;
    Gorgon->DebugBeginCausewayAttack(0);Gorgon->Tick(Gorgon->TelegraphRemaining);Gorgon->Tick(1.8f);
    TestTrue(TEXT("One long frame preserves all earned finite gaze damage instead of losing later tiers to its first hit"),FMath::IsNearlyEqual(100000.f-W.Hero->Health,StagedLoss,.02f));
    W.Reset();Gorgon=W.Enemy(ARogueEnemy::GorgonSeerKind);Gorgon->ContactDamage=100.f;
    Gorgon->DebugBeginCausewayAttack(0);Gorgon->Tick(Gorgon->TelegraphRemaining);W.Hero->ReceiveDamage(1.f,TEXT("Test.ExistingImmunity"));
    const float ImmuneLife=W.Hero->Health;Gorgon->Tick(1.8f);
    TestEqual(TEXT("Coalesced gaze damage still respects existing hero immunity"),W.Hero->Health,ImmuneLife);

    W.Reset();auto* Boss=W.Enemy(ARogueEnemy::AeacusKind);Boss->Health=Boss->MaxHealth=30000.f;
    for(int32 Phase=1;Phase<=3;++Phase)
    {
        Boss->ApplyDamageToPools(100000000.f,TEXT("Test.CausewayBurst"));
        const float Floor=Phase==1?19800.f:Phase==2?9900.f:1.f;
        TestTrue(TEXT("Burst reaches, but cannot skip, the next Aeacus phase boundary"),FMath::IsNearlyEqual(Boss->Health,Floor,.01f));
        Boss->DebugBeginCausewayAttack(0,Phase);
        const float HalfWindup=Boss->TelegraphRemaining*.5f;Boss->Tick(HalfWindup);Boss->CancelSpecialAttack();
        TestFalse(TEXT("Cancelling a tell does not credit Aeacus with completing its phase"),Boss->bCausewayPhaseComplete);
        Boss->DebugBeginCausewayAttack(0,Phase);
        for(int32 Step=0;Step<Phase;++Step)
        {
            TestTrue(TEXT("Every escalating Aeacus step retains a full readable warning"),Boss->TelegraphRemaining>=1.14f);
            Boss->Tick(Boss->TelegraphRemaining+Boss->CausewayActiveDuration+.001f);
        }
        TestTrue(TEXT("Completing the finite pattern immediately opens the next damage threshold"),Boss->bCausewayPhaseComplete);
        TestTrue(TEXT("Aeacus exposes itself after its attack without timer-based invulnerability"),Boss->GetCausewayRecoveryRemaining()>2.f&&!Boss->HasCommittedAttack());
        if(Phase<3){Boss->ApplyDamageToPools(100000000.f,TEXT("Test.CausewayBurst"));Boss->DebugBeginCausewayAttack(0);TestEqual(TEXT("The next committed pattern advances Aeacus exactly one phase"),Boss->GetCausewayPhase(),Phase+1);Boss->CancelSpecialAttack();}
    }
    TestEqual(TEXT("After the third completed pattern Aeacus has no remaining damage floor"),Boss->GetCausewayPhaseDamageFloor(),0.f);
    Boss->ApplyDamageToPools(100000000.f,TEXT("Test.CausewayBurst"));TestEqual(TEXT("Aeacus can be defeated normally after its final pattern"),Boss->Health,0.f);

    // A real distant procession advances continuously toward its original slot.
    // A missing member remains a gap; neither the hero nor rebasing retargets it.
    W.Reset();W.Mode->RunTime=60.f;auto* Marcher=W.Enemy(ARogueEnemy::OathboundHopliteKind);
    constexpr int32 Columns=RogueCausewaySchedule::ProcessionColumns,Members=Columns*RogueCausewaySchedule::ProcessionRows;
    Marcher->ConfigureFormation(ERogueEnemyFormationRole::FuneralProcession,FVector::ZeroVector,-FVector::ForwardVector,10,Members,23000.f,1.f,60.f,7001);
    auto Formation=Marcher->GetFormationSnapshot();Marcher->SetActorLocation(Formation.Target);
    TestTrue(TEXT("Procession members are solid shield bodies"),Marcher->BlocksPlayerMovement());
    TestFalse(TEXT("A distant procession cannot be relocated into ordinary pursuit"),Marcher->CanRelocateForPursuit());
    TArray<FVector> Slots;
    for(int32 Slot=0;Slot<Members;++Slot)
    {
        Formation.Slot=Slot;const FVector Start=RogueEnemyFormations::TargetAt(Formation,0.f,29.f);
        const FVector End=RogueEnemyFormations::TargetAt(Formation,1440.f,29.f);
        TestTrue(TEXT("Both complete ranks retain their original side and leave the boss court open"),FMath::IsNearlyEqual(Start.X,-23000.f-(Slot/Columns)*78.f)&&FMath::IsNearlyEqual(End.X,-500.f-(Slot/Columns)*78.f));
        TestTrue(TEXT("The procession holds its final slot indefinitely"),End.Equals(RogueEnemyFormations::TargetAt(Formation,5000.f,29.f)));
        for(const FVector& Prior:Slots)TestTrue(TEXT("Every procession slot is distinct and shoulder spaced"),FVector::Dist2D(Start,Prior)>=77.99f);
        Slots.Add(Start);
    }
    const float EdgeCenter=(Columns-1)*.5f*78.f,ExpandedBody=Marcher->CollisionRadius+24.f;
    TestTrue(TEXT("Adjacent shield bodies overlap the player's swept clearance across the intact core row"),2.f*ExpandedBody>78.f);
    TestTrue(TEXT("The core's legal edge cannot be walked around an intact outer shield"),EdgeCenter+ExpandedBody>900.f-24.f);
    for(float Side:{-1.f,1.f})
    {
        auto* EdgeGuard=W.Enemy(ARogueEnemy::OathboundHopliteKind);
        EdgeGuard->ConfigureFormation(ERogueEnemyFormationRole::FuneralProcession,FVector::ZeroVector,FVector::ForwardVector,Side<0.f?0:Columns-1,Members,23000.f,1.f,60.f,7002);
        EdgeGuard->SetActorLocation(FVector(0,Side*EdgeCenter,0));
        const FVector From(-100,Side*(900.f-24.f),0),To(100,Side*(900.f-24.f),0);
        TestFalse(TEXT("Actual player sweep cannot edge-walk around either end of the core rank"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,From,To,24.f,false).Equals(To,.01f));
        EdgeGuard->bDead=true;
        TestTrue(TEXT("A killed edge guard opens the same actual traversal"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,From,To,24.f,false).Equals(To,.01f));
    }
    const FVector Initial=Marcher->GetActorLocation();W.Mode->RunTime=61.f;Marcher->Tick(1.f);
    TestTrue(TEXT("Offscreen bodies move immediately at their scheduled speed without a short-delta clamp"),Marcher->GetActorLocation().Equals(Initial+FVector(15.625f,0,0),.01f));
    W.Mode->RunTime=71.f;Marcher->Tick(10.f);
    TestTrue(TEXT("Long and small ticks earn the same unobstructed procession travel"),Marcher->GetActorLocation().Equals(Initial+FVector(11.f*15.625f,0,0),.01f));
    const FVector PausedMarch=Marcher->GetActorLocation();W.Mode->Phase=ERoguePhase::Paused;Marcher->Tick(100.f);
    TestTrue(TEXT("Pause freezes procession actors"),Marcher->GetActorLocation().Equals(PausedMarch));W.Mode->Phase=ERoguePhase::Playing;
    const FVector Rebase(32000,-17000,0),OldTarget=Marcher->GetFormationSnapshot().Target;
    Marcher->ApplyWorldOffset(Rebase,true);W.Hero->AddActorWorldOffset(Rebase);
    TestTrue(TEXT("Origin rebasing translates the permanent procession target exactly once"),Marcher->GetFormationSnapshot().Target.Equals(OldTarget+Rebase));
    W.Mode->RunTime=72.f;Marcher->Tick(1.f);
    TestTrue(TEXT("Rebased procession continues at the same speed while far from the hero"),Marcher->GetActorLocation().Equals(PausedMarch+Rebase+FVector(15.625f,0,0),.01f));
    W.Hero->SetActorLocation(Marcher->GetActorLocation()+FVector(180,0,0));Marcher->DebugBeginCausewayAttack(0);
    const float MarchWind=Marcher->TelegraphRemaining;const FVector CapturedOrigin=Marcher->CausewayOrigin,BeforeMarch=Marcher->GetActorLocation();
    W.Mode->RunTime=72.1f;Marcher->Tick(.1f);
    TestTrue(TEXT("Procession attack keeps its captured geometry while the rank advances"),Marcher->CausewayOrigin.Equals(CapturedOrigin)&&Marcher->GetActorLocation().X>BeforeMarch.X);
    TestTrue(TEXT("Marching does not cancel or accelerate its warned special attack"),FMath::IsNearlyEqual(Marcher->TelegraphRemaining,MarchWind-.1f,.0001f));
    TestEqual(TEXT("Casualties elsewhere cannot renumber a survivor"),Marcher->GetFormationSnapshot().Slot,10);
    Marcher->CancelSpecialAttack();Marcher->bDead=true;
    TestFalse(TEXT("Killing a procession member immediately opens its physical gap"),Marcher->BlocksPlayerMovement());
    return true;
}
#endif
