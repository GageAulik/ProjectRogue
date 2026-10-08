#include "RogueGameMode.h"
#include "RogueLaunchFlow.h"
#include "RogueLobbyLayout.h"
#include "RogueBossHealthBalance.h"
#include "RogueMaps.h"
#include "RogueCausewaySchedule.h"
#include "RogueCausewayCombat.h"
#include "RogueCausewayWorld.h"
#include "RogueQuestTracker.h"
#include "RogueRotation.h"
#include "RogueArtPreviewSubsystem.h"
#include "RogueWorldProjection.h"
#include "RogueVFX.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RoguePowerScrolls.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueEncounterDirector.h"
#include "RogueShieldPincerSchedule.h"
#include "RogueRunReport.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/GameInstance.h"
#include "RogueExperience.h"
#include "RogueLootScarcity.h"
#include "RogueWarningSigil.h"
#include "RogueHUD.h"
#include "RoguePlayerController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Misc/Parse.h"
#include "Camera/CameraComponent.h"
#include "InputCoreTypes.h"

namespace RogueInteractions
{
    struct FStation { const TCHAR* Id; const TCHAR* Name; const TCHAR* Action; float Height; };
    // Stable service IDs and tab order survive the authored lobby rebuild.
    // Physical service/approach locations come from the shared scenery layout.
    const FStation Stations[]={
        {TEXT("DescentGate"),TEXT("Descent Pool"),TEXT("Enter the pool"),0},
        {TEXT("Armory"),TEXT("Armory"),TEXT("Manage equipment"),205},
        {TEXT("TalentShrine"),TEXT("Talent Shrine"),TEXT("Learn talents"),175},
        {TEXT("Memorial"),TEXT("Campfire"),TEXT("Change character"),120},
        {TEXT("Forge"),TEXT("Hephaestus' Forge"),TEXT("Open forge"),160},
        {TEXT("DifficultyLight"),TEXT("Golden Light"),TEXT("Choose difficulty"),220},
        {TEXT("BlessingAltar"),TEXT("Blessing Altar"),TEXT("Buy blessing charges"),170},
        {TEXT("Dealer"),TEXT("Shady Dealer"),TEXT("Trade"),170},
        {TEXT("Quests"),TEXT("Achievement Mirror"),TEXT("View achievements"),220}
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
    AddEnemySpec(TEXT("Boss"), 27000.f, 105.f, 26.f, 65.f, 200.f);
    AddEnemySpec(TEXT("Harpy"),42.f,165.f,11.f,24.f,84.f);
    AddEnemySpec(TEXT("Archer"),48.f,110.f,11.f,26.f,86.f);
    AddEnemySpec(TEXT("Gorgon"),105.f,100.f,15.f,32.f,100.f,.1f);
    AddEnemySpec(TEXT("Hound"),52.f,235.f,12.f,25.f,90.f);
    AddEnemySpec(TEXT("Minotaur"),720.f,165.f,25.f,48.f,150.f,.12f);
    AddEnemySpec(TEXT("Oracle"),570.f,105.f,18.f,36.f,128.f);
    AddEnemySpec(TEXT("Minotaur"),2600.f,120.f,28.f,58.f,195.f,.08f); // Asterion; stable kind12.
    AddEnemySpec(TEXT("ShieldSkeletonBody"),55.f,82.f,13.f,30.f,88.f);
    EnemyArchetypes.Last().BaseShield=165.f;EnemyArchetypes.Last().AnimationProfileId=TEXT("ShieldSkeleton");
    AddEnemySpec(TEXT("WhirlBat"),24.f,280.f,7.f,18.f,72.f);
    AddEnemySpec(TEXT("DuneHoplite"),65.f,110.f,13.f,28.f,94.f,.18f); // 15..24: append-only desert roster.
    AddEnemySpec(TEXT("SandScorpion"),58.f,150.f,14.f,27.f,100.f);
    AddEnemySpec(TEXT("EmberLamia"),65.f,108.f,12.f,28.f,108.f);
    AddEnemySpec(TEXT("BronzeSentinel"),90.f,88.f,17.f,33.f,112.f,.20f);
    AddEnemySpec(TEXT("SandboundShade"),30.f,153.f,9.f,24.f,86.f);
    AddEnemySpec(TEXT("SpearCommander"),650.f,140.f,21.f,40.f,145.f,.12f);
    AddEnemySpec(TEXT("ScorpionKing"),3400.f,115.f,27.f,60.f,215.f,.08f);
    AddEnemySpec(TEXT("OracleLamia"),780.f,108.f,20.f,38.f,156.f);
    AddEnemySpec(TEXT("BronzeGuardian"),1050.f,100.f,26.f,48.f,174.f,.16f);
    AddEnemySpec(TEXT("Talos"),RogueBossHealthBalance::TalosBaseHealth,94.f,28.f,72.f,260.f,.08f);
    for(int32 Kind=RogueCausewayCombat::FirstKind;Kind<=RogueCausewayCombat::LastKind;++Kind)
        EnemyArchetypes.Add(RogueCausewayCombat::Archetype(Kind));
    // Modest elemental affinities reward varied builds without granting immunities.
    EnemyArchetypes[0].TypeResistances.Magic=.10f;
    EnemyArchetypes[1].TypeResistances.Earth=-.15f;
    EnemyArchetypes[2].TypeResistances.Lightning=.15f;
    EnemyArchetypes[2].TypeResistances.Fire=-.15f;
    EnemyArchetypes[3].TypeResistances.Ice=-.10f;
    EnemyArchetypes[8].TypeResistances.Earth=.15f;
    EnemyArchetypes[10].TypeResistances.Fire=-.10f;
}

bool ARogueGameMode::IsExpeditionUnlocked(FName MapId) const
{
    return Progression&&Progression->IsExpeditionUnlocked(MapId);
}

bool ARogueGameMode::SelectExpedition(FName MapId)
{
    if(!bInSanctuary||Phase!=ERoguePhase::Preparation||!IsExpeditionUnlocked(MapId))return false;
    SelectedMapId=MapId;
    return true;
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
    PowerScrolls=NewObject<URoguePowerScrolls>(this);
    PowerScrolls->Initialize(this);
    Divinity = NewObject<URogueDivinity>(this);
    Divinity->Initialize(this);
    if (Hero) { Hero->ResetForRun(); Hero->SetActorLocation(RogueLobbyLayout::Arrival()); }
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
    if(IsDescentPoolDeparturePending())
    {
        DescentDepartureElapsed+=FMath::Clamp(DeltaSeconds,0.f,.1f);
        if(DescentDepartureElapsed>=.45f)
        {
            DescentDepartureElapsed=-1.f;
            StartRun();
            if(Phase==ERoguePhase::Playing)DescentRevealRemaining=.3f;
        }
        return;
    }
    DescentRevealRemaining=FMath::Max(0.f,DescentRevealRemaining-FMath::Clamp(DeltaSeconds,0.f,.1f));
    if(bInSanctuary && Phase==ERoguePhase::Preparation) { UpdateDescentPool();UpdateSanctuaryFocus(); return; }
    if (Phase != ERoguePhase::Playing || !Hero) return;
    if(bArtPreview)
    {
        RunTime+=FMath::Max(0.f,DeltaSeconds);
        if(Divinity)Divinity->Tick(DeltaSeconds);
        ARogueVFXSystem::SetPanPersistent(this,TEXT("PanBirdSwarm"),2,Hero->GetActorLocation(),FVector2D(1),false);
        if(Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& Enemy){return !IsValid(Enemy)||Enemy->bDead;}))InvalidateEnemySeparation();
        return;
    }
    OfferNextLevel();if(Phase!=ERoguePhase::Playing)return;
    OdynLightningFlashRemaining=FMath::Max(0.f,OdynLightningFlashRemaining-DeltaSeconds);
    if (Expedition) Expedition->Tick(DeltaSeconds);
    if (Obols) Obols->Tick(DeltaSeconds);
    if (PowerScrolls&&!bVictoryPending) PowerScrolls->Tick(DeltaSeconds);
    if (Phase != ERoguePhase::Playing) return;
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
    if(Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& Enemy) { return !IsValid(Enemy) || Enemy->bDead; }))InvalidateEnemySeparation();
    Pursuit.Tick(this,DeltaSeconds);
    CleanupCountdown-=DeltaSeconds;
    if(CleanupCountdown<=0)
    {
        CullDistantActors();CleanupCountdown=1.f;
        for(auto It=DunesLateRewardFactors.CreateIterator();It;++It)
            if(!It.Key().IsValid()||It.Key()->bDead||It.Key()->IsActorBeingDestroyed())It.RemoveCurrent();
    }

    TickEncounterDirector(DeltaSeconds);
}

FString ARogueGameMode::GetEncounterChapterName() const
{
    if(IsMourningCauseway())return RogueCausewaySchedule::ChapterName(RunTime);
    if(bBossSpawned)return IsAshenDunes()?TEXT("Talos, the Last Sentinel"):TEXT("The Stygian Warden");
    return RogueEncounterDirector::ChapterName(RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed).Chapter,IsAshenDunes());
}

FString ARogueGameMode::GetEncounterBeatText() const
{
    if(IsMourningCauseway())
    {
        if(bVictoryPending)return TEXT("AEACUS FALLS / Gather his final offering");
        if(IsValid(Boss)&&!Boss->bDead)return Boss->GetCausewayAttackName();
        if(RunTime>=RunDuration)return TEXT("AEACUS APPROACHES / Find open ground");
        if(RunTime>=1500.f)return TEXT("THE LAST PASSAGE / Survive the final five minutes");
        if(RunTime>=1200.f)return TEXT("THE CONDEMNED HOST / Break their ranks");
        return TEXT("Explore both ends of the causeway / Seek two Chalices of Ascension");
    }
    if (bVictoryPending) return IsAshenDunes()?TEXT("Talos falls / Gather its final offering"):TEXT("The Warden falls / Gather its final offering");
    if (IsValid(Boss) && !Boss->bDead) return IsAshenDunes()?Boss->GetDunesAttackName():Boss->GetWardenAttackName();
    if (HasActiveMiniboss()) return IsAshenDunes()?Miniboss->GetDunesAttackName():Miniboss->GetMinibossAttackName();
    if (Expedition && Expedition->HasActiveEncounter()) return TEXT("The trial holds the shore's attention");
    if (RunTime >= RunDuration) return IsAshenDunes()?TEXT("Talos approaches / Find open ground"):TEXT("The Warden approaches / Find open ground");
    const auto Beat=RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed,1.f,IsAshenDunes(),bDunesLatePressureEnabled);
    if (Beat.bFinalSurge) return TEXT("FINAL SURGE / Hold against the gathering host");
    if ((!Beat.bDunesLatePressure&&RunTime < EncounterGraceUntil) || Beat.bRecovery)
        return TEXT("The tide recedes • Gather what remains");
    return FString();
}

bool ARogueGameMode::TryBeginEnemyAttack(ARogueEnemy* Requester, float WarningDuration, bool bMajor)
{
    if (!IsValid(Requester)||Requester->bDead||Requester->IsActorBeingDestroyed()||Phase!=ERoguePhase::Playing||bVictoryPending)return false;
    // A dense crowd ticks before later-spawned champions. Remember waiting
    // major threats so another earlier archer cannot take every open slot.
    // Only active requests reserve a turn; dead, departed or no-longer-ready
    // actors cannot leave the shared warning channel blocked behind them.
    PendingMajorAttacks.RemoveAll([this](const FPendingMajorAttack& Pending)
    {
        const auto* Enemy=Pending.Requester.Get();
        return !IsValid(Enemy)||Enemy->bDead||Enemy->IsActorBeingDestroyed()||
            RunTime-Pending.LastRequested>.25f||RunTime<Pending.LastRequested||
            !Hero||!Hero->IsPointInCombatView(Enemy->GetActorLocation(),25.f);
    });
    if(bMajor&&Hero&&Hero->IsPointInCombatView(Requester->GetActorLocation(),25.f))
    {
        if(auto* Pending=PendingMajorAttacks.FindByPredicate([Requester](const FPendingMajorAttack& Entry){return Entry.Requester.Get()==Requester;}))
            Pending->LastRequested=RunTime;
        else {FPendingMajorAttack NewRequest;NewRequest.Requester=Requester;NewRequest.LastRequested=RunTime;PendingMajorAttacks.Add(NewRequest);}
    }
    if (RunTime < NextMajorAttackTime || RunTime < NextMinorAttackTime) return false;
    if(!PendingMajorAttacks.IsEmpty())
    {
        if(bMajor&&PendingMajorAttacks[0].Requester.Get()!=Requester)return false;
        // Permit one ordinary warning after a major warning, then protect the
        // next queued major. Existing duration and simultaneous-start limits
        // still apply; queued majors retain FIFO order across those minor slots.
        if(!bMajor&&!bPreviousSharedAttackWasMajor)return false;
    }
    if (bMajor)
    {
        PendingMajorAttacks.RemoveAll([Requester](const FPendingMajorAttack& Pending){return Pending.Requester.Get()==Requester;});
        NextMajorAttackTime = RunTime + FMath::Max(.1f, WarningDuration) + .85f;
        NextMinorAttackTime = NextMajorAttackTime;
    }
    else
    {
        // No more than three newly aimed volleys per second, even in a dense formation.
        NextMinorAttackTime = RunTime + .38f;
        NextMajorAttackTime = RunTime + FMath::Max(.1f, WarningDuration) + .3f;
    }
    bPreviousSharedAttackWasMajor=bMajor;
    return true;
}

void ARogueGameMode::TickEncounterDirector(float DeltaSeconds)
{
    if (bVictoryPending || Phase!=ERoguePhase::Playing) return;
    if(IsMourningCauseway()){TickCausewayDirector(DeltaSeconds);return;}
    const bool bTrialActive = Expedition && Expedition->HasActiveEncounter();
    if (bTrialWasActive && !bTrialActive) EncounterGraceUntil = RunTime + 8.f;
    bTrialWasActive = bTrialActive;
    const FRogueEncounterBeat Beat = RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed,RunDifficulty.OrdinarySpawnRateMultiplier,IsAshenDunes(),bDunesLatePressureEnabled);
    const int32 PopulationLimit=GetEnemyPopulationLimit();
    if (LastEncounterChapter != Beat.Chapter)
    {
        LastEncounterChapter = Beat.Chapter;
        if (!bTrialActive && RunTime > 1.f && RunTime < RunDuration)
            Announce(RogueEncounterDirector::ChapterName(Beat.Chapter,IsAshenDunes()).ToUpper(),4.f);
    }
    if(bPowerEncounterScheduleActive)TickPowerEncounterSchedule();
    else if(!bMinibossEncounterStarted&&RunTime>=RunDuration/3.f&&RunTime>=NextMinibossArrivalAttempt)
        BeginMinibossEncounter();
    if(RunTime>=RunDuration&&RunTime>=NextWardenArrivalAttempt&&!bBossSpawned)BeginWardenEncounter();

    // Both enclosures retain their own identities, even when their clocks are
    // crossed during another fight or while a previous enclosure is intact.
    for(int32 Index=0;Index<2;++Index)
    {
        const float Due=RunDuration*(Index==0?.2f:.6f);
        if(ShieldRingDelivered[Index]||RunTime<Due||RunTime<NextShieldRingAttempt[Index])continue;
        if(RingFirstDueTime<0.f)RingFirstDueTime=Due;
        if(SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,Index)>0)ShieldRingDelivered[Index]=true;
        NextShieldRingAttempt[Index]=RogueEnemyFormations::IsTerrainRingPlanPending(this,Index)?RunTime:RunTime+.05f;
    }

    // Ordinary formations likewise keep their original due-time identity. A
    // terrain retry cannot shift later formations or change their formation type.
    TickShieldPincerSchedule();
    const float Cadence=FMath::Max(5.f,RunDuration*.1f/FMath::Clamp(RunDifficulty.EliteFrequencyMultiplier,1.f,2.f));
    while(NextEliteTime<RunDuration&&RunTime>=NextEliteTime)
    {
        const auto Scheduled=RogueEncounterDirector::Evaluate(NextEliteTime,RunDuration,RunSeed);
        if(Scheduled.Formation!=ERogueEncounterFormation::ShieldRing&&
            !(IsAshenDunes()&&RogueShieldPincerSchedule::ReplacesOrdinaryFormation(NextEliteTime,RunDuration)))
            PendingTimedFormations.Add({Scheduled.Formation,NextEliteTime,0.f});
        NextEliteTime+=Cadence;
    }
    for(int32 Index=0;Index<PendingTimedFormations.Num();)
    {
        auto& Request=PendingTimedFormations[Index];
        if(RunTime<Request.NextAttempt){++Index;continue;}
        Request.NextAttempt=RunTime+1.f;
        TGuardValue<int32> Budget(ScheduledSpawnAllocation,2);
        if(SpawnEncounterFormation(Request.Formation)>0)PendingTimedFormations.RemoveAt(Index);
        else ++Index;
    }

    // The final clock ends the reinforcement siege immediately, even if safe
    // boss placement needs a retry. There is no ambient missed-wave queue.
    if(IsAshenDunes()&&bDunesLatePressureEnabled&&RunTime>=RunDuration&&!bBossSpawned)
    {SpawnCountdown=2.8f;return;}
    // Quiet ambient pacing does not alter any scheduled event's due time.
    const bool bGrace=RunTime<EncounterGraceUntil&&!Beat.bFinalSurge;
    const bool bQuiet=bTrialActive||bGrace||RunTime>=RunDuration||HasActiveMiniboss();
    // Late Dunes keep their host present during trials and unfinished champions.
    // Modest rate moderation preserves their readable special-attack windows;
    // the old 32/55-actor caps no longer drain the battlefield for minutes.
    const float LateModeration=bTrialActive||HasActiveMiniboss()?1.25f:bGrace?1.4f:1.f;
    const float NextSpawnInterval=bBossSpawned?2.8f:Beat.bDunesLatePressure?Beat.SpawnInterval*LateModeration:
        Beat.bFinalSurge?Beat.SpawnInterval:bQuiet?2.f:Beat.SpawnInterval;
    if(Beat.bFinalSurge||Beat.bDunesLatePressure)SpawnCountdown=FMath::Min(SpawnCountdown,NextSpawnInterval);
    SpawnCountdown-=DeltaSeconds;
    if(SpawnCountdown>0.f)return;
    const float Overshoot=DeltaSeconds<=NextSpawnInterval&&SpawnCountdown>-NextSpawnInterval?SpawnCountdown:0.f;
    SpawnCountdown=NextSpawnInterval+Overshoot;
    const int32 Count=Beat.bDunesLatePressure&&!bBossSpawned?Beat.GroupSize:Beat.bFinalSurge?Beat.GroupSize:bQuiet||bBossSpawned?1:Beat.GroupSize;
    const int32 CrowdLimit=bBossSpawned?FMath::Min(PopulationLimit,24):Beat.bDunesLatePressure?PopulationLimit:
        HasActiveMiniboss()?FMath::Min(PopulationLimit,32):
        bTrialActive?FMath::Min(FMath::Max(0,PopulationLimit-8),55):PopulationLimit;
    for(int32 Index=0;Index<Count&&GetOrdinaryEnemyPopulationCount()<CrowdLimit&&Enemies.Num()<GetTotalEnemyPopulationLimit();++Index)
        if(ARogueEnemy* Spawned=SpawnEnemy(!Beat.bFinalSurge&&!Beat.bDunesLatePressure&&(bQuiet||bBossSpawned)?0:RogueEncounterDirector::ChooseAmbientKind(Beat,EncounterRandom)))
            Spawned->bFinalSurgeSpawn=Beat.bFinalSurge;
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

int32 ARogueGameMode::SpawnEncounterFormation(ERogueEncounterFormation Pattern,int32 PowerEncounterIndex,int32 ShieldRingOpportunityId)
{
    if(!Hero||bVictoryPending||Phase!=ERoguePhase::Playing)return 0;
    const bool bDesignated=PowerEncounterIndex!=INDEX_NONE;
    if(bDesignated)
    {
        if(PowerEncounterIndex<0||PowerEncounterIndex>=RogueEncounterDirector::PowerEncounterCount||PowerEncounterIndex==1||
            !PowerEncounterEnemies.IsValidIndex(PowerEncounterIndex)||!PowerScrolls||PowerScrolls->IsEncounterDefeated(PowerEncounterIndex))return 0;
        if(auto* Existing=GetPowerEncounterEnemy(PowerEncounterIndex);IsValid(Existing)&&!Existing->bDead&&!Existing->IsActorBeingDestroyed())return 0;
        Pattern=RogueEncounterDirector::PowerEncounterFormation(PowerEncounterIndex);
    }
    TGuardValue<int32> EncounterBudget(ScheduledSpawnAllocation,bDesignated?1:ScheduledSpawnAllocation);
    const auto Beat=RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed);
    const float ViewWidth=Hero->Camera?Hero->Camera->OrthoWidth:1500.f;
    const float RingBodyRadius=EnemyArchetypes.IsValidIndex(ARogueEnemy::ShieldSkeletonKind)?EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius:30.f;
    const float Aspect=RogueEnemyFormations::ViewAspect(this);
    if(Pattern==ERogueEncounterFormation::ShieldRing)
    {
        {
            // Two circular bands share one terrain-safe plan and one spawn
            // transaction on every map, including worlds without an arena.
            if(!RogueEnemyFormations::IsTerrainRingPlanPending(this,ShieldRingOpportunityId))++RingAttempts;
            RingLastAttemptTime=RunTime;
            if(Enemies.Num()>=GetShieldRingPopulationLimit()){RingLastReason=TEXT("Capacity");return 0;}
            const auto Path=RogueEnemyFormations::PlanTerrainRing(this,Hero->GetActorLocation(),ViewWidth,RingBodyRadius,Aspect,ShieldRingOpportunityId);
            if(!Path.IsValid()||Path->Frames.IsEmpty())
            {RingLastReason=RogueEnemyFormations::IsTerrainRingPlanPending(this,ShieldRingOpportunityId)?TEXT("Planning"):TEXT("Placement");return 0;}
            const FVector Anchor=Hero->GetActorLocation()+Path->AnchorOffset;
            const int32 Count=Path->Frames[0].Num();
            const int32 PopulationCeiling=GetShieldRingPopulationLimit();
            if(Count>PopulationCeiling-Enemies.Num()||Count>FMath::Clamp(RogueEnemyFormations::RingReservationCount(ViewWidth,RingBodyRadius,Aspect),0,360))
            {RingLastReason=TEXT("Capacity");return 0;}
            TGuardValue<int32> RingBudget(ShieldRingSpawnPopulationLimit,PopulationCeiling);
            const int32 GroupId=++NextFormationId;TArray<ARogueEnemy*> Members;Members.Reserve(Count);
            for(int32 Slot=0;Slot<Count;++Slot)
            {
                const FVector Position=Anchor+Path->Frames[0][Slot];auto* Enemy=SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&Position);
                if(!Enemy||!Enemy->GetActorLocation().Equals(Position,.1f))
                {
                    if(Enemy){Enemies.Remove(Enemy);Enemy->Destroy();}
                    for(ARogueEnemy* Member:Members){Enemies.Remove(Member);Member->Destroy();}
                    RingLastReason=TEXT("SpawnFailed");
                    return 0;
                }
                Members.Add(Enemy);
                Enemy->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,Anchor,FVector::ForwardVector,Slot,Count,
                    Path->Frames[0][Slot].Size2D(),RogueRotation::CounterClockwiseSign,0.f,GroupId);
            }
            // Commit one shared approach only after both complete offscreen
            // ranks exist. The advancing skeletons provide their own warning.
            for(ARogueEnemy* Member:Members)Member->SetTerrainRingPath(Path);
            ++RingsSpawned;RingLastSpawnTime=RunTime;RingLastReason=TEXT("Delivered");
            Announce(RogueEncounterDirector::FormationName(Pattern,IsAshenDunes()),5.f);return Count;
        }
    }
    auto Kinds=RogueEncounterDirector::FormationKinds(Pattern,Beat.Chapter,RogueEnemyFormations::RingMemberCount(ViewWidth,RingBodyRadius,Aspect),RunTime);
    if(IsAshenDunes())
    {
        for(int32& Kind:Kinds)
            Kind=ARogueEnemy::IsEliteKind(Kind)?(bDesignated?RogueMaps::ChampionKind(PowerEncounterIndex):Kind==11?22:Kind==10?23:20):
                Kind==ARogueEnemy::ShieldSkeletonKind?Kind:RogueMaps::OrdinaryKind(Kind);
    }
    // Once this event arrived, its surviving escorts retain their allocation.
    // Recovering a missing champion must not duplicate the escort group or
    // consume capacity reserved for another champion or the Warden.
    if(bDesignated&&PowerEncounterCommitted[PowerEncounterIndex])
        Kinds.RemoveAll([](int32 Kind){return !ARogueEnemy::IsEliteKind(Kind);});
    const int32 Available=ScheduledSpawnAllocation==1?32-GetScheduledEncounterPopulationCount(true):
        ScheduledSpawnAllocation==2?GetTimedFormationPopulationLimit()-GetScheduledEncounterPopulationCount(false):
        GetEnemyPopulationLimit()-GetOrdinaryEnemyPopulationCount();
    if(Kinds.IsEmpty()||Kinds.Num()>Available||Kinds.Num()>GetTotalEnemyPopulationLimit()-Enemies.Num())return 0;
    const FVector Anchor=Hero->GetActorLocation();
    const float BaseDistance=Pattern==ERogueEncounterFormation::ShieldRing?RogueEnemyFormations::RingInitialRadius(ViewWidth,Aspect):FMath::Max(800.f,ViewWidth*.78f);
    const float BaseAngle=EncounterRandom.FRandRange(-PI,PI),Rotation=RogueRotation::CounterClockwiseSign;
    const float PhaseOffset=EncounterRandom.FRandRange(0.f,2.f*PI);
    const int32 GroupId=++NextFormationId;
    // The preferred arrival radii can both cross an intact two-rank enclosure.
    // Keep those preferences, then search beyond nearby ranks without removing
    // them or allowing an old, distant formation to push this event out of reach.
    float LargestBody=1.f;
    for(int32 Kind:Kinds)LargestBody=FMath::Max(LargestBody,EnemyArchetypes.IsValidIndex(Kind)?EnemyArchetypes[Kind].Radius:30.f);
    float FallbackDistance=BaseDistance+200.f;
    for(const ARogueEnemy* Other:Enemies)
        if(IsValid(Other)&&!Other->bDead&&!Other->IsActorBeingDestroyed()&&Other->Kind==ARogueEnemy::ShieldSkeletonKind&&Other->GetFormationSnapshot().TerrainPath.IsValid())
        {
            const float RingDistance=FVector::Dist2D(Anchor,Other->GetActorLocation());
            if(RingDistance<=BaseDistance+600.f)FallbackDistance=FMath::Max(FallbackDistance,RingDistance+LargestBody+Other->CollisionRadius+24.f);
        }
    FallbackDistance=FMath::Min(FallbackDistance,BaseDistance+600.f);
    struct FMember {int32 Kind=0;FVector Position=FVector::ZeroVector;FRogueEnemyFormationSnapshot Formation;};
    TArray<FMember> Best;
    for(int32 Attempt=0;Attempt<40;++Attempt)
    {
        const float Angle=BaseAngle+(Attempt<8?Attempt*.11f:((Attempt-8)%16)*(2.f*PI/16.f));
        const FVector Forward(FMath::Cos(Angle),FMath::Sin(Angle),0),Side(-Forward.Y,Forward.X,0);
        const float Distance=Attempt<8?BaseDistance+(Attempt>=4&&Pattern!=ERogueEncounterFormation::ShieldRing?100.f:0.f):
            FallbackDistance+((Attempt-8)/16)*100.f;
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
            if(!Resolved.Equals(M.Position,1.f)||!ARogueArena::IsPositionClear(M.Position,Radius+6.f,this,ARogueEnemy::IsFlyingKind(M.Kind)))continue;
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
        // A designated formation may omit blocked escorts, but never its elite.
        if(bDesignated&&!Plan.ContainsByPredicate([](const FMember& M){return ARogueEnemy::IsEliteKind(M.Kind);}))continue;
        // Shield rings are complete enclosures. A terrain-blocked or occupied
        // slot defers the entire ring rather than leaving an unearned exit.
        if(Pattern==ERogueEncounterFormation::ShieldRing&&Plan.Num()!=Kinds.Num())continue;
        if(Plan.Num()>Best.Num())Best=MoveTemp(Plan);
        if(Best.Num()==Kinds.Num())break;
    }
    TArray<ARogueEnemy*> Members;
    ARogueEnemy* Champion=nullptr;
    for(const auto& M:Best)
    {
        auto* Enemy=SpawnEnemy(M.Kind,&M.Position);
        if(!Enemy&&ScheduledSpawnAllocation!=0)
        {
            // A failed actor creation cannot spend a timed event or leave a
            // partial allocation behind. Ground-blocked escorts were resolved
            // in the complete plan before entering this transaction.
            for(ARogueEnemy* Member:Members)
            {
                MajorEncounterActors.Remove(Member);TimedFormationActors.Remove(Member);
                Enemies.Remove(Member);Member->Destroy();
            }
            InvalidateEnemySeparation();
            return 0;
        }
        if(!Enemy)continue;
        Members.Add(Enemy);
        if(bDesignated&&ARogueEnemy::IsEliteKind(M.Kind))Champion=Enemy;
        const auto& F=M.Formation;
        if(F.Role!=ERogueEnemyFormationRole::None)
            Enemy->ConfigureFormation(F.Role,F.Anchor,F.Forward,F.Slot,F.MemberCount,F.InitialRadius,F.Rotation,F.PhaseOffset,F.GroupId);
    }
    if(Champion)
    {
        PowerEncounterEnemies[PowerEncounterIndex]=Champion;
        PowerEncounterCommitted[PowerEncounterIndex]=true;
    }
    if(!Members.IsEmpty())Announce(RogueEncounterDirector::FormationName(Pattern,IsAshenDunes()),5.f);
    return Members.Num();
}

float ARogueGameMode::GetWardenArrivalMinimumDistance() const
{
    const float Width=Hero && Hero->Camera ? Hero->Camera->OrthoWidth : 1030.f;
    return FMath::Clamp(Width*.4f,280.f,330.f);
}

bool ARogueGameMode::FindWardenArrivalLocation(FVector& OutLocation) const
{
    return FindMajorArrivalLocation(IsMourningCauseway()?ARogueEnemy::AeacusKind:IsAshenDunes()?24:5,OutLocation);
}

bool ARogueGameMode::FindMajorArrivalLocation(int32 Kind,FVector& OutLocation) const
{
    if (!Hero || !Hero->Camera) return false;
    const FVector Origin=Hero->GetActorLocation();
    const float MinimumDistance=GetWardenArrivalMinimumDistance();
    const float DesiredDistance=FMath::Max(MinimumDistance,FMath::Min(600.f,Hero->Camera->OrthoWidth*.45f));
    const float Radius=EnemyArchetypes.IsValidIndex(Kind) ? FMath::Max(1.f,EnemyArchetypes[Kind].Radius) : 65.f;
    const auto TryArrival=[&](const FVector& Candidate)
    {
        const FVector Resolved=ARogueArena::ResolveMovement(Candidate,Candidate,Radius+6.f,this);
        const FVector Verified=ARogueArena::ResolveMovement(Resolved,Resolved,Radius+6.f,this);
        if(!Verified.Equals(Resolved,.5f)||!ARogueArena::IsPositionClear(Resolved,Radius+6.f,this)||
            !ARogueArena::IsWaterPathClear(Resolved,Resolved,Radius+6.f,this))return false;
        if (FVector::DistSquared2D(Resolved,Origin)<FMath::Square(MinimumDistance)) return false;
        if (!Hero->IsPointInCombatView(Resolved,FMath::Max(65.f,Radius))) return false;
        {
            for(const ARogueEnemy* Other:Enemies)if(IsValid(Other)&&!Other->bDead&&FVector::DistSquared2D(Resolved,Other->GetActorLocation())<FMath::Square(Radius+Other->CollisionRadius+24.f))return false;
            if(Summons)for(const ARogueSummon* Ally:Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&FVector::DistSquared2D(Resolved,Ally->GetActorLocation())<FMath::Square(Radius+42.f))return false;
        }
        OutLocation=Resolved;
        return true;
    };
    // Keep the established near-edge arrival preference before searching farther.
    FRandomStream ArrivalRandom(RunSeed^0x731B2A5);
    const float StartAngle=ArrivalRandom.FRandRange(0.f,360.f);
    for (int32 Ring=0;Ring<4;++Ring)
    {
        const float Distance=FMath::Lerp(DesiredDistance,MinimumDistance,float(Ring)/3.f);
        for (int32 Index=0;Index<32;++Index)
            if(TryArrival(Origin+FVector::ForwardVector.RotateAngleAxis(StartAngle+Index*11.25f,FVector::UpVector)*Distance))return true;
    }
    // Living scheduled ranks can fill all four preferred radii without filling
    // the combat view. Search its remaining visible ground instead of waiting
    // for a different encounter to die. Bound every ray by the same projection
    // and safe margins used by IsPointInCombatView, including viewport aspect.
    int32 ViewWidth=0,ViewHeight=0;
    if(const APlayerController* Controller=Cast<APlayerController>(Hero->GetController()))Controller->GetViewportSize(ViewWidth,ViewHeight);
    const float Aspect=ViewWidth>0&&ViewHeight>0?float(ViewWidth)/ViewHeight:16.f/9.f;
    const float Margin=FMath::Max(65.f,Radius);
    const float HalfWidth=Hero->Camera->OrthoWidth*.5f;
    const float HorizontalLimit=FMath::Max(30.f,HalfWidth-Margin);
    const float UpperLimit=FMath::Max(30.f,HalfWidth/Aspect-Margin-35.f);
    const float LowerLimit=FMath::Max(30.f,HalfWidth/Aspect-Margin-15.f);
    for(int32 Ring=1;Ring<=12;++Ring)
    {
        for(int32 Index=0;Index<64;++Index)
        {
            const FVector Direction=FVector::ForwardVector.RotateAngleAxis(StartAngle+Index*5.625f,FVector::UpVector);
            const float Horizontal=FVector::DotProduct(Direction,Hero->Camera->GetRightVector());
            const float Vertical=FVector::DotProduct(Direction,Hero->Camera->GetUpVector());
            float Limit=TNumericLimits<float>::Max();
            if(FMath::Abs(Horizontal)>KINDA_SMALL_NUMBER)Limit=HorizontalLimit/FMath::Abs(Horizontal);
            if(FMath::Abs(Vertical)>KINDA_SMALL_NUMBER)Limit=FMath::Min(Limit,(Vertical>0.f?UpperLimit:LowerLimit)/FMath::Abs(Vertical));
            if(!FMath::IsFinite(Limit)||Limit<=DesiredDistance||Limit==TNumericLimits<float>::Max())continue;
            const float Distance=FMath::Lerp(DesiredDistance,Limit,float(Ring)/12.f);
            if(TryArrival(Origin+Direction*Distance))return true;
        }
    }
    // A narrow or blocked view is not permission to materialize on the hero or
    // let allies attack an unseen boss. Retry as the player finds open ground.
    return false;
}

void ARogueGameMode::BeginWardenEncounter()
{
    if(!Hero||Phase!=ERoguePhase::Playing||bVictoryPending||bBossSpawned)return;
    NextWardenArrivalAttempt=RunTime+1.f;
    FVector Arrival;
    if(!FindWardenArrivalLocation(Arrival))
    {
        if(AnnouncementRemaining<=0.f)Announce(IsMourningCauseway()?TEXT("AEACUS APPROACHES / Find open ground for his arrival"):IsAshenDunes()?TEXT("TALOS APPROACHES / Find open ground for its arrival"):TEXT("THE WARDEN APPROACHES / Find open ground for its arrival"),3.f);
        return;
    }
    // This allocation belongs to the Warden alone. Other scheduled enemies,
    // projectiles, pending events and earned rewards survive its arrival.
    TGuardValue<int32> Budget(ScheduledSpawnAllocation,1);
    Boss=SpawnEnemy(IsMourningCauseway()?ARogueEnemy::AeacusKind:IsAshenDunes()?24:5,&Arrival);
    bBossSpawned=IsValid(Boss);
    if(!bBossSpawned)return;
    if(Expedition){Expedition->ActivateMagnet();Expedition->CollectEarnedEquipment();}
    else if(Obols)Obols->AttractAll();
    SpawnCountdown=5.f;
    NextMajorAttackTime=NextMinorAttackTime=RunTime+2.f;
    Announce(IsMourningCauseway()?TEXT("AEACUS, JUDGE OF THE DEAD / The final judgment begins"):IsAshenDunes()?TEXT("TALOS, THE LAST SENTINEL / The final battle begins"):TEXT("THE STYGIAN WARDEN / The final battle begins"),6.f);
    FRogueAudio::Play(this,TEXT("WardenArrival"));
}

bool ARogueGameMode::BeginMinibossEncounter(int32 PowerEncounterIndex)
{
    NextMinibossArrivalAttempt=RunTime+1.f;
    if(!Hero||Phase!=ERoguePhase::Playing||bVictoryPending||bMinibossEncounterStarted)return false;
    if(PowerEncounterIndex!=INDEX_NONE&&(PowerEncounterIndex!=1||!PowerScrolls||PowerScrolls->IsEncounterDefeated(1)))return false;
    FVector Arrival;
    const int32 MinibossKind=IsAshenDunes()?21:ARogueEnemy::MinibossKind;
    if(!FindMajorArrivalLocation(MinibossKind,Arrival))return false;
    TGuardValue<int32> Budget(ScheduledSpawnAllocation,1);
    Miniboss=SpawnEnemy(MinibossKind,&Arrival);
    if(!IsValid(Miniboss))return false;
    if(PowerEncounterIndex==1&&PowerEncounterEnemies.IsValidIndex(1))
    {PowerEncounterEnemies[1]=Miniboss;PowerEncounterCommitted[1]=true;}
    bMinibossEncounterStarted=true;
    SpawnCountdown=4.f;
    NextMajorAttackTime=NextMinorAttackTime=RunTime+2.4f;
    Announce(IsAshenDunes()?TEXT("THE SCORPION KING / The buried court awakens"):TEXT("ASTERION, THE EXILED BULL / The old oath demands an answer"),5.f);
    FRogueAudio::Play(this,TEXT("AsterionArrival"));
    return true;
}

void ARogueGameMode::ClearRunActors()
{
    ResetCausewaySchedule();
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
    if (PowerScrolls) PowerScrolls->Reset();
    ActivePowerScrollId=0;bPowerEncounterScheduleActive=false;PowerEncounterEnemies.Reset();
    for(bool& Committed:PowerEncounterCommitted)Committed=false;
    for(float& Attempt:NextPowerEncounterAttempt)Attempt=0.f;
    RogueEnemyFormations::CancelTerrainRingPlans(this);
    RogueEnemyFormations::CancelShieldPincerPlans(this);
    for(int32 Index=0;Index<2;++Index){ShieldRingDelivered[Index]=false;NextShieldRingAttempt[Index]=0.f;}
    ShieldRingSpawnPopulationLimit=0;ScheduledSpawnAllocation=0;
    ShieldPincerSpawnPopulationLimit=0;PincerActors.Reset();
    for(int32 I=0;I<2;++I)
    {ShieldPincerDelivered[I]=ShieldPincerExpired[I]=false;NextShieldPincerAttempt[I]=0.f;PincerSpawnTime[I]=-1.f;PincerAttempts[I]=0;PincerLastReason[I]=NAME_None;}
    MajorEncounterActors.Reset();TimedFormationActors.Reset();PendingTimedFormations.Reset();
    DunesLateRewardFactors.Reset();
    CachedTimedFormationBudget=FTimedFormationBudget();
    RingAttempts=RingsSpawned=0;RingFirstDueTime=RingLastAttemptTime=RingLastSpawnTime=-1.f;RingLastReason=NAME_None;
    // Take a snapshot before destroying actors so iteration never depends on a mutating registry.
    TArray<AActor*> OldActors;
    for (TActorIterator<ARogueEnemy> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueProjectile> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueDunesBolt> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARoguePickup> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueCombatEffect> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (TActorIterator<ARogueWarningSigil> It(GetWorld()); It; ++It) OldActors.Add(*It);
    for (AActor* Actor : OldActors) Actor->Destroy();
    Enemies.Reset();EnemySeparation.Reset();
    IntactFormationBlockers.Reset();FormationBlockersRegistry=nullptr;FormationBlockersRegistryCount=0;
    FormationBlockersFrame=MAX_uint64;FormationBlockersBuilds=0;InvalidateFormationBlockers();
    Boss = nullptr;
    Miniboss=nullptr;bMinibossEncounterStarted=false;NextMinibossArrivalAttempt=0.f;
}

void ARogueGameMode::StartRun()
{
    if(IsDescentPoolDeparturePending())return;
    if (const UGameInstance* Instance=GetGameInstance())
        if (const auto* LaunchFlow=Instance->GetSubsystem<URogueLaunchSubsystem>();LaunchFlow&&LaunchFlow->GetState().BlocksLobbyInput()) return;
    if (const auto* Instance = GetGameInstance())
        if (const auto* Telemetry = Instance->GetSubsystem<URogueTelemetrySubsystem>(); Telemetry && Telemetry->IsStartupConsentPending()) return;
    if (Phase == ERoguePhase::Playing || Phase == ERoguePhase::ChoosingBoon || Phase == ERoguePhase::Paused || Phase == ERoguePhase::Interacting) return;
    if (ARogueHero* ControlledHero = Cast<ARogueHero>(UGameplayStatics::GetPlayerPawn(this, 0))) Hero = ControlledHero;
    if (!Hero || !Progression) return;
    if(!IsExpeditionUnlocked(SelectedMapId))
    {Announce(RogueMaps::IsCauseway(SelectedMapId)?TEXT("Defeat Talos in the Ashen Dunes to unlock the Mourning Causeway."):TEXT("Defeat the Stygian Warden to unlock the Ashen Dunes."),4.f);return;}
    if (!Divinity) { Divinity=NewObject<URogueDivinity>(this); Divinity->Initialize(this); }
    if (!PowerScrolls) { PowerScrolls=NewObject<URoguePowerScrolls>(this); PowerScrolls->Initialize(this); }
    if (Progression->HasAnyPendingReroll())
    {
        OpenSanctuaryMenu(5);
        Announce(TEXT("Finish your forge choice before descending."),4.f);
        return;
    }
    ClearRunActors();
    if(ActiveMapId!=SelectedMapId)RunDuration=RogueMaps::Duration(SelectedMapId);
    ActiveMapId=SelectedMapId;
    FParse::Value(FCommandLine::Get(),TEXT("RogueRunDuration="),RunDuration);
    RunDuration=FMath::Max(5.f,RunDuration);
    RunTime = 0.f;
    RunCharacterId=Progression->GetActiveCharacterId();
    RunCharacterExperienceEarned=0;
    RunCharacterLevelBefore=RunCharacterLevelAfter=Progression->GetCharacterLevel(RunCharacterId);
    RunDifficulty = Progression->GetDifficultyEffects();
    RunDifficultyRanks=0;
    for(const auto& Definition:RogueSanctuaryUpgrades::DifficultyCatalog()) RunDifficultyRanks+=Progression->GetDifficultySelectedRank(Definition.Id);
    Divinity->StartRunChoices();
    Level = 1;
    Experience = 0; PendingGrantedLevels=0;
    ExperienceFraction = 0.0;
    FinalSurgeExperienceFraction = 0.0;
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
    DunesLateRandom.Initialize(RunSeed ^ 0x291F64D);
    ExperienceRandom.Initialize(RunSeed ^ 0x58C71A9);
    RarePickupRandom.Initialize(RunSeed ^ 0x617BC25);
    SpawnCountdown = 0.5f;
    NextEliteTime=FMath::Max(5.f,RunDuration*.1f/FMath::Clamp(RunDifficulty.EliteFrequencyMultiplier,1.f,2.f));
    LastEncounterChapter = INDEX_NONE;
    EncounterGraceUntil = NextMajorAttackTime = NextMinorAttackTime = NextWardenArrivalAttempt = 0.f;
    PendingMajorAttacks.Reset();bPreviousSharedAttackWasMajor=false;
    bTrialWasActive = false;
    bBossSpawned = false;
    bInSanctuary=false; bSanctuaryMenuOpen=false; SanctuaryFocus=-1;
    bPoolDestinationSession=false;bPoolConfirmationArmed=false;SelectedMapBeforePool=NAME_None;DescentPoolEntry.Reset();
    if(!bArtPreview)for(TActorIterator<ARogueArena> It(GetWorld());It;++It) {It->SetExpeditionMap(ActiveMapId);It->SetSanctuary(false);}
    Hero->SetActorLocation(FVector::ZeroVector);
    Hero->ResetForRun();
    Phase = ERoguePhase::Playing;
    bPowerEncounterScheduleActive=!bArtPreview;
    PowerEncounterEnemies.SetNum(RogueEncounterDirector::PowerEncounterCount);
    if(bPowerEncounterScheduleActive)PowerScrolls->StartRun();
    if(Expedition&&!bArtPreview)Expedition->StartScarcityObjective();
    if(Divinity&&!bArtPreview)Divinity->StartDivineSpark();
    if (!RunReport) RunReport = NewObject<URogueRunReport>(this);
    RunReport->BeginRun(this);
    if (auto* Instance = GetGameInstance())
        if (auto* Telemetry = Instance->GetSubsystem<URogueTelemetrySubsystem>()) Telemetry->BeginRun(RunId);
    if (Expedition&&!bArtPreview) Expedition->RefreshPresentation();
    Announce(IsMourningCauseway()?TEXT("THE MOURNING CAUSEWAY / Survive thirty minutes, then face Aeacus"):IsAshenDunes()?TEXT("THE ASHEN DUNES  /  Survive until Talos awakens"):TEXT("SHORES OF STYX  •  Survive until the Warden appears"), 5.f);
    UE_LOG(LogTemp, Display, TEXT("ROGUE RUN START id=%s seed=%d duration=%.1f map=%s"), *RunId.ToString(), RunSeed, RunDuration,*ActiveMapId.ToString());
}

void ARogueGameMode::ReturnToPreparation()
{
    if (Phase == ERoguePhase::Playing || Phase == ERoguePhase::ChoosingBoon || Phase == ERoguePhase::Paused || Phase == ERoguePhase::Interacting) return;
    ClearRunActors();
    Phase = ERoguePhase::Preparation;
    RunDifficulty = FRogueDifficultyEffects();
    bInSanctuary=true; bSanctuaryMenuOpen=false; SanctuaryFocus=-1;
    DescentPoolEntry.Reset();bPoolDestinationSession=false;bPoolConfirmationArmed=false;SelectedMapBeforePool=NAME_None;
    DescentDepartureElapsed=-1.f;DescentRevealRemaining=0.f;
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It) It->SetSanctuary(true);
    BoonRanks.Init(0, URogueProgression::GetBoons().Num());
    BoonRarities.Init(ERogueRarity::Common, BoonRanks.Num());
    BoonChoiceRarities.Reset();
    BoonChoices.Reset();
    if (Hero)
    {
        Hero->SetActorLocation(RogueLobbyLayout::Arrival());
        Hero->ResetForRun();
    }
}

void ARogueGameMode::TogglePause()
{
    if (Divinity && Divinity->IsEvolutionChoiceRequired()) return;
    if (bRunOverviewOpen) { ToggleRunOverview(); return; }
    if (Phase == ERoguePhase::Playing) Phase = ERoguePhase::Paused;
    else if (Phase == ERoguePhase::Paused) Phase = ERoguePhase::Playing;
}

void ARogueGameMode::ToggleRunOverview()
{
    if (Divinity && Divinity->IsEvolutionChoiceRequired()) return;
    if (bRunOverviewOpen)
    {
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
            if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD())) HUD->ClearRunOverviewFocus();
        bRunOverviewOpen=false;
        Phase=OverviewReturnPhase;
        return;
    }
    if (bInSanctuary || (Phase!=ERoguePhase::Playing && Phase!=ERoguePhase::Paused && Phase!=ERoguePhase::ChoosingBoon && Phase!=ERoguePhase::Interacting)) return;
    OverviewReturnPhase=Phase;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
        if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD())) HUD->ResetRunOverview();
    bRunOverviewOpen=true;
    Phase=ERoguePhase::Paused;
    if(Hero) Hero->SetMoveInput(FVector2D::ZeroVector);
}

void ARogueGameMode::UpdateSanctuaryFocus()
{
    if(!IsValid(Hero) || !bInSanctuary || Phase!=ERoguePhase::Preparation || bSanctuaryMenuOpen || bRunOverviewOpen || IsDescentPoolDeparturePending())
    { SanctuaryFocus=INDEX_NONE; return; }
    const double RadiusSquared=FMath::Square(double(SanctuaryInteractionRadius));
    if(SanctuaryFocus>0 && SanctuaryFocus<UE_ARRAY_COUNT(RogueInteractions::Stations) &&
        FVector::DistSquared2D(Hero->GetActorLocation(),RogueLobbyLayout::StationApproach(SanctuaryFocus))<=RadiusSquared) return;
    SanctuaryFocus=INDEX_NONE;
    double Best=RadiusSquared;
    // The pool is entered by walking into its inner water, never by pressing
    // Interact at the shoreline or after cancelling while still in the basin.
    for(int32 I=1;I<UE_ARRAY_COUNT(RogueInteractions::Stations);++I)
    {
        const double Distance=FVector::DistSquared2D(Hero->GetActorLocation(),RogueLobbyLayout::StationApproach(I));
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
    if(!IsValid(Hero) || bRunOverviewOpen || bSanctuaryMenuOpen || IsDescentPoolDeparturePending()) return false;
    if(!bInSanctuary) return Phase==ERoguePhase::Playing && Expedition && Expedition->GetFocusedInteraction(Out);
    if(Phase!=ERoguePhase::Preparation || SanctuaryFocus<=0 || SanctuaryFocus>=UE_ARRAY_COUNT(RogueInteractions::Stations)) return false;
    const auto& Station=RogueInteractions::Stations[SanctuaryFocus];
    if(FVector::DistSquared2D(Hero->GetActorLocation(),RogueLobbyLayout::StationApproach(SanctuaryFocus))>FMath::Square(SanctuaryInteractionRadius)) return false;
    Out.TargetId=FName(Station.Id); Out.ObjectName=Station.Name; Out.Action=Station.Action;
    Out.WorldPosition=RogueLobbyLayout::StationFoot(SanctuaryFocus);
    Out.WorldAnchor=Out.WorldPosition+RogueWorldProjection::Up()*Station.Height+FVector(0,0,2);
    static const FName VisualTags[]={TEXT("Gate"),TEXT("Armory"),TEXT("Shrine"),TEXT("Archive"),TEXT("Anvil"),TEXT("DifficultyLight"),TEXT("BlessingAltar"),TEXT("Dealer"),TEXT("Quests")};
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)
        if(It->GetSceneryWorldAnchor(VisualTags[SanctuaryFocus],Out.WorldAnchor))break;
    return true;
}

FString ARogueGameMode::GetSanctuaryPrompt() const
{
    FRogueInteractionPrompt Prompt;
    const auto* Controller=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    return bInSanctuary && GetFocusedInteraction(Prompt)?(Controller?Controller->GetInteractionGlyph():ARoguePlayerController::GetInteractKey().GetDisplayName().ToString())+TEXT("  ")+Prompt.Action:FString();
}

void ARogueGameMode::InteractSanctuary()
{
    if (const UGameInstance* Instance=GetGameInstance())
        if (const auto* LaunchFlow=Instance->GetSubsystem<URogueLaunchSubsystem>();LaunchFlow&&LaunchFlow->GetState().BlocksLobbyInput()) return;
    FRogueInteractionPrompt Prompt;
    if(!bInSanctuary || !GetFocusedInteraction(Prompt)) return;
    if(SanctuaryFocus>=0) OpenSanctuaryMenu(SanctuaryFocus>=3 ? SanctuaryFocus+1 : SanctuaryFocus);
}

void ARogueGameMode::OpenSanctuaryMenu(int32 Tab)
{
    if (const UGameInstance* Instance=GetGameInstance())
        if (const auto* LaunchFlow=Instance->GetSubsystem<URogueLaunchSubsystem>();LaunchFlow&&LaunchFlow->GetState().BlocksLobbyInput()) return;
    if(!bInSanctuary || Phase!=ERoguePhase::Preparation || IsDescentPoolDeparturePending()) return;
    bSanctuaryMenuOpen=true;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
        if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD())) HUD->SetPreparationTab(FMath::Clamp(Tab,0,9));
    if(Hero) { Hero->SetMoveInput(FVector2D::ZeroVector); Hero->RefreshStats(); }
}

void ARogueGameMode::CloseSanctuaryMenu()
{
    if(IsDescentPoolDeparturePending())return;
    if(bPoolDestinationSession)
    {
        if(!SelectedMapBeforePool.IsNone())SelectedMapId=SelectedMapBeforePool;
        bPoolDestinationSession=false;bPoolConfirmationArmed=false;SelectedMapBeforePool=NAME_None;
    }
    if(IsValid(Hero)&&RogueLobbyLayout::ContainsPoolActivation(Hero->GetActorLocation(),-45.f))DescentPoolEntry.SuppressUntilExit();
    bSanctuaryMenuOpen=false;
    if(Hero) Hero->RefreshStats();
    UpdateSanctuaryFocus();
}

void ARogueGameMode::CullDistantActors()
{
    if(!Hero) return;
    const FVector Position=Hero->GetActorLocation();
    const float Limit=3000.f;
    // All mobile ordinary enemies, including Mourning Idols between casts,
    // retain their identity and rewards through the normal pursuit director.
    for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)
    {
        if (It->Kind == ERoguePickupKind::Experience || It->Kind == ERoguePickupKind::Obol || It->Kind==ERoguePickupKind::PowerScroll || It->Kind==ERoguePickupKind::DivineSpark) continue; // Run ledgers preserve distant awards.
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
    InvalidateEnemySeparation();
    for(auto& Pair:RingCenters)Pair.Value.Center+=InOffset;
    Pursuit.ApplyWorldOffset(InOffset);
    if(Divinity) Divinity->ApplyWorldOffset(InOffset);
    if(Divinity) Divinity->ApplyDivineSparkWorldOffset(InOffset,bWorldShift);
    if(Obols) Obols->ApplyWorldOffset(InOffset,bWorldShift);
    if(PowerScrolls) PowerScrolls->ApplyWorldOffset(InOffset,bWorldShift);
    if(Expedition)Expedition->ApplyScarcityWorldOffset(InOffset,bWorldShift);
    if(GetWorld())if(auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>())Text->ApplyWorldOffset(InOffset);
}

void ARogueGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    EnemySeparation.Reset();
    IntactFormationBlockers.Reset();InvalidateFormationBlockers();
    FRogueAudio::Shutdown(this);
    Super::EndPlay(Reason);
}

FString ARogueGameMode::GetRunInteractionPrompt() const { return Expedition ? Expedition->GetInteractionPrompt() : FString(); }
FString ARogueGameMode::GetRunInteractionTitle() const { return Expedition ? Expedition->GetInteractionTitle() : FString(); }
TArray<FRogueWorldChoice> ARogueGameMode::GetRunInteractionChoices() const { return Expedition ? Expedition->GetChoices() : TArray<FRogueWorldChoice>(); }
bool ARogueGameMode::HasRunInteractionChoice() const { return Expedition && Expedition->HasChoice(); }
void ARogueGameMode::InteractWorld() { if(HasActiveMiniboss()){Announce(IsAshenDunes()?TEXT("Defeat the Scorpion King before invoking another seal."):TEXT("Defeat Asterion before invoking another seal."),2.f);return;} if (bVictoryPending || (IsValid(Boss) && !Boss->bDead)) { Announce(IsMourningCauseway()?TEXT("Defeat Aeacus before invoking another seal."):IsAshenDunes()?TEXT("Defeat Talos before invoking another seal."):TEXT("The Warden's passage holds the seals."),2.f); return; } if (Expedition) Expedition->Interact(); }
void ARogueGameMode::ChooseWorldInteraction(int32 ChoiceId) { if (Expedition) Expedition->Choose(ChoiceId); }
void ARogueGameMode::CancelWorldInteraction() { if (Expedition) Expedition->Cancel(); }
void ARogueGameMode::ApplyWorldBonuses(FRogueStats& Stats) const { if (Expedition) Expedition->ApplyBonuses(Stats); if (Divinity) Divinity->ApplyStats(Stats); }
FString ARogueGameMode::GetWorldBlessingText() const { return Expedition ? Expedition->GetBlessingText() : FString(); }
FString ARogueGameMode::GetWorldObjectiveText() const { return Expedition ? Expedition->GetObjectiveText() : FString(); }
float ARogueGameMode::GetWorldObjectiveProgress() const { return Expedition ? Expedition->GetObjectiveProgress() : 0.f; }

int32 ARogueGameMode::GetEnemyPopulationLimit() const
{
    const float LatePressure=IsAshenDunes()&&bDunesLatePressureEnabled&&RunTime<RunDuration?
        RogueMaps::DunesLateDensityMultiplier(RunTime):1.f;
    const int32 MapLimit=IsMourningCauseway()?FMath::RoundToInt(MaximumEnemies*RogueCausewaySchedule::Density(RunTime,bCausewayPressureEnabled)):IsAshenDunes()?FMath::RoundToInt(MaximumEnemies*RogueMaps::Density(RunTime)*LatePressure):MaximumEnemies;
    return RogueEncounterDirector::PopulationLimit(MapLimit,RunDifficulty.OrdinarySpawnRateMultiplier);
}

int32 ARogueGameMode::GetOrdinaryEnemyPopulationCount() const
{
    int32 Count=0;
    for(ARogueEnemy* Enemy:Enemies)
    {
        if(!IsValid(Enemy)||Enemy->bDead||Enemy->IsActorBeingDestroyed())continue;
        if(Enemy->bDivineSparkGuard||MajorEncounterActors.Contains(Enemy)||TimedFormationActors.Contains(Enemy)||PincerActors.Contains(Enemy))continue;
        const auto Formation=Enemy->GetFormationSnapshot();
        if(Formation.Role!=ERogueEnemyFormationRole::ShieldRing||!Formation.TerrainPath.IsValid())++Count;
    }
    return Count;
}

int32 ARogueGameMode::GetAllocatedRingPopulationCount() const
{
    int32 Count=0;
    for(const ARogueEnemy* Enemy:Enemies)
    {
        if(!IsValid(Enemy)||Enemy->bDead||Enemy->IsActorBeingDestroyed())continue;
        const auto Formation=Enemy->GetFormationSnapshot();
        if(Formation.Role==ERogueEnemyFormationRole::ShieldRing&&Formation.TerrainPath.IsValid())++Count;
    }
    return Count;
}

int32 ARogueGameMode::GetScheduledEncounterPopulationCount(bool bMajor) const
{
    int32 Count=0;
    const auto& Actors=bMajor?MajorEncounterActors:TimedFormationActors;
    for(const auto& Weak:Actors)
        if(const auto* Enemy=Weak.Get();IsValid(Enemy)&&!Enemy->bDead&&!Enemy->IsActorBeingDestroyed())++Count;
    return Count;
}

int32 ARogueGameMode::GetTimedFormationPopulationLimit() const
{
    if(IsMourningCauseway())return RogueCausewaySchedule::TimedReservation;
    // The complete finite timetable is reserved, so earlier surviving waves
    // cannot consume a later event's allocation. Difficulty has at most 2x cadence.
    const float Frequency=FMath::Clamp(RunDifficulty.EliteFrequencyMultiplier,1.f,2.f);
    if(CachedTimedFormationBudget.Duration==RunDuration&&CachedTimedFormationBudget.Frequency==Frequency&&CachedTimedFormationBudget.Seed==RunSeed)
        return CachedTimedFormationBudget.Count;
    const float Cadence=FMath::Max(5.f,RunDuration*.1f/Frequency);
    int32 Count=0;
    for(float Due=Cadence;Due<RunDuration;Due+=Cadence)
    {
        const auto Beat=RogueEncounterDirector::Evaluate(Due,RunDuration,RunSeed);
        if(Beat.Formation!=ERogueEncounterFormation::ShieldRing&&
            !(IsAshenDunes()&&RogueShieldPincerSchedule::ReplacesOrdinaryFormation(Due,RunDuration)))
            Count+=RogueEncounterDirector::FormationKinds(Beat.Formation,5,0,RunTime).Num();
    }
    CachedTimedFormationBudget={RunSeed,Count,RunDuration,Frequency};
    return Count;
}

int32 ARogueGameMode::GetTotalEnemyPopulationLimit() const
{
    int32 Ordinary=GetEnemyPopulationLimit();
    if(IsMourningCauseway())return Ordinary>0?FMath::Max(Ordinary,GetOrdinaryEnemyPopulationCount())+32+RogueCausewaySchedule::TimedReservation+10:0;
    // Restoring the boss support limit cannot revoke reservations while late
    // survivors are still alive. They remain in place; no forced cleanup reward.
    if(Ordinary>0&&IsAshenDunes()&&bDunesLatePressureEnabled&&RunTime>=RunDuration)
        Ordinary=FMath::Max(Ordinary,GetOrdinaryEnemyPopulationCount());
    return Ordinary>0?Ordinary+720+32+GetTimedFormationPopulationLimit()+
        (IsAshenDunes()?RogueShieldPincerSchedule::ReservedPopulation+5:0):0;
}

int32 ARogueGameMode::GetShieldRingPopulationLimit() const
{
    if(GetEnemyPopulationLimit()<=0)return 0;
    const float Width=Hero&&Hero->Camera?Hero->Camera->OrthoWidth:1500.f;
    const float Radius=EnemyArchetypes.IsValidIndex(ARogueEnemy::ShieldSkeletonKind)?EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius:30.f;
    const int32 Allocated=GetAllocatedRingPopulationCount();
    const int32 Requested=RogueEnemyFormations::RingReservationCount(Width,Radius,RogueEnemyFormations::ViewAspect(this));
    // Both authored groups have room together; changing zoom cannot revoke
    // already assigned slots, including broken-shield and released survivors.
    const int32 Allowance=FMath::Clamp(FMath::Max(2*Requested,Allocated),0,720);
    return FMath::Min(GetTotalEnemyPopulationLimit(),Enemies.Num()+FMath::Max(0,Allowance-Allocated));
}

FVector ARogueGameMode::GetEnemySeparation(const ARogueEnemy* Enemy,FVector Position)
{
    return EnemySeparation.Calculate(Enemies,Enemy,Position,GFrameCounter,GetWorld()&&GetWorld()->bInTick);
}

bool ARogueGameMode::IsInsideDescentPool() const
{
    return IsValid(Hero)&&bInSanctuary&&RogueLobbyLayout::ContainsPoolActivation(Hero->GetActorLocation());
}

void ARogueGameMode::UpdateDescentPool()
{
    if(!IsValid(Hero)||!bInSanctuary||Phase!=ERoguePhase::Preparation||bArtPreview)return;
    bool bOpeningBlocked=false;
    if(const UGameInstance* Instance=GetGameInstance())
    {
        if(const auto* Launch=Instance->GetSubsystem<URogueLaunchSubsystem>())bOpeningBlocked=Launch->GetState().BlocksLobbyInput();
        if(const auto* Telemetry=Instance->GetSubsystem<URogueTelemetrySubsystem>())bOpeningBlocked|=Telemetry->IsStartupConsentPending();
    }
    // A held Enter/A or mouse activation that existed before the menu opened
    // must be released before it can confirm the new destination screen.
    if(bPoolDestinationSession&&!bPoolConfirmationArmed)
    {
        const auto* Controller=UGameplayStatics::GetPlayerController(this,0);
        bPoolConfirmationArmed=!Controller||(!Controller->IsInputKeyDown(EKeys::Enter)&&
            !Controller->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom)&&!Controller->IsInputKeyDown(EKeys::LeftMouseButton));
    }
    const bool bOutside=!RogueLobbyLayout::ContainsPoolActivation(Hero->GetActorLocation(),-45.f);
    const bool bCanOpen=!bOpeningBlocked&&!bSanctuaryMenuOpen&&!bRunOverviewOpen;
    if(!DescentPoolEntry.Update(IsInsideDescentPool(),bOutside,bCanOpen))return;
    SelectedMapBeforePool=SelectedMapId;bPoolDestinationSession=true;bPoolConfirmationArmed=false;
    OpenSanctuaryMenu(0);
    if(!bSanctuaryMenuOpen)
    { bPoolDestinationSession=false;SelectedMapBeforePool=NAME_None;return; }
    if(auto* Controller=UGameplayStatics::GetPlayerController(this,0))
        if(auto* HUD=Cast<ARogueHUD>(Controller->GetHUD()))HUD->ResetDestinationPreview();
    FRogueAudio::Play(this,TEXT("Menu"));
}

bool ARogueGameMode::BeginDescentFromPool()
{
    if(!bPoolDestinationSession||!bPoolConfirmationArmed||!bInSanctuary||Phase!=ERoguePhase::Preparation||
        !bSanctuaryMenuOpen||IsDescentPoolDeparturePending()||!IsValid(Hero)||!Progression||!IsExpeditionUnlocked(SelectedMapId))return false;
    if(Progression->HasAnyPendingReroll())
    { OpenSanctuaryMenu(5);Announce(TEXT("Finish your forge choice before descending."),4.f);return false; }
    DescentDepartureElapsed=0.f;DescentRevealRemaining=0.f;bSanctuaryMenuOpen=false;SanctuaryFocus=INDEX_NONE;
    Hero->SetMoveInput(FVector2D::ZeroVector);
    return true;
}

float ARogueGameMode::GetDescentPoolDepartureProgress() const
{
    return IsDescentPoolDeparturePending()?FMath::Clamp(DescentDepartureElapsed/.45f,0.f,1.f):0.f;
}

float ARogueGameMode::GetDescentPoolFadeOpacity() const
{
    return IsDescentPoolDeparturePending()?GetDescentPoolDepartureProgress():FMath::Clamp(DescentRevealRemaining/.3f,0.f,1.f);
}

const TArray<TWeakObjectPtr<ARogueEnemy>>& ARogueGameMode::GetIntactFormationBlockers()
{
    // Cache membership, never transforms or collision state. Manual callers can
    // edit the public registry between calls, so only real world ticks reuse it.
    const bool bWorldTick=GetWorld()&&GetWorld()->bInTick;
    if(!bWorldTick||bFormationBlockersDirty||FormationBlockersFrame!=GFrameCounter||
        FormationBlockersRegistry!=Enemies.GetData()||FormationBlockersRegistryCount!=Enemies.Num())
    {
        IntactFormationBlockers.Reset();
        for(ARogueEnemy* Enemy:Enemies)
            if(IsValid(Enemy)&&(Enemy->IsIntactShieldRingMember()||Enemy->IsIntactShieldPincerMember()))
                IntactFormationBlockers.Add(Enemy);
        FormationBlockersRegistry=Enemies.GetData();FormationBlockersRegistryCount=Enemies.Num();
        FormationBlockersFrame=GFrameCounter;bFormationBlockersDirty=false;++FormationBlockersBuilds;
    }
    return IntactFormationBlockers;
}

void ARogueGameMode::BeginEnemySeparationProfile(bool bFullScan)
{
    // Measurement and the exact old-loop comparison are opt-in audit tools only.
    if(FApp::IsUnattended()&&(FParse::Param(FCommandLine::Get(),TEXT("RogueSiegeAudit"))||
        FParse::Param(FCommandLine::Get(),TEXT("RogueDunesLateAudit"))||
        FParse::Param(FCommandLine::Get(),TEXT("RogueCausewayPressureAudit"))))EnemySeparation.ConfigureProfiling(bFullScan);
}

ARogueEnemy* ARogueGameMode::SpawnEnemy(int32 Kind, const FVector* Location)
{
    if (bVictoryPending) return nullptr;
    // Preserve the tested shield-ring actor role; all other ordinary Shores
    // requests become desert roles before placement and archetype lookup.
    if(IsAshenDunes()&&Kind<15&&Kind!=13&&Kind!=5&&Kind!=12)Kind=RogueMaps::OrdinaryKind(Kind);
    if (!RogueEncounterDirector::CanSpawnKind(Kind,RunTime)) return nullptr;
    if(!Hero)return nullptr;
    const bool bRingAllocation=Kind==ARogueEnemy::ShieldSkeletonKind&&Location&&ShieldRingSpawnPopulationLimit>0;
    const bool bPincerAllocation=Kind==ARogueEnemy::ShieldSkeletonKind&&Location&&ShieldPincerSpawnPopulationLimit>0;
    if(Enemies.Num()>=(bPincerAllocation?ShieldPincerSpawnPopulationLimit:bRingAllocation?ShieldRingSpawnPopulationLimit:GetTotalEnemyPopulationLimit()))return nullptr;
    if(!bRingAllocation&&!bPincerAllocation)
    {
        if(ScheduledSpawnAllocation==1){if(GetScheduledEncounterPopulationCount(true)>=32)return nullptr;}
        else if(ScheduledSpawnAllocation==2){if(GetScheduledEncounterPopulationCount(false)>=GetTimedFormationPopulationLimit())return nullptr;}
        else if(ScheduledSpawnAllocation==3)
        {
            int32 Guards=0;for(const ARogueEnemy* E:Enemies)if(IsValid(E)&&!E->bDead&&E->bDivineSparkGuard)++Guards;
            if(Guards>=RogueMaps::EvolutionOpportunities(GetActiveMapId())*5)return nullptr;
        }
        else if(GetOrdinaryEnemyPopulationCount()>=GetEnemyPopulationLimit())return nullptr;
    }
    const float Width=Hero->Camera?Hero->Camera->OrthoWidth:1030.f;
    const float SpawnDistance=FMath::Max(650.f,Width*.74f);
    const float SpawnRadius=EnemyArchetypes.IsValidIndex(Kind)?EnemyArchetypes[Kind].Radius:30.f;
    const bool bLateAmbient=IsAshenDunes()&&bDunesLatePressureEnabled&&!Location&&ScheduledSpawnAllocation==0&&
        RunTime>=900.f&&RunTime<RunDuration&&!ARogueEnemy::IsEliteKind(Kind)&&!ARogueEnemy::IsMajorBossKind(Kind);
    FVector SpawnLocation = Hero->GetActorLocation() + FVector(SpawnDistance, 0.f, 0.f);
    if (Location) SpawnLocation = *Location;
    else if(IsMourningCauseway())
    {
        ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        if(!Arena)return nullptr;
        const FVector H=Arena->ToLogicalPosition(Hero->GetActorLocation());bool Found=false;
        const float FirstSide=RunRandom.RandRange(0,1)==0?-1.f:1.f;
        const float SpriteWidth=EnemyArchetypes.IsValidIndex(Kind)?EnemyArchetypes[Kind].SpriteWidth:110.f;
        const float Padding=FMath::Max(180.f,SpriteWidth*1.25f);
        const float HalfWidth=Width*.5f,HalfHeight=HalfWidth/RogueEnemyFormations::ViewAspect(this);
        const float FirstAngle=bCausewayPressureEnabled?RunRandom.FRandRange(0.f,360.f):0.f;
        const int32 EdgeOffset=bCausewayPressureEnabled?RunRandom.RandRange(0,2):0;
        for(int32 Attempt=0;Attempt<24;++Attempt)
        {
            const float Sign=(Attempt%2==0?1.f:-1.f)*FirstSide;
            FVector Logical;
            if(!bCausewayPressureEnabled||!Hero->Camera)
                Logical=RogueCausewayWorld::ClampToWalkable(H+FVector(Sign*RunRandom.FRandRange(1400.f,1900.f),RunRandom.FRandRange(-750.f,750.f),0),SpawnRadius);
            else if((Attempt+EdgeOffset)%3==2)
            {
                // Explicit edge candidates cover the whole local deck/court,
                // rather than a player-relative strip. Reject illegal candidates
                // instead of projecting a crowd onto one wall or broken corner.
                const float Reach=FMath::Max(1900.f,Width*1.5f);
                const double X=H.X+RunRandom.FRandRange(-Reach,Reach);
                const double Rail=RogueCausewayWorld::HalfWidthAt(X)-SpawnRadius-6.f;
                Logical=FVector(X,Sign*(Rail-RunRandom.FRandRange(0.f,120.f)),0);
            }
            else
            {
                // Golden-angle retries cover the reachable projected perimeter,
                // including the lateral approaches that the old +/-X lanes missed.
                const FVector Direction=FVector::ForwardVector.RotateAngleAxis(FirstAngle+Attempt*137.50776f,FVector::UpVector);
                const float Across=FMath::Abs(FVector::DotProduct(Direction,Hero->Camera->GetRightVector()));
                const float Up=FMath::Abs(FVector::DotProduct(Direction,Hero->Camera->GetUpVector()));
                const float Edge=FMath::Min(Across>.001f?(HalfWidth+Padding)/Across:BIG_NUMBER,
                    Up>.001f?(HalfHeight+Padding)/Up:BIG_NUMBER);
                Logical=H+Direction*(Edge+RunRandom.FRandRange(60.f,140.f));
            }
            const FVector Candidate=Arena->ToLocalPosition(Logical);
            if(!RogueCausewayWorld::IsWalkable(Logical,SpawnRadius+(bCausewayPressureEnabled?6.f:0.f))||
                !FRoguePursuit::IsOutsideView(Hero,Candidate,bCausewayPressureEnabled?Padding:180.f)||
                !ARogueArena::IsPositionClear(Candidate,SpawnRadius,this))continue;
            SpawnLocation=Candidate;Found=true;break;
        }
        if(!Found)return nullptr;
    }
    else if(bLateAmbient&&Hero->Camera)
    {
        // Place the complete elevated sprite beyond the current screen, using
        // the projected rectangle rather than a circular distance that can be
        // visible at the corners of a wide or zoomed-out camera.
        const float SpriteWidth=EnemyArchetypes.IsValidIndex(Kind)?EnemyArchetypes[Kind].SpriteWidth:110.f;
        const float Padding=FMath::Max(140.f,SpriteWidth*1.25f);
        const float HalfWidth=Width*.5f,HalfHeight=HalfWidth/RogueEnemyFormations::ViewAspect(this);
        bool bFound=false;
        for(int32 Attempt=0;Attempt<24;++Attempt)
        {
            const float Angle=RunRandom.FRandRange(0.f,2.f*PI);
            const FVector Direction(FMath::Cos(Angle),FMath::Sin(Angle),0.f);
            const float Across=FMath::Abs(FVector::DotProduct(Direction,Hero->Camera->GetRightVector()));
            const float Up=FMath::Abs(FVector::DotProduct(Direction,Hero->Camera->GetUpVector()));
            const float Edge=FMath::Min(Across>.001f?(HalfWidth+Padding)/Across:BIG_NUMBER,
                Up>.001f?(HalfHeight+Padding)/Up:BIG_NUMBER);
            const FVector Candidate=Hero->GetActorLocation()+Direction*(Edge+RunRandom.FRandRange(50.f,150.f));
            if(!FRoguePursuit::IsOutsideView(Hero,Candidate,Padding)||
                !ARogueArena::IsPositionClear(Candidate,SpawnRadius,this))continue;
            // Desert ground has no water. Sweep its real obstacle resolver to
            // the hero before accepting a position, avoiding isolated pockets.
            const FVector Reach=ARogueArena::ResolveMovement(Candidate,Hero->GetActorLocation(),SpawnRadius,this);
            if(FVector::DistSquared2D(Reach,Hero->GetActorLocation())>FMath::Square(SpawnRadius+8.f))continue;
            const bool bOccupied=Enemies.ContainsByPredicate([&](const TObjectPtr<ARogueEnemy>& Other)
            {return IsValid(Other)&&!Other->bDead&&FVector::DistSquared2D(Candidate,Other->GetActorLocation())<
                FMath::Square((SpawnRadius+Other->CollisionRadius)*.8f);});
            if(bOccupied)continue;
            SpawnLocation=Candidate;bFound=true;break;
        }
        if(!bFound)return nullptr; // Retry later; never substitute an on-screen spawn.
    }
    else
    {
        float BestDistance = 0.f;
        for (int32 Attempt = 0; Attempt < 16; ++Attempt)
        {
            const float Angle = RunRandom.FRandRange(0.f, 2.f * PI);
            const float Distance = RunRandom.FRandRange(SpawnDistance,SpawnDistance+220.f);
            FVector Candidate = Hero->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;
            Candidate = ARogueEnemy::IsFlyingKind(Kind)?ARogueArena::ResolveFlyingMovement(Candidate,Candidate,35.f,this):
                ARogueArena::ResolveMovement(Candidate, Candidate, FMath::Max(35.f,SpawnRadius),this);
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
        const float StageSeconds=IsAshenDunes()||IsMourningCauseway()?RunTime/FMath::Max(5.f,RunDuration)*900.f:RunTime;
        Enemy->Initialize(Kind, (1.f + StageSeconds / 650.f) * EnemyHealthMultiplier*(IsMourningCauseway()?RogueCausewaySchedule::Health(RunTime):1.f));
        if(IsMourningCauseway()&&!Location&&ScheduledSpawnAllocation==0)DunesLateRewardFactors.Add(Enemy,
            RunTime>=RunDuration?1.f:RogueCausewaySchedule::RewardDensity(RunTime,bCausewayPressureEnabled));
        if(bLateAmbient)
        {
            DunesLateRewardFactors.Add(Enemy,GetDunesLateSpawnRewardFactor());
            if((Kind==ARogueEnemy::DuneHopliteKind||Kind==ARogueEnemy::EmberLamiaKind)&&
                DunesLateRandom.FRand()<RogueMaps::DunesLateVariantChance(RunTime))
                Enemy->ConfigureDunesLateVariant(Kind==ARogueEnemy::DuneHopliteKind?
                    ERogueDunesLateVariant::ArmoredVanguard:ERogueDunesLateVariant::VeteranSpellcaster);
        }
        Enemies.Add(Enemy);
        if(bPincerAllocation)PincerActors.Add(Enemy);
        else if(!bRingAllocation&&ScheduledSpawnAllocation==1)MajorEncounterActors.Add(Enemy);
        else if(!bRingAllocation&&ScheduledSpawnAllocation==2)TimedFormationActors.Add(Enemy);
        InvalidateEnemySeparation();
    }
    return Enemy;
}

ARogueEnemy* ARogueGameMode::SpawnDivineSparkGuard(int32 Kind,const FVector& Location)
{
    TGuardValue<int32> Reserve(ScheduledSpawnAllocation,3);
    ARogueEnemy* Enemy=SpawnEnemy(Kind,&Location);
    if(Enemy)Enemy->bDivineSparkGuard=true;
    return Enemy;
}

float ARogueGameMode::GetDunesLateRewardFactor(const ARogueEnemy* Enemy) const
{
    const float* Factor=DunesLateRewardFactors.Find(TWeakObjectPtr<ARogueEnemy>(const_cast<ARogueEnemy*>(Enemy)));
    return Factor?*Factor:1.f;
}

float ARogueGameMode::GetDunesLateSpawnRewardFactor() const
{
    if(!IsAshenDunes()||!bDunesLatePressureEnabled||RunTime<900.f||RunTime>=RunDuration)return 1.f;
    const auto Before=RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed,RunDifficulty.OrdinarySpawnRateMultiplier,true,false);
    const auto After=RogueEncounterDirector::Evaluate(RunTime,RunDuration,RunSeed,RunDifficulty.OrdinarySpawnRateMultiplier,true,true);
    const bool bTrial=Expedition&&Expedition->HasActiveEncounter();
    const bool bGrace=RunTime<EncounterGraceUntil&&!Before.bFinalSurge;
    const bool bQuiet=bTrial||bGrace||HasActiveMiniboss();
    const float OldInterval=bBossSpawned?2.8f:Before.bFinalSurge?Before.SpawnInterval:bQuiet?2.f:Before.SpawnInterval;
    const int32 OldCount=Before.bFinalSurge?Before.GroupSize:bQuiet||bBossSpawned?1:Before.GroupSize;
    const float Moderation=bTrial||HasActiveMiniboss()?1.25f:bGrace?1.4f:1.f;
    const float NewInterval=After.SpawnInterval*Moderation;
    // Replacing a quiet interval can increase requested throughput by more than
    // the population target. Preserve gear/heart scarcity across those windows
    // as well as normal waves, without changing XP, fixed rewards or elite rolls.
    return FMath::Max(RogueMaps::DunesLateDensityMultiplier(RunTime),
        (After.GroupSize*OldInterval)/FMath::Max(.0001f,OldCount*NewInterval));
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
    if (Phase != ERoguePhase::Playing || bVictoryPending || !IsValid(Enemy)) return;
    if(Enemy->bDivineSparkGuard&&(!Divinity||!Divinity->RecordDivineSparkGuardDefeat(Enemy)))return;
    if(bArtPreview){++Kills;return;}
    if(!Enemy->HasCausewayRewards())return;
    const int32 PowerEncounterIndex=PowerEncounterEnemies.IndexOfByPredicate([Enemy](const TWeakObjectPtr<ARogueEnemy>& Bound){return Bound.Get()==Enemy;});
    const bool bDesignated=PowerEncounterIndex!=INDEX_NONE&&PowerScrolls;
    if(bDesignated)
    {
        // Only this champion's actual defeat earns its reward. Other scheduled
        // events remain independent, and duplicate callbacks cannot pay again.
        if(PowerScrolls->IsEncounterDefeated(PowerEncounterIndex))return;
        PowerScrolls->AwardEncounterReward(PowerEncounterIndex,Enemy->GetActorLocation());
    }
    URogueQuestTracker::RecordEnemyDefeat(this,Enemy);
    if (Expedition) Expedition->EnemyDefeated(Enemy);
    ++Kills;
    const bool bMajor=ARogueEnemy::IsEliteKind(Enemy->Kind) || ARogueEnemy::IsMajorBossKind(Enemy->Kind);
    const float OrdinaryRewardDensity=RunDifficulty.OrdinarySpawnRateMultiplier*GetDunesLateRewardFactor(Enemy);
    DunesLateRewardFactors.Remove(Enemy);
    const bool bMiniboss=Enemy->Kind==ARogueEnemy::MinibossKind||Enemy->Kind==21;
    SpawnObols(Enemy->GetActorLocation(),bMiniboss?30:bMajor ? 14 : (Kills % 5 == 0 ? 1 : 0));
    int32 ExperienceAmount=RogueExperience::RollAmount(ExperienceRandom,Enemy->Kind);
    if(Enemy->bFinalSurgeSpawn&&!bMajor)
    {
        const double Reduced=double(ExperienceAmount)*.25+FinalSurgeExperienceFraction;
        ExperienceAmount=FMath::FloorToInt(Reduced);
        FinalSurgeExperienceFraction=Reduced-ExperienceAmount;
    }
    int64 BossExperienceId=0;
    if ((Enemy->Kind==5||Enemy->Kind==24||Enemy->Kind==ARogueEnemy::AeacusKind) && Expedition) BossExperienceId=Expedition->SpawnExperience(Enemy->GetActorLocation(),ExperienceAmount,true);
    else if(ExperienceAmount>0) SpawnExperience(Enemy->GetActorLocation(),ExperienceAmount);
    const int32 ItemLevel = FMath::Clamp(1 + FMath::FloorToInt(RunTime / 120.f), 1, 20);
    const bool bBoss = Enemy->Kind==5||Enemy->Kind==24||Enemy->Kind==ARogueEnemy::AeacusKind;
    const float GearChance=RogueLootScarcity::DensityAdjusted(bMajor?EliteLootChance:LootChance,
        bMajor?RunDifficulty.EliteFrequencyMultiplier:OrdinaryRewardDensity);
    if (Progression && (bBoss || bMiniboss || RunRandom.FRand() < GearChance))
    {
        const FRogueItem Item = Progression->GenerateItem(RunRandom, ItemLevel,bBoss||bMiniboss?ERogueRarity::Rare:bMajor?ERogueRarity::Magic:ERogueRarity::Common,RunDifficulty.EquipmentRarityWeightBonus);
        // Preserve the original random draws, XP, coins and secondary drops.
        // Only the four exact designated actors replace their equipment award.
        if(!bDesignated)
        {
            if (bBoss) CollectItem(Item); // Victory freezes pickups; the single boss reward is secured immediately.
            else SpawnEquipmentPickup(Enemy->GetActorLocation() + FVector(20.f, 0.f, 0.f), Item);
        }
    }
    if (!bBoss)
    {
        const float RecoveryDensity=bMajor?RunDifficulty.EliteFrequencyMultiplier:OrdinaryRewardDensity;
        if (RunRandom.FRand() < RogueLootScarcity::RecoveryDropChance(HeartDropChance,bMajor,RecoveryDensity))
            if (ARoguePickup* Drop = GetWorld()->SpawnActor<ARoguePickup>(Enemy->GetActorLocation()+FVector(-30,0,0),FRotator::ZeroRotator)) Drop->InitializeHeart(HeartHealingFraction);
        const float MagnetMultiplier = Hero ? Hero->Stats.MagnetDropMultiplier : 1.f;
        if (RunRandom.FRand() < RogueLootScarcity::RecoveryDropChance(MagnetDropChance,bMajor,RecoveryDensity,MagnetMultiplier))
            if (ARoguePickup* Drop = GetWorld()->SpawnActor<ARoguePickup>(Enemy->GetActorLocation()+FVector(30,30,0),FRotator::ZeroRotator)) Drop->InitializeMagnet();
        // A separate stream preserves gear/boon rolls. No bolt can seed another
        // bolt, and the opening lesson cannot grant a natural screen clear.
        if (!bResolvingOdynLightning && !bOdynLightningDropped && RunTime>=120.f &&
            RarePickupRandom.FRand()<OdynLightningDropChance*(bMajor?2.f:1.f))
            if (ARoguePickup* Drop=GetWorld()->SpawnActor<ARoguePickup>(Enemy->GetActorLocation()+FVector(0,35,0),FRotator::ZeroRotator))
            { Drop->InitializeOdynLightning(); bOdynLightningDropped=true; }
    }
    if (bBoss) { SpawnObols(Enemy->GetActorLocation(),50); BeginVictoryCollection(BossExperienceId); }
    if(bMiniboss||bDesignated)
    {
        EncounterGraceUntil=FMath::Max(EncounterGraceUntil,RunTime+8.f);
        if(bMiniboss)
        {
            Announce(IsAshenDunes()?TEXT("THE SCORPION KING FALLS / A Power Scroll awaits"):TEXT("ASTERION FALLS / Gather his offering"),4.f);
            FRogueAudio::Play(this,TEXT("AsterionDefeated"));
        }
        else Announce(TEXT("CHAMPION FALLS / A Power Scroll awaits"),4.f);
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
    for (TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It) It->Destroy();
    for (TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) It->Destroy();
    if (Expedition && ExperienceId) Expedition->AttractExperience(ExperienceId);
    if(Obols)Obols->AttractAll();
    Announce(IsMourningCauseway()?TEXT("AEACUS FALLS / His final offering is yours"):IsAshenDunes()?TEXT("TALOS FALLS / Its final offering is yours"):TEXT("THE WARDEN FALLS / Its final offering is yours"),4.f);
}

void ARogueGameMode::CollectItem(const FRogueItem& Item)
{
    if (Phase != ERoguePhase::Playing || !Item.Id.IsValid()) return;
    if (RunLoot.ContainsByPredicate([&Item](const FRogueItem& Existing) { return Existing.Id == Item.Id; })) return;
    RunLoot.Add(Item);
    if (RunReport) RunReport->RecordLoot(Item);
    Announce(FString::Printf(TEXT("RECOVERED  •  %s"), *Item.Name), 2.5f);
}

bool ARogueGameMode::CalculateExperienceCredit(int64 Amount,int64& Whole,double& Fraction) const
{
    if(Phase!=ERoguePhase::Playing||Amount<=0)return false;
    const double AchievementMultiplier=1.0+(Progression?RogueQuests::GetExperienceBonus(Progression->GetQuestState()):0.0);
    // Reduce ordinary run XP once; fixed level grants and permanent participation XP use separate paths.
    return RogueExperience::TryScaleCredit(Amount,.75*(Hero?Hero->Stats.ExperienceMultiplier:1.f)*AchievementMultiplier,
        ExperienceFraction,Whole,Fraction)&&Whole<=MAX_int64-Experience;
}

bool ARogueGameMode::CanAddExperience(int64 Amount) const
{
    int64 Whole=0;double Fraction=0;
    return CalculateExperienceCredit(Amount,Whole,Fraction);
}

void ARogueGameMode::AddExperience(int64 Amount)
{
    int64 Whole=0;double Fraction=0;
    if(!CalculateExperienceCredit(Amount,Whole,Fraction))return;
    ExperienceFraction=Fraction;Experience+=Whole;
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
    // A large combined crystal can bank many levels. Empty-choice fallback is bounded per call,
    // and the next playing tick resumes it; a level-choice pause preserves the entire remainder.
    int32 Granted=0;
    while (Phase == ERoguePhase::Playing && (PendingGrantedLevels>0 || Experience >= ExperienceForNext) && Granted++<16)
    {
        if(Level>=(MAX_int32-6)/2||ExperienceForNext<=0)break;
        if(PendingGrantedLevels>0) --PendingGrantedLevels;
        else Experience -= ExperienceForNext;
        ++Level;
        if (RunReport) RunReport->RecordMilestone(TEXT("level_gained"), TEXT("run_level"), Level, true);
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
            }
            Announce(TEXT("An obol falls at your feet."));
        }
    }
}

void ARogueGameMode::ChooseBoon(int32 ChoiceSlot)
{
    const bool bScroll=Divinity&&Divinity->GetChoiceSource()==ERogueChoiceSource::PowerScroll;
    if(bScroll&&(!PowerScrolls||ActivePowerScrollId==0||!PowerScrolls->IsReserved(ActivePowerScrollId)||
        Divinity->GetChoiceRewardId()!=FName(*FString::Printf(TEXT("PowerScroll.%lld"),ActivePowerScrollId))))return;
    if (!Divinity || !Divinity->AcquireChoice(ChoiceSlot)) return;
    if(bScroll)
    {
        // Both validations and mutations run on the game thread as one transaction.
        ensure(PowerScrolls->Commit(ActivePowerScrollId));ActivePowerScrollId=0;
    }
    if (Hero)
    {
        Hero->RefreshStats();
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
    if(bVictory&&Progression)Progression->RecordExpeditionVictory(ActiveMapId);
    RunCharacterLevelAfter=Progression?Progression->GetCharacterLevel(RunCharacterId):RunCharacterLevelBefore;
    if (RunReport)
    {
        RunReport->FinishRun(this, bVictory);
        if (auto* Instance = GetGameInstance())
            if (auto* Telemetry = Instance->GetSubsystem<URogueTelemetrySubsystem>()) Telemetry->SubmitFinishedRun(RunReport->BuildTelemetryJson());
    }
    Announce(bVictory ? (IsMourningCauseway()?TEXT("Aeacus falls. The causeway remembers your name."):IsAshenDunes()?TEXT("Talos falls. The desert road is yours."):TEXT("The Warden falls. Your passage is earned.")) : TEXT("The Styx claims you. Your recovered equipment endures."), 8.f);
    URogueQuestTracker::FinishRun(this,bVictory);
    UE_LOG(LogTemp, Display, TEXT("ROGUE RUN END victory=%d seconds=%.1f kills=%d obols=%d loot=%d awarded=%d"), bVictory, RunTime, Kills, RunObols, RunLoot.Num(), bAwarded);
}
