#pragma once
#include "CoreMinimal.h"
#include "RoguePowerScrollMarkerLayout.h"

struct FRoguePowerScrollMarkerInput
{
    int64 Id=0;
    FVector2D Target=FVector2D::ZeroVector;
    float Extent=62.f;
};
struct FRoguePowerScrollMarkerVisual
{
    int64 Id=0;
    FVector2D Center=FVector2D::ZeroVector,Direction=FVector2D::ZeroVector;
    FBox2D Bounds=FBox2D(ForceInit);
    double PathAngle=0.;
    float Extent=62.f,Opacity=0.f;
};

// Reward-ID keyed presentation only. It never moves or acquires a world reward.
struct FRoguePowerScrollMarkerMotion
{
    struct FState{double Angle=0;float Opacity=0;bool bOffscreen=false,bInitialized=false;};
    TMap<int64,FState> States;
    TArray<FRoguePowerScrollMarkerVisual> Visuals;
    FGuid RunId;
    uint64 LastDrawFrame=0;
    void Reset(){States.Reset();Visuals.Reset();RunId.Invalidate();LastDrawFrame=0;}
    void Update(const TArray<FRoguePowerScrollMarkerInput>& Inputs,const FBox2D& View,const TArray<FBox2D>& HUD,float DeltaSeconds)
    {
        Visuals.Reset();TSet<int64> Present;
        struct FGoal{FRoguePowerScrollMarkerInput Input;double Angle;};TArray<FGoal> Goals;
        for(const auto& Input:Inputs)
        {
            Present.Add(Input.Id);FState& State=States.FindOrAdd(Input.Id);
            const double Angle=FMath::Atan2(Input.Target.Y-View.GetCenter().Y,Input.Target.X-View.GetCenter().X);
            const double Interior=FMath::Min(FMath::Min(Input.Target.X-View.Min.X,View.Max.X-Input.Target.X),FMath::Min(Input.Target.Y-View.Min.Y,View.Max.Y-Input.Target.Y));
            if(!State.bInitialized){State.Angle=Angle;State.bOffscreen=Interior<0;State.bInitialized=true;}
            // A visible edge-hover cannot flicker between two states every frame.
            if(Interior>14)State.bOffscreen=false;else if(Interior<-10)State.bOffscreen=true;
            if(State.Opacity<=.001f&&State.bOffscreen)State.Angle=Angle;
            State.Opacity=FMath::FInterpConstantTo(State.Opacity,State.bOffscreen?1.f:0.f,FMath::Max(0.f,DeltaSeconds),8.f);
            if(State.Opacity>.001f||State.bOffscreen)Goals.Add({Input,Angle});
        }
        for(auto It=States.CreateIterator();It;++It)if(!Present.Contains(It.Key()))It.RemoveCurrent();
        Goals.Sort([](const FGoal& A,const FGoal& B){return A.Input.Id<B.Input.Id;});
        // A small local fan separates coincident destinations. Stable reward order
        // prevents sides from swapping when projected bearings differ by a pixel.
        for(int32 Pass=0;Pass<12;++Pass)for(int32 A=0;A<Goals.Num();++A)for(int32 B=A+1;B<Goals.Num();++B)
        {
            const double Delta=RoguePowerScrollMarkerLayout::WrapAngle(Goals[B].Angle-Goals[A].Angle);
            FVector2D PA,PB;
            if(!RoguePowerScrollMarkerLayout::Point(Goals[A].Angle,View,62,HUD,PA)||!RoguePowerScrollMarkerLayout::Point(Goals[B].Angle,View,62,HUD,PB))continue;
            const double Needed=(Goals[A].Input.Extent+Goals[B].Input.Extent)*.707107+12.;
            if(FVector2D::Distance(PA,PB)>=Needed||FMath::Abs(Delta)>.9)continue;
            const double Radius=FMath::Max(140.,FVector2D::Distance((PA+PB)*.5,View.GetCenter()));
            const double Nudge=FMath::Clamp((Needed-FVector2D::Distance(PA,PB))/(Radius*2.),0.,.06);
            Goals[A].Angle-=Nudge;Goals[B].Angle+=Nudge;
        }
        const double Blend=1.-FMath::Exp(-FMath::Clamp(double(DeltaSeconds),0.,.1)/.085);
        for(const FGoal& Goal:Goals)
        {
            FState& State=States.FindChecked(Goal.Input.Id);
            State.Angle+=RoguePowerScrollMarkerLayout::WrapAngle(Goal.Angle-State.Angle)*Blend;
            FVector2D Center;if(!RoguePowerScrollMarkerLayout::Point(State.Angle,View,62,HUD,Center))continue;
            FRoguePowerScrollMarkerVisual& Visual=Visuals.AddDefaulted_GetRef();
            Visual.Id=Goal.Input.Id;Visual.Center=Center;Visual.Extent=Goal.Input.Extent;Visual.Opacity=State.Opacity;Visual.PathAngle=State.Angle;
            Visual.Direction=(Goal.Input.Target-Center).GetSafeNormal();
            Visual.Bounds=FBox2D(Center-FVector2D(Visual.Extent*.5f),Center+FVector2D(Visual.Extent*.5f));
        }
    }
};
