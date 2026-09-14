#pragma once
#include "CoreMinimal.h"

enum class ERogueSignedTextTone : uint8 { Neutral, Cost, Gain };
struct FRogueSignedTextSpan
{
    int32 Start=0,Length=0;
    ERogueSignedTextTone Tone=ERogueSignedTextTone::Neutral;
};

/** Spans never alter the text or its measured layout. Opt in only on signed offers. */
namespace RogueSignedText
{
    TArray<FRogueSignedTextSpan> Split(const FString& Text);
    FLinearColor Color(ERogueSignedTextTone Tone,const FLinearColor& Neutral);
}
