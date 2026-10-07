#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueVFX.generated.h"

class URogueArtSpriteComponent;
class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
enum class ERogueWeapon : uint8;
namespace RogueAscensionArt { enum class EForm : uint8; }

enum class ERogueVFXSchool : uint8 { Zeus, Ares, Demeter, Poseidon, Athena, Artemis, Hades, Hermes, Pan };
enum class ERogueVFXStyle : uint8 { Bolt, Arc, Impact, Field, Shards, Wave, Vortex, Shield, Heal, Gate, Souls, Fan, Wake, Time };
// Facing is an art property, independent of gameplay movement or a power's shape.
enum class ERogueVFXFacing : uint8 { Ground, Upright, Travel, ScreenDirection };

struct FRogueVFXSpriteSnapshot
{
    ERogueVFXSchool School = ERogueVFXSchool::Zeus;
    ERogueVFXFacing Facing = ERogueVFXFacing::Upright;
    int32 Row = 0;
    int32 Frame = 0;
    float Age = 0.f;
    FVector Position = FVector::ZeroVector;
    FQuat Rotation = FQuat::Identity;
    FVector2D Size = FVector2D::ZeroVector;
    FName PersistentId;
    FName VisualId;
    FVector SegmentStart=FVector::ZeroVector,SegmentEnd=FVector::ZeroVector;
};

struct FRoguePowerVFXMapping
{
    FName PowerId;
    ERogueVFXSchool School;
    ERogueVFXStyle Style;
    FString Trigger;
    FString Presentation;
};

struct FRogueVFXSnapshot
{
    int32 ActiveCount = 0;
    int32 PoolCount = 0;
    int32 PeakActive = 0;
    int32 Accepted = 0;
    int32 Culled = 0;
    int32 CapacityDrops = 0;
    int32 DisabledDrops = 0;
    int32 FrameChanges = 0;
};

/** Presentation-only capsules. One union surface prevents alpha stacking at turns. */
struct FRogueMoltenRiverNode
{
    FVector From=FVector::ZeroVector,To=FVector::ZeroVector;
    float Radius=1.f,Age=0.f,Lifetime=1.f,DistanceAlong=0.f;
};
struct FRogueMoltenRiverSnapshot
{
    int32 Nodes=0;
    float VisualAge=0.f;
    bool bVisible=false;
    FVector Center=FVector::ZeroVector;
    FVector2D Extent=FVector2D::ZeroVector;
};

/** One transient renderer per world. It cannot deal damage or create gameplay actors. */
UCLASS(Transient, NotPlaceable)
class PROJECTROGUE_API ARogueVFXSystem : public AActor
{
    GENERATED_BODY()
public:
    ARogueVFXSystem();
    virtual void Tick(float DeltaSeconds) override;
    virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    static constexpr int32 MaximumSprites = 160;
    static ARogueVFXSystem* Get(const UObject* Context, bool bCreate = true);
    static void ResetWorld(const UObject* Context);
    static UTexture2D* SchoolTexture(ERogueVFXSchool School);
    // Symmetric, measured margins; callers multiply display dimensions by UVSize*(8,4).
    static void GetFrameRegion(ERogueVFXSchool School, int32 Row, int32 Frame, FVector2D& UV, FVector2D& UVSize);
    static ERogueVFXFacing GetRowFacing(ERogueVFXSchool School, int32 Row);
    // Travel angles are world XY headings; ScreenDirection angles are clockwise screen headings.
    // Upright always ignores heading, keeping the original frame's top facing screen-up.
    static FQuat GetFacingRotation(ERogueVFXFacing Facing, float AngleDegrees = 0.f);
    static FVector2D ProjectDirection(FVector WorldDirection);
    static const TArray<FRoguePowerVFXMapping>& PowerMappings();
    static const FRoguePowerVFXMapping* FindPower(FName PowerId);
    static ERogueVFXSchool SchoolForPower(FName PowerId);
    static void PlayPower(const UObject* Context, FName PowerId, FVector Position, float Radius = 70.f,
        FVector Direction = FVector::ForwardVector, AActor* Follow = nullptr);
    static void Link(const UObject* Context, FName PowerId, FVector Start, FVector End, float Width = 22.f);
    static void Impact(const UObject* Context, ERogueVFXSchool School, FVector Position, float Diameter = 65.f);
    static void MeleeThrust(const UObject* Context, FVector Start, FVector End, float Width, bool bCritical);
    static void SwordSwipe(const UObject* Context, FVector Start, FVector Direction, float Reach, float HalfAngleDegrees, bool bCritical);
    static void EarthsplitterStrike(const UObject* Context,FVector Start,FVector Direction,float Reach,float HalfAngleDegrees,bool bCritical);
    static void WolfBite(const UObject* Context,FVector Position,FVector Direction,bool bBonded);
    static void PackwardenArrival(const UObject* Context,FVector Position);
    static UTexture2D* EarthsplitterTexture();
    static void GetEarthsplitterFrameRegion(int32 Frame,FVector2D& UV,FVector2D& Size);
    static FVector2D GetEarthsplitterFrameScale(int32 Frame);
    static void OdynStrike(const UObject* Context, FVector Position, float Delay=0.f);
    static void WeaponImpact(const UObject* Context, ERogueWeapon Weapon, FVector Position, bool bCritical);
    static void Trail(const UObject* Context, ERogueVFXSchool School, FVector Position, FVector Direction, float Size = 38.f);
    static void ThornVine(const UObject* Context,FVector Start,FVector End,float Width,float Duration);
    static void SetThornVine(const UObject* Context,FName Key,AActor* Source,AActor* Target,float Width,float Progress,float Age,bool bVisible,float Lifetime=.55f);
    static void SetThornVineWorld(const UObject* Context,FName Key,FVector Start,FVector End,float Width,float Progress,float Age,bool bVisible,float Lifetime=.55f);
    static void GetThornVineFrameRegion(int32 Frame,FVector2D& UV,FVector2D& UVSize);
    static void GetThornVineAnchors(int32 Frame,FVector2D& Start,FVector2D& End);
    static void StoneShatter(const UObject* Context,FVector Position,float Diameter);
    static void SetPanPersistent(const UObject* Context,FName Key,int32 Row,FVector Position,FVector2D Size,bool bVisible,int32 FixedFrame=INDEX_NONE,float Opacity=.75f);
    static void SetPowerPersistent(const UObject* Context,FName Key,FName PowerId,FVector Position,FVector2D Size,FVector Direction,bool bVisible,int32 Row=0,float Opacity=.8f);
    static void SetAscensionPersistent(const UObject* Context,FName Key,RogueAscensionArt::EForm Form,FVector Position,FVector2D Size,FVector Direction,bool bActive,float NormalizedAge,float Opacity=.85f);
    static UTexture2D* MasteryEffectTexture();
    static void SetMasteryPersistent(const UObject* Context,FName Key,FName PowerId,FVector Position,float Radius,FVector Direction,bool bVisible,float Progress=1.f);
    static void SetMoltenRiver(const UObject* Context,const TArray<FRogueMoltenRiverNode>& Nodes);
    static void SetPowerLinkPersistent(const UObject* Context,FName Key,FName PowerId,FVector Start,FVector End,float Width,bool bActive,float Opacity=.85f);
    static void SetPowerContourPersistent(const UObject* Context,FName Key,FName PowerId,FVector Center,float Radius,float Width,bool bActive,float Progress,float Opacity=.75f);
    FRogueMoltenRiverSnapshot GetMoltenRiverSnapshot() const;
    void Reset();
    FRogueVFXSnapshot GetSnapshot() const;
    bool HasAllSchoolArt() const;
    TArray<FVector> GetActivePositions() const;
    TArray<FRogueVFXSpriteSnapshot> GetActiveSprites() const;
private:
    friend class FRogueVFXTest;
    friend class FRogueBuildIdentityVisualTest;
    friend class FRogueUndertowTest;
    struct FEffect
    {
        bool bActive = false;
        bool bGround = true;
        bool bLoop = false;
        FName PersistentId;
        FName VisualId;
        FLinearColor TintMultiplier=FLinearColor::White;
        int32 FixedFrame = INDEX_NONE;
        ERogueVFXFacing Facing = ERogueVFXFacing::Upright;
        ERogueVFXSchool School = ERogueVFXSchool::Zeus;
        int32 Row = 1;
        int32 Frame = -1;
        int32 CustomCell = INDEX_NONE;
        int32 MasteryCell = INDEX_NONE;
        int32 AscensionForm = INDEX_NONE;
        float AscensionProgress = 0.f;
        bool bAscensionMirror = false;
        bool bPowerThread = false,bPowerContour = false;
        float ContourWidth=10.f;
        float MasteryProgress = 0.f;
        float Age = 0.f;
        float Delay = 0.f;
        float Duration = .35f;
        float Rotation = 0.f;
        float Spin = 0.f; // Stored in the shared counterclockwise direction.
        float StartScale = 1.f;
        float EndScale = 1.f;
        float Opacity = 1.f;
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        FVector FollowOffset = FVector::ZeroVector;
        FVector2D Size = FVector2D(64,64);
        TWeakObjectPtr<AActor> Follow;
        bool bThornVine=false,bWorldVine=false;
        TWeakObjectPtr<AActor> VineTarget;
        FVector VineStart=FVector::ZeroVector,VineEnd=FVector::ZeroVector;
        FVector VineVisibleStart=FVector::ZeroVector,VineVisibleEnd=FVector::ZeroVector;
        float VineProgress=1.f,VineAge=0.f,VineLifetime=.55f;
    };
    UPROPERTY(Transient) TArray<TObjectPtr<URogueArtSpriteComponent>> Sprites;
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Textures;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> MoltenRiver;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MoltenRiverMaterial;
    TArray<FRogueMoltenRiverNode> MoltenRiverNodes;
    FVector MoltenLogicalOffset=FVector::ZeroVector;
    FVector MoltenCenter=FVector::ZeroVector;
    FVector2D MoltenExtent=FVector2D::ZeroVector;
    float MoltenVisualAge=0.f;
    TArray<FEffect> Effects;
    FRogueVFXSnapshot Counters;
    // Spin accepts a magnitude; the emitter enforces screen counterclockwise.
    int32 Emit(ERogueVFXSchool School, int32 Row, FVector Position, FVector2D Size, float Duration,
        bool bWorldHeading = true, float Rotation = 0.f, float StartScale = 1.f, float EndScale = 1.f,
        float Spin = 0.f, FVector Velocity = FVector::ZeroVector, float Delay = 0.f,
        AActor* Follow = nullptr, float Opacity = .85f, bool bLoop = false, int32 CustomCell = INDEX_NONE,UMaterialInterface* MaterialParent=nullptr);
    bool Visible(FVector Position, FVector2D Size) const;
    void Release(int32 Index);
    int32 EmitMastery(FName PowerId,FVector Position,float Radius,FVector Direction,float Duration,AActor* Follow=nullptr);
    void UpdateMastery(int32 Index,float Strength);
    void UpdateThornVine(int32 Index,float Strength);
    void UpdateAscension(int32 Index,float Strength);
    void UpdateMoltenRiver(float Strength);
    void UpdatePowerGeometry(int32 Index,float Strength);
    int32 EmitContour(FName PowerId,FVector Center,float Radius,float Duration,float Opacity,float StartScale=.75f,float EndScale=1.f);
};
