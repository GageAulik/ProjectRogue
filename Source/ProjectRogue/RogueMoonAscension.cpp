#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueVFX.h"

void ARogueProjectile::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    Super::ApplyWorldOffset(Offset,bWorldShift);
    if(bMoonScythe){MoonAscensionOrigin+=Offset;MoonAscensionDestination+=Offset;}
}

void ARogueProjectile::BeginMoonOrbit()
{
    MoonAscensionPhase=1;MoonAscensionAge=0.f;MoonAltitude=0.f;Damage=MoonRootDamage*.6f;
    const FVector Side=FVector::CrossProduct(FVector::UpVector,MoonAscensionDirection).GetSafeNormal2D();
    const float OrbitRadius=FMath::Max(55.f,Radius*1.8f);
    MoonAscensionOrigin=GetActorLocation()-Side*OrbitRadius;
    MoonOrbitAngle=FMath::Atan2(Side.Y,Side.X);HitEnemies.Reset();if(LineageHits)LineageHits->Reset();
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
        const float Step=FMath::Min(Left,1.f/60.f);Left-=Step;MoonAscensionAge+=Step;
        const FVector Start=GetActorLocation();FVector End=Start;bool bHits=false,bDone=false;
        if(MoonAscensionBranch==1)
        {
            const float Duration=1.2f*420.f/MoonOutboundSpeed;
            const float T=FMath::Clamp(MoonAscensionAge/FMath::Max(.15f,Duration),0.f,1.f);
            const float Angle=MoonOrbitAngle-T*4.f*PI;
            const float R=FMath::Lerp(FMath::Max(55.f,Radius*1.8f),Radius*.65f,T);
            End=MoonAscensionOrigin+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*R;
            bHits=true;bDone=T>=1.f;
            if(!ARogueHero::HasClearMeleePath(this,Start,End,Radius)){End=Start;bDone=true;bHits=false;}
        }
        else
        {
            const float SpeedFactor=420.f/MoonOutboundSpeed;
            const float Rise=.35f*SpeedFactor,Hold=.3f*SpeedFactor,Fall=.65f*SpeedFactor;
            const FVector Side=FVector::CrossProduct(FVector::UpVector,MoonAscensionDirection).GetSafeNormal2D();
            const FVector Crest=FMath::Lerp(MoonAscensionOrigin,MoonAscensionDestination,.45f);
            if(MoonAscensionAge<Rise)
            {
                const float T=MoonAscensionAge/FMath::Max(.001f,Rise);End=FMath::Lerp(MoonAscensionOrigin,Crest,T);
                MoonAltitude=120.f*T;MoonAscensionPhase=2;
            }
            else if(MoonAscensionAge<Rise+Hold)
            {
                const float T=(MoonAscensionAge-Rise)/FMath::Max(.001f,Hold);
                End=Crest+Side*(FMath::Sin(T*PI)*Radius);MoonAltitude=120.f;MoonAscensionPhase=3;
            }
            else
            {
                const float T=FMath::Clamp((MoonAscensionAge-Rise-Hold)/FMath::Max(.001f,Fall),0.f,1.f);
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
            MoonAltitude=0.f;MoonAscensionPhase=5;
            Damage=MoonRootDamage*(MoonAscensionBranch==2?1.6f:1.f);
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
