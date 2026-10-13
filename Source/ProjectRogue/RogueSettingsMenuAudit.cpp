#include "RogueSettingsMenuAudit.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RoguePlayerController.h"
#include "RogueInputBindings.h"
#include "RogueSettings.h"
#include "RogueLaunchFlow.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueAudio.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"

namespace RogueSettingsReview
{
const TCHAR* Pages[]={TEXT("Gameplay"),TEXT("Loot-Filter"),TEXT("Controls"),TEXT("Accessibility"),
    TEXT("Display"),TEXT("Graphics"),TEXT("Audio"),TEXT("Text"),TEXT("Playtest-Data")};
FString Json(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));
    return TEXT("\"")+Value+TEXT("\"");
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
void ControllerKey(APlayerController* PC,const FKey& Key)
{
    // PlayerTick performs its own input-stack pass. Queue directly here so the
    // just-pressed event is not consumed by an extra preprocessing pass.
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.f));PC->PlayerTick(.016f);
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));PC->PlayerTick(.016f);
}
}

bool URogueSettingsMenuAudit::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()
        &&FParse::Param(FCommandLine::Get(),TEXT("RogueSettingsMenuAudit"))
        &&FParse::Param(FCommandLine::Get(),TEXT("RogueSettingsFixedCapture"));
}
bool URogueSettingsMenuAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueSettingsMenuAudit::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE SETTINGS REVIEW %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueSettingsMenuAudit::MoveTo(int32 Next){Stage=Next;ReadyAt=FPlatformTime::Seconds()+.16;}
bool URogueSettingsMenuAudit::Shot(ARogueHUD* H,const FString& Name)
{
    const FString Path=Folder/Name;
    if(bShotPending)
    {
        if(IFileManager::Get().FileSize(*Path)<=1024)return false;
        bShotPending=false;PendingShot.Reset();return true;
    }
    Check(H->GetTextOverflowCount()==0,TEXT("No clipped or overflowing text: ")+Name);
    Check(!IFileManager::Get().FileExists(*Path),TEXT("Fresh unretouched renderer capture: ")+Name);
    Shots.Add(Name);PendingShot=Name;ShotAt=FPlatformTime::Seconds();bShotPending=true;
    FScreenshotRequest::RequestScreenshot(Path,false,false,false,FIntRect(),true);return false;
}
bool URogueSettingsMenuAudit::Click(ARogueHUD* H,FName Id,float Fraction)
{
    const auto* Hit=H->GetHitBoxWithName(Id);
    if(!Hit){Check(false,TEXT("Rendered control exists: ")+Id.ToString());return false;}
    FVector2D Min(Width,Height),Max(-1,-1);
    for(int32 Y=2;Y<Height;Y+=4)for(int32 X=2;X<Width;X+=4)if(Hit->Contains(FVector2D(X,Y)))
    {Min.X=FMath::Min(Min.X,double(X));Min.Y=FMath::Min(Min.Y,double(Y));Max.X=FMath::Max(Max.X,double(X));Max.Y=FMath::Max(Max.Y,double(Y));}
    FVector2D Position(FMath::Lerp(Min.X,Max.X,double(Fraction)),(Min.Y+Max.Y)*.5);
    if(Id.ToString().StartsWith(TEXT("Slider_")))
    {
        // Slider rows include their labels. Exercise the visible track itself,
        // whose editable fill is inset five design pixels from either end.
        if(const FBox2D* Track=H->SettingsSliderTracks.Find(FName(*Id.ToString().Mid(7))))
            Position=H->SettingsOrigin+FVector2D(Track->Min.X+5+(Track->GetSize().X-10)*Fraction,Track->GetCenter().Y)*H->SettingsScale;
    }
    const FVector2D ScreenPosition=H->CanvasToScreen(Position);
    const auto* Actual=H->GetHitBoxAtScreenCoordinates(ScreenPosition,true);
    const bool bCorrect=Max.X>=0&&Actual&&Actual->GetName()==Id;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(FMath::RoundToInt(ScreenPosition.X),FMath::RoundToInt(ScreenPosition.Y));
    // Dispatch the same physical hit region as AHUD; synchronous slider changes
    // must also receive the newly moved pointer before the next render.
    H->Pointer=(Position-H->UIOrigin)/H->UIScale;
    const bool bSent=bCorrect&&H->UpdateAndDispatchHitBoxClickEvents(ScreenPosition,IE_Pressed);
    H->UpdateAndDispatchHitBoxClickEvents(ScreenPosition,IE_Released);
    if(!bCorrect||!bSent)UE_LOG(LogTemp,Display,TEXT("ROGUE SETTINGS REVIEW click wanted=%s hit=%s dispatched=%d canvas=(%.1f,%.1f) screen=(%.1f,%.1f)"),
        *Id.ToString(),Actual?*Actual->GetName().ToString():TEXT("None"),bSent,Position.X,Position.Y,ScreenPosition.X,ScreenPosition.Y);
    Check(bCorrect&&bSent,TEXT("Screen-coordinate click reaches production control: ")+Id.ToString());return bCorrect&&bSent;
}
bool URogueSettingsMenuAudit::Key(ARogueHUD* H,APlayerController* PC,const FKey& Input)
{
    RogueSettingsReview::Button(PC,Input,IE_Pressed);
    const bool bReached=PC->WasInputKeyJustPressed(Input);
    const bool bHandled=H->IsLaunchInputBlocked()?H->HandleLaunchInput(0.f):H->HandleSettingsInput();
    RogueSettingsReview::Button(PC,Input,IE_Released);
    if(H->IsLaunchInputBlocked())H->HandleLaunchInput(0.f);else H->HandleSettingsInput();
    Check(bReached&&bHandled,TEXT("Simulated key reaches shared settings navigation: ")+Input.ToString());return bReached&&bHandled;
}
void URogueSettingsMenuAudit::CheckPanel(ARogueHUD* H,int32 Page)
{
    Check(H->SettingsPage==Page,TEXT("Opened requested settings category: ")+FString(RogueSettingsReview::Pages[Page]));
    Check(H->GetHitBoxWithName(TEXT("SettingsBack"))!=nullptr,TEXT("Panel exposes Back at ")+FString(RogueSettingsReview::Pages[Page]));
    bool bInside=true;
    for(const auto& Pair:H->SettingsRegions)
    {
        const FVector2D Min=H->CanvasToScreen(H->SettingsOrigin+Pair.Value.Min*H->SettingsScale);
        const FVector2D Max=H->CanvasToScreen(H->SettingsOrigin+Pair.Value.Max*H->SettingsScale);
        bInside&=Min.X>=0&&Min.Y>=0&&Max.X<=Width+1&&Max.Y<=Height+1;
    }
    Check(bInside,TEXT("Every interactive row and footer stays inside viewport: ")+FString(RogueSettingsReview::Pages[Page]));
    Check(!H->GetHitBoxWithName(TEXT("LaunchPlay"))&&!H->GetHitBoxWithName(TEXT("LaunchQuit")),TEXT("Settings blocks underlying title actions"));
}
void URogueSettingsMenuAudit::Finish(ARogueHUD* H,ARogueGameMode* G)
{
    if(bFinished)return;bFinished=true;
    if(Folder.IsEmpty())
    {
        UE_LOG(LogTemp,Error,TEXT("ROGUE SETTINGS REVIEW could not initialize; no evidence report was created"));
        FPlatformMisc::RequestExitWithStatus(false,1);return;
    }
    if(G&&G->Progression)
    {
        TArray<FGuid> Current;for(const auto& Item:G->Progression->Inventory)Current.Add(Item.Id);
        Check(!G->Progression->IsPersistentProfile()&&G->Progression->GetActiveCharacterId()==Character
            &&G->Progression->GetCharacterExperience()==Experience&&G->Progression->Obols==Obols
            &&Current==Inventory&&G->Progression->Equipped==Equipment&&G->Progression->TalentRanks==Talents,
            TEXT("Review preserves account currency, XP, equipment, inventory identities and talents"));
    }
    for(const auto& Name:Shots)Check(RogueSettingsReview::PngSize(Folder/Name)==FIntPoint(Width,Height),TEXT("Raw snapshot has requested dimensions: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"width\":%d,\"height\":%d,\"reading_scale\":%.2f,\"frames_are_unretouched\":true,\"passed\":%d,\"failures\":%d,\"checks\":["),
        *RogueSettingsReview::Json(FDateTime::UtcNow().ToIso8601()),Width,Height,ReadingScale,Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueSettingsReview::Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueSettingsReview::Json(Shots[I]);}Report+=TEXT("]}");
    const bool bSaved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE SETTINGS REVIEW COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,bSaved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!bSaved?1:0);
}

void URogueSettingsMenuAudit::Tick(float DeltaTime)
{
    if(bFinished)return;
    const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Instance=GetWorld()->GetGameInstance();auto* Launch=Instance?Instance->GetSubsystem<URogueLaunchSubsystem>():nullptr;
    auto* P=Instance?Instance->GetSubsystem<URogueSettings>():nullptr;auto* T=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    if(Now-Started>600||(bShotPending&&IFileManager::Get().FileSize(*(Folder/PendingShot))<=1024&&Now-ShotAt>120))
    {Check(false,TEXT("Settings review or screenshot timed out"));Finish(H,G);return;}
    if(!G||!G->Hero||!G->Progression||!H||!Launch||!P||!T||!PC->PlayerInput)return;
    if(!bInitialized)
    {
        if(!H->HasImportedFonts()||!T->AreSharingPreferencesLoaded())return;
        PC->GetViewportSize(Width,Height);if(Width<=0||Height<=0)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/SettingsMenu"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueSettingsLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FString User;const bool bIsolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),User)&&!User.IsEmpty()
            &&FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(User));
        Check(bIsolated&&!G->Progression->IsPersistentProfile(),TEXT("Explicit isolated user directory and transient player profile"));
        if(!bIsolated||G->Progression->IsPersistentProfile()){Finish(H,G);return;}
        FParse::Value(FCommandLine::Get(),TEXT("RogueSettingsScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);P->SetInterfaceScale(ReadingScale);
        Character=G->Progression->GetActiveCharacterId();Experience=G->Progression->GetCharacterExperience();Obols=G->Progression->Obols;
        for(const auto& Item:G->Progression->Inventory)Inventory.Add(Item.Id);Equipment=G->Progression->Equipped;Talents=G->Progression->TalentRanks;
        bSharingBefore=T->IsSharingEnabled();bSharingDecisionBefore=T->HasSharingDecision();bInitialized=true;
        // Initialize the fixed presentation clock before advancing it. On a
        // slow first load the controller may not have started the flow yet;
        // advancing first would make that future timestamp the splash start.
        Launch->AdvanceAuditPresentation(0.f);MoveTo(1);return;
    }
    if(Now<ReadyAt)return;
    if(Stage==1)
    {
        Launch->AdvanceAuditPresentation(.1f);
        const auto& Flow=Launch->GetState();
        // Readiness requires both the real phase and a completed HUD draw.
        // Asset warmup and delayed startup cannot turn a splash into title
        // evidence merely because a fixed amount of wall time elapsed.
        if(Flow.Phase!=ERogueLaunchPhase::MainMenu||Flow.PhaseElapsed()<.8f
            ||H->bLaunchInputDrain||!H->GetHitBoxWithName(TEXT("LaunchSettings")))return;
        Check(true,TEXT("Title phase finished fading and rendered its Settings control"));
        MoveTo(2);return;
    }
    if(Stage==2)
    {
        if(!Shot(H,TEXT("01-Title.png")))return;
        if(!Click(H,TEXT("LaunchSettings"))){Finish(H,G);return;}MoveTo(3);return;
    }
    if(Stage==3)
    {
        if(!Shot(H,TEXT("02-Categories.png")))return;
        Check(H->SettingsPage==-1&&H->IsLaunchSettingsOpen(),TEXT("Opening Settings starts at the narrow category menu over the title"));
        bool bAllCategories=true;for(int32 I=0;I<9;++I)bAllCategories&=H->GetHitBoxWithName(FName(*FString::Printf(TEXT("SettingsCategory_%d"),I)))!=nullptr;
        Check(bAllCategories,TEXT("All nine category rows are available with live hit regions"));
        MoveTo(10);return;
    }
    if(Stage>=10&&Stage<37)
    {
        const int32 Page=(Stage-10)/3,Step=(Stage-10)%3;
        if(Step==0)
        {if(!Click(H,FName(*FString::Printf(TEXT("SettingsCategory_%d"),Page)))){Finish(H,G);return;}MoveTo(Stage+1);return;}
        if(Step==1)
        {
            const FString Name=FString::Printf(TEXT("%02d-%s.png"),Page+3,RogueSettingsReview::Pages[Page]);
            if(!Shot(H,Name))return;CheckPanel(H,Page);MoveTo(Stage+1);return;
        }
        Key(H,PC,Page%2?EKeys::Gamepad_FaceButton_Right:EKeys::Escape);
        Check(H->SettingsPage==-1&&H->SettingsFocus==Page&&H->IsLaunchSettingsOpen(),TEXT("Back restores visited category and keeps Settings open: ")+FString(RogueSettingsReview::Pages[Page]));
        MoveTo(Page==8?70:Stage+1);return;
    }
    if(Stage==70){if(!Click(H,TEXT("SettingsCategory_2"))){Finish(H,G);return;}MoveTo(71);return;}
    if(Stage==71)
    {
        if(!Click(H,TEXT("Bind_Interact"))){Finish(H,G);return;}
        const auto* Controller=Cast<ARoguePlayerController>(PC);
        Check(Controller&&Controller->IsBindingCaptureActive(),TEXT("Selecting actual Interact binding begins keyboard capture"));MoveTo(72);return;
    }
    if(Stage==72)
    {
        if(!Shot(H,TEXT("16-Controls-Remapping.png")))return;
        RogueSettingsReview::ControllerKey(PC,EKeys::F);
        const auto* Controller=Cast<ARoguePlayerController>(PC);
        Check(Controller&&!Controller->IsBindingCaptureActive()&&ARoguePlayerController::GetInteractKey()==EKeys::F,
            TEXT("Captured F becomes the gameplay Interact key without leaving Settings"));MoveTo(73);return;
    }
    if(Stage==73){if(!Click(H,TEXT("Bind_Interact"))){Finish(H,G);return;}MoveTo(74);return;}
    if(Stage==74)
    {
        RogueSettingsReview::ControllerKey(PC,EKeys::W);
        const auto* Controller=Cast<ARoguePlayerController>(PC);
        Check(Controller&&Controller->IsBindingCaptureActive()&&!Controller->GetBindingCaptureMessage().IsEmpty()
            &&ARoguePlayerController::GetInteractKey()==EKeys::F,TEXT("Duplicate movement key is rejected with binding unchanged and conflict feedback"));
        MoveTo(75);return;
    }
    if(Stage==75){if(!Shot(H,TEXT("17-Controls-Conflict.png")))return;MoveTo(76);return;}
    if(Stage==76)
    {
        RogueSettingsReview::ControllerKey(PC,EKeys::Escape);
        const auto* Controller=Cast<ARoguePlayerController>(PC);
        Check(Controller&&!Controller->IsBindingCaptureActive()&&H->SettingsPage==2&&H->IsLaunchSettingsOpen()
            &&ARoguePlayerController::GetInteractKey()==EKeys::F,TEXT("Escape cancels capture and drains input without closing Controls"));MoveTo(77);return;
    }
    if(Stage==77)
    {
        if(!Click(H,TEXT("SettingsReset"))){Finish(H,G);return;}
        Check(ARoguePlayerController::GetInteractKey()==EKeys::E,TEXT("Controls Reset restores actual gameplay bindings"));MoveTo(78);return;
    }
    if(Stage==78){Key(H,PC,EKeys::Escape);MoveTo(40);return;}
    if(Stage==40){if(!Click(H,TEXT("SettingsCategory_6"))){Finish(H,G);return;}MoveTo(41);return;}
    if(Stage==41)
    {
        CameraBefore=P->CameraWidth;MasterBefore=P->MasterVolume;
        if(!Click(H,TEXT("Slider_SoundEffects"),.4f)){Finish(H,G);return;}
        EffectsBefore=P->SoundEffectsVolume;
        Check(EffectsBefore>.2f&&EffectsBefore<.7f&&H->FocusedSetting==TEXT("SoundEffects"),TEXT("Clicking audio track sets its actual value and focus"));
        MoveTo(42);return;
    }
    if(Stage==42)
    {
        Key(H,PC,EKeys::Right);
        Check(P->SoundEffectsVolume>EffectsBefore&&FMath::IsNearlyEqual(P->MasterVolume,MasterBefore)&&FMath::IsNearlyEqual(P->CameraWidth,CameraBefore),TEXT("Keyboard adjustment follows mouse-selected slider without changing another setting"));
        MoveTo(43);return;
    }
    if(Stage==43)
    {
        if(!Click(H,TEXT("SettingsReset"))){Finish(H,G);return;}
        Check(FMath::IsNearlyEqual(P->MasterVolume,1.f)&&FMath::IsNearlyEqual(P->SoundEffectsVolume,1.f)
            &&FMath::IsNearlyEqual(P->CameraWidth,CameraBefore)&&FMath::IsNearlyEqual(P->InterfaceScale,ReadingScale)
            &&T->IsSharingEnabled()==bSharingBefore&&T->HasSharingDecision()==bSharingDecisionBefore,
            TEXT("Audio reset restores its own values and preserves viewing preferences and sharing consent"));
        MoveTo(44);return;
    }
    if(Stage==44){Key(H,PC,EKeys::Escape);MoveTo(45);return;}
    if(Stage==45){if(!Click(H,TEXT("SettingsCategory_0"))){Finish(H,G);return;}MoveTo(46);return;}
    if(Stage==46)
    {
        if(!Click(H,TEXT("ToggleDamageNumbers"))){Finish(H,G);return;}
        Check(!P->bShowDamageNumbers&&P->bShowCriticalNumbers&&P->bShowHealingNumbers,TEXT("Normal damage switch changes independently of critical hits and healing"));MoveTo(47);return;
    }
    if(Stage==47)
    {
        if(!Click(H,TEXT("SettingsReset"))){Finish(H,G);return;}
        Check(P->bShowDamageNumbers&&P->bShowCriticalNumbers&&P->bShowHealingNumbers,TEXT("Gameplay reset restores combat-number presentation"));MoveTo(48);return;
    }
    if(Stage==48){Key(H,PC,EKeys::Escape);MoveTo(49);return;}
    if(Stage==49)
    {
        Key(H,PC,EKeys::Escape);Check(!H->IsLaunchSettingsOpen()&&H->LaunchFocus==1,TEXT("Second Back closes Settings and restores title Settings focus"));MoveTo(50);return;
    }
    if(Stage==50)
    {
        if(!Click(H,TEXT("LaunchPlay"))){Finish(H,G);return;}
        const bool Rising=H->GetLaunchPhase()==ERogueLaunchPhase::Rising;
        Check(Rising,TEXT("Play begins the existing title-to-lobby transition"));
        if(!Rising){Finish(H,G);return;}
        MoveTo(51);return;
    }
    if(Stage==51)
    {
        Launch->AdvanceAuditPresentation(.1f);
        if(H->GetLaunchPhase()!=ERogueLaunchPhase::Complete||H->bLaunchInputDrain)return;
        MoveTo(52);return;
    }
    if(Stage==52)
    {
        Check(H->GetLaunchPhase()==ERogueLaunchPhase::Complete,TEXT("Title still enters the original lobby after Settings"));
        RogueSettingsReview::ControllerKey(PC,FRogueInputBindings::GetKey(TEXT("Settings")));MoveTo(53);return;
    }
    if(Stage==53)
    {
        if(!Shot(H,TEXT("12-Lobby-Categories.png")))return;
        Check(H->IsSettingsMenuOpen()&&H->SettingsPage==-1&&G->bInSanctuary,TEXT("Lobby opens the same category menu"));
        if(!Click(H,TEXT("SettingsCategory_5"))){Finish(H,G);return;}MoveTo(54);return;
    }
    if(Stage==54)
    {if(!Shot(H,TEXT("13-Lobby-Graphics.png")))return;CheckPanel(H,5);Key(H,PC,EKeys::Gamepad_FaceButton_Right);MoveTo(55);return;}
    if(Stage==55)
    {
        Key(H,PC,EKeys::Gamepad_FaceButton_Right);
        Check(!H->IsSettingsMenuOpen()&&!G->bSanctuaryMenuOpen&&G->Phase==ERoguePhase::Preparation,TEXT("Lobby Back closes Settings and returns to the unchanged lobby"));
        MoveTo(155);return;
    }
    if(Stage==155)
    {
        const auto* Controller=Cast<ARoguePlayerController>(PC);
        Check(Controller&&!Controller->IsManualAimEnabled()&&!Controller->bShowMouseCursor,
            TEXT("Closing keyboard-opened lobby Settings restores the ordinary hidden-pointer movement mode"));
        G->StartRun();G->TogglePause();PausedRunTime=G->RunTime;MoveTo(56);return;
    }
    if(Stage==56)
    {
        Check(G->Phase==ERoguePhase::Paused,TEXT("Disposable descent is paused for its Settings entry"));
        if(!Click(H,TEXT("PauseSettings"))){Finish(H,G);return;}MoveTo(57);return;
    }
    if(Stage==57)
    {
        if(!Shot(H,TEXT("14-Paused-Descent-Categories.png")))return;
        Check(H->IsPauseSettingsOpen()&&H->SettingsPage==-1,TEXT("Paused descent opens the same category menu"));
        if(!Click(H,TEXT("SettingsCategory_0"))){Finish(H,G);return;}MoveTo(58);return;
    }
    if(Stage==58)
    {if(!Shot(H,TEXT("15-Paused-Descent-Gameplay.png")))return;CheckPanel(H,0);Key(H,PC,EKeys::Escape);MoveTo(59);return;}
    if(Stage==59)
    {
        Key(H,PC,EKeys::Escape);
        Check(!H->IsPauseSettingsOpen()&&G->Phase==ERoguePhase::Paused&&FMath::IsNearlyEqual(G->RunTime,PausedRunTime),TEXT("Closing settings restores pause menu without resuming or advancing the descent"));
        Finish(H,G);return;
    }
}
