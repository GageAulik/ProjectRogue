#include "RogueTelemetryDeliveryAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueTelemetrySubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace RogueDeliveryAudit
{
    TSharedPtr<FJsonObject> Read(const FString& Path)
    {
        const int64 Size=IFileManager::Get().FileSize(*Path);
        if(Size<=0||Size>4*1024*1024)return nullptr;
        FString Text;TSharedPtr<FJsonObject> Value;
        return FFileHelper::LoadFileToString(Text,*Path)&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Value)?Value:nullptr;
    }
    bool Write(const FString& Path,const TSharedRef<FJsonObject>& Value)
    {
        FString Text;FJsonSerializer::Serialize(Value,TJsonWriterFactory<>::Create(&Text));
        return FFileHelper::SaveStringToFile(Text,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    FString String(const TSharedPtr<FJsonObject>& Value,const TCHAR* Key)
    {FString Result;if(Value)Value->TryGetStringField(Key,Result);return Result;}
    double Number(const TSharedPtr<FJsonObject>& Value,const TCHAR* Key)
    {double Result=0;if(Value)Value->TryGetNumberField(Key,Result);return Result;}
    bool Bool(const TSharedPtr<FJsonObject>& Value,const TCHAR* Key)
    {bool Result=false;if(Value)Value->TryGetBoolField(Key,Result);return Result;}
}

bool URogueTelemetryDeliveryAudit::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueTelemetryDeliveryAudit"));
#endif
}
bool URogueTelemetryDeliveryAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueTelemetryDeliveryAudit::Check(bool bPassed,const FString& Description)
{
    Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!bPassed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE DELIVERY AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueTelemetryDeliveryAudit::Finish(URogueTelemetrySubsystem* Telemetry)
{
    if(bFinished)return;bFinished=true;
    const auto Report=MakeShared<FJsonObject>();
    Report->SetStringField(TEXT("created_utc"),FDateTime::UtcNow().ToIso8601());Report->SetStringField(TEXT("case"),Case);
    Report->SetNumberField(TEXT("passed"),Checks.Num()-Failures);Report->SetNumberField(TEXT("failures"),Failures);
    Report->SetNumberField(TEXT("seconds"),FPlatformTime::Seconds()-Started);Report->SetArrayField(TEXT("runs"),Results);
    TArray<TSharedPtr<FJsonValue>> Rows;for(const auto& Text:Checks)Rows.Add(MakeShared<FJsonValueString>(Text));Report->SetArrayField(TEXT("checks"),Rows);
    if(Telemetry)Report->SetObjectField(TEXT("delivery"),Telemetry->BuildDeliveryDiagnostics());
    const bool bSaved=!Folder.IsEmpty()&&RogueDeliveryAudit::Write(Folder/TEXT("Report.json"),Report);
    UE_LOG(LogTemp,Display,TEXT("ROGUE DELIVERY AUDIT COMPLETE failures=%d saved=%d"),Failures,bSaved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!bSaved?1:0);
}
TArray<TSharedPtr<FJsonObject>> URogueTelemetryDeliveryAudit::Receipts() const
{
    TArray<TSharedPtr<FJsonObject>> Found;const auto Ledger=RogueDeliveryAudit::Read(LedgerPath);
    const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
    if(Ledger&&Ledger->TryGetArrayField(TEXT("requests"),Rows))
        for(const auto& Row:*Rows)if(Row.IsValid()&&Row->Type==EJson::Object)
        {const auto Receipt=Row->AsObject();if(RogueDeliveryAudit::String(Receipt,TEXT("report_id"))==RunId)Found.Add(Receipt);}
    return Found;
}
bool URogueTelemetryDeliveryAudit::VerifyPayloads(const TArray<TSharedPtr<FJsonObject>>& Requests)
{
    FString Export;const bool bExport=FFileHelper::LoadFileToString(Export,*(StorageDirectory/TEXT("Reports")/(RunId+TEXT(".json"))));
    bool bSame=bExport&&!Requests.IsEmpty(),bIdentity=true;
    for(const auto& Receipt:Requests)
    {
        FString Received;const int32 Attempt=static_cast<int32>(RogueDeliveryAudit::Number(Receipt,TEXT("attempt")));
        const FString Path=FPaths::GetPath(LedgerPath)/TEXT("requests")/(RunId+FString::Printf(TEXT("-%d.json"),Attempt));
        bSame&=Attempt>0&&FFileHelper::LoadFileToString(Received,*Path)&&Received==Export;
        bIdentity&=RogueDeliveryAudit::String(Receipt,TEXT("outcome"))==Outcome&&RogueDeliveryAudit::String(Receipt,TEXT("run_kind"))==TEXT("simulation")
            &&RogueDeliveryAudit::Bool(Receipt,TEXT("synthetic_machine"));
    }
    Check(bSame,TEXT("Actual HTTP bodies equal the immutable local report across every attempt"));
    Check(bIdentity,TEXT("Loopback receiver saw the expected outcome with simulation identity and synthetic hardware"));
    return bSame&&bIdentity;
}
void URogueTelemetryDeliveryAudit::StartRun(ARogueGameMode* G,URogueTelemetrySubsystem* Telemetry)
{
    if(G->Phase!=ERoguePhase::Preparation)G->ReturnToPreparation();
    G->StartRun();
    Check(G->Phase==ERoguePhase::Playing&&G->RunReport,TEXT("Actual GameMode starts a consented synthetic run"));
    if(G->Phase!=ERoguePhase::Playing||!G->RunReport){Finish(Telemetry);return;}
    G->RunTime=12.f;G->RunReport->RecordDamage(TEXT("Weapon.Spear"),15.f);
    const TCHAR* Outcomes[]={TEXT("defeat"),TEXT("victory"),TEXT("retreated")};
    Outcome=Case==TEXT("outcomes")?Outcomes[RunIndex]:TEXT("retreated");
    RunId=G->RunId.ToString(EGuidFormats::DigitsWithHyphensLower);PreviousReceipts=0;bObservedRequest=false;
    FinishedAt=FPlatformTime::Seconds();const FDateTime Utc=FDateTime::UtcNow();FinishUnixMs=Utc.ToUnixTimestamp()*1000.+Utc.GetMillisecond();
    if(Outcome==TEXT("retreated"))
    {
        auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
        Check(HUD!=nullptr,TEXT("Manual EndDescent command has the real HUD route"));
        if(!HUD){Finish(Telemetry);return;}
        G->TogglePause();HUD->NotifyHitBoxClick(TEXT("EndDescent"));
    }
    else{if(Outcome==TEXT("defeat"))G->Hero->Health=0.f;G->EndRun(Outcome==TEXT("victory"));}
    Check(G->RunReport->IsFinished()&&(G->Phase==ERoguePhase::Victory||G->Phase==ERoguePhase::Defeat),TEXT("Actual round finish freezes and submits its report"));
    // Repeat both finish routes while the first asynchronous save is still pending.
    G->EndRun(Outcome==TEXT("victory"));Telemetry->SubmitFinishedRun(G->RunReport->BuildTelemetryJson());
    Stage=2;
}
void URogueTelemetryDeliveryAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    auto* Instance=GetWorld()->GetGameInstance();auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    if(Folder.IsEmpty())
    {
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/TelemetryDelivery"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueTelemetryAuditLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>60){Check(false,TEXT("Delivery audit completes within sixty seconds after world startup"));Finish(Telemetry);return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Telemetry||!G||!G->Hero||!G->Progression||!Telemetry->AreSharingPreferencesLoaded())return;
    const auto Diagnostics=Telemetry->BuildDeliveryDiagnostics();
    if(Stage==0)
    {
        FString UserDirectory;
        const bool bIsolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDirectory)&&!UserDirectory.IsEmpty()
            &&FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(UserDirectory));
        Check(bIsolated&&!G->Progression->IsPersistentProfile(),TEXT("Transport audit is confined to an explicit isolated directory and transient profile"));
        Check(RogueDeliveryAudit::Bool(Diagnostics,TEXT("local_delivery_audit"))&&RogueDeliveryAudit::Bool(Diagnostics,TEXT("endpoint_valid")),TEXT("Dedicated development override permits only the configured loopback receiver"));
        FParse::Value(FCommandLine::Get(),TEXT("RogueTelemetryAuditCase="),Case);
        const bool bCase=Case==TEXT("outcomes")||Case==TEXT("retry")||Case==TEXT("offline")||Case==TEXT("restart");
        Check(bCase,TEXT("Audit case is outcomes, retry, offline or restart"));
        FParse::Value(FCommandLine::Get(),TEXT("RogueTelemetryAuditReceipts="),LedgerPath);LedgerPath=FPaths::ConvertRelativePathToFull(LedgerPath);
        const bool bLedger=RogueDeliveryAudit::Read(LedgerPath).IsValid()
            &&FPaths::IsUnderDirectory(LedgerPath,FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/Validation")));
        Check(bLedger,TEXT("Loopback stub receipt ledger exists inside validation storage"));
        if(!bIsolated||G->Progression->IsPersistentProfile()||!bCase||!bLedger||!RogueDeliveryAudit::Bool(Diagnostics,TEXT("local_delivery_audit"))||!RogueDeliveryAudit::Bool(Diagnostics,TEXT("endpoint_valid"))){Finish(Telemetry);return;}
        StorageDirectory=FPaths::ProjectSavedDir()/TEXT("Telemetry/Development/Automation");
        G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetActorTickEnabled(false);
        if(Case==TEXT("restart"))
        {
            const auto Marker=RogueDeliveryAudit::Read(StorageDirectory/TEXT("delivery-audit-restart.json"));
            RunId=RogueDeliveryAudit::String(Marker,TEXT("report_id"));Outcome=RogueDeliveryAudit::String(Marker,TEXT("outcome"));
            PreviousReceipts=static_cast<int32>(RogueDeliveryAudit::Number(Marker,TEXT("receipts")));
            Check(Telemetry->HasSharingDecision()&&Telemetry->IsSharingEnabled()&&RogueTelemetry::IsReportId(RunId)&&PreviousReceipts>0,TEXT("Restart restores consent and the earlier durable pending report without a new run"));
            if(!Telemetry->IsSharingEnabled()||!RogueTelemetry::IsReportId(RunId)||PreviousReceipts<=0){Finish(Telemetry);return;}
            FinishedAt=Now;Stage=2;return;
        }
        TArray<FString> Existing;IFileManager::Get().FindFiles(Existing,*(StorageDirectory/TEXT("Pending/*.json")),true,false);
        Check(Existing.IsEmpty(),TEXT("New delivery audit starts without existing pending reports"));
        if(!Existing.IsEmpty()){Finish(Telemetry);return;}
        Telemetry->SetSharingEnabled(true);Stage=1;return;
    }
    if(Stage==1){StartRun(G,Telemetry);return;}
    const auto Requests=Receipts();
    if(Stage==2)
    {
        if(Requests.Num()>PreviousReceipts&&!bObservedRequest)
        {
            bObservedRequest=true;FirstRequestMs=Case==TEXT("restart")?(Now-FinishedAt)*1000.:RogueDeliveryAudit::Number(Requests[0],TEXT("received_unix_ms"))-FinishUnixMs;
            if(Case==TEXT("restart"))Check(true,TEXT("Restart makes another actual loopback POST for the saved report"));
            else Check(FirstRequestMs>=0.&&FirstRequestMs<=5000.,TEXT("A real loopback POST occurs within five seconds of round finish"));
        }
        if(!bObservedRequest&&Now-FinishedAt>(Case==TEXT("restart")?40.:5.))
        {Check(false,TEXT("Finished report reaches HTTP instead of remaining at zero attempts"));Finish(Telemetry);return;}
        if(Case==TEXT("offline")&&bObservedRequest&&RogueDeliveryAudit::String(Diagnostics,TEXT("state"))==TEXT("retry_wait"))
        {
            const auto Pending=RogueDeliveryAudit::Read(StorageDirectory/TEXT("Pending")/(RunId+TEXT(".json")));
            const auto Preferences=RogueDeliveryAudit::Read(StorageDirectory/TEXT("preferences.json"));
            const bool bSaved=Pending&&RogueDeliveryAudit::Number(Pending,TEXT("attempts"))>=1&&RogueDeliveryAudit::Bool(Preferences,TEXT("enabled"));
            Check(RogueDeliveryAudit::Number(Requests.Last(),TEXT("http_code"))==503,TEXT("Offline scenario received a real retryable HTTP 503"));
            Check(bSaved,TEXT("Retryable HTTP failure retains the attempted report and enabled consent on disk"));VerifyPayloads(Requests);
            const auto Marker=MakeShared<FJsonObject>();Marker->SetStringField(TEXT("report_id"),RunId);Marker->SetStringField(TEXT("outcome"),Outcome);Marker->SetNumberField(TEXT("receipts"),Requests.Num());
            Check(bSaved&&RogueDeliveryAudit::Write(StorageDirectory/TEXT("delivery-audit-restart.json"),Marker),TEXT("Restart marker identifies only this isolated audit report"));Finish(Telemetry);return;
        }
        const FString State=RogueDeliveryAudit::String(Diagnostics,TEXT("state"));
        if(bObservedRequest&&(State==TEXT("accepted")||State==TEXT("duplicate"))&&RogueDeliveryAudit::String(Diagnostics,TEXT("report_id"))==RunId)
        {AcknowledgedAt=Now;Stage=3;return;}
        if(Now-FinishedAt>45){Check(false,TEXT("Expected ACK or retryable failure arrives within the audit bound"));Finish(Telemetry);}return;
    }
    if(Stage==3&&Now-AcknowledgedAt>.5)
    {
        const int32 Expected=Case==TEXT("retry")?2:PreviousReceipts+1;
        Check(Requests.Num()==Expected,TEXT("Only expected attempts arrive; duplicate finish callbacks add no HTTP request"));
        if(Case==TEXT("retry")&&Requests.Num()>=2)Check(RogueDeliveryAudit::Number(Requests[0],TEXT("http_code"))==503,TEXT("Retry scenario exercised a real receiver 503 before success"));
        VerifyPayloads(Requests);
        Check(RogueDeliveryAudit::Number(Diagnostics,TEXT("attempts"))>=Expected&&RogueDeliveryAudit::Number(Diagnostics,TEXT("http_code"))>=200&&RogueDeliveryAudit::Number(Diagnostics,TEXT("http_code"))<=201,TEXT("Subsystem diagnostics retain actual attempts and acknowledged HTTP status"));
        Check(RogueDeliveryAudit::Number(Diagnostics,TEXT("pending_reports"))==0&&!IFileManager::Get().FileExists(*(StorageDirectory/TEXT("Pending")/(RunId+TEXT(".json")))),TEXT("Matching ACK removes the durable pending copy"));
        const auto Result=MakeShared<FJsonObject>();Result->SetStringField(TEXT("report_id"),RunId);Result->SetStringField(TEXT("outcome"),Outcome);Result->SetNumberField(TEXT("http_attempts"),Requests.Num());
        if(Case==TEXT("restart"))Result->SetField(TEXT("first_request_ms"),MakeShared<FJsonValueNull>());else Result->SetNumberField(TEXT("first_request_ms"),FirstRequestMs);
        Results.Add(MakeShared<FJsonValueObject>(Result));
        if(Case==TEXT("outcomes")&&++RunIndex<3){Stage=1;return;}Finish(Telemetry);
    }
}
