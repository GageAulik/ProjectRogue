#include "RogueSummon.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "RogueAudio.h"
#include "RogueRunReport.h"
#include "RogueSummonDirector.h"
#include "RogueDivinity.h"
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
    AscensionSprite=CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("AscensionSprite"));
    AscensionSprite->SetupAttachment(RootComponent);AscensionSprite->SetVisibility(false);
    SetCanBeDamaged(false);
}

void ARogueSummon::Activate(const FRogueSummonRequest& Request, ARogueGameMode* InMode, int32 FormationIndex)
{
    Mode = InMode; BaseSpec = Request; Spec = EffectiveRequest(Request); SlotIndex = FormationIndex;
    ClearAscension();
    Health = MaxHealth = FMath::Max(1.f, Spec.MaxHealth);
    Remaining = FMath::Max(.5f, Spec.Duration);
    AttackRemaining = .25f + (SlotIndex % 5) * .08f; WindupRemaining = 0.f;
    EvolutionAttackCount=0;AttackEchoes.Reset();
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
    const bool Bonded=Spec.SourceId==TEXT("PackwardensBond");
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
        Result.Damage *= FMath::Max(.001f, Stats.SummonDamageMultiplier);
        Result.MaxHealth *= FMath::Max(.001f, Stats.SummonHealthMultiplier);
        Result.Duration *= FMath::Max(.001f, Stats.SummonDurationMultiplier);
        Result.AttackInterval /= FMath::Max(.001f, Stats.SummonAttackSpeedMultiplier);
        if(Request.Kind==ERogueSummonKind::AlphaWolf&&Request.SourceId==TEXT("PackwardensBond"))
        {Result.Damage*=FMath::Max(.001f,Stats.WolfDamageMultiplier);Result.MaxHealth*=FMath::Max(.001f,Stats.WolfHealthMultiplier);}
    }
    return Result;
}

void ARogueSummon::RefreshStats(const FRogueSummonRequest& Request)
{
    if (!bActive) return;
    const FRogueSummonRequest Next = EffectiveRequest(Request);
    Health = FMath::Max(0.f, Health / FMath::Max(1.f,MaxHealth) * Next.MaxHealth);
    MaxHealth = FMath::Max(1.f, Next.MaxHealth);
    Remaining *= Next.Duration / FMath::Max(.001f, Spec.Duration);
    AttackRemaining *= Next.AttackInterval / FMath::Max(.000001f, Spec.AttackInterval);
    WindupRemaining *= Next.AttackInterval / FMath::Max(.000001f, Spec.AttackInterval);
    if(AscensionPhase)
    {
        const float Ratio=Next.AttackInterval/FMath::Max(.000001f,Spec.AttackInterval);
        AscensionAge*=Ratio;AscensionDuration*=Ratio;
        // Damage/status belong to the committed attack. The refreshed parent
        // request supplies the next attack, without rewriting hits in flight.
    }
    Spec = Next; BaseSpec = Request;
    SynchronizeAscensionNavigation();
    RefreshWolfPresentation();
}

void ARogueSummon::Deactivate()
{
    ClearAscension();
    bActive = bDying = bPackLeader = bPackwardenBound = bVisualLeader = false; Target.Reset(); Route.Reset(); WindupRemaining = 0.f;
    BondMark->SetVisibility(false);
    AttackEchoes.Reset();
    SetActorHiddenInGame(true); SetActorTickEnabled(false); Sprite->SetComponentTickEnabled(false);
}

void ARogueSummon::BeginDeath()
{
    if (!bActive) return;
    ClearAscension();Sprite->SetVisibility(true);
    bActive = false; bDying = true; Target.Reset(); WindupRemaining = 0.f;
    AttackEchoes.Reset();
    BondMark->SetVisibility(false);
    Sprite->PlayAnimation(ERogueAnimationState::Death, true);
    DeathRemaining = Sprite->GetAnimationDuration(ERogueAnimationState::Death) + .15f;
    ARogueVFXSystem::PlayPower(this,Spec.Kind==ERogueSummonKind::AlphaWolf?TEXT("AlphaPack"):TEXT("UnfinishedBusiness"),GetActorLocation(),28.f);
}

void ARogueSummon::ReceiveDamage(float Damage)
{
    if (!bActive || !Mode || Mode->Phase != ERoguePhase::Playing || Damage <= 0.f) return;
    if(Mode->Hero&&HasEvolution(TEXT("ShieldWall"))&&FVector::DistSquared2D(GetActorLocation(),Mode->Hero->GetActorLocation())<=FMath::Square(240.f))Damage*=.65f;
    if(Health<MaxHealth*.5f&&HasEvolution(TEXT("LastStand")))Damage*=.7f;
    const float Before=Health;
    Health = FMath::Max(0.f, Health - Damage);
    URogueCombatTextSubsystem::AddDamage(this,GetActorLocation(),Before-Health);
    if (Health <= 0.f) BeginDeath(); else if(WindupRemaining<=0.f) Sprite->PlayAnimation(ERogueAnimationState::Hit, false);
}

bool ARogueSummon::HasEvolution(const TCHAR* Key) const
{
    return Mode&&Mode->Divinity&&Mode->Divinity->HasEvolution(Spec.SourceId,Key);
}

void ARogueSummon::QueueAttackEcho(ARogueEnemy* Enemy,const FVector& Aim,float Damage)
{
    // Capture each root independently; later attacks and stat refreshes cannot
    // replace or change a repeat that has already been earned.
    FAttackEcho& Echo=AttackEchoes.AddDefaulted_GetRef();
    Echo.Target=Enemy;Echo.Origin=GetActorLocation();Echo.Aim=Aim;
    Echo.Damage=Damage;Echo.AttackSpec=Spec;
}

void ARogueSummon::TickEvolutionEcho(float DeltaSeconds)
{
    for(auto& Echo:AttackEchoes)Echo.Remaining-=FMath::Max(0.f,DeltaSeconds);
    while(!AttackEchoes.IsEmpty()&&AttackEchoes[0].Remaining<=0.f)
    {
        const FAttackEcho Echo=AttackEchoes[0];
        AttackEchoes.RemoveAt(0);
        ReleaseAttackEcho(Echo);
        if(!bActive||!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    }
}

void ARogueSummon::ReleaseAttackEcho(const FAttackEcho& Echo)
{
    if(!bActive||!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    ARogueEnemy* Enemy=Echo.Target.Get();
    const float Damage=Echo.Damage;
    if(Echo.AttackSpec.Kind==ERogueSummonKind::SkeletonArcher)
    {
        if(!IsValid(Enemy)||Enemy->bDead||FVector::DistSquared2D(Echo.Origin,Enemy->GetActorLocation())>FMath::Square(Echo.AttackSpec.AttackRange+Enemy->CollisionRadius+80.f)||
            !RogueSummonNavigation::ClearSegment(Echo.Origin,Enemy->GetActorLocation(),3.f,this,false))return;
        if(auto* Shot=ARogueProjectile::SpawnBounded(GetWorld(),Echo.Origin))
        {
            Shot->InitializeWeapon((Enemy->GetActorLocation()-Echo.Origin).GetSafeNormal2D(),Damage,0,ERogueWeapon::Bow,1.f,Echo.AttackSpec.AttackRange+80.f,0.f,false,Echo.AttackSpec.bMagical);
            FRogueProjectileOptions Options;Options.bPrimary=false;Options.bAllowProcs=false;Options.bSummon=true;Options.bIsEcho=true;Options.bSecondaryWeaponHit=true;Shot->ConfigureOptions(Options);
            Shot->SetDamageSource(URogueRunReport::SummonSource(Echo.AttackSpec.SourceId));
            Shot->SetDamageType(Echo.AttackSpec.bOverrideDamageType?Echo.AttackSpec.DamageType:(Echo.AttackSpec.bMagical?ERogueDamageType::Magic:ERogueDamageType::Physical));
            Shot->SetSpellVisual(TEXT("OssuaryArchers"),false);
        }
    }
    else
    {
        // Repeat the captured attack shape once. Every target in the shape may
        // be hit, but the Echo packet itself carries no status, bleed or proc.
        const auto Candidates=Mode->Enemies;TSet<TWeakObjectPtr<ARogueEnemy>> HitTargets;
        for(ARogueEnemy* Other:Candidates)
        {
            if(!bActive||Mode->Phase!=ERoguePhase::Playing)break;
            if(!IsValid(Other)||Other->bDead||HitTargets.Contains(Other)||
                !ARogueEnemy::PointInCone(Echo.Origin,Echo.Aim,Other->GetActorLocation(),Echo.AttackSpec.AttackRange+Other->CollisionRadius+25.f,Echo.AttackSpec.Kind==ERogueSummonKind::GraveCaptain?65.f:45.f))continue;
            if(Echo.AttackSpec.Kind!=ERogueSummonKind::Ghost&&!ARogueHero::HasClearMeleePath(this,Echo.Origin,Other->GetActorLocation(),3.f))continue;
            HitTargets.Add(Other);auto Hit=RogueDamage::LegacyHit(Damage,!Echo.AttackSpec.bMagical,URogueRunReport::SummonSource(Echo.AttackSpec.SourceId),true);
            Hit.Delivery|=ERogueDamageDelivery::Melee;if(Echo.AttackSpec.Kind==ERogueSummonKind::GraveCaptain)Hit.Delivery|=ERogueDamageDelivery::Area;
            Hit.bAllowStatus=false;Hit.bAllowEquipmentProcs=false;Hit.bAllowEcho=false;Hit.bIsEcho=true;
            if(Echo.AttackSpec.bOverrideDamageType)Hit.Type=Echo.AttackSpec.DamageType;
            Other->TakeTypedHitFrom(Echo.Origin,Hit);
        }
    }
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
    if(bWorldShift)for(auto& Echo:AttackEchoes)Echo.Origin+=Offset;
    AscensionOrigin+=Offset;AscensionDestination+=Offset;AscensionPrevious+=Offset;
    for(FVector& P:AscensionTargets)P+=Offset;
    for(FVector& P:AscensionPiecePositions)P+=Offset;
    AscensionVisualPrevious+=Offset;
    for(auto& Echo:AscensionEchoes)Echo.Origin+=Offset;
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
    if(ReleaseAscensionAttack())return;
    if (Spec.Kind == ERogueSummonKind::SkeletonArcher)
    {
        if(!IsValid(Enemy)||Enemy->bDead) return;
        const FVector Delta=Enemy->GetActorLocation()-GetActorLocation();
        if(Delta.SizeSquared2D()>FMath::Square(Spec.AttackRange+Enemy->CollisionRadius+40.f)||!RogueSummonNavigation::ClearSegment(GetActorLocation(),Enemy->GetActorLocation(),3.f,this,false)) return;
        if (ARogueProjectile* Shot = ARogueProjectile::SpawnBounded(GetWorld(),GetActorLocation()))
        {
            ++EvolutionAttackCount;
            const bool bEvolutionEcho=EvolutionAttackCount%3==0&&HasEvolution(TEXT("Crossfire"));
            const bool bGlobalEcho=Mode->Hero&&Mode->Hero->Stats.bSummonAttackEcho;
            const bool bAttackEcho=Mode->Hero&&(bEvolutionEcho||bGlobalEcho);
            Shot->InitializeWeapon(Delta.GetSafeNormal2D(),Spec.Damage,0,ERogueWeapon::Bow,1.f,Spec.AttackRange+80.f,HasEvolution(TEXT("BarbedArrow"))?Spec.Damage*.25f:0.f,false,Spec.bMagical);
            FRogueProjectileOptions Options; Options.bPrimary=false; Options.bAllowProcs=false; Options.bSummon=true;Options.bEchoWillFollow=bAttackEcho;
            Shot->ConfigureOptions(Options);
            Shot->SetDamageSource(URogueRunReport::SummonSource(Spec.SourceId));
            Shot->SetDamageType(Spec.bOverrideDamageType?Spec.DamageType:(Spec.bMagical?ERogueDamageType::Magic:ERogueDamageType::Physical));
            Shot->SetStatusPayload(Spec.StatusPayload);
            Shot->SetSpellVisual(TEXT("OssuaryArchers"),false);
            Shot->Sprite->SetTint(FLinearColor(.75f,1.f,.78f));
            if(bAttackEcho)
            {
                QueueAttackEcho(Enemy,Delta.GetSafeNormal2D(),Spec.Damage*Mode->Hero->Stats.GetEchoDamageMultiplier());
            }
        }
    }
    else
    {
        const FVector Aim=AttackAim.IsNearlyZero()?FVector::ForwardVector:AttackAim;
        const auto Candidates=Mode->Enemies;
        ++EvolutionAttackCount;const bool Third=EvolutionAttackCount%3==0;
        const bool bEvolutionEcho=Third&&(HasEvolution(TEXT("HauntingEcho"))||HasEvolution(TEXT("HarvestEcho")));
        const bool bGlobalEcho=Mode->Hero&&Mode->Hero->Stats.bSummonAttackEcho;
        const bool bAttackEcho=Mode->Hero&&(bEvolutionEcho||bGlobalEcho);
        float AttackDamage=Spec.Damage;
        if(Third&&HasEvolution(TEXT("CommandingBlow")))AttackDamage*=2.f;
        if(Health<MaxHealth*.5f&&HasEvolution(TEXT("LastStand")))AttackDamage*=1.6f;
        if(Mode->Hero&&HasEvolution(TEXT("ShieldWall"))&&FVector::DistSquared2D(GetActorLocation(),Mode->Hero->GetActorLocation())<=FMath::Square(240.f))AttackDamage*=1.15f;
        if(HasEvolution(TEXT("PackTactics"))&&Mode->Summons)
            for(ARogueSummon* Other:Mode->Summons->GetPool())
                if(IsValid(Other)&&Other!=this&&Other->IsActive()&&Other->GetKind()==ERogueSummonKind::AlphaWolf&&FVector::DistSquared2D(GetActorLocation(),Other->GetActorLocation())<=FMath::Square(150.f))
                {AttackDamage*=1.20f;break;}
        TSet<TWeakObjectPtr<ARogueEnemy>> HitTargets;ARogueEnemy* FirstHit=nullptr;FVector FirstHitPosition=FVector::ZeroVector;
        bool bWolfConnected=false;
        // The original weak target may disappear during windup. Melee still
        // releases its committed cone; contact feedback comes from an actual hit.
        FVector BitePosition=FVector::ZeroVector;
        for(ARogueEnemy* Other:Candidates)
        {
            if(Mode->Phase!=ERoguePhase::Playing) break;
            if(!IsValid(Other)||Other->bDead||!ARogueEnemy::PointInCone(GetActorLocation(),Aim,Other->GetActorLocation(),Spec.AttackRange+Other->CollisionRadius+25.f,Spec.Kind==ERogueSummonKind::GraveCaptain?65.f:45.f)) continue;
            if(Spec.Kind!=ERogueSummonKind::Ghost&&!ARogueHero::HasClearMeleePath(this,GetActorLocation(),Other->GetActorLocation(),3.f)) continue;
            if(HitTargets.Contains(Other))continue;HitTargets.Add(Other);if(!FirstHit){FirstHit=Other;FirstHitPosition=Other->GetActorLocation();}
            if(Spec.Kind==ERogueSummonKind::Ghost)
            {
                Other->ApplyHex(3.f,0.f);
                if(Mode->Divinity)Mode->Divinity->MarkEvolutionTarget(TEXT("Summon"),Other,3.f,HasEvolution(TEXT("Haunting"))?.20f:.1f);
                ARogueVFXSystem::Impact(this,ERogueVFXSchool::Hades,Other->GetActorLocation(),52.f);
            }
            const float BeforeHealth=Other->Health;
            const FVector HitPosition=Other->GetActorLocation();
            FRogueDamageHit Hit=RogueDamage::LegacyHit(AttackDamage,!Spec.bMagical,URogueRunReport::SummonSource(Spec.SourceId),true);
            Hit.Delivery|=ERogueDamageDelivery::Melee;
            Hit.bEchoWillFollow=bAttackEcho;
            if(Spec.Kind==ERogueSummonKind::GraveCaptain)Hit.Delivery|=ERogueDamageDelivery::Area;
            if(Spec.bOverrideDamageType)Hit.Type=Spec.DamageType;
            Hit.Status=Spec.StatusPayload;
            if(HasEvolution(TEXT("SoulRend")))Hit.BleedDPS=AttackDamage*.2f;
            {
                const bool StrongSlow=HasEvolution(TEXT("CrushingBlow"))||HasEvolution(TEXT("GraveChill"));
                if(StrongSlow||HasEvolution(TEXT("SoulChill"))||HasEvolution(TEXT("Hamstring")))
                {
                    Other->ApplySlow((StrongSlow?.3f:.25f)*(ARogueEnemy::IsMajorBossKind(Other->Kind)?.35f:ARogueEnemy::IsEliteKind(Other->Kind)?.6f:1.f),StrongSlow?1.5f:1.f);
                    if(Mode->Divinity)Mode->Divinity->MarkEvolutionTarget(Hit.SourceId,Other,StrongSlow?1.5f:1.f,HasEvolution(TEXT("Hamstring"))?.1f:.2f);
                }
            }
            Other->TakeTypedHitFrom(GetActorLocation(),Hit);
            if(Spec.SourceId==TEXT("AlphaPack")&&GetAscensionBranch()==2&&Other->Health<BeforeHealth)AscensionPrey=Other;
            if(Spec.Kind==ERogueSummonKind::AlphaWolf&&IsValid(Other)&&Other->Health<BeforeHealth)
            {if(!bWolfConnected)BitePosition=HitPosition;bWolfConnected=true;}
        }
        if(FirstHit&&Mode->Phase==ERoguePhase::Playing)
        {
            if(bAttackEcho)
            {
                QueueAttackEcho(FirstHit,Aim,AttackDamage*Mode->Hero->Stats.GetEchoDamageMultiplier());
            }
            if(Third&&(HasEvolution(TEXT("Cleave"))||HasEvolution(TEXT("VeteranCleave"))))
            {
                const FVector CleaveOrigin=FirstHitPosition;int32 Additional=0;
                for(ARogueEnemy* Other:Candidates)
                {
                    if(!IsValid(Other)||Other->bDead||HitTargets.Contains(Other)||FVector::DistSquared2D(CleaveOrigin,Other->GetActorLocation())>FMath::Square(80.f+Other->CollisionRadius)||!ARogueHero::HasClearMeleePath(this,CleaveOrigin,Other->GetActorLocation(),3.f))continue;
                    HitTargets.Add(Other);auto Hit=RogueDamage::LegacyHit(AttackDamage*.9f,!Spec.bMagical,URogueRunReport::SummonSource(Spec.SourceId),true);
                    Hit.Delivery|=ERogueDamageDelivery::Melee|ERogueDamageDelivery::Area;Hit.bAllowStatus=false;
                    if(Spec.bOverrideDamageType)Hit.Type=Spec.DamageType;
                    Other->TakeTypedHitFrom(CleaveOrigin,Hit);
                    if(Mode->Phase!=ERoguePhase::Playing||++Additional==2)break;
                }
            }
        }
        if(bWolfConnected)
        {FRogueAudio::Play(this,TEXT("WolfBite"));ARogueVFXSystem::WolfBite(this,BitePosition,Aim,bPackwardenBound);}
        if(Spec.Kind==ERogueSummonKind::GraveCaptain) ARogueVFXSystem::PlayPower(this,TEXT("GraveCaptain"),GetActorLocation(),Spec.AttackRange*.5f,Aim);
    }
}

void ARogueSummon::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    // Resolve fast attacks in cadence-sized pieces. Windups and the final
    // delivery phase consume their actual time instead of losing a frame for
    // every handoff. No attacking piece is skipped in a low-frame-rate frame.
    float Left=FMath::Max(0.f,DeltaSeconds);
    while(Left>0.f&&Mode->Phase==ERoguePhase::Playing&&(bActive||bDying))
    {
        const float Step=FMath::Min(Left,FMath::Min(1.f/30.f,FMath::Max(.000001f,Spec.AttackInterval*.1f)));
        Left=FMath::Max(0.f,Left-Step);TickCombatStep(Step);
    }
    if(bActive)UpdateAscensionPresentation(DeltaSeconds);
}

void ARogueSummon::TickCombatStep(float DeltaSeconds)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    if (bDying) { DeathRemaining-=DeltaSeconds; if(DeathRemaining<=0.f) Deactivate(); return; }
    if (!bActive || !Mode->Hero) return;
    Remaining -= DeltaSeconds;
    if (Remaining <= 0.f) { BeginDeath(); return; }
    SynchronizeAscensionNavigation();
    TickEvolutionEcho(DeltaSeconds);
    if(Mode->Phase!=ERoguePhase::Playing)return;
    AttackRemaining=FMath::Max(-DeltaSeconds,AttackRemaining-DeltaSeconds);
    if(TickAscension(DeltaSeconds))return;
    TargetRemaining-=DeltaSeconds;RouteRemaining-=DeltaSeconds;RegroupRemaining-=DeltaSeconds;RejectRemaining-=DeltaSeconds;
    if (WindupRemaining > 0.f)
    {
        WindupRemaining -= DeltaSeconds;
        if (WindupRemaining <= 0.f)
        {
            ReleaseAttack();
            // Committed motion owns this substep. Normal steering must not move
            // the actor again using the cached pre-pounce route.
            if(AscensionPhase)return;
        }
    }
    if(WindupRemaining<=0.f&&(!Target.IsValid()||Target->bDead||FVector::DistSquared2D(Target->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(900.f)))
        if(TargetRemaining<=0.f) {Target=AcquireTarget();TargetRemaining=.55f+(SlotIndex%4)*.06f;Route.Reset();RouteRemaining=0.f;}
    const FVector Home = Mode->Summons?Mode->Summons->GetFormationHome(SlotIndex):Mode->Hero->GetActorLocation();
    if (FVector::DistSquared2D(GetActorLocation(),Home)>FMath::Square(1200.f))
    {
        if(TryRegroup(Home)) return;
    }
    FVector Goal = Home;
    if (Target.IsValid())
    {
        const float Range = FVector::Dist2D(GetActorLocation(),Target->GetActorLocation());
        Goal = Target->GetActorLocation();
        if(Spec.SourceId==TEXT("AsphodelLegion")&&GetAscensionBranch()==1)
        {
            const FVector Forward=(Goal-Mode->Hero->GetActorLocation()).GetSafeNormal2D();
            const FVector Side=FVector::CrossProduct(FVector::UpVector,Forward);
            Goal-=Forward*(Spec.AttackRange*.8f);Goal+=Side*((SlotIndex%3-1)*46.f);
        }
        const bool bHound=Spec.SourceId==TEXT("AlphaPack")&&GetAscensionBranch()>0;
        // Hounds keep closing while their next pounce recharges instead of
        // waiting motionless at the new long attack range. Moon Hunt's two
        // ordinary bites also need bite range, not its third-attack rush range.
        const bool bOrdinaryBite=bHound&&GetAscensionBranch()==2&&(EvolutionAttackCount+1)%3!=0;
        const float ReadyRange=(bHound&&(AttackRemaining>0.f||bOrdinaryBite))?Spec.AttackRange:AscensionRange();
        const bool bTravelClear=!bHound||RogueSummonNavigation::ClearSegment(GetActorLocation(),Target->GetActorLocation(),GetCollisionRadius(),this);
        if (Range <= ReadyRange + Target->CollisionRadius && bTravelClear &&
            (Spec.Kind==ERogueSummonKind::Ghost||
             (Spec.Kind==ERogueSummonKind::SkeletonArcher?
              RogueSummonNavigation::ClearSegment(GetActorLocation(),Target->GetActorLocation(),3.f,this,false):
              ARogueHero::HasClearMeleePath(this,GetActorLocation(),Target->GetActorLocation(),3.f))))
        {
            Goal = GetActorLocation();
            if (AttackRemaining <= 0.f && WindupRemaining <= 0.f)
            {
                AttackRemaining += FMath::Max(.000001f,Spec.AttackInterval);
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
