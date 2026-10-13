#include "RogueDisplaySettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "DynamicRHI.h"

namespace
{
UGameUserSettings* EngineSettings() { return GEngine ? GEngine->GetGameUserSettings() : nullptr; }
EWindowMode::Type ToEngineMode(ERogueWindowMode Mode)
{
    switch (Mode)
    {
    case ERogueWindowMode::Fullscreen: return EWindowMode::Fullscreen;
    case ERogueWindowMode::Borderless: return EWindowMode::WindowedFullscreen;
    default: return EWindowMode::Windowed;
    }
}
ERogueWindowMode FromEngineMode(EWindowMode::Type Mode)
{
    switch (Mode)
    {
    case EWindowMode::Fullscreen: return ERogueWindowMode::Fullscreen;
    case EWindowMode::WindowedFullscreen: return ERogueWindowMode::Borderless;
    default: return ERogueWindowMode::Windowed;
    }
}
}

namespace RogueDisplayRecovery
{
const TCHAR* Section=TEXT("ProjectRogue.DisplayPreviewRecovery");
bool Save(const FString& Path,const FRogueDisplayPreferences& Previous)
{
    if (!GConfig || Path.IsEmpty() || !Previous.IsValid()) return false;
    GConfig->SetInt(Section,TEXT("Width"),Previous.Resolution.X,Path);
    GConfig->SetInt(Section,TEXT("Height"),Previous.Resolution.Y,Path);
    GConfig->SetInt(Section,TEXT("WindowMode"),static_cast<int32>(Previous.WindowMode),Path);
    GConfig->SetBool(Section,TEXT("VSync"),Previous.bVSync,Path);
    GConfig->SetBool(Section,TEXT("Pending"),true,Path);
    GConfig->Flush(false,Path);
    return true;
}
bool Load(const FString& Path,FRogueDisplayPreferences& Previous)
{
    bool Pending=false;int32 Width=0,Height=0,Mode=-1;bool VSync=false;
    if (!GConfig || Path.IsEmpty() || !GConfig->GetBool(Section,TEXT("Pending"),Pending,Path) || !Pending
        || !GConfig->GetInt(Section,TEXT("Width"),Width,Path) || !GConfig->GetInt(Section,TEXT("Height"),Height,Path)
        || !GConfig->GetInt(Section,TEXT("WindowMode"),Mode,Path) || !GConfig->GetBool(Section,TEXT("VSync"),VSync,Path)
        || Mode<0 || Mode>static_cast<int32>(ERogueWindowMode::Windowed)) return false;
    FRogueDisplayPreferences Recovered;Recovered.Resolution=FIntPoint(Width,Height);
    Recovered.WindowMode=static_cast<ERogueWindowMode>(Mode);Recovered.bVSync=VSync;
    if (!Recovered.IsValid()) return false;
    Previous=Recovered;return true;
}
void Clear(const FString& Path)
{
    if (!GConfig || Path.IsEmpty()) return;
    GConfig->EmptySection(Section,Path);GConfig->Flush(false,Path);
}
}

bool FRogueDisplayPreferences::IsValid() const
{
    return Resolution.X>=640 && Resolution.Y>=480 && Resolution.X<=16384 && Resolution.Y<=16384
        && static_cast<uint8>(WindowMode)<=static_cast<uint8>(ERogueWindowMode::Windowed);
}

bool FRogueDisplayConfirmation::Begin(const FRogueDisplayPreferences& Current,const FRogueDisplayPreferences& Next,double Now)
{
    if (bPending || !Current.IsValid() || !Next.IsValid() || Current==Next || !FMath::IsFinite(Now)) return false;
    Previous=Current;Proposed=Next;Deadline=Now+DurationSeconds;bPending=true;return true;
}

bool FRogueDisplayConfirmation::HasExpired(double Now) const
{ return bPending && (!FMath::IsFinite(Now) || Now>=Deadline); }

bool FRogueDisplayConfirmation::Keep(double Now)
{
    if (!bPending || HasExpired(Now)) return false;
    bPending=false;return true;
}

bool FRogueDisplayConfirmation::Revert(FRogueDisplayPreferences& Out)
{
    if (!bPending) return false;
    Out=Previous;bPending=false;return true;
}

float FRogueDisplayConfirmation::SecondsRemaining(double Now) const
{ return bPending && FMath::IsFinite(Now) ? static_cast<float>(FMath::Max(0.,Deadline-Now)) : 0.f; }

void URogueDisplaySettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);bInitialized=true;
    FRogueDisplayPreferences Recovered;
    if (CanChangeDisplay() && RogueDisplayRecovery::Load(GGameUserSettingsIni,Recovered))
    {
        ApplyWithoutSaving(Recovered);
        EngineSettings()->ConfirmVideoMode();EngineSettings()->SaveSettings();
        RogueDisplayRecovery::Clear(GGameUserSettingsIni);
    }
}

void URogueDisplaySettings::Deinitialize()
{ RevertPreview();bInitialized=false;Super::Deinitialize(); }

void URogueDisplaySettings::Tick(float DeltaTime)
{ if (Confirmation.HasExpired(FPlatformTime::Seconds())) RevertPreview(); }

TStatId URogueDisplaySettings::GetStatId() const
{ RETURN_QUICK_DECLARE_CYCLE_STAT(URogueDisplaySettings,STATGROUP_Tickables); }

UWorld* URogueDisplaySettings::GetTickableGameObjectWorld() const
{ return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr; }

FRogueDisplayPreferences URogueDisplaySettings::GetCurrent() const
{
    FRogueDisplayPreferences Result;
    if (const auto* Settings=EngineSettings())
    {
        Result.Resolution=Settings->GetScreenResolution();
        Result.WindowMode=FromEngineMode(Settings->GetFullscreenMode());
        Result.bVSync=Settings->IsVSyncEnabled();
    }
    return Result;
}

FRogueDisplayPreferences URogueDisplaySettings::GetDefaults() const
{
    FRogueDisplayPreferences Result;
    const auto Supported=GetSupportedResolutions();
    if (!Supported.Contains(Result.Resolution) && !Supported.IsEmpty())
    {
        Result.Resolution=Supported[0];
        for (const FIntPoint& Size : Supported)
            if (Size.X<=1600 && Size.Y<=900) Result.Resolution=Size;
    }
    return Result;
}

TArray<FIntPoint> URogueDisplaySettings::GetSupportedResolutions() const
{
    TArray<FIntPoint> Result;
    FScreenResolutionArray Modes;
    if (GDynamicRHI && FApp::CanEverRender() && RHIGetAvailableResolutions(Modes,true))
        for (const auto& Mode : Modes)
        {
            const FIntPoint Size(Mode.Width,Mode.Height);
            if (Size.X>=640 && Size.Y>=480) Result.AddUnique(Size);
        }
    if (const auto* Settings=EngineSettings())
    {
        const FIntPoint Desktop=Settings->GetDesktopResolution();
        if (Desktop.X>=640 && Desktop.Y>=480) Result.AddUnique(Desktop);
        const FIntPoint Current=Settings->GetScreenResolution();
        if (Current.X>=640 && Current.Y>=480) Result.AddUnique(Current);
    }
    if (Result.IsEmpty()) Result.Add(FIntPoint(1600,900));
    Result.Sort([](const FIntPoint& A,const FIntPoint& B){ return A.X!=B.X ? A.X<B.X : A.Y<B.Y; });
    return Result;
}

bool URogueDisplaySettings::CanChangeDisplay() const
{
    // Render audits must never alter the desktop or persist a test video mode.
    return EngineSettings() && FApp::CanEverRender() && !IsRunningCommandlet()
        && !FApp::IsUnattended() && !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
}

bool URogueDisplaySettings::ApplyPreview(const FRogueDisplayPreferences& Preferences)
{
    LastError.Reset();
    if (!CanChangeDisplay()) { LastError=TEXT("Display changes are unavailable in this session.");return false; }
    if (Confirmation.bPending) { LastError=TEXT("Keep or revert the current display change first.");return false; }
    FRogueDisplayPreferences Next=Preferences;
    if (Next.WindowMode==ERogueWindowMode::Borderless)
        Next.Resolution=EngineSettings()->GetDesktopResolution();
    if (!Next.IsValid() || !GetSupportedResolutions().Contains(Next.Resolution))
    { LastError=TEXT("This display mode is unavailable. Choose a supported resolution.");return false; }
    if (!Confirmation.Begin(GetCurrent(),Next,FPlatformTime::Seconds()))
    { LastError=TEXT("These display settings are already active.");return false; }
    // UE can save GameUserSettings on window movement or before subsystem
    // shutdown. Persist the known-good configuration before exposing a preview.
    if (!RogueDisplayRecovery::Save(GGameUserSettingsIni,Confirmation.Previous))
    {
        FRogueDisplayPreferences Unchanged;Confirmation.Revert(Unchanged);
        LastError=TEXT("The previous display configuration could not be saved.");return false;
    }
    ApplyWithoutSaving(Next);
    return true;
}

void URogueDisplaySettings::ApplyWithoutSaving(const FRogueDisplayPreferences& Preferences)
{
    if (auto* Settings=EngineSettings())
    {
        Settings->SetScreenResolution(Preferences.Resolution);
        Settings->SetFullscreenMode(ToEngineMode(Preferences.WindowMode));
        Settings->SetVSyncEnabled(Preferences.bVSync);
        // ApplySettings saves immediately. These component operations do not;
        // the recovery record also covers incidental saves made by the engine.
        Settings->ApplyResolutionSettings(false);
        Settings->ApplyNonResolutionSettings();
    }
}

bool URogueDisplaySettings::KeepPreview()
{
    auto* Settings=EngineSettings();if (!Settings) return false;
    if (Confirmation.HasExpired(FPlatformTime::Seconds())) { RevertPreview();return false; }
    if (!Confirmation.Keep(FPlatformTime::Seconds())) return false;
    Settings->ConfirmVideoMode();Settings->SaveSettings();
    RogueDisplayRecovery::Clear(GGameUserSettingsIni);
    return true;
}

void URogueDisplaySettings::RevertPreview()
{
    FRogueDisplayPreferences Previous;
    if (Confirmation.Revert(Previous))
    {
        ApplyWithoutSaving(Previous);
        if (auto* Settings=EngineSettings())
        {
            Settings->ConfirmVideoMode();Settings->SaveSettings();
            RogueDisplayRecovery::Clear(GGameUserSettingsIni);
        }
    }
}

float URogueDisplaySettings::GetPreviewSecondsRemaining() const
{ return Confirmation.SecondsRemaining(FPlatformTime::Seconds()); }
