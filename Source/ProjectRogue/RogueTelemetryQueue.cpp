#include "RogueTelemetryQueue.h"

bool RogueTelemetry::IsReportId(const FString& Id)
{
    FGuid Parsed;
    return FGuid::ParseExact(Id, EGuidFormats::DigitsWithHyphens, Parsed) && Parsed.IsValid()
        && Id == Parsed.ToString(EGuidFormats::DigitsWithHyphensLower);
}

bool RogueTelemetry::IsAllowedEndpoint(const FString& Url, bool bAllowLocalhostHttp)
{
    if (Url.Contains(TEXT("@")) || Url.Contains(TEXT("#")) || Url.Contains(TEXT("?"))
        || Url.Contains(TEXT("\\")) || Url.Contains(TEXT(" ")) || Url.Contains(TEXT("\r")) || Url.Contains(TEXT("\n"))) return false;
    const FString Lower = Url.ToLower();
    const bool bHttps = Lower.StartsWith(TEXT("https://"));
    const bool bHttp = Lower.StartsWith(TEXT("http://"));
    if (!bHttps && !bHttp) return false;
    FString Authority = Lower.Mid(bHttps ? 8 : 7);
    int32 Slash;
    if (Authority.FindChar('/', Slash)) Authority.LeftInline(Slash);
    if (Authority.IsEmpty()) return false;
    if (bHttps) return true;
#if UE_BUILD_SHIPPING
    return false;
#else
    if (!bAllowLocalhostHttp) return false;
    return Authority == TEXT("localhost") || Authority.StartsWith(TEXT("localhost:"))
        || Authority == TEXT("127.0.0.1") || Authority.StartsWith(TEXT("127.0.0.1:"))
        || Authority == TEXT("[::1]") || Authority.StartsWith(TEXT("[::1]:"));
#endif
}

double RogueTelemetry::RetrySeconds(int32 Attempt, uint32 Jitter)
{
    const double Base = FMath::Min(3600., 10. * FMath::Pow(2., FMath::Clamp(Attempt - 1, 0, 12)));
    return FMath::Min(3600., Base * (.8 + .4 * (static_cast<double>(Jitter) / MAX_uint32)));
}

RogueTelemetry::EResponse RogueTelemetry::ClassifyResponse(bool bConnected, int32 Code, bool bValidAcknowledgement)
{
    if (!bConnected) return EResponse::Retry;
    if ((Code == 200 || Code == 201) && bValidAcknowledgement) return EResponse::Acknowledged;
    if (Code == 408 || Code == 425 || Code == 429 || Code >= 500 || (Code >= 200 && Code < 300)) return EResponse::Retry;
    return EResponse::Rejected;
}

int64 RogueTelemetry::FQueue::Bytes() const
{
    int64 Result = 0;
    for (const auto& Report : Reports) Result += Report.Bytes();
    return Result;
}

bool RogueTelemetry::FQueue::Add(FPendingReport Report)
{
    const int64 Size = Report.Bytes();
    if (!IsReportId(Report.Id) || Find(Report.Id) || Size <= 0 || Size > MaxReportBytes
        || Reports.Num() >= MaxReports || Bytes() + Size > MaxQueueBytes) return false;
    Reports.Add(MoveTemp(Report));
    return true;
}

RogueTelemetry::FPendingReport* RogueTelemetry::FQueue::Find(const FString& Id)
{
    return Reports.FindByPredicate([&](const FPendingReport& Report) { return Report.Id == Id; });
}

const RogueTelemetry::FPendingReport* RogueTelemetry::FQueue::Find(const FString& Id) const
{
    return Reports.FindByPredicate([&](const FPendingReport& Report) { return Report.Id == Id; });
}

void RogueTelemetry::FQueue::Remove(const FString& Id)
{
    Reports.RemoveAll([&](const FPendingReport& Report) { return Report.Id == Id; });
}
