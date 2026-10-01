#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RoguePickup.h"

void URogueExpedition::UpdateExperiencePosition(FExperienceRecord& Record,const FVector& Position)
{
    if (Record.LogicalPosition.Equals(Position,.01f)) return;
    const FIntPoint PreviousKey=FRogueMinimapDensity::Key(Record.LogicalPosition),NewKey=FRogueMinimapDensity::Key(Position);
    if(PreviousKey!=NewKey)
    {
        if(auto* Cell=ExperienceCells.Find(PreviousKey))
        { Cell->Remove(Record.Id);if(Cell->IsEmpty())ExperienceCells.Remove(PreviousKey); }
        if(CanConsolidateExperience(Record))ExperienceCells.FindOrAdd(NewKey).Add(Record.Id);
    }
    ExperienceDensity.Adjust(Record.LogicalPosition,Record.Amount,ERogueRarity::Common,-1);
    Record.LogicalPosition=Position;
    ExperienceDensity.Adjust(Position,Record.Amount,ERogueRarity::Common,1);
}

void URogueExpedition::UpdateEquipmentPosition(FEquipmentRecord& Record,const FVector& Position)
{
    if (Record.LogicalPosition.Equals(Position,.01f)) return;
    EquipmentDensity.Adjust(Record.LogicalPosition,0,Record.Item.Rarity,-1);
    Record.LogicalPosition=Position;
    EquipmentDensity.Adjust(Position,0,Record.Item.Rarity,1);
}

void URogueExpedition::RegisterEquipmentPickup(ARoguePickup* Pickup)
{
    if (!IsValid(Pickup) || Pickup->Kind!=ERoguePickupKind::Equipment || Pickup->EquipmentRecordId>0 || !Pickup->Item.Id.IsValid()) return;
    FEquipmentRecord Record;
    Record.Item=Pickup->Item; Record.LogicalPosition=ToLogical(Pickup->GetActorLocation());
    Record.Actor=Pickup; Record.bSecureOnVictory=false;
    Pickup->EquipmentRecordId=NextEquipmentId++;
    EquipmentRecords.Add(Pickup->EquipmentRecordId,Record);
    EquipmentDensity.Adjust(Record.LogicalPosition,0,Record.Item.Rarity,1);
}

void URogueExpedition::RemoveRarePickupMarker(ARoguePickup* Pickup)
{
    const TWeakObjectPtr<ARoguePickup> Weak(Pickup);
    FIntPoint Key;
    if (!RarePickupKeys.RemoveAndCopyValue(Weak,Key)) return;
    if (auto* Cell=RarePickupCells.Find(Key))
    { Cell->Remove(Weak); if (Cell->IsEmpty()) RarePickupCells.Remove(Key); }
}

void URogueExpedition::UpdateRarePickupMarker(ARoguePickup* Pickup)
{
    if (!IsValid(Pickup) || Pickup->IsActorBeingDestroyed() || Pickup->IsConsumed()) return;
    if (Pickup->Kind!=ERoguePickupKind::Heart && Pickup->Kind!=ERoguePickupKind::Magnet && Pickup->Kind!=ERoguePickupKind::OdynLightning) return;
    const TWeakObjectPtr<ARoguePickup> Weak(Pickup);
    const FIntPoint Key=FRogueMinimapDensity::Key(ToLogical(Pickup->GetActorLocation()));
    if (const auto* Existing=RarePickupKeys.Find(Weak)) if (*Existing==Key) return;
    RemoveRarePickupMarker(Pickup);
    RarePickupKeys.Add(Weak,Key); RarePickupCells.FindOrAdd(Key).Add(Weak);
}

FRogueMinimapQueryStats URogueExpedition::QueryMinimap(const FVector& LocalCenter,float Radius,TArray<FRogueMinimapMarker>& OutMarkers,int32 MaxMarkers) const
{
    OutMarkers.Reset(); FRogueMinimapQueryStats Stats;
    if (!Mode || Mode->bInSanctuary || MaxMarkers<=0) return Stats;
    Radius=FMath::Clamp(Radius,200.f,2400.f); MaxMarkers=FMath::Clamp(MaxMarkers,1,256);
    const FVector Center=ToLogical(LocalCenter);
    const FIntPoint Min=FRogueMinimapDensity::Key(Center-FVector(Radius,Radius,0));
    const FIntPoint Max=FRogueMinimapDensity::Key(Center+FVector(Radius,Radius,0));
    TArray<FRogueMinimapMarker> Candidates;
    const auto AddDensity=[&](const FRogueMinimapDensity& Index,FIntPoint Key,ERogueMinimapKind Kind)
    {
        const auto* Cell=Index.Cells.Find(Key); if (!Cell || Cell->Count<=0) return;
        const FVector Position=Cell->PositionSum/Cell->Count;
        if (FVector::DistSquared2D(Position,Center)>FMath::Square(Radius)) return;
        FRogueMinimapMarker Marker; Marker.Kind=Kind; Marker.WorldPosition=ToLocal(Position);
        Marker.Count=Cell->Count; Marker.Amount=Cell->Amount;
        for (int32 Rarity=4;Rarity>=0;--Rarity) if (Cell->Rarities[Rarity]>0)
        { Marker.Rarity=static_cast<ERogueRarity>(Rarity); break; }
        Candidates.Add(Marker);
    };
    for (int32 X=Min.X;X<=Max.X;++X) for (int32 Y=Min.Y;Y<=Max.Y;++Y)
    {
        ++Stats.CellsVisited; const FIntPoint Key(X,Y);
        AddDensity(ExperienceDensity,Key,ERogueMinimapKind::Experience);
        AddDensity(EquipmentDensity,Key,ERogueMinimapKind::Gear);
        if (const auto* Cell=RarePickupCells.Find(Key))
        {
            int32 Visited=0;
            for (const auto& Weak:*Cell)
            {
                if (++Visited>12) { Stats.bTruncated=true; break; }
                ++Stats.ActorsVisited;
                const ARoguePickup* Pickup=Weak.Get();
                if (!Pickup || Pickup->IsActorBeingDestroyed() || Pickup->IsConsumed() ||
                    FVector::DistSquared2D(Pickup->GetActorLocation(),LocalCenter)>FMath::Square(Radius)) continue;
                FRogueMinimapMarker Marker; Marker.WorldPosition=Pickup->GetActorLocation();
                Marker.Kind=Pickup->Kind==ERoguePickupKind::Heart?ERogueMinimapKind::Heart:
                    Pickup->Kind==ERoguePickupKind::Magnet?ERogueMinimapKind::Magnet:ERogueMinimapKind::OdynLightning;
                Candidates.Add(Marker);
            }
        }
    }
    // Site identity is deterministic in logical chunks, independent of streamed actors.
    // Causeway side alcoves live in the neighboring centered chunk. Match its
    // site identity instead of losing a nearby marker at a half-chunk boundary.
    const double SiteChunkOffset=Arena&&Arena->IsCausewayMap()?ARogueArena::ChunkSize*.5:0.;
    const FIntPoint SiteMin(FMath::FloorToInt((Center.X-Radius+SiteChunkOffset)/ARogueArena::ChunkSize),FMath::FloorToInt((Center.Y-Radius+SiteChunkOffset)/ARogueArena::ChunkSize));
    const FIntPoint SiteMax(FMath::FloorToInt((Center.X+Radius+SiteChunkOffset)/ARogueArena::ChunkSize),FMath::FloorToInt((Center.Y+Radius+SiteChunkOffset)/ARogueArena::ChunkSize));
    for (int32 X=SiteMin.X;X<=SiteMax.X;++X) for (int32 Y=SiteMin.Y;Y<=SiteMax.Y;++Y)
    {
        ++Stats.CellsVisited; const FIntPoint Key(X,Y);
        ERogueWorldSite Kind; FVector Relative;
        if (!DescribeCurrentSite(Key,Kind,Relative)) continue;
        const FVector Position=FVector(double(X)*ARogueArena::ChunkSize,double(Y)*ARogueArena::ChunkSize,0)+Relative;
        if (FVector::DistSquared2D(Position,Center)>FMath::Square(Radius)) continue;
        FRogueMinimapMarker Marker;
        Marker.Kind=IsTrial(Kind)?ERogueMinimapKind::Trial:
            (Kind==ERogueWorldSite::Treasure||Kind==ERogueWorldSite::FuneraryAlcove)?ERogueMinimapKind::Treasure:ERogueMinimapKind::Shrine;
        Marker.WorldPosition=ToLocal(Position); Marker.bConsumed=UsedSites.Contains(Key);
        if (const auto* Encounter=Encounters.Find(Key)) Marker.bActive=Encounter->State==ERogueEncounterState::Active;
        Marker.bAvailable=!Marker.bConsumed&&!Mode->bVictoryPending&&!Mode->HasActiveMiniboss()&&(!IsValid(Mode->Boss)||Mode->Boss->bDead)&&(!IsTrial(Kind)||!HasActiveEncounter());
        if(Kind==ERogueWorldSite::DuneVault&&!IsDunesVaultUnlocked())Marker.bAvailable=false;
        Candidates.Add(Marker);
    }
    if(bScarcityObjectivePlaced&&FVector::DistSquared2D(GetScarcityObjectivePosition(),LocalCenter)<=FMath::Square(Radius))
    {
        FRogueMinimapMarker Marker;Marker.Kind=ERogueMinimapKind::Shrine;Marker.WorldPosition=GetScarcityObjectivePosition();
        Marker.bConsumed=IsScarcityObjectiveClaimed();
        Marker.bAvailable=!Marker.bConsumed&&!Mode->bVictoryPending&&!Mode->HasActiveMiniboss()&&(!IsValid(Mode->Boss)||Mode->Boss->bDead);
        Candidates.Add(Marker);
    }
    Candidates.Sort([LocalCenter](const FRogueMinimapMarker& A,const FRogueMinimapMarker& B)
    {
        const auto Priority=[](const FRogueMinimapMarker& M)
        { return M.Kind==ERogueMinimapKind::OdynLightning?0:M.Kind==ERogueMinimapKind::Gear?1:M.Kind==ERogueMinimapKind::Experience?4:M.bConsumed?3:2; };
        const int32 AP=Priority(A),BP=Priority(B);
        if (AP!=BP) return AP<BP;
        return FVector::DistSquared2D(A.WorldPosition,LocalCenter)<FVector::DistSquared2D(B.WorldPosition,LocalCenter);
    });
    Stats.bTruncated|=Candidates.Num()>MaxMarkers;
    if (Candidates.Num()>MaxMarkers) Candidates.SetNum(MaxMarkers,EAllowShrinking::No);
    OutMarkers=MoveTemp(Candidates);
    return Stats;
}
