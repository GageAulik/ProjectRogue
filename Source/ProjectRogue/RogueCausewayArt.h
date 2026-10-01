#pragma once

#include "RogueArtSpriteComponent.h"
#include "RogueCausewayArtData.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShaderPrecompileMode.h"

namespace RogueCausewayArt
{
// Authored body heights must not inherit the diagnostic fallback's square-cell
// enlargement. These are presentation only; collision and attack geometry stay fixed.
inline float EnemyStandingHeight(FName Name,float FallbackHeight)
{
    if(Name==TEXT("FuneraryColossus"))return 126.f;
    if(Name==TEXT("GatebreakerTitan"))return 144.f;
    if(Name==TEXT("Aeacus"))return 190.f;
    return FallbackHeight;
}
inline FLinearColor BodyExposure(FName Name)
{
    // Neutral exposure reveals painted dark cloth/armor without recoloring it.
    const float Exposure=Name==TEXT("WingedKeres")||Name==TEXT("EclipseHierophant")?1.4f:
        Name==TEXT("ChainBearer")||Name==TEXT("GatebreakerTitan")?1.3f:1.f;
    return FLinearColor(Exposure,Exposure,Exposure,1.f);
}
inline const FSheet* Sheet(FName Name)
{for(const auto& Entry:Sheets)if(Name==Entry.Name)return &Entry;return nullptr;}
inline UTexture2D* Texture(FName Name)
{
    const auto* S=Sheet(Name);if(!S)return nullptr;
    return LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Art/MourningCauseway/%s/T_%s.T_%s"),S->Directory,*Name.ToString(),*Name.ToString()));
}
inline float Aspect(FName Name)
{const auto* S=Sheet(Name);return S&&S->Count>0?S->Frames[0].W/S->Frames[0].H:1.f;}
inline UMaterialInterface* ChaliceMarkerMaterial()
{
    static TWeakObjectPtr<UMaterialInterface> Cached;
    if(!Cached.IsValid())
    {
        Cached=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/MourningCauseway/Props/M_ChaliceMarker64.M_ChaliceMarker64"));
        if(Cached.IsValid())Cached->CacheShaders(EMaterialShaderPrecompileMode::Background);
    }
    return Cached.Get();
}
inline FRogueArtRegion Region(FName Name,int32 Frame=0)
{
    FRogueArtRegion R;if(const auto* S=Sheet(Name))
    {
        const auto& F=S->Frames[FMath::Clamp(Frame,0,S->Count-1)];
        R.UVMin={F.X/S->Width,F.Y/S->Height};R.UVSize={F.W/S->Width,F.H/S->Height};R.Anchor={F.PivotX/F.W,F.PivotY/F.H};
    }
    return R;
}
inline void Pose(URogueArtSpriteComponent* Art,FName Name,int32 Frame,float Facing=1.f)
{
    const auto* S=Sheet(Name);if(!Art||!S)return;
    const auto& F=S->Frames[FMath::Clamp(Frame,0,S->Count-1)];auto R=Region(Name,Frame);
    Art->SetUV(R.UVMin,R.UVSize);
    if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        // The fixed canvas can extend past the atlas edge. The generic sprite
        // setter clamps such UVs, shifting the body/pivot or squeezing its scale.
        // Restore the measured transform only for this masked Causeway material;
        // FrameBounds below rejects everything outside the current pose itself.
        M->SetScalarParameterValue(TEXT("UOffset"),R.UVMin.X);
        M->SetScalarParameterValue(TEXT("VOffset"),R.UVMin.Y);
        M->SetScalarParameterValue(TEXT("UScale"),R.UVSize.X);
        M->SetScalarParameterValue(TEXT("VScale"),R.UVSize.Y);
        M->SetVectorParameterValue(TEXT("FrameBoundsMin"),FLinearColor(F.MinX/S->Width,F.MinY/S->Height,0,0));
        M->SetVectorParameterValue(TEXT("FrameBoundsMax"),FLinearColor(F.MaxX/S->Width,F.MaxY/S->Height,0,0));
        for(int32 I=0;I<4;++I)M->SetVectorParameterValue(FName(*FString::Printf(TEXT("FrameCut%d"),I)),
            FLinearColor(F.Cuts[I][0]/S->Width,F.Cuts[I][1]/S->Height,F.Cuts[I][2]/S->Width,F.Cuts[I][3]/S->Height));
    }
    const FVector Scale=Art->GetRelativeScale3D();const float Width=FMath::Abs(Scale.X)*100.f,Height=FMath::Abs(Scale.Y)*100.f;
    const float Sign=(Facing<0.f?-1.f:1.f)*F.NativeFacing;
    Art->SetRelativeScale3D(FVector(Sign*Width/100.f,Height/100.f,1));if(Sign<0.f)R.Anchor.X=1.-R.Anchor.X;
    Art->SetRelativeRotation(URogueArtSpriteComponent::BillboardRotation());
    Art->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(Width,Height,R.Anchor)+RogueWorldProjection::GroundClearanceOffset(Height,R.Anchor));
}
inline FVector2D Configure(URogueArtSpriteComponent* Art,FName Name,float StandingHeight)
{
    const auto* S=Sheet(Name);if(!Art||!S)return FVector2D::ZeroVector;
    auto* ArtTexture=Texture(Name);
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/MourningCauseway/Animation/M_CausewayAnimation.M_CausewayAnimation"));
    if(!ArtTexture||!Material)return FVector2D::ZeroVector;
    const auto& F=S->Frames[0];const auto R=Region(Name,0);const float Height=StandingHeight/FMath::Max(.1f,S->StandingFraction);
    const FVector2D Size(Height*F.W/F.H,Height);Art->SetMaterialParent(Material);Art->StopFlipbook();
    Art->SetArt(ArtTexture,R.UVMin,R.UVSize,Size.X,Size.Y,FLinearColor::White);
    if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        const float Aspect=Size.X/Size.Y;
        M->SetScalarParameterValue(TEXT("GridX"),FMath::Max(1.f,FMath::RoundToFloat(S->Budget*FMath::Min(1.f,Aspect))));
        M->SetScalarParameterValue(TEXT("GridY"),FMath::Max(1.f,FMath::RoundToFloat(S->Budget/FMath::Max(1.f,Aspect))));
        M->SetScalarParameterValue(TEXT("LightingReceive"),1.f);
    }
    Pose(Art,Name,0);return Size;
}
}
