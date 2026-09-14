#include "RogueSignedText.h"

TArray<FRogueSignedTextSpan> RogueSignedText::Split(const FString& Text)
{
    TArray<FRogueSignedTextSpan> Result;int32 Start=0,Cursor=0;
    while(Cursor<Text.Len())
    {
        const TCHAR Sign=Text[Cursor];
        const bool Boundary=Cursor==0||(!FChar::IsAlnum(Text[Cursor-1])&&Text[Cursor-1]!=TEXT('.')&&Text[Cursor-1]!=TEXT('_'));
        if((Sign!=TEXT('+')&&Sign!=TEXT('-'))||Cursor+1>=Text.Len()||!FChar::IsDigit(Text[Cursor+1])||!Boundary){++Cursor;continue;}
        if(Cursor>Start)Result.Add({Start,Cursor-Start,ERogueSignedTextTone::Neutral});
        const int32 NumberStart=Cursor++;
        while(Cursor<Text.Len())
        {
            if(FChar::IsDigit(Text[Cursor])){++Cursor;continue;}
            if((Text[Cursor]==TEXT('.')||Text[Cursor]==TEXT(','))&&Cursor+1<Text.Len()&&FChar::IsDigit(Text[Cursor+1])){++Cursor;continue;}
            break;
        }
        if(Cursor<Text.Len()&&Text[Cursor]==TEXT('%'))++Cursor;
        Result.Add({NumberStart,Cursor-NumberStart,Sign==TEXT('-')?ERogueSignedTextTone::Cost:ERogueSignedTextTone::Gain});Start=Cursor;
    }
    if(Start<Text.Len())Result.Add({Start,Text.Len()-Start,ERogueSignedTextTone::Neutral});
    return Result;
}
FLinearColor RogueSignedText::Color(ERogueSignedTextTone Tone,const FLinearColor& Neutral)
{
    if(Tone==ERogueSignedTextTone::Cost)return FLinearColor(.95f,.32f,.26f,Neutral.A);
    if(Tone==ERogueSignedTextTone::Gain)return FLinearColor(.39f,.91f,.57f,Neutral.A);
    return Neutral;
}
