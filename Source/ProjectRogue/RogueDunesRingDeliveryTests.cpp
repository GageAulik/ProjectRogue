#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueMaps.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueEnemyFormations.h"
#include "RogueHero.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueRingValidationGeometry.h"
#include "RogueWarningSigil.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesRingDeliveryTest,"ProjectRogue.Dunes.World.TwoTimedRingsArriveOffscreenAndApproach",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesRingDeliveryTest::RunTest(const FString& Parameters)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated real desert terrain"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* H=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    M->Hero=H;M->Progression=URogueProgression::CreateTransientProfile(GI);
    M->Progression->RecordExpeditionVictory(RogueMaps::Shores());
    if(!TestTrue(TEXT("Use normal unlocked desert selection"),M->SelectExpedition(RogueMaps::Dunes())))return false;
    {
        const FString Previous=FCommandLine::Get();FCommandLine::Set(*FString::Printf(TEXT("-RogueRunSeed=714 %s"),*Previous));
        ON_SCOPE_EXIT{FCommandLine::Set(*Previous);};M->StartRun();
    }
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(World);It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;break;}
    if(!TestNotNull(TEXT("Production desert arena retained"),Arena))return false;
    TestTrue(TEXT("Fixture is the twenty-minute desert, seed714"),M->IsAshenDunes()&&M->RunDuration==1200.f&&M->RunSeed==714);
    H->Camera->SetOrthoWidth(1500.f);H->Health=H->Stats.MaxHealth=100000.f;
    Arena->RefreshStreaming(H->GetActorLocation(),true);
    // Bounded delivery fixture: no ordinary waves or hero attacks. Scheduled
    // champions and their escorts move normally; freezing solid escorts would
    // hold the shared ring path behind a permanent artificial obstruction.
    M->NextEliteTime=BIG_NUMBER;M->SpawnCountdown=BIG_NUMBER;
    constexpr float Dt=1.f/60.f;
    const auto Advance=[&](float Delta,bool Schedule)
    {
        M->RunTime+=Delta;TSet<int32> Advanced;const auto Enemies=M->Enemies;
        for(ARogueEnemy* E:Enemies)if(IsValid(E)&&!E->bDead)
        {
            if(E->IsIntactShieldRingMember())
            {
                const int32 Group=E->GetFormationSnapshot().GroupId;
                if(!Advanced.Contains(Group)){Advanced.Add(Group);E->Tick(Delta);}
            }
            else E->Tick(Delta);
        }
        if(Schedule)M->TickEncounterDirector(Delta);
    };
    const auto Groups=[&]()
    {TSet<int32> IDs;for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())IDs.Add(E->GetFormationSnapshot().GroupId);return IDs;};
    for(int32 Opportunity=0;Opportunity<2;++Opportunity)
    {
        const float Due=Opportunity==0?240.f:720.f;
        if(Opportunity==1)
        {
            // Sample the later cue in the treasury basin reached through the
            // authored eastbound terrain route. This fixture relocation is not
            // an escape-through-shields test: the previous unbroken enclosure
            // remains alive at its own location, with its rewards unclaimed.
            // Requiring another full approach inside that stationary wall would
            // contradict the production rule that solid formations cannot cross.
            const FVector Destination(2.f*ARogueArena::ChunkSize,0,0);
            Arena->RefreshStreaming(Destination*.5f,true);
            bool GroundRoute=true;FVector Previous=FVector::ZeroVector;
            for(int32 Step=1;Step<=48;++Step)
            {
                const FVector Next=Destination*(float(Step)/48.f);
                GroundRoute&=ARogueArena::IsPositionClear(Next,24.f,M)&&ARogueArena::ResolveMovement(Previous,Next,24.f,M).Equals(Next,.01f);
                Previous=Next;
            }
            if(!TestTrue(TEXT("Second cue basin has a continuous clear terrain route from spawn"),GroundRoute))return false;
            H->SetActorLocation(Destination);Arena->RefreshStreaming(Destination,true);
            AddInfo(TEXT("Second cue uses fixture relocation to the reachable eastern treasury basin; the first intact ring and living champions are retained, not crossed or defeated."));
        }
        M->RunTime=Due-.1f;M->TickEncounterDirector(0.f);
        TestFalse(TEXT("No ring before its own authored cue"),M->ShieldRingDelivered[Opportunity]);
        const auto PreviousGroups=Groups();M->RunTime=Due;M->TickEncounterDirector(0.f);
        for(int32 Frame=0;Frame<1200&&!M->ShieldRingDelivered[Opportunity];++Frame)Advance(Dt,true);
        if(!M->ShieldRingDelivered[Opportunity])
        {
            AddInfo(FString::Printf(TEXT("Dunes ring %d pending: reason=%s attempts=%d enemies=%d time=%.2f"),Opportunity,*M->RingLastReason.ToString(),M->RingAttempts,M->Enemies.Num(),M->RunTime));
            TSet<int32> Reported;
            for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())
            {const auto F=E->GetFormationSnapshot();if(!Reported.Contains(F.GroupId)){Reported.Add(F.GroupId);AddInfo(FString::Printf(TEXT("Existing group=%d age=%.3f path_age=%.3f radius=%.2f"),F.GroupId,F.Age,F.TerrainPathAge,F.Radius));}}
        }
        if(!TestTrue(TEXT("Each due ring completes bounded placement with earlier encounters alive"),M->ShieldRingDelivered[Opportunity]))return false;
        TestEqual(TEXT("Each cue contributes one independent formation"),M->RingsSpawned,Opportunity+1);
        int32 NewGroup=INDEX_NONE;for(int32 Group:Groups())if(!PreviousGroups.Contains(Group))NewGroup=Group;
        TArray<ARogueEnemy*> Ring;
        for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember()&&E->GetFormationSnapshot().GroupId==NewGroup)Ring.Add(E);
        if(!TestTrue(TEXT("Complete new shield group exists"),!Ring.IsEmpty()))return false;
        Ring.Sort([](const ARogueEnemy& A,const ARogueEnemy& B){return A.GetFormationSnapshot().Slot<B.GetFormationSnapshot().Slot;});
        const auto First=Ring[0]->GetFormationSnapshot();const auto Path=First.TerrainPath;
        if(!TestTrue(TEXT("Both complete ranks share one approved path"),Path.IsValid()&&Path->RingCounts.Num()==2&&Path->RingStarts.Num()==2&&Path->Frames.Num()>1))return false;
        TestTrue(TEXT("Both closed rows contain every authored slot exactly once"),Path->RingStarts[0]==0&&Path->RingStarts[1]==Path->RingCounts[0]&&Path->RingCounts[0]>=3&&Path->RingCounts[1]>=3&&Path->RingCounts[0]+Path->RingCounts[1]==Ring.Num());
        bool Closed=true,Outside=true,Complete=true;
        for(int32 Slot=0;Slot<Ring.Num();++Slot)
        {
            const auto F=Ring[Slot]->GetFormationSnapshot();const int32 Next=Path->NextSlot(Slot);
            Complete&=F.Slot==Slot&&F.MemberCount==Ring.Num()&&F.TerrainPath==Path&&Ring[Slot]->BlocksPlayerMovement();
            Outside&=RogueEnemyFormations::RingFootprintOutsideView(Ring[Slot]->GetActorLocation()-H->GetActorLocation(),H->Camera->OrthoWidth);
            Closed&=Ring.IsValidIndex(Next)&&Path->RingForSlot(Slot)==Path->RingForSlot(Next)&&RogueRingValidation::ClosedLink(M,Ring[Slot]->GetActorLocation(),Ring[Next]->GetActorLocation(),Ring[Slot]->CollisionRadius);
        }
        TestTrue(TEXT("Every initial body and shield footprint is wholly offscreen"),Outside);
        TestTrue(TEXT("Two rows have complete solid shoulder-to-shoulder membership"),Complete&&Closed);
        bool NoIndicator=true;
        for(TActorIterator<ARogueWarningSigil> It(World);It;++It)if(!It->IsActorBeingDestroyed()&&It->GetShape()==ERogueWarningShape::Ring&&!It->GetCaster())NoIndicator=false;
        TestTrue(TEXT("Arrival creates no ground ring indicator"),NoIndicator);
        bool Seen[2]={false,false};
        const int32 ApproachFrames=FMath::CeilToInt(((Path->Frames.Num()-1)*Path->SecondsPerFrame+2.f)/Dt);
        for(int32 Frame=0;Frame<ApproachFrames&&(!Seen[0]||!Seen[1]);++Frame)
        {
            Advance(Dt,false);
            for(auto* E:Ring)if(IsValid(E)&&E->IsIntactShieldRingMember())
            {const int32 Band=Path->RingForSlot(E->GetFormationSnapshot().Slot);if(Band>=0&&Band<2&&H->IsPointInCombatView(E->GetActorLocation(),0.f))Seen[Band]=true;}
        }
        if(!Seen[0]||!Seen[1])
        {
            const auto F=Ring[0]->GetFormationSnapshot();int32 GroundStops=0,ShieldStops=0,HeroStops=0;
            const float NextFrame=FMath::Clamp((F.TerrainPathAge+Dt)/Path->SecondsPerFrame,0.f,float(Path->Frames.Num()-1));
            const int32 A=FMath::FloorToInt(NextFrame),B=FMath::Min(A+1,Path->Frames.Num()-1);
            int32 EndVisible[2]={0,0};
            for(auto* E:Ring)
            {
                const auto Member=E->GetFormationSnapshot();const FVector From=E->GetActorLocation();
                const FVector Target=Member.Anchor+FMath::Lerp(Path->Frames[A][Member.Slot],Path->Frames[B][Member.Slot],NextFrame-A);
                GroundStops+=!ARogueArena::ResolveMovement(From,Target,E->CollisionRadius,E).Equals(Target,.01f)||!ARogueArena::IsPositionClear(Target,E->CollisionRadius,E);
                HeroStops+=!RogueEnemyFormations::StopBeforeCircle(From,Target,H->GetActorLocation(),E->CollisionRadius+24.f).Equals(Target,.01f);
                for(ARogueEnemy* Other:M->Enemies)if(IsValid(Other)&&Other->BlocksPlayerMovement()&&Other->GetFormationSnapshot().GroupId!=F.GroupId)
                    if(!RogueEnemyFormations::StopBeforeCircle(From,Target,Other->GetActorLocation(),E->CollisionRadius+Other->CollisionRadius+2.f).Equals(Target,.01f))++ShieldStops;
                const int32 Band=Path->RingForSlot(Member.Slot);if(Band>=0&&Band<2&&H->IsPointInCombatView(Member.Anchor+Path->Frames.Last()[Member.Slot],0.f))++EndVisible[Band];
            }
            AddInfo(FString::Printf(TEXT("Dunes ring %d approach: seen=%d/%d path_age=%.3f path_duration=%.3f ground_stops=%d shield_stops=%d hero_stops=%d final_visible=%d/%d"),
                Opportunity,Seen[0],Seen[1],F.TerrainPathAge,(Path->Frames.Num()-1)*Path->SecondsPerFrame,GroundStops,ShieldStops,HeroStops,EndVisible[0],EndVisible[1]));
        }
        TestTrue(TEXT("Actual group movement brings both ranks into view"),Seen[0]&&Seen[1]);
        for(int32 I=0;I<(Opportunity==0?1:3);++I)TestTrue(TEXT("Prior Scroll champions stay alive throughout ring delivery"),IsValid(M->GetPowerEncounterEnemy(I))&&!M->GetPowerEncounterEnemy(I)->bDead);
        TestEqual(TEXT("Ring arrival does not award any champion reward"),M->PowerScrolls->GetDefeatedEncounterCount(),0);
        TestEqual(TEXT("Rings never create extra Power Scroll opportunities"),M->PowerScrolls->GetRecordCount(),6);
        if(Opportunity==0)for(int32 Frame=0;Frame<1800;++Frame)Advance(Dt,false);
    }
    TestTrue(TEXT("The second ring arrived with the first group still intact"),Groups().Num()==2);
    return true;
}
#endif
