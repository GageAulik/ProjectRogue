#pragma once

#include "CoreMinimal.h"
#include "RogueWorldInteraction.h"

/** Authored destinations and continuous logical-space routes; independent of loaded chunks. */
namespace RogueDunesWorld
{
    struct FSite { FIntPoint Key; ERogueWorldSite Kind; };
    inline const TArray<FSite>& Sites()
    {
        static const TArray<FSite> Values={
            {{2,0},ERogueWorldSite::DuneTreasury},{{-2,-1},ERogueWorldSite::DuneTreasury},
            {{1,2},ERogueWorldSite::DuneObelisk},{{-2,1},ERogueWorldSite::DuneObelisk},{{1,-2},ERogueWorldSite::DuneObelisk},
            {{3,2},ERogueWorldSite::DuneVault},{{0,2},ERogueWorldSite::DuneOracle},{{-1,-2},ERogueWorldSite::DuneOracle}};
        return Values;
    }
    inline bool DescribeSite(FIntPoint Key,ERogueWorldSite& Kind,FVector& Relative)
    {
        for(const auto& Site:Sites()) if(Site.Key==Key){Kind=Site.Kind;Relative=FVector::ZeroVector;return true;}
        return false;
    }
    inline double RiverY(double X,int32 Seed)
    {
        // A continuous dry river, not a new impassable water strip. Branches and
        // courtyards remain open so dense encounters always have alternate routes.
        const double Phase=double(uint32(Seed)%71u)*.017;
        return 470.0*FMath::Sin(X/2150.0+Phase)+180.0*FMath::Sin(X/970.0);
    }
    inline bool IsOpenRoute(FVector2D Logical,int32 Seed)
    {
        if(FMath::Abs(Logical.Y-RiverY(Logical.X,Seed))<270.0)return true;
        double Branch=FMath::Fmod(Logical.Y-Logical.X*.42,3072.0);
        if(Branch<0.0)Branch+=3072.0;
        return Branch<190.0||Branch>2882.0;
    }
    inline bool IsDiscovery(ERogueWorldSite Kind)
    { return Kind>=ERogueWorldSite::DuneTreasury&&Kind<=ERogueWorldSite::DuneOracle; }
}
