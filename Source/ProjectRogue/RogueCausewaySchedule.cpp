#include "RogueCausewaySchedule.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePowerScrolls.h"
#include "RogueCausewayWorld.h"
#include "RoguePursuit.h"
#include "EngineUtils.h"

namespace
{
    ARogueArena* ArenaFor(ARogueGameMode* Mode)
    {for(TActorIterator<ARogueArena> It(Mode->GetWorld());It;++It)return *It;return nullptr;}
}

void ARogueGameMode::ResetCausewaySchedule()
{
    for(auto& Side:CausewayProcessionSlots)for(bool& Slot:Side)Slot=false;
    CausewayProcessionLogicalAnchor=FVector::ZeroVector;bCausewayProcessionAnchorSet=false;
    for(auto& Company:CausewayCompanySlots)for(bool& Slot:Company)Slot=false;
    for(bool& Delivered:CausewayExtraDelivered)Delivered=false;
    NextCausewayProcessionAttempt=0.f;
    for(float& T:NextCausewayCompanyAttempt)T=0.f;
    for(float& T:NextCausewayExtraAttempt)T=0.f;
}

bool ARogueGameMode::SpawnCausewayChampion(int32 Index)
{
    if(Index<0||Index>=4||!Hero||!PowerScrolls||PowerScrolls->IsEncounterDefeated(Index))return false;
    FVector Arrival;const int32 Kind=ARogueEnemy::OathbreakerCaptainKind+Index;
    if(!FindMajorArrivalLocation(Kind,Arrival))return false;
    TGuardValue<int32> Budget(ScheduledSpawnAllocation,1);
    ARogueEnemy* Champion=SpawnEnemy(Kind,&Arrival);if(!Champion)return false;
    if(PowerEncounterEnemies.Num()<4)PowerEncounterEnemies.SetNum(4);
    PowerEncounterEnemies[Index]=Champion;PowerEncounterCommitted[Index]=true;
    static const TCHAR* Names[]={TEXT("OATHBREAKER CAPTAIN"),TEXT("FUNERAL CHARIOTEER"),TEXT("GORGON ORACLE"),TEXT("CERBERAN GATEKEEPER")};
    Announce(FString(Names[Index])+TEXT(" / Defeat the champion to claim a Power Scroll"),5.f);
    return true;
}

void ARogueGameMode::TickCausewayProcessions()
{
    if(RunTime<RogueCausewaySchedule::ProcessionTime||RunTime<NextCausewayProcessionAttempt)return;
    NextCausewayProcessionAttempt=RunTime+1.f;
    ARogueArena* Arena=ArenaFor(this);if(!Arena||!Hero)return;
    if(!bCausewayProcessionAnchorSet)
    {
        // Capture once for this scheduled event, wherever the traveler is.
        // Retries keep one shared logical court across both sides and rebases.
        CausewayProcessionLogicalAnchor={Arena->ToLogicalPosition(Hero->GetActorLocation()).X,0,0};
        bCausewayProcessionAnchorSet=true;
    }
    TGuardValue<int32> Budget(ScheduledSpawnAllocation,2);
    for(int32 Side=0;Side<2;++Side)for(int32 Slot=0;Slot<RogueCausewaySchedule::ProcessionMembers;++Slot)
    {
        if(CausewayProcessionSlots[Side][Slot])continue;
        const float Sign=Side==0?-1.f:1.f;
        const FVector Logical=CausewayProcessionLogicalAnchor+FVector(Sign*(23000.f+(Slot/RogueCausewaySchedule::ProcessionColumns)*80.f),Sign*(Slot%RogueCausewaySchedule::ProcessionColumns-11.f)*78.f,0);
        const FVector Position=Arena->ToLocalPosition(Logical);
        if(!FRoguePursuit::IsOutsideView(Hero,Position,150.f)||!ARogueArena::IsPositionClear(Position,29.f,this))continue;
        ARogueEnemy* Enemy=SpawnEnemy(ARogueEnemy::OathboundHopliteKind,&Position);if(!Enemy)continue;
        Enemy->ConfigureFormation(ERogueEnemyFormationRole::FuneralProcession,Arena->ToLocalPosition(CausewayProcessionLogicalAnchor),FVector(Sign,0,0),
            Slot,RogueCausewaySchedule::ProcessionMembers,23000.f,0.f,RogueCausewaySchedule::ProcessionTime,7000+Side);
        CausewayProcessionSlots[Side][Slot]=true;
    }
}

void ARogueGameMode::TickCausewayDirector(float Dt)
{
    if(!Hero||Phase!=ERoguePhase::Playing||bVictoryPending)return;
    const int32 Chapter=RogueCausewaySchedule::Chapter(RunTime);
    if(LastEncounterChapter!=Chapter)
    {LastEncounterChapter=Chapter;if(RunTime>1.f&&RunTime<RunDuration)Announce(FString(RogueCausewaySchedule::ChapterName(RunTime)).ToUpper(),4.f);}
    // Independent, bounded retry streams. An unfinished fight cannot consume a later event.
    TickPowerEncounterSchedule();
    if(RunTime>=RunDuration&&RunTime>=NextWardenArrivalAttempt&&!bBossSpawned)BeginWardenEncounter();
    TickCausewayProcessions();
    ARogueArena* Arena=ArenaFor(this);
    if(Arena)
    {
        const auto& Times=RogueCausewaySchedule::CompanyTimes();
        for(int32 Event=0;Event<Times.Num();++Event)
        {
            if(RunTime<Times[Event]||RunTime<NextCausewayCompanyAttempt[Event])continue;
            NextCausewayCompanyAttempt[Event]=RunTime+1.f;
            const FVector HeroLogical=Arena->ToLogicalPosition(Hero->GetActorLocation());
            const float Sign=Event%2==0?1.f:-1.f;
            TGuardValue<int32> Budget(ScheduledSpawnAllocation,2);
            for(int32 Slot=0;Slot<12;++Slot)
            {
                if(CausewayCompanySlots[Event][Slot])continue;
                FVector Logical(HeroLogical.X+Sign*(1500.f+(Slot/6)*120.f),(Slot%6-2.5f)*120.f,0);
                Logical=RogueCausewayWorld::ClampToWalkable(Logical,45.f);
                const FVector Position=Arena->ToLocalPosition(Logical);
                if(!FRoguePursuit::IsOutsideView(Hero,Position,180.f)||!ARogueArena::IsPositionClear(Position,45.f,this))continue;
                const int32 Kind=Slot<6?ARogueEnemy::OathboundHopliteKind:Slot<10?ARogueEnemy::SepulchralArbalistKind:
                    Times[Event]>=1500.f?ARogueEnemy::EclipseHierophantKind:Times[Event]>=1200.f?ARogueEnemy::GraveCantorKind:ARogueEnemy::ChainBearerKind;
                if(SpawnEnemy(Kind,&Position))CausewayCompanySlots[Event][Slot]=true;
            }
        }
    }
    constexpr float ExtraTimes[]={1320.f,1620.f};
    for(int32 I=0;I<2;++I)
    {
        if(CausewayExtraDelivered[I]||RunTime<ExtraTimes[I]||RunTime<NextCausewayExtraAttempt[I])continue;
        NextCausewayExtraAttempt[I]=RunTime+1.f;FVector Arrival;
        if(!FindMajorArrivalLocation(I==0?ARogueEnemy::GorgonOracleKind:ARogueEnemy::CerberanGatekeeperKind,Arrival))continue;
        TGuardValue<int32> Budget(ScheduledSpawnAllocation,1);
        if(SpawnEnemy(I==0?ARogueEnemy::GorgonOracleKind:ARogueEnemy::CerberanGatekeeperKind,&Arrival))CausewayExtraDelivered[I]=true;
    }
    // Boss arrival moderates fresh support without erasing living enemies or earned rewards.
    const float Difficulty=FMath::Clamp(RunDifficulty.OrdinarySpawnRateMultiplier,1.f,3.f);
    const float Interval=RunTime>=RunDuration?2.8f:RogueCausewaySchedule::Interval(RunTime,bCausewayPressureEnabled)/Difficulty;
    SpawnCountdown=FMath::Min(SpawnCountdown,Interval)-FMath::Max(0.f,Dt);
    if(SpawnCountdown>0.f)return;
    // Preserve fractional cadence at ordinary frame rates without accumulating
    // missed waves after a hitch. Every director tick still emits at most one group.
    const float Overshoot=bCausewayPressureEnabled&&RunTime<RunDuration&&Dt<=Interval&&SpawnCountdown>-Interval?SpawnCountdown:0.f;
    SpawnCountdown=Interval+Overshoot;const int32 Count=RunTime>=RunDuration?1:RogueCausewaySchedule::Group(RunTime);
    const int32 Limit=RunTime>=RunDuration?FMath::Min(24,GetEnemyPopulationLimit()):GetEnemyPopulationLimit();
    for(int32 I=0;I<Count&&GetOrdinaryEnemyPopulationCount()<Limit;++I)
    {
        const int32 Kind=RunTime>=RunDuration?ARogueEnemy::OathboundHopliteKind:RogueCausewaySchedule::AmbientKind(RunTime,EncounterRandom);
        if(ARogueEnemy* Spawned=SpawnEnemy(Kind))Spawned->bFinalSurgeSpawn=RunTime>=1500.f&&RunTime<RunDuration;
    }
}
