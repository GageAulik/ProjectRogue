#if WITH_DEV_AUTOMATION_TESTS
#include "RogueKeywords.h"
#include "RogueHUD.h"
#include "RoguePlayerController.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueKeywordCatalogTest,"ProjectRogue.UI.KeywordMatchingContextAndHistory",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueKeywordCatalogTest::RunTest(const FString& Parameters)
{
    TSet<FName> Seen;
    for(const auto& Entry:RogueKeywords::Catalog())
    {
        TestTrue(TEXT("Every term has a stable unique ID and readable definition"),!Entry.Id.IsNone()&&!Seen.Contains(Entry.Id)&&!Entry.Name.IsEmpty()&&!Entry.Description.IsEmpty());Seen.Add(Entry.Id);
    }
    const auto Matches=RogueKeywords::Match(TEXT("BASIC ATTACK RANGE +12%; attack speed +6%; summon attack speed +8%; critical hit chance +2%."));
    TestEqual(TEXT("Longest names win over contained shorter terms"),Matches.Num(),4);
    if(Matches.Num()==4)
    {TestEqual(TEXT("Range keeps its specific meaning"),Matches[0].Id,FName(TEXT("AttackRange")));TestEqual(TEXT("Summon speed stays separate"),Matches[2].Id,FName(TEXT("SummonSpeed")));}
    TestEqual(TEXT("Partial words are not links"),RogueKeywords::Match(TEXT("dodgeball healthful rarityish xobols" )).Num(),0);
    const auto Plural=RogueKeywords::Match(TEXT("2 arrows"));
    TestTrue(TEXT("Plural arrows resolve to projectile definition"),Plural.Num()==1&&Plural[0].Id==TEXT("Projectile"));
    const auto Strength=RogueKeywords::Match(TEXT("+12 Strength"));
    TestTrue(TEXT("Strength bonuses have a linkable canonical definition"),Strength.Num()==1&&Strength[0].Id==TEXT("Strength")&&RogueKeywords::Describe(TEXT("Strength"),ERogueWeapon::Sword).Contains(TEXT("basic attack damage")));
    const FString Melee=RogueKeywords::Describe(TEXT("Pierce"),ERogueWeapon::Sword),Ranged=RogueKeywords::Describe(TEXT("Pierce"),ERogueWeapon::Bow);
    TestTrue(TEXT("Saved legacy piercing explains actual melee conversion"),Melee.Contains(TEXT("basic attack damage"))&&Melee.Contains(TEXT("every enemy")));
    TestTrue(TEXT("Ranged context retains actual projectile behavior"),Ranged.Contains(TEXT("continue through"))&&Ranged!=Melee);
    FRogueKeywordHistory History;
    TestFalse(TEXT("Unknown terms cannot enter navigation"),History.Open(TEXT("Missing")));
    TestTrue(TEXT("Source term opens"),History.Open(TEXT("Stamina")));
    TestTrue(TEXT("Related term opens a child"),History.Open(TEXT("DodgeRecharge")));
    TestFalse(TEXT("Clicking current term cannot duplicate depth"),History.Open(TEXT("DodgeRecharge")));
    TestEqual(TEXT("Nested depth stays exact"),History.Entries.Num(),2);
    TestTrue(TEXT("Back closes deepest first"),History.Back());TestEqual(TEXT("Parent restored"),History.Current(),FName(TEXT("Stamina")));
    History.Open(TEXT("DodgeCharge"));History.Open(TEXT("Stamina"));TestEqual(TEXT("A cycle returns to its ancestor"),History.Entries.Num(),1);
    for(const auto& Entry:RogueKeywords::Catalog())History.Open(Entry.Id);
    TestEqual(TEXT("Arbitrary exploration has bounded history"),History.Entries.Num(),12);
    History.Reset();TestTrue(TEXT("Release clears every nested definition"),History.Current().IsNone()&&History.Entries.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueKeywordInputTest,"ProjectRogue.UI.KeywordInspectionBlocksTransactionsAndClears",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueKeywordInputTest::RunTest(const FString& Parameters)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated world"),World))return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* PC=World->SpawnActor<ARoguePlayerController>();
    FActorSpawnParameters Spawn;Spawn.Owner=PC;auto* HUD=World->SpawnActor<ARogueHUD>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    World->InitializeActorsForPlay(FURL());
    if(!TestNotNull(TEXT("Test HUD owns its controller"),HUD->GetOwningPlayerController()))return false;
    Mode->Progression=URogueProgression::CreateTransientProfile(GI);auto* P=Mode->Progression.Get();P->Obols=5000;
    Mode->Phase=ERoguePhase::Preparation;Mode->bInSanctuary=true;Mode->bSanctuaryMenuOpen=true;
    HUD->PreparationTab=2;HUD->SelectedTalent=P->GetActiveTalentIndices()[0];
    FRogueKeywordSource Source;Source.Id=TEXT("Talent");Source.Title=TEXT("A held talent");Source.Text=TEXT("Basic attack damage +6%\nStamina +12");Source.Bounds=FBox2D(FVector2D(944,188),FVector2D(1340,815));
    HUD->LastKeywordSources={Source};HUD->LastKeywordScreen=HUD->KeywordScreenIdentity();
    TestTrue(TEXT("The ordinary talent was affordable before inspection"),P->CanBuyTalent(HUD->SelectedTalent));
    const int32 Obols=P->Obols;const TArray<int32> Ranks=P->TalentRanks;const TArray<FGuid> Equipped=P->Equipped;
    HUD->Pointer=FVector2D(20,20);PC->SetManualAimEnabled(true);HUD->UpdateKeywordInspection(true,true);
    TestTrue(TEXT("ALT over empty space waits without pinning an arbitrary panel"),HUD->IsKeywordInspectionActive()&&!HUD->IsKeywordSourceCaptured()&&HUD->FrozenKeywordSource.Text.IsEmpty()&&HUD->IsKeywordInputBlocked());
    HUD->KeywordSources={Source};HUD->EndKeywordFrame();HUD->Pointer=Source.Bounds.GetCenter();HUD->UpdateKeywordInspection(true,true);
    TestTrue(TEXT("ALT activates a fixed source"),HUD->IsKeywordInspectionActive()&&HUD->FrozenKeywordSource.Text==Source.Text);
    HUD->Pointer=FVector2D(20,20);HUD->UpdateKeywordInspection(true,true);
    TestTrue(TEXT("Moving off the first hovered source keeps it anchored"),HUD->IsKeywordSourceCaptured()&&HUD->FrozenKeywordSource.Text==Source.Text&&HUD->FrozenKeywordSource.Bounds==Source.Bounds);
    HUD->NotifyHitBoxClick(TEXT("LearnTalent"));HUD->HandleTalentClick(TEXT("LearnTalent"),P,false);HUD->HandleGearClick(TEXT("BeginReroll"));HUD->NotifyHitBoxClick(TEXT("Tab1"));
    TestTrue(TEXT("Inspector clicks cannot buy, forge, equip or switch panels"),P->Obols==Obols&&P->TalentRanks==Ranks&&P->Equipped==Equipped&&HUD->PreparationTab==2);
    TestTrue(TEXT("Inspection leaves manual aim enabled"),PC->IsManualAimEnabled());
    HUD->KeywordHitIds.Add(TEXT("Keyword_Stamina_0"),TEXT("Stamina"));HUD->NotifyHitBoxClick(TEXT("Keyword_Stamina_0"));
    HUD->KeywordHitIds.Add(TEXT("Keyword_DodgeRecharge_1"),TEXT("DodgeRecharge"));HUD->NotifyHitBoxClick(TEXT("Keyword_DodgeRecharge_1"));
    TestEqual(TEXT("Actual HUD dispatch opens nested definitions"),HUD->GetKeywordDepth(),2);
    HUD->NotifyHitBoxClick(TEXT("KeywordBack"));TestEqual(TEXT("Back dispatch restores parent"),HUD->GetInspectedKeyword(),FName(TEXT("Stamina")));
    HUD->UpdateKeywordInspection(false,true);HUD->NotifyHitBoxClick(TEXT("LearnTalent"));
    TestTrue(TEXT("ALT release closes definitions and consumes its click"),!HUD->IsKeywordInspectionActive()&&HUD->GetKeywordDepth()==0&&P->TalentRanks==Ranks);
    HUD->UpdateKeywordInspection(false,true);HUD->UpdateKeywordInspection(false,true);
    TestFalse(TEXT("Released mouse drains before ordinary input resumes"),HUD->IsKeywordInputBlocked());
    HUD->Pointer=Source.Bounds.GetCenter();HUD->UpdateKeywordInspection(true,true);HUD->UpdateKeywordInspection(true,false);
    TestFalse(TEXT("Losing focus clears the held source"),HUD->IsKeywordInspectionActive());
    HUD->UpdateKeywordInspection(true,true);TestFalse(TEXT("Focus return cannot reopen a held key"),HUD->IsKeywordInspectionActive());
    HUD->UpdateKeywordInspection(false,true);HUD->UpdateKeywordInspection(false,true);
    HUD->UpdateKeywordInspection(true,true);Mode->bSanctuaryMenuOpen=false;HUD->BeginKeywordFrame();
    TestFalse(TEXT("Closing the source screen clears inspection"),HUD->IsKeywordInspectionActive());
    TestFalse(TEXT("No real save slot was opened or created"),P->IsPersistentProfile());
    return true;
}
#endif
