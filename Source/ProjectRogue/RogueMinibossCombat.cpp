#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSummonNavigation.h"
#include "RogueSpriteComponent.h"
#include "RogueProjectile.h"
#include "RogueVFX.h"
#include "RogueAudio.h"

FString ARogueEnemy::GetMinibossAttackName() const
{
    if(Kind!=MinibossKind||bDead)return FString();
    if(MinibossRecoveryRemaining>0.f)return TEXT("ASTERION IS EXPOSED / Strike now");
    if(TelegraphRemaining>0.f||MinibossActiveRemaining>0.f)
        return MinibossAttack==0?TEXT("HORNBREAKER / Step out of his path"):TEXT("LABYRINTH STOMP / Move close or beyond the ring");
    return TEXT("The Exiled Bull takes his measure");
}

void ARogueEnemy::BeginMinibossWarning()
{
    ResetMinibossApproach();
    MinibossAttack=MinibossPattern%2;
    MinibossOrigin=GetActorLocation();
    MinibossAim=(Mode->Hero->GetActorLocation()-MinibossOrigin).GetSafeNormal2D();
    if(MinibossAim.IsNearlyZero())MinibossAim=FVector::ForwardVector;
    TelegraphTarget=MinibossOrigin+MinibossAim*AsterionChargeLength;
    TelegraphRemaining=MinibossAttack==0?1.25f:1.35f;
    BeginWarningCast();
    const FLinearColor Color(.95f,.39f,.13f,.7f);
    if(MinibossAttack==0)
        AddLaneWarning(MinibossOrigin,MinibossOrigin+MinibossAim*AsterionChargeLength,AsterionChargeHalfWidth,TelegraphRemaining,Color,true);
    else
    {
        AddRingWarning(MinibossOrigin,AsterionStompInnerRadius,AsterionStompOuterRadius,TelegraphRemaining,Color);
    }
    FRogueAudio::Play(this,MinibossAttack==0?TEXT("AsterionChargeWarn"):TEXT("AsterionStompWarn"));
}

void ARogueEnemy::ReleaseMinibossAttack()
{
    CompleteWarningCast(true);
    MinibossHitVictims.Reset();
    MinibossActiveRemaining=MinibossAttack==0?.6f:1.f;
    MinibossWaveRadius=MinibossPreviousWaveRadius=AsterionStompInnerRadius;
    if(MinibossAttack==1)ARogueVFXSystem::Impact(this,ERogueVFXSchool::Ares,MinibossOrigin,180.f);
}

void ARogueEnemy::FinishMinibossAttack()
{
    ResetMinibossApproach();
    MinibossActiveRemaining=0.f;MinibossRecoveryRemaining=1.85f;AttackCountdown=1.85f;
    ++MinibossPattern;
    for(auto& Warning:AttackWarnings)if(Warning.IsValid())Warning->Destroy();AttackWarnings.Reset();
}

void ARogueEnemy::ResetMinibossApproach()
{
    MinibossApproachRoute.Reset();MinibossApproachGoal=FVector::ZeroVector;MinibossApproachRepathRemaining=0.f;
}

void ARogueEnemy::TickMinibossApproach(float DeltaSeconds)
{
    const FVector Position=GetActorLocation(),HeroGoal=Mode->Hero->GetActorLocation();
    MinibossApproachRepathRemaining=FMath::Max(0.f,MinibossApproachRepathRemaining-DeltaSeconds);
    const bool GoalMoved=FVector::DistSquared2D(HeroGoal,MinibossApproachGoal)>FMath::Square(140.f);
    // Local searches are bounded to 225 cells / 1,024 edges and cached. Even a
    // rapidly moving goal cannot trigger a fresh search every simulation tick.
    if(MinibossApproachRepathRemaining<=0.f||(GoalMoved&&MinibossApproachRepathRemaining<=.45f))
    {
        MinibossApproachGoal=HeroGoal;MinibossApproachRepathRemaining=.7f;
        FVector Waypoint=ARogueArena::FindGroundSteeringTarget(Position,HeroGoal,CollisionRadius,this);
        Waypoint=Position+(Waypoint-Position).GetClampedToMaxSize2D(480.f);
        const auto Clear=[this](const FVector& A,const FVector& B)
        {return RogueSummonNavigation::ClearSegment(A,B,CollisionRadius,this);};
        RogueSummonNavigation::FindRoute(Position,Waypoint,Clear,MinibossApproachRoute);
    }
    while(!MinibossApproachRoute.IsEmpty()&&FVector::DistSquared2D(Position,MinibossApproachRoute[0])<FMath::Square(1.f))
        MinibossApproachRoute.RemoveAt(0);
    if(MinibossApproachRoute.IsEmpty())return;
    const FVector Delta=MinibossApproachRoute[0]-Position;
    const double Travel=FMath::Min(Delta.Size2D(),double(MoveSpeed*(1.f-GetMovementSlow())*FMath::Min(.1f,DeltaSeconds)));
    const FVector Desired=Position+Delta.GetSafeNormal2D()*Travel;
    const FVector Resolved=ARogueArena::ResolveMovement(Position,Desired,CollisionRadius,this);
    // Sequential water/prop projection can otherwise push a wide body into
    // their shared corner. Keep the last legal point and refresh the route.
    if(!RogueSummonNavigation::ClearSegment(Position,Resolved,CollisionRadius,this)||
       !ARogueArena::IsPositionClear(Resolved,CollisionRadius,this))
    {
        MinibossApproachRoute.Reset();MinibossApproachRepathRemaining=FMath::Min(MinibossApproachRepathRemaining,.15f);return;
    }
    SetActorLocation(Resolved);
}

void ARogueEnemy::TickMinibossAttack(float DeltaSeconds,const FVector& ToHero,FVector& MoveDirection)
{
    MoveDirection=FVector::ZeroVector;
    if(MinibossRecoveryRemaining>0.f)
    {MinibossRecoveryRemaining=FMath::Max(0.f,MinibossRecoveryRemaining-DeltaSeconds);return;}
    if(TelegraphRemaining>0.f)
    {
        TelegraphRemaining=FMath::Max(0.f,TelegraphRemaining-DeltaSeconds);
        if(TelegraphRemaining<=0.f)ReleaseMinibossAttack();
        return;
    }
    if(MinibossActiveRemaining>0.f)
    {
        const float Dt=FMath::Min(DeltaSeconds,MinibossActiveRemaining);
        const float BeforeWave=MinibossWaveRadius;
        MinibossPreviousWaveRadius=BeforeWave;
        FVector Start=GetActorLocation(),End=Start;
        bool bBlocked=false;
        if(MinibossAttack==0)
        {
            const FVector Displacement=MinibossAim*(AsterionChargeLength/.6f)*Dt;
            const int32 Steps=FMath::Clamp(FMath::CeilToInt(Displacement.Size2D()/14.f),1,64);
            for(int32 I=0;I<Steps;++I)
            {
                const FVector Intended=End+Displacement/Steps;
                const FVector Clear=ARogueArena::ResolveMovement(Intended,Intended,CollisionRadius,this);
                // Stop against terrain instead of sliding outside the warned corridor.
                if(!Clear.Equals(Intended,.5f)){bBlocked=true;break;}
                End=Intended;
            }
            SetActorLocation(End);
        }
        else
            MinibossWaveRadius=FMath::Lerp(AsterionStompInnerRadius,AsterionStompOuterRadius,1.f-(MinibossActiveRemaining-Dt));
        const auto Hit=[&](AActor* Actor,float Radius)
        {
            if(!IsValid(Actor)||MinibossHitVictims.Contains(Actor))return;
            const FVector Position=Actor->GetActorLocation();
            bool InShape=false;
            if(MinibossAttack==0)
            {
                float Fraction=0.f;
                InShape=ARogueProjectile::SegmentHitsCircle(Start,End,Position,AsterionChargeHalfWidth+Radius,Fraction);
            }
            else
            {
                const float Distance=FVector::Dist2D(Position,MinibossOrigin);
                InShape=Distance+Radius>=AsterionStompInnerRadius && Distance+Radius>=BeforeWave-23.f && Distance-Radius<=FMath::Min(AsterionStompOuterRadius,MinibossWaveRadius+23.f);
            }
            const FVector Origin=MinibossAttack==0?End:MinibossOrigin;
            if(!InShape||!ARogueHero::HasClearMeleePath(this,Origin,Position,3.f))return;
            MinibossHitVictims.Add(Actor);
            const float Damage=ContactDamage*(MinibossAttack==0?1.35f:1.1f);
            if(Actor==Mode->Hero)Mode->Hero->ReceiveDamage(Damage,DamageSource(MinibossAttack==0?TEXT("Hornbreaker"):TEXT("LabyrinthStomp")));
            else if(auto* Ally=Cast<ARogueSummon>(Actor))Ally->ReceiveDamage(Damage);
        };
        Hit(Mode->Hero,24.f);
        if(Mode->Phase==ERoguePhase::Playing&&Mode->Summons)
            for(ARogueSummon* Ally:Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive())Hit(Ally,20.f);
        MinibossActiveRemaining=FMath::Max(0.f,MinibossActiveRemaining-Dt);
        if(bBlocked||MinibossActiveRemaining<=0.f)FinishMinibossAttack();
        return;
    }
    if(AttackCountdown<=0.f&&Mode->Hero->IsPointInCombatView(GetActorLocation(),35.f)&&
        Mode->TryBeginEnemyAttack(this,MinibossPattern%2==0?1.85f:2.35f,true))
    {BeginMinibossWarning();return;}
    // Slow, harmless approach gives close-range builds time to settle beside him.
    if(ToHero.SizeSquared2D()>FMath::Square(215.f))
        TickMinibossApproach(DeltaSeconds);
}
