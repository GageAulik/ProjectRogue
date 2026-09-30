#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerScrollMarkerMotion.h"
#include "Misc/AutomationTest.h"
#include "Algo/Reverse.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollMarkerMotionTest,"ProjectRogue.PowerScrolls.ContinuousMarkerMotionCornersHysteresisAndRemoval",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollMarkerMotionTest::RunTest(const FString& Parameters)
{
    const FBox2D View(FVector2D(-80,0),FVector2D(1520,900));const FVector2D Center=View.GetCenter();
    const auto HUD=RoguePowerScrollMarkerLayout::HUDReservations();
    FVector2D Previous;double LargestStep=0;
    // Dense sampling catches a discontinuity at every box tangent and screen corner,
    // including the wrap at +/-pi that used to jump between perimeter candidates.
    for(int32 I=0;I<=7200;++I)
    {
        const double Angle=-UE_PI+I*UE_TWO_PI/7200.;FVector2D P;
        if(!TestTrue(TEXT("Continuous path exists around every heading"),RoguePowerScrollMarkerLayout::Point(Angle,View,62,HUD,P)))return false;
        if(I)LargestStep=FMath::Max(LargestStep,FVector2D::Distance(P,Previous));Previous=P;
        const FBox2D Bounds(P-FVector2D(31),P+FVector2D(31));
        FVector2D Baseline;RoguePowerScrollMarkerLayout::Point(Angle,View,62,{},Baseline);
        if(FVector2D::Distance(Baseline,P)>24.01){AddError(TEXT("HUD avoidance pulled marker into the playfield"));return false;}
        if(!View.IsInsideOrOn(Bounds.Min)||!View.IsInsideOrOn(Bounds.Max)){AddError(TEXT("Continuous path left viewport"));return false;}
        const FBox2D Glyph(P-FVector2D(45.*722./906.,45.)*.5,P+FVector2D(45.*722./906.,45.)*.5);
        if(RoguePowerScrollMarkerLayout::CriticalValueRects().ContainsByPredicate([&](const FBox2D& Box){return Box.Intersect(Glyph);}))
        {AddError(FString::Printf(TEXT("Marker crosses a combat number at %.5f radians"),Angle));return false;}
    }
    TestTrue(TEXT("A twentieth-degree heading change never jumps between edge locations"),LargestStep<5.);
    FRoguePowerScrollMarkerMotion Motion;TArray<FRoguePowerScrollMarkerInput> Inputs={{1,Center+FVector2D(5000,0),62}};
    for(int32 I=0;I<30;++I)Motion.Update(Inputs,View,HUD,1.f/60.f);
    TestTrue(TEXT("A stable off-screen destination becomes fully visible"),Motion.Visuals.Num()==1&&Motion.Visuals[0].Opacity>.99f);
    Previous=Motion.Visuals[0].Center;LargestStep=0;
    for(int32 I=1;I<=720;++I)
    {
        const double Angle=I*UE_TWO_PI/720.;Inputs[0].Target=Center+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*5000;
        Motion.Update(Inputs,View,HUD,1.f/60.f);
        if(Motion.Visuals.Num()!=1){AddError(TEXT("Off-screen orbit unexpectedly hid its marker"));return false;}
        LargestStep=FMath::Max(LargestStep,FVector2D::Distance(Previous,Motion.Visuals[0].Center));Previous=Motion.Visuals[0].Center;
        TestTrue(TEXT("Arrow follows the actual destination throughout easing"),Motion.Visuals[0].Direction.Equals((Inputs[0].Target-Motion.Visuals[0].Center).GetSafeNormal(),.0001));
    }
    TestTrue(TEXT("Rendered motion advances locally rather than jumping around the perimeter"),LargestStep<35.);
    // Crossing the exact viewport edge by a few pixels should not alternate visibility.
    for(int32 I=0;I<30;++I){Inputs[0].Target=FVector2D(View.Max.X+(I%2?3:-3),Center.Y);Motion.Update(Inputs,View,HUD,1.f/60.f);}
    TestTrue(TEXT("Boundary jitter leaves an off-screen marker visible"),Motion.Visuals.Num()==1&&Motion.Visuals[0].Opacity>.99f);
    Inputs[0].Target=FVector2D(View.Max.X-30,Center.Y);
    for(int32 I=0;I<12;++I)Motion.Update(Inputs,View,HUD,1.f/60.f);
    TestTrue(TEXT("A clearly visible pickup fades its edge marker away"),Motion.Visuals.IsEmpty());
    Inputs[0].Target=Center+FVector2D(-5000,0);Motion.Update(Inputs,View,HUD,1.f/60.f);
    TestTrue(TEXT("Reappearance starts on the current side without a full-circle sweep"),Motion.Visuals.Num()==1&&Motion.Visuals[0].Center.X<Center.X);
    Motion.Update({},View,HUD,1.f/60.f);
    TestTrue(TEXT("Collecting removes the marker immediately without a lingering fade"),Motion.Visuals.IsEmpty()&&Motion.States.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollMarkerOverlapTest,"ProjectRogue.PowerScrolls.StableLocalMarkerFanAndViewportChanges",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollMarkerOverlapTest::RunTest(const FString& Parameters)
{
    const auto HUD=RoguePowerScrollMarkerLayout::HUDReservations();
    for(const FBox2D View:{FBox2D(FVector2D(-80,0),FVector2D(1520,900)),FBox2D(FVector2D(0,-90),FVector2D(1440,990))})
    {
        FRoguePowerScrollMarkerMotion Motion;TArray<FRoguePowerScrollMarkerInput> Inputs;
        for(int64 Id=1;Id<=6;++Id)Inputs.Add({Id,View.GetCenter()+FVector2D(7000,-3500),Id<=2?62.f:46.f});
        for(int32 Frame=0;Frame<120;++Frame)Motion.Update(Inputs,View,HUD,1.f/60.f);
        TestEqual(TEXT("Six coincident destinations remain represented"),Motion.Visuals.Num(),6);
        for(int32 A=0;A<Motion.Visuals.Num();++A)for(int32 B=A+1;B<Motion.Visuals.Num();++B)
            TestFalse(TEXT("Settled local fan keeps icons distinct"),Motion.Visuals[A].Bounds.Intersect(Motion.Visuals[B].Bounds));
        const auto Before=Motion.Visuals;Algo::Reverse(Inputs);Motion.Update(Inputs,View,HUD,1.f/60.f);
        for(int32 I=0;I<Before.Num();++I)
            TestTrue(TEXT("Enumeration order cannot swap marker positions"),Before[I].Id==Motion.Visuals[I].Id&&FVector2D::Distance(Before[I].Center,Motion.Visuals[I].Center)<.1);
        const FBox2D Smaller(View.Min+FVector2D(35,20),View.Max-FVector2D(35,20));Motion.Update(Inputs,Smaller,HUD,1.f/60.f);
        for(const auto& V:Motion.Visuals)TestTrue(TEXT("Resolution change immediately respects the new viewport"),Smaller.IsInsideOrOn(V.Bounds.Min)&&Smaller.IsInsideOrOn(V.Bounds.Max));
    }
    return true;
}
#endif
