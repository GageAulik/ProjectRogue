#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueVFX.h"

void ARogueProjectile::AssignMoonVolleyTargets(TArrayView<ARogueProjectile*> Volley,const FVector& Aim)
{
    auto Reservations=MakeShared<TArray<TWeakObjectPtr<ARogueProjectile>>>();
    for(auto* Blade:Volley)if(IsValid(Blade)){Reservations->Add(Blade);Blade->MoonTarget.Reset();}
    for(int32 I=0;I<Volley.Num();++I)if(auto* Blade=Volley[I];IsValid(Blade))
    {
        Blade->MoonVolley=Reservations;Blade->MoonVolleyIndex=I;Blade->MoonVolleyCount=Volley.Num();
        Blade->MoonAscensionDirection=Aim.GetSafeNormal2D();Blade->AcquireMoonTarget();
        if(Blade->MoonAscensionBranch==2)Blade->MoonAscensionDestination=Blade->MoonTargetPoint();
    }
    // Give blades sharing scarce targets different approach arcs. No acquired
    // projectile is discarded and no launch is delayed to fake extra count.
    for(auto* Blade:Volley)if(IsValid(Blade))
    {
        int32 Count=0,Index=0;
        for(auto* Other:Volley)if(IsValid(Other)&&Other->MoonTarget==Blade->MoonTarget)
        {if(Other==Blade)Index=Count;++Count;}
        Blade->MoonApproachLane=float(Index)-float(Count-1)*.5f;
    }
}

void ARogueProjectile::AcquireMoonTarget()
{
    MoonSeekRemaining=.12f;MoonTarget.Reset();if(!Mode)return;
    TMap<ARogueEnemy*,int32> Reserved;
    TArray<TPair<FVector,float>,TInlineAllocator<8>> Landings;
    if(MoonVolley)for(const auto& Entry:*MoonVolley)
        if(auto* Blade=Entry.Get();IsValid(Blade)&&Blade!=this&&!Blade->bMoonReturning&&Blade->MoonTarget.IsValid())
        {
            ++Reserved.FindOrAdd(Blade->MoonTarget.Get());
            if(MoonAscensionBranch==2&&!Blade->IsActorBeingDestroyed()&&!Blade->MoonTarget->bDead)
                Landings.Emplace(Blade->MoonAscensionPhase>=4?Blade->MoonAscensionDestination:Blade->MoonTargetPoint(),Blade->Radius*2.f);
        }
    float Best=MAX_flt,LeastOverlap=MAX_flt;int32 LeastReserved=MAX_int32;TSet<ARogueEnemy*> Seen;
    for(ARogueEnemy* Enemy:Mode->Enemies)
    {
        if(!IsValid(Enemy)||Enemy->bDead||Seen.Contains(Enemy)||(MoonAscensionPhase==0&&HasHit(Enemy)))continue;Seen.Add(Enemy);
        const FVector Delta=Enemy->GetActorLocation()-GetActorLocation();const float Distance=Delta.Size2D();
        if(Distance>MaximumTravelDistance||FVector::DistSquared2D(MoonAscensionOrigin,Enemy->GetActorLocation())>FMath::Square(MaximumTravelDistance*1.25f))continue;
        if(!ARogueHero::HasClearMeleePath(this,GetActorLocation(),Enemy->GetActorLocation(),3.f))continue;
        const float Alignment=FVector::DotProduct(Delta.GetSafeNormal2D(),MoonAscensionDirection);
        // Reservations dominate proximity; facing breaks ties, but enemies
        // behind a moving target remain eligible for a smooth reacquisition.
        const int32 Reservations=Reserved.FindRef(Enemy);
        const float Score=Reservations*100000.f+Distance+(1.f-Alignment)*MaximumTravelDistance;
        float Overlap=0.f;
        if(MoonAscensionBranch==2)
        {
            // Separate the actual landing footprints, not just their target
            // identities. Preserve every blade when targets or space are scarce.
            const FVector Landing=MoonAscensionOrigin+(Enemy->GetActorLocation()-MoonAscensionOrigin).GetClampedToMaxSize2D(MaximumTravelDistance);
            for(const auto& Other:Landings)
                Overlap+=FMath::Max(0.f,1.f-float(FVector::Dist2D(Landing,Other.Key))/(Radius*2.f+Other.Value));
        }
        const bool BetterLanding=Reservations<LeastReserved||(Reservations==LeastReserved&&
            (Overlap<LeastOverlap-KINDA_SMALL_NUMBER||(FMath::IsNearlyEqual(Overlap,LeastOverlap)&&Score<Best)));
        if(MoonAscensionBranch==2?BetterLanding:Score<Best)
        {Best=Score;LeastReserved=Reservations;LeastOverlap=Overlap;MoonTarget=Enemy;}
    }
}

FVector ARogueProjectile::MoonTargetPoint() const
{
    if(auto* Enemy=MoonTarget.Get();IsValid(Enemy)&&!Enemy->bDead)
        return MoonAscensionOrigin+(Enemy->GetActorLocation()-MoonAscensionOrigin).GetClampedToMaxSize2D(MaximumTravelDistance);
    return MoonAscensionOrigin+MoonAscensionDirection*MaximumTravelDistance;
}

void ARogueProjectile::UpdateMoonSeeking(float Dt)
{
    if(bMoonReturning)return;
    MoonSeekRemaining-=FMath::Max(0.f,Dt);
    if(!MoonTarget.IsValid()||MoonTarget->bDead||(!MoonAscensionBranch&&HasHit(MoonTarget.Get())))AcquireMoonTarget();
    if(!MoonTarget.IsValid())return;
    const FVector Delta=MoonTarget->GetActorLocation()-GetActorLocation();
    const FVector Side=FVector::CrossProduct(FVector::UpVector,MoonAscensionDirection);
    const float Approach=FMath::Clamp((float(Delta.Size2D())-Radius*1.8f)/FMath::Max(1.f,MaximumTravelDistance*.6f),0.f,1.f);
    const float Lane=FMath::Atan(MoonApproachLane*.65f)*Radius*2.2f*Approach;
    const FVector Desired=(Delta+Side*Lane).GetSafeNormal2D();
    if(Desired.IsNearlyZero())return;
    const float Current=FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y,Velocity.X));
    const float TargetAngle=FMath::RadiansToDegrees(FMath::Atan2(Desired.Y,Desired.X));
    const float Angle=FMath::DegreesToRadians(FMath::FixedTurn(Current,TargetAngle,240.f*FMath::Max(0.f,Dt)));
    Velocity=FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*MoonOutboundSpeed;
}

void ARogueProjectile::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    Super::ApplyWorldOffset(Offset,bWorldShift);
    if(bMoonScythe){MoonAscensionOrigin+=Offset;MoonAscensionDestination+=Offset;}
}

void ARogueProjectile::BeginMoonOrbit()
{
    MoonAscensionPhase=1;MoonAscensionAge=0.f;MoonAltitude=0.f;MoonOrbitPass=0;Damage=MoonRootDamage;
    const FVector Side=FVector::CrossProduct(FVector::UpVector,MoonAscensionDirection).GetSafeNormal2D();
    const float OrbitRadius=FMath::Max(55.f,Radius*1.8f);
    MoonAscensionOrigin=MoonTarget.IsValid()&&!MoonTarget->bDead?MoonTarget->GetActorLocation():GetActorLocation()-Side*OrbitRadius;
    const FVector Offset=(GetActorLocation()-MoonAscensionOrigin).GetSafeNormal2D();
    MoonOrbitAngle=FMath::Atan2(Offset.IsNearlyZero()?Side.Y:Offset.Y,Offset.IsNearlyZero()?Side.X:Offset.X);
    HitEnemies.Reset();if(LineageHits)LineageHits->Reset();
}

void ARogueProjectile::HitMoonAscensionSegment(const FVector& Start,const FVector& End)
{
    if(!Mode)return;
    const auto Candidates=Mode->Enemies;
    for(ARogueEnemy* Enemy:Candidates)
    {
        if(!IsValid(Enemy)||Enemy->bDead||HasHit(Enemy)||Mode->Phase!=ERoguePhase::Playing)continue;
        float Fraction=0.f;
        if(!SegmentHitsCircle(Start,End,Enemy->GetActorLocation(),Radius+Enemy->CollisionRadius,Fraction))continue;
        const FVector Impact=FMath::Lerp(Start,End,Fraction);
        if(!ARogueArena::IsPositionClear(Impact,Radius,this,false,true)||!ARogueHero::HasClearMeleePath(this,Impact,Enemy->GetActorLocation(),3.f))continue;
        HitEnemies.Add(Enemy);if(LineageHits)LineageHits->Add(Enemy);
        ApplyWeaponDebuff(Enemy);
        const FVector Direction=(End-Start).GetSafeNormal2D();
        Enemy->TakeTypedHitFrom(Impact-Direction*(Radius+Enemy->CollisionRadius+1.f),MakeDamageHit());
        ARogueVFXSystem::Impact(this,ERogueVFXSchool::Demeter,Impact,38.f);
    }
}

bool ARogueProjectile::TickMoonAscension(float Dt)
{
    if(!bMoonScythe||!MoonAscensionBranch||bMoonReturning||MoonAscensionPhase==0)return false;
    // Fixed short movement sweeps keep the curved paths independent of frame rate.
    float Left=FMath::Max(0.f,Dt);
    while(Left>KINDA_SMALL_NUMBER&&!IsActorBeingDestroyed()&&Mode&&Mode->Phase==ERoguePhase::Playing)
    {
        const float SpeedFactor=420.f/MoonOutboundSpeed*MoonPhaseTempo;
        const float Step=FMath::Min(Left,FMath::Max(.000001f,FMath::Min(1.f/60.f,SpeedFactor/40.f)));
        Left-=Step;MoonAscensionAge+=Step;
        const FVector Start=GetActorLocation();FVector End=Start;bool bHits=false,bDone=false;
        if(MoonAscensionBranch==1)
        {
            const float Duration=1.15f*SpeedFactor;
            const float T=FMath::Clamp(MoonAscensionAge/FMath::Max(.000001f,Duration),0.f,1.f);
            if(!MoonTarget.IsValid()||MoonTarget->bDead)AcquireMoonTarget();
            if(MoonTarget.IsValid())MoonAscensionOrigin+=(MoonTarget->GetActorLocation()-MoonAscensionOrigin).GetClampedToMaxSize2D(MoonOutboundSpeed*Step);
            const int32 Pass=FMath::Min(2,FMath::FloorToInt(T*3.f));
            if(Pass!=MoonOrbitPass){MoonOrbitPass=Pass;HitEnemies.Reset();if(LineageHits)LineageHits->Reset();}
            const float Angle=MoonOrbitAngle-T*6.f*PI;
            const float R=FMath::Lerp(FMath::Max(45.f,Radius*1.35f),Radius*.6f,T);
            End=MoonAscensionOrigin+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*R;
            bHits=true;bDone=T>=1.f;
            if(!ARogueHero::HasClearMeleePath(this,Start,End,Radius)){End=Start;bDone=true;bHits=false;}
        }
        else
        {
            const float Rise=.35f*SpeedFactor,Hold=.3f*SpeedFactor,Fall=.65f*SpeedFactor;
            const bool CommitDescent=MoonAscensionAge>=Rise+Hold&&MoonAscensionPhase<4;
            if(MoonAscensionAge<Rise+Hold||CommitDescent)
            {
                if(!MoonTarget.IsValid()||MoonTarget->bDead)AcquireMoonTarget();
                if(MoonTarget.IsValid())
                {
                    // Revalidate on the boundary too: an enemy can die during
                    // the last hold step. Once falling, the landing stays fixed.
                    if(CommitDescent)MoonAscensionDestination=MoonTargetPoint();
                    else MoonAscensionDestination+=(MoonTargetPoint()-MoonAscensionDestination).GetClampedToMaxSize2D(MoonOutboundSpeed*Step*1.5f);
                }
            }
            const FVector Side=FVector::CrossProduct(FVector::UpVector,MoonAscensionDirection).GetSafeNormal2D();
            const FVector Crest=FMath::Lerp(MoonAscensionOrigin,MoonAscensionDestination,.45f)+
                Side*(FMath::Atan(MoonApproachLane*.65f)*Radius*2.2f);
            if(MoonAscensionAge<Rise)
            {
                const float T=MoonAscensionAge/FMath::Max(.000001f,Rise);End=FMath::Lerp(MoonAscensionOrigin,Crest,T);
                MoonAltitude=120.f*T;MoonAscensionPhase=2;
            }
            else if(MoonAscensionAge<Rise+Hold)
            {
                const float T=(MoonAscensionAge-Rise)/FMath::Max(.000001f,Hold);
                End=Crest+Side*(FMath::Sin(T*PI)*Radius);MoonAltitude=120.f;MoonAscensionPhase=3;
            }
            else
            {
                const float T=FMath::Clamp((MoonAscensionAge-Rise-Hold)/FMath::Max(.000001f,Fall),0.f,1.f);
                End=FMath::Lerp(Crest,MoonAscensionDestination,T);MoonAltitude=120.f*(1.f-T);
                MoonAscensionPhase=4;bHits=T>=.25f;bDone=T>=1.f;
                if(bHits&&!ARogueHero::HasClearMeleePath(this,Start,End,Radius)){End=Start;bHits=false;bDone=true;}
            }
        }
        Velocity=(End-Start)/FMath::Max(.001f,Step);
        if(bHits)HitMoonAscensionSegment(Start,End);
        SetActorLocation(End);UpdateMoonScytheVisual(Step);
        if(bDone)
        {
            if(MoonAscensionBranch==2&&bHits)
            {
                // The landing burst is a separate earned hit, centered on the
                // actual grounded crescent rather than its former target.
                HitEnemies.Reset();if(LineageHits)LineageHits->Reset();Damage=MoonRootDamage*1.8f;
                const float SavedRadius=Radius;Radius*=2.f;HitMoonAscensionSegment(End,End);Radius=SavedRadius;
                ARogueVFXSystem::PlayPower(this,TEXT("MoonScythe"),End,Radius*2.f,MoonAscensionDirection);
            }
            MoonAltitude=0.f;MoonAscensionPhase=5;
            Damage=MoonRootDamage;
            if(bMoonReturnEnabled)
            {
                BeginMoonReturn();if(Left>KINDA_SMALL_NUMBER)Tick(Left);
            }
            else Destroy();
            break;
        }
    }
    return true;
}
