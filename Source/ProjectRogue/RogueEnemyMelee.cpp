#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueSpriteComponent.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"

int32 ARogueEnemy::GetCloseMeleePhase() const
{
    if(bDead)return 0;
    if(CloseMeleeImpactRemaining>0.f)return 2;
    return CloseMeleeRecoveryRemaining>0.f?3:0;
}

int32 ARogueEnemy::GetCloseMeleeVisualPhase() const
{
    // Main attacks retain their authored pose, including exposed recovery. The
    // independent contact hit still occurs; it never takes over that animation.
    if(!bCloseMeleeOwnsVisual||HasCommittedAttack()||EliteRecoveryRemaining>0.f||MinibossRecoveryRemaining>0.f||
        WardenRecoveryRemaining>0.f||DunesRecoveryRemaining>0.f||CausewayRecoveryRemaining>0.f||HoundRecoveryRemaining>0.f||bWardenNextVolleyPending)return 0;
    return GetCloseMeleePhase();
}

float ARogueEnemy::GetCloseMeleeProgress() const
{
    const int32 Phase=GetCloseMeleePhase();
    if(Phase==2)return FMath::Clamp(1.f-CloseMeleeImpactRemaining/.16f,0.f,1.f);
    const float Recovery=Kind==ShieldSkeletonKind?.75f:IsEliteKind(Kind)||IsMajorBossKind(Kind)?.6f:.45f;
    if(Phase==3)return FMath::Clamp(1.f-CloseMeleeRecoveryRemaining/(Recovery-.16f),0.f,1.f);
    return 0.f;
}

float ARogueEnemy::GetCloseMeleeRange() const
{return CollisionRadius+(Kind==ShieldSkeletonKind?26.f:50.f);}

bool ARogueEnemy::CloseMeleeContains(const FVector& Point) const
{
    return PointInCone(CloseMeleeOrigin,CloseMeleeAim,Point,GetCloseMeleeRange(),GetCloseMeleeHalfAngle())&&
        ARogueHero::HasClearMeleePath(this,CloseMeleeOrigin,Point,3.f);
}

bool ARogueEnemy::TickCloseMelee(float Dt,FVector& MoveDirection)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending||bDead)return false;
    Dt=FMath::Max(0.f,Dt);
    CloseMeleeCooldownRemaining=FMath::Max(0.f,CloseMeleeCooldownRemaining-Dt);
    CloseMeleeImpactRemaining=FMath::Max(0.f,CloseMeleeImpactRemaining-Dt);
    CloseMeleeRecoveryRemaining=FMath::Max(0.f,CloseMeleeRecoveryRemaining-Dt);
    if(Kind==ShieldSkeletonKind)ShieldMeleeRecoveryRemaining=CloseMeleeRecoveryRemaining;
    if(CloseMeleeRecoveryRemaining<=0.f)bCloseMeleeOwnsVisual=false;
    if(CloseMeleeCooldownRemaining>0.f||ShieldBreakStaggerRemaining>0.f||
        !Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f))return false;

    // Keep the existing ordinary trigger and actual shield strike reach. The
    // latter used to begin anticipation fourteen units outside its damage area.
    const float Trigger=Kind==ShieldSkeletonKind?GetCloseMeleeRange():CollisionRadius+36.f;
    const float HeroDistance=FVector::Dist2D(GetActorLocation(),Mode->Hero->GetActorLocation());
    FVector Target=Mode->Hero->GetActorLocation();ARogueSummon* TargetAlly=nullptr;
    bool bNear=Mode->Hero->Health>0.f&&HeroDistance<=Trigger;
    if(Mode->Summons)
        if(auto* Ally=Mode->Summons->FindNearestAlly(GetActorLocation(),Kind==ShieldSkeletonKind?CollisionRadius+20.f:Trigger))
            if(!bNear||FVector::DistSquared2D(GetActorLocation(),Ally->GetActorLocation())<FMath::Square(HeroDistance))
            {Target=Ally->GetActorLocation();TargetAlly=Ally;bNear=true;}
    if(!bNear||!ARogueHero::HasClearMeleePath(this,GetActorLocation(),Target,3.f))return false;

    const bool bHeavy=IsEliteKind(Kind)||IsMajorBossKind(Kind);
    CloseMeleeOrigin=GetActorLocation();CloseMeleeAim=(Target-CloseMeleeOrigin).GetSafeNormal2D();
    if(CloseMeleeAim.IsNearlyZero())CloseMeleeAim=EliteFacing.GetSafeNormal2D();
    if(CloseMeleeAim.IsNearlyZero())CloseMeleeAim=FVector::ForwardVector;
    if(!CloseMeleeContains(Target))return false;
    CloseMeleeCooldownRemaining=bHeavy?1.8f:1.4f;
    CloseMeleeImpactRemaining=.16f;
    CloseMeleeRecoveryRemaining=Kind==ShieldSkeletonKind?.75f:bHeavy?.6f:.45f;
    if(Kind==ShieldSkeletonKind)ShieldMeleeRecoveryRemaining=CloseMeleeRecoveryRemaining;
    const float Damage=ContactDamage*(IsRallied()?1.3f:1.f)*GetCausewaySupportMultiplier();
    if(TargetAlly)TargetAlly->ReceiveDamage(Damage);
    else Mode->Hero->ReceiveDamage(Damage,DamageSource(TEXT("Melee")));

    // No warning reservation, shared attack clock, or cast/projectile mutation.
    // When no special owns the body, begin on the authored strike frame now.
    bCloseMeleeOwnsVisual=!HasCommittedAttack()&&EliteRecoveryRemaining<=0.f&&MinibossRecoveryRemaining<=0.f&&
        WardenRecoveryRemaining<=0.f&&DunesRecoveryRemaining<=0.f&&CausewayRecoveryRemaining<=0.f&&HoundRecoveryRemaining<=0.f&&!bWardenNextVolleyPending&&
        (Sprite->GetAnimationState()!=ERogueAnimationState::Attack||Sprite->IsAnimationFinished());
    if(bCloseMeleeOwnsVisual)
    {
        Sprite->SetWorldFacing(CloseMeleeAim);
        const float Natural=Sprite->GetAnimationDuration(ERogueAnimationState::Attack);
        const float Strike=Sprite->GetAttackReleaseTime(Natural);
        const float TailFraction=FMath::Max(.1f,1.f-Strike/FMath::Max(.01f,Natural));
        const float Duration=CloseMeleeRecoveryRemaining/TailFraction;
        Sprite->PlayAnimation(ERogueAnimationState::Attack,true,Duration);
        Sprite->AdvanceAnimation(Sprite->GetAttackReleaseTime(Duration));
    }
    else ARogueVFXSystem::Impact(this,ERogueVFXSchool::Athena,Target,30.f);
    if(Kind==WhirlBatKind&&Formation.Role==ERogueEnemyFormationRole::BatSpiral&&Formation.DepartureAge<0.f)
    {Formation.DepartureAge=Formation.Age;Formation.DepartureRadius=FVector::Dist2D(GetActorLocation(),Formation.Anchor);Formation.Phase=ERogueEnemyFormationPhase::Departure;}
    return true;
}
