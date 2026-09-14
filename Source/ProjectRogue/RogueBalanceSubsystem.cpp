#include "RogueBalanceSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueEnemy.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueProgression.h"
#include "RogueArena.h"
#include "RogueRunReport.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"

bool URogueBalanceSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    // Unattended progression initialization skips the real player's save slot entirely.
    // A second, noninitialized progression object also guarantees an empty save slot per attempt.
    return Super::ShouldCreateSubsystem(Outer) && FParse::Param(FCommandLine::Get(), TEXT("RogueBalance")) &&
        FApp::IsUnattended() && !FParse::Param(FCommandLine::Get(), TEXT("RogueSmoke"));
}

bool URogueBalanceSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game;
}

void URogueBalanceSubsystem::StartAttempt(ARogueGameMode* Mode)
{
    if (Mode->Phase != ERoguePhase::Preparation) Mode->ReturnToPreparation();
    TemporaryProfile = URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    Mode->Progression = TemporaryProfile;
    TemporaryProfile->SelectCharacter(BalanceCharacterId);
    TemporaryProfile->Inventory = StarterInventory;
    TemporaryProfile->Equipped.Init(FGuid(), URogueProgression::GetEquipmentSlotCount());
    TemporaryProfile->TalentRanks.Init(0, URogueProgression::GetTalents().Num());
    TemporaryProfile->Obols = Attempt < BaselineAttempts ? 0 : EarnedObols;
    if (Attempt >= BaselineAttempts) TemporaryProfile->Inventory.Append(EarnedInventory);
    ActiveWeapon = TemporaryProfile->GetCharacterDefinition()->PrimaryWeapon;
    ActiveBuild = BalanceCharacterId==TEXT("Hecate") ? (Attempt==0?TEXT("skeleton_army"):TEXT("ghost_army")) : BalanceCharacterId==TEXT("Atalanta")?TEXT("chaining_archer"):TEXT("spear_warrior");
    FoundationTime=LegendaryTime=-1.f; MaximumAllies=MaximumGhosts=MaximumSkeletons=0;
    MaximumWardenPhase=WardenAttackMask=0;
    for (int32 Index = 0; Index < TemporaryProfile->Inventory.Num(); ++Index)
    {
        const FRogueItem& Item = TemporaryProfile->Inventory[Index];
        if (Item.Slot == ERogueSlot::Weapon && Item.WeaponType == ActiveWeapon)
        { TemporaryProfile->EquipItem(Index); break; }
    }
    if (Attempt >= BaselineAttempts)
    {
        // Only use equipment and currency actually collected in this character's baseline attempts.
        // Equip upgrades through the same sanctuary API; never modify the combat stats directly.
        for (int32 Index = StarterInventory.Num(); Index < TemporaryProfile->Inventory.Num(); ++Index)
        {
            const FRogueItem& Item = TemporaryProfile->Inventory[Index];
            if (Item.Slot == ERogueSlot::Weapon && Item.WeaponType != ActiveWeapon) continue;
            const FRogueStats Before = TemporaryProfile->CalculateStats({});
            const FRogueStats After = TemporaryProfile->CalculateStatsWithItem(Index, {});
            const auto Value = [](const FRogueStats& Stats)
            {
                return Stats.Damage * (1.f + Stats.CritChance * (Stats.CritMultiplier - 1.f)) / Stats.AttackInterval *
                    (1.f + .45f * (Stats.ProjectileCount - 1)) + Stats.MaxHealth * .25f + Stats.MoveSpeed * .1f;
            };
            if (Value(After) > Value(Before)) TemporaryProfile->EquipItem(Index);
        }
        bool bPurchased = true;
        while (bPurchased)
        {
            bPurchased = false;
            const auto& Talents = URogueProgression::GetTalents();
            for (int32 Index = 0; Index < Talents.Num(); ++Index)
                if (TemporaryProfile->CanBuyTalent(Index) && TemporaryProfile->BuyTalent(Index)) { bPurchased = true; break; }
        }
    }
    StartingObols = TemporaryProfile->Obols;
    DecisionCountdown = 0.f; AttemptElapsed = 0.f; ObservedHealthLoss = 0.f;
    Dodges = MaximumEnemies = ChoiceCount = 0; NextProgressLog = 60.f;
    BossFirstSeen = -1.f; MinimumBossHealth = 0.f; MaximumDelta = 0.f;
    PreviousInput = FVector2D::ZeroVector;
    Mode->StartRun();
    // StartRun owns both encounter and loot seeds. Pass -RogueRunSeed=131071
    // for a reproducible baseline; never reseed after the report has begun.
    RoamAnchor = LastDecisionPosition = Mode->Hero->GetActorLocation();
    LastHealth = MinimumHealth = Mode->Hero->Health;
    StartedWallTime = FPlatformTime::Seconds();
    bAttemptActive = true;
    UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE START attempt=%d scenario=%s weapon=%s duration=%.1f talents=%d"),
        Attempt, Attempt < BaselineAttempts ? TEXT("starter") : TEXT("earned_after_baseline_runs"), *URogueProgression::WeaponName(ActiveWeapon),
        Mode->RunDuration, TemporaryProfile->TalentRanks.FilterByPredicate([](int32 Rank) { return Rank > 0; }).Num());
}

void URogueBalanceSubsystem::ChooseBoon(ARogueGameMode* Mode)
{
    const TArray<int32> Priority=ActiveBuild==TEXT("skeleton_army") ? TArray<int32>{36,40,38,39,42,43,44,41,20,26,0,47,49} :
        ActiveBuild==TEXT("ghost_army") ? TArray<int32>{37,40,42,41,45,43,20,26,0,47,49} :
        ActiveBuild==TEXT("chaining_archer") ? TArray<int32>{31,32,34,33,30,35,6,47,20,26,24,49} :
        TArray<int32>{6,7,8,10,9,11,24,27,25,20,26,47,49};
    int32 BestSlot=0;float BestScore=-1.f;
    for(int32 Slot=0;Slot<Mode->BoonChoices.Num();++Slot)
    {
        const int I=Mode->BoonChoices[Slot];const int P=Priority.Find(I);
        float Score=P==INDEX_NONE?0.f:float(Priority.Num()-P)*10.f;
        if(I==Priority[0] && Mode->BoonRank(I)==0)Score+=1000.f;
        if(Mode->BoonRank(I)>0)Score+=10.f;
        if(Score>BestScore){BestScore=Score;BestSlot=Slot;}
    }
    const int Chosen=Mode->BoonChoices[BestSlot];
    if(Chosen==Priority[0] && FoundationTime<0.f)FoundationTime=Mode->RunTime;
    if(Mode->BoonChoiceRarities[BestSlot]==ERogueRarity::Legendary && LegendaryTime<0.f)LegendaryTime=Mode->RunTime;
    Mode->ChooseBoon(BestSlot);
    ++ChoiceCount;
}

void URogueBalanceSubsystem::DecideMovement(ARogueGameMode* Mode, ARogueHero* Hero)
{
    const FVector Origin = Hero->GetActorLocation();
    const bool bMelee=Hero->IsMeleeWeapon();
    // Keep the fallback patrol local, including across world-origin rebases.
    const FVector SinceDecision = Origin - LastDecisionPosition;
    if (SinceDecision.SizeSquared2D() > FMath::Square(12000.f)) RoamAnchor += SinceDecision;
    LastDecisionPosition = Origin;
    FVector Goal = RoamAnchor + FVector(FMath::Cos(Mode->RunTime * .16f), FMath::Sin(Mode->RunTime * .16f), 0.f) * 200.f;
    ARogueEnemy* Target = IsValid(Mode->Boss) && !Mode->Boss->bDead ? Mode->Boss.Get() : Mode->FindNearestEnemy(Origin, 3000.f);
    if (Target)
    {
        const FVector TargetPosition = Target->GetActorLocation();
        FVector Away = (Origin - TargetPosition).GetSafeNormal2D();
        if (Away.IsNearlyZero()) Away = FVector::ForwardVector;
        // Close into the visible attack area, then circle the target rather than outrun it.
        const float Orbit=bMelee?Hero->GetCurrentMeleeProfile().Reach*.78f+Target->CollisionRadius:255.f;
        Goal = TargetPosition + Away.RotateAngleAxis(22.f, FVector::UpVector) * Orbit;
    }
    float BestPickupScore = 0.f;
    for (TActorIterator<ARoguePickup> It(GetWorld()); It; ++It)
    {
        if (It->IsActorBeingDestroyed()) continue;
        const FVector Position = It->GetActorLocation();
        const float Distance = FVector::Dist2D(Position, Origin);
        if (Distance > 600.f) continue;
        float Value = It->Kind == ERoguePickupKind::Experience ? FMath::Min(8.f, float(It->ExperienceAmount)) :
            It->Kind == ERoguePickupKind::Equipment ? 12.f : It->Kind == ERoguePickupKind::Magnet ? 25.f :
            Hero->Health < Hero->Stats.MaxHealth * .85f ? 40.f : 0.f;
        float Danger = 0.f;
        for (ARogueEnemy* Enemy : Mode->Enemies)
            if (IsValid(Enemy) && !Enemy->bDead && FVector::DistSquared2D(Position, Enemy->GetActorLocation()) < FMath::Square(Enemy->CollisionRadius + 65.f)) Danger += 4.f;
        const float Score = Value / (1.f + Distance / 80.f + Danger);
        if (Score > BestPickupScore) { BestPickupScore = Score; Goal = Position; }
    }
    TArray<FVector> Incoming;
    for (TActorIterator<ARogueProjectile> It(GetWorld()); It; ++It)
    {
        if (!It->IsActorBeingDestroyed() && It->IsHostileProjectile() &&
            FVector::DistSquared2D(Origin, It->GetActorLocation()) < 250000.f) Incoming.Add(It->GetActorLocation());
    }
    float BestScore = -BIG_NUMBER;
    FVector2D BestDirection = FVector2D::ZeroVector;
    float NearestDanger = BIG_NUMBER;
    bool bStandingInWarning = false;
    for (int32 Sample = 0; Sample < 33; ++Sample)
    {
        const float Angle = Sample * (2.f * PI / 32.f);
        const FVector Direction=Sample==32?FVector::ZeroVector:FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
        const FVector Intended = Origin + Direction * Hero->Stats.MoveSpeed * .3f;
        const FVector Candidate = ARogueArena::ResolveMovement(Origin, Intended, 24.f, this);
        float Score = -FVector::Dist2D(Candidate, Goal) * .065f + FVector2D::DotProduct(FVector2D(Direction.X, Direction.Y), PreviousInput) * 1.4f;
        // A safe planted combo is useful in melee; danger penalties still win.
        if(bMelee&&Sample==32&&Hero->GetPendingMeleeFollowups()>0) Score+=3.f;
        if (FVector::DistSquared2D(Candidate, Intended) > 144.f) Score -= 70.f;
        for (ARogueEnemy* Enemy : Mode->Enemies)
        {
            if (!IsValid(Enemy) || Enemy->bDead) continue;
            const FVector EnemyPosition = Enemy->GetActorLocation();
            const float Distance = FVector::Dist2D(Candidate, EnemyPosition) - Enemy->CollisionRadius - 24.f;
            NearestDanger = FMath::Min(NearestDanger, float(FVector::Dist2D(Origin, EnemyPosition)) - Enemy->CollisionRadius - 24.f);
            const float AvoidanceDistance=bMelee?75.f:175.f;
            if (Distance < AvoidanceDistance) Score -= FMath::Square(FMath::Max(0.f, AvoidanceDistance - Distance)) * .02f;
            if (Distance < 25.f) Score -= 500.f;
            if (Enemy->TelegraphRemaining > 0.f)
            {
                if (Enemy->Kind == 5)
                {
                    if(Enemy->GetWardenAttackId()==0)
                    {
                        const float Radius=(Enemy->GetWardenPhase()>=3?145.f:165.f)+44.f;
                        for(const FVector& Seal:Enemy->GetWardenSeals())
                        {
                            if(FVector::DistSquared2D(Candidate,Seal)<FMath::Square(Radius)) Score-=650.f;
                            if(FVector::DistSquared2D(Origin,Seal)<FMath::Square(Radius)) bStandingInWarning=true;
                        }
                    }
                    else if(Enemy->GetWardenAttackId()==2)
                    {
                        if(ARogueEnemy::PointInCone(Enemy->GetWardenOrigin(),Enemy->GetWardenAim(),Candidate,664.f,37.f)) Score-=650.f;
                        if(ARogueEnemy::PointInCone(Enemy->GetWardenOrigin(),Enemy->GetWardenAim(),Origin,644.f,34.f)) bStandingInWarning=true;
                    }
                    else
                    {
                        // Soul Tithe's captured opening is safe; stay in it
                        // instead of treating the warning as a damaging circle.
                        if(!ARogueEnemy::PointInCone(Enemy->GetWardenOrigin(),Enemy->GetWardenAim(),Candidate,900.f,41.f)) Score-=450.f;
                        if(!ARogueEnemy::PointInCone(Enemy->GetWardenOrigin(),Enemy->GetWardenAim(),Origin,900.f,44.f)) bStandingInWarning=true;
                    }
                }
                else if (Enemy->Kind == 8)
                {
                    const FVector Aim = (Enemy->TelegraphTarget - EnemyPosition).GetSafeNormal2D();
                    if (ARogueEnemy::PointInCone(EnemyPosition, Aim, Candidate, 360.f, 38.f)) Score -= 450.f;
                    if (ARogueEnemy::PointInCone(EnemyPosition, Aim, Origin, 350.f, 35.f)) bStandingInWarning = true;
                }
                else if (Enemy->Kind == 3 || Enemy->Kind == 4 || Enemy->Kind == 6 || Enemy->Kind == 10)
                {
                    const FVector End = EnemyPosition + (Enemy->TelegraphTarget - EnemyPosition).GetSafeNormal2D() * 700.f;
                    float Fraction = 0.f;
                    if (ARogueProjectile::SegmentHitsCircle(EnemyPosition, End, Candidate, Enemy->CollisionRadius + 50.f, Fraction)) Score -= 350.f;
                    if (ARogueProjectile::SegmentHitsCircle(EnemyPosition, End, Origin, Enemy->CollisionRadius + 40.f, Fraction)) bStandingInWarning = true;
                }
            }
        }
        for (const FVector& Shot : Incoming)
        {
            const float Distance = FVector::Dist2D(Candidate, Shot);
            if (Distance < 120.f) Score -= FMath::Square(120.f - Distance) * .018f;
            NearestDanger = FMath::Min(NearestDanger, float(FVector::Dist2D(Origin, Shot)) - 35.f);
        }
        if (Score > BestScore) { BestScore = Score; BestDirection = FVector2D(Direction.X, Direction.Y); }
    }
    PreviousInput = BestDirection;
    Hero->SetMoveInput(BestDirection);
    if ((NearestDanger < (bMelee?40.f:70.f) || bStandingInWarning) && !Hero->IsDodging())
    {
        const float Before = Hero->Stamina;
        Hero->TryDodge();
        if (Hero->Stamina < Before) ++Dodges;
    }
}

void URogueBalanceSubsystem::FinishAttempt(ARogueGameMode* Mode, const FString& Outcome)
{
    if (Mode->Phase == ERoguePhase::Playing || Mode->Phase == ERoguePhase::ChoosingBoon)
        Mode->EndRun(false); // A timeout ends normally before the next sanctuary/start transition.
    const bool bDeadline = BossFirstSeen >= 0.f;
    if (bDeadline) ++SuccessfulDeadlineAttempts;
    const FString Scenario = Attempt < BaselineAttempts ? TEXT("starter") : TEXT("earned_after_baseline_runs");
    const FString Weapon = URogueProgression::WeaponName(ActiveWeapon);
    FString Report = FString::Printf(TEXT("{\"character\":\"%s\",\"scenario\":\"%s\",\"weapon\":\"%s\",\"outcome\":\"%s\",\"seed\":%d,\"run_seconds\":%.3f,\"wall_seconds\":%.3f,\"level\":%d,\"kills\":%d,\"loot_collected\":%d,\"obols_awarded\":%d,\"minimum_health\":%.3f,\"observed_health_loss\":%.3f,\"dodges\":%d,\"boon_choices\":%d,\"max_enemies\":%d,\"boss_first_seen_seconds\":%.3f,\"minimum_boss_health\":%.3f,\"max_tick_delta\":%.6f}"),
        *BalanceCharacterId.ToString(), *Scenario, *Weapon, *Outcome, Mode->RunSeed, Mode->RunTime, FPlatformTime::Seconds() - StartedWallTime, Mode->Level, Mode->Kills,
        Mode->RunLoot.Num(), TemporaryProfile->Obols - StartingObols, MinimumHealth, ObservedHealthLoss, Dodges, ChoiceCount,
        MaximumEnemies, BossFirstSeen, MinimumBossHealth, MaximumDelta);
    Report.RemoveFromEnd(TEXT("}"));
    Report+=FString::Printf(TEXT(",\"build\":\"%s\",\"foundation_seconds\":%.2f,\"first_legendary_seconds\":%.2f,\"maximum_allies\":%d,\"maximum_skeletons\":%d,\"maximum_ghosts\":%d,\"maximum_warden_phase\":%d,\"warden_attack_mask\":%d,\"actual_damage_taken\":%.3f,\"actual_damage_dealt\":%.3f}"),
        *ActiveBuild,FoundationTime,LegendaryTime,MaximumAllies,MaximumSkeletons,MaximumGhosts,MaximumWardenPhase,WardenAttackMask,
        Mode->RunReport?Mode->RunReport->GetSummary().DamageTaken:0.0,Mode->RunReport?Mode->RunReport->GetSummary().TotalDamage:0.0);
    Reports.Add(Report);
    const FString Folder = OutputFolder / BalanceCharacterId.ToString();
    IFileManager::Get().MakeDirectory(*Folder, true);
    FFileHelper::SaveStringToFile(Report, *(Folder / FString::Printf(TEXT("%02d-%s.json"), Attempt, *Weapon)));
    if(Mode->RunReport&&Mode->RunReport->IsFinished())
        FFileHelper::SaveStringToFile(Mode->RunReport->BuildReportText(),*(Folder/FString::Printf(TEXT("%02d-%s-PlaytestReport.txt"),Attempt,*Weapon)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE RESULT %s"), *Report);
    if (Attempt < BaselineAttempts)
    {
        EarnedObols += TemporaryProfile->Obols;
        EarnedInventory.Append(Mode->RunLoot);
    }
    ++Attempt;
    bAttemptActive = false;
    if (Attempt >= BaselineAttempts+1 || (Attempt == BaselineAttempts && SuccessfulDeadlineAttempts > 0)) Finish();
}

void URogueBalanceSubsystem::Finish()
{
    bFinished = true;
    const FString Report = TEXT("{\"method\":\"Unattended bot, normal rules, fixed-step engine simulation. No health, damage, stat, run-time or duration overrides. Observed health loss is a sampled lower bound when healing and damage coincide. No human playtest claim.\",\"results\":[") +
        FString::Join(Reports, TEXT(",")) + TEXT("]}");
    FFileHelper::SaveStringToFile(Report, *(OutputFolder / BalanceCharacterId.ToString() / TEXT("Report.json")));
    UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE COMPLETE attempts=%d deadline_coverage=%d"), Reports.Num(), SuccessfulDeadlineAttempts);
    FPlatformMisc::RequestExitWithStatus(false, 0);
}

void URogueBalanceSubsystem::Tick(float DeltaTime)
{
    if (bFinished) return;
    ARogueGameMode* Mode = GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if (!Mode || !Mode->Hero || !Mode->Progression) return;
    if (!bInitialized)
    {
        if(Mode->Progression->IsPersistentProfile())
        {UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE requires a nonpersistent unattended profile"));FPlatformMisc::RequestExitWithStatus(false,2);bFinished=true;return;}
        OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/AscensionBalance");
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceLabel="),Label)) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/ChronicleBalance")/FPaths::MakeValidFileName(Label);
        FString Character;
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceCharacter="),Character)) BalanceCharacterId=FName(*Character);
        if(!Mode->Progression->SelectCharacter(BalanceCharacterId) && Mode->Progression->GetActiveCharacterId()!=BalanceCharacterId)
        {
            UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE unknown character %s"),*BalanceCharacterId.ToString());
            FPlatformMisc::RequestExitWithStatus(false,2); bFinished=true; return;
        }
        BaselineAttempts=BalanceCharacterId==TEXT("Hecate")?2:1;
        StarterInventory = Mode->Progression->Inventory;
        if (APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0)) Controller->SetActorTickEnabled(false);
        bInitialized = true;
    }
    if (!bAttemptActive) { StartAttempt(Mode); return; }
    ARogueHero* Hero = Mode->Hero;
    MaximumDelta = FMath::Max(MaximumDelta, DeltaTime);
    ObservedHealthLoss += FMath::Max(0.f, LastHealth - Hero->Health);
    MinimumHealth = FMath::Min(MinimumHealth, Hero->Health);
    LastHealth = Hero->Health;
    MaximumEnemies = FMath::Max(MaximumEnemies, Mode->Enemies.Num());
    if(Mode->Summons){const auto Army=Mode->Summons->GetSnapshot();MaximumAllies=FMath::Max(MaximumAllies,Army.ActiveCount);MaximumSkeletons=FMath::Max(MaximumSkeletons,Army.Warriors+Army.Archers+Army.Captains);MaximumGhosts=FMath::Max(MaximumGhosts,Army.Ghosts);}

    if (Mode->Boss)
    {
        MaximumWardenPhase=FMath::Max(MaximumWardenPhase,Mode->Boss->GetWardenPhase());
        if(Mode->Boss->TelegraphRemaining>0.f) WardenAttackMask|=1<<Mode->Boss->GetWardenAttackId();
        if (BossFirstSeen < 0.f) { BossFirstSeen = Mode->RunTime; MinimumBossHealth = Mode->Boss->Health; }
        MinimumBossHealth = FMath::Min(MinimumBossHealth, Mode->Boss->Health);
    }
    if (Mode->Phase == ERoguePhase::Defeat || Mode->Phase == ERoguePhase::Victory)
    { FinishAttempt(Mode, Mode->Phase == ERoguePhase::Victory ? TEXT("victory") : TEXT("defeat")); return; }
    if (Mode->Phase == ERoguePhase::ChoosingBoon) { ChooseBoon(Mode); return; }
    if (Mode->Phase == ERoguePhase::Interacting) { Mode->CancelWorldInteraction(); return; }
    if (Mode->Phase != ERoguePhase::Playing) return;
    AttemptElapsed += DeltaTime;
    if (Mode->RunTime >= NextProgressLog)
    {
        UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE PROGRESS weapon=%s time=%.0f level=%d kills=%d hp=%.1f enemies=%d"),
            *URogueProgression::WeaponName(ActiveWeapon), Mode->RunTime, Mode->Level, Mode->Kills, Hero->Health, Mode->Enemies.Num());
        NextProgressLog += 60.f;
    }
    // A normal Warden encounter gets ten additional minutes before an honest timeout report.
    if (!Mode->bVictoryPending&&Mode->RunTime > Mode->RunDuration + 600.f) { FinishAttempt(Mode, TEXT("boss_timeout")); return; }
    if(AttemptElapsed>Mode->RunDuration+660.f) {FinishAttempt(Mode,TEXT("collection_or_simulation_timeout"));return;}
    DecisionCountdown -= DeltaTime;
    if (DecisionCountdown <= 0.f) { DecideMovement(Mode, Hero); DecisionCountdown = .08f; }
}
