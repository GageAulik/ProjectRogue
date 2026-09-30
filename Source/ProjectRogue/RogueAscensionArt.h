#pragma once

#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RogueAscensionArtData.h"

/** Original authored poses on a fixed billboard; sources are never repainted by import. */
namespace RogueAscensionArt
{
    inline int32 FrameCount(EForm){return 4;}
    inline float FramesPerSecond(EForm Form){return Definition(Form).FPS;}
    inline FName Name(EForm Form){return FName(Definition(Form).Name);}
    inline UTexture2D* Texture(EForm Form)
    {
        static TWeakObjectPtr<UTexture2D> Cached[int32(EForm::Count)];
        const int32 Index=FMath::Clamp(int32(Form),0,int32(EForm::Count)-1);
        if(Cached[Index].IsValid())return Cached[Index].Get();
        const auto& D=Definition(Form);
        const TCHAR* Folder=Form==EForm::DivineSpark?TEXT("PowerAscension"):TEXT("Evolutions");
        Cached[Index]=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Art/%s/T_%s.T_%s"),Folder,D.TextureName,D.TextureName));
        return Cached[Index].Get();
    }
    inline UMaterialInterface* Material(EForm)
    {
        static TWeakObjectPtr<UMaterialInterface> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Evolutions/M_EvolutionSprite.M_EvolutionSprite"));
        return Cached.Get();
    }
    inline FRogueArtRegion Region(EForm Form,int32 Frame=0)
    {
        const auto& D=Definition(Form);const auto& F=D.Frames[FMath::Clamp(Frame,0,3)];
        FRogueArtRegion R;R.UVMin={F.X/D.SourceW,F.Y/D.SourceH};R.UVSize={F.W/D.SourceW,F.H/D.SourceH};R.Anchor={F.AnchorX,F.AnchorY};return R;
    }
    inline float Aspect(EForm Form){const auto& F=Definition(Form).Frames[0];return F.W/F.H;}
    inline void ApplyFrame(URogueArtSpriteComponent* Art,EForm Form,int32 Frame)
    {
        if(!Art)return;
        const auto& D=Definition(Form);const auto& F=D.Frames[FMath::Clamp(Frame,0,3)];const auto R=Region(Form,Frame);
        Art->SetUV(R.UVMin,R.UVSize);
        if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
        {
            // Padded shared canvases may extend just beyond the source. Preserve
            // the measured mapping and reject out-of-source samples explicitly.
            M->SetScalarParameterValue(TEXT("UOffset"),R.UVMin.X);M->SetScalarParameterValue(TEXT("VOffset"),R.UVMin.Y);
            M->SetScalarParameterValue(TEXT("UScale"),R.UVSize.X);M->SetScalarParameterValue(TEXT("VScale"),R.UVSize.Y);
            M->SetVectorParameterValue(TEXT("FrameBoundsMin"),FLinearColor(F.MinX/D.SourceW,F.MinY/D.SourceH,0,0));
            M->SetVectorParameterValue(TEXT("FrameBoundsMax"),FLinearColor(F.MaxX/D.SourceW,F.MaxY/D.SourceH,0,0));
            M->SetVectorParameterValue(TEXT("FrameCut0"),FLinearColor(F.Cuts[0]/D.SourceW,F.Cuts[1]/D.SourceH,F.Cuts[2]/D.SourceW,F.Cuts[3]/D.SourceH));
            M->SetVectorParameterValue(TEXT("FrameCut1"),FLinearColor(F.Cuts[4]/D.SourceW,F.Cuts[5]/D.SourceH,F.Cuts[6]/D.SourceW,F.Cuts[7]/D.SourceH));
        }
    }
    // Width and Height are a maximum canvas envelope; returned aspect-correct
    // dimensions must be used with Region().Anchor for world positioning.
    inline FVector2D Configure(URogueArtSpriteComponent* Art,EForm Form,float Width,float Height,int32 Frame=0)
    {
        auto* Tex=Texture(Form);auto* Parent=Material(Form);if(!Art||!Tex||!Parent)return FVector2D::ZeroVector;
        const float A=Aspect(Form);Height=FMath::Min(Height,Width/FMath::Max(.01f,A));Width=Height*A;
        Art->SetMaterialParent(Parent);Art->StopFlipbook();const auto R=Region(Form,Frame);
        Art->SetArt(Tex,R.UVMin,R.UVSize,Width,Height,FLinearColor::White);ApplyFrame(Art,Form,Frame);
        if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
        {
            const auto& Detail=Definition(Form);
            M->SetScalarParameterValue(TEXT("GridX"),Detail.GridX);
            M->SetScalarParameterValue(TEXT("GridY"),Detail.GridY);
            M->SetScalarParameterValue(TEXT("LightingReceive"),1.f);
        }
        return {Width,Height};
    }
}
