#include "RogueWaterTerrain.h"
#include "RogueArena.h"
#include "RogueExpedition.h"

namespace RogueWaterTerrain
{
namespace
{
constexpr double Period=ARogueArena::ChunkSize;
constexpr double Clearance=.02;
struct FBank { double Left,Right,Bottom,Top; };
template<typename F> void Banks(FVector A,FVector B,float Radius,int32 Seed,F Visit)
{
    const double R=FMath::Max(0.f,Radius);
    const int32 MinX=FMath::FloorToInt((FMath::Min(A.X,B.X)-R+Period*.5)/Period)-1;
    const int32 MaxX=FMath::FloorToInt((FMath::Max(A.X,B.X)+R+Period*.5)/Period)+1;
    const int32 MinY=FMath::FloorToInt((FMath::Min(A.Y,B.Y)-R)/Period)-1;
    const int32 MaxY=FMath::FloorToInt((FMath::Max(A.Y,B.Y)+R)/Period);
    for(int32 X=MinX;X<=MaxX;++X)
    {
        if(!HasRiver(X,Seed))continue;
        const double Center=X*Period+RiverOffset(X,Seed);
        if(Center+HalfWidth+R<FMath::Min(A.X,B.X)||Center-HalfWidth-R>FMath::Max(A.X,B.X))continue;
        for(int32 Y=MinY;Y<=MaxY;++Y)
        {
            TArray<FBank,TInlineAllocator<16>> Wet;
            Wet.Add({Center-HalfWidth-R,Center+HalfWidth+R,Y*Period+BridgeHalfWidth-R,(Y+1)*Period-BridgeHalfWidth+R});
            // Raised stone site platforms already visibly cover the water. Their
            // dry footprint is part of the same geometry, preserving reachable sites.
            for(int32 SY=Y;SY<=Y+1;++SY)
            {
                ERogueWorldSite Kind;FVector P;
                if(!URogueExpedition::DescribeSite(FIntPoint(X,SY),Kind,P))continue;
                P+=FVector(X*Period,SY*Period,0);
                const double HX=(URogueExpedition::IsTrial(Kind)?360.:160.)-R;
                const double HY=(URogueExpedition::IsTrial(Kind)?360.:142.5)-R;
                if(HX<=0||HY<=0)continue;
                const FBank Dry{P.X-HX,P.X+HX,P.Y-HY,P.Y+HY};
                TArray<FBank,TInlineAllocator<16>> Remaining;
                for(const FBank& W:Wet)
                {
                    const double L=FMath::Max(W.Left,Dry.Left),RR=FMath::Min(W.Right,Dry.Right);
                    const double Bottom=FMath::Max(W.Bottom,Dry.Bottom),Top=FMath::Min(W.Top,Dry.Top);
                    if(L>=RR||Bottom>=Top){Remaining.Add(W);continue;}
                    if(W.Left<L)Remaining.Add({W.Left,L,W.Bottom,W.Top});
                    if(RR<W.Right)Remaining.Add({RR,W.Right,W.Bottom,W.Top});
                    if(W.Bottom<Bottom)Remaining.Add({L,RR,W.Bottom,Bottom});
                    if(Top<W.Top)Remaining.Add({L,RR,Top,W.Top});
                }
                Wet=MoveTemp(Remaining);
            }
            for(const FBank& W:Wet)Visit(W);
        }
    }
}
bool Contains(const FBank& B,FVector P)
{return P.X>=B.Left&&P.X<=B.Right&&P.Y>=B.Bottom&&P.Y<=B.Top;}
bool HitBank(FVector A,FVector D,const FBank& B,double& Time,FVector& Normal)
{
    double Enter=0.,Exit=1.;FVector N=FVector::ZeroVector;
    for(int32 Axis=0;Axis<2;++Axis)
    {
        const double P=Axis?A.Y:A.X,V=Axis?D.Y:D.X,Min=Axis?B.Bottom:B.Left,Max=Axis?B.Top:B.Right;
        if(FMath::Abs(V)<1.e-9){if(P<Min||P>Max)return false;continue;}
        double Near=(Min-P)/V,Far=(Max-P)/V;double Sign=-1.;
        if(Near>Far){Swap(Near,Far);Sign=1.;}
        if(Near>=Enter){Enter=Near;N=Axis?FVector(0,Sign,0):FVector(Sign,0,0);}
        Exit=FMath::Min(Exit,Far);if(Enter>Exit)return false;
    }
    if(Exit<=0.||Enter>=1.||N.IsNearlyZero())return false;
    Time=FMath::Max(0.,Enter);Normal=N;return true;
}
bool FirstHit(FVector A,FVector B,float Radius,int32 Seed,double& Time,FVector& Normal,FBank* Bank=nullptr)
{
    Time=1.;bool Found=false;
    Banks(A,B,Radius,Seed,[&](const FBank& Candidate)
    {
        double T;FVector N;
        if(HitBank(A,B-A,Candidate,T,N)&&T<Time){Time=T;Normal=N;Found=true;if(Bank)*Bank=Candidate;}
    });return Found;
}
}
bool HasRiver(int32 Column,int32 Seed)
{return ((Column%7)+7)%7==int32(ARogueArena::ChunkSeed(FIntPoint(0,0),Seed^0x4b179)%7);}
double RiverOffset(int32 Column,int32 Seed)
{return (ARogueArena::ChunkSeed(FIntPoint(Column,0),Seed)&1)?360.:-360.;}
bool IsBlocked(FVector Position,float Radius,int32 Seed)
{
    if(Position.ContainsNaN())return true;
    bool Blocked=false;Banks(Position,Position,Radius,Seed,[&](const FBank& B){Blocked|=Contains(B,Position);});return Blocked;
}
FVector NearestLand(FVector Position,float Radius,int32 Seed)
{
    FVector Best=Position;double BestDistance=DBL_MAX;
    Banks(Position,Position,Radius,Seed,[&](const FBank& B)
    {
        if(!Contains(B,Position))return;
        const FVector Candidates[]={FVector(B.Left-Clearance,Position.Y,0),FVector(B.Right+Clearance,Position.Y,0),
            FVector(Position.X,B.Bottom-Clearance,0),FVector(Position.X,B.Top+Clearance,0)};
        for(const FVector& Candidate:Candidates)
        {
            const double Distance=FVector::DistSquared2D(Position,Candidate);
            if(Distance<BestDistance&&!IsBlocked(Candidate,Radius,Seed)){Best=Candidate;BestDistance=Distance;}
        }
    });Best.Z=0;return Best;
}
bool IsSegmentClear(FVector From,FVector To,float Radius,int32 Seed)
{
    if(IsBlocked(From,Radius,Seed)||IsBlocked(To,Radius,Seed))return false;
    double Time;FVector Normal;return !FirstHit(From,To,Radius,Seed,Time,Normal);
}
FVector ResolveSegment(FVector From,FVector To,float Radius,int32 Seed)
{
    FVector Position=NearestLand(From,Radius,Seed),Remaining=To-From;Remaining.Z=0;
    for(int32 Slide=0;Slide<3&&!Remaining.IsNearlyZero();++Slide)
    {
        double Time;FVector Normal;
        if(!FirstHit(Position,Position+Remaining,Radius,Seed,Time,Normal))return NearestLand(Position+Remaining,Radius,Seed);
        Position+=Remaining*Time+Normal*Clearance;Remaining*=1.-Time;
        Remaining-=Normal*FVector::DotProduct(Remaining,Normal);
    }
    return Position;
}
FVector SteeringTarget(FVector From,FVector Goal,float Radius,int32 Seed)
{
    Goal=NearestLand(Goal,Radius,Seed);
    double Time;FVector Normal;
    if(!FirstHit(From,Goal,Radius,Seed,Time,Normal))return Goal;
    const FVector Hit=FMath::Lerp(From,Goal,Time);
    const int32 Column=FMath::FloorToInt((Hit.X+Period*.5)/Period);
    const double Center=Column*Period+RiverOffset(Column,Seed);
    // Inside a crossing, finish toward the destination's bank. Choosing the
    // opposite side of the current position would reverse at the river center
    // whenever a diagonal destination still clips the water past the bridge.
    if(FMath::Abs(From.X-Center)<HalfWidth+Radius+18.)
    {
        const double GoalSide=Goal.X<Center?-1.:1.;
        const FVector Exit(Center+GoalSide*(HalfWidth+Radius+18.),FMath::RoundToDouble(From.Y/Period)*Period,0);
        if(IsSegmentClear(From,Exit,Radius,Seed))return Exit;
    }
    const double Side=From.X<Center?-1.:1.;
    const double NearX=Center+Side*(HalfWidth+Radius+18.),FarX=Center-Side*(HalfWidth+Radius+18.);
    const double LowerBridge=FMath::FloorToDouble(Hit.Y/Period)*Period;
    const double BridgeY[]={LowerBridge,LowerBridge+Period};
    FVector Entry=From,Exit=From;double Best=DBL_MAX;
    for(double Y:BridgeY)
    {
        const FVector A(NearX,Y,0),B(FarX,Y,0);
        const double Cost=FVector::Dist2D(From,A)+FVector::Dist2D(A,B)+FVector::Dist2D(B,Goal);
        if(Cost<Best){Best=Cost;Entry=A;Exit=B;}
    }
    // Cross only after reaching the approach; re-evaluation naturally chooses the exit.
    return IsSegmentClear(From,Exit,Radius,Seed)?Exit:Entry;
}
}
