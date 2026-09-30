#pragma once
#include "CoreMinimal.h"

struct FRogueAudioPolicy
{
    FName Cue;
    float Duration=.15f;
    float Cooldown=.08f;
    int32 Priority=20;
    int32 MaxConcurrent=2;
    bool bCombat=false;
    bool bWarning=false;
    bool bImmediate=false;
    // Protect an already playing important cue from preemption, never queue it.
    bool bPreserveEvents=false;
};

struct FRogueAudioAdmission
{
    int32 Slot=INDEX_NONE;
    FName Cue;
    uint64 Sequence=0;
    double StartedAt=0;
};

/** Deterministic game-thread admission. No device, world, sample or UObject state. */
class PROJECTROGUE_API FRogueAudioSchedule
{
public:
    static constexpr int32 MaxVoices=10;
    static constexpr int32 MaxCombatVoices=6;
    void Register(const FRogueAudioPolicy& Policy);
    bool Request(FName Cue,double Now);
    bool TakeNext(double Now,FRogueAudioAdmission& Admission);
    void PlaybackFailed(const FRogueAudioAdmission& Admission);
    void Release(int32 Slot);
    /** Forget transient feedback on pause, mute or device interruption. */
    void DiscardCue(FName Cue);
    void Advance(double Now);
    bool IsActive(int32 Slot) const;
    const FRogueAudioPolicy* PolicyFor(FName Cue) const;
    FName CueAt(int32 Slot) const;
    int32 ActiveCount() const;
    int32 WarningCount() const;
    uint64 PendingCount() const;
    uint64 ProtectedPendingCount() const;
    uint64 RequestedCount=0,StartedCount=0,DroppedCount=0,PreemptedCount=0;
    int32 HighWater=0;
    /** Stable across processes: uses text CRC and accepted event ordinal, not FName index. */
    static void Variation(FName Cue,uint64 Sequence,int32 Variants,int32& Variant,float& Pitch);
private:
    struct FCueState {FRogueAudioPolicy Policy;uint64 Pending=0,Sequence=0;double LastStart=-1000,QueuedAt=0;};
    struct FVoice {FName Cue;double EndAt=0,StartedAt=0;bool bActive=false;};
    TArray<FCueState> Cues;
    FVoice Voices[MaxVoices];
    int32 AvailableSlot(const FCueState& Cue) const;
};
