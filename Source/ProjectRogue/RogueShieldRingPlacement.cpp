#include "RogueEnemyFormations.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueWorldProjection.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace RogueCircularShields
{
constexpr int32 RadialStates=17;
constexpr float RankGap=104.f;
constexpr float DirectContractionScales[]={.90f,.85f,.825f,.80f};
constexpr int32 MaximumCachedPlans=8;
constexpr float CachedPlanLifetime=30.f;
float Tolerance(float Radius){return FMath::Min(144.f,Radius*.12f);}
int32 SlotCount(float Radius,float Spacing)
{return FMath::Max(3,FMath::CeilToInt(PI/FMath::Asin(FMath::Min(.99f,Spacing/(2.f*Radius)))));}
float Cross(FVector A,FVector B){return float(A.X*B.Y-A.Y*B.X);}

struct FPlanner
{
    ARogueGameMode* Mode=nullptr;
    ARogueArena* Arena=nullptr;
    TSet<FIntPoint> Loaded;
    TArray<FVector> Occupants;
    TArray<float> OccupantRadii;
    FVector Hero=FVector::ZeroVector,Center=FVector::ZeroVector,ForecastHero=FVector::ZeroVector;
    float Width=1500.f,Aspect=16.f/9.f,Body=30.f,Minimum=62.f,Maximum=102.f;
    const TCHAR* Failure=TEXT("NotStarted");
    const TCHAR* StaleReason=TEXT("None");
    mutable const TCHAR* Detail=TEXT("None");
    mutable float DetailValue=0.f;

    bool Ground(FVector P,float Padding=3.f) const
    {
        if(Arena)for(float X:{-128.f,128.f})for(float Y:{-128.f,128.f})
            {
                const FIntPoint Key=Arena->GetLogicalChunk(P+FVector(X,Y,0));
                if(!Loaded.Contains(Key))return false;
            }
        return ARogueArena::IsPositionClear(P,Body+Padding,Mode);
    }
    void RememberPathChunks(const TArray<FVector>& Points)
    {
        if(!Arena)return;
        // Rejected annulus samples and tentative detours do not make the job
        // depend on distant streamed chunks that its accepted path never uses.
        for(const FVector& P:Points)for(float X:{-128.f,128.f})for(float Y:{-128.f,128.f})
            RequiredChunks.Add(Arena->GetLogicalChunk(P+FVector(X,Y,0)));
    }
    bool ClearTravel(FVector A,FVector B) const
    {return ARogueArena::ResolveMovement(A,B,Body+3.f,Mode).Equals(B,.1f);}
    bool Occupied(FVector P) const
    {
        for(int32 I=0;I<Occupants.Num();++I)
            if(FVector::DistSquared2D(P,Occupants[I])<FMath::Square(Body+OccupantRadii[I]+2.f))return true;
        return false;
    }
    int32 VisibleFrom(const TArray<FVector>& Points,int32 Start,int32 PointCount,FVector ViewHero) const
    {
        int32 Result=0;
        for(int32 I=Start;I<Start+PointCount;++I)
        {
            const FVector2D P=RogueWorldProjection::ScreenDirection(Points[I]-ViewHero);
            Result+=FMath::Abs(P.X)<Width*.5f&&P.Y>=-Width*.5f/Aspect+35.f&&P.Y<=Width*.5f/Aspect-15.f?1:0;
        }
        return Result;
    }
    int32 Visible(const TArray<FVector>& Points,int32 Start,int32 PointCount) const
    {return VisibleFrom(Points,Start,PointCount,Hero);}
    float InnerAtAngle(const TArray<FVector>& InnerPoints,FVector Ray) const
    {
        float Result=0.f;
        for(int32 I=0;I<InnerPoints.Num();++I)
        {
            const FVector A=InnerPoints[I]-Center,Edge=InnerPoints[(I+1)%InnerPoints.Num()]-InnerPoints[I];
            const float Den=Cross(Ray,Edge);if(FMath::Abs(Den)<.00001f)continue;
            const float Distance=Cross(A,Edge)/Den,Along=Cross(A,Ray)/Den;
            if(Distance>=0.f&&Along>=0.f&&Along<=1.f)Result=FMath::Max(Result,Distance);
        }
        return Result;
    }

    // Closed shortest path in an annular polar graph. Both inward and outward
    // local detours are available; terrain is never inflated into a convex hull.
    bool SolveBand(float Radius,float Phase,const TArray<FVector>& InnerPoints,TArray<FVector>& Out,
        int32 FixedCount=0,bool bRequireOffscreen=true,float AngularAdvance=0.f)
    {
        DetailValue=0.f;
        const float Range=FMath::Max(4.f,Tolerance(Radius)-4.f);
        // Plan a continuous ground contour before assigning actors. Fixed actor
        // angles couple every local terrain detour to the shoulder-spacing
        // limit, making even a small pillar invalidate the entire enclosure.
        const int32 PointCount=FMath::Clamp(FMath::CeilToInt(2.f*PI*Radius/36.f),128,320);
        const int32 Nodes=PointCount*RadialStates;
        TArray<FVector> Points;Points.SetNumUninitialized(Nodes);
        TArray<uint8> Valid;Valid.SetNumZeroed(Nodes);
        for(int32 I=0;I<PointCount;++I)
        {
            bool Any=false;const float Angle=(I+Phase)*2.f*PI/PointCount+AngularAdvance;
            const FVector Ray(FMath::Cos(Angle),FMath::Sin(Angle),0.f);
            const float InnerRadius=InnerPoints.IsEmpty()?0.f:InnerAtAngle(InnerPoints,Ray);
            for(int32 S=0;S<RadialStates;++S)
            {
                const float R=Radius-Range+2.f*Range*S/(RadialStates-1);
                const FVector P=Center+Ray*R;const int32 Id=I*RadialStates+S;Points[Id]=P;
                bool Good=Ground(P,18.f)&&!Occupied(P)&&
                    (!bRequireOffscreen||RogueEnemyFormations::RingFootprintOutsideView(P-Hero,Width,Aspect));
                if(!InnerPoints.IsEmpty())
                {
                    Good&=R>InnerRadius+Minimum+12.f;
                    for(const FVector& Q:InnerPoints)if(FVector::DistSquared2D(P,Q)<FMath::Square(Minimum+12.f)){Good=false;break;}
                }
                Valid[Id]=Good;Any|=Good;
            }
            if(!Any){Detail=TEXT("BlockedAngle");return false;}
        }
        // Edge geometry is cheap. Validate terrain sweeps only on selected
        // cycles, caching rejected edges before another bounded solve.
        TArray<uint8> Edges;Edges.SetNumZeroed(PointCount*RadialStates*RadialStates);
        const auto EdgeId=[](int32 I,int32 A,int32 B){return (I*RadialStates+A)*RadialStates+B;};
        for(int32 I=0;I<PointCount;++I)for(int32 A=0;A<RadialStates;++A)for(int32 B=0;B<RadialStates;++B)
        {
            const int32 IA=I*RadialStates+A,IB=((I+1)%PointCount)*RadialStates+B;
            const float Distance=FVector::Dist2D(Points[IA],Points[IB]);
            Edges[EdgeId(I,A,B)]=Valid[IA]&&Valid[IB]&&Distance<=64.f;
        }
        TArray<float> Cost;Cost.SetNumUninitialized(Nodes);
        TArray<int32> Previous;Previous.SetNumUninitialized(Nodes);
        for(int32 Repair=0;Repair<5;++Repair)
        {
            float Best=MAX_flt;TArray<int32> BestStates;
            for(int32 Start=0;Start<RadialStates;++Start)
            {
                if(!Valid[Start])continue;
                for(int32 Id=0;Id<Nodes;++Id){Cost[Id]=MAX_flt;Previous[Id]=INDEX_NONE;}
                Cost[Start]=FMath::Square(float(Start-(RadialStates-1)/2));
                for(int32 I=1;I<PointCount;++I)for(int32 B=0;B<RadialStates;++B)
                {
                    if(!Valid[I*RadialStates+B])continue;
                    for(int32 A=0;A<RadialStates;++A)
                    {
                        if(!Edges[EdgeId(I-1,A,B)]||Cost[(I-1)*RadialStates+A]==MAX_flt)continue;
                        const float Candidate=Cost[(I-1)*RadialStates+A]+FMath::Square(float(B-(RadialStates-1)/2))+2.f*FMath::Square(float(B-A));
                        if(Candidate<Cost[I*RadialStates+B]){Cost[I*RadialStates+B]=Candidate;Previous[I*RadialStates+B]=A;}
                    }
                }
                for(int32 End=0;End<RadialStates;++End)
                {
                    const float Candidate=Cost[(PointCount-1)*RadialStates+End]+2.f*FMath::Square(float(End-Start));
                    if(!Edges[EdgeId(PointCount-1,End,Start)]||Candidate>=Best)continue;
                    Best=Candidate;BestStates.SetNumUninitialized(PointCount);BestStates.Last()=End;
                    for(int32 I=PointCount-1;I>0;--I)BestStates[I-1]=Previous[I*RadialStates+BestStates[I]];
                }
            }
            if(BestStates.IsEmpty()){Detail=TEXT("DisconnectedContour");return false;}
            bool Good=true;
            for(int32 I=0;I<PointCount;++I)
            {
                const int32 A=BestStates[I],B=BestStates[(I+1)%PointCount];
                if(!ClearTravel(Points[I*RadialStates+A],Points[((I+1)%PointCount)*RadialStates+B]))
                {Edges[EdgeId(I,A,B)]=0;Good=false;}
            }
            if(!Good)continue;
            TArray<FVector> Contour;TArray<float> Lengths;float Length=0.f;
            for(int32 I=0;I<PointCount;++I)Contour.Add(Points[I*RadialStates+BestStates[I]]);
            for(int32 I=0;I<PointCount;++I)
            {const float Segment=FVector::Dist2D(Contour[I],Contour[(I+1)%PointCount]);Lengths.Add(Segment);Length+=Segment;}
            const int32 Members=FixedCount>0?FixedCount:FMath::CeilToInt(Length/(Maximum-2.f));
            const float Stride=Length/Members;int32 Segment=0;float Traversed=0.f;
            for(int32 I=0;I<Members;++I)
            {
                const float Along=(I+FMath::Frac(Phase))*Stride;
                while(Segment+1<PointCount&&Traversed+Lengths[Segment]<Along){Traversed+=Lengths[Segment];++Segment;}
                const FVector P=FMath::Lerp(Contour[Segment],Contour[(Segment+1)%PointCount],(Along-Traversed)/Lengths[Segment]);
                if(!Ground(P)||Occupied(P)||(bRequireOffscreen&&!RogueEnemyFormations::RingFootprintOutsideView(P-Hero,Width,Aspect))){Detail=TEXT("ResampledFootprint");return false;}
                Out.Add(P);
            }
            for(int32 I=0;I<Out.Num();++I)
            {
                const float Spacing=FVector::Dist2D(Out[I],Out[(I+1)%Out.Num()]);DetailValue=Spacing;
                if(Spacing<Minimum){Detail=TEXT("ResampledTooClose");return false;}
                if(Spacing>(bRequireOffscreen?Maximum:2.f*Body+40.f)){Detail=TEXT("ResampledTooWide");return false;}
                if(!RogueEnemyFormations::IsRingLinkSealed(Mode,Out[I],Out[(I+1)%Out.Num()],Body))
                {Detail=TEXT("ResampledUnsealed");return false;}
            }
            Detail=TEXT("ContourFit");
            return true;
        }
        Detail=TEXT("TerrainEdges");return false;
    }

    FVector2D Fit(const TArray<FVector>& Points,const FRogueShieldRingPath& Layout) const
    {
        FVector2D Result=FVector2D::ZeroVector;
        for(int32 R=0;R<2;++R)
        {
            float Low=MAX_flt,High=0.f;
            for(int32 I=Layout.RingStarts[R];I<Layout.RingStarts[R]+Layout.RingCounts[R];++I)
            {const float D=FVector::Dist2D(Points[I],Center);Low=FMath::Min(Low,D);High=FMath::Max(High,D);}
            (R==0?Result.X:Result.Y)=(Low+High)*.5f;
        }
        return Result;
    }
    bool Shape(const TArray<FVector>& Points,const FRogueShieldRingPath& Layout) const
    {
        const FVector2D Radii=Fit(Points,Layout);if(Radii.Y<=Radii.X){Detail=TEXT("RankOrder");return false;}
        for(int32 R=0;R<2;++R)
        {
            float AngularSweep=0.f;
            for(int32 I=Layout.RingStarts[R];I<Layout.RingStarts[R]+Layout.RingCounts[R];++I)
            {
                const float Radius=R==0?float(Radii.X):float(Radii.Y);const FVector P=Points[I]-Center,Q=Points[Layout.NextSlot(I)]-Center;
                if(FMath::Abs(P.Size2D()-Radius)>Tolerance(Radius)+.01f){Detail=TEXT("Circularity");return false;}
                const float AngleStep=FMath::FindDeltaAngleRadians(FMath::Atan2(P.Y,P.X),FMath::Atan2(Q.Y,Q.X));
                if(AngleStep<=.001f||AngleStep>=PI-.001f){Detail=TEXT("SlotOrder");return false;}
                AngularSweep+=AngleStep;
                if(!RogueEnemyFormations::IsRingLinkSealed(Mode,Points[I],Points[Layout.NextSlot(I)],Body)){Detail=TEXT("ShoulderGap");return false;}
                if(FVector::Dist2D(P,Points[Layout.NextSlot(Layout.NextSlot(I))]-Center)<2.f*(Body+24.f)+6.f){Detail=TEXT("BreachGap");return false;}
            }
            // Positive angular steps totaling one revolution make each closed
            // rank simple and star-shaped about the shared center.
            if(FMath::Abs(AngularSweep-2.f*PI)>.01f){Detail=TEXT("RankWinding");return false;}
        }
        const bool HasBroadPhase=NearBodies.Num()==Points.Num();
        for(int32 I=0;I<Points.Num();++I)
        {
            const int32 CandidateCount=HasBroadPhase?NearBodies[I].Num():Points.Num();
            for(int32 K=0;K<CandidateCount;++K)
            {
                const int32 J=HasBroadPhase?NearBodies[I][K]:K;if(J<=I)continue;
                if(FVector::DistSquared2D(Points[I],Points[J])<FMath::Square(Minimum)-.01f){Detail=TEXT("BodySeparation");return false;}
            }
        }
        TArray<FVector> InnerPoints;InnerPoints.Append(Points.GetData(),Layout.RingCounts[0]);
        // Check entire edges, including scenery-backed links. Disjoint simple
        // closed boundaries around the same center must be nested; one outer
        // containment probe below then identifies which rank encloses which.
        for(int32 I=Layout.RingStarts[1];I<Points.Num();++I)
        {
            const int32 CandidateCount=HasBroadPhase?NearCrossEdges[I].Num():InnerPoints.Num();
            for(int32 K=0;K<CandidateCount;++K)
            {
                const int32 J=HasBroadPhase?NearCrossEdges[I][K]:K;
                const FVector A=Points[I],B=Points[Layout.NextSlot(I)],C=InnerPoints[J],D=InnerPoints[(J+1)%InnerPoints.Num()];
                const double GapX=FMath::Max(FMath::Min(A.X,B.X),FMath::Min(C.X,D.X))-FMath::Min(FMath::Max(A.X,B.X),FMath::Max(C.X,D.X));
                const double GapY=FMath::Max(FMath::Min(A.Y,B.Y),FMath::Min(C.Y,D.Y))-FMath::Min(FMath::Max(A.Y,B.Y),FMath::Max(C.Y,D.Y));
                if(GapX>.1||GapY>.1)continue;
                const FVector R=B-A,S=D-C;const float Den=Cross(R,S);
                if(FMath::Abs(Den)>.000001f)
                {
                    const float T=Cross(C-A,S)/Den,U=Cross(C-A,R)/Den;
                    if(T>=0.f&&T<=1.f&&U>=0.f&&U<=1.f){Detail=TEXT("BandCrossing");return false;}
                }
                else if(FMath::Abs(Cross(C-A,R))<.0001f&&GapX<=0.&&GapY<=0.)
                {Detail=TEXT("BandCrossing");return false;}
                // Preserve the old 0.1-unit radial nesting skin conservatively:
                // edge distance is no greater than any radial intersection gap.
                const double EdgeDistance=FMath::Min(FMath::Min(FMath::PointDistToSegmentSquared(A,C,D),FMath::PointDistToSegmentSquared(B,C,D)),
                    FMath::Min(FMath::PointDistToSegmentSquared(C,A,B),FMath::PointDistToSegmentSquared(D,A,B)));
                if(EdgeDistance<=.01){Detail=TEXT("BandClearance");return false;}
            }
        }
        const FVector OutsideProbe=Points[Layout.RingStarts[1]]-Center;
        if(OutsideProbe.Size2D()<=InnerAtAngle(InnerPoints,OutsideProbe.GetSafeNormal2D())+.1f)
        {Detail=TEXT("BandNesting");return false;}
        return true;
    }

    // Every stage runs on the game thread. Small motion units yield between
    // actors; neither encounter can hold the entire frame while planning.
    enum class EStage : uint8 { Inner,Outer,Initial,DirectInner,DirectOuter,DirectSetup,DirectFrame,DirectTravel,DirectValidate,
        BeginFrame,Predict,Adjacent,Pairs,Radii,Local,Blend,Finish,Ready,Failed };
    EStage Stage=EStage::Inner;
    float CandidateRadius=0.f,CandidatePhase=0.f;
    TSharedPtr<FRogueShieldRingPath> Path;
    TArray<FVector> Inner,Outer,Next,DirectInner,DirectOuter,DirectTarget;
    TArray<int32> NextId,PrevId,SecondId,Band;
    TArray<TArray<int32>> NearBodies,NearCrossEdges;
    TArray<uint8> LinkMayTouchTerrain,ClearMovementEnvelope;
    int32 Number=0,Frame=0,Pass=0,Index=0,Blend=0;
    int32 DirectStep=0,DirectSteps=0,DirectContractionIndex=0;
    const TCHAR* DirectResult=TEXT("NotTried");
    FString DirectTrials;
    const TCHAR* DirectDetail=TEXT("None");
    float DirectDetailValue=0.f;
    bool LocalMotion=false;
    FVector2D PassRadii=FVector2D::ZeroVector;
    double CpuSeconds=0.,BandSeconds=0.,PbdSeconds=0.,LocalSeconds=0.,ValidationSeconds=0.,DirectSeconds=0.;
    int32 Slices=0;
    TSet<FIntPoint> RequiredChunks;

    void BuildFrameBroadPhase(bool bNeedsTerrainProximity=true)
    {
        const auto& Old=Path->Frames.Last();
        NearBodies.SetNum(Number);NearCrossEdges.SetNum(Number);LinkMayTouchTerrain.SetNumUninitialized(Number);ClearMovementEnvelope.SetNumZeroed(Number);
        for(int32 I=0;I<Number;++I)
        {
            NearBodies[I].Reset();NearCrossEdges[I].Reset();
            const FVector Other=Old[NextId[I]],Middle=(Old[I]+Other)*.5f;
            // The whole swept link, expanded by the conservative 20.9-unit
            // player probe, fits in this circle. Clear means no scenery can
            // possibly justify a widened link anywhere during this frame.
            LinkMayTouchTerrain[I]=!bNeedsTerrainProximity||!ARogueArena::IsPositionClear(Middle,float(FVector::Dist2D(Old[I],Other))*.5f+27.1f,Mode);
            // Every <=6-unit center move and its entire Body+3 sweep fits in
            // this disc. The extra .05 covers terrain-query tolerances. Water
            // banks expand and dry platforms shrink monotonically with radius.
            bool RegionLoaded=true;
            if(Arena)for(float X:{-134.05f,134.05f})for(float Y:{-134.05f,134.05f})
                RegionLoaded&=Loaded.Contains(Arena->GetLogicalChunk(Old[I]+FVector(X,Y,0)));
            ClearMovementEnvelope[I]=RegionLoaded&&ARogueArena::IsPositionClear(Old[I],Body+9.05f,Mode);
            if(ClearMovementEnvelope[I]&&Arena)for(float X:{-134.05f,134.05f})for(float Y:{-134.05f,134.05f})
                RequiredChunks.Add(Arena->GetLogicalChunk(Old[I]+FVector(X,Y,0)));
        }
        // Endpoints move at most six units in this frame. Expanding both
        // participants by six keeps every possible body or edge interaction,
        // including all interpolated quarter-frame validation positions.
        const float BodyRange=Minimum+.2f+12.02f;
        for(int32 A=0;A<Number;++A)for(int32 B=A+1;B<Number;++B)
            if(FVector::DistSquared2D(Old[A],Old[B])<=FMath::Square(BodyRange))
            {NearBodies[A].Add(B);NearBodies[B].Add(A);}
        for(int32 A=0;A<Path->RingCounts[0];++A)for(int32 B=Path->RingStarts[1];B<Number;++B)
        {
            const FVector A0=Old[A],A1=Old[NextId[A]],B0=Old[B],B1=Old[NextId[B]];
            if(FMath::Max(FMath::Min(A0.X,A1.X),FMath::Min(B0.X,B1.X))>
                    FMath::Min(FMath::Max(A0.X,A1.X),FMath::Max(B0.X,B1.X))+12.12||
                FMath::Max(FMath::Min(A0.Y,A1.Y),FMath::Min(B0.Y,B1.Y))>
                    FMath::Min(FMath::Max(A0.Y,A1.Y),FMath::Max(B0.Y,B1.Y))+12.12)continue;
            NearCrossEdges[A].Add(B);NearCrossEdges[B].Add(A);
        }
    }
    bool IsInsideClearEnvelope(int32 I,FVector P) const
    {
        return ClearMovementEnvelope.IsValidIndex(I)&&ClearMovementEnvelope[I]&&
            FVector::DistSquared2D(Path->Frames.Last()[I],P)<=36.01f;
    }
    FVector ResolveFrameMove(int32 I,FVector Wanted) const
    {
        return IsInsideClearEnvelope(I,Wanted)?Wanted:
            ARogueArena::ResolveMovement(Path->Frames.Last()[I],Wanted,Body+3.f,Mode);
    }
    bool FrameGround(int32 I,FVector P) const
    {return IsInsideClearEnvelope(I,P)||Ground(P);}
    void Relocate(int32 I,FVector Wanted)
    {
        const auto& Old=Path->Frames.Last();
        const FVector Limited=Old[I]+(Wanted-Old[I]).GetClampedToMaxSize(6.f);
        const FVector Resolved=ResolveFrameMove(I,Limited);
        if(FVector::DistSquared2D(Old[I],Resolved)<=36.01f&&FrameGround(I,Resolved))Next[I]=Resolved;
    }
    void Separate(int32 A,int32 B,float Low,float High)
    {
        for(int32 End=0;End<3;++End)
        {
            const FVector D=Next[B]-Next[A];const float Length=D.Size2D();
            if(Length<.001f)break;
            const float Correction=Length-FMath::Clamp(Length,Low,High);
            if(FMath::Abs(Correction)<.001f)break;
            if(End==0)Relocate(A,Next[A]+D/Length*(Correction*.5f));
            else if(End==1)Relocate(B,Next[B]-D/Length*Correction);
            else Relocate(A,Next[A]+D/Length*Correction);
        }
    }
    bool LocalGeometryFits(int32 I,FVector P,float OtherLow,float OtherHigh) const
    {
        const auto& Old=Path->Frames.Last();
        if(FVector::DistSquared2D(P,Old[I])>36.01f||
            FVector::DistSquared2D(P,Next[SecondId[I]])<FMath::Square(2.f*(Body+24.f)+6.2f)||
            FVector::DistSquared2D(P,Next[PrevId[PrevId[I]]])<FMath::Square(2.f*(Body+24.f)+6.2f))return false;
        const float Angle=FMath::Atan2(P.Y-Center.Y,P.X-Center.X);
        for(int32 J:{PrevId[I],NextId[I]})
        {
            const float Other=FMath::Atan2(Next[J].Y-Center.Y,Next[J].X-Center.X);
            if((J==PrevId[I]?FMath::FindDeltaAngleRadians(Other,Angle):FMath::FindDeltaAngleRadians(Angle,Other))<=.001f)return false;
            const float LinkLengthSquared=FVector::DistSquared2D(P,Next[J]);
            if(LinkLengthSquared>FMath::Square(Maximum*2.f)||
                (LinkLengthSquared>FMath::Square(2.f*Body+40.f)&&!LinkMayTouchTerrain[J==PrevId[I]?J:I]))return false;
        }
        for(int32 J:NearBodies[I])
        {
            if(FVector::DistSquared2D(P,Next[J])<FMath::Square(Minimum+.2f))return false;
            const FVector D=Old[I]-Old[J],V=P-Next[J]-D;
            const float T=V.IsNearlyZero()?0.f:FMath::Clamp(float(-FVector::DotProduct(D,V)/V.SizeSquared2D()),0.f,1.f);
            if((D+V*T).SizeSquared2D()<FMath::Square(Minimum))return false;
        }
        for(int32 Edge:{PrevId[I],I})
        {
            const int32 N=Edge==I?NextId[I]:PrevId[I];
            for(int32 J:NearCrossEdges[Edge])
            {
                const FVector R=Next[N]-P,S=Next[NextId[J]]-Next[J];const float Den=Cross(R,S);
                if(FMath::Abs(Den)>.000001f)
                {
                    const float A=Cross(Next[J]-P,S)/Den,B=Cross(Next[J]-P,R)/Den;
                    if(A>=0.f&&A<=1.f&&B>=0.f&&B<=1.f)return false;
                }
            }
        }
        const float Radius=FVector::Dist2D(P,Center),Low=FMath::Min(OtherLow,Radius),High=FMath::Max(OtherHigh,Radius);
        return (High-Low)*.5f<=Tolerance((High+Low)*.5f)-.01f;
    }
    void MoveLocalActor(int32 I)
    {
        const auto& Old=Path->Frames.Last();
        if(Pass>0&&FVector::DistSquared2D(Old[I],Next[I])>=35.99f)return;
        const FVector Inward=(Center-Next[I]).GetSafeNormal2D(),Tangent(-Inward.Y,Inward.X,0.f);
        float OtherLow=MAX_flt,OtherHigh=0.f;
        for(int32 J=Path->RingStarts[Band[I]];J<Path->RingStarts[Band[I]]+Path->RingCounts[Band[I]];++J)if(J!=I)
        {const float R=FVector::Dist2D(Next[J],Center);OtherLow=FMath::Min(OtherLow,R);OtherHigh=FMath::Max(OtherHigh,R);}
        // Maintain the shared circling direction while skirting props; a
        // purely inward first choice can pin neighboring shoulders in place.
        for(float Turn:{.5f,0.f,1.f,-.5f,1.57f,-1.f,-1.57f})
        {
            const FVector Direction=Inward*FMath::Cos(Turn)+Tangent*FMath::Sin(Turn);
            for(float StepLength:{6.f,3.f,1.f})
            {
            const FVector Wanted=Old[I]+(Next[I]+Direction*StepLength-Old[I]).GetClampedToMaxSize(6.f);
            // Reject impossible neighbor/circle geometry before querying nine
            // streamed terrain chunks for a trial that cannot be accepted.
            if(!LocalGeometryFits(I,Wanted,OtherLow,OtherHigh))continue;
            const FVector P=ResolveFrameMove(I,Wanted);
            const FVector Change=P-Next[I];
            const float Score=FVector::DotProduct(Change,Inward)+.3f*FMath::Abs(FVector::DotProduct(Change,Tangent));
            if(Score<=.001f||!LocalGeometryFits(I,P,OtherLow,OtherHigh)||!FrameGround(I,P))continue;
            bool Sealed=true;
            for(int32 J:{PrevId[I],NextId[I]})
            {
                for(float T:{.25f,.5f,.75f,1.f})if(!RogueEnemyFormations::IsRingLinkSealed(Mode,
                    FMath::Lerp(Old[I],P,T),FMath::Lerp(Old[J],Next[J],T),Body)){Sealed=false;break;}
                if(!Sealed)break;
            }
            if(!Sealed)continue;
            Next[I]=P;return;
            }
        }
    }
    bool ValidateMotion() const
    {
        const auto& Old=Path->Frames.Last();
        // A frame can span several director ticks. Validate accepted endpoints
        // against the current loaded terrain before keeping their motion.
        for(int32 I=0;I<Number;++I)if(!FrameGround(I,Next[I]))return false;
        if(!Shape(Next,*Path))return false;
        for(float T:{.25f,.5f,.75f})
        {
            TArray<FVector> Between;Between.SetNumUninitialized(Number);
            for(int32 I=0;I<Number;++I)Between[I]=FMath::Lerp(Old[I],Next[I],T);
            if(!Shape(Between,*Path))return false;
        }
        // Shape(Between) already validates every exact quarter-frame link.
        for(int32 A=0;A<Number;++A)for(int32 B:NearBodies[A])if(B>A)
        {
            const FVector D=Old[A]-Old[B],V=Next[A]-Next[B]-D;
            const float T=V.IsNearlyZero()?0.f:FMath::Clamp(float(-FVector::DotProduct(D,V)/V.SizeSquared2D()),0.f,1.f);
            if((D+V*T).SizeSquared2D()<FMath::Square(Minimum)-.01f)return false;
        }
        return true;
    }
    void AbandonDirect(const TCHAR* Reason)
    {
        DirectTrials+=FString::Printf(TEXT("%.2f:%s/%s/%.2f;"),DirectContraction(),Reason,Detail,DetailValue);
        DirectResult=Reason;DirectDetail=Detail;DirectDetailValue=DetailValue;
        // A shortcut never publishes a partial route. Restart the proven
        // iterative solver from the exact same untouched initial bands.
        Path->Frames.SetNum(1);Path->NominalRadii.SetNum(1);Frame=0;
        DirectInner.Reset();DirectOuter.Reset();DirectTarget.Reset();Next.Reset();
        NearBodies.Reset();NearCrossEdges.Reset();LinkMayTouchTerrain.Reset();ClearMovementEnvelope.Reset();
        RequiredChunks.Reset();RememberPathChunks(Inner);RememberPathChunks(Outer);
        Stage=++DirectContractionIndex<int32(UE_ARRAY_COUNT(DirectContractionScales))?EStage::DirectInner:EStage::BeginFrame;
    }
    float DirectContraction() const
    {return DirectContractionScales[FMath::Clamp(DirectContractionIndex,0,int32(UE_ARRAY_COUNT(DirectContractionScales))-1)];}
    void RetryLocalOrFinish()
    {
        if(!LocalMotion){LocalMotion=true;Stage=EStage::BeginFrame;}
        else Stage=EStage::Finish;
    }
    void Step()
    {
        switch(Stage)
        {
        case EStage::Inner:
            Failure=TEXT("InnerPlacement");
            Stage=SolveBand(CandidateRadius,CandidatePhase,TArray<FVector>(),Inner)?EStage::Outer:EStage::Failed;
            if(Stage==EStage::Outer)RememberPathChunks(Inner);
            break;
        case EStage::Outer:
            Failure=TEXT("OuterPlacement");
            Stage=SolveBand(CandidateRadius+RankGap,CandidatePhase+.5f,Inner,Outer)?EStage::Initial:EStage::Failed;
            if(Stage==EStage::Initial)RememberPathChunks(Outer);
            break;
        case EStage::Initial:
        {
            Path=MakeShared<FRogueShieldRingPath>();Path->RingStarts={0,Inner.Num()};Path->RingCounts={Inner.Num(),Outer.Num()};
            TArray<FVector> Initial=Inner;Initial.Append(Outer);Failure=TEXT("InitialShape");
            if(Initial.Num()>RogueEnemyFormations::RingReservationCount(Width,Body,Aspect)||
                Initial.Num()>Mode->GetShieldRingPopulationLimit()-Mode->Enemies.Num()||!Shape(Initial,*Path))
            {Stage=EStage::Failed;break;}
            Path->Frames.Add(Initial);Path->NominalRadii.Add(Fit(Initial,*Path));Number=Initial.Num();
            NextId.SetNumUninitialized(Number);PrevId.SetNumUninitialized(Number);SecondId.SetNumUninitialized(Number);Band.SetNumUninitialized(Number);
            for(int32 I=0;I<Number;++I){NextId[I]=Path->NextSlot(I);PrevId[I]=Path->PreviousSlot(I);SecondId[I]=Path->NextSlot(NextId[I]);Band[I]=Path->RingForSlot(I);}
            Stage=EStage::DirectInner;break;
        }
        case EStage::DirectInner:
            if(!SolveBand(CandidateRadius*DirectContraction(),CandidatePhase,TArray<FVector>(),DirectInner,Inner.Num(),false,-.025f))
                AbandonDirect(TEXT("TargetInner"));
            else {RememberPathChunks(DirectInner);Stage=EStage::DirectOuter;}
            break;
        case EStage::DirectOuter:
            if(!SolveBand((CandidateRadius+RankGap)*DirectContraction(),CandidatePhase+.5f,DirectInner,DirectOuter,Outer.Num(),false,-.025f))
                AbandonDirect(TEXT("TargetOuter"));
            else {RememberPathChunks(DirectOuter);Stage=EStage::DirectSetup;}
            break;
        case EStage::DirectSetup:
        {
            DirectTarget=DirectInner;DirectTarget.Append(DirectOuter);
            if(!Shape(DirectTarget,*Path)){AbandonDirect(TEXT("TargetShape"));break;}
            if(Visible(DirectTarget,0,Inner.Num())<3||Visible(DirectTarget,Inner.Num(),Outer.Num())<3)
            {AbandonDirect(TEXT("TargetVisibility"));break;}
            float Longest=0.f;
            for(int32 I=0;I<Number;++I)Longest=FMath::Max(Longest,float(FVector::Dist2D(Path->Frames[0][I],DirectTarget[I])));
            DirectSteps=FMath::Max(1,FMath::CeilToInt(Longest/5.95f));
            if(DirectSteps>120){AbandonDirect(TEXT("TargetTravel"));break;}
            DirectStep=1;Stage=EStage::DirectFrame;break;
        }
        case EStage::DirectFrame:
            Next.SetNumUninitialized(Number);
            for(int32 I=0;I<Number;++I)Next[I]=FMath::Lerp(Path->Frames[0][I],DirectTarget[I],float(DirectStep)/DirectSteps);
            BuildFrameBroadPhase(false);Index=0;Stage=EStage::DirectTravel;break;
        case EStage::DirectTravel:
        {
            const int32 I=Index++;
            if(!FrameGround(I,Next[I])||(!IsInsideClearEnvelope(I,Next[I])&&!ClearTravel(Path->Frames.Last()[I],Next[I]))){AbandonDirect(TEXT("TravelGround"));break;}
            if(Index==Number)Stage=EStage::DirectValidate;break;
        }
        case EStage::DirectValidate:
            if(!ValidateMotion()){AbandonDirect(TEXT("TravelShape"));break;}
            RememberPathChunks(Next);Path->NominalRadii.Add(Fit(Next,*Path));Path->Frames.Add(MoveTemp(Next));
            if(DirectStep++==DirectSteps){DirectResult=TEXT("Delivered");Stage=EStage::Finish;}
            else Stage=EStage::DirectFrame;
            break;
        case EStage::BeginFrame:
            if(Frame>=120){Stage=EStage::Finish;break;}
            Next=Path->Frames.Last();Pass=Index=Blend=0;BuildFrameBroadPhase();
            Stage=LocalMotion?EStage::Local:EStage::Predict;break;
        case EStage::Predict:
        {
            const int32 I=Index++;const auto& Old=Path->Frames.Last();
            const FVector Inward=(Center-Old[I]).GetSafeNormal2D(),Tangent(-Inward.Y,Inward.X,0.f);
            const FVector Delta=(Inward*5.f+Tangent*3.f+((Old[PrevId[I]]+Old[NextId[I]])*.5f-Old[I]).GetClampedToMaxSize(.5f)).GetClampedToMaxSize(6.f);
            const FVector P=ResolveFrameMove(I,Old[I]+Delta);
            if(FVector::DistSquared2D(P,Old[I])<=36.01f&&FrameGround(I,P)&&FVector::DistSquared2D(P,Center)>FMath::Square(240.f))Next[I]=P;
            if(Index==Number){Index=0;Stage=EStage::Adjacent;}break;
        }
        case EStage::Adjacent:
        {
            const int32 A=Pass%2?Number-1-Index:Index;++Index;
            const bool TerrainLink=FVector::Dist2D(Next[A],Next[NextId[A]])>2.f*Body+40.f&&
                RogueEnemyFormations::IsRingLinkSealed(Mode,Next[A],Next[NextId[A]],Body);
            Separate(Pass%2?NextId[A]:A,Pass%2?A:NextId[A],Minimum+.2f,TerrainLink?2.f*Maximum-.2f:Maximum-.2f);
            Separate(Pass%2?SecondId[A]:A,Pass%2?A:SecondId[A],2.f*(Body+24.f)+6.2f,MAX_flt);
            if(Index==Number){Index=0;Stage=EStage::Pairs;}break;
        }
        case EStage::Pairs:
        {
            const int32 A=Index++;
            for(int32 B:NearBodies[A])if(B>A&&FVector::DistSquared2D(Next[A],Next[B])<FMath::Square(Minimum+.2f))
                Separate(Pass%2?B:A,Pass%2?A:B,Minimum+.2f,MAX_flt);
            if(Index==Number){Index=0;PassRadii=Fit(Next,*Path);Stage=EStage::Radii;}break;
        }
        case EStage::Radii:
        {
            const int32 I=Index++;const float R=Band[I]==0?float(PassRadii.X):float(PassRadii.Y),Limit=Tolerance(R)-.2f;
            const FVector Ray=Next[I]-Center;const float Clamped=FMath::Clamp(float(Ray.Size2D()),R-Limit,R+Limit);
            if(!FMath::IsNearlyEqual(float(Ray.Size2D()),Clamped,.01f))Relocate(I,Center+Ray.GetSafeNormal2D()*Clamped);
            if(Index==Number){Index=0;Stage=++Pass<12?EStage::Adjacent:EStage::Blend;}break;
        }
        case EStage::Local:
            MoveLocalActor((Frame+Pass)%2?Number-1-Index:Index);
            if(++Index==Number){Index=0;if(++Pass==2)Stage=EStage::Blend;}break;
        case EStage::Blend:
        {
            const auto& Old=Path->Frames.Last();
            if(!ValidateMotion())
            {
                for(int32 I=0;I<Number;++I)Next[I]=FMath::Lerp(Old[I],Next[I],.5f);
                if(++Blend==8)RetryLocalOrFinish();break;
            }
            float Moved=0.f;for(int32 I=0;I<Number;++I)Moved+=FVector::Dist2D(Old[I],Next[I]);
            if(Moved<.05f){RetryLocalOrFinish();break;}
            RememberPathChunks(Next);Path->NominalRadii.Add(Fit(Next,*Path));Path->Frames.Add(MoveTemp(Next));++Frame;Stage=EStage::BeginFrame;break;
        }
        case EStage::Finish:
            Failure=TEXT("ApproachVisibility");
            // Every stored frame has already passed terrain, shape and motion
            // validation. Visibility depends on the current hero, not the old
            // forecast: Commit still requires three visible members in each
            // final band before publication; otherwise this proof may be cached.
            Stage=Path.IsValid()&&Path->Frames.Num()>1?EStage::Ready:EStage::Failed;
            break;
        default:break;
        }
    }
    void Advance(double Deadline)
    {
        const double Started=FPlatformTime::Seconds();++Slices;
        do
        {
            const EStage PreviousStage=Stage;const double StepStart=FPlatformTime::Seconds();Step();
            const double Elapsed=FPlatformTime::Seconds()-StepStart;
            if(PreviousStage==EStage::Inner||PreviousStage==EStage::Outer||PreviousStage==EStage::DirectInner||PreviousStage==EStage::DirectOuter)BandSeconds+=Elapsed;
            else if(PreviousStage>=EStage::DirectSetup&&PreviousStage<=EStage::DirectValidate)DirectSeconds+=Elapsed;
            else if(PreviousStage==EStage::Local)LocalSeconds+=Elapsed;
            else if(PreviousStage==EStage::Blend||PreviousStage==EStage::Initial)ValidationSeconds+=Elapsed;
            else PbdSeconds+=Elapsed;
        }while(Stage!=EStage::Failed&&Stage!=EStage::Ready&&FPlatformTime::Seconds()<Deadline);
        CpuSeconds+=FPlatformTime::Seconds()-Started;
    }
    bool ContainsHero(FVector CurrentHero) const
    {
        // The captured circular anchor is fixed; a moving player must still be
        // inside both complete ranks when the transaction actually commits.
        bool Inside=false;
        for(int32 I=0,J=Inner.Num()-1;I<Inner.Num();J=I++)
        {
            const FVector A=Inner[I],B=Inner[J];
            if((A.Y>CurrentHero.Y)!=(B.Y>CurrentHero.Y)&&
                CurrentHero.X<(B.X-A.X)*(CurrentHero.Y-A.Y)/(B.Y-A.Y)+A.X)Inside=!Inside;
        }
        return Inside;
    }
    bool FitsCurrentView(FVector CurrentHero) const
    {
        // Only a cheap rejection filter. A promising cached proof still passes
        // the complete current-world transaction before creating any actors.
        if(!ContainsHero(CurrentHero))return false;
        for(const FVector& P:Path->Frames[0])
            if(!RogueEnemyFormations::RingFootprintOutsideView(P-CurrentHero,Width,Aspect))return false;
        return VisibleFrom(Path->Frames.Last(),0,Inner.Num(),CurrentHero)>=3&&
            VisibleFrom(Path->Frames.Last(),Inner.Num(),Outer.Num(),CurrentHero)>=3;
    }
    bool CanRetryCommit() const
    {
        return FCString::Strcmp(StaleReason,TEXT("Containment"))==0||
            FCString::Strcmp(StaleReason,TEXT("Offscreen"))==0||
            FCString::Strcmp(StaleReason,TEXT("Visibility"))==0||
            FCString::Strcmp(StaleReason,TEXT("Occupied"))==0;
    }
    TSharedPtr<const FRogueShieldRingPath> Commit(FVector CurrentHero)
    {
        Failure=TEXT("StalePlacement");StaleReason=TEXT("None");
        if(!ContainsHero(CurrentHero)){StaleReason=TEXT("Containment");return nullptr;}
        if(Path->Frames[0].Num()>Mode->GetShieldRingPopulationLimit()-Mode->Enemies.Num())
        {StaleReason=TEXT("Capacity");return nullptr;}
        Occupants.Reset();OccupantRadii.Reset();
        // Ambient enemies already flow through other actors with ordinary
        // separation. Only actual solid shield bodies may gate this scheduled
        // enclosure; no ambient actor is relocated, removed or replaced.
        for(const ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy)&&Enemy->BlocksPlayerMovement())
        {Occupants.Add(Enemy->GetActorLocation());OccupantRadii.Add(Enemy->CollisionRadius);}
        for(const FVector& P:Path->Frames[0])
            if(!Ground(P)){StaleReason=TEXT("Ground");return nullptr;}
        for(const FVector& P:Path->Frames[0])
        {
            if(!RogueEnemyFormations::RingFootprintOutsideView(P-CurrentHero,Width,Aspect))
            {StaleReason=TEXT("Offscreen");return nullptr;}
        }
        Hero=CurrentHero;
        if(Visible(Path->Frames.Last(),0,Inner.Num())<3||Visible(Path->Frames.Last(),Inner.Num(),Outer.Num())<3)
        {StaleReason=TEXT("Visibility");return nullptr;}
        for(const FVector& P:Path->Frames[0])
            if(Occupied(P)){StaleReason=TEXT("Occupied");return nullptr;}
        Path->AnchorOffset=Center-CurrentHero;
        for(auto& Points:Path->Frames)for(FVector& P:Points)P-=Center;
        Failure=TEXT("Delivered");return Path;
    }

};

struct FCachedPlan
{
    TSharedPtr<FPlanner> Proof;
    float CapturedAt=0.f;
    int32 Attempt=0;
};

struct FSearchState
{
    FGuid RunId;
    float Width=0.f,Aspect=0.f,Body=0.f;
    int32 Seed=0,Next=0;
    TWeakObjectPtr<ARogueArena> Arena;
    FIntPoint Origin=FIntPoint::ZeroValue;
    TSharedPtr<FPlanner> Job;
    TArray<FCachedPlan> CachedPlans;
    int32 CachedCursor=0;
    float LastCachedCommitTime=-MAX_flt;
    FVector LastHero=FVector::ZeroVector,ObservedVelocity=FVector::ZeroVector;
    float LastSampleTime=-1.f,JobStartedTime=0.f,ExpectedPlanSeconds=2.f;
};
TMap<TWeakObjectPtr<ARogueGameMode>,TMap<int32,FSearchState>> Searches;

}

int32 RogueEnemyFormations::RingReservationCount(float Width,float BodyRadius,float Aspect)
{
    // A terrain contour has more perimeter than its nominal circle. Reserve
    // the bounded transaction maximum; only actual committed actors spend it.
    return 360;
}

TSharedPtr<const FRogueShieldRingPath> RogueEnemyFormations::PlanTerrainRing(ARogueGameMode* Mode,FVector Hero,float Width,float BodyRadius,float Aspect,int32 OpportunityId)
{
    using namespace RogueCircularShields;
    if(!Mode||!Mode->GetWorld()||Hero.ContainsNaN()||!FMath::IsFinite(Width)||!FMath::IsFinite(Aspect)||!FMath::IsFinite(BodyRadius)||BodyRadius<=0.f||Width<100.f||Width>5000.f||Aspect<.4f)
    {
        // A bad request cancels only its own identity, leaving the other due
        // ring free to finish rather than pumping stale work indefinitely.
        if(auto* PerMode=Searches.Find(Mode))PerMode->Remove(OpportunityId);
        return nullptr;
    }
    // Terrain queries and actor reads stay on the game thread. Work continues
    // next director tick rather than blocking an entire multi-second search.
    check(IsInGameThread());
    const double Deadline=FPlatformTime::Seconds()+.003;
    for(auto It=Searches.CreateIterator();It;++It)if(!It.Key().IsValid())It.RemoveCurrent();
    ARogueArena* Arena=nullptr;TSet<FIntPoint> Loaded;
    for(TActorIterator<ARogueArena> It(Mode->GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&!It->bSanctuary)
    {Arena=*It;TArray<FIntPoint> Keys;It->GetActiveChunkKeys(Keys);for(FIntPoint Key:Keys)Loaded.Add(Key);break;}
    auto& Search=Searches.FindOrAdd(Mode).FindOrAdd(OpportunityId);
    const FIntPoint Origin=Arena?Arena->LogicalOrigin:FIntPoint::ZeroValue;
    if(Search.RunId!=Mode->RunId||Search.Seed!=Mode->RunSeed||Search.Width!=Width||Search.Aspect!=Aspect||
        Search.Body!=BodyRadius||Search.Arena.Get()!=Arena||Search.Origin!=Origin)
    {
        // An origin shift invalidates absolute planning samples, not the due
        // opportunity. Its next tick starts a fresh plan in the current world.
        Search=FSearchState();Search.RunId=Mode->RunId;Search.Seed=Mode->RunSeed;Search.Width=Width;
        Search.Aspect=Aspect;Search.Body=BodyRadius;Search.Arena=Arena;Search.Origin=Origin;
    }
    const float SampleDelta=Mode->RunTime-Search.LastSampleTime;
    if(Search.LastSampleTime>=0.f&&SampleDelta>0.f&&SampleDelta<=.15f)
    {
        const FVector Travel=Hero-Search.LastHero;
        // A teleport, rebase or unusually large dash is not a walking forecast.
        Search.ObservedVelocity=Travel.SizeSquared2D()<=FMath::Square(80.f)?
            (Travel/SampleDelta).GetClampedToMaxSize2D(600.f):FVector::ZeroVector;
    }
    else Search.ObservedVelocity=FVector::ZeroVector;
    Search.LastHero=Hero;Search.LastSampleTime=Mode->RunTime;
    const auto HasRequiredChunks=[&](const FPlanner& Proof)
    {for(FIntPoint Key:Proof.RequiredChunks)if(!Loaded.Contains(Key))return false;return true;};
    if(Search.Job&&!HasRequiredChunks(*Search.Job))Search.Job.Reset();
    Search.CachedPlans.RemoveAll([&](const FCachedPlan& Cached)
    {
        const float Age=Mode->RunTime-Cached.CapturedAt;
        return !Cached.Proof.IsValid()||Age<0.f||Age>=CachedPlanLifetime||!HasRequiredChunks(*Cached.Proof);
    });
    // Expensive, fully proved routes remain useful after the player changes
    // direction. Keep them absolute and unpublished while another candidate
    // is planned. A round-robin probe prevents one occupied route monopolizing
    // the only full cached transaction allowed for this playing frame.
    for(int32 Probe=0;Search.LastCachedCommitTime!=Mode->RunTime&&Probe<Search.CachedPlans.Num()&&
        FPlatformTime::Seconds()<Deadline;++Probe)
    {
        const int32 CachedIndex=(Search.CachedCursor+Probe)%Search.CachedPlans.Num();
        const FCachedPlan Cached=Search.CachedPlans[CachedIndex];
        if(!Cached.Proof->FitsCurrentView(Hero))continue;
        Search.CachedCursor=(CachedIndex+1)%Search.CachedPlans.Num();Search.LastCachedCommitTime=Mode->RunTime;
        Cached.Proof->Loaded=Loaded;
        const auto CachedResult=Cached.Proof->Commit(Hero);
        if(CachedResult.IsValid())
        {
            const FVector Error=Hero-Cached.Proof->ForecastHero;
            if(FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueNativeAutomation")))
                UE_LOG(LogTemp,Display,TEXT("Offscreen shield cached reuse seed=%d opportunity=%d attempt=%d age=%.2f members=%d frames=%d forecast_error=(%.1f,%.1f)"),
                    Mode->RunSeed,OpportunityId,Cached.Attempt,Mode->RunTime-Cached.CapturedAt,CachedResult->Frames[0].Num(),CachedResult->Frames.Num(),Error.X,Error.Y);
            Search.Job.Reset();Search.CachedPlans.Reset();Search.CachedCursor=0;
            return CachedResult;
        }
        if(!Cached.Proof->CanRetryCommit())Search.CachedPlans.RemoveAt(CachedIndex);
        break;
    }
    if(!Search.Job)
    {
        Search.Job=MakeShared<FPlanner>();auto& Planner=*Search.Job;
        Planner.Mode=Mode;Planner.Arena=Arena;
        // Forecast only the search location while motion proof spans frames.
        // Commit still proves containment, full-sprite exclusion and approach
        // against the actual current hero; a turn or stop invalidates the trial.
        const FVector Forecast=(Search.ObservedVelocity*Search.ExpectedPlanSeconds).GetClampedToMaxSize2D(Width*.75f);
        Planner.Hero=Planner.Center=Planner.ForecastHero=Hero+Forecast;Search.JobStartedTime=Mode->RunTime;
        Planner.Width=Width;Planner.Aspect=Aspect;Planner.Body=BodyRadius;
        Planner.Minimum=2.f*BodyRadius+2.f;Planner.Maximum=RingShoulderSpacing(BodyRadius);
        // Moving ambient enemies use soft separation, rather than acting as
        // permanent terrain. Actual solid shield bodies constrain both the
        // draft and a fresh occupancy check at the spawn transaction.
        for(const ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy)&&Enemy->BlocksPlayerMovement())
        {Planner.Occupants.Add(Enemy->GetActorLocation());Planner.OccupantRadii.Add(Enemy->CollisionRadius);}
        const FVector Offsets[]={FVector::ZeroVector,FVector(96,0,0),FVector(-96,0,0),FVector(0,96,0),FVector(0,-96,0),
            FVector(160,160,0),FVector(-160,160,0),FVector(160,-160,0),FVector(-160,-160,0),FVector(192,0,0),FVector(-192,0,0),FVector(0,192,0),FVector(0,-192,0)};
        const float ExtraRadii[]={0.f,80.f,160.f,240.f};
        const int32 BalancedCount=Arena?16:4,LegacyCount=Arena?20:4,PriorityCount=BalancedCount+LegacyCount;
        const int32 CandidateCount=PriorityCount+UE_ARRAY_COUNT(Offsets)*UE_ARRAY_COUNT(ExtraRadii)*4;
        const int32 Candidate=Search.Next++%CandidateCount;
        if(Candidate<BalancedCount)
        {
            // Sprite elevation makes the forbidden foot rectangle asymmetric.
            // Centering the circle on that exact rectangle saves radius without
            // changing the hero-centered analytic helper or clipping any art.
            const float Depth=RogueWorldProjection::Down().Size2D();
            const FVector Bias=RogueWorldProjection::Down().GetSafeNormal2D()*(42.f/Depth);
            const float Base=FMath::Sqrt(FMath::Square(Width*.5f+60.f)+FMath::Square((Width*.5f/Aspect+65.f)/Depth))+16.f;
            Planner.Center=Planner.Hero+Bias+Offsets[5+Candidate%4];
            Planner.CandidateRadius=Base+(Arena?80.f:160.f);Planner.CandidatePhase=Arena?float(Candidate/4)*.25f:.25f;
        }
        else if(Arena&&Candidate-BalancedCount<16)
        {
            const int32 Legacy=Candidate-BalancedCount;
            Planner.Center=Planner.Hero+Offsets[5+Legacy%4];Planner.CandidateRadius=RingInitialRadius(Width,Aspect)+80.f;
            Planner.CandidatePhase=float(Legacy/4)*.25f;
        }
        else if(Candidate<PriorityCount)
        {Planner.Center=Planner.Hero+Offsets[5+Candidate-BalancedCount-(Arena?16:0)];Planner.CandidateRadius=RingInitialRadius(Width,Aspect)+160.f;Planner.CandidatePhase=.25f;}
        else
        {
            const int32 Choice=Candidate-PriorityCount;Planner.Center=Planner.Hero+Offsets[Choice%UE_ARRAY_COUNT(Offsets)];
            Planner.CandidateRadius=RingInitialRadius(Width,Aspect)+ExtraRadii[Choice/(4*UE_ARRAY_COUNT(Offsets))];
            Planner.CandidatePhase=float((Choice/UE_ARRAY_COUNT(Offsets))%4)*.25f;
        }
    }
    auto Job=Search.Job;Job->Loaded=MoveTemp(Loaded);
    if(Job->Stage!=FPlanner::EStage::Ready&&FPlatformTime::Seconds()<Deadline)Job->Advance(Deadline);
    if(Job->Stage!=FPlanner::EStage::Ready&&Job->Stage!=FPlanner::EStage::Failed)return nullptr;
    TSharedPtr<const FRogueShieldRingPath> Result;
    const float PlanSeconds=Mode->RunTime-Search.JobStartedTime;
    if(Job->Path.IsValid()&&Job->Path->Frames.Num()>12&&PlanSeconds>0.f&&PlanSeconds<10.f)
        Search.ExpectedPlanSeconds=FMath::Clamp(FMath::Lerp(Search.ExpectedPlanSeconds,PlanSeconds,.7f),.05f,6.f);
    if(Job->Stage==FPlanner::EStage::Ready)
    {
        Result=Job->Commit(Hero);
        if(!Result.IsValid()&&Job->CanRetryCommit())
        {
            if(Search.CachedPlans.Num()>=MaximumCachedPlans)Search.CachedPlans.RemoveAt(0);
            Search.CachedPlans.Add({Job,Mode->RunTime,Search.Next});
            const FVector Error=Hero-Job->ForecastHero;
            if(FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueNativeAutomation")))
                UE_LOG(LogTemp,Display,TEXT("Offscreen shield cache capture seed=%d opportunity=%d attempt=%d cached=%d reason=%s forecast_error=(%.1f,%.1f)"),
                    Mode->RunSeed,OpportunityId,Search.Next,Search.CachedPlans.Num(),Job->StaleReason,Error.X,Error.Y);
        }
    }
    const FVector ForecastError=Hero-Job->ForecastHero;
    if(FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueNativeAutomation")))
        UE_LOG(LogTemp,Display,TEXT("Offscreen shield plan seed=%d opportunity=%d at=(%.0f,%.0f) attempt=%d success=%d members=%d frames=%d cpu_ms=%.2f band_ms=%.2f pbd_ms=%.2f local_ms=%.2f validation_ms=%.2f direct_ms=%.2f direct=%s direct_contraction=%.3f direct_detail=%s direct_value=%.2f initial_members=%d/%d slices=%d radius=%.1f offset=(%.0f,%.0f) reason=%s detail=%s stale=%s plan_seconds=%.2f forecast_seconds=%.2f forecast_error=(%.1f,%.1f) direct_trials=%s"),
            Mode->RunSeed,OpportunityId,Hero.X,Hero.Y,Search.Next,Result.IsValid()?1:0,
            Result.IsValid()?Result->Frames[0].Num():0,Job->Path.IsValid()?Job->Path->Frames.Num():0,Job->CpuSeconds*1000.,Job->BandSeconds*1000.,Job->PbdSeconds*1000.,Job->LocalSeconds*1000.,Job->ValidationSeconds*1000.,Job->DirectSeconds*1000.,Job->DirectResult,Job->DirectContraction(),Job->DirectDetail,Job->DirectDetailValue,Job->Inner.Num(),Job->Outer.Num(),Job->Slices,Job->CandidateRadius,Job->Center.X-Job->Hero.X,Job->Center.Y-Job->Hero.Y,Job->Failure,Job->Detail,Job->StaleReason,PlanSeconds,Search.ExpectedPlanSeconds,ForecastError.X,ForecastError.Y,*Job->DirectTrials);
    Search.Job.Reset();
    if(Result.IsValid()){Search.CachedPlans.Reset();Search.CachedCursor=0;}
    return Result;
}

bool RogueEnemyFormations::IsTerrainRingPlanPending(ARogueGameMode* Mode,int32 OpportunityId)
{
    const auto* PerMode=RogueCircularShields::Searches.Find(Mode);
    const auto* Search=PerMode?PerMode->Find(OpportunityId):nullptr;
    return Search&&Search->Job.IsValid();
}

int32 RogueEnemyFormations::GetCachedTerrainRingPlanCount(ARogueGameMode* Mode,int32 OpportunityId)
{
    const auto* PerMode=RogueCircularShields::Searches.Find(Mode);
    const auto* Search=PerMode?PerMode->Find(OpportunityId):nullptr;
    return Search?Search->CachedPlans.Num():0;
}

void RogueEnemyFormations::CancelTerrainRingPlans(ARogueGameMode* Mode)
{
    RogueCircularShields::Searches.Remove(Mode);
}
