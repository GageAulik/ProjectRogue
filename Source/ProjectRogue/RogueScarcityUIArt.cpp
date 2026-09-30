#include "RogueHUD.h"
#include "RogueScarcityArt.h"
#include "Engine/Canvas.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

void ARogueHUD::SpringIcon(float X,float Y,float W,float H,FLinearColor Tint)
{
    if(SpringIconDrawFrame!=GFrameCounter)
    {
        SpringIconDrawFrame=GFrameCounter;SpringIconDrawCount=0;
        SpringIconLastBounds=FBox2D(ForceInit);
    }
    if(!Canvas||UIScale<=0.f||W<=0.f||H<=0.f)return;
    LoadUIArt();
    UTexture2D* Texture=RogueScarcityArt::SpringTexture();
    // Shader readiness never switches to a full-resolution texture draw.
    if(!Texture||!Texture->GetResource()||!SpringIconMaterial||
        !SpringIconMaterial->IsComplete()||SpringIconMaterial->IsCompiling())return;
#if WITH_EDITOR
    if(Texture->IsCompiling())return;
#endif
    // Immutable instances protect queued menu draws from the marker's opacity.
    // All current callers use white RGB, so a fading marker caches at most 256.
    const FColor Color=Tint.ToFColor(false);
    const uint32 Key=(uint32(Color.R)<<24)|(uint32(Color.G)<<16)|(uint32(Color.B)<<8)|uint32(Color.A);
    UMaterialInstanceDynamic* Material=SpringIconInstances.FindRef(Key);
    if(!Material)
    {
        Material=UMaterialInstanceDynamic::Create(SpringIconMaterial,this);
        Material->SetTextureParameterValue(TEXT("AtlasTexture"),Texture);
        const FVector2D UV=RogueScarcityArt::SpringUVMin(),Span=RogueScarcityArt::SpringUVSize();
        Material->SetScalarParameterValue(TEXT("UOffset"),UV.X);
        Material->SetScalarParameterValue(TEXT("VOffset"),UV.Y);
        Material->SetScalarParameterValue(TEXT("UScale"),Span.X);
        Material->SetScalarParameterValue(TEXT("VScale"),Span.Y);
        Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor(Color.R/255.f,Color.G/255.f,Color.B/255.f,Color.A/255.f));
        SpringIconInstances.Add(Key,Material);
    }
    const float DrawW=FMath::Min(W,H*RogueScarcityArt::SpringAspect());
    const float DrawH=DrawW/RogueScarcityArt::SpringAspect();
    const float Left=X+(W-DrawW)*.5f,Top=Y+(H-DrawH)*.5f;
    DrawMaterial(Material,UIOrigin.X+Left*UIScale,UIOrigin.Y+Top*UIScale,
        DrawW*UIScale,DrawH*UIScale,0,0,1,1);
    SpringIconLastBounds=FBox2D(FVector2D(Left,Top),FVector2D(Left+DrawW,Top+DrawH));
    ++SpringIconDrawCount;
}
