#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWardenPatterns.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
#include "RogueWaterTerrain.h"
#include "RogueArena.h"
#include "RogueSummonNavigation.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWardenPatternsTest,"ProjectRogue.Encounters.WardenBulletHellCommittedPatternsAndEscape",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueWardenPatternsTest::RunTest(const FString& Parameters)
{
    using namespace RogueWardenPatterns;
    const FVector Aim=FVector::ForwardVector,Gap=FVector(0,-1,0);
    for(int32 Phase=1;Phase<=3;++Phase)for(int32 Attack:{Tithe,Spiral,AimedBurst})for(int32 Extra=0;Extra<=3;++Extra)
    {
        int32 Shots=0;
        for(int32 Volley=0;Volley<VolleyCount(Attack,Phase);++Volley)
        {
            const auto Pattern=BuildVolley(Attack,Phase,Volley,Aim,Gap,Extra);Shots+=Pattern.Directions.Num();
            TestTrue(TEXT("Every authored sub-volley fits beneath the warning actor budget"),Pattern.Directions.Num()>0&&Pattern.Directions.Num()<128);
            TestTrue(TEXT("Sub-volley has enough warning for a normal-speed lateral dodge"),WarningDuration(Attack,Phase,Volley)>=.55f);
            for(FVector Direction:Pattern.Directions)if(Attack!=AimedBurst)
                TestTrue(TEXT("Difficulty bolts preserve the full escape angle"),FVector::DotProduct(Direction,Gap)<FMath::Cos(FMath::DegreesToRadians(PassageHalfAngle)));
        }
        TestTrue(TEXT("An entire boss pattern fits the existing projectile bound before lifetime cleanup"),Shots<384);
    }
    const auto SweepA=BuildVolley(Spiral,2,0,Aim,Gap,0),SweepB=BuildVolley(Spiral,2,1,Aim,Gap,0);
    if(!TestTrue(TEXT("Sweep has matched leading projectiles"),SweepA.Directions.Num()>0&&SweepB.Directions.Num()>0))return false;
    const FVector2D ScreenA=RogueWorldProjection::ScreenDirection(SweepA.Directions[0]);
    const FVector2D ScreenB=RogueWorldProjection::ScreenDirection(SweepB.Directions[0]);
    TestTrue(TEXT("Successive fan releases turn counterclockwise on the approved screen"),ScreenA.X*ScreenB.Y-ScreenA.Y*ScreenB.X<0.f);
    TestTrue(TEXT("Phase one reaches projectile pressure on its second attack"),AttackForBeat(1,1)==Tithe);
    TestTrue(TEXT("Phase three actually overlays a ring and fan"),BuildVolley(Spiral,3,0,Aim,Gap,0).Directions.Num()>BuildVolley(Spiral,2,0,Aim,Gap,0).Directions.Num());
    const auto BurstA=BuildVolley(AimedBurst,3,0,Aim,Gap,3),BurstB=BuildVolley(AimedBurst,3,2,Aim,Gap,3);
    TestTrue(TEXT("Aimed triple burst keeps all captured lanes for the complete sequence"),BurstA.Directions==BurstB.Directions);

    int32 RiverColumn=INDEX_NONE;
    for(int32 X=-8;X<=8;++X)if(RogueWaterTerrain::HasRiver(X,714)){RiverColumn=X;break;}
    if(!TestTrue(TEXT("Terrain fixture finds a seeded river"),RiverColumn!=INDEX_NONE))return false;
    const FVector Bridge(RiverColumn*1536.+RogueWaterTerrain::RiverOffset(RiverColumn,714),0,0);
    const auto CanWalk=[](const FVector& From,const FVector& To){return RogueWaterTerrain::IsSegmentClear(From,To,24.f,714);};
    const FVector Escape=FindPassagePoint(Bridge-FVector(350,0,0),Bridge,320.f,CanWalk);
    TestTrue(TEXT("Bridge escape stays reachable without stepping into water"),CanWalk(Bridge,Escape));
    const FVector Trapped=FindPassagePoint(FVector::ZeroVector,FVector(400,0,0),320.f,[](const FVector&,const FVector&){return false;});
    TestTrue(TEXT("A fully blocked lateral route retains a safe hold position"),Trapped.Equals(FVector(400,0,0)));

    // Ordinary walk speed, not raw character stats or dodge speed, sets the
    // reachable corridor budget. The authored warning retains reaction time.
    for(float RawSpeed:{420.f,420.f,460.f,440.f})for(float Distance:{200.f,400.f,600.f})
    {
        const float EffectiveSpeed=RawSpeed*ARogueHero::MovementPacingMultiplier;
        const FVector Player(Distance,0,0);
        const FVector Safe=FindPassagePoint(FVector::ZeroVector,Player,EffectiveSpeed*.85f,
            [](const FVector&,const FVector&){return true;});
        TestTrue(TEXT("Every fresh character reaches a promised passage within its reduced walking budget"),FVector::Dist2D(Player,Safe)<=EffectiveSpeed*.85f+.01f);
        for(int32 Attack:{Tithe,Spiral})for(int32 Phase=1;Phase<=3;++Phase)
        {
            TestTrue(TEXT("Walking to the passage leaves at least .4 seconds of first-warning reaction time"),WarningDuration(Attack,Phase,0)-FVector::Dist2D(Player,Safe)/EffectiveSpeed>=.4f-.001f);
            for(int32 Volley=0;Volley<VolleyCount(Attack,Phase);++Volley)
                for(FVector Direction:BuildVolley(Attack,Phase,Volley,Aim,Safe.GetSafeNormal2D(),3).Directions)
                {
                    float Fraction=0.f;
                    TestFalse(TEXT("Difficulty multishot cannot fill the reachable low-speed passage"),ARogueProjectile::SegmentHitsCircle(Direction*80.f,Direction*1800.f,Safe,40.f,Fraction));
                }
        }
        TestTrue(TEXT("Reduced walking can leave a seal before its warning expires without spending dodge"),EffectiveSpeed*WarningDuration(Seals,1,0)>165.f+24.f);
        // Maximum lateral distance from the center of the captured 34-degree cone.
        TestTrue(TEXT("Reduced walking can leave the wake even at its longest hazardous radius"),EffectiveSpeed*WarningDuration(Wake,2,0)>(620.f+24.f)*FMath::Sin(FMath::DegreesToRadians(34.f))+24.f);
    }

    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated real boss/projectile world"),World))return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Mode||!Hero)return false;
    Mode->Hero=Hero;Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Mode->bVictoryPending=false;
    auto* Boss=World->SpawnActor<ARogueEnemy>();
    if(!TestNotNull(TEXT("Live final Warden actor"),Boss))return false;
    Mode->Boss=Boss;Mode->Enemies.Add(Boss);Boss->Initialize(5,1.f);
    Boss->SetActorLocation(FVector::ZeroVector);Boss->SetActorTickEnabled(false);
    Hero->SetActorLocation(FVector(200,0,0));Hero->SetActorTickEnabled(false);Hero->Stats.MaxHealth=Hero->Health=10000.f;
    TestTrue(TEXT("Combat fixture starts on unblocked ground outside sanctuary stations"),ARogueArena::IsPositionClear(Hero->GetActorLocation(),24.f,Hero));
    Boss->Health=Boss->MaxHealth;Boss->WardenPhase=1;Boss->WardenRecoveryRemaining=0.f;
    Mode->RunDifficulty.ExtraProjectiles=3;
    Boss->BeginWardenWarning(Tithe,Hero->GetActorLocation()-Boss->GetActorLocation());
    const auto FirstDirections=Boss->WardenVolleyDirections;
    const FVector CapturedAim=Boss->WardenAim,CapturedEscape=Boss->WardenPassagePoint;
    TestEqual(TEXT("Every actual projectile ray has a matching physical-radius warning"),Boss->AttackWarnings.Num(),FirstDirections.Num());
    for(int32 I=0;I<Boss->AttackWarnings.Num();++I)
    {
        auto* Warning=Cast<ARogueWarningSigil>(Boss->AttackWarnings[I].Get());
        if(Warning)TestTrue(TEXT("Live filled telegraph agrees with captured projectile trajectory"),Warning->ContainsPoint(Boss->WardenOrigin+FirstDirections[I]*(Boss->CollisionRadius+215.f)));
    }
    const float PauseTime=Boss->TelegraphRemaining;Mode->Phase=ERoguePhase::Paused;Boss->Tick(5.f);
    TestEqual(TEXT("Menu pause freezes the full boss volley windup"),Boss->TelegraphRemaining,PauseTime);
    TestEqual(TEXT("Paused boss emits no hostile projectile"),Boss->WardenProjectiles.Num(),0);
    Mode->Phase=ERoguePhase::Playing;
    Hero->SetActorLocation(CapturedEscape);
    Boss->Tick(PauseTime+.01f);
    TestEqual(TEXT("Real first ring emits precisely the previewed directions including challenge bolts"),Boss->WardenProjectiles.Num(),FirstDirections.Num());
    TestEqual(TEXT("Release advances to the next warned expanding ring"),Boss->WardenVolleyIndex,1);
    TestTrue(TEXT("Player movement never retargets the captured ring passage"),Boss->WardenAim.Equals(CapturedAim)&&Boss->WardenPassagePoint.Equals(CapturedEscape));
    const float HealthBefore=Hero->Health;
    // Real swept collision, not only helper geometry: hold the marked gap while
    // the complete first ring travels through the player's radius.
    for(int32 Step=0;Step<100;++Step)for(const auto& Weak:Boss->WardenProjectiles)
        if(auto* P=Cast<ARogueProjectile>(Weak.Get()))if(!P->IsActorBeingDestroyed())P->Tick(.025f);
    TestEqual(TEXT("The actual difficulty-three projectile ring leaves its promised gap safe"),Hero->Health,HealthBefore);
    const FVector Shift(32768,-16384,0);const FVector GapBefore=Boss->WardenPassagePoint;
    Boss->ApplyWorldOffset(Shift,true);Hero->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("World rebasing moves the captured escape point with the warning origin"),Boss->WardenPassagePoint.Equals(GapBefore+Shift));
    const auto ReleasedBeforeCancel=Boss->WardenProjectiles;
    Boss->CancelSpecialAttack();
    TestTrue(TEXT("Cancellation removes future pulses and releases projectile tracking"),Boss->WardenVolleyDirections.IsEmpty()&&Boss->AttackWarnings.IsEmpty()&&Boss->WardenProjectiles.IsEmpty()&&Boss->TelegraphRemaining==0.f);
    int32 SurvivingReleasedShots=0;
    for(const auto& Ref:ReleasedBeforeCancel)if(Ref.IsValid()&&!Ref->IsActorBeingDestroyed())++SurvivingReleasedShots;
    TestTrue(TEXT("Cancelling a Warden pattern preserves already-fired bolts"),SurvivingReleasedShots>0);

    Boss->SetActorLocation(FVector::ZeroVector);Hero->SetActorLocation(FVector(200,0,0));
    TestTrue(TEXT("Aimed fixture has a real unobstructed walking escape"),RogueSummonNavigation::ClearSegment(Hero->GetActorLocation(),FVector(200,180,0),24.f,Hero));
    Boss->BeginWardenWarning(AimedBurst,Hero->GetActorLocation());
    TestEqual(TEXT("Open ground supports the committed aimed burst"),Boss->WardenAttack,AimedBurst);
    const auto Committed=Boss->WardenVolleyDirections;
    Hero->SetActorLocation(FVector(200,180,0));Boss->Tick(Boss->TelegraphRemaining+.01f);
    Boss->Tick(.01f); // The released warning gets its full frame before the next captured lanes are created.
    TestTrue(TEXT("Moving after the warning cannot redirect the second aimed burst"),Boss->WardenVolleyDirections==Committed);
    const float EscapedHealth=Hero->Health;
    for(int32 Step=0;Step<100;++Step)for(const auto& Weak:Boss->WardenProjectiles)
        if(auto* P=Cast<ARogueProjectile>(Weak.Get()))if(!P->IsActorBeingDestroyed())P->Tick(.025f);
    TestEqual(TEXT("A normal-speed lateral escape avoids the actual aimed projectile fan"),Hero->Health,EscapedHealth);
    Boss->Health=Boss->MaxHealth*.3f;
    // Finish the first full pattern before a health transition may interrupt it.
    for(int32 Attempt=0;Attempt<16&&!Boss->HasCompletedWardenPhasePattern();++Attempt)
    {if(Boss->bWardenNextVolleyPending)Boss->Tick(.01f);Boss->Tick(Boss->TelegraphRemaining+.01f);}
    if(!TestTrue(TEXT("A bounded number of releases finishes the committed burst"),Boss->HasCompletedWardenPhasePattern()))return false;
    const auto ReleasedBeforePhaseChange=Boss->WardenProjectiles;
    Boss->Tick(.01f);
    TestTrue(TEXT("Phase transition follows a complete pattern and clears future releases"),Boss->GetWardenPhase()==2&&Boss->TelegraphRemaining==0.f&&Boss->WardenProjectiles.IsEmpty()&&Boss->WardenRecoveryRemaining>0.f);
    SurvivingReleasedShots=0;
    for(const auto& Ref:ReleasedBeforePhaseChange)if(Ref.IsValid()&&!Ref->IsActorBeingDestroyed())++SurvivingReleasedShots;
    TestTrue(TEXT("A phase transition preserves the previous pattern's released bolts"),SurvivingReleasedShots>0);
    Boss->WardenPhase=3;Boss->bWardenPhasePatternComplete=false;
    Boss->WardenRecoveryRemaining=0.f;Boss->BeginWardenWarning(Spiral,Hero->GetActorLocation());
    Boss->Tick(Boss->TelegraphRemaining+.01f);
    TestTrue(TEXT("Final phase live boss emits an overlapping ring and fan"),Boss->WardenProjectiles.Num()>12);
    const auto ReleasedBeforeVictory=Boss->WardenProjectiles;
    Boss->Die();
    TestTrue(TEXT("Final-boss victory cancels delayed volleys and tracking"),Mode->bVictoryPending&&Boss->TelegraphRemaining==0.f&&Boss->WardenProjectiles.IsEmpty()&&Boss->AttackWarnings.IsEmpty());
    for(const auto& Ref:ReleasedBeforeVictory)TestTrue(TEXT("Actual victory explicitly removes released hostile bolts"),!Ref.IsValid()||Ref->IsActorBeingDestroyed());
    auto* Ordinary=World->SpawnActor<ARogueEnemy>();Ordinary->Initialize(7,1.f);
    Ordinary->BeginWardenWarning(Spiral,FVector::ForwardVector);
    TestTrue(TEXT("Ordinary enemies cannot start a Warden bullet-hell pattern"),Ordinary->TelegraphRemaining==0.f&&Ordinary->WardenVolleyDirections.IsEmpty());
    return true;
}
#endif
