#include "RoguePursuit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RogueSpriteComponent.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
float ViewAspect(const ARogueHero* Hero)
{
    int32 Width=0,Height=0;
    if (const auto* PC=Cast<APlayerController>(Hero->GetController())) PC->GetViewportSize(Width,Height);
    return Width>0 && Height>0 ? float(Width)/Height : 16.f/9.f;
}
float VisualPadding(const ARogueEnemy* Enemy)
{
    // Include the complete elevated sprite, not just its collision circle or
    // the smaller attack-acquisition rectangle used beneath the HUD.
    return FMath::Max(Enemy->CollisionRadius+80.f,Enemy->Sprite ?
        FMath::Max(Enemy->Sprite->GetSpriteWidth(),Enemy->Sprite->GetSpriteHeight())*.85f+80.f : 160.f);
}
}

void FRoguePursuit::Reset()
{
    History.Reset(); Actors.Reset(); Clock=ObserveRemaining=BatchRemaining=0.f;
    bHasPosition=false; LastPosition=FVector::ZeroVector; Snapshot=FRoguePursuitSnapshot();
}

void FRoguePursuit::ApplyWorldOffset(FVector Offset)
{
    LastPosition+=Offset;
    for (auto& Sample:History) Sample.Position+=Offset;
}

FRoguePursuitSnapshot FRoguePursuit::GetSnapshot() const
{
    FRoguePursuitSnapshot Result=Snapshot; Result.TrackedActors=Actors.Num(); return Result;
}

bool FRoguePursuit::IsOutsideView(const ARogueHero* Hero,FVector Position,float Padding)
{
    if (!Hero || !Hero->Camera) return false;
    const FVector Delta=Position-Hero->GetActorLocation();
    const float HalfWidth=Hero->Camera->OrthoWidth*.5f;
    const float HalfHeight=HalfWidth/ViewAspect(Hero);
    return FMath::Abs(FVector::DotProduct(Delta,Hero->Camera->GetRightVector()))>HalfWidth+Padding ||
        FMath::Abs(FVector::DotProduct(Delta,Hero->Camera->GetUpVector()))>HalfHeight+Padding;
}

void FRoguePursuit::Observe(FVector Position,float DeltaSeconds,float ViewWidth)
{
    Clock+=DeltaSeconds;
    if (!bHasPosition || FVector::DistSquared2D(Position,LastPosition)>FMath::Square(3000.f))
    {
        History.Reset(); History.Add({Position,Clock}); ObserveRemaining=.1f;
        Snapshot.bSustainedTravel=false; Snapshot.Heading=FVector::ZeroVector;
        LastPosition=Position; bHasPosition=true; return;
    }
    LastPosition=Position;
    ObserveRemaining-=DeltaSeconds;
    if (ObserveRemaining>0.f) return;
    ObserveRemaining=.1f;
    History.Add({Position,Clock});
    while (History.Num()>2 && History[1].Time<Clock-3.f) History.RemoveAt(0,1,EAllowShrinking::No);
    if (History.Num()>40) History.RemoveAt(0,History.Num()-40,EAllowShrinking::No);
    const FVector Displacement=Position-History[0].Position;
    float Path=0.f;
    for (int32 I=1;I<History.Num();++I) Path+=FVector::Dist2D(History[I].Position,History[I-1].Position);
    const float Net=Displacement.Size2D();
    const float Duration=Clock-History[0].Time;
    // A retreat lasting a second or a loop around a local enemy never qualifies.
    // Qualification must remain reachable by the slowest normal character at
    // far zoom. The separate distant/behind checks decide whether an enemy is lost.
    Snapshot.bSustainedTravel=Duration>=2.4f && Net>=FMath::Max(240.f,ViewWidth*.2f) &&
        Path>1.f && Net/Path>=.88f;
    Snapshot.Heading=Snapshot.bSustainedTravel ? Displacement.GetSafeNormal2D() : FVector::ZeroVector;
}

bool FRoguePursuit::FindPlacement(ARogueGameMode* Mode,ARogueEnemy* Enemy,int32 Lane,FVector& Result) const
{
    const ARogueHero* Hero=Mode->Hero;
    const float Padding=VisualPadding(Enemy);
    const float HalfWidth=Hero->Camera->OrthoWidth*.5f;
    const float HalfHeight=HalfWidth/ViewAspect(Hero);
    for (int32 Attempt=0;Attempt<16;++Attempt)
    {
        // Re-entry occupies one forward sector, never a complete surrounding ring.
        const float Offset=((Attempt+Lane*5)%9-4)*8.f;
        const FVector Direction=Snapshot.Heading.RotateAngleAxis(Offset,FVector::UpVector);
        const float Across=FMath::Abs(FVector::DotProduct(Direction,Hero->Camera->GetRightVector()));
        const float Up=FMath::Abs(FVector::DotProduct(Direction,Hero->Camera->GetUpVector()));
        const float Edge=FMath::Min(Across>.001f ? (HalfWidth+Padding)/Across : BIG_NUMBER,
            Up>.001f ? (HalfHeight+Padding)/Up : BIG_NUMBER);
        const float Distance=FMath::Max(700.f,Edge+160.f+(Attempt/9)*125.f);
        const FVector Candidate=Hero->GetActorLocation()+Direction*Distance;
        const FVector Resolved=ARogueArena::ResolveMovement(Candidate,Candidate,Enemy->CollisionRadius+8.f,Mode);
        if (!ARogueArena::ResolveMovement(Resolved,Resolved,Enemy->CollisionRadius+8.f,Mode).Equals(Resolved,.5f)) continue;
        const FVector FromHero=Resolved-Hero->GetActorLocation();
        if (FromHero.SizeSquared2D()<FMath::Square(650.f) || FVector::DotProduct(FromHero.GetSafeNormal2D(),Snapshot.Heading)<.75f) continue;
        if (!IsOutsideView(Hero,Resolved,Padding)) continue;
        bool bOccupied=false;
        for (const ARogueEnemy* Other:Mode->Enemies)
            if (IsValid(Other) && !Other->bDead && Other!=Enemy &&
                FVector::DistSquared2D(Resolved,Other->GetActorLocation())<FMath::Square(Enemy->CollisionRadius+Other->CollisionRadius+75.f))
            { bOccupied=true; break; }
        if (Mode->Summons && !bOccupied)
            for (const ARogueSummon* Ally:Mode->Summons->GetPool())
                if (IsValid(Ally) && Ally->IsActive() && FVector::DistSquared2D(Resolved,Ally->GetActorLocation())<
                    FMath::Square(Enemy->CollisionRadius+Ally->GetCollisionRadius()+75.f)) { bOccupied=true; break; }
        if (!bOccupied) { Result=Resolved; return true; }
    }
    return false;
}

void FRoguePursuit::Tick(ARogueGameMode* Mode,float DeltaSeconds)
{
    if (!Mode || Mode->Phase!=ERoguePhase::Playing || Mode->bInSanctuary || Mode->bVictoryPending || !Mode->Hero || !Mode->Hero->Camera) return;
    const float Width=Mode->Hero->Camera->OrthoWidth;
    Observe(Mode->Hero->GetActorLocation(),DeltaSeconds,Width);
    BatchRemaining-=DeltaSeconds;
    if (BatchRemaining>0.f) return;
    BatchRemaining=BatchInterval; Snapshot.LastBatchSize=0;
    for (auto It=Actors.CreateIterator();It;++It)
        if (!It.Key().IsValid() || It.Key()->bDead || It.Key()->IsActorBeingDestroyed()) It.RemoveCurrent();
    if (!Snapshot.bSustainedTravel || (Mode->Expedition && Mode->Expedition->HasActiveEncounter())) return;
    TArray<ARogueEnemy*> Candidates;
    const FVector Origin=Mode->Hero->GetActorLocation();
    for (ARogueEnemy* Enemy:Mode->Enemies)
    {
        if (!IsValid(Enemy) || !Enemy->CanRelocateForPursuit()) continue;
        if (const auto* State=Actors.Find(Enemy)) if (Clock<State->EligibleAt) continue;
        const FVector ToEnemy=Enemy->GetActorLocation()-Origin;
        if (ToEnemy.SizeSquared2D()<FMath::Square(FMath::Max(950.f,Width*.95f)) ||
            FVector::DotProduct(ToEnemy,Snapshot.Heading)>-FMath::Max(400.f,Width*.45f)) continue;
        if (!IsOutsideView(Mode->Hero,Enemy->GetActorLocation(),VisualPadding(Enemy))) continue;
        Candidates.Add(Enemy);
    }
    Candidates.Sort([Origin](const ARogueEnemy& A,const ARogueEnemy& B)
    {
        const int32 AP=(A.Kind==5||A.Kind==ARogueEnemy::TalosKind)?2:ARogueEnemy::IsEliteKind(A.Kind)?1:0;
        const int32 BP=(B.Kind==5||B.Kind==ARogueEnemy::TalosKind)?2:ARogueEnemy::IsEliteKind(B.Kind)?1:0;
        return AP!=BP ? AP>BP : FVector::DistSquared2D(A.GetActorLocation(),Origin)>FVector::DistSquared2D(B.GetActorLocation(),Origin);
    });
    bool bMovedMajor=false;
    for (int32 Index=0;Index<FMath::Min(8,Candidates.Num()) && Snapshot.LastBatchSize<MaximumBatch;++Index)
    {
        ARogueEnemy* Enemy=Candidates[Index];
        const bool bMajor=ARogueEnemy::IsMajorBossKind(Enemy->Kind) || ARogueEnemy::IsEliteKind(Enemy->Kind);
        if (bMajor && bMovedMajor) continue;
        FVector Position;
        if (!FindPlacement(Mode,Enemy,Snapshot.LastBatchSize,Position))
        {
            Actors.FindOrAdd(Enemy).EligibleAt=Clock+1.5f; ++Snapshot.PlacementRetries; continue;
        }
        if (!Enemy->RelocateForPursuit(Position)) continue;
        Actors.FindOrAdd(Enemy).EligibleAt=Clock+ReentryCooldown;
        ++Snapshot.LastBatchSize; ++Snapshot.Reentries;
        if (Enemy->Kind==5||Enemy->Kind==ARogueEnemy::TalosKind) ++Snapshot.BossReentries;
        bMovedMajor|=bMajor;
    }
}
