#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueWorldInteraction.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFruitTreeTest,"ProjectRogue.World.FruitTreeCostsLevelsAndRunLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueFruitTreeTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Mode||!Hero||!Arena)return false;
    Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Hero=Hero;
    Mode->Progression->SelectCharacter(TEXT("Hecate"));Mode->StartRun();
    TestFalse(TEXT("Fruit regression uses an explicitly transient profile"),Mode->Progression->IsPersistentProfile());
    auto* Expedition=Mode->Expedition.Get();
    auto Restart=[&]
    {
        if(Mode->Phase==ERoguePhase::Interacting)Mode->CancelWorldInteraction();
        if(Mode->Phase==ERoguePhase::Playing||Mode->Phase==ERoguePhase::ChoosingBoon)Mode->EndRun(false);
        Mode->ReturnToPreparation();Mode->StartRun();
    };
    auto OpenTree=[&](FIntPoint Key=FIntPoint(-1,0))
    {
        ERogueWorldSite Kind;FVector Relative;
        if(!URogueExpedition::DescribeSite(Key,Kind,Relative)||Kind!=ERogueWorldSite::FruitTree)return false;
        Hero->SetActorLocation(FVector(double(Key.X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
            double(Key.Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0)+Relative);
        Arena->RefreshStreaming(Hero->GetActorLocation(),true);Expedition->RefreshPresentation();Mode->InteractWorld();
        return Mode->HasRunInteractionChoice()&&Mode->GetRunInteractionChoices().Num()==2;
    };
    if(!TestTrue(TEXT("The first map streams a Fruit Tree with exactly two real offerings"),OpenTree()))return false;
    TestEqual(TEXT("The fruit describes one signed run level"),Mode->GetRunInteractionChoices()[0].Description,FString(TEXT("-10 Life: Grants +1 Level.")));
    auto* Tree=Expedition->GetFocusedSite(); // Focus getter is intentionally unavailable while interacting.
    for(TActorIterator<ARogueWorldInteractable> It(World);It;++It)
        if(It->Kind==ERogueWorldSite::FruitTree&&It->SiteId==FIntPoint(-1,0)&&!It->IsActorBeingDestroyed()){Tree=*It;break;}
    if(!TestNotNull(TEXT("Tree has a streamed production actor"),Tree))return false;
    const int32 Used=Expedition->GetUsedSiteCount();
    for(float Health:{0.f,9.9f,10.f})
    {
        Hero->Health=Health;const auto Choices=Mode->GetRunInteractionChoices();
        TestTrue(TEXT("The sacrifice is disabled unless it leaves the player alive"),Choices.Num()==2&&!Choices[0].bAvailable&&Choices[1].bAvailable);
        Mode->ChooseWorldInteraction(0);
        TestTrue(TEXT("A stale unaffordable click costs nothing and leaves the tree unused"),Hero->Health==Health&&Expedition->GetUsedSiteCount()==Used&&Mode->HasRunInteractionChoice());
    }
    Mode->ChooseWorldInteraction(999);TestEqual(TEXT("Unknown choice IDs cannot consume the site"),Expedition->GetUsedSiteCount(),Used);
    Mode->CancelWorldInteraction();TestEqual(TEXT("Canceling does not consume either offering"),Expedition->GetFruitChoicesTaken(),0);
    Hero->Health=70.f;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("RimeWard"))]=1;
    Mode->Divinity->Tick(Mode->Divinity->GetRimeWardRechargeDuration()+.01f);
    TestTrue(TEXT("The sacrifice fixture begins with a real ready ward"),Mode->Divinity->IsRimeWardReady());
    Hero->TryDodge();TestTrue(TEXT("The fixture also has actual dodge invulnerability"),Hero->IsInvulnerable());
    Mode->Experience=3;Hero->Stats.ExperienceMultiplier=2.f;Mode->AddExperience(1);
    const int64 XP=Mode->Experience;
    const int32 Level=Mode->Level,RunObols=Mode->RunObols,Obols=Mode->Progression->Obols;
    const int64 CharacterXP=Mode->Progression->GetCharacterExperience();
    const int32 OwnedPowers=Mode->Divinity->GetAcquiredPowerIds().Num();
    if(!TestTrue(TEXT("The unused tree can be reopened"),OpenTree()))return false;
    Mode->ChooseWorldInteraction(0);
    TestTrue(TEXT("Picking fruit sacrifices exactly 10 Life despite dodge and ward protection"),Hero->Health==60.f&&Mode->Divinity->IsRimeWardReady());
    TestTrue(TEXT("The first bonus level opens its normal divine choice"),Mode->Phase==ERoguePhase::ChoosingBoon&&Mode->Level==Level+1&&!Mode->BoonChoices.IsEmpty());
    TestTrue(TEXT("The tree is consumed before any repeated callback"),Tree->bConsumed&&Expedition->GetFruitPickedCount()==1&&Expedition->GetUsedSiteCount()==Used+1);
    Mode->ChooseWorldInteraction(0);Mode->ChooseWorldInteraction(1);
    TestTrue(TEXT("Repeated pane callbacks cannot double spend health or award both outcomes"),Hero->Health==60.f&&Expedition->GetFruitChoicesTaken()==1);
    int32 ChoicesResolved=0;
    while(Mode->Phase==ERoguePhase::ChoosingBoon&&ChoicesResolved<8){Mode->ChooseBoon(0);++ChoicesResolved;}
    TestTrue(TEXT("Fruit resolves exactly one ordinary level-up choice"),ChoicesResolved==1&&Mode->Level==Level+1&&Mode->Phase==ERoguePhase::Playing);
    TestEqual(TEXT("The fruit's level and chosen upgrade never restore Life"),Hero->Health,60.f);
    TestEqual(TEXT("A fruit level cannot acquire an independent power"),Mode->Divinity->GetAcquiredPowerIds().Num(),OwnedPowers);
    TestEqual(TEXT("Granted levels preserve stored pickup XP"),Mode->Experience,XP);
    Hero->Stats.ExperienceMultiplier=2.f;Mode->AddExperience(1);
    TestEqual(TEXT("Granted levels preserve the fractional XP remainder too"),Mode->Experience,XP+2);
    TestTrue(TEXT("Fruit costs neither kind of obol and cannot grant permanent character XP"),Mode->RunObols==RunObols&&Mode->Progression->Obols==Obols&&Mode->Progression->GetCharacterExperience()==CharacterXP);

    Hero->SetActorLocation(FVector(18000,-18000,0));Arena->RefreshStreaming(Hero->GetActorLocation(),true);Expedition->RefreshPresentation();
    TestFalse(TEXT("Reloading a consumed tree cannot reopen either offering"),OpenTree());
    Restart();Expedition=Mode->Expedition.Get();
    const float BaseMax=Hero->Stats.MaxHealth;Hero->Health=BaseMax*.5f;
    const float Current=Hero->Health;const int32 ResistLevel=Mode->Level;
    if(!TestTrue(TEXT("A new run resets the tree's one-use state"),OpenTree()))return false;
    Mode->ChooseWorldInteraction(1);
    TestTrue(TEXT("Resisting adds exactly 20 run maximum health and no current health"),FMath::IsNearlyEqual(Hero->Stats.MaxHealth,BaseMax+20.f)&&Hero->Health==Current);
    TestTrue(TEXT("Resisting does not grant run levels or open a divine choice"),Mode->Level==ResistLevel&&Mode->Phase==ERoguePhase::Playing&&Expedition->GetFruitResistedCount()==1);
    Hero->RefreshStats();Hero->RefreshStats();
    TestTrue(TEXT("Stat refreshes cannot stack the same reward again"),FMath::IsNearlyEqual(Hero->Stats.MaxHealth,BaseMax+20.f)&&Hero->Health==Current);
    Restart();
    TestTrue(TEXT("The next run removes Fruit Tree health bonuses and counters"),FMath::IsNearlyEqual(Hero->Stats.MaxHealth,BaseMax)&&Expedition->GetFruitChoicesTaken()==0);
    Hero->Health=10.25f;if(!OpenTree())return false;Mode->ChooseWorldInteraction(0);
    TestTrue(TEXT("A valid near-lethal sacrifice leaves the exact positive remainder"),FMath::IsNearlyEqual(Hero->Health,.25f));
    Restart();Mode->AddExperience(1);
    TestTrue(TEXT("Leaving before the choice resolves clears the bonus level state"),Mode->Level==1&&Mode->Phase==ERoguePhase::Playing);
    return true;
}
#endif
