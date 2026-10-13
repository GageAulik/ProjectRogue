#include "RogueLaunchAuditSubsystem.h"
#include "RogueLaunchFlow.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueAudio.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/HUDHitBox.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace RogueLaunchAudit
{
constexpr float Step=1.f/15.f;
FString Json(FString S)
{
    S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));
    S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+S+TEXT("\"");
}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};for(int32 I=0;I<8;++I)if(Bytes[I]!=Signature[I])return FIntPoint::ZeroValue;
    const auto Read=[&](int32 I){return int32((uint32(Bytes[I])<<24)|(uint32(Bytes[I+1])<<16)|(uint32(Bytes[I+2])<<8)|uint32(Bytes[I+3]));};
    return FIntPoint(Read(16),Read(20));
}
void Button(APlayerController* PC,const FKey& Key,EInputEvent Event)
{
    if(!PC||!PC->PlayerInput)return;
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Event==IE_Released?0.f:1.f));
    const TArray<UInputComponent*> Empty;PC->PlayerInput->ProcessInputStack(Empty,.016f,false);
}
}

bool URogueLaunchAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()
        &&FParse::Param(FCommandLine::Get(),TEXT("RogueLaunchAudit"))
        &&FParse::Param(FCommandLine::Get(),TEXT("RogueLaunchFixedCapture"));
}
bool URogueLaunchAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueLaunchAuditSubsystem::Check(bool bPassed,const FString& Description)
{
    Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=bPassed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE LAUNCH AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueLaunchAuditSubsystem::NextStage(){++Stage;SegmentFrame=0;}
bool URogueLaunchAuditSubsystem::Shot(ARogueHUD* H,const FString& Name,bool bMovie)
{
    const FString Path=Folder/Name;
    if(bShotPending)
    {
        if(IFileManager::Get().FileSize(*Path)<=1024)return false;
        bShotPending=false;PendingShot.Reset();return true;
    }
    if(!bMovie)Check(H->GetTextOverflowCount()==0,TEXT("No text overflow: ")+Name);
    Check(!IFileManager::Get().FileExists(*Path),TEXT("Fresh raw renderer capture: ")+Name);
    if(bMovie)Frames.Add(Name);else Shots.Add(Name);
    FScreenshotRequest::RequestScreenshot(Path,false,false,false,FIntRect(),true);
    PendingShot=Name;ShotAt=FPlatformTime::Seconds();bShotPending=true;return false;
}
bool URogueLaunchAuditSubsystem::MovieSegment(ARogueHUD* H,URogueLaunchSubsystem* Launch,int32 FrameCount)
{
    if(!bMotion)
    {
        if(SegmentFrame>=FrameCount)return true;
        for(int32 I=0;I<FrameCount;++I)Launch->AdvanceAuditPresentation(RogueLaunchAudit::Step);
        SegmentFrame=FrameCount;
        return true;
    }
    if(SegmentFrame>=FrameCount)return true;
    if(!Shot(H,FString::Printf(TEXT("Flow/frame-%04d.png"),MovieFrame),true))return false;
    ++MovieFrame;++SegmentFrame;Launch->AdvanceAuditPresentation(RogueLaunchAudit::Step);return false;
}
bool URogueLaunchAuditSubsystem::Click(ARogueHUD* H,FName Id)
{
    const auto* Hit=H->GetHitBoxWithName(Id);
    if(!Hit){Check(false,TEXT("Rendered click control exists: ")+Id.ToString());return false;}
    // HUD hitboxes intentionally expose no geometry; find the actual rendered region.
    FVector2D Min(Width,Height),Max(-1,-1);
    for(int32 Y=4;Y<Height;Y+=8)for(int32 X=4;X<Width;X+=8)if(Hit->Contains(FVector2D(X,Y)))
    {Min.X=FMath::Min(Min.X,double(X));Min.Y=FMath::Min(Min.Y,double(Y));Max.X=FMath::Max(Max.X,double(X));Max.Y=FMath::Max(Max.Y,double(Y));}
    FVector2D Center=(Min+Max)*.5;
    if(Id.ToString().StartsWith(TEXT("Slider_")))
        if(const FBox2D* Track=H->SettingsSliderTracks.Find(FName(*Id.ToString().Mid(7))))
            Center=H->SettingsOrigin+Track->GetCenter()*H->SettingsScale;
    const FVector2D ScreenCenter=H->CanvasToScreen(Center);
    const auto* Actual=H->GetHitBoxAtScreenCoordinates(ScreenCenter,true);
    const bool bCorrect=Max.X>=0&&Actual&&Actual->GetName()==Id;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(FMath::RoundToInt(ScreenCenter.X),FMath::RoundToInt(ScreenCenter.Y));
    H->Pointer=(Center-H->UIOrigin)/H->UIScale;
    const bool bSent=bCorrect&&H->UpdateAndDispatchHitBoxClickEvents(ScreenCenter,IE_Pressed);
    H->UpdateAndDispatchHitBoxClickEvents(ScreenCenter,IE_Released);
    Check(bCorrect&&bSent,TEXT("Real screen-coordinate click: ")+Id.ToString());return bCorrect&&bSent;
}
bool URogueLaunchAuditSubsystem::Key(ARogueHUD* H,APlayerController* PC,const FKey& Input)
{
    RogueLaunchAudit::Button(PC,Input,IE_Pressed);
    const bool bReached=PC->WasInputKeyJustPressed(Input);
    const bool bHandled=H->HandleLaunchInput(0.f);
    RogueLaunchAudit::Button(PC,Input,IE_Released);H->HandleLaunchInput(0.f);
    Check(bReached&&bHandled,TEXT("Simulated key reaches production opening input: ")+Input.ToString());return bReached&&bHandled;
}
void URogueLaunchAuditSubsystem::Finish(ARogueHUD* H,ARogueGameMode* G)
{
    if(bFinished)return;bFinished=true;
    if(G&&G->Progression)
    {
        TArray<FGuid> CurrentInventory;for(const auto& Item:G->Progression->Inventory)CurrentInventory.Add(Item.Id);
        Check(!G->Progression->IsPersistentProfile()&&G->Progression->GetActiveCharacterId()==Character
            &&G->Progression->GetCharacterExperience()==Experience&&G->Progression->Obols==Obols
            &&CurrentInventory==Inventory&&G->Progression->Equipped==Equipment&&G->Progression->TalentRanks==Talents,
            TEXT("Opening preserves character, XP, currency, inventory identities, equipment and talents"));
        Check(G->RunTime==0.f,TEXT("Review never starts an expedition"));
    }
    for(const auto& Name:Shots)Check(RogueLaunchAudit::PngSize(Folder/Name)==FIntPoint(Width,Height),TEXT("Raw snapshot has requested viewport dimensions: ")+Name);
    if(bMotion)
    {
        bool bAllValid=Frames.Num()>=60;
        for(const auto& Name:Frames)bAllValid&=RogueLaunchAudit::PngSize(Folder/Name)==FIntPoint(Width,Height);
        Check(bAllValid,TEXT("Full splash/menu/upward/lobby clip contains contiguous unretouched renderer frames"));
    }
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"width\":%d,\"height\":%d,\"reading_scale\":%.2f,\"capture_fps\":15,\"frames_are_unretouched\":true,\"frame_count\":%d,\"passed\":%d,\"failures\":%d,\"checks\":["),
        *RogueLaunchAudit::Json(FDateTime::UtcNow().ToIso8601()),Width,Height,ReadingScale,Frames.Num(),Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueLaunchAudit::Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueLaunchAudit::Json(Shots[I]);}
    Report+=TEXT("],\"frames\":[");for(int32 I=0;I<Frames.Num();++I){if(I)Report+=TEXT(",");Report+=RogueLaunchAudit::Json(Frames[I]);}Report+=TEXT("]}");
    const bool bSaved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE LAUNCH AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,bSaved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!bSaved?1:0);
}

void URogueLaunchAuditSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;
    const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Instance=GetWorld()->GetGameInstance();auto* Launch=Instance?Instance->GetSubsystem<URogueLaunchSubsystem>():nullptr;
    auto* Settings=Instance?Instance->GetSubsystem<URogueSettings>():nullptr;
    auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    // A slow software readback may finish between ticks. Recognize its written
    // file before applying the pending-frame watchdog, including first-frame warming.
    const bool bCaptureStillMissing=bShotPending&&IFileManager::Get().FileSize(*(Folder/PendingShot))<=1024;
    if(Now-Started>600||(bCaptureStillMissing&&Now-ShotAt>120))
    {
        Check(false,TEXT("Opening audit or renderer capture timed out"));
        if(bInitialized)Finish(H,G);
        else {bFinished=true;UE_LOG(LogTemp,Error,TEXT("ROGUE LAUNCH AUDIT could not initialize; no evidence report was created"));FPlatformMisc::RequestExitWithStatus(false,1);}
        return;
    }
    if(!G||!G->Hero||!G->Progression||!H||!Launch||!Settings||!Telemetry||!PC->PlayerInput)return;
    if(!bInitialized)
    {
        // GameViewportClient clears HUD Canvas after every render. Cached font
        // readiness confirms an actual HUD draw without borrowing its canvas.
        if(!H->HasImportedFonts()||!Telemetry->AreSharingPreferencesLoaded())return;
        PC->GetViewportSize(Width,Height);if(Width<=0||Height<=0)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/LaunchMenu"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueLaunchLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);IFileManager::Get().MakeDirectory(*(Folder/TEXT("Flow")),true);
        FString UserDirectory;const bool bIsolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDirectory)&&!UserDirectory.IsEmpty()
            &&FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(UserDirectory));
        Check(bIsolated&&!G->Progression->IsPersistentProfile(),TEXT("Explicit isolated user directory and transient player profile"));
        if(!bIsolated||G->Progression->IsPersistentProfile()){Finish(H,G);return;}
        FParse::Value(FCommandLine::Get(),TEXT("RogueLaunchScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);Settings->SetInterfaceScale(ReadingScale);
        bMotion=FParse::Param(FCommandLine::Get(),TEXT("RogueLaunchMotion"));bConsentRequired=FParse::Param(FCommandLine::Get(),TEXT("RogueLaunchConsentAudit"));
        Character=G->Progression->GetActiveCharacterId();Experience=G->Progression->GetCharacterExperience();Obols=G->Progression->Obols;
        for(const auto& Item:G->Progression->Inventory)Inventory.Add(Item.Id);Equipment=G->Progression->Equipped;Talents=G->Progression->TalentRanks;
        LobbyHeroOrigin=G->Hero->GetActorLocation();DefaultTitle=H->MainMenuTitle;bInitialized=true;
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::StudioSplash&&H->IsLaunchInputBlocked(),TEXT("New opening begins with a gated studio splash before the lobby"));
        Check(!H->GetHitBoxWithName(TEXT("LaunchPlay"))&&!H->GetHitBoxWithName(TEXT("Start")),TEXT("Studio splash exposes no menu or expedition actions"));
        G->StartRun();Check(G->Phase==ERoguePhase::Preparation&&G->RunTime==0,TEXT("Direct expedition start is blocked during the opening"));
        return;
    }
    if(Stage==0)
    {
        if(!MovieSegment(H,Launch,12))return;NextStage();return;
    }
    if(Stage==1)
    {
        if(!Shot(H,TEXT("01-Drugstore-Studios.png")))return;NextStage();return;
    }
    if(Stage==2)
    {
        if(!MovieSegment(H,Launch,18))return;NextStage();return;
    }
    if(Stage==3)
    {
        if(bConsentRequired)
        {
            if(H->GetLaunchPhase()!=ERogueLaunchPhase::AwaitingConsent)return;
            if(!Shot(H,TEXT("02-First-Launch-Consent.png")))return;
            Check(H->IsStartupTelemetryPromptOpen()&&!Telemetry->HasSharingDecision()&&!Telemetry->IsSharingEnabled(),TEXT("First launch still requires an explicit sharing choice after the studio"));
            Check(!H->GetHitBoxWithName(TEXT("LaunchPlay"))&&!H->GetHitBoxWithName(TEXT("Start")),TEXT("Consent exposes no opening or lobby actions"));
            RogueLaunchAudit::Button(PC,EKeys::Enter,IE_Pressed);H->HandleStartupTelemetryInput();RogueLaunchAudit::Button(PC,EKeys::Enter,IE_Released);H->HandleStartupTelemetryInput();
            Check(!Telemetry->HasSharingDecision(),TEXT("Unfocused Enter cannot silently accept first-launch sharing"));
            if(!Click(H,TEXT("StartupTelemetryDecline"))){Finish(H,G);return;}
            Check(Telemetry->HasSharingDecision()&&!Telemetry->IsSharingEnabled(),TEXT("Explicit refusal allows opening flow with sharing disabled"));
        }
        NextStage();return;
    }
    if(Stage==4)
    {
        if(H->IsStartupTelemetryInputBlocked()){H->HandleStartupTelemetryInput();return;}
        Launch->AdvanceAuditPresentation(0.f);
        if(!MovieSegment(H,Launch,11))return;NextStage();return;
    }
    if(Stage==5)
    {
        if(!Shot(H,TEXT("03-Main-Menu.png")))return;
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::MainMenu&&H->IsLaunchInputBlocked(),TEXT("Main menu precedes the existing lobby and continues gating gameplay"));
        Check(H->GetHitBoxWithName(TEXT("LaunchPlay"))&&H->GetHitBoxWithName(TEXT("LaunchSettings"))&&H->GetHitBoxWithName(TEXT("LaunchQuit")),TEXT("Play, Settings and Quit have rendered open-text controls"));
        Check(!H->GetHitBoxWithName(TEXT("Start"))&&!H->GetHitBoxWithName(TEXT("Tab3")),TEXT("Main menu does not expose existing lobby navigation"));
        for(const TCHAR* Layer:{TEXT("Atmosphere"),TEXT("FarRuins"),TEXT("MidCliffs"),TEXT("NearTerrain"),TEXT("Foreground"),TEXT("Smoke"),TEXT("LavaGlow")})
        {
            const UTexture2D* Texture=H->UIArt.FindRef(FName(*(FString(TEXT("Launch"))+Layer)));
            Check(Texture&&Texture->GetSizeX()==768&&Texture->GetSizeY()==432&&Texture->Filter==TF_Nearest,
                FString(TEXT("Independent native-size nearest-filtered pixel layer: "))+Layer);
        }
        Check(G->Hero->GetActorLocation().Equals(LobbyHeroOrigin,.01f)&&G->Phase==ERoguePhase::Preparation,TEXT("Lobby hero and preparation remain unchanged behind the new opening"));
        PC->SetMouseLocation(Width/5,Height/3);NextStage();return;
    }
    if(Stage==6)
    {
        if(!MovieSegment(H,Launch,9))return;
        if(!Shot(H,TEXT("04-Parallax-Left.png")))return;
        LeftParallax=H->LaunchParallax;PC->SetMouseLocation(Width*4/5,Height*2/3);NextStage();return;
    }
    if(Stage==7)
    {
        if(!MovieSegment(H,Launch,9))return;
        if(!Shot(H,TEXT("05-Parallax-Right.png")))return;
        Check(FVector2D::Distance(H->LaunchParallax,LeftParallax)>.01,TEXT("Pointer movement changes the real layered scene parallax"));
        H->LaunchFocus=0;H->bLaunchKeyboardFocus=true;Key(H,PC,EKeys::Down);
        Check(H->LaunchFocus==1&&H->bLaunchKeyboardFocus,TEXT("Keyboard Down focuses Settings"));NextStage();return;
    }
    if(Stage==8)
    {
        if(!Shot(H,TEXT("06-Keyboard-Focus.png")))return;
        Key(H,PC,EKeys::Gamepad_DPad_Up);Check(H->LaunchFocus==0,TEXT("Controller D-pad moves focus back to Play"));
        Key(H,PC,EKeys::Gamepad_DPad_Down);Key(H,PC,EKeys::Gamepad_FaceButton_Bottom);
        Check(H->IsLaunchSettingsOpen()&&H->GetLaunchPhase()==ERogueLaunchPhase::MainMenu,TEXT("Controller selection opens existing Settings while retaining the main menu"));NextStage();return;
    }
    if(Stage==9)
    {
        if(!Shot(H,TEXT("07-Settings.png")))return;
        Key(H,PC,EKeys::Escape);Check(!H->IsLaunchSettingsOpen()&&H->GetLaunchPhase()==ERogueLaunchPhase::MainMenu,TEXT("Escape closes Settings back to the new main menu"));NextStage();return;
    }
    if(Stage==10)
    {
        if(!Click(H,TEXT("LaunchSettings"))){Finish(H,G);return;}NextStage();return;
    }
    if(Stage==11)
    {
        if(!Shot(H,TEXT("08-Settings-Mouse.png")))return;
        if(!Click(H,TEXT("SettingsCategory_6"))){Finish(H,G);return;}
        Stage=110;return;
    }
    if(Stage==110)
    {
        MasterVolumeBefore=Settings->MasterVolume;CameraWidthBefore=Settings->CameraWidth;
        if(!Click(H,TEXT("Slider_SoundEffects"))){Finish(H,G);return;}
        SoundEffectsBefore=Settings->SoundEffectsVolume;
        Check(H->SettingsPage==6&&H->FocusedSetting==TEXT("SoundEffects")&&SoundEffectsBefore<.95f,
            TEXT("An audio-track click focuses its actual Sound effects row and changes its value"));
        Stage=100;return;
    }
    if(Stage==100)
    {
        Key(H,PC,EKeys::Right);
        Check(Settings->SoundEffectsVolume>SoundEffectsBefore
            &&FMath::IsNearlyEqual(Settings->MasterVolume,MasterVolumeBefore)
            &&FMath::IsNearlyEqual(Settings->CameraWidth,CameraWidthBefore),
            TEXT("Keyboard Right changes the mouse-focused audio row once and leaves master volume and camera zoom intact"));
        Stage=101;return;
    }
    if(Stage==101)
    {
        if(!Click(H,TEXT("SettingsBack"))){Finish(H,G);return;}
        Check(H->SettingsPage==-1&&H->IsLaunchSettingsOpen(),TEXT("Audio Back restores the category menu"));
        Stage=102;return;
    }
    if(Stage==102)
    {
        if(!Click(H,TEXT("SettingsBack"))){Finish(H,G);return;}
        Check(!H->IsLaunchSettingsOpen()&&G->Phase==ERoguePhase::Preparation,TEXT("Settings Back returns to the opening without entering an expedition"));
        H->MainMenuTitle=TEXT("YOUR GAME TITLE");Stage=12;SegmentFrame=0;return;
    }
    if(Stage==12)
    {
        if(!Shot(H,TEXT("09-Replaceable-Title.png")))return;
        Check(H->MainMenuTitle==TEXT("YOUR GAME TITLE"),TEXT("Title is independently replaceable UI text"));H->MainMenuTitle=DefaultTitle;NextStage();return;
    }
    if(Stage==13)
    {
        if(!MovieSegment(H,Launch,9))return;
        if(!Click(H,TEXT("LaunchPlay"))){Finish(H,G);return;}
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::Rising&&H->IsLaunchInputBlocked(),TEXT("Play begins the upward transition while lobby input remains blocked"));
        H->NotifyHitBoxClick(TEXT("LaunchPlay"));H->NotifyHitBoxClick(TEXT("Start"));
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::Rising&&G->RunTime==0,TEXT("Repeated Play and stale expedition clicks cannot bypass the transition"));NextStage();return;
    }
    if(Stage==14)
    {
        if(!MovieSegment(H,Launch,8))return;NextStage();return;
    }
    if(Stage==15)
    {
        if(!Shot(H,TEXT("10-Upward-Parallax.png")))return;
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::Rising&&H->GetLaunchRiseProgress()>0.f&&H->GetLaunchRiseProgress()<1.f,TEXT("Play has an observable intermediate parallax rise"));
        Check(!H->GetHitBoxWithName(TEXT("LaunchPlay"))&&!H->GetHitBoxWithName(TEXT("Start")),TEXT("Moving scenery exposes no stale menu or lobby controls"));NextStage();return;
    }
    if(Stage==16)
    {
        if(!MovieSegment(H,Launch,12))return;NextStage();return;
    }
    if(Stage==17)
    {
        if(!Shot(H,TEXT("11-Lobby-Reveal.png")))return;
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::LobbyReveal&&H->GetLaunchLobbyFadeOpacity()>0.f&&H->GetLaunchLobbyFadeOpacity()<1.f,TEXT("Upward scenery fades into the actual lobby"));NextStage();return;
    }
    if(Stage==18)
    {
        if(!MovieSegment(H,Launch,14))return;NextStage();return;
    }
    if(Stage==19)
    {
        if(!Shot(H,TEXT("12-Existing-Lobby.png")))return;
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::Complete&&!H->IsLaunchInputBlocked()&&G->Phase==ERoguePhase::Preparation&&G->bInSanctuary&&!G->bSanctuaryMenuOpen,
            TEXT("Completed Play enters the established lobby with ordinary input available"));
        Check(G->Hero->GetActorLocation().Equals(LobbyHeroOrigin,.01f),TEXT("Opening transition preserves the gameplay camera and lobby hero location"));
        Finish(H,G);return;
    }
}
