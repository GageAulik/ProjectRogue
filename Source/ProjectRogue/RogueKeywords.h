#pragma once

#include "CoreMinimal.h"
#include "RogueTypes.h"

struct FRogueKeyword
{
    FName Id;
    FString Name;
    FString Description;
    TArray<FString> Aliases;
};

struct FRogueKeywordMatch
{
    FName Id;
    int32 Start=0;
    int32 Length=0;
};

/** Pure, stable glossary data shared by every inspectable text surface. */
namespace RogueKeywords
{
    const TArray<FRogueKeyword>& Catalog();
    const FRogueKeyword* Find(FName Id);
    FString Describe(FName Id,ERogueWeapon Weapon);
    TArray<FRogueKeywordMatch> Match(const FString& Text);
}

struct FRogueKeywordHistory
{
    TArray<FName> Entries;
    bool Open(FName Id);
    bool Back();
    void Reset() { Entries.Reset(); }
    FName Current() const { return Entries.IsEmpty()?NAME_None:Entries.Last(); }
};

struct FRogueKeywordSource
{
    FName Id;
    FString Title;
    FString Text;
    FBox2D Bounds=FBox2D(ForceInit);
    bool bExplicitText=false;
};
