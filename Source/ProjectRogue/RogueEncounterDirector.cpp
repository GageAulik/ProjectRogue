#include "RogueEncounterDirector.h"

bool RogueEncounterDirector::CanSpawnKind(int32 EnemyKind,float ElapsedRunTime)
{
    // Hostile skeleton archers unlock on the actual run clock, independent of
    // seed, difficulty, or the normalized chapter schedule used by short QA runs.
    return EnemyKind!=7||(FMath::IsFinite(ElapsedRunTime)&&ElapsedRunTime>=SkeletonArcherUnlockTime);
}

int32 RogueEncounterDirector::AvailableSupportKind(int32 EnemyKind,float ElapsedRunTime)
{return CanSpawnKind(EnemyKind,ElapsedRunTime)?EnemyKind:1;}

FRogueEncounterBeat RogueEncounterDirector::Evaluate(float RunTime, float RunDuration, int32 Seed)
{
    FRogueEncounterBeat Beat;
    Beat.ElapsedRunTime=RunTime;
    const float Time = FMath::Clamp(RunTime / FMath::Max(5.f, RunDuration), 0.f, 1.f) * 900.f;
    Beat.Chapter = FMath::Clamp(FMath::FloorToInt(Time / 150.f), 0, 5);
    Beat.Cycle = FMath::FloorToInt(Time / 90.f);
    const float CycleTime = FMath::Fmod(Time, 90.f);
    // The last fourteen seconds leave space to collect XP before the next formation.
    Beat.bRecovery = CycleTime >= 76.f || Time >= 880.f;
    FRandomStream Variation(static_cast<int32>(HashCombineFast(uint32(Seed), uint32(Beat.Cycle + 1))));
    static const ERogueEncounterFormation Sequence[]={ERogueEncounterFormation::ShieldCompany,ERogueEncounterFormation::ShieldCompany,
        ERogueEncounterFormation::ShieldRing,ERogueEncounterFormation::HoundPursuit,ERogueEncounterFormation::BatWhirl,
        ERogueEncounterFormation::OracleProcession,ERogueEncounterFormation::ShieldRing,ERogueEncounterFormation::BatWhirl,
        ERogueEncounterFormation::HoundPursuit,ERogueEncounterFormation::OracleProcession};
    Beat.Formation=Sequence[FMath::Clamp(Beat.Cycle,0,9)];
    if(Beat.Cycle>=6&&Variation.RandRange(0,3)==0)
        Beat.Formation=static_cast<ERogueEncounterFormation>(Variation.RandRange(0,4));
    Beat.SpawnInterval = FMath::Lerp(.8f, .24f, Time / 900.f);
    Beat.SpawnInterval*=Variation.FRandRange(.94f,1.06f);
    Beat.GroupSize = 1 + FMath::FloorToInt(Time / 900.f * 3.9f);
    if (CycleTime < 12.f && Beat.Cycle > 0) Beat.SpawnInterval *= 1.6f;
    if (Beat.bRecovery) { Beat.SpawnInterval = 2.f; Beat.GroupSize = 1; }
    return Beat;
}

FString RogueEncounterDirector::ChapterName(int32 Chapter)
{
    static const TCHAR* Names[] = { TEXT("The Silent Shore"), TEXT("The Bronze Watch"), TEXT("The Wild Hunt"),
        TEXT("Procession of the Lost"), TEXT("The Broken Phalanx"), TEXT("The Ferryman's Due") };
    return Names[FMath::Clamp(Chapter, 0, 5)];
}

FString RogueEncounterDirector::FormationName(ERogueEncounterFormation Formation)
{
    switch (Formation)
    {
    case ERogueEncounterFormation::HoundPursuit: return TEXT("THE HUNT / A hound pack approaches from one flank");
    case ERogueEncounterFormation::OracleProcession: return TEXT("LOST PROCESSION / An oracle advances behind its escort");
    case ERogueEncounterFormation::ShieldRing: return TEXT("CLOSING RING / Break a shield to open a passage");
    case ERogueEncounterFormation::BatWhirl: return TEXT("WHIRLING FLIGHT / Bats spiral through the shore");
    default: return TEXT("BRONZE COMPANY / A shielded company approaches");
    }
}

int32 RogueEncounterDirector::ChooseAmbientKind(const FRogueEncounterBeat& Beat, FRandomStream& Random)
{
    if (Beat.bRecovery) return 0;
    // Chapters revisit enemy roles with different emphasis instead of unlocking the whole roster immediately.
    static const int32 Pools[6][10] = {
        {0,0,0,0,0,0,0,1,1,7}, {0,0,0,1,1,1,7,7,2,2},
        {0,0,0,9,9,9,6,6,3,1}, {0,0,2,2,2,8,8,7,14,1},
        {0,0,13,1,7,7,3,14,8,9}, {0,0,13,7,2,3,14,8,9,9}
    };
    return AvailableSupportKind(Pools[FMath::Clamp(Beat.Chapter,0,5)][Random.RandRange(0,9)],Beat.ElapsedRunTime);
}

TArray<int32> RogueEncounterDirector::FormationKinds(ERogueEncounterFormation Formation, int32 Chapter,int32 RingCount,float ElapsedRunTime)
{
    switch (Formation)
    {
    case ERogueEncounterFormation::HoundPursuit:
        return Chapter >= 3 ? TArray<int32>{10,9,9,9,9,9,9} : TArray<int32>{10,9,9,9,9};
    case ERogueEncounterFormation::OracleProcession: return {11,1,1,2,2,9,0};
    case ERogueEncounterFormation::ShieldRing: {TArray<int32> Kinds;Kinds.Init(13,FMath::Clamp(RingCount,24,60));return Kinds;}
    case ERogueEncounterFormation::BatWhirl: {TArray<int32> Kinds;Kinds.Init(14,Chapter>=3?21:15);return Kinds;}
    default:
    {
        const int32 Rear=AvailableSupportKind(7,ElapsedRunTime);
        return Chapter>=3?TArray<int32>{4,13,13,13,13,13,13,13,Rear,Rear,Rear}:TArray<int32>{4,13,13,13,13,13,Rear,Rear};
    }
    }
}

int32 RogueEncounterDirector::WardenPhaseForHealth(float HealthFraction)
{
    return HealthFraction > .66f ? 1 : HealthFraction > .33f ? 2 : 3;
}

float RogueEncounterDirector::DurabilityForStage(int32 EnemyKind,float RunProgress)
{
    const bool bElite=EnemyKind==4 || EnemyKind==10 || EnemyKind==11;
    const float Progress=FMath::Clamp(RunProgress,0.f,1.f);
    return EnemyKind==5?2.f:EnemyKind==12?1.f:bElite?1.7f+.7f*Progress:1.45f+.35f*Progress;
}

float RogueEncounterDirector::DamageForStage(int32 EnemyKind,float RunProgress)
{
    const float Progress=FMath::Clamp(RunProgress,0.f,1.f);
    return EnemyKind==12?1.f:EnemyKind==5?1.25f+.2f*Progress:(EnemyKind==4||EnemyKind==10||EnemyKind==11)?1.3f+.2f*Progress:1.15f+.2f*Progress;
}
