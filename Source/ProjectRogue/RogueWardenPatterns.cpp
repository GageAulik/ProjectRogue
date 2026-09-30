#include "RogueWardenPatterns.h"
#include "RogueRotation.h"

int32 RogueWardenPatterns::AttackForBeat(int32 Phase,int32 Beat)
{
    // Keep the established opening seal and the phase-two wake, but put a
    // projectile sequence between every subsequent ground strike.
    static constexpr int32 First[]={Seals,Tithe,AimedBurst,Spiral};
    static constexpr int32 Second[]={Spiral,Tithe,Wake,AimedBurst,Spiral,Seals};
    static constexpr int32 Third[]={Seals,Spiral,Tithe,AimedBurst,Wake,Spiral};
    Beat=FMath::Max(0,Beat);
    return Phase<=1?First[Beat%UE_ARRAY_COUNT(First)]:Phase==2?Second[Beat%UE_ARRAY_COUNT(Second)]:Third[Beat%UE_ARRAY_COUNT(Third)];
}

int32 RogueWardenPatterns::VolleyCount(int32 Attack,int32 Phase)
{
    if(Attack==Tithe)return FMath::Clamp(Phase,1,3)+1;
    if(Attack==Spiral)return Phase>=3?8:6;
    return Attack==AimedBurst?3:1;
}

float RogueWardenPatterns::WarningDuration(int32 Attack,int32 Phase,int32 Volley)
{
    if(Attack==Seals)return 1.3f;
    if(Attack==Wake)return 1.4f;
    if(Volley==0)return Attack==Spiral?1.4f:Attack==AimedBurst?1.15f:1.25f;
    if(Attack==Tithe)return Phase>=3?.8f:.9f;
    return Attack==Spiral?.55f:.65f;
}

RogueWardenPatterns::FVolley RogueWardenPatterns::BuildVolley(int32 Attack,int32 Phase,int32 Volley,
    FVector CommittedAim,FVector PassageAim,int32 ExtraProjectiles)
{
    FVolley Result;
    const FVector Aim=CommittedAim.GetSafeNormal2D();
    const FVector Gap=PassageAim.GetSafeNormal2D();
    if(Aim.IsNearlyZero()||Volley<0||Volley>=VolleyCount(Attack,Phase))return Result;
    ExtraProjectiles=FMath::Clamp(ExtraProjectiles,0,3);
    const bool bPassage=Attack==Tithe||Attack==Spiral;
    const auto Add=[&](float Angle)
    {
        for(int32 Extra=0;Extra<=ExtraProjectiles;++Extra)
        {
            const FVector Direction=Aim.RotateAngleAxis(Angle+(Extra-ExtraProjectiles*.5f)*6.f,FVector::UpVector);
            // Apply the cutout AFTER challenge multishot so it never quietly fills
            // the safe corridor. The warning and projectile consume this same list.
            if(bPassage&&!Gap.IsNearlyZero()&&FVector::DotProduct(Direction,Gap)>=FMath::Cos(FMath::DegreesToRadians(PassageHalfAngle)))continue;
            if(!Result.Directions.ContainsByPredicate([&](FVector Existing){return Existing.Equals(Direction,.001f);}))Result.Directions.Add(Direction);
        }
    };
    if(Attack==Tithe)
    {
        Result.Speed=330.f+Phase*20.f;
        const int32 Count=20+FMath::Clamp(Phase-1,0,2)*4;
        for(int32 Shot=0;Shot<Count;++Shot)Add(RogueRotation::CounterClockwise(Shot*360.f/Count+Volley*9.f));
    }
    else if(Attack==Spiral)
    {
        Result.Speed=Phase>=3?390.f:365.f;
        // Two three-shot arms turn counterclockwise. Eight discrete releases
        // describe a readable spiral without steering already-fired projectiles.
        const float Sweep=42.f+RogueRotation::CounterClockwise(Volley*22.f);
        for(int32 Arm=0;Arm<2;++Arm)for(int32 Shot=-1;Shot<=1;++Shot)Add(Sweep+Arm*180.f+Shot*12.f);
        // Final phase overlays two sparse expanding rings within this sequence;
        // both respect the same fixed, reachable passage as the sweeping arms.
        if(Phase>=3&&(Volley==0||Volley==4))
            for(int32 Shot=0;Shot<16;++Shot)Add(RogueRotation::CounterClockwise(Shot*22.5f+Volley*9.f));
    }
    else if(Attack==AimedBurst)
    {
        Result.Speed=440.f;
        for(int32 Shot=-1;Shot<=1;++Shot)Add(Shot*(Phase>=3?14.f:11.f));
    }
    return Result;
}

FVector RogueWardenPatterns::FindPassagePoint(FVector Origin,FVector Player,float MoveBudget,
    TFunctionRef<bool(const FVector&,const FVector&)> CanWalk)
{
    FVector Delta=Player-Origin;Delta.Z=0.f;
    if(Delta.IsNearlyZero())return Player;
    // Prefer a nearby CCW opening. A bridge or water bank may instead require
    // holding the current lane: a full-radius reachable route beats symmetry.
    for(float Angle:{-38.f,38.f,-26.f,26.f,-14.f,14.f,0.f})
    {
        const FVector Candidate=Origin+Delta.RotateAngleAxis(Angle,FVector::UpVector);
        if(FVector::DistSquared2D(Player,Candidate)<=FMath::Square(FMath::Max(0.f,MoveBudget))&&CanWalk(Player,Candidate))return Candidate;
    }
    return Player;
}
