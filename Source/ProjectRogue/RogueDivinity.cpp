#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueSummonDirector.h"
#include "RogueCombatTypes.h"
#include "RogueAudio.h"
#include "RogueVFX.h"
#include "RogueRimeWardVisual.h"
#include "RogueRunReport.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace RogueDivine
{
    bool HasArmy(const URogueDivinity* D) { return D->GetRank(TEXT("AsphodelLegion")) || D->GetRank(TEXT("ShadesOfStyx")) || D->GetRank(TEXT("OssuaryArchers")) || D->GetRank(TEXT("GraveCaptain")); }
}
void URogueDivinity::Initialize(ARogueGameMode* InMode) { Mode=InMode; Reset(); StartRunChoices(); }
void URogueDivinity::Reset()
{
    if(RimeWardVisual.IsValid())RimeWardVisual->Destroy();
    RimeWardVisual.Reset();
    ARogueVFXSystem::ResetWorld(Mode); ResetPan(); SilverVolleyRankGrants.Reset(); PresentedValues.Reset();
    PresentationTimer=0.f; Timers.Reset(); GuardRemaining=SlipstreamRemaining=WarCryRemaining=OutOfDanger=EconomyTimer=0.f;
    Souls=SoulKills=0; bDispatching=false;
}
int32 URogueDivinity::FindPower(FName Id) { return GetDefinitions().IndexOfByPredicate([Id](const FRogueBoonDefinition& D){return D.Id==Id;}); }
float URogueDivinity::QualityMultiplier(ERogueRarity R) { static const float M[]={1.f,1.2f,1.45f,1.75f,2.1f}; return M[FMath::Clamp(int(R),0,4)]; }
int32 URogueDivinity::GetRank(FName Id) const { return Mode ? Mode->BoonRank(FindPower(Id)) : 0; }
ERogueRarity URogueDivinity::GetRarity(FName Id) const { const int I=FindPower(Id); return Mode && Mode->BoonRarities.IsValidIndex(I)?Mode->BoonRarities[I]:ERogueRarity::Common; }
float URogueDivinity::GetValue(FName Id) const { return GetRank(Id)*QualityMultiplier(GetRarity(Id)); }
float URogueDivinity::GetCooldownRemaining(FName Id) const { return FMath::Max(0.f,Timers.FindRef(Id)); }
float URogueDivinity::DamageScale() const { return Mode && Mode->Hero ? FMath::Max(.5f,Mode->Hero->Stats.Damage/18.f) : 1.f; }
bool URogueDivinity::Ready(FName Id,float Period,float DeltaSeconds)
{
    if(!GetRank(Id) || !Mode || !Mode->Hero) return false;
    float& T=Timers.FindOrAdd(Id); if(T>0.f) return false;
    T=FMath::Max(.25f,Period*Mode->Hero->Stats.CooldownMultiplier); return true;
}
void URogueDivinity::ApplyStats(FRogueStats& S) const
{
    const bool bMelee=Mode && Mode->Hero && Mode->Hero->IsMeleeWeapon();
    S.PrimaryAttackRangeMultiplier=FMath::Clamp(S.PrimaryAttackRangeMultiplier+.25f*GetValue(TEXT("TitansReach"))+.05f*GetValue(TEXT("Farsight")),.25f,5.f);
    S.SummonDamageMultiplier+=.12f*GetValue(TEXT("PackBond"));
    S.SummonAttackSpeedMultiplier+=.08f*GetValue(TEXT("PackBond"));
    S.MaxHealth+=8.f*GetValue(TEXT("LivingStone"));
    S.AttackInterval/=1.f+.10f*GetValue(TEXT("QuickHands"));
    S.MoveSpeed*=1.f+.07f*GetValue(TEXT("FleetFoot"));
    S.MaxHealth+=12.f*GetValue(TEXT("Bulwark"));
    S.ExecuteDamageMultiplier+=.15f*GetValue(TEXT("ExecutionersDue"));
    S.DodgeHeal+=2.f*GetValue(TEXT("SecondWind"));
    S.DodgeCostMultiplier*=FMath::Max(.4f,1.f-.05f*GetValue(TEXT("SecondWind")));
    S.PickupRadiusMultiplier+=.15f*GetValue(TEXT("MessengerWings"));
    S.ExperienceMultiplier+=.04f*GetValue(TEXT("MessengerWings"));
    S.CritChance=FMath::Min(.95f,S.CritChance+.03f*GetValue(TEXT("PredatorsFocus")));
    S.CritMultiplier+=.10f*GetValue(TEXT("PredatorsFocus"));
    S.ProjectileCount=FMath::Min(11,S.ProjectileCount+GetSilverVolleyAttackBonus());
    if(bMelee)
    {
        // Unlimited melee has no ordinal target rewards. Preserve these saved gifts
        // as attack speed and damage; ranged projectile behavior remains separate.
        S.AttackInterval/=1.f+.06f*GetRank(TEXT("Ricochet"));
        S.BasicAttackDamageMultiplier*=1.f+.015f*GetValue(TEXT("Ricochet"))+.025f*GetValue(TEXT("Farsight"));
    }
    else
    {
        S.ChainCount=FMath::Min(8,S.ChainCount+GetRank(TEXT("Ricochet")));
        S.ChainRange=FMath::Min(900.f,S.ChainRange+45.f*GetValue(TEXT("Farsight")));
        S.ChainDamageRetention=FMath::Min(1.f,S.ChainDamageRetention+.025f*GetValue(TEXT("Farsight"))+.015f*GetValue(TEXT("Ricochet")));
    }
    S.SummonDamageMultiplier+=.18f*GetValue(TEXT("GravePact"));
    S.SummonAttackSpeedMultiplier+=.08f*GetValue(TEXT("GravePact"));
    S.SummonCapacityBonus+=GetRank(TEXT("GravePact"))+6*GetRank(TEXT("ArmyOfForgotten"))+6*GetRank(TEXT("ProcessionOfStyx"));
    S.SummonDurationMultiplier+=.25f*GetValue(TEXT("UnfinishedBusiness"));
    S.SummonHealthMultiplier+=.20f*GetValue(TEXT("UnfinishedBusiness"));
    if(GetRank(TEXT("StolenTime"))) S.CooldownMultiplier*=.7f;
    if(WarCryRemaining>0.f) { S.AttackInterval/=1.f+.12f*GetValue(TEXT("WarCry")); S.Damage*=1.f+.08f*GetValue(TEXT("WarCry")); }
    if(SlipstreamRemaining>0.f) { S.MoveSpeed*=1.f+.10f*GetValue(TEXT("Slipstream")); S.AttackInterval/=1.f+.08f*GetValue(TEXT("Slipstream")); }
    S.CooldownMultiplier=FMath::Clamp(S.CooldownMultiplier,.25f,2.f);
    S.AttackInterval=FMath::Max(.10f,S.AttackInterval);
}
void URogueDivinity::ConfigurePrimaryProjectile(FRogueProjectileOptions& O) const
{
    O.BleedDamagePerSecond+=3.6f*DamageScale()*GetValue(TEXT("Rend"));
    if(!Mode || !Mode->Hero || !Mode->Hero->IsMeleeWeapon()) O.SpeedMultiplier*=1.f+.10f*GetValue(TEXT("Farsight"));
    O.DamageMultiplier*=1.f+.03f*GetValue(TEXT("SilverVolley"));
    if(GetRank(TEXT("Winterbite"))) { O.SlowFraction=FMath::Min(.65f,.10f+.07f*GetValue(TEXT("Winterbite"))); O.SlowDuration=2.f; }
}
void URogueDivinity::Pulse(FVector Center,float Radius,float Damage,FName PowerId,float Slow,float Bleed,bool bHex)
{
    if(!Mode || !Mode->Hero || Mode->Phase!=ERoguePhase::Playing) return;
    TGuardValue<bool> Guard(bDispatching,true);
    const float R=Radius*Mode->Hero->Stats.AreaMultiplier;
    const TArray<TObjectPtr<ARogueEnemy>> Targets=Mode->Enemies;
    TSet<ARogueEnemy*> Hit;
    Hit.Reserve(Targets.Num());
    for(ARogueEnemy* E:Targets)
    {
        if(!IsValid(E)||E->bDead||Hit.Contains(E)||FVector::DistSquared2D(Center,E->GetActorLocation())>FMath::Square(R+E->CollisionRadius)) continue;
        Hit.Add(E);
        if(Slow>0.f) E->ApplySlow(FMath::Min(.8f,Slow),3.f);
        if(bHex) E->ApplyHex(4.f,.2f);
        if(Damage>0.f || Bleed>0.f) E->TakeHit(Damage,false,Bleed,false,URogueRunReport::PowerSource(PowerId));
        if(Mode->Phase!=ERoguePhase::Playing) break;
    }
    const FVector Direction=(Center-Mode->Hero->GetActorLocation()).GetSafeNormal2D();
    ARogueVFXSystem::PlayPower(Mode,PowerId,Center,R,Direction.IsNearlyZero()?FVector::ForwardVector:Direction);
}
void URogueDivinity::Strike(ARogueEnemy* E,float Damage,FName PowerId)
{
    if(!IsValid(E)||E->bDead||!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    TGuardValue<bool> Guard(bDispatching,true);
    const FVector P=E->GetActorLocation(); E->TakeHit(Damage,false,0.f,false,URogueRunReport::PowerSource(PowerId));
    ARogueVFXSystem::PlayPower(Mode,PowerId,P,35.f);
}
void URogueDivinity::MaintainArmies()
{
    if(!Mode || !Mode->Summons || !Mode->Hero) return;
    const float Base=10.f+Mode->Level*.8f;
    auto Formation=[&](FName Id,ERogueSummonKind Kind,int Count,float Damage,float Health,float Duration,float Interval,float Range)
    {
        if(!GetRank(Id)) { Mode->Summons->RemoveFormation(Id); return; }
        FRogueSummonRequest R; R.Kind=Kind; R.SourceId=Id; R.Damage=Damage; R.MaxHealth=Health;
        R.Duration=Duration; R.AttackInterval=Interval; R.AttackRange=Range; R.MoveSpeed=Kind==ERogueSummonKind::Ghost?520.f:430.f;
        R.bMagical=Kind==ERogueSummonKind::Ghost;
        if(R.bMagical && GetRank(TEXT("ProcessionOfStyx"))) R.Damage*=1.35f;
        Mode->Summons->Maintain(Id,R,Count);
    };
    Formation(TEXT("AsphodelLegion"),ERogueSummonKind::SkeletonWarrior,1+GetRank(TEXT("AsphodelLegion")),Base*(1.f+.20f*GetValue(TEXT("AsphodelLegion"))),55.f,28.f,1.f,85.f);
    Formation(TEXT("ShadesOfStyx"),ERogueSummonKind::Ghost,1+GetRank(TEXT("ShadesOfStyx")),Base*(.8f+.15f*GetValue(TEXT("ShadesOfStyx"))),36.f,22.f,.85f,100.f);
    Formation(TEXT("OssuaryArchers"),ERogueSummonKind::SkeletonArcher,GetRank(TEXT("OssuaryArchers")),Base*(1.f+.2f*GetValue(TEXT("OssuaryArchers"))),38.f,26.f,1.3f,520.f);
    Formation(TEXT("GraveCaptain"),ERogueSummonKind::GraveCaptain,1,Base*(1.8f+.4f*GetValue(TEXT("GraveCaptain"))),100.f+18.f*GetValue(TEXT("GraveCaptain")),32.f,1.35f,135.f);
    Formation(TEXT("ArmyOfForgotten"),ERogueSummonKind::SkeletonWarrior,6,Base*1.7f,85.f,40.f,.9f,90.f);
    Formation(TEXT("ProcessionOfStyx"),ERogueSummonKind::Ghost,6,Base*1.4f,50.f,35.f,.8f,115.f);
    if(GetRank(TEXT("AlphaPack")))
    {
        const float Value=GetValue(TEXT("AlphaPack"));
        FRogueSummonRequest R; R.Kind=ERogueSummonKind::AlphaWolf;R.SourceId=TEXT("AlphaPack");
        R.Damage=Base*(1.f+.20f*Value)*PanDamageMultiplier();R.MaxHealth=45.f+20.f*Value;
        R.Duration=24.f;R.AttackInterval=1.f;R.AttackRange=95.f;R.MoveSpeed=470.f;
        Mode->Summons->Maintain(R.SourceId,R,1+GetRank(R.SourceId)+(GetRank(TEXT("WildConcord"))?1:0));
    }
    else Mode->Summons->RemoveFormation(TEXT("AlphaPack"));
}
void URogueDivinity::Tick(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing) return;
    TickPresentation(Dt);
    for(auto& T:Timers) T.Value=FMath::Max(0.f,T.Value-Dt);
    const bool HadWar=WarCryRemaining>0.f, HadSlip=SlipstreamRemaining>0.f;
    GuardRemaining=FMath::Max(0.f,GuardRemaining-Dt); WarCryRemaining=FMath::Max(0.f,WarCryRemaining-Dt); SlipstreamRemaining=FMath::Max(0.f,SlipstreamRemaining-Dt); OutOfDanger+=Dt;
    SynchronizeRimeWard();
    if((HadWar && WarCryRemaining<=0.f) || (HadSlip && SlipstreamRemaining<=0.f)) Mode->Hero->RefreshStats();
    const FVector P=Mode->Hero->GetActorLocation(); const float S=DamageScale();
    auto V=[&](const TCHAR* Id){return GetValue(Id);};
    auto Heal=[&](float Amount){Mode->Hero->Heal(Amount);};
    if(Ready(TEXT("Thunderbolt"),3.f,Dt))
    {
        TArray<ARogueEnemy*> Hit; FVector From=P; float D=(30.f+20.f*V(TEXT("Thunderbolt")))*S*(1.f+.2f*V(TEXT("HighVoltage")));
        for(int I=0;I<1+GetRank(TEXT("Stormchain"));++I)
        {
            ARogueEnemy* E=Mode->FindNearestEnemy(From,I?380.f+30.f*V(TEXT("HighVoltage")):1000.f,Hit); if(!E)break;
            Hit.Add(E); const FVector Target=E->GetActorLocation(); if(I) ARogueVFXSystem::Link(Mode,TEXT("Stormchain"),From,Target,24.f); From=Target; Strike(E,D,I?TEXT("Stormchain"):TEXT("Thunderbolt")); if(GetRank(TEXT("HighVoltage"))) ARogueVFXSystem::PlayPower(Mode,TEXT("HighVoltage"),Target,30.f); D*=FMath::Min(.95f,.8f+.05f*QualityMultiplier(GetRarity(TEXT("Stormchain"))));
        }
        if(Hit.Num()) FRogueAudio::Play(Mode,TEXT("Staff"));
    }
    if(Ready(TEXT("StaticField"),4.f,Dt)) Pulse(P,210.f,(14.f+12.f*V(TEXT("StaticField")))*S,TEXT("StaticField"),.25f);
    if(Ready(TEXT("OlympianTempest"),6.f,Dt))
    {
        TArray<ARogueEnemy*> Hit;
        for(int I=0;I<8;++I) { auto* E=Mode->FindNearestEnemy(P,1100.f,Hit);if(!E)break;Hit.Add(E);Strike(E,110.f*S,TEXT("OlympianTempest")); }
    }
    if(Ready(TEXT("BloodNova"),5.f,Dt)) Pulse(P,240.f,(18.f+18.f*V(TEXT("BloodNova")))*S,TEXT("BloodNova"),0.f,4.f*V(TEXT("BloodNova"))*S);
    if(Ready(TEXT("WarCry"),9.f,Dt)) { WarCryRemaining=4.f; Mode->Hero->RefreshStats(); Pulse(P,100.f,0.f,TEXT("WarCry")); }
    if(Ready(TEXT("FrostNova"),4.5f,Dt)) Pulse(P,260.f+30.f*V(TEXT("DeepFreeze")),(18.f+13.f*V(TEXT("FrostNova")))*S,TEXT("FrostNova"),.3f+.05f*V(TEXT("DeepFreeze")));
    if(Ready(TEXT("EternalWinter"),7.f,Dt)) Pulse(P,650.f,95.f*S,TEXT("EternalWinter"),.75f);
    if(Ready(TEXT("TidalWave"),4.f,Dt)) if(auto* E=Mode->FindNearestEnemy(P,950.f)) Pulse(E->GetActorLocation(),170.f,(18.f+18.f*V(TEXT("TidalWave")))*S,TEXT("TidalWave"),.25f);
    if(Ready(TEXT("Undertow"),5.f,Dt))
    {
        const auto Targets=Mode->Enemies;
        for(ARogueEnemy* E:Targets) if(IsValid(E)&&!E->bDead&&FVector::DistSquared2D(P,E->GetActorLocation())<FMath::Square(440.f))
            if(E->Kind!=4 && E->Kind!=5 && E->Kind<10) E->AddActorWorldOffset((P-E->GetActorLocation()).GetSafeNormal2D()*FMath::Min(110.f,30.f*V(TEXT("Undertow"))));
        Pulse(P,440.f,12.f*V(TEXT("Undertow"))*S,TEXT("Undertow"),.35f);
    }
    if(Ready(TEXT("Seafoam"),8.f,Dt)) { Heal(4.f*V(TEXT("Seafoam"))); ARogueVFXSystem::PlayPower(Mode,TEXT("Seafoam"),P,42.f,FVector::ForwardVector,Mode->Hero); FRogueAudio::Play(Mode,TEXT("Health")); }
    if(Ready(TEXT("Deluge"),8.f,Dt)) { Pulse(P,580.f,105.f*S,TEXT("Deluge"),.6f);Heal(10.f); }
    if(Ready(TEXT("SacredGround"),6.f,Dt)) { Pulse(P,190.f,18.f*V(TEXT("SacredGround"))*S,TEXT("SacredGround"));Heal(2.f*V(TEXT("SacredGround"))); }
    if(GetRank(TEXT("UnbrokenOath")) && Mode->Hero->Health<Mode->Hero->Stats.MaxHealth*.35f && Ready(TEXT("UnbrokenOath"),30.f,Dt))
        { Heal(Mode->Hero->Stats.MaxHealth*.30f); GuardRemaining=2.f; Pulse(P,350.f,80.f*S,TEXT("UnbrokenOath"),.4f); }
    if(Ready(TEXT("StolenTime"),6.f,Dt)) Pulse(P,450.f,55.f*S,TEXT("StolenTime"),.7f);
    EconomyTimer-=Dt;
    if(EconomyTimer<=0.f)
    {
        EconomyTimer=.8f; MaintainArmies();
        if(GetRank(TEXT("SoulHarvest")) && GetCooldownRemaining(TEXT("PassiveSoul"))<=0.f)
        { Souls=FMath::Min(6,Souls+1); Timers.Add(TEXT("PassiveSoul"),FMath::Max(2.f,8.f-V(TEXT("SoulHarvest")))); }
        if(Souls>=3 && Mode->Summons && GetRank(TEXT("SoulHarvest")))
        {
            FRogueSummonRequest R;R.Kind=ERogueSummonKind::Ghost;R.SourceId=TEXT("SoulHarvest");R.Damage=(10.f+Mode->Level*.8f)*(1.f+.1f*V(TEXT("SoulHarvest")))*(GetRank(TEXT("ProcessionOfStyx"))?1.35f:1.f);R.Duration=12.f;R.bMagical=true;R.MoveSpeed=500.f;
            const int Count=Mode->Summons->SummonBurst(R,1+GetRank(TEXT("SoulHarvest"))); if(Count>0)Souls-=3;
        }
    }
    TickPan(Dt);
}
void URogueDivinity::OnPrimaryVolley(FVector Direction,int32 Volley)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    const FVector P=Mode->Hero->GetActorLocation();
    if(GetRank(TEXT("SilverVolley")))
    {
        // Melee already draws one thrust or sweep for each evenly timed attack.
        // Decorative arrow fans must not imply extra simultaneous melee strikes.
        if(!Mode->Hero->IsMeleeWeapon()) ARogueVFXSystem::PlayPower(Mode,TEXT("SilverVolley"),P,42.f,Direction);
    }
    else if(GetRank(TEXT("Farsight"))) ARogueVFXSystem::Trail(Mode,ERogueVFXSchool::Artemis,P,Direction,45.f);
    if(GetRank(TEXT("QuickHands")) && Volley%4==0) ARogueVFXSystem::PlayPower(Mode,TEXT("QuickHands"),P,28.f,Direction);
    if(GetRank(TEXT("Riptide")) && Volley%5==0) Pulse(P+Direction*250.f,170.f,22.f*GetValue(TEXT("Riptide"))*DamageScale(),TEXT("Riptide"),.2f);
    if(GetRank(TEXT("DivineReprisal")) && Volley%4==0)
    {
        const FVector Side(-Direction.Y,Direction.X,0.f);
        for(int Sign:{-1,1}) if(auto* Shot=ARogueProjectile::SpawnBounded(Mode->GetWorld(),P+Side*Sign*45.f))
        {
            Shot->InitializeWeapon(Direction,20.f*GetValue(TEXT("DivineReprisal"))*DamageScale(),0,ERogueWeapon::Spear,1.f,450.f,0.f,false,true);
            FRogueProjectileOptions O;O.bPrimary=false;O.bAllowProcs=false;Shot->ConfigureOptions(O); Shot->SetSpellVisual(TEXT("DivineReprisal"),true);
            Shot->SetDamageSource(URogueRunReport::PowerSource(TEXT("DivineReprisal")));
        }
    }
    if(GetRank(TEXT("WildHunt")) && Volley%3==0)
    {
        int Count=0;for(TActorIterator<ARogueProjectile> It(Mode->GetWorld());It;++It)++Count;
        for(int I=-2;I<=2 && Count<384;++I,++Count)
        {
            auto* A=ARogueProjectile::SpawnBounded(Mode->GetWorld(),P);if(!A)continue;
            A->InitializeWeapon(Direction.RotateAngleAxis(I*14.f,FVector::UpVector),Mode->Hero->Stats.Damage*.65f,0,ERogueWeapon::Bow,1.f,1200.f);
            FRogueProjectileOptions O;O.bPrimary=false;O.bAllowProcs=false;O.ChainCount=2;O.ChainRetention=.75f;A->ConfigureOptions(O); A->SetSpellVisual(TEXT("WildHunt"),true);
            A->SetDamageSource(URogueRunReport::PowerSource(TEXT("WildHunt")));
        }
    }
}
void URogueDivinity::OnPrimaryHit(ARogueEnemy* E,float Damage,bool bCritical)
{
    if(!Mode||!Mode->Hero||!IsValid(E)||bDispatching||Mode->Phase!=ERoguePhase::Playing)return;
    if(!E->bDead && bCritical && GetRank(TEXT("HuntersMark")))
    { E->ApplyHex(4.f,FMath::Min(.6f,.10f+.04f*GetValue(TEXT("HuntersMark")))); ARogueVFXSystem::PlayPower(Mode,TEXT("HuntersMark"),E->GetActorLocation()+FVector(0,0,48),23.f,FVector::ForwardVector,E); }
    if(GetRank(TEXT("Rend"))) ARogueVFXSystem::PlayPower(Mode,TEXT("Rend"),E->GetActorLocation(),22.f);
    if(GetRank(TEXT("Winterbite"))) ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Demeter,E->GetActorLocation(),45.f);
    if(GetRank(TEXT("ExecutionersDue")) && E->Health<E->MaxHealth*.35f) ARogueVFXSystem::PlayPower(Mode,TEXT("ExecutionersDue"),E->GetActorLocation(),25.f);
    if(bCritical && GetRank(TEXT("PredatorsFocus"))) ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Artemis,E->GetActorLocation(),55.f);
    if(bCritical && GetRank(TEXT("IonSparks")) && GetCooldownRemaining(TEXT("IonSparks"))<=0.f)
    {
        Timers.Add(TEXT("IonSparks"),.6f); TArray<ARogueEnemy*> Excluded={E};
        if(auto* Other=Mode->FindNearestEnemy(E->GetActorLocation(),450.f,Excluded)) { ARogueVFXSystem::Link(Mode,TEXT("IonSparks"),E->GetActorLocation(),Other->GetActorLocation(),14.f); Strike(Other,Damage*.25f*GetValue(TEXT("IonSparks")),TEXT("IonSparks")); }
    }
}
void URogueDivinity::OnHeroDodge(FVector Start,FVector End)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    if(GetRank(TEXT("Breakwater"))) { GuardRemaining=2.f; ARogueVFXSystem::PlayPower(Mode,TEXT("Breakwater"),End,48.f,FVector::ForwardVector,Mode->Hero); }
    if(GetRank(TEXT("Slipstream"))) {SlipstreamRemaining=3.f;Mode->Hero->RefreshStats(); ARogueVFXSystem::PlayPower(Mode,TEXT("Slipstream"),End,65.f,(End-Start).GetSafeNormal2D());}
    if(GetRank(TEXT("SecondWind"))) ARogueVFXSystem::PlayPower(Mode,TEXT("SecondWind"),End,35.f,FVector::ForwardVector,Mode->Hero);
    if(GetRank(TEXT("GlacialTrail"))) Pulse((Start+End)*.5f,160.f+FVector::Dist2D(Start,End)*.5f,20.f*GetValue(TEXT("GlacialTrail"))*DamageScale(),TEXT("GlacialTrail"),.5f);
}
float URogueDivinity::GetRimeWardRechargeDuration() const
{
    return FMath::Max(6.f, 8.f - .25f * GetValue(TEXT("RimeWard")));
}
bool URogueDivinity::IsRimeWardReady() const
{
    return GetRank(TEXT("RimeWard")) > 0 && OutOfDanger >= GetRimeWardRechargeDuration();
}
float URogueDivinity::GetRimeWardRechargeRemaining() const
{
    return GetRank(TEXT("RimeWard")) > 0 ? FMath::Max(0.f, GetRimeWardRechargeDuration() - OutOfDanger) : 0.f;
}
void URogueDivinity::SynchronizeRimeWard()
{
    if(!Mode||!IsValid(Mode->Hero))return;
    if(RimeWardVisual.IsValid()&&RimeWardVisual->GetOwner()!=Mode->Hero)
    {
        RimeWardVisual->Destroy();RimeWardVisual.Reset();
    }
    if(!RimeWardVisual.IsValid()&&GetRank(TEXT("RimeWard"))>0)
    {
        auto* Visual=Mode->GetWorld()->SpawnActor<ARogueRimeWardVisual>();
        RimeWardVisual=Visual;
        if(Visual)Visual->Initialize(Mode,this,Mode->Hero);
    }
    if(RimeWardVisual.IsValid())RimeWardVisual->Synchronize();
}
ARogueRimeWardVisual* URogueDivinity::GetRimeWardVisual() const {return RimeWardVisual.Get();}
float URogueDivinity::ModifyIncomingDamage(float Damage)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Damage<=0.f)return Damage;
    const bool bAbsorb = IsRimeWardReady();
    // Consuming the ward resets its safe timer even when no health was lost. A second
    // eligible hit in the same frame therefore cannot reuse this one-hit shield.
    OutOfDanger=0.f;
    if(bAbsorb)
    {
        SynchronizeRimeWard();
        if(RimeWardVisual.IsValid())RimeWardVisual->NotifyAbsorbed();
        return 0.f;
    }
    float Reduction=.04f*GetValue(TEXT("Aegis"));
    if(GuardRemaining>0.f) Reduction+=.08f*GetValue(TEXT("Breakwater"))+(GetRank(TEXT("UnbrokenOath"))?.15f:0.f);
    if(Mode->Hero->Health<Mode->Hero->Stats.MaxHealth*.5f)Reduction+=.035f*GetValue(TEXT("Bulwark"));
    return Damage*(1.f-FMath::Clamp(Reduction,0.f,.65f));
}
void URogueDivinity::OnHeroDamaged(float Damage)
{
    if(Mode && Mode->Hero && Damage>0.f)
    {
        if(GetRank(TEXT("Aegis"))) ARogueVFXSystem::PlayPower(Mode,TEXT("Aegis"),Mode->Hero->GetActorLocation(),52.f,FVector::ForwardVector,Mode->Hero);
        if(GetRank(TEXT("Bulwark")) && Mode->Hero->Health<Mode->Hero->Stats.MaxHealth*.5f) ARogueVFXSystem::PlayPower(Mode,TEXT("Bulwark"),Mode->Hero->GetActorLocation(),55.f,FVector::ForwardVector,Mode->Hero);
    }
    OutOfDanger=0.f;
    if(Mode && Mode->Hero && Damage>0.f && GetRank(TEXT("Retaliation")) && GetCooldownRemaining(TEXT("Retaliation"))<=0.f)
    { Timers.Add(TEXT("Retaliation"),1.f); Pulse(Mode->Hero->GetActorLocation(),180.f,22.f*GetValue(TEXT("Retaliation"))*DamageScale(),TEXT("Retaliation")); }
}
void URogueDivinity::OnEnemyKilled(FVector P,bool Bleeding,bool Hexed,bool Summon)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    if(GetRank(TEXT("SoulHarvest")) && ++SoulKills>=4) {SoulKills=0;Souls=FMath::Min(6,Souls+1); ARogueVFXSystem::PlayPower(Mode,TEXT("SoulHarvest"),P,35.f);}
    if(Bleeding && GetRank(TEXT("CrimsonFeast")) && GetCooldownRemaining(TEXT("CrimsonFeast"))<=0.f)
    { Timers.Add(TEXT("CrimsonFeast"),1.f); Mode->Hero->Heal(1.5f*GetValue(TEXT("CrimsonFeast"))); ARogueVFXSystem::PlayPower(Mode,TEXT("CrimsonFeast"),Mode->Hero->GetActorLocation(),35.f,FVector::ForwardVector,Mode->Hero); }
    if(bDispatching)return; // Damage procs do not recurse; every owned kill still earns souls/healing.
    if(Bleeding && GetRank(TEXT("WrathOfAres")) && GetCooldownRemaining(TEXT("WrathOfAres"))<=0.f)
    { Timers.Add(TEXT("WrathOfAres"),.3f); Pulse(P,180.f,35.f*DamageScale(),TEXT("WrathOfAres")); }
    if(Summon && GetRank(TEXT("FuneralRites")) && GetCooldownRemaining(TEXT("FuneralRites"))<=0.f)
    { Timers.Add(TEXT("FuneralRites"),2.f); Pulse(P,160.f,14.f*GetValue(TEXT("FuneralRites"))*(1.f+Mode->Level*.05f),TEXT("FuneralRites"),0.f,0.f,true); }
}

FName URogueDivinity::GetPrimaryVFXPower() const
{
    for(const FName Id : {FName(TEXT("Winterbite")),FName(TEXT("Rend")),FName(TEXT("SilverVolley")),FName(TEXT("Farsight"))})
        if(GetRank(Id)) return Id;
    return NAME_None;
}
void URogueDivinity::TickPresentation(float Dt)
{
    // Cosmetic bookkeeping is independent from gameplay cooldowns and random streams.
    PresentationTimer-=Dt;
    if(PresentationTimer<=0.f)
    {
        PresentationTimer=.25f;
        int32 Budget=3;
        for(const auto& Definition:GetDefinitions())
        {
            // The ward now has its own persistent ready/absorb lifecycle.
            if(Definition.Id==TEXT("RimeWard"))continue;
            const float Value=GetValue(Definition.Id);
            float& Previous=PresentedValues.FindOrAdd(Definition.Id);
            if(Value>Previous && Budget>0)
            {
                Previous=Value; --Budget;
                ARogueVFXSystem::PlayPower(Mode,Definition.Id,Mode->Hero->GetActorLocation(),32.f);
            }
            else if(Value<Previous) Previous=Value;
        }
    }
}
