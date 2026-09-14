#include "RogueGameMode.h"
#include "RogueQuestTracker.h"
#include "RogueRotation.h"
#include "RogueArtPreviewSubsystem.h"
#include "RogueWorldProjection.h"
#include "RogueVFX.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueEncounterDirector.h"
#include "RogueRunReport.h"
#include "RogueExperience.h"
#include "RogueWarningSigil.h"
#include "RogueHUD.h"
#include "RoguePlayerController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Camera/CameraComponent.h"

namespace RogueInteractions
{
    struct FStation { const TCHAR* Id; const TCHAR* Name; const TCHAR* Action; FVector Position; FVector VisualFoot; float Height; };
    // Service anchors match the sanctuary's existing gameplay positions. Visual
    // feet/heights match its displayed props so the prompt sits beside the object.
    const FStation Stations[]={
        {TEXT("DescentGate"),TEXT("Shores of Styx"),TEXT("Plan expedition"),{0,-420,0},{0,-440,0},290},
        {TEXT("Armory"),TEXT("Armory"),TEXT("Manage equipment"),{-390,0,0},{-390,-35,0},205},
        {TEXT("TalentShrine"),TEXT("Talent Shrine"),TEXT("Learn talents"),{390,0,0},{390,-35,0},175},
        {TEXT("Memorial"),TEXT("Memorial of Heroes"),TEXT("Choose a hero"),{-390,420,0},{-390,420,0},180},
        {TEXT("Forge"),TEXT("Hephaestus' Forge"),TEXT("Reforge a modifier"),{390,420,0},{390,420,0},120},
        {TEXT("DifficultyLight"),TEXT("Golden Light"),TEXT("Choose difficulty"),{0,0,0},{0,0,0},220},
        {TEXT("BlessingAltar"),TEXT("Blessing Altar"),TEXT("Buy blessing charges"),{-40,490,0},{-40,490,0},170},
        {TEXT("Dealer"),TEXT("Shady Dealer"),TEXT("Trade"),{-390,-420,0},{-390,-420,0},170},
        {TEXT("Quests"),TEXT("Quest Pedestal"),TEXT("Read the chronicle"),{390,-420,0},{390,-420,0},155}
    };
}

ARogueGameMode::ARogueGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ARogueHero::StaticClass();
    HUDClass = ARogueHUD::StaticClass();
    PlayerControllerClass = ARoguePlayerController::StaticClass();
    BoonRanks.Init(0, URogueProgression::GetBoons().Num());
    BoonRarities.Init(ERogueRarity::Common, BoonRanks.Num());
    Summons = CreateDefaultSubobject<URogueSummonDirector>(TEXT("SummonDirector"));
    const auto AddEnemySpec = [this](FName Name, float Health, float Speed, float Damage, float Radius, float Width, float Resistance = 0.f)
    {
        FRogueEnemySpec Spec;
        Spec.SpriteName = Name; Spec.BaseHealth = Health; Spec.MoveSpeed = Speed;
        Spec.ContactDamage = Damage; Spec.Radius = Radius; Spec.SpriteWidth = Width; Spec.PhysicalResistance = Resistance;
        EnemyArchetypes.Add(Spec);
    };
    AddEnemySpec(TEXT("Shade"), 30.f, 145.f, 9.f, 28.f, 84.f);
    AddEnemySpec(TEXT("Shield"), 65.f, 100.f, 13.f, 28.f, 84.f, 0.35f);
    AddEnemySpec(TEXT("Spirit"), 38.f, 115.f, 8.f, 28.f, 84.f);
    AddEnemySpec(TEXT("Beast"), 58.f, 145.f, 16.f, 28.f, 108.f);
    AddEnemySpec(TEXT("Elite"), 480.f, 175.f, 20.f, 42.f, 130.f);
    AddEnemySpec(TEXT("Boss"), 6500.f, 105.f, 26.f, 65.f, 200.f);
    AddEnemySpec(TEXT("Harpy"),42.f,165.f,11.f,24.f,84.f);
    AddEnemySpec(TEXT("Archer"),48.f,110.f,11.f,26.f,86.f);
    AddEnemySpec(TEXT("Gorgon"),105.f,100.f,15.f,32.f,100.f,.1f);
    AddEnemySpec(TEXT("Hound"),52.f,235.f,12.f,25.f,90.f);
    AddEnemySpec(TEXT("Minotaur"),720.f,165.f,25.f,48.f,150.f,.12f);
    AddEnemySpec(TEXT("Oracle"),570.f,105.f,18.f,36.f,128.f);
    AddEnemySpec(TEXT("Minotaur"),2600.f,120.f,28.f,58.f,195.f,.08f); // Asterion; stable kind12.
    AddEnemySpec(TEXT("ShieldSkeletonBody"),55.f,82.f,13.f,30.f,88.f);
    EnemyArchetypes.Last().BaseShield=110.f;EnemyArchetypes.Last().AnimationProfileId=TEXT("ShieldSkeleton");
    AddEnemySpec(TEXT("WhirlBat"),24.f,280.f,7.f,18.f,72.f);
}

void ARogueGameMode::BeginPlay()
{
    Super::BeginPlay();
    bArtPreview=URogueArtPreviewSubsystem::IsPreviewWorld(GetWorld());
    FRogueAudio::Preload(this);
    Progression = GetGameInstance() ? GetGameInstance()->GetSubsystem<URogueProgression>() : nullptr;
    Hero = Cast<ARogueHero>(UGameplayStatics::GetPlayerPawn(this, 0));
    bool bHasArena = false;
    for (TActorIterator<ARogueArena> It(GetWorld()); It; ++It) { bHasArena = true; break; }
    if (!bHasArena&&!bArtPreview) GetWorld()->SpawnActor<ARogueArena>();
    RunReport = NewObject<URogueRunReport>(this);
    Expedition = NewObject<URogueExpedition>(this);
    Expedition->Initialize(this);
    Obols=NewObject<URogueObolLedger>(this);
    Obols->Initialize(this);
    Divinity = NewObject<URogueDivinity>(this);
    Divinity->Initialize(this);
    if (Hero) { Hero->ResetForRun(); Hero->SetActorLocation(FVector(0,230,0)); }
    if(!bArtPreview)for(TActorIterator<ARogueArena> It(GetWorld());It;++It) It->SetSanctuary(true);
    FParse::Value(FCommandLine::Get(), TEXT("RogueRunDuration="), RunDuration);
    RunDuration = FMath::Max(5.f, RunDuration);
    Announce(TEXT("The river remembers every fallen warrior."));
}

void ARogueGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    FRogueAudio::Tick(this, DeltaSeconds);
    if (!Hero) Hero = Cast<ARogueHero>(UGameplayStatics::GetPlayerPawn(this, 0));
    if(bInSanctuary && Phase==ERoguePhase::Preparation) { UpdateSanctuaryFocus(); return; }
    if (Phase != ERoguePhase::Playing || !Hero) return;
    if(bArtPreview)
    {
        RunTime+=FMath::Max(0.f,DeltaSeconds);
        if(Divinity)Divinity->Tick(DeltaSeconds);
        ARogueVFXSystem::SetPanPersistent(this,TEXT("PanBirdSwarm"),2,Hero->GetActorLocation(),FVector2D(1),false);
        Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& Enemy){return !IsValid(Enemy)||Enemy->bDead;});
        return;
    }
    OdynLightningFlashRemaining=FMath::Max(0.f,OdynLightningFlashRemaining-DeltaSeconds);
    if (Expedition) Expedition->Tick(DeltaSeconds);
    if (Obols) Obols->Tick(DeltaSeconds);
    if (Divinity && !bVictoryPending) Divinity->Tick(DeltaSeconds);
    if (Phase != ERoguePhase::Playing) return;
    if (bVictoryPending)
    {
        VictoryCollectionRemaining=FMath::Max(0.f,VictoryCollectionRemaining-DeltaSeconds);
        const bool bExtraPending=Expedition && VictoryExtraExperienceIds.ContainsByPredicate([this](int64 Id){return Expedition->IsExperiencePending(Id);});
        const bool bCoinsPending=Obols && Obols->GetOutstandingAmount()>0;
        if (VictoryCollectionRemaining<=0.f && !bExtraPending && !bCoinsPending && (!Expedition || !Expedition->IsExperiencePending(VictoryExperienceId))) EndRun(true);
        return;
    }
    RunTime += DeltaSeconds;
    const int32 EarnedTimeObols=FMath::FloorToInt(RunTime/30.f);
    if(EarnedTimeObols>TimeObolsDropped)
    {
        SpawnObols(Hero->GetActorLocation()+FVector(110,0,0),EarnedTimeObols-TimeObolsDropped);
        TimeObolsDropped=EarnedTimeObols;
    }
    AnnouncementRemaining = FMath::Max(0.f, AnnouncementRemaining - DeltaSeconds);
    Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& Enemy) { return !IsValid(Enemy) || Enemy->bDead; });
    Pursuit.Tick(this,DeltaSeconds);
    CleanupCountdown-=DeltaSeconds;
    if(CleanupCountdown<=0) { CullDistantActors(); CleanupCountdown=1.f; }

    TickEncounterDirector(DeltaSeconds);
}

FString ARogueGameMode::GetEncounterChapterName() const
{
    return bBossSpawned ? TEXT("The Stygian Warden") : RogueEncounterDirector::ChapterName(
        RogueEncounterDirector::Evaluate(RunTime, RunDuration, RunSeed).Chapter);
}

FString ARogueGameMode::GetEncounterBeatText() const
{
    if (bVictoryPending) return TEXT("The Warden falls / Gather its final offering");
    if (IsValid(Boss) && !Boss->bDead) return Boss->GetWardenAttackName();
    if (HasActiveMiniboss()) return Miniboss->GetMinibossAttackName();
    if (Expedition && Expedition->HasActiveEncounter()) return TEXT("The trial holds the shore's attention");
    if (RunTime >= RunDuration) return TEXT("The Warden approaches / Find open ground");
    if (RunTime < EncounterGraceUntil || RogueEncounterDirector::Evaluate(RunTime, RunDuration, RunSeed).bRecovery)
        return TEXT("The tide recedes • Gather what remains");
    return FString();
}

bool ARogueGameMode::TryBeginEnemyAttack(ARogueEnemy* Requester, float WarningDuration, bool bMajor)
{
    if (!Requester || Phase != ERoguePhase::Playing || bVictoryPending) return false;
    if (bBossSpawned && Requester != Boss) return false;
    if (HasActiveMiniboss() && Requester!=Miniboss) return false;
    if (!bMinibossEncounterStarted && bMinibossWaveReserved && RunTime>=RunDuration/3.f && RunTime<RunDuration &&
        !ARogueEnemy::IsEliteKind(Requester->Kind) && !(Expedition&&Expedition->HasActiveEncounter())) return false;
    if (RunTime < NextMajorAttackTime || RunTime < NextMinorAttackTime) return false;
    if (bMajor)
    {
        NextMajorAttackTime = RunTime + FMath::Max(.1f, WarningDuration) + .85f;
        NextMinorAttackTime = NextMajorAttackTime;
    }
    else
    {
        // No more than three newly aimed volleys per second, even in a dense formation.
        NextMinorAttackTime = RunTime + .38f;
        NextMajorAttackTime = RunTime + FMath::Max(.1f, WarningDuration) + .3f;
    }
    return true;
}

void ARogueGameMode::TickEncounterDirector(float DeltaSeconds)
{
    if (bVictoryPending) return;
    const bool bTrialActive = Expedition && Expedition->HasActiveEncounter();
    if (bTrialWasActive && !bTrialActive) EncounterGraceUntil = RunTime + 8.f;
    bTrialWasActive = bTrialActive;
    const FRogueEncounterBeat Beat = RogueEncounterDirector::Evaluate(RunTime, RunDuration, RunSeed);
    if (LastEncounterChapter != Beat.Chapter)
    {
        LastEncounterChapter = Beat.Chapter;
        if (!bTrialActive && RunTime > 1.f && RunTime < RunDuration)
            Announce(RogueEncounterDirector::ChapterName(Beat.Chapter).ToUpper(), 4.f);
    }
    const bool bGrace = RunTime < EncounterGraceUntil;
    // Reserve the third elite wave for the named encounter, then allow a short
    // collection beat before its proportional five-minute arrival.
    if(!bMinibossWaveReserved && RunTime>=RunDuration*.3f)
    {bMinibossWaveReserved=true;NextEliteTime=FMath::Max(NextEliteTime,RunDuration*.4f);}
    if(!bMinibossEncounterStarted && RunTime>=RunDuration/3.f && RunTime<RunDuration &&
        RunTime>=NextMinibossArrivalAttempt && !bTrialActive && !bGrace && !bBossSpawned)
        BeginMinibossEncounter();
    if (RunTime >= RunDuration && RunTime >= NextWardenArrivalAttempt && !bBossSpawned && !HasActiveMiniboss() && !bTrialActive && !bGrace) BeginWardenEncounter();

    const bool bMinibossPending=!bMinibossEncounterStarted && bMinibossWaveReserved && RunTime<RunDuration;
    if (!bBossSpawned && !HasActiveMiniboss() && !bMinibossPending && RunTime < RunDuration && RunTime >= NextEliteTime && !bTrialActive && !bGrace && !Beat.bRecovery)
    {
        const bool bExistingElite = Enemies.ContainsByPredicate([](const TObjectPtr<ARogueEnemy>& Enemy)
            { return IsValid(Enemy) && !Enemy->bDead && ARogueEnemy::IsEliteKind(Enemy->Kind); });
        const int32 RequiredSlots=RogueEncounterDirector::FormationKinds(Beat.Formation,Beat.Chapter,
            RogueEnemyFormations::RingMemberCount(Hero&&Hero->Camera?Hero->Camera->OrthoWidth:1500.f,
                EnemyArchetypes.IsValidIndex(ARogueEnemy::ShieldSkeletonKind)?EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius:30.f),RunTime).Num();
        if (!bExistingElite && Enemies.Num() <= MaximumEnemies - RequiredSlots)
        {
            SpawnEncounterFormation();
            // Skip missed beats after long trials; never catch up several major waves at once.
            const float Cadence = FMath::Max(5.f, RunDuration * .1f / RunDifficulty.EliteFrequencyMultiplier);
            NextEliteTime = (FMath::FloorToFloat(RunTime / Cadence) + 1.f) * Cadence;
        }
    }
    SpawnCountdown -= DeltaSeconds;
    if (SpawnCountdown > 0.f) return;
    const bool bQuiet = bTrialActive || bGrace || RunTime >= RunDuration || HasActiveMiniboss() || bMinibossPending;
    SpawnCountdown = bBossSpawned ? 2.8f : bQuiet ? 2.f : Beat.SpawnInterval;
    const int32 Count = bQuiet || bBossSpawned ? 1 : Beat.GroupSize;
    const int32 FormationReserve=!bQuiet&&!bBossSpawned&&RunTime+4.f>=NextEliteTime?
        RogueEncounterDirector::FormationKinds(Beat.Formation,Beat.Chapter,
            RogueEnemyFormations::RingMemberCount(Hero&&Hero->Camera?Hero->Camera->OrthoWidth:1500.f,
                EnemyArchetypes.IsValidIndex(ARogueEnemy::ShieldSkeletonKind)?EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius:30.f),RunTime).Num():0;
    const int32 CrowdLimit = bBossSpawned ? FMath::Min(MaximumEnemies,24) :
        HasActiveMiniboss()?FMath::Min(MaximumEnemies,32):
        bTrialActive ? FMath::Min(MaximumEnemies - 8,55) : FMath::Max(0,MaximumEnemies-FormationReserve);
    for (int32 Index = 0; Index < Count && Enemies.Num() < CrowdLimit; ++Index)
        SpawnEnemy(bQuiet || bBossSpawned ? 0 : RogueEncounterDirector::ChooseAmbientKind(Beat,EncounterRandom));
}

void ARogueGameMode::SpawnEncounterFormation()
{
    SpawnEncounterFormation(RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed).Formation);
}

FVector ARogueGameMode::AdvanceFormationCenter(int32 GroupId,FVector SpawnAnchor,float DeltaSeconds,float FollowSpeed)
{
    if(RingCentersRunId!=RunId){RingCenters.Reset();RingCentersRunId=RunId;}
    FRingCenterState* State=RingCenters.Find(GroupId);
    if(!State)
    {
        // Discard departed groups before retaining another center; active groups are bounded by the enemy budget.
        if(RingCenters.Num()>=16)
            for(auto It=RingCenters.CreateIterator();It;++It)
                if(!Enemies.ContainsByPredicate([&](const TObjectPtr<ARogueEnemy>& E){return IsValid(E)&&!E->IsActorBeingDestroyed()&&E->HasActiveFormation()&&E->GetFormationSnapshot().GroupId==It.Key();}))It.RemoveCurrent();
        FRingCenterState Initial;Initial.Center=SpawnAnchor;Initial.LastTime=RunTime-FMath::Clamp(DeltaSeconds,0.f,.1f);
        State=&RingCenters.Add(GroupId,Initial);
    }
    if(Hero&&RunTime>State->LastTime)
    {
        const float Dt=FMath::Clamp(RunTime-State->LastTime,0.f,.1f);
        State->Center=FMath::VInterpConstantTo(State->Center,Hero->GetActorLocation(),Dt,FMath::Max(0.f,FollowSpeed));State->Center.Z=0.f;
        State->LastTime=RunTime;
    }
    return State->Center;
}

int32 ARogueGameMode::SpawnEncounterFormation(ERogueEncounterFormation Pattern)
{
    if(!Hero||bVictoryPending||Phase!=ERoguePhase::Playing)return 0;
    const auto Beat=RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed);
    const float ViewWidth=Hero->Camera?Hero->Camera->OrthoWidth:1500.f;
    const float RingBodyRadius=EnemyArchetypes.IsValidIndex(ARogueEnemy::ShieldSkeletonKind)?EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius:30.f;
    const auto Kinds=RogueEncounterDirector::FormationKinds(Pattern,Beat.Chapter,RogueEnemyFormations::RingMemberCount(ViewWidth,RingBodyRadius),RunTime);
    if(Kinds.Num()>MaximumEnemies-Enemies.Num())return 0; // Reserve the whole wave; never evict living actors.
    const FVector Anchor=Hero->GetActorLocation();
    const float Aspect=RogueEnemyFormations::ViewAspect(this);
    const float BaseDistance=Pattern==ERogueEncounterFormation::ShieldRing?RogueEnemyFormations::RingInitialRadius(ViewWidth,Aspect):FMath::Max(800.f,ViewWidth*.78f);
    const float BaseAngle=EncounterRandom.FRandRange(-PI,PI),Rotation=RogueRotation::CounterClockwiseSign;
    const float PhaseOffset=EncounterRandom.FRandRange(0.f,2.f*PI);
    const int32 GroupId=++NextFormationId;
    struct FMember {int32 Kind=0;FVector Position=FVector::ZeroVector;FRogueEnemyFormationSnapshot Formation;};
    TArray<FMember> Best;
    for(int32 Attempt=0;Attempt<8;++Attempt)
    {
        const float Angle=BaseAngle+Attempt*.11f;
        const FVector Forward(FMath::Cos(Angle),FMath::Sin(Angle),0),Side(-Forward.Y,Forward.X,0);
        const float Distance=BaseDistance+(Attempt>=4?(Pattern==ERogueEncounterFormation::ShieldRing?12.f:100.f):0.f);
        TArray<FMember> Plan;
        int32 ShieldSlot=0,ArcherSlot=0,HoundSlot=0;
        const int32 Shields=Kinds.FilterByPredicate([](int32 K){return K==ARogueEnemy::ShieldSkeletonKind;}).Num();
        const int32 Archers=Kinds.FilterByPredicate([](int32 K){return K==7;}).Num();
        const int32 Hounds=Kinds.FilterByPredicate([](int32 K){return K==9;}).Num();
        for(int32 Index=0;Index<Kinds.Num();++Index)
        {
            FMember M;M.Kind=Kinds[Index];auto& F=M.Formation;
            F.Anchor=Anchor;F.Forward=Forward;F.InitialRadius=Distance;F.Rotation=Rotation;F.PhaseOffset=PhaseOffset;F.GroupId=GroupId;
            if(Pattern==ERogueEncounterFormation::ShieldRing){F.Role=ERogueEnemyFormationRole::ShieldRing;F.Slot=Index;F.MemberCount=Kinds.Num();}
            else if(Pattern==ERogueEncounterFormation::BatWhirl){F.Role=ERogueEnemyFormationRole::BatSpiral;F.Slot=Index;F.MemberCount=Kinds.Num();}
            else if(Pattern==ERogueEncounterFormation::ShieldCompany&&M.Kind==ARogueEnemy::ShieldSkeletonKind)
            {F.Role=ERogueEnemyFormationRole::ShieldWall;F.Slot=ShieldSlot++;F.MemberCount=Shields;}
            else if(Pattern==ERogueEncounterFormation::ShieldCompany&&M.Kind==7)
            {F.Role=ERogueEnemyFormationRole::WallArcher;F.Slot=ArcherSlot++;F.MemberCount=Archers;}
            else if(Pattern==ERogueEncounterFormation::HoundPursuit&&M.Kind==9)
            {F.Role=ERogueEnemyFormationRole::HoundPack;F.Slot=HoundSlot++;F.MemberCount=Hounds;F.PhaseOffset=F.Slot*.35f+FMath::Fmod(PhaseOffset,.7f);}
            const float Radius=EnemyArchetypes.IsValidIndex(M.Kind)?EnemyArchetypes[M.Kind].Radius:30.f;
            if(F.Role!=ERogueEnemyFormationRole::None&&F.Role!=ERogueEnemyFormationRole::HoundPack)
                M.Position=RogueEnemyFormations::TargetAt(F,0.f,Radius);
            else if(F.Role==ERogueEnemyFormationRole::HoundPack)
                M.Position=Anchor+Forward*Distance+Side*((F.Slot-(Hounds-1)*.5f)*105.f);
            else
            {
                const bool Rear=M.Kind==7||M.Kind==2||M.Kind==11||Pattern==ERogueEncounterFormation::ShieldCompany;
                const float Lane=Index==0?0.f:((Index+1)/2)*(Index%2?-110.f:110.f);
                M.Position=Anchor+Forward*(Distance+(Rear?220.f:0.f))+Side*Lane;
            }
            const FVector Resolved=ARogueEnemy::IsFlyingKind(M.Kind)?ARogueArena::ResolveFlyingMovement(M.Position,M.Position,Radius+6.f,this):
                ARogueArena::ResolveMovement(M.Position,M.Position,Radius+6.f,this);
            if(Pattern==ERogueEncounterFormation::ShieldRing&&!RogueEnemyFormations::RingFootprintOutsideView(M.Position-Anchor,ViewWidth,Aspect))continue;
            if(!Resolved.Equals(M.Position,1.f)||!ARogueArena::IsPositionClear(M.Position,Radius+6.f,this,ARogueEnemy::IsFlyingKind(M.Kind)))continue; // Keep the authored angle; a blocked slot remains an opening.
            bool Occupied=false;
            for(const auto& Other:Plan)
            {
                const float OtherRadius=EnemyArchetypes.IsValidIndex(Other.Kind)?EnemyArchetypes[Other.Kind].Radius:30.f;
                if(FVector::DistSquared2D(M.Position,Other.Position)<FMath::Square(Radius+OtherRadius+8.f)){Occupied=true;break;}
            }
            if(!Occupied)for(const ARogueEnemy* Other:Enemies)
                if(IsValid(Other)&&!Other->bDead&&FVector::DistSquared2D(M.Position,Other->GetActorLocation())<FMath::Square(Radius+Other->CollisionRadius+8.f))
                {Occupied=true;break;}
            if(!Occupied)Plan.Add(M);
        }
        if(Plan.Num()>Best.Num())Best=MoveTemp(Plan);
        if(Best.Num()==Kinds.Num())break;
    }
    int32 Spawned=0;
    for(const auto& M:Best)
        if(auto* Enemy=SpawnEnemy(M.Kind,&M.Position))
        {
            const auto& F=M.Formation;
            if(F.Role!=ERogueEnemyFormationRole::None)
                Enemy->ConfigureFormation(F.Role,F.Anchor,F.Forward,F.Slot,F.MemberCount,F.InitialRadius,F.Rotation,F.PhaseOffset,F.GroupId);
            ++Spawned;
        }
    if(Spawned)Announce(RogueEncounterDirector::FormationName(Pattern),5.f);
    return Spawned;
}

float ARogueGameMode::GetWardenArrivalMinimumDistance() const
{
    const float Width=Hero && Hero->Camera ? Hero->Camera->OrthoWidth : 1030.f;
    return FMath::Clamp(Width*.4f,280.f,330.f);
}

bool ARogueGameMode::FindWardenArrivalLocation(FVector& OutLocation) const
{
    return FindMajorArrivalLocation(5,OutLocation);
}

bool ARogueGameMode::FindMajorArrivalLocation(int32 Kind,FVector& OutLocation) const
{
    if (!Hero || !Hero->Camera) return false;
    const FVector Origin=Hero->GetActorLocation();
    const float MinimumDistance=GetWardenArrivalMinimumDistance();
    const float DesiredDistance=FMath::Max(MinimumDistance,FMath::Min(600.f,Hero->Camera->OrthoWidth*.45f));
    const float Radius=EnemyArchetypes.IsValidIndex(Kind) ? FMath::Max(1.f,EnemyArchetypes[Kind].Radius) : 65.f;
    // Favor the visible edge, trying smaller rings before giving up. The actual
    // camera projection handles aspect, angle and current zoom; world distance alone cannot.
    FRandomStream ArrivalRandom(RunSeed^0x731B2A5);
    const float StartAngle=ArrivalRandom.FRandRange(0.f,360.f);
    for (int32 Ring=0;Ring<4;++Ring)
    {
        const float Distance=FMath::Lerp(DesiredDistance,MinimumDistance,float(Ring)/3.f);
        for (int32 Index=0;Index<32;++Index)
        {
            const FVector Candidate=Origin+FVector::ForwardVector.RotateAngleAxis(StartAngle+Index*11.25f,FVector::UpVector)*Distance;
            const FVector Resolved=ARogueArena::ResolveMovement(Candidate,Candidate,Radius+6.f,this);
            const FVector Verified=ARogueArena::ResolveMovement(Resolved,Resolved,Radius+6.f,this);
            if (!Verified.Equals(Resolved,.5f)) continue;
            if (FVector::DistSquared2D(Resolved,Origin)<FMath::Square(MinimumDistance)) continue;
            if (!Hero->IsPointInCombatView(Resolved,FMath::Max(65.f,Radius))) continue;
            if(Kind==ARogueEnemy::MinibossKind)
            {
                bool Clear=true;
                for(const ARogueEnemy* Other:Enemies)if(IsValid(Other)&&!Other->bDead&&FVector::DistSquared2D(Resolved,Other->GetActorLocation())<FMath::Square(Radius+Other->CollisionRadius+24.f)){Clear=false;break;}
                if(Clear&&Summons)for(const ARogueSummon* Ally:Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&FVector::DistSquared2D(Resolved,Ally->GetActorLocation())<FMath::Square(Radius+42.f)){Clear=false;break;}
                if(!Clear)continue;
            }
            OutLocation=Resolved;
            return true;
        }
    }
    // A narrow or blocked view is not permission to materialize on the hero or
    // let allies attack an unseen boss. Retry as the player finds open ground.
    return false;
}

void ARogueGameMode::BeginWardenEncounter()
{
    NextWardenArrivalAttempt=RunTime+1.f;
    FVector Arrival;
    if (!FindWardenArrivalLocation(Arrival))
    {
        if (AnnouncementRemaining<=0.f) Announce(TEXT("THE WARDEN APPROACHES / Find open ground for its arrival"),3.f);
        return;
    }
    // No trial is active here. Retiring the ordinary crowd pays no kill, XP, obols or item rewards.
    for (ARogueEnemy* Enemy : Enemies) if (IsValid(Enemy)) { Enemy->CancelSpecialAttack(); Enemy->Destroy(); }
    Enemies.Reset();
    for (TActorIterator<ARogueProjectile> It(GetWorld());It;++It)
        if (It->IsHostileProjectile()) It->Destroy();
    Boss = SpawnEnemy(5,&Arrival);
    bBossSpawned = IsValid(Boss);
    SpawnCountdown = 5.f;
    NextMajorAttackTime = NextMinorAttackTime = RunTime + 2.f;
    if (Boss) Announce(TEXT("THE STYGIAN WARDEN • The host retreats before its master"),6.f);
    if (Boss) FRogueAudio::Play(this,TEXT("WardenArrival"));
}

bool ARogueGameMode::BeginMinibossEncounter()
{
    NextMinibossArrivalAttempt=RunTime+1.f;
    if(!Hero || Phase!=ERoguePhase::Playing || bVictoryPending || bMinibossEncounterStarted || bBossSpawned || RunTime>=RunDuration || (Expedition&&Expedition->HasActiveEncounter()) ||
        RunTime<NextMajorAttackTime || RunTime<NextMinorAttackTime) return false;
    for(const ARogueEnemy* Enemy:Enemies)
        if(IsValid(Enemy)&&!Enemy->bDead&&(ARogueEnemy::IsEliteKind(Enemy->Kind)||Enemy->Kind==5||Enemy->HasCommittedAttack()))return false;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)
        if(It->IsHostileProjectile()&&!It->IsActorBeingDestroyed()&&Hero->IsPointInCombatView(It->GetActorLocation(),50.f))return false;
    FVector Arrival;
    if(!FindMajorArrivalLocation(ARogueEnemy::MinibossKind,Arrival))return false;
    Miniboss=SpawnEnemy(ARogueEnemy::MinibossKind,&Arrival);
    if(!IsValid(Miniboss))return false;
    bMinibossEncounterStarted=true;
    SpawnCountdown=4.f;
    NextMajorAttackTime=NextMinorAttackTime=RunTime+2.4f;
    Announce(TEXT("ASTERION, THE EXILED BULL / The old oath demands an answer"),5.f);
    FRogueAudio::Play(this,TEXT("AsterionArrival"));
    return true;
}

void ARogueGameMode::ClearRunActors()
{
    bVictoryPending=false; VictoryCollectionRemaining=0.f; VictoryExperienceId=0;
    bResolvingOdynLightning=false; bOdynLightningDropped=false;
    DeferredVictoryExperienceIds.Reset(); VictoryExtraExperienceIds.Reset();
    OdynLightningFlashRemaining=0.f; OdynLightningActivations=LastOdynDefeated=0;
    bRunOverviewOpen=false;
    Pursuit.Reset();
    if (Summons) Summons->Reset();
    if (Divinity) Divinity->Reset();
    if (Expedition) Expedition->Reset();
    if (Obols) Obols->Reset();
    // Take a snapshot before destroying actors so iteration never depends on a mutating registry.
    TArray<AActor*> OldActors;
    for (TActorIterator<ARogueEnemy> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueProjectile> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARoguePickup> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueCombatEffect> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueWarningSigil> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (AActor* Actor : OldActors) Actor->Destroy();
    Enemies.Reset();
    Boss = nullptr;
    Miniboss=nullptr;bMinibossEncounterStarted=bMinibossWaveReserved=false;NextMinibossArrivalAttempt=0.f;
}

void ARogueGameMode::StartRun()
{
    if (Phase == ERoguePhase::Playing || Phase == ERoguePhase::ChoosingBoon || Phase == ERoguePhase::Paused || Phase == ERoguePhase::Interacting) return;
    if (ARogueHero* ControlledHero = Cast<ARogueHero>(UGameplayStatics::GetPlayerPawn(this, 0))) Hero = ControlledHero;
    if (!Hero || !Progression) return;
    if (!Divinity) { Divinity=NewObject<URogueDivinity>(this); Divinity->Initialize(this); }
    if (Progression->HasAnyPendingReroll())
    {
        OpenSanctuaryMenu(5);
        Announce(TEXT("Finish your forge choice before descending."),4.f);
        return;
    }
    ClearRunActors();
    RunTime = 0.f;
    RunCharacterId=Progression->GetActiveCharacterId();
    RunCharacterExperienceEarned=0;
    RunCharacterLevelBefore=RunCharacterLevelAfter=Progression->GetCharacterLevel(RunCharacterId);
    RunDifficulty = Progression->GetDifficultyEffects();
    Divinity->StartRunChoices();
    Level = 1;
    Experience = 0; PendingGrantedLevels=0;
    ExperienceFraction = 0.0;
    ExperienceForNext = 6;
    Kills = 0;
    RunObols = 0;
    TimeObolsDropped = 0;
    BoonRanks.Init(0, URogueProgression::GetBoons().Num());
    BoonRarities.Init(ERogueRarity::Common, BoonRanks.Num());
    BoonChoiceRarities.Reset();
    BoonChoices.Reset();
    RunLoot.Reset();
    RunId = FGuid::NewGuid();
    RunSeed = static_cast<int32>(RunId.A);
    FParse::Value(FCommandLine::Get(), TEXT("RogueRunSeed="), RunSeed);
    RunRandom.Initialize(RunSeed);
    EncounterRandom.Initialize(RunSeed ^ 0x51A7D39);
    ExperienceRandom.Initialize(RunSeed ^ 0x58C71A9);
    RarePickupRandom.Initialize(RunSeed ^ 0x617BC25);
    SpawnCountdown = 0.5f;
    NextEliteTime = RunDuration * .1f / RunDifficulty.EliteFrequencyMultiplier;
    LastEncounterChapter = INDEX_NONE;
    EncounterGraceUntil = NextMajorAttackTime = NextMinorAttackTime = NextWardenArrivalAttempt = 0.f;
    bTrialWasActive = false;
    bBossSpawned = false;
    bInSanctuary=false; bSanctuaryMenuOpen=false; SanctuaryFocus=-1;
    if(!bArtPreview)for(TActorIterator<ARogueArena> It(GetWorld());It;++It) It->SetSanctuary(false);
    Hero->SetActorLocation(FVector::ZeroVector);
    Hero->ResetForRun();
    Phase = ERoguePhase::Playing;
    if (!RunReport) RunReport = NewObject<URogueRunReport>(this);
    RunReport->BeginRun(this);
    if (Expedition&&!bArtPreview) Expedition->RefreshPresentation();
    Announce(TEXT("SHORES OF STYX  •  Survive until the Warden appears"), 5.f);
    UE_LOG(LogTemp, Display, TEXT("ROGUE RUN START id=%s seed=%d duration=%.1f"), *RunId.ToString(), RunSeed, RunDuration);
}

void ARogueGameMode::ReturnToPreparation()
{
    if (Phase == ERoguePhase::Playing || Phase == ERoguePhase::ChoosingBoon || Phase == ERoguePhase::Paused || Phase == ERoguePhase::Interacting) return;
    ClearRunActors();
    Phase = ERoguePhase::Preparation;
    RunDifficulty = FRogueDifficultyEffects();
    bInSanctuary=true; bSanctuaryMenuOpen=false; SanctuaryFocus=-1;
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It) It->SetSanctuary(true);
    BoonRanks.Init(0, URogueProgression::GetBoons().Num());
    BoonRarities.Init(ERogueRarity::Common, BoonRanks.Num());
    BoonChoiceRarities.Reset();
    BoonChoices.Reset();
    if (Hero)
    {
        Hero->SetActorLocation(FVector(0,230,0));
        Hero->ResetForRun();
    }
}

void ARogueGameMode::TogglePause()
{
    if (bRunOverviewOpen) { ToggleRunOverview(); return; }
    if (Phase == ERoguePhase::Playing) Phase = ERoguePhase::Paused;
    else if (Phase == ERoguePhase::Paused) Phase = ERoguePhase::Playing;
}

void ARogueGameMode::ToggleRunOverview()
{
    if (bRunOverviewOpen)
    {
        bRunOverviewOpen=false;
        Phase=OverviewReturnPhase;
        return;
    }
    if (bInSanctuary || (Phase!=ERoguePhase::Playing && Phase!=ERoguePhase::Paused && Phase!=ERoguePhase::ChoosingBoon && Phase!=ERoguePhase::Interacting)) return;
    OverviewReturnPhase=Phase;
    bRunOverviewOpen=true;
    Phase=ERoguePhase::Paused;
    if(Hero) Hero->SetMoveInput(FVector2D::ZeroVector);
}

void ARogueGameMode::UpdateSanctuaryFocus()
{
    if(!IsValid(Hero) || !bInSanctuary || Phase!=ERoguePhase::Preparation || bSanctuaryMenuOpen || bRunOverviewOpen)
    { SanctuaryFocus=INDEX_NONE; return; }
    const double RadiusSquared=FMath::Square(double(SanctuaryInteractionRadius));
    if(SanctuaryFocus>=0 && SanctuaryFocus<UE_ARRAY_COUNT(RogueInteractions::Stations) &&
        FVector::DistSquared2D(Hero->GetActorLocation(),RogueInteractions::Stations[SanctuaryFocus].Position)<=RadiusSquared) return;
    SanctuaryFocus=INDEX_NONE;
    double Best=RadiusSquared;
    for(int32 I=0;I<UE_ARRAY_COUNT(RogueInteractions::Stations);++I)
    {
        const double Distance=FVector::DistSquared2D(Hero->GetActorLocation(),RogueInteractions::Stations[I].Position);
        if(Distance<=Best && (SanctuaryFocus==INDEX_NONE || Distance<Best)) { SanctuaryFocus=I; Best=Distance; }
    }
}

void ARogueGameMode::RefreshInteractionFocus()
{
    if(bInSanctuary) UpdateSanctuaryFocus();
    else if(Expedition) Expedition->RefreshInteractionFocus();
}

bool ARogueGameMode::GetFocusedInteraction(FRogueInteractionPrompt& Out) const
{
    Out=FRogueInteractionPrompt();
    if(!IsValid(Hero) || bRunOverviewOpen || bSanctuaryMenuOpen) return false;
    if(!bInSanctuary) return Phase==ERoguePhase::Playing && Expedition && Expedition->GetFocusedInteraction(Out);
    if(Phase!=ERoguePhase::Preparation || SanctuaryFocus<0 || SanctuaryFocus>=UE_ARRAY_COUNT(RogueInteractions::Stations)) return false;
    const auto& Station=RogueInteractions::Stations[SanctuaryFocus];
    if(FVector::DistSquared2D(Hero->GetActorLocation(),Station.Position)>FMath::Square(SanctuaryInteractionRadius)) return false;
    Out.TargetId=FName(Station.Id); Out.ObjectName=Station.Name; Out.Action=Station.Action;
    Out.WorldPosition=Station.Position;
    Out.WorldAnchor=Station.VisualFoot+RogueWorldProjection::Up()*Station.Height+FVector(0,0,2);
    static const FName VisualTags[]={TEXT("Gate"),TEXT("Armory"),TEXT("Shrine"),TEXT("Archive"),TEXT("Anvil"),TEXT("DifficultyLight"),TEXT("BlessingAltar"),TEXT("Dealer"),TEXT("Quests")};
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)
        if(It->GetSceneryWorldAnchor(VisualTags[SanctuaryFocus],Out.WorldAnchor))break;
    return true;
}

FString ARogueGameMode::GetSanctuaryPrompt() const
{
    FRogueInteractionPrompt Prompt;
    return bInSanctuary && GetFocusedInteraction(Prompt)?ARoguePlayerController::GetInteractKey().GetDisplayName().ToString()+TEXT("  •  ")+Prompt.ObjectName+TEXT("  /  ")+Prompt.Action:FString();
}

void ARogueGameMode::InteractSanctuary()
{
    FRogueInteractionPrompt Prompt;
    if(!bInSanctuary || !GetFocusedInteraction(Prompt)) return;
    if(SanctuaryFocus>=0) OpenSanctuaryMenu(SanctuaryFocus>=3 ? SanctuaryFocus+1 : SanctuaryFocus);
}

void ARogueGameMode::OpenSanctuaryMenu(int32 Tab)
{
    if(!bInSanctuary || Phase!=ERoguePhase::Preparation) return;
    bSanctuaryMenuOpen=true;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
        if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD())) HUD->SetPreparationTab(FMath::Clamp(Tab,0,9));
    if(Hero) { Hero->SetMoveInput(FVector2D::ZeroVector); Hero->RefreshStats(); }
}

void ARogueGameMode::CloseSanctuaryMenu()
{
    bSanctuaryMenuOpen=false;
    if(Hero) Hero->RefreshStats();
    UpdateSanctuaryFocus();
}

void ARogueGameMode::CullDistantActors()
{
    if(!Hero) return;
    const FVector Position=Hero->GetActorLocation();
    const float Limit=3000.f;
    // Living enemies remain in the run. The pursuit director relocates eligible
    // stragglers without replacing actors or resetting their combat state.
    for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)
    {
        if (It->Kind == ERoguePickupKind::Experience || It->Kind == ERoguePickupKind::Obol) continue; // Run ledgers preserve distant awards.
        if(FVector::DistSquared2D(Position,It->GetActorLocation())<FMath::Square(Limit)) continue;
        // Unclaimed drops belong to the battlefield. Collected items already live in RunLoot.
        It->Destroy();
    }
}

void ARogueGameMode::Announce(const FString& Message, float Duration)
{
    Announcement = Message;
    AnnouncementRemaining = Duration;
}

void ARogueGameMode::ApplyWorldOffset(const FVector& InOffset,bool bWorldShift)
{
    Super::ApplyWorldOffset(InOffset,bWorldShift);
    for(auto& Pair:RingCenters)Pair.Value.Center+=InOffset;
    Pursuit.ApplyWorldOffset(InOffset);
    if(Divinity) Divinity->ApplyWorldOffset(InOffset);
    if(Obols) Obols->ApplyWorldOffset(InOffset,bWorldShift);
    if(GetWorld())if(auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>())Text->ApplyWorldOffset(InOffset);
}

void ARogueGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    FRogueAudio::Shutdown(this);
    Super::EndPlay(Reason);
}

FString ARogueGameMode::GetRunInteractionPrompt() const { return Expedition ? Expedition->GetInteractionPrompt() : FString(); }
FString ARogueGameMode::GetRunInteractionTitle() const { return Expedition ? Expedition->GetInteractionTitle() : FString(); }
TArray<FRogueWorldChoice> ARogueGameMode::GetRunInteractionChoices() const { return Expedition ? Expedition->GetChoices() : TArray<FRogueWorldChoice>(); }
bool ARogueGameMode::HasRunInteractionChoice() const { return Expedition && Expedition->HasChoice(); }
void ARogueGameMode::InteractWorld() { if(HasActiveMiniboss()){Announce(TEXT("Defeat Asterion before invoking another seal."),2.f);return;} if (bVictoryPending || (IsValid(Boss) && !Boss->bDead)) { Announce(TEXT("The Warden's passage holds the seals."),2.f); return; } if (Expedition) Expedition->Interact(); }
void ARogueGameMode::ChooseWorldInteraction(int32 ChoiceId) { if (Expedition) Expedition->Choose(ChoiceId); }
void ARogueGameMode::CancelWorldInteraction() { if (Expedition) Expedition->Cancel(); }
void ARogueGameMode::ApplyWorldBonuses(FRogueStats& Stats) const { if (Expedition) Expedition->ApplyBonuses(Stats); if (Divinity) Divinity->ApplyStats(Stats); }
FString ARogueGameMode::GetWorldBlessingText() const { return Expedition ? Expedition->GetBlessingText() : FString(); }
FString ARogueGameMode::GetWorldObjectiveText() const { return Expedition ? Expedition->GetObjectiveText() : FString(); }
float ARogueGameMode::GetWorldObjectiveProgress() const { return Expedition ? Expedition->GetObjectiveProgress() : 0.f; }

ARogueEnemy* ARogueGameMode::SpawnEnemy(int32 Kind, const FVector* Location)
{
    if (bVictoryPending) return nullptr;
    if (!RogueEncounterDirector::CanSpawnKind(Kind,RunTime)) return nullptr;
    if (!Hero || (Enemies.Num() >= MaximumEnemies && Kind != 5)) return nullptr;
    const float Width=Hero->Camera?Hero->Camera->OrthoWidth:1030.f;
    const float SpawnDistance=FMath::Max(650.f,Width*.74f);
    const float SpawnRadius=EnemyArchetypes.IsValidIndex(Kind)?EnemyArchetypes[Kind].Radius:30.f;
    FVector SpawnLocation = Hero->GetActorLocation() + FVector(SpawnDistance, 0.f, 0.f);
    if (Location) SpawnLocation = *Location;
    else
    {
        float BestDistance = 0.f;
        for (int32 Attempt = 0; Attempt < 16; ++Attempt)
        {
            const float Angle = RunRandom.FRandRange(0.f, 2.f * PI);
            const float Distance = RunRandom.FRandRange(SpawnDistance,SpawnDistance+220.f);
            FVector Candidate = Hero->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;
            Candidate = ARogueEnemy::IsFlyingKind(Kind)?ARogueArena::ResolveFlyingMovement(Candidate,Candidate,35.f,this):
                ARogueArena::ResolveMovement(Candidate, Candidate, Kind == 5 ? 70.f : 35.f,this);
            if(!ARogueArena::IsPositionClear(Candidate,SpawnRadius,this,ARogueEnemy::IsFlyingKind(Kind)))continue;
            const float CandidateDistance = FVector::DistSquared2D(Candidate, Hero->GetActorLocation());
            if (CandidateDistance > BestDistance) { BestDistance = CandidateDistance; SpawnLocation = Candidate; }
            if (CandidateDistance > FMath::Square(SpawnDistance-35.f)) break;
        }
        if(BestDistance<=0.f)return nullptr;
    }
    if(!ARogueEnemy::IsFlyingKind(Kind)&&!ARogueArena::IsWaterPathClear(SpawnLocation,SpawnLocation,SpawnRadius,this))return nullptr;
    if(Kind==ARogueEnemy::ShieldSkeletonKind||Kind==ARogueEnemy::WhirlBatKind)
    {
        const float Radius=EnemyArchetypes.IsValidIndex(Kind)?EnemyArchetypes[Kind].Radius:30.f;
        const FVector Resolved=ARogueEnemy::IsFlyingKind(Kind)?ARogueArena::ResolveFlyingMovement(SpawnLocation,SpawnLocation,Radius,this):
            ARogueArena::ResolveMovement(SpawnLocation,SpawnLocation,Radius,this);
        if(!Resolved.Equals(SpawnLocation,1.f)||!ARogueArena::IsPositionClear(SpawnLocation,Radius,this,ARogueEnemy::IsFlyingKind(Kind)))return nullptr;
    }
    ARogueEnemy* Enemy = GetWorld()->SpawnActor<ARogueEnemy>(SpawnLocation, FRotator::ZeroRotator);
    if (Enemy)
    {
        Enemy->Initialize(Kind, (1.f + RunTime / 650.f) * EnemyHealthMultiplier);
        Enemies.Add(Enemy);
    }
    return Enemy;
}

ARogueEnemy* ARogueGameMode::FindNearestEnemy(const FVector& From, float Range, const TArray<ARogueEnemy*>& Excluded) const
{
    ARogueEnemy* Nearest = nullptr;
    float BestDistance = FMath::Square(Range);
    for (ARogueEnemy* Enemy : Enemies)
    {
        if (!IsValid(Enemy) || Enemy->bDead || Excluded.Contains(Enemy)) continue;
        const float Distance = FVector::DistSquared2D(From, Enemy->GetActorLocation());
        if (Distance < BestDistance) { BestDistance = Distance; Nearest = Enemy; }
    }
    return Nearest;
}

void ARogueGameMode::SpawnExperience(const FVector& Location, int32 Amount)
{
    if (Expedition) Expedition->SpawnExperience(Location, Amount);
}

ARoguePickup* ARogueGameMode::SpawnEquipmentPickup(const FVector& Location, const FRogueItem& Item)
{
    ARoguePickup* Pickup = GetWorld()->SpawnActor<ARoguePickup>(Location, FRotator::ZeroRotator);
    if (Pickup)
    {
        Pickup->InitializeEquipment(Item);
        if (Expedition) Expedition->RegisterEquipmentPickup(Pickup);
    }
    return Pickup;
}

int64 ARogueGameMode::SpawnObols(const FVector& Location,int32 Amount)
{
    if(Phase!=ERoguePhase::Playing || Amount<=0)return 0;
    if(!Obols){Obols=NewObject<URogueObolLedger>(this);Obols->Initialize(this);}
    return Obols->Spawn(Location,Amount);
}

void ARogueGameMode::EnemyDefeated(ARogueEnemy* Enemy)
{
    if (Phase != ERoguePhase::Playing || bVictoryPending || !Enemy) return;
    if(bArtPreview){++Kills;return;}
    URogueQuestTracker::RecordEnemyDefeat(this,Enemy);
    if (Expedition) Expedition->EnemyDefeated(Enemy);
    ++Kills;
    const bool bMajor=ARogueEnemy::IsEliteKind(Enemy->Kind) || Enemy->Kind==5;
    const bool bMiniboss=Enemy->Kind==ARogueEnemy::MinibossKind;
    SpawnObols(Enemy->GetActorLocation(),bMiniboss?30:bMajor ? 14 : (Kills % 5 == 0 ? 1 : 0));
    const int32 ExperienceAmount=RogueExperience::RollAmount(ExperienceRandom,Enemy->Kind);
    int64 BossExperienceId=0;
    if (Enemy->Kind==5 && Expedition) BossExperienceId=Expedition->SpawnExperience(Enemy->GetActorLocation(),ExperienceAmount);
    else SpawnExperience(Enemy->GetActorLocation(),ExperienceAmount);
    const int32 ItemLevel = FMath::Clamp(1 + FMath::FloorToInt(RunTime / 120.f), 1, 20);
    const bool bBoss = Enemy->Kind == 5;
    if (Progression && (bBoss || bMiniboss || RunRandom.FRand() < (bMajor ? EliteLootChance : LootChance)))
    {
        const FRogueItem Item = Progression->GenerateItem(RunRandom, ItemLevel,bBoss||bMiniboss?ERogueRarity::Rare:bMajor?ERogueRarity::Magic:ERogueRarity::Common,RunDifficulty.EquipmentRarityWeightBonus);
        if (bBoss) CollectItem(Item); // Victory freezes pickups; the single boss reward is secured immediately.
        else SpawnEquipmentPickup(Enemy->GetActorLocation() + FVector(20.f, 0.f, 0.f), Item);
    }
    if (!bBoss)
    {
        if (RunRandom.FRand() < HeartDropChance * (bMajor ? 10.f : 1.f))
            if (ARoguePickup* Drop = GetWorld()->SpawnActor<ARoguePickup>(Enemy->GetActorLocation()+FVector(-30,0,0),FRotator::ZeroRotator)) Drop->InitializeHeart(HeartHealingFraction);
        const float MagnetMultiplier = Hero ? Hero->Stats.MagnetDropMultiplier : 1.f;
        if (RunRandom.FRand() < MagnetDropChance * MagnetMultiplier * (bMajor ? 10.f : 1.f))
            if (ARoguePickup* Drop = GetWorld()->SpawnActor<ARoguePickup>(Enemy->GetActorLocation()+FVector(30,30,0),FRotator::ZeroRotator)) Drop->InitializeMagnet();
        // A separate stream preserves gear/boon rolls. No bolt can seed another
        // bolt, and the opening lesson cannot grant a natural screen clear.
        if (!bResolvingOdynLightning && !bOdynLightningDropped && RunTime>=120.f &&
            RarePickupRandom.FRand()<OdynLightningDropChance*(bMajor?2.f:1.f))
            if (ARoguePickup* Drop=GetWorld()->SpawnActor<ARoguePickup>(Enemy->GetActorLocation()+FVector(0,35,0),FRotator::ZeroRotator))
            { Drop->InitializeOdynLightning(); bOdynLightningDropped=true; }
    }
    if (Enemy->Kind == 5) { SpawnObols(Enemy->GetActorLocation(),50); BeginVictoryCollection(BossExperienceId); }
    if(bMiniboss)
    {
        EncounterGraceUntil=FMath::Max(EncounterGraceUntil,RunTime+8.f);
        const float Cadence=FMath::Max(5.f,RunDuration*.1f/RunDifficulty.EliteFrequencyMultiplier);
        NextEliteTime=(FMath::FloorToFloat(EncounterGraceUntil/Cadence)+1.f)*Cadence;
        Announce(TEXT("ASTERION FALLS / Gather his offering"),4.f);
        FRogueAudio::Play(this,TEXT("AsterionDefeated"));
    }
}

void ARogueGameMode::BeginVictoryCollection(int64 ExperienceId)
{
    if (bResolvingOdynLightning) { DeferredVictoryExperienceIds.AddUnique(ExperienceId); return; }
    if (bVictoryPending) return;
    bVictoryPending=true; VictoryCollectionRemaining=3.f; VictoryExperienceId=ExperienceId;
    for (ARogueEnemy* Enemy:Enemies)
        if (IsValid(Enemy) && !Enemy->bDead) { Enemy->CancelSpecialAttack(); Enemy->Destroy(); }
    for (TActorIterator<ARogueProjectile> It(GetWorld());It;++It) if (It->IsHostileProjectile()) It->Destroy();
    for (TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) It->Destroy();
    if (Expedition && ExperienceId) Expedition->AttractExperience(ExperienceId);
    if(Obols)Obols->AttractAll();
    Announce(TEXT("THE WARDEN FALLS / Its final offering is yours"),4.f);
}

void ARogueGameMode::CollectItem(const FRogueItem& Item)
{
    if (Phase != ERoguePhase::Playing || !Item.Id.IsValid()) return;
    if (RunLoot.ContainsByPredicate([&Item](const FRogueItem& Existing) { return Existing.Id == Item.Id; })) return;
    RunLoot.Add(Item);
    Announce(FString::Printf(TEXT("RECOVERED  •  %s"), *Item.Name), 2.5f);
}

void ARogueGameMode::AddExperience(int32 Amount)
{
    if (Phase != ERoguePhase::Playing || Amount <= 0) return;
    const double Scaled=Amount*(Hero?Hero->Stats.ExperienceMultiplier:1.f)+ExperienceFraction;
    const int32 Whole=FMath::FloorToInt(Scaled+1.e-7);
    ExperienceFraction=Scaled-Whole;
    Experience += Whole;
    OfferNextLevel();
}

void ARogueGameMode::GrantRunLevels(int32 Count)
{
    if(Phase!=ERoguePhase::Playing||Count<=0)return;
    PendingGrantedLevels+=FMath::Min(Count,20);
    OfferNextLevel();
}

void ARogueGameMode::OfferNextLevel()
{
    while (Phase == ERoguePhase::Playing && (PendingGrantedLevels>0 || Experience >= ExperienceForNext))
    {
        if(PendingGrantedLevels>0) --PendingGrantedLevels;
        else Experience -= ExperienceForNext;
        ++Level;
        ExperienceForNext = 6 + Level * 2;
        if (Divinity) Divinity->GenerateChoices();
        if (BoonChoices.Num())
        {
            Phase = ERoguePhase::ChoosingBoon;
            FRogueAudio::Play(this, TEXT("LevelUp"));
        }
        else
        {
            if (Hero)
            {
                SpawnObols(Hero->GetActorLocation()+FVector(90,0,0),1);
                const float Before=Hero->Health;
                Hero->Health=FMath::Min(Hero->Stats.MaxHealth,Before+8.f);
                URogueCombatTextSubsystem::AddHealing(this,Hero->GetActorLocation(),Hero->Health-Before);
            }
            Announce(TEXT("The gods restore your vitality. An obol falls at your feet."));
        }
    }
}

void ARogueGameMode::ChooseBoon(int32 ChoiceSlot)
{
    if (!Divinity || !Divinity->AcquireChoice(ChoiceSlot)) return;
    if (Hero)
    {
        Hero->RefreshStats();
        const float Before=Hero->Health;
        Hero->Health = FMath::Min(Hero->Stats.MaxHealth, Hero->Health + Hero->Stats.MaxHealth * 0.06f);
        URogueCombatTextSubsystem::AddHealing(this,Hero->GetActorLocation(),Hero->Health-Before);
    }
    Phase = ERoguePhase::Playing;
    OfferNextLevel();
}

int64 ARogueGameMode::CalculateRunCharacterExperience(bool bVictory) const
{
    // Separate from pickup XP and divine-choice levels. All completed outcomes earn participation.
    const int64 Participation=FMath::IsFinite(RunTime)?FMath::FloorToInt64(FMath::Max(0.f,RunTime)/10.f):0;
    const int64 Objectives=Expedition?Expedition->GetCompletedEncounterCount():0;
    return Participation+FMath::Max(0,Kills)+100*Objectives+(bVictory?250:0);
}

void ARogueGameMode::EndRun(bool bVictory)
{
    if (Phase != ERoguePhase::Playing && Phase != ERoguePhase::ChoosingBoon) return;
    if(bArtPreview){Phase=ERoguePhase::Defeat;bRunOverviewOpen=false;BoonChoices.Reset();return;}
    bVictoryPending=false; VictoryCollectionRemaining=0.f; VictoryExperienceId=0;
    DeferredVictoryExperienceIds.Reset(); VictoryExtraExperienceIds.Reset(); bResolvingOdynLightning=false;
    if(bVictory && Expedition) Expedition->SecureVictoryRewards();
    bRunOverviewOpen=false;
    Phase = bVictory ? ERoguePhase::Victory : ERoguePhase::Defeat;
    FRogueAudio::Play(this, bVictory ? FName(TEXT("Victory")) : FName(TEXT("Defeat")));
    BoonChoices.Reset();
    if(RunCharacterId.IsNone()&&Progression) RunCharacterId=Progression->GetActiveCharacterId();
    RunCharacterLevelBefore=Progression?Progression->GetCharacterLevel(RunCharacterId):1;
    RunCharacterExperienceEarned=CalculateRunCharacterExperience(bVictory);
    if(Progression) RunCharacterExperienceEarned=FMath::Min(RunCharacterExperienceEarned,
        URogueProgression::GetExperienceForCharacterLevel(URogueProgression::GetCharacterLevelLimit())-Progression->GetCharacterExperience(RunCharacterId));
    const bool bAwarded = Progression && Progression->AwardRun(RunId, RunObols, RunLoot,RunCharacterExperienceEarned,RunCharacterId,RunTime,Kills,bVictory);
    RunCharacterLevelAfter=Progression?Progression->GetCharacterLevel(RunCharacterId):RunCharacterLevelBefore;
    if (RunReport) RunReport->FinishRun(this, bVictory);
    Announce(bVictory ? TEXT("The Warden falls. Your passage is earned.") : TEXT("The Styx claims you. Your recovered equipment endures."), 8.f);
    URogueQuestTracker::FinishRun(this,bVictory);
    UE_LOG(LogTemp, Display, TEXT("ROGUE RUN END victory=%d seconds=%.1f kills=%d obols=%d loot=%d awarded=%d"), bVictory, RunTime, Kills, RunObols, RunLoot.Num(), bAwarded);
}
