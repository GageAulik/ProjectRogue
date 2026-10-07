#pragma once

#include "CoreMinimal.h"

/** Delivery policy is independent of gameplay clocks and random streams. */
namespace RogueTelemetry
{
    constexpr int32 MaxReports = 32;
    constexpr int64 MaxQueueBytes = 32ll * 1024 * 1024;
    constexpr int64 MaxReportBytes = 4ll * 1024 * 1024;
    constexpr int32 MaxAttempts = 8;

    struct FPendingReport
    {
        FString Id;
        FString Body;
        int32 Attempts = 0;
        double NextAttemptUtc = 0.;
        bool bSaved = false;
        int64 Bytes() const { return FTCHARToUTF8(*Body).Length(); }
    };

    enum class EResponse { Acknowledged, Retry, Rejected };

    PROJECTROGUE_API bool IsReportId(const FString& Id);
    PROJECTROGUE_API bool IsAllowedEndpoint(const FString& Url, bool bAllowLocalhostHttp);
    PROJECTROGUE_API double RetrySeconds(int32 Attempt, uint32 Jitter);
    PROJECTROGUE_API EResponse ClassifyResponse(bool bConnected, int32 Code, bool bValidAcknowledgement);

    class PROJECTROGUE_API FQueue
    {
    public:
        // A full queue keeps its existing reports; a new report still has a local export.
        bool Add(FPendingReport Report);
        FPendingReport* Find(const FString& Id);
        const FPendingReport* Find(const FString& Id) const;
        void Remove(const FString& Id);
        void Reset() { Reports.Reset(); }
        int64 Bytes() const;
        const TArray<FPendingReport>& All() const { return Reports; }
    private:
        TArray<FPendingReport> Reports;
    };
}
