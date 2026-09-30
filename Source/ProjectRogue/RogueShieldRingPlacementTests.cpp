#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemyFormations.h"
#include "RogueWorldProjection.h"
#include "RogueEnemy.h"
#include "RogueRingValidationGeometry.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueEncounterDirector.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueRingPlacementTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Mode||!Hero)return false;
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->SetActorTickEnabled(false);Hero->SetActorTickEnabled(false);Hero->Health=Hero->Stats.MaxHealth=100000.f;
        Hero->SetActorLocation(FVector::ZeroVector);Hero->Camera->SetOrthoWidth(1500.f);Mode->MaximumEnemies=360;
        for(TActorIterator<ARogueArena> It(World);It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;break;}
        if(!Arena)Arena=World->SpawnActor<ARogueArena>();Arena->SetActorTickEnabled(false);
        return true;
    }
    void Reset(int32 Seed)
    {
        const auto Enemies=Mode->Enemies;for(ARogueEnemy* E:Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();
        Mode->InvalidateEnemySeparation();Mode->RunSeed=Seed;Mode->RunTime=180.f;Hero->SetActorLocation(FVector::ZeroVector);
        Arena->SetSanctuary(false);Arena->RefreshStreaming(Hero->GetActorLocation(),true);
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
};

bool HasTwoCompleteBands(const FRogueShieldRingPath& Path,int32 Count)
{
    return Path.RingStarts.Num()==2&&Path.RingCounts.Num()==2&&Path.RingStarts[0]==0&&
        Path.RingCounts[0]>=3&&Path.RingCounts[1]>=3&&Path.RingStarts[1]==Path.RingCounts[0]&&
        Path.RingCounts[0]+Path.RingCounts[1]==Count&&Path.NominalRadii.Num()==Path.Frames.Num();
}

bool BandsAreNested(const FRogueShieldRingPath& Path,const TArray<FVector>& Positions)
{
    const auto Cross=[](FVector A,FVector B){return A.X*B.Y-A.Y*B.X;};
    // Endpoint/midpoint radial samples can miss an inner bump crossing the
    // outer rank between samples. Test every pair of actual polygon edges.
    for(int32 Inner=0;Inner<Path.RingCounts[0];++Inner)
    {
        const FVector A=Positions[Inner],AB=Positions[Path.NextSlot(Inner)]-A;
        for(int32 Offset=0;Offset<Path.RingCounts[1];++Offset)
        {
            const int32 Outer=Path.RingStarts[1]+Offset;
            const FVector C=Positions[Outer],CD=Positions[Path.NextSlot(Outer)]-C;
            const double Denominator=Cross(AB,CD);
            if(FMath::Abs(Denominator)<1.e-8)
            {
                if(FMath::Abs(Cross(C-A,AB))>1.e-8)continue;
                const double LengthSquared=AB.SizeSquared2D();if(LengthSquared<1.e-8)return false;
                const double Start=FVector::DotProduct(C-A,AB)/LengthSquared,End=FVector::DotProduct(C+CD-A,AB)/LengthSquared;
                if(FMath::Max(FMath::Min(Start,End),0.)<=FMath::Min(FMath::Max(Start,End),1.))return false;
            }
            else
            {
                const double AlongInner=Cross(C-A,CD)/Denominator,AlongOuter=Cross(C-A,AB)/Denominator;
                if(AlongInner>=0.&&AlongInner<=1.&&AlongOuter>=0.&&AlongOuter<=1.)return false;
            }
        }
    }
    for(int32 Offset=0;Offset<Path.RingCounts[1];++Offset)
    {
        const int32 Slot=Path.RingStarts[1]+Offset;
        for(float Blend:{0.f,.5f})
        {
            const FVector P=FMath::Lerp(Positions[Slot],Positions[Path.NextSlot(Slot)],Blend),Ray=P.GetSafeNormal2D();
            double InnerRadius=0.;
            for(int32 Inner=0;Inner<Path.RingCounts[0];++Inner)
            {
                const FVector A=Positions[Inner],Edge=Positions[Path.NextSlot(Inner)]-A;const double Denominator=Cross(Ray,Edge);
                if(FMath::Abs(Denominator)<.0001)continue;
                const double Distance=Cross(A,Edge)/Denominator,Along=Cross(A,Ray)/Denominator;
                if(Distance>0.&&Along>=0.&&Along<=1.)InnerRadius=FMath::Max(InnerRadius,Distance);
            }
            if(InnerRadius<=0.||P.Size2D()<=InnerRadius+.1)return false;
        }
    }
    return true;
}

bool PointInsideBand(const FRogueShieldRingPath& Path,const TArray<FVector>& Positions,FVector Point,int32 Band)
{
    bool Inside=false;
    for(int32 Offset=0;Offset<Path.RingCounts[Band];++Offset)
    {
        const int32 Slot=Path.RingStarts[Band]+Offset;const FVector A=Positions[Slot],B=Positions[Path.NextSlot(Slot)];
        if((A.Y>Point.Y)!=(B.Y>Point.Y)&&Point.X<(B.X-A.X)*(Point.Y-A.Y)/(B.Y-A.Y)+A.X)Inside=!Inside;
    }
    return Inside;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueProductionRingPlacementTest,"ProjectRogue.Encounters.ProductionTerrainRingClosureVisibleApproachAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueProductionRingPlacementTest::RunTest(const FString&)
{
    FRogueShieldRingPath CrossingFixture;CrossingFixture.RingStarts={0,4};CrossingFixture.RingCounts={4,4};
    const TArray<FVector> QuarterBump={FVector(0,80,0),FVector(-80,0,0),FVector(0,-80,0),FVector(110,50,0),
        FVector(100,100,0),FVector(-100,100,0),FVector(-100,-100,0),FVector(100,-100,0)};
    TestFalse(TEXT("An inner edge cannot cross the outer rank between its endpoint and midpoint samples"),RogueRingPlacementTests::BandsAreNested(CrossingFixture,QuarterBump));
    RogueRingPlacementTests::FWorld W;if(!TestTrue(TEXT("Isolated production terrain fixture"),W.Initialize()))return false;
    for(int32 Seed:{714,170218,131071})
    {
        W.Reset(Seed);const double Started=FPlatformTime::Seconds();double MaxAttemptMs=0.;
        int32 Count=0,Attempts=0;FVector Position=FVector::ZeroVector;
        const FVector Goals[]={FVector(3072,0,0),FVector::ZeroVector,FVector(-3072,0,0),FVector::ZeroVector,
            FVector(0,3072,0),FVector::ZeroVector,FVector(0,-3072,0),FVector::ZeroVector};
        for(FVector Goal:Goals)
        {
            if(Count>0||Attempts>=96)break;
            for(int32 Step=0;Step<768&&Count==0&&Attempts<96;++Step)
            {
                if(Step%16==0)
                {
                    ++Attempts;W.Arena->RefreshStreaming(Position,true);
                    Count=RogueRingValidation::FinishPending(W.Mode,[&]{return W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing);},INDEX_NONE,&MaxAttemptMs);
                    if(Count>0)break;
                    TestEqual(TEXT("A blocked circular approach creates neither a partial band nor a single-band fallback"),W.Mode->Enemies.Num(),0);
                }
                const FVector Aim=ARogueArena::FindGroundSteeringTarget(Position,Goal,24.f,W.Arena);
                const FVector Next=ARogueArena::ResolveMovement(Position,Position+(Aim-Position).GetSafeNormal2D()*16.f,24.f,W.Arena);
                if(Next.Equals(Position,.01f)||FVector::Dist2D(Position,Goal)<20.f)break;
                Position=Next;W.Hero->SetActorLocation(Position);W.Arena->RefreshStreaming(Position,false);
            }
        }
        AddInfo(FString::Printf(TEXT("Seed %d: production double ring %d members after %d reachable attempts in %.2f ms; worst individual planning/commit slice including actor/assets %.2f ms"),Seed,Count,Attempts,(FPlatformTime::Seconds()-Started)*1000.,MaxAttemptMs));
        if(!TestTrue(TEXT("Both complete bands actually spawn at a reachable production location within the default budget"),Count>0&&Count<=RogueEnemyFormations::RingReservationCount(1500.f)&&Count<=360))continue;
        TArray<ARogueEnemy*> Members;for(ARogueEnemy* E:W.Mode->Enemies)if(E->IsIntactShieldRingMember())Members.Add(E);
        Members.Sort([](const ARogueEnemy& A,const ARogueEnemy& B){return A.GetFormationSnapshot().Slot<B.GetFormationSnapshot().Slot;});
        TestEqual(TEXT("Every committed slot has an actor"),Members.Num(),Count);
        const auto Path=Members[0]->GetFormationSnapshot().TerrainPath;
        if(!TestTrue(TEXT("Production terrain receives one complete approach plan for two circular bands"),Path.IsValid()&&RogueRingPlacementTests::HasTwoCompleteBands(*Path,Count)))continue;
        const FVector Anchor=Members[0]->GetFormationSnapshot().Anchor;
        bool Valid=Anchor.Equals(Position+Path->AnchorOffset);float InitialMean[2]={0.f,0.f};int32 InitiallyVisible[2]={0,0};
        for(int32 I=0;I<Count;++I)
        {
            const int32 Band=Path->RingForSlot(I);Valid&=Band>=0&&Band<2;
            if(Band<0||Band>=2)continue;
            InitialMean[Band]+=FVector::Dist2D(Members[I]->GetActorLocation(),Anchor)/Path->RingCounts[Band];
            const auto F=Members[I]->GetFormationSnapshot();
            Valid&=F.Anchor.Equals(Anchor)&&F.SpawnAnchor.Equals(Anchor)&&F.TerrainPath==Path&&F.MemberCount==Count;
            InitiallyVisible[Band]+=W.Hero->IsPointInCombatView(Members[I]->GetActorLocation(),0.f)?1:0;
            Valid&=Members[I]->BlocksPlayerMovement()&&
                RogueEnemyFormations::RingFootprintOutsideView(Members[I]->GetActorLocation()-Position,1500.f);
        }
        Valid&=InitiallyVisible[0]==0&&InitiallyVisible[1]==0&&
            RogueRingPlacementTests::PointInsideBand(*Path,Path->Frames[0],Position-Anchor,0);
        for(int32 Frame=0;Frame<Path->Frames.Num();++Frame)
        {
            const auto& Positions=Path->Frames[Frame];
            if(Positions.Num()!=Count){Valid=false;continue;}
            const auto Radii=Path->NominalRadii[Frame];Valid&=Radii.X>0.f&&Radii.Y>Radii.X&&RogueRingPlacementTests::BandsAreNested(*Path,Positions);
            if(Frame>0)for(float Blend:{.25f,.5f,.75f})
            {
                TArray<FVector> Between;Between.Reserve(Count);
                for(int32 I=0;I<Count;++I)Between.Add(FMath::Lerp(Path->Frames[Frame-1][I],Positions[I],Blend));
                Valid&=RogueRingPlacementTests::BandsAreNested(*Path,Between);
            }
            for(int32 I=0;I<Count;++I)
            {
                const int32 Band=Path->RingForSlot(I),NextSlot=Path->NextSlot(I),PreviousSlot=Path->PreviousSlot(I);
                if(Band<0||Band>=2||!Positions.IsValidIndex(NextSlot)||!Positions.IsValidIndex(PreviousSlot)){Valid=false;continue;}
                const float Nominal=Band==0?float(Radii.X):float(Radii.Y);const FVector P=Positions[I];
                Valid&=Path->RingForSlot(NextSlot)==Band&&Path->RingForSlot(PreviousSlot)==Band&&
                    FMath::Abs(P.Size2D()-Nominal)<=FMath::Min(144.f,Nominal*.12f)+.1f&&
                    ARogueArena::IsPositionClear(Anchor+P,Members[I]->CollisionRadius,W.Arena)&&
                    (Frame>0||FVector::Dist2D(P,Positions[NextSlot])<=84.1f)&&RogueRingValidation::ClosedLink(W.Arena,Anchor+P,Anchor+Positions[NextSlot],Members[I]->CollisionRadius);
                if(Frame>0)Valid&=FVector::Dist2D(P,Path->Frames[Frame-1][I])<=6.01f;
                for(int32 J=I+1;J<Count;++J)Valid&=FVector::Dist2D(P,Positions[J])>=2.f*Members[I]->CollisionRadius+1.9f;
            }
        }
        TestTrue(TEXT("Both bands remain circular and concentric, individually sealed, terrain-safe, mutually separated and speed bounded at every phase"),Valid);
        bool Bounded=true;
        const float BeforePause=Members[0]->GetFormationSnapshot().Age;
        const FVector BeforePausePosition=Members[0]->GetActorLocation();
        W.Mode->Phase=ERoguePhase::Paused;Members[0]->Tick(2.f);W.Mode->Phase=ERoguePhase::Playing;
        TestTrue(TEXT("Pause preserves offscreen formation position and approach clock"),
            Members[0]->GetFormationSnapshot().Age==BeforePause&&Members[0]->GetActorLocation().Equals(BeforePausePosition));
        for(int32 Step=0;Step<600;++Step)
        {
            TArray<FVector> Before;for(auto* E:Members)Before.Add(E->GetActorLocation());
            W.Mode->RunTime+=.1f;Members[0]->Tick(.1f);
            for(int32 I=0;I<Count;++I)Bounded&=FVector::Dist2D(Before[I],Members[I]->GetActorLocation())<=1.21f;
        }
        float Mean[2]={0.f,0.f};int32 Visible[2]={0,0};
        for(int32 I=0;I<Count;++I)
        {const int32 Band=Path->RingForSlot(I);Mean[Band]+=FVector::Dist2D(Members[I]->GetActorLocation(),Anchor)/Path->RingCounts[Band];Visible[Band]+=W.Hero->IsPointInCombatView(Members[I]->GetActorLocation(),0.f)?1:0;}
        AddInfo(FString::Printf(TEXT("Seed %d: bands %d/%d, visible %d/%d, mean approach %.2f/%.2f, age %.2f."),Seed,
            Path->RingCounts[0],Path->RingCounts[1],Visible[0],Visible[1],InitialMean[0]-Mean[0],InitialMean[1]-Mean[1],Members[0]->GetFormationSnapshot().TerrainPathAge));
        TestTrue(TEXT("Both complete bands are visible from the stationary normal camera within sixty seconds"),Bounded&&Visible[0]>=3&&Visible[1]>=3);
        int32 Missing[2]={INDEX_NONE,INDEX_NONE};
        FVector Inside=FVector::ZeroVector,Outside=FVector::ZeroVector;
        // The two ranks may be closer than a full player crossing's length.
        // Prove the actual paired breach rather than requiring an artificial
        // empty corridor between two still-intact, closely spaced ranks.
        for(int32 Heading=0;Heading<720&&Missing[0]==INDEX_NONE;++Heading)
        {
            const FVector Direction=FVector::ForwardVector.RotateAngleAxis(Heading*.5f,FVector::UpVector);
            int32 Slots[2]={INDEX_NONE,INDEX_NONE},Counts[2]={0,0};float Near=MAX_flt,Far=0.f;
            for(int32 Slot=0;Slot<Count;++Slot)if(Members[Slot]->BlocksPlayerMovement())
            {
                const FVector Relative=Members[Slot]->GetActorLocation()-Anchor;const float Along=FVector::DotProduct(Relative,Direction);
                if(Along<=0.f||(Relative-Direction*Along).Size2D()>Members[Slot]->CollisionRadius+24.1f)continue;
                const int32 Band=Path->RingForSlot(Slot);++Counts[Band];Slots[Band]=Slot;Near=FMath::Min(Near,Along);Far=FMath::Max(Far,Along);
            }
            if(Counts[0]!=1||Counts[1]!=1||Slots[0]==0||Slots[1]==0)continue; // Keep the shared-motion driver.
            const FVector A=Anchor+Direction*(Near-100.f),B=Anchor+Direction*(Far+100.f);
            if(!ARogueArena::IsPositionClear(A,24.f,W.Mode)||!ARogueArena::ResolveMovement(A,B,24.f,W.Mode).Equals(B,.01f))continue;
            bool Clear=true;
            for(int32 Other=0;Other<Count&&Clear;++Other)if(Other!=Slots[0]&&Other!=Slots[1]&&Members[Other]->BlocksPlayerMovement())
                Clear=RogueEnemyFormations::StopBeforeCircle(A,B,Members[Other]->GetActorLocation(),Members[Other]->CollisionRadius+25.f).Equals(B,.01f);
            if(Clear){Missing[0]=Slots[0];Missing[1]=Slots[1];Inside=A;Outside=B;}
        }
        if(!TestTrue(*FString::Printf(TEXT("Seed%d has a terrain-clear escape sweep crossing exactly one shield in each rank"),Seed),Missing[0]!=INDEX_NONE&&Missing[1]!=INDEX_NONE))continue;
        TestFalse(TEXT("The intact two-rank wall blocks the full player-body escape sweep"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Inside,Outside,24.f,false).Equals(Outside,.01f));
        auto* InnerBroken=Members[Missing[0]];InnerBroken->TakeHit(InnerBroken->Shield+1.f,false);
        TestTrue(TEXT("The real inner shield breaks without killing its owner"),!InnerBroken->BlocksPlayerMovement()&&!InnerBroken->bDead);
        TestFalse(TEXT("Breaking only the inner shield leaves the outer rank blocking that same escape"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Inside,Outside,24.f,false).Equals(Outside,.01f));
        auto* OuterBroken=Members[Missing[1]];OuterBroken->TakeHit(OuterBroken->Shield+1.f,false);
        TestTrue(TEXT("The real outer shield also breaks without killing its owner"),!OuterBroken->BlocksPlayerMovement()&&!OuterBroken->bDead);
        TestTrue(TEXT("Breaking both actual shields opens the same full player-body escape sweep"),RogueEnemyFormations::ResolvePlayerShieldMovement(W.Mode,Inside,Outside,24.f,false).Equals(Outside,.01f));
        for(int32 Step=0;Step<10;++Step){W.Mode->RunTime+=.1f;Members[0]->Tick(.1f);}
        int32 Remaining[2]={0,0};bool Stable=true;
        for(auto* E:Members)if(E->IsIntactShieldRingMember())
        {const auto F=E->GetFormationSnapshot();++Remaining[Path->RingForSlot(F.Slot)];Stable&=F.Slot!=Missing[0]&&F.Slot!=Missing[1]&&F.TerrainPath==Path&&F.Anchor.Equals(Anchor);}
        TestTrue(TEXT("Breaking both layers leaves one permanent original-slot gap per band without refill"),Stable&&Remaining[0]==Path->RingCounts[0]-1&&Remaining[1]==Path->RingCounts[1]-1);
        // Exercise the arena's real origin-rebase path, including its terrain
        // ledger, rather than translating only enemy actors in a fake world.
        const FVector Before=Members[0]->GetActorLocation();const FVector RelativeFrame=Path->Frames[0][0];const int32 Rebases=W.Arena->RebaseCount;
        W.Hero->SetActorLocation(FVector(26000,0,0));W.Arena->RebaseIfNeeded();
        const auto Rebased=Members[0]->GetFormationSnapshot();const FVector Shift=Rebased.Anchor-Anchor;
        TestTrue(TEXT("Natural arena rebasing translates both bands and ground exactly once, preserving the immutable relative plan"),W.Arena->RebaseCount==Rebases+1&&
            !Shift.IsNearlyZero()&&Rebased.TerrainPath==Path&&Path->Frames[0][0].Equals(RelativeFrame)&&Members[0]->GetActorLocation().Equals(Before+Shift));
        bool RebasedClear=true;for(auto* E:Members)if(E->IsIntactShieldRingMember())RebasedClear&=E->GetFormationSnapshot().Anchor.Equals(Anchor+Shift)&&ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,W.Arena);
        TestTrue(TEXT("Both rebased bands remain concentric and on their original clear terrain"),RebasedClear);
        const int32 Kills=W.Mode->Kills;W.Mode->RunTime+=.1f;Members[0]->Tick(.1f);
        bool Released=true;for(auto* E:Members)Released&=!E->HasActiveFormation()&&!E->bDead;
        TestTrue(TEXT("After both earned breaches and a distant escape, survivors leave the formation without new kills"),Released&&W.Mode->Kills==Kills);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRingViewportPlacementTest,"ProjectRogue.Encounters.TerrainRingSupportedZoomAndAspectFootprints",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRingViewportPlacementTest::RunTest(const FString&)
{
    RogueRingPlacementTests::FWorld W;if(!W.Initialize())return false;
    // These are the actual min/max saved camera preferences after presentation
    // scaling, at standard desktop aspect ratios. Deferral alone is not success.
    for(int32 Seed:{714,170218})for(float Width:{1107.f,1500.f,2185.f})for(float Aspect:{4.f/3.f,16.f/10.f,16.f/9.f,21.f/9.f})
    {
        W.Reset(Seed);W.Hero->Camera->SetOrthoWidth(Width);FVector Position=FVector::ZeroVector;
        TSharedPtr<const FRogueShieldRingPath> Plan;int32 Attempts=0;const double Started=FPlatformTime::Seconds();double MaxAttemptMs=0.;float ExplorationDistance=0.f;
        const FVector Goals[]={FVector(3072,0,0),FVector::ZeroVector,FVector(-3072,0,0),FVector::ZeroVector,
            FVector(0,3072,0),FVector::ZeroVector,FVector(0,-3072,0),FVector::ZeroVector};
        for(FVector Goal:Goals)
        {
            if(Plan.IsValid()||Attempts>=96)break;
            for(int32 Step=0;Step<768&&!Plan.IsValid()&&Attempts<96;++Step)
            {
                if(Step%16==0)
                {
                    ++Attempts;W.Arena->RefreshStreaming(Position,true);
                    Plan=RogueRingValidation::FinishPending(W.Mode,[&]{return RogueEnemyFormations::PlanTerrainRing(W.Mode,Position,Width,30.f,Aspect);},INDEX_NONE,&MaxAttemptMs);
                    if(Plan.IsValid())break;
                }
                const FVector Aim=ARogueArena::FindGroundSteeringTarget(Position,Goal,24.f,W.Arena);
                const FVector Next=ARogueArena::ResolveMovement(Position,Position+(Aim-Position).GetSafeNormal2D()*16.f,24.f,W.Arena);
                if(Next.Equals(Position,.01f)||FVector::Dist2D(Position,Goal)<20.f)break;
                ExplorationDistance+=FVector::Dist2D(Position,Next);Position=Next;
                W.Hero->SetActorLocation(Position);W.Arena->RefreshStreaming(Position,false);
            }
        }
        AddInfo(FString::Printf(TEXT("Seed %d view %.0f / %.3f: %s after %d bounded reachable positions and %.1f units walked (%.1f ms cumulative; worst individual planner slice %.2f ms)"),Seed,Width,Aspect,
            Plan.IsValid()?TEXT("complete approaching ring"):TEXT("NO RING"),Attempts,ExplorationDistance,(FPlatformTime::Seconds()-Started)*1000.,MaxAttemptMs));
        if(!TestTrue(TEXT("Every supported min/max desktop view delivers both approaching bands on production terrain"),Plan.IsValid()&&!Plan->Frames.IsEmpty()))continue;
        bool Valid=RogueRingPlacementTests::HasTwoCompleteBands(*Plan,Plan->Frames[0].Num())&&Plan->Frames[0].Num()<=RogueEnemyFormations::RingReservationCount(Width,30.f,Aspect)&&Plan->Frames[0].Num()<=360;
        for(int32 Slot=0;Slot<Plan->Frames[0].Num();++Slot)
        {
            const FVector P=Plan->Frames[0][Slot]+Plan->AnchorOffset;
            Valid&=ARogueArena::IsPositionClear(Position+P,30.f,W.Arena)&&
                RogueEnemyFormations::RingFootprintOutsideView(P,Width,Aspect);
        }
        Valid&=RogueRingPlacementTests::PointInsideBand(*Plan,Plan->Frames[0],-Plan->AnchorOffset,0);
        if(Valid&&Plan->SecondsPerFrame>0.f)
        {
            const int32 ApproachFrame=FMath::Min(Plan->Frames.Num()-1,FMath::FloorToInt(60.f/Plan->SecondsPerFrame));
            int32 EndVisible[2]={0,0};
            for(int32 Slot=0;Slot<Plan->Frames[0].Num();++Slot)
            {
                const int32 Band=Plan->RingForSlot(Slot),Next=Plan->NextSlot(Slot);
                if(Band<0||Band>=2||!Plan->Frames[0].IsValidIndex(Next)){Valid=false;continue;}
                const FVector2D Screen=RogueWorldProjection::ScreenDirection(Plan->Frames[ApproachFrame][Slot]+Plan->AnchorOffset);const float HalfHeight=Width*.5f/Aspect;
                EndVisible[Band]+=FMath::Abs(Screen.X)<=Width*.5f&&Screen.Y>=-HalfHeight+35.f&&Screen.Y<=HalfHeight-15.f?1:0;
                Valid&=Plan->RingForSlot(Next)==Band&&FVector::Dist2D(Plan->Frames[0][Slot],Plan->Frames[0][Next])<=84.1f&&RogueRingValidation::ClosedLink(W.Arena,Position+Plan->AnchorOffset+Plan->Frames[0][Slot],Position+Plan->AnchorOffset+Plan->Frames[0][Next],30.f);
                for(int32 Frame:{0,ApproachFrame})
                {
                    const auto Radii=Plan->NominalRadii[Frame];const float Radius=Band==0?float(Radii.X):float(Radii.Y);
                    Valid&=Radii.X>0.f&&Radii.Y>Radii.X&&FMath::Abs(Plan->Frames[Frame][Slot].Size2D()-Radius)<=FMath::Min(144.f,Radius*.12f)+.1f;
                }
            }
            Valid&=EndVisible[0]>=3&&EndVisible[1]>=3&&RogueRingPlacementTests::BandsAreNested(*Plan,Plan->Frames[0])&&RogueRingPlacementTests::BandsAreNested(*Plan,Plan->Frames[ApproachFrame]);
        }
        else Valid=false;
        TestTrue(TEXT("Both supported-view bands start fully offscreen, retain circular closure and move into stationary view"),Valid);
    }
    W.Reset(170218);
    const auto Unsupported=RogueEnemyFormations::PlanTerrainRing(W.Mode,FVector::ZeroVector,50000.f,30.f,.3f);
    TestFalse(TEXT("A genuinely unsupported giant viewport safely defers without unbounded allocation"),Unsupported.IsValid());
    return true;
}
#endif
