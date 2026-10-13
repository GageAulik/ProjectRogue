#include "RogueInputBindings.h"
#include "GameFramework/InputSettings.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace RogueBindings
{
    const TCHAR* Section = TEXT("ProjectRogue.KeyboardBindings");
    TMap<FName,FKey> Current;
    FString LoadedPath;
    bool bLoaded = false;

    bool CanPersist()
    {
        const FString CommandLine(FCommandLine::Get());
        const TCHAR* Cursor = FCommandLine::Get();
        FString Token;
        while (FParse::Token(Cursor, Token, false))
        {
            if (!Token.StartsWith(TEXT("-"))) continue;
            Token.RightChopInline(1);
            FString Switch, Value;
            if (!Token.Split(TEXT("="), &Switch, &Value)) Switch = Token;
            if (Switch.StartsWith(TEXT("Rogue")) && Switch.EndsWith(TEXT("Audit"))) return false;
        }
        return !GIsAutomationTesting && !IsRunningCommandlet() && !FApp::IsUnattended()
            && !CommandLine.Contains(TEXT("Automation"), ESearchCase::IgnoreCase)
            && !CommandLine.Contains(TEXT("RogueSmoke"), ESearchCase::IgnoreCase)
            && !FParse::Param(FCommandLine::Get(), TEXT("RogueArtPreview"));
    }

    void Save()
    {
        if (!CanPersist() || !GConfig || GGameUserSettingsIni.IsEmpty()) return;
        for (const auto& Definition : FRogueInputBindings::GetDefinitions())
            GConfig->SetString(Section, *Definition.Action.ToString(), *Current.FindChecked(Definition.Action).ToString(), GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }

    void EnsureLoaded()
    {
        if (bLoaded && LoadedPath == GGameUserSettingsIni) return;
        bLoaded = true;
        LoadedPath = GGameUserSettingsIni;
        Current.Reset();
        const auto& Definitions = FRogueInputBindings::GetDefinitions();
        for (const auto& Definition : Definitions) Current.Add(Definition.Action, Definition.DefaultKey);
        if (!CanPersist() || !GConfig || LoadedPath.IsEmpty()) return;

        // Read the complete candidate first: valid saved layouts may move a key
        // away from its original action and then reuse that key elsewhere.
        TMap<FName,FKey> Candidate = Current;
        for (const auto& Definition : Definitions)
        {
            FString Saved;
            if (GConfig->GetString(Section, *Definition.Action.ToString(), Saved, LoadedPath))
                Candidate[Definition.Action] = FKey(FName(*Saved));
        }
        FString Error;
        for (const auto& Definition : Definitions)
            if (!FRogueInputBindings::ValidateKey(Definition.Action, Candidate.FindChecked(Definition.Action), Candidate, Error)) return;
        Current = MoveTemp(Candidate);
    }
}

const TArray<FRogueInputBindingDefinition>& FRogueInputBindings::GetDefinitions()
{
    static const TArray<FRogueInputBindingDefinition> Definitions = []
    {
        FKey Interact = EKeys::E;
        TArray<FInputActionKeyMapping> Existing;
        GetDefault<UInputSettings>()->GetActionMappingByName(TEXT("Interact"), Existing);
        for (const auto& Mapping : Existing)
            if (Mapping.Key.IsValid() && !Mapping.Key.IsGamepadKey() && !Mapping.Key.IsMouseButton()) { Interact = Mapping.Key; break; }
        return TArray<FRogueInputBindingDefinition>{
            {TEXT("MoveUp"), TEXT("Move up"), TEXT("Move toward the top of the screen. Arrow keys also work."), EKeys::W},
            {TEXT("MoveDown"), TEXT("Move down"), TEXT("Move toward the bottom of the screen. Arrow keys also work."), EKeys::S},
            {TEXT("MoveLeft"), TEXT("Move left"), TEXT("Move toward the left of the screen. Arrow keys also work."), EKeys::A},
            {TEXT("MoveRight"), TEXT("Move right"), TEXT("Move toward the right of the screen. Arrow keys also work."), EKeys::D},
            {TEXT("Dodge"), TEXT("Dodge"), TEXT("Use your character's dodge while moving through the world."), EKeys::SpaceBar},
            {TEXT("Interact"), TEXT("Interact"), TEXT("Use the nearby object shown by the interaction prompt."), Interact},
            {TEXT("ManualAim"), TEXT("Toggle manual aim"), TEXT("Switch between automatic aiming and aiming toward the pointer."), EKeys::B},
            {TEXT("Equipment"), TEXT("Equipment"), TEXT("Open Equipment while in the sanctuary."), EKeys::I},
            {TEXT("Talents"), TEXT("Talents"), TEXT("Open Talents while in the sanctuary."), EKeys::T},
            {TEXT("Settings"), TEXT("Settings"), TEXT("Open Settings while in the sanctuary. Escape still opens the pause menu during a descent."), EKeys::O},
            {TEXT("Overview"), TEXT("Your build"), TEXT("Open or close your build during a descent. Tab remains available."), EKeys::Tab}
        };
    }();
    return Definitions;
}

FKey FRogueInputBindings::GetKey(FName Action)
{
    RogueBindings::EnsureLoaded();
    const FKey* Key = RogueBindings::Current.Find(Action);
    return Key ? *Key : EKeys::Invalid;
}

FString FRogueInputBindings::GetKeyLabel(FName Action)
{
    return GetKey(Action).GetDisplayName().ToString();
}

bool FRogueInputBindings::ValidateKey(FName Action, FKey Key, const TMap<FName,FKey>& Bindings, FString& OutError)
{
    OutError.Reset();
    const auto* Definition = GetDefinitions().FindByPredicate([&](const auto& Entry) { return Entry.Action == Action; });
    if (!Definition) { OutError = TEXT("This action cannot be rebound."); return false; }
    if (!Key.IsValid() || Key.IsGamepadKey() || Key.IsMouseButton() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D())
    { OutError = TEXT("Choose a keyboard key. Controller and mouse controls stay unchanged."); return false; }
    if (Key == EKeys::Escape || Key == EKeys::Enter || Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right
        || (Key == EKeys::Tab && Action != TEXT("Overview")) || Key == EKeys::LeftAlt || Key == EKeys::RightAlt
        || Key == EKeys::F8 || Key == EKeys::Add || Key == EKeys::Subtract || Key == EKeys::Equals || Key == EKeys::Hyphen
        || Key == EKeys::Tilde || Key == EKeys::AnyKey || Key == EKeys::Invalid)
    { OutError = TEXT("That key is reserved for navigation, inspection, zoom or screenshots. Choose another key."); return false; }
    for (const auto& Other : GetDefinitions())
    {
        const FKey* Bound = Bindings.Find(Other.Action);
        if (Other.Action != Action && Bound && *Bound == Key)
        { OutError = FString::Printf(TEXT("%s is already used for %s. Choose another key or change that binding first."), *Key.GetDisplayName().ToString(), *Other.Label); return false; }
    }
    return true;
}

bool FRogueInputBindings::TrySetKey(FName Action, FKey Key, FString& OutError)
{
    RogueBindings::EnsureLoaded();
    if (!ValidateKey(Action, Key, RogueBindings::Current, OutError)) return false;
    RogueBindings::Current.Add(Action, Key);
    RogueBindings::Save();
    return true;
}

void FRogueInputBindings::RestoreDefaults()
{
    RogueBindings::EnsureLoaded();
    for (const auto& Definition : GetDefinitions()) RogueBindings::Current.Add(Definition.Action, Definition.DefaultKey);
    RogueBindings::Save();
}
