#include "RogueHUD.h"
#include "RogueSignedText.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace RogueTypography
{
    UFont* MakeFont(UObject* Owner, UFontFace* Face)
    {
        if (!Face) return nullptr;
        UFont* Font = NewObject<UFont>(Owner);
        Font->FontCacheType = EFontCacheType::Runtime;
        FTypefaceEntry& Entry = Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.AddDefaulted_GetRef();
        Entry.Name = TEXT("Default");
        Entry.Font = FFontData(Face);
        return Font;
    }

    FSlateFontInfo FontInfo(UFont* Font, float PixelSize, bool bDisplay)
    {
        // Slate takes points. Rasterize at the final size; keep serif bodies
        // slightly larger than inscription capitals for similar reading weight.
        return FSlateFontInfo(Font, FMath::Max(1.f, PixelSize * (bDisplay ? .78f : .82f)), TEXT("Default"));
    }
}

void ARogueHUD::LoadFonts()
{
    if (bTriedFonts) return;
    bTriedFonts = true;
    BodyFontFace = LoadObject<UFontFace>(nullptr, TEXT("/Game/Art/Fonts/FF_CrimsonText.FF_CrimsonText"));
    DisplayFontFace = LoadObject<UFontFace>(nullptr, TEXT("/Game/Art/Fonts/FF_Cinzel.FF_Cinzel"));
    UIFont = RogueTypography::MakeFont(this, BodyFontFace);
    DisplayFont = RogueTypography::MakeFont(this, DisplayFontFace);
    if (!UIFont && GEngine) UIFont = GEngine->GetMediumFont();
    if (!DisplayFont) DisplayFont = UIFont;
}

bool ARogueHUD::HasImportedFonts() const
{
    return IsValid(UIFont) && IsValid(DisplayFont) && IsValid(BodyFontFace) && IsValid(DisplayFontFace)
        && BodyFontFace->GetFontFaceData()->HasData() && DisplayFontFace->GetFontFaceData()->HasData();
}

float ARogueHUD::MeasureLineHeight(float Size, bool bDisplay) const
{
    UFont* Font = bDisplay ? DisplayFont.Get() : UIFont.Get();
    if (!Font || !FSlateApplication::IsInitialized()) return 0.f;
    const float DPI = TextDPI;
    const FSlateFontInfo Info = RogueTypography::FontInfo(Font, FMath::Max(13.f, Size * ReadingScale * UIScale), bDisplay);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    return Measure->Measure(FStringView(TEXT("Ag")), Info, DPI).Y / (UIScale * DPI) + 2.f;
}

float ARogueHUD::MeasureLabel(const FString& Value, float Size, bool bDisplay) const
{
    UFont* Font = bDisplay ? DisplayFont.Get() : UIFont.Get();
    if (!Font || !FSlateApplication::IsInitialized()) return 0.f;
    const float DPI = TextDPI;
    const auto Info = RogueTypography::FontInfo(Font, FMath::Max(13.f, Size * ReadingScale * UIScale), bDisplay);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    return Measure->Measure(FStringView(Value), Info, DPI).X / (UIScale * DPI);
}

float ARogueHUD::Label(const FString& Value, float X, float Y, float Size, FLinearColor Color,
    float MaxWidth, bool bCentered, float MaxHeight, bool bDisplay,bool bSignedValues)
{
    UFont* Font = bDisplay ? DisplayFont.Get() : UIFont.Get();
    if (!Canvas || !Font || Value.IsEmpty() || !FSlateApplication::IsInitialized()) return 0.f;
    CaptureKeywordText(Value);
    const float DPI = Canvas->Canvas ? Canvas->Canvas->GetDPIScale() : 1.f;
    const auto FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    float PixelSize = FMath::Max(13.f, Size * ReadingScale * UIScale);
    FSlateFontInfo Info = RogueTypography::FontInfo(Font, PixelSize, bDisplay);
    auto Width = [&](const FString& Text) { return FontMeasure->Measure(FStringView(Text), Info, DPI).X / (UIScale * DPI); };
    // Reserve a sliver for antialiased serifs beyond the measured advance.
    const float SafeWidth = MaxWidth > 0 ? FMath::Max(1.f, MaxWidth - 2.f) : 0.f;
    TArray<FString> Paragraphs, Lines;
    Value.ParseIntoArray(Paragraphs, TEXT("\n"), false);
    float LineHeight = 0.f;
    for (int32 Fit = 0; Fit < 64; ++Fit)
    {
        Info = RogueTypography::FontInfo(Font, PixelSize, bDisplay);
        Lines.Reset();
        LineHeight = FontMeasure->Measure(FStringView(TEXT("Ag")), Info, DPI).Y / (UIScale * DPI) + 2.f;
        for (const FString& Paragraph : Paragraphs)
        {
            if (SafeWidth <= 0 || Width(Paragraph) <= SafeWidth) { Lines.Add(Paragraph); continue; }
            TArray<FString> Words;
            Paragraph.ParseIntoArrayWS(Words);
            FString Current;
            for (const FString& Word : Words)
            {
                const FString Trial = Current.IsEmpty() ? Word : Current + TEXT(" ") + Word;
                if (!Current.IsEmpty() && Width(Trial) > SafeWidth) { Lines.Add(Current); Current.Reset(); }
                if (Width(Word) > SafeWidth)
                {
                    // Long item names and key hints must respect their panel too.
                    for (TCHAR Character : Word)
                    {
                        const FString Next = Current + FString::Chr(Character);
                        if (!Current.IsEmpty() && Width(Next) > SafeWidth) { Lines.Add(Current); Current.Reset(); }
                        Current.AppendChar(Character);
                    }
                }
                else Current += (Current.IsEmpty() ? TEXT("") : TEXT(" ")) + Word;
            }
            Lines.Add(Current);
        }
        if (MaxHeight <= 0 || Lines.Num() * LineHeight <= MaxHeight + .1f || PixelSize <= 11.f) break;
        PixelSize = FMath::Max(11.f, PixelSize * .94f);
    }
    const float Height = Lines.Num() * LineHeight;
    if (MaxHeight > 0 && Height > MaxHeight + .5f)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("RogueGearAudit"))||FParse::Param(FCommandLine::Get(),TEXT("RogueCrossroadsAudit"))||FParse::Param(FCommandLine::Get(),TEXT("RogueQuestMasteryAudit"))||FParse::Param(FCommandLine::Get(),TEXT("RogueUIPolishReview")))
        {
            static TSet<FString> Reported;
            const FString Detail=FString::Printf(TEXT("%s at %.0f,%.0f (height %.1f > %.1f)"),*Value,X,Y,Height,MaxHeight);
            if(!Reported.Contains(Detail)) { Reported.Add(Detail); UE_LOG(LogTemp,Display,TEXT("ROGUE GEAR TEXT OVERFLOW: %s"),*Detail); }
        }
        ++TextOverflowCount;
        // Unexpected future content must still stay inside the painted panel.
        // Validation reports this truncation so ordinary content gets more room.
        Lines.SetNum(FMath::Clamp(FMath::FloorToInt(MaxHeight / LineHeight), 0, Lines.Num()));
        if (!Lines.IsEmpty())
        {
            FString& Last = Lines.Last();
            while (!Last.IsEmpty() && SafeWidth > 0 && Width(Last + TEXT("…")) > SafeWidth) Last.LeftChopInline(1);
            Last += TEXT("…");
        }
    }
    if (MaxWidth > 0) for (const FString& TextLine : Lines) if (Width(TextLine) > MaxWidth + .5f) ++TextOverflowCount;

    const auto KeywordMatches=!bKeywordCaptureSuppressed&&(bDrawingKeywordInspector||KeywordSources.IsValidIndex(KeywordSourceIndex))?
        RogueKeywords::Match(FString::Join(Lines,TEXT(" "))):TArray<FRogueKeywordMatch>();
    int32 KeywordOffset=0;
    float CursorY = Y;
    for (const FString& TextLine : Lines)
    {
        const float DrawX = bCentered ? X - Width(TextLine) * .5f : X;
        const auto DrawSpan=[&](int32 Start,int32 Length,FLinearColor SpanColor)
        {
            const float SpanOffset=Start>0?Width(TextLine.Left(Start)):0.f;
            const FVector2D Position(FMath::RoundToFloat((UIOrigin.X+(DrawX+SpanOffset)*UIScale)*DPI)/DPI,
                FMath::RoundToFloat((UIOrigin.Y+CursorY*UIScale)*DPI)/DPI);
            FCanvasTextItem Item(Position,FText::FromString(TextLine.Mid(Start,Length)),Info,SpanColor);
            Item.bDontCorrectStereoscopic=true;Canvas->DrawItem(Item);
        };
        if(bSignedValues)
            for(const auto& Span:RogueSignedText::Split(TextLine))DrawSpan(Span.Start,Span.Length,RogueSignedText::Color(Span.Tone,Color));
        else DrawSpan(0,TextLine.Len(),Color);
        for(const auto& Match:KeywordMatches)
        {
            const int32 Start=FMath::Max(0,Match.Start-KeywordOffset);
            const int32 End=FMath::Min(TextLine.Len(),Match.Start+Match.Length-KeywordOffset);
            if(End>Start)
                KeywordSpan(Match.Id,FBox2D(FVector2D(DrawX+Width(TextLine.Left(Start)),CursorY),
                    FVector2D(DrawX+Width(TextLine.Left(End)),CursorY+LineHeight)));
        }
        KeywordOffset+=TextLine.Len()+1;
        CursorY += LineHeight;
    }
    return CursorY - Y;
}
