#if WITH_DEV_AUTOMATION_TESTS
#include "RogueInputBindings.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueInputBindingSafetyTest,"ProjectRogue.Settings.KeyboardBindingSafety",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueInputBindingSafetyTest::RunTest(const FString& Parameters)
{
    TMap<FName,FKey> Bindings;
    for (const auto& Definition : FRogueInputBindings::GetDefinitions()) Bindings.Add(Definition.Action, Definition.DefaultKey);
    FString Error;
    TestTrue(TEXT("A free keyboard key can replace Interact"), FRogueInputBindings::ValidateKey(TEXT("Interact"), EKeys::F, Bindings, Error));
    TestFalse(TEXT("Movement and interaction cannot silently share a key"), FRogueInputBindings::ValidateKey(TEXT("Interact"), EKeys::W, Bindings, Error));
    TestTrue(TEXT("Conflict explains the action already using the key"), Error.Contains(TEXT("Move up")));
    TestEqual(TEXT("Rejected candidates leave the current binding intact"), Bindings.FindChecked(TEXT("Interact")), FRogueInputBindings::GetDefinitions().FindByPredicate([](const auto& Definition) { return Definition.Action == TEXT("Interact"); })->DefaultKey);
    for (const FKey Key : {EKeys::Escape,EKeys::Enter,EKeys::Up,EKeys::Down,EKeys::Left,EKeys::Right,EKeys::Tab,EKeys::LeftAlt,EKeys::F8})
        TestFalse(*FString::Printf(TEXT("%s cannot remove a fixed navigation or utility control"), *Key.ToString()), FRogueInputBindings::ValidateKey(TEXT("Dodge"), Key, Bindings, Error));
    TestTrue(TEXT("Overview may keep its original Tab binding"), FRogueInputBindings::ValidateKey(TEXT("Overview"), EKeys::Tab, Bindings, Error));
    TestFalse(TEXT("An unknown action cannot enter the settings file"), FRogueInputBindings::ValidateKey(TEXT("UnknownAction"), EKeys::F, Bindings, Error));
    TestFalse(TEXT("A missing key cannot unbind an essential action"), FRogueInputBindings::ValidateKey(TEXT("Dodge"), EKeys::Invalid, Bindings, Error));
    TestFalse(TEXT("Controller input is never advertised as keyboard remapping"), FRogueInputBindings::ValidateKey(TEXT("Dodge"), EKeys::Gamepad_FaceButton_Bottom, Bindings, Error));
    TestFalse(TEXT("Mouse buttons remain available for the interface"), FRogueInputBindings::ValidateKey(TEXT("Dodge"), EKeys::LeftMouseButton, Bindings, Error));
    TestFalse(TEXT("Analog axes cannot become keyboard bindings"), FRogueInputBindings::ValidateKey(TEXT("Dodge"), EKeys::MouseX, Bindings, Error));
    Bindings[TEXT("MoveUp")] = EKeys::F;
    Bindings[TEXT("Interact")] = EKeys::W;
    TestTrue(TEXT("A complete saved layout may reuse a key vacated by another action"), FRogueInputBindings::ValidateKey(TEXT("Interact"), EKeys::W, Bindings, Error));
    Bindings[TEXT("MoveDown")] = EKeys::W;
    TestFalse(TEXT("A duplicated saved layout is rejected before replacing defaults"), FRogueInputBindings::ValidateKey(TEXT("Interact"), EKeys::W, Bindings, Error));
    return true;
}
#endif
