#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"

namespace
{
bool IsLivingCausewayEnemy(const ARogueEnemy* Enemy)
{
    return IsValid(Enemy)&&!Enemy->bDead&&Enemy->Health>0.f&&!Enemy->IsActorBeingDestroyed();
}

bool HasCausewaySupportPath(const ARogueEnemy* Source,const ARogueEnemy* Recipient,float Radius)
{
    const FVector From=Source->GetActorLocation(),To=Recipient->GetActorLocation();
    return FVector::DistSquared2D(From,To)<=FMath::Square(Radius)&&
        ARogueHero::HasClearMeleePath(Source,From,To,3.f);
}
}

float ARogueEnemy::GetCausewaySupportMultiplier() const
{
    if(!Mode||!IsLivingCausewayEnemy(this)||Kind<OathboundHopliteKind||Kind>EclipseHierophantKind||
        Kind==MourningIdolKind||IsCausewayConstruct())return 1.f;

    // Derive the nonstacking bonus from the living source on every hit. There
    // is no lingering buff to expire after the Idol dies or the ally leaves.
    for(const ARogueEnemy* Source:Mode->Enemies)
        if(IsLivingCausewayEnemy(Source)&&Source!=this&&Source->Kind==MourningIdolKind&&
            !Source->IsCausewayConstruct()&&Source->CausewayActiveRemaining>0.f&&
            HasCausewaySupportPath(Source,this,360.f))return 1.2f;
    return 1.f;
}

bool ARogueEnemy::HasCausewayCoordinatedGuard() const
{
    if(!Mode||!IsLivingCausewayEnemy(this)||Kind!=OathboundHopliteKind||IsCausewayConstruct())return false;
    for(const ARogueEnemy* Source:Mode->Enemies)
        if(IsLivingCausewayEnemy(Source)&&Source->Kind==PhalanxMarshalKind&&!Source->IsCausewayConstruct()&&
            Source->IsCausewayGuardRaised()&&HasCausewaySupportPath(Source,this,240.f))return true;
    return false;
}

float ARogueEnemy::GetCausewayArmorMultiplier(const FVector& AttackOrigin) const
{
    if(!IsLivingCausewayEnemy(this)||IsCausewayConstruct())return 1.f;
    if(Kind==OathboundHopliteKind&&IsCausewayGuardRaised()&&HasCausewayCoordinatedGuard()&&
        PointInCone(GetActorLocation(),EliteFacing,AttackOrigin,100000.f,EliteShieldHalfAngle))
        return .6f;

    // Titan armor opens throughout both committed attacks and immediate close
    // strikes. Its ordinary physical resistance is still resolved separately.
    if(Kind==GatebreakerTitanKind&&TelegraphRemaining<=0.f&&CausewayActiveRemaining<=0.f&&
        CausewayRecoveryRemaining<=0.f&&CloseMeleeImpactRemaining<=0.f&&CloseMeleeRecoveryRemaining<=0.f&&
        PointInCone(GetActorLocation(),EliteFacing,AttackOrigin,100000.f,70.f))return .5f;
    return 1.f;
}
