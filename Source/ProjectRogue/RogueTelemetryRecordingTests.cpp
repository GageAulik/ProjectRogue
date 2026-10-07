#if WITH_DEV_AUTOMATION_TESTS

#include "RogueTelemetryRecording.h"
#include "RogueRunReport.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryWindowsTest, "ProjectRogue.Telemetry.WindowsAndCaptureBounds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetrySnapshotTest, "ProjectRogue.Telemetry.DetachedStructuredSnapshot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTelemetryDenseCountersTest, "ProjectRogue.Telemetry.DenseCounterBenchmark", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueTelemetryWindowsTest::RunTest(const FString& Parameters)
{
    FRogueTelemetryRecording Recorder;
    Recorder.Damage(2.f, TEXT("Weapon.Spear"), 10.f, ERogueDamageType::Physical, ERogueDamageDelivery::Weapon, TEXT("ordinary"), 0.f, 0.f, 0);
    Recorder.Damage(14.f, TEXT("Weapon.Spear"), 20.f, ERogueDamageType::Physical, ERogueDamageDelivery::Weapon, TEXT("elite"), 0.f, 5.f, 1);
    Recorder.Damage(16.f, TEXT("Weapon.Spear"), 0.f, ERogueDamageType::Physical, ERogueDamageDelivery::Weapon, TEXT("ordinary"), 7.f, 0.f, 0);
    Recorder.CloseWindows(18.f, true);
    Recorder.Damage(19.f, TEXT("Weapon.Spear"), 4.f, ERogueDamageType::Physical, ERogueDamageDelivery::Weapon);
    Recorder.CloseWindows(20.f);
    FJsonObject Root; Recorder.WriteJson(Root);
    const auto& Windows = Root.GetArrayField(TEXT("combat_windows"));
    if (!TestEqual(TEXT("Fifteen-second boundary and upgrade split three windows"), Windows.Num(), 3)) return false;
    const auto First = Windows[0]->AsObject(); const auto Second = Windows[1]->AsObject(); const auto Third = Windows[2]->AsObject();
    TestEqual(TEXT("First window health loss aggregates"), First->GetNumberField(TEXT("damage")), 30.);
    TestEqual(TEXT("Hits remain damage contacts"), First->GetNumberField(TEXT("hits")), 2.);
    TestEqual(TEXT("Overkill stays separate"), First->GetNumberField(TEXT("overkill")), 5.);
    TestEqual(TEXT("Shield-only hit records no health loss"), Second->GetNumberField(TEXT("damage")), 0.);
    TestEqual(TEXT("Shield absorption is observable"), Second->GetNumberField(TEXT("shield_damage")), 7.);
    TestEqual(TEXT("Build change closes window at actual timestamp"), Second->GetNumberField(TEXT("end_seconds")), 18.);
    TestEqual(TEXT("Next build window starts at change"), Third->GetNumberField(TEXT("start_seconds")), 18.);
    TestEqual(TEXT("Build revision advances"), Third->GetNumberField(TEXT("build_revision")), 1.);
    TestTrue(TEXT("Unavailable casts are null, never inferred from hits"), First->Values.FindChecked(TEXT("casts"))->IsNull());
    TestTrue(TEXT("Unknown shield metric is null"), Third->Values.FindChecked(TEXT("shield_damage"))->IsNull());
    TestEqual(TEXT("Actual target category retained"), First->GetObjectField(TEXT("damage_by_target"))->GetNumberField(TEXT("elite")), 20.);

    Recorder.Reset();
    const auto Data = MakeShared<FJsonObject>(); Data->SetNumberField(TEXT("rank"), 1);
    Recorder.Event(0.f, TEXT("selection"), Data); Data->SetNumberField(TEXT("rank"), 999);
    for (int32 Index = 1; Index <= FRogueTelemetryRecording::MaxEvents + 3; ++Index) Recorder.Event(float(Index), TEXT("selection"), Data);
    for (int32 Index = 0; Index < FRogueTelemetryRecording::MaxWindows + 3; ++Index)
        Recorder.Damage(float(Index) * 15.f, TEXT("Power.Test"), 1.f, ERogueDamageType::Magic, ERogueDamageDelivery::Area);
    Recorder.CloseWindows(float(FRogueTelemetryRecording::MaxWindows + 3) * 15.f);
    FJsonObject Bounded; Recorder.WriteJson(Bounded);
    TestEqual(TEXT("Event storage bounded"), Bounded.GetArrayField(TEXT("events")).Num(), FRogueTelemetryRecording::MaxEvents);
    TestEqual(TEXT("Window storage bounded"), Bounded.GetArrayField(TEXT("combat_windows")).Num(), FRogueTelemetryRecording::MaxWindows);
    TestTrue(TEXT("Truncation explicit"), Bounded.GetObjectField(TEXT("capture"))->GetBoolField(TEXT("truncated")));
    TestEqual(TEXT("Dropped windows exact"), Bounded.GetObjectField(TEXT("capture"))->GetNumberField(TEXT("dropped_windows")), 3.);
    TestEqual(TEXT("Event input captured by value"), Bounded.GetArrayField(TEXT("events"))[0]->AsObject()->GetObjectField(TEXT("data"))->GetNumberField(TEXT("rank")), 1.);
    Bounded.GetArrayField(TEXT("events"))[0]->AsObject()->GetObjectField(TEXT("data"))->SetNumberField(TEXT("rank"), 888);
    FJsonObject Detached; Recorder.WriteJson(Detached);
    TestEqual(TEXT("Output cannot mutate stored event"), Detached.GetArrayField(TEXT("events"))[0]->AsObject()->GetObjectField(TEXT("data"))->GetNumberField(TEXT("rank")), 1.);
    Recorder.Reset();
    for (int32 Index = 0; Index < FRogueTelemetryRecording::MaxEvents; ++Index)
        Recorder.Event(float(Index), TEXT("incoming_damage"), Data);
    Recorder.Event(1200.f, TEXT("run_finished"), Data);
    FJsonObject Reserved; Recorder.WriteJson(Reserved);
    TestEqual(TEXT("Frequent samples leave reserved space for important events"), Reserved.GetArrayField(TEXT("events")).Last()->AsObject()->GetStringField(TEXT("kind")), FString(TEXT("run_finished")));
    return true;
}

bool FRogueTelemetryDenseCountersTest::RunTest(const FString& Parameters)
{
    FRogueTelemetryRecording Recorder;
    TArray<FName> Sources;
    for (int32 Index = 0; Index < 64; ++Index) Sources.Add(FName(*FString::Printf(TEXT("Power.Benchmark%d"), Index)));
    constexpr int32 Impacts = 200000;
    const double Started = FPlatformTime::Seconds();
    for (int32 Index = 0; Index < Impacts; ++Index)
        Recorder.Damage(5.f, Sources[Index % Sources.Num()], .25f, ERogueDamageType::Magic,
            ERogueDamageDelivery::Area | ERogueDamageDelivery::Summon, TEXT("ordinary"), 0.f, 0.f, 0);
    const double Elapsed = FPlatformTime::Seconds() - Started;
    Recorder.CloseWindows(15.f);
    FJsonObject Root; Recorder.WriteJson(Root);
    double Damage = 0., Hits = 0.;
    for (const auto& Window : Root.GetArrayField(TEXT("combat_windows")))
    {
        Damage += Window->AsObject()->GetNumberField(TEXT("damage"));
        Hits += Window->AsObject()->GetNumberField(TEXT("hits"));
    }
    TestEqual(TEXT("Dense sources remain aggregated in one window each"), Root.GetArrayField(TEXT("combat_windows")).Num(), 64);
    TestEqual(TEXT("Dense processing loses no health contribution"), Damage, double(Impacts) * .25);
    TestEqual(TEXT("Dense hit count remains exact"), Hits, double(Impacts));
    TestFalse(TEXT("Dense input within caps is not truncated"), Root.GetObjectField(TEXT("capture"))->GetBoolField(TEXT("truncated")));
    // Report timing instead of using a machine-dependent pass threshold.
    AddInfo(FString::Printf(TEXT("Dense recorder: %d impacts / 64 sources in %.3f ms (%.3f us per impact); excludes rendering, report serialization and network."),
        Impacts, Elapsed * 1000., Elapsed * 1000000. / Impacts));
    return true;
}

bool FRogueTelemetrySnapshotTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Transient test world"), World)) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine); Context.OwningGameInstance = Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Mode = World->SpawnActor<ARogueGameMode>(); auto* Hero = World->SpawnActor<ARogueHero>();
    if (!TestNotNull(TEXT("Game mode"), Mode) || !TestNotNull(TEXT("Hero"), Hero)) return false;
    Mode->Hero = Hero; Hero->Health = 100.f;
    Mode->Progression = URogueProgression::CreateTransientProfile(Instance);
    Mode->RunId = FGuid::NewGuid(); Mode->RunSeed = 12345; Mode->RunRandom.Initialize(Mode->RunSeed);
    Mode->RunCharacterLevelBefore = Mode->RunCharacterLevelAfter = 3;
    Mode->BoonRanks.Init(0, URogueDivinity::GetDefinitions().Num());
    Mode->BoonRarities.Init(ERogueRarity::Common, Mode->BoonRanks.Num());
    const auto Report = NewObject<URogueRunReport>(Mode); Mode->RunReport = Report;
    const FRandomStream RandomBefore = Mode->RunRandom;
    Report->BeginRun(Mode);
    TestFalse(TEXT("Incomplete reports cannot be queued"), Report->BuildTelemetryJson().IsValid());
    const int32 Power = URogueDivinity::FindPower(TEXT("Thunderbolt"));
    Mode->RunTime = 12.f; Mode->BoonRanks[Power] = 1;
    Report->RecordUpgrade(TEXT("Thunderbolt"), TEXT("Thunderbolt"), 0, 1, ERogueRarity::Common, ERogueRarity::Common, TEXT("power_scroll"), TEXT("Test.Scroll"), 0);
    Report->RecordDamage(TEXT("Power.Thunderbolt"), 15.f, ERogueDamageType::Lightning, ERogueDamageDelivery::Area, TEXT("boss"), 0.f, 2.f, 0);
    FRogueItem Loot; Loot.Id = FGuid(1, 2, 3, 4); Loot.NamedId = TEXT("Test.NumericLoot");
    FRogueAffixRoll Roll; Roll.Type = ERogueAffix::CritChance; Roll.Value = .075f; Loot.Affixes.Add(Roll);
    Mode->RunLoot.Add(Loot); Report->RecordLoot(Loot);
    Mode->RunTime = 20.f; Mode->RunCharacterLevelAfter = 4;
    Report->FinishRun(Mode, true);
    const auto Json = Report->BuildTelemetryJson();
    if (!TestTrue(TEXT("Finished report available"), Json.IsValid())) return false;
    TestEqual(TEXT("Telemetry does not consume gameplay randomness"), Mode->RunRandom.GetCurrentSeed(), RandomBefore.GetCurrentSeed());
    TestEqual(TEXT("Stable lowercase UUID36"), Json->GetObjectField(TEXT("run"))->GetStringField(TEXT("run_id")), Mode->RunId.ToString(EGuidFormats::DigitsWithHyphensLower));
    TestEqual(TEXT("Canonical victory outcome"), Json->GetObjectField(TEXT("run"))->GetStringField(TEXT("outcome")), FString(TEXT("victory")));
    TestEqual(TEXT("Initial build precedes acquisition"), Json->GetObjectField(TEXT("initial_build"))->GetArrayField(TEXT("powers")).Num(), 0);
    TestEqual(TEXT("Final build captures acquisition"), Json->GetObjectField(TEXT("final_build"))->GetArrayField(TEXT("powers")).Num(), 1);
    TestTrue(TEXT("Initial equipment captured"), !Json->GetObjectField(TEXT("initial_build"))->GetArrayField(TEXT("equipment")).IsEmpty());
    const auto LootJson = Json->GetArrayField(TEXT("loot"))[0]->AsObject();
    const auto AffixJson = LootJson->GetArrayField(TEXT("affixes"))[0]->AsObject();
    TestEqual(TEXT("Stable affix identity is separate from display text"), AffixJson->GetStringField(TEXT("id")), FString(TEXT("CritChance")));
    TestTrue(TEXT("Fractional rolled values are not display-rounded"), FMath::IsNearlyEqual(AffixJson->GetNumberField(TEXT("value")), double(Roll.Value), 0.0000001));
    TestEqual(TEXT("Named item identity retained"), LootJson->GetStringField(TEXT("named_id")), FString(TEXT("Test.NumericLoot")));
    const auto* Selection = Json->GetArrayField(TEXT("events")).FindByPredicate([](const auto& Event)
    { return Event->AsObject()->GetStringField(TEXT("kind")) == TEXT("upgrade_selected"); });
    if (TestNotNull(TEXT("Committed selection has a timeline event"), Selection))
    {
        const auto SelectionData = (*Selection)->AsObject()->GetObjectField(TEXT("data"));
        TestEqual(TEXT("Selection captures old rank"), SelectionData->GetNumberField(TEXT("old_rank")), 0.);
        TestEqual(TEXT("Selection captures new rank"), SelectionData->GetNumberField(TEXT("new_rank")), 1.);
    }
    // Export the real Unreal serializer's synthetic fixture for collector-contract validation.
    // Native tests supply an isolated UserDir; this contains no machine or player identity.
    const FString FixtureDirectory = FPaths::ProjectSavedDir() / TEXT("Validation/Telemetry");
    IFileManager::Get().MakeDirectory(*FixtureDirectory, true);
    FString FixtureJson;
    const bool bFixtureSerialized = FJsonSerializer::Serialize(Json.ToSharedRef(), TJsonWriterFactory<>::Create(&FixtureJson));
    TestTrue(TEXT("Actual structured serializer fixture saved for collector validation"), bFixtureSerialized
        && FFileHelper::SaveStringToFile(FixtureJson, *(FixtureDirectory / TEXT("StructuredSnapshot.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    Json->GetObjectField(TEXT("run"))->SetNumberField(TEXT("damage"), 999);
    Mode->BoonRanks[Power] = 0; Mode->RunTime = 999.f; Report->RecordDamage(TEXT("Power.Thunderbolt"), 999.f);
    Report->FinishRun(Mode, false);
    const auto Frozen = Report->BuildTelemetryJson();
    TestEqual(TEXT("Caller and late damage cannot mutate frozen totals"), Frozen->GetObjectField(TEXT("run"))->GetNumberField(TEXT("damage")), 15.);
    TestEqual(TEXT("Final build stays detached"), Frozen->GetObjectField(TEXT("final_build"))->GetArrayField(TEXT("powers")).Num(), 1);
    Report->BeginRun(Mode);
    TestFalse(TEXT("Next run clears export eligibility"), Report->BuildTelemetryJson().IsValid());
    return true;
}
#endif
