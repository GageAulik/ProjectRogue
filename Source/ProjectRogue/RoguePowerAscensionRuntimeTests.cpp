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

    // Inspect every raw delivered packet through the existing one-generation
    // Echo capture. This checks each branch's actual damage boundary, not just
    // its committed metadata or an aggregate that could hide amplified hits.
    int32 FractionalBranches=0;
    for(const auto& Definition:RoguePowerAscension::GetDefinitions())
    {
        const FName Id=Definition.ParentId;
        if(Id==TEXT("MoonScythe")||Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack"))continue;
        int32 ReferenceParts=0,ReferenceHits=0;float ReferenceDuration=0.f;double ReferenceDamage=0.,ReferenceEcho=0.;
        for(float ParentDamage:{100.f,200.f})
        {
            W.Reset();W.Give(Id);W.Hero->Stats.bPowerEcho=true;D->ChosenAscensions.Add(Id,Definition.Id);
            for(int32 Ring=1;Ring<=2;++Ring)for(int32 I=0;I<6;++I)
            {auto* Enemy=W.Enemy(FVector(90.f*Ring,0,0).RotateAngleAxis(I*60.f,FVector::UpVector));Enemy->Health=Enemy->MaxHealth=10000.f;}
            if(Id==TEXT("CinderTrail"))
            {URogueDivinity::FCinderPatch Patch;Patch.Origin=FVector(90,0,0);Patch.Radius=100.f;Patch.Duration=8.f;D->CinderPatches.Add(Patch);}
            if(!TestTrue(TEXT("Every fractional branch commits its matching parent packet"),D->AscensionRuntime.Begin(D,Id,FVector::ZeroVector,FVector(180,0,0),250.f,ParentDamage,0,0,false,W.Mode->Enemies[0],true)))return false;
            const auto Snapshot=D->AscensionRuntime.GetSnapshots()[0];
            const float ExpectedHit=ParentDamage*.1f/(Id==TEXT("SacredGround")?12.f:1.f);
            TestTrue(*FString::Printf(TEXT("%s captures ten percent of one current parent component"),*Definition.Name),FMath::IsNearlyEqual(Snapshot.SourceDamage,ExpectedHit,.00001f));
            // Those two families autonomously commit additional casts on Tick.
            // Isolate this already-committed packet without removing its parts.
            if(Id==TEXT("StoneWard")||Id==TEXT("CinderTrail"))D->ChosenAscensions.Remove(Id);
            for(int32 Frame=0;Frame<300;++Frame)D->AscensionRuntime.Tick(D,.02f);
            int32 Packets=0;double EchoTotal=0.;
            for(const auto& Event:D->PowerEchoEvents)for(const auto& Captured:Event.Hits)
            {
                ++Packets;EchoTotal+=Captured.Hit.Amount;
                TestTrue(*FString::Printf(TEXT("%s every real contact uses the parent fraction exactly once"),*Definition.Name),
                    Captured.Hit.SourceId==URogueRunReport::PowerSource(Id)&&FMath::IsNearlyEqual(Captured.Hit.Amount,ExpectedHit*W.Hero->Stats.GetEchoDamageMultiplier(),.00001f));
                TestTrue(TEXT("Captured fractional Echoes cannot reapply statuses, equipment procs or recurse"),
                    Captured.Hit.bIsEcho&&!Captured.Hit.bAllowEcho&&!Captured.Hit.bAllowStatus&&!Captured.Hit.bAllowEquipmentProcs&&Captured.Hit.BleedDPS==0.f&&Captured.Hit.Status.Effect==ERogueStatusEffect::None);
            }
            TestTrue(TEXT("Every branch delivers observable fractional contacts"),Packets>0);
            TestEqual(TEXT("Every primary contact is represented by one captured damage packet"),Packets,D->AscensionRuntime.GetDeliveredHitCount());
            TestTrue(TEXT("The inspected root ends without any autonomous extra commitments"),D->AscensionRuntime.GetSnapshots().IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==1);
            const double Actual=W.Mode->RunReport->GetSummary().TotalDamage;
            if(ParentDamage==100.f)
            {ReferenceParts=Snapshot.Parts;ReferenceHits=Packets;ReferenceDuration=Snapshot.Duration;ReferenceDamage=Actual;ReferenceEcho=EchoTotal;}
            else
            {
                TestEqual(TEXT("Doubling parent damage never alters the branch's geometry count"),Snapshot.Parts,ReferenceParts);
                TestEqual(TEXT("Doubling parent damage preserves the branch's duration"),Snapshot.Duration,ReferenceDuration);
                TestEqual(TEXT("Doubling parent damage preserves actual coverage and contact count"),Packets,ReferenceHits);
                TestTrue(TEXT("Doubling the parent exactly doubles the captured damaging output"),FMath::IsNearlyEqual(EchoTotal,ReferenceEcho*2.,.001));
                TestTrue(TEXT("Actual Life removed also doubles, within float Life-pool precision"),FMath::IsNearlyEqual(Actual,ReferenceDamage*2.,FMath::Max(.01,.002*Packets)));
            }
            const int32 Casts=D->AscensionRuntime.GetCommittedCastCount();
            D->TickPowerEchoes(1.f);D->TickPowerEchoes(1.f);
            TestTrue(TEXT("Delivered Echoes are consumed without creating another cast or Echo"),D->PowerEchoEvents.IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==Casts);
        }
        ++FractionalBranches;
    }
    TestEqual(TEXT("Every one of the 44 runtime branches has exact per-hit fractional coverage"),FractionalBranches,44);

    // A later real parent specialization changes new casts without rewriting a
    // committed attack or granting an extra multiplier for purchase count.
    W.Reset();W.Give(TEXT("Thunderbolt"));D->ChosenAscensions.Add(TEXT("Thunderbolt"),RoguePowerAscension::ForParent(TEXT("Thunderbolt"))[0]->Id);
    auto* SnapshotVictim=W.Enemy(FVector(130,0,0));const float BeforeUpgrade=D->GetPowerDamageMultiplier(TEXT("Thunderbolt"));
    D->AscensionRuntime.Begin(D,TEXT("Thunderbolt"),FVector::ZeroVector,SnapshotVictim->GetActorLocation(),35.f,100.f,0,0,false,SnapshotVictim,false);
    W.Give(TEXT("PowerMight.Thunderbolt"));const float AfterUpgrade=D->GetPowerDamageMultiplier(TEXT("Thunderbolt"));
    TestTrue(TEXT("The snapshot fixture purchases a real damage specialization"),AfterUpgrade>BeforeUpgrade);
    D->AscensionRuntime.Begin(D,TEXT("Thunderbolt"),FVector::ZeroVector,SnapshotVictim->GetActorLocation(),35.f,100.f,0,0,false,SnapshotVictim,false);
    const auto Committed=D->AscensionRuntime.GetSnapshots();
    TestTrue(TEXT("The in-flight cast keeps the old parent fraction and the new cast captures the upgrade once"),Committed.Num()==2&&
        FMath::IsNearlyEqual(Committed[0].SourceDamage,10.f*BeforeUpgrade,.00001f)&&FMath::IsNearlyEqual(Committed[1].SourceDamage,10.f*AfterUpgrade,.00001f));

    // Independently sourced periodic payloads inherit one fractional conversion.
    // Their actual damage ticks retain normal type bonuses and resistance.
    for(const FName Parent:{FName(TEXT("EmberFan")),FName(TEXT("CinderTrail")),FName(TEXT("SearingBrand")),FName(TEXT("PestilentBloom"))})
    {
        W.Reset();W.Give(Parent);D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[0]->Id);
        auto* Victim=W.Enemy(FVector(90,0,0));Victim->Health=Victim->MaxHealth=1000.f;
        if(Parent==TEXT("CinderTrail")){URogueDivinity::FCinderPatch Patch;Patch.Origin=Victim->GetActorLocation();Patch.Radius=100.f;Patch.Duration=8.f;D->CinderPatches.Add(Patch);}
        const float ParentDPS=((Parent==TEXT("SearingBrand")?3.f:2.f)+2.f*D->GetValue(Parent))*D->DamageScale()*D->GetPowerDamageMultiplier(Parent);
        D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,Victim->GetActorLocation(),180.f,100.f,0,0,false,Victim,true);
        if(Parent==TEXT("CinderTrail"))D->ChosenAscensions.Remove(Parent);
        for(int32 Frame=0;Frame<300;++Frame)D->AscensionRuntime.Tick(D,.02f);
        const auto Effect=Parent==TEXT("PestilentBloom")?ERogueStatusEffect::Decay:ERogueStatusEffect::Burning;
        const auto Type=Effect==ERogueStatusEffect::Decay?ERogueDamageType::Magic:ERogueDamageType::Fire;
        TestTrue(TEXT("The transformed hit retains its parent periodic effect"),Victim->GetStatusRemaining(Effect)>0.f);
        const float Before=Victim->Health;Victim->Tick(.5f);
        const float Expected=RogueDamage::ResolveAmount(ParentDPS*.1f*.5f,W.Hero->Stats.DamageTypeBonuses.Get(Type),Victim->GetResistance(Type),0.f);
        TestTrue(*FString::Printf(TEXT("%s periodic damage applies its parent fraction once"),*Parent.ToString()),FMath::IsNearlyEqual(Before-Victim->Health,Expected,.002f));
    }
    W.Reset();W.Give(TEXT("Thornlash"));W.Give(RoguePowerEvolution::MakeId(TEXT("Thornlash"),TEXT("Barbs")));
    D->ChosenAscensions.Add(TEXT("Thornlash"),RoguePowerAscension::ForParent(TEXT("Thornlash"))[0]->Id);
    auto* BleedingVictim=W.Enemy(FVector(130,0,0));BleedingVictim->Health=BleedingVictim->MaxHealth=1000.f;
    D->AscensionRuntime.Begin(D,TEXT("Thornlash"),FVector::ZeroVector,BleedingVictim->GetActorLocation(),180.f,100.f,0,30.f,false,BleedingVictim,true);
    for(int32 Frame=0;Frame<150;++Frame)D->AscensionRuntime.Tick(D,.02f);
    const float BeforeBleed=BleedingVictim->Health;BleedingVictim->Tick(.5f);
    // Parent Bleed 30 becomes 3 DPS; Barbs adds 20% of the already converted
    // 10-damage strike (=2 DPS), without receiving a second .1 conversion.
    TestTrue(TEXT("Independent parent Bleed and hit-derived Barbs each scale once"),FMath::IsNearlyEqual(BeforeBleed-BleedingVictim->Health,2.5f,.002f));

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
    const int32 RebasedFrames=FMath::CeilToInt(D->AscensionRuntime.GetSnapshots()[0].Duration/.02f)+1;
    for(int32 I=0;I<RebasedFrames;++I)D->AscensionRuntime.Tick(D,.02f);
    TestTrue(TEXT("Rebased spiral contacts still damage their original enemy"),E->Health<1000000.f);
    TestTrue(TEXT("Finished cast releases its runtime state"),D->AscensionRuntime.GetSnapshots().IsEmpty());
    D->Reset();TestEqual(TEXT("Run reset clears diagnostic counters"),D->AscensionRuntime.GetDeliveredHitCount(),0);

    // Every pillar keeps its own contact. Its damage is ten percent of one
    // unevolved Sacred Ground pulse share captured at commitment.
    W.Reset();W.Give(TEXT("SacredGround"));D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[1]->Id);
    for(int32 I=0;I<16;++I){auto* Victim=W.Enemy(FVector((I%4-1.5f)*30.f,(I/4-1.5f)*30.f,0));Victim->Health=Victim->MaxHealth=10000.f;}
    D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,FVector::ZeroVector,100.f,100.f,0.f,0.f,false,nullptr,true);
    TestEqual(TEXT("Fractional damage retains all twelve impact, link and follow-up sequences"),D->AscensionRuntime.GetSnapshots()[0].Parts,36);
    TestEqual(TEXT("Pillars capture ten percent of the sixteen-target parent pulse share"),D->AscensionRuntime.GetSnapshots()[0].SourceDamage,10.f/16.f);
    for(int32 I=0;I<150;++I)D->AscensionRuntime.Tick(D,.02f);
    const auto PillarDamageType=RogueDamage::TypeForSource(TEXT("Power.SacredGround"));
    // The report records health lost after the fixture enemies' normal Magic
    // resistance; the captured parent share above remains pre-resistance.
    const float PillarResolvedHit=RogueDamage::ResolveAmount(10.f/16.f,W.Hero->Stats.DamageTypeBonuses.Get(PillarDamageType),W.Mode->Enemies[0]->GetResistance(PillarDamageType));
    const double PillarExpectedDamage=D->AscensionRuntime.GetDeliveredHitCount()*double(PillarResolvedHit);
    AddInfo(FString::Printf(TEXT("Pillar captured share: actual %.3f, expected %.3f from %d contacts after resistance %.3f"),W.Mode->RunReport->GetSummary().TotalDamage,PillarExpectedDamage,D->AscensionRuntime.GetDeliveredHitCount(),W.Mode->Enemies[0]->GetResistance(PillarDamageType)));
    TestTrue(TEXT("Every overlapping pillar contact pays its captured ten-percent parent pulse share"),FMath::IsNearlyEqual(W.Mode->RunReport->GetSummary().TotalDamage,PillarExpectedDamage,.1));
    TestTrue(TEXT("Sanctuary evolution actually reaches nearby enemies"),W.Mode->RunReport->GetSummary().TotalDamage>0.0);

    // Guardians retain a finite once-per-target hit set for each real attack
    // while following the player; later distinct charges can strike again.
    W.Reset();W.Give(TEXT("SacredGround"));D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[0]->Id);
    W.Enemy(FVector::ZeroVector);
    D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,FVector::ZeroVector,100.f,100.f,0.f,0.f,false,nullptr,true);
    for(int32 Frame=0;Frame<100;++Frame)
    {
        if(Frame==5||Frame==35||Frame==65)
        {const FVector NewCenter=W.Hero->GetActorLocation()+FVector(300,0,0);W.Hero->SetActorLocation(NewCenter);W.Enemy(NewCenter);}
        D->AscensionRuntime.Tick(D,.02f);
    }
    TestTrue(TEXT("Each of twelve guardians and twelve sweeps hits each of four targets at most once"),D->AscensionRuntime.GetDeliveredHitCount()<=24*4&&W.Mode->RunReport->GetSummary().TotalDamage<=24.0*4.0*10.0+.1);
    TestTrue(TEXT("Moving guardians deliver real contacts"),W.Mode->RunReport->GetSummary().TotalDamage>0.0);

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

    // Every additional pursuer attack remains eligible for the universal Power
    // Echo, while each captured Echo stays damage-only and non-recursive.
    W.Reset();W.Give(TEXT("CinderTrail"));W.Hero->Stats.bPowerEcho=true;
    D->ChosenAscensions.Add(TEXT("CinderTrail"),RoguePowerAscension::ForParent(TEXT("CinderTrail"))[1]->Id);
    E=W.Enemy(FVector(120,0,0));URogueDivinity::FCinderPatch Patch;Patch.Origin=FVector::ZeroVector;Patch.Duration=4.f;Patch.Radius=60.f;D->CinderPatches.Add(Patch);
    D->AscensionRuntime.Begin(D,TEXT("CinderTrail"),FVector::ZeroVector,E->GetActorLocation(),60.f,100.f,0.f,0.f,false,E,true);
    // The autonomous trail may also emit its normal rank-one damage; identify
    // the captured 10-damage pursuer in the explicit 100-damage fixture above.
    for(int32 I=0;I<40;++I)D->AscensionRuntime.Tick(D,.02f);
    bool CapturedPursuer=false;
    for(const auto& Event:D->PowerEchoEvents)for(const auto& Hit:Event.Hits)
        if(Hit.Hit.SourceId==TEXT("Power.CinderTrail")&&FMath::IsNearlyEqual(Hit.Hit.Amount,10.f*W.Hero->Stats.GetEchoDamageMultiplier(),.01f))
            CapturedPursuer=Hit.Hit.bIsEcho&&!Hit.Hit.bAllowEcho&&!Hit.Hit.bAllowStatus;
    TestTrue(TEXT("Each pursuing ember retains a damage-only one-generation Power Echo"),CapturedPursuer);

    W.Reset();W.Give(TEXT("Thunderbolt"));W.Give(TEXT("Stormchain"),2);
    D->ChosenAscensions.Add(TEXT("Thunderbolt"),RoguePowerAscension::ForParent(TEXT("Thunderbolt"))[1]->Id);E=W.Enemy(FVector(130,0,0));
    D->AscensionRuntime.Begin(D,TEXT("Thunderbolt"),FVector::ZeroVector,E->GetActorLocation(),35.f,100.f,0.f,0.f,false,E,true);
    const int32 StormFrames=FMath::CeilToInt(D->AscensionRuntime.GetSnapshots()[0].Duration/.02f)+1;
    for(int32 I=0;I<StormFrames;++I)D->AscensionRuntime.Tick(D,.02f);
    const auto StormType=RogueDamage::TypeForSource(TEXT("Power.Thunderbolt"));
    const float StormExpected=RogueDamage::ResolveAmount(200.f,W.Hero->Stats.DamageTypeBonuses.Get(StormType),E->GetResistance(StormType),0.f);
    TestTrue(TEXT("Ten storm waves and their discharges each deal one ten-percent parent strike"),FMath::IsNearlyEqual(1000000.f-E->Health,StormExpected,1.f));
    TestTrue(TEXT("Finite storm waves finish without recursive casts"),D->AscensionRuntime.GetSnapshots().IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==1);

    for(const FName Parent:{FName(TEXT("EmberFan")),FName(TEXT("DivineReprisal"))})
    {
        W.Reset();W.Give(Parent);D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[1]->Id);E=W.Enemy(FVector(130,0,0));
        D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,FVector(450,0,0),250.f,100.f,0.f,0.f,false,E,true);
        for(int32 I=0;I<100;++I)D->AscensionRuntime.Tick(D,.02f);
        const auto Type=RogueDamage::TypeForSource(URogueRunReport::PowerSource(Parent));
        const float Expected=RogueDamage::ResolveAmount(Parent==TEXT("EmberFan")?50.f:40.f,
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAscensionUnleashedTest,"ProjectRogue.Evolution.UnleashedAttackOwnershipAndScaling",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAscensionUnleashedTest::RunTest(const FString& Parameters)
{
    RogueAscensionDeliveryTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    W.Arena->Destroy();
    FString Metrics=TEXT("Evolution,Scenario,SourceDamage,Parts,Hits,MeasuredDamage,NormalizedRootHits\n");
    // A lone enemy and a moving boss must receive meaningful attacks from every
    // branch, rather than merely prove that a crowded fixture can touch one VFX.
    for(const auto& Definition:RoguePowerAscension::GetDefinitions())
    {
        const FName Id=Definition.ParentId;
        if(Id==TEXT("MoonScythe")||Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack"))continue;
        for(int32 Scenario=0;Scenario<3;++Scenario)
        {
            W.Reset();W.Give(Id);D->ChosenAscensions.Add(Id,Definition.Id);
            auto* Focus=W.Enemy(FVector(150,0,0));
            if(Scenario==1){Focus->Initialize(5,1.f);Focus->Health=Focus->MaxHealth=1000000.f;}
            if(Scenario==2)for(int32 I=1;I<24;++I)W.Enemy(FVector(90.f+(I%4)*45.f,0,0).RotateAngleAxis(I*15.f,FVector::UpVector));
            if(Id==TEXT("CinderTrail"))
            {URogueDivinity::FCinderPatch Patch;Patch.Origin=FVector(150,0,0);Patch.Radius=100.f;Patch.Duration=8.f;D->CinderPatches.Add(Patch);}
            TestTrue(TEXT("Supported branch commits against sparse and moving targets"),D->AscensionRuntime.Begin(D,Id,FVector::ZeroVector,FVector(270,0,0),250.f,100.f,0.f,0.f,false,Focus,true));
            const auto Before=D->AscensionRuntime.GetSnapshots();const int32 Parts=Before.IsEmpty()?0:Before[0].Parts;
            for(int32 Frame=0;Frame<275;++Frame)
            {
                if(Scenario==1)Focus->SetActorLocation(FVector(150.f+Frame*.15f,55.f*FMath::Sin(Frame*.035f),0.f));
                D->AscensionRuntime.Tick(D,.02f);
            }
            const auto Type=RogueDamage::TypeForSource(URogueRunReport::PowerSource(Id));
            const float Root=RogueDamage::ResolveAmount(100.f,W.Hero->Stats.DamageTypeBonuses.Get(Type),Focus->GetResistance(Type),0.f);
            const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;
            const float ParentShare=Id==TEXT("SacredGround")?float(W.Mode->Enemies.Num()):1.f;
            TestTrue(*FString::Printf(TEXT("%s delivers its fractional parent damage in scenario %d"),*Definition.Name,Scenario),D->AscensionRuntime.GetDeliveredHitCount()>0&&Damage+.2>=Root*.1f/ParentShare);
            TestEqual(TEXT("Additional attacks never grant unowned healing"),W.Mode->RunReport->GetSummary().TotalHealing,0.0);
            Metrics+=FString::Printf(TEXT("%s,%s,100,%d,%d,%.3f,%.3f\n"),*Definition.Id.ToString(),Scenario==0?TEXT("SingleEnemy"):Scenario==1?TEXT("MovingBoss"):TEXT("Crowd"),Parts,D->AscensionRuntime.GetDeliveredHitCount(),Damage,Damage/FMath::Max(.001f,Root));
        }
    }
    FFileHelper::SaveStringToFile(Metrics,*(FPaths::ProjectSavedDir()/TEXT("AscensionUnleashedMetrics.csv")));

    // Freeze the unevolved pulse share at commitment. Each independent pillar
    // contact uses ten percent of that share without a separate cast budget.
    double PillarCrowdVictim=0.0;
    for(int32 Crowd=0;Crowd<2;++Crowd)for(int32 Partition=0;Partition<2;++Partition)
    {
        W.Reset();W.Give(TEXT("SacredGround"));D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[1]->Id);
        const int32 Count=Crowd?6:1;
        for(int32 I=0;I<Count;++I){auto* Victim=W.Enemy(FVector(130,0,0));Victim->Health=Victim->MaxHealth=10000.f;}
        auto* Focus=W.Mode->Enemies[0].Get();
        D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,Focus->GetActorLocation(),190.f,100.f,0,0,false,Focus,true);
        TestEqual(TEXT("Pillar fractional damage preserves all visible attacks"),D->AscensionRuntime.GetSnapshots()[0].Parts,36);
        if(Partition)for(int32 Frame=0;Frame<300;++Frame)D->AscensionRuntime.Tick(D,.01f);
        else D->AscensionRuntime.Tick(D,3.f);
        const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;
        const auto PillarType=RogueDamage::TypeForSource(TEXT("Power.SacredGround"));
        const float Expected=RogueDamage::ResolveAmount(360.f,W.Hero->Stats.DamageTypeBonuses.Get(PillarType),Focus->GetResistance(PillarType),0.f);
        TestTrue(*FString::Printf(TEXT("Thirty-six pillar contacts retain ten percent of the parent pulse share across %d victims at partition %d (actual %.3f, expected %.3f)"),Count,Partition,Damage,Expected),FMath::IsNearlyEqual(Damage,double(Expected),1.0));
        TestEqual(TEXT("Each independent pillar emission still contacts every overlapping victim once"),D->AscensionRuntime.GetDeliveredHitCount(),36*Count);
        if(Crowd)PillarCrowdVictim=Focus->MaxHealth-Focus->Health;
        TestEqual(TEXT("Pillar root never recursively commits"),D->AscensionRuntime.GetCommittedCastCount(),1);
        TestTrue(TEXT("Pillar phases finish under both frame partitions"),D->AscensionRuntime.GetSnapshots().IsEmpty());
    }
    W.Reset();W.Give(TEXT("SacredGround"));D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[1]->Id);
    for(int32 I=0;I<6;++I){auto* Victim=W.Enemy(FVector(130,0,0));Victim->Health=Victim->MaxHealth=10000.f;}
    auto* Survivor=W.Mode->Enemies[0].Get();
    D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,Survivor->GetActorLocation(),190.f,100.f,0,0,false,Survivor,true);
    for(int32 I=1;I<6;++I)W.Mode->Enemies[I]->bDead=true;
    for(int32 Frame=0;Frame<300;++Frame)D->AscensionRuntime.Tick(D,.01f);
    TestTrue(TEXT("Post-commit deaths cannot concentrate the missing victims' pillar shares onto a survivor"),
        FMath::IsNearlyEqual(double(Survivor->MaxHealth-Survivor->Health),PillarCrowdVictim,.1));

    // Branching target investment increases both actual multigeneration crowd
    // work and boss work. It cannot cycle within a wave or create another cast.
    for(int32 Branch=0;Branch<2;++Branch)for(int32 Crowd=0;Crowd<2;++Crowd)
    {
        double Previous=0.0;
        for(int32 Investment=0;Investment<=3;++Investment)
        {
            W.Reset();W.Give(TEXT("Thunderbolt"));if(Investment)W.Give(TEXT("Stormchain"),Investment);
            D->ChosenAscensions.Add(TEXT("Thunderbolt"),RoguePowerAscension::ForParent(TEXT("Thunderbolt"))[Branch]->Id);
            auto* Focus=W.Enemy(FVector(130,0,0));
            if(Crowd)for(int32 I=1;I<32;++I)W.Enemy(FVector(130.f+(I/4)*220.f,(I%4-1.5f)*90.f,0));
            D->AscensionRuntime.Begin(D,TEXT("Thunderbolt"),FVector::ZeroVector,Focus->GetActorLocation(),40.f,100.f,0,0,false,Focus,true);
            const int32 Parts=D->AscensionRuntime.GetSnapshots()[0].Parts;
            for(int32 Frame=0;Frame<250;++Frame)D->AscensionRuntime.Tick(D,.02f);
            const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;
            TestTrue(TEXT("Every Stormchain rank adds actual damage against lone and crowded targets"),Damage>Previous+1.0);
            TestTrue(TEXT("Finite lightning accounting allows at most one hit per emitted endpoint or discharge and target"),D->AscensionRuntime.GetDeliveredHitCount()<=Parts*W.Mode->Enemies.Num());
            TestTrue(TEXT("All finite lightning generations terminate"),D->AscensionRuntime.GetSnapshots().IsEmpty());
            TestEqual(TEXT("Lightning follow-ups remain one committed source action"),D->AscensionRuntime.GetCommittedCastCount(),1);Previous=Damage;
        }
    }

    // A wall clips the serpent's first flight. Its breach and finite return
    // must begin at that reachable end, never beyond the obstruction.
    W.Reset();W.Arena=W.World->SpawnActor<ARogueArena>();W.Arena->SetSanctuary(true);
    W.Give(TEXT("Riptide"));D->ChosenAscensions.Add(TEXT("Riptide"),RoguePowerAscension::ForParent(TEXT("Riptide"))[1]->Id);
    const FVector SerpentOrigin(0,-35,0),BlockedEnd(450,-35,0);
    const FVector SerpentAim=(BlockedEnd-SerpentOrigin).GetSafeNormal2D();
    const float SerpentReach=ARogueHero::GetClearMeleeReach(W.Mode,SerpentOrigin,SerpentAim,454.f,4.f)-4.f;
    TestTrue(TEXT("Serpent regression includes a real terrain obstruction"),SerpentReach>200.f&&SerpentReach<400.f);
    W.Hero->SetActorLocation(SerpentOrigin);
    auto* NearWall=W.Enemy(SerpentOrigin+SerpentAim*(SerpentReach-35.f));
    auto* BehindWall=W.Enemy(BlockedEnd);
    D->AscensionRuntime.Begin(D,TEXT("Riptide"),SerpentOrigin,BlockedEnd,32.f,100.f,0,0,false,NearWall,true);
    const float SerpentDuration=D->AscensionRuntime.GetSnapshots()[0].Duration;
    for(int32 Frame=0;Frame<FMath::CeilToInt(SerpentDuration/.01f)+2;++Frame)D->AscensionRuntime.Tick(D,.01f);
    const auto SerpentType=RogueDamage::TypeForSource(TEXT("Power.Riptide"));
    const float SerpentExpected=RogueDamage::ResolveAmount(30.f,W.Hero->Stats.DamageTypeBonuses.Get(SerpentType),NearWall->GetResistance(SerpentType),0.f);
    TestTrue(TEXT("Clipped serpent flight, breach and return each damage the reachable victim"),FMath::IsNearlyEqual(1000000.f-NearWall->Health,SerpentExpected,.2f));
    TestEqual(TEXT("A serpent cannot place its breach beyond terrain"),BehindWall->Health,1000000.f);
    TestEqual(TEXT("The three serpent phases own three independent contacts"),D->AscensionRuntime.GetDeliveredHitCount(),3);
    TestTrue(TEXT("Terrain-clipped serpent return remains finite"),D->AscensionRuntime.GetSnapshots().IsEmpty());
    TestEqual(TEXT("Terrain clipping does not recommit the serpent source"),D->AscensionRuntime.GetCommittedCastCount(),1);
    W.Arena->Destroy();

    // Persistent offensive clocks must consume every earned interval, even
    // when a heavily invested source attacks faster than the frame rate.
    for(const FName Id:{FName(TEXT("StoneWard")),FName(TEXT("CinderTrail"))})
    {
        int32 ReferenceCasts=0;
        for(int32 Partition=0;Partition<2;++Partition)
        {
            W.Reset();W.Give(Id);D->ChosenAscensions.Add(Id,RoguePowerAscension::ForParent(Id)[1]->Id);
            D->PowerCadenceInvestment.Add(Id,120.0);W.Enemy(FVector(130,0,0));
            if(Id==TEXT("CinderTrail")){URogueDivinity::FCinderPatch Patch;Patch.Origin=FVector::ZeroVector;Patch.Radius=100.f;Patch.Duration=8.f;D->CinderPatches.Add(Patch);}
            const int32 Frames=Partition?173:1;const float Dt=.173f/Frames;
            for(int32 Frame=0;Frame<Frames;++Frame)D->AscensionRuntime.Tick(D,Dt);
            const int32 Casts=D->AscensionRuntime.GetCommittedCastCount();
            TestTrue(TEXT("Heavy cadence investment can earn more than one persistent emission in one frame"),Casts>2);
            if(!Partition)ReferenceCasts=Casts;else TestEqual(TEXT("Persistent emission count does not depend on render-frame partition"),Casts,ReferenceCasts);
            W.Mode->Phase=ERoguePhase::Paused;D->AscensionRuntime.Tick(D,10.f);
            TestEqual(TEXT("Paused persistent sources cannot bank or spend attacks"),D->AscensionRuntime.GetCommittedCastCount(),Casts);
            D->Reset();TestTrue(TEXT("Run reset clears active casts and persistent debt"),D->AscensionRuntime.GetSnapshots().IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==0);
        }
    }

    // Use the real critical-hit entry point: an evolved spark can concentrate
    // on a lone boss, while a network with another enemy excludes its source.
    for(int32 Branch=0;Branch<2;++Branch)for(bool OtherPresent:{false,true})
    {
        W.Reset();W.Give(TEXT("IonSparks"));W.Give(RoguePowerEvolution::MakeId(TEXT("IonSparks"),TEXT("Grounding")));
        D->ChosenAscensions.Add(TEXT("IonSparks"),RoguePowerAscension::ForParent(TEXT("IonSparks"))[Branch]->Id);
        auto* Boss=W.Enemy(FVector(130,0,0));Boss->Initialize(5,1.f);Boss->Health=Boss->MaxHealth=1000000.f;
        if(OtherPresent)W.Enemy(FVector(240,0,0));
        D->OnPrimaryHit(Boss,100.f,true);
        for(int32 Frame=0;Frame<150;++Frame)D->Tick(.02f);
        if(OtherPresent)
        {
            TestEqual(TEXT("A real evolved network still excludes the original critical-hit victim"),Boss->Health,1000000.f);
            TestTrue(TEXT("Grounding still electrifies the original victim when a different enemy was struck"),Boss->GetStatusRemaining(ERogueStatusEffect::Electrified)>0.f);
        }
        else
        {
            TestTrue(TEXT("A real critical basic hit produces useful evolved Ion damage against a lone boss"),Boss->Health<1000000.f&&D->AscensionRuntime.GetDeliveredHitCount()>=2);
            TestEqual(TEXT("Concentrated lone-target sparks do not pretend to have triggered Grounding through another enemy"),Boss->GetStatusRemaining(ERogueStatusEffect::Electrified),0.f);
        }
        TestEqual(TEXT("Real Ion trigger commits only one finite Evolution"),D->AscensionRuntime.GetCommittedCastCount(),1);
        TestTrue(TEXT("Real Ion trigger does not recurse after its finite attacks"),D->AscensionRuntime.GetSnapshots().IsEmpty());
    }

    W.Reset();W.Give(TEXT("SacredGround"));W.Give(RoguePowerEvolution::MakeId(TEXT("SacredGround"),TEXT("Mercy")));
    D->ChosenAscensions.Add(TEXT("SacredGround"),RoguePowerAscension::ForParent(TEXT("SacredGround"))[1]->Id);W.Hero->Health=50.f;
    for(int32 I=0;I<12;++I)W.Enemy(FVector(120+I*2,0,0));
    for(int32 Cast=0;Cast<3;++Cast)
    {D->AscensionRuntime.Begin(D,TEXT("SacredGround"),FVector::ZeroVector,FVector(150,0,0),190.f,100.f,0,0,false,nullptr,true);for(int32 Frame=0;Frame<130;++Frame)D->AscensionRuntime.Tick(D,.02f);}
    TestTrue(TEXT("Hundreds of pillar hits retain Mercy's shared twelve-second healing cooldown and cap"),W.Mode->RunReport->GetSummary().TotalHealing<=.2001);

    // Target-registry coverage for the cached lightning network and endpoint delivery.
    for(int32 Branch=0;Branch<2;++Branch)
    {
        TArray<float> ReferenceDamage;int32 ReferenceHits=0;
        for(int32 Duplicate=0;Duplicate<2;++Duplicate)
        {
            W.Reset();W.Give(TEXT("Thunderbolt"));W.Give(TEXT("Stormchain"),3);
            D->ChosenAscensions.Add(TEXT("Thunderbolt"),RoguePowerAscension::ForParent(TEXT("Thunderbolt"))[Branch]->Id);
            TArray<ARogueEnemy*> Victims;
            for(int32 Ring=1;Ring<=4;++Ring)for(int32 I=0;I<12;++I)
                Victims.Add(W.Enemy(FVector(90.f*Ring,0,0).RotateAngleAxis(I*30.f,FVector::UpVector)));
            // Keep nearest-distance ties and registry order identical while
            // testing deduplication in both neighborhood planning and delivery.
            if(Duplicate)for(auto* E:Victims)W.Mode->Enemies.Add(E);
            TestTrue(TEXT("Crowded lightning fixture commits"),D->AscensionRuntime.Begin(D,TEXT("Thunderbolt"),FVector::ZeroVector,Victims[0]->GetActorLocation(),40.f,100.f,0,0,false,Victims[0],true));
            for(int32 Frame=0;Frame<360;++Frame)D->AscensionRuntime.Tick(D,1.f/60.f);
            TestTrue(TEXT("Crowded lightning finishes its finite cast"),D->AscensionRuntime.GetSnapshots().IsEmpty());
            TestTrue(TEXT("Lightning network deals real damage"),D->AscensionRuntime.GetDeliveredHitCount()>Victims.Num());
            for(int32 I=0;I<Victims.Num();++I)
            {
                const float Damage=Victims[I]->MaxHealth-Victims[I]->Health;
                if(!Duplicate)ReferenceDamage.Add(Damage);
                else TestEqual(TEXT("Duplicate registry entries preserve exact per-victim lightning damage"),Damage,ReferenceDamage[I]);
            }
            if(!Duplicate)ReferenceHits=D->AscensionRuntime.GetDeliveredHitCount();
            else TestEqual(TEXT("Duplicate registry entries preserve lightning contact count"),D->AscensionRuntime.GetDeliveredHitCount(),ReferenceHits);
        }
    }
    // An actor can remain alive after leaving the combat registry. An assigned
    // endpoint must not make it eligible for damage again (or retarget a beam).
    W.Reset();W.Give(TEXT("IonSparks"));
    D->ChosenAscensions.Add(TEXT("IonSparks"),RoguePowerAscension::ForParent(TEXT("IonSparks"))[0]->Id);
    auto* Departed=W.Enemy(FVector(100,0,0));
    TestTrue(TEXT("Endpoint fixture commits before removal"),D->AscensionRuntime.Begin(D,TEXT("IonSparks"),FVector::ZeroVector,Departed->GetActorLocation(),30.f,100.f,0,0,false,Departed,true));
    W.Mode->Enemies.Remove(Departed);
    for(int32 Frame=0;Frame<180;++Frame)D->AscensionRuntime.Tick(D,1.f/60.f);
    TestEqual(TEXT("An unregistered endpoint receives no damage"),Departed->Health,Departed->MaxHealth);
    TestEqual(TEXT("Unregistered endpoint cannot open downstream chain hits"),D->AscensionRuntime.GetDeliveredHitCount(),0);
    Departed->Destroy();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueThornAscensionBudgetTest,"ProjectRogue.Evolution.ThornPhaseBudgetsAndBranches",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueThornAscensionBudgetTest::RunTest(const FString& Parameters)
{
    RogueAscensionDeliveryTests::FWorld W;auto* D=W.Mode->Divinity.Get();W.Arena->Destroy();
    const auto Victim=[&](FVector Position)
    {auto* Enemy=W.Enemy(Position);Enemy->Health=Enemy->MaxHealth=10000.f;return Enemy;};
    const auto Choose=[&](int32 Branch,int32 Rank)
    {W.Reset();W.Give(TEXT("Thornlash"),Rank);D->ChosenAscensions.Add(TEXT("Thornlash"),RoguePowerAscension::ForParent(TEXT("Thornlash"))[Branch]->Id);};
    const auto Cast=[&](ARogueEnemy* Target)
    {return D->AscensionRuntime.Begin(D,TEXT("Thornlash"),W.Hero->GetActorLocation(),Target->GetActorLocation(),300.f,100.f,0,0,false,Target,true);};
    const auto Resolved=[&](ARogueEnemy* Enemy,float Amount)
    {
        const auto Type=RogueDamage::TypeForSource(TEXT("Power.Thornlash"));
        return RogueDamage::ResolveAmount(Amount,W.Hero->Stats.DamageTypeBonuses.Get(Type),Enemy->GetResistance(Type),0.f);
    };
    const auto Complete=[&]()
    {for(int32 Frame=0;Frame<300;++Frame)D->AscensionRuntime.Tick(D,.01f);};
    for(int32 Branch=0;Branch<2;++Branch)
    {
        const int32 Phases=Branch?2:3;const float PhaseBudget=.1f*Phases;
        for(int32 Rank:{1,3})
        {
            Choose(Branch,Rank);auto* Enemy=Victim(FVector(200,0,0));
            if(!TestTrue(TEXT("Sparse Thornlash cast commits"),Cast(Enemy)))return false;
            TestEqual(TEXT("Scarce targets do not duplicate primary vines"),D->AscensionRuntime.GetSnapshots()[0].Parts,Phases);
            Complete();
            TestTrue(TEXT("A lone target receives the intended opening and finite follow-up damage"),
                FMath::IsNearlyEqual(Enemy->MaxHealth-Enemy->Health,Resolved(Enemy,100.f*PhaseBudget),.05f));
            TestEqual(TEXT("A lone target receives one contact per intended phase"),D->AscensionRuntime.GetDeliveredHitCount(),Phases);
        }

        // Five overlapping paths and a duplicate registry entry must not turn
        // one victim's opening or follow-up into five independently paid hits.
        double OverlapDamage=-1.;
        for(int32 Partition=0;Partition<2;++Partition)
        {
            Choose(Branch,3);TArray<ARogueEnemy*> Enemies;
            for(int32 I=0;I<5;++I)Enemies.Add(Victim(FVector(200,0,0)));
            W.Mode->Enemies.Add(Enemies[0]);
            if(!TestTrue(TEXT("Overlapping Thornlash cast commits"),Cast(Enemies[0])))return false;
            TestEqual(TEXT("Distinct targets retain their visible primary vines"),D->AscensionRuntime.GetSnapshots()[0].Parts,Phases*5);
            if(!Partition)D->AscensionRuntime.Tick(D,3.f);
            else
            {
                D->AscensionRuntime.Tick(D,.04f);
                const float PausedAge=D->AscensionRuntime.GetSnapshots()[0].Age;
                const double PausedDamage=W.Mode->RunReport->GetSummary().TotalDamage;
                W.Mode->Phase=ERoguePhase::Paused;D->AscensionRuntime.Tick(D,10.f);
                TestEqual(TEXT("Paused vines preserve their committed age"),D->AscensionRuntime.GetSnapshots()[0].Age,PausedAge);
                TestEqual(TEXT("Paused vines cannot pay another contact"),W.Mode->RunReport->GetSummary().TotalDamage,PausedDamage);
                W.Mode->Phase=ERoguePhase::Playing;
                const FVector Offset(12000,-9000,0);D->ApplyWorldOffset(Offset);W.Hero->AddActorWorldOffset(Offset);
                for(auto* Enemy:Enemies)Enemy->AddActorWorldOffset(Offset);
                Complete();
            }
            for(auto* Enemy:Enemies)
                TestTrue(TEXT("Crossing vines share each victim's phase budget after pause and rebase"),
                    FMath::IsNearlyEqual(Enemy->MaxHealth-Enemy->Health,Resolved(Enemy,100.f*PhaseBudget),.05f));
            TestEqual(TEXT("Overlapping geometry preserves the exact finite contact count"),D->AscensionRuntime.GetDeliveredHitCount(),Phases*5);
            const double Damage=W.Mode->RunReport->GetSummary().TotalDamage;
            if(!Partition)OverlapDamage=Damage;
            else TestTrue(TEXT("Long steps and resumed rebased small steps conserve Thornlash damage"),FMath::IsNearlyEqual(Damage,OverlapDamage,.1));
            TestTrue(TEXT("All Thornlash parts finish without another cast"),D->AscensionRuntime.GetSnapshots().IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==1);
        }

        Choose(Branch,3);auto* Lost=Victim(FVector(130,0,0));auto* Survivor=Victim(FVector(200,0,0));
        if(!TestTrue(TEXT("Thornlash reserves two distinct living targets"),Cast(Lost)))return false;
        Lost->bDead=true;Complete();
        TestTrue(TEXT("A dead reservation can reacquire without multiplying the surviving target's phase damage"),
            FMath::IsNearlyEqual(Survivor->MaxHealth-Survivor->Health,Resolved(Survivor,100.f*PhaseBudget),.05f));
        TestEqual(TEXT("Dead targets never receive a delayed vine hit"),Lost->Health,Lost->MaxHealth);
        TestEqual(TEXT("Retargeted vines remain bounded by the survivor's intended phases"),D->AscensionRuntime.GetDeliveredHitCount(),Phases);

        Choose(Branch,1);W.Give(RoguePowerEvolution::MakeId(TEXT("Thornlash"),TEXT("Branching")));
        W.Give(RoguePowerEvolution::MakeId(TEXT("Thornlash"),TEXT("Barbs")));W.Hero->Stats.bPowerEcho=true;
        TArray<ARogueEnemy*> Primaries;
        Primaries.Add(Victim(FVector(150,0,0)));Primaries.Add(Victim(FVector(150,-35,0)));Primaries.Add(Victim(FVector(150,35,0)));
        auto* Crossing=Victim(FVector(170,0,0));
        auto* BranchOne=Victim(FVector(235,70,0));auto* BranchTwo=Victim(FVector(235,95,0));
        if(!TestTrue(TEXT("Branching Thornlash commits its actual paths"),Cast(Primaries[0])))return false;
        TestEqual(TEXT("Branches reserve distinct new victims and exclude enemies in opening paths"),D->AscensionRuntime.GetSnapshots()[0].Parts,Phases*3+2);
        Complete();
        const float Opening=.1f;
        for(auto* Enemy:{BranchOne,BranchTwo})
        {
            TestTrue(TEXT("An independently reserved branch delivers forty percent of its opening strike once"),
                FMath::IsNearlyEqual(Enemy->MaxHealth-Enemy->Health,Resolved(Enemy,100.f*Opening*.4f),.05f));
            TestTrue(TEXT("A weaker branch retains its learned bleed"),Enemy->IsBleeding());
        }
        TestTrue(TEXT("A crossing primary victim keeps full phase damage instead of a weaker branch"),
            FMath::IsNearlyEqual(Crossing->MaxHealth-Crossing->Health,Resolved(Crossing,100.f*PhaseBudget),.05f));
        int32 PrimaryEchoes=0,BranchEchoes=0;
        for(const auto& Event:D->PowerEchoEvents)for(const auto& Hit:Event.Hits)
        {
            if(Hit.Target.Get()==BranchOne||Hit.Target.Get()==BranchTwo)++BranchEchoes;else ++PrimaryEchoes;
            TestTrue(TEXT("Captured Thornlash Echoes remain damage-only descendants"),Hit.Hit.bIsEcho&&!Hit.Hit.bAllowEcho&&!Hit.Hit.bAllowStatus&&Hit.Hit.BleedDPS==0.f);
        }
        TestEqual(TEXT("Branch hits cannot create Power Echoes"),BranchEchoes,0);
        TestEqual(TEXT("Each eligible fractional phase retains its one Echo generation"),PrimaryEchoes,Phases*4);
        TestEqual(TEXT("Branches cannot branch again or recommit the root cast"),D->AscensionRuntime.GetCommittedCastCount(),1);
        TestTrue(TEXT("The complete learned branch network terminates"),D->AscensionRuntime.GetSnapshots().IsEmpty());
    }
    // These crowns and spears also draw several overlapping pieces for one
    // phase. A lone boss must not collect that phase once per visible piece.
    for(const FName Parent:{FName(TEXT("BloodNova")),FName(TEXT("FrostNova"))})for(int32 Branch=0;Branch<2;++Branch)
    {
        const bool Blood=Parent==TEXT("BloodNova");
        const int32 Phases=Blood?(Branch?3:4):2;
        const int32 Parts=Blood?(Branch?8:19):(Branch?11:16);
        const float Budget=.1f*Phases;
        for(int32 Crowd=0;Crowd<2;++Crowd)for(int32 Partition=0;Partition<2;++Partition)
        {
            W.Reset();W.Give(Parent);D->ChosenAscensions.Add(Parent,RoguePowerAscension::ForParent(Parent)[Branch]->Id);
            const int32 Count=Crowd?5:1;TArray<ARogueEnemy*> Enemies;
            for(int32 I=0;I<Count;++I)
            {
                auto* Enemy=Victim(FVector(130,0,0));
                if(!Crowd){Enemy->Initialize(5,1.f);Enemy->Health=Enemy->MaxHealth=10000.f;Enemy->CollisionRadius=12.f;}
                Enemies.Add(Enemy);
            }
            W.Mode->Enemies.Add(Enemies[0]);
            if(!TestTrue(TEXT("Shared-phase nova Evolution commits"),D->AscensionRuntime.Begin(D,Parent,FVector::ZeroVector,Enemies[0]->GetActorLocation(),200.f,100.f,0,0,false,Enemies[0],true)))return false;
            TestEqual(TEXT("Shared phase damage retains all authored visible emissions"),D->AscensionRuntime.GetSnapshots()[0].Parts,Parts);
            if(Partition)Complete();else D->AscensionRuntime.Tick(D,3.f);
            const auto Type=RogueDamage::TypeForSource(URogueRunReport::PowerSource(Parent));
            for(auto* Enemy:Enemies)
            {
                const float Expected=RogueDamage::ResolveAmount(100.f*Budget,W.Hero->Stats.DamageTypeBonuses.Get(Type),Enemy->GetResistance(Type),0.f);
                TestTrue(*FString::Printf(TEXT("%s branch %d preserves %.1f root damage per victim with %d targets and partition %d"),*Parent.ToString(),Branch+1,Budget,Count,Partition),
                    FMath::IsNearlyEqual(Enemy->MaxHealth-Enemy->Health,Expected,.1f));
            }
            TestEqual(TEXT("Overlapping nova pieces and duplicate registry entries hit once per intended phase"),D->AscensionRuntime.GetDeliveredHitCount(),Count*Phases);
            TestTrue(TEXT("Shared-phase nova attacks finish without recursive casts"),D->AscensionRuntime.GetSnapshots().IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==1);
        }
    }
    // Static Field keeps every cadence-earned visible emission. Every pulse,
    // satellite and final discharge pays the same ten-percent parent hit.
    const FName Static=TEXT("StaticField");
    const auto ChooseStorm=[&](int32 Branch,double Investment,bool NamedEcho=false)
    {
        W.Reset();W.Give(Static);D->ChosenAscensions.Add(Static,RoguePowerAscension::ForParent(Static)[Branch]->Id);
        D->PowerCadenceInvestment.Add(Static,Investment);W.Hero->Stats.bPowerEcho=true;
        if(NamedEcho)W.Give(RoguePowerEvolution::MakeId(Static,TEXT("Echo")));
    };
    const auto CastStorm=[&](ARogueEnemy* Target,float Radius=20.f)
    {return D->AscensionRuntime.Begin(D,Static,W.Hero->GetActorLocation(),Target->GetActorLocation(),Radius,100.f,0,0,false,Target,true);};
    const auto EchoDamage=[&](ARogueEnemy* Target,bool Named)
    {
        double Total=0.;
        if(Named){for(const auto& Event:D->EvolutionEvents)if(Event.PowerId==Static)Total+=Event.CapturedDamage.FindRef(Target);}
        else for(const auto& Event:D->PowerEchoEvents)for(const auto& Hit:Event.Hits)if(Hit.Target==Target)Total+=Hit.Hit.Amount;
        return Total;
    };
    for(int32 Branch=0;Branch<2;++Branch)for(double Investment:{0.,3.,80.})
    {
        ChooseStorm(Branch,Investment);auto* Enemy=Victim(FVector::ZeroVector);
        // The extreme cadence produces up to 1,673 hits. A 10,000-HP victim
        // dies at hit 870 after Electrified, truncating this emission test.
        Enemy->Health=Enemy->MaxHealth=100000.f;
        if(!TestTrue(TEXT("Static Field commits its finite cadence-earned storm"),CastStorm(Enemy)))return false;
        const float Gap=D->GetPowerInterval(Static,.9f);
        const int32 Beats=FMath::Max(3,FMath::CeilToInt(2.65f/Gap));
        const int32 Parts=Branch?Beats*5+1:Beats*7;
        TestEqual(TEXT("Static Field retains every edge, inward strike, core, pulse and satellite"),D->AscensionRuntime.GetSnapshots()[0].Parts,Parts);
        if(Investment==0.)TestEqual(TEXT("Uninvested Static Field retains its three authored beats"),Beats,3);
        else TestTrue(TEXT("Offensive cadence earns more than three Static Field beats"),Beats>3);
        if(Investment>3.)TestTrue(TEXT("The extreme cadence fixture earns beats faster than the fixed combat grid"),Gap<1.f/60.f);
        D->AscensionRuntime.Tick(D,D->AscensionRuntime.GetSnapshots()[0].Duration+.1f);
        TestTrue(TEXT("The storm emission fixture survives all cadence-earned contacts"),!Enemy->bDead&&Enemy->Health>0.f);
        TestEqual(TEXT("Even below-frame cadence delivers every intended storm emission once"),D->AscensionRuntime.GetDeliveredHitCount(),Parts);
        const double Raw=10.0*Parts;
        TestTrue(TEXT("Every storm piece and the final discharge retain the same parent fraction"),
            FMath::IsNearlyEqual(EchoDamage(Enemy,false),Raw*W.Hero->Stats.GetEchoDamageMultiplier(),.05));
        for(const auto& Event:D->PowerEchoEvents)for(const auto& Hit:Event.Hits)
            TestTrue(TEXT("Fractional storm Echoes remain captured damage-only descendants"),Hit.Hit.bIsEcho&&!Hit.Hit.bAllowEcho&&!Hit.Hit.bAllowStatus&&!Hit.Hit.bAllowEquipmentProcs);
        TestTrue(TEXT("Cadence catch-up completes one finite storm without recommitting"),D->AscensionRuntime.GetSnapshots().IsEmpty()&&D->AscensionRuntime.GetCommittedCastCount()==1);
        const int32 Hits=D->AscensionRuntime.GetDeliveredHitCount();D->AscensionRuntime.Tick(D,10.f);
        TestEqual(TEXT("An exhausted storm cannot keep emitting attacks"),D->AscensionRuntime.GetDeliveredHitCount(),Hits);
    }

    for(int32 Branch=0;Branch<2;++Branch)
    {
        ChooseStorm(Branch,3.);auto* Original=Victim(FVector::ZeroVector);
        if(!TestTrue(TEXT("Fresh-target storm fixture commits"),CastStorm(Original)))return false;
        D->AscensionRuntime.Tick(D,1.5f);auto* Fresh=Victim(FVector::ZeroVector);D->AscensionRuntime.Tick(D,1.f/60.f);
        float FirstFreshEcho=0.f;
        for(const auto& Event:D->PowerEchoEvents)for(const auto& Hit:Event.Hits)
            if(Hit.Target==Fresh&&FirstFreshEcho==0.f)FirstFreshEcho=Hit.Hit.Amount;
        const float Unit=10.f*W.Hero->Stats.GetEchoDamageMultiplier();
        TestTrue(TEXT("Fresh and repeatedly covered enemies receive the same per-hit parent fraction"),FMath::IsNearlyEqual(FirstFreshEcho,Unit,.001f));
        TestTrue(TEXT("Late fresh coverage causes real damage"),Fresh->Health<Fresh->MaxHealth);
        D->AscensionRuntime.Tick(D,5.f);TestTrue(TEXT("Fresh coverage does not extend the storm lifetime"),D->AscensionRuntime.GetSnapshots().IsEmpty());

        // Fractional time belongs to this cast. Pause and rebase neither spend
        // nor discard it, and reset cannot lend it to the next cast.
        ChooseStorm(Branch,3.);auto* ClockVictim=Victim(FVector::ZeroVector);
        if(!TestTrue(TEXT("Fractional storm clock fixture commits"),CastStorm(ClockVictim)))return false;
        D->AscensionRuntime.Tick(D,1.f/120.f);
        TestEqual(TEXT("A partial storm step carries time without moving the cast clock"),D->AscensionRuntime.GetSnapshots()[0].Age,0.f);
        W.Mode->Phase=ERoguePhase::Paused;D->AscensionRuntime.Tick(D,10.f);
        TestEqual(TEXT("Paused storms cannot accumulate catch-up debt"),D->AscensionRuntime.GetSnapshots()[0].Age,0.f);
        W.Mode->Phase=ERoguePhase::Playing;
        const FVector Offset(12000,-9000,0);D->ApplyWorldOffset(Offset);W.Hero->AddActorWorldOffset(Offset);ClockVictim->AddActorWorldOffset(Offset);
        D->AscensionRuntime.Tick(D,1.f/120.f);
        TestTrue(TEXT("Rebased storms retain exactly the two earned half-steps"),FMath::IsNearlyEqual(D->AscensionRuntime.GetSnapshots()[0].Age,1.f/60.f,.000001f));
        TestTrue(TEXT("Rebased storm contacts remain on their intended victim"),ClockVictim->Health<ClockVictim->MaxHealth);
        D->AscensionRuntime.Tick(D,1.f/120.f);D->AscensionRuntime.Reset(D);
        if(!TestTrue(TEXT("Storm commits after clearing old fractional debt"),CastStorm(ClockVictim)))return false;
        D->AscensionRuntime.Tick(D,1.f/120.f);
        TestEqual(TEXT("Reset clears the previous cast's fractional debt"),D->AscensionRuntime.GetSnapshots()[0].Age,0.f);
        D->AscensionRuntime.Tick(D,5.f);TestTrue(TEXT("Resumed fractional clock remains finite"),D->AscensionRuntime.GetSnapshots().IsEmpty());

        for(int32 Partition=0;Partition<2;++Partition)
        {
            ChooseStorm(Branch,3.);auto* BoundaryVictim=Victim(FVector::ZeroVector);
            if(!TestTrue(TEXT("Storm boundary clock fixture commits"),CastStorm(BoundaryVictim)))return false;
            if(Partition)for(int32 Frame=0;Frame<60;++Frame)D->AscensionRuntime.Tick(D,.01f);
            else D->AscensionRuntime.Tick(D,.6f);
            TestTrue(TEXT("Float caller partitions earn the same exact storm grid boundary"),FMath::IsNearlyEqual(D->AscensionRuntime.GetSnapshots()[0].Age,.6f,.000001f));
        }

        // Unequal routes deliberately let a later beat arrive before an older
        // delayed core/satellite. Equal co-located totals cannot detect this.
        TArray<double> ReferenceDamage,ReferenceEcho,ReferenceNamed;int32 ReferenceHits=0;
        for(int32 Partition=0;Partition<3;++Partition)
        {
            ChooseStorm(Branch,4.,true);TArray<ARogueEnemy*> Enemies;
            for(const FVector Position:{FVector(80,0,0),FVector(610,110,0),FVector(-290,340,0),FVector(360,-220,0),FVector(-90,-470,0)})Enemies.Add(Victim(Position));
            W.Mode->Enemies.Add(Enemies[0]);
            if(!TestTrue(TEXT("Separated-target storm with both Echo grants commits"),CastStorm(Enemies[0],42.f)))return false;
            if(Partition==0)D->AscensionRuntime.Tick(D,5.f);
            else if(Partition==1)for(int32 Frame=0;Frame<600;++Frame)D->AscensionRuntime.Tick(D,1.f/120.f);
            else
            {
                const float Pattern[]={.001f,.23f,.004f,.052f,.0005f};double Elapsed=0.;int32 Frame=0;
                while(Elapsed<5.){const float Step=FMath::Min(Pattern[Frame++%UE_ARRAY_COUNT(Pattern)],float(5.-Elapsed));D->AscensionRuntime.Tick(D,Step);Elapsed+=Step;}
            }
            TestTrue(TEXT("Separated storm geometry finishes without requiring VFX or world ticks"),D->AscensionRuntime.GetSnapshots().IsEmpty());
            TestTrue(TEXT("Named storm Echo captures remain available alongside universal Echoes"),!D->EvolutionEvents.IsEmpty()&&!D->PowerEchoEvents.IsEmpty());
            for(int32 I=0;I<Enemies.Num();++I)
            {
                const double Damage=Enemies[I]->MaxHealth-Enemies[I]->Health,Universal=EchoDamage(Enemies[I],false),Named=EchoDamage(Enemies[I],true);
                TestTrue(TEXT("Separated storm covers every intended victim"),Damage>0.&&Universal+Named>0.);
                if(!Partition){ReferenceDamage.Add(Damage);ReferenceEcho.Add(Universal);ReferenceNamed.Add(Named);}
                else
                {
                    TestTrue(*FString::Printf(TEXT("Storm branch %d victim %d damage matches across frame partition %d"),Branch+1,I,Partition),FMath::IsNearlyEqual(Damage,ReferenceDamage[I],.01));
                    TestTrue(TEXT("Per-victim universal Echo capture is frame-partition invariant"),FMath::IsNearlyEqual(Universal,ReferenceEcho[I],.001));
                    TestTrue(TEXT("Every-third-beat named Echo capture is frame-partition invariant"),FMath::IsNearlyEqual(Named,ReferenceNamed[I],.001));
                }
            }
            if(!Partition)ReferenceHits=D->AscensionRuntime.GetDeliveredHitCount();
            else TestEqual(TEXT("Distinct storm contacts are frame-partition invariant"),D->AscensionRuntime.GetDeliveredHitCount(),ReferenceHits);
            D->TickPowerEchoes(1.f);D->TickEvolutionEvents(1.f);
            TestTrue(TEXT("Both storm Echo routes consume their captured damage without recursing"),D->PowerEchoEvents.IsEmpty()&&D->EvolutionEvents.IsEmpty());
            TestEqual(TEXT("Storm and its Echoes retain one root commitment"),D->AscensionRuntime.GetCommittedCastCount(),1);
        }
    }
    return true;
}

#endif
