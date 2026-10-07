#if WITH_DEV_AUTOMATION_TESTS
#include "RogueTelemetryQueue.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryConfigTest, "ProjectRogue.Telemetry.CollectorConfiguration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueTelemetryConfigTest::RunTest(const FString& Parameters)
{
    FString Path = FPaths::ProjectConfigDir() / TEXT("DefaultGame.ini");
    FParse::Value(FCommandLine::Get(), TEXT("RogueTelemetryPackagedConfig="), Path);
    FString Contents, Endpoint;
    if (!TestTrue(TEXT("Actual project or extracted package configuration is readable"), FFileHelper::LoadFileToString(Contents, *Path))) return false;
    FConfigFile Parsed;
    Parsed.ProcessInputFileContents(Contents, Path);
    TestTrue(TEXT("Unreal reads the collector configuration"), Parsed.GetString(TEXT("RogueTelemetry"), TEXT("EndpointUrl"), Endpoint));
    TestEqual(TEXT("Unreal preserves the complete collector URL"), Endpoint,
        FString(TEXT("https://rbvheftzuwvfojtgrzyv.supabase.co/functions/v1/collect-run")));
    TestTrue(TEXT("Parsed Shipping collector passes the upload policy"), RogueTelemetry::IsAllowedEndpoint(Endpoint, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryQueueTest, "ProjectRogue.Telemetry.QueueBoundsAndDeduplication", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueTelemetryQueueTest::RunTest(const FString& Parameters)
{
    using namespace RogueTelemetry;
    FQueue Queue;
    FPendingReport Report;
    Report.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    Report.Body = TEXT("{}");
    TestTrue(TEXT("A new completed report enters the queue"), Queue.Add(Report));
    TestFalse(TEXT("A duplicate ID does not overwrite the original"), Queue.Add(Report));
    TestEqual(TEXT("Duplicate keeps one report"), Queue.All().Num(), 1);
    for (int32 Index = 1; Index < MaxReports; ++Index)
    {
        Report.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
        TestTrue(TEXT("Queue accepts reports within count limit"), Queue.Add(Report));
    }
    Report.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    TestFalse(TEXT("Count cap cannot evict unacknowledged reports"), Queue.Add(Report));
    Queue.Reset();
    Report.Body = FString::ChrN(static_cast<int32>(MaxReportBytes), 'a');
    for (int32 Index = 0; Index < MaxQueueBytes / MaxReportBytes; ++Index)
    {
        Report.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
        TestTrue(TEXT("Queue accepts reports up to byte cap"), Queue.Add(Report));
    }
    TestEqual(TEXT("Byte cap is exact UTF-8 bytes"), Queue.Bytes(), MaxQueueBytes);
    Report.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    TestFalse(TEXT("Byte cap applies before count cap"), Queue.Add(Report));
    Queue.Reset();
    Report.Body += TEXT("x");
    TestFalse(TEXT("Individual oversize report is not queued"), Queue.Add(Report));
    Report.Body = TEXT("{}"); Report.Id = TEXT("../not-a-report");
    TestFalse(TEXT("Unsafe file identities cannot enter the queue"), Queue.Add(Report));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryRetryTest, "ProjectRogue.Telemetry.RetryAndAcknowledgementPolicy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueTelemetryRetryTest::RunTest(const FString& Parameters)
{
    using namespace RogueTelemetry;
    TestTrue(TEXT("Network failures retry"), ClassifyResponse(false, 0, false) == EResponse::Retry);
    TestTrue(TEXT("Rate limiting retries"), ClassifyResponse(true, 429, false) == EResponse::Retry);
    TestTrue(TEXT("Server failure retries"), ClassifyResponse(true, 503, false) == EResponse::Retry);
    TestTrue(TEXT("Invalid payload is permanent"), ClassifyResponse(true, 422, false) == EResponse::Rejected);
    TestTrue(TEXT("Conflicting content cannot overwrite a report"), ClassifyResponse(true, 409, false) == EResponse::Rejected);
    TestTrue(TEXT("200 without validated JSON is never acknowledged"), ClassifyResponse(true, 200, false) == EResponse::Retry);
    TestTrue(TEXT("Durable accepted acknowledgement succeeds"), ClassifyResponse(true, 201, true) == EResponse::Acknowledged);
    TestTrue(TEXT("Durable duplicate acknowledgement succeeds"), ClassifyResponse(true, 200, true) == EResponse::Acknowledged);
    TestTrue(TEXT("An asynchronous 202 is not durable acknowledgement"), ClassifyResponse(true, 202, true) == EResponse::Retry);
    TestEqual(TEXT("First attempt minimum jitter"), RetrySeconds(1, 0), 8.);
    TestEqual(TEXT("First attempt maximum jitter"), RetrySeconds(1, MAX_uint32), 12.);
    TestTrue(TEXT("Retry delay increases"), RetrySeconds(2, 0) > RetrySeconds(1, MAX_uint32));
    TestTrue(TEXT("Retry delay is bounded"), RetrySeconds(100, MAX_uint32) <= 3600.);
    TestTrue(TEXT("Retry jitter has no gameplay random dependency"), RetrySeconds(5, 12345) == RetrySeconds(5, 12345));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryEndpointTest, "ProjectRogue.Telemetry.EndpointPrivacyPolicy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueTelemetryEndpointTest::RunTest(const FString& Parameters)
{
    using namespace RogueTelemetry;
    TestTrue(TEXT("HTTPS collector is allowed"), IsAllowedEndpoint(TEXT("https://collector.example.test/functions/v1/collect-run"), false));
    TestFalse(TEXT("No collector is not upload success"), IsAllowedEndpoint(TEXT(""), false));
    TestFalse(TEXT("Plain HTTP cannot transmit reports remotely"), IsAllowedEndpoint(TEXT("http://collector.example.test/report"), true));
    TestFalse(TEXT("Credentials cannot be embedded in collector URL"), IsAllowedEndpoint(TEXT("https://user:password@example.test/report"), false));
    TestFalse(TEXT("Localhost override is explicit"), IsAllowedEndpoint(TEXT("http://127.0.0.1:8080/report"), false));
#if !UE_BUILD_SHIPPING
    TestTrue(TEXT("Development localhost endpoint works"), IsAllowedEndpoint(TEXT("http://127.0.0.1:8080/report"), true));
    TestFalse(TEXT("Localhost lookalike remains remote"), IsAllowedEndpoint(TEXT("http://localhost.evil.test/report"), true));
#endif
    return true;
}
#endif
