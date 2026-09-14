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

/** Bounded world-space feedback, drawn with original bitmap glyphs. */
UCLASS()
class PROJECTROGUE_API URogueCombatTextSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 MaxEvents=96;
    static void AddDamage(const UObject* Context,FVector Location,float Amount,bool bCritical=false,bool bShield=false);
    static void AddHealing(const UObject* Context,FVector Location,float Amount);
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    void Draw(UCanvas* Canvas,APlayerController* Player) const;
    void ApplyWorldOffset(const FVector& Offset);
    void Clear() { Events.Reset(); Sequence=0; }
    const TArray<FRogueCombatTextEvent>& GetEvents() const { return Events; }
    static FString FormatAmount(float Amount);
    static bool IsVisible(ERogueCombatTextKind Kind,const URogueSettings* Settings);
private:
    friend class URogueCombatWavesAuditSubsystem;
    friend class FRogueCombatTextBufferTest;
    friend class FRogueCombatTextHealingTest;
    friend class FRogueCombatTextPauseTest;
    TArray<FRogueCombatTextEvent> Events;
    uint32 Sequence=0;
    // Only the opt-in unattended rendered audit can hold a captured real hit.
    bool bAuditHold=false;
    mutable double AuditDrawMilliseconds=0;
    mutable int32 AuditDrawSamples=0;
    void Add(FVector Location,float Amount,ERogueCombatTextKind Kind,bool bShield,const UObject* Source=nullptr);
    void Advance(float DeltaTime,bool bPlaying,const URogueSettings* Settings);
};
