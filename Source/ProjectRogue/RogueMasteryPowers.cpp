#include "RogueDivinity.h"
#include "RogueAscensionDamage.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueDamage.h"
#include "RogueRunReport.h"
#include "RogueVFX.h"
#include "RogueArena.h"
#include "RogueProjectile.h"
#include "RogueMasteryMotion.h"

namespace
{
    FVector ReachableGround(ARogueGameMode* Mode,const FVector& From,const FVector& Desired)
    {
        FVector Result=From;
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(From,Desired)/20.f));
        for(int32 Step=1;Step<=Steps;++Step)
        {
            const FVector Next=FMath::Lerp(From,Desired,float(Step)/Steps);
            if(!ARogueArena::IsPositionClear(Next,8.f,Mode)||!ARogueHero::HasClearMeleePath(Mode,Result,Next,8.f))break;
            Result=Next;
        }
        return Result;
    }
    FVector BloomPlantingPosition(ARogueGameMode* Mode,const FVector& Origin,const FVector& Aim,float Radius)
    {
        TArray<ARogueEnemy*,TInlineAllocator<16>> Candidates;
        TSet<ARogueEnemy*> Seen;
        for(ARogueEnemy* Enemy:Mode->Enemies)
            if(IsValid(Enemy)&&!Enemy->bDead&&!Seen.Contains(Enemy)&&FVector::DistSquared2D(Origin,Enemy->GetActorLocation())<=FMath::Square(480.f))
            {Seen.Add(Enemy);Candidates.Add(Enemy);}
        Candidates.Sort([&](const ARogueEnemy& A,const ARogueEnemy& B){return FVector::DistSquared2D(Origin,A.GetActorLocation())<FVector::DistSquared2D(Origin,B.GetActorLocation());});
        FVector Best=ReachableGround(Mode,Origin,Origin+Aim*120.f);int32 BestCount=0;
        for(int32 Index=0;Index<FMath::Min(12,Candidates.Num());++Index)
        {
            const FVector Position=Candidates[Index]->GetActorLocation();
            if(!ARogueArena::IsPositionClear(Position,8.f,Mode)||!ARogueHero::HasClearMeleePath(Mode,Origin,Position,8.f))continue;
            int32 Count=0;
            for(const ARogueEnemy* Enemy:Candidates)
                if(FVector::DistSquared2D(Position,Enemy->GetActorLocation())<=FMath::Square(Radius+Enemy->CollisionRadius))++Count;
            if(Count>BestCount){BestCount=Count;Best=Position;}
        }
        return Best;
    }
    FName GroundChildKey(FName Parent,const TCHAR* Suffix,int32 Index=0)
    {return FName(*FString::Printf(TEXT("%s.%s%d"),*Parent.ToString(),Suffix,Index));}
}

FRogueMoonScytheProfile URogueDivinity::GetMoonScytheProfile(int32 Rank,ERogueRarity Rarity) const
{
    if(Rank==INDEX_NONE){Rank=GetRank(TEXT("MoonScythe"));Rarity=GetRarity(TEXT("MoonScythe"));}
    const float Area=(Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f)*GetPowerAreaMultiplier(TEXT("MoonScythe"));
    FRogueMoonScytheProfile Profile;
    Profile.Radius*=Area;Profile.TravelRange*=Area;
    Profile.Speed*=1.f+GetPowerUpgradeValue(TEXT("MoonScythe"),TEXT("Speed"));
    Profile.Damage=GetPowerBaseDamageAt(TEXT("MoonScythe"),Rank,Rarity,(22.f+17.f*Rank)/39.f)*DamageScale()*GetPowerDamageMultiplier(TEXT("MoonScythe"));
    Profile.bReturnToPlayer=HasEvolution(TEXT("MoonScythe"),TEXT("ReturnFlight"));
    const int32 VolleyRank=FMath::Clamp(GetRank(TEXT("PowerEvolution.MoonScythe.TwinMoons")),0,MAX_int32-1);
    if(VolleyRank>0)
    {Profile.ProjectileCount=1+VolleyRank;Profile.SpreadDegrees=16.f;Profile.Damage*=.7f;}
    Profile.Cooldown=GetPowerInterval(TEXT("MoonScythe"),Profile.BaseCooldown,TEXT("MoonScythe"),Rank,Rarity);
    return Profile;
}

FRogueCinderTrailProfile URogueDivinity::GetCinderTrailProfile(int32 Rank,ERogueRarity Rarity) const
{
    if(Rank==INDEX_NONE){Rank=GetRank(TEXT("CinderTrail"));Rarity=GetRarity(TEXT("CinderTrail"));}
    const float Value=Rank*QualityMultiplier(Rarity);
    const float Area=Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f;
    FRogueCinderTrailProfile Profile;
    Profile.Radius=(48.f+6.f*Value)*Area*GetPowerAreaMultiplier(TEXT("CinderTrail"));
    // Separate the small flames while keeping adjacent damaging footprints
    // slightly overlapped. Larger ranks no longer pile up patches every step.
    Profile.Spacing=FMath::Clamp(Profile.Radius*1.5f,1.f,110.f);
    Profile.Lifetime=(3.f+.5f*Value)*(1.f+FMath::Min(.5f,.3f*GetValue(TEXT("PowerReach.CinderTrail"))))*(1.f+GetPowerUpgradeValue(TEXT("CinderTrail"),TEXT("Duration")));
    Profile.DamagePerTick=(4.f+4.f*Value)*DamageScale()*GetPowerDamageMultiplier(TEXT("CinderTrail"));
    Profile.BurningDPS=(2.f+2.f*Value)*DamageScale()*GetPowerDamageMultiplier(TEXT("CinderTrail"));
    Profile.TickInterval=GetPowerCadenceSeconds(TEXT("CinderTrail"),TEXT("CinderTrail"),Rank,Rarity);
    return Profile;
}

TArray<FRogueCinderPatchSnapshot> URogueDivinity::GetCinderTrailSnapshot() const
{
    TArray<FRogueCinderPatchSnapshot> Result;
    for(const auto& Patch:CinderPatches){auto& Snapshot=Result.AddDefaulted_GetRef();Snapshot.Position=Patch.Origin;Snapshot.Radius=Patch.Radius;Snapshot.Age=Patch.Age;Snapshot.Lifetime=Patch.Duration;}
    return Result;
}

void URogueDivinity::TickCinderTrail(float Dt)
{
    Dt=FMath::Max(0.f,Dt);
    const FVector Origin=Mode->Hero->GetActorLocation();
    const auto Profile=GetCinderTrailProfile();
    const auto Hide=[&](const FCinderPatch& Patch){ARogueVFXSystem::SetMasteryPersistent(Mode,Patch.VisualKey,TEXT("CinderTrail"),Patch.Origin,Patch.Radius,FVector::ForwardVector,false);};
    for(int32 Index=CinderPatches.Num()-1;Index>=0;--Index)
    {
        auto& Patch=CinderPatches[Index];Patch.Age+=Dt;
        if(Patch.Age>=Patch.Duration){Hide(Patch);CinderPatches.RemoveAt(Index);}
    }
    const auto AddPatch=[&](FVector Position,float Age)
    {
        if(!ARogueArena::IsPositionClear(Position,2.f,Mode)||Age>=Profile.Lifetime)return;
        // One small trail renderer has a bounded budget independent of the other
        // ground powers. At extreme movement speed the oldest patch retires first.
        if(CinderPatches.Num()>=64){Hide(CinderPatches[0]);CinderPatches.RemoveAt(0);}
        const float VisualDistance=CinderPatches.IsEmpty()?0.f:CinderPatches.Last().VisualDistance+FVector::Dist2D(CinderPatches.Last().Origin,Position);
        auto& Patch=CinderPatches.AddDefaulted_GetRef();Patch.VisualDistance=VisualDistance;
        Patch.VisualKey=FName(*FString::Printf(TEXT("CinderPatch%u"),++GroundVisualSequence));
        Patch.Origin=Position;Patch.Age=Age;Patch.Duration=Profile.Lifetime;Patch.Radius=Profile.Radius;
    };
    if(GetRank(TEXT("CinderTrail"))>0)
    {
        if(!bCinderTracking)
        {
            bCinderTracking=true;CinderLastPosition=Origin;CinderDistanceRemaining=Profile.Spacing;CinderTickRemaining=0.f;
            AddPatch(Origin,0.f);
        }
        else
        {
            const FVector Movement=Origin-CinderLastPosition;const float Distance=Movement.Size2D();
            // Teleports and discontinuous/blocked movement do not paint a fire
            // bridge across terrain or consume the entire trail budget in a frame.
            if(Distance>512.f||!ARogueHero::HasClearMeleePath(Mode,CinderLastPosition,Origin,2.f))CinderDistanceRemaining=Profile.Spacing;
            else if(Distance>KINDA_SMALL_NUMBER)
            {
                CinderDistanceRemaining=FMath::Min(CinderDistanceRemaining,Profile.Spacing);
                float Along=CinderDistanceRemaining;int32 Created=0;
                while(Along<=Distance+KINDA_SMALL_NUMBER&&Created<32)
                {
                    const float Fraction=FMath::Clamp(Along/Distance,0.f,1.f);
                    AddPatch(FMath::Lerp(CinderLastPosition,Origin,Fraction),Dt*(1.f-Fraction));
                    Along+=Profile.Spacing;++Created;
                }
                CinderDistanceRemaining=FMath::Max(.01f,Along-Distance);
            }
            CinderLastPosition=Origin;
        }
    }
    else bCinderTracking=false;
    const bool Molten=GetAscensionBranch(TEXT("CinderTrail"))==1;
    TArray<FRogueMoltenRiverNode> River;River.Reserve(Molten?CinderPatches.Num():0);
    for(int32 I=0;I<CinderPatches.Num();++I)
    {
        const auto& Patch=CinderPatches[I];
        ARogueVFXSystem::SetMasteryPersistent(Mode,Patch.VisualKey,TEXT("CinderTrail"),Patch.Origin,Patch.Radius,FVector::ForwardVector,!Molten,Patch.Age/Patch.Duration);
        if(!Molten)continue;
        auto& Node=River.AddDefaulted_GetRef();Node.From=Node.To=Patch.Origin;
        Node.Radius=Patch.Radius*.80f;Node.Age=Patch.Age;Node.Lifetime=Patch.Duration;Node.DistanceAlong=Patch.VisualDistance;
        if(I>0)
        {
            const auto& Previous=CinderPatches[I-1];const float Distance=FVector::Dist2D(Previous.Origin,Patch.Origin);
            if(Distance<=FMath::Min(Previous.Radius,Patch.Radius)*1.65f&&ARogueHero::HasClearMeleePath(Mode,Previous.Origin,Patch.Origin,2.f))
            {Node.From=Previous.Origin;Node.DistanceAlong=Previous.VisualDistance;}
        }
    }
    // One visual union is independent of the parent/Ascension hit clocks below.
    // Never connect a teleport, a blocked segment or an expired gap.
    ARogueVFXSystem::SetMoltenRiver(Mode,River);
    CinderTickRemaining-=Dt;
    if(CinderPatches.IsEmpty()){CinderExposure.Reset();CinderTickRemaining=FMath::Max(0.f,CinderTickRemaining);return;}
    // Exposure belongs to an enemy, not a patch; adjoining patches cannot multiply it.
    for(auto It=CinderExposure.CreateIterator();It;++It)
        if(!It.Key().IsValid()||It.Key()->bDead||!CinderPatches.ContainsByPredicate([&](const FCinderPatch& Patch)
        {return FVector::DistSquared2D(Patch.Origin,It.Key()->GetActorLocation())<=FMath::Square(Patch.Radius+It.Key()->CollisionRadius)&&ARogueHero::HasClearMeleePath(Mode,Patch.Origin,It.Key()->GetActorLocation(),3.f);}))It.RemoveCurrent();
    // Shared cadence across all patches: overlapping fire never multiplies a
    // target's damage, and duplicate registry entries cannot create extra hits.
    while(CinderTickRemaining<=0.f&&Mode->Phase==ERoguePhase::Playing)
    {
        CinderTickRemaining+=Profile.TickInterval;TSet<TWeakObjectPtr<ARogueEnemy>> HitThisTick;
        const auto Targets=Mode->Enemies;
        for(ARogueEnemy* Enemy:Targets)
        {
            if(!IsValid(Enemy)||Enemy->bDead||HitThisTick.Contains(Enemy))continue;
            const FCinderPatch* Contact=CinderPatches.FindByPredicate([&](const FCinderPatch& Patch)
            {
                return FVector::DistSquared2D(Patch.Origin,Enemy->GetActorLocation())<=FMath::Square(Patch.Radius+Enemy->CollisionRadius)&&
                    ARogueHero::HasClearMeleePath(Mode,Patch.Origin,Enemy->GetActorLocation(),3.f);
            });
            if(!Contact)continue;
            HitThisTick.Add(Enemy);FRogueDamageHit Hit;Hit.SourceId=URogueRunReport::PowerSource(TEXT("CinderTrail"));
            Hit.Type=ERogueDamageType::Fire;Hit.Delivery=ERogueDamageDelivery::Area;Hit.Amount=Profile.DamagePerTick;
            if(HasEvolution(TEXT("CinderTrail"),TEXT("BankedHeat")))
            {
                float& Exposure=CinderExposure.FindOrAdd(Enemy);Hit.Amount*=1.f+FMath::Min(.5f,Exposure*.1f);Exposure=FMath::Min(5.f,Exposure+1.f);
            }
            if(HasEvolution(TEXT("CinderTrail"),TEXT("ClingingAsh")))
            {
                Enemy->ApplySlow(.2f*(ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.35f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f),1.f);
                MarkEvolutionTarget(Hit.SourceId,Enemy,1.f,.15f);
            }
            Hit.Status.Effect=ERogueStatusEffect::Burning;Hit.Status.DPS=Profile.BurningDPS;Hit.Status.Duration=3.f;
            TGuardValue<bool> Guard(bDispatching,true);Enemy->TakeTypedHitFrom(Contact->Origin,Hit);
            if(Mode->Phase!=ERoguePhase::Playing)return;
        }
    }
}

void URogueDivinity::OnGroundEvolutionKilled(const FVector& Location)
{
    if(!HasEvolution(TEXT("PestilentBloom"),TEXT("Contagion"))||GetCooldownRemaining(TEXT("Evolution.BloomSpread"))>0.f)return;
    if(!AscensionRuntime.ContainsFootprint(TEXT("PestilentBloom"),Location)&&!GroundPowers.ContainsByPredicate([&](const FGroundPower& G)
    {
        const float Radius=G.Radius*RogueMasteryMotion::BloomRadiusScale(G.Age-G.TravelDuration,G.Duration-G.TravelDuration,G.GrowthDuration);
        return G.Id==TEXT("PestilentBloom")&&Radius>0.f&&FVector::DistSquared2D(G.Origin,Location)<=FMath::Square(Radius)&&ARogueHero::HasClearMeleePath(Mode,G.Origin,Location,3.f);
    }))return;
    Timers.Add(TEXT("Evolution.BloomSpread"),1.f);
    FRogueStatusPayload Decay;Decay.Effect=ERogueStatusEffect::Decay;Decay.Duration=3.f;
    Decay.DPS=(2.f+2.f*GetValue(TEXT("PestilentBloom")))*DamageScale()*GetPowerDamageMultiplier(TEXT("PestilentBloom"));
    if(GetAscensionBranch(TEXT("PestilentBloom")))Decay.DPS=RogueAscensionDamage::FromParent(Decay.DPS);
    int32 Count=0;TSet<TWeakObjectPtr<ARogueEnemy>> Seen;
    for(ARogueEnemy* Enemy:Mode->Enemies)
    {
        if(!IsValid(Enemy)||Enemy->bDead||Seen.Contains(Enemy)||FVector::DistSquared2D(Location,Enemy->GetActorLocation())>FMath::Square(100.f+Enemy->CollisionRadius)||!ARogueHero::HasClearMeleePath(Mode,Location,Enemy->GetActorLocation(),3.f))continue;
        Seen.Add(Enemy);Enemy->ApplyStatus(Decay,URogueRunReport::PowerSource(TEXT("PestilentBloom")));
        if(++Count==3)break;
    }
}

void URogueDivinity::TickMasteryPowers(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    const FVector Origin=Mode->Hero->GetActorLocation();
    FVector Aim=Mode->Hero->GetAimDirection().GetSafeNormal2D();
    if(!Mode->Hero->IsManualAimEnabled())if(auto* Target=Mode->Hero->FindVisibleEnemy())Aim=(Target->GetActorLocation()-Origin).GetSafeNormal2D();
    if(Aim.IsNearlyZero())Aim=FVector::ForwardVector;
    const float Scale=DamageScale(),Area=Mode->Hero->Stats.AreaMultiplier;
    TickCinderTrail(Dt);
    TickBankedFire(Dt);
    if(Mode->Phase!=ERoguePhase::Playing)return;
    auto HitEnemy=[&](ARogueEnemy* Enemy,FName Id,float Damage,const FVector& From,bool bEcho,bool bAllowEcho,TMap<TWeakObjectPtr<ARogueEnemy>,float>* CapturedEchoDamage)
    {
        if(!IsValid(Enemy)||Enemy->bDead)return;
        FRogueDamageHit Hit;Hit.SourceId=URogueRunReport::PowerSource(Id);Hit.Type=RogueDamage::TypeForSource(Hit.SourceId);
        Hit.Delivery=ERogueDamageDelivery::Area;Hit.Amount=bEcho?Damage:Damage*GetPowerDamageMultiplier(Id);
        Hit.bIsEcho=bEcho;Hit.bAllowStatus=!bEcho;Hit.bAllowEquipmentProcs=!bEcho;
        Hit.bAllowEcho=bAllowEcho&&!bEcho;
        Hit.bEchoWillFollow=!bEcho&&((Id==TEXT("EmberFan")&&HasEvolution(Id,TEXT("Backdraft")))||
            (Id==TEXT("FaultLine")&&HasEvolution(Id,TEXT("Aftershock")))||
            (Id==TEXT("FrozenSpikes")&&HasEvolution(Id,TEXT("SecondEruption"))));
        if(!bEcho&&Id==TEXT("EmberFan")&&HasEvolution(Id,TEXT("Flashover"))&&Enemy->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f)Hit.Amount*=1.35f;
        if(!bEcho&&Id==TEXT("FrozenSpikes")&&HasEvolution(Id,TEXT("Brittle"))&&(Enemy->GetStatusRemaining(ERogueStatusEffect::Frost)>0.f||Enemy->GetSlowRemaining()>0.f))Hit.Amount*=1.25f;
        if(!bEcho&&(Id==TEXT("EmberFan")||Id==TEXT("CinderTrail")))
        {Hit.Status.Effect=ERogueStatusEffect::Burning;Hit.Status.DPS=(2.f+2.f*GetValue(Id))*Scale*GetPowerDamageMultiplier(Id);Hit.Status.Duration=3.f;}
        if(!bEcho&&Id==TEXT("PestilentBloom"))
        {Hit.Status.Effect=ERogueStatusEffect::Decay;Hit.Status.DPS=(2.f+2.f*GetValue(Id))*Scale*GetPowerDamageMultiplier(Id);Hit.Status.Duration=3.f;}
        if(!bEcho&&Id==TEXT("FrozenSpikes"))
        {Hit.Status.Effect=ERogueStatusEffect::Frost;Hit.Status.Magnitude=FMath::Min(.6f,.25f+.05f*GetValue(Id));Hit.Status.Duration=2.f;}
        if(!bEcho&&Id==TEXT("FaultLine")&&HasEvolution(Id,TEXT("Fracture")))
        {Enemy->ApplyHex(2.f,0.f);MarkEvolutionTarget(Hit.SourceId,Enemy,2.f,.15f);}
        if(!bEcho&&Id==TEXT("PestilentBloom")&&HasEvolution(Id,TEXT("Wither")))
        {
            Enemy->ApplySlow(.2f*(ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.35f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f),1.f);
            MarkEvolutionTarget(Hit.SourceId,Enemy,1.f,.15f);
        }
        // Match the shared Power Echo's bounded, weak-target capture. Conditional
        // source bonuses belong to the originating hit, never its later statuses.
        if(CapturedEchoDamage&&Hit.bEchoWillFollow&&CapturedEchoDamage->Num()<384)
        {
            const float EchoDamage=Hit.Amount*Mode->Hero->Stats.GetEchoDamageMultiplier();
            if(FMath::IsFinite(EchoDamage)&&EchoDamage>0.f)CapturedEchoDamage->Add(Enemy,EchoDamage);
        }
        TGuardValue<bool> Guard(bDispatching,true);Enemy->TakeTypedHitFrom(From,Hit);
    };
    while(Ready(TEXT("MoonScythe"),FRogueMoonScytheProfile::BaseCooldown,Dt))
    {
        const auto Profile=GetMoonScytheProfile();
        TArray<ARogueProjectile*,TInlineAllocator<2>> Volley;
        for(int32 Index=0;Index<Profile.ProjectileCount;++Index)
        {
            if(auto* Blade=ARogueProjectile::SpawnMoonScythe(Mode->GetWorld(),Origin))Volley.Add(Blade);
            else break;
        }
        if(Volley.Num()!=Profile.ProjectileCount)
        {
            // Reserve the complete simultaneous volley. A partial allocation
            // must never deal damage and then retry as another free cast.
            for(auto* Blade:Volley)Blade->Destroy();
            Timers.FindOrAdd(TEXT("MoonScythe"))=.15f;
        }
        else
        {
        for(int32 Index=0;Index<Volley.Num();++Index)
        {
            const float Angle=Volley.Num()>1?Profile.SpreadDegrees*(float(Index)/(Volley.Num()-1)-.5f):0.f;
            Volley[Index]->InitializeMoonScythe(Aim.RotateAngleAxis(Angle,FVector::UpVector),Profile,Index,Volley.Num());
        }
        ARogueProjectile::AssignMoonVolleyTargets(MakeArrayView(Volley.GetData(),Volley.Num()),Aim);
        }
    }
    auto AddGround=[&](FName Id,float Period,float Duration,float Radius,float Damage)->FGroundPower*
    {
        if(!Ready(Id,Period,Dt))return nullptr;
        FGroundPower& Ground=GroundPowers.AddDefaulted_GetRef();Ground.Id=Id;Ground.Origin=Ground.ReleaseOrigin=Origin;Ground.Direction=Aim;
        Ground.VisualKey=FName(*FString::Printf(TEXT("GroundPower%u"),++GroundVisualSequence));
        Ground.Duration=Duration;Ground.Radius=Radius*Area*GetPowerAreaMultiplier(Id);Ground.Damage=Damage*Scale;
        return &Ground;
    };
    while(auto* G=AddGround(TEXT("EmberFan"),3.8f,1.f,260.f,GetPowerBaseDamage(TEXT("EmberFan"),(18.f+14.f*GetRank(TEXT("EmberFan")))/32.f)))
    {
        const FVector End=ReachableGround(Mode,Origin,Origin+Aim*G->Radius);
        G->Radius=FVector::Dist2D(Origin,End);G->Width=45.f;
        G->Duration=FMath::Max(.05f,G->Radius/(520.f*(1.f+GetPowerUpgradeValue(G->Id,TEXT("Speed")))));
    }
    while(auto* G=AddGround(TEXT("PestilentBloom"),5.f,RogueMasteryMotion::BloomSeedTime+RogueMasteryMotion::BloomLifetime,
        145.f+12.f*GetValue(TEXT("PestilentBloom")),5.f+4.f*GetValue(TEXT("PestilentBloom"))))
    {
        G->Origin=BloomPlantingPosition(Mode,Origin,Aim,G->Radius);
        G->TravelDuration=RogueMasteryMotion::BloomSeedTime;G->NextTick=G->TravelDuration;
        G->GrowthDuration=1.f/(1.f+GetPowerUpgradeValue(G->Id,TEXT("GrowthSpeed")));
    }
    while(auto* G=AddGround(TEXT("FrozenSpikes"),4.2f,RogueMasteryMotion::IceReleaseTime(RogueMasteryMotion::IceClusters-1)+.14f,
        (320.f+20.f*GetValue(TEXT("FrozenSpikes")))*(1.f+GetPowerUpgradeValue(TEXT("FrozenSpikes"),TEXT("Range"))),
        GetPowerBaseDamage(TEXT("FrozenSpikes"),(22.f+18.f*GetRank(TEXT("FrozenSpikes")))/40.f)))
    {
        if(auto* Target=Mode->FindNearestEnemy(Origin,480.f))G->Direction=(Target->GetActorLocation()-Origin).GetSafeNormal2D();
        if(G->Direction.IsNearlyZero())G->Direction=Aim;
        G->ClusterCount=RogueMasteryMotion::IceClusters;G->Width=70.f*Area*GetPowerAreaMultiplier(G->Id);
        G->Radius=FVector::Dist2D(Origin,ReachableGround(Mode,Origin,Origin+G->Direction*G->Radius));
    }
    while(AddGround(TEXT("FaultLine"),4.5f,.65f/(1.f+GetPowerUpgradeValue(TEXT("FaultLine"),TEXT("Speed"))),420.f+20.f*GetValue(TEXT("FaultLine")),24.f+18.f*GetValue(TEXT("FaultLine")))){}
    while(AddGround(TEXT("GraniteRing"),5.f,1.f/(1.f+GetPowerUpgradeValue(TEXT("GraniteRing"),TEXT("Speed"))),340.f+20.f*GetValue(TEXT("GraniteRing")),24.f+16.f*GetValue(TEXT("GraniteRing")))){}
    TArray<FGroundPower,TInlineAllocator<8>> Followups;
    for(int32 Index=GroundPowers.Num()-1;Index>=0;--Index)
    {
        FGroundPower& Ground=GroundPowers[Index];
        if(!Ground.bSecondary&&Ground.Age==0.f&&AscensionRuntime.Begin(this,Ground.Id,Ground.ReleaseOrigin,
            Ground.Id==TEXT("PestilentBloom")?Ground.Origin:Ground.Origin+Ground.Direction*Ground.Radius,
            Ground.Radius,Ground.Damage*GetPowerDamageMultiplier(Ground.Id),0.f,0.f,false,nullptr,true))
        {GroundPowers.RemoveAt(Index);continue;}
        const float PreviousAge=Ground.Age;Ground.Age+=FMath::Max(0.f,Dt);
        if(Ground.Age<0.f)continue;
        const bool Patch=Ground.Id==TEXT("PestilentBloom"),Ice=Ground.Id==TEXT("FrozenSpikes");
        const bool Ring=Ground.Id==TEXT("GraniteRing"),Fissure=Ground.Id==TEXT("FaultLine"),Cone=Ground.Id==TEXT("EmberFan");
        const float Progress=FMath::Clamp(Ground.Age/FMath::Max(.01f,Ground.Duration),0.f,1.f);
        bool Finished=Ground.Age>=Ground.Duration;
        if(Ground.bIsEcho&&(Ice||Cone))
        {
            // A legacy repeat owns captured root hits, never fresh targets or statuses.
            FGroundPower Echo=MoveTemp(Ground);GroundPowers.RemoveAt(Index);
            ARogueVFXSystem::PlayPower(Mode,Echo.Id,Echo.Origin,Ice?Echo.Width:Echo.Radius,Echo.Direction);
            while(!Echo.CapturedEchoDamage.IsEmpty())
            {
                auto It=Echo.CapturedEchoDamage.CreateIterator();const auto Target=It.Key();const float Damage=It.Value();It.RemoveCurrent();
                if(Target.IsValid()&&!Target->bDead&&ARogueHero::HasClearMeleePath(Mode,Echo.Origin,Target->GetActorLocation()))
                {
                    HitEnemy(Target.Get(),Echo.Id,Damage,Echo.Origin,true,false,nullptr);
                    if(Mode->Phase!=ERoguePhase::Playing)
                    {
                        if((Mode->Phase==ERoguePhase::Paused||Mode->Phase==ERoguePhase::ChoosingBoon)&&!Echo.CapturedEchoDamage.IsEmpty())GroundPowers.Add(MoveTemp(Echo));
                        return;
                    }
                }
            }
            continue;
        }
        else if(Patch)
        {
            const float LivingAge=Ground.Age-Ground.TravelDuration,Lifetime=Ground.Duration-Ground.TravelDuration;
            if(LivingAge<0.f)
            {
                const float Flight=FMath::Clamp(Ground.Age/Ground.TravelDuration,0.f,1.f);
                const FVector Seed=FMath::Lerp(Ground.ReleaseOrigin,Ground.Origin,Flight)+FVector(0,0,45.f*FMath::Sin(Flight*PI));
                ARogueVFXSystem::SetMasteryPersistent(Mode,Ground.VisualKey,TEXT("BloomSeed"),Seed,14.f,Ground.Direction,true,Flight*.5f);
            }
            else
            {
                const float LivingRadius=Ground.Radius*RogueMasteryMotion::BloomRadiusScale(LivingAge,Lifetime,Ground.GrowthDuration);
                ARogueVFXSystem::SetMasteryPersistent(Mode,Ground.VisualKey,Ground.Id,Ground.Origin,LivingRadius,Ground.Direction,LivingRadius>0.f,LivingAge/Lifetime);
                ARogueVFXSystem::SetMasteryPersistent(Mode,GroundChildKey(Ground.VisualKey,TEXT("Outline")),TEXT("BloomOutline"),Ground.Origin,LivingRadius,Ground.Direction,LivingRadius>0.f,FMath::Fmod(FMath::Max(0.f,LivingAge),.5f)/.5f);
            }
            // Eight baseline half-second pulses, including rooting. Frame stalls
            // cannot create a ninth terminal tick or change the captured cadence.
            while(Ground.NextTick<=Ground.Age+KINDA_SMALL_NUMBER&&Ground.NextTick<Ground.Duration-KINDA_SMALL_NUMBER)
            {
                const float TickRadius=Ground.Radius*RogueMasteryMotion::BloomRadiusScale(Ground.NextTick-Ground.TravelDuration,Lifetime,Ground.GrowthDuration);
                const float PulseTime=Ground.NextTick;
                Ground.NextTick+=GetPowerInterval(Ground.Id,RogueMasteryMotion::BloomTickInterval);
                // Death-triggered Contagion observes the footprint of this
                // pulse, including catch-up pulses after a long frame.
                TGuardValue<float> PulseClock(Ground.Age,PulseTime);
                TSet<TWeakObjectPtr<ARogueEnemy>> HitThisTick;const auto Targets=Mode->Enemies;
                for(ARogueEnemy* Enemy:Targets)
                {
                    if(!IsValid(Enemy)||Enemy->bDead||HitThisTick.Contains(Enemy)||FVector::DistSquared2D(Ground.Origin,Enemy->GetActorLocation())>FMath::Square(TickRadius+Enemy->CollisionRadius)||!ARogueHero::HasClearMeleePath(Mode,Ground.Origin,Enemy->GetActorLocation()))continue;
                    HitThisTick.Add(Enemy);HitEnemy(Enemy,Ground.Id,Ground.Damage,Ground.Origin,false,true,nullptr);
                    if(Mode->Phase!=ERoguePhase::Playing)return;
                }
            }
        }
        else if(Ice)
        {
            for(int32 Cluster=0;Cluster<Ground.ClusterCount;++Cluster)
            {
                const FVector Center=Ground.Origin+Ground.Direction*Ground.Radius*(float(Cluster+1)/Ground.ClusterCount);
                const float Release=RogueMasteryMotion::IceReleaseTime(Cluster);
                ARogueVFXSystem::SetMasteryPersistent(Mode,GroundChildKey(Ground.VisualKey,TEXT("Ice"),Cluster),TEXT("FrozenSpikesWarning"),Center,Ground.Width,Ground.Direction,Ground.Age<Release,FMath::Clamp(Ground.Age/Release,0.f,1.f));
            }
            while(Ground.NextCluster<Ground.ClusterCount&&Ground.Age>=RogueMasteryMotion::IceReleaseTime(Ground.NextCluster))
            {
                const int32 Cluster=Ground.NextCluster++;
                const FVector Center=Ground.Origin+Ground.Direction*Ground.Radius*(float(Cluster+1)/Ground.ClusterCount);
                if(!ARogueHero::HasClearMeleePath(Mode,Ground.Origin,Center,8.f))continue;
                ARogueVFXSystem::PlayPower(Mode,Ground.Id,Center,Ground.Width,Ground.Direction);
                FGroundPower Echo;Echo.Id=Ground.Id;Echo.Origin=Echo.ReleaseOrigin=Center;Echo.Direction=Ground.Direction;
                Echo.Radius=Echo.Width=Ground.Width;Echo.Duration=.01f;Echo.bSecondary=Echo.bIsEcho=true;
                Echo.Age=-.4f+FMath::Max(0.f,Ground.Age-RogueMasteryMotion::IceReleaseTime(Cluster));
                const auto Targets=Mode->Enemies;
                for(ARogueEnemy* Enemy:Targets)
                {
                    if(!IsValid(Enemy)||Enemy->bDead||Ground.Hit.Contains(Enemy)||FVector::DistSquared2D(Center,Enemy->GetActorLocation())>FMath::Square(Ground.Width+Enemy->CollisionRadius)||!ARogueHero::HasClearMeleePath(Mode,Center,Enemy->GetActorLocation()))continue;
                    Ground.Hit.Add(Enemy);HitEnemy(Enemy,Ground.Id,Ground.Damage,Center,false,true,&Echo.CapturedEchoDamage);
                    if(Mode->Phase!=ERoguePhase::Playing)return;
                }
                if(!Echo.CapturedEchoDamage.IsEmpty())Followups.Add(MoveTemp(Echo));
            }
        }
        else
        {
            const float Radius=Ground.Radius*(Ground.bReturning?1.f-Progress:Progress);
            const float PreviousProgress=FMath::Clamp(PreviousAge/Ground.Duration,0.f,1.f);
            const float PreviousRadius=Ground.Radius*(Ground.bReturning?1.f-PreviousProgress:PreviousProgress);
            ARogueVFXSystem::SetMasteryPersistent(Mode,Ground.VisualKey,Cone?FName(TEXT("EmberFront")):Ground.Id,Ground.Origin,Radius,Ground.Direction,true,Progress);
            const auto Targets=Mode->Enemies;
            for(ARogueEnemy* Enemy:Targets)
            {
                if(!IsValid(Enemy)||Enemy->bDead||Ground.Hit.Contains(Enemy))continue;
                const float* CapturedDamage=Ground.bIsEcho?Ground.CapturedEchoDamage.Find(Enemy):nullptr;
                if(Ground.bIsEcho&&!CapturedDamage)continue;
                const float Distance=FVector::Dist2D(Ground.Origin,Enemy->GetActorLocation());
                bool InRange=false;
                if(Ring)InRange=Distance<=FMath::Max(Radius,PreviousRadius)+Enemy->CollisionRadius+24.f&&Distance>=FMath::Min(Radius,PreviousRadius)-Enemy->CollisionRadius-24.f;
                if(Fissure)InRange=ARogueHero::MeleeHitsTarget(Ground.Origin,Ground.Direction,Radius,45.f*Area,Enemy->GetActorLocation(),Enemy->CollisionRadius);
                if(Cone)InRange=RogueMasteryMotion::FrontTouches(Distance,Enemy->CollisionRadius,PreviousRadius,Radius,Ground.Width)&&ARogueHero::SwordHitsTarget(Ground.Origin,Ground.Direction,Ground.Radius,40.f,Enemy->GetActorLocation(),Enemy->CollisionRadius);
                if(!InRange||!ARogueHero::HasClearMeleePath(Mode,Ground.Origin,Enemy->GetActorLocation()))continue;
                if(Ring&&Distance>=Ground.Radius*.5f&&HasEvolution(Ground.Id,TEXT("Resonance")))
                {
                    Enemy->ApplySlow(.25f*(ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.35f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f),2.f);
                    MarkEvolutionTarget(URogueRunReport::PowerSource(Ground.Id),Enemy,2.f,.15f);
                }
                Ground.Hit.Add(Enemy);
                if(Cone)
                {
                    FGroundPower Echo;Echo.Id=Ground.Id;Echo.Origin=Echo.ReleaseOrigin=Ground.Origin;Echo.Direction=Ground.Direction;
                    Echo.Age=-.35f;Echo.Duration=.01f;Echo.Radius=Ground.Radius;Echo.bSecondary=Echo.bIsEcho=true;
                    HitEnemy(Enemy,Ground.Id,Ground.Damage,Ground.Origin,false,true,&Echo.CapturedEchoDamage);
                    if(!Echo.CapturedEchoDamage.IsEmpty())
                    {
                        // Coalesce one frame's targets while preserving per-root-hit delay.
                        auto* Pending=Followups.FindByPredicate([&](const FGroundPower& E){return E.Id==Ground.Id&&E.Origin==Ground.Origin&&E.Age==-.35f;});
                        if(Pending)Pending->CapturedEchoDamage.Append(Echo.CapturedEchoDamage);else Followups.Add(MoveTemp(Echo));
                    }
                }
                else HitEnemy(Enemy,Ground.Id,CapturedDamage?*CapturedDamage:Ground.Damage,Ground.Origin,Ground.bIsEcho,!Ground.bSecondary,Ground.bSecondary?nullptr:&Ground.CapturedEchoDamage);
                if(Mode->Phase!=ERoguePhase::Playing)return;
            }
        }
        if(Finished)
        {
            if(!Ground.bSecondary&&((Fissure&&HasEvolution(Ground.Id,TEXT("Aftershock")))||(Ring&&HasEvolution(Ground.Id,TEXT("ReturnWave")))))
            {
                auto& Echo=Followups.Add_GetRef(Ground);Echo.bSecondary=true;Echo.Hit.Reset();Echo.bReturning=Ring;Echo.bIsEcho=Fissure;
                if(!Echo.bIsEcho)Echo.Damage*=.5f;
                Echo.Age=Fissure?-.5f:0.f;Echo.VisualKey=FName(*FString::Printf(TEXT("GroundPower%u"),++GroundVisualSequence));
            }
            ARogueVFXSystem::SetMasteryPersistent(Mode,Ground.VisualKey,Ground.Id,Ground.Origin,Ground.Radius,Ground.Direction,false);
            if(Patch)ARogueVFXSystem::SetMasteryPersistent(Mode,GroundChildKey(Ground.VisualKey,TEXT("Outline")),TEXT("BloomOutline"),Ground.Origin,Ground.Radius,Ground.Direction,false);
            GroundPowers.RemoveAt(Index);
        }
    }
    for(auto& Echo:Followups)if(GroundPowers.Num()<32)GroundPowers.Add(MoveTemp(Echo));
}
