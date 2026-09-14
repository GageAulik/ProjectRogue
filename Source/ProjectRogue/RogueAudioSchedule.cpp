#include "RogueAudioSchedule.h"
#include "Misc/Crc.h"

void FRogueAudioSchedule::Register(const FRogueAudioPolicy& Policy)
{
    if(Policy.Cue.IsNone())return;
    if(auto* Existing=Cues.FindByPredicate([&](const FCueState& C){return C.Policy.Cue==Policy.Cue;})){Existing->Policy=Policy;return;}
    FCueState State;State.Policy=Policy;Cues.Add(State);
}
const FRogueAudioPolicy* FRogueAudioSchedule::PolicyFor(FName Cue) const
{
    const auto* State=Cues.FindByPredicate([Cue](const FCueState& C){return C.Policy.Cue==Cue;});return State?&State->Policy:nullptr;
}
bool FRogueAudioSchedule::Request(FName Cue,double Now)
{
    auto* State=Cues.FindByPredicate([Cue](const FCueState& C){return C.Policy.Cue==Cue;});
    if(!State||!FMath::IsFinite(Now))return false;
    ++RequestedCount;
    if(State->Policy.bPreserveEvents)
    {
        if(State->Pending==0)State->QueuedAt=Now;
        ++State->Pending;
    }
    else
    {
        // Combat bursts coalesce to the most recent event, not a growing
        // delayed pile of hits after the battle has ended.
        if(State->Pending)++DroppedCount;
        State->Pending=1;State->QueuedAt=Now;
    }
    return true;
}
void FRogueAudioSchedule::Advance(double Now)
{
    for(auto& Voice:Voices)if(Voice.bActive&&Voice.EndAt<=Now)Voice=FVoice();
    for(auto& Cue:Cues)
        if(Cue.Pending&&!Cue.Policy.bPreserveEvents&&Now-Cue.QueuedAt>(Cue.Policy.bWarning?.5:.16))
        {DroppedCount+=Cue.Pending;Cue.Pending=0;}
}
int32 FRogueAudioSchedule::AvailableSlot(const FCueState& State) const
{
    int32 Same=0,Combat=0,Empty=INDEX_NONE;
    for(int32 I=0;I<MaxVoices;++I)
    {
        const auto& Voice=Voices[I];if(!Voice.bActive){if(Empty==INDEX_NONE)Empty=I;continue;}
        if(Voice.Cue==State.Policy.Cue)++Same;
        if(const auto* Policy=PolicyFor(Voice.Cue))if(Policy->bCombat)++Combat;
    }
    if(Same>=FMath::Max(1,State.Policy.MaxConcurrent))return INDEX_NONE;
    if(State.Policy.bCombat&&Combat>=MaxCombatVoices)return INDEX_NONE;
    if(Empty!=INDEX_NONE)return Empty;
    int32 Victim=INDEX_NONE,Lowest=MAX_int32;double Oldest=MAX_dbl;
    for(int32 I=0;I<MaxVoices;++I)
    {
        const auto* Other=PolicyFor(Voices[I].Cue);if(!Other||Other->bPreserveEvents||Other->Priority>=State.Policy.Priority)continue;
        if(Other->Priority<Lowest||(Other->Priority==Lowest&&Voices[I].StartedAt<Oldest))
        {Victim=I;Lowest=Other->Priority;Oldest=Voices[I].StartedAt;}
    }
    return Victim;
}
bool FRogueAudioSchedule::TakeNext(double Now,FRogueAudioAdmission& Admission)
{
    Advance(Now);int32 Chosen=INDEX_NONE,Slot=INDEX_NONE,Priority=MIN_int32;double Oldest=MAX_dbl;
    for(int32 I=0;I<Cues.Num();++I)
    {
        const auto& State=Cues[I];if(!State.Pending||Now-State.LastStart+1.e-6<State.Policy.Cooldown)continue;
        const int32 Candidate=AvailableSlot(State);if(Candidate==INDEX_NONE)continue;
        if(State.Policy.Priority>Priority||(State.Policy.Priority==Priority&&State.QueuedAt<Oldest))
        {Chosen=I;Slot=Candidate;Priority=State.Policy.Priority;Oldest=State.QueuedAt;}
    }
    if(Chosen==INDEX_NONE)return false;
    auto& State=Cues[Chosen];if(Voices[Slot].bActive)++PreemptedCount;
    Admission={Slot,State.Policy.Cue,State.Sequence++,Now};
    Voices[Slot]={State.Policy.Cue,Now+FMath::Clamp(State.Policy.Duration,.025f,5.f),Now,true};
    --State.Pending;State.LastStart=Now;++StartedCount;HighWater=FMath::Max(HighWater,ActiveCount());return true;
}
void FRogueAudioSchedule::PlaybackFailed(const FRogueAudioAdmission& Admission)
{
    Release(Admission.Slot);
    auto* State=Cues.FindByPredicate([&](const FCueState& C){return C.Policy.Cue==Admission.Cue;});if(!State)return;
    if(StartedCount)--StartedCount;if(State->Sequence)--State->Sequence;
    if(State->Policy.bPreserveEvents)++State->Pending;else ++DroppedCount;
    // Retry protected cues later when a device is available; never busy-loop
    // an unavailable device within the same flush pass.
    State->LastStart=Admission.StartedAt;
}
void FRogueAudioSchedule::Release(int32 Slot){if(Slot>=0&&Slot<MaxVoices)Voices[Slot]=FVoice();}
bool FRogueAudioSchedule::IsActive(int32 Slot) const{return Slot>=0&&Slot<MaxVoices&&Voices[Slot].bActive;}
FName FRogueAudioSchedule::CueAt(int32 Slot) const{return IsActive(Slot)?Voices[Slot].Cue:NAME_None;}
int32 FRogueAudioSchedule::ActiveCount() const{int32 Count=0;for(const auto& V:Voices)if(V.bActive)++Count;return Count;}
int32 FRogueAudioSchedule::WarningCount() const
{int32 Count=0;for(const auto& V:Voices)if(V.bActive)if(const auto* P=PolicyFor(V.Cue))if(P->bWarning)++Count;return Count;}
uint64 FRogueAudioSchedule::PendingCount() const{uint64 Count=0;for(const auto& C:Cues)Count+=C.Pending;return Count;}
uint64 FRogueAudioSchedule::ProtectedPendingCount() const{uint64 Count=0;for(const auto& C:Cues)if(C.Policy.bPreserveEvents)Count+=C.Pending;return Count;}
void FRogueAudioSchedule::Variation(FName Cue,uint64 Sequence,int32 Variants,int32& Variant,float& Pitch)
{
    const uint32 Seed=FCrc::StrCrc32(*Cue.ToString());
    const uint32 Step=uint32(Sequence)^uint32(Sequence>>32);
    uint32 Hash=Seed^(Step*0x9e3779b9u);Hash^=Hash>>16;Hash*=0x7feb352du;Hash^=Hash>>15;
    // Sequential offsets guarantee no immediate repeated sample when a cue
    // has alternatives, while different cues begin at distinct offsets.
    Variant=Variants>0?int32((uint64(Seed)+Sequence)%uint64(Variants)):0;
    Pitch=.965f+float(Hash%701u)*.0001f;
}
