#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCombatTextSubsystem.h"
#include "RogueSettings.h"
#include "RogueHero.h"
#include "RogueSummon.h"
#include "RogueGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "HAL/FileManager.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextBufferTest,"ProjectRogue.CombatText.BoundedExactDeltasAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextBufferTest::RunTest(const FString& Parameters)
{
    auto* World=NewObject<UWorld>();auto* Text=NewObject<URogueCombatTextSubsystem>(World);
    const FVector Position(200,400,0);
    Text->Add(Position,0,ERogueCombatTextKind::Healing,false);
    Text->Add(Position,-1,ERogueCombatTextKind::NormalDamage,false);
    Text->Add(Position,std::numeric_limits<float>::quiet_NaN(),ERogueCombatTextKind::NormalDamage,false);
    Text->Add(Position,std::numeric_limits<float>::infinity(),ERogueCombatTextKind::CriticalDamage,false);
    TestEqual(TEXT("Zero, negative and non-finite deltas produce no labels"),Text->GetEvents().Num(),0);
    Text->Add(Position,12.25f,ERogueCombatTextKind::CriticalDamage,false);
    Text->Add(Position,8.f,ERogueCombatTextKind::CriticalDamage,true);
    Text->Add(Position,2.5f,ERogueCombatTextKind::Healing,false);
    TestEqual(TEXT("Critical health and healing create events while shield damage stays hidden"),Text->GetEvents().Num(),2);
    TestEqual(TEXT("Exact raw health delta is retained despite shortened display"),Text->GetEvents()[0].Amount,12.25f);
    TestFalse(TEXT("A critical shield hit creates no critical event"),Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::CriticalDamage&&E.Amount==8.f;}));
    TestTrue(TEXT("Simultaneous feedback receives separate stack positions"),Text->GetEvents()[0].StackOffset!=Text->GetEvents()[1].StackOffset);
    Text->ApplyWorldOffset(FVector(-100,30,0));
    TestTrue(TEXT("World rebasing keeps every event on its hit location"),Text->GetEvents()[0].WorldLocation.Equals(Position+FVector(-100,30,0)));
    for(int32 I=0;I<300;++I)Text->Add(FVector(I*10,0,0),4,ERogueCombatTextKind::NormalDamage,false);
    TestEqual(TEXT("A dense combat burst respects the 96-event memory/draw budget"),Text->GetEvents().Num(),URogueCombatTextSubsystem::MaxEvents);
    TestTrue(TEXT("Ordinary hits do not evict active healing or critical feedback first"),Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::Healing;})&&Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::CriticalDamage;}));
    Text->Clear();
    auto* Recipient=NewObject<UTexture2D>();auto* OtherRecipient=NewObject<UTexture2D>();
    Text->Add(Position,.1f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    Text->Add(Position,.2f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    Text->Add(Position,.4f,ERogueCombatTextKind::NormalDamage,false,OtherRecipient);
    TestEqual(TEXT("Tiny ticks batch only for the same recipient"),Text->GetEvents().Num(),2);
    TestTrue(TEXT("Batched ticks retain their actual summed delta"),FMath::IsNearlyEqual(Text->GetEvents()[0].Amount,.3f));
    Text->Clear();
    for(int32 I=0;I<240;++I)Text->Add(Position,.05f,ERogueCombatTextKind::NormalDamage,true,Recipient);
    Text->Add(Position,8.f,ERogueCombatTextKind::CriticalDamage,true,Recipient);
    TestTrue(TEXT("Repeated bleed-sized and critical shield hits create zero events"),Text->GetEvents().IsEmpty());
    Text->Add(Position,.1f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    Text->Add(Position,.2f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    TestEqual(TEXT("Normal tiny health ticks still batch after hidden shield damage"),Text->GetEvents().Num(),1);
    TestTrue(TEXT("Hidden shield ticks cannot merge into health damage"),FMath::IsNearlyEqual(Text->GetEvents()[0].Amount,.3f));
    TestEqual(TEXT("Damage below half rounds to zero without changing its actual delta"),URogueCombatTextSubsystem::FormatAmount(.49f),FString(TEXT("0")));
    TestEqual(TEXT("Damage at half rounds to the nearest whole number"),URogueCombatTextSubsystem::FormatAmount(.5f),FString(TEXT("1")));
    TestEqual(TEXT("Critical damage follows the same whole-number convention"),URogueCombatTextSubsystem::FormatAmount(2.5f,ERogueCombatTextKind::CriticalDamage),FString(TEXT("3")));
    TestEqual(TEXT("Small healing keeps a readable fractional value"),URogueCombatTextSubsystem::FormatAmount(.25f,ERogueCombatTextKind::Healing),FString(TEXT("0.25")));
    Text->Clear();
    for(int32 I=0;I<8;++I)Text->Add(Position,123.f,I==7?ERogueCombatTextKind::CriticalDamage:ERogueCombatTextKind::NormalDamage,false);
    bool bSeparated=true;
    for(int32 A=0;A<Text->GetEvents().Num();++A)for(int32 B=A+1;B<Text->GetEvents().Num();++B)
    {
        const auto& First=Text->GetEvents()[A];const auto& Second=Text->GetEvents()[B];
        // Three digits occupy 36 pixels; the critical burst adds 18 more. The
        // occupied bounds include a two-pixel dark outline around each label.
        const float HalfWidthA=(A==7?54.f:36.f)*.5f+1.f,HalfWidthB=(B==7?54.f:36.f)*.5f+1.f;
        bSeparated&=FMath::Abs(First.StackOffset.Y-Second.StackOffset.Y)>=18.f||FMath::Abs(First.StackOffset.X-Second.StackOffset.X)>=HalfWidthA+HalfWidthB;
    }
    TestTrue(TEXT("Eight simultaneous three-digit hits, including a critical burst, have non-overlapping pixel bounds"),bSeparated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextPauseTest,"ProjectRogue.CombatText.PauseLifetimeAndImmediateVisibility",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextPauseTest::RunTest(const FString& Parameters)
{
    auto* World=NewObject<UWorld>();auto* Text=NewObject<URogueCombatTextSubsystem>(World);
    auto* Settings=NewObject<URogueSettings>(NewObject<UGameInstance>());
    for(auto Kind:{ERogueCombatTextKind::NormalDamage,ERogueCombatTextKind::CriticalDamage,ERogueCombatTextKind::Healing})Text->Add(FVector::ZeroVector,3,Kind,false);
    Text->Advance(.25f,true,Settings);
    Text->Advance(40.f,false,Settings);
    TestEqual(TEXT("Paused simulation freezes feedback ages"),Text->GetEvents()[0].Age,.25f);
    Settings->SetShowDamageNumbers(false);
    TestFalse(TEXT("Normal damage hides immediately without waiting for another tick"),Text->IsVisible(ERogueCombatTextKind::NormalDamage,Settings));
    TestTrue(TEXT("Critical visibility is independent of normal damage"),Text->IsVisible(ERogueCombatTextKind::CriticalDamage,Settings));
    Text->Advance(0,false,Settings);
    TestEqual(TEXT("Disabling a category also clears its old paused events"),Text->GetEvents().Num(),2);
    Settings->SetShowDamageNumbers(true);
    Text->Advance(0,false,Settings);
    TestEqual(TEXT("Re-enabling cannot resurrect expired/hidden labels"),Text->GetEvents().Num(),2);
    Settings->SetShowCriticalNumbers(false);Text->Advance(0,false,Settings);
    TestEqual(TEXT("Critical switch leaves healing visible"),Text->GetEvents().Num(),1);
    Text->Advance(2.f,true,Settings);
    TestTrue(TEXT("Feedback expires when gameplay resumes"),Text->GetEvents().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextPreferencesTest,"ProjectRogue.CombatText.IndependentSwitchesPersistAndDefaultOn",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextPreferencesTest::RunTest(const FString& Parameters)
{
    auto* Instance=NewObject<UGameInstance>();auto* Settings=NewObject<URogueSettings>(Instance);
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation")/FString::Printf(TEXT("CombatTextPreferences-%s.ini"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    FConfigFile Empty;GConfig->LoadFile(Path,&Empty);
    Settings->bPersistent=true;Settings->PreferencesPath=Path;Settings->Load();
    TestTrue(TEXT("New and old preference files default all combat categories on"),Settings->bShowDamageNumbers&&Settings->bShowCriticalNumbers&&Settings->bShowHealingNumbers);
    Settings->SetShowDamageNumbers(false);Settings->SetShowHealingNumbers(false);
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    auto* Reloaded=NewObject<URogueSettings>(Instance);Reloaded->bPersistent=true;Reloaded->PreferencesPath=Path;Reloaded->Load();
    TestTrue(TEXT("Independent switches survive a real configuration reload"),!Reloaded->bShowDamageNumbers&&Reloaded->bShowCriticalNumbers&&!Reloaded->bShowHealingNumbers);
    Reloaded->SetShowCriticalNumbers(false);Reloaded->RestoreDefaults();
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    auto* Defaults=NewObject<URogueSettings>(Instance);Defaults->bPersistent=true;Defaults->PreferencesPath=Path;Defaults->Load();
    TestTrue(TEXT("Restore defaults persists all three on states"),Defaults->bShowDamageNumbers&&Defaults->bShowCriticalNumbers&&Defaults->bShowHealingNumbers);
    GConfig->UnloadFile(Path);IFileManager::Get().Delete(*Path,false,true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextHealingTest,"ProjectRogue.CombatText.HeroAndAllyShowOnlyActualHealing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextHealingTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Text=World->GetSubsystem<URogueCombatTextSubsystem>();
    auto* Game=World->SpawnActor<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Ally=World->SpawnActor<ARogueSummon>();
    if(!TestNotNull(TEXT("Combat text exists in a game world"),Text)||!Game||!Hero||!Ally)return false;
    Game->Phase=ERoguePhase::Playing;Game->Hero=Hero;Hero->Mode=Game;
    Hero->Stats.MaxHealth=100;Hero->Health=97;
    Hero->Heal(1000);
    TestEqual(TEXT("Hero healing clamps to missing health"),Hero->Health,100.f);
    if(!TestEqual(TEXT("A real hero heal emits one event"),Text->GetEvents().Num(),1))return false;
    TestEqual(TEXT("Hero label records actual healing rather than attempted healing"),Text->GetEvents().Last().Amount,3.f);
    Hero->Heal(1000);Hero->Heal(0);
    TestEqual(TEXT("Hero overheal and zero healing emit no extra labels"),Text->GetEvents().Num(),1);
    Ally->Mode=Game;Ally->bActive=true;Ally->MaxHealth=100;Ally->Health=98;
    Ally->Heal(1000);
    TestEqual(TEXT("Ally healing also clamps before displaying"),Ally->Health,100.f);
    if(!TestEqual(TEXT("A real ally heal emits its own event"),Text->GetEvents().Num(),2))return false;
    TestEqual(TEXT("Ally label records only restored health"),Text->GetEvents().Last().Amount,2.f);
    Ally->Heal(1000);Ally->Heal(-10);
    TestEqual(TEXT("Ally overheal and invalid healing do not add feedback"),Text->GetEvents().Num(),2);
    Game->Phase=ERoguePhase::Paused;Hero->Health=90;Ally->Health=90;Hero->Heal(100);Ally->Heal(100);
    TestEqual(TEXT("Paused healing cannot mutate health or emit events"),Text->GetEvents().Num(),2);
    TestEqual(TEXT("Hero health stays fixed while paused"),Hero->Health,90.f);
    TestEqual(TEXT("Ally health stays fixed while paused"),Ally->Health,90.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextAggregationTest,"ProjectRogue.CombatText.PerRecipientPeriodicWindow",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextAggregationTest::RunTest(const FString& Parameters)
{
    auto* World=NewObject<UWorld>();auto* Text=NewObject<URogueCombatTextSubsystem>(World);
    auto* Recipient=NewObject<UTexture2D>();auto* Other=NewObject<UTexture2D>();
    const FVector Position(100,200,0);
    // A large bleed tick still aggregates; batching is based on delivery, not
    // on weak damage. Only the displayed value waits, never the actual HP loss.
    double Submitted=0.;
    for(int32 I=0;I<20;++I)
    {
        Text->Add(Position,12.5f,ERogueCombatTextKind::NormalDamage,false,Recipient,true);
        Submitted+=12.5;
        Text->Advance(.01f,true,nullptr);
    }
    TestEqual(TEXT("Twenty large periodic ticks produce one recipient label"),Text->GetEvents().Num(),1);
    TestEqual(TEXT("Aggregation preserves every actual health delta"),double(Text->GetEvents()[0].Amount),Submitted);
    // Twenty float additions may differ from literal .2 by a few ULPs.
    TestTrue(TEXT("New ticks do not restart the display window"),FMath::IsNearlyEqual(Text->GetEvents()[0].Age,.2f,1.e-6f));
    const float AgeBeforePause=Text->GetEvents()[0].Age;
    Text->Advance(10.f,false,nullptr);
    TestEqual(TEXT("Pause preserves the aggregation window exactly"),Text->GetEvents()[0].Age,AgeBeforePause);
    Text->Add(Position,8.f,ERogueCombatTextKind::NormalDamage,true,Recipient,true);
    TestEqual(TEXT("Shield absorption cannot leak into the pending amount"),double(Text->GetEvents()[0].Amount),Submitted);
    Text->Add(Position,12.5f,ERogueCombatTextKind::NormalDamage,false,Other,true);
    Text->Add(Position,30.f,ERogueCombatTextKind::CriticalDamage,false,Recipient);
    Text->Add(Position,2.f,ERogueCombatTextKind::Healing,false,Recipient);
    Text->Add(Position,30.f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    TestEqual(TEXT("Other recipients, crits, healing and large direct hits remain distinct"),Text->GetEvents().Num(),5);
    Text->Advance(.16f,true,nullptr);
    Text->Add(Position,12.5f,ERogueCombatTextKind::NormalDamage,false,Recipient,true);
    Text->Add(Position,4.f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    TestEqual(TEXT("The next fixed window creates one new label"),Text->GetEvents().Num(),6);
    TestEqual(TEXT("Small repeated direct hits join that recipient's periodic window"),Text->GetEvents().Last().Amount,16.5f);
    const FVector Offset(-1000,20,0);Text->ApplyWorldOffset(Offset);
    TestTrue(TEXT("Aggregated feedback follows world rebases"),Text->GetEvents().Last().WorldLocation.Equals(Position+Offset));
    Text->Advance(2.f,true,nullptr);
    TestTrue(TEXT("All aggregated labels expire normally"),Text->GetEvents().IsEmpty());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextDensityTest,"ProjectRogue.CombatText.DenseViewSelectionPriorityStabilityAndExactEvents",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextDensityTest::RunTest(const FString& Parameters)
{
    auto* World=NewObject<UWorld>();auto* Text=NewObject<URogueCombatTextSubsystem>(World);
    TArray<URogueCombatTextSubsystem::FDrawCandidate> Candidates;
    auto BuildCandidates=[&]()
    {
        Candidates.Reset();for(int32 I=0;I<Text->Events.Num();++I)Candidates.Add({I,FVector2D(100+I,200),200.f+2.f*I});
    };
    for(int32 I=0;I<96;++I)Text->Add(FVector(I*100,0,0),12.5f,ERogueCombatTextKind::NormalDamage,false);
    BuildCandidates();const auto Sparse=Text->SelectDrawCandidates(Candidates,false,96.f);
    TestEqual(TEXT("Sparse scenes retain every on-screen event in original draw order"),Sparse.Num(),96);
    for(int32 I=0;I<Sparse.Num();++I)TestEqual(TEXT("Sparse presentation remains ordered as before"),Sparse[I],I);
    Text->LastDrawIds.Reset();const auto Dense=Text->SelectDrawCandidates(Candidates,true,96.f);
    TestEqual(TEXT("Dense views draw at most thirty-two ordinary damage labels"),Dense.Num(),32);
    for(int32 I:Dense)TestTrue(TEXT("Initial dense selection favors nearby on-screen recipients"),Candidates[I].EventIndex<32);
    for(int32 I=0;I<32;++I)Candidates[I].Distance+=20.f;
    const auto Stable=Text->SelectDrawCandidates(Candidates,true,96.f);
    TestTrue(TEXT("Small camera movement cannot churn the selected labels at the cutoff"),Dense==Stable);
    Candidates[95].Distance=1.f;
    const auto Near=Text->SelectDrawCandidates(Candidates,true,96.f);
    TestTrue(TEXT("A materially closer new hit can replace a more distant retained label"),Near.Contains(95)&&Near.Num()==32);
    Text->ApplyWorldOffset(FVector(5000,-7000,0));
    TestTrue(TEXT("Rebased projection retains selected event identities"),Near==Text->SelectDrawCandidates(Candidates,true,96.f));
    TestEqual(TEXT("Dense selection never discards stored damage events"),Text->Events.Num(),96);
    for(const auto& E:Text->Events)
    {
        TestEqual(TEXT("Selection does not modify attributed health deltas"),E.Amount,12.5f);
        TestEqual(TEXT("Selection does not advance aggregation or lifetime"),E.Age,0.f);
    }
    // Candidates are built after viewport culling. Even a remembered event must
    // not consume the draw budget once it has left the viewport.
    Candidates.RemoveAll([](const auto& C){return C.EventIndex==95;});
    const auto Culled=Text->SelectDrawCandidates(Candidates,true,96.f);bool ContainsOffscreen=false;
    for(int32 I:Culled)ContainsOffscreen|=Candidates[I].EventIndex==95;
    TestFalse(TEXT("An off-screen retained event cannot occupy a display slot"),ContainsOffscreen);

    Text->Clear();
    for(int32 I=0;I<80;++I)Text->Add(FVector(I*100,0,0),12.f,ERogueCombatTextKind::NormalDamage,false);
    for(int32 I=0;I<8;++I)Text->Add(FVector(I*100,100,0),30.f,ERogueCombatTextKind::CriticalDamage,false);
    for(int32 I=0;I<8;++I)Text->Add(FVector(I*100,200,0),3.f,ERogueCombatTextKind::Healing,false);
    BuildCandidates();const auto Mixed=Text->SelectDrawCandidates(Candidates,true,96.f);int32 Counts[3]={0,0,0};
    for(int32 I:Mixed)++Counts[int32(Text->Events[Candidates[I].EventIndex].Kind)];
    TestEqual(TEXT("Critical and healing priority fit under forty-eight total labels"),Mixed.Num(),48);
    TestEqual(TEXT("Mixed dense view keeps thirty-two nearest normal labels"),Counts[0],32);
    TestEqual(TEXT("Distant critical feedback is protected before ordinary labels"),Counts[1],8);
    TestEqual(TEXT("Actual healing feedback is protected before ordinary labels"),Counts[2],8);
    TestTrue(TEXT("Healing glyphs draw after normal feedback to preserve foreground priority"),Text->Events[Candidates[Mixed.Last()].EventIndex].Kind==ERogueCombatTextKind::Healing);
    Text->Clear();
    for(int32 I=0;I<96;++I)Text->Add(FVector(I*100,0,0),25.f,I<80?ERogueCombatTextKind::CriticalDamage:ERogueCombatTextKind::Healing,false);
    BuildCandidates();const auto PriorityOnly=Text->SelectDrawCandidates(Candidates,true,96.f);int32 Heals=0;
    for(int32 I:PriorityOnly)Heals+=Text->Events[Candidates[I].EventIndex].Kind==ERogueCombatTextKind::Healing?1:0;
    TestEqual(TEXT("A critical-heavy screen still has a bounded total draw count"),PriorityOnly.Num(),48);
    TestEqual(TEXT("Healing remains protected when critical events fill the buffer"),Heals,16);
    Text->Clear();TestTrue(TEXT("Run reset clears retained selection and audit counts"),Text->LastDrawIds.IsEmpty()&&Text->GetLastDrawStats().DrawnLabels==0);
    return true;
}
#endif
