#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RogueLaunchFlow.generated.h"

enum class ERogueLaunchPhase : uint8
{
    StudioSplash,
    AwaitingConsent,
    MainMenu,
    Rising,
    LobbyReveal,
    Complete
};

/** Presentation only. The existing preparation/lobby and gameplay phases stay intact. */
struct PROJECTROGUE_API FRogueLaunchFlowState
{
    static constexpr float StudioDuration = 1.9f;
    static constexpr float RiseDuration = 1.1f;
    static constexpr float LobbyRevealDuration = .5f;

    ERogueLaunchPhase Phase = ERogueLaunchPhase::StudioSplash;
    bool bStarted = false;
    double StartedAt = 0.;
    double PhaseStartedAt = 0.;
    double Clock = 0.;

    void BeginOnce(double Now, bool bSkip);
    void Update(double Now, bool bConsentInputBlocked);
    bool Play(double Now);
    bool BlocksLobbyInput() const { return Phase != ERogueLaunchPhase::Complete; }
    float PhaseElapsed() const { return float(FMath::Max(0., Clock - PhaseStartedAt)); }
    float SceneTime() const { return float(FMath::Max(0., Clock - StartedAt)); }
    float RiseProgress() const;
    float LobbyFadeOpacity() const;

private:
    void Enter(ERogueLaunchPhase Next);
};

namespace RogueLaunchFlow
{
    PROJECTROGUE_API bool ShouldSkipLaunch(const TCHAR* CommandLine, bool bAutomatedEngine);
}

/** One opening sequence per game instance, including map travel and return to lobby. */
UCLASS()
class PROJECTROGUE_API URogueLaunchSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    void Update(bool bConsentInputBlocked);
    bool Play();
    const FRogueLaunchFlowState& GetState() const { return State; }
    // The dedicated visual audit freezes the presentation between exact captures.
    void AdvanceAuditPresentation(float DeltaSeconds);

private:
    FRogueLaunchFlowState State;
    bool bSkip = false;
    bool bAuditClock = false;
    double AuditClock = 0.;
    double Now() const;
};
