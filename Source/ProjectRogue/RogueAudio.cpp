#include "RogueAudio.h"
#include "RogueXPMixer.h"
#include "RogueAudioSchedule.h"
#include "RogueAudioState.h"
#include "RogueSettings.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundBase.h"
#include "Misc/PackageName.h"
#include "Misc/Crc.h"

namespace RogueSound
{
    constexpr int32 SampleRate = 24000;

    struct FNote
    {
        float Start;
        float Length;
        float Frequency;
        float EndFrequency;
        float Gain;
        float Decay;
    };

    struct FDefinition
    {
        float Duration = .1f;
        float Volume = .16f;
        float Cooldown = .1f;
        float Noise = 0.f;
        TArray<FNote> Notes;
    };

    struct FCachedCue
    {
        TArray<uint8> PCM;
        FDefinition Definition;
        TArray<TWeakObjectPtr<USoundBase>> Samples;
        float SampleVolume=.3f;
    };

    struct FScene
    {
        TWeakObjectPtr<URogueAudioState> Owner;
        TMap<FName,FCachedCue> Cues;
        FRogueAudioSchedule Schedule;
        uint64 Sampled=0,Fallback=0,ImmediateRequested=0,ImmediateStarted=0;
        float CombatGain=1.f;
        double LastMixAt=0;
        double LastPointerFeedbackAt=-1.;
        uint64 ClickFeedbackFrame=MAX_uint64,UndoFeedbackFrame=MAX_uint64;
        uint64 UIHoverEvents=0,UIClickEvents=0,UIUndoEvents=0;
        float SlotGains[FRogueAudioSchedule::MaxVoices]={};
    };
    // UObjects are held by the registered per-instance owner, never this map.
    TMap<TWeakObjectPtr<UGameInstance>,FScene> Cache;

    struct FXPVoice
    {
        FName Cue;
        TWeakObjectPtr<USoundWaveProcedural> Wave;
        TWeakObjectPtr<UAudioComponent> Voice;
        double EndAt=0.;
        float Gain=1.f;
    };
    struct FXPSource
    {
        FRogueXPMixer Mixer;
        TArray<FXPVoice> Playing;
        TArray<float> Samples;
        TArray<uint8> PCM;
        TMap<FName,uint64> Sequences;
        uint64 Started=0,Completed=0,Dropped=0;
    };
    TMap<TWeakObjectPtr<UGameInstance>, FXPSource> XPSources;

    float EffectsGain(UGameInstance* Instance)
    {
        const auto* Preferences=Instance?Instance->GetSubsystem<URogueSettings>():nullptr;
        return Preferences?Preferences->GetEffectsGain():1.f;
    }

    void ReleaseXPVoice(UGameInstance* Instance,FXPVoice& Playing)
    {
        if(auto* Voice=Playing.Voice.Get())
        {Voice->SetVolumeMultiplier(0.f);Voice->Stop();Voice->DestroyComponent();Instance->UnregisterReferencedObject(Voice);}
        if(auto* Wave=Playing.Wave.Get())
        {Wave->ResetAudio();Instance->UnregisterReferencedObject(Wave);}
    }
    void UpdateXP(UGameInstance* Instance,FXPSource& Source,bool bDiscardAll)
    {
        const double Now=FPlatformTime::Seconds();
        for(int32 Index=Source.Playing.Num()-1;Index>=0;--Index)
        {
            auto& Playing=Source.Playing[Index];auto* Voice=Playing.Voice.Get();
            const bool bDiscard=bDiscardAll||EffectsGain(Instance)<=0.f;
            if(bDiscard||!Voice||!Voice->IsPlaying()||Now>=Playing.EndAt)
            {
                if(Playing.Cue==TEXT("XP"))
                {if(!bDiscard&&Now>=Playing.EndAt)++Source.Completed;else ++Source.Dropped;}
                ReleaseXPVoice(Instance,Playing);Source.Playing.RemoveAtSwap(Index,1,EAllowShrinking::No);
            }
            else Voice->SetVolumeMultiplier(Playing.Gain*EffectsGain(Instance));
        }
    }
    bool StartPickup(UWorld* World,UGameInstance* Instance,FXPSource& Source,FName Cue,
        const TArray<uint8>& PCM,float Duration,float Gain,float Pitch=1.f)
    {
        FXPVoice Playing;Playing.Cue=Cue;Playing.Gain=Gain;auto* Wave=NewObject<USoundWaveProcedural>(Instance);
        Wave->SetSampleRate(FRogueXPMixer::SampleRate);Wave->NumChannels=1;
        Wave->Duration=Duration;
        Wave->SoundGroup=SOUNDGROUP_Effects;Wave->bLooping=false;
        Wave->VirtualizationMode=EVirtualizationMode::Disabled;
        Wave->QueueAudio(PCM.GetData(),PCM.Num());
        Instance->RegisterReferencedObject(Wave);Playing.Wave=Wave;
        auto* Voice=UGameplayStatics::CreateSound2D(World,Wave,Gain*EffectsGain(Instance),Pitch,0.f,nullptr,false,false);
        if(!Voice){if(Cue==TEXT("XP"))++Source.Dropped;ReleaseXPVoice(Instance,Playing);return false;}
        Instance->RegisterReferencedObject(Voice);Playing.Voice=Voice;
        Voice->bOverridePriority=true;Voice->Priority=Cue==TEXT("XP")?100.f:80.f;
        Voice->Play();
        if(!Voice->IsPlaying()){if(Cue==TEXT("XP"))++Source.Dropped;ReleaseXPVoice(Instance,Playing);return false;}
        if(Cue==TEXT("XP"))++Source.Started;
        // Only the ordinary short device-buffer allowance follows the existing
        // original note; interrupted voices are released and never restarted.
        Playing.EndAt=FPlatformTime::Seconds()+Duration/Pitch+.08;
        Source.Playing.Add(MoveTemp(Playing));return true;
    }
    void PlayXP(UWorld* World,UGameInstance* Instance,FXPSource& Source)
    {
        // Render just this original note and start it at collection time. There
        // is no shared PCM transport, admission queue, cooldown or XP voice cap.
        UpdateXP(Instance,Source,false);
        Source.Mixer.AddEvent();Source.Mixer.Render(FRogueXPMixer::NoteSamples,Source.Samples);
        Source.PCM.SetNumUninitialized(Source.Samples.Num()*sizeof(int16));
        for(int32 Index=0;Index<Source.Samples.Num();++Index)
        {
            const int16 Sample=static_cast<int16>(FMath::RoundToInt(Source.Samples[Index]*32767.f));
            FMemory::Memcpy(Source.PCM.GetData()+Index*sizeof(int16),&Sample,sizeof(int16));
        }
        StartPickup(World,Instance,Source,TEXT("XP"),Source.PCM,float(FRogueXPMixer::NoteSamples)/FRogueXPMixer::SampleRate,1.f);
    }

    bool Define(FName Cue, FDefinition& Result)
    {
        if(Cue==TEXT("UIHover"))
        {
            Result={.036f,.105f,0.f,.035f,{{0.f,.029f,1960.f,1260.f,.32f,7.f}}};
        }
        else if(Cue==TEXT("UIClick"))
        {
            Result={.055f,.145f,0.f,.06f,{{0.f,.044f,840.f,360.f,.38f,6.f},{0.f,.030f,1680.f,1120.f,.10f,7.f}}};
        }
        else if(Cue==TEXT("UIUndo"))
        {
            Result={.066f,.135f,0.f,.035f,{{0.f,.057f,510.f,220.f,.35f,6.f},{.010f,.038f,760.f,380.f,.12f,7.f}}};
        }
        else if (Cue == TEXT("Menu"))
        {
            Result = { .09f, .13f, .12f, 0.f,
                { {0.f, .07f, 659.25f, 659.25f, .42f, 4.f}, {.018f, .065f, 987.77f, 987.77f, .18f, 5.f} } };
        }
        else if (Cue == TEXT("Embark"))
        {
            Result = { .82f, .27f, 1.f, 0.f,
                { {0.f, .82f, 146.83f, 146.83f, .46f, 4.f}, {0.f, .68f, 293.66f, 293.66f, .24f, 5.f},
                  {.012f, .58f, 440.f, 440.f, .11f, 6.f}, {.09f, .63f, 587.33f, 587.33f, .09f, 5.f} } };
        }
        else if (Cue == TEXT("Spear"))
        {
            Result = { .095f, .12f, .045f, .21f,
                { {0.f, .085f, 640.f, 175.f, .21f, 3.f}, {.012f, .055f, 1180.f, 420.f, .075f, 4.f} } };
        }
        else if (Cue == TEXT("Sword"))
        {
            Result = { .13f,.14f,.07f,.29f,
                { {0.f,.12f,510.f,128.f,.23f,3.f}, {.015f,.075f,1640.f,580.f,.08f,5.f} } };
        }
        else if (Cue == TEXT("SwordImpact"))
        {
            Result = { .10f, .13f, .075f, .28f,
                { {0.f,.085f,185.f,72.f,.28f,5.f}, {.008f,.065f,1260.f,710.f,.12f,6.f} } };
        }
        else if (Cue == TEXT("SpearImpact"))
        {
            Result = { .095f,.13f,.075f,.22f,
                { {0.f,.080f,315.f,98.f,.27f,5.f}, {.004f,.042f,1880.f,860.f,.10f,6.f} } };
        }
        else if (Cue == TEXT("WolfBite"))
        {
            Result = { .15f,.12f,.09f,.35f,
                { {0.f,.14f,160.f,62.f,.27f,4.f}, {.006f,.075f,320.f,90.f,.13f,4.f} } };
        }
        else if (Cue == TEXT("EarthsplitterImpact"))
        {
            Result = { .48f,.25f,.18f,.36f,
                { {0.f,.46f,105.f,38.f,.38f,4.f}, {.018f,.21f,470.f,115.f,.12f,5.f} } };
        }
        else if (Cue == TEXT("Packwarden"))
        {
            Result = { .45f,.16f,1.2f,.025f,
                { {0.f,.42f,146.83f,196.f,.25f,3.f}, {.05f,.36f,440.f,587.33f,.12f,4.f} } };
        }
        else if (Cue == TEXT("ArrowImpact"))
        {
            Result = { .065f, .095f, .09f, .18f,
                { {0.f,.060f,640.f,155.f,.23f,6.f} } };
        }
        else if (Cue == TEXT("ArcaneImpact"))
        {
            Result = { .22f, .115f, .13f, .06f,
                { {0.f,.20f,311.f,155.f,.22f,4.f}, {.015f,.14f,933.f,622.f,.14f,5.f} } };
        }
        else if(Cue==TEXT("RimeWardReady"))
        {
            Result={.36f,.13f,.3f,.015f,{{0,.30f,880.f,1174.66f,.24f,4},
                {.045f,.27f,1760.f,2349.32f,.08f,5},{.10f,.23f,1320.f,1568.f,.08f,5}}};
        }
        else if(Cue==TEXT("RimeWardShatter"))
        {
            Result={.36f,.22f,.1f,.34f,{{0,.09f,2140.f,920.f,.27f,7},
                {.015f,.27f,1580.f,640.f,.17f,5},{.05f,.25f,2780.f,1120.f,.07f,6}}};
        }
        else if (Cue == TEXT("Bow"))
        {
            Result = { .09f, .15f, .1f, .08f,
                { {0.f, .075f, 430.f, 315.f, .29f, 4.f}, {0.f, .04f, 1280.f, 720.f, .10f, 5.f} } };
        }
        else if (Cue == TEXT("Staff"))
        {
            Result = { .25f, .17f, .2f, .08f,
                { {0.f, .25f, 196.f, 147.f, .33f, 3.f}, {.017f, .20f, 392.f, 294.f, .16f, 4.f}, {.02f, .13f, 784.f, 587.f, .09f, 4.f} } };
        }
        else if (Cue == TEXT("Blink"))
        {
            Result = { .23f, .17f, .25f, .05f,
                { {0.f,.16f,440.f,1174.66f,.18f,2.f}, {.06f,.17f,880.f,587.33f,.16f,4.f} } };
        }
        else if (Cue == TEXT("Hex"))
        {
            Result = { .33f, .17f, .26f, .045f,
                { {0.f,.28f,146.83f,196.f,.28f,3.f}, {.015f,.26f,440.f,587.33f,.15f,4.f}, {.045f,.28f,659.25f,783.99f,.08f,4.f} } };
        }
        else if (Cue == TEXT("Forge"))
        {
            Result = { .47f, .20f, .5f, .055f,
                { {0.f,.12f,220.f,146.f,.27f,5.f}, {.025f,.40f,587.33f,587.33f,.18f,5.f}, {.04f,.43f,1174.66f,1174.66f,.08f,6.f} } };
        }
        else if (Cue == TEXT("Hit"))
        {
            Result = { .12f, .25f, .22f, .45f,
                { {0.f, .12f, 145.f, 76.f, .43f, 3.f}, {0.f, .06f, 284.f, 132.f, .15f, 5.f} } };
        }
        else if (Cue == TEXT("EnemyDeath"))
        {
            Result = { .16f, .10f, .10f, .24f,
                { {0.f, .10f, 190.f, 64.f, .24f, 5.f}, {.025f,.13f,466.f,233.f,.075f,5.f} } };
        }
        else if (Cue == TEXT("Loot"))
        {
            Result = { .35f, .19f, .2f, 0.f,
                { {0.f, .20f, 783.99f, 783.99f, .30f, 4.f}, {.065f, .22f, 1174.66f, 1174.66f, .24f, 4.f}, {.13f, .22f, 1567.98f, 1567.98f, .13f, 5.f} } };
        }
        else if (Cue == TEXT("Health"))
        {
            Result = { .42f, .21f, .2f, 0.f,
                { {0.f, .31f, 440.f, 440.f, .29f, 3.f}, {.085f, .33f, 659.25f, 659.25f, .20f, 4.f} } };
        }
        else if (Cue == TEXT("Magnet"))
        {
            Result = { .48f, .18f, .3f, .04f,
                { {0.f, .36f, 330.f, 880.f, .22f, 2.f}, {.11f, .37f, 659.25f, 1318.51f, .15f, 3.f} } };
        }
        else if (Cue == TEXT("Interact"))
        {
            Result = { .31f, .18f, .18f, 0.f,
                { {0.f, .31f, 293.66f, 293.66f, .34f, 4.f}, {.012f, .25f, 587.33f, 587.33f, .17f, 5.f}, {.012f, .20f, 880.f, 880.f, .08f, 6.f} } };
        }
        else if (Cue == TEXT("LevelUp"))
        {
            Result = { .69f, .22f, .9f, 0.f,
                { {0.f, .32f, 587.33f, 587.33f, .30f, 4.f}, {.11f, .34f, 739.99f, 739.99f, .28f, 4.f},
                  {.22f, .36f, 880.f, 880.f, .27f, 4.f}, {.33f, .36f, 1174.66f, 1174.66f, .24f, 4.f} } };
        }
        else if (Cue == TEXT("Dodge"))
        {
            Result = { .18f, .17f, .3f, .42f,
                { {0.f, .18f, 430.f, 125.f, .12f, 2.f} } };
        }
        else if (Cue == TEXT("Defeat"))
        {
            Result = { 1.08f, .25f, 1.5f, 0.f,
                { {0.f, .72f, 220.f, 216.f, .33f, 3.f}, {.22f, .66f, 174.61f, 171.f, .31f, 3.f},
                  {.43f, .65f, 146.83f, 144.f, .36f, 3.f}, {.43f, .60f, 73.42f, 72.f, .19f, 3.f} } };
        }
        else if (Cue == TEXT("Victory"))
        {
            Result = { 1.35f, .24f, 1.7f, 0.f,
                { {0.f, .45f, 293.66f, 293.66f, .31f, 3.f}, {.15f, .46f, 440.f, 440.f, .29f, 3.f},
                  {.30f, .50f, 587.33f, 587.33f, .27f, 3.f}, {.49f, .86f, 739.99f, 739.99f, .21f, 3.f},
                  {.49f, .86f, 880.f, 880.f, .20f, 3.f}, {.49f, .86f, 587.33f, 587.33f, .23f, 3.f} } };
        }
        else if(Cue==TEXT("EliteBulwarkWarn")||Cue==TEXT("EliteFissureWarn")||Cue==TEXT("EliteRallyWarn"))
        {
            const float F= Cue==TEXT("EliteBulwarkWarn")?185.f:Cue==TEXT("EliteFissureWarn")?130.f:247.f;
            Result={.56f,.28f,.55f,.045f,{{0,.22f,F,F*.75f,.32f,3},{.25f,.28f,F*1.5f,F,.27f,4}}};
        }
        else if(Cue==TEXT("WardenArrival")||Cue==TEXT("WardenPhase")||Cue==TEXT("AsterionArrival")||Cue==TEXT("AsterionDefeated"))
        {
            const float F=Cue==TEXT("AsterionArrival")?92.f:Cue==TEXT("AsterionDefeated")?220.f:110.f;
            Result={1.3f,.31f,1.1f,.03f,{{0,.85f,F,F,.34f,3},{.18f,.75f,F*1.5f,F*1.25f,.25f,3},{.4f,.8f,F*3.f,F*2.f,.16f,4}}};
        }
        else if(Cue==TEXT("WardenSealWarn")||Cue==TEXT("WardenTitheWarn")||Cue==TEXT("WardenWakeWarn")||
            Cue==TEXT("AsterionChargeWarn")||Cue==TEXT("AsterionStompWarn"))
        {
            const float F=Cue==TEXT("WardenSealWarn")?220.f:Cue==TEXT("WardenTitheWarn")?277.f:Cue==TEXT("WardenWakeWarn")?165.f:Cue==TEXT("AsterionChargeWarn")?98.f:130.f;
            Result={.72f,.31f,.5f,.06f,{{0,.28f,F,F*1.25f,.34f,3},{.29f,.40f,F*1.5f,F,.30f,4}}};
        }
        else return false;
        return true;
    }

    void Synthesize(FName Cue, FCachedCue& Entry)
    {
        const int32 Samples = FMath::CeilToInt(Entry.Definition.Duration * SampleRate);
        Entry.PCM.SetNumZeroed(Samples * sizeof(int16));
        FRandomStream Random(static_cast<int32>(FCrc::StrCrc32(*Cue.ToString())));
        float FilteredNoise = 0.f;
        for (int32 Index = 0; Index < Samples; ++Index)
        {
            const float Time = float(Index) / SampleRate;
            float Signal = 0.f;
            for (const FNote& Note : Entry.Definition.Notes)
            {
                const float Local = Time - Note.Start;
                if (Local < 0.f || Local >= Note.Length) continue;
                const float Progress = Local / Note.Length;
                const float Attack = FMath::Min(1.f, Local / .004f);
                const float Tail = FMath::Clamp((1.f - Progress) / .13f, 0.f, 1.f);
                const float Envelope = Attack * Tail * FMath::Exp(-Note.Decay * Progress);
                const float Phase = 2.f * PI * (Note.Frequency * Local + .5f * (Note.EndFrequency - Note.Frequency) / Note.Length * Local * Local);
                Signal += FMath::Sin(Phase) * Envelope * Note.Gain;
            }
            if (Entry.Definition.Noise > 0.f)
            {
                // A small filtered-noise transient gives the spear and dodge a physical texture.
                FilteredNoise = FMath::Lerp(FilteredNoise, Random.FRandRange(-1.f, 1.f), .42f);
                const float Progress = Time / Entry.Definition.Duration;
                const float Envelope = FMath::Min(1.f, Time / .006f) * FMath::Exp(-5.f * Progress) * FMath::Clamp((1.f - Progress) * 12.f, 0.f, 1.f);
                Signal += FilteredNoise * Entry.Definition.Noise * Envelope;
            }
            const int16 Sample = static_cast<int16>(FMath::RoundToInt(FMath::Clamp(Signal, -.93f, .93f) * 32767.f));
            FMemory::Memcpy(Entry.PCM.GetData() + Index * sizeof(int16), &Sample, sizeof(int16));
        }
    }

    FName Canonical(FName Cue){return Cue==TEXT("MeleeImpact")?FName(TEXT("SwordImpact")):Cue;}

    FScene& SceneFor(UGameInstance* Instance)
    {
        FScene& Scene=Cache.FindOrAdd(Instance);
        if(!Scene.Owner.IsValid())
        {
            Scene=FScene();auto* Owner=NewObject<URogueAudioState>(Instance);
            Owner->Voices.SetNum(FRogueAudioSchedule::MaxVoices);Owner->ProceduralWaves.SetNum(FRogueAudioSchedule::MaxVoices);
            Instance->RegisterReferencedObject(Owner);Scene.Owner=Owner;
        }
        return Scene;
    }

    bool Prepare(FScene& Scene,FName Cue)
    {
        if(Scene.Cues.Contains(Cue))return true;
        FDefinition Definition;if(!Define(Cue,Definition))return false;
        FCachedCue& Entry=Scene.Cues.Add(Cue);Entry.Definition=MoveTemp(Definition);
        FRogueAudioPolicy Policy;FRogueAudio::GetCuePolicy(Cue,Policy);
        Entry.SampleVolume=Policy.bWarning?.36f:Policy.bCombat?.20f:.22f;
        if(Cue==TEXT("EarthsplitterImpact"))Entry.SampleVolume=.32f;
        if(Cue==TEXT("Staff")||Cue==TEXT("ArcaneImpact")||Cue==TEXT("ArrowImpact"))Entry.SampleVolume=.14f;
        if(Cue==TEXT("WardenTitheWarn"))Entry.SampleVolume=.28f;
        if(Cue==TEXT("WolfBite"))Entry.SampleVolume=.12f;
        if(Cue==TEXT("Packwarden"))Entry.SampleVolume=.14f;
        for(const FSoftObjectPath& Path:FRogueAudio::GetSamplePaths(Cue))
        {
            // Avoid missing-package warnings: an absent optional sample is a
            // supported synthesized fallback, not a failed gameplay event.
            if(!FPackageName::DoesPackageExist(Path.GetLongPackageName()))continue;
            if(auto* Sound=Cast<USoundBase>(Path.TryLoad()))
            {
                // Keep cue timelines moving while the user's volume is zero;
                // unmuting must never replay a backlog of pickups or warnings.
                Sound->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
                Entry.Samples.Add(Sound);Scene.Owner->Samples.AddUnique(Sound);
                Policy.Duration=FMath::Max(Policy.Duration,FMath::Clamp(Sound->GetDuration(),.025f,4.6f)/.965f+.08f);
            }
        }
        if(Entry.Samples.IsEmpty())Synthesize(Cue,Entry);
        Scene.Schedule.Register(Policy);return true;
    }

    void StopSlot(FScene& Scene,int32 Slot)
    {
        auto* Owner=Scene.Owner.Get();if(!Owner||!Owner->Voices.IsValidIndex(Slot))return;
        if(auto* Voice=Owner->Voices[Slot].Get()){Voice->Stop();Voice->DestroyComponent();}
        Owner->Voices[Slot]=nullptr;Owner->ProceduralWaves[Slot]=nullptr;Scene.SlotGains[Slot]=0.f;
    }

    void UpdateMix(FScene& Scene,double Now)
    {
        const float Dt=Scene.LastMixAt?FMath::Clamp(float(Now-Scene.LastMixAt),0.f,.1f):.016f;Scene.LastMixAt=Now;
        const float Target=Scene.Schedule.WarningCount()? .28f:1.f;
        Scene.CombatGain=Target<Scene.CombatGain?Target:FMath::FInterpTo(Scene.CombatGain,Target,Dt,6.f);
        const float UserGain=EffectsGain(Scene.Owner.IsValid()?Scene.Owner->GetTypedOuter<UGameInstance>():nullptr);
        if(auto* Owner=Scene.Owner.Get())for(int32 I=0;I<Owner->Voices.Num();++I)
            if(auto* Voice=Owner->Voices[I].Get())if(const auto* Policy=Scene.Schedule.PolicyFor(Scene.Schedule.CueAt(I)))
                Voice->SetVolumeMultiplier(Scene.SlotGains[I]*(Policy->bCombat?Scene.CombatGain:1.f)*UserGain);
    }

    void Flush(FScene& Scene,UWorld* World,double Now)
    {
        Scene.Schedule.Advance(Now);auto* Owner=Scene.Owner.Get();if(!Owner)return;
        for(int32 I=0;I<FRogueAudioSchedule::MaxVoices;++I)
        {
            if(!Scene.Schedule.IsActive(I))StopSlot(Scene,I);
            else if(Owner->Voices[I]&&!Owner->Voices[I]->IsPlaying())
            {Scene.Schedule.Release(I);StopSlot(Scene,I);}
        }
        FRogueAudioAdmission Admission;
        for(int32 Attempt=0;Attempt<FRogueAudioSchedule::MaxVoices&&Scene.Schedule.TakeNext(Now,Admission);++Attempt)
        {
            StopSlot(Scene,Admission.Slot);FCachedCue* Entry=Scene.Cues.Find(Admission.Cue);
            if(!Entry){Scene.Schedule.PlaybackFailed(Admission);continue;}
            int32 Variant=0;float Pitch=1.f;FRogueAudioSchedule::Variation(Admission.Cue,Admission.Sequence,Entry->Samples.Num(),Variant,Pitch);
            USoundBase* Sound=Entry->Samples.IsValidIndex(Variant)?Entry->Samples[Variant].Get():nullptr;
            const bool Sampled=Sound!=nullptr;
            if(!Sound)
            {
                if(Entry->PCM.IsEmpty())Synthesize(Admission.Cue,*Entry);
                auto* Wave=NewObject<USoundWaveProcedural>(Owner);Wave->SetSampleRate(SampleRate);Wave->NumChannels=1;
                Wave->Duration=Entry->Definition.Duration;Wave->SoundGroup=SOUNDGROUP_Effects;Wave->bLooping=false;
                Wave->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
                Wave->QueueAudio(Entry->PCM.GetData(),Entry->PCM.Num());Owner->ProceduralWaves[Admission.Slot]=Wave;Sound=Wave;
            }
            const auto* Policy=Scene.Schedule.PolicyFor(Admission.Cue);
            const float Gain=Sampled?Entry->SampleVolume:Entry->Definition.Volume;
            UAudioComponent* Voice=UGameplayStatics::CreateSound2D(World,Sound,Gain*EffectsGain(World->GetGameInstance()),Pitch,0.f,nullptr,false,false);
            if(!Voice){Scene.Schedule.PlaybackFailed(Admission);StopSlot(Scene,Admission.Slot);continue;}
            Voice->bOverridePriority=true;Voice->Priority=FMath::Clamp(float(Policy?Policy->Priority:20),1.f,100.f);
            Owner->Voices[Admission.Slot]=Voice;Scene.SlotGains[Admission.Slot]=Gain;
            // Warnings immediately gain room; recovery is smoothed on subsequent ticks.
            UpdateMix(Scene,Now);Voice->Play();
            if(!Voice->IsPlaying()){Scene.Schedule.PlaybackFailed(Admission);StopSlot(Scene,Admission.Slot);continue;}
            if(Sampled)++Scene.Sampled;else ++Scene.Fallback;
        }
        UpdateMix(Scene,Now);
    }
}

bool FRogueAudio::GetCuePolicy(FName Cue,FRogueAudioPolicy& Out)
{
    if(Cue==TEXT("XP"))
    {Out=FRogueAudioPolicy();Out.Cue=Cue;Out.bImmediate=true;Out.Cooldown=0.f;Out.MaxConcurrent=MAX_int32;Out.Duration=.12f;return true;}
    Cue=RogueSound::Canonical(Cue);RogueSound::FDefinition Definition;
    if(!RogueSound::Define(Cue,Definition))return false;
    Out=FRogueAudioPolicy();Out.Cue=Cue;Out.Cooldown=Definition.Cooldown;
    Out.Duration=Definition.Duration/.965f+.08f;
    const FString Name=Cue.ToString();
    Out.bWarning=Name.StartsWith(TEXT("Elite"))||Name.StartsWith(TEXT("Warden"))||Name.StartsWith(TEXT("Asterion"));
    Out.bCombat=Cue==TEXT("Sword")||Cue==TEXT("Spear")||Cue==TEXT("Bow")||Cue==TEXT("Staff")||Name.EndsWith(TEXT("Impact"))||
        Cue==TEXT("WolfBite")||Cue==TEXT("EnemyDeath")||Cue==TEXT("Hex");
    // Important live reward voices retain their priority, never a replay queue.
    Out.bPreserveEvents=Cue==TEXT("Loot")||Cue==TEXT("Health")||Cue==TEXT("Magnet")||Cue==TEXT("LevelUp");
    Out.Priority=Out.bWarning?(Name.StartsWith(TEXT("Warden"))?120:Name.StartsWith(TEXT("Asterion"))?110:100):
        Out.bPreserveEvents?80:Out.bCombat?20:50;
    Out.MaxConcurrent=Out.bCombat?2:1;
    if(Cue==TEXT("UIHover")||Cue==TEXT("UIClick")||Cue==TEXT("UIUndo"))
    {Out.bImmediate=true;Out.Cooldown=0.f;Out.MaxConcurrent=MAX_int32;Out.Priority=75;}
    if(Out.bPreserveEvents){Out.bImmediate=true;Out.Cooldown=0.f;Out.MaxConcurrent=MAX_int32;}
    if(Cue==TEXT("Defeat")||Cue==TEXT("Victory"))Out.Priority=130;
    if(Cue==TEXT("RimeWardShatter"))Out.Priority=85;
    return true;
}

void FRogueAudio::Play(const UObject* WorldContext, FName Cue)
{
    if (!IsInGameThread() || !GEngine || !WorldContext) return;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
    UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    if (!World || !Instance || World->GetNetMode() == NM_DedicatedServer || !World->AllowAudioPlayback()) return;
    if(RogueSound::EffectsGain(Instance)<=0.f)return;

    for (auto It = RogueSound::Cache.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid()) It.RemoveCurrent();
    }
    for (auto It = RogueSound::XPSources.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
    if (Cue == TEXT("XP"))
    {
        RogueSound::FXPSource& Source = RogueSound::XPSources.FindOrAdd(Instance);
        RogueSound::PlayXP(World,Instance,Source);
        return;
    }
    Cue=RogueSound::Canonical(Cue);
    auto& Scene=RogueSound::SceneFor(Instance);if(!RogueSound::Prepare(Scene,Cue))return;
    const bool PointerFeedback=Cue==TEXT("UIClick")||Cue==TEXT("UIUndo");
    if(PointerFeedback)
    {
        // HUD dispatch and controller polling can observe the same press.
        // The press is one sound, and the old action cue must not double it.
        uint64& FeedbackFrame=Cue==TEXT("UIClick")?Scene.ClickFeedbackFrame:Scene.UndoFeedbackFrame;
        if(FeedbackFrame==GFrameCounter)return;
        FeedbackFrame=GFrameCounter;Scene.LastPointerFeedbackAt=FPlatformTime::Seconds();
    }
    if(Cue==TEXT("Menu")&&FPlatformTime::Seconds()-Scene.LastPointerFeedbackAt<.14)return;
    FRogueAudioPolicy Policy;GetCuePolicy(Cue,Policy);
    if(Policy.bImmediate)
    {
        auto& Source=RogueSound::XPSources.FindOrAdd(Instance);RogueSound::UpdateXP(Instance,Source,false);
        auto& Entry=Scene.Cues[Cue];int32 Variant=0;float Pitch=1.f;
        FRogueAudioSchedule::Variation(Cue,Source.Sequences.FindOrAdd(Cue)++,0,Variant,Pitch);
        ++Scene.ImmediateRequested;
        if(RogueSound::StartPickup(World,Instance,Source,Cue,Entry.PCM,Entry.Definition.Duration,Entry.Definition.Volume,Pitch))
        {
            ++Scene.ImmediateStarted;++Scene.Fallback;
            if(Cue==TEXT("UIHover"))++Scene.UIHoverEvents;
            if(Cue==TEXT("UIClick"))++Scene.UIClickEvents;
            if(Cue==TEXT("UIUndo"))++Scene.UIUndoEvents;
        }
        return;
    }
    const double Now=FPlatformTime::Seconds();Scene.Schedule.Request(Cue,Now);RogueSound::Flush(Scene,World,Now);
}

void FRogueAudio::Tick(const UObject* WorldContext, float DeltaTime)
{
    if (!IsInGameThread() || !GEngine || !WorldContext) return;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
    UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    if (!Instance || !World->AllowAudioPlayback() || World->GetNetMode() == NM_DedicatedServer) return;
    if(auto* Scene=RogueSound::Cache.Find(Instance))RogueSound::Flush(*Scene,World,FPlatformTime::Seconds());
    RogueSound::FXPSource* Source = RogueSound::XPSources.Find(Instance);
    if (!Source) return;
    RogueSound::UpdateXP(Instance,*Source,false);
}

void FRogueAudio::RefreshVolumes(const UObject* WorldContext)
{
    if (!IsInGameThread() || !GEngine || !WorldContext) return;
    UWorld* World=GEngine->GetWorldFromContextObject(WorldContext,EGetWorldErrorMode::ReturnNull);
    UGameInstance* Instance=World?World->GetGameInstance():WorldContext->GetTypedOuter<UGameInstance>();
    if(!Instance) return;
    if(auto* Scene=RogueSound::Cache.Find(Instance))
    {
        RogueSound::UpdateMix(*Scene,FPlatformTime::Seconds());
    }
    if(auto* Source=RogueSound::XPSources.Find(Instance))
        RogueSound::UpdateXP(Instance,*Source,RogueSound::EffectsGain(Instance)<=0.f);
}

FRogueXPDiagnostics FRogueAudio::GetXPDiagnostics(const UObject* WorldContext)
{
    FRogueXPDiagnostics Result;
    if (!IsInGameThread() || !GEngine || !WorldContext) return Result;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
    UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    const RogueSound::FXPSource* Source = Instance ? RogueSound::XPSources.Find(Instance) : nullptr;
    if (!Source) return Result;
    Result.RequestedEvents = Source->Mixer.GetRequestedCount();
    Result.EmittedEvents = Source->Started;
    Result.CompletedEvents = Source->Completed;
    Result.DiscardedEvents = Source->Dropped;
    // QueuedBytes describes deferred transport, which no longer exists. Each
    // active component contains only its own already-started note's PCM.
    for(const auto& Playing:Source->Playing)
        if(Playing.Cue==TEXT("XP"))
        {++Result.ActiveNotes;if(const auto* Voice=Playing.Voice.Get())Result.bVoicePlaying|=Voice->IsPlaying();}
    return Result;
}

void FRogueAudio::Shutdown(const UObject* WorldContext)
{
    if (!IsInGameThread() || !GEngine || !WorldContext) return;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
    UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    if (!Instance) return;
    if (RogueSound::FXPSource* Source = RogueSound::XPSources.Find(Instance))
        RogueSound::UpdateXP(Instance,*Source,true);
    RogueSound::XPSources.Remove(Instance);
    if (RogueSound::FScene* Scene = RogueSound::Cache.Find(Instance))
    {
        for(int32 Slot=0;Slot<FRogueAudioSchedule::MaxVoices;++Slot)RogueSound::StopSlot(*Scene,Slot);
        if(URogueAudioState* Owner=Scene->Owner.Get())
        {
            Owner->Samples.Reset();Owner->Voices.Reset();Owner->ProceduralWaves.Reset();
            Instance->UnregisterReferencedObject(Owner);
        }
    }
    RogueSound::Cache.Remove(Instance);
}

void FRogueAudio::Preload(const UObject* WorldContext)
{
    if(!IsInGameThread()||!GEngine||!WorldContext)return;
    UWorld* World=GEngine->GetWorldFromContextObject(WorldContext,EGetWorldErrorMode::ReturnNull);
    UGameInstance* Instance=World?World->GetGameInstance():nullptr;
    if(!Instance||!World->AllowAudioPlayback()||World->GetNetMode()==NM_DedicatedServer)return;
    auto& Scene=RogueSound::SceneFor(Instance);
    for(FName Cue:GetSupportedCues())if(Cue!=TEXT("XP"))RogueSound::Prepare(Scene,RogueSound::Canonical(Cue));
}

FRogueAudioDiagnostics FRogueAudio::GetDiagnostics(const UObject* WorldContext)
{
    FRogueAudioDiagnostics Result;
    if(!IsInGameThread()||!GEngine||!WorldContext)return Result;
    UWorld* World=GEngine->GetWorldFromContextObject(WorldContext,EGetWorldErrorMode::ReturnNull);
    const auto* Scene=World&&World->GetGameInstance()?RogueSound::Cache.Find(World->GetGameInstance()):nullptr;
    if(!Scene)return Result;
    Result.RequestedEvents=Scene->Schedule.RequestedCount+Scene->ImmediateRequested;Result.StartedEvents=Scene->Schedule.StartedCount+Scene->ImmediateStarted;
    Result.UIHoverEvents=Scene->UIHoverEvents;Result.UIClickEvents=Scene->UIClickEvents;Result.UIUndoEvents=Scene->UIUndoEvents;
    Result.SampledEvents=Scene->Sampled;Result.FallbackEvents=Scene->Fallback;
    Result.DroppedEvents=Scene->Schedule.DroppedCount;Result.PreemptedVoices=Scene->Schedule.PreemptedCount;
    Result.PendingProtectedEvents=Scene->Schedule.ProtectedPendingCount();Result.ActiveEffectVoices=Scene->Schedule.ActiveCount();
    Result.EffectVoiceHighWater=Scene->Schedule.HighWater;Result.ActiveWarnings=Scene->Schedule.WarningCount();Result.CombatGain=Scene->CombatGain;
    if(const auto* Owner=Scene->Owner.Get())Result.LoadedSamples=Owner->Samples.Num();
    return Result;
}

TArray<FName> FRogueAudio::GetSupportedCues()
{
    return {TEXT("Menu"),TEXT("UIHover"),TEXT("UIClick"),TEXT("UIUndo"),TEXT("Embark"),TEXT("Spear"),TEXT("Sword"),TEXT("MeleeImpact"),TEXT("SwordImpact"),TEXT("SpearImpact"),
        TEXT("ArrowImpact"),TEXT("ArcaneImpact"),TEXT("Bow"),TEXT("Staff"),TEXT("WolfBite"),TEXT("EarthsplitterImpact"),TEXT("Packwarden"),
        TEXT("Blink"),TEXT("Hex"),TEXT("Forge"),TEXT("Hit"),TEXT("EnemyDeath"),TEXT("Loot"),TEXT("Health"),TEXT("Magnet"),TEXT("Interact"),
        TEXT("LevelUp"),TEXT("Dodge"),TEXT("Defeat"),TEXT("Victory"),TEXT("XP"),
        TEXT("RimeWardReady"),TEXT("RimeWardShatter"),
        TEXT("EliteBulwarkWarn"),TEXT("EliteFissureWarn"),TEXT("EliteRallyWarn"),TEXT("WardenArrival"),TEXT("WardenPhase"),
        TEXT("WardenSealWarn"),TEXT("WardenTitheWarn"),TEXT("WardenWakeWarn"),TEXT("AsterionArrival"),TEXT("AsterionChargeWarn"),
        TEXT("AsterionStompWarn"),TEXT("AsterionDefeated")};
}

TArray<FSoftObjectPath> FRogueAudio::GetSamplePaths(FName Cue)
{
    Cue=RogueSound::Canonical(Cue);TArray<FString> Names;
    if(Cue==TEXT("Sword"))Names={TEXT("S_Sword_01"),TEXT("S_Sword_02"),TEXT("S_Sword_03")};
    else if(Cue==TEXT("Spear"))Names={TEXT("S_Spear_01"),TEXT("S_Spear_02")};
    else if(Cue==TEXT("SwordImpact"))Names={TEXT("S_SwordImpact_01"),TEXT("S_SwordImpact_02"),TEXT("S_SwordImpact_03")};
    else if(Cue==TEXT("Bow")||Cue==TEXT("SpearImpact")||Cue==TEXT("ArrowImpact")||Cue==TEXT("Staff")||
        Cue==TEXT("ArcaneImpact")||Cue==TEXT("WolfBite"))Names.Add(FString::Printf(TEXT("S_%s_01"),*Cue.ToString()));
    else if(Cue==TEXT("Packwarden"))Names.Add(TEXT("S_PackwardenArrival"));
    else if(Cue==TEXT("EarthsplitterImpact"))Names.Add(TEXT("S_EarthsplitterImpact"));
    else if(GetSupportedCues().Contains(Cue)&&(Cue.ToString().StartsWith(TEXT("Elite"))||
        Cue.ToString().StartsWith(TEXT("Warden"))||Cue.ToString().StartsWith(TEXT("Asterion"))))Names.Add(TEXT("S_")+Cue.ToString());
    TArray<FSoftObjectPath> Paths;
    for(const FString& Name:Names)Paths.Emplace(FString::Printf(TEXT("/Game/Audio/Combat/%s.%s"),*Name,*Name));
    return Paths;
}
