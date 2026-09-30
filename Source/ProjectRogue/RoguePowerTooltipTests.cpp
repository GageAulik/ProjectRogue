#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerTooltip.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerTooltipPlacementTest,"ProjectRogue.UI.PowerHoverStaysOnScreen",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerTooltipPlacementTest::RunTest(const FString& Parameters)
{
    for(const FVector2D Point:{FVector2D(0,0),FVector2D(1400,0),FVector2D(0,850),FVector2D(1400,850),FVector2D(92,473)})
        for(const FVector2D Size:{FVector2D(460,450),FVector2D(560,820),FVector2D(2500,1900)})
        {
            const auto Bounds=RoguePowerTooltip::Place(FBox2D(Point,Point+FVector2D(40,40)),Size);
            TestTrue(TEXT("Both ordinary and enlarged panels retain a screen margin at every corner"),Bounds.Min.X>=20&&Bounds.Min.Y>=20&&Bounds.Max.X<=1420&&Bounds.Max.Y<=880);
        }
    const FBox2D Source(FVector2D(1200,500),FVector2D(1258,558));
    TestTrue(TEXT("A right-side icon opens its tooltip to the left"),RoguePowerTooltip::Place(Source,FVector2D(460,400)).Max.X<Source.Min.X);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerTooltipLiveTest,"ProjectRogue.UI.PowerHoverUsesLiveOwnedEffects",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerTooltipLiveTest::RunTest(const FString& Parameters)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Game=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();Game->Hero=Hero;
    Game->Progression=URogueProgression::CreateTransientProfile(Instance);Game->Phase=ERoguePhase::Preparation;Game->Progression->SelectCharacter(TEXT("Hecate"));Game->StartRun();
    auto* Powers=Game->Divinity.Get();Game->Level=18;
    const auto Acquire=[&](FName Id,int32 Count)
    {
        const int32 Index=Powers->FindPower(Id);
        for(int32 I=0;I<Count;++I)
        {
            Powers->GenerateChoices(Powers->GetCategory(Id)==ERoguePowerCategory::Power&&Powers->GetRank(Id)==0?ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp);
            Game->Phase=ERoguePhase::ChoosingBoon;Game->BoonChoices={Index};Game->BoonChoiceRarities={ERogueRarity::Rare};
            TestTrue(TEXT("Tooltip fixture acquires through real rules"),Powers->AcquireChoice(0));
        }
    };
    Acquire(TEXT("EmberFan"),2);Acquire(TEXT("Aegis"),2);Acquire(TEXT("Staff.RunicFocus"),1);Hero->RefreshStats();
    const auto Ranks=Game->BoonRanks;const auto Rarities=Game->BoonRarities;const int32 Count=Powers->GetAcquiredPowerCount();
    auto Power=RoguePowerTooltip::Describe(Game,TEXT("EmberFan"));
    TestTrue(TEXT("Owned tooltip retains exact live description"),Power.SearchableText().Contains(Powers->DescribePower(Powers->FindPower(TEXT("EmberFan")))));
    TestTrue(TEXT("Real owned rarity and rank are visible"),Power.Metadata.Contains(TEXT("Rare"))&&Power.Metadata.Contains(TEXT("Rank 2")));
    const auto Passives=RoguePowerTooltip::Describe(Game,TEXT("Overview.Passives"));
    TestTrue(TEXT("Passive summary includes real effects without counting an acquired power"),Passives.Sections.Num()==1&&Passives.SearchableText().Contains(Powers->DescribePower(Powers->FindPower(TEXT("Aegis")))));
    const auto Weapon=RoguePowerTooltip::Describe(Game,TEXT("Weapon.Staff"));
    TestTrue(TEXT("Free weapon includes its actual attack and learned upgrade effect"),Weapon.Metadata.Contains(TEXT("Does not use a power slot"))&&Weapon.SearchableText().Contains(Hero->GetPrimaryAttackDescription())&&Weapon.SearchableText().Contains(Powers->DescribePower(Powers->FindPower(TEXT("Staff.RunicFocus")))));
    TestTrue(TEXT("An unowned power cannot leak into the owned hover model"),RoguePowerTooltip::Describe(Game,TEXT("MoonScythe")).Title.IsEmpty());
    TestTrue(TEXT("All hover reads leave build ownership and rarity unchanged"),Ranks==Game->BoonRanks&&Rarities==Game->BoonRarities&&Count==Powers->GetAcquiredPowerCount());
    Acquire(TEXT("EmberFan"),1);const auto Upgraded=RoguePowerTooltip::Describe(Game,TEXT("EmberFan"));
    TestTrue(TEXT("A subsequent rank is reflected without a stale cached effect"),Upgraded.Metadata.Contains(TEXT("Rank 3"))&&Upgraded.SearchableText()!=Power.SearchableText());
    Acquire(TEXT("GlacialTrail"),1);
    // A prior saved mastery choice retains its identity after its parent moves
    // to passives; inspection includes the child without counting it twice.
    Game->BoonRanks[Powers->FindPower(TEXT("PowerMight.GlacialTrail"))]=1;
    const auto DodgePassives=RoguePowerTooltip::Describe(Game,TEXT("Overview.Passives"));
    TestTrue(TEXT("Passive summary includes its preserved attached mastery"),DodgePassives.SearchableText().Contains(TEXT("Glacial Trail: Potency"))&&DodgePassives.SearchableText().Contains(TEXT("Passive Upgrade")));
    TestTrue(TEXT("Attached passive mastery does not inflate the learned passive count"),DodgePassives.Metadata.StartsWith(TEXT("2 learned")));
    World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    return true;
}
#endif
