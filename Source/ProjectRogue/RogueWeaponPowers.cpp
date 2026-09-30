#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueCombatTypes.h"
#include "RogueDamage.h"
#include "RogueRunReport.h"
#include "RogueVFX.h"
#include "RogueMasteryMotion.h"

void URogueDivinity::ApplyWeaponUpgrades(FRogueStats& S) const
{
    if(!Mode||!Mode->Hero)return;
    switch(Mode->Hero->GetActiveWeapon())
    {
    case ERogueWeapon::Bow:
        S.BasicAttackDamageMultiplier*=1.f+.30f*GetValue(TEXT("Bow.DrawStrength"));
        S.PrimaryAttackRangeMultiplier+=.08f*GetValue(TEXT("Bow.Fletching"));
        S.Pierce+=GetRank(TEXT("Bow.Broadheads"));
        if(GetRank(TEXT("Bow.TwinShot"))>0)
        {S.bBasicAttackEcho=true;S.EchoDamageBonus+=.06f*GetRank(TEXT("Bow.TwinShot"));S.ProjectileCount=1;}
        break;
    case ERogueWeapon::Spear:
        S.BasicAttackDamageMultiplier*=1.f+.30f*GetValue(TEXT("Spear.TemperedPoint"));
        S.PrimaryAttackRangeMultiplier+=.10f*GetValue(TEXT("Spear.LongHaft"));
        S.AttackInterval/=1.f+.03f*GetValue(TEXT("Spear.Flurry"));
        break;
    case ERogueWeapon::Staff:
        S.BasicAttackDamageMultiplier*=1.f+.30f*GetValue(TEXT("Staff.RunicFocus"));
        S.AttackInterval/=1.f+.03f*GetValue(TEXT("Staff.SwiftIncantation"));
        S.PrimaryAttackRangeMultiplier+=.08f*GetValue(TEXT("Staff.ArcaneReach"));
        S.ChainCount=FMath::Min(8,S.ChainCount+GetRank(TEXT("Staff.ArcaneReach")));
        break;
    case ERogueWeapon::Sword:
        S.BasicAttackDamageMultiplier*=1.f+.20f*GetValue(TEXT("Sword.HonedEdge"));
        S.PrimaryAttackRangeMultiplier+=.10f*GetValue(TEXT("Sword.WideArc"));
        S.AttackInterval/=1.f+.10f*GetValue(TEXT("Sword.MeasuredCuts"));
        break;
    }
}
float URogueDivinity::GetMoonlitRenewalRegeneration(int32 Rank,ERogueRarity Rarity)
{
    return FMath::Max(0,Rank)*.1f*(1+FMath::Clamp(int32(Rarity),0,4));
}
void URogueDivinity::ConfigureWeaponUpgradeProjectile(FRogueProjectileOptions& Options) const
{
    if(Mode&&Mode->Hero&&Mode->Hero->GetActiveWeapon()==ERogueWeapon::Bow)
        Options.SpeedMultiplier*=1.f+.15f*GetValue(TEXT("Bow.Fletching"));
}
void URogueDivinity::OnWeaponUpgradeHit(ARogueEnemy* Enemy,bool bCritical)
{
    if(!Mode||!Mode->Hero||!IsValid(Enemy))return;
    const FVector Location=Enemy->GetActorLocation();
    TGuardValue<bool> Guard(bDispatching,true);
    if(Mode->Hero->GetActiveWeapon()==ERogueWeapon::Staff&&GetRank(TEXT("Staff.Resonance"))>0)
    {
        // A shared short lock prevents a piercing/chain volley from recursively
        // multiplying its own burst count, while retaining every direct bolt hit.
        if(GetCooldownRemaining(TEXT("Staff.Resonance"))<=0.f)
        {
            Timers.Add(TEXT("Staff.Resonance"),.2f);
            const float Radius=(65.f+20.f*GetValue(TEXT("Staff.Resonance")))*Mode->Hero->Stats.AreaMultiplier;
            FRogueProjectileOptions PrimaryOptions;ConfigurePrimaryProjectile(PrimaryOptions);
            const float WeaponDamage=Mode->Hero->GetCombatStats().Damage*FMath::Clamp(PrimaryOptions.DamageMultiplier,.1f,5.f);
            const auto Targets=Mode->Enemies;
            for(ARogueEnemy* Target:Targets)
            {
                if(!IsValid(Target)||Target==Enemy||Target->bDead||FVector::DistSquared2D(Location,Target->GetActorLocation())>FMath::Square(Radius+Target->CollisionRadius)||!ARogueHero::HasClearMeleePath(Mode,Location,Target->GetActorLocation()))continue;
                FRogueDamageHit Hit;Hit.Amount=WeaponDamage*.25f*GetValue(TEXT("Staff.Resonance"));
                Hit.SourceId=GetWeaponPowerId(ERogueWeapon::Staff);Hit.Type=ERogueDamageType::Magic;Hit.Delivery=ERogueDamageDelivery::Weapon|ERogueDamageDelivery::Area;
                Target->TakeTypedHitFrom(Location,Hit);
                if(Mode->Phase!=ERoguePhase::Playing)return;
            }
            ARogueVFXSystem::PlayPower(Mode,TEXT("Staff.Resonance"),Location,Radius);
        }
    }
    if(bCritical&&!Enemy->bDead&&GetRank(TEXT("SearingBrand"))>0&&GetCooldownRemaining(TEXT("SearingBrand"))<=0.f&&BankedFireStrikes.Num()<16)
    {
        const FName Id=TEXT("SearingBrand");Timers.Add(Id,2.f*GetPowerTempoMultiplier(Id));
        auto& Strike=BankedFireStrikes.AddDefaulted_GetRef();Strike.Target=Enemy;
        Strike.Origin=Strike.Position=Mode->Hero->GetActorLocation();Strike.TargetPosition=Location;
        Strike.Duration=FMath::Clamp(FVector::Dist2D(Strike.Origin,Location)/720.f,.12f,.65f);
        Strike.Damage=GetPowerBaseDamage(Id,(12.f+14.f*GetRank(Id))/26.f)*DamageScale()*GetPowerDamageMultiplier(Id)*RogueMasteryMotion::HeatDamageMultiplier(SearingReadyHeat);
        Strike.BurningDPS=(3.f+2.f*GetValue(Id))*DamageScale()*GetPowerDamageMultiplier(Id);
        Strike.BurnDuration=HasEvolution(Id,TEXT("LingeringBrand"))?5.f:3.f;
        Strike.bFlashover=HasEvolution(Id,TEXT("Flashover"))&&Enemy->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f;
        Strike.VisualKey=FName(*FString::Printf(TEXT("BankedFire%u"),++GroundVisualSequence));
        SearingReadyHeat=0.f;
        ARogueVFXSystem::SetMasteryPersistent(Mode,TEXT("SearingReady"),TEXT("SearingReady"),Strike.Origin,20.f,FVector::ForwardVector,false);
        ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Ares,Strike.Origin,42.f);
    }
}

void URogueDivinity::TickBankedFire(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    Dt=FMath::Max(0.f,Dt);
    const FName Id=TEXT("SearingBrand");
    const bool Ready=GetRank(Id)>0&&GetCooldownRemaining(Id)<=0.f;
    SearingReadyHeat=Ready?RogueMasteryMotion::AdvanceHeat(SearingReadyHeat,Dt,GetPowerUpgradeValue(Id,TEXT("HeatGrowth"))):0.f;
    ARogueVFXSystem::SetMasteryPersistent(Mode,TEXT("SearingReady"),TEXT("SearingReady"),Mode->Hero->GetActorLocation(),18.f+16.f*SearingReadyHeat,FVector::ForwardVector,Ready,.2f);
    for(int32 Index=BankedFireStrikes.Num()-1;Index>=0;--Index)
    {
        auto& Strike=BankedFireStrikes[Index];
        if(Strike.Age==0.f&&AscensionRuntime.Begin(this,Id,Strike.Origin,Strike.TargetPosition,Strike.Radius,Strike.Damage,0.f,0.f,false,Strike.Target.Get(),true))
        {BankedFireStrikes.RemoveAt(Index);continue;}
        Strike.Age+=Dt;
        const FVector Next=FMath::Lerp(Strike.Origin,Strike.TargetPosition,FMath::Clamp(Strike.Age/Strike.Duration,0.f,1.f));
        const FVector Direction=(Strike.TargetPosition-Strike.Origin).GetSafeNormal2D();
        const bool Blocked=!ARogueHero::HasClearMeleePath(Mode,Strike.Position,Next,8.f);
        const bool TargetLost=!Strike.Target.IsValid()||Strike.Target->bDead;
        if(!Blocked)Strike.Position=Next;
        ARogueVFXSystem::SetMasteryPersistent(Mode,Strike.VisualKey,TEXT("SearingStrike"),Strike.Position,28.f,Direction,!Blocked&&!TargetLost,Strike.Age/Strike.Duration);
        if(Blocked||TargetLost||Strike.Age>=Strike.Duration)
        {
            const FBankedFireStrike Released=Strike;
            ARogueVFXSystem::SetMasteryPersistent(Mode,Released.VisualKey,TEXT("SearingStrike"),Released.Position,28.f,Direction,false);
            // Retire before callbacks. A kill may open a level-up menu or reset
            // the run; resuming must never replay an already delivered strike.
            BankedFireStrikes.RemoveAt(Index);
            // The released lane is immutable. A dodging target can evade the
            // impact; a dead/deleted target never transfers it to another enemy.
            auto* Target=Released.Target.Get();
            if(!Blocked&&!TargetLost&&FVector::DistSquared2D(Released.TargetPosition,Target->GetActorLocation())<=FMath::Square(Released.Radius+Target->CollisionRadius)&&ARogueHero::HasClearMeleePath(Mode,Released.TargetPosition,Target->GetActorLocation(),8.f))
            {
                const FVector Impact=Released.TargetPosition;const float BurstDamage=Released.Damage*.35f;
                FRogueDamageHit Hit;Hit.SourceId=URogueRunReport::PowerSource(Id);Hit.Type=ERogueDamageType::Fire;Hit.Delivery=ERogueDamageDelivery::Projectile;
                Hit.Amount=Released.Damage;Hit.Status.Effect=ERogueStatusEffect::Burning;Hit.Status.DPS=Released.BurningDPS;Hit.Status.Duration=Released.BurnDuration;
                TGuardValue<bool> Guard(bDispatching,true);Target->TakeTypedHitFrom(Released.Origin,Hit);
                if(Mode->Phase!=ERoguePhase::Playing)return;
                if(Released.bFlashover)
                {
                    const float Radius=90.f*Mode->Hero->Stats.AreaMultiplier*GetPowerAreaMultiplier(Id);
                    TSet<TWeakObjectPtr<ARogueEnemy>> Seen;const auto Targets=Mode->Enemies;
                    for(ARogueEnemy* Other:Targets)
                    {
                        if(!IsValid(Other)||Other->bDead||Seen.Contains(Other)||FVector::DistSquared2D(Impact,Other->GetActorLocation())>FMath::Square(Radius+Other->CollisionRadius)||!ARogueHero::HasClearMeleePath(Mode,Impact,Other->GetActorLocation()))continue;
                        Seen.Add(Other);FRogueDamageHit Burst;Burst.SourceId=Hit.SourceId;Burst.Type=ERogueDamageType::Fire;Burst.Delivery=ERogueDamageDelivery::Area;
                        Burst.Amount=BurstDamage;Burst.bAllowEcho=false;Burst.bAllowStatus=false;
                        Other->TakeTypedHitFrom(Impact,Burst);
                        if(Mode->Phase!=ERoguePhase::Playing)return;
                    }
                    ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Ares,Impact,Radius*2.f);
                }
                else ARogueVFXSystem::Impact(Mode,ERogueVFXSchool::Ares,Impact,65.f);
            }
        }
    }
}
