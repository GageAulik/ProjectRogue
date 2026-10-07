#include "RogueDivinity.h"
#include "RogueSoulHarvest.h"
#include "RogueHealingBalance.h"
#include "RogueMovementBalance.h"
#include "RogueWeaponBalance.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueSummonDirector.h"
#include "RogueCombatTypes.h"
#include "RogueDamage.h"
#include "RogueAudio.h"
#include "RogueVFX.h"
#include "RogueRimeWardVisual.h"
#include "RogueRunReport.h"
#include "RoguePowerEvolution.h"
#include "RogueArena.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace RogueDivine
{
    bool HasArmy(const URogueDivinity* D) { return D->GetRank(TEXT("AsphodelLegion")) || D->GetRank(TEXT("ShadesOfStyx")) || D->GetRank(TEXT("OssuaryArchers")) || D->GetRank(TEXT("GraveCaptain")); }
}
void URogueDivinity::Initialize(ARogueGameMode* InMode) { Mode=InMode; Reset(); StartRunChoices(); }
void URogueDivinity::Reset()
{
    AscensionRuntime.Reset(this);
    ResetAscensionState();
    if(RimeWardVisual.IsValid())RimeWardVisual->Destroy();
    RimeWardVisual.Reset();
    ARogueVFXSystem::ResetWorld(Mode); ResetPan(); SilverVolleyRankGrants.Reset(); PresentedValues.Reset();
    PresentationTimer=0.f; Timers.Reset(); GuardRemaining=SlipstreamRemaining=WarCryRemaining=OutOfDanger=EconomyTimer=0.f;
    Souls=SoulKills=0; bDispatching=false;GroundPowers.Reset();
    MotionPowers.Reset();BankedFireStrikes.Reset();SearingReadyHeat=0.f;MotionSequence=0;
    CinderPatches.Reset();bCinderTracking=false;CinderDistanceRemaining=CinderTickRemaining=0.f;
    CinderExposure.Reset();EvolutionEvents.Reset();PowerEchoEvents.Reset();EvolutionCastCounts.Reset();EvolutionGuardRemaining=BorrowedMomentRemaining=0.f;
    bEvolutionSecondary=bEvolutionEcho=false;EvolutionTargetMarks.Reset();
}
int32 URogueDivinity::FindPower(FName Id)
{
    static const TMap<FName,int32> Indices=[]
    {
        TMap<FName,int32> Result;const auto& Definitions=GetDefinitions();
        for(int32 I=0;I<Definitions.Num();++I)Result.Add(Definitions[I].Id,I);
        return Result;
    }();
    const int32* Index=Indices.Find(Id);return Index?*Index:INDEX_NONE;
}
float URogueDivinity::QualityMultiplier(ERogueRarity R) { static const float M[]={1.f,1.2f,1.45f,1.75f,2.1f}; return M[FMath::Clamp(int(R),0,4)]; }
int32 URogueDivinity::GetRank(FName Id) const { return Mode ? Mode->BoonRank(FindPower(Id)) : 0; }
ERogueRarity URogueDivinity::GetRarity(FName Id) const { const int I=FindPower(Id); return Mode && Mode->BoonRarities.IsValidIndex(I)?Mode->BoonRarities[I]:ERogueRarity::Common; }
float URogueDivinity::GetValue(FName Id) const { return GetRank(Id)*QualityMultiplier(GetRarity(Id)); }
bool URogueDivinity::HasEvolution(FName Parent,const TCHAR* Key) const
{
    return GetRank(Parent)>0&&GetRank(RoguePowerEvolution::MakeId(Parent,Key))>0;
}
float URogueDivinity::GetCooldownRemaining(FName Id) const { return FMath::Max(0.f,Timers.FindRef(Id)); }
float URogueDivinity::DamageScale() const { return Mode && Mode->Hero ? FMath::Max(.5f,Mode->Hero->Stats.Damage/18.f) : 1.f; }
bool URogueDivinity::Ready(FName Id,float Period,float DeltaSeconds)
{
    if(!GetRank(Id) || !Mode || !Mode->Hero || Mode->Phase!=ERoguePhase::Playing) return false;
    float& T=Timers.FindOrAdd(Id); if(T>0.f) return false;
    // Retain the elapsed remainder; callers drain every due cast, even at low frame rates.
    T+=GetPowerInterval(Id,Period); return true;
}
void URogueDivinity::ApplyStats(FRogueStats& S) const
{
    ApplyWeaponUpgrades(S);
    if(Mode&&Mode->Hero)S.AttackInterval*=GetPowerTempoMultiplier(GetWeaponPowerId(Mode->Hero->GetActiveWeapon()));
    const bool bMelee=Mode && Mode->Hero && Mode->Hero->IsMeleeWeapon();
    const bool bRicochet=GetRank(TEXT("Ricochet"))>0;
    const float RicochetRetentionBonus=bRicochet?.05f:0.f;
    const float RicochetRetentionLimit=bRicochet?.80f:.75f;
    S.PrimaryAttackRangeMultiplier=FMath::Clamp(S.PrimaryAttackRangeMultiplier+.20f*GetValue(TEXT("TitansReach"))+.05f*GetValue(TEXT("Farsight")),.25f,5.f);
    S.SummonDamageMultiplier+=.08f*GetValue(TEXT("PackBond"));
    S.SummonAttackSpeedMultiplier+=.04f*GetValue(TEXT("PackBond"));
    S.MaxHealth+=8.f*GetValue(TEXT("LivingStone"));
    S.AttackInterval/=1.f+.10f*GetValue(TEXT("QuickHands"));
    RogueMovementBalance::AddSustained(S,.04f*GetValue(TEXT("FleetFoot")));
    S.MaxHealth+=12.f*GetValue(TEXT("Bulwark"));
    S.ExecuteDamageMultiplier+=.15f*GetValue(TEXT("ExecutionersDue"));
    S.DodgeHeal+=RogueHealingBalance::Discrete(.1f*GetValue(TEXT("SecondWind")));
    S.DodgeCostMultiplier-=.05f*GetValue(TEXT("SecondWind"));
    S.PickupRadiusMultiplier+=.15f*GetValue(TEXT("MessengerWings"));
    S.ExperienceMultiplier+=.04f*GetValue(TEXT("MessengerWings"));
    S.CritChance=FMath::Min(.95f,S.CritChance+.03f*GetValue(TEXT("PredatorsFocus")));
    S.CritMultiplier+=.10f*GetValue(TEXT("PredatorsFocus"));
    if(GetRank(TEXT("SilverVolley"))>0)
    {
        S.bBasicAttackEcho=true;
        S.EchoDamageBonus+=.02f*GetValue(TEXT("SilverVolley"));
        S.MeleeEchoCount=1;S.ProjectileCount=1;
    }
    if(bMelee)
    {
        const bool bSpear=Mode->Hero->GetActiveWeapon()==ERogueWeapon::Spear;
        // The spear's third release is a real projectile and spends these jumps
        // through the existing shared volley budget. Ordinary thrusts stay melee.
        if(bSpear)
        {
            S.ChainCount=FMath::Min(8,S.ChainCount+GetRank(TEXT("Ricochet")));
            S.ChainDamageRetention=FMath::Min(RicochetRetentionLimit,S.ChainDamageRetention+.015f*GetValue(TEXT("Ricochet"))+RicochetRetentionBonus);
        }
        else S.AttackInterval/=1.f+.06f*GetRank(TEXT("Ricochet"));
        S.BasicAttackDamageMultiplier*=1.f+(bSpear?0.f:.015f*GetValue(TEXT("Ricochet")))+.025f*GetValue(TEXT("Farsight"));
    }
    else
    {
        S.ChainCount=FMath::Min(8,S.ChainCount+GetRank(TEXT("Ricochet")));
        S.ChainRange=FMath::Min(900.f,S.ChainRange+45.f*GetValue(TEXT("Farsight")));
        S.ChainDamageRetention=FMath::Min(RicochetRetentionLimit,S.ChainDamageRetention+.025f*GetValue(TEXT("Farsight"))+.015f*GetValue(TEXT("Ricochet"))+RicochetRetentionBonus);
    }
    S.SummonDamageMultiplier+=.10f*GetValue(TEXT("GravePact"));
    S.SummonAttackSpeedMultiplier+=.03f*GetValue(TEXT("GravePact"));
    // This compatibility stat now means maintained passive Bound Shades. The
    // legendary armies already contribute their six real bodies and no longer
    // inflate an unrelated shared allowance.
    S.SummonCapacityBonus+=GetRank(TEXT("GravePact"));
    S.SummonDurationMultiplier+=.25f*GetValue(TEXT("UnfinishedBusiness"));
    S.SummonHealthMultiplier+=.20f*GetValue(TEXT("UnfinishedBusiness"));
    if(GetRank(TEXT("StolenTime"))) S.CooldownMultiplier*=.7f;
    if(WarCryRemaining>0.f) { S.AttackInterval/=1.f+.12f*GetValue(TEXT("WarCry")); S.BasicAttackDamageMultiplier*=1.f+.08f*GetValue(TEXT("WarCry")); }
    if(SlipstreamRemaining>0.f) { RogueMovementBalance::AddTemporary(S,.03f*GetValue(TEXT("Slipstream"))); S.AttackInterval/=1.f+.08f*GetValue(TEXT("Slipstream")); }
    if(BorrowedMomentRemaining>0.f) RogueMovementBalance::AddTemporary(S,.15f);
    S.CooldownMultiplier=FMath::Clamp(S.CooldownMultiplier,.25f,2.f);
    S.AttackInterval=FMath::Max(RogueWeaponBalance::TechnicalIntervalSafeguard,S.AttackInterval);
}
void URogueDivinity::ConfigurePrimaryProjectile(FRogueProjectileOptions& O) const
{
    ConfigureWeaponUpgradeProjectile(O);
    O.BleedDamagePerSecond+=3.6f*DamageScale()*GetValue(TEXT("Rend"));
    if(!Mode || !Mode->Hero || !Mode->Hero->IsMeleeWeapon()) O.SpeedMultiplier*=1.f+.10f*GetValue(TEXT("Farsight"));
    if(GetRank(TEXT("Winterbite"))) { O.SlowFraction=FMath::Min(.65f,.10f+.07f*GetValue(TEXT("Winterbite"))); O.SlowDuration=2.f; }
}
void URogueDivinity::Pulse(FVector Center,float Radius,float Damage,FName PowerId,float Slow,float Bleed,bool bHex,bool bAllowEcho,FPulseDelivery* Delivery)
{
    if(!Mode || !Mode->Hero || Mode->Phase!=ERoguePhase::Playing) return;
    if(!Delivery&&!bEvolutionSecondary&&!AscensionRuntime.IsResolving()&&AscensionRuntime.Begin(this,PowerId,Center,Center,Radius,Damage,Slow,Bleed,bHex))return;
    TGuardValue<bool> Guard(bDispatching,true);
    const float R=Radius*Mode->Hero->Stats.AreaMultiplier*GetPowerAreaMultiplier(PowerId);
    if(!bEvolutionSecondary&&PowerId==TEXT("WrathOfAres")&&HasEvolution(PowerId,TEXT("BloodInheritance")))Bleed+=3.f*DamageScale();
    if(!bEvolutionSecondary){Damage*=GetPowerDamageMultiplier(PowerId);Bleed*=GetPowerDamageMultiplier(PowerId);}
    const bool bPerimeter=PowerId==TEXT("StaticField")&&HasEvolution(PowerId,TEXT("Perimeter"));
    const bool bBrittle=!bEvolutionEcho&&PowerId==TEXT("FrostNova")&&HasEvolution(PowerId,TEXT("Brittle"));
    const bool bOpenWounds=!bEvolutionEcho&&PowerId==TEXT("BloodNova")&&HasEvolution(PowerId,TEXT("OpenWounds"));
    const bool bPressure=!bEvolutionEcho&&PowerId==TEXT("Undertow")&&HasEvolution(PowerId,TEXT("Pressure"));
    const bool bUndertow=PowerId==TEXT("Undertow");
    const bool bDeepUndertow=bUndertow&&HasEvolution(PowerId,TEXT("RiptideWell"));
    const float UndertowDistance=bDeepUndertow?FMath::Min(150.f,30.f*GetValue(PowerId)+60.f):FMath::Min(110.f,30.f*GetValue(PowerId));
    const bool bCrest=PowerId==TEXT("TidalWave")&&HasEvolution(PowerId,TEXT("Crest"))&&!bEvolutionSecondary;
    const bool bReservedPowerEcho=!bEvolutionSecondary&&!bEvolutionEcho&&HasReservedPowerEcho(PowerId);
    int32 BleedingTargets=0;
    const TArray<TObjectPtr<ARogueEnemy>> Targets=Mode->Enemies;
    auto ContactCenter=[&](ARogueEnemy* E)
    {
        if(Delivery&&Delivery->bSwept)
        {
            float Fraction=0.f;
            ARogueProjectile::SegmentHitsCircle(Delivery->PathStart,Delivery->PathEnd,E->GetActorLocation(),R+E->CollisionRadius,Fraction);
            return FMath::Lerp(Delivery->PathStart,Delivery->PathEnd,Fraction);
        }
        return Center;
    };
    auto Eligible=[&](ARogueEnemy* E)
    {
        if(!IsValid(E)||E->bDead||(Delivery&&Delivery->Hits&&Delivery->Hits->Contains(E)))return false;
        if(Delivery&&Delivery->bSwept)
        {
            float Fraction=0.f;
            if(!ARogueProjectile::SegmentHitsCircle(Delivery->PathStart,Delivery->PathEnd,E->GetActorLocation(),R+E->CollisionRadius,Fraction))return false;
        }
        else if(FVector::DistSquared2D(Center,E->GetActorLocation())>FMath::Square(R+E->CollisionRadius))return false;
        // Released ground attacks and sanctuary budgets cannot leak through walls.
        return !(Delivery||PowerId==TEXT("SacredGround"))||ARogueHero::HasClearMeleePath(Mode,ContactCenter(E),E->GetActorLocation(),4.f);
    };
    const float CastDamage=Damage;
    if(PowerId==TEXT("SacredGround")||(Delivery&&Delivery->bSharedBudget))
    {
        int32 Count=0;TSet<ARogueEnemy*> Unique;
        for(ARogueEnemy* E:Targets)if(Eligible(E)&&!Unique.Contains(E)){Unique.Add(E);++Count;}
        if(Count>0)Damage/=Count;
    }
    TSet<ARogueEnemy*> Hit;
    TMap<TWeakObjectPtr<ARogueEnemy>,float> CapturedDamage;
    Hit.Reserve(Targets.Num());
    for(ARogueEnemy* E:Targets)
    {
        if(Hit.Contains(E)||!Eligible(E)) continue;
        Hit.Add(E);
        if(Delivery&&Delivery->Hits)Delivery->Hits->Add(E);
        const FVector HitCenter=ContactCenter(E);
        const bool WasBleeding=E->IsBleeding();if(WasBleeding)++BleedingTargets;
        const bool WasChilled=E->GetSlowRemaining()>0.f||E->GetStatusRemaining(ERogueStatusEffect::Frost)>0.f;
        const float DistanceSquared=FVector::DistSquared2D(HitCenter,E->GetActorLocation());
        // Eligibility and inner-half damage refer to the position struck by the
        // pulse. Moving first would push edge targets out of their own damage or
        // move targets across Crushing Pressure's boundary.
        const FVector HitPosition=E->GetActorLocation();
        const bool bOrdinary=!ARogueEnemy::IsEliteKind(E->Kind)&&!ARogueEnemy::IsMajorBossKind(E->Kind);
        const bool bUndertowDisplacement=!bEvolutionEcho&&bUndertow&&bOrdinary&&!E->IsCausewayRooted()&&!E->IsIntactShieldRingMember()&&!E->IsIntactShieldPincerMember();
        if(!bEvolutionEcho&&bDeepUndertow&&bOrdinary)MarkEvolutionTarget(URogueRunReport::PowerSource(PowerId),E,3.f,.15f);
        const float TargetSlow=bEvolutionEcho?0.f:(bPerimeter&&DistanceSquared>=FMath::Square(R*.5f)?.65f*(ARogueEnemy::IsEliteKind(E->Kind)&&!ARogueEnemy::IsMajorBossKind(E->Kind)?.6f:1.f):Slow);
        if(TargetSlow>0.f) E->ApplySlow(FMath::Min(.8f,TargetSlow),3.f);
        if(!bEvolutionEcho&&bPerimeter&&DistanceSquared>=FMath::Square(R*.5f))MarkEvolutionTarget(URogueRunReport::PowerSource(PowerId),E,3.f,.15f);
        if(bCrest)MarkEvolutionTarget(URogueRunReport::PowerSource(PowerId),E,3.f,.15f);
        if(bHex)
        {
            // Funeral curses aid their own burst and the army, rather than
            // amplifying a weapon build through a nominal power upgrade.
            E->ApplyHex(4.f,0.f);
            MarkEvolutionTarget(URogueRunReport::PowerSource(PowerId),E,4.f,.2f);
            MarkEvolutionTarget(TEXT("Summon"),E,4.f,.1f);
        }
        if(Damage>0.f || Bleed>0.f)
        {
            FRogueDamageHit Packet;Packet.Amount=Damage;Packet.SourceId=URogueRunReport::PowerSource(PowerId);
            Packet.Type=RogueDamage::TypeForSource(Packet.SourceId);Packet.Delivery=ERogueDamageDelivery::Area;Packet.BleedDPS=Bleed;
            Packet.bIsEcho=bEvolutionEcho;Packet.bAllowStatus=!bEvolutionEcho;
            Packet.bAllowEcho=bAllowEcho&&!bEvolutionSecondary&&!bEvolutionEcho;
            Packet.bEchoWillFollow=bReservedPowerEcho;
            if(bBrittle&&WasChilled)Packet.Amount*=1.25f;
            if(bPressure&&DistanceSquared<=FMath::Square(R*.5f))Packet.Amount*=1.25f;
            if(bOpenWounds&&WasBleeding)Packet.BleedDPS*=2.f;
            if(PowerId==TEXT("StaticField")){Packet.Status.Effect=ERogueStatusEffect::Electrified;Packet.Status.Magnitude=.15f;Packet.Status.Duration=3.f;}
            CapturedDamage.Add(E,Packet.Amount);
            if(Delivery&&Delivery->CapturedDamage)Delivery->CapturedDamage->Add(E,Packet.Amount);
            E->TakeTypedHitFrom(HitCenter,Packet);
        }
        if(bUndertowDisplacement&&!E->bDead)
        {
            FVector Away=(HitPosition-Center).GetSafeNormal2D();
            // An enemy exactly over the caster still leaves the center. Keep
            // that degenerate direction stable without consuming gameplay RNG.
            if(Away.IsNearlyZero())Away=FVector::ForwardVector;
            const FVector To=HitPosition+Away*UndertowDistance;
            const FVector Ground=ARogueArena::ResolveMovement(HitPosition,To,E->CollisionRadius,E);
            E->SetActorLocation(E->BlocksPlayerMovement()?RogueEnemyFormations::StopBeforeCircle(HitPosition,Ground,Mode->Hero->GetActorLocation(),E->CollisionRadius+24.f):Ground);
        }
        if(bCrest&&!E->bDead&&!E->IsCausewayRooted()&&!ARogueEnemy::IsEliteKind(E->Kind)&&!ARogueEnemy::IsMajorBossKind(E->Kind))
        {
            const FVector From=E->GetActorLocation(),To=From+(From-HitCenter).GetSafeNormal2D()*65.f;
            if(!E->IsIntactShieldRingMember()&&!E->IsIntactShieldPincerMember())
            {
                const FVector Ground=ARogueArena::ResolveMovement(From,To,E->CollisionRadius,E);
                E->SetActorLocation(E->BlocksPlayerMovement()?RogueEnemyFormations::StopBeforeCircle(From,Ground,Mode->Hero->GetActorLocation(),E->CollisionRadius+24.f):Ground);
            }
        }
        if(Mode->Phase!=ERoguePhase::Playing) break;
    }
    const FVector Direction=(Center-Mode->Hero->GetActorLocation()).GetSafeNormal2D();
    if(!Delivery||Delivery->bVisual)ARogueVFXSystem::PlayPower(Mode,PowerId,Center,R,Direction.IsNearlyZero()?FVector::ForwardVector:Direction);
    if(Delivery&&Delivery->BleedingTargets)*Delivery->BleedingTargets+=BleedingTargets;
    if(!Delivery||Delivery->bFinish)
    {
        const int32 First=EvolutionEvents.Num();
        OnEvolutionPulse(PowerId,Center,Radius,CastDamage,Slow,Bleed,bHex,Hit.Num(),BleedingTargets);
        CaptureEvolutionEchoes(First,CapturedDamage,CastDamage);
    }
}
void URogueDivinity::Strike(ARogueEnemy* E,float Damage,FName PowerId,bool bAllowEcho)
{
    if(!IsValid(E)||E->bDead||!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    if(bAllowEcho&&!bEvolutionSecondary&&!AscensionRuntime.IsResolving()&&Mode->Hero&&PowerId==TEXT("Thunderbolt")&&
        AscensionRuntime.Begin(this,PowerId,Mode->Hero->GetActorLocation(),E->GetActorLocation(),35.f,Damage,0.f,0.f,false,E))return;
    TGuardValue<bool> Guard(bDispatching,true);
    const FVector P=E->GetActorLocation();
    FRogueDamageHit Hit;Hit.Amount=bEvolutionSecondary?Damage:Damage*GetPowerDamageMultiplier(PowerId);
    Hit.SourceId=URogueRunReport::PowerSource(PowerId);Hit.Type=RogueDamage::TypeForSource(Hit.SourceId);
    Hit.bIsEcho=bEvolutionEcho;Hit.bAllowStatus=!bEvolutionEcho;
    Hit.bAllowEcho=bAllowEcho&&!bEvolutionSecondary&&!bEvolutionEcho;
    Hit.bEchoWillFollow=!bEvolutionSecondary&&!bEvolutionEcho&&HasReservedPowerEcho(PowerId);
    E->TakeTypedHit(Hit);
    ARogueVFXSystem::PlayPower(Mode,PowerId,P,35.f);
}
void URogueDivinity::MaintainArmies()
{
    if(!Mode || !Mode->Summons || !Mode->Hero) return;
    const float Base=10.f+Mode->Level*.45f;
    auto Formation=[&](FName Id,ERogueSummonKind Kind,int Count,float Damage,float Health,float Duration,float Interval,float Range)
    {
        if(!GetRank(Id)) { Mode->Summons->RemoveFormation(Id); return; }
        FRogueSummonRequest R; R.Kind=Kind; R.SourceId=Id; R.Damage=Damage*GetSummonPowerDamageMultiplier(Id); R.MaxHealth=Health*GetPowerAreaMultiplier(Id);
        R.Duration=Duration*GetPowerAreaMultiplier(Id); R.AttackInterval=Interval*GetPowerTempoMultiplier(Id); R.AttackRange=Range*GetPowerAreaMultiplier(Id); R.MoveSpeed=Kind==ERogueSummonKind::Ghost?520.f:430.f;
        R.bMagical=Kind==ERogueSummonKind::Ghost;
        if(R.bMagical && GetRank(TEXT("ProcessionOfStyx"))) R.Damage*=1.15f;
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
        R.Damage=Base*(1.f+.20f*Value)*PanDamageMultiplier()*GetSummonPowerDamageMultiplier(R.SourceId);R.MaxHealth=(45.f+20.f*Value)*GetPowerAreaMultiplier(R.SourceId);
        R.Duration=24.f*GetPowerAreaMultiplier(R.SourceId);R.AttackInterval=GetPowerTempoMultiplier(R.SourceId);R.AttackRange=95.f*GetPowerAreaMultiplier(R.SourceId);R.MoveSpeed=470.f;
        Mode->Summons->Maintain(R.SourceId,R,1+GetRank(R.SourceId)+(GetRank(TEXT("WildConcord"))?1:0));
    }
    else Mode->Summons->RemoveFormation(TEXT("AlphaPack"));

    // Every former positive summon-limit source now manifests as a real,
    // maintained ghost. There is deliberately no base grant and no count cap.
    {
        const FName Id=TEXT("PassiveBoundShades");
        const int32 Count=FMath::Max(0,Mode->Hero->Stats.SummonCapacityBonus);
        if(Count>0)
        {
            FRogueSummonRequest R;R.Kind=ERogueSummonKind::Ghost;R.SourceId=Id;
            R.Damage=Base*.55f*(GetRank(TEXT("ProcessionOfStyx"))?1.15f:1.f);R.MaxHealth=35.f;
            R.Duration=3600.f;R.AttackInterval=1.25f;R.AttackRange=100.f;R.MoveSpeed=500.f;R.bMagical=true;
            Mode->Summons->Maintain(Id,R,Count);
        }
        else Mode->Summons->RemoveFormation(Id);
    }

    auto MaintainPassiveWolves=[&](FName Id,int32 Count)
    {
        if(Count<=0){Mode->Summons->RemoveFormation(Id);return;}
        FRogueSummonRequest R;R.Kind=ERogueSummonKind::AlphaWolf;R.SourceId=Id;
        R.Damage=Base;R.MaxHealth=45.f;R.Duration=3600.f;R.AttackInterval=1.f;R.AttackRange=95.f;R.MoveSpeed=470.f;
        Mode->Summons->Maintain(Id,R,Count);
    };
    MaintainPassiveWolves(TEXT("PackwardensBond"),Mode->Hero->Stats.WolfLimitOverride==2?2:0);
    MaintainPassiveWolves(TEXT("Talent.PackOath"),Mode->Progression&&Mode->Progression->HasTalent(TEXT("StyxWolf.PackOath"))?2:0);
}
void URogueDivinity::Tick(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing) return;
    TickDivineSpark(Dt);
    AscensionRuntime.Tick(this,Dt);
    if(Mode->Phase!=ERoguePhase::Playing)return;
    TickPresentation(Dt);
    if(!Mode->bInSanctuary&&Mode->Hero->Health>0.f&&Mode->Hero->GetActiveWeapon()==ERogueWeapon::Sword)
        Mode->Hero->RestoreLife(GetMoonlitRenewalRegeneration(GetRank(TEXT("Sword.MoonDance")),GetRarity(TEXT("Sword.MoonDance")))*FMath::Max(0.f,Dt),
            URogueRunReport::PowerSource(TEXT("Sword.MoonDance")));
    // Preserve this frame's overshoot without accumulating debt while a conditional trigger is idle.
    for(auto& T:Timers) T.Value=FMath::Max(-Dt,T.Value-Dt);
    EvolutionGuardRemaining=FMath::Max(0.f,EvolutionGuardRemaining-Dt);
    const bool HadBorrowed=BorrowedMomentRemaining>0.f;BorrowedMomentRemaining=FMath::Max(0.f,BorrowedMomentRemaining-Dt);
    if(HadBorrowed&&BorrowedMomentRemaining<=0.f)Mode->Hero->RefreshStats();
    TickEvolutionMarks(Dt);TickEvolutionEvents(Dt);TickPowerEchoes(Dt);
    if(Mode->Phase!=ERoguePhase::Playing)return;
    const bool HadWar=WarCryRemaining>0.f, HadSlip=SlipstreamRemaining>0.f;
    GuardRemaining=FMath::Max(0.f,GuardRemaining-Dt); WarCryRemaining=FMath::Max(0.f,WarCryRemaining-Dt); SlipstreamRemaining=FMath::Max(0.f,SlipstreamRemaining-Dt); OutOfDanger+=Dt;
    SynchronizeRimeWard();
    if((HadWar && WarCryRemaining<=0.f) || (HadSlip && SlipstreamRemaining<=0.f)) Mode->Hero->RefreshStats();
    const FVector P=Mode->Hero->GetActorLocation(); const float S=DamageScale();
    auto V=[&](const TCHAR* Id){return GetValue(Id);};
    auto Heal=[&](float Amount,FName Id,float Cooldown){return Mode->Hero->TryRestoreLife(Amount,URogueRunReport::PowerSource(Id),Cooldown);};
    while(Ready(TEXT("Thunderbolt"),3.f,Dt))
    {
        TArray<ARogueEnemy*> Hit; FVector From=P; float D=GetPowerBaseDamage(TEXT("Thunderbolt"),(30.f+20.f*GetRank(TEXT("Thunderbolt")))/50.f)*S*(1.f+.2f*V(TEXT("HighVoltage")))*(1.f+.15f*V(TEXT("Stormchain")));bool Discharged=false;
        for(int I=0;I<1+2*GetRank(TEXT("Stormchain"));++I)
        {
            ARogueEnemy* E=Mode->FindNearestEnemy(From,(I?380.f+30.f*V(TEXT("HighVoltage")):1000.f)*GetPowerAreaMultiplier(TEXT("Thunderbolt"))*(1.f+GetPowerUpgradeValue(TEXT("Thunderbolt"),TEXT("Range"))),Hit); if(!E)break;
            Hit.Add(E); const FVector Target=E->GetActorLocation();const bool Charged=E->GetStatusRemaining(ERogueStatusEffect::Electrified)>0.f;
            if(I) ARogueVFXSystem::Link(Mode,TEXT("Stormchain"),From,Target,24.f); From=Target;
            Strike(E,D,TEXT("Thunderbolt"));
            if(GetAscensionBranch(TEXT("Thunderbolt"))>0)break; // Transformed network owns all chain targets and echoes.
            if(HasEvolution(TEXT("Thunderbolt"),TEXT("StormMemory")))
                QueueEvolutionStrike(TEXT("Thunderbolt"),E,.45f,D*GetPowerDamageMultiplier(TEXT("Thunderbolt"))*Mode->Hero->Stats.GetEchoDamageMultiplier(),true);
            if(Charged&&!Discharged&&HasEvolution(TEXT("Thunderbolt"),TEXT("Conduction")))
            {
                Discharged=true;TArray<ARogueEnemy*> Excluded={E};
                for(int J=0;J<3;++J){auto* Other=Mode->FindNearestEnemy(Target,140.f,Excluded);if(!Other)break;Excluded.Add(Other);Strike(Other,D*.4f,TEXT("Thunderbolt"),false);}
            }
            if(GetRank(TEXT("HighVoltage"))) ARogueVFXSystem::PlayPower(Mode,TEXT("HighVoltage"),Target,30.f);
        }
        if(Hit.Num()) FRogueAudio::Play(Mode,TEXT("Staff"));
    }
    while(Ready(TEXT("StaticField"),4.f,Dt))
        BeginMotionPower(TEXT("StaticField"),P,P+Mode->Hero->GetAimDirection()*600.f,210.f,GetPowerBaseDamage(TEXT("StaticField"),(14.f+12.f*GetRank(TEXT("StaticField")))/26.f)*S,.25f);
    while(Ready(TEXT("OlympianTempest"),6.f,Dt))
    {
        TArray<ARogueEnemy*> Hit;
        for(int I=0;I<8;++I)
        {
            auto* E=Mode->FindNearestEnemy(P,1100.f*GetPowerAreaMultiplier(TEXT("OlympianTempest"))*(1.f+GetPowerUpgradeValue(TEXT("OlympianTempest"),TEXT("Range"))),Hit);if(!E)break;Hit.Add(E);
            BeginMotionPower(TEXT("OlympianTempest"),P,E->GetActorLocation(),35.f,GetPowerBaseDamage(TEXT("OlympianTempest"))*S);
            MotionPowers.Last().Target=E;MotionPowers.Last().Duration=.08f+I*.12f;
        }
    }
    while(Ready(TEXT("BloodNova"),5.f,Dt)) BeginMotionPower(TEXT("BloodNova"),P,P,240.f,(18.f+18.f*V(TEXT("BloodNova")))*S,0.f,4.f*V(TEXT("BloodNova"))*S);
    while(Ready(TEXT("WarCry"),9.f,Dt)) { WarCryRemaining=4.f; Mode->Hero->RefreshStats(); Pulse(P,100.f,0.f,TEXT("WarCry")); }
    while(Ready(TEXT("FrostNova"),4.5f,Dt)) Pulse(P,260.f+30.f*V(TEXT("DeepFreeze")),(18.f+13.f*V(TEXT("FrostNova")))*S*.85f,TEXT("FrostNova"),.3f+.05f*V(TEXT("DeepFreeze")));
    while(Ready(TEXT("EternalWinter"),7.f,Dt)) BeginMotionPower(TEXT("EternalWinter"),P,P,260.f,GetPowerBaseDamage(TEXT("EternalWinter"))*S,.75f);
    while(Ready(TEXT("TidalWave"),4.f,Dt)) if(auto* E=Mode->FindNearestEnemy(P,950.f))
        BeginMotionPower(TEXT("TidalWave"),P,E->GetActorLocation(),170.f,GetPowerBaseDamage(TEXT("TidalWave"),(18.f+18.f*GetRank(TEXT("TidalWave")))/36.f)*S,.25f);
    while(Ready(TEXT("Undertow"),5.f,Dt))
    {
        Pulse(P,440.f,12.f*V(TEXT("Undertow"))*S*.85f,TEXT("Undertow"),.35f);
    }
    if(GetRank(TEXT("Seafoam"))&&Heal(RogueHealingBalance::Discrete(.1f*V(TEXT("Seafoam"))),TEXT("Seafoam"),20.f)) { ARogueVFXSystem::PlayPower(Mode,TEXT("Seafoam"),P,42.f,FVector::ForwardVector,Mode->Hero); FRogueAudio::Play(Mode,TEXT("Health")); }
    while(Ready(TEXT("Deluge"),8.f,Dt))
    {
        const auto* Target=Mode->FindNearestEnemy(P,850.f);
        BeginMotionPower(TEXT("Deluge"),P,Target?Target->GetActorLocation():P+Mode->Hero->GetAimDirection()*250.f,125.f,GetPowerBaseDamage(TEXT("Deluge"))*S,.6f);
        Heal(.3f,TEXT("Deluge"),12.f);
    }
    while(Ready(TEXT("SacredGround"),6.f,Dt))
    { BeginMotionPower(TEXT("SacredGround"),P,P,190.f,GetPowerBaseDamage(TEXT("SacredGround"),GetRank(TEXT("SacredGround")))*S);Heal(RogueHealingBalance::Discrete(.1f*V(TEXT("SacredGround")),.3f),TEXT("SacredGround"),12.f); }
    if(GetRank(TEXT("UnbrokenOath")) && Mode->Hero->Health<Mode->Hero->Stats.MaxHealth*(HasEvolution(TEXT("UnbrokenOath"),TEXT("EarlyOath"))?.45f:.35f) && Ready(TEXT("UnbrokenOath"),30.f,Dt))
        { Heal(.5f,TEXT("UnbrokenOath"),40.f); GuardRemaining=2.f; Pulse(P,350.f,80.f*S,TEXT("UnbrokenOath"),.4f); }
    while(Ready(TEXT("StolenTime"),6.f,Dt))
        BeginMotionPower(TEXT("StolenTime"),P,ARogueArena::ResolveMovement(P,P+Mode->Hero->GetAimDirection()*180.f,24.f,Mode),450.f,GetPowerBaseDamage(TEXT("StolenTime"))*S,.7f);
    EconomyTimer-=Dt;
    if(EconomyTimer<=0.f)
    {
        EconomyTimer=.8f; MaintainArmies();
    }
    if(GetRank(TEXT("SoulHarvest")))
    {
        float& SoulClock=Timers.FindOrAdd(TEXT("PassiveSoul"));
        const float SoulPeriod=10.f*GetPowerTempoMultiplier(TEXT("SoulHarvest"))/(1.f+.08f*V(TEXT("SoulHarvest")));
        while(SoulClock<=0.f){Souls=FMath::Min(Souls+1,RogueSoulHarvest::StoredSoulLimit);SoulClock+=SoulPeriod;}
        float& RecruitmentClock=Timers.FindOrAdd(TEXT("SoulHarvestRecruitment"));
        if(Souls>=RogueSoulHarvest::SoulsPerGroup&&RecruitmentClock<=0.f&&Mode->Summons&&Mode->Phase==ERoguePhase::Playing)
        {
            const FRogueSummonRequest R=RogueSoulHarvest::Request(this,Mode);
            if(Mode->Summons->SummonBurst(R,GetRank(TEXT("SoulHarvest")))>0)
            {
                Souls-=RogueSoulHarvest::SoulsPerGroup;
                // No catch-up queue after a hitch or a long idle period. The
                // stored reserve can fund another group after this full interval.
                RecruitmentClock=RogueSoulHarvest::GroupRecruitmentInterval;
            }
        }
    }
    TickMotionPowers(Dt);
    TickPan(Dt);
    TickMasteryPowers(Dt);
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
    const auto TriggerCount=[&](FName Id,double Threshold)
    {
        if(!GetRank(Id))return 0;
        double& Credit=TriggerCadenceCredit.FindOrAdd(Id,double(FMath::Max(0,Volley-1)%int32(Threshold)));
        Credit+=1./FMath::Max(double(UE_SMALL_NUMBER),double(GetPowerTempoMultiplier(Id)));
        const int32 Count=FMath::FloorToInt(Credit/Threshold);Credit-=Count*Threshold;
        return Count;
    };
    for(int32 Remaining=TriggerCount(TEXT("Riptide"),5.);Remaining>0&&Mode->Phase==ERoguePhase::Playing;--Remaining)
        BeginMotionPower(TEXT("Riptide"),P,P+Direction*600.f*(1.f+GetPowerUpgradeValue(TEXT("Riptide"),TEXT("Range"))),32.f,GetPowerBaseDamage(TEXT("Riptide"),GetRank(TEXT("Riptide")))*DamageScale(),.2f);
    for(int32 Remaining=TriggerCount(TEXT("DivineReprisal"),4.);Remaining>0&&Mode->Phase==ERoguePhase::Playing;--Remaining)
    if(!AscensionRuntime.Begin(this,TEXT("DivineReprisal"),P,P+Direction*450.f,
        24.f,GetPowerBaseDamage(TEXT("DivineReprisal"),GetRank(TEXT("DivineReprisal")))*DamageScale()))
    {
        const FVector Side(-Direction.Y,Direction.X,0.f);
        TArray<ARogueEnemy*> AimedTargets;
        for(int Sign:{-1,1}) if(auto* Shot=Mode->GetWorld()->SpawnActor<ARogueProjectile>(P+Side*Sign*45.f,FRotator::ZeroRotator))
        {
            FVector Aim=Direction;
            if(HasEvolution(TEXT("DivineReprisal"),TEXT("Crossfire")))
                if(auto* Target=Mode->FindNearestEnemy(P,700.f,AimedTargets)){AimedTargets.Add(Target);Aim=(Target->GetActorLocation()-Shot->GetActorLocation()).GetSafeNormal2D();}
            Shot->InitializeWeapon(Aim,GetPowerBaseDamage(TEXT("DivineReprisal"),GetRank(TEXT("DivineReprisal")))*DamageScale()*GetPowerDamageMultiplier(TEXT("DivineReprisal")),0,ERogueWeapon::Spear,1.f,450.f*GetPowerAreaMultiplier(TEXT("DivineReprisal")),0.f,false,true,NAME_None,FMath::Square(GetPowerAreaMultiplier(TEXT("DivineReprisal"))));
            FRogueProjectileOptions O;O.bPrimary=false;O.bAllowProcs=false;O.SpeedMultiplier=1.f+GetPowerUpgradeValue(TEXT("DivineReprisal"),TEXT("Speed"));
            if(HasEvolution(TEXT("DivineReprisal"),TEXT("Binding"))){O.StatusPayload.Effect=ERogueStatusEffect::Frost;O.StatusPayload.Magnitude=.25f;O.StatusPayload.Duration=2.f;}
            Shot->ConfigureOptions(O); Shot->SetSpellVisual(TEXT("DivineReprisal"),true);
            Shot->SetDamageSource(URogueRunReport::PowerSource(TEXT("DivineReprisal")));
            Shot->SetPowerLinger(.45f);
        }
    }
    for(int32 Remaining=TriggerCount(TEXT("WildHunt"),3.);Remaining>0&&Mode->Phase==ERoguePhase::Playing;--Remaining)
    {
        TArray<ARogueEnemy*> AimedTargets;
        for(int I=-2;I<=2;++I)
        {
            auto* A=Mode->GetWorld()->SpawnActor<ARogueProjectile>(P,FRotator::ZeroRotator);if(!A)continue;
            FVector Aim=Direction.RotateAngleAxis(I*14.f,FVector::UpVector);
            if(auto* Target=Mode->FindNearestEnemy(P,1200.f*GetPowerAreaMultiplier(TEXT("WildHunt")),AimedTargets))
            {AimedTargets.Add(Target);Aim=(Target->GetActorLocation()-P).GetSafeNormal2D();}
            A->InitializeWeapon(Aim,GetPowerBaseDamage(TEXT("WildHunt"))*DamageScale()*GetPowerDamageMultiplier(TEXT("WildHunt")),0,ERogueWeapon::Bow,1.f,1200.f*GetPowerAreaMultiplier(TEXT("WildHunt")));
            FRogueProjectileOptions O;O.bPrimary=false;O.bAllowProcs=false;O.ChainCount=2;O.ChainRetention=.75f;O.SpeedMultiplier=1.f+GetPowerUpgradeValue(TEXT("WildHunt"),TEXT("Speed"));
            if(HasEvolution(TEXT("WildHunt"),TEXT("BarbedFlight")))O.BleedDamagePerSecond=3.f*DamageScale()*GetPowerDamageMultiplier(TEXT("WildHunt"));
            if(HasEvolution(TEXT("WildHunt"),TEXT("ScatteringHunt"))){O.SplitCount=2;O.SplitDamageMultiplier=.35f;}
            A->ConfigureOptions(O); A->SetSpellVisual(TEXT("WildHunt"),true);
            A->SetDamageSource(URogueRunReport::PowerSource(TEXT("WildHunt")));
        }
    }
}
void URogueDivinity::OnPrimaryHit(ARogueEnemy* E,float Damage,bool bCritical)
{
    if(!Mode||!Mode->Hero||!IsValid(E)||bDispatching||Mode->Phase!=ERoguePhase::Playing)return;
    OnWeaponUpgradeHit(E,bCritical);
    if(Mode->Phase!=ERoguePhase::Playing)return;
    if(!E->bDead && bCritical && GetRank(TEXT("HuntersMark")))
    { E->ApplyHex(4.f,FMath::Min(.6f,.10f+.04f*GetValue(TEXT("HuntersMark")))); ARogueVFXSystem::PlayPower(Mode,TEXT("HuntersMark"),E->GetActorLocation()+FVector(0,0,48),23.f,FVector::ForwardVector,E); }
    if(GetRank(TEXT("Rend"))) ARogueVFXSystem::PlayPower(Mode,TEXT("Rend"),E->GetActorLocation(),22.f);
    if(GetRank(TEXT("Winterbite"))) ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Demeter,E->GetActorLocation(),45.f);
    if(GetRank(TEXT("ExecutionersDue")) && E->Health<E->MaxHealth*.35f) ARogueVFXSystem::PlayPower(Mode,TEXT("ExecutionersDue"),E->GetActorLocation(),25.f);
    if(bCritical && GetRank(TEXT("PredatorsFocus"))) ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Artemis,E->GetActorLocation(),55.f);
    if(bCritical && GetRank(TEXT("IonSparks")) && GetCooldownRemaining(TEXT("IonSparks"))<=0.f)
    {
        Timers.Add(TEXT("IonSparks"),.6f*GetPowerTempoMultiplier(TEXT("IonSparks"))); TArray<ARogueEnemy*> Excluded={E};
        auto* Other=Mode->FindNearestEnemy(E->GetActorLocation(),450.f*GetPowerAreaMultiplier(TEXT("IonSparks")),Excluded);
        if(!Other&&!E->bDead&&GetAscensionBranch(TEXT("IonSparks")))Other=E;
        if(Other)
        {
            const FVector Origin=E->GetActorLocation();const float SparkDamage=Damage*.25f*GetValue(TEXT("IonSparks"));
            BeginMotionPower(TEXT("IonSparks"),Origin,Other->GetActorLocation(),24.f,SparkDamage);
            MotionPowers.Last().Target=Other;MotionPowers.Last().SourceTarget=E;
            if(HasEvolution(TEXT("IonSparks"),TEXT("Fork")))
            {
                Excluded.Add(Other);if(auto* Next=Mode->FindNearestEnemy(Origin,450.f*GetPowerAreaMultiplier(TEXT("IonSparks")),Excluded))
                    MotionPowers.Last().NextTarget=Next;
            }
        }
    }
}
void URogueDivinity::OnHeroDodge(FVector Start,FVector End)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    if(GetRank(TEXT("Breakwater"))) { GuardRemaining=2.f; ARogueVFXSystem::PlayPower(Mode,TEXT("Breakwater"),End,48.f,FVector::ForwardVector,Mode->Hero); }
    if(GetRank(TEXT("Slipstream"))) {SlipstreamRemaining=RogueMovementBalance::SpeedBuffDuration;Mode->Hero->RefreshStats(); ARogueVFXSystem::PlayPower(Mode,TEXT("Slipstream"),End,65.f,(End-Start).GetSafeNormal2D());}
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
    if(EvolutionGuardRemaining>0.f)Reduction+=.15f;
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
    { Timers.Add(TEXT("Retaliation"),GetPowerTempoMultiplier(TEXT("Retaliation"))); BeginMotionPower(TEXT("Retaliation"),Mode->Hero->GetActorLocation(),Mode->Hero->GetActorLocation(),180.f,22.f*GetValue(TEXT("Retaliation"))*DamageScale()); }
}
void URogueDivinity::OnEnemyKilled(FVector P,bool Bleeding,bool Hexed,bool Summon)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    OnGroundEvolutionKilled(P);
    if(GetRank(TEXT("SoulHarvest"))&&++SoulKills>=6)
    {
        SoulKills=0;
        if(Souls<RogueSoulHarvest::StoredSoulLimit)
        {++Souls;ARogueVFXSystem::PlayPower(Mode,TEXT("SoulHarvest"),P,35.f);}
    }
    if(Bleeding && GetRank(TEXT("CrimsonFeast")) && GetCooldownRemaining(TEXT("CrimsonFeast"))<=0.f)
    { Timers.Add(TEXT("CrimsonFeast"),8.f); if(Mode->Hero->TryRestoreLife(RogueHealingBalance::Discrete(.1f*GetValue(TEXT("CrimsonFeast"))),TEXT("Power.CrimsonFeast"),8.f)) ARogueVFXSystem::PlayPower(Mode,TEXT("CrimsonFeast"),Mode->Hero->GetActorLocation(),35.f,FVector::ForwardVector,Mode->Hero); }
    if(bDispatching)return; // Damage procs do not recurse; owned kills still feed available soul storage and healing.
    if(Bleeding && GetRank(TEXT("WrathOfAres")) && GetCooldownRemaining(TEXT("WrathOfAres"))<=0.f)
    { Timers.Add(TEXT("WrathOfAres"),.3f*GetPowerTempoMultiplier(TEXT("WrathOfAres"))); Pulse(P,180.f,35.f*DamageScale(),TEXT("WrathOfAres")); }
    if(Summon && GetRank(TEXT("FuneralRites")) && GetCooldownRemaining(TEXT("FuneralRites"))<=0.f)
    { Timers.Add(TEXT("FuneralRites"),2.f*GetPowerTempoMultiplier(TEXT("FuneralRites"))); Pulse(P,160.f,14.f*GetValue(TEXT("FuneralRites"))*(1.f+Mode->Level*.015f),TEXT("FuneralRites"),0.f,0.f,true); }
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
