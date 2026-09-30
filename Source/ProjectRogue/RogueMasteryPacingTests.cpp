#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEncounterDirector.h"
#include "RogueWardenPatterns.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMasteryPacingTest,"ProjectRogue.Encounters.MasteryPressureAndReadableBoss",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueMasteryPacingTest::RunTest(const FString& Parameters)
{
    for(int32 Seed:{131071,714,699783456})
    {
        FRandomStream Random(Seed);int32 LaterShots=0,LaterSamples=0,Recoveries=0;
        float OpeningPressure=0.f,ClosingPressure=0.f;
        for(int32 Second=0;Second<900;++Second)
        {
            const auto Beat=RogueEncounterDirector::Evaluate(float(Second),900.f,Seed);
            if(Second<840)
                TestTrue(TEXT("Before the final surge, ambient waves retain their four-enemy group bound"),Beat.GroupSize>=1&&Beat.GroupSize<=4);
            else
            {
                TestTrue(TEXT("The denser final minute requests eight enemies at tenth-second cadence"),Beat.bFinalSurge&&Beat.GroupSize==8&&FMath::IsNearlyEqual(Beat.SpawnInterval,.1f));
                TestFalse(TEXT("The final surge never enters a recovery window"),Beat.bRecovery);
            }
            if(Beat.bRecovery){++Recoveries;TestTrue(TEXT("Recovery retains its one-enemy waves at a bounded interval"),Beat.SpawnInterval>=1.f&&Beat.GroupSize==1);}
            const int32 Kind=RogueEncounterDirector::ChooseAmbientKind(Beat,Random);
            if(Second<90)TestNotEqual(TEXT("No early hostile archers"),Kind,7);
            if(Second>=450&&!Beat.bRecovery){++LaterSamples;if(Kind==2||Kind==7||Kind==8)++LaterShots;}
            if(Second<150)OpeningPressure+=Beat.GroupSize/Beat.SpawnInterval;
            if(Second>=750)ClosingPressure+=Beat.GroupSize/Beat.SpawnInterval;
        }
        TestTrue(TEXT("Closing waves exert materially greater pressure"),ClosingPressure>OpeningPressure*3.f);
        TestEqual(TEXT("Nine earlier recovery windows retain fourteen seconds each"),Recoveries,126);
        TestTrue(TEXT("Late ordinary waves emphasize close threats rather than ranged spam"),LaterShots<float(LaterSamples)*.4f);
    }
    using namespace RogueWardenPatterns;
    TestEqual(TEXT("Phase one now includes the visible spiral pattern"),AttackForBeat(1,3),Spiral);
    for(int32 Phase=1;Phase<=3;++Phase)
        for(int32 Attack:{Tithe,Spiral,AimedBurst})
        {
            int32 Total=0;
            for(int32 Volley=0;Volley<VolleyCount(Attack,Phase);++Volley)
            {
                const auto Pattern=BuildVolley(Attack,Phase,Volley,FVector::ForwardVector,FVector(0,-1,0),3);
                Total+=Pattern.Directions.Num();
                TestTrue(TEXT("Greater pressure preserves visible reaction windows"),WarningDuration(Attack,Phase,Volley)>=.55f);
                TestTrue(TEXT("Every volley remains below warning capacity"),Pattern.Directions.Num()<128);
                if(Attack!=AimedBurst)for(const FVector& Direction:Pattern.Directions)
                    TestTrue(TEXT("Extra difficulty bolts never fill the escape lane"),FVector::DotProduct(Direction,FVector(0,-1,0))<FMath::Cos(FMath::DegreesToRadians(PassageHalfAngle)));
            }
            TestTrue(TEXT("A complete boss sequence remains below projectile capacity"),Total<384);
        }
    return true;
}
#endif
