#include "RogueEnemy.h"
#include "RogueCausewayArt.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueWarningSigil.h"
#include "RogueSpriteComponent.h"
#include "RogueVFX.h"

ARogueEnemy* ARogueEnemy::SpawnCausewayConstruct(int32 ConstructRole,FVector Position,float Life)
{
    if(!Mode||bDead||IsCausewayConstruct()||CausewayConstructs.Num()>=(ConstructRole==1?1:2)||!ARogueArena::IsPositionClear(Position,22.f,this))return nullptr;
    auto* Construct=Mode->SpawnEnemy(MourningIdolKind,&Position);if(!Construct)return nullptr;
    Construct->CancelSpecialAttack();Construct->CausewayConstructRole=ConstructRole;Construct->CausewayConstructOwner=this;
    Construct->bCausewaySummoned=true;Construct->CausewayConstructLife=Life;
    Construct->CollisionRadius=22.f;Construct->Health=Construct->MaxHealth=45.f*FMath::Max(1.f,CausewayDifficulty);
    Construct->ContactDamage=Construct->MoveSpeed=0.f;Construct->AttackCountdown=BIG_NUMBER;
    Construct->CausewayArtSize=RogueCausewayArt::Configure(Construct->CausewayArt,Construct->GetCausewayArtName(),ConstructRole==1?54.f:64.f);
    Construct->bCausewayHasArt=!Construct->CausewayArtSize.IsNearlyZero();Construct->UpdateCausewayArt(0.f);
    CausewayConstructs.Add(Construct);return Construct;
}

void ARogueEnemy::TickCausewayConstruct(float Dt)
{
    if(!IsCausewayConstruct())return;
    CausewayConstructLife=FMath::Max(0.f,CausewayConstructLife-FMath::Max(0.f,Dt));
    if(CausewayConstructLife<=0.f||!CausewayConstructOwner.IsValid()||CausewayConstructOwner->bDead||CausewayConstructOwner->IsActorBeingDestroyed())Destroy();
}

void ARogueEnemy::PruneCausewayConstructWarnings()
{
    for(int32 I=0;I<CausewayFootprints.Num()&&I<AttackWarnings.Num();++I)
    {
        const auto& F=CausewayFootprints[I];
        if(F.bRequiresConstruct&&(!F.Construct.IsValid()||F.Construct->bDead||F.Construct->IsActorBeingDestroyed()))
            if(AttackWarnings[I].IsValid()){AttackWarnings[I]->Destroy();AttackWarnings[I].Reset();}
    }
}

bool ARogueEnemy::HasCausewayTether() const
{
    const auto* Anchor=CausewayTetherAnchor.Get();
    return Kind==ChainBearerKind&&CausewayActiveRemaining>0.f&&Mode&&Mode->Hero&&IsValid(Anchor)&&!Anchor->bDead&&!Anchor->IsActorBeingDestroyed()&&
        FVector::DistSquared2D(Anchor->GetActorLocation(),Mode->Hero->GetActorLocation())<=FMath::Square(260.f)&&
        ARogueHero::HasClearMeleePath(this,Anchor->GetActorLocation(),Mode->Hero->GetActorLocation(),3.f);
}

void ARogueEnemy::TickCausewayTether(float Dt)
{
    if(!HasCausewayTether())
    {
        if(CausewayTetherAnchor.IsValid())CausewayTetherAnchor->Destroy();
        CausewayTetherAnchor.Reset();PruneCausewayConstructWarnings();return;
    }
    // This short refresh never clears another slow. Breaking the anchor or
    // escaping its marked reach removes this source within a tenth of a second.
    Mode->Hero->ApplySlow(.25f,.1f);
    CausewayTetherVisualCountdown-=FMath::Max(0.f,Dt);
    if(CausewayTetherVisualCountdown<=0.f)
    {
        ARogueVFXSystem::Link(this,TEXT("ChainLightning"),CausewayTetherAnchor->GetActorLocation(),Mode->Hero->GetActorLocation(),8.f);
        CausewayTetherVisualCountdown=.12f;
    }
}

float ARogueEnemy::GetCausewayGazeExposure() const
{return Mode&&Mode->Hero?CausewayGazeExposure.FindRef(TWeakObjectPtr<AActor>(Mode->Hero.Get())):0.f;}

void ARogueEnemy::TickCausewayGaze(float Dt)
{
    if(!Mode||!Mode->Hero)return;
    const auto Gaze=[&](AActor* Target)
    {
        if(!IsValid(Target))return;
        if(!CausewayContainsPoint(Target->GetActorLocation())){CausewayGazeExposure.Remove(Target);return;}
        float& Exposure=CausewayGazeExposure.FindOrAdd(Target);
        // Stages are farther apart than the hero's ordinary .55s hit immunity.
        const int32 Before=FMath::Min(3,FMath::FloorToInt((Exposure+.00001f)/.6f));
        Exposure=FMath::Min(2.1f,Exposure+FMath::Max(0.f,Dt));
        const int32 After=FMath::Min(3,FMath::FloorToInt((Exposure+.00001f)/.6f));
        constexpr float DamageScale[]={.35f,.55f,.85f},Slow[]={.1f,.2f,.35f};
        if(After>Before)
        {
            // A hitch earns the same finite tiers. Coalesce them into one
            // ordinary hit instead of losing later calls to immunity created
            // within this same frame; existing dodge/immunity still rejects it.
            float Earned=0.f;for(int32 Beat=Before;Beat<After;++Beat)Earned+=DamageScale[Beat];
            const float Damage=ContactDamage*Earned*GetCausewaySupportMultiplier();
            if(Target==Mode->Hero)
            {
                const float HeroHealthBefore=Mode->Hero->Health;Mode->Hero->ReceiveDamage(Damage,DamageSource(TEXT("Gaze")));
                if(Mode->Hero->Health<HeroHealthBefore)Mode->Hero->ApplySlow(Slow[After-1],.65f);
            }
            else if(auto* Ally=Cast<ARogueSummon>(Target))Ally->ReceiveDamage(Damage);
            for(auto& Warning:AttackWarnings)if(auto* Sigil=Cast<ARogueWarningSigil>(Warning.Get()))Sigil->ShowActiveImpact();
        }
    };
    Gaze(Mode->Hero);
    if(Mode->Summons)for(ARogueSummon* Ally:Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive())Gaze(Ally);
}
