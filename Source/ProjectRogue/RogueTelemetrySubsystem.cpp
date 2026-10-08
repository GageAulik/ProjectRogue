#include "RogueTelemetrySubsystem.h"

#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Misc/ScopeLock.h"
#include "RogueGameMode.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace RogueTelemetry;
    struct FSharingPreferences
    {
        bool bDecisionMade = false;
        bool bEnabled = false;
        FString TesterLabel;
    };

    FSharingPreferences DecodeSharingPreferences(const TSharedPtr<FJsonObject>& Json)
    {
        FSharingPreferences Result;
        // Missing, unknown-version or malformed preferences require a fresh choice.
        if (!Json || !Json->HasTypedField<EJson::Number>(TEXT("consent_version"))
            || Json->GetNumberField(TEXT("consent_version")) != 1
            || !Json->HasTypedField<EJson::Boolean>(TEXT("enabled"))) return Result;
        if (Json->HasField(TEXT("decision_made")))
        {
            if (!Json->HasTypedField<EJson::Boolean>(TEXT("decision_made"))
                || !Json->GetBoolField(TEXT("decision_made"))) return Result;
        }
        // A valid pre-prompt version-1 enabled value records a prior explicit setting.
        Result.bDecisionMade = true;
        Result.bEnabled = Json->GetBoolField(TEXT("enabled"));
        Json->TryGetStringField(TEXT("tester_label"), Result.TesterLabel);
        return Result;
    }

    TSharedRef<FJsonObject> SharingPreferencesJson(bool bEnabled, bool bDecisionMade, const FString& TesterLabel)
    {
        const auto Json = MakeShared<FJsonObject>();
        Json->SetNumberField(TEXT("consent_version"), 1);
        Json->SetBoolField(TEXT("decision_made"), bDecisionMade);
        Json->SetBoolField(TEXT("enabled"), bEnabled && bDecisionMade);
        Json->SetStringField(TEXT("tester_label"), TesterLabel);
        return Json;
    }

    FString JsonString(const TSharedRef<FJsonObject>& Object)
    {
        FString Result;
        FJsonSerializer::Serialize(Object, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result));
        return Result;
    }

    TSharedPtr<FJsonObject> ReadJson(const FString& Path, int64 Limit)
    {
        const int64 Size = IFileManager::Get().FileSize(*Path);
        if (Size <= 0 || Size > Limit) return nullptr;
        FString Text;
        TSharedPtr<FJsonObject> Json;
        if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json)) return nullptr;
        return Json;
    }

    bool AtomicWrite(const FString& Path, const FString& Text)
    {
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
        const FString Temporary = Path + TEXT(".tmp");
        if (!FFileHelper::SaveStringToFile(Text, *Temporary, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
        return IFileManager::Get().Move(*Path, *Temporary, true, true);
    }

    FString PendingPath(const FString& Directory, const FString& Id) { return Directory / TEXT("Pending") / (Id + TEXT(".json")); }

    void PurgePending(const FString& Directory)
    {
        // Only this subsystem's direct files are touched, never reports or save games.
        TArray<FString> Files;
        IFileManager::Get().FindFiles(Files, *(Directory / TEXT("Pending") / TEXT("*")), true, false);
        for (const FString& File : Files) IFileManager::Get().Delete(*(Directory / TEXT("Pending") / File), false, true);
    }

    FString PendingJson(const FPendingReport& Report)
    {
        // Keeping the payload as a string also preserves identical bytes for retries.
        TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
        Json->SetStringField(TEXT("report_id"), Report.Id);
        Json->SetStringField(TEXT("payload"), Report.Body);
        Json->SetNumberField(TEXT("attempts"), Report.Attempts);
        Json->SetNumberField(TEXT("next_attempt_utc"), Report.NextAttemptUtc);
        return JsonString(Json);
    }

    bool IsConsentedPayload(const FString& Body, const FString& Id)
    {
        TSharedPtr<FJsonObject> Json;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), Json) || !Json) return false;
        FString ReportId;
        double Version = 0;
        const TSharedPtr<FJsonObject>* Consent = nullptr;
        bool bEnabled = false;
        return Json->TryGetStringField(TEXT("report_id"), ReportId) && ReportId == Id
            && Json->TryGetNumberField(TEXT("schema_version"), Version) && Version == 1
            && Json->TryGetObjectField(TEXT("consent"), Consent) && (*Consent)->TryGetBoolField(TEXT("enabled"), bEnabled) && bEnabled;
    }
}

/** A single background worker serializes disk changes. It owns no UObjects and is never joined on exit. */
struct FRogueTelemetryStorage : TSharedFromThis<FRogueTelemetryStorage, ESPMode::ThreadSafe>
{
    struct FJob { FString Key; TFunction<void()> Work; };
    FCriticalSection Mutex;
    TArray<FJob> Jobs;
    bool bRunning = false;
    FString PreferencesJson;
    bool bPurgeRequested = false;
    TAtomic<uint32> ConsentEpoch {0};

    bool Enqueue(const FString& Key, TFunction<void()> Work)
    {
        bool bStart = false;
        {
            FScopeLock Lock(&Mutex);
            if (FJob* Existing = Jobs.FindByPredicate([&](const FJob& Job) { return Job.Key == Key; })) Existing->Work = MoveTemp(Work);
            else
            {
                if (Jobs.Num() >= 96) return false;
                Jobs.Add({Key, MoveTemp(Work)});
            }
            if (!bRunning) { bRunning = true; bStart = true; }
        }
        if (bStart)
        {
            const auto Self = AsShared();
            Async(EAsyncExecution::ThreadPool, [Self]()
            {
                for (;;)
                {
                    TFunction<void()> Next;
                    {
                        FScopeLock Lock(&Self->Mutex);
                        if (Self->Jobs.IsEmpty()) { Self->bRunning = false; return; }
                        Next = MoveTemp(Self->Jobs[0].Work);
                        Self->Jobs.RemoveAt(0);
                    }
                    Next();
                }
            });
        }
        return true;
    }
};

void URogueTelemetrySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    bInitialized = true;
    RootDirectory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Telemetry"));
    bAutomatedSession = GIsAutomationTesting || IsRunningCommandlet() || FApp::IsUnattended() || FApp::IsBenchmarking()
        || FParse::Param(FCommandLine::Get(), TEXT("RogueBalance"))
        || FParse::Param(FCommandLine::Get(), TEXT("RogueArtPreview"))
        || FString(FCommandLine::Get()).Contains(TEXT("Audit"));
    bRequireStartupDecision = !bAutomatedSession;
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("RogueTelemetryConsentAudit"))) bRequireStartupDecision = true;
    if (FParse::Param(FCommandLine::Get(), TEXT("RogueLaunchAudit"))
        && FParse::Param(FCommandLine::Get(), TEXT("RogueLaunchConsentAudit"))) bRequireStartupDecision = true;
    RootDirectory /= TEXT("Development");
#endif
    if (bAutomatedSession) RootDirectory /= TEXT("Automation");
    GConfig->GetString(TEXT("RogueTelemetry"), TEXT("EndpointUrl"), EndpointUrl, GGameIni);
    EndpointUrl.TrimStartAndEndInline();
    GConfig->GetBool(TEXT("RogueTelemetry"), TEXT("AllowLocalhostHttp"), bAllowLocalhostHttp, GGameIni);
    GConfig->GetString(TEXT("RogueTelemetry"), TEXT("SourceCommit"), SourceCommit, GGameIni);
    GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), BuildVersion, GGameIni);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("RogueTelemetryDeliveryAudit")))
    {
        FString AuditEndpoint, AuditUserDirectory;
        const bool bExplicitEndpoint = FParse::Value(FCommandLine::Get(), TEXT("RogueTelemetryAuditEndpoint="), AuditEndpoint);
        const bool bIsolated = FParse::Value(FCommandLine::Get(), TEXT("UserDir="), AuditUserDirectory)
            && !AuditUserDirectory.IsEmpty()
            && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),
                FPaths::ConvertRelativePathToFull(AuditUserDirectory));
        AuditEndpoint.TrimStartAndEndInline();
        bLocalDeliveryAudit = bIsolated && bExplicitEndpoint && AuditEndpoint.StartsWith(TEXT("http://"))
            && RogueTelemetry::IsAllowedEndpoint(AuditEndpoint, true);
        // A malformed audit launch must never inherit the real collector or real player preferences.
        EndpointUrl = bLocalDeliveryAudit ? AuditEndpoint : FString();
        bAllowLocalhostHttp = bLocalDeliveryAudit;
    }
#endif
    Storage = MakeShared<FRogueTelemetryStorage, ESPMode::ThreadSafe>();
    const FString Directory = RootDirectory;
    const FString RevisionPath = FPaths::ConvertRelativePathToFull(FString(FPlatformProcess::BaseDir()) / TEXT("../../../SOURCE-REVISION.json"));
    const TWeakObjectPtr<URogueTelemetrySubsystem> WeakThis(this);
    Storage->Enqueue(TEXT("initialize"), [Directory, RevisionPath, WeakThis]()
    {
        FString Id, Revision;
        if (const auto Manifest = ReadJson(RevisionPath, 64 * 1024)) Manifest->TryGetStringField(TEXT("source_commit"), Revision);
        if (Revision.Len() < 7 || Revision.Len() > 64) Revision.Reset();
        else for (TCHAR Character : Revision) if (!FChar::IsHexDigit(Character)) { Revision.Reset(); break; }
        const FSharingPreferences Preferences = DecodeSharingPreferences(ReadJson(Directory / TEXT("preferences.json"), 4096));
        const auto PreviousDelivery = ReadJson(Directory / TEXT("delivery-status.json"), 8192);
        if (IFileManager::Get().FileSize(*(Directory / TEXT("installation-id.txt"))) <= 128)
            FFileHelper::LoadFileToString(Id, *(Directory / TEXT("installation-id.txt")));
        Id.TrimStartAndEndInline();
        if (!RogueTelemetry::IsReportId(Id))
        {
            Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
            if (!AtomicWrite(Directory / TEXT("installation-id.txt"), Id)) Id.Reset();
        }
        RogueTelemetry::FQueue Loaded;
        if (!Preferences.bDecisionMade || !Preferences.bEnabled) PurgePending(Directory);
        else
        {
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(Directory / TEXT("Pending") / TEXT("*.json")), true, false);
            Files.Sort();
            for (const auto& File : Files)
            {
                const FString Path = Directory / TEXT("Pending") / File;
                RogueTelemetry::FPendingReport Report;
                bool bValid = false;
                // JSON string escaping can approximately double a packet's on-disk size.
                if (const auto Json = ReadJson(Path, RogueTelemetry::MaxReportBytes * 2 + 4096))
                {
                    double Attempts = 0, Next = 0;
                    bValid = Json->TryGetStringField(TEXT("report_id"), Report.Id) && File == Report.Id + TEXT(".json")
                        && Json->TryGetStringField(TEXT("payload"), Report.Body)
                        && Json->TryGetNumberField(TEXT("attempts"), Attempts) && FMath::IsFinite(Attempts)
                        && Attempts >= 0 && Attempts < RogueTelemetry::MaxAttempts
                        && Json->TryGetNumberField(TEXT("next_attempt_utc"), Next) && FMath::IsFinite(Next)
                        && IsConsentedPayload(Report.Body, Report.Id);
                    if (bValid)
                    {
                        Report.Attempts = static_cast<int32>(Attempts);
                        bValid = Attempts == Report.Attempts;
                        Report.NextAttemptUtc = FMath::Clamp(Next, 0., static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp()) + 3600.);
                        Report.bSaved = true;
                    }
                }
                if (!bValid || !Loaded.Add(MoveTemp(Report))) IFileManager::Get().Delete(*Path, false, true);
            }
        }
        AsyncTask(ENamedThreads::GameThread, [WeakThis, Preferences, Id, Revision, PreviousDelivery, Loaded = MoveTemp(Loaded)]() mutable
        {
            if (auto* Self = WeakThis.Get(); Self && Self->bInitialized)
            {
                Self->InstallationId = Id;
                if (!Revision.IsEmpty()) Self->SourceCommit = Revision;
                if (!Self->bPreferenceChanged)
                {
                    Self->bDecisionMade = Preferences.bDecisionMade;
                    Self->bSharingEnabled = Preferences.bEnabled;
                }
                if (!Self->bLabelChanged) Self->TesterLabel = Preferences.TesterLabel.Left(64);
                if (Self->bDecisionMade && Self->bSharingEnabled && Self->ConsentGeneration == 0) Self->Queue = MoveTemp(Loaded);
                Self->bLoaded = true;
                if (PreviousDelivery && Self->Queue.All().IsEmpty() && Self->bSharingEnabled)
                {
                    FString PreviousState, PreviousId;
                    if (PreviousDelivery->TryGetStringField(TEXT("state"), PreviousState)
                        && (PreviousState == TEXT("accepted") || PreviousState == TEXT("duplicate") || PreviousState == TEXT("rejected") || PreviousState == TEXT("exhausted"))
                        && PreviousDelivery->TryGetStringField(TEXT("report_id"), PreviousId) && RogueTelemetry::IsReportId(PreviousId))
                    {
                        Self->DeliveryState = PreviousState; Self->DeliveryReportId = PreviousId;
                        double Attempts = 0, HttpCode = 0;
                        PreviousDelivery->TryGetNumberField(TEXT("attempts"), Attempts);
                        PreviousDelivery->TryGetNumberField(TEXT("http_code"), HttpCode);
                        Self->DeliveryAttempts = FMath::IsFinite(Attempts) ? static_cast<int32>(FMath::Clamp(Attempts, 0., double(RogueTelemetry::MaxAttempts))) : 0;
                        Self->DeliveryHttpCode = FMath::IsFinite(HttpCode) ? static_cast<int32>(FMath::Clamp(HttpCode, 0., 599.)) : 0;
                    }
                }
                if (!Self->Queue.All().IsEmpty())
                    Self->SetDeliveryState(TEXT("queued"), Self->Queue.All()[0].Id, 0, Self->Queue.All()[0].Attempts);
                else if (Self->DeliveryState == TEXT("loading")) Self->SetDeliveryState(TEXT("ready"));
                if (Self->bPreferenceChanged || Self->bLabelChanged) Self->PersistPreferences(!Self->bSharingEnabled);
                Self->TryDispatchPending();
            }
        });
    });
}

void URogueTelemetrySubsystem::Deinitialize()
{
    bInitialized = false;
    CancelRequest();
    Queue.Reset();
    Storage.Reset(); // Outstanding worker closures keep their own storage alive; no exit wait.
    Super::Deinitialize();
}

TStatId URogueTelemetrySubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(URogueTelemetrySubsystem, STATGROUP_Tickables);
}

UWorld* URogueTelemetrySubsystem::GetTickableGameObjectWorld() const { return GetWorld(); }

bool URogueTelemetrySubsystem::IsGameplayActive() const
{
    if (const auto* World = GetWorld())
        if (const auto* Mode = Cast<ARogueGameMode>(World->GetAuthGameMode()))
            return !Mode->bInSanctuary && Mode->Phase != ERoguePhase::Victory && Mode->Phase != ERoguePhase::Defeat;
    return false;
}

FString URogueTelemetrySubsystem::GetDispatchBlocker() const
{
    if (!bInitialized || !bLoaded) return TEXT("loading");
    if (!bDecisionMade) return TEXT("no_decision");
    if (!bSharingEnabled) return TEXT("disabled");
    if (bAutomatedSession && !bLocalDeliveryAudit) return TEXT("automated_session");
    if (IsGameplayActive()) return TEXT("gameplay_active");
    if (EndpointUrl.IsEmpty()) return TEXT("endpoint_missing");
    if (!RogueTelemetry::IsAllowedEndpoint(EndpointUrl, bAllowLocalhostHttp)) return TEXT("endpoint_invalid");
    if (Request) return TEXT("request_active");
    if (!PreparingRequestId.IsEmpty()) return TEXT("preparing");
    return FString();
}

TSharedPtr<FJsonObject> URogueTelemetrySubsystem::BuildDeliveryDiagnostics() const
{
    const auto Json = MakeShared<FJsonObject>();
    Json->SetNumberField(TEXT("schema_version"), 1);
    Json->SetStringField(TEXT("state"), DeliveryState);
    Json->SetStringField(TEXT("dispatch_blocker"), GetDispatchBlocker());
    Json->SetStringField(TEXT("report_id"), DeliveryReportId);
    Json->SetNumberField(TEXT("attempts"), DeliveryAttempts);
    Json->SetNumberField(TEXT("http_code"), DeliveryHttpCode);
    Json->SetStringField(TEXT("updated_utc"), DeliveryUpdatedUtc);
    Json->SetBoolField(TEXT("preferences_loaded"), bLoaded);
    Json->SetBoolField(TEXT("decision_made"), bDecisionMade);
    Json->SetBoolField(TEXT("sharing_enabled"), bSharingEnabled);
    Json->SetBoolField(TEXT("automated_session"), bAutomatedSession);
    Json->SetBoolField(TEXT("local_delivery_audit"), bLocalDeliveryAudit);
    Json->SetBoolField(TEXT("endpoint_configured"), !EndpointUrl.IsEmpty());
    Json->SetBoolField(TEXT("endpoint_valid"), RogueTelemetry::IsAllowedEndpoint(EndpointUrl, bAllowLocalhostHttp));
    Json->SetNumberField(TEXT("pending_reports"), Queue.All().Num());
    const auto* Pending = Queue.Find(DeliveryReportId);
    Json->SetNumberField(TEXT("next_attempt_utc"), Pending ? Pending->NextAttemptUtc : 0.);
    return Json;
}

void URogueTelemetrySubsystem::PersistDeliveryDiagnostics()
{
    if (!Storage) return;
    const auto Json = BuildDeliveryDiagnostics();
    Json->RemoveField(TEXT("updated_utc"));
    const FString Fingerprint = JsonString(Json.ToSharedRef());
    if (Fingerprint == LastDiagnosticsFingerprint) return; // Tick may inspect gates every frame; disk writes only follow state changes.
    LastDiagnosticsFingerprint = Fingerprint;
    DeliveryUpdatedUtc = FDateTime::UtcNow().ToIso8601();
    Json->SetStringField(TEXT("updated_utc"), DeliveryUpdatedUtc);
    const FString Path = RootDirectory / TEXT("delivery-status.json"), Body = JsonString(Json.ToSharedRef());
    Storage->Enqueue(TEXT("delivery-status"), [Path, Body]() { AtomicWrite(Path, Body); });
}

void URogueTelemetrySubsystem::SetDeliveryState(const FString& State, const FString& ReportId, int32 HttpCode, int32 Attempts)
{
    DeliveryState = State;
    if (!ReportId.IsEmpty()) DeliveryReportId = ReportId;
    DeliveryHttpCode = HttpCode;
    if (Attempts >= 0) DeliveryAttempts = Attempts;
    else if (const auto* Pending = Queue.Find(DeliveryReportId)) DeliveryAttempts = Pending->Attempts;
    if (State == TEXT("saving")) LastStatus = TEXT("Saving completed run report...");
    else if (State == TEXT("queued") || State == TEXT("preparing")) LastStatus = TEXT("Report saved locally; waiting to share.");
    else if (State == TEXT("sending")) LastStatus = TEXT("Sharing completed run report...");
    else if (State == TEXT("accepted") || State == TEXT("duplicate")) LastStatus = TEXT("Completed run report shared successfully.");
    else if (State == TEXT("retry_wait")) LastStatus = TEXT("Report saved locally; sharing will retry automatically.");
    else if (State == TEXT("rejected")) LastStatus = TEXT("Report saved locally; the collector did not accept it.");
    else if (State == TEXT("exhausted")) LastStatus = TEXT("Report saved locally; sharing stopped after repeated failures.");
    else if (State == TEXT("storage_error")) LastStatus = TEXT("Could not save the report for sharing. Check available disk space.");
    else if (State == TEXT("ready") || State == TEXT("disabled")) LastStatus.Reset();
    PersistDeliveryDiagnostics();
}

void URogueTelemetrySubsystem::CancelRequest()
{
    ++RequestSerial;
    ReadyRequestId.Reset();
    PreparingRequestId.Reset();
    if (Request)
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->CancelRequest();
        Request.Reset();
    }
}

void URogueTelemetrySubsystem::SetSharingEnabled(bool bEnabled)
{
    if (bDecisionMade && (bLoaded || bPreferenceChanged) && bSharingEnabled == bEnabled) return;
    bPreferenceChanged = true;
    bDecisionMade = true;
    bSharingEnabled = bEnabled;
    ++ConsentGeneration;
    if (Storage) Storage->ConsentEpoch.Store(ConsentGeneration);
    EligibleRunId.Invalidate();
    CancelRequest();
    if (!bEnabled) Queue.Reset();
    LastStatus.Reset();
    PersistPreferences(!bEnabled);
    SetDeliveryState(bEnabled ? TEXT("ready") : TEXT("disabled"));
}

void URogueTelemetrySubsystem::SetTesterLabel(const FString& Label)
{
    TesterLabel.Reset();
    for (TCHAR Character : Label)
    {
        if (TesterLabel.Len() >= 64) break;
        if (FChar::IsAlnum(Character) || Character == ' ' || Character == '_' || Character == '-') TesterLabel.AppendChar(Character);
    }
    TesterLabel.TrimStartAndEndInline();
    bLabelChanged = true;
    PersistPreferences(false);
}

void URogueTelemetrySubsystem::PersistPreferences(bool bPurgePending)
{
    if (!Storage) return;
    const auto State = Storage;
    const FString Directory = RootDirectory;
    const auto Json = SharingPreferencesJson(bSharingEnabled, bDecisionMade, TesterLabel);
    {
        FScopeLock Lock(&State->Mutex);
        State->PreferencesJson = JsonString(Json);
        State->bPurgeRequested |= bPurgePending;
    }
    const TWeakObjectPtr<URogueTelemetrySubsystem> WeakThis(this);
    State->Enqueue(TEXT("preferences"), [State, Directory, WeakThis]()
    {
        FString Text;
        bool bPurge;
        {
            FScopeLock Lock(&State->Mutex);
            Text = State->PreferencesJson;
            bPurge = State->bPurgeRequested;
            State->bPurgeRequested = false;
        }
        const bool bSaved = AtomicWrite(Directory / TEXT("preferences.json"), Text);
        if (bPurge) PurgePending(Directory);
        // A full disk must not leave an old enabled preference active after opt-out.
        // Missing preferences default to disabled on the next launch.
        if (!bSaved && bPurge) IFileManager::Get().Delete(*(Directory / TEXT("preferences.json")), false, true);
        if (!bSaved) AsyncTask(ENamedThreads::GameThread, [WeakThis]()
        {
            if (auto* Self = WeakThis.Get(); Self && Self->bInitialized) Self->LastStatus = TEXT("Could not save the sharing preference. Check available disk space.");
        });
    });
}

void URogueTelemetrySubsystem::BeginRun(const FGuid& RunId)
{
    CancelRequest();
    EligibleRunId = bLoaded && bDecisionMade && bSharingEnabled ? RunId : FGuid();
}

void URogueTelemetrySubsystem::SubmitFinishedRun(const TSharedPtr<FJsonObject>& Report, const FString& RunKind)
{
    if (!bLoaded || !bDecisionMade || !bSharingEnabled || (bAutomatedSession && !bLocalDeliveryAudit) || !Report || !EligibleRunId.IsValid()) return;
    const TSharedPtr<FJsonObject>* Run = nullptr;
    FString Id, Outcome;
    if (!Report->TryGetObjectField(TEXT("run"), Run) || !(*Run)->TryGetStringField(TEXT("run_id"), Id)
        || Id != EligibleRunId.ToString(EGuidFormats::DigitsWithHyphensLower)
        || !(*Run)->TryGetStringField(TEXT("outcome"), Outcome)
        || (Outcome != TEXT("death") && Outcome != TEXT("victory") && Outcome != TEXT("defeat") && Outcome != TEXT("retreated"))) return;
    EligibleRunId.Invalidate(); // End callbacks are idempotent, even after the queue entry has been uploaded.
    if (InstallationId.IsEmpty()) { LastStatus = TEXT("Report sharing could not save its installation identifier."); return; }

    const auto Packet = MakeShared<FJsonObject>();
    Packet->Values = Report->Values;
    Packet->SetNumberField(TEXT("schema_version"), 1);
    Packet->SetStringField(TEXT("report_id"), Id);
    Packet->SetStringField(TEXT("build_version"), BuildVersion);
    if (SourceCommit.IsEmpty()) Packet->SetField(TEXT("source_commit"), MakeShared<FJsonValueNull>());
    else Packet->SetStringField(TEXT("source_commit"), SourceCommit.Left(64));
    FString Kind = RunKind;
#if !UE_BUILD_SHIPPING
    if (Kind == TEXT("human")) Kind = TEXT("development");
#endif
    if (Kind != TEXT("human") && Kind != TEXT("development") && Kind != TEXT("simulation")) Kind = TEXT("development");
    if (GIsAutomationTesting || IsRunningCommandlet() || FApp::IsBenchmarking()) Kind = TEXT("simulation");
#if WITH_EDITOR
    else if (GetWorld() && GetWorld()->WorldType == EWorldType::PIE) Kind = TEXT("development");
#endif
    if (bLocalDeliveryAudit) Kind = TEXT("simulation");
    Packet->SetStringField(TEXT("run_kind"), Kind);
    const auto Consent = MakeShared<FJsonObject>();
    Consent->SetBoolField(TEXT("enabled"), true);
    Consent->SetNumberField(TEXT("version"), 1);
    Packet->SetObjectField(TEXT("consent"), Consent);
    const auto Machine = MakeShared<FJsonObject>();
    Machine->SetStringField(TEXT("installation_id"), InstallationId);
    if (bLocalDeliveryAudit)
    {
        Machine->SetStringField(TEXT("os"), TEXT("Local delivery audit"));
        Machine->SetStringField(TEXT("cpu"), TEXT("Synthetic test CPU"));
        Machine->SetStringField(TEXT("gpu"), TEXT("Synthetic test GPU"));
        Machine->SetNumberField(TEXT("ram_mb"), 1024);
    }
    else
    {
        FString OS, OSVersion;
        FPlatformMisc::GetOSVersions(OS, OSVersion);
        Machine->SetStringField(TEXT("os"), (OS + TEXT(" ") + OSVersion).TrimStartAndEnd().Left(256));
        Machine->SetStringField(TEXT("cpu"), FPlatformMisc::GetCPUBrand().Left(256));
        Machine->SetStringField(TEXT("gpu"), FPlatformMisc::GetPrimaryGPUBrand().Left(256));
        Machine->SetNumberField(TEXT("ram_mb"), static_cast<double>(FPlatformMemory::GetConstants().TotalPhysical / (1024 * 1024)));
    }
    if (!TesterLabel.IsEmpty()) Machine->SetStringField(TEXT("tester_label"), TesterLabel);
    Packet->SetObjectField(TEXT("machine"), Machine);
    RogueTelemetry::FPendingReport Pending;
    Pending.Id = Id;
    Pending.Body = JsonString(Packet);
    if (!Queue.Add(Pending))
    {
        // Capacity never discards the player's export; it only limits automatic delivery.
        const FString Path = RootDirectory / TEXT("Reports") / (Id + TEXT(".json"));
        const bool bTooLarge = Pending.Bytes() > RogueTelemetry::MaxReportBytes;
        const TWeakObjectPtr<URogueTelemetrySubsystem> WeakThis(this);
        const uint32 Generation = ConsentGeneration;
        const bool bQueued = Storage->Enqueue(TEXT("export-") + Id, [Path, Id, Body = MoveTemp(Pending.Body), WeakThis, Generation, bTooLarge]()
        {
            const bool bSaved = AtomicWrite(Path, Body);
            AsyncTask(ENamedThreads::GameThread, [WeakThis, Id, Generation, bTooLarge, bSaved]()
            {
                if (auto* Self = WeakThis.Get(); Self && Self->bInitialized && Self->ConsentGeneration == Generation)
                {
                    Self->SetDeliveryState(bSaved ? TEXT("local_only") : TEXT("storage_error"), Id, 0, 0);
                    Self->LastStatus = !bSaved ? TEXT("Could not save the report. Check available disk space.")
                        : bTooLarge ? TEXT("Report saved locally; it is too large to share automatically.")
                        : TEXT("Report saved locally; the sharing queue is full.");
                }
            });
        });
        SetDeliveryState(bQueued ? TEXT("saving") : TEXT("storage_error"), Id, 0, 0);
        LastStatus = bQueued ? TEXT("Saving completed run report locally...") : TEXT("Report storage is busy. This report was not saved.");
        return;
    }
    SetDeliveryState(TEXT("saving"), Id, 0, 0);
    PersistReport(Pending, true, false);
}

void URogueTelemetrySubsystem::PersistReport(const RogueTelemetry::FPendingReport& Report, bool bExport, bool bPrepareRequest)
{
    if (!Storage) return;
    const uint32 Generation = ConsentGeneration;
    const auto State = Storage;
    const FString Directory = RootDirectory, Id = Report.Id;
    const TWeakObjectPtr<URogueTelemetrySubsystem> WeakThis(this);
    const bool bQueued = Storage->Enqueue(TEXT("report-") + Id, [State, Directory, Report, bExport, bPrepareRequest, Generation, WeakThis]()
    {
        const bool bExported = !bExport || AtomicWrite(Directory / TEXT("Reports") / (Report.Id + TEXT(".json")), Report.Body);
        // Opt-out invalidates queued writes too, even when a coalesced preferences job runs first.
        const bool bSaved = bExported && State->ConsentEpoch.Load() == Generation
            && AtomicWrite(PendingPath(Directory, Report.Id), PendingJson(Report));
        AsyncTask(ENamedThreads::GameThread, [WeakThis, Id = Report.Id, bSaved, bPrepareRequest, Generation]()
        {
            if (auto* Self = WeakThis.Get(); Self && Self->bInitialized && Generation == Self->ConsentGeneration)
            {
                const bool bContinuePreparedRequest = bPrepareRequest && Self->PreparingRequestId == Id;
                if (bContinuePreparedRequest) Self->PreparingRequestId.Reset();
                if (!bSaved)
                {
                    Self->Queue.Remove(Id);
                    Self->SetDeliveryState(TEXT("storage_error"), Id);
                }
                else if (auto* Pending = Self->Queue.Find(Id))
                {
                    Pending->bSaved = true;
                    if (bContinuePreparedRequest) Self->ReadyRequestId = Id;
                    const bool bRetryWaiting = Pending->NextAttemptUtc > FDateTime::UtcNow().ToUnixTimestamp() && !bContinuePreparedRequest;
                    Self->SetDeliveryState(bRetryWaiting ? TEXT("retry_wait") : TEXT("queued"), Id,
                        bRetryWaiting && Self->DeliveryReportId == Id ? Self->DeliveryHttpCode : 0);
                    // The durable save is the dispatch boundary; no extra gameplay frame or polling delay is required.
                    Self->TryDispatchPending();
                }
            }
        });
    });
    if (!bQueued)
    {
        if (PreparingRequestId == Id) PreparingRequestId.Reset();
        Queue.Remove(Id);
        SetDeliveryState(TEXT("storage_error"), Id);
    }
}

void URogueTelemetrySubsystem::RemovePending(const FString& Id)
{
    Queue.Remove(Id);
    if (!Storage) return;
    const FString Path = PendingPath(RootDirectory, Id);
    Storage->Enqueue(TEXT("report-") + Id, [Path]() { IFileManager::Get().Delete(*Path, false, true); });
}

void URogueTelemetrySubsystem::Tick(float DeltaTime)
{
    TryDispatchPending();
}

void URogueTelemetrySubsystem::TryDispatchPending()
{
    if (!GetDispatchBlocker().IsEmpty()) { PersistDeliveryDiagnostics(); return; }
    if (!ReadyRequestId.IsEmpty())
    {
        const FString Id = MoveTemp(ReadyRequestId);
        ReadyRequestId.Reset();
        StartRequest(Id);
        return;
    }
    const double Now = static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp());
    for (const auto& Candidate : Queue.All())
    {
        if (!Candidate.bSaved || Candidate.NextAttemptUtc > Now) continue;
        if (Candidate.Attempts >= RogueTelemetry::MaxAttempts)
        {
            const FString Id = Candidate.Id; const int32 Attempts = Candidate.Attempts;
            RemovePending(Id);
            SetDeliveryState(TEXT("exhausted"), Id, 0, Attempts);
            return;
        }
        auto* Pending = Queue.Find(Candidate.Id);
        ++Pending->Attempts;
        Pending->NextAttemptUtc = Now + RogueTelemetry::RetrySeconds(Pending->Attempts, FGuid::NewGuid().A);
        Pending->bSaved = false;
        PreparingRequestId = Pending->Id;
        SetDeliveryState(TEXT("preparing"), Pending->Id);
        PersistReport(*Pending, false, true); // Persist the attempt before any request leaves the process.
        return;
    }
    PersistDeliveryDiagnostics();
}

void URogueTelemetrySubsystem::StartRequest(const FString& Id)
{
    const auto* Pending = Queue.Find(Id);
    if (!Pending || !GetDispatchBlocker().IsEmpty()) { PersistDeliveryDiagnostics(); return; }
    Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(EndpointUrl);
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
    Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
    Request->SetContentAsString(Pending->Body);
    Request->SetTimeout(25.f);
    Request->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
    const uint32 Serial = ++RequestSerial;
    const TWeakObjectPtr<URogueTelemetrySubsystem> WeakThis(this);
    Request->OnProcessRequestComplete().BindLambda([WeakThis, Id, Serial](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
    {
        auto* Self = WeakThis.Get();
        if (!Self || !Self->bInitialized || Serial != Self->RequestSerial || !Self->bSharingEnabled) return;
        Self->Request.Reset();
        auto* Pending = Self->Queue.Find(Id);
        if (!Pending) return;
        TSharedPtr<FJsonObject> Reply;
        FString Status, ReportId;
        const int32 Code = Response ? Response->GetResponseCode() : 0;
        if (Response && Response->GetContent().Num() <= 4096)
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Reply);
        const bool bAck = Reply && Reply->TryGetStringField(TEXT("status"), Status)
            && (Status == TEXT("accepted") || Status == TEXT("duplicate"))
            && Reply->TryGetStringField(TEXT("report_id"), ReportId) && ReportId == Id;
        auto Result = RogueTelemetry::ClassifyResponse(bConnected, Code, bAck);
        bool bRetryable = true;
        if (Reply && Status == TEXT("error") && Reply->TryGetBoolField(TEXT("retryable"), bRetryable))
            Result = bRetryable ? RogueTelemetry::EResponse::Retry : RogueTelemetry::EResponse::Rejected;
        if (Result == RogueTelemetry::EResponse::Acknowledged)
        {
            const int32 Attempts = Pending->Attempts;
            Self->RemovePending(Id);
            Self->SetDeliveryState(Status, Id, Code, Attempts);
            Self->TryDispatchPending();
        }
        else if (Result == RogueTelemetry::EResponse::Rejected || Pending->Attempts >= RogueTelemetry::MaxAttempts)
        {
            const int32 Attempts = Pending->Attempts;
            Self->RemovePending(Id);
            Self->SetDeliveryState(Result == RogueTelemetry::EResponse::Rejected ? TEXT("rejected") : TEXT("exhausted"), Id, Code, Attempts);
            Self->TryDispatchPending();
        }
        else
        {
            const double Now = static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp());
            Pending->NextAttemptUtc = Now + RogueTelemetry::RetrySeconds(Pending->Attempts, FGuid::NewGuid().A);
            double RetryAfter = Response ? FCString::Atod(*Response->GetHeader(TEXT("Retry-After"))) : 0.;
            if (Reply) { double JsonRetry; if (Reply->TryGetNumberField(TEXT("retry_after_seconds"), JsonRetry)) RetryAfter = FMath::Max(RetryAfter, JsonRetry); }
            if (FMath::IsFinite(RetryAfter) && RetryAfter > 0.)
                Pending->NextAttemptUtc = FMath::Max(Pending->NextAttemptUtc,
                    Now + FMath::Min(RetryAfter, 3600.));
            Pending->bSaved = false;
            Self->SetDeliveryState(TEXT("retry_wait"), Id, Code);
            Self->PersistReport(*Pending, false, false);
        }
    });
    SetDeliveryState(TEXT("sending"), Id);
    if (!Request->ProcessRequest())
    {
        // Engines may dispatch the completion callback immediately on failure.
        if (Request && RequestSerial == Serial)
        {
            Request->OnProcessRequestComplete().Unbind(); Request.Reset();
            SetDeliveryState(TEXT("retry_wait"), Id);
        }
    }
}

FString URogueTelemetrySubsystem::GetStatusText() const
{
    if (!bLoaded) return TEXT("Loading report sharing preferences...");
    if (!bDecisionMade) return TEXT("Choose whether to share completed run reports.");
    if (!bSharingEnabled) return LastStatus.IsEmpty() ? TEXT("Sharing is off. Pending uploads are removed; local reports remain.") : LastStatus;
    if (bAutomatedSession && !bLocalDeliveryAudit) return TEXT("Sharing preferences are isolated for this automated session. No reports are sent.");
    if (EndpointUrl.IsEmpty()) return TEXT("Sharing is on, but the collector is not configured. Reports stay local.");
    if (!RogueTelemetry::IsAllowedEndpoint(EndpointUrl, bAllowLocalhostHttp)) return TEXT("Sharing is on, but the collector address is invalid. Reports stay local.");
    if (IsGameplayActive()) return EligibleRunId.IsValid()
        ? TEXT("Sharing is on. This run will be shared when it ends.")
        : TEXT("Sharing is on for your next run.");
    if (!LastStatus.IsEmpty()) return LastStatus;
    if (!Queue.All().IsEmpty()) return FString::Printf(TEXT("%d completed run reports waiting to share."), Queue.All().Num());
    if (DeliveryState == TEXT("accepted") || DeliveryState == TEXT("duplicate")) return TEXT("Completed run report shared successfully.");
    if (DeliveryState == TEXT("rejected")) return TEXT("Report saved locally; the collector did not accept it.");
    if (DeliveryState == TEXT("exhausted")) return TEXT("Report saved locally; sharing stopped after repeated failures.");
    return TEXT("Sharing is on. Reports are sent as soon as each run ends.");
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryStartupConsentTest, "ProjectRogue.Telemetry.StartupConsentPersistence", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueTelemetryStartupConsentTest::RunTest(const FString& Parameters)
{
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation")
        / (TEXT("TelemetryConsent-") + FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Path = Directory / TEXT("preferences.json");
    const auto Read = [&]() { return DecodeSharingPreferences(ReadJson(Path, 4096)); };
    const auto RoundTrip = [&](const TSharedRef<FJsonObject>& Json)
    {
        TestTrue(TEXT("Production atomic preference write succeeds"), AtomicWrite(Path, JsonString(Json)));
        return Read();
    };

    auto Result = Read();
    TestFalse(TEXT("Missing preferences have no saved decision"), Result.bDecisionMade);
    TestFalse(TEXT("No saved preferences never imply consent"), Result.bEnabled);

    auto* Instance = NewObject<UGameInstance>();
    auto* Subsystem = NewObject<URogueTelemetrySubsystem>(Instance);
    TestFalse(TEXT("Preference loading is explicit"), Subsystem->AreSharingPreferencesLoaded());
    TestTrue(TEXT("A fresh normal session gates startup while loading"), Subsystem->IsStartupConsentPending());
    TestFalse(TEXT("A fresh session has no implied decline"), Subsystem->HasSharingDecision());
    Subsystem->SetSharingEnabled(false);
    TestTrue(TEXT("Choosing decline records a decision even when sharing defaults off"), Subsystem->HasSharingDecision());
    TestFalse(TEXT("Declining keeps sharing off"), Subsystem->IsSharingEnabled());
    TestTrue(TEXT("Choosing early cannot bypass asynchronous loading"), Subsystem->IsStartupConsentPending());
    Result = RoundTrip(SharingPreferencesJson(Subsystem->IsSharingEnabled(), Subsystem->HasSharingDecision(), FString()));
    TestTrue(TEXT("Explicit decline survives disk reload as a decision"), Result.bDecisionMade);
    TestFalse(TEXT("Explicit decline survives disk reload with sharing off"), Result.bEnabled);

    Result = RoundTrip(SharingPreferencesJson(true, true, TEXT("Test installation")));
    TestTrue(TEXT("Explicit acceptance survives disk reload"), Result.bDecisionMade && Result.bEnabled);
    TestEqual(TEXT("Optional label remains separate from the decision"), Result.TesterLabel, FString(TEXT("Test installation")));

    const auto Legacy = MakeShared<FJsonObject>();
    Legacy->SetNumberField(TEXT("consent_version"), 1);
    Legacy->SetBoolField(TEXT("enabled"), false);
    Result = RoundTrip(Legacy);
    TestTrue(TEXT("Legacy version-1 decline remains an explicit decision"), Result.bDecisionMade && !Result.bEnabled);
    Legacy->SetBoolField(TEXT("enabled"), true);
    Result = RoundTrip(Legacy);
    TestTrue(TEXT("Legacy version-1 acceptance is preserved"), Result.bDecisionMade && Result.bEnabled);

    const auto Undecided = SharingPreferencesJson(true, false, FString());
    Undecided->SetBoolField(TEXT("enabled"), true);
    Result = RoundTrip(Undecided);
    TestTrue(TEXT("An explicit undecided marker cannot enable transmission"), !Result.bDecisionMade && !Result.bEnabled);
    Undecided->SetStringField(TEXT("decision_made"), TEXT("true"));
    Result = RoundTrip(Undecided);
    TestTrue(TEXT("A malformed decision marker requires a fresh choice"), !Result.bDecisionMade && !Result.bEnabled);
    Legacy->SetStringField(TEXT("enabled"), TEXT("true"));
    Result = RoundTrip(Legacy);
    TestTrue(TEXT("A malformed legacy enabled value cannot imply consent"), !Result.bDecisionMade && !Result.bEnabled);
    Legacy->SetBoolField(TEXT("enabled"), true);
    Legacy->SetNumberField(TEXT("consent_version"), 2);
    Result = RoundTrip(Legacy);
    TestTrue(TEXT("Unknown consent versions require a fresh choice"), !Result.bDecisionMade && !Result.bEnabled);
    TestTrue(TEXT("Corrupt preference fixture written"), AtomicWrite(Path, TEXT("{broken JSON")));
    Result = Read();
    TestTrue(TEXT("Corrupt preference files safely require a fresh choice"), !Result.bDecisionMade && !Result.bEnabled);

    IFileManager::Get().Delete(*Path, false, true);
    IFileManager::Get().Delete(*(Path + TEXT(".tmp")), false, true);
    IFileManager::Get().DeleteDirectory(*Directory, false, false);
    return true;
}
#endif
