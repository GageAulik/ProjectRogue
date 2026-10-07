#pragma once

#include "CoreMinimal.h"

/** Real-clock Chapter III policy. No event depends on another event's completion. */
namespace RogueCausewaySchedule
{
    inline constexpr float VeteranTime=1200.f,ApexTime=1500.f,BossTime=1800.f,ProcessionTime=60.f;
    inline constexpr int32 ProcessionColumns=23,ProcessionRows=2,ProcessionMembers=46,TimedReservation=256;
    inline float ChampionTime(int32 Index) { constexpr float Times[]={150,420,720,1020};return Index>=0&&Index<4?Times[Index]:BIG_NUMBER; }
    inline const TArray<float>& CompanyTimes() { static const TArray<float> Times={360,600,900,1140,1320,1440,1560,1680,1740};return Times; }
    inline int32 Chapter(float T) { return T>=1800?6:T>=1500?5:T>=1200?4:T>=900?3:T>=600?2:T>=300?1:0; }
    inline const TCHAR* ChapterName(float T)
    { static const TCHAR* Names[]={TEXT("The Silent Crossing"),TEXT("The Funeral March"),TEXT("Oaths in Stone"),TEXT("The Gates Draw Near"),TEXT("The Condemned Host"),TEXT("The Last Passage"),TEXT("Aeacus, Judge of the Dead")};return Names[Chapter(T)]; }
    inline int32 Group(float T) { return T<60?1:T<300?2:T<900?3:T<1200?4:T<1500?5:6; }
    inline float PreviousDensity(float T) { return T>=1800?1.f:T>=1500?1.8f:T>=1200?1.5f:T>=900?1.25f:T>=300?1.1f:1.f; }
    inline float PreviousInterval(float T) { return T<60?.9f:T<300?.6f:T<600?.42f:T<900?.34f:T<1200?.3f:T<1500?.26f:.21f; }
    inline float PressureCurve(float T,const float (&Values)[7])
    {
        constexpr float Times[]={0.f,60.f,300.f,600.f,900.f,1200.f,1500.f};
        for(int32 I=1;I<7;++I)if(T<Times[I])
        {
            const float A=FMath::Clamp((T-Times[I-1])/(Times[I]-Times[I-1]),0.f,1.f);
            return FMath::Lerp(Values[I-1],Values[I],A*A*(3.f-2.f*A));
        }
        return Values[6];
    }
    inline float Density(float T,bool Revised=true)
    {
        if(!Revised||T>=BossTime)return PreviousDensity(T);
        // Nearer arrivals need less spare capacity than the former distant lanes.
        // Late capacity remains above Dunes while bounding the standing host.
        constexpr float Values[]={1.5f,1.5f,1.65f,1.8f,1.8f,4.f,4.5f};
        return PressureCurve(T,Values);
    }
    inline float Interval(float T,bool Revised=true)
    {
        if(!Revised)return PreviousInterval(T);
        // Interpolate bodies/second, then divide by the unchanged bounded group.
        // Crossing a group boundary cannot create a discontinuity in demand.
        constexpr float Rates[]={1.5f/.9f,3.f/.6f,4.5f/.42f,4.5f/.34f,6.f/.3f,15.f/.26f,18.f/.21f};
        return Group(T)/PressureCurve(T,Rates);
    }
    inline float RewardDensity(float T,bool Revised=true)
    {
        // Normalize the extra requested throughput as well as capacity. XP and
        // fixed rewards keep their existing behavior; ordinary scarce rolls do not multiply.
        return PreviousDensity(T)*FMath::Max(Density(T,Revised)/PreviousDensity(T),PreviousInterval(T)/Interval(T,Revised));
    }
    inline float Health(float T) { return FMath::Lerp(1.45f,2.2f,FMath::Clamp(T/1800.f,0.f,1.f)); }
    inline int32 AmbientKind(float T,FRandomStream& R)
    {
        const int32 Roll=R.RandRange(0,99);
        if(T>=ApexTime&&Roll<22)return 34+R.RandRange(0,2);
        if(T>=VeteranTime&&Roll<(T>=ApexTime?48:32))return 31+R.RandRange(0,2);
        if(T<60)return Roll<78?25:27;
        static const int32 Core[]={25,25,25,26,26,27,27,28,29,30};return Core[R.RandRange(0,9)];
    }
}
