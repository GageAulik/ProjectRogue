#include "RogueDivinity.h"

#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"

namespace RoguePowerEcho
{
    constexpr float Delay = .2f;
    constexpr int32 MaximumEvents = 64;
    constexpr int32 MaximumHitsPerEvent = 384;
    constexpr int32 MaximumEventsPerTick = 24;
}

bool URogueDivinity::HasReservedPowerEcho(FName PowerId) const
{
    if(PowerId==TEXT("StaticField"))
        return HasEvolution(PowerId,TEXT("Echo"))&&(EvolutionCastCounts.FindRef(PowerId)+1)%3==0;

    struct FReservedEvolution { const TCHAR* Power; const TCHAR* Evolution; };
    static const FReservedEvolution Reserved[]=
    {
        {TEXT("Thunderbolt"),TEXT("StormMemory")},
        {TEXT("OlympianTempest"),TEXT("StormFocus")},
        {TEXT("WrathOfAres"),TEXT("LastRites")},
        {TEXT("FrostNova"),TEXT("ColdSnap")},
        {TEXT("EternalWinter"),TEXT("Whiteout")},
        {TEXT("TidalWave"),TEXT("Ebb")},
        {TEXT("Riptide"),TEXT("RecedingWater")},
        {TEXT("Deluge"),TEXT("Aftertide")},
        {TEXT("Retaliation"),TEXT("Counterblast")},
        {TEXT("SacredGround"),TEXT("Consecration")},
        {TEXT("FuneralRites"),TEXT("Mourning")},
        {TEXT("StolenTime"),TEXT("TimeEcho")},
        {TEXT("EmberFan"),TEXT("Backdraft")},
        {TEXT("FaultLine"),TEXT("Aftershock")},
        {TEXT("FrozenSpikes"),TEXT("SecondEruption")}
    };
    for(const FReservedEvolution& Entry:Reserved)
        if(PowerId==Entry.Power&&HasEvolution(PowerId,Entry.Evolution))return true;
    return false;
}

void URogueDivinity::QueuePowerHitEcho(ARogueEnemy* Target,const FRogueDamageHit& RootHit)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||!IsValid(Target)||Target->bDead||
        !Mode->Hero->Stats.bPowerEcho||RootHit.bIsEcho||RootHit.bEchoWillFollow||!RootHit.bAllowEcho||RootHit.bFromSummon||
        EnumHasAnyFlags(RootHit.Delivery,ERogueDamageDelivery::DamageOverTime)||!FMath::IsFinite(RootHit.Amount)||RootHit.Amount<=0.f)
        return;

    const FString Source=RootHit.SourceId.ToString();
    if(!Source.StartsWith(TEXT("Power."),ESearchCase::CaseSensitive))return;
    const FName PowerId(*Source.RightChop(6));
    if(PowerId.IsNone())return;

    FRogueDamageHit Echo=RootHit;
    Echo.Amount*=Mode->Hero->Stats.GetEchoDamageMultiplier();
    if(!FMath::IsFinite(Echo.Amount)||Echo.Amount<=0.f)return;
    Echo.bFromSummon=false;
    Echo.bCritical=false;
    Echo.bIsEcho=true;
    Echo.bEchoWillFollow=false;
    Echo.bAllowEcho=false;
    Echo.bAllowStatus=false;
    Echo.bAllowEquipmentProcs=false;
    Echo.WeaponVolley=0;
    Echo.EquipmentVolley.Reset();
    Echo.BleedDPS=0.f;
    Echo.SecondaryBleedSource=NAME_None;
    Echo.SecondaryBleedDPS=0.f;
    Echo.Status=FRogueStatusPayload();

    FPowerEchoEvent* Event=nullptr;
    for(int32 Index=PowerEchoEvents.Num()-1;Index>=0;--Index)
    {
        FPowerEchoEvent& Candidate=PowerEchoEvents[Index];
        if(Candidate.PowerId==PowerId&&FMath::IsNearlyEqual(Candidate.Remaining,RoguePowerEcho::Delay,KINDA_SMALL_NUMBER)&&
            Candidate.Hits.Num()<RoguePowerEcho::MaximumHitsPerEvent)
        {Event=&Candidate;break;}
    }
    if(!Event)
    {
        if(PowerEchoEvents.Num()>=RoguePowerEcho::MaximumEvents)return;
        Event=&PowerEchoEvents.AddDefaulted_GetRef();
        Event->PowerId=PowerId;
        Event->Remaining=RoguePowerEcho::Delay;
        Event->Hits.Reserve(FMath::Min(Mode->Enemies.Num(),RoguePowerEcho::MaximumHitsPerEvent));
    }
    FPowerEchoTarget& Captured=Event->Hits.AddDefaulted_GetRef();
    Captured.Target=Target;
    Captured.Hit=MoveTemp(Echo);
}

void URogueDivinity::TickPowerEchoes(float DeltaSeconds)
{
    TArray<FPowerEchoEvent> Due;
    const float Step=FMath::Max(0.f,DeltaSeconds);
    for(int32 Index=PowerEchoEvents.Num()-1;Index>=0;--Index)
    {
        FPowerEchoEvent& Event=PowerEchoEvents[Index];
        Event.Remaining-=Step;
        if(Event.Remaining<=0.f&&Due.Num()<RoguePowerEcho::MaximumEventsPerTick)
        {
            Due.Add(MoveTemp(Event));
            PowerEchoEvents.RemoveAt(Index);
        }
    }

    for(const FPowerEchoEvent& Event:Due)
    {
        if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)break;
        TGuardValue<bool> DispatchGuard(bDispatching,true);
        for(const FPowerEchoTarget& Captured:Event.Hits)
        {
            ARogueEnemy* Target=Captured.Target.Get();
            if(!IsValid(Target)||Target->bDead)continue;
            Target->TakeTypedHit(Captured.Hit);
            if(Mode->Phase!=ERoguePhase::Playing)break;
        }
    }
}
