#if WITH_DEV_AUTOMATION_TESTS
#include "RogueQuestNavigation.h"
#include "RogueQuests.h"
#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"

namespace RogueQuestNavigationTests
{
TArray<FRogueQuestCategoryDefinition> Expanded()
{
    auto Definitions=RogueQuestNavigation::Categories();
    const TCHAR* Numerals[]={TEXT("IV"),TEXT("V"),TEXT("VI"),TEXT("VII")};
    for(int32 I=0;I<4;++I)
        Definitions.Add({FName(*FString::Printf(TEXT("Audit.Chapter%d"),I+4)),I+10,ERogueQuestCategoryGroup::Chapter,I+4,
            FString::Printf(TEXT("Chapter %s"),Numerals[I]),TEXT("Temporary navigation fixture"),NAME_None});
    return Definitions;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestCategoryIdentityTest,"ProjectRogue.Quests.Navigation.StableIdentitiesAndVisibleOrder",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestCategoryIdentityTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestNavigation;
    const auto& Definitions=Categories();const TArray<int32> Expected={1,2,3,4,5,0,6,7};
    TestTrue(TEXT("Character-first order preserves every original catalog key"),Ordered(Definitions)==Expected);
    TestEqual(TEXT("Keiana retains her code/save identity"),Find(Definitions,4)->CharacterId,FName(TEXT("StyxWolf")));
    TestEqual(TEXT("Shores retains category zero"),Find(Definitions,0)->Id,FName(TEXT("Chapter.ShoresOfStyx")));
    TestEqual(TEXT("Ashen Dunes retains category six"),Find(Definitions,6)->Id,FName(TEXT("Chapter.AshenDunes")));
    TestEqual(TEXT("Mourning Causeway appends category seven"),Find(Definitions,7)->Id,FName(TEXT("Chapter.MourningCauseway")));
    TSet<FName> Ids;TSet<int32> Keys;
    for(const auto& D:Definitions)
    {
        TestEqual(TEXT("Board paging is available only for Mastery"),AllowsBoardPaging(Definitions,D.CategoryIndex),D.Group==ERogueQuestCategoryGroup::Mastery);
        if(D.Group!=ERogueQuestCategoryGroup::Mastery)
            TestEqual(TEXT("Character and chapter achievements stay reachable on their single board"),RogueQuests::BoardCount(D.CategoryIndex),1);
        TestTrue(TEXT("Metadata identities and catalog keys are unique"),!D.Id.IsNone()&&!Ids.Contains(D.Id)&&!Keys.Contains(D.CategoryIndex));
        Ids.Add(D.Id);Keys.Add(D.CategoryIndex);
        TestTrue(TEXT("Every shipped category has its established logical boards"),RogueQuests::BoardCount(D.CategoryIndex)>0);
        TestEqual(TEXT("Catalog character assignment is metadata-driven"),RogueQuests::CategoryCharacter(D.CategoryIndex),D.CharacterId);
    }
    for(const auto& Q:RogueQuests::Catalog())TestTrue(TEXT("No catalog objective loses its category"),Keys.Contains(Q.CategoryIndex));
    auto Reversed=RogueQuestNavigationTests::Expanded();Algo::Reverse(Reversed);
    const TArray<int32> ExpandedExpected={1,2,3,4,5,0,6,7,10,11,12,13};
    TestTrue(TEXT("Numerical chapter presentation order is independent of insertion and sparse saved keys"),Ordered(Reversed)==ExpandedExpected);
    for(int32 I=0;I<ExpandedExpected.Num();++I)
    {
        TestEqual(TEXT("Forward keyboard/controller navigation follows visible order including wrap"),Step(Reversed,ExpandedExpected[I],1),ExpandedExpected[(I+1)%ExpandedExpected.Num()]);
        TestEqual(TEXT("Backward navigation is the reverse visible order"),Step(Reversed,ExpandedExpected[I],-1),ExpandedExpected[(I+ExpandedExpected.Num()-1)%ExpandedExpected.Num()]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestCategoryParsingTest,"ProjectRogue.Quests.Navigation.StrictMultiDigitActions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestCategoryParsingTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestNavigation;const auto Definitions=RogueQuestNavigationTests::Expanded();
    for(int32 Key:Ordered(Definitions))
    {
        int32 Parsed=INDEX_NONE;
        TestTrue(TEXT("Every real tab action resolves its complete catalog key"),ParseAction(Action(Key).ToString(),Definitions,Parsed)&&Parsed==Key);
    }
    for(const TCHAR* Invalid:{TEXT("QuestCategory_"),TEXT("QuestCategory_-1"),TEXT("QuestCategory_+1"),TEXT("QuestCategory_1x"),TEXT("QuestCategory_1_0"),TEXT("QuestCategory_1.0"),TEXT("QuestCategory_ 1"),TEXT("QuestCategory_14"),TEXT("QuestCategory_2147483648"),TEXT("QuestCategory_99999999999999999999"),TEXT("OtherQuestCategory_10")})
    {
        int32 Parsed=42;
        TestFalse(TEXT("Malformed, overflowing or absent category actions are rejected"),ParseAction(Invalid,Definitions,Parsed));
        TestEqual(TEXT("Rejected input cannot partially overwrite category state"),Parsed,42);
    }
    int32 Parsed=INDEX_NONE;
    TestFalse(TEXT("Temporary future categories are not shipped"),ParseAction(TEXT("QuestCategory_10"),Categories(),Parsed));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestCategoryOverflowTest,"ProjectRogue.Quests.Navigation.ChapterOverflowKeepsCharactersAndSelection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestCategoryOverflowTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestNavigation;const auto Expanded=RogueQuestNavigationTests::Expanded();
    for(float Reading:{1.f,1.35f,1.6f})
    {
        const auto Base=Layout(Categories(),1,0,Reading);
        for(int32 Selected:Ordered(Expanded))for(int32 Requested:{-5,0,2,4,100})
        {
            const auto View=Layout(Expanded,Selected,Requested,Reading);
            TestTrue(TEXT("Selected category is visible even after overflow or text size changes"),View.Tabs.ContainsByPredicate([Selected](const auto& Tab){return Tab.CategoryIndex==Selected;}));
            TestTrue(TEXT("Chapter overflow has real readable space"),View.ChapterCapacity>=1&&View.ChapterCapacity<=2);
            for(int32 I=0;I<5;++I)
                TestTrue(TEXT("Character and Mastery tabs do not move or shrink when chapters expand"),View.Tabs[I].CategoryIndex==Base.Tabs[I].CategoryIndex&&View.Tabs[I].Bounds.Min.Equals(Base.Tabs[I].Bounds.Min)&&View.Tabs[I].Bounds.Max.Equals(Base.Tabs[I].Bounds.Max));
            for(int32 I=0;I<View.Tabs.Num();++I)
            {
                const auto& A=View.Tabs[I];
                TestTrue(TEXT("Tabs stay within the logical canvas navigation strip"),A.Bounds.Min.X>=76&&A.Bounds.Max.X<=1364&&A.Bounds.Min.Y==192&&A.Bounds.Max.Y==238);
                if(Find(Expanded,A.CategoryIndex)->Group==ERogueQuestCategoryGroup::Chapter)
                    TestTrue(TEXT("Chapter tabs preserve readable width instead of shrinking to fit six"),A.Bounds.Min.X>=980&&A.Bounds.GetSize().X>=154);
                for(int32 J=I+1;J<View.Tabs.Num();++J)TestFalse(TEXT("Category hit regions never overlap"),A.Bounds.Intersect(View.Tabs[J].Bounds));
            }
            TestEqual(TEXT("Previous overflow control has a reachable page"),View.bPrevious,View.ChapterFirst>0);
            TestEqual(TEXT("Next overflow control has a reachable page"),View.bNext,View.ChapterFirst+View.ChapterCapacity<View.ChapterCount);
        }
    }
    return true;
}
#endif
