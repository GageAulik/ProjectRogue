#pragma once

#include "CoreMinimal.h"
struct FRogueAudioPolicy;

struct FRogueXPDiagnostics
{
    uint64 RequestedEvents = 0;
    uint64 EmittedEvents = 0;
    uint64 CompletedEvents = 0;
    uint64 DiscardedEvents = 0;
    int32 ActiveNotes = 0;
    int32 QueuedBytes = 0;
    bool bVoicePlaying = false;
};

struct FRogueAudioDiagnostics
{
    uint64 RequestedEvents=0,StartedEvents=0,SampledEvents=0,FallbackEvents=0;
    uint64 DroppedEvents=0,PreemptedVoices=0,PendingProtectedEvents=0;
    int32 ActiveEffectVoices=0,EffectVoiceHighWater=0,ActiveWarnings=0,LoadedSamples=0;
    float CombatGain=1.f;
    uint64 UIHoverEvents=0,UIClickEvents=0,UIUndoEvents=0;
};

/** Immediate sampled effects and independent original XP notes; no replay queue. */
class PROJECTROGUE_API FRogueAudio
{
public:
    /** Game-thread cues. Sword/Spear/Bow/Staff attack cues; SwordImpact,
     *  SpearImpact/ArrowImpact/ArcaneImpact, WolfBite, EarthsplitterImpact,
     *  Packwarden; encounter transition/warning IDs; existing UI/pickup cues. */
    static void Play(const UObject* WorldContext, FName Cue);
    /** Optional sanctuary startup preparation; missing samples use synthesis. */
    static void Preload(const UObject* WorldContext);
    /** Call every game-mode tick, including choice, pause and result phases. */
    static void Tick(const UObject* WorldContext, float DeltaTime);
    /** Apply current preferences to all live effects and the XP voice immediately. */
    static void RefreshVolumes(const UObject* WorldContext);
    /** Stop and release voices during game-mode EndPlay. Safe to call repeatedly. */
    static void Shutdown(const UObject* WorldContext);
    static FRogueXPDiagnostics GetXPDiagnostics(const UObject* WorldContext);
    static FRogueAudioDiagnostics GetDiagnostics(const UObject* WorldContext);
    static TArray<FName> GetSupportedCues();
    static TArray<FSoftObjectPath> GetSamplePaths(FName Cue);
    /** Authored admission policy before optional imported sample duration. */
    static bool GetCuePolicy(FName Cue,FRogueAudioPolicy& Out);
};
