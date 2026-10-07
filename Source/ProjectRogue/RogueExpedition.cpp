#include "RogueExpedition.h"
#include "RogueRunReport.h"
#include "RogueLootScarcity.h"
#include "RogueMovementBalance.h"
#include "RogueGameMode.h"
#include "RogueEncounterDirector.h"
#include "RogueArena.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueEnemy.h"
#include "RogueAudio.h"
#include "RogueObolLedger.h"
#include "RoguePlayerController.h"
#include "RogueShrineCatalog.h"
#include "RogueCausewayWorld.h"
#include "RogueDunesWorld.h"
#include "RogueQuestTracker.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void URogueExpedition::Initialize(ARogueGameMode* InMode)
{
    Mode = InMode;
    if (Mode && Mode->GetWorld())
        for (TActorIterator<ARogueArena> It(Mode->GetWorld()); It; ++It) { Arena = *It; break; }
}

FVector URogueExpedition::ToLogical(const FVector& Position) const
{
    return Position + (Arena ? FVector(double(Arena->LogicalOrigin.X) * ARogueArena::ChunkSize,
        double(Arena->LogicalOrigin.Y) * ARogueArena::ChunkSize, 0) : FVector::ZeroVector);
}

FVector URogueExpedition::ToLocal(const FVector& Position) const
{
    return Position - ToLogical(FVector::ZeroVector);
}

void URogueExpedition::Reset()
{
    ResetScarcityObjective();
    for (auto& Pair : ExperienceRecords) if (Pair.Value.Actor.IsValid())
    { Pair.Value.Actor->DeactivateExperience();Pair.Value.Actor->Destroy(); }
    for (auto& Actor:ExperienceActorPool) if(Actor.IsValid()) Actor->Destroy();
    ExperienceActorPool.Reset();ExperienceCells.Reset();ExperienceScanIds.Reset();
    ExperienceScanCursor=NearbyExperienceCount=0;OutstandingExperience=0;ExperienceDiagnostics={};
    bExperienceNeighborhoodKnown=false;ExperienceNeighborhoodCenter=FVector::ZeroVector;
    for (auto& Pair : Sites) if (Pair.Value.IsValid()) Pair.Value->Destroy();
    for (auto& Pair : EquipmentRecords) if (Pair.Value.Actor.IsValid()) Pair.Value.Actor->Destroy();
    for (auto& Pair : Encounters)
        for (auto& Guardian : Pair.Value.Guardians) if (Guardian.IsValid()) Guardian->Destroy();
    ExperienceRecords.Reset(); Sites.Reset(); UsedSites.Reset();
    ExperienceDensity.Cells.Reset(); EquipmentDensity.Cells.Reset(); RarePickupCells.Reset(); RarePickupKeys.Reset();
    EquipmentRecords.Reset(); Encounters.Reset(); ActiveEncounterId = FIntPoint::ZeroValue;
    NextEquipmentId = 1;
    FocusedSite.Reset(); SelectedSite.Reset();
    // IDs stay monotonic for this ledger's lifetime: an old callback must never claim a new run's drop.
    CollectedShards = 0;
    Blessings.Reset(); FruitMaxHealth=0; FruitPicked=FruitResisted=0; PresentationCountdown = 0;
    DunesObelisks=0;DunesOracleMaxLife=0;DunesOraclePickup=0;
}

int64 URogueExpedition::SpawnExperience(const FVector& Position,int64 Amount,bool bProtectFromConsolidation)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing || Amount <= 0) return 0;
    // Reject an unrepresentable ledger before mutating anything; never wrap or silently clamp XP.
    if(Amount>MAX_int64-OutstandingExperience || NextExperienceId==MAX_int64)
    { ++ExperienceDiagnostics.RejectedAmounts;return 0; }
    const int64 Id = NextExperienceId++;
    FExperienceRecord Record;
    Record.Id=Id;Record.LogicalPosition=ToLogical(Position);Record.Amount=Amount;
    Record.bProtected=bProtectFromConsolidation;
    const FVector HeroLogical=Mode->Hero?ToLogical(Mode->Hero->GetActorLocation()):FVector::ZeroVector;
    if(!bExperienceNeighborhoodKnown){ExperienceNeighborhoodCenter=HeroLogical;bExperienceNeighborhoodKnown=true;}
    const bool NeighborhoodCurrent=Mode->Hero&&ExperienceNeighborhoodCenter.Equals(HeroLogical,.01);
    Record.bNearby=Mode->Hero&&FVector::DistSquared2D(Record.LogicalPosition,ExperienceNeighborhoodCenter)<FMath::Square(1750.0);
    Record.ScanIndex=ExperienceScanIds.Add(Id);
    ExperienceRecords.Add(Id, Record);
    if(!Record.bProtected)ExperienceCells.FindOrAdd(FRogueMinimapDensity::Key(Record.LogicalPosition)).Add(Id);
    OutstandingExperience+=Amount;NearbyExperienceCount+=Record.bNearby?1:0;
    ExperienceDensity.Adjust(Record.LogicalPosition,Record.Amount,ERogueRarity::Common,1);
    // The new ID survives. Ordinary deaths have no external ID owners; protected boss IDs never merge.
    // Moving/teleporting can invalidate the cached local population. Defer until the bounded
    // presentation pass refreshes it instead of shrinking a new field using the old neighborhood.
    if(NeighborhoodCurrent&&ExperienceRecords.Num()>FMath::Clamp(Mode->MaximumExperiencePickups,32,512)) TryConsolidateExperience(Id);
    PresentationCountdown = 0;
    return Id;
}

int64 URogueExpedition::GetOutstandingExperience() const
{
    return OutstandingExperience;
}

void URogueExpedition::RemoveExperienceCell(const FExperienceRecord& Record)
{
    const FIntPoint Key=FRogueMinimapDensity::Key(Record.LogicalPosition);
    if(auto* Cell=ExperienceCells.Find(Key))
    { Cell->Remove(Record.Id);if(Cell->IsEmpty()) ExperienceCells.Remove(Key); }
}

void URogueExpedition::RemoveExperienceIndex(const FExperienceRecord& Record)
{
    RemoveExperienceCell(Record);
    if(ExperienceScanIds.IsValidIndex(Record.ScanIndex))
    {
        ExperienceScanIds.RemoveAtSwap(Record.ScanIndex,1,EAllowShrinking::No);
        if(ExperienceScanIds.IsValidIndex(Record.ScanIndex))
            ExperienceRecords.FindChecked(ExperienceScanIds[Record.ScanIndex]).ScanIndex=Record.ScanIndex;
    }
    NearbyExperienceCount-=Record.bNearby?1:0;
}

bool URogueExpedition::CanConsolidateExperience(const FExperienceRecord& Record) const
{
    return !Record.bProtected&&!Record.bMagnetClaimed&&
        (!Record.Actor.IsValid()||(!Record.Actor->IsAttracted()&&!Record.Actor->IsConsumed()));
}

bool URogueExpedition::TryConsolidateExperience(int64 SurvivorId)
{
#if WITH_DEV_AUTOMATION_TESTS
    if(!bExperienceConsolidationEnabledForAudit)return false;
#endif
    FExperienceRecord* Survivor=ExperienceRecords.Find(SurvivorId);
    if(!Mode||!Survivor||!CanConsolidateExperience(*Survivor))return false;
    const int32 Limit=FMath::Clamp(Mode->MaximumExperiencePickups,32,512);
    if(ExperienceRecords.Num()<=Limit||(Survivor->bNearby&&NearbyExperienceCount<=Limit))return false;
    const FIntPoint Center=FRogueMinimapDensity::Key(Survivor->LogicalPosition);
    int64 DonorId=0;double BestDistance=FMath::Square(600.0);int32 Checked=0;
    ++ExperienceDiagnostics.Searches;
    // Fixed nine-cell stencil, capped candidate examinations. No all-pairs work on a crowded field.
    // Examine the home cell first so a dense same-cell pile cannot be starved by neighboring cells.
    static const FIntPoint Offsets[]={{0,0},{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{-1,1},{1,-1},{1,1}};
    for(const FIntPoint& Offset:Offsets)
    {
        if(const auto* Cell=ExperienceCells.Find(Center+Offset)) for(int64 Id:*Cell)
        {
            if(Checked>=ExperienceMergeCandidateBudget)break;
            ++Checked;
            const FExperienceRecord* Candidate=ExperienceRecords.Find(Id);
            if(Id==SurvivorId||!Candidate||Candidate->bNearby!=Survivor->bNearby||!CanConsolidateExperience(*Candidate))continue;
            const double Distance=FVector::DistSquared2D(Survivor->LogicalPosition,Candidate->LogicalPosition);
            if(Distance<BestDistance||(Distance==BestDistance&&(DonorId==0||Id<DonorId)))
            { DonorId=Id;BestDistance=Distance; }
        }
        if(Checked>=ExperienceMergeCandidateBudget)break;
    }
    ExperienceDiagnostics.CandidateChecks+=Checked;
    ExperienceDiagnostics.MaxCandidateChecksPerSearch=FMath::Max(ExperienceDiagnostics.MaxCandidateChecksPerSearch,Checked);
    if(!DonorId)return false;
    FExperienceRecord Donor=ExperienceRecords.FindChecked(DonorId);
    if(Arena&&!Arena->IsExperienceMergePathClear(ToLocal(Survivor->LogicalPosition),ToLocal(Donor.LogicalPosition)))return false;
    // OutstandingExperience bounds the sum already. Both source counts were accepted individually.
    ExperienceDensity.Adjust(Survivor->LogicalPosition,Survivor->Amount,ERogueRarity::Common,-1);
    ExperienceDensity.Adjust(Donor.LogicalPosition,Donor.Amount,ERogueRarity::Common,-1);
    RemoveExperienceIndex(Donor);
    ReleaseExperienceActor(Donor);
    ExperienceRecords.Remove(DonorId);
    Survivor=ExperienceRecords.Find(SurvivorId);
    Survivor->Amount+=Donor.Amount;Survivor->SourceShards+=Donor.SourceShards;
    ExperienceDensity.Adjust(Survivor->LogicalPosition,Survivor->Amount,ERogueRarity::Common,1);
    if(Survivor->Actor.IsValid())Survivor->Actor->InitializeExperience(Survivor->Amount);
    ++ExperienceDiagnostics.Merges;
    return true;
}

void URogueExpedition::ReleaseExperienceActor(FExperienceRecord& Record)
{
    if(Record.Actor.IsValid()&&!Record.Actor->IsActorBeingDestroyed())
    {
        Record.Actor->DeactivateExperience();
        ExperienceActorPool.Add(Record.Actor);
        ++ExperienceDiagnostics.ActorsReleased;
    }
    Record.Actor.Reset();
}

ARoguePickup* URogueExpedition::AcquireExperienceActor()
{
    while(!ExperienceActorPool.IsEmpty())
    {
        const auto Actor=ExperienceActorPool.Pop(EAllowShrinking::No);
        if(Actor.IsValid()&&!Actor->IsActorBeingDestroyed())
        { ++ExperienceDiagnostics.ActorsReused;return Actor.Get(); }
    }
    ARoguePickup* Actor=Mode->GetWorld()->SpawnActor<ARoguePickup>();
    if(Actor)++ExperienceDiagnostics.ActorsCreated;
    return Actor;
}

int32 URogueExpedition::GetActiveShardCount() const
{
    int32 Count = 0;
    for (const auto& Pair : ExperienceRecords)
        if (Pair.Value.Actor.IsValid() && !Pair.Value.Actor->IsActorBeingDestroyed()) ++Count;
    return Count;
}

int32 URogueExpedition::GetMagnetPendingCount() const
{
    int32 Count = 0;
    for (const auto& Pair : ExperienceRecords) if (Pair.Value.bMagnetClaimed) ++Count;
    return Count;
}

bool URogueExpedition::CollectExperience(int64 Id)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return false;
    const FExperienceRecord* Pending=ExperienceRecords.Find(Id);
    if(!Pending||!Mode->CanAddExperience(Pending->Amount))return false;
    FExperienceRecord Record;
    if (!ExperienceRecords.RemoveAndCopyValue(Id, Record)) return false;
    RemoveExperienceIndex(Record);
    ExperienceDensity.Adjust(Record.LogicalPosition,Record.Amount,ERogueRarity::Common,-1);
    OutstandingExperience-=Record.Amount;
    CollectedShards+=Record.SourceShards;
    ReleaseExperienceActor(Record);
    FRogueAudio::Play(Mode, TEXT("XP"));
    Mode->AddExperience(Record.Amount);
    return true;
}

int32 URogueExpedition::ActivateMagnet()
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return 0;
    if(Mode->Obols)Mode->Obols->AttractAll();
    int32 NewlyClaimed = 0;
    for (auto& Pair : ExperienceRecords)
    {
        FExperienceRecord& Record = Pair.Value;
        if (!Record.bMagnetClaimed) ++NewlyClaimed;
        Record.bMagnetClaimed = true;
        if (Record.Actor.IsValid()) Record.Actor->AttractGlobally();
    }
    ExperienceCells.Reset(); // Claimed flights do not occupy bounded merge-search slots.
    PresentationCountdown = 0;
    return NewlyClaimed;
}

bool URogueExpedition::AttractExperience(int64 Id)
{
    if (!Mode || Mode->Phase!=ERoguePhase::Playing) return false;
    FExperienceRecord* Record=ExperienceRecords.Find(Id);
    if (!Record) return false;
    Record->bMagnetClaimed=true;
    RemoveExperienceCell(*Record);
    if (Record->Actor.IsValid()) Record->Actor->AttractGlobally();
    PresentationCountdown=0.f;
    return true;
}

void URogueExpedition::RefreshExperience()
{
    if (!Mode || !Mode->Hero) return;
    const FVector HeroPosition = Mode->Hero->GetActorLocation();
    const int32 Limit = FMath::Clamp(Mode->MaximumExperiencePickups, 32, 512);
    ExperienceNeighborhoodCenter=ToLogical(HeroPosition);bExperienceNeighborhoodKnown=true;
    NearbyExperienceCount=0;
    for(auto& Pair:ExperienceRecords)
    {
        FExperienceRecord& Record=Pair.Value;
        if(Record.Actor.IsValid()&&!Record.Actor->IsActorBeingDestroyed())
            UpdateExperiencePosition(Record,ToLogical(Record.Actor->GetActorLocation()));
        if(!CanConsolidateExperience(Record))RemoveExperienceCell(Record);
        Record.bNearby=FVector::DistSquared2D(ToLocal(Record.LogicalPosition),HeroPosition)<FMath::Square(1750.0);
        NearbyExperienceCount+=Record.bNearby?1:0;
    }
    int32 Seeds=0;
    // Protected/isolated overflow remains on the map; each refresh resumes a bounded round-robin pass.
    // Stop at the budget immediately rather than reducing the field to a handful of large crystals.
    while(ExperienceRecords.Num()>Limit&&Seeds<ExperienceMergeSeedBudget&&!ExperienceScanIds.IsEmpty())
    {
        ExperienceScanCursor%=ExperienceScanIds.Num();
        const int64 Id=ExperienceScanIds[ExperienceScanCursor++];
        TryConsolidateExperience(Id);++Seeds;
    }
    ExperienceDiagnostics.MaxSeedsPerRefresh=FMath::Max(ExperienceDiagnostics.MaxSeedsPerRefresh,Seeds);
    struct FCandidate { int64 Id; double Distance; bool bClaimed; bool bActiveFlight; };
    TArray<FCandidate> Candidates;
    TArray<int64> ActiveIds;
    for (auto& Pair : ExperienceRecords)
    {
        FExperienceRecord& Record = Pair.Value;
        if (Record.Actor.IsValid() && !Record.Actor->IsActorBeingDestroyed())
        {
            const double Distance = FVector::DistSquared2D(Record.Actor->GetActorLocation(), HeroPosition);
            if (!Record.bMagnetClaimed && !Record.Actor->IsAttracted() && Distance > FMath::Square(1900.0))
            {
                ReleaseExperienceActor(Record);
            }
            else ActiveIds.Add(Pair.Key);
        }
        const double Distance = FVector::DistSquared2D(ToLocal(Record.LogicalPosition), HeroPosition);
        const bool bActive=Record.Actor.IsValid() && !Record.Actor->IsActorBeingDestroyed();
        if (Record.bMagnetClaimed || bActive || Distance < FMath::Square(1750.0))
            Candidates.Add({Pair.Key, Distance, Record.bMagnetClaimed, bActive && Record.Actor->IsAttracted()});
    }
    Candidates.Sort([](const FCandidate& A, const FCandidate& B)
    {
        if (A.bActiveFlight != B.bActiveFlight) return A.bActiveFlight;
        if (A.bClaimed != B.bClaimed) return A.bClaimed;
        return A.Distance == B.Distance ? A.Id < B.Id : A.Distance < B.Distance;
    });
    const int32 VisibleCount=FMath::Min(Limit,Candidates.Num());
    TSet<int64> VisibleIds;
    for(int32 Index=0;Index<VisibleCount;++Index) VisibleIds.Add(Candidates[Index].Id);
    // Nearer new drops can replace distant idle visuals even while the actor pool is full.
    // Both local and global flights retain their slots; replacing an idle visual retains its XP.
    for(int64 Id:ActiveIds) if(!VisibleIds.Contains(Id))
    {
        FExperienceRecord& Record=ExperienceRecords.FindChecked(Id);
        ReleaseExperienceActor(Record);
    }
    int32 Spawned=0;
    for (int32 Index = 0; Index < VisibleCount && Spawned<48; ++Index)
    {
        FExperienceRecord& Record = ExperienceRecords.FindChecked(Candidates[Index].Id);
        if(Record.Actor.IsValid() && !Record.Actor->IsActorBeingDestroyed()) continue;
        FVector Position = ToLocal(Record.LogicalPosition);
        if (Record.bMagnetClaimed && FVector::DistSquared2D(Position, HeroPosition) > FMath::Square(900.0))
        {
            // Distant logical shards enter from their direction at the camera edge; no remote actor
            // or enormous physical flight is necessary. Every record still produces one arrival.
            FVector Direction = (Position - HeroPosition).GetSafeNormal2D();
            if (Direction.IsNearlyZero()) Direction = FVector::ForwardVector;
            Position = HeroPosition + Direction * (670.f + (Candidates[Index].Id % 7) * 23.f);
        }
        ARoguePickup* Pickup=AcquireExperienceActor();
        if (!Pickup) continue;
        Pickup->ActivateExperience(Record.Amount,Candidates[Index].Id,Position);
        if (Record.bMagnetClaimed) Pickup->AttractGlobally();
        Record.Actor = Pickup;
        ++Spawned;
    }
    // Lowering the configured cap can leave spare pooled actors; dispose only of that surplus.
    const int32 ActiveCount=GetActiveShardCount();
    while(ExperienceActorPool.Num()+ActiveCount>Limit&&!ExperienceActorPool.IsEmpty())
    { auto Actor=ExperienceActorPool.Pop(EAllowShrinking::No);if(Actor.IsValid())Actor->Destroy(); }
}

bool URogueExpedition::DescribeSite(FIntPoint Key, ERogueWorldSite& Kind, FVector& RelativePosition)
{
    const uint32 Seed = ARogueArena::ChunkSeed(Key, 1897);
    if (Key == FIntPoint::ZeroValue) Kind = ERogueWorldSite::Treasure;
    else if (Key == FIntPoint(1, 0)) Kind = ERogueWorldSite::Shrine;
    else if (Key == FIntPoint(0, 1)) Kind = ERogueWorldSite::CursedAltar;
    else if (Key == FIntPoint(-1,0)) Kind = ERogueWorldSite::FruitTree;
    else
    {
        // Rare authored trials share the same logical chunk identity as ordinary discoveries.
        // None are forced into the starting area; the initial three learning sites stay unchanged.
        if (FMath::Abs(Key.X) + FMath::Abs(Key.Y) >= 2 && Seed % 192 == 0) Kind = ERogueWorldSite::RelicGuardian;
        else if (Seed % 32 == 3) Kind = ERogueWorldSite::TempleTrial;
        else if (Seed % 32 == 11) Kind = ERogueWorldSite::SurvivalTrial;
        else if (Seed % 32 == 19) Kind = ERogueWorldSite::BurialTrial;
        else if (Seed % 16 == 7) Kind = ERogueWorldSite::FruitTree;
        else
        {
        if (Seed % 8 >= 3) return false;
        Kind = static_cast<ERogueWorldSite>((Seed >> 7) % 3);
        }
    }
    if(Kind==ERogueWorldSite::Shrine&&Key!=FIntPoint(1,0)&&!RogueShrines::KeepNaturalShrine(Key)) return false;
    RelativePosition = IsTrial(Kind) ? FVector(285,285,0) :
        FVector(455.f + float((Seed >> 12) % 3) * 35.f, 250.f + float((Seed >> 17) % 4) * 40.f, 0);
    return true;
}

bool URogueExpedition::DescribeCurrentSite(FIntPoint Key,ERogueWorldSite& Kind,FVector& RelativePosition) const
{
    if(Arena&&Arena->IsCausewayMap())return RogueCausewayWorld::DescribeSite(Key,Kind,RelativePosition);
    return Arena&&Arena->IsAshenDunesMap()?RogueDunesWorld::DescribeSite(Key,Kind,RelativePosition):DescribeSite(Key,Kind,RelativePosition);
}

void URogueExpedition::RefreshSites()
{
    if (!Mode || !Arena || Arena->bSanctuary) return;
    TArray<FIntPoint> ActiveKeys;
    Arena->GetActiveChunkKeys(ActiveKeys);
    for (auto It = Sites.CreateIterator(); It; ++It)
    {
        if (!ActiveKeys.Contains(It.Key()) || !It.Value().IsValid() || It.Value()->IsActorBeingDestroyed())
        {
            if (It.Value().IsValid()) It.Value()->Destroy();
            It.RemoveCurrent();
        }
    }
    for (const FIntPoint Key : ActiveKeys)
    {
        if (const auto* Existing = Sites.Find(Key))
        {
            if (Existing->IsValid()) Existing->Get()->RefreshPresentationVisibility();
            continue;
        }
        ERogueWorldSite Kind; FVector Relative;
        if (!DescribeCurrentSite(Key, Kind, Relative)) continue;
        const FVector Position = ToLocal(FVector(double(Key.X) * ARogueArena::ChunkSize, double(Key.Y) * ARogueArena::ChunkSize, 0) + Relative);
        ARogueWorldInteractable* Site = Mode->GetWorld()->SpawnActor<ARogueWorldInteractable>(Position, FRotator::ZeroRotator);
        if (!Site) continue;
        Site->Initialize(Key, Kind, UsedSites.Contains(Key));
        if (const FEncounter* Encounter = Encounters.Find(Key))
            if (Encounter->State != ERogueEncounterState::Active)
                Site->SetOutcome(Encounter->State == ERogueEncounterState::Completed);
        Sites.Add(Key, Site);
    }
}

void URogueExpedition::UpdateFocus()
{
    if(CanFocusSite(FocusedSite.Get())) return;
    if(FocusedSite.IsValid()) FocusedSite->SetInteractionFocused(false);
    FocusedSite.Reset();
    if (!Mode || !Mode->Hero || Mode->Phase!=ERoguePhase::Playing || Mode->bRunOverviewOpen) return;
    double Best = FMath::Square(double(ARogueWorldInteractable::InteractionRadius));
    for (const auto& Pair : Sites)
    {
        ARogueWorldInteractable* Site = Pair.Value.Get();
        if (!CanFocusSite(Site)) continue;
        const double Distance = FVector::DistSquared2D(Site->GetActorLocation(), Mode->Hero->GetActorLocation());
        const ARogueWorldInteractable* Previous=FocusedSite.Get();
        const bool bEarlierKey=Previous && (Site->SiteId.X<Previous->SiteId.X || (Site->SiteId.X==Previous->SiteId.X && Site->SiteId.Y<Previous->SiteId.Y));
        if (!Previous || Distance<Best-.01 || (FMath::Abs(Distance-Best)<=.01 && bEarlierKey)) { Best = Distance; FocusedSite = Site; }
    }
    if(ARogueWorldInteractable* Spring=GetScarcityObjectiveActor();CanFocusSite(Spring))
    {
        const double Distance=FVector::DistSquared2D(Spring->GetActorLocation(),Mode->Hero->GetActorLocation());
        if(!FocusedSite.IsValid()||Distance<Best-.01)FocusedSite=Spring;
    }
    if(FocusedSite.IsValid()) FocusedSite->SetInteractionFocused(true);
}

bool URogueExpedition::CanFocusSite(const ARogueWorldInteractable* Site) const
{
    return Mode && Mode->Phase==ERoguePhase::Playing && !Mode->bRunOverviewOpen && IsValid(Mode->Hero) &&
        !Mode->bVictoryPending && !Mode->HasActiveMiniboss() && (!IsValid(Mode->Boss) || Mode->Boss->bDead) &&
        IsValid(Site) && !Site->IsActorBeingDestroyed() && !Site->IsHidden() && !Site->bConsumed && !UsedSites.Contains(Site->SiteId) &&
        (Site->Kind!=ERogueWorldSite::AmbrosialSpring||(Site==GetScarcityObjectiveActor()&&!IsScarcityObjectiveClaimed())) &&
        FVector::DistSquared2D(Site->GetActorLocation(),Mode->Hero->GetActorLocation())<=FMath::Square(ARogueWorldInteractable::InteractionRadius);
}

void URogueExpedition::RefreshInteractionFocus() { UpdateFocus(); }

ARogueWorldInteractable* URogueExpedition::GetFocusedSite() const
{ return CanFocusSite(FocusedSite.Get())?FocusedSite.Get():nullptr; }

bool URogueExpedition::GetFocusedInteraction(FRogueInteractionPrompt& Out) const
{
    Out=FRogueInteractionPrompt();
    const ARogueWorldInteractable* Site=GetFocusedSite(); if(!Site) return false;
    Out.TargetId=FName(FString::Printf(TEXT("Site_%d_%d"),Site->SiteId.X,Site->SiteId.Y));
    Out.ObjectName=Site->GetSiteName(); Out.Action=Site->GetInteractionAction();
    Out.WorldPosition=Site->GetActorLocation(); Out.WorldAnchor=Site->GetPromptAnchor();
    return true;
}

void URogueExpedition::RefreshPresentation()
{
    RefreshExperience(); RefreshEquipment(); RefreshSites(); RefreshScarcityObjective(); UpdateFocus();
}

void URogueExpedition::Tick(float DeltaSeconds)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    TickEncounter(DeltaSeconds);
    TickScarcityObjective(DeltaSeconds);
    bool Expired=false;
    for(auto It=Blessings.CreateIterator();It;++It)
    {
        It.Value()=FMath::Max(0.f,It.Value()-FMath::Max(0.f,DeltaSeconds));
        if(It.Value()<=0.f)
        {
            if(Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("shrine_blessing_expired"),FName(*FString::Printf(TEXT("ShrineGift.%d"),It.Key())),0.,true);
            It.RemoveCurrent();Expired=true;
        }
    }
    if(Expired&&Mode->Hero) Mode->Hero->RefreshStats();
    PresentationCountdown -= DeltaSeconds;
    if (PresentationCountdown <= 0) { RefreshPresentation(); PresentationCountdown = .08f; }
    else UpdateFocus();
}

FString URogueExpedition::GetInteractionPrompt() const
{
    FRogueInteractionPrompt Prompt;
    return GetFocusedInteraction(Prompt)?ARoguePlayerController::GetInteractKey().GetDisplayName().ToString()+TEXT("  •  ")+Prompt.ObjectName+TEXT("  /  ")+Prompt.Action:FString();
}

bool URogueExpedition::HasChoice() const
{
    return Mode && Mode->Phase == ERoguePhase::Interacting && SelectedSite.IsValid();
}

FString URogueExpedition::GetInteractionTitle() const
{
    return SelectedSite.IsValid() ? SelectedSite->GetSiteName() : FString();
}

void URogueExpedition::Interact()
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    const bool Causeway=Arena&&Arena->IsCausewayMap();
    if (Mode->bVictoryPending) {Mode->Announce(Causeway?TEXT("Gather Aeacus's final offering. Your passage is opening."):Mode->IsAshenDunes()?TEXT("Gather Talos' final offering. Your passage is opening."):TEXT("Gather the Warden's final gift. Your passage is opening."),2.f);return;}
    if(Mode->HasActiveMiniboss()){Mode->Announce(Causeway?TEXT("Defeat the champion before invoking another seal."):Mode->IsAshenDunes()?TEXT("Defeat the Scorpion King before invoking another seal."):TEXT("Defeat Asterion before invoking another seal."),2.f);return;}
    if (IsValid(Mode->Boss) && !Mode->Boss->bDead) { Mode->Announce(Causeway?TEXT("Defeat Aeacus before invoking another seal."):Mode->IsAshenDunes()?TEXT("Defeat Talos before invoking another seal."):TEXT("Defeat the Warden before invoking another seal."),2.f); return; }
    // Activate exactly the displayed focus; never silently retarget on this key press.
    if (!GetFocusedSite()) return;
    SelectedSite = FocusedSite;
    Mode->Phase = ERoguePhase::Interacting;
    if (Mode->Hero) Mode->Hero->SetMoveInput(FVector2D::ZeroVector);
    FRogueAudio::Play(Mode, TEXT("Menu"));
}

TArray<FRogueWorldChoice> URogueExpedition::GetChoices() const
{
    TArray<FRogueWorldChoice> Choices;
    if (!HasChoice() || !Mode->Hero) return Choices;
    if (Mode->bVictoryPending) return Choices;
    if(Mode->HasActiveMiniboss())return Choices;
    const auto Add = [&Choices](int32 Id, const TCHAR* Title, const FString& Description, FString Cost, bool Available = true)
    {
        FRogueWorldChoice Choice; Choice.ChoiceId = Id; Choice.Title = Title; Choice.Description = Description;
        Choice.CostText = MoveTemp(Cost); Choice.bAvailable = Available; Choices.Add(MoveTemp(Choice));
    };
    if (IsValid(Mode->Boss) && !Mode->Boss->bDead)
    {
        if(Arena&&Arena->IsCausewayMap())Add(0,TEXT("The causeway is sealed"),TEXT("Aeacus holds every shrine and seal until his defeat."),TEXT("Defeat Aeacus first"),false);
        else if(Mode->IsAshenDunes())Add(0,TEXT("The desert is sealed"),TEXT("Talos holds every shrine and seal until its defeat."),TEXT("Defeat Talos first"),false);
        else Add(0,TEXT("The shore is sealed"),TEXT("The Warden holds every shrine and seal until its defeat."),TEXT("Defeat the Warden first"),false);
        return Choices;
    }
    if(RogueCausewayWorld::IsDiscovery(SelectedSite->Kind))return GetCausewayChoices(SelectedSite->Kind);
    if(SelectedSite->Kind==ERogueWorldSite::DuneObelisk)
        Add(0,TEXT("Restore the inscription"),TEXT("Awaken this obelisk. Three restored inscriptions open the Vault of the Buried Sun."),
            FString::Printf(TEXT("%d / 3 inscriptions restored. No cost."),DunesObelisks));
    else if(SelectedSite->Kind==ERogueWorldSite::DuneTreasury)
        Add(0,TEXT("Challenge the buried watch"),TEXT("Defeat three guardians. Recover 14 obols and experience, with a small chance of equipment."),
            HasActiveEncounter()?TEXT("Finish your current trial first."):TEXT("Stay within the courtyard. One attempt."),!HasActiveEncounter());
    else if(SelectedSite->Kind==ERogueWorldSite::DuneVault)
        Add(0,TEXT("Open the buried vault"),TEXT("Defeat five guardians to recover 30 obols, experience and one Rare-or-better item."),
            !IsDunesVaultUnlocked()?FString::Printf(TEXT("Restore all three obelisks first: %d / 3."),DunesObelisks):
            HasActiveEncounter()?TEXT("Finish your current trial first."):TEXT("Stay within the courtyard. One attempt."),IsDunesVaultUnlocked()&&!HasActiveEncounter());
    else if(SelectedSite->Kind==ERogueWorldSite::DuneOracle)
    {
        const bool Available=Mode->Hero->Health>RogueHealingBalance::WorldSacrificeLife;
        Add(0,TEXT("Athena's Shelter"),TEXT("-10 Life: Grants +10 Maximum Life for this run."),TEXT("Must leave you alive. No healing. Choose one gift."),Available);
        Add(1,TEXT("Hermes' Reach"),TEXT("-10 Life: Grants +25% pickup range for this run."),TEXT("Must leave you alive. Choose one gift."),Available);
    }
    else if (SelectedSite->Kind == ERogueWorldSite::Treasure)
        Add(0, TEXT("Open the reliquary"), TEXT("Recover obols and scattered experience. Occasionally contains a piece of equipment."), TEXT("No cost • one use per expedition"));
    else if (SelectedSite->Kind == ERogueWorldSite::Shrine)
        return GetShrineChoices(SelectedSite->SiteId);
    else if (SelectedSite->Kind == ERogueWorldSite::AmbrosialSpring)
    {
        Add(0,TEXT("A Lasting Drop"),TEXT("Grants +1 Life regeneration per second for this run."),TEXT("No immediate healing. Choose one gift."));
        Add(1,TEXT("A Deeper Vessel"),TEXT("Grants +20 Maximum Life for this run."),TEXT("Current Life stays the same. Choose one gift."));
    }
    else if (SelectedSite->Kind == ERogueWorldSite::FruitTree)
    {
        Add(0,TEXT("Pick a Fruit"),FString::Printf(TEXT("-%.0f Life: Grants +%d Level."),FruitHealthCost,FruitLevelReward),
            Mode->Hero->Health>FruitHealthCost?TEXT("One run level. Choose a weapon, passive or acquired-power upgrade."):FString::Printf(TEXT("Requires more than %.0f Life. Grants one run level."),FruitHealthCost),Mode->Hero->Health>FruitHealthCost);
        Add(1,TEXT("Resist Temptation"),FString::Printf(TEXT("Grants +%.0f Maximum Life for this run."),FruitMaxHealthReward),TEXT("Current Life stays the same."));
    }
    else if (SelectedSite->Kind == ERogueWorldSite::CursedAltar)
    {
        const float Cost = RogueHealingBalance::WorldSacrificeLife;
        Add(0, TEXT("Swear the blood oath"), FString::Printf(TEXT("-%.0f Life: Grants +1 Magic-or-better item. Underworld attackers answer your oath."),Cost),
            TEXT("Must leave you alive."), Mode->Hero->Health > Cost);
    }
    else
    {
        const bool bAvailable = !HasActiveEncounter();
        const FString Restriction = bAvailable ? TEXT("Stay within the marked grounds • one attempt") : TEXT("Finish your current trial first");
        switch (SelectedSite->Kind)
        {
        case ERogueWorldSite::TempleTrial:
            Add(0,TEXT("Challenge the bronze watch"),TEXT("Defeat a minotaur guardian. Earn 22 obols, experience, and a chance of rare equipment."),Restriction,bAvailable); break;
        case ERogueWorldSite::SurvivalTrial:
            Add(0,TEXT("Keep Hecate's vigil"),TEXT("Survive 35 seconds of gathering shades inside the marked grounds. Earn 18 obols, experience, and a chance of equipment."),Restriction,bAvailable); break;
        case ERogueWorldSite::BurialTrial:
        {
            const float Cost = RogueHealingBalance::WorldSacrificeLife;
            Add(0,TEXT("Disturb the oathbound dead"),FString::Printf(TEXT("-%.0f Life: Defeat 3 oathbound guardians to earn +30 obols and +1 Rare-or-better item."),Cost),
                bAvailable ? TEXT("Must leave you alive. Stay in the grounds. One attempt.") : Restriction,
                bAvailable && Mode->Hero->Health > Cost); break;
        }
        case ERogueWorldSite::RelicGuardian:
            Add(0,TEXT("Break the forgotten seal"),TEXT("Defeat three empowered guardians to recover a named Unique weapon, with a very small chance of a Legendary."),Restriction,bAvailable); break;
        default: break;
        }
    }
    return Choices;
}

void URogueExpedition::Cancel()
{
    if (Mode && Mode->Phase == ERoguePhase::Interacting) Mode->Phase = ERoguePhase::Playing;
    SelectedSite.Reset();
    UpdateFocus();
}

void URogueExpedition::Choose(int32 ChoiceId)
{
    if (!HasChoice() || !Mode->Hero || !Mode->Progression) return;
    if (Mode->bVictoryPending) {Cancel();return;}
    const bool Causeway=Arena&&Arena->IsCausewayMap();
    if(Mode->HasActiveMiniboss()){Cancel();Mode->Announce(Causeway?TEXT("Defeat the champion before invoking another seal."):Mode->IsAshenDunes()?TEXT("Defeat the Scorpion King before invoking another seal."):TEXT("Defeat Asterion before invoking another seal."),2.f);return;}
    if (IsValid(Mode->Boss) && !Mode->Boss->bDead) { Cancel(); Mode->Announce(Causeway?TEXT("Defeat Aeacus before invoking another seal."):Mode->IsAshenDunes()?TEXT("Defeat Talos before invoking another seal."):TEXT("Defeat the Warden before invoking another seal."),2.f); return; }
    ARogueWorldInteractable* Site = SelectedSite.Get();
    if (UsedSites.Contains(Site->SiteId) || FVector::DistSquared2D(Site->GetActorLocation(), Mode->Hero->GetActorLocation()) > FMath::Square(250.0)) { Cancel(); return; }
    const TArray<FRogueWorldChoice> Choices = GetChoices();
    if (!Choices.ContainsByPredicate([ChoiceId](const FRogueWorldChoice& Choice) { return Choice.ChoiceId == ChoiceId && Choice.bAvailable; })) return;
    UsedSites.Add(Site->SiteId); Site->SetConsumed();
    const ERogueWorldSite Kind = Site->Kind;
    const FVector Position = Site->GetActorLocation();
    Cancel(); // Restore gameplay before creating rewards; repeated UI callbacks no longer have a selected site.
    FRogueAudio::Play(Mode, TEXT("Interact"));
    const int32 ItemLevel = FMath::Clamp(1 + FMath::FloorToInt(Mode->RunTime / 120.f), 1, 20);
    if(RogueCausewayWorld::IsDiscovery(Kind))ApplyCausewayChoice(Site->SiteId,Kind,Position);
    else if(Kind==ERogueWorldSite::DuneObelisk)
    {
        DunesObelisks=FMath::Min(3,DunesObelisks+1);
        URogueQuestTracker::RecordDesertDiscovery(Mode,TEXT("Obelisk"));
        Mode->Announce(IsDunesVaultUnlocked()?TEXT("The Vault of the Buried Sun is unsealed."):
            FString::Printf(TEXT("Obelisk restored: %d / 3."),DunesObelisks),4.f);
    }
    else if(Kind==ERogueWorldSite::DuneOracle)
    {
        Mode->Hero->Health-=RogueHealingBalance::WorldSacrificeLife;
        if(ChoiceId==0)DunesOracleMaxLife+=10.f;else DunesOraclePickup+=.25f;
        const float Life=Mode->Hero->Health;Mode->Hero->RefreshStats();Mode->Hero->Health=Life;
        URogueQuestTracker::RecordDesertDiscovery(Mode,TEXT("Oracle"));
        Mode->Announce(ChoiceId==0?TEXT("Athena grants +10 Maximum Life this run."):TEXT("Hermes grants +25% pickup range this run."));
    }
    else if (Kind == ERogueWorldSite::Treasure)
    {
        const int32 Obols = Mode->RunRandom.RandRange(5, 11) + ItemLevel;
        Mode->SpawnObols(Position+FVector(-45,0,0),Obols);
        for (int32 Index = 0; Index < 6; ++Index)
        {
            const float Angle = float(Index) * PI / 3.f;
            SpawnExperience(Position + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * 65.f, 2);
        }
        if (Mode->RunRandom.FRand() < Mode->ChestGearChance)
            Mode->SpawnEquipmentPickup(Position + FVector(40, 0, 0), Mode->Progression->GenerateItem(Mode->RunRandom, ItemLevel, ERogueRarity::Common, Mode->RunDifficulty.EquipmentRarityWeightBonus));
        Mode->Announce(FString::Printf(TEXT("RELIQUARY OPENED  •  %d obols and lost experience await"), Obols), 3.f);
    }
    else if (Kind == ERogueWorldSite::Shrine)
        ApplyShrineChoice(ChoiceId);
    else if (Kind == ERogueWorldSite::AmbrosialSpring)
        ApplyScarcityChoice(ChoiceId);
    else if (Kind == ERogueWorldSite::FruitTree)
    {
        if(ChoiceId==0)
        {
            Mode->Hero->Health-=FruitHealthCost; ++FruitPicked;
            Mode->GrantRunLevels(FruitLevelReward);
        }
        else
        {
            const float Before=Mode->Hero->Health;
            FruitMaxHealth+=FruitMaxHealthReward; ++FruitResisted;
            Mode->Hero->RefreshStats(); Mode->Hero->Health=Before;
        }
        Mode->Announce(ChoiceId==0?TEXT("The fruit grants +1 Level. Choose an upgrade."):TEXT("Your resolve grants +20 Maximum Life this run."));
    }
    else if (Kind == ERogueWorldSite::CursedAltar)
    {
        Mode->Hero->Health -= RogueHealingBalance::WorldSacrificeLife;
        const FRogueItem Reward = Mode->Progression->GenerateItem(Mode->RunRandom,
            FMath::Min(20, ItemLevel + 2), ERogueRarity::Magic, Mode->RunDifficulty.EquipmentRarityWeightBonus);
        Mode->SpawnEquipmentPickup(Position + FVector(35, 0, 0), Reward);
        for (int32 Index = 0; Index < 5; ++Index)
        {
            const float Angle = float(Index) * 2.f * PI / 5.f;
            const FVector Spawn = Position + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * 470.f;
            const int32 OathboundKind=RogueEncounterDirector::AvailableSupportKind(Index==0?1:Index==1?7:0,Mode->RunTime);
            Mode->SpawnEnemy(OathboundKind,&Spawn);
        }
        Mode->Announce(TEXT("BLOOD OATH  •  Claim your treasure and survive the oathbound"), 4.f);
    }
    else
    {
        if (Kind == ERogueWorldSite::BurialTrial) Mode->Hero->Health -= RogueHealingBalance::WorldSacrificeLife;
        BeginEncounter(Site->SiteId,Kind,Position);
    }
    PresentationCountdown = 0;
    if(Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("world_choice_committed"),
        FName(*FString::Printf(TEXT("%s.%d.%d"),*StaticEnum<ERogueWorldSite>()->GetNameStringByValue(int64(Kind)),Site->SiteId.X,Site->SiteId.Y)),ChoiceId,true);
}

void URogueExpedition::ApplyBonuses(FRogueStats& Stats) const
{
    Stats.MaxHealth+=FruitMaxHealth+(ScarcityChoice==1?ScarcityMaxLife:0.f);
    Stats.MaxHealth+=DunesOracleMaxLife;Stats.PickupRadiusMultiplier+=DunesOraclePickup;
    for(const auto& Entry:Blessings)
    {
        if(Entry.Value<=0.f) continue;
        switch(static_cast<ERogueShrineGift>(Entry.Key))
        {
        case ERogueShrineGift::AresFavor: Stats.Damage*=1.2f;break;
        case ERogueShrineGift::HermesPassage: RogueMovementBalance::AddSustained(Stats,.10f);Stats.PickupRadiusMultiplier*=1.5f;break;
        case ERogueShrineGift::PanGiantstep: Stats.AreaMultiplier+=.40f;Stats.PrimaryAttackRangeMultiplier+=.15f;RogueMovementBalance::AddSustained(Stats,-.06f);break;
        case ERogueShrineGift::ArtemisFarsight: Stats.PrimaryAttackRangeMultiplier+=.30f;break;
        case ERogueShrineGift::HephaestusTempo: Stats.AttackInterval/=1.2f;Stats.Damage*=.92f;break;
        case ERogueShrineGift::HermesSecondBreath: Stats.DodgeCostMultiplier-=.20f;break;
        case ERogueShrineGift::StyxIronResolve: RogueMovementBalance::AddSustained(Stats,-.12f);break;
        case ERogueShrineGift::HadesLegion: Stats.SummonDamageMultiplier*=1.25f;Stats.SummonCapacityBonus+=2;break;
        case ERogueShrineGift::PanWildChorus: Stats.SummonAttackSpeedMultiplier*=1.25f;Stats.SummonDurationMultiplier*=1.25f;break;
        case ERogueShrineGift::PersephoneShelter: Stats.SummonHealthMultiplier*=1.4f;Stats.SummonDurationMultiplier*=1.4f;break;
        case ERogueShrineGift::ApolloHarmony: Stats.AreaMultiplier+=.2f;Stats.SummonDamageMultiplier*=1.12f;break;
        case ERogueShrineGift::MnemosyneMemory: Stats.ExperienceMultiplier*=1.3f;break;
        default:break;
        }
    }
}

bool URogueExpedition::HasActiveEncounter() const
{
    const FEncounter* Encounter = Encounters.Find(ActiveEncounterId);
    return Encounter && Encounter->State == ERogueEncounterState::Active;
}

bool URogueExpedition::GetEncounterState(FIntPoint Id, ERogueEncounterState& OutState) const
{
    if (const FEncounter* Encounter = Encounters.Find(Id)) { OutState = Encounter->State; return true; }
    return false;
}

bool URogueExpedition::IsEncounterEnemy(const ARogueEnemy* Enemy) const
{
    const FEncounter* Encounter = Encounters.Find(ActiveEncounterId);
    return HasActiveEncounter() && Encounter->Guardians.ContainsByPredicate(
        [Enemy](const TWeakObjectPtr<ARogueEnemy>& Guardian) { return Guardian.Get() == Enemy; });
}

void URogueExpedition::EnemyDefeated(ARogueEnemy* Enemy)
{
    if (!IsEncounterEnemy(Enemy)) return;
    FEncounter& Encounter = Encounters.FindChecked(ActiveEncounterId);
    Encounter.Guardians.RemoveAll([Enemy](const TWeakObjectPtr<ARogueEnemy>& Guardian) { return Guardian.Get() == Enemy; });
    ++Encounter.Defeated;
    if(Encounter.Kind!=ERogueWorldSite::SurvivalTrial && Encounter.Defeated>=Encounter.Target && Mode && Mode->Hero &&
        FVector::DistSquared2D(Mode->Hero->GetActorLocation(),ToLocal(Encounter.LogicalCenter))<=FMath::Square(600.f))
        FinishEncounter(true); // Award before a same-frame Warden death can freeze the run.
}

void URogueExpedition::BeginEncounter(FIntPoint Id, ERogueWorldSite Kind, const FVector& Position)
{
    if (!Mode || HasActiveEncounter() || Encounters.Contains(Id)) return;
    if (Mode->bVictoryPending) return;
    if(Mode->HasActiveMiniboss())return;
    if (IsValid(Mode->Boss) && !Mode->Boss->bDead) return;
    FEncounter Encounter;
    Encounter.Kind = Kind;
    Encounter.LogicalCenter = ToLogical(Position);
    Encounter.Target = Kind == ERogueWorldSite::TempleTrial ? 1 : Kind==ERogueWorldSite::DuneVault?5:Kind==ERogueWorldSite::CausewayGuardian?4:3;
    Encounters.Add(Id,Encounter);
    ActiveEncounterId = Id;
    if(Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("objective_started"),
        FName(*FString::Printf(TEXT("%s.%d.%d"),*StaticEnum<ERogueWorldSite>()->GetNameStringByValue(int64(Kind)),Id.X,Id.Y)),Encounter.Target);
    Mode->Announce(Kind == ERogueWorldSite::SurvivalTrial ? TEXT("VIGIL BEGINS • Survive 35 seconds within the marked grounds") :
        TEXT("THE SEAL AWAKENS • Defeat the guardians within the marked grounds"),4.f);
    TickEncounter(0.f);
}

void URogueExpedition::TickEncounter(float DeltaSeconds)
{
    if (!Mode || !Mode->Hero || !HasActiveEncounter()) return;
    FEncounter& Encounter = Encounters.FindChecked(ActiveEncounterId);
    const FVector Center = ToLocal(Encounter.LogicalCenter);
    const bool bInside = FVector::DistSquared2D(Mode->Hero->GetActorLocation(),Center) <= FMath::Square(600.f);
    Encounter.OutsideTime = bInside ? 0.f : Encounter.OutsideTime + DeltaSeconds;
    if (Encounter.OutsideTime >= 8.f) { FinishEncounter(false); return; }
    if (!bInside) return;
    Encounter.Elapsed += DeltaSeconds;
    if (Encounter.Kind == ERogueWorldSite::SurvivalTrial && Encounter.Elapsed >= 35.f) { FinishEncounter(true); return; }
    if (Encounter.Kind != ERogueWorldSite::SurvivalTrial && Encounter.Defeated >= Encounter.Target) { FinishEncounter(true); return; }
    if (Encounter.Kind != ERogueWorldSite::SurvivalTrial && Encounter.Guardians.ContainsByPredicate(
        [](const TWeakObjectPtr<ARogueEnemy>& Guardian) { return !Guardian.IsValid() || Guardian->IsActorBeingDestroyed(); }))
    {
        // A removed actor is not a kill. Streaming or teardown cannot award a free vault reward.
        FinishEncounter(false); return;
    }
    Encounter.WaveCountdown -= DeltaSeconds;
    if (Encounter.WaveCountdown > 0.f) return;
    const bool bSurvival = Encounter.Kind == ERogueWorldSite::SurvivalTrial;
    const int32 Count = bSurvival ? 4 : Encounter.Target-Encounter.Spawned;
    for (int32 Index=0; Index<Count; ++Index)
    {
        const float Angle = float(Encounter.Spawned)*2.399963f;
        const FVector RawPosition = Center+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(bSurvival ? 540.f : 350.f);
        const FVector Position = ARogueArena::ResolveMovement(RawPosition,RawPosition,48.f,Mode);
        const bool DunesGuard=Encounter.Kind==ERogueWorldSite::DuneTreasury||Encounter.Kind==ERogueWorldSite::DuneVault;
        const int32 Kind = Encounter.Kind==ERogueWorldSite::CausewayGuardian?
            (Encounter.Spawned==0?ARogueEnemy::GatebreakerTitanKind:ARogueEnemy::OathboundHopliteKind):
            DunesGuard?(Encounter.Spawned%3==0?ARogueEnemy::BronzeSentinelKind:Encounter.Spawned%3==1?ARogueEnemy::DuneHopliteKind:ARogueEnemy::EmberLamiaKind):
            bSurvival ? (Encounter.Spawned%4 == 3 ? 6 : 0) :
            Encounter.Kind == ERogueWorldSite::TempleTrial ? 10 :
            Encounter.Kind == ERogueWorldSite::BurialTrial ? (Encounter.Spawned == 0 ? 11 : 1) :
            Encounter.Spawned == 0 ? 10 : Encounter.Spawned == 1 ? 11 : 4;
        ARogueEnemy* Guardian = Mode->SpawnEnemy(Kind,&Position);
        if (!Guardian) break; // Respect the shared enemy budget and retry without advancing the objective.
        if (Encounter.Kind == ERogueWorldSite::RelicGuardian)
            Guardian->Initialize(Kind,(1.f+Mode->RunTime/650.f)*Mode->EnemyHealthMultiplier*1.4f);
        Encounter.Guardians.Add(Guardian);
        ++Encounter.Spawned;
    }
    Encounter.WaveCountdown = bSurvival ? 5.f : .5f;
}

void URogueExpedition::FinishEncounter(bool bSuccess)
{
    if (!Mode || !HasActiveEncounter()) return;
    FEncounter& Encounter = Encounters.FindChecked(ActiveEncounterId);
    Encounter.State = bSuccess ? ERogueEncounterState::Completed : ERogueEncounterState::Abandoned;
    if(Mode->RunReport)Mode->RunReport->RecordMilestone(bSuccess?TEXT("objective_completed"):TEXT("objective_abandoned"),
        FName(*FString::Printf(TEXT("%s.%d.%d"),*StaticEnum<ERogueWorldSite>()->GetNameStringByValue(int64(Encounter.Kind)),ActiveEncounterId.X,ActiveEncounterId.Y)),Encounter.Elapsed);
    if (auto* Site = Sites.Find(ActiveEncounterId)) if (Site->IsValid()) Site->Get()->SetOutcome(bSuccess);
    if (!bSuccess)
    {
        for (auto& Guardian : Encounter.Guardians) if (Guardian.IsValid()) Guardian->Destroy();
        Encounter.Guardians.Reset();
        Mode->Announce(TEXT("TRIAL ABANDONED • The seal has gone silent"),3.f);
        return;
    }
    // State changes before rewards, so repeated callbacks and revisiting a streamed site cannot pay twice.
    if(Encounter.Kind==ERogueWorldSite::CausewayGuardian)
    {
        const FVector Position=ToLocal(Encounter.LogicalCenter);
        Mode->SpawnObols(Position+FVector(-45,0,0),30);
        SpawnExperience(Position+FVector(45,0,0),24);
        FRogueAudio::Play(Mode,TEXT("Interact"));
        Mode->Announce(TEXT("The Silent Watch rests. 30 obols and experience await."),4.f);
        return;
    }
    const bool bDunesTreasury=Encounter.Kind==ERogueWorldSite::DuneTreasury;
    const bool bDunesVault=Encounter.Kind==ERogueWorldSite::DuneVault;
    const int32 Obols = bDunesTreasury?14:bDunesVault?30:Encounter.Kind == ERogueWorldSite::SurvivalTrial ? 18 :
        Encounter.Kind == ERogueWorldSite::TempleTrial ? 22 : Encounter.Kind == ERogueWorldSite::BurialTrial ? 30 : 45;
    const FVector Position = ToLocal(Encounter.LogicalCenter);
    Mode->SpawnObols(Position+FVector(-60,0,0),Obols);
    for (int32 Index=0; Index<8; ++Index)
    {
        const float Angle = float(Index)*PI*.25f;
        SpawnExperience(Position+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*115.f,3);
    }
    if (Mode->Progression)
    {
        const bool bRelic = Encounter.Kind == ERogueWorldSite::RelicGuardian;
        const bool bBurial = Encounter.Kind == ERogueWorldSite::BurialTrial;
        if (bRelic || bBurial || bDunesVault || Mode->RunRandom.FRand()<RogueLootScarcity::TrialGearChance)
        {
            const int32 ItemLevel = FMath::Clamp(2+FMath::FloorToInt(Mode->RunTime/120.f),1,20);
            const ERogueRarity Floor = bRelic ? ERogueRarity::Unique :
                Encounter.Kind == ERogueWorldSite::SurvivalTrial ? ERogueRarity::Magic : ERogueRarity::Rare;
            StoreEquipment(Position,Mode->Progression->GenerateItem(Mode->RunRandom,ItemLevel,Floor,Mode->RunDifficulty.EquipmentRarityWeightBonus));
        }
    }
    FRogueAudio::Play(Mode,TEXT("LevelUp"));
    if(bDunesTreasury||bDunesVault)URogueQuestTracker::RecordDesertDiscovery(Mode,bDunesVault?TEXT("Vault"):TEXT("Treasury"));
    Mode->Announce(FString::Printf(TEXT("TRIAL COMPLETE • %d obols and rewards await at the seal"),Obols),4.f);
}

int32 URogueExpedition::GetCompletedEncounterCount() const
{
    int32 Count=0;
    for(const auto& Entry:Encounters) if(Entry.Value.State==ERogueEncounterState::Completed) ++Count;
    return Count;
}

FString URogueExpedition::GetObjectiveText() const
{
    if (!HasActiveEncounter()) return FString();
    const FEncounter& Encounter = Encounters.FindChecked(ActiveEncounterId);
    if (Encounter.OutsideTime > 0.f)
        return FString::Printf(TEXT("Return to the grounds • %.0fs"),FMath::CeilToFloat(8.f-Encounter.OutsideTime));
    if (Encounter.Kind == ERogueWorldSite::SurvivalTrial)
        return FString::Printf(TEXT("Hecate's Vigil • Survive %.0fs"),FMath::CeilToFloat(35.f-Encounter.Elapsed));
    return FString::Printf(TEXT("%s • Guardians %d / %d"),Encounter.Kind==ERogueWorldSite::DuneTreasury?TEXT("Buried Treasury"):
        Encounter.Kind==ERogueWorldSite::CausewayGuardian?TEXT("The Silent Watch"):
        Encounter.Kind==ERogueWorldSite::DuneVault?TEXT("Vault of the Buried Sun"):Encounter.Kind == ERogueWorldSite::RelicGuardian ? TEXT("Forgotten Vault") :
        Encounter.Kind == ERogueWorldSite::BurialTrial ? TEXT("Oathbound Dead") : TEXT("Bronze Watch"),Encounter.Defeated,Encounter.Target);
}

float URogueExpedition::GetObjectiveProgress() const
{
    if (!HasActiveEncounter()) return 0.f;
    const FEncounter& Encounter = Encounters.FindChecked(ActiveEncounterId);
    return FMath::Clamp(Encounter.Kind == ERogueWorldSite::SurvivalTrial ? Encounter.Elapsed/35.f :
        float(Encounter.Defeated)/float(Encounter.Target),0.f,1.f);
}

void URogueExpedition::StoreEquipment(const FVector& Position, const FRogueItem& Item)
{
    FEquipmentRecord Record;
    Record.Item = Item; Record.LogicalPosition = ToLogical(Position);
    EquipmentRecords.Add(NextEquipmentId++,Record);
    EquipmentDensity.Adjust(Record.LogicalPosition,0,Record.Item.Rarity,1);
    RefreshEquipment();
}

bool URogueExpedition::CollectEquipment(int64 Id)
{
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return false;
    FEquipmentRecord Record;
    if (!EquipmentRecords.RemoveAndCopyValue(Id,Record)) return false;
    EquipmentDensity.Adjust(Record.LogicalPosition,0,Record.Item.Rarity,-1);
    Mode->CollectItem(Record.Item);
    FRogueAudio::Play(Mode,TEXT("Loot"));
    return true;
}

void URogueExpedition::CollectEarnedEquipment()
{
    if(!Mode || Mode->Phase!=ERoguePhase::Playing)return;
    TArray<int64> Ids;EquipmentRecords.GetKeys(Ids);
    for(int64 Id:Ids)
    {
        if(auto* Record=EquipmentRecords.Find(Id))if(Record->Actor.IsValid())Record->Actor->Destroy();
        CollectEquipment(Id);
    }
}

void URogueExpedition::SecureVictoryRewards()
{
    if(!Mode || Mode->Phase!=ERoguePhase::Playing) return;
    TArray<int64> Ids; EquipmentRecords.GetKeys(Ids);
    for(int64 Id:Ids)
    {
        if(auto* Record=EquipmentRecords.Find(Id))
        {
            if (!Record->bSecureOnVictory) continue;
            if(Record->Actor.IsValid()) Record->Actor->Destroy();
        }
        CollectEquipment(Id);
    }
}

int32 URogueExpedition::GetPendingRewardCount() const
{
    int32 Count=0;
    for (const auto& Pair:EquipmentRecords) Count+=Pair.Value.bSecureOnVictory?1:0;
    return Count;
}

void URogueExpedition::RefreshEquipment()
{
    if (!Mode || !Mode->Hero) return;
    int32 Active=0;
    for (auto& Pair : EquipmentRecords)
    {
        FEquipmentRecord& Record=Pair.Value;
        if (Record.Actor.IsValid() && !Record.Actor->IsActorBeingDestroyed())
        {
            UpdateEquipmentPosition(Record,ToLogical(Record.Actor->GetActorLocation()));
            if (FVector::DistSquared2D(Record.Actor->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(1900.f))
            { Record.Actor->Destroy(); Record.Actor.Reset(); }
            else ++Active;
        }
    }
    for (auto& Pair : EquipmentRecords)
    {
        FEquipmentRecord& Record=Pair.Value;
        if ((Record.Actor.IsValid() && !Record.Actor->IsActorBeingDestroyed()) || Active>=24) continue;
        const FVector Position=ToLocal(Record.LogicalPosition);
        if (FVector::DistSquared2D(Position,Mode->Hero->GetActorLocation())>FMath::Square(1750.f)) continue;
        if (ARoguePickup* Pickup=Mode->GetWorld()->SpawnActor<ARoguePickup>(Position,FRotator::ZeroRotator))
        { Pickup->InitializeEquipment(Record.Item); Pickup->EquipmentRecordId=Pair.Key; Record.Actor=Pickup; ++Active; }
    }
}

FString URogueExpedition::GetBlessingText() const
{
    if(Blessings.IsEmpty()) return ScarcityChoice==0?TEXT("Ambrosial Spring: +1 Life per second"):
        ScarcityChoice==1?TEXT("Ambrosial Spring: +20 Maximum Life"):FString();
    float Next=MAX_flt;for(const auto& Entry:Blessings) Next=FMath::Min(Next,Entry.Value);
    return FString::Printf(TEXT("Shrine blessings: %d / next expires in %.0fs"),Blessings.Num(),Next);
}
