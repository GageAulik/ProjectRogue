#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSoulHarvest.h"
#include "RogueHero.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueSoulHarvestBalanceTests
{
struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Phase=ERoguePhase::Preparation;
        Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();Mode->MaximumEnemies=0;Clear();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Clear()
    {
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Divinity->Reset();Mode->Summons->Reset();Mode->Hero->Stats=FRogueStats();
        Mode->Level=20;Mode->bInSanctuary=false;Mode->bRunOverviewOpen=false;Mode->Phase=ERoguePhase::Playing;
    }
    void Give(FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {
        const int32 Index=URogueDivinity::FindPower(Id);Mode->BoonRanks[Index]=Rank;Mode->BoonRarities[Index]=Rarity;
    }
    void Kills(int32 Count)
    {
        // This unit fixture exercises the callback boundary. The paired combat
        // audit separately verifies actual enemy deaths feeding the same path.
        for(int32 I=0;I<Count;++I)Mode->Divinity->OnEnemyKilled(FVector::ZeroVector,false,false,false);
    }
    int32 Count(FName Source) const
    {
        int32 Total=0;for(ARogueSummon* Ally:Mode->Summons->GetPool())
            if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==Source)++Total;
        return Total;
    }
    ARogueSummon* FirstSpirit() const
    {
        for(ARogueSummon* Ally:Mode->Summons->GetPool())
            if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==TEXT("SoulHarvest"))return Ally;
        return nullptr;
    }
    void Tick(float Dt)
    {
        Mode->Divinity->Tick(Dt);Mode->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
        for(ARogueSummon* Ally:Mode->Summons->GetPool())if(IsValid(Ally))Ally->Tick(Dt);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSoulHarvestRecruitmentTest,"ProjectRogue.Evolutions.SoulHarvestRecruitmentAndLifetime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSoulHarvestRecruitmentTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    RogueSoulHarvestBalanceTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    W.Give(TEXT("SoulHarvest"),3);W.Kills(5);
    TestEqual(TEXT("Five kills cannot create a soul"),D->GetSoulCount(),0);
    W.Kills(1);TestEqual(TEXT("The sixth kill creates the first soul"),D->GetSoulCount(),1);
    W.Kills(6000);TestEqual(TEXT("A dense kill burst stores only two groups of souls"),D->GetSoulCount(),8);
    W.Tick(0.f);
    TestEqual(TEXT("A funded group immediately raises all three rank-earned spirits"),W.Count(TEXT("SoulHarvest")),3);
    TestEqual(TEXT("One group consumes exactly four stored souls"),D->GetSoulCount(),4);
    auto* Spirit=W.FirstSpirit();if(!TestNotNull(TEXT("Recruitment produces a live summon"),Spirit))return false;
    const float InitialLifetime=Spirit->GetRemainingLifetime();
    W.Kills(6000);for(int32 I=0;I<5;++I)W.Tick(0.f);
    TestEqual(TEXT("More deaths and same-frame updates cannot bypass recruitment recovery"),W.Count(TEXT("SoulHarvest")),3);
    W.Mode->Phase=ERoguePhase::Paused;W.Tick(20.f);W.Mode->Phase=ERoguePhase::Playing;
    TestTrue(TEXT("A pause freezes the spirit lifetime"),FMath::IsNearlyEqual(Spirit->GetRemainingLifetime(),InitialLifetime));
    W.Tick(1.9f);TestEqual(TEXT("A second group waits through its recovery"),W.Count(TEXT("SoulHarvest")),3);
    W.Tick(.11f);TestEqual(TEXT("The reserved second group arrives after recovery"),W.Count(TEXT("SoulHarvest")),6);

    const float PreviousCadence=D->GetPowerCadenceSeconds(TEXT("SoulHarvest"));
    const float RecruitmentRemaining=D->GetCooldownRemaining(TEXT("SoulHarvestRecruitment"));
    D->GenerateChoices(ERogueChoiceSource::LevelUp);W.Mode->Phase=ERoguePhase::ChoosingBoon;
    W.Mode->BoonChoices={D->FindPower(TEXT("PowerUpgrade.SoulHarvest.Strength"))};W.Mode->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("An ordinary owned-power damage upgrade is a legal acquisition"),D->AcquireChoice(0));
    W.Mode->Phase=ERoguePhase::Playing;
    TestTrue(TEXT("A damage upgrade still accelerates the spirits' offensive cadence"),D->GetPowerCadenceSeconds(TEXT("SoulHarvest"))<PreviousCadence);
    TestTrue(TEXT("Offensive cadence never shortens the separate recruitment interval"),
        FMath::IsNearlyEqual(D->GetCooldownRemaining(TEXT("SoulHarvestRecruitment")),RecruitmentRemaining));
    const float RemainingFraction=Spirit->GetRemainingLifetime()/Spirit->GetFullDuration();
    W.Give(TEXT("PowerReach.SoulHarvest"),1,ERogueRarity::Legendary);W.Mode->Hero->Stats.SummonDurationMultiplier=2.f;
    W.Mode->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Source reach and owner duration investments retain the temporary host longer"),Spirit->GetFullDuration()>InitialLifetime*2.f);
    TestTrue(TEXT("A live duration upgrade preserves elapsed lifetime rather than fully refreshing the spirit"),
        FMath::IsNearlyEqual(Spirit->GetRemainingLifetime()/Spirit->GetFullDuration(),RemainingFraction,.0001f));
    const float Once=Spirit->GetRemainingLifetime();W.Mode->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Repeated unchanged source refresh grants no extra life"),FMath::IsNearlyEqual(Spirit->GetRemainingLifetime(),Once,.0001f));
    Spirit->Tick(Once+.1f);TestFalse(TEXT("A refreshed temporary spirit still actually expires"),Spirit->IsActive());

    W.Clear();W.Give(TEXT("SoulHarvest"),3);W.Give(TEXT("PowerReach.SoulHarvest"),1,ERogueRarity::Legendary);
    W.Mode->Hero->Stats.SummonDurationMultiplier=2.f;
    FRogueSummonRequest Other;Other.SourceId=TEXT("Audit.UnrelatedHost");Other.Kind=ERogueSummonKind::Ghost;Other.Duration=120.f;
    TestEqual(TEXT("An unrelated source keeps its full burst admission"),W.Mode->Summons->SummonBurst(Other,32),32);
    int32 Peak=0,Halfway=0;
    for(int32 Frame=0;Frame<600;++Frame)
    {
        W.Kills(100);W.Tick(.1f);Peak=FMath::Max(Peak,W.Count(TEXT("SoulHarvest")));
        if(Frame==299)Halfway=W.Count(TEXT("SoulHarvest"));
    }
    TestTrue(TEXT("Sustained extreme kill feedback leaves a substantial but finite temporary host"),Peak>=30&&Peak<=48);
    TestTrue(TEXT("After a full lifetime, the host turns over instead of growing with all previous kills"),
        FMath::Abs(W.Count(TEXT("SoulHarvest"))-Halfway)<=6);
    TestEqual(TEXT("Harvest reserve never caps or replaces another source's summons"),W.Count(Other.SourceId),32);
    TestTrue(TEXT("The kill burst cannot leave an unbounded queue of banked souls"),D->GetSoulCount()<=8);
    W.Clear();TestEqual(TEXT("Run reset consumes no old reserve in the next run"),D->GetSoulCount(),0);
    TestEqual(TEXT("Run reset clears all previous temporary and unrelated summons"),W.Mode->Summons->GetSnapshot().ActiveCount,0);
    W.Give(TEXT("SoulHarvest"),3);W.Kills(24);W.Tick(0.f);
    TestEqual(TEXT("Recruitment recovery resets for the next run"),W.Count(TEXT("SoulHarvest")),3);
    return true;
}
#endif
