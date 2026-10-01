#include "RogueEnemy.h"
#include "RogueAudio.h"
#include "RogueGameMode.h"
#include "RogueEncounterDirector.h"
#include "RogueHero.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "RogueWarningSigil.h"

bool ARogueEnemy::IsShieldRaised() const
{return IsCausewayGuardRaised()||(!bDead&&((Kind==4&&EliteRecoveryRemaining<=0.f)||((Kind==DuneHopliteKind||Kind==SpearCommanderKind)&&DunesRecoveryRemaining<=0.f)));}

bool ARogueEnemy::IsRallied() const
{return RallyRemaining>0.f&&RallySource.IsValid()&&!RallySource->bDead&&RallySource->EliteActiveRemaining>0.f;}

void ARogueEnemy::TakeHitFrom(const FVector& AttackOrigin,float Amount,bool bPhysical,float BleedDPS,bool bFromSummon,
    FName SourceId,FName SecondaryBleedSource,float SecondaryBleedDPS,bool bCritical)
{
    FRogueDamageHit Hit=RogueDamage::LegacyHit(Amount,bPhysical,SourceId,bFromSummon);
    Hit.BleedDPS=BleedDPS;Hit.SecondaryBleedSource=SecondaryBleedSource;Hit.SecondaryBleedDPS=SecondaryBleedDPS;Hit.bCritical=bCritical;
    Hit.Delivery|=ERogueDamageDelivery::Melee;
    TakeTypedHitFrom(AttackOrigin,Hit);
}

FString ARogueEnemy::GetEliteAttackName() const
{
    if(IsDunesKind(Kind))return GetDunesAttackName();
    if(Kind==4) return EliteRecoveryRemaining>0.f?TEXT("SHIELD LOWERED / Strike now"):TEXT("BRONZE BULWARK / Flank its shield");
    if(Kind==10) return TEXT("FISSURE LANES / Leave the marked paths");
    if(Kind==11) return TEXT("ORACLE'S RALLY / Defeat the commander");
    return FString();
}

void ARogueEnemy::ReleaseEliteAttack()
{
    CompleteWarningCast(Kind==10||Kind==11);
    if(Kind==4)
    {
        const auto InBash=[this](FVector P){return PointInCone(EliteOrigin,EliteFacing,P,EliteBashRange,EliteBashHalfAngle)&&ARogueHero::HasClearMeleePath(this,EliteOrigin,P,3.f);};
        if(InBash(Mode->Hero->GetActorLocation())) Mode->Hero->ReceiveDamage(ContactDamage*1.6f,DamageSource(TEXT("BulwarkBash")));
        if(Mode->Summons) for(ARogueSummon* Ally:Mode->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive()&&InBash(Ally->GetActorLocation())) Ally->ReceiveDamage(ContactDamage*1.6f);
        ARogueVFXSystem::Impact(this,ERogueVFXSchool::Athena,EliteOrigin+EliteFacing*130.f,130.f);
        EliteRecoveryRemaining=1.65f;AttackCountdown=4.1f;
    }
    else if(Kind==10)
    {
        EliteActiveRemaining=2.1f;ElitePulseRemaining=0.f;AttackCountdown=6.4f;

    }
    else if(Kind==11)
    {
        EliteActiveRemaining=5.f;ElitePulseRemaining=0.f;AttackCountdown=8.5f;

        // A commander brings at most six reinforcements over its entire life.
        // Recycling and repeated rallies never reset that budget.
        for(int32 Side=-1;Side<=1&&CommanderReinforcements<6;Side+=2)
        {
            const FVector P=GetActorLocation()+FVector(0,Side*135.f,0);
            if(FVector::DistSquared2D(P,Mode->Hero->GetActorLocation())<FMath::Square(150.f)||!ARogueArena::ResolveMovement(P,P,35.f,this).Equals(P,.5f)) continue;
            const int32 Support=RogueEncounterDirector::AvailableSupportKind(CommanderReinforcements%2?7:1,Mode->RunTime);
            if(Mode->SpawnEnemy(Support,&P)) ++CommanderReinforcements;
        }
    }
}

void ARogueEnemy::PulseEliteEffect()
{
    if(Kind==10)
    {
        // Essential presentation follows the actual pulse, including its first
        // post-release tick. This does not advance damage or depend on VFX settings.
        for(auto& Warning:AttackWarnings)
            if(auto* Effect=Cast<ARogueWarningSigil>(Warning.Get()))Effect->ShowActiveImpact();
        const auto InLane=[this](const FVector& P,float Radius)
        {
            for(const FVector& Center:EliteLaneCenters)
            {
                const FVector Offset=P-Center;const float Along=FVector::DotProduct(Offset,EliteFacing);
                const FVector Across=Offset-EliteFacing*Along;
                if(FMath::Abs(Along)<=EliteLaneHalfLength+Radius&&Across.SizeSquared2D()<=FMath::Square(EliteLaneHalfWidth+Radius)&&ARogueHero::HasClearMeleePath(this,EliteOrigin,P,3.f)) return true;
            }
            return false;
        };
        if(InLane(Mode->Hero->GetActorLocation(),24.f)) Mode->Hero->ReceiveDamage(ContactDamage*.7f,DamageSource(TEXT("FissureLanes")));
        if(Mode->Summons) for(ARogueSummon* Ally:Mode->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive()&&InLane(Ally->GetActorLocation(),20.f)) Ally->ReceiveDamage(ContactDamage*.7f);
    }
    else if(Kind==11)
        for(ARogueEnemy* Ally:Mode->Enemies)
            if(IsValid(Ally)&&!Ally->bDead&&Ally!=this&&!IsEliteKind(Ally->Kind)&&Ally->Kind!=5&&FVector::DistSquared2D(Ally->GetActorLocation(),GetActorLocation())<=FMath::Square(EliteRallyRadius))
            {Ally->RallySource=this;Ally->RallyRemaining=.45f;}
}

void ARogueEnemy::TickEliteAttack(float Dt,const FVector& ToHero,FVector& MoveDirection)
{
    EliteRecoveryRemaining=FMath::Max(0.f,EliteRecoveryRemaining-Dt);
    if(EliteActiveRemaining>0.f)
    {
        EliteActiveRemaining=FMath::Max(0.f,EliteActiveRemaining-Dt);ElitePulseRemaining-=Dt;MoveDirection=FVector::ZeroVector;
        if(EliteActiveRemaining>0.f&&ElitePulseRemaining<=0.f) {PulseEliteEffect();ElitePulseRemaining=Kind==10?.5f:.2f;}
        if(EliteActiveRemaining<=0.f) {EliteRecoveryRemaining=Kind==10?1.f:.65f;EliteLaneCenters.Reset();}
        return;
    }
    if(TelegraphRemaining>0.f)
    {
        TelegraphRemaining=FMath::Max(0.f,TelegraphRemaining-Dt);MoveDirection=FVector::ZeroVector;
        if(TelegraphRemaining<=0.f) ReleaseEliteAttack();return;
    }
    if(EliteRecoveryRemaining>0.f) {MoveDirection=FVector::ZeroVector;return;}
    const float Distance=ToHero.Size2D();
    if(Kind==4)
    {
        // Deliberately slow shield rotation makes close flanking meaningful.
        const float Angle=FMath::RadiansToDegrees(FMath::Atan2(EliteFacing.Y,EliteFacing.X));
        const float Desired=FMath::RadiansToDegrees(FMath::Atan2(ToHero.Y,ToHero.X));
        EliteFacing=FVector::ForwardVector.RotateAngleAxis(Angle+FMath::Clamp(FMath::FindDeltaAngleDegrees(Angle,Desired),-55.f*Dt,55.f*Dt),FVector::UpVector);
        const FVector TravelDirection=ARogueArena::IsWaterPathClear(GetActorLocation(),Mode->Hero->GetActorLocation(),CollisionRadius,this)?EliteFacing:
            (ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Mode->Hero->GetActorLocation(),CollisionRadius,this)-GetActorLocation()).GetSafeNormal2D();
        MoveDirection=TravelDirection*(Distance>185.f?.65f:0.f);
    }
    else if(Kind==10) MoveDirection=Distance<260.f?-MoveDirection:Distance<450.f?FVector::ZeroVector:MoveDirection*.75f;
    else MoveDirection=Distance<270.f?-MoveDirection:Distance<460.f?FVector::ZeroVector:MoveDirection*.65f;
    if(AttackCountdown>0.f||!Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f)||(Kind==4&&Distance>310.f)) return;
    const float Warning=Kind==4?1.1f:Kind==10?1.3f:1.15f;
    if(!Mode->TryBeginEnemyAttack(this,Warning+(Kind==10?2.1f:0.f),true)) return;
    TelegraphRemaining=Warning;BeginWarningCast();TelegraphTarget=Mode->Hero->GetActorLocation();EliteOrigin=GetActorLocation();MoveDirection=FVector::ZeroVector;
    FRogueAudio::Play(this,Kind==4?TEXT("EliteBulwarkWarn"):Kind==10?TEXT("EliteFissureWarn"):TEXT("EliteRallyWarn"));
    if(Kind==4)
    {
        AddConeWarning(EliteOrigin,EliteFacing,EliteBashRange,EliteBashHalfAngle,Warning,FLinearColor(.9f,.45f,.12f));
    }
    else if(Kind==10)
    {
        EliteFacing=ToHero.GetSafeNormal2D();const FVector Side(-EliteFacing.Y,EliteFacing.X,0);
        EliteLaneCenters={TelegraphTarget+Side*125.f,TelegraphTarget-Side*125.f};
        for(const FVector& Center:EliteLaneCenters)
            AddLaneWarning(Center-EliteFacing*EliteLaneHalfLength,Center+EliteFacing*EliteLaneHalfLength,EliteLaneHalfWidth,Warning,FLinearColor(1.f,.28f,.07f));
    }
    else
    {
        AddWarning(GetActorLocation(),EliteRallyRadius,Warning,FLinearColor(.15f,.75f,.9f));
        Mode->Announce(TEXT("ORACLE'S RALLY / Nearby foes gain speed and damage"),2.f);
    }
}
