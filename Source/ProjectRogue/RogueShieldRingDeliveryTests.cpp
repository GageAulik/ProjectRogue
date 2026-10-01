#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSpriteComponent.h"
#include "RogueWarningSigil.h"
#include "RogueEnemyFormations.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"

namespace RogueShieldRingDeliveryTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize(int32 Seed,float StartTime)
    {
        if(!GEngine)return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Mode||!Hero)return false;
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);
        const FString PreviousCommandLine=FCommandLine::Get();
        FCommandLine::Set(*FString::Printf(TEXT("-RogueRunSeed=%d %s"),Seed,*PreviousCommandLine));
        ON_SCOPE_EXIT {FCommandLine::Set(*PreviousCommandLine);};
        Mode->StartRun();if(Mode->Phase!=ERoguePhase::Playing||Mode->RunSeed!=Seed)return false;
        Hero->Camera->SetOrthoWidth(1500.f);Hero->Health=Hero->Stats.MaxHealth=100000.f;
        for(TActorIterator<ARogueArena> It(World);It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;break;}
        if(!Arena)Arena=World->SpawnActor<ARogueArena>();
        Arena->SetSanctuary(false);Arena->RefreshStreaming(Hero->GetActorLocation(),true);
        Mode->RunTime=StartTime;
        if(StartTime>0.f)
        {
            // A bounded late-start fixture carries a real ordinary population;
            // every actor still chooses its normal reachable spawn location.
            const int32 Kinds[]={0,0,1,1,2,3};
            for(int32 I=0;I<80;++I)Mode->SpawnEnemy(Kinds[I%UE_ARRAY_COUNT(Kinds)]);
        }
        return true;
    }
    bool ResolveChoices()
    {
        for(int32 Choice=0;Choice<16&&Mode->Phase==ERoguePhase::ChoosingBoon;++Choice)Mode->ChooseBoon(0);
        return Mode->Phase==ERoguePhase::Playing;
    }
    void TickActorsAfterDirector(float Dt)
    {
        // The caller ticks the director and inspects any new arrival before
        // ordinary hero and formation movement can carry it into view.
        Hero->Tick(Dt);
        TArray<TWeakObjectPtr<AActor>> Actors;
        for(TActorIterator<AActor> It(World);It;++It)
            if(*It!=Mode&&*It!=Hero&&*It!=Arena&&!It->IsActorBeingDestroyed()&&It->IsActorTickEnabled())Actors.Add(*It);
        for(const auto& Weak:Actors)if(AActor* Actor=Weak.Get();Actor&&!Actor->IsActorBeingDestroyed())Actor->Tick(Dt);
        Arena->Tick(Dt);
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldRingLiveDeliveryTest,"ProjectRogue.Encounters.ShieldRingLiveDeliveryStationaryAndOrdinaryMovement",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldRingLiveDeliveryTest::RunTest(const FString&)
{
    struct FCase{int32 Seed;bool Moving;float Start;};
    const FCase Cases[]={{714,false,150.f},{714,true,150.f},{170218,false,150.f},{170218,true,150.f},
        {131071,false,150.f},{131071,true,150.f},{714,false,0.f}};
    for(const auto& Case:Cases)
    {
        RogueShieldRingDeliveryTests::FWorld F;
        const FString Label=FString::Printf(TEXT("seed%d/%s/start%.0f"),Case.Seed,Case.Moving?TEXT("ordinary-walk"):TEXT("stationary"),Case.Start);
        if(!TestTrue(*FString::Printf(TEXT("%s owns a seeded live world"),*Label),F.Initialize(Case.Seed,Case.Start)))return false;
        auto* M=F.Mode;auto* H=F.Hero;
        const int32 InitialPopulation=M->Enemies.Num(),Reserved=RogueEnemyFormations::RingReservationCount(1500.f);
        if(Case.Start>0.f)TestTrue(*FString::Printf(TEXT("%s begins with a substantial real ordinary population"),*Label),InitialPopulation>=60);
        const FVector Goals[]={FVector(1800,0,0),FVector(0,1800,0),FVector(-1800,-1800,0)};
        int32 GoalIndex=0,PeakPopulation=InitialPopulation,PopulationAtCue=0,ScriptedChampionDeaths=0,FirstGroup=INDEX_NONE,SpawnedMembers=0;
        float NoProgressTime=0.f,BestGoalDistance=BIG_NUMBER,DistanceWalked=0.f,FirstArrival=-1.f,FirstVisible=-1.f;
        float ChampionFirstVisible[4]={-1.f,-1.f,-1.f,-1.f};
        bool CompleteAtArrival=false,WhollyOffscreenAtArrival=true,OpaqueAtArrival=true,NoRingIndicators=true,LivePhase=true,PopulationBounded=true;TSharedPtr<const FRogueShieldRingPath> FirstPath;
        int32 GoalsAdvanced=0;
        constexpr float Dt=1.f/60.f,EndTime=270.f;
        const double Started=FPlatformTime::Seconds();
        for(int32 Frame=0;Frame<FMath::CeilToInt((EndTime-Case.Start)/Dt)+2&&M->RunTime<EndTime-.01f;++Frame)
        {
            if(!F.ResolveChoices()){LivePhase=false;break;}
            // Survival is held constant for this delivery test; movement,
            // damage output, targeting, rewards, and enemy AI remain normal.
            H->Health=H->Stats.MaxHealth=100000.f;
            const FVector Before=H->GetActorLocation();
            if(Case.Moving)
            {
                const float GoalDistance=FVector::Dist2D(Before,Goals[GoalIndex]);
                // A raw waypoint can fall in a river. Bank sliding and endpoint
                // oscillation are movement, but not useful progress toward it.
                if(GoalDistance+8.f<BestGoalDistance){BestGoalDistance=GoalDistance;NoProgressTime=0.f;}
                else NoProgressTime+=Dt;
                if(GoalDistance<40.f||NoProgressTime>2.f)
                {GoalIndex=(GoalIndex+1)%UE_ARRAY_COUNT(Goals);NoProgressTime=0.f;BestGoalDistance=BIG_NUMBER;++GoalsAdvanced;}
                const FVector Aim=ARogueArena::FindGroundSteeringTarget(Before,Goals[GoalIndex],24.f,F.Arena);
                const FVector Direction=(Aim-Before).GetSafeNormal2D();H->SetMoveInput(FVector2D(Direction.X,Direction.Y));
            }
            else H->SetMoveInput(FVector2D::ZeroVector);
            for(int32 Index=0;Index<4;++Index)if(auto* Champion=M->GetPowerEncounterEnemy(Index);IsValid(Champion)&&!Champion->bDead)
            {
                if(ChampionFirstVisible[Index]<0.f&&H->IsPointInCombatView(Champion->GetActorLocation(),0.f))ChampionFirstVisible[Index]=M->RunTime;
                // Bound only the champion fight after the actual actor reaches
                // the player's view. Its real death must award its one scroll.
                if(ChampionFirstVisible[Index]>=0.f&&M->RunTime-ChampionFirstVisible[Index]>=15.f)
                {
                    Champion->TakeHit(1000000.f,false,0.f,false,TEXT("Weapon.Spear"));
                    if(Champion->bDead)++ScriptedChampionDeaths;
                }
            }
            M->Tick(Dt);
            // Validate the real committed actors at arrival, before this
            // frame's hero movement or the rings' first approach step.
            if(FirstGroup==INDEX_NONE)
            {
                for(const auto& Enemy:M->Enemies)if(IsValid(Enemy)&&!Enemy->bDead&&Enemy->GetFormationSnapshot().Role==ERogueEnemyFormationRole::ShieldRing)
                {const auto Formation=Enemy->GetFormationSnapshot();FirstGroup=Formation.GroupId;FirstPath=Formation.TerrainPath;FirstArrival=M->RunTime;break;}
                if(FirstGroup!=INDEX_NONE&&FirstPath.IsValid()&&!FirstPath->Frames.IsEmpty())
                {
                    TSet<int32> Slots;bool Same=true;
                    for(const auto& Enemy:M->Enemies)if(IsValid(Enemy)&&!Enemy->bDead&&Enemy->GetFormationSnapshot().GroupId==FirstGroup&&Enemy->GetFormationSnapshot().Role==ERogueEnemyFormationRole::ShieldRing)
                    {
                        const auto Formation=Enemy->GetFormationSnapshot();Slots.Add(Formation.Slot);++SpawnedMembers;
                        Same&=Formation.TerrainPath==FirstPath&&Formation.MemberCount==FirstPath->Frames[0].Num();
                        const int32 NextSlot=FirstPath->NextSlot(Formation.Slot);
                        Same&=FirstPath->Frames[0].IsValidIndex(NextSlot)&&FVector::Dist2D(FirstPath->Frames[0][Formation.Slot],FirstPath->Frames[0][NextSlot])<=84.1f;
                        WhollyOffscreenAtArrival&=RogueEnemyFormations::RingFootprintOutsideView(Enemy->GetActorLocation()-H->GetActorLocation(),H->Camera->OrthoWidth);
                        OpaqueAtArrival&=Enemy->BlocksPlayerMovement()&&Enemy->Sprite&&Enemy->Sprite->SpriteTint.A>=.99f&&
                            Enemy->ShieldSprite&&Enemy->ShieldSprite->SpriteTint.A>=.99f;
                    }
                    for(TActorIterator<ARogueWarningSigil> It(F.World);It;++It)
                        if(!It->IsActorBeingDestroyed()&&It->GetShape()==ERogueWarningShape::Ring&&!It->GetCaster())NoRingIndicators=false;
                    CompleteAtArrival=Same&&FirstPath->RingStarts.Num()==2&&FirstPath->RingCounts.Num()==2&&FirstPath->RingCounts[0]>=3&&FirstPath->RingCounts[1]>=3&&
                        FirstPath->RingStarts[0]==0&&FirstPath->RingStarts[1]==FirstPath->RingCounts[0]&&FirstPath->RingCounts[0]+FirstPath->RingCounts[1]==SpawnedMembers&&Slots.Num()==SpawnedMembers&&SpawnedMembers<=Reserved;
                }
            }
            F.TickActorsAfterDirector(Dt);
            const float StepDistance=FVector::Dist2D(Before,H->GetActorLocation());DistanceWalked+=StepDistance;
            PeakPopulation=FMath::Max(PeakPopulation,M->Enemies.Num());PopulationBounded&=M->Enemies.Num()<=M->GetTotalEnemyPopulationLimit()&&M->GetOrdinaryEnemyPopulationCount()<=M->GetEnemyPopulationLimit();
            if(PopulationAtCue==0&&M->RunTime>=180.f)PopulationAtCue=M->Enemies.Num();
            if(FirstPath.IsValid())
            {
                bool Seen[2]={false,false};
                for(const auto& Enemy:M->Enemies)if(IsValid(Enemy)&&Enemy->IsIntactShieldRingMember()&&Enemy->BlocksPlayerMovement()&&Enemy->GetFormationSnapshot().GroupId==FirstGroup)
                {const int32 Band=FirstPath->RingForSlot(Enemy->GetFormationSnapshot().Slot);if(Band>=0&&Band<2&&H->IsPointInCombatView(Enemy->GetActorLocation(),0.f))Seen[Band]=true;}
                if(Seen[0]&&Seen[1]&&FirstVisible<0.f)FirstVisible=M->RunTime;
            }
        }
        const int32 Rewards=M->PowerScrolls?M->PowerScrolls->GetDefeatedEncounterCount():-1;
        AddInfo(FString::Printf(TEXT("Live ring %s: time=%.1f phase=%d first_arrival=%.1f both_visible=%.1f complete=%d members=%d population_initial/cue/peak/final=%d/%d/%d/%d walk=%.1f waypoints=%d champion_scripted=%d scroll_rewards=%d wall_ms=%.1f"),
            *Label,M->RunTime,int32(M->Phase),FirstArrival,FirstVisible,CompleteAtArrival?1:0,SpawnedMembers,InitialPopulation,PopulationAtCue,PeakPopulation,M->Enemies.Num(),DistanceWalked,GoalsAdvanced,ScriptedChampionDeaths,Rewards,(FPlatformTime::Seconds()-Started)*1000.));
        AddInfo(FString::Printf(TEXT("Live ring %s director: attempts=%d delivered=%d first_due=%.1f last_attempt=%.1f last_spawn=%.1f last_reason=%s"),
            *Label,M->RingAttempts,M->RingsSpawned,M->RingFirstDueTime,M->RingLastAttemptTime,M->RingLastSpawnTime,*M->RingLastReason.ToString()));
        TestTrue(*FString::Printf(TEXT("%s advances the actual playing clock through the first cue plus ninety seconds"),*Label),LivePhase&&M->RunTime>=EndTime-.11f);
        const bool Delivered=CompleteAtArrival&&FirstArrival>=180.f&&FirstArrival<=EndTime;
        TestTrue(*FString::Printf(TEXT("%s receives a complete two-band enclosure without a placement-search route"),*Label),Delivered);
        TestTrue(*FString::Printf(TEXT("%s starts both complete ranks wholly offscreen at commit"),*Label),WhollyOffscreenAtArrival);
        TestTrue(*FString::Printf(TEXT("%s starts both complete ranks as opaque physical shields"),*Label),OpaqueAtArrival);
        TestTrue(*FString::Printf(TEXT("%s creates no ring arrival decals or indicators"),*Label),NoRingIndicators);
        TestTrue(*FString::Printf(TEXT("%s actually sees both active shield bands at normal zoom within the delivery window"),*Label),FirstVisible>=FirstArrival&&FirstVisible>=180.f&&FirstVisible<=EndTime);
        TestTrue(*FString::Printf(TEXT("%s retains the bounded ordinary plus exclusive ring population"),*Label),PopulationBounded);
        TestEqual(*FString::Printf(TEXT("%s preserves exactly the first scheduled power reward"),*Label),Rewards,1);
        TestEqual(*FString::Printf(TEXT("%s preserves all six power reward identities"),*Label),M->PowerScrolls->GetRecordCount(),6);
        if(!Case.Moving)TestTrue(*FString::Printf(TEXT("%s never moves the hero to find a favorable placement"),*Label),DistanceWalked<.1f);
        // A missing complete arrival already disproves the live-delivery
        // contract. Retain this case's full diagnostics without spending more
        // long simulations on later cases; successful runs still exercise all seven.
        if(!Delivered)return false;
    }
    return true;
}
#endif
