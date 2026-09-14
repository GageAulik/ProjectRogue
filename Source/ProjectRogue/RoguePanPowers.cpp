#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueVFX.h"
#include "RogueRunReport.h"
#include "RogueSpiritFlock.h"
#include "RogueRotation.h"
#include "Engine/World.h"

namespace
{
constexpr float VineDuration=.55f;
FName StoneVisualKey(int32 Index) { return FName(*FString::Printf(TEXT("PanStone%d"),Index)); }
}

ARogueSpiritFlock* URogueDivinity::GetSpiritFlock() const { return SpiritFlock.Get(); }

float URogueDivinity::GetPanRadiusMultiplier() const
{
    const float Area=Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f;
    return FMath::Clamp(Area,.25f,4.f)*(1.f+.15f*GetValue(TEXT("WildGrowth"))+(GetRank(TEXT("WildConcord"))?.15f:0.f));
}
float URogueDivinity::PanDamageMultiplier() const { return GetRank(TEXT("WildConcord"))?1.25f:1.f; }
float URogueDivinity::GetBirdSwarmRadius() const
{ return GetRank(TEXT("BirdSwarm"))?(120.f+35.f*GetValue(TEXT("BirdSwarm")))*GetPanRadiusMultiplier():0.f; }
float URogueDivinity::GetStoneWardRegenerationSeconds() const
{ return 5.f/((1.f+.10f*FMath::Max(0.f,GetValue(TEXT("StoneWard"))-1.f))*(1.f+.20f*GetValue(TEXT("LivingStone")))); }
int32 URogueDivinity::GetStoneWardCount() const
{ return GetRank(TEXT("StoneWard"))?FMath::Clamp(1+GetRank(TEXT("StoneWard"))+(GetRank(TEXT("WildConcord"))?1:0),0,5):0; }
int32 URogueDivinity::GetThornlashRayCount() const { return GetRank(TEXT("Thornlash"))?FMath::Clamp(2+GetRank(TEXT("Thornlash")),3,5):0; }
float URogueDivinity::GetThornlashReach() const { return GetRank(TEXT("Thornlash"))?(300.f+60.f*GetValue(TEXT("Thornlash")))*GetPanRadiusMultiplier():0.f; }
FRoguePanSnapshot URogueDivinity::GetPanSnapshot() const
{
    FRoguePanSnapshot Result; Result.BirdRadius=GetBirdSwarmRadius();
    Result.BirdTickRemaining=Result.BirdRadius>0?FMath::Max(0.f,1.f-BirdAccumulator):0.f;
    Result.StoneOrbitRadius=GetStoneWardCount()?(100.f+10.f*GetValue(TEXT("StoneWard")))*GetPanRadiusMultiplier():0.f;
    Result.BirdPulseCount=BirdPulseCount;Result.ThornCastCount=ThornCastCount;Result.StoneImpactCount=StoneImpactCount;
    Result.ActiveVineCasts=VineCasts.Num();
    for(const FOrbitStone& Stone:OrbitStones)
    {
        FRoguePanStoneSnapshot& S=Result.Stones.AddDefaulted_GetRef();S.Position=Stone.Position;
        S.bReady=Stone.RechargeRemaining<=0.f;S.RechargeRemaining=Stone.RechargeRemaining;
    }
    return Result;
}
void URogueDivinity::ResetPan()
{
    if(SpiritFlock.IsValid())SpiritFlock->Destroy();
    SpiritFlock.Reset();
    VineCasts.Reset();OrbitStones.Reset();PanTime=BirdAccumulator=0.f;
    BirdPulseCount=ThornCastCount=StoneImpactCount=0;
}
void URogueDivinity::ApplyWorldOffset(const FVector& Offset)
{
    for(FVineCast& Cast:VineCasts) Cast.Origin+=Offset;
    for(FOrbitStone& Stone:OrbitStones) Stone.Position+=Offset;
}

void URogueDivinity::TickPan(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Mode->Hero->Health<=0.f) return;
    Dt=FMath::Max(0.f,Dt);
    const FVector Center=Mode->Hero->GetActorLocation();
    const float Scale=GetPanRadiusMultiplier(),Power=DamageScale()*PanDamageMultiplier();
    const auto Targets=Mode->Enemies;
    if(Ready(TEXT("Thornlash"),4.f,Dt)&&VineCasts.Num()<3)
    {
        FVineCast& Cast=VineCasts.AddDefaulted_GetRef();Cast.Origin=Center;
        Cast.Direction=Mode->Hero->GetAimDirection().GetSafeNormal2D();
        if(!Mode->Hero->IsManualAimEnabled())
            if(ARogueEnemy* Target=Mode->Hero->FindVisibleEnemy()) Cast.Direction=(Target->GetActorLocation()-Center).GetSafeNormal2D();
        if(Cast.Direction.IsNearlyZero()) Cast.Direction=FVector::ForwardVector;
        Cast.Reach=GetThornlashReach();Cast.Radius=24.f*Scale;Cast.RayCount=GetThornlashRayCount();
        Cast.Damage=(16.f+14.f*GetValue(TEXT("Thornlash")))*Power;
        Cast.Slow=FMath::Min(.65f,.25f+.05f*GetValue(TEXT("Thornlash")));
        for(int32 Ray=0;Ray<Cast.RayCount;++Ray)
        {
            const FVector Direction=Cast.Direction.RotateAngleAxis((Ray-(Cast.RayCount-1)*.5f)*22.f,FVector::UpVector);
            const float Reach=ARogueHero::GetClearMeleeReach(Mode,Center,Direction,Cast.Reach,Cast.Radius);
            ARogueVFXSystem::ThornVine(Mode,Center,Center+Direction*Reach,Cast.Radius*2.f,VineDuration);
        }
        ++ThornCastCount;
    }
    for(int32 I=VineCasts.Num()-1;I>=0;--I)
    {
        FVineCast& Cast=VineCasts[I];Cast.Elapsed+=Dt;
        const float GrowingReach=Cast.Reach*FMath::Clamp(Cast.Elapsed/.25f,0.f,1.f);
        TGuardValue<bool> Guard(bDispatching,true);
        for(ARogueEnemy* Enemy:Targets)
        {
            if(!IsValid(Enemy)||Enemy->bDead||Cast.Hit.Contains(Enemy)) continue;
            bool bInVine=false;
            for(int32 Ray=0;Ray<Cast.RayCount&&!bInVine;++Ray)
                bInVine=ARogueHero::MeleeHitsTarget(Cast.Origin,Cast.Direction.RotateAngleAxis((Ray-(Cast.RayCount-1)*.5f)*22.f,FVector::UpVector),GrowingReach,Cast.Radius,Enemy->GetActorLocation(),Enemy->CollisionRadius);
            if(!bInVine||!ARogueHero::HasClearMeleePath(Mode,Cast.Origin,Enemy->GetActorLocation(),3.f)) continue;
            Cast.Hit.Add(Enemy);
            const bool bBoss=ARogueEnemy::IsMajorBossKind(Enemy->Kind),bElite=ARogueEnemy::IsEliteKind(Enemy->Kind);
            Enemy->ApplySlow(Cast.Slow*(bBoss?.35f:bElite?.6f:1.f),bBoss?.6f:bElite?1.2f:2.f);
            Enemy->TakeHit(Cast.Damage,false,0.f,false,URogueRunReport::PowerSource(TEXT("Thornlash")));
            if(Mode->Phase!=ERoguePhase::Playing) return;
        }
        if(Cast.Elapsed>=VineDuration) VineCasts.RemoveAt(I);
    }
    const float BirdRadius=GetBirdSwarmRadius();
    // The approved flock reads the same radius and pulse clock but cannot hit
    // enemies. The isolated study owns its own flock; production owns one here.
    if(BirdRadius>0.f&&!Mode->bArtPreview&&!SpiritFlock.IsValid())
    {
        SpiritFlock=Mode->GetWorld()->SpawnActor<ARogueSpiritFlock>();
        if(SpiritFlock.IsValid())
        {
            SpiritFlock->Initialize(Mode->Hero);
            SpiritFlock->AddTickPrerequisiteActor(Mode);
            SpiritFlock->AddTickPrerequisiteActor(Mode->Hero);
        }
    }
    if(BirdRadius<=0.f&&SpiritFlock.IsValid())
    {SpiritFlock->Destroy();SpiritFlock.Reset();}
    ARogueVFXSystem::SetPanPersistent(Mode,TEXT("PanBirdSwarm"),2,Center,FVector2D(1),false);
    if(BirdRadius>0.f)
    {
        BirdAccumulator+=Dt;
        // Fixed game-time ticks, not one hit per bird/frame. The live hostile cap
        // bounds the scan; a hitch cannot bank an unbounded damage burst.
        for(int32 Step=0;Step<4&&BirdAccumulator>=1.f;++Step)
        {
            BirdAccumulator-=1.f;++BirdPulseCount;
            TGuardValue<bool> Guard(bDispatching,true);TSet<TWeakObjectPtr<ARogueEnemy>> Hit;
            for(ARogueEnemy* Enemy:Targets)
            {
                if(!IsValid(Enemy)||Enemy->bDead||Hit.Contains(Enemy)||
                    FVector::DistSquared2D(Center,Enemy->GetActorLocation())>FMath::Square(BirdRadius+Enemy->CollisionRadius)) continue;
                Hit.Add(Enemy);
                Enemy->TakeHit((4.f+4.f*GetValue(TEXT("BirdSwarm")))*Power,false,0.f,false,URogueRunReport::PowerSource(TEXT("BirdSwarm")));
                if(Mode->Phase!=ERoguePhase::Playing) return;
            }
        }
        BirdAccumulator=FMath::Min(BirdAccumulator,1.f);
    }
    else BirdAccumulator=0.f;

    const int32 Count=GetStoneWardCount(),OldCount=OrbitStones.Num();
    const float OrbitRadius=(100.f+10.f*GetValue(TEXT("StoneWard")))*Scale,HitRadius=(18.f+2.f*GetValue(TEXT("StoneWard")))*FMath::Sqrt(Scale);
    const float OldTime=PanTime;PanTime=FMath::Fmod(PanTime+Dt,480.f);
    OrbitStones.SetNum(Count);
    for(int32 I=Count;I<5;++I) ARogueVFXSystem::SetPanPersistent(Mode,StoneVisualKey(I),3,Center,FVector2D(40),false,0);
    for(int32 I=0;I<Count;++I)
    {
        FOrbitStone& Stone=OrbitStones[I];
        const auto PositionAt=[&](float Time){return Center+FVector(OrbitRadius,0,0).RotateAngleAxis(RogueRotation::CounterClockwise(Time*75.f)+I*360.f/Count,FVector::UpVector);};
        if(I>=OldCount) Stone.Position=PositionAt(OldTime);
        const bool bWasReady=Stone.RechargeRemaining<=0.f;
        const float RecoveryDuration=GetStoneWardRegenerationSeconds();
        if(!bWasReady) Stone.RechargeRemaining*=RecoveryDuration/FMath::Max(.01f,Stone.RechargeDuration);
        Stone.RechargeDuration=RecoveryDuration;
        Stone.RechargeRemaining=FMath::Max(0.f,Stone.RechargeRemaining-Dt);
        if(bWasReady)
        {
            FVector From=Stone.Position;
            // Sweep the actual orbit in small arcs so fast ticks cannot tunnel.
            const int32 Steps=FMath::Clamp(FMath::CeilToInt(Dt*75.f/10.f),1,12);
            for(int32 Step=1;Step<=Steps&&Stone.RechargeRemaining<=0.f;++Step)
            {
                const FVector To=PositionAt(OldTime+Dt*Step/Steps);
                ARogueEnemy* First=nullptr;float FirstFraction=2.f;
                for(ARogueEnemy* Enemy:Targets)
                {
                    float Fraction;
                    if(!IsValid(Enemy)||Enemy->bDead||!ARogueProjectile::SegmentHitsCircle(From,To,Enemy->GetActorLocation(),HitRadius+Enemy->CollisionRadius,Fraction)) continue;
                    if(Fraction<FirstFraction&&ARogueHero::HasClearMeleePath(Mode,Center,Enemy->GetActorLocation(),3.f)) {First=Enemy;FirstFraction=Fraction;}
                }
                if(First)
                {
                    const FVector Impact=FMath::Lerp(From,To,FirstFraction);
                    Stone.RechargeRemaining=Stone.RechargeDuration;++StoneImpactCount;
                    TGuardValue<bool> Guard(bDispatching,true);
                    First->TakeHit((12.f+10.f*GetValue(TEXT("StoneWard")))*Power,false,0.f,false,URogueRunReport::PowerSource(TEXT("StoneWard")));
                    ARogueVFXSystem::StoneShatter(Mode,Impact,HitRadius*2.8f);
                    if(Mode->Phase!=ERoguePhase::Playing) return;
                }
                From=To;
            }
        }
        Stone.Position=PositionAt(PanTime);
        const bool bReady=Stone.RechargeRemaining<=0.f;
        const float Reformed=1.f-FMath::Clamp(Stone.RechargeRemaining/GetStoneWardRegenerationSeconds(),0.f,1.f);
        ARogueVFXSystem::SetPanPersistent(Mode,StoneVisualKey(I),3,Stone.Position,FVector2D(HitRadius*2.4f)*(bReady?1.f:.6f+.4f*Reformed),true,
            bReady?0:FMath::Clamp(4+FMath::FloorToInt(Reformed*3.f),4,7),bReady?.95f:.22f+.38f*Reformed);
    }
}
