#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueCombatTextSubsystem.generated.h"

class UCanvas;
class APlayerController;
class URogueSettings;

enum class ERogueCombatTextKind : uint8 { NormalDamage, CriticalDamage, Healing };

/** The exact health delta is retained independently of its short label. */
struct FRogueCombatTextEvent
{
    uint32 Id=0;
    FVector WorldLocation=FVector::ZeroVector;
    float Amount=0.f;
    float Age=0.f;
    float Lifetime=1.05f;
    FVector2D StackOffset=FVector2D::ZeroVector;
    ERogueCombatTextKind Kind=ERogueCombatTextKind::NormalDamage;
    bool bSmallTick=false;
    FString DisplayText;
    TWeakObjectPtr<const UObject> Source;
};

struct FRogueCombatTextDrawStats
{
    int32 VisibleEnemies=0,OnScreenEvents=0,DrawnLabels=0;
    int32 NormalLabels=0,CriticalLabels=0,HealingLabels=0;
    bool bCrowded=false;
};

/** Bounded world-space feedback, drawn with original bitmap glyphs. */
UCLASS()
class PROJECTROGUE_API URogueCombatTextSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 MaxEvents=96;
    static constexpr int32 CrowdedEnemyThreshold=60;
    static constexpr int32 CrowdedExitThreshold=50;
    static constexpr int32 CrowdedNormalLabels=32;
    static constexpr int32 CrowdedTotalLabels=48;
    static constexpr float AggregationWindow=.35f;
    static constexpr float SmallHitThreshold=5.f;
    static void AddDamage(const UObject* Context,FVector Location,float Amount,bool bCritical=false,bool bShield=false,bool bPeriodic=false);
    static void AddHealing(const UObject* Context,FVector Location,float Amount);
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    void Draw(UCanvas* Canvas,APlayerController* Player) const;
    void ApplyWorldOffset(const FVector& Offset);
    void Clear() { Events.Reset(); Sequence=0; LastDrawIds.Reset(); LastDrawStats={}; bCrowdedView=false; }
    const TArray<FRogueCombatTextEvent>& GetEvents() const { return Events; }
    const FRogueCombatTextDrawStats& GetLastDrawStats() const { return LastDrawStats; }
    static FString FormatAmount(float Amount,ERogueCombatTextKind Kind=ERogueCombatTextKind::NormalDamage);
    static bool IsVisible(ERogueCombatTextKind Kind,const URogueSettings* Settings);
private:
    friend class URogueCombatWavesAuditSubsystem;
    friend class FRogueCombatTextBufferTest;
    friend class FRogueCombatTextHealingTest;
    friend class FRogueCombatTextPauseTest;
    friend class FRogueCombatTextAggregationTest;
    friend class FRogueCombatTextDensityTest;
    TArray<FRogueCombatTextEvent> Events;
    uint32 Sequence=0;
    struct FDrawCandidate { int32 EventIndex=INDEX_NONE; FVector2D Screen=FVector2D::ZeroVector; float Distance=0.f; };
    TArray<int32> SelectDrawCandidates(const TArray<FDrawCandidate>& Candidates,bool bCrowded,float RetentionDistance) const;
    mutable TSet<uint32> LastDrawIds;
    mutable FRogueCombatTextDrawStats LastDrawStats;
    mutable bool bCrowdedView=false;
    // Only the opt-in unattended rendered audit can hold a captured real hit.
    bool bAuditHold=false;
    mutable double AuditDrawMilliseconds=0;
    mutable int32 AuditDrawSamples=0;
    void Add(FVector Location,float Amount,ERogueCombatTextKind Kind,bool bShield,const UObject* Source=nullptr,bool bPeriodic=false);
    void Advance(float DeltaTime,bool bPlaying,const URogueSettings* Settings);
};
