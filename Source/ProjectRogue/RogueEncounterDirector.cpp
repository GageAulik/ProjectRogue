#include "RogueEncounterDirector.h"
#include "RogueMaps.h"

float RogueEncounterDirector::PowerEncounterTime(int32 Index,float RunDuration)
{
    static constexpr float Times[]={90.f,300.f,450.f,630.f};
    return Index>=0&&Index<PowerEncounterCount?Times[Index]*(FMath::Max(5.f,RunDuration)/900.f):BIG_NUMBER;
}

ERogueEncounterFormation RogueEncounterDirector::PowerEncounterFormation(int32 Index)
{
    // Every designated escort must contain an elite. Rings and bat waves are
    // still ordinary encounters, never a substitute for a promised power.
    return Index==2?ERogueEncounterFormation::OracleProcession:Index==3?ERogueEncounterFormation::HoundPursuit:ERogueEncounterFormation::ShieldCompany;
}

bool RogueEncounterDirector::CanSpawnKind(int32 EnemyKind,float ElapsedRunTime)
{
    // Hostile skeleton archers unlock on the actual run clock, independent of
    // seed, difficulty, or the normalized chapter schedule used by short QA runs.
    return EnemyKind!=7||(FMath::IsFinite(ElapsedRunTime)&&ElapsedRunTime>=SkeletonArcherUnlockTime);
}

int32 RogueEncounterDirector::AvailableSupportKind(int32 EnemyKind,float ElapsedRunTime)
{return CanSpawnKind(EnemyKind,ElapsedRunTime)?EnemyKind:1;}

float RogueEncounterDirector::OrdinaryDensityMultiplier(float RunTime,float DifficultyMultiplier)
{
    // The opening minute remains gentle at every rank. Fade into the new
    // baseline and its additive difficulty bonus across the next real minute.
    const float T=FMath::Clamp((RunTime-60.f)/60.f,0.f,1.f);
    const float Smooth=T*T*(3.f-2.f*T);
    return FMath::Lerp(1.f,2.f*FMath::Clamp(DifficultyMultiplier,1.f,1.5f),Smooth);
}

int32 RogueEncounterDirector::PopulationLimit(int32 BaseLimit,float DifficultyMultiplier)
{
    return FMath::Max(0,FMath::RoundToInt(FMath::Max(0,BaseLimit)*FMath::Clamp(DifficultyMultiplier,1.f,1.5f)));
}

FRogueEncounterBeat RogueEncounterDirector::Evaluate(float RunTime, float RunDuration, int32 Seed,float OrdinaryDifficultyMultiplier,bool bDunes,bool bDunesLatePressureEnabled)
{
    FRogueEncounterBeat Beat;
    Beat.ElapsedRunTime=RunTime;
    const float Time = FMath::Clamp(RunTime / FMath::Max(5.f, RunDuration), 0.f, 1.f) * 900.f;
    Beat.Chapter = FMath::Clamp(FMath::FloorToInt(Time / 150.f), 0, 5);
    Beat.Cycle = FMath::FloorToInt(Time / 90.f);
    const float CycleTime = FMath::Fmod(Time, 90.f);
    Beat.bFinalSurge = Time>=(bDunes?855.f:840.f) && RunTime<RunDuration;
    Beat.bDunesLatePressure=bDunes&&bDunesLatePressureEnabled&&RunTime>=900.f&&RunTime<RunDuration;
    // Ordinary beats retain their collection windows; the final minute is a siege.
    Beat.bRecovery = !Beat.bFinalSurge && !Beat.bDunesLatePressure && CycleTime >= 76.f;
    FRandomStream Variation(static_cast<int32>(HashCombineFast(uint32(Seed), uint32(Beat.Cycle + 1))));
    static const ERogueEncounterFormation Sequence[]={ERogueEncounterFormation::ShieldCompany,ERogueEncounterFormation::ShieldCompany,
        ERogueEncounterFormation::ShieldRing,ERogueEncounterFormation::HoundPursuit,ERogueEncounterFormation::BatWhirl,
        ERogueEncounterFormation::OracleProcession,ERogueEncounterFormation::ShieldRing,ERogueEncounterFormation::BatWhirl,
        ERogueEncounterFormation::HoundPursuit,ERogueEncounterFormation::OracleProcession};
    Beat.Formation=Sequence[FMath::Clamp(Beat.Cycle,0,9)];
    if(Beat.Cycle>=6&&Variation.RandRange(0,3)==0)
        Beat.Formation=static_cast<ERogueEncounterFormation>(Variation.RandRange(0,4));
    Beat.SpawnInterval = FMath::Lerp(.8f, .24f, Time / 900.f);
    // Build pressure gradually after the opening; do not increase the per-wave
    // group ceiling or compress the deliberately readable recovery windows.
    Beat.SpawnInterval*=FMath::Lerp(1.f,.92f,FMath::Clamp((Time-180.f)/720.f,0.f,1.f));
    Beat.SpawnInterval*=Variation.FRandRange(.94f,1.06f);
    Beat.GroupSize = 1 + FMath::FloorToInt(Time / 900.f * 3.9f);
    if (CycleTime < 12.f && Beat.Cycle > 0 && !Beat.bDunesLatePressure) Beat.SpawnInterval *= 1.6f;
    if (Beat.bRecovery) { Beat.SpawnInterval = 2.f; Beat.GroupSize = 1; }
    if (Beat.bFinalSurge) { Beat.SpawnInterval=.20f; Beat.GroupSize=8; }
    Beat.SpawnInterval/=OrdinaryDensityMultiplier(RunTime,OrdinaryDifficultyMultiplier);
    if(bDunes)Beat.SpawnInterval/=RogueMaps::Density(RunTime);
    if(Beat.bDunesLatePressure)Beat.SpawnInterval/=RogueMaps::DunesLateDensityMultiplier(RunTime);
    return Beat;
}

FString RogueEncounterDirector::ChapterName(int32 Chapter,bool bDunes)
{
    if(bDunes)
    {
        static const TCHAR* Names[]={TEXT("The Ashen Verge"),TEXT("The Buried Road"),TEXT("The Scorpion's Court"),TEXT("The Oracle's Exile"),TEXT("The Bronze Host"),TEXT("The Last Sentinel")};
        return Names[FMath::Clamp(Chapter,0,5)];
    }
    static const TCHAR* Names[] = { TEXT("The Silent Shore"), TEXT("The Bronze Watch"), TEXT("The Wild Hunt"),
        TEXT("Procession of the Lost"), TEXT("The Broken Phalanx"), TEXT("The Ferryman's Due") };
    return Names[FMath::Clamp(Chapter, 0, 5)];
}

FString RogueEncounterDirector::FormationName(ERogueEncounterFormation Formation,bool bDunes)
{
    if(bDunes)
    {
        switch(Formation)
        {
        case ERogueEncounterFormation::HoundPursuit:return TEXT("SCORPION HUNT / Claws gather along the flank");
        case ERogueEncounterFormation::OracleProcession:return TEXT("EMBER PROCESSION / The lamiae approach");
        case ERogueEncounterFormation::ShieldRing:return TEXT("BRONZE ENCLOSURE / Break through both shield ranks");
        case ERogueEncounterFormation::BatWhirl:return TEXT("DUNE SWARM / Scorpions emerge from the sands");
        default:return TEXT("DUNE COMPANY / A spear host approaches");
        }
    }
    switch (Formation)
    {
    case ERogueEncounterFormation::HoundPursuit: return TEXT("THE HUNT / A hound pack approaches from one flank");
    case ERogueEncounterFormation::OracleProcession: return TEXT("LOST PROCESSION / An oracle advances behind its escort");
    case ERogueEncounterFormation::ShieldRing: return TEXT("CLOSING RING / Break through both shield ranks to escape");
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
        {0,0,0,9,9,9,6,6,3,1}, {0,0,1,2,8,9,13,14,3,1},
        {0,1,13,1,7,9,3,14,8,9}, {0,1,13,7,13,3,14,8,9,9}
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
    case ERogueEncounterFormation::ShieldRing: {TArray<int32> Kinds;if(RingCount>0)Kinds.Init(13,RingCount);return Kinds;}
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
    const bool bElite=EnemyKind==4 || EnemyKind==10 || EnemyKind==11 || EnemyKind==20 || EnemyKind==22 || EnemyKind==23 || (EnemyKind>=37&&EnemyKind<=40);
    const float Progress=FMath::Clamp(RunProgress,0.f,1.f);
    return (EnemyKind==5||EnemyKind==24||EnemyKind==41)?3.f:(EnemyKind==12||EnemyKind==21)?1.1f:bElite?1.7f+.85f*Progress:1.45f+.45f*Progress;
}

float RogueEncounterDirector::DamageForStage(int32 EnemyKind,float RunProgress)
{
    const float Progress=FMath::Clamp(RunProgress,0.f,1.f);
    return (EnemyKind==12||EnemyKind==21)?1.f:(EnemyKind==5||EnemyKind==24||EnemyKind==41)?1.25f+.3f*Progress:(EnemyKind==4||EnemyKind==10||EnemyKind==11||EnemyKind==20||EnemyKind==22||EnemyKind==23||(EnemyKind>=37&&EnemyKind<=40))?1.3f+.2f*Progress:1.15f+.2f*Progress;
}
