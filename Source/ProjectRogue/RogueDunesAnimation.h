#pragma once

#include "RogueDunesArt.h"
#include "RogueDunesAnimationData.h"

/** Authored frames on a fixed billboard; no body stretching or picture rotation. */
namespace RogueDunesAnimation
{
    inline const FSheet* Sheet(FName Name)
    {
        for(const auto& S:Sheets)if(Name==S.Name)return &S;
        return nullptr;
    }
    inline UTexture2D* Texture(FName Name)
    {
        const FString Folder=Name.ToString().EndsWith(TEXT("Melee"))?TEXT("ContactMelee"):TEXT("Animation");
        return LoadObject<UTexture2D>(nullptr,*FString::Printf(
            TEXT("/Game/Art/AshenDunes/%s/T_%s.T_%s"),*Folder,*Name.ToString(),*Name.ToString()));
    }
    inline FRogueArtRegion Region(FName Name,int32 Frame)
    {
        FRogueArtRegion R;
        if(const FSheet* S=Sheet(Name))
        {
            const FFrame& F=S->Frames[FMath::Clamp(Frame,0,S->Count-1)];
            R.UVMin={F.X/S->Width,F.Y/S->Height};R.UVSize={F.W/S->Width,F.H/S->Height};
            R.Anchor={F.PivotX/F.W,F.PivotY/F.H};
        }
        return R;
    }
    inline void ApplyFrame(URogueArtSpriteComponent* Art,FName Name,int32 Frame)
    {
        const auto* S=Sheet(Name);if(!S||!Art)return;
        const auto& F=S->Frames[FMath::Clamp(Frame,0,S->Count-1)];
        const auto R=Region(Name,Frame);Art->SetUV(R.UVMin,R.UVSize);
        if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
        {
            M->SetVectorParameterValue(TEXT("FrameBoundsMin"),FLinearColor(F.MinX/S->Width,F.MinY/S->Height,0,0));
            M->SetVectorParameterValue(TEXT("FrameBoundsMax"),FLinearColor(F.MaxX/S->Width,F.MaxY/S->Height,0,0));
        }
    }
    inline FVector2D Configure(URogueArtSpriteComponent* Art,FName Name,FVector2D LegacySize)
    {
        const FSheet* S=Sheet(Name);auto* Tex=Texture(Name);
        if(!Art||!S||!Tex)return FVector2D::ZeroVector;
        auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/AshenDunes/Animation/M_DunesAnimation.M_DunesAnimation"));
        if(!Parent)return FVector2D::ZeroVector;
        const auto R=Region(Name,0);const auto& F=S->Frames[0];
        // Fit by the measured standing silhouette, so atlas padding cannot shrink
        // the body. Every frame keeps one shared world scale and pixel density.
        const float Height=LegacySize.Y/FMath::Max(.1f,S->StandingFraction);
        const FVector2D Size(Height*F.W/F.H,Height);
        Art->SetMaterialParent(Parent);Art->StopFlipbook();
        Art->SetArt(Tex,R.UVMin,R.UVSize,Size.X,Size.Y,FLinearColor::White);
        ApplyFrame(Art,Name,0);
        if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
        {
            const float Aspect=Size.X/Size.Y;
            M->SetScalarParameterValue(TEXT("GridX"),FMath::RoundToFloat(S->Budget*FMath::Min(1.f,Aspect)));
            M->SetScalarParameterValue(TEXT("GridY"),FMath::RoundToFloat(S->Budget/FMath::Max(1.f,Aspect)));
            M->SetScalarParameterValue(TEXT("LightingReceive"),1.f);
        }
        return Size;
    }
}
