#include "RogueUndertowRingVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueRingValidationGeometry.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueVFX.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
#include "RogueValidationHelpers.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace RogueUndertowRingReview
{
const TCHAR* Names[]={TEXT("01-Undertow-Early"),TEXT("02-Undertow-Expanding"),TEXT("03-Undertow-Late"),
    TEXT("04-Scheduled-Double-Ring-Arrival"),TEXT("05-Double-Ring-Visible-Approach"),
    TEXT("06-Double-Ring-Approach-Overview"),TEXT("07-Two-Broken-Shields-Escape")};

// Inspect the real rendered component bounds independently of the planner's
// conservative footprint helper. Neither a body nor its separate shield canvas
// may intersect the actual gameplay viewport at commitment.
bool SpriteOutsideView(const URogueSpriteComponent* Sprite,FVector Hero,float Width,float Aspect)
{
    if(!Sprite||!Sprite->IsVisible())return false;
    FVector LocalMin,LocalMax;Sprite->GetLocalBounds(LocalMin,LocalMax);
    const FTransform Transform=Sprite->GetComponentTransform();
    FVector2D Low(BIG_NUMBER,BIG_NUMBER),High(-BIG_NUMBER,-BIG_NUMBER);
    for(int32 Corner=0;Corner<8;++Corner)
    {
        const FVector Local((Corner&1)?LocalMax.X:LocalMin.X,(Corner&2)?LocalMax.Y:LocalMin.Y,(Corner&4)?LocalMax.Z:LocalMin.Z);
        const FVector2D Screen=RogueWorldProjection::ScreenDirection(Transform.TransformPosition(Local)-Hero);
        Low.X=FMath::Min(Low.X,Screen.X);Low.Y=FMath::Min(Low.Y,Screen.Y);
        High.X=FMath::Max(High.X,Screen.X);High.Y=FMath::Max(High.Y,Screen.Y);
    }
    return Low.X>Width*.5f||High.X<-Width*.5f||Low.Y>Width*.5f/Aspect||High.Y<-Width*.5f/Aspect;
}

bool HasRingArrivalIndicator(UWorld* World,const TArray<TWeakObjectPtr<ARogueEnemy>>& Members)
{
    for(TActorIterator<ARogueWarningSigil> It(World);It;++It)
        if(!It->IsActorBeingDestroyed()&&((It->GetShape()==ERogueWarningShape::Ring&&!It->GetCaster())||
            (It->GetCaster()&&Members.Contains(It->GetCaster()))))return true;
    return false;
}
}
bool URogueUndertowRingVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueUndertowRingVisualAudit"));}
void URogueUndertowRingVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("UNDERTOW RING %s"),*Checks.Last());}
void URogueUndertowRingVisualAudit::Freeze()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->PlayerCameraManager->UpdateCamera(0);
}
void URogueUndertowRingVisualAudit::SimulateRing(ARogueGameMode* G,float Seconds,bool MovePlayer)
{
    for(int32 Step=0;Step<FMath::CeilToInt(Seconds/.05f);++Step)
    {
        const float Dt=FMath::Min(.05f,Seconds-Step*.05f);G->RunTime+=Dt;
        if(MovePlayer)
        {
            // Ordinary short walks across the enclosure's interior. The route
            // never reads the ring plan or searches for a favorable spawn point.
            const FVector Before=G->Hero->GetActorLocation();
            const FVector Goal=ReviewStart+RogueWorldProjection::Right().GetSafeNormal2D()*(int32(Step*.05f/4.f)%2? -140.f:140.f);
            const FVector Aim=ARogueArena::FindGroundSteeringTarget(Before,Goal,24.f,G);
            const FVector Direction=(Aim-Before).GetSafeNormal2D();
            G->Hero->SetMoveInput(FVector2D(Direction.X,Direction.Y));G->Hero->Tick(Dt);
            WalkedDistance+=FVector::Dist2D(Before,G->Hero->GetActorLocation());
        }
        // Earlier champion escorts must keep pursuing too. Freezing a solid
        // escort turns it into an artificial permanent obstacle for the ring.
        const auto Enemies=G->Enemies;
        for(ARogueEnemy* E:Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())E->Tick(Dt);
        for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    }
    if(MovePlayer)G->Hero->SetMoveInput(FVector2D::ZeroVector);
}
void URogueUndertowRingVisualAudit::Prepare(ARogueGameMode* G)
{
    auto* H=G->Hero.Get();auto* D=G->Divinity.Get();
    const FVector Right=RogueWorldProjection::Right().GetSafeNormal2D();
    if(Scene==0)
    {
        G->Phase=ERoguePhase::Preparation;G->StartRun();Origin=H->GetActorLocation();G->Level=20;
        H->Health=H->Stats.MaxHealth=100000;H->SetMoveInput(FVector2D::ZeroVector);
        H->Camera->SetOrthoWidth(1500);H->Camera->SetRelativeRotation(RogueWorldProjection::CameraRotation());
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Origin,true);
        for(int32 Rank=0;Rank<3;++Rank)Check(RogueValidation::GrantDiagnosticPowerRank(G,TEXT("Undertow")),TEXT("Real eligible Undertow rank granted to disposable fixture"));
        TArray<ARogueEnemy*> Targets;TArray<float> Before;
        for(int32 Lane=0;Lane<8;++Lane)
        {
            const FVector Direction=Right.RotateAngleAxis(Lane*45.f,FVector::UpVector),At=Origin+Direction*220;
            if(!ARogueArena::IsPositionClear(At,28,G)||!ARogueArena::ResolveMovement(At,At+Direction*100,28,G).Equals(At+Direction*100,1))continue;
            if(auto* E=G->SpawnEnemy(0,&At))
            {E->Health=E->MaxHealth=10000;Targets.Add(E);Before.Add(FVector::Dist2D(Origin,E->GetActorLocation()));}
        }
        Check(Targets.Num()>=2,TEXT("Outward pulse uses naturally clear target lanes on real terrain"));
        D->Tick(.01f);
        for(int32 I=0;I<Targets.Num();++I)
            Check(FVector::Dist2D(Origin,Targets[I]->GetActorLocation())>Before[I]+1&&Targets[I]->Health<10000&&Targets[I]->GetSlowRemaining()>0,
                TEXT("Real cast damages, slows and pushes away from the player"));
        ARogueVFXSystem::Get(G)->Tick(.04f);
    }
    else if(Scene==1||Scene==2)ARogueVFXSystem::Get(G)->Tick(.14f);
    else if(Scene==3)
    {
        G->Phase=ERoguePhase::Preparation;G->StartRun();Origin=H->GetActorLocation();H->Health=H->Stats.MaxHealth=100000;
        H->SetMoveInput(FVector2D::ZeroVector);H->Camera->SetOrthoWidth(1500);
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Origin,true);
        // Advance the real encounter director and defeat its actual first scroll champion.
        // Ring creation itself is never invoked directly by this fixture.
        for(int32 Second=90;Second<=110&&G->PowerScrolls->GetDefeatedEncounterCount()==0;++Second)
        {
            G->RunTime=Second;G->TickEncounterDirector(1);
            if(auto* E=G->GetPowerEncounterEnemy(0))E->TakeHit(1000000,false,0,false,TEXT("Weapon.Staff"));
        }
        Check(G->PowerScrolls->GetDefeatedEncounterCount()==1,TEXT("First scheduled champion defeated through real combat before the ring"));
        const FVector StationaryPosition=H->GetActorLocation();ReviewStart=StationaryPosition;
        constexpr float ReviewFrameSeconds=1.f/60.f;
        for(int32 Frame=0;Frame<=46*60&&Ring.IsEmpty();++Frame)
        {
            G->RunTime=179.f+Frame*ReviewFrameSeconds;G->TickEncounterDirector(ReviewFrameSeconds);
            for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())Ring.Add(E);
            // Earlier actors pursue on the same real frame cadence as the
            // resumable director. No special synchronous planning path exists.
            if(Ring.IsEmpty())
            {
                const auto Enemies=G->Enemies;
                for(ARogueEnemy* E:Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())E->Tick(ReviewFrameSeconds);
            }
        }
        Check(!Ring.IsEmpty()&&H->GetActorLocation().Equals(StationaryPosition,.1f),TEXT("Normal encounter scheduler delivers both rings to a stationary player by 3:45"));
        if(!Ring.IsEmpty())
        {
            const auto F=Ring[0]->GetFormationSnapshot();Origin=F.Anchor;bool Complete=Ring.Num()==F.MemberCount,Outside=true,RenderedOutside=true,Opaque=true,Clear=true;
            for(const auto& Weak:Ring)if(auto* E=Weak.Get())
            {
                InitialRingDistances.Add(FVector::Dist2D(Origin,E->GetActorLocation()));
                Complete&=E->GetFormationSnapshot().GroupId==F.GroupId;
                Outside&=RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-H->GetActorLocation(),1500,RogueEnemyFormations::ViewAspect(this));
                Clear&=ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,E);
                RenderedOutside&=RogueUndertowRingReview::SpriteOutsideView(E->Sprite,H->GetActorLocation(),1500,RogueEnemyFormations::ViewAspect(this))&&
                    RogueUndertowRingReview::SpriteOutsideView(E->ShieldSprite,H->GetActorLocation(),1500,RogueEnemyFormations::ViewAspect(this));
                Opaque&=E->BlocksPlayerMovement()&&E->Sprite->SpriteTint.A>=.99f&&E->ShieldSprite->SpriteTint.A>=.99f;
            }
            const auto Path=F.TerrainPath;
            Check(Complete&&Clear&&Outside,TEXT("Scheduled arrival commits both complete ranks on safe ground wholly outside the gameplay view"));
            Check(RenderedOutside,TEXT("Actual body and shield render bounds are completely outside the viewport at spawn"));
            Check(Opaque,TEXT("Every offscreen shield begins opaque and physical, with no materialization phase"));
            Check(!RogueUndertowRingReview::HasRingArrivalIndicator(GetWorld(),Ring),TEXT("Scheduled rings create no ground decals or arrival indicators"));
            const bool Two=Path.IsValid()&&Path->RingCounts.Num()==2&&Path->RingStarts.Num()==2&&
                Path->RingCounts[0]+Path->RingCounts[1]==Ring.Num();
            Check(Two,TEXT("One encounter contains exactly two complete concentric circular ranks"));
            bool Circular=Two;
            if(Two)for(int32 Band=0;Band<2;++Band)
            {
                const float Nominal=Band==0?Path->NominalRadii[0].X:Path->NominalRadii[0].Y;
                for(int32 Slot=Path->RingStarts[Band];Slot<Path->RingStarts[Band]+Path->RingCounts[Band];++Slot)
                    Circular&=FMath::Abs(Path->Frames[0][Slot].Size2D()-Nominal)<=FMath::Min(144.f,Nominal*.12f)+.1f;
            }
            Check(Circular,TEXT("Both ranks follow circular radii, with only bounded local terrain adjustments"));
            bool ShoulderToShoulder=Two,NoBodyOverlap=Two;
            if(Two)for(int32 Slot=0;Slot<Path->Frames[0].Num();++Slot)
            {
                ShoulderToShoulder&=FVector::Dist2D(Path->Frames[0][Slot],Path->Frames[0][Path->NextSlot(Slot)])<=84.1f&&RogueRingValidation::ClosedLink(G,F.Anchor+Path->Frames[0][Slot],F.Anchor+Path->Frames[0][Path->NextSlot(Slot)],30.f);
                for(int32 Other=Slot+1;Other<Path->Frames[0].Num();++Other)
                    NoBodyOverlap&=FVector::Dist2D(Path->Frames[0][Slot],Path->Frames[0][Other])>=61.9f;
            }
            Check(ShoulderToShoulder&&NoBodyOverlap,TEXT("Both ranks start shoulder to shoulder without overlapping bodies or passable openings"));
        }
        // At actual gameplay zoom the committed offscreen ranks must not appear yet.
        H->Camera->SetOrthoWidth(1500);
    }
    else if(Scene==4)
    {
        H->Camera->SetOrthoWidth(1500);SimulateRing(G,60,bMovingReview);
        Check(bMovingReview?WalkedDistance>100.f:H->GetActorLocation().Equals(ReviewStart,.1f),
            bMovingReview?TEXT("Moving-player review uses ordinary grounded walks while the rings approach"):TEXT("Stationary-player review never moves the hero to find the approaching ranks"));
        int32 Visible[2]={0,0};float Approach=0;
        for(int32 Index=0;Index<Ring.Num();++Index)if(auto* E=Ring[Index].Get())
        {
            const auto F=E->GetFormationSnapshot();const int32 Band=F.TerrainPath.IsValid()?F.TerrainPath->RingForSlot(F.Slot):INDEX_NONE;
            if(Band>=0&&Band<2)Visible[Band]+=H->IsPointInCombatView(E->GetActorLocation(),0)?1:0;
            Approach+=InitialRingDistances[Index]-FVector::Dist2D(Origin,E->GetActorLocation());
        }
        const auto Path=Ring.IsEmpty()?TSharedPtr<const FRogueShieldRingPath>():Ring[0]->GetFormationSnapshot().TerrainPath;
        const float PathAge=Ring.IsEmpty()?0.f:Ring[0]->GetFormationSnapshot().TerrainPathAge;
        const float Duration=Path.IsValid()?FMath::Max(0,Path->Frames.Num()-1)*Path->SecondsPerFrame:0.f;
        FString Blocker=TEXT("none");
        if(Path.IsValid()&&!Path->Frames.IsEmpty()&&Path->SecondsPerFrame>0.f)
        {
            const float NextFrame=FMath::Clamp((PathAge+.05f)/Path->SecondsPerFrame,0.f,float(Path->Frames.Num()-1));
            const int32 A=FMath::FloorToInt(NextFrame),B=FMath::Min(A+1,Path->Frames.Num()-1);
            for(const auto& Weak:Ring)if(auto* E=Weak.Get())
            {
                const auto F=E->GetFormationSnapshot();
                const FVector Target=F.Anchor+FMath::Lerp(Path->Frames[A][F.Slot],Path->Frames[B][F.Slot],NextFrame-A);
                for(const ARogueEnemy* Other:G->Enemies)if(IsValid(Other)&&Other->BlocksPlayerMovement()&&
                    !(Other->IsIntactShieldRingMember()&&Other->GetFormationSnapshot().GroupId==F.GroupId)&&
                    !RogueEnemyFormations::StopBeforeCircle(E->GetActorLocation(),Target,Other->GetActorLocation(),E->CollisionRadius+Other->CollisionRadius+2.f).Equals(Target,.01f))
                {
                    Blocker=FString::Printf(TEXT("ring_slot=%d other=%s kind=%d group=%d distance=%.2f"),
                        F.Slot,*Other->GetName(),Other->Kind,Other->GetFormationSnapshot().GroupId,FVector::Dist2D(E->GetActorLocation(),Other->GetActorLocation()));break;
                }
                if(Blocker!=TEXT("none"))break;
            }
        }
        Diagnostics.Add(FString::Printf(TEXT("approach path_age=%.3f terminal_age=%.3f mean_distance=%.3f visible=%d/%d next_solid_blocker={%s}"),
            PathAge,Duration,Approach/FMath::Max(1,Ring.Num()),Visible[0],Visible[1],*Blocker));
        UE_LOG(LogTemp,Display,TEXT("UNDERTOW RING %s"),*Diagnostics.Last());
        Check(!Ring.IsEmpty()&&Path.IsValid()&&Approach/FMath::Max(1,Ring.Num())>60,TEXT("Offscreen rings advance naturally instead of remaining parked beyond the view"));
        Check(!RogueUndertowRingReview::HasRingArrivalIndicator(GetWorld(),Ring),TEXT("Approaching ranks still have no ring ground indicators"));
        bool Active=true;for(const auto& Weak:Ring)if(auto* E=Weak.Get())Active&=E->BlocksPlayerMovement();
        Check(Active&&Visible[0]>0&&Visible[1]>0,TEXT("Both circular ranks become visible and blocking through their approach at normal zoom"));
    }
    else if(Scene==5)
    {
        float Radius=500.f;for(const auto& Weak:Ring)if(auto* E=Weak.Get())Radius=FMath::Max(Radius,float(FVector::Dist2D(Origin,E->GetActorLocation())));
        H->Camera->SetOrthoWidth(FMath::Max(1500.f,Radius*3.2f));
        H->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation()+Origin-H->GetActorLocation());
    }
    else if(Scene==6&&!Ring.IsEmpty())
    {
        H->Camera->SetOrthoWidth(1500);
        H->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
        ARogueEnemy* Inner=nullptr;ARogueEnemy* Outer=nullptr;
        FVector Inside=FVector::ZeroVector,Outside=FVector::ZeroVector;
        int32 RejectedShieldLanes=0;
        // Search a real radial escape lane crossing one shield in each rank.
        // The fixture may position the player inside that lane, but must walk out.
        for(int32 Heading=0;Heading<360&&!Inner;++Heading)
        {
            const FVector Direction=Right.RotateAngleAxis(float(Heading),FVector::UpVector);
            ARogueEnemy* Blockers[2]={nullptr,nullptr};int32 Counts[2]={0,0};
            float Near=MAX_flt,Far=0;
            for(const auto& Weak:Ring)if(auto* E=Weak.Get())if(E->IsIntactShieldRingMember())
            {
                const FVector Relative=E->GetActorLocation()-Origin;
                const float Along=FVector::DotProduct(Relative,Direction);
                if(Along<=0||(Relative-Direction*Along).Size2D()>E->CollisionRadius+24.f)continue;
                const auto F=E->GetFormationSnapshot();const int32 Band=F.TerrainPath.IsValid()?F.TerrainPath->RingForSlot(F.Slot):INDEX_NONE;
                if(Band<0||Band>1)continue;
                ++Counts[Band];Blockers[Band]=E;Near=FMath::Min(Near,Along);Far=FMath::Max(Far,Along);
            }
            if(Counts[0]!=1||Counts[1]!=1)continue;
            const FVector A=Origin+Direction*(Near-100),B=Origin+Direction*(Far+140);
            if(!ARogueArena::IsPositionClear(A,24,G)||!ARogueArena::ResolveMovement(A,B,24,G).Equals(B,1))continue;
            // The radial center test above only identifies the two shields to
            // break. Certify the finite player sweep against every other living
            // large shield, including its production contact skin and shields
            // from other formations. Leave one additional unit of fixture
            // clearance so an almost-tangent neighbor is not called an opening.
            bool OtherShieldsClear=true;
            for(const ARogueEnemy* E:G->Enemies)if(IsValid(E)&&E->BlocksPlayerMovement()&&E!=Blockers[0]&&E!=Blockers[1])
                if(!RogueEnemyFormations::StopBeforeCircle(A,B,E->GetActorLocation(),E->CollisionRadius+25.f).Equals(B,.01f))
                {
                    if(RejectedShieldLanes++==0)
                    {
                        const FVector Segment=B-A;const float Along=FMath::Clamp(float(FVector::DotProduct(E->GetActorLocation()-A,Segment)/Segment.SizeSquared2D()),0.f,1.f);
                        const float Clearance=FVector::Dist2D(E->GetActorLocation(),A+Segment*Along)-E->CollisionRadius-24.1f;
                        UE_LOG(LogTemp,Display,TEXT("UNDERTOW RING breach rejected approximate lane heading=%d blocker=%s group=%d slot=%d signed_player_clearance=%.4f"),
                            Heading,*E->GetName(),E->GetFormationSnapshot().GroupId,E->GetFormationSnapshot().Slot,Clearance);
                    }
                    OtherShieldsClear=false;break;
                }
            if(!OtherShieldsClear)continue;
            Inner=Blockers[0];Outer=Blockers[1];Inside=A;Outside=B;
        }
        Check(Inner&&Outer,TEXT("Two-rank breach review uses a terrain-clear escape route"));
        if(!Inner||!Outer){Freeze();return;}
        Check(!RogueEnemyFormations::ResolvePlayerShieldMovement(G,Inside,Outside,24,false).Equals(Outside,1),TEXT("Intact circular ranks block the player sweep"));
        Inner->TakeHit(Inner->Shield+1,false);
        Check(!Inner->BlocksPlayerMovement()&&!Inner->bDead,TEXT("Actual combat breaks the inner shield while its owner survives"));
        Check(Outer->BlocksPlayerMovement()&&!RogueEnemyFormations::ResolvePlayerShieldMovement(G,Inside,Outside,24,false).Equals(Outside,1),TEXT("Breaking only the inner rank leaves the outer shield blocking escape"));
        Outer->TakeHit(Outer->Shield+1,false);
        Check(!Outer->BlocksPlayerMovement()&&!Outer->bDead,TEXT("Actual combat also breaks the outer shield while its owner survives"));
        const FVector Escaped=RogueEnemyFormations::ResolvePlayerShieldMovement(G,Inside,Outside,24,false);
        if(!Escaped.Equals(Outside,1))for(const ARogueEnemy* E:G->Enemies)if(IsValid(E)&&E->BlocksPlayerMovement()&&
            !RogueEnemyFormations::StopBeforeCircle(Inside,Outside,E->GetActorLocation(),E->CollisionRadius+24.f).Equals(Outside,.01f))
            UE_LOG(LogTemp,Warning,TEXT("UNDERTOW RING breach remains blocked by %s group=%d slot=%d at=(%.2f,%.2f) radius=%.2f"),
                *E->GetName(),E->GetFormationSnapshot().GroupId,E->GetFormationSnapshot().Slot,E->GetActorLocation().X,E->GetActorLocation().Y,E->CollisionRadius);
        Check(Escaped.Equals(Outside,1),TEXT("Breaking both ranks opens the same sweep for escape"));
        SimulateRing(G,.6f);
        // Show the opening at gameplay scale and exercise real player movement,
        // rather than leaving the final capture centered far from the breach.
        H->SetActorLocation(Inside);H->SetManualAim(true,Outside+(Outside-Inside).GetSafeNormal2D()*500.f);
        for(int32 Step=0;Step<180&&FVector::Dist2D(H->GetActorLocation(),Outside)>8.f;++Step)
        {
            const FVector Direction=(Outside-H->GetActorLocation()).GetSafeNormal2D();
            H->SetMoveInput(FVector2D(Direction.X,Direction.Y));H->Tick(1.f/60.f);SimulateRing(G,1.f/60.f);
        }
        H->SetMoveInput(FVector2D::ZeroVector);
        Check(FVector::Dist2D(H->GetActorLocation(),Outside)<=8.f,TEXT("The real player walks through the earned opening onto clear ground"));
    }
    G->AnnouncementRemaining=0;Freeze();
}
void URogueUndertowRingVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Rendered capture saved: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetBoolField(TEXT("movingPlayer"),bMovingReview);R->SetNumberField(TEXT("ordinaryWalkDistance"),WalkedDistance);
    R->SetNumberField(TEXT("aspectRatio"),RogueEnemyFormations::ViewAspect(this));
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),Values);
    Values.Reset();for(const auto& D:Diagnostics)Values.Add(MakeShared<FJsonValueString>(D));R->SetArrayField(TEXT("diagnostics"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueUndertowRingVisualAudit::Tick(float)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;bMovingReview=FParse::Param(FCommandLine::Get(),TEXT("RogueRingReviewMoving"));FString Label;FParse::Value(FCommandLine::Get(),TEXT("RogueUndertowRingLabel="),Label);
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/UndertowRing")/FPaths::MakeValidFileName(Label));
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>120){Check(false,TEXT("Bounded visual review completes"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!G||!G->Hero||!G->Divinity||!G->Progression||!G->PowerScrolls||Now-Started<4)return;
    if(Scene>=UE_ARRAY_COUNT(RogueUndertowRingReview::Names)){Finish();return;}
    if(!bPrepared)
    {
        Check(!G->Progression->IsPersistentProfile(),TEXT("Review uses a disposable profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        Prepare(G);bPrepared=true;bShot=false;PreparedAt=FPlatformTime::Seconds();return;
    }
    if(!bShot&&Now-PreparedAt>.5)
    {const FString Name=FString(RogueUndertowRingReview::Names[Scene])+TEXT(".png");Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;}
    if(bShot&&Now-PreparedAt>1){++Scene;bPrepared=false;}
}
