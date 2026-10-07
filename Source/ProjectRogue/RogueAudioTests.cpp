#if WITH_DEV_AUTOMATION_TESTS

#include "RogueXPMixer.h"
#include "RogueAudio.h"
#include "RogueAudioSchedule.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueXPPolyphonyTest, "ProjectRogue.Audio.XPPolyphonyPreservesEveryEvent", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueXPTimelineTest, "ProjectRogue.Audio.XPMixerIndependentOfRenderChunks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueXPPolyphonyTest::RunTest(const FString& Parameters)
{
    FRogueXPMixer Mixer;
    for (int32 Index = 0; Index < 500; ++Index) Mixer.AddEvent();
    TestEqual(TEXT("All 500 simultaneous shard events are retained"), Mixer.GetRequestedCount(), uint64(500));
    TestEqual(TEXT("Polyphony has no voice-count cap"), Mixer.GetActiveNoteCount(), 500);
    TestEqual(TEXT("Events are not claimed as emitted before rendering"), Mixer.GetEmittedCount(), uint64(0));
    TArray<float> Samples;
    Mixer.Render(0, Samples);
    TestEqual(TEXT("An empty callback cannot consume a note"), Mixer.GetEmittedCount(), uint64(0));
    Mixer.Render(128, Samples);
    TestEqual(TEXT("Every simultaneous note begins in the first audio block"), Mixer.GetEmittedCount(), uint64(500));
    TestEqual(TEXT("No voice is stolen when the burst starts"), Mixer.GetActiveNoteCount(), 500);
    TestEqual(TEXT("Note tails remain active after their attack"), Mixer.GetCompletedCount(), uint64(0));
    double Energy = 0.0;
    bool bFiniteAndBounded = true;
    auto Inspect = [&]
    {
        for (float Sample : Samples)
        {
            bFiniteAndBounded &= FMath::IsFinite(Sample) && FMath::Abs(Sample) <= FRogueXPMixer::MaximumAmplitude;
            Energy += double(Sample) * Sample;
        }
    };
    Inspect();
    while (!Mixer.IsIdle()) { Mixer.Render(512, Samples); Inspect(); }
    TestTrue(TEXT("A 500-note burst produces audible nonzero PCM"), Energy > .01);
    TestTrue(TEXT("Soft limiting keeps every sample finite and below the output ceiling"), bFiniteAndBounded);
    TestEqual(TEXT("All 500 notes render their complete tails"), Mixer.GetCompletedCount(), uint64(500));
    TestEqual(TEXT("No active voice remains after the tails"), Mixer.GetActiveNoteCount(), 0);
    Mixer.Render(512, Samples);
    bool bSilent = true;
    for (float Sample : Samples) bSilent &= Sample == 0.f;
    TestTrue(TEXT("An idle mixer clears reused buffers to silence"), bSilent);
    Mixer.AddEvent();
    Mixer.Render(FRogueXPMixer::NoteSamples, Samples);
    TestEqual(TEXT("A new shard after silence starts normally"), Mixer.GetEmittedCount(), uint64(501));
    TestEqual(TEXT("The subsequent shard also finishes without a cooldown"), Mixer.GetCompletedCount(), uint64(501));
    return true;
}

bool FRogueXPTimelineTest::RunTest(const FString& Parameters)
{
    const int32 EventTimes[] = {0, 123, 512, 3199};
    const int32 EventCounts[] = {1, 7, 500, 9};
    constexpr int32 TimelineSamples = 7200;
    auto RenderTimeline = [&](int32 ChunkSize, TArray<float>& Result)
    {
        FRogueXPMixer Mixer;
        TArray<float> Block;
        int32 Time = 0, Event = 0;
        while (Time < TimelineSamples)
        {
            if (Event < UE_ARRAY_COUNT(EventTimes) && Time == EventTimes[Event])
            {
                for (int32 Index = 0; Index < EventCounts[Event]; ++Index) Mixer.AddEvent();
                ++Event;
            }
            const int32 NextBoundary = Event < UE_ARRAY_COUNT(EventTimes) ? EventTimes[Event] : TimelineSamples;
            const int32 Count = FMath::Min(ChunkSize, NextBoundary - Time);
            Mixer.Render(Count, Block);
            Result.Append(Block);
            Time += Count;
        }
        TestEqual(TEXT("A staggered timeline accepts every event"), Mixer.GetRequestedCount(), uint64(517));
        TestEqual(TEXT("Every staggered event reaches the audio output"), Mixer.GetEmittedCount(), uint64(517));
        TestEqual(TEXT("Every staggered event completes"), Mixer.GetCompletedCount(), uint64(517));
    TestTrue(TEXT("Timeline ends with an idle mixer"), Mixer.IsIdle());
    };
    TArray<float> SmallBlocks, LargeBlocks;
    RenderTimeline(37, SmallBlocks);
    RenderTimeline(1024, LargeBlocks);
    TestEqual(TEXT("Both callback sizes cover the entire timeline"), SmallBlocks.Num(), TimelineSamples);
    TestEqual(TEXT("No frames are lost when callback sizes change"), LargeBlocks.Num(), TimelineSamples);
    bool bSame = SmallBlocks.Num() == LargeBlocks.Num();
    for (int32 Index = 0; Index < FMath::Min(SmallBlocks.Num(), LargeBlocks.Num()); ++Index)
        bSame &= FMath::IsNearlyEqual(SmallBlocks[Index], LargeBlocks[Index], 1.e-6f);
    TestTrue(TEXT("Pitch, envelopes and limiting depend on sample time, not callback size"), bSame);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePickupTailTest, "ProjectRogue.Audio.ImmediateOriginalPickupsAndNoSFXBacklog", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRoguePickupTailTest::RunTest(const FString&)
{
    FRogueAudioSchedule Mix;FRogueAudioPolicy Loot;
    TestTrue(TEXT("The production loot policy resolves"),FRogueAudio::GetCuePolicy(TEXT("Loot"),Loot));
    TestTrue(TEXT("Loot retains its original 350ms sound and protected live voice"),Loot.bPreserveEvents&&FMath::IsNearlyEqual(Loot.Duration,.35f/.965f+.08f));
    for(FName Cue:{FName(TEXT("XP")),FName(TEXT("Loot")),FName(TEXT("Health")),FName(TEXT("Magnet")),FName(TEXT("LevelUp"))})
    {
        FRogueAudioPolicy Pickup;TestTrue(TEXT("Every pickup uses immediate playback without custom cooldown or concurrency"),
            FRogueAudio::GetCuePolicy(Cue,Pickup)&&Pickup.bImmediate&&Pickup.Cooldown==0.f&&Pickup.MaxConcurrent==MAX_int32);
        Mix.Register(Pickup);TestNull(TEXT("Immediate pickup voices cannot enter the bounded SFX scheduler"),Mix.PolicyFor(Cue));
    }
    for(FName Cue:{FName(TEXT("UIHover")),FName(TEXT("UIClick")),FName(TEXT("UIUndo"))})
    {
        FRogueAudioPolicy Feedback;
        TestTrue(TEXT("Hover, press and undo cues resolve as short immediate UI feedback"),
            FRogueAudio::GetCuePolicy(Cue,Feedback)&&Feedback.bImmediate&&Feedback.Cooldown==0.f&&
            Feedback.MaxConcurrent==MAX_int32&&!Feedback.bCombat&&!Feedback.bWarning&&Feedback.Duration<.16f);
        Mix.Register(Feedback);
        TestNull(TEXT("UI feedback cannot be queued behind combat audio"),Mix.PolicyFor(Cue));
    }
    FRogueAudioPolicy Impact;FRogueAudio::GetCuePolicy(TEXT("SwordImpact"),Impact);Mix.Register(Impact);FRogueAudioAdmission A;
    Mix.Request(Impact.Cue,0);TestTrue(TEXT("A normal SFX starts immediately when available"),Mix.TakeNext(0,A));
    for(int32 I=0;I<500;++I)Mix.Request(Impact.Cue,.01);
    TestEqual(TEXT("Unaccepted SFX never wait for a voice or cooldown"),Mix.PendingCount(),uint64(0));
    TestFalse(TEXT("No old SFX plays when the first sound finishes"),Mix.TakeNext(.45,A));
    Mix.Request(Impact.Cue,1);Mix.DiscardCue(Impact.Cue);
    TestFalse(TEXT("An interrupted event cannot replay later"),Mix.TakeNext(2,A));
    Mix.Request(Impact.Cue,3);TestTrue(TEXT("Fresh SFX resumes normally"),Mix.TakeNext(3,A));Mix.PlaybackFailed(A);
    TestFalse(TEXT("Device failure never requeues a SFX"),Mix.TakeNext(4,A));
    FRogueXPMixer XP;TArray<float> Samples;bool Immediate=true;
    TestEqual(TEXT("The original XP note remains 120ms"),FRogueXPMixer::NoteSamples,2880);
    for(int32 I=0;I<500;++I){XP.AddEvent();XP.Render(FRogueXPMixer::NoteSamples,Samples);Immediate&=XP.IsIdle()&&Samples.Num()==2880;}
    TestTrue(TEXT("Each original XP note is ready for its own immediate playback call without retained events"),Immediate&&XP.GetEmittedCount()==500);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAudioBudgetTest, "ProjectRogue.Audio.BoundedMixPrioritizesThreats", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueAudioBudgetTest::RunTest(const FString& Parameters)
{
    FRogueAudioSchedule Mix;
    for(int32 I=0;I<8;++I)
    {
        FRogueAudioPolicy P;P.Cue=FName(*FString::Printf(TEXT("Combat%d"),I));P.Duration=2.f;P.Cooldown=0;P.bCombat=true;
        Mix.Register(P);Mix.Request(P.Cue,0);
    }
    FRogueAudioAdmission A;int32 Count=0;while(Mix.TakeNext(0,A))++Count;
    TestEqual(TEXT("Combat alone can occupy only six effect voices"),Count,6);
    TestEqual(TEXT("Unavailable combat requests are discarded immediately"),Mix.PendingCount(),uint64(0));
    for(int32 I=0;I<4;++I)
    {
        FRogueAudioPolicy P;P.Cue=FName(*FString::Printf(TEXT("UI%d"),I));P.Duration=2.f;P.Priority=50;
        Mix.Register(P);Mix.Request(P.Cue,0);TestTrue(TEXT("Reserved room remains available for noncombat feedback"),Mix.TakeNext(0,A));
    }
    FRogueAudioPolicy Warning;Warning.Cue=TEXT("WardenSealWarn");Warning.Priority=120;Warning.bWarning=true;Warning.Duration=1.f;
    Mix.Register(Warning);Mix.Request(Warning.Cue,0);
    TestTrue(TEXT("An immediate danger warning starts even when every slot is occupied"),Mix.TakeNext(0,A));
    TestEqual(TEXT("The admitted cue is the danger warning"),A.Cue,Warning.Cue);
    TestEqual(TEXT("Warning steals exactly one lower-priority voice"),Mix.PreemptedCount,uint64(1));
    TestEqual(TEXT("A warning cannot exceed the global effect budget"),Mix.ActiveCount(),10);
    TestEqual(TEXT("Warning state drives combat ducking"),Mix.WarningCount(),1);
    Mix.Advance(.6);
    TestEqual(TEXT("Old combat requests do not sound after the fight"),Mix.PendingCount(),uint64(0));
    TestEqual(TEXT("Immediately discarded requests are accounted for"),Mix.DroppedCount,uint64(2));
    Mix.Advance(3);
    TestEqual(TEXT("Completed effect voices release every slot"),Mix.ActiveCount(),0);
    TestEqual(TEXT("Ducking clears when the warning finishes"),Mix.WarningCount(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAudioProtectedTest, "ProjectRogue.Audio.ImportantCuesNeverRetryAfterDeviceFailure", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueAudioProtectedTest::RunTest(const FString& Parameters)
{
    FRogueAudioSchedule Mix;FRogueAudioPolicy Pickup;
    Pickup.Cue=TEXT("Health");Pickup.bPreserveEvents=true;Pickup.Priority=80;Pickup.Duration=.2f;Pickup.Cooldown=.05f;Pickup.MaxConcurrent=1;
    Mix.Register(Pickup);for(int32 I=0;I<100;++I)Mix.Request(Pickup.Cue,0);
    FRogueAudioAdmission A;TestTrue(TEXT("First pickup receives a voice reservation"),Mix.TakeNext(0,A));
    Mix.PlaybackFailed(A);
    TestEqual(TEXT("An unavailable audio device leaves no protected replay queue"),Mix.ProtectedPendingCount(),uint64(0));
    TestEqual(TEXT("Failed playback is not counted as heard"),Mix.StartedCount,uint64(0));
    TestFalse(TEXT("Device failure cannot busy-loop in the same frame"),Mix.TakeNext(0,A));
    int32 Delivered=0;
    for(int32 Step=1;Step<=1000;++Step)while(Mix.TakeNext(Step*.05,A))++Delivered;
    TestEqual(TEXT("Old pickup cues never start after the event or a device recovery"),Delivered,0);
    TestEqual(TEXT("Protected cues have no deferred queue"),Mix.ProtectedPendingCount(),uint64(0));
    TestEqual(TEXT("Every suppressed or failed event is accounted for"),Mix.DroppedCount,uint64(100));
    TestEqual(TEXT("One cue observes its authored overlap limit"),Mix.HighWater,1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAudioVariationTest, "ProjectRogue.Audio.AuthoredSamplesAndDeterministicVariation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueAudioVariationTest::RunTest(const FString& Parameters)
{
    TSet<FString> Assets;
    for(FName Cue:FRogueAudio::GetSupportedCues())for(const auto& Path:FRogueAudio::GetSamplePaths(Cue))Assets.Add(Path.ToString());
    TestEqual(TEXT("The authored cue map resolves all twenty-eight unique imported samples"),Assets.Num(),28);
    TestTrue(TEXT("Legacy melee impact callers resolve the sword impact collection"),FRogueAudio::GetSamplePaths(TEXT("MeleeImpact"))==FRogueAudio::GetSamplePaths(TEXT("SwordImpact")));
    TestTrue(TEXT("Unknown cue names cannot load arbitrary assets"),FRogueAudio::GetSamplePaths(TEXT("UnknownWarning")).IsEmpty());
    int32 Previous=INDEX_NONE;bool bVariedPitch=false;float PreviousPitch=1;
    for(uint64 I=0;I<50;++I)
    {
        int32 V1,V2;float P1,P2;
        FRogueAudioSchedule::Variation(TEXT("SwordImpact"),I,3,V1,P1);FRogueAudioSchedule::Variation(TEXT("SwordImpact"),I,3,V2,P2);
        TestTrue(TEXT("Variation resolves a real sample and bounded pitch"),V1>=0&&V1<3&&P1>=.965f&&P1<=1.0351f);
        TestTrue(TEXT("Accepted event ordinals reproduce the same sample and pitch"),V1==V2&&P1==P2);
        if(Previous!=INDEX_NONE){TestTrue(TEXT("Alternatives cannot repeat back-to-back"),Previous!=V1);bVariedPitch|=P1!=PreviousPitch;}
        Previous=V1;PreviousPitch=P1;
    }
    TestTrue(TEXT("Repeated hits include restrained pitch variation"),bVariedPitch);
    return true;
}

#endif
