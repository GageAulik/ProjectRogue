#include "RogueMenuOverhaulAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueAudio.h"
#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueWorldInteraction.h"
#include "RogueAudioState.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Components/AudioComponent.h"
#include "UObject/UObjectIterator.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/App.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace RogueMenuAudit
{
    FString Json(FString S){S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+S+TEXT("\"");}
    void MouseButton(APlayerController* PC,EInputEvent Event)
    {
        if(!PC||!PC->PlayerInput)return;
        PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,Event,Event==IE_Released?0.f:1.f));
        const TArray<UInputComponent*> Empty;PC->PlayerInput->ProcessInputStack(Empty,.016f,false);
    }
}
bool URogueMenuOverhaulAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueMenuOverhaulAudit"));}
bool URogueMenuOverhaulAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueMenuOverhaulAudit::Check(bool Passed,const FString& Description)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Passed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE MENU AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueMenuOverhaulAudit::Advance(){++Stage;StageStarted=FPlatformTime::Seconds();}
FVector2D URogueMenuOverhaulAudit::Pixel(FVector2D Logical) const
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;if(PC)PC->GetViewportSize(W,H);
    const float S=FMath::Min(W/1440.f,H/900.f);return FVector2D((W-1440*S)*.5f,(H-900*S)*.5f)+Logical*S;
}
bool URogueMenuOverhaulAudit::Click(ARogueHUD* HUD,FName Name,FVector2D Logical)
{
    const FVector2D P=Pixel(Logical);auto* PC=UGameplayStatics::GetPlayerController(this,0);
    PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
    const auto* Hit=HUD->GetHitBoxAtCoordinates(P,true);
    const bool Correct=Hit&&Hit->GetName()==Name;
    const bool Sent=Correct&&HUD->UpdateAndDispatchHitBoxClickEvents(P,IE_Pressed);
    HUD->UpdateAndDispatchHitBoxClickEvents(P,IE_Released);
    Check(Correct&&Sent,TEXT("Rendered screen-coordinate control: ")+Name.ToString());return Correct&&Sent;
}
bool URogueMenuOverhaulAudit::Shot(ARogueHUD* HUD,const FString& Name)
{
    // FScreenshotRequest is asynchronous. Keep this stage and its UI state
    // unchanged until the renderer has completed the requested frame.
    if(ShotPending){ShotPending=false;return true;}
    Check(HUD->GetTextOverflowCount()==0,TEXT("Zero text overflow: ")+Name);
    const FString Path=Folder/Name;Check(!IFileManager::Get().FileExists(*Path),TEXT("Capture starts with a fresh path: ")+Name);
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Path,false,false,false,FIntRect(),true);
    ShotPending=true;StageStarted=FPlatformTime::Seconds();return false;
}
void URogueMenuOverhaulAudit::Finish()
{
    if(Finished)return;Finished=true;
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"reading_scale\":%.2f,\"passed\":%d,\"failures\":%d,\"checks\":["),*RogueMenuAudit::Json(FDateTime::UtcNow().ToIso8601()),ReadingScale,Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueMenuAudit::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueMenuAudit::Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE MENU AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueMenuOverhaulAudit::Tick(float DeltaTime)
{
    if(Finished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>75){Check(false,TEXT("Menu audit completed inside its time bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;auto* S=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>();
    if(!G||!PC||!H||!S||!G->Progression||!G->Hero)return;
    if(Stage>0)FRogueAudio::Tick(this,DeltaTime);
    if(Stage==0)
    {
        if(Now-Started<4)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/MenuOverhaul"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueMenuLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FParse::Value(FCommandLine::Get(),TEXT("RogueMenuScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);
        Check(!G->Progression->IsPersistentProfile(),TEXT("Opt-in audit cannot modify the player profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        auto* P=G->Progression.Get();P->Obols=4000;P->SelectCharacter(TEXT("Hecate"));
        P->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(12),TEXT("Hecate"));
        Check(P->GetCharacterLevel(TEXT("Hecate"))==12&&P->GetCharacterLevel(TEXT("StyxWolf"))==1,TEXT("Displayed characters have independent permanent levels"));
        S->SetInterfaceScale(ReadingScale);G->OpenSanctuaryMenu(3);
        G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        if(FParse::Param(FCommandLine::Get(),TEXT("RogueTelemetryOptionsOnly")))
        {Stage=100;StageStarted=Now;return;}
        Advance();return;
    }
    if(Now-StageStarted<.75)return;
    if(Stage>=100)
    {
        auto* Telemetry=GetWorld()->GetGameInstance()->GetSubsystem<URogueTelemetrySubsystem>();
        if(!Telemetry){Check(false,TEXT("Playtest reporting settings exist"));Finish();return;}
        if(Stage==100)
        {if(!Shot(H,TEXT("01-Options-Entry.png")))return;Click(H,TEXT("OpenPlaytestData"),FVector2D(675,790));Advance();return;}
        if(Stage==101)
        {
            Check(!Telemetry->IsSharingEnabled(),TEXT("Fresh test preferences do not share reports"));
            if(!Shot(H,TEXT("02-Playtest-Data-Off.png")))return;
            Click(H,TEXT("TogglePlaytestData"),FVector2D(400,348));Advance();return;
        }
        if(Stage==102)
        {
            Check(Telemetry->IsSharingEnabled(),TEXT("Rendered opt-in control enables sharing"));
            Check(Telemetry->GetStatusText().Contains(TEXT("No reports are sent")),TEXT("Automated session suppresses report transmission even after opt-in"));
            if(!Shot(H,TEXT("03-Playtest-Data-On.png")))return;
            Click(H,TEXT("BackPlaytestData"),FVector2D(350,790));Advance();return;
        }
        if(Stage==103)
        {
            Click(H,TEXT("ResetView"),FVector2D(350,790));
            Check(Telemetry->IsSharingEnabled(),TEXT("Audio/display reset preserves an explicit data-sharing choice"));
            Click(H,TEXT("OpenPlaytestData"),FVector2D(675,790));Advance();return;
        }
        if(Stage==104)
        {
            Click(H,TEXT("TogglePlaytestData"),FVector2D(400,348));
            Check(!Telemetry->IsSharingEnabled(),TEXT("Rendered opt-out disables sharing"));Advance();return;
        }
        if(Stage==105)
        {
            FString PreferencesPath=FPaths::ProjectSavedDir()/TEXT("Telemetry");
#if !UE_BUILD_SHIPPING
            PreferencesPath/=TEXT("Development");
#endif
            PreferencesPath/=TEXT("Automation/preferences.json");
            FString Text;TSharedPtr<FJsonObject> Preferences;bool Enabled=true;
            const bool Saved=FFileHelper::LoadFileToString(Text,*PreferencesPath)
                && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Preferences)
                && Preferences.IsValid() && Preferences->TryGetBoolField(TEXT("enabled"),Enabled);
            Check(Saved&&!Enabled,TEXT("Opt-out is saved to the isolated preference file"));Finish();return;
        }
        return;
    }
    if(Stage==1)
    {
        if(!Shot(H,TEXT("01-Options.png")))return;
        Click(H,TEXT("SettingDown_MasterVolume"),FVector2D(805,330));
        Check(FMath::IsNearlyEqual(S->MasterVolume,.95f),TEXT("Master decrease button changes the actual setting"));
        // Test the actual slider route at its left endpoint. Its pointer is
        // refreshed by the rendered HUD before this click in the next stage.
        const FVector2D P=Pixel(FVector2D(862,384));PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
        Advance();return;
    }
    if(Stage==2)
    {
        if(SliderStep==0)
        {
            RogueMenuAudit::MouseButton(PC,IE_Pressed);
            Click(H,TEXT("Slider_SoundEffects"),FVector2D(862,384));
            Check(S->SoundEffectsVolume==0.f,TEXT("Sound-effects slider reaches true zero"));
            const FVector2D P=Pixel(FVector2D(1008,384));PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
            SliderStep=1;StageStarted=Now;return;
        }
        if(SliderStep==1)
        {
            Check(FMath::IsNearlyEqual(S->SoundEffectsVolume,.5f,.015f),TEXT("Holding and dragging the slider updates the live volume between rendered frames"));
            RogueMenuAudit::MouseButton(PC,IE_Released);
            const FVector2D P=Pixel(FVector2D(1260,760));PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
            SliderStep=2;StageStarted=Now;return;
        }
        Check(FMath::IsNearlyEqual(S->SoundEffectsVolume,.5f,.015f),TEXT("Releasing the slider ends dragging; later pointer movement preserves the value"));
        S->RestoreDefaults();S->SetInterfaceScale(ReadingScale);
        FRogueAudio::Play(this,TEXT("Victory"));FRogueAudio::Play(this,TEXT("WardenSealWarn"));FRogueAudio::Play(this,TEXT("XP"));FRogueAudio::Tick(this,.016f);
        TArray<TPair<TWeakObjectPtr<UAudioComponent>,float>> Voices;
        for(TObjectIterator<UAudioComponent> It;It;++It)if(It->GetWorld()==GetWorld()&&It->IsPlaying())Voices.Add({It.operator->(),It->VolumeMultiplier});
        Check(Voices.Num()>=3,TEXT("Actual UI, warning and XP components are playing before gain checks"));
        S->SetMasterVolume(.5f);S->SetSoundEffectsVolume(.4f);
        bool Scaled=true;for(const auto& V:Voices)if(V.Key.IsValid())Scaled&=FMath::IsNearlyEqual(V.Key->VolumeMultiplier,V.Value*.2f,.001f);
        Check(Scaled,TEXT("Master and SFX changes immediately scale already-playing components"));
        S->SetSoundEffectsVolume(0.f);bool Muted=true;for(const auto& V:Voices)if(V.Key.IsValid())Muted&=V.Key->VolumeMultiplier==0.f;
        Check(Muted,TEXT("SFX zero immediately mutes existing effects including XP"));
        S->SetSoundEffectsVolume(1.f);S->SetMasterVolume(0.f);Muted=true;for(const auto& V:Voices)if(V.Key.IsValid())Muted&=V.Key->VolumeMultiplier==0.f;
        Check(Muted,TEXT("Master zero immediately mutes existing effects including XP"));
        for(int32 I=0;I<20;++I)FRogueAudio::Play(this,TEXT("XP"));
        FRogueAudio::Play(this,TEXT("Health"));
        G->OpenSanctuaryMenu(7);Advance();return;
    }
    if(Stage==3)
    {
        const auto XP=FRogueAudio::GetXPDiagnostics(this);
        Check(XP.RequestedEvents>=1&&XP.CompletedEvents+XP.DiscardedEvents==XP.RequestedEvents&&XP.ActiveNotes==0&&XP.QueuedBytes==0,
            TEXT("Mute clears active pickup notes and creates no deferred sounds to replay on unmute"));
        S->RestoreDefaults();S->SetInterfaceScale(ReadingScale);
        if(!Shot(H,TEXT("02-Blessing-Upgrades.png")))return;
        const int32 Before=G->Progression->GetBlessingCapacity(TEXT("Hecate"),TEXT("BlessingReroll"));
        Click(H,TEXT("BlessingBuy_BlessingReroll"),FVector2D(350,688));
        Check(G->Progression->GetBlessingCapacity(TEXT("Hecate"),TEXT("BlessingReroll"))==Before+1,TEXT("Illustrated blessing card buys one permanent charge"));
        G->OpenSanctuaryMenu(4);Advance();return;
    }
    if(Stage==4){if(!Shot(H,TEXT("03-Character-Levels.png")))return;G->OpenSanctuaryMenu(0);Advance();return;}
    if(Stage==5)
    {
        if(!Shot(H,TEXT("04-Embark-Level.png")))return;G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        ARogueArena* Ground=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Ground=*It;break;}
        ERogueWorldSite Kind;FVector Relative;const FIntPoint Key(1,0);
        if(!Ground||!URogueExpedition::DescribeSite(Key,Kind,Relative)){Check(false,TEXT("Shrine fixture has a real logical site"));Finish();return;}
        const FVector Position(double(Key.X-Ground->LogicalOrigin.X)*ARogueArena::ChunkSize+Relative.X,double(Key.Y-Ground->LogicalOrigin.Y)*ARogueArena::ChunkSize+Relative.Y,0);
        G->Hero->SetActorLocation(Position);G->Hero->Health=G->Hero->Stats.MaxHealth;G->RunObols=0;
        Ground->RefreshStreaming(Position,true);G->Expedition->RefreshPresentation();G->InteractWorld();
        Check(G->Phase==ERoguePhase::Interacting&&G->GetRunInteractionChoices().Num()==3,TEXT("Production crossroads interaction presents exactly three offerings"));
        Advance();return;
    }
    if(Stage==6)
    {
        if(!Shot(H,TEXT("05-Three-Offerings.png")))return;
        const auto* Hit=H->GetHitBoxWithName(TEXT("WorldChoice0"));bool FullCard=Hit!=nullptr;
        for(FVector2D Point:{FVector2D(114,223),FVector2D(498,223),FVector2D(114,765),FVector2D(498,765),FVector2D(306,494)})FullCard&=Hit&&Hit->Contains(Pixel(Point));
        Check(FullCard,TEXT("Offering artwork, text, center and all four card corners share one clickable region"));
        Check(!H->GetHitBoxWithName(TEXT("WorldChoice1")),TEXT("Unavailable healing offering has no purchase hit target"));
        const FVector2D P=Pixel(FVector2D(1120,494));PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));H->UpdateKeywordInspection(true,true);
        const int32 Before=G->Expedition->GetUsedSiteCount();H->NotifyHitBoxClick(TEXT("WorldChoice0"));
        Check(H->IsKeywordSourceCaptured()&&G->Phase==ERoguePhase::Interacting&&G->Expedition->GetUsedSiteCount()==Before,TEXT("Alt captures shrine terms and prevents offering acceptance"));
        Advance();return;
    }
    if(Stage==7)
    {
        if(KeywordStep==0)
        {
            FName Term;FVector2D Position;
            const bool Found=H->FindKeywordHit(TEXT("MoveSpeed"),Term,Position);
            if(Found)H->NotifyHitBoxClick(Term);
            Check(Found&&H->GetInspectedKeyword()==TEXT("MoveSpeed"),TEXT("A dotted-underlined shrine term opens its real glossary definition"));
            KeywordStep=1;StageStarted=Now;return;
        }
        if(!Shot(H,TEXT("06-Shrine-Keyword-Inspection.png")))return;H->UpdateKeywordInspection(false,true);H->UpdateKeywordInspection(false,true);
        Advance();return;
    }
    if(Stage==8)
    {
        const int32 Used=G->Expedition->GetUsedSiteCount();Click(H,TEXT("WorldChoice0"),FVector2D(306,494));H->NotifyHitBoxClick(TEXT("WorldChoice0"));
        Check(G->Expedition->GetUsedSiteCount()==Used+1&&G->Phase==ERoguePhase::Playing,TEXT("Full-card click consumes one shrine; duplicate callback cannot consume twice"));
        G->TogglePause();H->NotifyHitBoxClick(TEXT("PauseSettings"));Advance();return;
    }
    if(Stage==9)
    {
        if(!Shot(H,TEXT("07-Pause-Options.png")))return;const float Time=G->RunTime;G->Tick(.25f);
        Check(G->Phase==ERoguePhase::Paused&&H->IsPauseSettingsOpen()&&G->RunTime==Time,TEXT("Pause options preserve paused simulation"));Advance();return;
    }
    if(Stage==10)Finish();
}
