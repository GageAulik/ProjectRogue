#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueWarningSigil.generated.h"

class URogueArtSpriteComponent;
class ARogueEnemy;
enum class ERogueWarningShape : uint8 { Circle, Cone, Lane, Capsule, Ring };
enum class ERogueWarningPresentation : uint8 { Cast, Released, Active };
enum class ERogueWarningActiveStyle : uint8 { Full, StompWave, ChargeHead, FissureLane };
/** Dunes-only visual vocabulary; never changes a captured attack footprint. */
enum class ERogueDunesWarningStyle : uint8 { None, Thrust, Sweep, Burrow, Volley, Charge, Stomp, Beam, Columns, Rings };

/** Essential, pause-aware ground warning. Cosmetic only; the caster owns hit geometry. */
UCLASS(Transient, NotPlaceable)
class PROJECTROGUE_API ARogueWarningSigil : public AActor
{
    GENERATED_BODY()
public:
    ARogueWarningSigil();
    static ARogueWarningSigil* Spawn(UWorld* World,FVector Position,float Radius,float Duration,FLinearColor Color);
    static ARogueWarningSigil* SpawnCone(UWorld* World,FVector Origin,FVector Facing,float Radius,float HalfAngle,float Duration,FLinearColor Color);
    static ARogueWarningSigil* SpawnLane(UWorld* World,FVector Start,FVector End,float HalfWidth,float Duration,FLinearColor Color,bool bRoundedEnds=false);
    static ARogueWarningSigil* SpawnRing(UWorld* World,FVector Center,float InnerRadius,float OuterRadius,float Duration,FLinearColor Color);
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> Art;
    float GetRadius() const {return WarningRadius;}
    float GetInnerRadius() const {return InnerRadius;}
    float GetHalfLength() const {return HalfLength;}
    float GetHalfWidth() const {return HalfWidth;}
    float GetRemainingTime() const;
    float GetInitialDuration() const {return InitialDuration;}
    float GetCastProgress() const;
    float GetWindupProgress() const {return GetCastProgress();}
    ARogueEnemy* GetCaster() const;
    uint32 GetCastSerial() const {return CastSerial;}
    ERogueWarningPresentation GetPresentation() const {return Presentation;}
    ERogueWarningActiveStyle GetActiveStyle() const {return ActiveStyle;}
    void BindCast(ARogueEnemy* Source,uint32 Serial,float Duration);
    void CompleteCast(bool bPersistent=false,ERogueWarningActiveStyle Style=ERogueWarningActiveStyle::Full);
    /** Called by a real damage pulse, never by the warning's cosmetic clock. */
    void ShowActiveImpact();
    /** Opt-in active color and separate interior/border alpha; cast geometry and clocks are unchanged. */
    void SetActivePresentation(FLinearColor Color,float FillOpacity,float EdgeOpacity,float ImpactScale=0.f);
    float GetActiveImpactStrength() const {return ActiveImpactRemaining/.16f*ActiveImpactScale;}
    bool HasImportedArt() const;
    bool UsesAnalyticMaterial() const {return HasImportedArt();}
    ERogueWarningShape GetShape() const {return Shape;}
    bool ContainsPoint(const FVector& WorldPoint) const;
    /** Spatial fill at the current cast clock; also used by native attack traces. */
    bool IsPointFilled(const FVector& WorldPoint) const;
    FVector2D GetActiveRadialBand() const;
    /** Keep individual hit/AI previews, but draw connected lane unions once. */
    static void StyleDunesCast(const TArray<TWeakObjectPtr<AActor>>& Warnings,ERogueDunesWarningStyle Style,int32 SegmentsPerRibbon=0);
    ERogueDunesWarningStyle GetDunesStyle() const {return DunesStyle;}
    bool IsDunesVisualLeader() const {return !bDunesVisualFollower;}
    int32 GetDunesVisualSegmentCount() const {return DunesVisualSegmentCount;}
    /** Drawn union on the leader; followers draw nothing but keep hit previews. */
    bool ContainsDunesPresentationPoint(const FVector& WorldPoint) const;
private:
    static ARogueWarningSigil* SpawnShape(UWorld* World,FVector Position,FVector Facing,ERogueWarningShape Shape,float Radius,float InnerRadius,float HalfLength,float HalfWidth,float HalfAngle,float Duration,FLinearColor Color);
    ERogueWarningShape Shape=ERogueWarningShape::Circle;
    float WarningRadius=1.f;
    float InnerRadius=0.f,HalfLength=0.f,HalfWidth=0.f,HalfAngle=0.f;
    bool bAnalytic=false;
    float Remaining=0.f;
    float InitialDuration=1.f;
    TWeakObjectPtr<ARogueEnemy> Caster;
    uint32 CastSerial=0;
    bool bBound=false;
    ERogueWarningPresentation Presentation=ERogueWarningPresentation::Cast;
    ERogueWarningActiveStyle ActiveStyle=ERogueWarningActiveStyle::Full;
    float ReleaseHold=0.f;
    bool bJustCompleted=false;
    float ActiveImpactRemaining=0.f;
    bool bJustImpacted=false;
    ERogueDunesWarningStyle DunesStyle=ERogueDunesWarningStyle::None;
    bool bDunesVisualFollower=false;
    int32 DunesVisualSegmentCount=0;
    TArray<TWeakObjectPtr<ARogueWarningSigil>> DunesVisualGroup;
    void SetDunesVisual(ERogueDunesWarningStyle Style,const TArray<ARogueWarningSigil*>& Group);
    void RestoreShapeMaterialParameters();
    void RefreshMaterial();
    FLinearColor WarningColor=FLinearColor::White;
    bool bCustomActivePresentation=false;
    FLinearColor ActiveColor=FLinearColor::White;
    float ActiveFillOpacity=.18f,ActiveEdgeOpacity=.87f,ActiveImpactScale=1.f;
};
