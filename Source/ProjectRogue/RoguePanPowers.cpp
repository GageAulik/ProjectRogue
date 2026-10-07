#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueVFX.h"
#include "RogueRunReport.h"
#include "RogueSpiritFlock.h"
#include "RogueAscensionArt.h"
#include "RogueAscensionDamage.h"
#include "Engine/World.h"

namespace
{
FName StoneVisualKey(int32 Index) { return FName(*FString::Printf(TEXT("PanStone%d"),Index)); }
FName VineVisualKey(int32 Cast,int32 Index) { return FName(*FString::Printf(TEXT("PanVine%d_%d"),Cast,Index)); }
}

ARogueSpiritFlock* URogueDivinity::GetSpiritFlock() const { return SpiritFlock.Get(); }

float URogueDivinity::GetPanRadiusMultiplier() const
{
    const float Area=Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f;
    return FMath::Clamp(Area,.25f,4.f)*(1.f+.15f*GetValue(TEXT("WildGrowth"))+(GetRank(TEXT("WildConcord"))?.15f:0.f));
}
float URogueDivinity::PanDamageMultiplier() const { return GetRank(TEXT("WildConcord"))?1.25f:1.f; }
float URogueDivinity::GetBirdSwarmRadius() const
{ return GetRank(TEXT("BirdSwarm"))?(120.f+35.f*GetValue(TEXT("BirdSwarm")))*GetPanRadiusMultiplier()*GetPowerAreaMultiplier(TEXT("BirdSwarm")):0.f; }
float URogueDivinity::GetStoneWardOrbitSpeed() const
{ return 112.5f*(1.f+.20f*GetValue(TEXT("LivingStone")))*(1.f+GetPowerUpgradeValue(TEXT("StoneWard"),TEXT("Speed")))/FMath::Max(UE_SMALL_NUMBER,GetPowerTempoMultiplier(TEXT("StoneWard"))); }
void URogueDivinity::ResetStoneContactHistoryForEnemy(ARogueEnemy* Enemy)
{
    if(!Enemy)return;
    // Pursuit relocation is a discontinuity, not travel across the intervening
    // arena. Ordinary movement and whole-world rebasing preserve their history.
    StonePreviousTargets.Remove(Enemy);
    for(FOrbitStone& Stone:OrbitStones)Stone.Contacts.Remove(Enemy);
}
int32 URogueDivinity::GetStoneWardCount() const
{ return GetRank(TEXT("StoneWard"))?FMath::Clamp(2*GetRank(TEXT("StoneWard"))+(GetRank(TEXT("WildConcord"))?1:0),0,7):0; }
int32 URogueDivinity::GetThornlashRayCount() const { return GetRank(TEXT("Thornlash"))?FMath::Clamp(2+GetRank(TEXT("Thornlash")),3,5):0; }
float URogueDivinity::GetThornlashReach() const { return GetRank(TEXT("Thornlash"))?(300.f+60.f*GetValue(TEXT("Thornlash")))*GetPanRadiusMultiplier()*GetPowerAreaMultiplier(TEXT("Thornlash")):0.f; }
FRoguePanSnapshot URogueDivinity::GetPanSnapshot() const
{
    FRoguePanSnapshot Result; Result.BirdRadius=GetBirdSwarmRadius();
    Result.BirdTickRemaining=Result.BirdRadius>0?FMath::Max(0.f,GetPowerCadenceSeconds(TEXT("BirdSwarm"))-BirdAccumulator):0.f;
    Result.StoneOrbitRadius=GetStoneWardCount()?(100.f+10.f*GetValue(TEXT("StoneWard")))*GetPanRadiusMultiplier()*GetPowerAreaMultiplier(TEXT("StoneWard")):0.f;
    Result.StoneOrbitDegreesPerSecond=GetStoneWardCount()?GetStoneWardOrbitSpeed():0.f;
    Result.BirdPulseCount=BirdPulseCount;Result.ThornCastCount=ThornCastCount;Result.StoneImpactCount=StoneImpactCount;
    Result.ActiveVineCasts=VineCasts.Num();
    for(const FOrbitStone& Stone:OrbitStones)
    {
        FRoguePanStoneSnapshot& S=Result.Stones.AddDefaulted_GetRef();S.Position=Stone.Position;
        S.bReady=true;S.RechargeRemaining=0.f;
        S.ActiveContacts=Stone.Contacts.Num();
    }
    for(const FVineCast& Cast:VineCasts)for(const FTargetVine& Vine:Cast.Vines)if(!Vine.bFinished)
    {auto& V=Result.Vines.AddDefaulted_GetRef();V.Start=Vine.Start;V.End=Vine.End;V.Target=Vine.TargetPosition;V.Progress=Vine.Progress;V.bBranch=Vine.bBranch;}
    return Result;
}
void URogueDivinity::ResetPan()
{
    if(SpiritFlock.IsValid())SpiritFlock->Destroy();
    SpiritFlock.Reset();
    for(const FVineCast& Cast:VineCasts)for(const FTargetVine& Vine:Cast.Vines)
        ARogueVFXSystem::SetThornVine(Mode,Vine.VisualKey,nullptr,nullptr,1,0,0,false);
    for(int32 I=0;I<7;++I)ARogueVFXSystem::SetAscensionPersistent(Mode,FName(*FString::Printf(TEXT("PanMonolith%d"),I)),RogueAscensionArt::EForm::Monolith,FVector::ZeroVector,FVector2D(1),FVector::ForwardVector,false,0.f);
    VineCasts.Reset();OrbitStones.Reset();StonePreviousTargets.Reset();StoneOrbitAngle=BirdAccumulator=0.f;StonePreviousCenter=FVector::ZeroVector;
    BirdPulseCount=ThornCastCount=StoneImpactCount=0;
}
void URogueDivinity::ApplyWorldOffset(const FVector& Offset)
{
    AscensionRuntime.ApplyWorldOffset(Offset);
    for(FVineCast& Cast:VineCasts)for(FTargetVine& Vine:Cast.Vines)
    {Vine.Start+=Offset;Vine.End+=Offset;Vine.TargetPosition+=Offset;}
    for(FOrbitStone& Stone:OrbitStones) Stone.Position+=Offset;
    for(auto& Target:StonePreviousTargets)Target.Value+=Offset;
    StonePreviousCenter+=Offset;
    for(FGroundPower& Ground:GroundPowers){Ground.Origin+=Offset;Ground.ReleaseOrigin+=Offset;}
    for(FBankedFireStrike& Strike:BankedFireStrikes){Strike.Origin+=Offset;Strike.Position+=Offset;Strike.TargetPosition+=Offset;}
    for(FMotionPower& Power:MotionPowers){Power.Origin+=Offset;Power.Position+=Offset;Power.End+=Offset;}
    for(FCinderPatch& Patch:CinderPatches)Patch.Origin+=Offset;
    for(auto& Event:EvolutionEvents)Event.Origin+=Offset;
    CinderLastPosition+=Offset;
}

void URogueDivinity::TickPan(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Mode->Hero->Health<=0.f) return;
    Dt=FMath::Max(0.f,Dt);
    const FVector Center=Mode->Hero->GetActorLocation();
    const float Scale=GetPanRadiusMultiplier(),Power=DamageScale()*PanDamageMultiplier();
    const auto Targets=Mode->Enemies;
    while(Ready(TEXT("Thornlash"),4.f,Dt))
    {
        TArray<ARogueEnemy*> Candidates;
        const float Reach=GetThornlashReach();
        for(ARogueEnemy* Enemy:Targets)
            if(IsValid(Enemy)&&!Enemy->bDead&&FVector::DistSquared2D(Center,Enemy->GetActorLocation())<=FMath::Square(Reach+Enemy->CollisionRadius)&&
                ARogueHero::HasClearMeleePath(Mode,Center,Enemy->GetActorLocation(),3.f))Candidates.AddUnique(Enemy);
        Candidates.StableSort([&](const ARogueEnemy& A,const ARogueEnemy& B)
        {return FVector::DistSquared2D(Center,A.GetActorLocation())<FVector::DistSquared2D(Center,B.GetActorLocation());});
        if(!Candidates.IsEmpty()&&!AscensionRuntime.Begin(this,TEXT("Thornlash"),Center,Candidates[0]->GetActorLocation(),Reach,
            (16.f+14.f*GetValue(TEXT("Thornlash")))*Power*GetPowerDamageMultiplier(TEXT("Thornlash")),0.f,0.f,false,Candidates[0],true))
        {
            FVineCast& Cast=VineCasts.AddDefaulted_GetRef();Cast.Reach=Reach;Cast.Radius=24.f*Scale;
            Cast.Damage=(16.f+14.f*GetValue(TEXT("Thornlash")))*Power*GetPowerDamageMultiplier(TEXT("Thornlash"));
            Cast.Slow=FMath::Min(.65f,.25f+.05f*GetValue(TEXT("Thornlash")));Cast.Serial=++ThornCastCount;
            // Reserve every full-strength endpoint before any branch can select a target.
            const int32 RayCount=FMath::Min(GetThornlashRayCount(),Candidates.Num());Cast.Vines.Reserve(RayCount*3);
            for(int32 Ray=0;Ray<RayCount;++Ray)
            {
                FTargetVine& Vine=Cast.Vines.AddDefaulted_GetRef();Vine.Source=Mode->Hero.Get();Vine.Target=Candidates[Ray];
                Vine.Start=Vine.End=Center;Vine.TargetPosition=Candidates[Ray]->GetActorLocation();
                Vine.GrowthDuration/=1.f+GetPowerUpgradeValue(TEXT("Thornlash"),TEXT("Speed"));
                Vine.VisualKey=VineVisualKey(Cast.Serial,Ray);Cast.Reserved.Add(Candidates[Ray]);
            }
        }
    }
    for(int32 I=VineCasts.Num()-1;I>=0;--I)
    {
        FVineCast& Cast=VineCasts[I];Cast.Elapsed+=Dt;
        TGuardValue<bool> Guard(bDispatching,true);
        // Branches appended during an arrival consume only time after that arrival.
        for(int32 V=0;V<Cast.Vines.Num();++V)
        {
            FTargetVine& Vine=Cast.Vines[V];if(Vine.bFinished)continue;
            const float Age=FMath::Max(0.f,Cast.Elapsed-Vine.StartTime);
            ARogueEnemy* Target=Vine.Target.Get();AActor* Source=Vine.Source.Get();
            const bool Valid=IsValid(Source)&&!Source->IsActorBeingDestroyed()&&IsValid(Target)&&!Target->IsActorBeingDestroyed()&&
                (!Target->bDead||Cast.Hit.Contains(Target));
            if(!Valid)
            {Vine.bFinished=true;ARogueVFXSystem::SetThornVine(Mode,Vine.VisualKey,nullptr,nullptr,1,0,0,false);continue;}
            Vine.Start=Source->GetActorLocation();Vine.TargetPosition=Target->GetActorLocation();
            const float Reach=Vine.bBranch?100.f:Cast.Reach;
            if(FVector::DistSquared2D(Vine.Start,Vine.TargetPosition)>FMath::Square(Reach+Target->CollisionRadius)||
                !ARogueHero::HasClearMeleePath(Mode,Vine.Start,Vine.TargetPosition,3.f))
            {Vine.bFinished=true;ARogueVFXSystem::SetThornVine(Mode,Vine.VisualKey,nullptr,nullptr,1,0,0,false);continue;}
            Vine.Progress=FMath::Clamp(Age/Vine.GrowthDuration,0.f,1.f);Vine.End=FMath::Lerp(Vine.Start,Vine.TargetPosition,Vine.Progress);
            const float Width=Cast.Radius*(Vine.bBranch?.5f:1.f);
            for(ARogueEnemy* Enemy:Targets)
            {
                if(!IsValid(Enemy)||Enemy->bDead||Cast.Hit.Contains(Enemy))continue;
                float Fraction=0.f;
                if(!ARogueProjectile::SegmentHitsCircle(Vine.Start,Vine.End,Enemy->GetActorLocation(),Width+Enemy->CollisionRadius,Fraction)||
                    !ARogueHero::HasClearMeleePath(Mode,Vine.Start,Enemy->GetActorLocation(),3.f))continue;
                if(Vine.bBranch)
                {
                    // A weak crossing cannot replace any pending primary endpoint or
                    // enemy on a full-strength vine's current complete path.
                    bool PendingPrimary=false;
                    for(const FTargetVine& Primary:Cast.Vines)
                    {
                        if(Primary.bBranch||Primary.bFinished||!Primary.Source.IsValid()||!Primary.Target.IsValid())continue;
                        float F=0.f;
                        if(Primary.Target.Get()==Enemy||ARogueProjectile::SegmentHitsCircle(Primary.Source->GetActorLocation(),Primary.Target->GetActorLocation(),Enemy->GetActorLocation(),Cast.Radius+Enemy->CollisionRadius,F))
                        {PendingPrimary=true;break;}
                    }
                    if(PendingPrimary)continue;
                }
                Cast.Hit.Add(Enemy);
                if(!Vine.bBranch)
                {
                    const bool Boss=ARogueEnemy::IsMajorBossKind(Enemy->Kind),Elite=ARogueEnemy::IsEliteKind(Enemy->Kind);
                    Enemy->ApplySlow(Cast.Slow*(Boss?.35f:Elite?.6f:1.f),Boss?.6f:Elite?1.2f:2.f);
                }
                const float Damage=Cast.Damage*(Vine.bBranch?.4f:1.f);
                FRogueDamageHit Hit=RogueDamage::LegacyHit(Damage,false,URogueRunReport::PowerSource(TEXT("Thornlash")));
                Hit.Delivery|=ERogueDamageDelivery::Area;
                Hit.BleedDPS=HasEvolution(TEXT("Thornlash"),TEXT("Barbs"))?Damage*.2f:0.f;
                Hit.bAllowEcho=!Vine.bBranch;
                Enemy->TakeTypedHitFrom(Vine.Start,Hit);
                if(Mode->Phase!=ERoguePhase::Playing)return;
            }
            if(!Vine.bBranch&&!Vine.bArrived&&Vine.Progress>=1.f)
            {
                Vine.bArrived=true;
                if(HasEvolution(TEXT("Thornlash"),TEXT("Branching")))
                {
                    TArray<ARogueEnemy*> Neighbors;
                    for(ARogueEnemy* Other:Targets)
                    {
                        if(!IsValid(Other)||Other->bDead||Cast.Reserved.Contains(Other)||Cast.Hit.Contains(Other)||
                            FVector::DistSquared2D(Vine.TargetPosition,Other->GetActorLocation())>FMath::Square(100.f+Other->CollisionRadius)||
                            !ARogueHero::HasClearMeleePath(Mode,Vine.TargetPosition,Other->GetActorLocation(),3.f))continue;
                        bool InPrimaryPath=false;
                        for(const FTargetVine& Primary:Cast.Vines)
                        {
                            if(Primary.bBranch||!Primary.Source.IsValid()||!Primary.Target.IsValid())continue;
                            float Fraction=0.f;
                            if(ARogueProjectile::SegmentHitsCircle(Primary.Source->GetActorLocation(),Primary.Target->GetActorLocation(),Other->GetActorLocation(),Cast.Radius+Other->CollisionRadius,Fraction))
                            {InPrimaryPath=true;break;}
                        }
                        if(!InPrimaryPath)Neighbors.AddUnique(Other);
                    }
                    const FVector BranchOrigin=Vine.TargetPosition;
                    Neighbors.StableSort([&](const ARogueEnemy& A,const ARogueEnemy& B)
                    {return FVector::DistSquared2D(BranchOrigin,A.GetActorLocation())<FVector::DistSquared2D(BranchOrigin,B.GetActorLocation());});
                    for(int32 B=0;B<FMath::Min(2,Neighbors.Num());++B)
                    {
                        FTargetVine Branch;Branch.Source=Target;Branch.Target=Neighbors[B];Branch.bBranch=true;
                        Branch.Start=Branch.End=BranchOrigin;Branch.TargetPosition=Neighbors[B]->GetActorLocation();
                        Branch.StartTime=Vine.StartTime+Vine.GrowthDuration;Branch.GrowthDuration=.18f/(1.f+GetPowerUpgradeValue(TEXT("Thornlash"),TEXT("Speed")));Branch.Duration=.4f;
                        Branch.VisualKey=VineVisualKey(Cast.Serial,Cast.Vines.Num());
                        Cast.Reserved.Add(Neighbors[B]);Cast.Vines.Add(Branch);
                    }
                }
            }
            Vine.bFinished=Age>=Vine.Duration;
            ARogueVFXSystem::SetThornVine(Mode,Vine.VisualKey,Source,Target,Width*2.f,Vine.Progress,Age,!Vine.bFinished,Vine.Duration);
        }
        if(!Cast.Vines.ContainsByPredicate([](const FTargetVine& Vine){return !Vine.bFinished;}))VineCasts.RemoveAt(I);
    }
    const float BirdRadius=GetBirdSwarmRadius();
    // The approved flock reads the same radius and pulse clock but cannot hit
    // enemies. The isolated study owns its own flock; production owns one here.
    if(BirdRadius>0.f&&!GetAscensionBranch(TEXT("BirdSwarm"))&&!Mode->bArtPreview&&!SpiritFlock.IsValid())
    {
        SpiritFlock=Mode->GetWorld()->SpawnActor<ARogueSpiritFlock>();
        if(SpiritFlock.IsValid())
        {
            SpiritFlock->Initialize(Mode->Hero);
            SpiritFlock->AddTickPrerequisiteActor(Mode);
            SpiritFlock->AddTickPrerequisiteActor(Mode->Hero);
        }
    }
    if((BirdRadius<=0.f||GetAscensionBranch(TEXT("BirdSwarm")))&&SpiritFlock.IsValid())
    {SpiritFlock->Destroy();SpiritFlock.Reset();}
    ARogueVFXSystem::SetPanPersistent(Mode,TEXT("PanBirdSwarm"),2,Center,FVector2D(1),false);
    if(BirdRadius>0.f)
    {
        const float BirdInterval=GetPowerCadenceSeconds(TEXT("BirdSwarm"));
        BirdAccumulator+=Dt;
        // Consume every elapsed attack period; frame rate never discards earned pulses.
        while(BirdAccumulator>=BirdInterval&&Mode->Phase==ERoguePhase::Playing)
        {
            BirdAccumulator-=BirdInterval;++BirdPulseCount;
            const float AscensionPulseBonus=HasEvolution(TEXT("BirdSwarm"),TEXT("Harrier"))&&BirdPulseCount%3==0?1.9f:1.f;
            if(AscensionRuntime.Begin(this,TEXT("BirdSwarm"),Center,Center,BirdRadius,
                (4.f+4.f*GetValue(TEXT("BirdSwarm")))*Power*GetPowerDamageMultiplier(TEXT("BirdSwarm"))*AscensionPulseBonus,0.f,0.f,false,nullptr,true))continue;
            TGuardValue<bool> Guard(bDispatching,true);TSet<TWeakObjectPtr<ARogueEnemy>> HitEnemies;
            for(ARogueEnemy* Enemy:Targets)
            {
                if(!IsValid(Enemy)||Enemy->bDead||HitEnemies.Contains(Enemy)||
                    FVector::DistSquared2D(Center,Enemy->GetActorLocation())>FMath::Square(BirdRadius+Enemy->CollisionRadius)) continue;
                HitEnemies.Add(Enemy);
                if(HasEvolution(TEXT("BirdSwarm"),TEXT("Hamstring")))
                {
                    Enemy->ApplySlow(.2f*(ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.35f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f),1.f);
                    MarkEvolutionTarget(URogueRunReport::PowerSource(TEXT("BirdSwarm")),Enemy,1.f,.15f);
                }
                const float PulseBonus=HasEvolution(TEXT("BirdSwarm"),TEXT("Harrier"))&&BirdPulseCount%3==0?1.9f:1.f;
                FRogueDamageHit Hit=RogueDamage::LegacyHit((4.f+4.f*GetValue(TEXT("BirdSwarm")))*Power*GetPowerDamageMultiplier(TEXT("BirdSwarm"))*PulseBonus,
                    false,URogueRunReport::PowerSource(TEXT("BirdSwarm")));
                Hit.Delivery|=ERogueDamageDelivery::Area;Enemy->TakeTypedHit(Hit);
                if(Mode->Phase!=ERoguePhase::Playing) return;
            }
        }
    }
    else BirdAccumulator=0.f;

    const int32 Count=GetStoneWardCount(),OldCount=OrbitStones.Num();
    const float OrbitRadius=(100.f+10.f*GetValue(TEXT("StoneWard")))*Scale*GetPowerAreaMultiplier(TEXT("StoneWard"));
    const float HitRadius=(18.f+2.f*GetValue(TEXT("StoneWard")))*FMath::Sqrt(Scale*GetPowerAreaMultiplier(TEXT("StoneWard")))*(GetAscensionBranch(TEXT("StoneWard"))==2?1.6f:1.f);
    const float OldAngle=StoneOrbitAngle,AngleTravel=Dt*GetStoneWardOrbitSpeed();
    StoneOrbitAngle=FMath::Fmod(StoneOrbitAngle+AngleTravel,360.f);
    if(OldCount==0){StonePreviousCenter=Center;StonePreviousTargets.Reset();}
    TMap<TWeakObjectPtr<ARogueEnemy>,FVector> CurrentTargets;
    if(Count>0)for(ARogueEnemy* Enemy:Targets)if(IsValid(Enemy)&&!Enemy->bDead)CurrentTargets.Add(Enemy,Enemy->GetActorLocation());
    OrbitStones.SetNum(Count);
    for(int32 I=Count;I<7;++I)
    {
        ARogueVFXSystem::SetPanPersistent(Mode,StoneVisualKey(I),3,Center,FVector2D(40),false,0);
        ARogueVFXSystem::SetAscensionPersistent(Mode,FName(*FString::Printf(TEXT("PanMonolith%d"),I)),RogueAscensionArt::EForm::Monolith,Center,FVector2D(1),FVector::ForwardVector,false,0.f);
    }
    for(int32 I=0;I<Count;++I)
    {
        FOrbitStone& Stone=OrbitStones[I];
        const auto PositionAt=[&](float T)
        {return FMath::Lerp(StonePreviousCenter,Center,T)+FVector(OrbitRadius,0,0).RotateAngleAxis(OldAngle+AngleTravel*T+I*360.f/Count,FVector::UpVector);};
        if(I>=OldCount)Stone.Position=PositionAt(0.f);
        for(auto It=Stone.Contacts.CreateIterator();It;++It)if(!It->IsValid()||(*It)->bDead)It.RemoveCurrent();
        FVector From=Stone.Position;
        // Contact entry replaces timers and hit budgets. Small swept arcs cover
        // every revolution, even during a hitch, and moving the hero sweeps too.
        const int32 Steps=FMath::Max(1,FMath::Max(FMath::CeilToInt(AngleTravel/6.f),
            FMath::CeilToInt(FVector::Dist2D(StonePreviousCenter,Center)/FMath::Max(1.f,HitRadius*.5f))));
        for(int32 Step=1;Step<=Steps;++Step)
        {
            const float T=float(Step)/Steps;const FVector To=PositionAt(T);
            TSet<TWeakObjectPtr<ARogueEnemy>> Seen;
            for(ARogueEnemy* Enemy:Targets)
            {
                if(!IsValid(Enemy)||Enemy->bDead||Seen.Contains(Enemy))continue;Seen.Add(Enemy);
                const FVector* Current=CurrentTargets.Find(Enemy);if(!Current)continue;
                const FVector EnemyPosition=*Current;const FVector* Previous=StonePreviousTargets.Find(Enemy);
                const FVector OldEnemyPosition=Previous?*Previous:EnemyPosition;
                const FVector EnemyFrom=FMath::Lerp(OldEnemyPosition,EnemyPosition,float(Step-1)/Steps);
                const FVector EnemyTo=FMath::Lerp(OldEnemyPosition,EnemyPosition,T);
                const float ContactRadius=HitRadius+Enemy->CollisionRadius;
                const bool StartInside=FVector::DistSquared2D(From,EnemyFrom)<=FMath::Square(ContactRadius);
                const bool EndInside=FVector::DistSquared2D(To,EnemyTo)<=FMath::Square(ContactRadius);
                const bool Continuing=Stone.Contacts.Contains(Enemy)&&StartInside;
                float Fraction=0.f;
                // Sweep relative motion. Comparing an old rock to a new enemy
                // position invents entries when both move together, and misses
                // enemies that cross a rock entirely between two updates.
                const bool Touches=ARogueProjectile::SegmentHitsCircle(From-EnemyFrom,To-EnemyTo,FVector::ZeroVector,ContactRadius,Fraction);
                const bool EndClear=EndInside&&ARogueHero::HasClearMeleePath(Mode,FMath::Lerp(StonePreviousCenter,Center,T),EnemyTo,3.f);
                if(EndClear)Stone.Contacts.Add(Enemy);else Stone.Contacts.Remove(Enemy);
                if(Continuing||!Touches)continue;
                const float ContactTime=(Step-1+Fraction)/Steps;
                const bool Clear=EndClear||ARogueHero::HasClearMeleePath(Mode,FMath::Lerp(StonePreviousCenter,Center,ContactTime),FMath::Lerp(EnemyFrom,EnemyTo,Fraction),3.f);
                if(!Clear)continue;
                ++StoneImpactCount;TGuardValue<bool> Guard(bDispatching,true);
                ++Stone.EvolutionHitCount;const bool Charged=Stone.EvolutionHitCount>=3&&HasEvolution(TEXT("StoneWard"),TEXT("ChargedImpact"));
                if(Stone.EvolutionHitCount>=3)Stone.EvolutionHitCount=0;
                if(Charged)Enemy->ApplySlow(.3f*(ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.35f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f),1.f);
                const float ParentDamage=GetPowerBaseDamage(TEXT("StoneWard"),(12.f+10.f*GetRank(TEXT("StoneWard")))/22.f)*Power*GetPowerDamageMultiplier(TEXT("StoneWard"));
                // Titan retains ordinary orbiting stones. Mountain transforms
                // the contacts themselves, including their learned shards.
                const float Damage=GetAscensionBranch(TEXT("StoneWard"))==2?RogueAscensionDamage::FromParent(ParentDamage):ParentDamage;
                FRogueDamageHit Hit=RogueDamage::LegacyHit(Damage*(Charged?1.9f:1.f),false,URogueRunReport::PowerSource(TEXT("StoneWard")));
                Hit.Delivery|=ERogueDamageDelivery::Area;Enemy->TakeTypedHit(Hit);
                if(Mode->Phase!=ERoguePhase::Playing)return;
                if(GetAscensionBranch(TEXT("StoneWard"))==2)ARogueVFXSystem::StoneShatter(Mode,EnemyPosition,HitRadius*3.f);
                if(HasEvolution(TEXT("StoneWard"),TEXT("Shards")))
                {
                    for(ARogueEnemy* Other:Targets)
                    {
                        if(!IsValid(Other)||Other->bDead||Other==Enemy||FVector::DistSquared2D(EnemyPosition,Other->GetActorLocation())>FMath::Square(90.f+Other->CollisionRadius)||
                            !ARogueHero::HasClearMeleePath(Mode,EnemyPosition,Other->GetActorLocation(),3.f))continue;
                        // A shard is not physical contact with the orbiting rock.
                        FRogueDamageHit Shard=RogueDamage::LegacyHit(Damage*.3f,false,URogueRunReport::PowerSource(TEXT("StoneWard")));
                        Shard.Delivery|=ERogueDamageDelivery::Area;Shard.bAllowEcho=false;Other->TakeTypedHit(Shard);
                        if(Mode->Phase!=ERoguePhase::Playing)return;
                        break;
                    }
                }
            }
            From=To;
        }
        Stone.Position=PositionAt(1.f);
        const bool Monolith=GetAscensionBranch(TEXT("StoneWard"))==2;
        ARogueVFXSystem::SetPanPersistent(Mode,StoneVisualKey(I),3,Stone.Position,FVector2D(HitRadius*2.4f),!Monolith,0,.95f);
        // Hit radius keeps its earned scaling; the six authored silhouettes
        // remain readable around the hero instead of becoming a solid wall.
        const FVector2D MonolithSize(FMath::Clamp(HitRadius*2.4f,65.f,105.f),FMath::Clamp(HitRadius*3.f,90.f,140.f));
        ARogueVFXSystem::SetAscensionPersistent(Mode,FName(*FString::Printf(TEXT("PanMonolith%d"),I)),RogueAscensionArt::EForm::Monolith,Stone.Position,MonolithSize,Stone.Position-Center,Monolith,FMath::Fmod(StoneOrbitAngle/90.f,1.f),.82f);
    }
    StonePreviousCenter=Center;
    StonePreviousTargets=MoveTemp(CurrentTargets);
}
