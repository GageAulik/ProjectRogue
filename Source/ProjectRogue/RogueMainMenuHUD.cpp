#include "RogueHUD.h"
#include "RogueLaunchFlow.h"
#include "RogueSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Misc/ScopeExit.h"

namespace RogueMainMenu
{
    struct FDepthLayer
    {
        const TCHAR* Name;
        float Depth;
    };

    // Every source uses the same padded 768 x 432 canvas. Depth controls
    // translation, rather than changing the positions of objects in the art.
    constexpr FDepthLayer Layers[] = {
        {TEXT("Atmosphere"), .025f}, {TEXT("FarRuins"), .16f},
        {TEXT("MidCliffs"), .36f}, {TEXT("NearTerrain"), .64f},
        {TEXT("Foreground"), 1.f}
    };

    float Ease(float T)
    {
        T = FMath::Clamp(T, 0.f, 1.f);
        return T * T * (3.f - 2.f * T);
    }

    float Seed(int32 Index, int32 Salt)
    {
        uint32 Hash = uint32(Index + 1) * 747796405u + uint32(Salt) * 2891336453u;
        Hash = ((Hash >> ((Hash >> 28u) + 4u)) ^ Hash) * 277803737u;
        Hash = (Hash >> 22u) ^ Hash;
        return float(Hash & 0x00ffffffu) / float(0x01000000u);
    }
}

bool ARogueHUD::DrawLaunchScreen()
{
    const ERogueLaunchPhase Phase = GetLaunchPhase();
    if (Phase == ERogueLaunchPhase::Complete || Phase == ERogueLaunchPhase::LobbyReveal) return false;
    if (Phase == ERogueLaunchPhase::AwaitingConsent)
    {
        if (IsStartupTelemetryPromptOpen()) return false;
        // The accepted/refused choice still drains its held input. Cover the
        // lobby on that release frame before the new menu begins fading in.
        DrawRect(FLinearColor::Black, 0, 0, Canvas->SizeX, Canvas->SizeY);
        return true;
    }

    const float Elapsed = GetLaunchPhaseElapsed();
    DrawRect(FLinearColor::Black, 0, 0, Canvas->SizeX, Canvas->SizeY);
    // Prewarm every art resource while the studio is on screen, so the menu
    // fades in as a complete landscape even on its first rendered frame.
    if (!bTriedLaunchArt)
    {
        bTriedLaunchArt = true;
        for (const TCHAR* Name : {TEXT("Atmosphere"), TEXT("FarRuins"), TEXT("MidCliffs"),
            TEXT("NearTerrain"), TEXT("Foreground"), TEXT("Smoke"), TEXT("LavaGlow"), TEXT("MidLavaGlow")})
        {
            const FString Path = FString::Printf(TEXT("/Game/Art/MainMenu/T_MainMenu_%s.T_MainMenu_%s"), Name, Name);
            if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path))
                UIArt.Add(FName(*FString::Printf(TEXT("Launch%s"), Name)), Texture);
            else UE_LOG(LogTemp, Warning, TEXT("Main menu layer missing: %s"), Name);
        }
    }
    if (Phase == ERogueLaunchPhase::StudioSplash)
    {
        const float Opacity = RogueMainMenu::Ease(Elapsed / .55f)
            * (1.f - RogueMainMenu::Ease((Elapsed - 1.35f) / .55f));
        float Size = 45.f;
        while (Size > 18.f && MeasureLabel(StudioText, Size, true) > 1100.f) Size -= 1.f;
        const float Height = MeasureLineHeight(Size, true);
        Label(StudioText, 720, 450.f - Height * .5f, Size,
            FLinearColor(.95f, .9f, .8f, Opacity), 1100, true, 110, true);
        return true;
    }

    const float SceneTime = GetLaunchSceneTime();
    const bool Rising = Phase == ERogueLaunchPhase::Rising;
    const float Rise = Rising ? RogueMainMenu::Ease(GetLaunchRiseProgress()) : 0.f;
    const float DecorativeStrength = Settings() ? FMath::Clamp(Settings()->CombatEffectsScale / .45f, 0.f, 1.f) : 1.f;
    const FVector2D PointerTarget = Pointer.X > -900.f
        ? FVector2D(FMath::Clamp((Pointer.X - 720.f) / 720.f, -1.f, 1.f),
            FMath::Clamp((Pointer.Y - 450.f) / 450.f, -1.f, 1.f)) : FVector2D::ZeroVector;
    const float Delta = GetWorld() ? FMath::Min(GetWorld()->GetDeltaSeconds(), .1f) : .016f;
    LaunchParallax += (PointerTarget - LaunchParallax) * (1.f - FMath::Exp(-Delta * 4.f));

    // Aspect-preserving cover plus overscan keeps even foreground parallax
    // inside source bounds. The opaque sky independently covers the viewport.
    const float Cover = FMath::Max(Canvas->SizeX / 768.f, Canvas->SizeY / 432.f);
    const float SceneScale = Cover * (1.12f + Rise * .055f);
    const float Width = 768.f * SceneScale, Height = 432.f * SceneScale;
    const FVector2D Center((Canvas->SizeX - Width) * .5f, (Canvas->SizeY - Height) * .5f);
    auto LayerOrigin = [&](float Depth)
    {
        const float DriftX = FMath::Sin(SceneTime * .11f) * 2.4f;
        const float DriftY = FMath::Sin(SceneTime * .085f + .6f) * 1.5f;
        // A rising camera makes scenery slide downward; nearest terrain moves
        // much farther than the distant horizon. No gameplay camera is moved.
        return Center + FVector2D((LaunchParallax.X * -15.f + DriftX) * Depth * Cover,
            (LaunchParallax.Y * -8.f + DriftY + Rise * 102.f) * Depth * Cover);
    };
    auto DrawLayer = [&](const TCHAR* Name, float Depth, FLinearColor Tint)
    {
        UTexture2D* Texture = UIArt.FindRef(FName(*FString::Printf(TEXT("Launch%s"), Name)));
        if (!Texture) return;
        const FVector2D Origin = LayerOrigin(Depth);
        if (FCString::Strcmp(Name, TEXT("Foreground")) == 0 && Origin.Y > 0.f)
        {
            // The foreground column continues above the authored canvas. Its
            // clamped, nearest top row extends that silhouette beyond the
            // rising view rather than exposing a flat crop boundary.
            DrawTexture(Texture, Origin.X, 0, Width, Height + Origin.Y,
                0, -Origin.Y / Height, 1, 1.f + Origin.Y / Height, Tint, BLEND_Translucent);
        }
        else DrawTexture(Texture, Origin.X, Origin.Y, Width, Height, 0, 0, 1, 1, Tint, BLEND_Translucent);
    };
    auto DrawLavaLight = [&](const TCHAR* Name, float Depth)
    {
        UTexture2D* Lava = UIArt.FindRef(FName(*FString::Printf(TEXT("Launch%s"), Name)));
        if (!Lava) return;
        const FVector2D Origin = LayerOrigin(Depth);
        constexpr int32 Bands = 36;
        for (int32 Band = 0; Band < Bands; ++Band)
        {
            const float V = float(Band) / Bands;
            const float Light = .11f + DecorativeStrength *
                (.045f * FMath::Sin(SceneTime * 1.37f - Band * .39f)
                + .025f * FMath::Sin(SceneTime * 2.83f - Band * .21f + 1.4f));
            DrawTexture(Lava, Origin.X, Origin.Y + Height * V, Width, Height / Bands,
                0, V, 1, 1.f / Bands, FLinearColor(1.f, .64f, .28f, Light), BLEND_Translucent);
        }
    };

    for (const auto& Layer : RogueMainMenu::Layers)
    {
        DrawLayer(Layer.Name, Layer.Depth, FLinearColor::White);
        if (Layer.Depth == .36f) DrawLavaLight(TEXT("MidLavaGlow"), Layer.Depth);
        if (Layer.Depth == .64f)
        {
            // Emission alpha is extracted exclusively from the authored lava.
            // Irregular light variation stays anchored to its real silhouette.
            DrawLavaLight(TEXT("LavaGlow"), Layer.Depth);
            DrawLayer(TEXT("Smoke"), .48f, FLinearColor(1, .77f, .73f, .24f));
        }
    }

    // Repeatable independent trajectories, with crisp one-to-three native
    // pixel clusters, give embers and ash a stable depth distribution.
    for (int32 Index = 0; Index < 138; ++Index)
    {
        const bool Ember = Index >= 93;
        const float Depth = .12f + RogueMainMenu::Seed(Index, 1) * .88f;
        const float Speed = Ember ? .024f + Depth * .035f : .008f + Depth * .01f;
        const float Life = FMath::Frac(RogueMainMenu::Seed(Index, 2) + SceneTime * Speed);
        const float Fade = FMath::Min(Life * 8.f, (1.f - Life) * 8.f);
        const float NativeX = RogueMainMenu::Seed(Index, 3) * 768.f
            + FMath::Sin(SceneTime * (.16f + Depth * .2f) + Index * 1.7f) * (Ember ? 9.f : 4.f);
        const float NativeY = (1.f - Life) * 460.f - 14.f;
        const FVector2D Origin = LayerOrigin(Depth);
        const float Pixel = FMath::Max(1.f, FMath::RoundToFloat(SceneScale));
        const float X = FMath::RoundToFloat((Origin.X + NativeX * SceneScale) / Pixel) * Pixel;
        const float Y = FMath::RoundToFloat((Origin.Y + NativeY * SceneScale) / Pixel) * Pixel;
        const bool BehindText = X > Canvas->SizeX * .60f && Y < Canvas->SizeY * .84f;
        const float Alpha = Fade * (BehindText ? .23f : .55f) * (Ember ? .9f : .45f);
        const FLinearColor Color = Ember ? FLinearColor(1.f, .35f + Depth * .23f, .075f, Alpha)
            : FLinearColor(.67f, .42f, .4f, Alpha);
        DrawRect(Color, X, Y, Pixel, Pixel * (Ember && Depth > .72f ? 2.f : 1.f));
        if (Ember && Depth > .88f)
            DrawRect(Color.CopyWithNewOpacity(Alpha * .4f), X - Pixel, Y + Pixel, Pixel, Pixel);
    }

    if (bLaunchSettings && !Rising)
    {
        // Retain the live volcanic title scene; the shared settings composition
        // supplies its own dimming and row focus at the reference's scale.
        HandleSettingsDrag();
        DrawSettings(true);
    }
    else
    {
        const float TextOpacity = Rising ? 1.f - RogueMainMenu::Ease(Elapsed / .23f)
            : RogueMainMenu::Ease(Elapsed / .65f);
        if (TextOpacity > 0.f)
        {
            // Title font/text/layout are configurable; the painting contains
            // no lettering. Restore the shared font before drawing choices.
            UFont* PreviousDisplayFont = DisplayFont;
            if (!MainMenuTitleFont.IsNull())
            {
                UFontFace* Face = MainMenuTitleFont.LoadSynchronous();
                if (Face && Face != LaunchTitleFace)
                {
                    LaunchTitleFace = Face;
                    LaunchTitleFont = NewObject<UFont>(this);
                    LaunchTitleFont->FontCacheType = EFontCacheType::Runtime;
                    FTypefaceEntry& Entry = LaunchTitleFont->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.AddDefaulted_GetRef();
                    Entry.Name = TEXT("Default");
                    Entry.Font = FFontData(Face);
                }
                if (LaunchTitleFont) DisplayFont = LaunchTitleFont;
            }
            FString Title = MainMenuTitle;
            if (Title.Equals(TEXT("Chronicles of Styx"), ESearchCase::IgnoreCase))
                Title = TEXT("Chronicles\nof Styx");
            const FVector2D TitleCenter(FMath::Clamp(MainMenuTitleCenter.X, 310.f, 1130.f),
                FMath::Clamp(MainMenuTitleCenter.Y, 125.f, 245.f));
            Label(Title, TitleCenter.X + 1.5f, TitleCenter.Y - 93.f + 2.f,
                FMath::Clamp(MainMenuTitleSize, 24.f, 112.f), FLinearColor(0, 0, 0, TextOpacity * .55f), 570, true, 230, true);
            Label(Title, TitleCenter.X, TitleCenter.Y - 93.f,
                FMath::Clamp(MainMenuTitleSize, 24.f, 112.f), MainMenuTitleColor.CopyWithNewOpacity(MainMenuTitleColor.A * TextOpacity), 570, true, 230, true);
            DisplayFont = PreviousDisplayFont;

            const FName Actions[] = {TEXT("LaunchPlay"), TEXT("LaunchSettings"), TEXT("LaunchQuit")};
            const TCHAR* Titles[] = {TEXT("Play"), TEXT("Settings"), TEXT("Quit")};
            const float Rows[] = {402.f, 493.f, 702.f};
            const bool PointerMoved = !Pointer.Equals(LaunchLastPointer, .5f);
            if (PointerMoved) bLaunchKeyboardFocus = false;
            LaunchLastPointer = Pointer;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Actions); ++Index)
            {
                const FBox2D Bounds(FVector2D(887, Rows[Index] - 11.f), FVector2D(1315, Rows[Index] + 65.f));
                const bool Hover = Bounds.IsInsideOrOn(Pointer);
                if (Hover && PointerMoved) LaunchFocus = Index;
                const bool Focus = bLaunchKeyboardFocus ? LaunchFocus == Index : Hover;
                const FLinearColor Color = Focus ? FLinearColor(1.f, .58f, .27f, TextOpacity)
                    : FLinearColor(.95f, .9f, .82f, TextOpacity);
                const float Size = Index == 2 ? 29.f : 34.f;
                const float Top = Rows[Index] + (49.f - MeasureLineHeight(Size)) * .5f;
                Label(Titles[Index], 1101.5f, Top + 1.5f, Size, FLinearColor(0, 0, 0, TextOpacity * .6f), 408, true, 57);
                Label(Titles[Index], 1100.f, Top, Size, Color, 408, true, 57);
                if (!Rising)
                    AddHitBox(UIOrigin + Bounds.Min * UIScale, Bounds.GetSize() * UIScale, Actions[Index], true, 25);
            }
        }
    }

    const float Black = Rising ? RogueMainMenu::Ease((GetLaunchRiseProgress() - .47f) / .53f)
        : 1.f - RogueMainMenu::Ease(Elapsed / .65f);
    if (Black > 0.f) DrawRect(FLinearColor(0, 0, 0, Black), 0, 0, Canvas->SizeX, Canvas->SizeY);
    return true;
}

void ARogueHUD::DrawLaunchLobbyFade()
{
    const float Opacity = GetLaunchLobbyFadeOpacity();
    if (Opacity > 0.f)
        DrawRect(FLinearColor(0, 0, 0, Opacity), 0, 0, Canvas->SizeX, Canvas->SizeY);
}
