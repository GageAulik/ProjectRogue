#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "RogueUITheme.h"
#include "RogueBlessingLayout.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUIThemeAssetTest,
    "ProjectRogue.UI.ApprovedThemeAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueUIThemeAssetTest::RunTest(const FString& Parameters)
{
    struct FAsset
    {
        const TCHAR* Name;
        const RogueUITheme::FRegion* Region;
    };
    const FAsset Assets[] = {
        { TEXT("PanelFrame"), &RogueUITheme::Menu },
        { TEXT("MenuBanner"), &RogueUITheme::Banner },
        { TEXT("ButtonFrame"), &RogueUITheme::Button },
        { TEXT("TraitDiamond"), &RogueUITheme::Trait },
        { TEXT("EquipmentSlot"), &RogueUITheme::Slot }
    };
    for (const FAsset& Asset : Assets)
    {
        const FString Label = FString(Asset.Name) + TEXT(": ");
        const FString Path = FString::Printf(TEXT("/Game/Art/UIOverhaul20261013/T_%s.T_%s"), Asset.Name, Asset.Name);
        UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
        if (!TestNotNull(*(Label + TEXT("approved production texture loads")), Texture)) continue;
        TestEqual(*(Label + TEXT("uses its isolated package without redirects")), Texture->GetPathName(), Path);
        TestTrue(*(Label + TEXT("nearest filtering")), Texture->Filter == TF_Nearest);
        TestTrue(*(Label + TEXT("no generated mipmaps")), Texture->MipGenSettings == TMGS_NoMipmaps);
        TestTrue(*(Label + TEXT("lossless color and alpha compression contract")), Texture->CompressionSettings == TC_VectorDisplacementmap);
        TestTrue(*(Label + TEXT("alpha is retained")), !Texture->CompressionNoAlpha);
        TestTrue(*(Label + TEXT("sRGB color")), Texture->SRGB);
        TestTrue(*(Label + TEXT("never streams")), Texture->NeverStream);
        TestTrue(*(Label + TEXT("clamped source edges")), Texture->AddressX == TA_Clamp && Texture->AddressY == TA_Clamp);

        // Source data is available under NullRHI; GPU resource dimensions are not.
        const int32 Width = Texture->Source.GetSizeX(), Height = Texture->Source.GetSizeY();
        TestEqual(*(Label + TEXT("source canvas matches measured render metadata")), FIntPoint(Width, Height), Asset.Region->Canvas);
        if (Texture->AssetImportData)
        {
            const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() /
                TEXT("ArtSource/UIOverhaul-20261013/Implementation/Assets") / (FString(Asset.Name) + TEXT(".png")));
            TestTrue(*(Label + TEXT("imports the frozen component source")),
                FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(Texture->AssetImportData->GetFirstFilename()), Expected));
        }
        else AddError(Label + TEXT("Missing import provenance"));

        TestTrue(*(Label + TEXT("8-bit RGBA source remains available")), Texture->Source.GetFormat() == TSF_BGRA8);
    }

    // Existing full-card packages must continue to resolve independently of
    // the new kit. The execution wrapper also hashes their unchanged packages.
    for (const TCHAR* Name : { TEXT("BlessingNeutral"), TEXT("BlessingHover"), TEXT("BlessingHeader") })
    {
        const FString Path = FString::Printf(TEXT("/Game/Art/ClassicUI/T_%s.T_%s"), Name, Name);
        const FString Label = FString(Name) + TEXT(": ");
        UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
        if (!TestNotNull(*(Label + TEXT("protected painting still loads")), Texture)) continue;
        TestEqual(*(Label + TEXT("protected path has no replacement redirect")), Texture->GetPathName(), Path);
        const FIntPoint Expected = FString(Name) == TEXT("BlessingHeader") ? FIntPoint(2171, 724) : FIntPoint(948, 1659);
        TestEqual(*(Label + TEXT("complete original canvas remains intact")), FIntPoint(Texture->Source.GetSizeX(), Texture->Source.GetSizeY()), Expected);
        TestTrue(*(Label + TEXT("retains crisp sampling")), Texture->Filter == TF_Nearest && Texture->MipGenSettings == TMGS_NoMipmaps);
    }
    for (int32 Count = 1; Count <= 3; ++Count) for (int32 Index = 0; Index < Count; ++Index)
    {
        const FVector2D Size = RogueBlessingLayout::CardBounds(Index, Count).GetSize();
        TestTrue(TEXT("Every actual boon-choice envelope retains the protected card route"), RogueUITheme::IsProtectedPowerCard(Size.X, Size.Y));
    }
    return true;
}
#endif
