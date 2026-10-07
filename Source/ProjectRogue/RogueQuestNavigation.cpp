#include "RogueQuestNavigation.h"

namespace RogueQuestNavigation
{
const TArray<FRogueQuestCategoryDefinition>& Categories()
{
    using G=ERogueQuestCategoryGroup;
    static const TArray<FRogueQuestCategoryDefinition> Definitions={
        {TEXT("Story.FallenHoplite"),1,G::Character,0,TEXT("Fallen Hoplite"),TEXT("The Fallen Hoplite"),TEXT("FallenHoplite")},
        {TEXT("Story.Hecate"),2,G::Character,1,TEXT("Hecate"),TEXT("Hecate"),TEXT("Hecate")},
        {TEXT("Story.Atalanta"),3,G::Character,2,TEXT("Atalanta"),TEXT("Atalanta"),TEXT("Atalanta")},
        {TEXT("Story.StyxWolf"),4,G::Character,3,TEXT("Keiana"),TEXT("Keiana"),TEXT("StyxWolf")},
        {TEXT("Mastery"),5,G::Mastery,0,TEXT("Mastery"),TEXT("Mastery"),NAME_None},
        {TEXT("Chapter.ShoresOfStyx"),0,G::Chapter,1,TEXT("Chapter I"),TEXT("Chapter I: The Shores of Styx"),NAME_None},
        {TEXT("Chapter.AshenDunes"),6,G::Chapter,2,TEXT("Chapter II"),TEXT("Chapter II: The Ashen Dunes"),NAME_None},
        {TEXT("Chapter.MourningCauseway"),7,G::Chapter,3,TEXT("Chapter III"),TEXT("Chapter III: The Mourning Causeway"),NAME_None}
    };
    return Definitions;
}

const FRogueQuestCategoryDefinition* Find(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 CategoryIndex)
{return Definitions.FindByPredicate([CategoryIndex](const auto& D){return D.CategoryIndex==CategoryIndex;});}

bool AllowsBoardPaging(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 CategoryIndex)
{
    const auto* Category=Find(Definitions,CategoryIndex);
    return Category&&Category->Group==ERogueQuestCategoryGroup::Mastery;
}

TArray<int32> Ordered(const TArray<FRogueQuestCategoryDefinition>& Definitions,bool ChaptersOnly)
{
    TArray<FRogueQuestCategoryDefinition> Sorted;
    for(const auto& D:Definitions)if(!ChaptersOnly||D.Group==ERogueQuestCategoryGroup::Chapter)Sorted.Add(D);
    Sorted.StableSort([](const auto& A,const auto& B)
    {
        if(A.Group!=B.Group)return uint8(A.Group)<uint8(B.Group);
        if(A.PresentationOrder!=B.PresentationOrder)return A.PresentationOrder<B.PresentationOrder;
        return A.Id.LexicalLess(B.Id);
    });
    TArray<int32> Result;for(const auto& D:Sorted)Result.Add(D.CategoryIndex);return Result;
}

int32 Step(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 Current,int32 Direction)
{
    const auto Order=Ordered(Definitions);if(Order.IsEmpty())return INDEX_NONE;
    const int32 At=Order.IndexOfByKey(Current);
    if(At==INDEX_NONE)return Order[0];
    const int32 Offset=Direction<0?-1:Direction>0?1:0;
    return Order[(At+Offset+Order.Num())%Order.Num()];
}

FName Action(int32 CategoryIndex)
{return FName(*FString::Printf(TEXT("QuestCategory_%d"),CategoryIndex));}

bool ParseAction(const FString& Name,const TArray<FRogueQuestCategoryDefinition>& Definitions,int32& OutCategory)
{
    const FString Prefix=TEXT("QuestCategory_");if(!Name.StartsWith(Prefix))return false;
    const FString Number=Name.Mid(Prefix.Len());if(Number.IsEmpty())return false;
    int32 Value=0;
    for(TCHAR Digit:Number)
    {
        if(Digit<'0'||Digit>'9'||Value>(MAX_int32-(Digit-'0'))/10)return false;
        Value=Value*10+(Digit-'0');
    }
    if(!Find(Definitions,Value))return false;
    OutCategory=Value;return true;
}

FRogueQuestNavigationLayout Layout(const TArray<FRogueQuestCategoryDefinition>& Definitions,int32 Selected,int32 ChapterFirst,float ReadingScale)
{
    FRogueQuestNavigationLayout Result;const auto Order=Ordered(Definitions),Chapters=Ordered(Definitions,true);
    TArray<int32> Left;for(int32 Key:Order)if(Find(Definitions,Key)->Group!=ERogueQuestCategoryGroup::Chapter)Left.Add(Key);
    // This group's allocation never depends on chapter count or overflow position.
    float Weight=0.f;for(int32 Key:Left)Weight+=Find(Definitions,Key)->Label.Len()>10?1.5f:1.f;
    const float Unit=(840.f-FMath::Max(0,Left.Num()-1)*8.f)/FMath::Max(1.f,Weight);float X=76.f;
    for(int32 Key:Left)
    {
        const float Width=Unit*(Find(Definitions,Key)->Label.Len()>10?1.5f:1.f);
        Result.Tabs.Add({Key,FBox2D(FVector2D(X,192),FVector2D(X+Width,238))});X+=Width+8.f;
    }
    Result.PreviousBounds=FBox2D(FVector2D(936,192),FVector2D(972,238));
    Result.NextBounds=FBox2D(FVector2D(1328,192),FVector2D(1364,238));
    const float Available=344.f,Gap=8.f,MinimumWidth=154.f*FMath::Clamp(ReadingScale,1.f,1.6f);
    Result.ChapterCapacity=FMath::Max(1,FMath::FloorToInt((Available+Gap)/(MinimumWidth+Gap)));
    Result.ChapterCount=Chapters.Num();
    const int32 LastPage=Chapters.IsEmpty()?0:((Chapters.Num()-1)/Result.ChapterCapacity)*Result.ChapterCapacity;
    Result.ChapterFirst=FMath::Clamp(ChapterFirst,0,LastPage);
    Result.ChapterFirst=(Result.ChapterFirst/Result.ChapterCapacity)*Result.ChapterCapacity;
    const int32 SelectedChapter=Chapters.IndexOfByKey(Selected);
    if(SelectedChapter!=INDEX_NONE&&(SelectedChapter<Result.ChapterFirst||SelectedChapter>=Result.ChapterFirst+Result.ChapterCapacity))
        Result.ChapterFirst=(SelectedChapter/Result.ChapterCapacity)*Result.ChapterCapacity;
    const int32 Count=FMath::Min(Result.ChapterCapacity,Chapters.Num()-Result.ChapterFirst);
    const float Width=(Available-FMath::Max(0,Count-1)*Gap)/FMath::Max(1,Count);
    for(int32 I=0;I<Count;++I)
    {
        X=980.f+I*(Width+Gap);
        Result.Tabs.Add({Chapters[Result.ChapterFirst+I],FBox2D(FVector2D(X,192),FVector2D(X+Width,238))});
    }
    Result.bPrevious=Result.ChapterFirst>0;Result.bNext=Result.ChapterFirst+Count<Chapters.Num();return Result;
}
}
