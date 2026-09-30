#include "RogueAudioValidationSubsystem.h"
#include "RogueAudio.h"
#include "RogueAudioState.h"
#include "RogueAudioSchedule.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

namespace RogueAudioAudit
{
    FString Json(FString S)
    {S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));return TEXT("\"")+S+TEXT("\"");}
}
bool URogueAudioValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const TCHAR* Cmd=FCommandLine::Get();
    if(!Super::ShouldCreateSubsystem(Outer)||!FApp::IsUnattended()||!FParse::Param(Cmd,TEXT("RogueAudioAudit")))return false;
    for(const TCHAR* Other:{TEXT("RogueKeywordAudit"),TEXT("RogueUnboundAudit"),TEXT("RogueSmoke"),TEXT("RogueBalance"),TEXT("RogueChronicleAudit"),
        TEXT("RoguePursuitAudit"),TEXT("RogueWayfarerAudit"),TEXT("RoguePanAudit"),TEXT("RogueGearAudit"),TEXT("RogueTalentAudit"),TEXT("RogueRefinement"),TEXT("RogueUIPolish"),TEXT("RogueAscension")})
        if(FParse::Param(Cmd,Other))return false;
    return true;
}
bool URogueAudioValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueAudioValidationSubsystem::Check(bool Result,const FString& Description)
{
    Checks.Add(FString(Result?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Result)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE AUDIO AUDIT %s: %s"),Result?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueAudioValidationSubsystem::ProtectFiles()
{
    TArray<FString> Roots={FPaths::ProjectSavedDir()};
    FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());FPaths::NormalizeDirectoryName(Directory);
    for(int32 Depth=0;Depth<7;++Depth)
    {
        if(IFileManager::Get().FileExists(*(Directory/TEXT("ProjectRogue.uproject"))))
        {Roots.AddUnique(Directory/TEXT("Saved"));Roots.AddUnique(Directory/TEXT("Packaged/Windows/ProjectRogue/Saved"));break;}
        const FString Parent=FPaths::GetPath(Directory);if(Parent==Directory||Parent.IsEmpty())break;Directory=Parent;
    }
    for(const FString& Root:Roots)for(const TCHAR* Relative:{TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),
        TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
    {
        const FString Path=FPaths::ConvertRelativePathToFull(Root/Relative);if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path))continue;
        if(!IFileManager::Get().FileExists(*Path)){AbsentFiles.Add(Path);continue;}
        TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);Check(Read,TEXT("Read-only player-file snapshot: ")+Path);
        if(Read)ProtectedFiles.Add(Path,MoveTemp(Bytes));
    }
}
void URogueAudioValidationSubsystem::Shot(const FString& Name)
{
    const FString Path=Folder/Name;
    // Only this audit's explicitly named capture is replaced. Requiring an
    // absent target before requesting the frame excludes stale screenshots.
    if(IFileManager::Get().FileExists(*Path))IFileManager::Get().Delete(*Path,false,true);
    Check(!IFileManager::Get().FileExists(*Path),TEXT("Capture target is clear before the rendered request: ")+Name);
    ShotRequestedUtc.Add(Name,FDateTime::UtcNow());Shots.Add(Name);
    FScreenshotRequest::RequestScreenshot(Path,false,false,false,FIntRect(),true);
}
void URogueAudioValidationSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);}
    for(const auto& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No new player file written: ")+Path);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Audio audit uses explicitly transient progression"));
    for(const FString& Name:Shots)
    {
        // FWindowsPlatformFile deliberately exposes whole-second timestamps.
        const FDateTime Requested=ShotRequestedUtc.FindRef(Name);
        const FDateTime WholeSecond(Requested.GetYear(),Requested.GetMonth(),Requested.GetDay(),Requested.GetHour(),Requested.GetMinute(),Requested.GetSecond());
        Check(IFileManager::Get().FileSize(*(Folder/Name))>1024&&IFileManager::Get().GetTimeStamp(*(Folder/Name))>=WholeSecond,TEXT("Fresh rendered capture: ")+Name);
    }
    const auto D=FRogueAudio::GetDiagnostics(this);const auto XP=FRogueAudio::GetXPDiagnostics(this);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Real audio-component playback of every authored cue, deterministic variation, saturation, threat ducking, protected pickups and XP, GC and shutdown. Component starts prove engine acceptance, not subjective listening quality. Explicit transient progression.\",\"passed\":%d,\"failures\":%d,\"elapsed_seconds\":%.3f,\"remaining_voices\":%d,\"remaining_xp\":%d,\"checks\":["),
        *RogueAudioAudit::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,FPlatformTime::Seconds()-Began,D.ActiveEffectVoices,XP.ActiveNotes);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueAudioAudit::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueAudioAudit::Json(Shots[I]);}Report+=TEXT("]}");
    if(Folder.IsEmpty())Folder=FPaths::ProjectSavedDir()/TEXT("Validation/AudioAudit");IFileManager::Get().MakeDirectory(*Folder,true);
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE AUDIO AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueAudioValidationSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(Began==0)Began=Now;
    if(Now-Began>44){Check(false,TEXT("Bounded real-device audio audit timed out"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!Game||!Game->Progression||!Game->Hero||!PC)return;
    if(Stage>0)FRogueAudio::Tick(this,DeltaTime);
    if(Stage==0)
    {
        if(Now-Began<2)return;StartedUtc=FDateTime::UtcNow();Folder=FPaths::ProjectSavedDir()/TEXT("Validation/AudioAudit");
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueAudioLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);ProtectFiles();
        Check(FApp::IsUnattended()&&!Game->Progression->IsPersistentProfile(),TEXT("Unattended startup never opens a persistent profile"));
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->Progression=Profile;
        Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        FRogueAudio::Shutdown(this);FRogueAudio::Preload(this);
        Check(GetWorld()->AllowAudioPlayback(),TEXT("World allows real audio playback"));
        Check(FRogueAudio::GetDiagnostics(this).LoadedSamples==28,TEXT("All twenty-eight authored SoundWaves loaded"));
        for(FName Cue:FRogueAudio::GetSupportedCues())if(Cue!=TEXT("MeleeImpact"))
            for(int32 Variant=0;Variant<FRogueAudio::GetSamplePaths(Cue).Num();++Variant)Playlist.Add(Cue);
        Check(Playlist.Num()==28,TEXT("Playlist exercises every authored sample alternative"));
        Game->Announcement=TEXT("Audio audit: authored combat and warning cues");Game->AnnouncementRemaining=100;
        Shot(TEXT("01-AuthoredCuePlaylist.png"));Stage=1;StageAt=Now-.8;return;
    }
    if(Stage==1)
    {
        if(Now-StageAt<.8)return;StageAt=Now;
        if(NextCue<Playlist.Num())
        {
            const FName Cue=Playlist[NextCue++];const auto Before=FRogueAudio::GetDiagnostics(this);FRogueAudio::Play(this,Cue);const auto After=FRogueAudio::GetDiagnostics(this);
            Check(After.SampledEvents==Before.SampledEvents+1&&After.FallbackEvents==Before.FallbackEvents,TEXT("Actual authored sample starts: ")+Cue.ToString()+FString::Printf(TEXT(" [%d]"),NextCue));
            Check(After.ActiveEffectVoices<=FRogueAudioSchedule::MaxVoices,TEXT("Playlist stays within effect budget: ")+Cue.ToString());
            Game->Announcement=TEXT("Audio audit: ")+Cue.ToString();return;
        }
        Stage=2;return;
    }
    if(Stage==2)
    {
        if(Now-StageAt<2.3)return;
        Game->Phase=ERoguePhase::Playing;
        FRogueAudio::Shutdown(this);FRogueAudio::Preload(this);
        for(FName Cue:{FName(TEXT("Sword")),FName(TEXT("Spear")),FName(TEXT("Bow")),FName(TEXT("Staff")),FName(TEXT("SwordImpact")),FName(TEXT("SpearImpact"))})FRogueAudio::Play(this,Cue);
        for(FName Cue:{FName(TEXT("Menu")),FName(TEXT("Embark")),FName(TEXT("Blink")),FName(TEXT("Forge"))})FRogueAudio::Play(this,Cue);
        for(FName Cue:{FName(TEXT("Loot")),FName(TEXT("Health")),FName(TEXT("Magnet")),FName(TEXT("LevelUp"))})FRogueAudio::Play(this,Cue);
        const auto Full=FRogueAudio::GetDiagnostics(this);Check(Full.ActiveEffectVoices==10,TEXT("Six combat plus four UI voices fill their budget; pickups use independent immediate voices"));
        FRogueAudio::Play(this,TEXT("WardenSealWarn"));const auto Warn=FRogueAudio::GetDiagnostics(this);
        Check(Warn.SampledEvents==Full.SampledEvents+1&&Warn.ActiveWarnings==1&&Warn.PreemptedVoices==1,TEXT("A real Warden warning preempts combat immediately at saturation"));
        Check(Warn.CombatGain<=.281f,TEXT("Warning immediately ducks competing combat to twenty-eight percent"));
        for(int32 I=0;I<5;++I)for(FName Cue:{FName(TEXT("Loot")),FName(TEXT("Health")),FName(TEXT("Magnet")),FName(TEXT("LevelUp"))})FRogueAudio::Play(this,Cue);
        for(int32 I=0;I<500;++I)FRogueAudio::Play(this,TEXT("XP"));
        const auto Queued=FRogueAudio::GetDiagnostics(this);StressStarts=Queued.StartedEvents;StressFallbacks=Queued.FallbackEvents;
        Check(Queued.PendingProtectedEvents==0&&Queued.StartedEvents==Warn.StartedEvents+20,
            TEXT("All twenty pickup sounds start immediately outside the occupied combat/UI budget"));
        const auto ImmediateXP=FRogueAudio::GetXPDiagnostics(this);
        Check(ImmediateXP.RequestedEvents==500&&ImmediateXP.EmittedEvents==500&&ImmediateXP.QueuedBytes==0,
            TEXT("Every XP note starts directly at collection time without a shared transport or admission queue"));
        CollectGarbage(RF_NoFlags);
        int32 Owners=0,ValidSamples=0,LiveVoices=0;
        for(TObjectIterator<URogueAudioState> It;It;++It)if(It->GetOuter()==GetWorld()->GetGameInstance())
        {++Owners;for(const auto& S:It->Samples)if(IsValid(S.Get()))++ValidSamples;for(const auto& V:It->Voices)if(IsValid(V.Get()))++LiveVoices;}
        Check(Owners==1&&ValidSamples==28&&LiveVoices==10,TEXT("Per-instance owner retains all sample and voice references through garbage collection"));
        Game->Announcement=TEXT("Audio audit: warning priority and immediate pickups");Shot(TEXT("02-WarningPriority.png"));Stage=3;StageAt=Now;return;
    }
    if(Stage==3)
    {
        if(Now-StageAt<7)return;const auto D=FRogueAudio::GetDiagnostics(this);const auto XP=FRogueAudio::GetXPDiagnostics(this);
        Check(D.PendingProtectedEvents==0&&D.FallbackEvents==StressFallbacks&&D.StartedEvents==StressStarts,
            TEXT("No SFX starts after the collection burst has ended"));
        Check(D.ActiveWarnings==0&&D.CombatGain>.99f,TEXT("Combat volume recovers after the warning tail"));
        Check(D.EffectVoiceHighWater==10&&D.ActiveEffectVoices==0,TEXT("All effect voices finish without exceeding the global budget"));
        Check(XP.RequestedEvents==500&&XP.EmittedEvents==500&&XP.CompletedEvents+XP.DiscardedEvents==500&&XP.ActiveNotes==0,
            TEXT("All immediately started XP notes finish or are discarded by the device without replay"));
        Check(XP.QueuedBytes==0&&!XP.bVoicePlaying,TEXT("Independent XP voices become quiet after their original note tails"));
        for(int32 I=0;I<20;++I)FRogueAudio::Play(this,TEXT("Health"));FRogueAudio::Play(this,TEXT("XP"));
        Check(FRogueAudio::GetDiagnostics(this).PendingProtectedEvents==0&&FRogueAudio::GetXPDiagnostics(this).ActiveNotes>0,
            TEXT("Shutdown probe contains a live immediate XP note without any pending SFX"));
        for(TObjectIterator<URogueAudioState> It;It;++It)if(It->GetOuter()==GetWorld()->GetGameInstance())
        {
            RetiredAudioObjects.Add(It.operator->());
            for(const auto& Voice:It->Voices)if(Voice)RetiredAudioObjects.Add(Voice.Get());
            for(const auto& Wave:It->ProceduralWaves)if(Wave)RetiredAudioObjects.Add(Wave.Get());
        }
        FRogueAudio::Shutdown(this);
        const auto Empty=FRogueAudio::GetDiagnostics(this);const auto EmptyXP=FRogueAudio::GetXPDiagnostics(this);
        bool Stopped=true;for(const auto& Retired:RetiredAudioObjects)if(const auto* Voice=Cast<UAudioComponent>(Retired.Get()))Stopped&=!Voice->IsPlaying();
        Check(Stopped&&Empty.LoadedSamples==0&&Empty.ActiveEffectVoices==0&&Empty.PendingProtectedEvents==0&&EmptyXP.RequestedEvents==0,TEXT("Shutdown immediately stops component playback and clears all audio queues and caches"));
        FRogueAudio::Shutdown(this);Stage=4;StageAt=Now;return;
    }
    if(Stage==4&&Now-StageAt>1.2)
    {
        // StopActiveSound is processed asynchronously. Its temporary strong
        // reference to a procedural Sound also retains that Sound's Outer.
        // Let the audio device process the stop before testing final GC; do
        // not mark live audio objects as garbage to force this assertion.
        CollectGarbage(RF_NoFlags);
        int32 Owners=0,Retained=0;
        for(TObjectIterator<URogueAudioState> It;It;++It)if(It->GetOuter()==GetWorld()->GetGameInstance())++Owners;
        for(const auto& Object:RetiredAudioObjects)if(Object.IsValid())
        {++Retained;UE_LOG(LogTemp,Display,TEXT("ROGUE AUDIO AUDIT retained after device settling: %s"),*Object->GetFullName());}
        Check(Owners==0&&Retained==0,TEXT("After bounded device stop processing, garbage collection releases every old effect owner, voice and procedural wave"));
        Game->Announcement=TEXT("Audio audit complete");Shot(TEXT("03-Teardown.png"));Stage=5;StageAt=Now;return;
    }
    if(Stage==5&&Now-StageAt>.7)Finish();
}
