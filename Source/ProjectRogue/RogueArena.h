#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
#include "RogueArena.generated.h"

class UStaticMeshComponent;
class URogueSpriteComponent;
class URogueArtSpriteComponent;
class UMaterialInstanceDynamic;
struct FRogueArtRegion;

struct FRogueParallaxSnapshot
{
    FVector BasePosition=FVector::ZeroVector;
    FVector WorldPosition=FVector::ZeroVector;
    float Opacity=1.f,Parallax=0.f;
    FBox2D ScreenBounds=FBox2D(ForceInit);
};

struct FRogueSceneryUpdateStats
{
    double LastMilliseconds=0,MeanMilliseconds=0,MaximumMilliseconds=0;
    int32 EvaluatedProps=0,ProjectedProps=0;
    uint64 Samples=0;
};

UCLASS(ClassGroup=(Rogue), meta=(BlueprintSpawnableComponent))
class PROJECTROGUE_API URogueGroundComponent : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    URogueGroundComponent();
    virtual void OnRegister() override;
    UPROPERTY(EditAnywhere, Category="Ground") FLinearColor GroundTint=FLinearColor::White;
    UPROPERTY(EditAnywhere, Category="Ground") bool bTextured=false;
    UPROPERTY(EditAnywhere, Category="Ground") float Tiling=1.f;
    UPROPERTY(EditAnywhere, Category="Ground") FName Surface=TEXT("Paving");
};

/** The authored Shores of Styx arena. Deterministic props, open lanes and soft circular blockers. */
UCLASS()
class PROJECTROGUE_API ARogueArena : public AActor
{
    GENERATED_BODY()
public:
    ARogueArena();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintPure) static FVector ResolveMovement(const FVector& From, const FVector& To, float Radius, const UObject* WorldContext = nullptr);
    static FVector ResolveFlyingMovement(const FVector& From,const FVector& To,float Radius,const UObject* WorldContext=nullptr);
    static bool IsPositionClear(const FVector& Position,float Radius,const UObject* WorldContext=nullptr,bool bFlying=false,bool bIgnoreWater=false);
    static bool IsWaterPathClear(const FVector& From,const FVector& To,float Radius,const UObject* WorldContext=nullptr);
    bool IsExperienceMergePathClear(const FVector& From,const FVector& To) const;
    static FVector FindGroundSteeringTarget(const FVector& From,const FVector& Goal,float Radius,const UObject* WorldContext=nullptr);
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Arena") void BuildArena();
    void SetSanctuary(bool bEnabled);
    void SetExpeditionMap(FName MapId);
    bool IsAshenDunesMap() const { return ExpeditionMapId==TEXT("AshenDunes"); }
    bool IsCausewayMap() const { return ExpeditionMapId==TEXT("MourningCauseway"); }
    FVector ToLogicalPosition(FVector Local) const { return Local+FVector(double(LogicalOrigin.X)*ChunkSize,double(LogicalOrigin.Y)*ChunkSize,0); }
    FVector ToLocalPosition(FVector Logical) const { return Logical-FVector(double(LogicalOrigin.X)*ChunkSize,double(LogicalOrigin.Y)*ChunkSize,0); }
    int32 BreakDunesColumnsAlongLine(const FVector& From,const FVector& To,float HalfWidth);
    void RefreshStreaming(const FVector& Position, bool bImmediate = false);
    void RebaseIfNeeded();
    int32 GetActiveChunkCount() const { return Chunks.Num(); }
    void GetActiveChunkKeys(TArray<FIntPoint>& OutKeys) const { Chunks.GetKeys(OutKeys); }
    int32 GetActivePieceCount() const;
    int32 GetAmbientAnimationCount() const;
    uint32 GetChunkLayoutSignature(FIntPoint Coordinate) const;
    int32 GetChunkRenderedPieceCount(FIntPoint Coordinate) const;
    void GetParallaxSnapshots(TArray<FRogueParallaxSnapshot>& Out) const;
    int32 GetForegroundFadeCount() const;
    bool GetSceneryWorldAnchor(FName Tag,FVector& Out) const;
    FRogueSceneryUpdateStats GetSceneryUpdateStats() const { return SceneryUpdateStats; }
    FIntPoint GetLogicalChunk(const FVector& Position) const;
    static uint32 ChunkSeed(FIntPoint Coordinate, int32 Seed = 714);
    static constexpr int32 ChunkSize = 1536;
    static constexpr int32 StreamRadius = 2;
    FIntPoint LogicalOrigin = FIntPoint::ZeroValue;
    bool bSanctuary = true;
    int32 RebaseCount = 0;
    UPROPERTY(EditAnywhere, Category="Arena") int32 DecorationSeed = 714;
private:
    friend class FRogueFormationMotionTest;
    friend class FRogueShieldBlockingTest;
    friend class FRogueEnvironmentLightingTest;
    friend class FRogueUndertowTest;
    friend class FRogueDunesTerrainTest;
    friend class FRogueEnemyCloseMeleeTest;
    friend class FRogueCausewayRolesTest;
    friend class FRogueExperienceTerrainTest;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    struct FScenery
    {
        TWeakObjectPtr<URogueArtSpriteComponent> Component;
        TWeakObjectPtr<URogueArtSpriteComponent> Motion;
        TWeakObjectPtr<UStaticMeshComponent> Shadow;
        TWeakObjectPtr<UStaticMeshComponent> SecondFootShadow;
        FVector ShadowFootOffset=FVector::ZeroVector;
        FVector2D ShadowBaseSize=FVector2D::ZeroVector;
        FVector2D ShadowUVMin=FVector2D::ZeroVector,ShadowUVSize=FVector2D(1,1),ShadowAnchor=FVector2D(.5,1);
        bool bDirectionalShadow=false,bShadowLightingEnabled=false;
        FVector Foot=FVector::ZeroVector;
        FVector BasePosition=FVector::ZeroVector;
        FVector2D Size=FVector2D::ZeroVector;
        FLinearColor Tint=FLinearColor::White;
        float Parallax=0.f,Opacity=1.f,ShadowOpacity=-1.f;
        FBox2D ScreenBounds=FBox2D(ForceInit);
    };
    struct FBlocker { FVector2D Center;float Radius=29.f;bool bBlocksFlight=true; };
    static FVector ResolveMovementInternal(const FVector& From,const FVector& To,float Radius,const UObject* WorldContext,bool bFlying);
    struct FChunk
    {
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Components;
        TArray<FBlocker> Blockers;
        TArray<FScenery> Scenery;
        uint32 Signature=0;
    };
    TArray<FScenery> SanctuaryScenery;
    TArray<FBlocker> SanctuaryBlockers;
    FRogueSceneryUpdateStats SceneryUpdateStats;
    TMap<FIntPoint, FChunk> Chunks;
    TArray<FIntPoint> PendingChunks;
    FIntPoint LastCenter = FIntPoint(MAX_int32, MAX_int32);
    FChunk* BuildingChunk = nullptr;
    void ClearGeometry();
    void BuildSanctuary();
    void BuildSanctuaryUpgrades();
    void BuildLobbyFloor();
    void UpdateLobbyAmbient(float DeltaSeconds);
    UStaticMeshComponent* LobbySolid(const TCHAR* Shape,FVector Position,FVector Size,FLinearColor Tint,FRotator Rotation=FRotator::ZeroRotator);
    URogueArtSpriteComponent* LobbyProp(FName Asset,FName Tag,FVector Foot,FVector2D NativeSize,FVector2D Anchor,FLinearColor LightColor=FLinearColor::Black,float LightRadius=0.f);
    struct FLobbyIdle { TWeakObjectPtr<URogueSpriteComponent> Sprite;TWeakObjectPtr<UStaticMeshComponent> Shadow;FVector Foot;FName Character; };
    TArray<FLobbyIdle> LobbyIdleHeroes;
    struct FLobbyParticle { TWeakObjectPtr<UStaticMeshComponent> Mesh;FVector Foot;float Phase;bool bSmoke; };
    TArray<FLobbyParticle> LobbyParticles;
    TWeakObjectPtr<URogueArtSpriteComponent> LobbyFire;
    TWeakObjectPtr<UMaterialInstanceDynamic> LobbyWater;
    float LobbyClock=0.f;
    int32 LobbyFireFrame=INDEX_NONE;
    void BuildChunk(FIntPoint Coordinate);
    void BuildDunesChunk(FIntPoint Coordinate);
    void BuildCausewayChunk(FIntPoint Coordinate);
    UStaticMeshComponent* DunesProp(FName Name,FVector Position,float Width,float Height);
    FName ExpeditionMapId=TEXT("ShoresOfStyx");
    TSet<FIntPoint> BrokenDunesColumns;
    void RemoveChunk(FIntPoint Coordinate);
    void Track(UStaticMeshComponent* Component);
    void UpdateScenery(float DeltaSeconds);
    UStaticMeshComponent* AddContactShadow(FVector Position,float Width,float Depth);
    void ConfigureSceneryShadow(FScenery& Scenery,const FRogueArtRegion& Region);
    void AddLobbyForeground();
    UStaticMeshComponent* Prop(FName Name, FVector Position, float Width, float Height, FLinearColor Tint=FLinearColor::White);
    URogueArtSpriteComponent* AmbientMotion(int32 Row,FVector FootPosition,float Width,float Height,float Phase,FLinearColor Tint=FLinearColor::White);
    float AnimationPhase(const FVector& Position) const;
    UStaticMeshComponent* Ground(FVector Position, FVector2D Size, FLinearColor Color, bool bTextured=false, float Tiling=1.f,FName Surface=TEXT("Paving"));
};
