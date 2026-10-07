#pragma once

#include "CoreMinimal.h"

enum class ERogueQuestCategoryGroup : uint8 { Character, Mastery, Chapter };

/** Presentation metadata; CategoryIndex is the established catalog/save key, never a tab position. */
struct FRogueQuestCategoryDefinition
{
    FName Id;
    int32 CategoryIndex=INDEX_NONE;
    ERogueQuestCategoryGroup Group=ERogueQuestCategoryGroup::Chapter;
    int32 PresentationOrder=0;
    FString Label;
    FString Title;
    FName CharacterId;
};

struct FRogueQuestNavigationTab
{
    int32 CategoryIndex=INDEX_NONE;
    FBox2D Bounds;
};

struct FRogueQuestNavigationLayout
{
    TArray<FRogueQuestNavigationTab> Tabs;
    FBox2D PreviousBounds,NextBounds;
    int32 ChapterFirst=0,ChapterCapacity=1,ChapterCount=0;
    bool bPrevious=false,bNext=false;
};

namespace RogueQuestNavigation
{
    const TArray<FRogueQuestCategoryDefinition>& Categories();
    const FRogueQuestCategoryDefinition* Find(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 CategoryIndex);
    bool AllowsBoardPaging(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 CategoryIndex);
    TArray<int32> Ordered(const TArray<FRogueQuestCategoryDefinition>& Definitions,bool ChaptersOnly=false);
    int32 Step(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 Current,int32 Direction);
    FName Action(int32 CategoryIndex);
    bool ParseAction(const FString& Name,const TArray<FRogueQuestCategoryDefinition>& Definitions,int32& OutCategory);
    FRogueQuestNavigationLayout Layout(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 Selected,int32 ChapterFirst,float ReadingScale);
}
