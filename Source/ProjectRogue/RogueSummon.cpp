#include "RogueSummon.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "RogueAudio.h"
#include "RogueRunReport.h"
#include "RogueSummonDirector.h"
#include "RogueSummonNavigation.h"
#include "Components/SceneComponent.h"

ARogueSummon::ARogueSummon()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Sprite = CreateDefaultSubobject<URogueSpriteComponent>(TEXT("AllySprite"));
    Sprite->SetupAttachment(RootComponent);
    BondMark=CreateDefaultSubobject<URogueSpriteComponent>(TEXT("PackwardenMark"));
    BondMark->SetupAttachment(RootComponent);BondMark->SetVisibility(false);
    SetCanBeDamaged(false);
}

void ARogueSummon::Activate(const FRogueSummonRequest& Request, ARogueGameMode* InMode, int32 FormationIndex)
{
    Mode = InMode; BaseSpec = Request; Spec = EffectiveRequest(Request); SlotIndex = FormationIndex;
    Health = MaxHealth = FMath::Max(1.f, Spec.MaxHealth);
    Remaining = FMath::Max(.5f, Spec.Duration);
    AttackRemaining = .25f + (SlotIndex % 5) * .08f; WindupRemaining = 0.f;
    bActive = true; bDying = false; bPackLeader=bPackwardenBound=bVisualLeader=false; Target.Reset();
    BondMark->SetVisibility(false);
    Route.Reset();UnreachableTarget.Reset();TargetRemaining=RouteRemaining=StuckRemaining=RegroupRemaining=RejectRemaining=0.f;RegroupCount=0;
    static const FName Names[] = { TEXT("SkeletonWarrior"), TEXT("SkeletonArcher"), TEXT("Ghost"), TEXT("GraveCaptain"), TEXT("AlphaWolf") };
    const FName Name = Names[FMath::Clamp(static_cast<int32>(Spec.Kind), 0, int32(UE_ARRAY_COUNT(Names))-1)];
    const float Size = Spec.Kind == ERogueSummonKind::GraveCaptain ? 115.f : 91.f;
    Sprite->SetSprite(Name, Size, Size); Sprite->SetAnimationProfile(Name);
    Sprite->PlayAnimation(ERogueAnimationState::Idle, true);
    Sprite->SetTint(FLinearColor(.75f,1.f,.88f));
    SetActorHiddenInGame(false); SetActorTickEnabled(true); Sprite->SetComponentTickEnabled(true);
    RefreshWolfPresentation();
    ARogueVFXSystem::PlayPower(this,Spec.SourceId,GetActorLocation(),Spec.Kind==ERogueSummonKind::GraveCaptain?55.f:40.f);
}

void ARogueSummon::SetPackLeader(bool bLeader)
{
    bLeader=bLeader&&bActive&&Spec.Kind==ERogueSummonKind::AlphaWolf;
    if(bPackLeader==bLeader) return;
    bPackLeader=bLeader;
    RefreshWolfPresentation();
}

void ARogueSummon::RefreshWolfPresentation()
{
    if(Spec.Kind!=ERogueSummonKind::AlphaWolf||!bActive)return;
    const bool Bonded=Mode&&Mode->Hero&&Mode->Hero->Stats.WolfLimitOverride==2&&
        Mode->Hero->Stats.WolfDamageMultiplier>1.f&&Mode->Hero->Stats.WolfHealthMultiplier>1.f;
    if(Bonded==bPackwardenBound&&bVisualLeader==bPackLeader)return;
    const bool Announce=Bonded&&bPackLeader&&(!bPackwardenBound||!bVisualLeader);
    bPackwardenBound=Bonded;bVisualLeader=bPackLeader;
    const float Size=Bonded?(bPackLeader?134.f:120.f):(bPackLeader?120.f:91.f);
    Sprite->SetSprite(TEXT("AlphaWolf"),Size,Size);
    Sprite->SetTint(Bonded?(bPackLeader?FLinearColor(1.22f,1.10f,.72f):FLinearColor(.88f,1.14f,1.28f)):
        (bPackLeader?FLinearColor(1.18f,1.05f,.65f):FLinearColor(.75f,1.f,.88f)));
    BondMark->SetVisibility(Bonded);
    if(Bonded)
    {
        BondMark->SetSprite(bPackLeader?TEXT("UniqueMark"):TEXT("Rune"),bPackLeader?40.f:46.f,bPackLeader?40.f:46.f);
        BondMark->SetRelativeRotation(FRotator::ZeroRotator);BondMark->SetRelativeLocation(FVector(0,0,3));
        BondMark->SetTint(bPackLeader?FLinearColor(1.f,.88f,.6f):FLinearColor(.7f,1.1f,1.3f));
        BondMark->TranslucencySortPriority=0;BondMark->SetComponentTickEnabled(false);
    }
    if(Announce)ARogueVFXSystem::PackwardenArrival(this,GetActorLocation());
}

FRogueSummonRequest ARogueSummon::EffectiveRequest(const FRogueSummonRequest& Request) const
{
    FRogueSummonRequest Result = Request;
    if (Mode && Mode->Hero)
    {
        const FRogueStats& Stats = Mode->Hero->Stats;
        Result.Damage *= FMath::Max(.1f, Stats.SummonDamageMultiplier);
        Result.MaxHealth *= FMath::Max(.1f, Stats.SummonHealthMultiplier);
        Result.Duration *= FMath::Max(.1f, Stats.SummonDurationMultiplier);
        Result.AttackInterval /= FMath::Max(.1f, Stats.SummonAttackSpeedMultiplier);
        if(Request.Kind==ERogueSummonKind::AlphaWolf)
        {Result.Damage*=FMath::Max(.1f,Stats.WolfDamageMultiplier);Result.MaxHealth*=FMath::Max(.1f,Stats.WolfHealthMultiplier);}
    }
    return Result;
}

void ARogueSummon::RefreshStats(const FRogueSummonRequest& Request)
{
    if (!bActive) return;
    const FRogueSummonRequest Next = EffectiveRequest(Request);
    Health = FMath::Max(0.f, Health / FMath::Max(1.f,MaxHealth) * Next.MaxHealth);
    MaxHealth = FMath::Max(1.f, Next.MaxHealth);
    Remaining *= Next.Duration / FMath::Max(.1f, Spec.Duration);
    AttackRemaining *= Next.AttackInterval / FMath::Max(.1f, Spec.AttackInterval);
    Spec = Next; BaseSpec = Request;
    RefreshWolfPresentation();
}

void ARogueSummon::Deactivate()
{
    bActive = bDying = bPackLeader = bPackwardenBound = bVisualLeader = false; Target.Reset(); Route.Reset(); WindupRemaining = 0.f;
    BondMark->SetVisibility(false);
    SetActorHiddenInGame(true); SetActorTickEnabled(false); Sprite->SetComponentTickEnabled(false);
}

void ARogueSummon::BeginDeath()
{
    if (!bActive) return;
    bActive = false; bDying = true; Target.Reset(); WindupRemaining = 0.f;
    BondMark->SetVisibility(false);
    Sprite->PlayAnimation(ERogueAnimationState::Death, true);
    DeathRemaining = Sprite->GetAnimationDuration(ERogueAnimationState::Death) + .15f;
    ARogueVFXSystem::PlayPower(this,Spec.Kind==ERogueSummonKind::AlphaWolf?TEXT("AlphaPack"):TEXT("UnfinishedBusiness"),GetActorLocation(),28.f);
}

void ARogueSummon::ReceiveDamage(float Damage)
{
    if (!bActive || !Mode || Mode->Phase != ERoguePhase::Playing || Damage <= 0.f) return;
    const float Before=Health;
    Health = FMath::Max(0.f, Health - Damage);
    URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),Before-Health);
    if (Health <= 0.f) BeginDeath(); else if(WindupRemaining<=0.f) Sprite->PlayAnimation(ERogueAnimationState::Hit, false);
}

void ARogueSummon::Heal(float Amount)
{
    if(!bActive||!Mode||Mode->Phase!=ERoguePhase::Playing||!FMath::IsFinite(Amount)||Amount<=0.f||Health<=0.f)return;
    const float Before=Health;
    Health=FMath::Min(MaxHealth,Health+Amount);
    URogueCombatTextSubsystem::AddHealing(this,GetActorLocation(),Health-Before);
}

ARogueEnemy* ARogueSummon::AcquireTarget() const
{
    if (!Mode || !Mode->Hero) return nullptr;
    TArray<TPair<float,ARogueEnemy*>,TInlineAllocator<7>> Candidates;
    for (ARogueEnemy* Enemy : Mode->Enemies)
    {
        if (!IsValid(Enemy) || Enemy->bDead || FVector::DistSquared2D(Enemy->GetActorLocation(),Mode->Hero->GetActorLocation()) > FMath::Square(850.f)) continue;
        if(RejectRemaining>0.f&&Enemy==UnreachableTarget.Get()) continue;
        const float Distance = FVector::DistSquared2D(Enemy->GetActorLocation(),GetActorLocation());
        if(Distance>FMath::Square(700.f)) continue;
        if(Candidates.Num()==6&&Distance>=Candidates.Last().Key) continue;
        Candidates.Emplace(Distance,Enemy);Candidates.Sort([](const auto& A,const auto& B){return A.Key<B.Key;});
        if(Candidates.Num()>6) Candidates.Pop();
    }
    // At most six terrain queries per retarget; distant enemies never trigger routing work.
    for(const auto& Candidate:Candidates)
        if(Spec.Kind==ERogueSummonKind::Ghost||RogueSummonNavigation::ClearSegment(GetActorLocation(),Candidate.Value->GetActorLocation(),20.f,this,Spec.Kind!=ERogueSummonKind::SkeletonArcher)) return Candidate.Value;
    return Candidates.IsEmpty()?nullptr:Candidates[0].Value;
}

void ARogueSummon::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    Super::ApplyWorldOffset(Offset,bWorldShift);RouteGoal+=Offset;for(FVector& P:Route) P+=Offset;
}

bool ARogueSummon::TryRegroup(const FVector& Home)
{
    if(WindupRemaining>0.f||RegroupRemaining>0.f||!Mode||!Mode->Summons) return false;
    RegroupRemaining=2.f;FVector Destination=Home;
    if(Spec.Kind!=ERogueSummonKind::Ghost&&!Mode->Summons->FindClearFormationPosition(SlotIndex,this,Destination)) return false;
    if(Spec.Kind!=ERogueSummonKind::Ghost&&!ARogueArena::IsWaterPathClear(GetActorLocation(),Destination,20.f,this))return false;
    SetActorLocation(Destination);Target.Reset();Route.Reset();StuckRemaining=0.f;TargetRemaining=.3f;
    ++RegroupCount;return true;
}

FVector ARogueSummon::GroundGoal(const FVector& Goal,float DeltaSeconds)
{
    if((RouteRemaining<=0.f||FVector::DistSquared2D(RouteGoal,Goal)>FMath::Square(140.f))&&Mode&&Mode->Summons&&Mode->Summons->ReserveNavigationUpdate())
    {
        RouteGoal=Goal;RouteRemaining=.8f+(SlotIndex%5)*.08f;
        const auto Clear=[this](const FVector& A,const FVector& B){return RogueSummonNavigation::ClearSegment(A,B,21.f,this);};
        FVector Waypoint=ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Goal,21.f,this);
        if(FVector::DistSquared2D(GetActorLocation(),Waypoint)>FMath::Square(480.f))
            Waypoint=GetActorLocation()+(Waypoint-GetActorLocation()).GetClampedToMaxSize2D(480.f);
        if(!RogueSummonNavigation::FindRoute(GetActorLocation(),Waypoint,Clear,Route))
        {
            UnreachableTarget=Target;RejectRemaining=2.f;Target.Reset();TargetRemaining=.3f;
            StuckRemaining+=DeltaSeconds;return GetActorLocation();
        }
    }
    while(!Route.IsEmpty()&&FVector::DistSquared2D(GetActorLocation(),Route[0])<FMath::Square(22.f)) Route.RemoveAt(0);
    return Route.IsEmpty()?GetActorLocation():Route[0];
}

void ARogueSummon::ReleaseAttack()
{
    ARogueEnemy* Enemy = Target.Get();
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    if (Spec.Kind == ERogueSummonKind::SkeletonArcher)
    {
        if(!IsValid(Enemy)||Enemy->bDead) return;
        const FVector Delta=Enemy->GetActorLocation()-GetActorLocation();
        if(Delta.SizeSquared2D()>FMath::Square(Spec.AttackRange+Enemy->CollisionRadius+40.f)||!RogueSummonNavigation::ClearSegment(GetActorLocation(),Enemy->GetActorLocation(),3.f,this,false)) return;
        if (ARogueProjectile* Shot = ARogueProjectile::SpawnBounded(GetWorld(),GetActorLocation()))
        {
            Shot->InitializeWeapon(Delta.GetSafeNormal2D(),Spec.Damage,0,ERogueWeapon::Bow,1.f,Spec.AttackRange+80.f,0.f,false,Spec.bMagical);
            FRogueProjectileOptions Options; Options.bPrimary=false; Options.bAllowProcs=false; Options.bSummon=true;
            Shot->ConfigureOptions(Options);
            Shot->SetDamageSource(URogueRunReport::SummonSource(Spec.SourceId));
            Shot->SetSpellVisual(TEXT("OssuaryArchers"),false);
            Shot->Sprite->SetTint(FLinearColor(.75f,1.f,.78f));
        }
    }
    else
    {
        const FVector Aim=AttackAim.IsNearlyZero()?FVector::ForwardVector:AttackAim;
        const auto Candidates=Mode->Enemies;
        bool bWolfConnected=false;
        // The original weak target may disappear during windup. Melee still
        // releases its committed cone; contact feedback comes from an actual hit.
        FVector BitePosition=FVector::ZeroVector;
        for(ARogueEnemy* Other:Candidates)
        {
            if(Mode->Phase!=ERoguePhase::Playing) break;
            if(!IsValid(Other)||Other->bDead||!ARogueEnemy::PointInCone(GetActorLocation(),Aim,Other->GetActorLocation(),Spec.AttackRange+Other->CollisionRadius+25.f,Spec.Kind==ERogueSummonKind::GraveCaptain?65.f:45.f)) continue;
            if(Spec.Kind!=ERogueSummonKind::Ghost&&!ARogueHero::HasClearMeleePath(this,GetActorLocation(),Other->GetActorLocation(),3.f)) continue;
            if(Spec.Kind==ERogueSummonKind::Ghost) {Other->ApplyHex(3.f,.1f);ARogueVFXSystem::Impact(this,ERogueVFXSchool::Hades,Other->GetActorLocation(),52.f);}
            const float BeforeHealth=Other->Health;
            const FVector HitPosition=Other->GetActorLocation();
            Other->TakeHitFrom(GetActorLocation(),Spec.Damage,!Spec.bMagical,0.f,true,URogueRunReport::SummonSource(Spec.SourceId));
            if(Spec.Kind==ERogueSummonKind::AlphaWolf&&IsValid(Other)&&Other->Health<BeforeHealth)
            {if(!bWolfConnected)BitePosition=HitPosition;bWolfConnected=true;}
        }
        if(bWolfConnected)
        {FRogueAudio::Play(this,TEXT("WolfBite"));ARogueVFXSystem::WolfBite(this,BitePosition,Aim,bPackwardenBound);}
        if(Spec.Kind==ERogueSummonKind::GraveCaptain) ARogueVFXSystem::PlayPower(this,TEXT("GraveCaptain"),GetActorLocation(),Spec.AttackRange*.5f,Aim);
    }
}

void ARogueSummon::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    if (bDying) { DeathRemaining-=DeltaSeconds; if(DeathRemaining<=0.f) Deactivate(); return; }
    if (!bActive || !Mode->Hero) return;
    Remaining -= DeltaSeconds;
    if (Remaining <= 0.f) { BeginDeath(); return; }
    AttackRemaining -= DeltaSeconds;
    TargetRemaining-=DeltaSeconds;RouteRemaining-=DeltaSeconds;RegroupRemaining-=DeltaSeconds;RejectRemaining-=DeltaSeconds;
    if (WindupRemaining > 0.f)
    {
        WindupRemaining -= DeltaSeconds;
        if (WindupRemaining <= 0.f) ReleaseAttack();
    }
    if(WindupRemaining<=0.f&&(!Target.IsValid()||Target->bDead||FVector::DistSquared2D(Target->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(900.f)))
        if(TargetRemaining<=0.f) {Target=AcquireTarget();TargetRemaining=.55f+(SlotIndex%4)*.06f;Route.Reset();RouteRemaining=0.f;}
    const FVector Home = Mode->Hero->GetActorLocation() + FVector(85.f+(SlotIndex%3)*25.f,0,0).RotateAngleAxis(SlotIndex*137.5f,FVector::UpVector);
    if (FVector::DistSquared2D(GetActorLocation(),Home)>FMath::Square(1200.f))
    {
        if(TryRegroup(Home)) return;
    }
    FVector Goal = Home;
    if (Target.IsValid())
    {
        const float Range = FVector::Dist2D(GetActorLocation(),Target->GetActorLocation());
        Goal = Target->GetActorLocation();
        if (Range <= Spec.AttackRange + Target->CollisionRadius &&
            (Spec.Kind==ERogueSummonKind::Ghost||
             (Spec.Kind==ERogueSummonKind::SkeletonArcher?
              RogueSummonNavigation::ClearSegment(GetActorLocation(),Target->GetActorLocation(),3.f,this,false):
              ARogueHero::HasClearMeleePath(this,GetActorLocation(),Target->GetActorLocation(),3.f))))
        {
            Goal = GetActorLocation();
            if (AttackRemaining <= 0.f && WindupRemaining <= 0.f)
            {
                AttackRemaining = FMath::Max(.15f,Spec.AttackInterval);
                const float Duration = FMath::Min(.44f,AttackRemaining*.8f);
                WindupRemaining=Sprite->GetAttackReleaseTime(Duration);
                AttackAim=(Target->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
                Sprite->SetWorldFacing(Target->GetActorLocation()-GetActorLocation());
                Sprite->PlayAnimation(ERogueAnimationState::Attack,true,Duration);
            }
        }
    }
    const FVector MoveStart = GetActorLocation();
    if(WindupRemaining>0.f) Goal=MoveStart;
    const bool bWantedMove=FVector::DistSquared2D(Goal,MoveStart)>FMath::Square(18.f);
    if(Spec.Kind!=ERogueSummonKind::Ghost&&FVector::DistSquared2D(Goal,MoveStart)>FMath::Square(18.f)) Goal=GroundGoal(Goal,DeltaSeconds);
    FVector Move = Goal - MoveStart;
    if (Move.SizeSquared2D()>FMath::Square(18.f))
    {
        const float Distance=FMath::Min(static_cast<float>(Move.Size2D()),Spec.MoveSpeed*FMath::Min(.1f,DeltaSeconds));
        const FVector Desired=GetActorLocation()+Move.GetSafeNormal2D()*Distance;
        SetActorLocation(Spec.Kind==ERogueSummonKind::Ghost ? Desired : ARogueArena::ResolveMovement(GetActorLocation(),Desired,20.f,this));
    }
    const FVector ActualMove = GetActorLocation() - MoveStart;
    if(bWantedMove&&ActualMove.Size2D()<Spec.MoveSpeed*FMath::Min(.1f,DeltaSeconds)*.15f) StuckRemaining+=DeltaSeconds;
    else StuckRemaining=FMath::Max(0.f,StuckRemaining-DeltaSeconds*2.f);
    if(StuckRemaining>1.f) {RouteRemaining=0.f;UnreachableTarget=Target;RejectRemaining=2.f;Target.Reset();TargetRemaining=0.f;}
    if(StuckRemaining>2.5f&&FVector::DistSquared2D(GetActorLocation(),Home)>FMath::Square(320.f)) TryRegroup(Home);
    // The sprite component owns locomotion hysteresis. Do not overwrite it with
    // frame-by-frame direction changes from small terrain corrections.

}
