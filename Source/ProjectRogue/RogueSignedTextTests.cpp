#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSignedText.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSignedOfferTextTest,"ProjectRogue.UI.SignedLifeOfferText",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSignedOfferTextTest::RunTest(const FString& Parameters)
{
    const FLinearColor Neutral(.91f,.88f,.79f,.8f);
    const auto Verify=[this,&Neutral](const FString& Text,int32 ExpectedCost,int32 ExpectedGain)
    {
        const auto Spans=RogueSignedText::Split(Text);FString Rebuilt;int32 Cursor=0,Costs=0,Gains=0;
        for(const auto& Span:Spans)
        {
            TestTrue(TEXT("Colored runs cover contiguous original character positions"),Span.Start==Cursor&&Span.Length>0);
            const FString Token=Text.Mid(Span.Start,Span.Length);Rebuilt+=Token;Cursor+=Span.Length;
            const FLinearColor Tint=RogueSignedText::Color(Span.Tone,Neutral);
            if(Span.Tone==ERogueSignedTextTone::Cost){++Costs;TestTrue(TEXT("Only a negative numeric token receives the red cost tint"),Token.StartsWith(TEXT("-"))&&Tint.R>Tint.G&&Tint.R>Tint.B);}
            else if(Span.Tone==ERogueSignedTextTone::Gain){++Gains;TestTrue(TEXT("Only an explicit positive numeric token receives the green gain tint"),Token.StartsWith(TEXT("+"))&&Tint.G>Tint.R&&Tint.G>Tint.B);}
            else TestTrue(TEXT("Units, prose and unsigned numbers retain their neutral tint"),Tint==Neutral);
            TestEqual(TEXT("Colored values preserve text opacity"),Tint.A,Neutral.A);
        }
        TestEqual(TEXT("Colors preserve every character, space and line break used by layout"),Rebuilt,Text);
        TestEqual(TEXT("Correct number of costs"),Costs,ExpectedCost);TestEqual(TEXT("Correct number of explicit gains"),Gains,ExpectedGain);
    };
    Verify(TEXT("-50 Life: Grants +2 Levels."),1,1);
    Verify(TEXT("Grants +20 Maximum Life for this run. Current Life stays the same."),0,1);
    Verify(TEXT("-26 Life: Defeat 3 oathbound guardians to earn +30 obols and +1 Rare-or-better item."),1,2);
    Verify(TEXT("Magic-or-better gear; 3-5 enemies; 50 Life; +12.5% and -1,000."),1,1);
    Verify(TEXT("-50 Life: Grants\n+2 Levels.\nCurrent Life stays the same."),1,1);
    Verify(TEXT(""),0,0);
    // The renderer wraps and measures the full original line before splitting.
    // Splitting either visual line retains the same token meanings and no unit
    // becomes colored merely because the layout placed it on another line.
    const auto First=RogueSignedText::Split(TEXT("-50 Life:"));const auto Second=RogueSignedText::Split(TEXT("Grants +2 Levels."));
    TestTrue(TEXT("A wrapped offer colors exactly its values"),First.Num()==2&&First[0].Length==3&&First[1].Tone==ERogueSignedTextTone::Neutral&&Second.Num()==3&&Second[1].Length==2&&Second[2].Tone==ERogueSignedTextTone::Neutral);
    return true;
}
#endif
