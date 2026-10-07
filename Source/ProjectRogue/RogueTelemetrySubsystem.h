#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "RogueTelemetryQueue.h"
#include "RogueTelemetrySubsystem.generated.h"

class FJsonObject;
class IHttpRequest;
struct FRogueTelemetryStorage;

/** Consent and delivery outlive worlds; only completed, consented runs enter this queue. */
UCLASS()
class PROJECTROGUE_API URogueTelemetrySubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return !IsTemplate() && bInitialized; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override;

    bool IsSharingEnabled() const { return bSharingEnabled; }
    bool AreSharingPreferencesLoaded() const { return bLoaded; }
    bool HasSharingDecision() const { return bDecisionMade; }
    bool IsStartupConsentPending() const { return bRequireStartupDecision && (!bLoaded || !bDecisionMade); }
    void SetSharingEnabled(bool bEnabled);
    FString GetStatusText() const;
    /** Local diagnostics contain delivery metadata only, never report contents or machine details. */
    TSharedPtr<FJsonObject> BuildDeliveryDiagnostics() const;
    FString GetTesterLabel() const { return TesterLabel; }
    void SetTesterLabel(const FString& Label);
    void BeginRun(const FGuid& RunId);
    void SubmitFinishedRun(const TSharedPtr<FJsonObject>& Report, const FString& RunKind = TEXT("human"));

private:
    bool bInitialized = false;
    bool bLoaded = false;
    bool bSharingEnabled = false;
    bool bDecisionMade = false;
    bool bRequireStartupDecision = true;
    bool bPreferenceChanged = false;
    bool bLabelChanged = false;
    bool bAllowLocalhostHttp = false;
    bool bAutomatedSession = false;
    bool bLocalDeliveryAudit = false;
    uint32 ConsentGeneration = 0;
    uint32 RequestSerial = 0;
    FString RootDirectory, EndpointUrl, InstallationId, TesterLabel, SourceCommit, BuildVersion;
    FString LastStatus, ReadyRequestId, PreparingRequestId;
    FString DeliveryState = TEXT("loading"), DeliveryReportId, DeliveryUpdatedUtc, LastDiagnosticsFingerprint;
    int32 DeliveryAttempts = 0, DeliveryHttpCode = 0;
    FGuid EligibleRunId;
    RogueTelemetry::FQueue Queue;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;
    TSharedPtr<FRogueTelemetryStorage, ESPMode::ThreadSafe> Storage;

    bool IsGameplayActive() const;
    FString GetDispatchBlocker() const;
    void TryDispatchPending();
    void SetDeliveryState(const FString& State, const FString& ReportId = FString(), int32 HttpCode = 0, int32 Attempts = -1);
    void PersistDeliveryDiagnostics();
    void CancelRequest();
    void PersistPreferences(bool bPurgePending);
    void PersistReport(const RogueTelemetry::FPendingReport& Report, bool bExport, bool bPrepareRequest);
    void RemovePending(const FString& Id);
    void StartRequest(const FString& Id);
};
