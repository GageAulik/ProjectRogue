#pragma once
#include "CoreMinimal.h"

namespace RoguePowerScrollMarkerLayout
{
inline double WrapAngle(double Angle){return FMath::Atan2(FMath::Sin(Angle),FMath::Cos(Angle));}
inline double SmoothStep(double T){T=FMath::Clamp(T,0.,1.);return T*T*T*(T*(T*6.-15.)+10.);}
inline TArray<FBox2D> HUDReservations()
{
    return {FBox2D(FVector2D(1200,0),FVector2D(1440,275)),FBox2D(FVector2D(640,0),FVector2D(800,83)),
        FBox2D(FVector2D(8,0),FVector2D(580,110)),FBox2D(FVector2D(350,735),FVector2D(1090,865)),
        FBox2D(FVector2D(70,870),FVector2D(1370,900))};
}
inline TArray<FBox2D> CriticalValueRects()
{
    // Conservative text bounds around the actual centered combat readouts;
    // the surrounding frame may be crossed, but these values must stay clear.
    return {FBox2D(FVector2D(464,808),FVector2D(624,835)),
        FBox2D(FVector2D(815,808),FVector2D(975,835)),
        FBox2D(FVector2D(697,870),FVector2D(743,892)),
        FBox2D(FVector2D(674,8),FVector2D(766,62))};
}
inline double HorizontalBand(double X,double Low,double High,double Feather)
{
    const double Outside=FMath::Max(0.,FMath::Max(Low-X,X-High));
    return 1.-SmoothStep(Outside/Feather);
}
// A continuous rounded perimeter with soft inward bends around the HUD. Unlike
// searching edge slots, a tiny heading change never selects a distant candidate.
inline bool Point(double Angle,const FBox2D& View,float Extent,const TArray<FBox2D>& Occupied,FVector2D& Out)
{
    const FVector2D Center=View.GetCenter(),Half=View.GetSize()*.5-FVector2D(Extent*.5f+18.f);
    if(Half.X<=4||Half.Y<=4||!FMath::IsFinite(Angle))return false;
    const FVector2D D(FMath::Cos(Angle),FMath::Sin(Angle));
    // Eighth-order superellipse keeps the long edges close to the viewport while
    // giving every corner a continuous tangent instead of a hard clamp turn.
    const double Base=FMath::Pow(FMath::Pow(FMath::Abs(D.X/Half.X),8.)+FMath::Pow(FMath::Abs(D.Y/Half.Y),8.),-.125);
    double Radius=Base;
    for(const FBox2D& Original:Occupied)
    {
        const FBox2D Box=Original.ExpandBy(Extent*.5f+12.f);
        if(Box.IsInsideOrOn(Center))return false;
        const FVector2D Closest(FMath::Clamp(Center.X,Box.Min.X,Box.Max.X),FMath::Clamp(Center.Y,Box.Min.Y,Box.Max.Y));
        const double SafeRadius=FMath::Max(1.,FVector2D::Distance(Closest,Center)-2.);
        const double Bearing=FMath::Atan2(Box.GetCenter().Y-Center.Y,Box.GetCenter().X-Center.X);
        double Low=UE_PI,High=-UE_PI;
        for(const FVector2D& Corner:{Box.Min,FVector2D(Box.Min.X,Box.Max.Y),Box.Max,FVector2D(Box.Max.X,Box.Min.Y)})
        {
            const double Relative=WrapAngle(FMath::Atan2(Corner.Y-Center.Y,Corner.X-Center.X)-Bearing);
            Low=FMath::Min(Low,Relative);High=FMath::Max(High,Relative);
        }
        const double Relative=WrapAngle(Angle-Bearing);
        const double Gap=FMath::Max(0.,FMath::Max(Low-Relative,Relative-High));
        if(Gap>=.24)continue;
        const double Fade=1.-SmoothStep(Gap/.24);
        const double Cap=Base+(SafeRadius-Base)*Fade;
        // Smooth minimum remains inside both boundaries and avoids a tangent kink.
        Radius=(Radius+Cap-FMath::Sqrt(FMath::Square(Radius-Cap)+36.*Fade*Fade))*.5;
    }
    // Edge tracking takes priority over decorative HUD avoidance. Never swing a
    // destination into the playfield just because a large HUD panel owns that
    // angle: at most 24 UI pixels of smooth local inset, drawn over HUD if needed.
    Radius=Base-24.*(1.-FMath::Exp(-FMath::Max(0.,Base-Radius)/24.));
    Out=Center+D*Radius;
    const FVector2D BasePoint=Center+D*Base;
    if(D.Y>0)
    {
        // The outer bottom lane passes below health/dodge text instead of the
        // previous inward bend, which crossed their 808..835 reading row.
        const double Weight=SmoothStep((BasePoint.Y-(View.Max.Y-170.))/75.);
        double Bottom=View.Max.Y-(Extent*.5f+6.f);
        // A short, smooth notch clears the level value between both meters.
        // Outside the ordinary HUD band (e.g. a taller viewport), keep the edge.
        if(Bottom>=830.&&Bottom<=918.)Bottom-=FMath::Max(0.,Bottom-840.)*HorizontalBand(BasePoint.X,674.,766.,24.);
        Out.Y=FMath::Lerp(Out.Y,Bottom,Weight);
    }
    else if(BasePoint.Y>=-23.)
    {
        // The timer is the only top-center text constraint; route locally below
        // it rather than allowing the icon to travel across its digits.
        const double Weight=HorizontalBand(BasePoint.X,650.,790.,25.)*
            (1.-SmoothStep((BasePoint.Y-(View.Min.Y+80.))/80.));
        Out.Y=FMath::Lerp(Out.Y,FMath::Max(Out.Y,96.),Weight);
    }
    return true;
}
inline bool Place(const FVector2D& Target,const FBox2D& View,float Extent,const TArray<FBox2D>& Occupied,FBox2D& Out)
{
    if(View.IsInsideOrOn(Target))return false;
    FVector2D Center;
    if(!Point(FMath::Atan2(Target.Y-View.GetCenter().Y,Target.X-View.GetCenter().X),View,Extent,Occupied,Center))return false;
    Out=FBox2D(Center-FVector2D(Extent*.5f),Center+FVector2D(Extent*.5f));return true;
}
}
