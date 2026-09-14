#pragma once

#include "CoreMinimal.h"

/** Deterministic mono note mixer. No world, audio device, timer or event limit.
 *  Owned and called by the game thread; the procedural wave transports its PCM. */
class PROJECTROGUE_API FRogueXPMixer
{
public:
    static constexpr int32 SampleRate = 24000;
    static constexpr int32 NoteSamples = 2880;
    static constexpr float MaximumAmplitude = .22f;

    void AddEvent();
    void Render(int32 NumSamples, TArray<float>& Output);
    bool IsIdle() const { return Notes.IsEmpty(); }
    int32 GetActiveNoteCount() const { return Notes.Num(); }
    uint64 GetRequestedCount() const { return RequestedCount; }
    uint64 GetEmittedCount() const { return EmittedCount; }
    uint64 GetCompletedCount() const { return CompletedCount; }

private:
    struct FVoice { int32 BankIndex = 0; int32 Cursor = 0; };
    TArray<FVoice> Notes;
    TArray<double> Sum;
    uint64 RequestedCount = 0;
    uint64 EmittedCount = 0;
    uint64 CompletedCount = 0;
};
