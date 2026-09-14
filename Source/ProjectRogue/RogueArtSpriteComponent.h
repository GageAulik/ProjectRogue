#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "RogueArtSpriteComponent.generated.h"

class UTexture2D;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** Source-image region and its grounded anchor; the original atlas is never cropped or rewritten. */
struct FRogueArtRegion
{
    FVector2D UVMin=FVector2D::ZeroVector;
    FVector2D UVSize=FVector2D(1,1);
    FVector2D Anchor=FVector2D(.5,1);
};

/** Lightweight textured plane for scenery and pooled effects, independent of character animation. */
UCLASS(ClassGroup=(Rogue), meta=(BlueprintSpawnableComponent))
class PROJECTROGUE_API URogueArtSpriteComponent : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    URogueArtSpriteComponent();
    virtual void OnRegister() override;
    virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
    // Changes art and scale only. The caller owns the component's position and rotation.
    void SetArt(UTexture2D* Texture,FVector2D UVMin,FVector2D UVSize,float Width,float Height,FLinearColor Tint=FLinearColor::White);
    void SetUV(FVector2D UVMin,FVector2D UVSize);
    void SetTint(FLinearColor Tint);
    void SetMaterialParent(UMaterialInterface* Parent);
    // Optional ambient animation; pooled combat effects can instead drive SetUV themselves.
    void SetFlipbook(int32 Columns,int32 Rows,int32 Row,float FramesPerSecond,float PhaseSeconds=0.f);
    // Opt-in measured regions for the nonuniform sanctuary motion sheet; generic VFX UVs are unchanged.
    void SetEnvironmentFlipbook(int32 Row,float FramesPerSecond,float PhaseSeconds=0.f);
    void StopFlipbook();
    void AdvanceFlipbook(float DeltaTime);
    int32 GetFrameIndex() const { return LastFrame; }
    int32 GetFlipbookRow() const { return AnimationRow; }
    bool IsFlipbookActive() const { return bFlipbook; }
    UTexture2D* GetArtTexture() const { return ArtTexture; }
    FVector2D GetUVMin() const { return AtlasUV; }
    FVector2D GetUVSize() const { return AtlasSize; }
    FLinearColor GetArtTint() const { return ArtTint; }
    static FRotator BillboardRotation();
    static FVector FootOffset(float Height);
    static FVector AnchorOffset(float Width,float Height,FVector2D Anchor);
    static FRogueArtRegion SanctuaryPropRegion(int32 Cell);
    static FRogueArtRegion EnvironmentFrameRegion(int32 Row,int32 Frame=0);
    UPROPERTY(EditAnywhere,Category="Art") float AnimationCullDistance=2100.f;
private:
    UPROPERTY(Transient) TObjectPtr<UTexture2D> ArtTexture;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ArtMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> MaterialParent;
    FVector2D AtlasUV=FVector2D::ZeroVector,AtlasSize=FVector2D(1,1);
    FLinearColor ArtTint=FLinearColor::White;
    int32 AnimationColumns=1,AnimationRows=1,AnimationRow=0,LastFrame=INDEX_NONE;
    float AnimationFPS=10.f,AnimationTime=0.f;
    bool bFlipbook=false;
    bool bMeasuredEnvironment=false;
    void ApplyMaterial();
};
