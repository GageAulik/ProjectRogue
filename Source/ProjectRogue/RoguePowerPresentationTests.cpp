#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueVFX.h"
#include "RogueSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePresentationTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;UGameInstance* Instance=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);Instance->Init();
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->StartRun();
        // Coordinate-only delivery fixtures use their own paths, not generated terrain.
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        Mode->MaximumEnemies=0;Mode->Phase=ERoguePhase::Playing;Mode->Hero->SetActorLocation(FVector::ZeroVector);
        Mode->Hero->Stats=FRogueStats();Mode->Level=1;Mode->bVictoryPending=false;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->RunReport->BeginRun(Mode);Mode->Divinity->Reset();
    }
    ~FWorld(){Instance->Shutdown();World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    ARogueEnemy* Enemy(FVector At)
    {auto* E=World->SpawnActor<ARogueEnemy>(At,FRotator::ZeroRotator);E->Initialize(0,1.f);E->Health=E->MaxHealth=1000000.f;E->CollisionRadius=12.f;E->SetActorTickEnabled(false);Mode->Enemies.Add(E);return E;}
};
bool Companion(FName Id)
{
    return Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack")||Id==TEXT("ArmyOfForgotten")||Id==TEXT("ProcessionOfStyx");
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePresentationCatalogTest,"ProjectRogue.Presentation.NonSummonCatalogCoverage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePresentationCatalogTest::RunTest(const FString& Parameters)
{
    TSet<FName> Parents;int32 Branches=0;
    for(const auto& Power:URogueDivinity::GetDefinitions())if(URogueDivinity::GetCategory(Power.Id)==ERoguePowerCategory::Power&&!RoguePresentationTests::Companion(Power.Id))
    {Parents.Add(Power.Id);TestNotNull(*FString::Printf(TEXT("Live visual family for %s"),*Power.Id.ToString()),ARogueVFXSystem::FindPower(Power.Id));}
    for(const auto& Evolution:RoguePowerAscension::GetDefinitions())if(Parents.Contains(Evolution.ParentId))++Branches;
    TestEqual(TEXT("The scope is thirty live non-companion Powers"),Parents.Num(),30);
    TestEqual(TEXT("The scope includes all forty-six non-companion Evolution branches"),Branches,46);
    TestTrue(TEXT("Funeral Rites and projectile-based Moon Scythe remain in the visual audit"),Parents.Contains(TEXT("FuneralRites"))&&Parents.Contains(TEXT("MoonScythe")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRoadPresentationTest,"ProjectRogue.Presentation.RoadVisualClockPreservesEarnedDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRoadPresentationTest::RunTest(const FString& Parameters)
{
    double ReferenceDamage=-1.;int32 ReferenceCasts=-1,ReferenceHits=-1;
    for(float Strength:{1.f,.2f,0.f})for(int32 Partition:{0,1,2})
    {
        RoguePresentationTests::FWorld W;auto* D=W.Mode->Divinity.Get();auto* V=ARogueVFXSystem::Get(W.World);
        auto* Settings=W.Instance->GetSubsystem<URogueSettings>();if(!TestNotNull(TEXT("Transient fixture has settings"),Settings))return false;
        TestFalse(TEXT("Presentation regression cannot persist user settings"),Settings->bPersistent);Settings->CombatEffectsScale=Strength;
        W.Mode->BoonRanks[D->FindPower(TEXT("CinderTrail"))]=3;
        D->ChosenAscensions.Add(TEXT("CinderTrail"),RoguePowerAscension::ForParent(TEXT("CinderTrail"))[0]->Id);
        D->PowerCadenceInvestment.Add(TEXT("CinderTrail"),120.0);
        D->bCinderTracking=true;D->CinderLastPosition=W.Mode->Hero->GetActorLocation();
        const auto Profile=D->GetCinderTrailProfile();
        for(int32 I=0;I<4;++I)
        {auto& P=D->CinderPatches.AddDefaulted_GetRef();P.VisualKey=FName(*FString::Printf(TEXT("TestRoad%d"),I));P.Origin=FVector(I*80.f,0,0);P.Radius=Profile.Radius;P.Duration=8.f;P.VisualDistance=I*80.f;}
        for(int32 I=0;I<8;++I)W.Enemy(FVector(I*32.f,0,0));
        if(Partition==2)for(int32 I=0;I<ARogueVFXSystem::MaximumSprites;++I)ARogueVFXSystem::Impact(W.World,ERogueVFXSchool::Zeus,FVector::ZeroVector,20.f);
        const int32 Frames=Partition==0?1:Partition==1?173:21;
        for(int32 I=0;I<Frames;++I)
        {const float Dt=.173f/Frames;D->TickCinderTrail(Dt);D->AscensionRuntime.Tick(D,Dt);V->Tick(Dt);}
        const int32 Casts=D->AscensionRuntime.GetCommittedCastCount();
        TestTrue(TEXT("Every earned high-speed offensive emission still commits"),Casts>2);
        for(const auto& Cast:D->AscensionRuntime.GetSnapshots())TestTrue(TEXT("Road's damage stays one tenth of its current parent tick"),FMath::IsNearlyEqual(Cast.SourceDamage,Profile.DamagePerTick*.1f,.0001f));
        // Stop scheduling new releases, then let every already earned contact
        // complete. Different partitions may have different in-flight ages.
        D->ChosenAscensions.Remove(TEXT("CinderTrail"));D->AscensionRuntime.Tick(D,2.f);
        const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;const int32 Hits=D->AscensionRuntime.GetDeliveredHitCount();
        if(ReferenceDamage<0){ReferenceDamage=Damage;ReferenceCasts=Casts;ReferenceHits=Hits;}
        TestTrue(TEXT("Burst, 1 ms and 120 Hz partitions preserve parent plus Evolution damage"),FMath::IsNearlyEqual(Damage,ReferenceDamage,.01));
        TestEqual(TEXT("Frame partition and visual strength preserve offensive release count"),Casts,ReferenceCasts);
        TestEqual(TEXT("Frame partition and a saturated visual pool preserve real contact count"),Hits,ReferenceHits);
        for(const auto& Sprite:V->GetActiveSprites())TestFalse(TEXT("Road never emits repeated Phoenix portraits"),Sprite.VisualId==TEXT("Phoenix"));
        if(Strength>0)
        {
            TestEqual(TEXT("The full trail uses one renderer union with four live capsules"),V->GetMoltenRiverSnapshot().Nodes,4);
            TestTrue(TEXT("A high-speed damage source retains the slow real-time visual clock"),FMath::IsNearlyEqual(V->GetMoltenRiverSnapshot().VisualAge,.173f,.0001f));
            const auto Before=V->GetMoltenRiverSnapshot();W.Mode->Phase=ERoguePhase::Paused;V->Tick(30.f);D->Tick(30.f);
            TestEqual(TEXT("Menus freeze the molten current clock"),V->GetMoltenRiverSnapshot().VisualAge,Before.VisualAge);
            const FVector Offset(-32768,32768,0);W.Mode->Hero->ApplyWorldOffset(Offset,true);D->ApplyWorldOffset(Offset);V->ApplyWorldOffset(Offset,true);
            TestTrue(TEXT("Rebasing preserves the river surface and its visual age"),V->GetMoltenRiverSnapshot().Center.Equals(Before.Center+Offset,.01)&&V->GetMoltenRiverSnapshot().VisualAge==Before.VisualAge);
            W.Mode->Phase=ERoguePhase::Playing;D->TickCinderTrail(9.f);V->Tick(0.f);
            TestEqual(TEXT("Stationary fire expires without leaving a river surface"),V->GetMoltenRiverSnapshot().Nodes,0);
        }
        D->Reset();TestEqual(TEXT("Run reset clears the dedicated river renderer"),V->GetMoltenRiverSnapshot().Nodes,0);
    }
    for(FName Parent:{FName(TEXT("PestilentBloom")),FName(TEXT("EmberFan")),FName(TEXT("FuneralRites"))})
    {
        RoguePresentationTests::FWorld W;auto* D=W.Mode->Divinity.Get();auto* V=ARogueVFXSystem::Get(W.World);
        W.Mode->BoonRanks[D->FindPower(Parent)]=3;D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[0]->Id);
        auto* Target=W.Enemy(FVector(90.f,0,0));
        TestTrue(TEXT("Stable-body cancellation fixture begins a real cast"),D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,Target->GetActorLocation(),140.f,100.f,0.f,0.f,false,Target));
        D->AscensionRuntime.Tick(D,.5f);V->Tick(.5f);
        TestTrue(*FString::Printf(TEXT("%s has a visible stable body before cancellation"),*Parent.ToString()),V->GetSnapshot().ActiveCount>0);
        const double DamageBefore=W.Mode->RunReport->GetSummary().TotalDamage;
        D->AscensionRuntime.Reset(D);V->Tick(0.f);
        TestEqual(*FString::Printf(TEXT("%s cancellation retires shared bodies immediately"),*Parent.ToString()),V->GetSnapshot().ActiveCount,0);
        TestEqual(TEXT("Cancelling presentation never delivers extra damage"),W.Mode->RunReport->GetSummary().TotalDamage,DamageBefore);
    }
    struct FLayerCase { FName Parent;int32 Branch; };
    for(const FLayerCase Layer:{FLayerCase{TEXT("StoneWard"),2},FLayerCase{TEXT("Thunderbolt"),1},FLayerCase{TEXT("Thunderbolt"),2}})
    {
        double Reference=-1.;int32 ReferenceLayerHits=-1;
        for(float Strength:{1.f,0.f})for(int32 Partition:{60,120})
        {
            RoguePresentationTests::FWorld W;auto* D=W.Mode->Divinity.Get();auto* V=ARogueVFXSystem::Get(W.World);
            W.Instance->GetSubsystem<URogueSettings>()->CombatEffectsScale=Strength;
            W.Mode->BoonRanks[D->FindPower(Layer.Parent)]=3;W.Mode->BoonRanks[D->FindPower(TEXT("Stormchain"))]=3;
            D->ChosenAscensions.Add(Layer.Parent,RoguePowerAscension::ForParent(Layer.Parent)[Layer.Branch-1]->Id);
            D->PowerCadenceInvestment.Add(Layer.Parent,60.);
            for(int32 I=0;I<8;++I)W.Enemy(FVector(120.f,0,0).RotateAngleAxis(I*45.f,FVector::UpVector));
            for(int32 Cast=0;Cast<8;++Cast)TestTrue(TEXT("Overlap regression commits all eight earned attacks"),
                D->AscensionRuntime.Begin(D,Layer.Parent,FVector::ZeroVector,FVector(120.f,0,0),150.f,100.f,0.f,0.f,false,W.Mode->Enemies[0]));
            // Retire the source emitter, then resolve these committed physical
            // attacks. Rendering aggregation cannot alter their target sets.
            D->ChosenAscensions.Remove(Layer.Parent);
            for(int32 Frame=0;Frame<Partition;++Frame)
            {
                const float Dt=1.f/Partition;D->AscensionRuntime.Tick(D,Dt);V->Tick(Dt);
                const int32 Bound=Layer.Parent==TEXT("StoneWard")?16:60;
                TestTrue(TEXT("Coincident high-investment layers remain inside their presentation-only renderer budget"),V->GetSnapshot().ActiveCount<=Bound);
                for(const auto& Sprite:V->GetActiveSprites())
                {
                    if(Layer.Parent==TEXT("StoneWard"))TestFalse(TEXT("Stone shockwaves never clone upright monolith/rock portraits"),Sprite.VisualId==TEXT("Monolith")||Sprite.VisualId==TEXT("Boulder"));
                    else if(Sprite.Row==1)TestTrue(TEXT("Electrical discharges retain compact impact art"),Sprite.Size.X<=60.f&&Sprite.Size.Y<=60.f);
                }
            }
            const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;const int32 Hits=D->AscensionRuntime.GetDeliveredHitCount();
            if(Reference<0){Reference=Damage;ReferenceLayerHits=Hits;}
            TestTrue(TEXT("Overlap fixture actually delivers offensive damage"),Damage>0.);
            TestTrue(TEXT("Full/disabled visuals and 60/120 Hz partitions preserve all committed damage"),FMath::IsNearlyEqual(Damage,Reference,.01));
            TestEqual(TEXT("Visual coalescing preserves every independently earned enemy contact"),Hits,ReferenceLayerHits);
            TestEqual(TEXT("No offensive releases are discarded by the visual layer budget"),D->AscensionRuntime.GetCommittedCastCount(),8);
            TestEqual(TEXT("All representatives expire with their real contacts"),V->GetSnapshot().ActiveCount,0);
        }
    }
    double ContactReference=-1.;int32 ContactCountReference=-1;
    for(float Strength:{1.f,0.f})
    {
        RoguePresentationTests::FWorld W;auto* D=W.Mode->Divinity.Get();auto* V=ARogueVFXSystem::Get(W.World);
        W.Instance->GetSubsystem<URogueSettings>()->CombatEffectsScale=Strength;
        W.Mode->BoonRanks[D->FindPower(TEXT("StoneWard"))]=3;W.Mode->BoonRarities[D->FindPower(TEXT("StoneWard"))]=ERogueRarity::Legendary;
        D->ChosenAscensions.Add(TEXT("StoneWard"),RoguePowerAscension::ForParent(TEXT("StoneWard"))[1]->Id);
        W.Mode->Hero->Stats.AreaMultiplier=3.f;
        const float Orbit=D->GetPanSnapshot().StoneOrbitRadius;
        for(int32 I=0;I<12;++I)W.Enemy(FVector(Orbit,0,0).RotateAngleAxis(I*30.f,FVector::UpVector));
        for(int32 Frame=0;Frame<60;++Frame)
        {
            D->TickPan(1.f/60.f);V->Tick(1.f/60.f);
            int32 ContactFragments=0;for(const auto& Sprite:V->GetActiveSprites())if(Sprite.VisualId==TEXT("StoneWard.Contact"))
            {++ContactFragments;TestTrue(TEXT("Physical Stone contact art stays compact despite large earned hit radius"),Sprite.Size.X<=48.f&&Sprite.Size.Y<=48.f);}
            TestTrue(TEXT("Real overlapping orbit contacts retain at most twelve fragment representatives"),ContactFragments<=12);
        }
        const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;const int32 Contacts=D->GetPanSnapshot().StoneImpactCount;
        if(ContactReference<0){ContactReference=Damage;ContactCountReference=Contacts;}
        TestTrue(TEXT("Physical high-area monolith fixture actually hits enemies"),Damage>0.&&Contacts>0);
        TestTrue(TEXT("Compact/coalesced StoneShatter visuals preserve actual orbit contact damage"),FMath::IsNearlyEqual(Damage,ContactReference,.01));
        TestEqual(TEXT("Physical contact count is independent of fragment presentation"),Contacts,ContactCountReference);
    }
    return true;
}
#endif
