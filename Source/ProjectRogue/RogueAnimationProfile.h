#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RogueAnimationProfile.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class ERogueAnimationState : uint8 { Idle, Move, Attack, Hit, Death, Dodge };

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueAnimationClip
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 FirstFrame = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 FrameCount = 2;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float FramesPerSecond = 6.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLoop = true;
    /** Zero-based frame at which an attack releases its projectile or strike. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ReleaseFrame = 2;
    float Duration() const { return FMath::Max(1, FrameCount) / FMath::Max(1.f, FramesPerSecond); }
    int32 FrameAt(float Time, float DurationOverride = 0.f) const;
};

/** A complete pose and its foot anchor, in whole-texture UV coordinates. */
USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueAnimationFrame
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D UVMin = FVector2D::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D UVMax = FVector2D(1, 1);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D Anchor = FVector2D(.5, 1);
    /** Convex alpha envelope excludes neighbouring poses admitted by expanded frame bounds. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FVector4> ClipPlanes;
};

/** Whole-sheet atlas with measured frame bounds; paired enemies share one texture. */
UCLASS(BlueprintType)
class PROJECTROGUE_API URogueAnimationProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UTexture2D> Texture;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 Columns = 4;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 Rows = 8;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<ERogueAnimationState, FRogueAnimationClip> Clips;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<int32, FRogueAnimationFrame> FrameLayouts;
    /** Optional physical size of the whole atlas. Native pixel art keeps one scale across poses and padding. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector2D AtlasWorldSize = FVector2D::ZeroVector;
    FVector2D GetAtlasWorldSize(float LegacyCellWidth, float LegacyCellHeight) const;
    bool HasAuthoredPixelScale() const { return AtlasWorldSize.X > 0.f && AtlasWorldSize.Y > 0.f; }
    FRogueAnimationFrame GetFrameLayout(int32 Frame) const;
    const FRogueAnimationClip* FindClip(ERogueAnimationState State) const { return Clips.Find(State); }
    bool IsValidProfile() const;
    static URogueAnimationProfile* Resolve(FName Id);
};

/** Optional asset overrides keep new character animation sets independent of combat code. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTROGUE_API URogueAnimationConfiguration : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere) TMap<FName, TSoftObjectPtr<URogueAnimationProfile>> Profiles;
};
