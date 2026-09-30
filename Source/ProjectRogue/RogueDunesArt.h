#pragma once

#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace RogueDunesArt
{
    struct FDefinition { const TCHAR* Name;int32 X,Y,W,H,Foot;float Grid; };
    inline const FDefinition* Definition(FName Name)
    {
        static const FDefinition Items[]={
            {TEXT("DuneHoplite"),32,32,296,368,382,48},
            {TEXT("SandScorpion"),365,45,335,367,396,48},
            {TEXT("EmberLamia"),744,16,268,374,370,48},
            {TEXT("BronzeSentinel"),1060,45,340,357,386,48},
            {TEXT("SandboundShade"),1466,42,280,339,375,48},
            {TEXT("SpearCommander"),24,436,316,406,824,64},
            {TEXT("ScorpionKing"),352,424,401,423,831,64},
            {TEXT("OracleLamia"),764,427,276,406,815,64},
            {TEXT("BronzeGuardian"),1044,432,360,416,831,64},
            {TEXT("DuneColumn"),142,18,234,494,496,64},
            {TEXT("DuneArch"),578,25,372,500,507,64},
            {TEXT("DuneStatue"),1150,63,252,454,501,64},
            {TEXT("DuneObelisk"),110,515,297,484,983,64},
            {TEXT("DuneTreasury"),586,593,367,367,944,64},
            {TEXT("DuneOracle"),1112,570,337,365,919,64}
        };
        for(const auto& Item:Items)if(Name==Item.Name)return &Item;
        return nullptr;
    }
    inline bool IsProp(FName Name)
    {return Name==TEXT("DuneColumn")||Name==TEXT("DuneArch")||Name==TEXT("DuneStatue")||Name==TEXT("DuneObelisk")||Name==TEXT("DuneTreasury")||Name==TEXT("DuneOracle");}
    inline UTexture2D* Texture(FName Name)
    {
        const TCHAR* Asset=Name==TEXT("Talos")?TEXT("T_Talos"):IsProp(Name)?TEXT("T_DunesProps"):TEXT("T_DunesRoster");
        return LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Art/AshenDunes/%s.%s"),Asset,Asset));
    }
    inline FRogueArtRegion Region(FName Name,int32 Pose=0)
    {
        FRogueArtRegion R;
        if(Name==TEXT("Talos"))
        {R.UVMin={FMath::Clamp(Pose,0,3)/4.,0};R.UVSize={.25,1};R.Anchor={.5,727./793.};return R;}
        if(const auto* D=Definition(Name))
        {
            const FVector2D Source=IsProp(Name)?FVector2D(1536,1024):FVector2D(1774,887);
            R.UVMin={D->X/Source.X,D->Y/Source.Y};R.UVSize={D->W/Source.X,D->H/Source.Y};
            R.Anchor={.5,double(D->Foot-D->Y)/D->H};
        }
        return R;
    }
    inline FVector2D Configure(URogueArtSpriteComponent* Art,FName Name,float Width,float Height)
    {
        if(!Art)return FVector2D::ZeroVector;
        UTexture2D* Source=Texture(Name);
        if(!Source)return FVector2D::ZeroVector;
        const FString MaterialPath=FString::Printf(TEXT("/Game/Art/AshenDunes/M_%s.M_%s"),*Name.ToString(),*Name.ToString());
        Art->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,*MaterialPath));
        const auto R=Region(Name);
        // NullRHI has no texture platform dimensions. Measured source regions
        // are authoritative for geometry in both headless and rendered worlds.
        const auto* D=Definition(Name);
        const float Aspect=Name==TEXT("Talos")?1983.f/(4.f*793.f):D?float(D->W)/D->H:1.f;
        Height=FMath::Min(Height,Width/FMath::Max(.01f,Aspect));Width=Height*Aspect;
        Art->SetArt(Source,R.UVMin,R.UVSize,Width,Height,FLinearColor::White);
        if(auto* Material=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
        {
            const float Grid=Name==TEXT("Talos")?80.f:Definition(Name)?Definition(Name)->Grid:64.f;
            Material->SetScalarParameterValue(TEXT("GridX"),FMath::Max(12.f,FMath::RoundToFloat(Grid*FMath::Min(1.f,Aspect))));
            Material->SetScalarParameterValue(TEXT("GridY"),FMath::Max(12.f,FMath::RoundToFloat(Grid/FMath::Max(1.f,Aspect))));
            Material->SetScalarParameterValue(TEXT("LightingReceive"),1.f);
        }
        return {Width,Height};
    }
}
