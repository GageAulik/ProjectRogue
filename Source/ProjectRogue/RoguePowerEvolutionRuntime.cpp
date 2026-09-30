#include "RogueDivinity.h"
#include "RogueMovementBalance.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHealingBalance.h"
#include "RogueEnemy.h"
#include "RogueRunReport.h"
#include "RogueDamage.h"
#include "RogueVFX.h"

void URogueDivinity::CaptureEvolutionEchoes(int32 First,const TMap<TWeakObjectPtr<ARogueEnemy>,float>& Hits,float RootDamage)
{
    for(int32 I=First;I<EvolutionEvents.Num();++I)
    {
        auto& Event=EvolutionEvents[I];if(!Event.bIsEcho||Event.bStrike)continue;
        Event.bCapturedTargets=true;
        const float Factor=RootDamage>0.f?Event.Damage/RootDamage:0.f;
        for(const auto& Hit:Hits)if(Hit.Value>0.f)Event.CapturedDamage.Add(Hit.Key,Hit.Value*Factor);
    }
}

void URogueDivinity::MarkEvolutionTarget(FName SourceId,ARogueEnemy* Target,float Duration,float DamageBonus)
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing||!IsValid(Target)||Target->bDead||SourceId.IsNone()||Duration<=0.f||DamageBonus<=0.f)return;
    if(EvolutionTargetMarks.Num()>=384&&!EvolutionTargetMarks.Contains(Target))return;
    auto& Marks=EvolutionTargetMarks.FindOrAdd(Target);
    if(Marks.Num()>=8&&!Marks.Contains(SourceId))return;
    auto& Mark=Marks.FindOrAdd(SourceId);
    const float Bonus=FMath::Clamp(DamageBonus,0.f,.5f),Lifetime=FMath::Min(Duration,10.f);
    // One strongest active payload per source. A weaker curse must neither
    // prolong a stronger curse nor donate its longer lifetime to a new one.
    if(Mark.Remaining<=0.f||Bonus>Mark.DamageBonus)
    {Mark.DamageBonus=Bonus;Mark.Remaining=Lifetime;}
    else if(FMath::IsNearlyEqual(Bonus,Mark.DamageBonus))Mark.Remaining=FMath::Max(Mark.Remaining,Lifetime);
}

float URogueDivinity::GetEvolutionTargetDamageMultiplier(FName SourceId,const ARogueEnemy* Target) const
{
    const FString Name=SourceId.ToString();const bool Summon=Name.StartsWith(TEXT("Summon."));
    const bool IndependentPower=Name.StartsWith(TEXT("Power."))&&GetCategory(FName(*Name.RightChop(6)))==ERoguePowerCategory::Power;
    const float TalentBonus=Target&&Target->IsHexed()&&Mode&&Mode->Hero&&Mode->Hero->HasKeystone(TEXT("Hecate.HexDominion"))&&(Summon||IndependentPower)?.2f:0.f;
    const auto* Marks=EvolutionTargetMarks.Find(const_cast<ARogueEnemy*>(Target));
    if(!Marks)return 1.f+TalentBonus;
    float Bonus=0.f;
    if(const auto* Mark=Marks->Find(SourceId);Mark&&Mark->Remaining>0.f)Bonus+=Mark->DamageBonus;
    if(Summon)
        if(const auto* Mark=Marks->Find(TEXT("Summon"));Mark&&Mark->Remaining>0.f)Bonus+=Mark->DamageBonus;
    return 1.f+FMath::Min(.5f,Bonus)+TalentBonus;
}

void URogueDivinity::TickEvolutionMarks(float Dt)
{
    for(auto Target=EvolutionTargetMarks.CreateIterator();Target;++Target)
    {
        if(!Target.Key().IsValid()||Target.Key()->bDead){Target.RemoveCurrent();continue;}
        for(auto Mark=Target.Value().CreateIterator();Mark;++Mark)
        {
            Mark.Value().Remaining-=FMath::Max(0.f,Dt);
            if(Mark.Value().Remaining<=0.f)Mark.RemoveCurrent();
        }
        if(Target.Value().IsEmpty())Target.RemoveCurrent();
    }
}

void URogueDivinity::QueueEvolutionPulse(FName Id,FVector Origin,float Delay,float Radius,float Damage,float Slow,float Bleed,bool bHex,bool bIsEcho)
{
    if(EvolutionEvents.Num()>=64)return;
    FEvolutionEvent E;E.PowerId=Id;E.Origin=Origin;E.Remaining=Delay;E.Radius=Radius;E.Damage=Damage;E.Slow=Slow;E.Bleed=Bleed;E.bHex=bHex;E.bIsEcho=bIsEcho;
    EvolutionEvents.Add(E);
}
void URogueDivinity::QueueEvolutionStrike(FName Id,ARogueEnemy* Target,float Delay,float Damage,bool bIsEcho)
{
    if(!IsValid(Target)||Target->bDead||EvolutionEvents.Num()>=64)return;
    FEvolutionEvent E;E.PowerId=Id;E.Target=Target;E.Remaining=Delay;E.Damage=Damage;E.bStrike=true;E.bIsEcho=bIsEcho;EvolutionEvents.Add(E);
}
void URogueDivinity::QueueEvolutionHeal(FName Id,FVector Origin,float Delay,float Amount,float Range)
{
    if(EvolutionEvents.Num()>=64)return;
    FEvolutionEvent E;E.PowerId=Id;E.Origin=Origin;E.Remaining=Delay;E.Heal=Amount;E.HealingRange=Range;EvolutionEvents.Add(E);
}
void URogueDivinity::TickEvolutionEvents(float Dt)
{
    // Detach the due batch: damage may kill enemies and call back into Divinity.
    TArray<FEvolutionEvent> Due;
    for(int32 I=EvolutionEvents.Num()-1;I>=0;--I)
    {
        auto& E=EvolutionEvents[I];E.Remaining-=Dt;
        if(E.Remaining<=0.f&&Due.Num()<24){Due.Add(E);EvolutionEvents.RemoveAt(I);}
    }
    for(const auto& E:Due)
    {
        if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)break;
        if(GetRank(E.PowerId)<=0)continue;
        TGuardValue<bool> Secondary(bEvolutionSecondary,E.bSecondary);
        TGuardValue<bool> EchoGuard(bEvolutionEcho,E.bIsEcho);
        if(E.Heal>0.f)
        {
            if(E.HealingRange<=0.f||FVector::DistSquared2D(E.Origin,Mode->Hero->GetActorLocation())<=FMath::Square(E.HealingRange))
            {
                if(E.PowerId==TEXT("UnbrokenOath"))Mode->Hero->RestoreLife(E.Heal,TEXT("Power.UnbrokenOath.Respite"));
                else Mode->Hero->TryRestoreLife(E.Heal,TEXT("Power.Deluge.Sanctuary"),12.f);
            }
        }
        else if(E.bCapturedTargets)
        {
            TGuardValue<bool> Dispatch(bDispatching,true);
            for(const auto& Captured:E.CapturedDamage)
                if(Captured.Key.IsValid()&&!Captured.Key->bDead)
                {
                    FRogueDamageHit Hit;Hit.Amount=Captured.Value;Hit.SourceId=URogueRunReport::PowerSource(E.PowerId);
                    Hit.Type=RogueDamage::TypeForSource(Hit.SourceId);Hit.Delivery=ERogueDamageDelivery::Area;
                    Hit.bIsEcho=true;Hit.bAllowEcho=false;Hit.bAllowStatus=false;
                    Captured.Key->TakeTypedHitFrom(E.Origin,Hit);
                }
            ARogueVFXSystem::PlayPower(Mode,E.PowerId,E.Origin,E.Radius*Mode->Hero->Stats.AreaMultiplier*GetPowerAreaMultiplier(E.PowerId));
        }
        else if(E.bStrike)Strike(E.Target.Get(),E.Damage,E.PowerId);
        else Pulse(E.Origin,E.Radius,E.Damage,E.PowerId,E.Slow,E.Bleed,E.bHex);
    }
}
void URogueDivinity::OnEvolutionPulse(FName Id,FVector P,float R,float D,float Slow,float Bleed,bool bHex,int32 Targets,int32 BleedingTargets)
{
    if(bEvolutionSecondary||!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    auto Has=[&](const TCHAR* Key){return HasEvolution(Id,Key);};
    const float EchoScale=Mode->Hero->Stats.GetEchoDamageMultiplier();
    auto Echo=[&](const TCHAR* Key,float Delay,float RadiusFactor=1.f)
    {if(Has(Key))QueueEvolutionPulse(Id,P,Delay,R*RadiusFactor,D*EchoScale,0.f,0.f,false,true);};
    if(Id==TEXT("StaticField")&&Has(TEXT("Echo"))&&++EvolutionCastCounts.FindOrAdd(Id)%3==0)
        QueueEvolutionPulse(Id,P,.6f,R,D*EchoScale,0.f,0.f,false,true);
    if(Id==TEXT("BloodNova")&&Has(TEXT("BloodPrice")))Mode->Hero->TryRestoreLife(RogueHealingBalance::Discrete(.1f*BleedingTargets,.3f),TEXT("Power.BloodNova.BloodPrice"),12.f);
    if(Id==TEXT("WrathOfAres"))Echo(TEXT("LastRites"),.6f);
    if(Id==TEXT("FrostNova"))Echo(TEXT("ColdSnap"),.65f,.7f);
    if(Id==TEXT("EternalWinter"))
    {
        Echo(TEXT("Whiteout"),.75f);
        if(Has(TEXT("WinterShelter")))EvolutionGuardRemaining=FMath::Max(EvolutionGuardRemaining,2.f);
    }
    if(Id==TEXT("TidalWave"))Echo(TEXT("Ebb"),.7f);
    if(Id==TEXT("Riptide"))
    {
        Echo(TEXT("RecedingWater"),.6f);
        if(Has(TEXT("TwinWake")))
        {
            const FVector Forward=(P-Mode->Hero->GetActorLocation()).GetSafeNormal2D();const FVector Side(-Forward.Y,Forward.X,0.f);
            for(int Sign:{-1,1})QueueEvolutionPulse(Id,P+Side*(Sign*140.f),.08f,100.f,D*.3f,Slow);
        }
    }
    if(Id==TEXT("Deluge"))
    {
        Echo(TEXT("Aftertide"),1.f);
        if(Has(TEXT("Sanctuary")))QueueEvolutionHeal(Id,P,1.f,.2f,R*Mode->Hero->Stats.AreaMultiplier*GetPowerAreaMultiplier(Id));
    }
    if(Id==TEXT("Retaliation"))
    {
        Echo(TEXT("Counterblast"),.5f);
        if(Has(TEXT("Resolve")))EvolutionGuardRemaining=FMath::Max(EvolutionGuardRemaining,1.5f);
    }
    if(Id==TEXT("SacredGround"))
    {
        Echo(TEXT("Consecration"),.8f);
        if(Has(TEXT("Mercy")))Mode->Hero->TryRestoreLife(RogueHealingBalance::Discrete(.1f*Targets,.2f),TEXT("Power.SacredGround.Mercy"),12.f);
    }
    if(Id==TEXT("UnbrokenOath")&&Has(TEXT("Respite")))
        if(Timers.FindRef(TEXT("RespiteHealing"))<=0.f)
        {
            Timers.Add(TEXT("RespiteHealing"),40.f);
            for(int I=1;I<=3;++I)QueueEvolutionHeal(Id,P,float(I),.1f);
        }
    if(Id==TEXT("FuneralRites"))
    {
        Echo(TEXT("Mourning"),.7f);
        if(Has(TEXT("Communion")))Mode->Hero->TryRestoreLife(.1f,TEXT("Power.FuneralRites.Communion"),8.f);
    }
    if(Id==TEXT("StolenTime"))
    {
        Echo(TEXT("TimeEcho"),1.f);
        if(Has(TEXT("BorrowedMoment"))){BorrowedMomentRemaining=RogueMovementBalance::SpeedBuffDuration;Mode->Hero->RefreshStats();}
    }
}
