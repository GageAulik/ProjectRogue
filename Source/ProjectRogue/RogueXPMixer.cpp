#include "RogueXPMixer.h"

namespace RogueXPSound
{
    const TArray<TArray<float>>& NoteBank()
    {
        static const TArray<TArray<float>> Bank = []
        {
            // A restrained pentatonic palette; the pitch sequence repeats without
            // growing into an ever-higher chirp during a magnet collection.
            const float Frequencies[] = {880.f, 1046.5f, 1174.66f, 1318.51f, 1567.98f, 1174.66f, 1046.5f, 1318.51f};
            TArray<TArray<float>> Result;
            for (float Frequency : Frequencies)
            {
                TArray<float>& Samples = Result.AddDefaulted_GetRef();
                Samples.SetNumUninitialized(FRogueXPMixer::NoteSamples);
                for (int32 Index = 0; Index < Samples.Num(); ++Index)
                {
                    const float Time = float(Index) / FRogueXPMixer::SampleRate;
                    const float Progress = float(Index) / (Samples.Num() - 1);
                    const float Attack = FMath::Min(1.f, Time / .0045f);
                    const float Envelope = Attack * FMath::Exp(-4.2f * Progress) * FMath::Clamp((1.f - Progress) / .16f, 0.f, 1.f);
                    const float Phase = 2.f * PI * Frequency * (Time + .025f * Time * Progress);
                    Samples[Index] = Envelope * (.055f * FMath::Sin(Phase) + .010f * FMath::Sin(2.f * Phase));
                }
            }
            return Result;
        }();
        return Bank;
    }
}

void FRogueXPMixer::AddEvent()
{
    FVoice Voice;
    Voice.BankIndex = static_cast<int32>(RequestedCount % RogueXPSound::NoteBank().Num());
    Notes.Add(Voice);
    ++RequestedCount;
}

void FRogueXPMixer::Render(int32 NumSamples, TArray<float>& Output)
{
    if (NumSamples <= 0) { Output.Reset(); return; }
    Output.SetNumUninitialized(NumSamples);
    FMemory::Memzero(Output.GetData(), NumSamples * sizeof(float));
    if (Notes.IsEmpty()) return;
    Sum.SetNumUninitialized(NumSamples);
    FMemory::Memzero(Sum.GetData(), NumSamples * sizeof(double));
    const TArray<TArray<float>>& Bank = RogueXPSound::NoteBank();
    for (int32 Index = Notes.Num() - 1; Index >= 0; --Index)
    {
        FVoice& Voice = Notes[Index];
        const TArray<float>& Note = Bank[Voice.BankIndex];
        if (Voice.Cursor == 0) ++EmittedCount;
        const int32 Count = FMath::Min(NumSamples, Note.Num() - Voice.Cursor);
        for (int32 Sample = 0; Sample < Count; ++Sample) Sum[Sample] += Note[Voice.Cursor + Sample];
        Voice.Cursor += Count;
        if (Voice.Cursor == Note.Num()) { ++CompletedCount; Notes.RemoveAtSwap(Index, 1, EAllowShrinking::No); }
    }
    for (int32 Sample = 0; Sample < NumSamples; ++Sample)
    {
        // Smooth saturation keeps any number of overlapping notes finite and
        // bounded, without selecting, muting or stealing individual events.
        const double Signal = Sum[Sample];
        Output[Sample] = static_cast<float>(MaximumAmplitude * Signal / (MaximumAmplitude + FMath::Abs(Signal)));
    }
}
