#pragma once

#include "CoreMinimal.h"

enum class ERogueEncounterFormation : uint8 { ShieldCompany, HoundPursuit, OracleProcession, ShieldRing, BatWhirl };

/** Pure timeline policy. Its random stream is independent of loot and boon rolls. */
struct PROJECTROGUE_API FRogueEncounterBeat
{
    int32 Chapter = 0;
    int32 Cycle = 0;
    bool bRecovery = false;
    bool bFinalSurge = false;
    bool bDunesLatePressure = false;
    float ElapsedRunTime = 0.f;
    float SpawnInterval = 1.f;
    int32 GroupSize = 1;
    ERogueEncounterFormation Formation = ERogueEncounterFormation::ShieldCompany;
};

namespace RogueEncounterDirector
{
    inline constexpr float SkeletonArcherUnlockTime=90.f;
    inline constexpr int32 PowerEncounterCount=4;
    PROJECTROGUE_API float PowerEncounterTime(int32 Index,float RunDuration);
    PROJECTROGUE_API ERogueEncounterFormation PowerEncounterFormation(int32 Index);
    PROJECTROGUE_API bool CanSpawnKind(int32 EnemyKind,float ElapsedRunTime);
    PROJECTROGUE_API int32 AvailableSupportKind(int32 EnemyKind,float ElapsedRunTime);
    PROJECTROGUE_API float OrdinaryDensityMultiplier(float RunTime,float DifficultyMultiplier=1.f);
    PROJECTROGUE_API int32 PopulationLimit(int32 BaseLimit,float DifficultyMultiplier=1.f);
    PROJECTROGUE_API FRogueEncounterBeat Evaluate(float RunTime, float RunDuration, int32 Seed,float OrdinaryDifficultyMultiplier=1.f,bool bDunes=false,bool bDunesLatePressureEnabled=true);
    PROJECTROGUE_API FString ChapterName(int32 Chapter,bool bDunes=false);
    PROJECTROGUE_API FString FormationName(ERogueEncounterFormation Formation,bool bDunes=false);
    PROJECTROGUE_API int32 ChooseAmbientKind(const FRogueEncounterBeat& Beat, FRandomStream& Random);
    PROJECTROGUE_API TArray<int32> FormationKinds(ERogueEncounterFormation Formation, int32 Chapter,int32 RingCount=48,float ElapsedRunTime=0.f);
    PROJECTROGUE_API int32 WardenPhaseForHealth(float HealthFraction);
    PROJECTROGUE_API float DurabilityForStage(int32 EnemyKind,float RunProgress);
    PROJECTROGUE_API float DamageForStage(int32 EnemyKind,float RunProgress);
}
