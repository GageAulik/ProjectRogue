#if WITH_DEV_AUTOMATION_TESTS
#include "RogueTalentLinks.h"
#include "RogueProgression.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTalentLinkClearanceTest,"ProjectRogue.Talents.VisibleConnectionsAvoidNodes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueTalentLinkClearanceTest::RunTest(const FString& Parameters)
{
    const auto& Talents=URogueProgression::GetTalents();
    TSet<FString> Layouts;
    int32 Total=0;
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {
        const auto& Links=RogueTalentLinks::ForCharacter(Character);
        TArray<FString> Occupied;
        int32 Expected=0;
        for(const auto& Talent:Talents)if(Talent.CharacterId==Character)
        {
            Expected+=Talent.PrerequisiteIds.Num();
            const FString Cell=FString::Printf(TEXT("%.0f,%.0f"),Talent.GraphPosition.X,Talent.GraphPosition.Y);
            TestFalse(TEXT("Fixed character layout never overlaps two nodes"),Occupied.Contains(Cell));Occupied.Add(Cell);
        }
        Occupied.Sort();const FString Layout=FString::Join(Occupied,TEXT(";"));
        TestFalse(TEXT("Each character has a distinct occupied-cell silhouette"),Layouts.Contains(Layout));Layouts.Add(Layout);
        TestEqual(TEXT("Character has four explicit mandatory arrows"),Expected,4);
        TestEqual(TEXT("Only mandatory prerequisites produce visible arrows"),Links.Num(),Expected);
        for(const auto& Link:Links)
        {
            ++Total;
            if(!TestTrue(TEXT("Arrow points resolve to this character's valid talents"),Talents.IsValidIndex(Link.Parent)&&Talents.IsValidIndex(Link.Child)))continue;
            const auto& Source=Talents[Link.Parent];const auto& Target=Talents[Link.Child];
            TestTrue(TEXT("Arrows connect one character and move across one vacant row"),Source.CharacterId==Character&&Target.CharacterId==Character&&Target.Tier==Source.Tier+2);
            TestTrue(TEXT("Arrow source is an actual mandatory prerequisite"),Target.PrerequisiteIds.Contains(Source.Id));
            if(!TestEqual(TEXT("A single arrow has two endpoints and no routed rails"),Link.Points.Num(),2))continue;
            const FVector2D Parent=Source.GraphPosition*.5,Child=Target.GraphPosition*.5;
            TestTrue(TEXT("Arrow ports follow the source and target frame edges"),Link.Points[0].Equals(Parent+FVector2D(0,30),.01)&&Link.Points[1].Equals(Child-FVector2D(0,30),.01));
            TestTrue(TEXT("Arrow is strictly vertical and points downward"),FMath::IsNearlyEqual(Link.Points[0].X,Link.Points[1].X)&&Link.Points[1].Y>Link.Points[0].Y);
            const FVector2D Min(Link.Points[0].X-RogueTalentLinks::ArrowHalfWidth,Link.Points[0].Y+RogueTalentLinks::ArrowTopInset);
            const FVector2D Max(Link.Points[1].X+RogueTalentLinks::ArrowHalfWidth,Link.Points[1].Y-RogueTalentLinks::ArrowBottomInset);
            TestTrue(TEXT("Gap has room for a clearly visible filled arrow"),Max.Y-Min.Y>=48&&Max.X-Min.X>=24);
            for(const auto& Node:Talents)if(Node.CharacterId==Character)
            {
                const FVector2D Center=Node.GraphPosition*.5;
                // Include the six-pixel rank plaque extension beneath every icon,
                // including the arrow's own source and destination.
                const FVector2D Low=Center-FVector2D(30,30),High=Center+FVector2D(30,36);
                const bool Overlap=Min.X<High.X&&Max.X>Low.X&&Min.Y<High.Y&&Max.Y>Low.Y;
                if(Overlap)AddError(FString::Printf(TEXT("Arrow %s -> %s intrudes on %s or its rank plaque"),*Source.Id.ToString(),*Target.Id.ToString(),*Node.Id.ToString()));
            }
        }
    }
    TestEqual(TEXT("All four different layouts were checked"),Layouts.Num(),4);
    TestEqual(TEXT("Sixteen sparse arrows replace the former routed connections"),Total,16);
    return true;
}
#endif
