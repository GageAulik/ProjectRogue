#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueLobbyProp.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** Ground contacts are stored relative to the editable prop foot, in world XY units. */
USTRUCT(BlueprintType)
struct FRogueLobbyContactPolygon
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby") TArray<FVector2D> Points;
};

/** A saved, individually editable lobby prop. Construction never changes its actor transform. */
UCLASS()
class PROJECTROGUE_API ARogueLobbyProp : public AActor
{
    GENERATED_BODY()
public:
    ARogueLobbyProp();
    virtual void PostRegisterAllComponents() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual bool ShouldTickIfViewportsOnly() const override;
    UFUNCTION(CallInEditor, BlueprintCallable, Category="Lobby") void RefreshArt();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby") FName LayerId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby") FName ServiceId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Art") TObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Art") FVector2D NativeSize=FVector2D(32,32);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Art") FVector2D Pivot=FVector2D(.5,1);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Art") bool bBackground=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Art") bool bGoldenLight=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Art") bool bVisibleInLobby=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Service") bool bInteractionOwner=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Service") FVector InteractionOffset=FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Service") float PromptHeight=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Contact", meta=(ClampMin="0")) float BlockerRadius=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Contact") FVector BlockerOffset=FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobby|Contact") TArray<FRogueLobbyContactPolygon> ContactPolygons;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Lobby") TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Lobby") TObjectPtr<UStaticMeshComponent> GoldenGround;

    void SetLobbyActive(bool bActive);
    FVector GetInteractionPosition() const;
    FVector GetPromptAnchor() const;
    bool IsContactClear(const FVector& Position,float Radius) const;
    FVector ResolveContact(const FVector& Position,float Radius) const;
    static ARogueLobbyProp* FindForService(const UWorld* World,FName Id);
    static FVector ServiceFoot(const UObject* Context,int32 Index);
    static FVector ServiceApproach(const UObject* Context,int32 Index);
    static bool IsPositionClear(const UWorld* World,const FVector& Position,float Radius);
    static FVector ResolveContacts(const UWorld* World,const FVector& Position,float Radius);
    static constexpr float WorldUnitsPerPixel=3.f;
    // Versioned campfire art changes its rendered canvas, never saved prop data.
    FVector2D GetEffectiveNativeSize() const;
    FVector2D GetEffectivePivot() const;
    int32 GetCampfireFrame() const{return CampfireFrame;}
private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GroundMaterial;
    int32 CampfireFrame=INDEX_NONE;
    void UpdateCampfireAnimation();
    void UpdateFootSorting();
    TArray<FVector2D> WorldPolygon(const FRogueLobbyContactPolygon& Polygon) const;
};
