#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueTypes.h"
#include "RoguePickup.generated.h"

class URogueSpriteComponent;
class URogueArtSpriteComponent;
class ARogueGameMode;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class ERoguePickupKind : uint8 { Experience, Equipment, Heart, Magnet, OdynLightning, Obol, PowerScroll, DivineSpark };

UCLASS()
class PROJECTROGUE_API ARoguePickup : public AActor
{
    GENERATED_BODY()
public:
    ARoguePickup();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY(BlueprintReadOnly) int64 ExperienceAmount = 1;
    UPROPERTY(BlueprintReadOnly) int32 ExperienceTier = 0;
    UPROPERTY(BlueprintReadOnly) int32 ObolAmount = 0;
    UPROPERTY(BlueprintReadOnly) bool bEquipment = false;
    UPROPERTY(BlueprintReadOnly) ERoguePickupKind Kind = ERoguePickupKind::Experience;
    UPROPERTY(BlueprintReadOnly) float HealingFraction = .15f;
    UPROPERTY(BlueprintReadOnly) FRogueItem Item;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> CrystalArt;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Halo;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> RarityBadge;
    // Owned by this pickup: streaming/rebasing/destruction cannot orphan it.
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> EquipmentBeam;
    static constexpr float EquipmentBeamWidth=24.f;
    static constexpr float EquipmentBeamHeight=132.f;
    // Zero identifies manually spawned/test shards; positive IDs belong to the run ledger.
    int64 ExperienceRecordId = 0;
    int64 EquipmentRecordId = 0;
    int64 ObolRecordId = 0;
    int64 PowerScrollRecordId = 0;
    int64 DivineSparkRecordId = 0;
    void InitializeExperience(int64 Amount);
    // Only the XP ledger owns these reusable presentations. Inactive actors cannot collect.
    void ActivateExperience(int64 Amount,int64 RecordId,const FVector& Position);
    void DeactivateExperience();
    void InitializeObols(int32 Amount);
    void InitializeEquipment(const FRogueItem& InItem);
    void InitializeHeart(float Fraction = .15f);
    void InitializeMagnet();
    void InitializeOdynLightning();
    void InitializePowerScroll(int64 RewardId);
    void InitializeDivineSpark(int64 RewardId);
    void SetDivineSparkShielded(bool bShielded);
    bool IsDivineSparkShielded() const { return bSparkShielded; }
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> DivineSparkShield;
    static bool GetOdynIconUV(FVector2D& Min,FVector2D& Size);
    bool IsConsumed() const { return bConsumed; }
    void AttractGlobally();
    bool IsGloballyAttracted() const { return bGlobalMagnet; }
    bool IsAttracted() const { return bMagnetized; }
    bool TryCollect();
    bool IsUsingExperienceArt() const;
private:
    friend class URoguePowerScrolls;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> EquipmentBeamMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DivineSparkShieldMaterial;
    bool bSparkShielded=false;
    float SparkShieldDropRemaining=0.f;
    void UpdateDivineSparkShield();
    bool bMagnetized = false;
    bool bGlobalMagnet = false;
    bool bConsumed = false;
    float AttractionSpeed = 120.f;
    float Age = 0.f;
    void ConfigureHalo(FLinearColor Color, float Size);
    void ConfigureEquipmentBeam();
    void UpdateEquipmentBeamVisibility();
};
