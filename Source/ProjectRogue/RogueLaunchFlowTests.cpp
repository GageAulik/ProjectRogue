#if WITH_DEV_AUTOMATION_TESTS
#include "RogueLaunchFlow.h"
#include "Misc/AutomationTest.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLaunchLifecycleTest,"ProjectRogue.LaunchMenu.LifecycleAndConsentGate",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLaunchLifecycleTest::RunTest(const FString& Parameters)
{
    FRogueLaunchFlowState Flow;
    Flow.BeginOnce(10.,false);
    TestTrue(TEXT("The new opening starts at the studio splash and gates the loaded lobby"),Flow.Phase==ERogueLaunchPhase::StudioSplash&&Flow.BlocksLobbyInput());
    TestFalse(TEXT("Play cannot bypass the splash"),Flow.Play(10.5));
    Flow.Update(11.8,true);
    TestTrue(TEXT("The studio holds its complete visible duration"),Flow.Phase==ERogueLaunchPhase::StudioSplash);
    Flow.Update(12.,true);
    TestTrue(TEXT("An undecided sharing choice appears after the studio"),Flow.Phase==ERogueLaunchPhase::AwaitingConsent);
    Flow.Update(30.,true);
    TestTrue(TEXT("Loading, no decision or a held decision input keeps consent gated"),Flow.Phase==ERogueLaunchPhase::AwaitingConsent);
    TestFalse(TEXT("Play cannot bypass consent"),Flow.Play(30.));
    Flow.Update(30.1,false);
    TestTrue(TEXT("Either completed, released consent decision unlocks the new menu"),Flow.Phase==ERogueLaunchPhase::MainMenu);
    TestTrue(TEXT("Main-menu presentation still gates lobby interaction"),Flow.BlocksLobbyInput());
    TestTrue(TEXT("Play begins the new upward presentation transition"),Flow.Play(31.));
    TestFalse(TEXT("A duplicate Play activation cannot restart the transition"),Flow.Play(31.5));
    Flow.Update(31.5,false);
    TestTrue(TEXT("Transition progress advances independently of gameplay state"),Flow.RiseProgress()>0.f&&Flow.RiseProgress()<1.f&&Flow.BlocksLobbyInput());
    Flow.Update(32.2,false);
    TestTrue(TEXT("The scene fades into the already existing lobby"),Flow.Phase==ERogueLaunchPhase::LobbyReveal&&Flow.LobbyFadeOpacity()==1.f);
    Flow.Update(32.45,false);
    TestTrue(TEXT("Lobby reveal keeps input gated under its partial fade"),Flow.BlocksLobbyInput()&&FMath::IsNearlyEqual(Flow.LobbyFadeOpacity(),.5f,.01f));
    Flow.Update(32.8,false);
    TestTrue(TEXT("Only the completed reveal restores lobby interaction"),Flow.Phase==ERogueLaunchPhase::Complete&&!Flow.BlocksLobbyInput()&&Flow.LobbyFadeOpacity()==0.f);
    const double OriginalStart=Flow.StartedAt;
    Flow.BeginOnce(99.,false);
    TestTrue(TEXT("Returning to the lobby or changing worlds cannot restart an instance's opening"),Flow.Phase==ERogueLaunchPhase::Complete&&Flow.StartedAt==OriginalStart);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLaunchExistingSessionTest,"ProjectRogue.LaunchMenu.SavedConsentAndMonotonicClock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLaunchExistingSessionTest::RunTest(const FString& Parameters)
{
    FRogueLaunchFlowState Flow;
    Flow.BeginOnce(20.,false);
    Flow.Update(22.,false);
    TestTrue(TEXT("A saved accept or decline skips the consent screen equally"),Flow.Phase==ERogueLaunchPhase::MainMenu);
    Flow.Update(23.,false);
    const float Elapsed=Flow.PhaseElapsed();
    Flow.Update(21.,false);
    Flow.Update(std::numeric_limits<double>::quiet_NaN(),false);
    TestEqual(TEXT("Backwards or invalid clocks cannot rewind the presentation"),Flow.PhaseElapsed(),Elapsed);
    FRogueLaunchFlowState Skipped;
    Skipped.BeginOnce(0.,true);
    Skipped.Update(300.,true);
    TestTrue(TEXT("Existing automated entry bypasses only the new presentation"),Skipped.Phase==ERogueLaunchPhase::Complete&&!Skipped.BlocksLobbyInput());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLaunchAutomationRoutingTest,"ProjectRogue.LaunchMenu.AutomationRouting",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLaunchAutomationRoutingTest::RunTest(const FString& Parameters)
{
    TestFalse(TEXT("An ordinary playable launch shows the new opening"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-game"),false));
    TestTrue(TEXT("Existing unattended audits retain direct world access"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-game"),true));
    TestTrue(TEXT("Smoke driver retains its established start"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueSmoke"),false));
    TestTrue(TEXT("Balance harness retains its established start"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueBalance"),false));
    TestTrue(TEXT("Art preview retains its established start"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueArtPreview"),false));
    TestTrue(TEXT("Existing named audits retain their established start"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueTelemetryConsentAudit -RogueMenuLabel=Review"),false));
    TestFalse(TEXT("A path or unrelated argument containing Audit does not skip the opening"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-UserDir=Saved/AuditReview -OtherAudit"),false));
    TestFalse(TEXT("The new dedicated visual audit exercises the opening even unattended"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueLaunchAudit -RogueLaunchFixedCapture"),true));
    TestFalse(TEXT("The new consent capture exercises the opening"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueLaunchAudit -RogueLaunchConsentAudit"),true));
    TestFalse(TEXT("Settings review exercises its title-screen entry even unattended"),RogueLaunchFlow::ShouldSkipLaunch(TEXT("-RogueSettingsMenuAudit -RogueSettingsFixedCapture"),true));
    return true;
}
#endif
