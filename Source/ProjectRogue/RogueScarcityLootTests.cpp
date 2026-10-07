#if WITH_DEV_AUTOMATION_TESTS
#include "RogueLootScarcity.h"
#include "RogueGameMode.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityLootTest,"ProjectRogue.Scarcity.LootRatesAndDensity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityLootTest::RunTest(const FString& Parameters)
{
    const auto* Defaults=GetDefault<ARogueGameMode>();
    TestEqual(TEXT("Ordinary defaults follow scarcity policy"),Defaults->LootChance,RogueLootScarcity::OrdinaryGearChance);
    TestEqual(TEXT("Elite defaults follow scarcity policy"),Defaults->EliteLootChance,RogueLootScarcity::EliteGearChance);
    TestEqual(TEXT("Chest defaults follow scarcity policy"),Defaults->ChestGearChance,RogueLootScarcity::ChestGearChance);
    TestEqual(TEXT("Hearts follow the equalized recovery drop policy"),Defaults->HeartDropChance,RogueLootScarcity::HeartChance);
    TestEqual(TEXT("Unmodified magnets and hearts are equally likely"),Defaults->MagnetDropChance,Defaults->HeartDropChance);
    TestTrue(TEXT("Combined ordinary recovery pickup budget is preserved"),FMath::IsNearlyEqual(Defaults->HeartDropChance+Defaults->MagnetDropChance,.0014f));
    for(bool bMajor:{false,true})for(float Density:{1.f,1.5f,3.f})
    {
        const float Heart=RogueLootScarcity::RecoveryDropChance(Defaults->HeartDropChance,bMajor,Density);
        const float Magnet=RogueLootScarcity::RecoveryDropChance(Defaults->MagnetDropChance,bMajor,Density);
        TestEqual(TEXT("Both drop types share elite and density treatment"),Magnet,Heart);
        TestTrue(TEXT("Existing magnet investment remains a real bonus"),FMath::IsNearlyEqual(RogueLootScarcity::RecoveryDropChance(Defaults->MagnetDropChance,bMajor,Density,1.3f),Magnet*1.3f));
    }
    TestEqual(TEXT("Heart restoration amount is unchanged"),Defaults->HeartHealingFraction,.15f);
    for(float Density:{1.f,1.1f,1.5f,2.f})
        TestTrue(TEXT("Higher enemy cadence retains the same expected random loot"),FMath::IsNearlyEqual(RogueLootScarcity::DensityAdjusted(Defaults->LootChance,Density)*Density,Defaults->LootChance));
    // Illustrative paired loot budgets, not played runs: 10k base kills versus
    // 15k Host kills, one Warden and three costly trial/altar rewards each.
    // Asterion awards a Power Scroll and is not counted as guaranteed gear.
    int64 OldTotal=0,OldHostTotal=0,NewTotal=0,HostTotal=0;
    for(int32 Seed=1;Seed<=128;++Seed)
    {
        FRandomStream R(Seed*7919);int32 Before=4,OldHost=4,After=4,Host=4;
        for(int32 Kill=0;Kill<15000;++Kill)
        {
            const float Roll=R.FRand();
            if(Kill<10000){Before+=Roll<.0125f;After+=Roll<Defaults->LootChance;}
            OldHost+=Roll<.0125f;
            Host+=Roll<RogueLootScarcity::DensityAdjusted(Defaults->LootChance,1.5f);
        }
        for(int32 Elite=0;Elite<10;++Elite)
        {const float Roll=R.FRand();Before+=Roll<.45f;OldHost+=Roll<.45f;After+=Roll<Defaults->EliteLootChance;Host+=Roll<Defaults->EliteLootChance;}
        for(int32 Chest=0;Chest<8;++Chest)
        {const float Roll=R.FRand();Before+=Roll<.18f;OldHost+=Roll<.18f;After+=Roll<Defaults->ChestGearChance;Host+=Roll<Defaults->ChestGearChance;}
        for(int32 Trial=0;Trial<4;++Trial)
        {const float Roll=R.FRand();Before+=Roll<.3f;OldHost+=Roll<.3f;After+=Roll<RogueLootScarcity::TrialGearChance;Host+=Roll<RogueLootScarcity::TrialGearChance;}
        OldTotal+=Before;OldHostTotal+=OldHost;NewTotal+=After;HostTotal+=Host;
    }
    const double Ratio=double(NewTotal)/OldTotal,HostRatio=double(HostTotal)/OldHostTotal,HostToBase=double(HostTotal)/NewTotal;
    AddInfo(FString::Printf(TEXT("128 paired loot budgets: basebefore=%lld baseafter=%lld baseratio=%.4f hostbefore=%lld hostafter=%lld hostratio=%.4f newhost/base=%.4f"),OldTotal,NewTotal,Ratio,OldHostTotal,HostTotal,HostRatio,HostToBase));
    TestTrue(TEXT("Random drops plus preserved fixed rewards yield 10-20 percent of former gear"),Ratio>=.10&&Ratio<=.20);
    TestTrue(TEXT("Rank5 density does not flood loot again"),HostRatio>=.10&&HostRatio<=.20);
    TestTrue(TEXT("New Host and base absolute gear budgets remain within five percent"),FMath::Abs(HostToBase-1.0)<=.05);
    TestEqual(TEXT("Named gear has half the former dimensions"),RogueLootScarcity::EquipmentVisualSize(true),63.f);
    TestEqual(TEXT("Other gear has half the former dimensions"),RogueLootScarcity::EquipmentVisualSize(false),58.f);
    return true;
}
#endif
