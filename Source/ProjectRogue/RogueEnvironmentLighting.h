#pragma once

#include "CoreMinimal.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueLightingSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

/** Perceived ground shadows reuse the scenery's atlas alpha and measured foot.
 *  Their transforms never move the logical prop or its collision footprint. */
namespace RogueEnvironmentLighting
{
inline bool Enabled()
{
    return URogueLightingSubsystem::IsEnabled();
}

inline void SetOpacity(UStaticMeshComponent* Shadow,float Opacity,bool bDirectional)
{
    if(auto* Material=Shadow?Cast<UMaterialInstanceDynamic>(Shadow->GetMaterial(0)):nullptr)
        Material->SetVectorParameterValue(TEXT("Tint"),bDirectional?
            FLinearColor(.002f,.003f,.005f,.40f*Opacity):FLinearColor(.009f,.015f,.013f,.38f*Opacity));
}

inline bool ConfigureShadow(UStaticMeshComponent* Shadow,URogueArtSpriteComponent* Source,
    const FRogueArtRegion& Region,FVector Foot,FVector2D ArtSize,FVector BaselineFoot,FVector2D BaselineSize)
{
    if(!Shadow||!Source)return false;
    const bool bDirectional=Enabled();
    UMaterialInterface* Parent=bDirectional?LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Lighting/M_PropShadow.M_PropShadow")):nullptr;
    const bool bUseSilhouette=Parent&&Source->GetArtTexture();
    if(!bUseSilhouette)Parent=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/ArtPreview/M_ArtPreviewShadow.M_ArtPreviewShadow"));
    if(!Parent)return false;
    auto* Material=UMaterialInstanceDynamic::Create(Parent,Shadow);
    if(bUseSilhouette)
    {
        // The texture's top projects toward lower-right from the upper-left
        // painted light. Shader shear preserves a horizontal foot/base width.
        const float Shear=ArtSize.Y*.35f,Depth=ArtSize.Y*.50f;
        const FVector Right=RogueWorldProjection::Right();
        const FVector Down=RogueWorldProjection::Down().GetSafeNormal2D();
        Shadow->SetRelativeLocation(Foot+Right*((.5f-Region.Anchor.X)*ArtSize.X+
            (Region.Anchor.Y-.5f)*Shear)+Down*((Region.Anchor.Y-.5f)*Depth)+FVector(0,0,.25f));
        Shadow->SetRelativeRotation(FRotationMatrix::MakeFromXY(Right,Down).Rotator());
        Shadow->SetRelativeScale3D(FVector((ArtSize.X+Shear)/100.f,Depth/100.f,1));
        Material->SetTextureParameterValue(TEXT("AtlasTexture"),Source->GetArtTexture());
        Material->SetScalarParameterValue(TEXT("UOffset"),Region.UVMin.X);
        Material->SetScalarParameterValue(TEXT("VOffset"),Region.UVMin.Y);
        Material->SetScalarParameterValue(TEXT("UScale"),Region.UVSize.X);
        Material->SetScalarParameterValue(TEXT("VScale"),Region.UVSize.Y);
        Material->SetScalarParameterValue(TEXT("ShadowWidthScale"),1.f+Shear/FMath::Max(1.f,float(ArtSize.X)));
        Material->SetScalarParameterValue(TEXT("ShadowShear"),Shear/FMath::Max(1.f,float(ArtSize.X)));
    }
    else
    {
        Shadow->SetRelativeLocation(BaselineFoot+FVector(0,0,.25f));
        Shadow->SetRelativeRotation(FRotator::ZeroRotator);
        Shadow->SetRelativeScale3D(FVector(BaselineSize.X/100.f,BaselineSize.Y/100.f,1));
    }
    Shadow->SetMaterial(0,Material);
    Shadow->SetTranslucentSortPriority(-20);
    Shadow->SetCastShadow(false);
    Shadow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shadow->SetGenerateOverlapEvents(false);
    Shadow->bReceivesDecals=false;
    SetOpacity(Shadow,1.f,bUseSilhouette);
    return bUseSilhouette;
}
}
