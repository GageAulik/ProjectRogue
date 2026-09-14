#if WITH_DEV_AUTOMATION_TESTS

#include "RogueExperience.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperienceDistributionTest,"ProjectRogue.Progression.ExperienceTierDistribution",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperienceDistributionTest::RunTest(const FString& Parameters)
{
    const auto& Tiers=RogueExperience::GetTiers();
    TestEqual(TEXT("Five visibly distinct experience tiers"),Tiers.Num(),5);
    for(int32 Index=0;Index<Tiers.Num();++Index)
    {
        TestEqual(TEXT("Each exact drop value resolves to its own appearance"),RogueExperience::TierIndexForAmount(Tiers[Index].Amount),Index);
        const FIntRect& Region=Tiers[Index].SourceRect;
        TestTrue(TEXT("Measured art region is positive and within the unchanged source image"),Region.Min.X>=0&&Region.Min.Y>=0&&Region.Width()>0&&Region.Height()>0&&Region.Max.X<=RogueExperience::ArtWidth&&Region.Max.Y<=RogueExperience::ArtHeight);
        if(Index>0)
        {
            TestTrue(TEXT("Higher tier crystals have greater value"),Tiers[Index].Amount>Tiers[Index-1].Amount);
            TestFalse(TEXT("Adjacent tiers have distinct colors"),Tiers[Index].Color.Equals(Tiers[Index-1].Color));
            TestTrue(TEXT("Every XP tier uses the same small model and size"),Region==Tiers[0].SourceRect&&Tiers[Index].Height==Tiers[0].Height&&Tiers[Index].Width==Tiers[0].Width);
        }
    }
    TestEqual(TEXT("Existing two-point world shards retain their value and use the lowest silhouette"),RogueExperience::TierIndexForAmount(2),0);
    TestEqual(TEXT("Existing twelve-point world rewards use the violet tint"),RogueExperience::TierIndexForAmount(12),2);
    TestTrue(TEXT("Ordinary expected XP is explicitly bounded to a 13.05 percent increase"),FMath::IsNearlyEqual(RogueExperience::ExpectedAmount(0),1.1305,1.e-7));
    TestTrue(TEXT("Elite expected XP remains close to the previous twelve points"),FMath::IsNearlyEqual(RogueExperience::ExpectedAmount(4),12.07,1.e-7));
    TestTrue(TEXT("All elite kinds use the same high-value distribution"),RogueExperience::ExpectedAmount(4)==RogueExperience::ExpectedAmount(10) && RogueExperience::ExpectedAmount(10)==RogueExperience::ExpectedAmount(11));
    TestTrue(TEXT("Final boss crystals are restricted to the two highest tiers"),RogueExperience::GetWeights(5)[0].Weight==0 && RogueExperience::GetWeights(5)[1].Weight==0 && RogueExperience::GetWeights(5)[2].Weight==0);
    constexpr int32 Samples=200000;
    for(int32 Kind : {0,4,5})
    {
        FRandomStream Stream(71409+Kind),Repeated(71409+Kind);
        int64 Sum=0;int32 Counts[RogueExperience::TierCount]={};bool Valid=true,Deterministic=true;
        for(int32 Index=0;Index<Samples;++Index)
        {
            const int32 Value=RogueExperience::RollAmount(Stream,Kind);
            Deterministic&=Value==RogueExperience::RollAmount(Repeated,Kind);
            const int32 Tier=RogueExperience::TierIndexForAmount(Value);
            Valid&=Value==Tiers[Tier].Amount; ++Counts[Tier];Sum+=Value;
        }
        TestTrue(TEXT("Seeded drops are repeatable and always belong to the tier table"),Deterministic&&Valid);
        const double Mean=double(Sum)/Samples;
        TestTrue(FString::Printf(TEXT("Sampled kind %d preserves its intended XP budget"),Kind),FMath::Abs(Mean-RogueExperience::ExpectedAmount(Kind))<(Kind==0?.02:.35));
        if(Kind==0) TestTrue(TEXT("Higher ordinary tiers become rarer and crimson never drops ordinarily"),Counts[0]>Counts[1]&&Counts[1]>Counts[2]&&Counts[2]>Counts[3]&&Counts[3]>0&&Counts[4]==0);
        if(Kind==4) TestTrue(TEXT("Elite drops exclude glimmers and can contain the top tier"),Counts[0]==0&&Counts[4]>0&&Counts[2]>Counts[1]);
        AddInfo(FString::Printf(TEXT("XP drop kind %d: %d samples, mean %.4f; tier counts %d/%d/%d/%d/%d"),Kind,Samples,Mean,Counts[0],Counts[1],Counts[2],Counts[3],Counts[4]));
    }
    return true;
}

#endif
