#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RoguePowerEvolution.h"
#include "RogueDamage.h"
#include "RogueSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace RogueAscensionDeliveryTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();Arena->SetSanctuary(true);
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;Reset();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->Divinity->Reset();Mode->Phase=ERoguePhase::Playing;Mode->Level=1;Mode->bVictoryPending=false;
        Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=18.f;Hero->SetActorLocation(FVector::ZeroVector);
        Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,FVector(1000,0,0));Mode->RunReport->BeginRun(Mode);
    }
    void Give(FName Id,int32 Rank=1)
    {const int32 Index=URogueDivinity::FindPower(Id);check(Index!=INDEX_NONE);Mode->BoonRanks[Index]=Rank;}
    ARogueEnemy* Enemy(FVector Position)
    {auto* E=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);E->Initialize(0,1);E->Health=E->MaxHealth=1000000.f;E->CollisionRadius=12.f;E->SetActorTickEnabled(false);Mode->Enemies.Add(E);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAscensionDeliveryTest,"ProjectRogue.Evolution.CommittedTransformations",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAscensionDeliveryTest::RunTest(const FString& Parameters)
{
    RogueAscensionDeliveryTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    TestFalse(TEXT("Evolution combat fixtures never write a human profile"),W.Mode->Progression->IsPersistentProfile());
    FString Ledger=TEXT("Evolution,Parent,Branch,Parts,Duration,CommittedSourceDamage,DeliveredHits,MeasuredHealthDamage\n");int32 Branches=0;
    for(const auto& Definition:RoguePowerAscension::GetDefinitions())
    {
        const FName Id=Definition.ParentId;
        if(Id==TEXT("MoonScythe")||Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack"))continue;
        W.Reset();W.Give(Id);D->ChosenAscensions.Add(Id,Definition.Id);W.Hero->Health=50.f;
        for(int32 Ring=1;Ring<=3;++Ring)for(int32 I=0;I<12;++I)W.Enemy(FVector(90.f*Ring,0,0).RotateAngleAxis(I*30.f,FVector::UpVector));
        if(Id==TEXT("CinderTrail"))
        {for(int32 I=0;I<4;++I){URogueDivinity::FCinderPatch P;P.Origin=FVector(I*80.f,0,0);P.Duration=4.f;P.Radius=70.f;D->CinderPatches.Add(P);}}
        const bool Started=D->AscensionRuntime.Begin(D,Id,FVector::ZeroVector,FVector(270,0,0),250.f,100.f,0.f,0.f,false,W.Mode->Enemies[0],true);
        TestTrue(*FString::Printf(TEXT("%s commits a distinct transformation"),*Definition.Name),Started);
        if(!Started)continue;
        const auto Initial=D->AscensionRuntime.GetSnapshots();TestEqual(TEXT("One root cast is committed"),Initial.Num(),1);
        TestTrue(TEXT("Evolution commits independently timed combat geometry"),Initial[0].Parts>=1&&Initial[0].Duration>.05f);
        for(int32 Frame=0;Frame<300;++Frame)D->AscensionRuntime.Tick(D,.02f);
        const auto* Damage=W.Mode->RunReport->GetSummary().Damage.FindByPredicate([&](const FRogueDamageEntry& E){return E.SourceId==URogueRunReport::PowerSource(Id);});
        TestTrue(*FString::Printf(TEXT("%s delivers attributed damage without world or VFX ticking"),*Definition.Name),Damage&&Damage->Damage>0.0);
        TestTrue(TEXT("No transformed hit is attributed to the basic weapon"),!W.Mode->RunReport->GetSummary().Damage.ContainsByPredicate([](const FRogueDamageEntry& E){return E.Category==ERogueDamageCategory::Weapon;}));
        TestEqual(TEXT("Transformation does not grant combat healing"),W.Mode->RunReport->GetSummary().TotalHealing,0.0);
        Ledger+=FString::Printf(TEXT("%s,%s,%d,%d,%.3f,%.3f,%d,%.3f\n"),*Definition.Id.ToString(),*Id.ToString(),Definition.Branch,Initial[0].Parts,Initial[0].Duration,Initial[0].SourceDamage,D->AscensionRuntime.GetDeliveredHitCount(),Damage?Damage->Damage:0.0);
        ++Branches;
    }
    TestEqual(TEXT("All non-actor Evolution branches receive the combat fixture"),Branches,44);
    FFileHelper::SaveStringToFile(Ledger,*(FPaths::ProjectSavedDir()/TEXT("AscensionDeliveryMetrics.csv")));

    W.Reset();W.Give(TEXT("BloodNova"));D->ChosenAscensions.Add(TEXT("BloodNova"),RoguePowerAscension::ForParent(TEXT("BloodNova"))[0]->Id);
    auto* E=W.Enemy(FVector(120,0,0));D->AscensionRuntime.Begin(D,TEXT("BloodNova"),FVector::ZeroVector,FVector::ZeroVector,240.f,100.f);
    W.Mode->Phase=ERoguePhase::Paused;D->AscensionRuntime.Tick(D,10.f);
    TestEqual(TEXT("Paused Evolution clock does not advance"),D->AscensionRuntime.GetSnapshots()[0].Age,0.f);
    TestEqual(TEXT("Paused Evolution cannot deal damage"),E->Health,1000000.f);
    W.Mode->Phase=ERoguePhase::Playing;
    // Test the committed-cast coordinate transform on open ground; sanctuary
    // walls are deliberately immovable and do not participate in run rebasing.
    W.Arena->Destroy();
    const FVector Offset(12000,-9000,0);D->ApplyWorldOffset(Offset);W.Hero->AddActorWorldOffset(Offset);E->AddActorWorldOffset(Offset);
    TestTrue(TEXT("Committed origin follows world rebasing exactly once"),D->AscensionRuntime.GetSnapshots()[0].Origin.Equals(Offset));
    for(int32 I=0;I<70;++I)D->AscensionRuntime.Tick(D,.02f);
    TestTrue(TEXT("Rebased spiral contacts still damage their original enemy"),E->Health<1000000.f);
    TestTrue(TEXT("Finished cast releases its runtime state"),D->AscensionRuntime.GetSnapshots().IsEmpty());
    D->Reset();TestEqual(TEXT("Run reset clears diagnostic counters"),D->AscensionRuntime.GetDeliveredHitCount(),0);

    // Native shared sanctuary budget is retained across twelve moving figures.
    W.Reset();W.Give(TEXT("SacredGround"));D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[1]->Id);
    for(int32 I=0;I<16;++I)W.Enemy(FVector((I%4-1.5f)*30.f,(I/4-1.5f)*30.f,0));
    D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,FVector::ZeroVector,100.f,100.f,0.f,0.f,false,nullptr,true);
    for(int32 I=0;I<100;++I)D->AscensionRuntime.Tick(D,.02f);
    TestTrue(TEXT("Twelve pillars share 150 percent of one original damage budget, not twelve full budgets"),W.Mode->RunReport->GetSummary().TotalDamage<=150.01);
    TestTrue(TEXT("Sanctuary evolution actually reaches nearby enemies"),W.Mode->RunReport->GetSummary().TotalDamage>0.0);

    // A moving guardian must not receive a fresh full budget each time the
    // player brings a previously untouched target into the same emission.
    W.Reset();W.Give(TEXT("SacredGround"));D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[0]->Id);
    W.Enemy(FVector::ZeroVector);
    D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,FVector::ZeroVector,100.f,100.f,0.f,0.f,false,nullptr,true);
    for(int32 Frame=0;Frame<100;++Frame)
    {
        if(Frame==5||Frame==35||Frame==65)
        {const FVector NewCenter=W.Hero->GetActorLocation()+FVector(300,0,0);W.Hero->SetActorLocation(NewCenter);W.Enemy(NewCenter);}
        D->AscensionRuntime.Tick(D,.02f);
    }
    TestTrue(TEXT("Moving guardian budgets remain at most 150 percent when staggered targets enter later"),W.Mode->RunReport->GetSummary().TotalDamage<=150.01);
    TestTrue(TEXT("Moving guardians spend their finite budgets on real contacts"),W.Mode->RunReport->GetSummary().TotalDamage>0.0);

    // Named repeats remain one generation and capture transformed root damage.
    W.Reset();W.Give(TEXT("FrozenSpikes"));W.Give(RoguePowerEvolution::MakeId(TEXT("FrozenSpikes"),TEXT("SecondEruption")));
    D->ChosenAscensions.Add(TEXT("FrozenSpikes"),RoguePowerAscension::ForParent(TEXT("FrozenSpikes"))[0]->Id);E=W.Enemy(FVector(90,0,0));
    D->AscensionRuntime.Begin(D,TEXT("FrozenSpikes"),FVector::ZeroVector,FVector(300,0,0),300.f,100.f,0.f,0.f,false,nullptr,true);
    for(int32 I=0;I<100;++I)D->AscensionRuntime.Tick(D,.02f);
    TestEqual(TEXT("Named repeat schedules one captured event"),D->EvolutionEvents.Num(),1);
    if(!D->EvolutionEvents.IsEmpty())TestTrue(TEXT("Named repeat stores targets and cannot recast transformation"),D->EvolutionEvents[0].bCapturedTargets&&D->EvolutionEvents[0].bIsEcho);
    const int32 CastCount=D->AscensionRuntime.GetCommittedCastCount();D->TickEvolutionEvents(1.f);
    TestEqual(TEXT("Captured repeat cannot spawn another evolved cast"),D->AscensionRuntime.GetCommittedCastCount(),CastCount);
    TestTrue(TEXT("Repeat is consumed once"),D->EvolutionEvents.IsEmpty());

    // A transformed portion of an existing root tick remains eligible for the
    // universal Power Echo. Moving half the damage must not lose half its Echo.
    W.Reset();W.Give(TEXT("CinderTrail"));W.Hero->Stats.bPowerEcho=true;
    D->ChosenAscensions.Add(TEXT("CinderTrail"),RoguePowerAscension::ForParent(TEXT("CinderTrail"))[1]->Id);
    E=W.Enemy(FVector(120,0,0));URogueDivinity::FCinderPatch Patch;Patch.Origin=FVector::ZeroVector;Patch.Duration=4.f;Patch.Radius=60.f;D->CinderPatches.Add(Patch);
    D->AscensionRuntime.Begin(D,TEXT("CinderTrail"),FVector::ZeroVector,E->GetActorLocation(),60.f,100.f,0.f,0.f,false,E,true);
    // The autonomous trail may also emit its normal rank-one damage; identify
    // the captured 50-damage half of the explicit 100-damage fixture above.
    for(int32 I=0;I<40;++I)D->AscensionRuntime.Tick(D,.02f);
    bool CapturedMovingHalf=false;
    for(const auto& Event:D->PowerEchoEvents)for(const auto& Hit:Event.Hits)
        if(Hit.Hit.SourceId==TEXT("Power.CinderTrail")&&FMath::IsNearlyEqual(Hit.Hit.Amount,50.f*W.Hero->Stats.GetEchoDamageMultiplier(),.01f))
            CapturedMovingHalf=Hit.Hit.bIsEcho&&!Hit.Hit.bAllowEcho&&!Hit.Hit.bAllowStatus;
    TestTrue(TEXT("Traveling half-tick retains a damage-only one-generation Power Echo"),CapturedMovingHalf);

    W.Reset();W.Give(TEXT("Thunderbolt"));W.Give(TEXT("Stormchain"),2);
    D->ChosenAscensions.Add(TEXT("Thunderbolt"),RoguePowerAscension::ForParent(TEXT("Thunderbolt"))[1]->Id);E=W.Enemy(FVector(130,0,0));
    D->AscensionRuntime.Begin(D,TEXT("Thunderbolt"),FVector::ZeroVector,E->GetActorLocation(),35.f,100.f,0.f,0.f,false,E,true);
    for(int32 I=0;I<150;++I)D->AscensionRuntime.Tick(D,.02f);
    TestTrue(TEXT("Walking bolts do not repeatedly strike their previous departure target"),1000000.f-E->Health<=100.01f);
    TestTrue(TEXT("Storm's first strike and final discharge still reach its anchored target"),1000000.f-E->Health>=99.9f);

    for(const FName Parent:{FName(TEXT("EmberFan")),FName(TEXT("DivineReprisal"))})
    {
        W.Reset();W.Give(Parent);D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[1]->Id);E=W.Enemy(FVector(130,0,0));
        D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,FVector(450,0,0),250.f,100.f,0.f,0.f,false,E,true);
        for(int32 I=0;I<100;++I)D->AscensionRuntime.Tick(D,.02f);
        const auto Type=RogueDamage::TypeForSource(URogueRunReport::PowerSource(Parent));
        const float Expected=RogueDamage::ResolveAmount(Parent==TEXT("EmberFan")?145.f:280.f,
            W.Hero->Stats.DamageTypeBonuses.Get(Type),E->GetResistance(Type),0.f);
        const float Actual=1000000.f-E->Health;
        AddInfo(FString::Printf(TEXT("%s captured impact: actual %.3f, expected %.3f after resistance %.3f, committed hits %d"),
            *Parent.ToString(),Actual,Expected,E->GetResistance(Type),D->AscensionRuntime.GetDeliveredHitCount()));
        TestTrue(*FString::Printf(TEXT("%s impact is captured on real enemy ground and delivers its promised second phase (actual %.3f, expected %.3f)"),*Parent.ToString(),Actual,Expected),FMath::IsNearlyEqual(Actual,Expected,.1f));
    }

    W.Reset();W.Give(TEXT("BirdSwarm"));D->ChosenAscensions.Add(TEXT("BirdSwarm"),RoguePowerAscension::ForParent(TEXT("BirdSwarm"))[0]->Id);
    for(int32 I=0;I<8;++I)W.Enemy(FVector(130,0,0).RotateAngleAxis(I*45.f,FVector::UpVector));
    E=W.Enemy(FVector(240,0,0));D->AscensionRuntime.Begin(D,TEXT("BirdSwarm"),FVector::ZeroVector,FVector(400,0,0),200.f,100.f,0.f,0.f,false,nullptr,true);
    for(int32 I=0;I<70;++I)D->AscensionRuntime.Tick(D,.02f);
    TestTrue(TEXT("Stymphalian flight pierces beyond its selected inner-ring enemies"),E->Health<1000000.f);

    W.Reset();W.Give(TEXT("IonSparks"));W.Give(RoguePowerEvolution::MakeId(TEXT("IonSparks"),TEXT("Grounding")));
    D->ChosenAscensions.Add(TEXT("IonSparks"),RoguePowerAscension::ForParent(TEXT("IonSparks"))[0]->Id);
    auto* Source=W.Enemy(FVector::ZeroVector);E=W.Enemy(FVector(130,0,0));
    D->AscensionRuntime.Begin(D,TEXT("IonSparks"),FVector::ZeroVector,E->GetActorLocation(),24.f,100.f,0.f,0.f,false,E,true);
    for(int32 I=0;I<70;++I)D->AscensionRuntime.Tick(D,.02f);
    TestEqual(TEXT("Ion network does not damage its original departure enemy"),Source->Health,1000000.f);
    TestTrue(TEXT("Grounding electrifies the original enemy after another target is hit"),Source->GetStatusRemaining(ERogueStatusEffect::Electrified)>0.f);
    TestEqual(TEXT("Grounding does not silently electrify every network endpoint"),E->GetStatusRemaining(ERogueStatusEffect::Electrified),0.f);

    W.Reset();W.Give(TEXT("DivineReprisal"));W.Give(RoguePowerEvolution::MakeId(TEXT("DivineReprisal"),TEXT("Crossfire")));
    D->ChosenAscensions.Add(TEXT("DivineReprisal"),RoguePowerAscension::ForParent(TEXT("DivineReprisal"))[0]->Id);
    W.Enemy(FVector(650,0,0));E=W.Enemy(FVector(690,0,0));
    D->AscensionRuntime.Begin(D,TEXT("DivineReprisal"),FVector::ZeroVector,FVector(450,0,0),24.f,100.f,0.f,0.f,false,nullptr,true);
    for(int32 I=0;I<70;++I)D->AscensionRuntime.Tick(D,.02f);
    TestTrue(TEXT("Crossfire retains its full 700-range target selection"),E->Health<1000000.f);

    for(const FName Parent:{FName(TEXT("BirdSwarm")),FName(TEXT("CinderTrail")),FName(TEXT("PestilentBloom")),FName(TEXT("GraniteRing"))})
    {
        W.Reset();W.Give(Parent);
        const TCHAR* Key=Parent==TEXT("BirdSwarm")?TEXT("Hamstring"):Parent==TEXT("CinderTrail")?TEXT("ClingingAsh"):Parent==TEXT("PestilentBloom")?TEXT("Wither"):TEXT("Resonance");
        W.Give(RoguePowerEvolution::MakeId(Parent,Key));D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[1]->Id);E=W.Enemy(FVector(150,0,0));
        D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,E->GetActorLocation(),200.f,100.f,0.f,0.f,false,E,true);
        for(int32 I=0;I<240;++I)D->AscensionRuntime.Tick(D,.02f);
        TestEqual(*FString::Printf(TEXT("%s retains its original upgrade slow duration"),*Parent.ToString()),E->GetSlowRemaining(),Parent==TEXT("GraniteRing")?2.f:1.f);
    }
    W.Reset();W.Give(TEXT("Thornlash"));D->ChosenAscensions.Add(TEXT("Thornlash"),RoguePowerAscension::ForParent(TEXT("Thornlash"))[0]->Id);
    E=W.Enemy(FVector(130,0,0));E->Initialize(5,1.f);E->Health=E->MaxHealth=1000000.f;
    D->AscensionRuntime.Begin(D,TEXT("Thornlash"),FVector::ZeroVector,E->GetActorLocation(),200.f,100.f,0.f,0.f,false,E,true);
    for(int32 I=0;I<70;++I)D->AscensionRuntime.Tick(D,.02f);
    TestEqual(TEXT("Thornlash retains its shortened major-boss slow duration"),E->GetSlowRemaining(),.6f);

    W.Reset();W.Give(TEXT("PestilentBloom"));D->ChosenAscensions.Add(TEXT("PestilentBloom"),RoguePowerAscension::ForParent(TEXT("PestilentBloom"))[1]->Id);
    D->AscensionRuntime.Begin(D,TEXT("PestilentBloom"),FVector::ZeroVector,FVector(200,0,0),100.f,100.f,0.f,0.f,false,nullptr,true);
    D->AscensionRuntime.Tick(D,.65f);
    TestTrue(TEXT("Rootgarden retains its living flower footprint between half-second damage ticks"),D->AscensionRuntime.ContainsFootprint(TEXT("PestilentBloom"),FVector(255,15,0)));

    // Initialize settings only on this transient fixture instance. Directly set
    // its value so neither a player preference file nor another world changes.
    auto* Instance=W.World->GetGameInstance();Instance->Init();
    if(auto* Settings=Instance->GetSubsystem<URogueSettings>())
    {
        for(const FName Parent:{FName(TEXT("Thunderbolt")),FName(TEXT("Thornlash")),FName(TEXT("PestilentBloom")),FName(TEXT("StoneWard"))})for(int32 Branch=0;Branch<2;++Branch)
        {
            double Baseline=-1.0;int32 BaselineHits=-1;
            for(float Strength:{0.f,.2f,1.f})
            {
                Settings->CombatEffectsScale=Strength;W.Reset();W.Give(Parent);D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[Branch]->Id);
                for(int32 I=0;I<8;++I)W.Enemy(FVector(130,0,0).RotateAngleAxis(I*45.f,FVector::UpVector));
                TestEqual(TEXT("Transient effects setting reaches the production visual boundary"),ARogueHero::EffectsStrength(W.Mode),Strength);
                D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,FVector(260,0,0),200.f,100.f,0.f,0.f,false,W.Mode->Enemies[0],true);
                for(int32 I=0;I<240;++I)D->AscensionRuntime.Tick(D,.02f);
                const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;const int32 Hits=D->AscensionRuntime.GetDeliveredHitCount();
                if(Baseline<0.0){Baseline=Damage;BaselineHits=Hits;}
                TestEqual(*FString::Printf(TEXT("%s branch %d damage is independent of effects strength %.1f"),*Parent.ToString(),Branch+1,Strength),Damage,Baseline);
                TestEqual(TEXT("Reduced or disabled art cannot alter delivered contact count"),Hits,BaselineHits);
            }
        }
    }
    else AddError(TEXT("Transient settings subsystem was not available for reduced-effects parity"));
    Instance->Shutdown();
    return true;
}
#endif
