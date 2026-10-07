#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "RogueBackdropLayout.h"
#include "RogueDestinationLayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueBackdropCoverTest,"ProjectRogue.UI.UnifiedFullViewportBackgrounds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueBackdropCoverTest::RunTest(const FString&)
{
    for(FVector2D View:{FVector2D(1600,900),FVector2D(1920,1080),FVector2D(2560,1080),FVector2D(1280,1024),FVector2D(960,600)})
    {
        const auto Box=RogueBackdropLayout::Cover(View,FVector2D(1440,900));
        TestTrue(TEXT("All viewport edges receive background art"),Box.bIsValid&&Box.Min.X<=.001&&Box.Min.Y<=.001&&Box.Max.X>=View.X-.001&&Box.Max.Y>=View.Y-.001);
        TestTrue(TEXT("Cover keeps source aspect rather than stretching"),FMath::IsNearlyEqual(Box.GetSize().X/Box.GetSize().Y,1.6,.0001));
    }
    const auto Wide=RogueBackdropLayout::Cover(FVector2D(2560,1080),FVector2D(1440,900));
    TestTrue(TEXT("Ultrawide uses symmetric vertical crop, not empty side bars"),Wide.Min.Equals(FVector2D(0,-260),.01));
    TestFalse(TEXT("Missing image dimensions do not invent a cover rectangle"),RogueBackdropLayout::Cover(FVector2D(1920,1080),FVector2D::ZeroVector).bIsValid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDestinationCatalogTest,"ProjectRogue.UI.DestinationCarouselIdentityAndWrap",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDestinationCatalogTest::RunTest(const FString&)
{
    const auto& Catalog=RogueDestinationLayout::Catalog();TSet<FName> IDs,Art;
    for(int32 I=0;I<Catalog.Num();++I){IDs.Add(Catalog[I].Id);Art.Add(Catalog[I].Art);TestEqual(TEXT("Map identity resolves its own preview"),RogueDestinationLayout::Index(Catalog[I].Id),I);}
    TestEqual(TEXT("Destination identities are unique"),IDs.Num(),Catalog.Num());
    TestEqual(TEXT("Every destination has a separate landscape"),Art.Num(),Catalog.Num());
    TestEqual(TEXT("Previous at first wraps to final chapter"),RogueDestinationLayout::Step(0,-1),Catalog.Num()-1);
    TestEqual(TEXT("Next at final wraps to first chapter"),RogueDestinationLayout::Step(Catalog.Num()-1,1),0);
    TestEqual(TEXT("Unknown old selection falls back safely"),RogueDestinationLayout::Index(TEXT("MissingFutureMap")),0);
    return true;
}
#endif
