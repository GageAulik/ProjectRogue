#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueTelemetryDeliveryAudit.generated.h"

class FJsonObject;
class FJsonValue;
class ARogueGameMode;
class URogueTelemetrySubsystem;

/** Explicit development-only transport exercise. Never created in normal play. */
UCLASS()
class PROJECTROGUE_API URogueTelemetryDeliveryAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueTelemetryDeliveryAudit,STATGROUP_Tickables); }
private:
    bool bFinished=false,bObservedRequest=false;
    int32 Stage=0,Failures=0,RunIndex=0,PreviousReceipts=0;
    double Started=0,FinishedAt=0,FinishUnixMs=0,AcknowledgedAt=0,FirstRequestMs=0;
    FString Case,Folder,StorageDirectory,LedgerPath,RunId,Outcome;
    TArray<FString> Checks;
    TArray<TSharedPtr<FJsonValue>> Results;
    void Check(bool bPassed,const FString& Description);
    void Finish(URogueTelemetrySubsystem* Telemetry);
    void StartRun(ARogueGameMode* Game,URogueTelemetrySubsystem* Telemetry);
    TArray<TSharedPtr<FJsonObject>> Receipts() const;
    bool VerifyPayloads(const TArray<TSharedPtr<FJsonObject>>& Requests);
};
