#if WITH_DEV_AUTOMATION_TESTS
#include "RogueLobbyPixel.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLobbyPixelSquareGridTest, "ProjectRogue.Lobby.PixelGridAndUltrawideDensity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueLobbyPixelSquareGridTest::RunTest(const FString& Parameters)
{
    for (const FIntPoint Size : { FIntPoint(1920,1080), FIntPoint(3440,1440), FIntPoint(2560,1440), FIntPoint(3840,2160) })
    {
        const auto Subtle = RogueLobbyPixel::Grid(Size, ERogueLobbyPixelTreatment::Subtle, 1500.f);
        const auto Coarse = RogueLobbyPixel::Grid(Size, ERogueLobbyPixelTreatment::Coarse, 1500.f);
        TestEqual(TEXT("Both screen axes use one integral cell width"), Subtle.CellWorldUnits.X, Subtle.CellWorldUnits.Y);
        TestTrue(TEXT("The coarse comparison preserves a visibly larger integral grid"), Coarse.CellPixels > Subtle.CellPixels);
        TestTrue(TEXT("Subtle image-plane world density remains within ten percent of its 640-column target"), FMath::Abs(Subtle.CellWorldUnits.X - 1500./640) <= .1 * 1500./640);
    }
    TestEqual(TEXT("Subtle 1080p treatment is three display pixels"), RogueLobbyPixel::Grid({1920,1080}, ERogueLobbyPixelTreatment::Subtle, 1500.f).CellPixels, 3);
    TestEqual(TEXT("Coarse ultrawide treatment is nine display pixels"), RogueLobbyPixel::Grid({3440,1440}, ERogueLobbyPixelTreatment::Coarse, 1500.f).CellPixels, 9);
    TestEqual(TEXT("Untreated resolution stays at one display pixel"), RogueLobbyPixel::Grid({3440,1440}, ERogueLobbyPixelTreatment::Untreated, 1500.f).CellPixels, 1);
    TestEqual(TEXT("A missing viewport safely produces no logical grid"), RogueLobbyPixel::Grid({0,0}, ERogueLobbyPixelTreatment::Subtle, 1500.f).Viewport, FIntPoint::ZeroValue);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLobbyPixelEdgesTest, "ProjectRogue.Lobby.PixelViewportEdgesAndStableCells", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueLobbyPixelEdgesTest::RunTest(const FString& Parameters)
{
    const auto Grid = RogueLobbyPixel::Grid({3440,1440}, ERogueLobbyPixelTreatment::Coarse, 1500.f);
    for (const FVector2D UV : { FVector2D(0,0), FVector2D(1,1), FVector2D(-.1,.4), FVector2D(.3,1.1) })
    {
        const auto Sample = RogueLobbyPixel::SampleUV(UV, Grid);
        TestTrue(TEXT("Partial boundary cells never sample outside this viewport"), Sample.X > 0 && Sample.X < 1 && Sample.Y > 0 && Sample.Y < 1);
    }
    const auto A = RogueLobbyPixel::SampleUV({1721./3440,721./1440}, Grid);
    const auto B = RogueLobbyPixel::SampleUV({1727./3440,727./1440}, Grid);
    const auto C = RogueLobbyPixel::SampleUV({1730./3440,730./1440}, Grid);
    TestTrue(TEXT("Pixels inside one square cell sample exactly the same point"), A.Equals(B, 1.e-9));
    TestTrue(TEXT("An adjacent square advances its sampled center by the exact cell size"), FMath::IsNearlyEqual((C.X-A.X)*3440, double(Grid.CellPixels), 1.e-8) && FMath::IsNearlyEqual((C.Y-A.Y)*1440, double(Grid.CellPixels), 1.e-8));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLobbyPixelIsolationTest, "ProjectRogue.Lobby.PixelPresentationIsolation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRogueLobbyPixelIsolationTest::RunTest(const FString& Parameters)
{
    const auto On = ERogueLobbyPixelTreatment::Subtle;
    const FIntPoint Viewport(1920,1080);
    TestTrue(TEXT("The finishing pass is eligible only for an available normal lobby world"), RogueLobbyPixel::ShouldApply(On,true,true,false,false,Viewport));
    TestFalse(TEXT("Untreated bypass removes the pass instead of running an identity shader"), RogueLobbyPixel::ShouldApply(ERogueLobbyPixelTreatment::Untreated,true,true,false,false,Viewport));
    TestFalse(TEXT("The new title menu and its rise are excluded"), RogueLobbyPixel::ShouldApply(On,true,true,false,true,Viewport));
    TestFalse(TEXT("Expedition combat is excluded"), RogueLobbyPixel::ShouldApply(On,false,false,false,false,Viewport));
    TestFalse(TEXT("Other preparation worlds are excluded"), RogueLobbyPixel::ShouldApply(On,true,false,false,false,Viewport));
    TestFalse(TEXT("The established art preview is excluded"), RogueLobbyPixel::ShouldApply(On,true,true,true,false,Viewport));
    TestFalse(TEXT("A closed viewport cannot install the pass"), RogueLobbyPixel::ShouldApply(On,true,true,false,false,{0,0}));
    return true;
}
#endif
