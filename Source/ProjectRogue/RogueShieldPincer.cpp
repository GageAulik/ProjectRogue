#include "RogueEnemyFormations.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueWorldProjection.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"

namespace RoguePincer
{
constexpr int32 Ranks=4,States=13;
constexpr float RankSpacing=112.f,StateStep=16.f,SideDrift=168.f,Speed=38.f;

int32 Columns(float Width,float Body,float Aspect)
{
    if(!FMath::IsFinite(Width)||Width<100.f||Width>2400.f||!FMath::IsFinite(Aspect)||Aspect<.5f||Aspect>4.f||
        !FMath::IsFinite(Body)||Body<1.f||Body>80.f)return 0;
    return FMath::CeilToInt((Width+160.f)/RogueEnemyFormations::RingShoulderSpacing(Body))+1;
}

struct FGround
{
    ARogueGameMode* Mode;
    ARogueArena* Arena=nullptr;
    TSet<FIntPoint> Loaded;
    explicit FGround(ARogueGameMode* InMode):Mode(InMode)
    {
        for(TActorIterator<ARogueArena> It(Mode->GetWorld());It;++It){Arena=*It;break;}
        if(Arena){TArray<FIntPoint> Keys;Arena->GetActiveChunkKeys(Keys);for(FIntPoint K:Keys)Loaded.Add(K);}
    }
    bool LoadedAt(FVector P) const
    {
        if(!Arena||Arena->bSanctuary)return true;
        for(float X:{-96.f,96.f})for(float Y:{-96.f,96.f})
            if(!Loaded.Contains(Arena->GetLogicalChunk(P+FVector(X,Y,0))))return false;
        return true;
    }
    bool Clear(FVector P,float Body) const
    {return LoadedAt(P)&&ARogueArena::IsPositionClear(P,Body+2.f,Mode);}
};

// A small, open chain graph follows each horizontal rank around local scenery.
// Every column is retained; rejection never produces a partly populated wall.
bool PlaceRow(const FGround& Ground,FVector Anchor,float Base,float Sign,int32 Columns,float Body,
    float Width,float Aspect,const TArray<FVector>& Existing,TArray<FVector>& Out)
{
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    const float Spacing=RogueEnemyFormations::RingShoulderSpacing(Body);
    TArray<float> Cost;Cost.Init(BIG_NUMBER,Columns*States);
    TArray<int32> Previous;Previous.Init(INDEX_NONE,Columns*States);
    TArray<FVector> Points;Points.SetNumUninitialized(Columns*States);
    for(int32 Column=0;Column<Columns;++Column)
    {
        bool Any=false;
        for(int32 State=0;State<States;++State)
        {
            const int32 Index=Column*States+State;
            const FVector P=Anchor+Right*((Column-(Columns-1)*.5f)*Spacing)+Down*(Sign*(Base+State*StateStep));
            Points[Index]=P;
            if(!RogueEnemyFormations::RingFootprintOutsideView(P-Anchor,Width,Aspect)||!Ground.Clear(P,Body))continue;
            bool Clear=true;
            const int32 Row=Existing.Num()/Columns;
            if(Row%Ranks>0&&FVector::DotProduct(P-Existing[(Row-1)*Columns+Column],Down)*Sign<2.f*Body+24.f)continue;
            for(const FVector& Other:Existing)
                if(FVector::DistSquared2D(P,Other)<FMath::Square(2.f*Body+12.f)){Clear=false;break;}
            if(!Clear)continue;
            const float Local=State*State*.2f;
            if(Column==0){Cost[Index]=Local;Any=true;continue;}
            for(int32 Before=FMath::Max(0,State-3);Before<=FMath::Min(States-1,State+3);++Before)
            {
                const int32 Prev=(Column-1)*States+Before;
                if(Cost[Prev]>=BIG_NUMBER||!RogueEnemyFormations::IsRingLinkSealed(Ground.Mode,Points[Prev],P,Body))continue;
                const float Candidate=Cost[Prev]+Local+FMath::Square(float(Before-State));
                if(Candidate<Cost[Index]){Cost[Index]=Candidate;Previous[Index]=Prev;Any=true;}
            }
        }
        if(!Any)return false;
    }
    int32 Best=(Columns-1)*States;
    for(int32 State=1;State<States;++State)if(Cost[(Columns-1)*States+State]<Cost[Best])Best=(Columns-1)*States+State;
    if(Cost[Best]>=BIG_NUMBER)return false;
    Out.SetNumUninitialized(Columns);
    for(int32 Column=Columns-1;Column>=0;--Column){Out[Column]=Points[Best];Best=Previous[Best];}
    return true;
}

struct FObstacle {FVector Position;float Radius;};
struct FProofStats {int32 Terrain=0,Bodies=0,Links=0,Stopped=0;};

// Preview and live motion share this solver. Original column order and vacant
// columns constrain detours, so moving around scenery never repairs a breach.
void Advance(const UObject* Context,const FRogueShieldPincerPath& Path,FVector Anchor,FVector Hero,float Body,float Dt,
    TArray<FVector>& Points,const TArray<uint8>& Alive,const TArray<float>& Mobility,const TArray<FObstacle>& Obstacles,FProofStats* Stats=nullptr)
{
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    const float Spacing=RogueEnemyFormations::RingShoulderSpacing(Body);
    for(int32 Pass=0;Pass<2;++Pass)for(int32 I=Pass;I<Points.Num();I+=2)
    {
        if(!Alive[I]||Mobility[I]<=0.f)continue;
        const FVector From=Points[I],Goal=Anchor+Path.Goals[I],Delta=Goal-From;
        const float Length=Delta.Size2D(),Step=FMath::Min(Length,Speed*Dt*Mobility[I]);if(Step<.001f)continue;
        const FVector Direct=Delta.GetSafeNormal2D();
        const FVector Look=From+Direct*FMath::Min(100.f,Length);
        const bool TerrainAhead=!ARogueArena::ResolveMovement(From,Look,Body+3.f,Context).Equals(Look,.1f);
        const float DetourSign=Path.SideForSlot(I)==0?1.f:-1.f;
        FVector Desired=TerrainAhead?(Direct*.28f+Right*DetourSign).GetSafeNormal2D():Direct;
        FVector Separation=FVector::ZeroVector;
        for(int32 J=0;J<Points.Num();++J)if(J!=I&&Alive[J])
        {
            const FVector Difference=From-Points[J];const float Distance=Difference.Size2D();
            if(Distance>1.f&&Distance<Spacing)Separation+=Difference/Distance*((Spacing-Distance)/24.f)*2.f;
        }
        // Neighbor attraction carries a detour along the rank instead of
        // leaving a single slot pinned against its maximum shoulder distance.
        // Missing original neighbors contribute no spring across an earned hole.
        for(int32 J:{I-1,I+1})if(Points.IsValidIndex(J)&&Alive[J]&&Path.RowForSlot(J)==Path.RowForSlot(I))
        {
            const float Across=FVector::DotProduct(Points[J]-From,Right);
            if(FMath::Abs(Across)>Spacing)Separation+=Right*FMath::Sign(Across)*((FMath::Abs(Across)-Spacing)/16.f)*3.f;
        }
        Desired=(Desired+Separation).GetSafeNormal2D();if(Desired.IsNearlyZero())continue;
        FVector Best=From;float BestScore=-BIG_NUMBER;
        for(float Turn:{0.f,35.f,-35.f,70.f,-70.f,100.f,-100.f})
        {
            const FVector Direction=Desired.RotateAngleAxis(Turn,FVector::UpVector),Target=From+Direction*Step;
            if(FMath::Abs(FVector::DotProduct(Target-Anchor-Path.Frames[0][I],Right))>SideDrift)continue;
            if(FVector::DotProduct(Target-Anchor,Down)*(Path.SideForSlot(I)==0?-1.f:1.f)<30.f)continue;
            if(!ARogueArena::ResolveMovement(From,Target,Body,Context).Equals(Target,.01f)||!ARogueArena::IsPositionClear(Target,Body,Context))
            {if(Stats)++Stats->Terrain;continue;}
            if(!RogueEnemyFormations::StopBeforeCircle(From,Target,Hero,Body+24.f).Equals(Target,.01f))continue;
            bool Clear=true;
            for(int32 J=0;J<Points.Num();++J)if(J!=I&&Alive[J]&&
                !RogueEnemyFormations::StopBeforeCircle(From,Target,Points[J],2.f*Body+2.f).Equals(Target,.01f)){Clear=false;break;}
            if(!Clear){if(Stats)++Stats->Bodies;continue;}
            for(const auto& Obstacle:Obstacles)if(!RogueEnemyFormations::StopBeforeCircle(From,Target,Obstacle.Position,Body+Obstacle.Radius+2.f).Equals(Target,.01f))
                {Clear=false;break;}
            if(!Clear){if(Stats)++Stats->Bodies;continue;}
            for(int32 Side:{-1,1})
            {
                int32 Neighbor=I+Side;
                while(Points.IsValidIndex(Neighbor)&&Path.RowForSlot(Neighbor)==Path.RowForSlot(I)&&!Alive[Neighbor])Neighbor+=Side;
                if(!Points.IsValidIndex(Neighbor)||Path.RowForSlot(Neighbor)!=Path.RowForSlot(I))continue;
                const int32 Slots=FMath::Abs(Neighbor-I);
                const float Across=FVector::DotProduct(Points[Neighbor]-Target,Right)*Side;
                const float Minimum=Slots==1?2.f*Body+2.f:Slots*Spacing-48.f;
                // Tight shoulders are certified at arrival. Scenery may bend
                // neighboring slots apart in depth during the push; it must
                // not pin every other column behind the same pillar.
                if(Across<Minimum-.01f)
                    {Clear=false;break;}
            }
            if(!Clear){if(Stats)++Stats->Links;continue;}
            const float Progress=FVector::DotProduct(Direction,Direct),Alignment=FVector::DotProduct(Direction,Desired);
            const float Score=Alignment+(TerrainAhead?.2f:1.f)*Progress;
            if(!TerrainAhead&&Separation.IsNearlyZero()&&Progress<=0.f)continue;
            if(Score>BestScore){BestScore=Score;Best=Target;}
            if(Turn==0.f)break;
        }
        if(Stats&&Best.Equals(From,.001f))++Stats->Stopped;
        Points[I]=Best;
    }
}

struct FPlan
{
    TWeakObjectPtr<ARogueGameMode> Mode;
    TSharedPtr<FRogueShieldPincerPath> Path=MakeShared<FRogueShieldPincerPath>();
    FVector Anchor;float Width,Body,Aspect,CapturedAt,ForecastMargin=0.f;int32 Seed,Row=0,Candidate=0,ProofSteps=0;
    FIntPoint LogicalOrigin=FIntPoint::ZeroValue;
    TArray<FVector> Points;TArray<uint8> Alive;TArray<float> Mobility;TArray<FObstacle> Obstacles;
    bool Seen[8]={false,false,false,false,false,false,false,false};
    FProofStats Stats;
    FPlan(ARogueGameMode* InMode,FVector InAnchor,float InWidth,float InBody,float InAspect)
        :Mode(InMode),Anchor(InAnchor),Width(InWidth),Body(InBody),Aspect(InAspect),CapturedAt(InMode->RunTime),Seed(InMode->RunSeed)
    {Path->Columns=Columns(Width,Body,Aspect);FGround G(InMode);if(G.Arena)LogicalOrigin=G.Arena->LogicalOrigin;}
    void ResetCandidate(const TCHAR* Reason=TEXT("Approach"))
    {
        if(ProofSteps<400)UE_LOG(LogTemp,Display,TEXT("SHIELD PINCER candidate rejected candidate=%d row=%d steps=%d reason=%s"),Candidate,Row,ProofSteps,Reason);
        if(ProofSteps>=400)
        {
            FString Rows;
            for(int32 R=0;R<8;++R)
            {
                float Near=BIG_NUMBER;for(int32 C=0;C<Path->Columns;++C)Near=FMath::Min(Near,float(FVector::Dist2D(Points[R*Path->Columns+C],Anchor)));
                const int32 Center=R*Path->Columns+Path->Columns/2;
                const FVector2D P=RogueWorldProjection::ScreenDirection(Points[Center]-Anchor);
                Rows+=FString::Printf(TEXT(" r%d=%d/%.0f@(%.0f,%.0f)"),R,Seen[R],Near,P.X,P.Y);
            }
            UE_LOG(LogTemp,Display,TEXT("SHIELD PINCER proof rejected candidate=%d steps=%d terrain=%d bodies=%d links=%d stopped=%d%s"),
                Candidate,ProofSteps,Stats.Terrain,Stats.Bodies,Stats.Links,Stats.Stopped,*Rows);
        }
        ++Candidate;Row=ProofSteps=0;Stats=FProofStats();Points.Reset();Path->Frames.Reset();Path->Goals.Reset();for(bool& S:Seen)S=false;
    }
    bool Proved() const
    {
        for(bool S:Seen)if(!S)return false;
        float Near[2]={BIG_NUMBER,BIG_NUMBER};
        for(int32 I=0;I<Points.Num();++I)Near[Path->SideForSlot(I)]=FMath::Min(Near[Path->SideForSlot(I)],float(FVector::Dist2D(Points[I],Anchor)));
        return Near[0]<150.f&&Near[1]<150.f;
    }
};
TMap<TWeakObjectPtr<ARogueGameMode>,TSharedPtr<FPlan>> Plans;
struct FMotion
{
    FVector Previous=FVector::ZeroVector,Velocity=FVector::ZeroVector;
    FIntPoint LogicalOrigin=FIntPoint::ZeroValue;
    float PreviousTime=-1.f,ExpectedSeconds=1.f;int32 Seed=0;
};
TMap<TWeakObjectPtr<ARogueGameMode>,FMotion> Motion;
}

int32 RogueEnemyFormations::PincerReservationCount(float Width,float Body,float Aspect)
{return RoguePincer::Columns(Width,Body,Aspect)*RoguePincer::Ranks*2;}

TSharedPtr<const FRogueShieldPincerPath> RogueEnemyFormations::PlanShieldPincer(ARogueGameMode* Mode,FVector Anchor,float Width,float Body,float Aspect)
{
    const int32 Columns=RoguePincer::Columns(Width,Body,Aspect);
    if(!Mode||!Mode->GetWorld()||Columns==0||Anchor.ContainsNaN())return nullptr;
    for(auto It=RoguePincer::Plans.CreateIterator();It;++It)if(!It.Key().IsValid())It.RemoveCurrent();
    for(auto It=RoguePincer::Motion.CreateIterator();It;++It)if(!It.Key().IsValid())It.RemoveCurrent();
    RoguePincer::FGround Ground(Mode);
    auto& Motion=RoguePincer::Motion.FindOrAdd(Mode);
    if(Motion.PreviousTime<0.f||Motion.Seed!=Mode->RunSeed)
    {Motion=RoguePincer::FMotion();Motion.Previous=Anchor;Motion.PreviousTime=Mode->RunTime;Motion.Seed=Mode->RunSeed;Motion.LogicalOrigin=Ground.Arena?Ground.Arena->LogicalOrigin:FIntPoint::ZeroValue;}
    if(Ground.Arena&&Ground.Arena->LogicalOrigin!=Motion.LogicalOrigin)
    {
        const FIntPoint Shift=Ground.Arena->LogicalOrigin-Motion.LogicalOrigin;
        Motion.Previous+=FVector(-double(Shift.X)*ARogueArena::ChunkSize,-double(Shift.Y)*ARogueArena::ChunkSize,0);
        Motion.LogicalOrigin=Ground.Arena->LogicalOrigin;
    }
    const float ObservationDt=Mode->RunTime-Motion.PreviousTime;
    if(ObservationDt>0.f)
    {
        Motion.Velocity=ObservationDt<1.f?(Anchor-Motion.Previous).GetClampedToMaxSize2D(600.f*ObservationDt)/ObservationDt:FVector::ZeroVector;
        Motion.Previous=Anchor;Motion.PreviousTime=Mode->RunTime;
    }
    auto& Stored=RoguePincer::Plans.FindOrAdd(Mode);
    if(Stored.IsValid()&&(Stored->Seed!=Mode->RunSeed||Stored->Width!=Width||Stored->Body!=Body||Stored->Aspect!=Aspect||Mode->RunTime-Stored->CapturedAt>45.f))Stored.Reset();
    if(!Stored.IsValid())
    {
        const FVector Forecast=(Motion.Velocity*Motion.ExpectedSeconds).GetClampedToMaxSize2D(Width*.6f);
        Stored=MakeShared<RoguePincer::FPlan>(Mode,Anchor+Forecast,Width,Body,Aspect);
        Stored->ForecastMargin=FMath::Min(96.f,float(Motion.Velocity.Size2D())*.3f);
    }
    auto Job=Stored;
    if(Ground.Arena&&Ground.Arena->LogicalOrigin!=Job->LogicalOrigin)
    {
        const FIntPoint Delta=Ground.Arena->LogicalOrigin-Job->LogicalOrigin;
        const FVector Offset(-double(Delta.X)*ARogueArena::ChunkSize,-double(Delta.Y)*ARogueArena::ChunkSize,0);
        Job->Anchor+=Offset;for(FVector& P:Job->Points)P+=Offset;for(auto& O:Job->Obstacles)O.Position+=Offset;
        Job->LogicalOrigin=Ground.Arena->LogicalOrigin;
    }
    const FVector Down=RogueWorldProjection::Down().GetSafeNormal2D();
    const float HalfHeight=Width*.5f/Aspect,Projection=RogueWorldProjection::Down().Size2D();
    const float EndSpacing=FMath::Clamp(((HalfHeight-18.f)/Projection-32.f)/3.f,2.f*Body+12.f,RoguePincer::RankSpacing);
    const double EndTime=FPlatformTime::Seconds()+.004;
    while(FPlatformTime::Seconds()<EndTime&&Job->Candidate<3)
    {
        if(Job->Row<8)
        {
            TArray<FVector> Row;
            const float Depth=(HalfHeight+128.f)/Projection+Job->ForecastMargin+Job->Candidate*64.f+(Job->Row%4)*RoguePincer::RankSpacing;
            if(!RoguePincer::PlaceRow(Ground,Job->Anchor,Depth,Job->Row<4?-1.f:1.f,Columns,Body,Width,Aspect,Job->Points,Row))
            {Job->ResetCandidate(TEXT("InitialRow"));continue;}
            Job->Points.Append(Row);++Job->Row;continue;
        }
        if(Job->Path->Frames.IsEmpty())
        {
            TArray<FVector> Initial;Job->Obstacles.Reset();bool Occupied=false;
            for(const ARogueEnemy* Other:Mode->Enemies)if(IsValid(Other)&&Other->BlocksPlayerMovement())Job->Obstacles.Add({Other->GetActorLocation(),Other->CollisionRadius});
            for(int32 I=0;I<Job->Points.Num();++I)
            {
                const FVector P=Job->Points[I];Initial.Add(P-Job->Anchor);
                for(auto O:Job->Obstacles)if(FVector::DistSquared2D(P,O.Position)<FMath::Square(Body+O.Radius+2.f))Occupied=true;
                const float Sign=Job->Path->SideForSlot(I)==0?-1.f:1.f;
                const int32 Rank=I/Columns%4;
                FVector Goal=P+Down*(Sign*(32.f+Rank*EndSpacing)-FVector::DotProduct(P-Job->Anchor,Down));
                if(!Ground.Clear(Goal,Body))
                {
                    const FVector Original=Goal;bool Found=false;
                    for(int32 Nudge=1;Nudge<=12&&!Found;++Nudge)for(float Direction:{-1.f,1.f})
                    {
                        const FVector Candidate=Original+Down*(Sign*Direction*Nudge*16.f);
                        if(FVector::DotProduct(Candidate-Job->Anchor,Down)*Sign<32.f+Rank*(2.f*Body+12.f))continue;
                        if(Ground.Clear(Candidate,Body)){Goal=Candidate;Found=true;break;}
                    }
                    if(!Found)Occupied=true;
                }
                Job->Path->Goals.Add(Goal-Job->Anchor);
            }
            if(Occupied){Job->ResetCandidate(TEXT("OccupiedOrGoal"));continue;}
            // Live actors only constrain placement. A frozen earlier encounter
            // must not become an implicit prerequisite of a scheduled proof.
            Job->Obstacles.Reset();Job->Path->Frames.Add(MoveTemp(Initial));
            Job->Alive.Init(1,Job->Points.Num());Job->Mobility.Init(1.f,Job->Points.Num());continue;
        }
        RoguePincer::Advance(Mode,*Job->Path,Job->Anchor,Job->Anchor,Body,.1f,Job->Points,Job->Alive,Job->Mobility,Job->Obstacles,&Job->Stats);
        ++Job->ProofSteps;
        for(int32 I=0;I<Job->Points.Num();++I)
        {
            const FVector2D Screen=RogueWorldProjection::ScreenDirection(Job->Points[I]-Job->Anchor);
            if(FMath::Abs(Screen.X)<Width*.5f&&FMath::Abs(Screen.Y)<HalfHeight-12.f)Job->Seen[I/Columns]=true;
        }
        if(Job->Proved())
        {
            const float HalfSpan=(Columns-1)*RingShoulderSpacing(Body)*.5f+Body;
            bool Current=FMath::Abs(FVector::DotProduct(Anchor-Job->Anchor,RogueWorldProjection::Right()))<=HalfSpan-Width*.5f;
            for(int32 I=0;I<Job->Path->Frames[0].Num();++I)
            {
                const FVector P=Job->Path->Frames[0][I],Relative=Job->Anchor+P-Anchor;
                const FVector2D Screen=RogueWorldProjection::ScreenDirection(Relative);
                Current&=Ground.Clear(Job->Anchor+P,Body)&&RingFootprintOutsideView(Relative,Width,Aspect)&&
                    (Job->Path->SideForSlot(I)==0?Screen.Y<-HalfHeight-23.f:Screen.Y>HalfHeight+107.f);
            }
            const float Elapsed=Mode->RunTime-Job->CapturedAt;
            if(Elapsed>.01f)Motion.ExpectedSeconds=FMath::Clamp(Elapsed,.1f,3.f);
            if(!Current)
            {
                const FVector2D Error=RogueWorldProjection::ScreenDirection(Job->Anchor-Anchor);
                UE_LOG(LogTemp,Display,TEXT("SHIELD PINCER proof stale elapsed=%.2f offset=(%.1f,%.1f) next_forecast=%.2f speed=%.1f"),
                    Elapsed,Error.X,Error.Y,Motion.ExpectedSeconds,Motion.Velocity.Size2D());
                RoguePincer::Plans.Remove(Mode);return nullptr;
            }
            TArray<FVector> End;for(FVector P:Job->Points)End.Add(P-Job->Anchor);
            Job->Path->Frames.Add(MoveTemp(End));Job->Path->AnchorOffset=Job->Anchor-Anchor;
            RoguePincer::Plans.Remove(Mode);return Job->Path;
        }
        if(Job->ProofSteps>=400)Job->ResetCandidate();
    }
    if(Job->Candidate>=3)
    {
        const float Elapsed=Mode->RunTime-Job->CapturedAt;
        if(Elapsed>.01f)Motion.ExpectedSeconds=FMath::Clamp(Elapsed,.1f,3.f);
        RoguePincer::Plans.Remove(Mode);
    }
    return nullptr;
}

bool RogueEnemyFormations::IsShieldPincerPlanPending(ARogueGameMode* Mode)
{return RoguePincer::Plans.Contains(Mode);}
void RogueEnemyFormations::CancelShieldPincerPlans(ARogueGameMode* Mode)
{RoguePincer::Plans.Remove(Mode);RoguePincer::Motion.Remove(Mode);}

void ARogueEnemy::SetShieldPincerPath(TSharedPtr<const FRogueShieldPincerPath> Path)
{
    Formation.PincerPath=MoveTemp(Path);Formation.Target=GetActorLocation();
    Formation.TerrainPathAge=0.f;Formation.Radius=FVector::Dist2D(Formation.Anchor,Formation.Target);
}

void ARogueEnemy::TickShieldPincerMovement(float Dt)
{
    const auto Path=Formation.PincerPath;
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Dt<=0.f||Formation.LastMotionTime==Mode->RunTime)return;
    if(!Path.IsValid()||Path->Frames.Num()<2||Path->Columns<=0||Path->SecondsPerFrame<=0.f||
        Path->Goals.Num()!=Path->Frames[0].Num()||Path->Frames[1].Num()!=Path->Frames[0].Num()||!Path->Frames[0].IsValidIndex(Formation.Slot))
    {ReleaseFormation();return;}
    TArray<ARogueEnemy*> Members;TArray<ARogueEnemy*> BySlot;BySlot.Init(nullptr,Path->Frames[0].Num());
    TArray<ARogueEnemy*> OtherShields;
    for(ARogueEnemy* Other:Mode->Enemies)if(IsValid(Other)&&Other->BlocksPlayerMovement())
    {
        if(Other->IsIntactShieldPincerMember()&&Other->Formation.GroupId==Formation.GroupId&&BySlot.IsValidIndex(Other->Formation.Slot))
        {Members.Add(Other);BySlot[Other->Formation.Slot]=Other;}
        else OtherShields.Add(Other);
    }
    const float Age=Formation.Age+Dt;
    if(Age>=Path->ReleaseAfter){for(ARogueEnemy* Other:Members)Other->ReleaseFormation();return;}
    TArray<FVector> Points;Points.SetNumZeroed(BySlot.Num());TArray<uint8> Alive;Alive.Init(0,BySlot.Num());
    TArray<float> Mobility;Mobility.Init(0.f,BySlot.Num());TArray<RoguePincer::FObstacle> Obstacles;
    for(int32 I=0;I<BySlot.Num();++I)if(ARogueEnemy* Other=BySlot[I])
    {
        Alive[I]=1;Points[I]=Other->GetActorLocation();
        Mobility[I]=Other->TelegraphRemaining>0.f||Other->ShieldMeleeRecoveryRemaining>0.f?0.f:1.f-Other->GetMovementSlow();
    }
    for(const ARogueEnemy* Other:OtherShields)Obstacles.Add({Other->GetActorLocation(),Other->CollisionRadius});
    RoguePincer::Advance(this,*Path,Formation.Anchor,Mode->Hero->GetActorLocation(),CollisionRadius,FMath::Min(Dt,.1f),Points,Alive,Mobility,Obstacles);
    for(int32 I=0;I<BySlot.Num();++I)if(ARogueEnemy* Other=BySlot[I])
    {
        auto& F=Other->Formation;F.LastMotionTime=Mode->RunTime;F.Age=Age;F.TerrainPathAge=Age;F.Phase=ERogueEnemyFormationPhase::Active;
        Other->SetActorLocation(Points[I]);F.Target=Points[I];F.Radius=FVector::Dist2D(F.Anchor,Points[I]);
    }
}
