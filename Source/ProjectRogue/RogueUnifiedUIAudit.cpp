#include "RogueUnifiedUIAudit.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyProp.h"
#include "RogueCampfireArt.h"
#include "RoguePlayerController.h"
#include "RogueDealerLayout.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RoguePickup.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"
#include "RogueDivinity.h"
#include "RoguePowerScrolls.h"
#include "RoguePowerAscension.h"
#include "RogueDestinationLayout.h"
#include "RogueSelectionStyle.h"
#include "RogueWaterTerrain.h"
#include "RogueDunesWorld.h"
#include "RogueCausewayWorld.h"
#include "RogueWorldProjection.h"
#include "RogueQuestLayout.h"
#include "RogueQuests.h"
#include "RogueWorldInteraction.h"
#include "RogueExpedition.h"
#include "RogueRunReport.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueCharacterDefinition.h"
#include "RogueAnimationProfile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueAudio.h"
#include "RogueAudioSchedule.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "UnrealClient.h"

namespace RogueUnifiedReview
{
bool ArtOnly(){return FParse::Param(FCommandLine::Get(),TEXT("RogueDestinationArtOnly"));}
bool ReworkReview(){return FParse::Param(FCommandLine::Get(),TEXT("RogueMenuReworkReview"));}
bool CleanupReview(){return FParse::Param(FCommandLine::Get(),TEXT("RogueUICleanupReview"));}
bool PolishReview(){return FParse::Param(FCommandLine::Get(),TEXT("RogueUIPolishReview"));}
bool MenusOnly(){return PolishReview()||CleanupReview()||ReworkReview()||FParse::Param(FCommandLine::Get(),TEXT("RogueInteractiveMenusOnly"));}
constexpr int32 Seed=736429;
struct FScene { const TCHAR* Name; int32 Kind,Index,Width,Height; float Reading; };
const TArray<FScene>& Scenes()
{
    if(PolishReview())
    {
        static const TArray<FScene> Polish={
            {TEXT("Polish-Campfire"),107,1,1920,1080,1.f},{TEXT("Polish-Campfire-Small-Text135"),107,3,1280,720,1.35f},
            {TEXT("Polish-Dealer"),100,8,1920,1080,1.f},{TEXT("Polish-Dealer-Small-Text135"),100,8,1280,720,1.35f},
            {TEXT("Polish-Dealer-Ultrawide-Text135"),100,8,2560,1080,1.35f},
            {TEXT("Polish-Power-Empty-Subtitle"),2,0,1920,1080,1.f},{TEXT("Polish-Power-Empty-Subtitle-Small-Text135"),2,0,1280,720,1.35f},
            {TEXT("Polish-Evolution-Required-Subtitle-Small-Text135"),3,1,1280,720,1.35f},
            {TEXT("Polish-Lobby-E-Small"),7,2,1280,720,1.f},{TEXT("Polish-Lobby-E-Small-Text135"),7,2,1280,720,1.35f},
            {TEXT("Polish-Lobby-Controller-A-Small-Text135"),7,3,1280,720,1.35f},
            {TEXT("Polish-Lobby-Fire-Frame0"),8,0,1920,1080,1.f},{TEXT("Polish-Lobby-Fire-Frame1"),8,1,1920,1080,1.f},
            {TEXT("Polish-Lobby-Fire-Frame2"),8,2,1920,1080,1.f},{TEXT("Polish-Lobby-Fire-Frame3"),8,3,1920,1080,1.f},
            {TEXT("Polish-Lobby-Fire-Frame4"),8,4,1920,1080,1.f},{TEXT("Polish-Lobby-Fire-Frame5"),8,5,1920,1080,1.f},
            {TEXT("Polish-Lobby-Fire-Frame6"),8,6,1920,1080,1.f},{TEXT("Polish-Lobby-Fire-Frame7"),8,7,1920,1080,1.f},
            {TEXT("Polish-Menu-Fire-Frame0"),109,0,1920,1080,1.f},{TEXT("Polish-Menu-Fire-Frame1"),109,1,1920,1080,1.f},
            {TEXT("Polish-Menu-Fire-Frame2"),109,2,1920,1080,1.f},{TEXT("Polish-Menu-Fire-Frame3"),109,3,1920,1080,1.f},
            {TEXT("Polish-Menu-Fire-Frame4"),109,4,1920,1080,1.f},{TEXT("Polish-Menu-Fire-Frame5"),109,5,1920,1080,1.f},
            {TEXT("Polish-Menu-Fire-Frame6"),109,6,1920,1080,1.f},{TEXT("Polish-Menu-Fire-Frame7"),109,7,1920,1080,1.f}
        };return Polish;
    }
    if(CleanupReview())
    {
        static const TArray<FScene> Cleanup={
            {TEXT("Cleanup-Campfire-Keiana"),107,3,1920,1080,1.f},{TEXT("Cleanup-Campfire-Hecate-Text135"),107,1,1600,900,1.35f},
            {TEXT("Cleanup-Equipment"),100,1,1920,1080,1.f},{TEXT("Cleanup-Equipment-Text135-Ultrawide"),100,1,2560,1080,1.35f},
            {TEXT("Cleanup-Difficulty"),100,6,1920,1080,1.f},{TEXT("Cleanup-Difficulty-Text135"),100,6,1600,900,1.35f},
            {TEXT("Cleanup-Blessing-Charges"),100,7,1920,1080,1.f},{TEXT("Cleanup-Blessing-Charges-Text135"),100,7,1600,900,1.35f},
            {TEXT("Cleanup-Blessing-Max-Blocked-Text135"),100,13,1600,900,1.35f},
            {TEXT("Cleanup-Power-Acquisition-Empty-Subtitle"),2,0,1920,1080,1.f},
            {TEXT("Cleanup-Power-Acquisition-Text135"),2,0,1600,900,1.35f},{TEXT("Cleanup-Power-Upgrade-Text135"),2,1,1600,900,1.35f},
            {TEXT("Cleanup-Evolution-Subtitle-Text135"),3,1,1600,900,1.35f},
            {TEXT("Cleanup-Armory-Key-Text135"),7,1,1600,900,1.35f},{TEXT("Cleanup-Golden-Light-Key-Text135"),7,0,1600,900,1.35f},
            {TEXT("Cleanup-Forge-Outcomes"),101,2,1920,1080,1.f},{TEXT("Cleanup-Forge-Paid-Choice-Text135"),101,3,1600,900,1.35f},
            {TEXT("Cleanup-Salvage"),101,4,1920,1080,1.f},{TEXT("Cleanup-Salvage-Confirmation-Text135"),101,5,1600,900,1.35f},
            {TEXT("Cleanup-Dealer-Text135-Ultrawide"),100,8,2560,1080,1.35f},
            {TEXT("Cleanup-Settings"),100,3,1920,1080,1.f},{TEXT("Cleanup-Settings-Text135"),100,3,1600,900,1.35f},
            {TEXT("Cleanup-Playtest-Data-Text135"),100,11,1600,900,1.35f},
            {TEXT("Cleanup-Quests-Completed-Text135"),4,1,1600,900,1.35f},
            {TEXT("Cleanup-Results-Detail-Page2-Text135"),108,107,1600,900,1.35f},
            {TEXT("Cleanup-Run-Equipment-Text135"),103,7,1600,900,1.35f}
        };return Cleanup;
    }
    if(ReworkReview())
    {
        static const TArray<FScene> Review={
            {TEXT("Campfire-Hoplite"),107,0,1920,1080,1.f},{TEXT("Campfire-Hecate-Preview"),107,1,1920,1080,1.f},
            {TEXT("Campfire-Atalanta-Preview"),107,2,1920,1080,1.f},{TEXT("Campfire-Keiana-Preview"),107,3,1920,1080,1.f},
            {TEXT("Campfire-Hoplite-Second-Idle"),107,4,1920,1080,1.f},{TEXT("Campfire-Pending-Forge"),107,5,1920,1080,1.f},
            {TEXT("Campfire-Future-Roster-Page-1"),107,6,1920,1080,1.f},{TEXT("Campfire-Future-Roster-Page-2"),107,7,1920,1080,1.f},
            {TEXT("Campfire-Hecate-Text135"),107,1,1600,900,1.35f},{TEXT("Campfire-Keiana-Ultrawide"),107,3,2560,1080,1.f},
            {TEXT("Results-Defeat"),108,0,1920,1080,1.f},{TEXT("Results-Shores-Victory"),108,100,1920,1080,1.f},
            {TEXT("Results-Dunes-Victory"),108,110,1920,1080,1.f},{TEXT("Results-Causeway-Victory"),108,120,1920,1080,1.f},
            {TEXT("Results-Retreat"),108,200,1920,1080,1.f},{TEXT("Results-Damage"),108,101,1920,1080,1.f},
            {TEXT("Results-Final-Build"),108,102,1920,1080,1.f},{TEXT("Results-Loot"),108,103,1920,1080,1.f},
            {TEXT("Results-Power-Detail"),108,104,1920,1080,1.f},{TEXT("Results-Gear-Detail"),108,105,1920,1080,1.f},
            {TEXT("Results-Damage-Text135"),108,101,1600,900,1.35f},{TEXT("Results-Loot-Ultrawide"),108,103,2560,1080,1.f},
            {TEXT("Results-Save-Failure-Text135"),108,106,1600,900,1.35f},
            {TEXT("Results-Moon-Scythe-Detail-Page2-Text135"),108,107,1600,900,1.35f},
            {TEXT("Results-Empty-Loot"),108,300,1920,1080,1.f},
            {TEXT("Settings"),100,3,1920,1080,1.f},{TEXT("Equipment"),100,1,1920,1080,1.f},
            {TEXT("Difficulty"),100,6,1920,1080,1.f},{TEXT("Blessing-Charges"),100,7,1920,1080,1.f},
            {TEXT("Dealer"),100,8,1920,1080,1.f},{TEXT("Talent-Detail"),102,0,1920,1080,1.f},
            {TEXT("Playtest-Data"),100,11,1920,1080,1.f},{TEXT("Pause"),103,0,1920,1080,1.f},
            {TEXT("Shrine-Offerings"),104,int32(ERogueWorldSite::Shrine),1920,1080,1.f},
            {TEXT("Chapter-III-Quests"),106,7,1920,1080,1.f},{TEXT("Forge-Paid-Choice"),101,3,1920,1080,1.f},
            {TEXT("Salvage-Confirmation"),101,5,1920,1080,1.f}
        };return Review;
    }
    if(MenusOnly())
    {
        // Capture production HUD layouts once. The fixtures are disposable and
        // deliberately do not run combat, end a run, or submit a run report.
        static const TArray<FScene> Menus={
            {TEXT("Characters"),100,4,1920,1080,1.f},{TEXT("Difficulty"),100,6,1920,1080,1.f},
            {TEXT("Blessing-Charges"),100,7,1920,1080,1.f},{TEXT("Dealer"),100,8,1920,1080,1.f},
            {TEXT("Forge-Empty"),101,0,1920,1080,1.f},{TEXT("Forge-Modifiers"),101,1,1920,1080,1.f},
            {TEXT("Forge-Outcomes"),101,2,1920,1080,1.f},{TEXT("Forge-Paid-Choice"),101,3,1920,1080,1.f},
            {TEXT("Forge-Salvage"),101,4,1920,1080,1.f},{TEXT("Salvage-Unique-Confirmation"),101,5,1920,1080,1.f},
            {TEXT("Salvage-Protected-Confirmation"),101,6,1920,1080,1.f},
            {TEXT("Talent-Detail"),102,0,1920,1080,1.f},{TEXT("Talent-Reset-Confirmation"),102,1,1920,1080,1.f},
            {TEXT("Playtest-Data-Settings"),100,11,1920,1080,1.f},
            {TEXT("Pause"),103,0,1920,1080,1.f},{TEXT("Pause-Options"),103,1,1920,1080,1.f},
            {TEXT("Run-Powers"),103,2,1920,1080,1.f},{TEXT("Run-Passives"),103,3,1920,1080,1.f},
            {TEXT("Run-Weapon-Upgrades"),103,4,1920,1080,1.f},{TEXT("Run-Power-Detail"),103,5,1920,1080,1.f},
            {TEXT("Keyword-Inspector"),103,6,1920,1080,1.f},{TEXT("Run-Equipment"),103,7,1920,1080,1.f},
            {TEXT("Run-Talents"),103,8,1920,1080,1.f},
            {TEXT("Shrine-Offerings"),104,int32(ERogueWorldSite::Shrine),1920,1080,1.f},
            {TEXT("Spring-Offerings"),104,int32(ERogueWorldSite::AmbrosialSpring),1920,1080,1.f},
            {TEXT("Fruit-Choice"),104,int32(ERogueWorldSite::FruitTree),1920,1080,1.f},
            {TEXT("Fruit-Insufficient-Life"),104,100,1920,1080,1.f},
            {TEXT("Cursed-Altar"),104,int32(ERogueWorldSite::CursedAltar),1920,1080,1.f},
            {TEXT("Trial-Choice"),104,int32(ERogueWorldSite::BurialTrial),1920,1080,1.f},
            {TEXT("Reliquary-Choice"),104,int32(ERogueWorldSite::Treasure),1920,1080,1.f},
            {TEXT("Dunes-Oracle"),104,int32(ERogueWorldSite::DuneOracle),1920,1080,1.f},
            {TEXT("Causeway-Bell"),104,int32(ERogueWorldSite::CausewayGuardian),1920,1080,1.f},
            {TEXT("Results-Defeat-Overview"),105,0,1920,1080,1.f},
            {TEXT("Results-Victory-Damage"),105,1,1920,1080,1.f},
            {TEXT("Results-Final-Build"),105,2,1920,1080,1.f},
            {TEXT("Quests-Hecate"),106,2,1920,1080,1.f},{TEXT("Quests-Atalanta"),106,3,1920,1080,1.f},
            {TEXT("Quests-Keiana"),106,4,1920,1080,1.f},{TEXT("Quests-Chapter-I"),106,0,1920,1080,1.f},
            {TEXT("Quests-Chapter-II"),106,6,1920,1080,1.f},{TEXT("Quests-Chapter-III"),106,7,1920,1080,1.f},
            {TEXT("Sanctuary-Hub-Prompt"),100,12,1920,1080,1.f}
        };return Menus;
    }
    // 24 samples: deliberately bounded, with additional scale/aspect samples
    // concentrated on the widest tree, longest copy and navigation overflow.
    static const TArray<FScene> All={
        {TEXT("Talent-Hoplite"),0,0,1920,1080,1.f},{TEXT("Talent-Hecate"),0,1,1920,1080,1.f},
        {TEXT("Talent-Atalanta"),0,2,1920,1080,1.f},{TEXT("Talent-Keiana"),0,3,1920,1080,1.f},
        {TEXT("Destination-Shores"),1,0,1920,1080,1.f},{TEXT("Destination-Dunes"),1,1,1920,1080,1.f},
        {TEXT("Destination-Causeway"),1,2,1920,1080,1.f},{TEXT("Destination-Locked"),1,3,1920,1080,1.f},
        {TEXT("Power-Acquisition"),2,0,1920,1080,1.f},{TEXT("Power-Upgrade"),2,1,1920,1080,1.f},
        {TEXT("Evolution-Required-Parent"),3,0,1920,1080,1.f},{TEXT("Evolution-Required-Branches"),3,1,1920,1080,1.f},
        {TEXT("Quests-Incomplete"),4,0,1920,1080,1.f},{TEXT("Quests-Completed"),4,1,1920,1080,1.f},
        {TEXT("Quests-Mastery"),4,2,1920,1080,1.f},{TEXT("Equipment"),5,0,1920,1080,1.f},
        {TEXT("Settings"),6,0,1920,1080,1.f},{TEXT("Golden-Light-Prompt"),7,0,1920,1080,1.f},
        {TEXT("Golden-Light-Prompt-Text135"),7,0,1600,900,1.35f},{TEXT("Evolution-Branches-Text135"),3,1,1600,900,1.35f},
        {TEXT("Quests-Completed-Text135"),4,1,1600,900,1.35f},{TEXT("Talent-Keiana-Ultrawide-Text160"),0,3,2560,1080,1.6f},
        {TEXT("Destination-Causeway-Ultrawide-Text160"),1,2,2560,1080,1.6f},{TEXT("Quests-Overflow-Ultrawide-Text160"),4,3,2560,1080,1.6f}
    };return All;
}
FString Json(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Value+TEXT("\"");
}
FString Array(const TArray<FString>& Values){return TEXT("[")+FString::Join(Values,TEXT(","))+TEXT("]");}
FString QuestText(const FRogueQuestSaveData& State)
{FString Out;FRogueQuestSaveData::StaticStruct()->ExportText(Out,&State,nullptr,nullptr,PPF_None,nullptr);return Out;}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};for(int32 I=0;I<8;++I)if(Bytes[I]!=Signature[I])return FIntPoint::ZeroValue;
    const auto Read=[&](int32 I){return int32((uint32(Bytes[I])<<24)|(uint32(Bytes[I+1])<<16)|(uint32(Bytes[I+2])<<8)|uint32(Bytes[I+3]));};
    return FIntPoint(Read(16),Read(20));
}
int32 CampfireIdlePose(double At)
{
    const auto* Definition=URogueCharacterConfiguration::FindDefinition(TEXT("FallenHoplite"));
    const auto* Animation=Definition?URogueAnimationProfile::Resolve(Definition->AnimationProfileId):nullptr;
    const auto* Clip=Animation?Animation->FindClip(ERogueAnimationState::Idle):nullptr;
    return Clip?Clip->FrameAt(float(FMath::Fmod(At,3600.))):INDEX_NONE;
}
ARogueLobbyProp* FireProp(UWorld* World,FName Layer)
{
    for(TActorIterator<ARogueLobbyProp> It(World);It;++It)if(It->LayerId==Layer)return *It;
    return nullptr;
}
TMap<FName,FTransform> FireTransforms;
bool PressFixtureKey(APlayerController* PC,FKey Key)
{
    if(!PC||!PC->PlayerInput)return false;
    // Engine-local simulated input only: no OS key, mouse or focus operation.
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.f));
    PC->PlayerTick(.016f);const bool Pressed=PC->WasInputKeyJustPressed(Key);
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));PC->PlayerTick(.016f);
    return Pressed;
}
}

bool URogueUnifiedUIAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueUnifiedUIAudit"));}
bool URogueUnifiedUIAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueUnifiedUIAuditSubsystem::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE UNIFIED UI %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueUnifiedUIAuditSubsystem::ProtectPlayerFiles()
{
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved")),
        FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved")),FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir())};
    for(const auto& Root:ProtectedRoots)
    {
        TArray<FString> Files;
        for(const TCHAR* Directory:{TEXT("SaveGames"),TEXT("Reports"),TEXT("PlaytestReports")})
        {
            // FindFilesRecursive resets its output array; preserve each earlier
            // directory's snapshot before enumerating the next one.
            TArray<FString> DirectoryFiles;
            IFileManager::Get().FindFilesRecursive(DirectoryFiles,*(Root/Directory),TEXT("*"),true,false);
            for(const auto& Path:DirectoryFiles)Files.AddUnique(Path);
        }
        for(const TCHAR* Name:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {const FString Path=Root/Name;if(IFileManager::Get().FileExists(*Path))Files.AddUnique(Path);else ProtectedFiles.Add(Path,TArray<uint8>());}
        for(const auto& Path:Files)
        {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Protected player file readable: ")+Path);ProtectedFiles.Add(Path,MoveTemp(Bytes));ExistingProtectedFiles.Add(Path);
            ProtectedTimestamps.Add(Path,IFileManager::Get().GetTimeStamp(*Path));}
    }
    for(const TCHAR* Reference:{TEXT("ArtSource/AscensionMenus/AscensionTreeScene.png"),
        TEXT("Saved/Validation/MenuOverhaul/1600Normal-02/04-Embark-Level.png"),TEXT("Saved/Validation/MenuOverhaul/1600Normal-02/01-Options.png"),
        TEXT("Saved/Validation/QuestBoardRuns/Navigation01User/Saved/Validation/QuestBoards/Navigation01/1280x720-Text135-01-Fresh.png")})
        if(IFileManager::Get().FileExists(*(FPaths::ProjectDir()/Reference)))BeforeReferences.Add(RogueUnifiedReview::Json(Reference));
}
void URogueUnifiedUIAuditSubsystem::FreezeActors(bool bHideCombat)
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        if(RogueUnifiedReview::PolishReview()&&It->IsA<ARogueLobbyProp>())
            It->SetActorTickEnabled(true); // Live animation and matching depth sorting after camera teleports.
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
        if(bHideCombat&&(It->IsA<ARogueHero>()||It->IsA<ARogueEnemy>()||It->IsA<ARogueProjectile>()||It->IsA<ARogueDunesBolt>()||
            It->IsA<ARoguePickup>()||It->IsA<ARogueSummon>()||It->IsA<ARogueVFXSystem>()))It->SetActorHiddenInGame(true);
    }
    if(auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();Game&&Game->Summons)Game->Summons->SetComponentTickEnabled(false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0);PC&&PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
void URogueUnifiedUIAuditSubsystem::ReturnToSanctuary(ARogueGameMode* Game)
{
    // The fixture is discarded, never finished: EndRun would create actual run
    // rewards/reports. ReturnToPreparation itself clears production run actors.
    Game->Phase=ERoguePhase::Defeat;Game->ReturnToPreparation();
    Game->Hero->SetActorHiddenInGame(false);Game->bRunOverviewOpen=false;Game->AnnouncementRemaining=0.f;
}
void URogueUnifiedUIAuditSubsystem::ResetReviewRoster()
{
    if(!bReviewRosterInstalled)return;
    GetMutableDefault<URogueCharacterConfiguration>()->CharacterDefinitions=OriginalReviewRoster;
    OriginalReviewRoster.Reset();ReviewRosterFixtures.Reset();bReviewRosterInstalled=false;
}
void URogueUnifiedUIAuditSubsystem::InstallReviewRoster()
{
    ResetReviewRoster();auto* Configuration=GetMutableDefault<URogueCharacterConfiguration>();
    OriginalReviewRoster=Configuration->CharacterDefinitions;bReviewRosterInstalled=true;
    // Only this unattended process sees these disposable prototypes. Never
    // SaveConfig or change an asset: retain the current heroes' catalog order.
    for(const auto* Definition:URogueCharacterConfiguration::GetDefinitions())
        Configuration->CharacterDefinitions.AddUnique(TSoftObjectPtr<URogueCharacterDefinition>(const_cast<URogueCharacterDefinition*>(Definition)));
    for(int32 Index=0;Index<3;++Index)
    {
        auto* Prototype=DuplicateObject<URogueCharacterDefinition>(GetDefault<URogueCharacterDefinition>(),this);
        Prototype->CharacterId=FName(*FString::Printf(TEXT("AuditCampfire%d"),Index));
        Prototype->DisplayName=FText::FromString(FString::Printf(TEXT("Roster Preview %c"),TCHAR('A'+Index)));
        Prototype->Description=FText::FromString(TEXT("Disposable future-roster navigation sample using the current Hoplite's art and traits."));
        Prototype->bAvailableInCampfire=Index<2;ReviewRosterFixtures.Add(Prototype);
        Configuration->CharacterDefinitions.Add(TSoftObjectPtr<URogueCharacterDefinition>(Prototype));
    }
    const auto Available=URogueProgression::GetAvailableCharacters();
    Check(Available.Num()==6&&!Available.ContainsByPredicate([](const auto* Definition){return Definition->CharacterId==TEXT("AuditCampfire2");}),
        TEXT("Two available fixture heroes expand the roster to six; an unavailable definition is omitted"));
}
bool URogueUnifiedUIAuditSubsystem::PreparePowerRun(ARogueGameMode* Game,bool bAcquire,bool bRequiredEvolution)
{
    using namespace RogueUnifiedReview;
    Game->Progression->RecordExpeditionVictory(TEXT("ShoresOfStyx"));
    Check(Game->SelectExpedition(TEXT("AshenDunes")),TEXT("Real expedition selection accepts the transient unlocked Dunes"));Game->StartRun();
    if(Game->Phase!=ERoguePhase::Playing){Check(false,TEXT("Actual run starts for power choices"));return false;}
    Game->Level=20;auto* D=Game->Divinity.Get();auto* Scrolls=Game->PowerScrolls.Get();
    if(!D||!Scrolls){Check(false,TEXT("Production power and scroll systems exist"));return false;}
    const int64 ScrollId=Scrolls->GetExplorationRewardId(0);
    const FVector Location=Scrolls->GetLocalPosition(ScrollId);Game->Hero->SetActorLocation(Location);
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Location,true);
    Scrolls->RefreshPresentation();
    Check(Game->BeginPowerScrollChoice(ScrollId),TEXT("Actual nearby exploration scroll reserves a Power choice"));
    Game->BoonChoices={D->FindPower(TEXT("MoonScythe")),D->FindPower(TEXT("EmberFan")),D->FindPower(TEXT("PestilentBloom"))};
    Game->BoonChoiceRarities.Init(ERogueRarity::Common,3);
    if(!bAcquire)return true;
    Game->ChooseBoon(0);
    Check(D->GetRank(TEXT("MoonScythe"))==1&&Scrolls->IsConsumed(ScrollId)&&D->GetEvolutionImprovementCount(TEXT("MoonScythe"))==0,
        TEXT("Actual acquisition spends one scroll and grants no upgrade eligibility"));
    const int32 Volley=D->FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
    for(int32 Purchase=0;Purchase<3;++Purchase)
    {
        Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();Game->BoonChoices={Volley};Game->BoonChoiceRarities={ERogueRarity::Common};
        Check(D->AcquireChoice(0),TEXT("Lunar Volley improvement uses the real commitment transaction"));
    }
    Check(D->GetEvolutionImprovementCount(TEXT("MoonScythe"))==3&&D->IsEvolutionEligible(TEXT("MoonScythe")),TEXT("Three committed purchases establish real Evolution eligibility"));
    D->EvolutionNotices.Reset();D->EvolutionNoticeRemaining=0.f;
    if(!bRequiredEvolution)
    {
        Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();
        Game->BoonChoices={Volley,D->FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight")),D->FindPower(TEXT("PowerUpgrade.MoonScythe.Big"))};
        Game->BoonChoiceRarities.Init(ERogueRarity::Common,3);return true;
    }
    Game->Phase=ERoguePhase::Playing;
    FVector SparkAt;if(!D->GetDivineSparkMarker(SparkAt)){Check(false,TEXT("Actual Spark has a reachable marker"));return false;}
    Game->Hero->SetActorLocation(SparkAt+FVector(0,160,0));
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(SparkAt,true);
    D->RefreshDivineSparkPresentation();
    const auto Guards=Game->Enemies;
    for(ARogueEnemy* Enemy:Guards)if(IsValid(Enemy)&&D->IsDivineSparkGuard(Enemy))
        for(int32 Hit=0;Hit<3&&!Enemy->bDead;++Hit)Enemy->TakeHit(Enemy->MaxHealth*1000.f,false);
    D->RefreshDivineSparkPresentation();
    auto* Spark=D->GetDivineSparkActor();
    if(Spark){Spark->Tick(.4f);Game->Hero->SetActorLocation(Spark->GetActorLocation());Check(Spark->TryCollect(),TEXT("Actual unsealed Spark collection opens required Evolution"));}
    else Check(false,TEXT("Production Spark actor exists at its marker"));
    D->EvolutionNotices.Reset();D->EvolutionNoticeRemaining=0.f;Game->AnnouncementRemaining=0.f;
    Check(D->IsEvolutionChoiceRequired()&&Game->bRunOverviewOpen&&Game->Phase==ERoguePhase::Paused,TEXT("Required Evolution is genuinely funded and pauses combat"));
    return D->IsEvolutionChoiceRequired();
}
void URogueUnifiedUIAuditSubsystem::Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings)
{
    using namespace RogueUnifiedReview;
    if(MenusOnly()&&Scenes()[Scene].Kind>=100){PrepareInteractiveMenus(Game,HUD,Settings);return;}
    ReturnToSanctuary(Game);Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    auto* P=Game->Progression.Get();Check(!P->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Fixture has no persistent profile or preferences"));
    if(P->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
    P->Obols=1000;HUD->ClearKeywordInspection();HUD->ResetRunOverview();HUD->SelectedTalent=INDEX_NONE;HUD->bTalentViewInitialized=false;
    HUD->InspectedCharacterId=P->GetActiveCharacterId();HUD->RefreshEquipmentView();HUD->QuestAuditCategories.Reset();HUD->QuestChapterFirst=0;
    HUD->CursorAuditState=0;HUD->bShowHUD=!ArtOnly();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(ArtOnly())
    {
        Settings->InterfaceScale=1.f;PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),false);
        P->RecordExpeditionVictory(TEXT("ShoresOfStyx"));P->RecordExpeditionVictory(TEXT("AshenDunes"));
        const auto& Destination=RogueDestinationLayout::Catalog()[Scene];Check(Game->SelectExpedition(Destination.Id),TEXT("Actual scenic destination selection: ")+Destination.Id.ToString());
        Game->StartRun();Check(Game->Phase==ERoguePhase::Playing&&Game->GetActiveMapId()==Destination.Id,TEXT("Actual scenic map starts with production geometry"));
        FVector At=FVector::ZeroVector;
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)
        {
            if(Scene==0)
            {
                // The crossing, banks and water are actual seeded Shores terrain.
                // A spawn-center sample can contain only paving and small props.
                bool Found=false;
                for(int32 Distance=0;Distance<=7&&!Found;++Distance)for(int32 Side:{1,-1})
                {
                    const int32 Column=Distance*Side;if(!RogueWaterTerrain::HasRiver(Column,Game->RunSeed))continue;
                    At=FVector(double(Column)*ARogueArena::ChunkSize+RogueWaterTerrain::RiverOffset(Column,Game->RunSeed)-90.,0,0);
                    Found=true;break;
                }
                Check(Found,TEXT("Scenic Shores anchor selects a real seeded river crossing"));
            }
            else if(Scene==1)
            {
                // Pick existing production architecture nearest the continuous
                // dry river, rather than creating a decorative capture-only prop.
                It->RefreshStreaming(Game->Hero->GetActorLocation(),true);
                TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);
                double Best=DBL_MAX;URogueArtSpriteComponent* Landmark=nullptr;
                for(auto* Piece:Art)if(Piece&&Piece->ComponentHasTag(TEXT("DuneArch")))
                {
                    const FVector Logical=It->ToLogicalPosition(Piece->GetComponentLocation());
                    const double Score=FMath::Abs(Logical.Y-RogueDunesWorld::RiverY(Logical.X,Game->RunSeed))+Logical.Size2D()*.08;
                    if(Score<Best){Best=Score;Landmark=Piece;}
                }
                Check(Landmark!=nullptr,TEXT("Scenic Dunes anchor selects a real Greek arch beside the dry river"));
                if(Landmark)
                {At=It->ToLogicalPosition(Landmark->GetComponentLocation())+RogueWorldProjection::Down().GetSafeNormal2D()*90.;At.Z=0.;}
            }
            else
            {
                // The +Y exterior faces the unchanged production camera. This
                // scenic anchor is outside the deck so the foundation, open arches
                // and water below enter the image instead of a full floor sample.
                At=FVector(6000,RogueCausewayWorld::HalfWidthAt(6000)+220.,0);
                Check(!RogueCausewayWorld::IsWalkable(At),TEXT("Scenic Causeway anchor is beside the real exterior wall at logical x=6000"));
            }
            ScenicLogicalPosition=At;At=It->ToLocalPosition(At);Game->Hero->SetActorLocation(At);It->RefreshStreaming(At,true);
            Check(It->GetActiveChunkCount()>0,TEXT("Actual map chunks are streamed around the scenic camera"));break;
        }
        Check(Game->RunSeed==Seed,TEXT("Scenic maps use the chosen reproducible seed"));
        CurrentShot=Destination.Art.ToString()+TEXT(".png");FreezeActors(true);
    }
    else
    {
        const auto& S=Scenes()[Scene];Settings->InterfaceScale=S.Reading;
        PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),S.Width,S.Height),false);
        CurrentShot=FString::Printf(TEXT("%02d-%dx%d-Text%d-%s.png"),Scene+1,S.Width,S.Height,FMath::RoundToInt(S.Reading*100),S.Name);
        if(S.Kind==0)
        {
            const FName Heroes[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
            P->SelectCharacter(Heroes[S.Index]);Game->Hero->RefreshStats();HUD->InspectedCharacterId=Heroes[S.Index];HUD->RefreshEquipmentView();Game->OpenSanctuaryMenu(2);
        }
        else if(S.Kind==1)
        {
            if(S.Index!=3){P->RecordExpeditionVictory(TEXT("ShoresOfStyx"));P->RecordExpeditionVictory(TEXT("AshenDunes"));}
            Game->SelectExpedition(TEXT("ShoresOfStyx"));Game->OpenSanctuaryMenu(0);HUD->DestinationPreviewMap=TEXT("ShoresOfStyx");
            for(int32 I=0;I<(S.Index==3?2:S.Index);++I)HUD->StepDestination(1);
        }
        else if(S.Kind==2||S.Kind==3)
        {
            PreparePowerRun(Game,S.Kind==3||S.Index==1,S.Kind==3);
            if(S.Kind==3)
            {
                HUD->NotifyHitBoxClick(TEXT("OpenEvolution"));
                if(S.Index==1)HUD->NotifyHitBoxClick(TEXT("EvolutionParent.MoonScythe"));
            }
        }
        else if(S.Kind==4)
        {
            auto& State=P->QuestState;State=FRogueQuestSaveData();State.CatalogRevision=RogueQuests::CurrentCatalogRevision;RogueQuests::InitializeBoards(State,Seed);
            const int32 Category=S.Index==2?5:1;const auto* Board=RogueQuests::Board(Category);
            if(Board&&S.Index==1)for(FName Id:Board->QuestIds)
            {FRogueQuestProgress Entry;Entry.Id=Id;Entry.Progress=RogueQuests::Find(Id)->Target;Entry.bCompleted=Entry.bRewarded=true;State.Progress.Add(Entry);}
            if(S.Index==3)
            {
                HUD->QuestAuditCategories=RogueQuestNavigation::Categories();const TCHAR* Numerals[]={TEXT("IV"),TEXT("V"),TEXT("VI"),TEXT("VII")};
                for(int32 I=0;I<4;++I)HUD->QuestAuditCategories.Add({FName(*FString::Printf(TEXT("Audit.Chapter%d"),I+4)),I+10,ERogueQuestCategoryGroup::Chapter,I+4,FString::Printf(TEXT("Chapter %s"),Numerals[I]),TEXT("Future chapter navigation fixture"),NAME_None});
            }
            Check(RogueQuests::IsValidState(State),TEXT("Quest completion/discovery fixture is valid"));
            Game->OpenSanctuaryMenu(9);HUD->QuestCategory=Category;HUD->QuestPage=0;HUD->SelectedQuest=NAME_None;HUD->RefreshQuestBoard(P);
        }
        else if(S.Kind==5){Game->OpenSanctuaryMenu(1);HUD->SelectInventoryItem(P->Inventory.IsEmpty()?FGuid():P->Inventory[0].Id);}
        else if(S.Kind==6)Game->OpenSanctuaryMenu(3);
        else
        {
            const int32 Station=PolishReview()?3:S.Index==1?1:5;
            Game->CloseSanctuaryMenu();Game->Hero->SetActorLocation(ARogueLobbyProp::ServiceApproach(this,Station));
            if(PolishReview())
            {
                Check(PressFixtureKey(PC,S.Kind==7&&S.Index==3?EKeys::Gamepad_DPad_Left:EKeys::W),TEXT("Engine-local input reaches the actual interaction-device logic"));
                Game->Hero->SetMoveInput(FVector2D::ZeroVector);
            }
            Game->SanctuaryFocus=INDEX_NONE;Game->RefreshInteractionFocus();FRogueInteractionPrompt Prompt;
            Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==RogueLobbyLayout::Stations()[Station].Id,TEXT("Actual sanctuary focus drives the requested nearby prompt"));
        }
        FreezeActors();
    }
    PreparedQuestState=QuestText(P->GetQuestState());PreparedObols=P->Obols;PreparedTalentRanks=P->TalentRanks;PreparedEquipped=P->Equipped;
    if(!PolishReview())PC->SetMouseLocation(4,4);
    PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;bCursorPrepared=false;
}
bool URogueUnifiedUIAuditSubsystem::OpenCaptureWorldSite(ARogueGameMode* Game,int32 Kind,bool bLowLife)
{
    const auto Wanted=static_cast<ERogueWorldSite>(Kind);
    auto* Expedition=Game->Expedition.Get();if(!Expedition)return false;
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
    if(!Arena)return false;
    Game->Hero->Health=bLowLife?URogueExpedition::FruitHealthCost:Game->Hero->Stats.MaxHealth;
    if(Wanted==ERogueWorldSite::AmbrosialSpring)
    {
        Expedition->RefreshPresentation();const FVector At=Expedition->GetScarcityObjectivePosition();
        Game->Hero->SetActorLocation(At);Arena->RefreshStreaming(At,true);Expedition->RefreshPresentation();
        const auto* Site=Expedition->GetFocusedSite();
        if(!Site||Site->Kind!=Wanted)return false;
        Game->InteractWorld();return Game->HasRunInteractionChoice();
    }
    // Public deterministic site descriptions and streaming select a real site;
    // no offering text, site kind, or private interaction ledger is fabricated.
    for(int32 Radius=0;Radius<=32;++Radius)for(int32 X=-Radius;X<=Radius;++X)for(int32 Y=-Radius;Y<=Radius;++Y)
    {
        if(FMath::Max(FMath::Abs(X),FMath::Abs(Y))!=Radius)continue;
        ERogueWorldSite Found;FVector Relative;const FIntPoint Key(X,Y);
        if(!Expedition->DescribeCurrentSite(Key,Found,Relative)||Found!=Wanted)continue;
        const FVector At=Arena->ToLocalPosition(FVector(double(X)*ARogueArena::ChunkSize,double(Y)*ARogueArena::ChunkSize,0)+Relative);
        Game->Hero->SetActorLocation(At);Arena->RefreshStreaming(At,true);Expedition->RefreshPresentation();
        const auto* Site=Expedition->GetFocusedSite();if(!Site||Site->Kind!=Wanted)continue;
        if(RogueUnifiedReview::PolishReview())
            RogueUnifiedReview::PressFixtureKey(UGameplayStatics::GetPlayerController(this,0),EKeys::Gamepad_FaceButton_Bottom);
        else Game->InteractWorld();
        if(Game->HasRunInteractionChoice())return true;
    }
    return false;
}
void URogueUnifiedUIAuditSubsystem::PrepareInteractiveMenus(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings)
{
    using namespace RogueUnifiedReview;const auto& S=Scenes()[Scene];
    ResetReviewRoster();
    ReturnToSanctuary(Game);Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    auto* P=Game->Progression.Get();Check(!P->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Menu photograph uses a transient profile and preferences"));
    if(P->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
    P->Obols=12000;P->CharacterExperience=URogueProgression::GetExperienceForCharacterLevel(20);P->StoreActiveCharacter();
    // A few normal, legal purchases make reset and learned-rank details visible.
    // These affect only the fresh fixture. Polish mode later exercises a small
    // set of real menu actions; the older capture-only modes leave it untouched.
    for(int32 Rank=0;Rank<3;++Rank)
        for(int32 Index:P->GetActiveTalentIndices())if(P->CanBuyTalent(Index)){P->BuyTalent(Index);break;}
    FRandomStream Random(Seed);FGuid ForgeId,UniqueId;
    for(int32 Index=0;Index<16;++Index)
    {
        FRogueItem Item=P->GenerateItem(Random,6+Index%5,Index%3==0?ERogueRarity::Magic:ERogueRarity::Rare);
        if(ForgeId.IsValid()==false&&Item.Rarity==ERogueRarity::Rare&&!Item.Affixes.IsEmpty())ForgeId=Item.Id;
        P->Inventory.Add(MoveTemp(Item));
    }
    FRogueItem Unique=P->GenerateNamedItem(Random,10,TEXT("Moonstring"));UniqueId=Unique.Id;P->Inventory.Add(MoveTemp(Unique));
    HUD->ClearKeywordInspection();HUD->bKeywordAltDown=HUD->bKeywordDrainInput=HUD->bKeywordDismissed=false;
    HUD->ResetRunOverview();HUD->ResetSalvageMode();HUD->AnvilItemId.Invalidate();HUD->bCraftPoolOpen=false;
    HUD->bPauseSettings=HUD->bTelemetrySettings=HUD->bConfirmRespec=false;
    HUD->InventoryFilter=HUD->InventoryRarity=HUD->InventorySort=HUD->ItemPage=0;HUD->bFavoritesOnly=false;HUD->InvalidateInventoryView();
    HUD->SelectedTalent=INDEX_NONE;HUD->bTalentKeyboardFocus=false;HUD->bTalentViewInitialized=false;
    HUD->InspectedCharacterId=P->GetActiveCharacterId();HUD->RefreshEquipmentView();HUD->QuestAuditCategories.Reset();HUD->QuestChapterFirst=0;
    HUD->CursorAuditState=0;HUD->bShowHUD=true;Settings->InterfaceScale=S.Reading;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),S.Width,S.Height),false);
    if(!PolishReview())PC->SetMouseLocation(4,4);
    CurrentShot=FString::Printf(TEXT("%02d-%dx%d-Text%d-%s.png"),Scene+1,S.Width,S.Height,FMath::RoundToInt(S.Reading*100),S.Name);
    if(S.Kind==107||S.Kind==109)
    {
        if(S.Kind==107&&(S.Index==6||S.Index==7))InstallReviewRoster();
        const FName Heroes[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
        Game->OpenSanctuaryMenu(4);
        const FName Target=Heroes[S.Kind==109?0:S.Index<4?S.Index:S.Index==5?1:0];
        const FName Active=P->GetActiveCharacterId();const auto Equipment=P->Equipped;const auto Ranks=P->TalentRanks;
        const int64 Experience=P->GetCharacterExperience();const int32 InventoryCount=P->Inventory.Num();
        Check(HUD->HandleCharacterMenuClick(TEXT("CharacterPreview_")+Target.ToString(),P),TEXT("Production campfire accepts the requested preview"));
        Check(HUD->CharacterPreviewId==Target&&P->GetActiveCharacterId()==Active&&P->Equipped==Equipment&&P->TalentRanks==Ranks&&
            P->GetCharacterExperience()==Experience&&P->Inventory.Num()==InventoryCount,TEXT("Character preview preserves the active identity, gear, experience, talents and inventory"));
        if(S.Kind==107&&S.Index==5)
            Check(P->BeginCharacterReroll(Active,ForgeId,0)&&P->HasAnyPendingReroll(),TEXT("Campfire guard photograph has a genuine transient pending Forge choice"));
        if(S.Kind==107&&S.Index==7)HUD->StepCharacterRosterPage(1);
    }
    else if(S.Kind==100)
    {
        if(S.Index==12){Game->CloseSanctuaryMenu();Game->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(5));Game->RefreshInteractionFocus();}
        else
        {
            Game->OpenSanctuaryMenu(S.Index==11?3:S.Index==13?7:S.Index);
            if(S.Index==8)P->EnsureDealerStock();
            if(S.Index==11)HUD->bTelemetrySettings=true;
            if(CleanupReview()&&S.Index==1)
            {
                const FRogueItem* Longest=nullptr;
                for(const auto& Item:P->Inventory)if(!Longest||Item.Name.Len()>Longest->Name.Len())Longest=&Item;
                if(Longest)HUD->SelectInventoryItem(Longest->Id);
                bool Incompatible=false;for(const auto& Item:P->Inventory)Incompatible|=Item.Slot==ERogueSlot::Weapon&&Item.WeaponType!=P->GetPrimaryWeapon();
                Check(Incompatible,TEXT("Equipment cleanup fixture includes an incompatible weapon for its readable disabled icon"));
            }
            if(CleanupReview()&&S.Index==13)
            {
                // One real maximum capacity and two unaffordable offers, solely
                // on the detached fixture. No production purchase UI is clicked.
                const auto& Catalog=RogueSanctuaryUpgrades::BlessingCatalog();
                if(!Catalog.IsEmpty())for(int32 Rank=0;Rank<Catalog[0].RankCosts.Num();++Rank)
                    Check(P->PurchaseBlessingCapacity(P->GetActiveCharacterId(),Catalog[0].Id),TEXT("Transient fixture buys one real maximum blessing capacity"));
                P->Obols=0;HUD->UpgradeCharacterId=P->GetActiveCharacterId();
                Check(Catalog.Num()>1&&!P->GetBlessingPurchaseReason(HUD->UpgradeCharacterId,Catalog[1].Id).IsEmpty(),TEXT("Remaining blessing offers expose actual insufficient-obols reasons"));
            }
        }
    }
    else if(S.Kind==101)
    {
        Game->OpenSanctuaryMenu(5);HUD->SetForgeTab(S.Index>=4?1:0);
        if(S.Index>0&&S.Index<4)
        {
            Check(ForgeId.IsValid()&&HUD->PlaceOnAnvil(ForgeId),TEXT("Forge photograph has a generated item with genuine modifiers"));
            if(S.Index==2)HUD->bCraftPoolOpen=true;
            if(S.Index==3)
            {
                Check(P->BeginCharacterReroll(P->GetActiveCharacterId(),ForgeId,0),TEXT("Paid-choice photograph uses a real transient pending offer"));
                HUD->RefreshEquipmentView();
            }
        }
        if(S.Index>=5)
        {
            // Reuse the real confirmation drawer without accepting destruction.
            // The protected sample is the same high-rarity item with a real lock.
            if(S.Index==6)P->SetItemLocked(P->FindItemIndex(UniqueId),true);
            HUD->bSalvageHammer=true;HUD->ConfirmSalvageItemId=UniqueId;
        }
    }
    else if(S.Kind==102)
    {
        Game->OpenSanctuaryMenu(2);const auto Nodes=P->GetActiveTalentIndices();
        if(!Nodes.IsEmpty())HUD->SelectedTalent=Nodes[0];
        HUD->bTalentKeyboardFocus=S.Index==0;HUD->bConfirmRespec=S.Index==1;
    }
    else if(S.Kind==103||S.Kind==104||S.Kind==105||S.Kind==108)
    {
        P->RecordExpeditionVictory(TEXT("ShoresOfStyx"));P->RecordExpeditionVictory(TEXT("AshenDunes"));
        const int32 ResultsChapter=S.Kind==108?(S.Index%100)/10:0;
        const FName Map=S.Kind==108?(ResultsChapter==2?FName(TEXT("MourningCauseway")):ResultsChapter==1?FName(TEXT("AshenDunes")):FName(TEXT("ShoresOfStyx"))):
            S.Kind==104&&S.Index==int32(ERogueWorldSite::DuneOracle)?FName(TEXT("AshenDunes")):
            S.Kind==104&&S.Index==int32(ERogueWorldSite::CausewayGuardian)?FName(TEXT("MourningCauseway")):FName(TEXT("ShoresOfStyx"));
        Game->SelectExpedition(Map);Game->StartRun();
        Check(Game->Phase==ERoguePhase::Playing,TEXT("Disposable capture run initializes production systems"));
        if(S.Kind==104)
        {
            Check(OpenCaptureWorldSite(Game,S.Index==100?int32(ERogueWorldSite::FruitTree):S.Index,S.Index==100),TEXT("Production site opens the requested world-choice layout"));
        }
        else
        {
            // Current descriptions and categories are resolved from these real
            // catalog IDs. No powers attack during the photographed fixture.
            for(FName Id:{FName(TEXT("MoonScythe")),FName(TEXT("Thunderbolt")),FName(TEXT("EmberFan")),FName(TEXT("QuickHands")),
                FName(TEXT("TitansReach")),FName(TEXT("Spear.TemperedPoint")),FName(TEXT("Spear.Flurry")),FName(TEXT("PowerUpgrade.MoonScythe.Big"))})
            {
                const int32 Index=URogueDivinity::FindPower(Id);
                if(Game->BoonRanks.IsValidIndex(Index))
                {Game->BoonRanks[Index]=2;Game->BoonRarities[Index]=ERogueRarity::Magic;}
            }
            if(S.Kind==108&&S.Index==107)
                for(FName Id:{FName(TEXT("PowerEvolution.MoonScythe.ReturnFlight")),FName(TEXT("PowerEvolution.MoonScythe.TwinMoons"))})
                {
                    const int32 Index=URogueDivinity::FindPower(Id);
                    Check(Game->BoonRanks.IsValidIndex(Index),TEXT("Detail pagination fixture uses a real Moon Scythe learned-upgrade catalog ID: ")+Id.ToString());
                    if(Game->BoonRanks.IsValidIndex(Index))
                    {Game->BoonRanks[Index]=Id==TEXT("PowerEvolution.MoonScythe.TwinMoons")?4:1;Game->BoonRarities[Index]=ERogueRarity::Common;}
                }
            Game->Level=14;Game->RunTime=463.f;Game->Kills=278;Game->RunObols=71;Game->Hero->RefreshStats();
            if(S.Kind==103)
            {
                Game->TogglePause();
                if(S.Index==1)HUD->bPauseSettings=true;
                else if(S.Index>=2)
                {
                    Game->ToggleRunOverview();HUD->SetRunOverviewTab(S.Index==7?1:S.Index==8?2:0);
                    HUD->OverviewSchool=S.Index==3?1:S.Index==4?2:0;
                    if(S.Index==8){const auto Nodes=P->GetActiveTalentIndices();if(!Nodes.IsEmpty())HUD->SelectedTalent=Nodes[0];HUD->bTalentKeyboardFocus=true;}
                }
            }
            else
            {
                // RunReport's public in-memory recorder never saves or sends.
                // FinishRun is intentionally called directly, never EndRun.
                auto* Report=Game->RunReport.Get();Check(Report!=nullptr,TEXT("Results photograph has its production in-memory report recorder"));
                if(Report)
                {
                    const bool Victory=S.Kind==108?S.Index/100==1:S.Index!=0;
                    const bool Retreat=S.Kind==108&&S.Index/100==2;
                    const bool EmptyLoot=S.Kind==108&&S.Index/100==3;
                    Report->RecordDamage(URogueRunReport::WeaponSource(P->GetPrimaryWeapon()),4200.f);
                    Report->RecordDamage(URogueRunReport::PowerSource(TEXT("MoonScythe")),3100.f,ERogueDamageType::Magic);
                    Report->RecordDamage(URogueRunReport::PowerSource(TEXT("Thunderbolt")),2100.f,ERogueDamageType::Lightning);
                    if(S.Kind==108)Report->RecordDamage(URogueRunReport::PowerSource(TEXT("EmberFan")),1800.f,ERogueDamageType::Fire);
                    Report->RecordIncoming(TEXT("Enemy.Shade"),15.f,458.f,false);
                    Report->RecordIncoming(TEXT("Enemy.Warden.Slam"),24.f,463.f,!Victory&&!Retreat);
                    Game->RunLoot.Reset();
                    if(!EmptyLoot)
                    {
                        Game->RunLoot.Add(P->Inventory.Last());
                        const int32 LootIndex=P->FindItemIndex(ForgeId);if(P->Inventory.IsValidIndex(LootIndex))Game->RunLoot.Add(P->Inventory[LootIndex]);
                        if(S.Kind==108)for(int32 Index=0;Index<FMath::Min(6,P->Inventory.Num());++Index)Game->RunLoot.Add(P->Inventory[Index]);
                    }
                    Game->Hero->Health=Victory||Retreat?Game->Hero->Stats.MaxHealth:0.f;
                    Report->FinishRun(Game,Victory);HUD->ResultsRunId=Report->GetSummary().RunId;
                    const int32 Detail=S.Kind==108?S.Index%10:S.Index;
                    HUD->ResultsTab=EmptyLoot?3:Detail==6?1:Detail==4||Detail==5||Detail==7?2:Detail;HUD->ResultsPage=0;
                    HUD->ResultsSelection=Detail==4?1:Detail==5?4:0;
                    if(Detail==7)
                    {
                        int32 Row=1;for(const auto& Power:Report->GetSummary().Powers)if(URogueDivinity::GetCategory(Power.Id)==ERoguePowerCategory::Power)
                        {if(Power.Id==TEXT("MoonScythe")){HUD->ResultsSelection=Row;break;}++Row;}
                    }
                    HUD->ResultsDetailPage=0;HUD->bResultsKeyboardFocus=false;HUD->ResultsLastPointer=FVector2D(-1000,-1000);HUD->bReportCopied=false;
                    // Emulate the documented failure status only on this already
                    // detached, transient fixture. No real save is attempted.
                    if(S.Kind==108&&Detail==6)P->LastSaveSucceeded=false;
                    Game->Phase=Victory?ERoguePhase::Victory:ERoguePhase::Defeat;
                    if(S.Kind==108)Check(Report->GetSummary().bComplete&&Report->GetSummary().MapId==Map&&Report->GetSummary().bVictory==Victory&&Report->GetSummary().bAbandoned==Retreat,
                        TEXT("Detached Results fixture preserves the requested chapter and victory, defeat or retreat outcome"));
                }
            }
        }
    }
    else if(S.Kind==106)
    {
        auto& State=P->QuestState;State=FRogueQuestSaveData();State.CatalogRevision=RogueQuests::CurrentCatalogRevision;RogueQuests::InitializeBoards(State,Seed);
        Game->OpenSanctuaryMenu(9);HUD->QuestCategory=S.Index;HUD->QuestPage=0;HUD->SelectedQuest=NAME_None;HUD->RefreshQuestBoard(P);
    }
    Game->AnnouncementRemaining=0.f;FreezeActors();
    PreparedQuestState=QuestText(P->GetQuestState());PreparedObols=P->Obols;PreparedTalentRanks=P->TalentRanks;PreparedEquipped=P->Equipped;
    PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;bCursorPrepared=false;MenuPointerStage=0;
}
void URogueUnifiedUIAuditSubsystem::PrepareMenuPointer(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueUnifiedReview;const auto& S=Scenes()[Scene];auto* PC=UGameplayStatics::GetPlayerController(this,0);
    FVector2D Logical(8,8);
    if(S.Kind==103&&S.Index==5)
    {
        if(const FBox2D* Bounds=HUD->BuildHoverRegions.Find(TEXT("MoonScythe")))Logical=Bounds->GetCenter();
    }
    else if(S.Kind==103&&S.Index==6)Logical=FVector2D(1200,300);
    else if(S.Kind==103&&S.Index==7)
    {
        if(!HUD->GearRegions.IsEmpty())Logical=HUD->GearRegions[0].Bounds.GetCenter();
    }
    const FVector2D Pixel=HUD->CanvasToScreen(HUD->UIOrigin+Logical*HUD->UIScale);
    if(!PolishReview())PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
    HUD->Pointer=Logical;
    if(CleanupReview()&&S.Kind==4&&S.Index==1)
    {
        if(const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage))
            for(FName Id:Board->QuestIds)if(Id!=HUD->SelectedQuest)
            {HUD->FocusedQuest=Id;HUD->bQuestKeyboardFocus=true;HUD->QuestLastPointer=Logical;break;}
    }
    if(S.Kind==103&&S.Index==6)HUD->UpdateKeywordInspection(true,true);
    bCursorPrepared=true;MenuPointerStage=1;PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;
}
bool URogueUnifiedUIAuditSubsystem::FindHit(ARogueHUD* HUD,FName Name,FVector2D& Pixel) const
{
    const auto* Box=HUD->GetHitBoxWithName(Name);if(!Box)return false;FBox2D Bounds(ForceInit);
    for(float Y=10;Y<890;Y+=6)for(float X=10;X<1430;X+=6)if(Box->Contains(HUD->UIOrigin+FVector2D(X,Y)*HUD->UIScale))Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid)return false;Pixel=HUD->CanvasToScreen(HUD->UIOrigin+Bounds.GetCenter()*HUD->UIScale);return true;
}
bool URogueUnifiedUIAuditSubsystem::Click(ARogueHUD* HUD,FName Name)
{
    FVector2D Pixel;if(!FindHit(HUD,Name,Pixel)){Check(false,TEXT("Rendered action available: ")+Name.ToString());return false;}
    HUD->Pointer=(HUD->ScreenToCanvas(Pixel)-HUD->UIOrigin)/HUD->UIScale;const auto* Hit=HUD->GetHitBoxAtScreenCoordinates(Pixel,true);
    const FName HitName=Hit?Hit->GetName():NAME_None,CursorName=HUD->CursorHitAt(Pixel);
    const bool Correct=HitName==Name&&CursorName==Name;
    const bool Dispatched=HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    if(!Correct||!Dispatched)UE_LOG(LogTemp,Display,TEXT("ROGUE UNIFIED UI click diagnostic wanted=%s hit=%s cursor=%s dispatched=%d pixel=(%.2f,%.2f) origin=(%.2f,%.2f) scale=%.4f"),
        *Name.ToString(),*HitName.ToString(),*CursorName.ToString(),Dispatched,Pixel.X,Pixel.Y,HUD->UIOrigin.X,HUD->UIOrigin.Y,HUD->UIScale);
    Check(Correct&&Dispatched,TEXT("Actual screen-coordinate click and cursor target agree: ")+Name.ToString());return Correct&&Dispatched;
}
void URogueUnifiedUIAuditSubsystem::Capture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueUnifiedReview;auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;PC->GetViewportSize(W,H);
    FString PolishObservation;
    if(PolishReview())
    {
        const FVector2D Origin=HUD->CanvasToScreen(FVector2D::ZeroVector);
        PolishObservation=FString::Printf(TEXT(",\"canvas_screen_origin\":[%.3f,%.3f]"),Origin.X,Origin.Y);
    }
    const FIntPoint Expected=ArtOnly()?FIntPoint(1920,1080):FIntPoint(Scenes()[Scene].Width,Scenes()[Scene].Height);
    Check(FIntPoint(W,H)==Expected,TEXT("Requested viewport active: ")+CurrentShot);
    Check(FMath::IsNearlyEqual(Game->Hero->Camera->OrthoWidth,OriginalCameraWidth)&&Game->Hero->Camera->GetRelativeRotation().Equals(OriginalCameraRotation),TEXT("Production camera projection and zoom unchanged"));
    Check(!Game->Progression->IsPersistentProfile(),TEXT("Capture uses a disposable profile"));
    if(!ArtOnly())
    {
        // Validate the actual resources used by the new shared renderers, not
        // merely the archived PNGs or their importer settings.
        struct FThemeSource { const TCHAR* Key; const TCHAR* Asset; int32 Width; int32 Height; };
        const FThemeSource ThemeSources[]={
            {TEXT("ThemePanelFrame"),TEXT("PanelFrame"),1670,941},
            {TEXT("ThemeMenuBanner"),TEXT("MenuBanner"),2172,724},
            {TEXT("ThemeButtonFrame"),TEXT("ButtonFrame"),2001,786},
            {TEXT("ThemeTraitDiamond"),TEXT("TraitDiamond"),1254,1254},
            {TEXT("ThemeEquipmentSlot"),TEXT("EquipmentSlot"),1254,1254}
        };
        for(const auto& Source:ThemeSources)
        {
            const auto* Texture=HUD->UIArt.FindRef(Source.Key).Get();
            const FString ExpectedPath=FString::Printf(TEXT("/Game/Art/UIOverhaul20261013/T_%s.T_%s"),Source.Asset,Source.Asset);
            Check(Texture&&Texture->GetResource()&&Texture->GetPathName()==ExpectedPath&&
                Texture->Filter==TF_Nearest&&Texture->GetNumMips()==1&&
                Texture->GetSizeX()==Source.Width&&Texture->GetSizeY()==Source.Height,
                FString(TEXT("Approved theme resource and crisp sampling: "))+Source.Key);
        }
        if(!MenusOnly()||CleanupReview()||PolishReview())Check(HUD->GetTextOverflowCount()==0,TEXT("Text fits allocated surfaces: ")+CurrentShot);
        Check(FMath::IsNearlyEqual(HUD->ReadingScale,Scenes()[Scene].Reading),TEXT("Requested reading scale is rendered"));
        const FVector2D Top=HUD->CanvasToScreen(HUD->UIOrigin),Bottom=HUD->CanvasToScreen(HUD->UIOrigin+FVector2D(1440,900)*HUD->UIScale);
        Check(Top.X>=-.5f&&Top.Y>=-.5f&&Bottom.X<=W+.5f&&Bottom.Y<=H+.5f,TEXT("Complete logical UI remains inside the viewport"));
        if(HUD->CursorAuditState)Check(HUD->CursorDrawState==HUD->CursorAuditState&&HUD->CursorDrawFrame+2>=GFrameCounter,TEXT("Custom cursor fixture is actually drawn above the menu"));
        const auto& S=Scenes()[Scene];
        if(PolishReview())
        {
            if(S.Kind==2||S.Kind==3||S.Kind==107||S.Kind==109)
            {
                const auto* Banner=HUD->UIArt.FindRef(TEXT("ThemeMenuBanner")).Get();
                Check(Banner&&Banner->GetResource()&&Banner->Filter==TF_Nearest&&Banner->GetSizeX()==2172&&Banner->GetSizeY()==724,
                    TEXT("Complete authored heading artwork is loaded at its original dimensions with nearest filtering"));
            }
            if(S.Kind==100&&S.Index==8)
            {
                FVector2D RefreshPixel;Check(FindHit(HUD,TEXT("DealerRefresh"),RefreshPixel),TEXT("Paid Dealer Refresh has a real rendered action at this viewport and reading scale"));
                const auto ExpectedPanel=RogueDealerLayout::Comparison();
                Check(HUD->GearTooltipBounds.bIsValid&&HUD->GearTooltipBounds.Min.Equals(ExpectedPanel.Min,.5)&&
                    FMath::IsNearlyEqual(HUD->GearTooltipBounds.Max.X,ExpectedPanel.Max.X,.5)&&HUD->GearTooltipBounds.Max.Y>ExpectedPanel.Min.Y&&HUD->GearTooltipBounds.Max.Y<=ExpectedPanel.Max.Y+.5,
                    TEXT("Pinned Dealer comparison retains its valid content-height bounds inside the comparison column after the full HUD draw"));
                for(int32 I=0;I<Game->Progression->GetDealerStock().Offers.Num();++I)
                {
                    FVector2D BuyPixel;const auto Buy=FName(*FString::Printf(TEXT("DealerBuy_%d"),I));
                    const auto* Refresh=HUD->GetHitBoxWithName(TEXT("DealerRefresh"));
                    Check(FindHit(HUD,Buy,BuyPixel)&&Refresh&&!Refresh->Contains(HUD->ScreenToCanvas(BuyPixel)),TEXT("Visible purchase remains separate from Refresh: ")+Buy.ToString());
                }
            }
            if(S.Kind==7||S.Kind==8||S.Kind==107||S.Kind==109)
            {
                auto* Flame=FireProp(GetWorld(),TEXT("Flame"));auto* Hearth=FireProp(GetWorld(),TEXT("Hearth"));
                Check(Flame&&Hearth,TEXT("Saved editable flame and stationary log base both exist"));
                for(auto* Prop:{Flame,Hearth})if(Prop)
                {
                    if(!FireTransforms.Contains(Prop->LayerId))FireTransforms.Add(Prop->LayerId,Prop->GetActorTransform());
                    Check(Prop->GetActorTransform().Equals(FireTransforms[Prop->LayerId],.0001),TEXT("Animation preserves saved prop transform: ")+Prop->LayerId.ToString());
                }
                const int32 Frame=Flame?Flame->GetCampfireFrame():INDEX_NONE;
                auto* MID=Flame&&Flame->Body?Cast<UMaterialInstanceDynamic>(Flame->Body->GetMaterial(0)):nullptr;
                UTexture* Texture=nullptr;const bool HasTexture=MID&&MID->GetTextureParameterValue(FMaterialParameterInfo(TEXT("AtlasTexture")),Texture);
                const FLinearColor Crop=MID?MID->K2_GetVectorParameterValue(TEXT("Crop")):FLinearColor::Transparent;
                Check(Frame>=0&&Frame<RogueCampfireArt::FrameCount&&HasTexture&&Texture&&Texture->GetPathName()==RogueCampfireArt::Flame(Frame).Texture&&
                    Crop.Equals(RogueCampfireArt::Flame(Frame).Crop(),.00001f)&&Flame->GetEffectiveNativeSize().Equals(RogueCampfireArt::Flame(Frame).NativeSize)&&Flame->GetEffectivePivot().Equals(RogueCampfireArt::Flame(Frame).Pivot),
                    TEXT("Live flame material, source crop, effective native size and pivot match its real animation frame"));
                const auto CheckCampfireGeometry=[&](ARogueLobbyProp* Prop,const RogueCampfireArt::FImage& Image)
                {
                    auto* Material=Prop&&Prop->Body?Cast<UMaterialInstanceDynamic>(Prop->Body->GetMaterial(0)):nullptr;
                    auto* Art=Material?Cast<UTexture2D>(Material->K2_GetTextureParameterValue(TEXT("AtlasTexture"))):nullptr;
                    const FLinearColor Grid=Material?Material->K2_GetVectorParameterValue(TEXT("NativeGrid")):FLinearColor::Transparent;
                    const FVector2D WorldSize=Image.NativeSize*ARogueLobbyProp::WorldUnitsPerPixel;
                    return Prop&&Prop->Body&&Material&&Art&&Art->GetResource()&&Art->GetPathName()==Image.Texture&&
                        Art->Filter==TF_Nearest&&Art->SRGB&&Art->AddressX==TA_Clamp&&Art->AddressY==TA_Clamp&&
                        Material->GetBlendMode()==BLEND_Translucent&&
                        Material->K2_GetVectorParameterValue(TEXT("Crop")).Equals(Image.Crop(),.00001f)&&
                        FMath::IsNearlyEqual(Grid.R,float(FMath::RoundToInt(Image.NativeSize.X)),.001f)&&
                        FMath::IsNearlyEqual(Grid.G,float(FMath::RoundToInt(Image.NativeSize.Y)),.001f)&&
                        FMath::IsNearlyEqual(Material->K2_GetScalarParameterValue(TEXT("Quantize")),1.f,.001f)&&
                        Prop->GetEffectiveNativeSize().Equals(Image.NativeSize,.001)&&Prop->GetEffectivePivot().Equals(Image.Pivot,.001)&&
                        Prop->Body->GetRelativeScale3D().Equals(FVector(WorldSize.X/100.,WorldSize.Y/100.,1),.001)&&
                        Prop->Body->GetRelativeLocation().Equals(RogueWorldProjection::AnchorOffset(WorldSize.X,WorldSize.Y,Image.Pivot),.001);
                };
                Check(CheckCampfireGeometry(Flame,RogueCampfireArt::Flame(Frame)),TEXT("Flame mesh, foot anchor, native grid and alpha source use the shared versioned art"));
                Check(CheckCampfireGeometry(Hearth,RogueCampfireArt::Hearth()),TEXT("Stationary log mesh, foot anchor, native grid and alpha source use the shared versioned art"));
                Check(Flame&&Hearth&&Flame->GetAttachParentActor()==Hearth,TEXT("Flame retains its saved attachment to the stationary log base"));
                const double Clock=FPlatformTime::Seconds();
                if(S.Kind==8||S.Kind==109)Check(Frame==S.Index&&RogueCampfireArt::FrameAt(Clock)==S.Index,
                    FString::Printf(TEXT("Natural animation clock reaches requested pose %d without a frame override"),S.Index));
                PolishObservation+=FString::Printf(TEXT(",\"fire_clock_at_request\":%.6f,\"shared_fire_frame_at_request\":%d,\"world_fire_frame_at_request\":%d,\"world_fire_texture\":%s,\"world_fire_crop\":[%.7f,%.7f,%.7f,%.7f]"),
                    Clock,RogueCampfireArt::FrameAt(Clock),Frame,*Json(Texture?Texture->GetPathName():TEXT("missing")),Crop.R,Crop.G,Crop.B,Crop.A);
            }
        }
        if(S.Kind==1)
        {
            const auto& Catalog=RogueDestinationLayout::Catalog();
            Check(HUD->GetDestinationPreviewMapId()==Catalog[S.Index==3?2:S.Index].Id,TEXT("Destination preview matches the requested actual map"));
            TSet<FName> ArtIds;TSet<UTexture2D*> Textures;
            for(int32 Index=0;Index<FMath::Min(3,Catalog.Num());++Index)
            {
                const auto& Entry=Catalog[Index];UTexture2D* Texture=HUD->UIArt.FindRef(Entry.Art).Get();
                Check(Texture&&!ArtIds.Contains(Entry.Art)&&!Textures.Contains(Texture),TEXT("Destination picture owns distinct loaded production art: ")+Entry.Id.ToString()+TEXT(" / ")+Entry.Art.ToString()+TEXT(" / ")+(Texture?Texture->GetPathName():TEXT("missing")));
                ArtIds.Add(Entry.Art);if(Texture)Textures.Add(Texture);
                FVector2D Pixel;Check(FindHit(HUD,FName(*(TEXT("Expedition_")+Entry.Id.ToString())),Pixel),TEXT("Actual destination picture has its own rendered selectable hit region: ")+Entry.Id.ToString());
            }
            Check(ArtIds.Num()==3&&Textures.Num()==3,TEXT("All three current destination pictures show different production textures"));
        }
        if(S.Kind==3)Check(Game->Divinity->IsEvolutionChoiceRequired()&&Game->Divinity->GetDivineSparkCount()==1,TEXT("Captured Evolution remains required and funded"));
        if(S.Kind==4)
        {const bool Paging=RogueQuestNavigation::AllowsBoardPaging(HUD->QuestCategories(),HUD->QuestCategory);
            Check((HUD->GetHitBoxWithName(TEXT("QuestNextPage"))!=nullptr)==(Paging&&RogueQuests::BoardCount(HUD->QuestCategory)>1),TEXT("Only Mastery exposes further board pages"));
            if(S.Index==1)
                Check(HUD->bQuestKeyboardFocus&&HUD->FocusedQuest!=HUD->SelectedQuest&&!HUD->FocusedQuest.IsNone()&&HUD->UIArt.FindRef(TEXT("RefinementUI")),
                    TEXT("Completed-board capture shows keyboard focus separate from selection using the original painted square frame"));}
        if(S.Kind==7||S.Kind==8)
        {
            FRogueInteractionPrompt Prompt;FVector2D FootPixel;
            const bool Armory=S.Index==1;
            const FName Target=PolishReview()?FName(TEXT("Memorial")):Armory?FName(TEXT("Armory")):FName(TEXT("DifficultyLight"));
            const FString Name=PolishReview()?TEXT("Campfire"):Armory?TEXT("Armory"):TEXT("Golden Light");
            const FString Action=PolishReview()?TEXT("Change character"):Armory?TEXT("Manage equipment"):TEXT("Choose difficulty");
            Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==Target&&Prompt.ObjectName==Name&&Prompt.Action==Action&&
                PC->ProjectWorldLocationToScreen(Prompt.WorldPosition,FootPixel,false)&&FootPixel.X>=0&&FootPixel.Y>=0&&FootPixel.X<W&&FootPixel.Y<H,
                TEXT("Actual sanctuary name/action and grounded prompt remain in the requested normal/enlarged viewport"));
            if(PolishReview())
            {
                const auto* Controller=Cast<ARoguePlayerController>(PC);
                Check(Controller&&Controller->GetInteractionGlyph()==(S.Kind==7&&S.Index==3?TEXT("A"):TEXT("E")),TEXT("Real keyboard/controller input selects the requested interaction glyph"));
            }
        }
        if(S.Kind==107||S.Kind==109)
        {
            const auto Characters=URogueProgression::GetAvailableCharacters();
            const auto* Preview=URogueCharacterConfiguration::FindDefinition(HUD->CharacterPreviewId);
            const auto* Animation=Preview?URogueAnimationProfile::Resolve(Preview->AnimationProfileId):nullptr;
            const auto* Idle=Animation?Animation->FindClip(ERogueAnimationState::Idle):nullptr;
            Check(Preview&&Idle&&Idle->FrameCount>1&&Animation->Texture.LoadSynchronous(),TEXT("Campfire preview resolves the real multi-frame idle animation and texture"));
            for(const auto& Entry:TArray<TPair<FName,const TCHAR*>>{
                {TEXT("CampfireHearth"),RogueCampfireArt::HearthTexture},{TEXT("CampfireFlameSource"),RogueCampfireArt::FlameTexture},{TEXT("CampfireFlameLoop"),RogueCampfireArt::LoopTexture}})
            {
                const auto* Texture=HUD->UIArt.FindRef(Entry.Key).Get();
                Check(Texture&&Texture->GetResource()&&Texture->GetPathName()==Entry.Value&&Texture->Filter==TF_Nearest,
                    TEXT("Campfire uses the same nearest-filtered production lobby art: ")+Entry.Key.ToString());
            }
            Check(!HUD->UIArt.FindRef(TEXT("Campfire")),TEXT("The previous unrelated campfire atlas is absent"));
            const int32 First=HUD->CharacterRosterPage*4,Count=FMath::Min(4,Characters.Num()-First);
            for(int32 Index=0;Index<Count;++Index)
                Check(HUD->GetHitBoxWithName(FName(*(TEXT("CharacterPreview_")+Characters[First+Index]->CharacterId.ToString())))!=nullptr,
                    TEXT("Visible campfire hero has a rendered preview hitbox: ")+Characters[First+Index]->CharacterId.ToString());
            Check(HUD->CharacterPreviewId==Game->Progression->GetActiveCharacterId()||Game->Progression->HasAnyPendingReroll()||
                HUD->GetHitBoxWithName(TEXT("CharacterSelect"))!=nullptr,TEXT("An eligible different preview offers the guarded Select action"));
            const int32 Pose=CampfireIdlePose(FPlatformTime::Seconds());
            if(S.Kind==107&&S.Index==0)FirstCampfireIdlePose=Pose;
            if(S.Kind==107&&S.Index==4)Check(Pose!=INDEX_NONE&&Pose!=FirstCampfireIdlePose,TEXT("The second campfire photo observes a different actual idle frame"));
        }
        if(S.Kind==108)
        {
            for(int32 Tab=0;Tab<4;++Tab)Check(HUD->GetHitBoxWithName(FName(*FString::Printf(TEXT("ResultsTab%d"),Tab)))!=nullptr,
                FString::Printf(TEXT("Results exposes production tab %d"),Tab));
            Check(Game->RunReport&&Game->RunReport->IsFinished()&&HUD->ResultsRunId==Game->RunReport->GetSummary().RunId,
                TEXT("Results renders the detached completed fixture report"));
            if(S.Index==106)Check(!Game->Progression->LastSaveSucceeded&&!Game->Progression->IsPersistentProfile()&&HUD->ResultsTab==1,
                TEXT("Enlarged Results screenshot exposes a transient save-failure status without a real disk-save attempt"));
            if(S.Index==107)Check(HUD->ResultsDetailPage==1&&MenuPointerStage==2,
                TEXT("Captured second detail page was reached by its real rendered Next action"));
        }
    }
    else Check(!HUD->bShowHUD&&Game->Hero->IsHidden(),TEXT("Scenic source hides the HUD and hero"));
    const bool ProfileStable=Game->Progression->Obols==PreparedObols&&Game->Progression->TalentRanks==PreparedTalentRanks&&Game->Progression->Equipped==PreparedEquipped&&QuestText(Game->Progression->GetQuestState())==PreparedQuestState;
    Check(ProfileStable,TEXT("Rendering preserves prepared costs, talents, equipment and quest progress"));
    Observations.Add(FString::Printf(TEXT("{\"file\":%s,\"width\":%d,\"height\":%d,\"reading_scale\":%.2f,\"map\":%s,\"camera_width\":%.3f,\"cursor_state\":%d,\"text_overflows\":%d,\"results_tab\":%d,\"results_selection\":%d,\"results_detail_page\":%d,\"last_save_succeeded\":%s,\"scenic_logical_anchor\":[%.3f,%.3f,%.3f]%s}"),
        *Json(CurrentShot),W,H,HUD->ReadingScale,*Json(Game->GetActiveMapId().ToString()),Game->Hero->Camera->OrthoWidth,HUD->CursorDrawState,ArtOnly()?0:HUD->GetTextOverflowCount(),
        HUD->ResultsTab,HUD->ResultsSelection,HUD->ResultsDetailPage,Game->Progression->LastSaveSucceeded?TEXT("true"):TEXT("false"),ScenicLogicalPosition.X,ScenicLogicalPosition.Y,ScenicLogicalPosition.Z,*PolishObservation));
    Shots.Add(CurrentShot);ExpectedSizes.Add(Expected);FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);
    ShotAt=FPlatformTime::Seconds();bShot=true;
}
void URogueUnifiedUIAuditSubsystem::AfterCapture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueUnifiedReview;const auto& S=Scenes()[Scene];auto* P=Game->Progression.Get();
    if(PolishReview())
    {
        auto* PC=UGameplayStatics::GetPlayerController(this,0);
        if(S.Kind==107&&S.Index==1)
        {
            const FName Previous=P->GetActiveCharacterId();const auto Gear=P->Equipped;const auto Ranks=P->TalentRanks;
            TArray<FGuid> Items;for(const auto& Item:P->Inventory)Items.Add(Item.Id);
            Click(HUD,TEXT("CharacterSelect"));const auto* Before=P->CreateCharacterView(Previous);
            bool Retained=true;for(const auto& Id:Items)Retained&=P->FindItemIndex(Id)!=INDEX_NONE;
            Check(P->GetActiveCharacterId()==TEXT("Hecate")&&Before&&Before->Equipped==Gear&&Before->TalentRanks==Ranks&&Retained,
                TEXT("Actual Campfire Select commits the preview and retains the previous character's equipment, talents and shared items"));
        }
        if(S.Kind==100&&S.Index==8)
        {
            const float Maximum=HUD->TooltipMaxScroll;
            HUD->CursorAuditState=1;HUD->CursorAuditPosition=HUD->CanvasToScreen(HUD->UIOrigin+HUD->GearTooltipBounds.GetCenter()*HUD->UIScale);
            const int32 Steps=FMath::Clamp(FMath::CeilToInt(Maximum/64.f)+2,2,128);
            bool WheelReached=true;
            for(int32 I=0;I<Steps;++I)WheelReached&=PressFixtureKey(PC,EKeys::MouseScrollDown);
            Check(WheelReached&&FMath::IsNearlyEqual(HUD->TooltipScroll,Maximum,.1f),TEXT("Engine-local wheel events reach the real pinned comparison's last line (or its zero-scroll bound)"));
            for(int32 I=0;I<Steps;++I)PressFixtureKey(PC,EKeys::MouseScrollUp);
            Check(FMath::IsNearlyZero(HUD->TooltipScroll,.1f),TEXT("Pinned comparison wheel returns to its first line"));HUD->CursorAuditState=0;

            const auto StockBefore=P->GetDealerStock();const FName Character=P->GetActiveCharacterId();const auto Equipment=P->Equipped;
            const int32 InventoryBefore=P->Inventory.Num(),BalanceBefore=P->Obols;
            const auto Bought=StockBefore.Offers[0];Click(HUD,TEXT("DealerBuy_0"));
            Check(P->FindItemIndex(Bought.Item.Id)!=INDEX_NONE&&P->Inventory.Num()==InventoryBefore+1&&P->GetDealerStock().Offers[0].bSold&&P->Obols==BalanceBefore-Bought.Price,
                TEXT("Real Dealer Buy adds the exact offered item, charges its displayed price once and marks the slot Sold"));
            const int32 BeforeRefresh=P->Obols,Cost=P->GetDealerRefreshCost();Click(HUD,TEXT("DealerRefresh"));
            const auto StockAfter=P->GetDealerStock();bool AllReplaced=StockAfter.Offers.Num()==StockBefore.Offers.Num();
            for(const auto& Offer:StockAfter.Offers)
                AllReplaced&=!Offer.bSold&&!StockBefore.Offers.ContainsByPredicate([&](const auto& Old){return Old.Item.Id==Offer.Item.Id;});
            Check(Cost==50&&P->Obols==BeforeRefresh-Cost&&StockAfter.RotationId!=StockBefore.RotationId&&AllReplaced&&StockAfter.LastRefreshRunId==StockBefore.LastRefreshRunId&&
                P->FindItemIndex(Bought.Item.Id)!=INDEX_NONE&&P->Inventory.Num()==InventoryBefore+1&&P->Equipped==Equipment&&P->GetActiveCharacterId()==Character,
                TEXT("Rendered Refresh spends 50 permanent obols once, replaces every offer including Sold, and retains purchases, equipment, character and free-refresh receipt"));
            const int32 PaidBalance=P->Obols;
            HUD->NotifyHitBoxClick(TEXT("DealerRefresh"));HUD->NotifyHitBoxClick(TEXT("DealerBuy_0"));
            Check(P->Obols==PaidBalance&&P->GetDealerStock().RotationId==StockAfter.RotationId&&P->Inventory.Num()==InventoryBefore+1,
                TEXT("Replayed Refresh and Buy events from the old rendered quote cannot charge again or buy unseen new stock"));
            const auto StockText=[](const FRogueDealerStock& Stock){FString Text;FRogueDealerStock::StaticStruct()->ExportText(Text,&Stock,nullptr,nullptr,PPF_None,nullptr);return Text;};
            const FString SavedStock=StockText(P->GetDealerStock());Game->CloseSanctuaryMenu();Game->OpenSanctuaryMenu(8);P->EnsureDealerStock();
            Check(P->Obols==PaidBalance&&StockText(P->GetDealerStock())==SavedStock,TEXT("Closing and reopening the Dealer preserves all offers and charges nothing"));
            P->Obols=Cost-1;const int32 InsufficientBalance=P->Obols;
            Check(!P->GetDealerRefreshReason().IsEmpty()&&!P->RefreshDealerStock(StockAfter.RotationId)&&P->Obols==InsufficientBalance&&StockText(P->GetDealerStock())==SavedStock,
                TEXT("Insufficient-funds Refresh leaves both stock and obols intact"));P->Obols=PaidBalance;
        }
        if(S.Kind==7)
        {
            const FName Character=P->GetActiveCharacterId();
            Check(PressFixtureKey(PC,S.Index==3?EKeys::Gamepad_FaceButton_Bottom:EKeys::E)&&Game->bSanctuaryMenuOpen&&HUD->GetPreparationTab()==4&&P->GetActiveCharacterId()==Character,
                TEXT("Displayed keyboard/controller interaction opens the real Campfire menu without changing the active character"));
            if(S.Index==3)
            {
                Game->CloseSanctuaryMenu();
                Check(Game->SelectExpedition(TEXT("ShoresOfStyx")),TEXT("Fresh controller fixture selects its actually unlocked starting expedition"));
                Game->StartRun();Check(Game->Phase==ERoguePhase::Playing,TEXT("Controller expedition interaction fixture starts a real run"));
                const bool Opened=Game->Phase==ERoguePhase::Playing&&OpenCaptureWorldSite(Game,int32(ERogueWorldSite::Shrine),false);
                const auto* Controller=Cast<ARoguePlayerController>(PC);
                Check(Opened&&Controller&&Controller->GetInteractionGlyph()==TEXT("A")&&Game->HasRunInteractionChoice(),
                    TEXT("The advertised controller A also opens a genuine streamed expedition shrine through the Playing input path"));
                Game->CancelWorldInteraction();FreezeActors();
            }
        }
        return;
    }
    if(CleanupReview())return;
    if(ReworkReview())
    {
        if(S.Kind==107&&S.Index==1&&S.Reading==1.f)
        {
            const FName Before=P->GetActiveCharacterId();const auto Gear=P->Equipped;const auto Ranks=P->TalentRanks;const int64 Experience=P->GetCharacterExperience();
            TArray<FGuid> Items;for(const auto& Item:P->Inventory)Items.Add(Item.Id);
            Click(HUD,TEXT("CharacterSelect"));const auto* Previous=P->CreateCharacterView(Before);
            bool ItemsRetained=true;for(const FGuid& Id:Items)ItemsRetained&=P->FindItemIndex(Id)!=INDEX_NONE;
            Check(P->GetActiveCharacterId()==TEXT("Hecate")&&Previous&&Previous->Equipped==Gear&&Previous->TalentRanks==Ranks&&
                Previous->GetCharacterExperience()==Experience&&ItemsRetained,TEXT("Rendered Select commits the preview once while retaining prior gear, talents, experience and shared item identities"));
        }
        if(S.Kind==107&&S.Index==5)
        {
            const FName Active=P->GetActiveCharacterId();const FGuid Transaction=P->GetPendingReroll().TransactionId;
            Check(!HUD->GetHitBoxWithName(TEXT("CharacterSelect")),TEXT("Pending Forge choice has no enabled campfire Select hitbox"));
            HUD->HandleCharacterMenuClick(TEXT("CharacterSelect"),P);
            Check(P->GetActiveCharacterId()==Active&&P->HasAnyPendingReroll()&&P->GetPendingReroll().TransactionId==Transaction,
                TEXT("A stale Select cannot change character or clear a pending Forge choice"));
        }
        if(S.Kind==107&&(S.Index==6||S.Index==7))
        {
            const FName Active=P->GetActiveCharacterId();const int32 Page=HUD->CharacterRosterPage;
            Check(!HUD->HandleCharacterMenuClick(TEXT("CharacterPreview_AuditCampfire2"),P),TEXT("Unavailable fixture definition also rejects direct stale preview input"));
            Click(HUD,S.Index==6?TEXT("CharacterRosterNext"):TEXT("CharacterRosterPrev"));
            Check(HUD->CharacterRosterPage==(Page==0?1:0)&&P->GetActiveCharacterId()==Active,TEXT("Rendered roster paging changes the preview page without changing the played character"));
        }
        if(S.Kind==108&&S.Index==0)
        {
            const auto& Summary=Game->RunReport->GetSummary();const FGuid Id=Summary.RunId;const double Damage=Summary.TotalDamage;
            Click(HUD,TEXT("ResultsTab3"));Check(HUD->ResultsTab==3&&Game->RunReport->GetSummary().RunId==Id&&Game->RunReport->GetSummary().TotalDamage==Damage,
                TEXT("Rendered Results tab navigation leaves its frozen report intact"));
        }
        return;
    }
    if(ArtOnly()||MenusOnly())return;
    if(S.Kind==0){const int32 Before=P->Obols;Click(HUD,TEXT("TreeFit"));Check(Before==P->Obols&&P->TalentRanks==PreparedTalentRanks,TEXT("Fit tree never buys a talent or spends obols"));}
    if(S.Kind==1)
    {
        const FName Preview=HUD->GetDestinationPreviewMapId(),Selected=Game->SelectedMapId;
        if(S.Index==3)
        {Check(!HUD->GetHitBoxWithName(TEXT("Start")),TEXT("Locked destination supplies no enabled Enter hitbox"));HUD->NotifyHitBoxClick(TEXT("Start"));
            Check(Game->Phase==ERoguePhase::Preparation&&Game->SelectedMapId==Selected&&P->Obols==PreparedObols,TEXT("Stale Enter action cannot start a locked preview"));}
        Click(HUD,TEXT("DestinationNext"));const int32 Next=RogueDestinationLayout::Step(RogueDestinationLayout::Index(Preview),1);
        Check(HUD->GetDestinationPreviewMapId()==RogueDestinationLayout::Catalog()[Next].Id,TEXT("Next arrow advances the real carousel"));
        Click(HUD,TEXT("DestinationPrev"));Check(HUD->GetDestinationPreviewMapId()==Preview,TEXT("Previous arrow restores the preview"));
        const auto& Catalog=RogueDestinationLayout::Catalog();
        for(int32 Index=0;Index<FMath::Min(3,Catalog.Num());++Index)
        {
            const auto& Entry=Catalog[Index];const FName BeforeSelected=Game->SelectedMapId;
            const bool Unlocked=P->IsExpeditionUnlocked(Entry.Id);
            Click(HUD,FName(*(TEXT("Expedition_")+Entry.Id.ToString())));
            Check(HUD->GetDestinationPreviewMapId()==Entry.Id&&Game->SelectedMapId==(Unlocked?Entry.Id:BeforeSelected)&&Game->Phase==ERoguePhase::Preparation,
                TEXT("Real picture click previews its own map and selects it only when unlocked: ")+Entry.Id.ToString());
            if(!Unlocked)
            {
                HUD->NotifyHitBoxClick(TEXT("Start"));
                Check(Game->Phase==ERoguePhase::Preparation&&Game->SelectedMapId==BeforeSelected&&HUD->GetDestinationPreviewMapId()==Entry.Id&&P->Obols==PreparedObols,
                    TEXT("Locked picture remains inspectable and rejects even a stale Enter action: ")+Entry.Id.ToString());
            }
        }
        Click(HUD,FName(*(TEXT("Expedition_")+Preview.ToString())));
        Check(HUD->GetDestinationPreviewMapId()==Preview,TEXT("Direct picture selection restores the captured destination"));
    }
    if(S.Kind==3)
    {
        Game->TogglePause();Game->ToggleRunOverview();if(S.Index==0)HUD->NavigateRunOverviewBack();
        Check(Game->Divinity->IsEvolutionChoiceRequired()&&Game->Phase==ERoguePhase::Paused,TEXT("Back and pause cannot dismiss required Evolution"));
        if(S.Index==0){Click(HUD,TEXT("EvolutionParent.MoonScythe"));Check(HUD->SelectedEvolutionParent==TEXT("MoonScythe"),TEXT("Rendered parent control selects the eligible power"));}
        else
        {const auto Branches=RoguePowerAscension::ForParent(TEXT("MoonScythe"));if(!Branches.IsEmpty())Click(HUD,FName(*(TEXT("EvolutionSelect.")+Branches[0]->Id.ToString())));
            Check(!Game->Divinity->IsEvolutionChoiceRequired()&&Game->Divinity->GetDivineSparkCount()==0&&Game->Phase==ERoguePhase::Playing,TEXT("Rendered Evolution control spends once and resumes combat"));}
    }
    if(S.Kind==4)
    {
        const FName Before=HUD->SelectedQuest;Click(HUD,FName(*(TEXT("QuestNode_")+Before.ToString())));
        Check(QuestText(P->GetQuestState())==PreparedQuestState&&P->Obols==PreparedObols,TEXT("Inspecting a quest cannot grant completion or duplicate its reward"));
        if(S.Index==2){Click(HUD,TEXT("QuestNextPage"));Check(HUD->QuestPage==1,TEXT("Actual Mastery page control advances one logical board"));}
        else{const int32 Page=HUD->QuestPage;Check(!HUD->HandleQuestClick(TEXT("QuestNextPage"),P)&&HUD->QuestPage==Page,TEXT("Non-Mastery board paging remains rejected"));}
        if(S.Index==3){Click(HUD,TEXT("QuestNextChapters"));const auto Nav=RogueQuestNavigation::Layout(HUD->QuestCategories(),HUD->QuestCategory,HUD->QuestChapterFirst,HUD->ReadingScale);
            Check(Nav.ChapterFirst>0&&Nav.Tabs[0].CategoryIndex==1,TEXT("Future chapter overflow leaves character navigation in place"));}
    }
    Check(P->Obols==PreparedObols&&QuestText(P->GetQuestState())==PreparedQuestState,TEXT("UI inspection/navigation never spends obols or changes quest receipts"));
}
void URogueUnifiedUIAuditSubsystem::Finish()
{
    using namespace RogueUnifiedReview;if(bFinished)return;bFinished=true;
    ResetReviewRoster();
    Check(Shots.Num()==(ArtOnly()?3:Scenes().Num()),TEXT("Every bounded capture completed"));
    for(int32 I=0;I<Shots.Num();++I)Check(PngSize(Folder/Shots[I])==ExpectedSizes[I],TEXT("Saved PNG has requested dimensions: ")+Shots[I]);
    TArray<FString> FileEvidence;
    for(const auto& Pair:ProtectedFiles)
    {
        TArray<uint8> Bytes;const bool Existed=ExistingProtectedFiles.Contains(Pair.Key);
        const bool Readable=Existed&&FFileHelper::LoadFileToArray(Bytes,*Pair.Key);
        const FDateTime BeforeTime=ProtectedTimestamps.FindRef(Pair.Key),AfterTime=IFileManager::Get().GetTimeStamp(*Pair.Key);
        Check(Existed?Readable&&Bytes==Pair.Value&&BeforeTime==AfterTime:!IFileManager::Get().FileExists(*Pair.Key),TEXT("Player profile/preferences/report bytes and modification time unchanged: ")+Pair.Key);
        if(Existed)FileEvidence.Add(FString::Printf(TEXT("{\"path\":%s,\"before_bytes\":%d,\"after_bytes\":%d,\"before_sha1\":%s,\"after_sha1\":%s,\"before_modified_utc\":%s,\"after_modified_utc\":%s,\"bytes_equal\":%s}"),
            *Json(Pair.Key),Pair.Value.Num(),Bytes.Num(),*Json(FSHA1::HashBuffer(Pair.Value.GetData(),Pair.Value.Num()).ToString()),
            *Json(Readable?FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num()).ToString():TEXT("unreadable")),
            *Json(BeforeTime.ToIso8601()),*Json(AfterTime.ToIso8601()),Readable&&Bytes==Pair.Value?TEXT("true"):TEXT("false")));
    }
    for(const auto& Root:ProtectedRoots)for(const TCHAR* Directory:{TEXT("SaveGames"),TEXT("Reports"),TEXT("PlaytestReports")})
    {TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/Directory),TEXT("*"),true,false);for(const auto& File:Files)Check(ExistingProtectedFiles.Contains(File),TEXT("No player save or run report created: ")+File);}
    TArray<FString> CheckJson,ShotJson;for(const auto& C:Checks)CheckJson.Add(Json(C));for(const auto& S:Shots)ShotJson.Add(Json(S));
    const FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"mode\":%s,\"seed\":%d,\"passed\":%d,\"failures\":%d,\"checks\":%s,\"screenshots\":%s,\"observations\":%s,\"before_references\":%s,\"protected_file_evidence\":%s,\"coverage\":%s,\"limits\":%s}"),
        *Json(FDateTime::UtcNow().ToIso8601()),*Json(ArtOnly()?TEXT("destination_art_only"):PolishReview()?TEXT("ui_polish_review"):CleanupReview()?TEXT("ui_cleanup_review"):ReworkReview()?TEXT("menu_rework_review"):MenusOnly()?TEXT("interactive_menu_photographs"):TEXT("unified_ui")),Seed,Checks.Num()-Failures,Failures,
        *Array(CheckJson),*Array(ShotJson),*Array(Observations),*Array(BeforeReferences),*Array(FileEvidence),
        *Json(PolishReview()?TEXT("27 production renders: Campfire at normal and small enlarged text; Dealer at normal, small text135 and ultrawide text135; ordinary Power without subtitle and required Evolution with its meaningful subtitle; real E and controller A interactions at 1280x720; eight naturally observed flame poses in both lobby and Campfire. Checks cover shared source textures/crops, stationary prop transforms, full-HUD comparison bounds, wheel reach, real character Select, Dealer Buy/paid Refresh, stale quote rejection, reopening and insufficient funds. Engine-local event dispatch never moves the operating-system pointer."):CleanupReview()?TEXT("26 focused cleanup photographs at 100/135 percent reading size and 16:9/ultrawide: Keiana/Hecate campfire; Equipment with a long selected item and incompatible weapon; Difficulty; ordinary and real max/blocked blessing charges; ordinary Power acquisition/upgrades with empty banner subtitles; required Evolution branch subtitle; actual Armory/Golden Light nearby keys; Forge outcomes/paid choice; Salvage/Unique confirmation; Dealer; measured Settings rows and nested Playtest Data; completed quests with separate keyboard focus; clicked second Results detail page; read-only run Equipment."):ReworkReview()?TEXT("37 production HUD photographs: four current campfire previews, two observed idle poses, pending Forge guard, six-hero pagination with an unavailable prototype omitted; 1600x900 text135 and 2560x1080 samples; defeat, each chapter's victory, retreat, damage, final build, loot, power/gear detail, clicked second detail page, enlarged save-failure footer and empty loot Results; representative Settings, Equipment, Difficulty, blessings, Dealer, talent detail, data preferences, Pause, shrine, Chapter III quests, paid Forge choice and salvage confirmation. Focused screen-click checks cover character commitment, pending Forge protection, roster pagination and Results tabs. Startup consent requires a separate fresh isolated RogueTelemetryConsentAudit process and is deliberately not fabricated here. Original24 and interactive42 capture modes remain separate and unchanged."):MenusOnly()?TEXT("42 production HUD photographs at 1920x1080 and normal text scale: Characters, Difficulty, permanent blessing charges, Dealer; empty/selected/outcome/pending Forge, Salvage and Unique/protected confirmation; talent detail/reset; data preferences; Pause/options; run Powers/Passives/Weapon Upgrades, power detail, glossary, equipment and talents; shrine, spring, fruit available/insufficient Life, altar, burial trial, reliquary, Dunes oracle and Causeway bell; Defeat overview, Victory damage and Final Build; three chapter quest graphs, Hecate/Atalanta/Keiana story graphs; sanctuary station prompt. World sites use the same production card drawer except Fruit Tree; other trials/treasuries/braziers/alcoves vary their text and availability on that shared layout. Results tabs share their layout across victory, defeat and retreat. Startup consent and the default 24 approved UnifiedUI samples are separate."):
            ArtOnly()?TEXT("Three real production destinations at normal fixed camera, chosen seed, actors/HUD hidden. Shores seeded river crossing; Dunes production Greek arch near dry river; Causeway logical x=6000 beside its +Y exterior wall and depths. Scenic anchors are recorded; screenshot inspection still establishes composition quality."):
            TEXT("Four character talent trees; three distinct loaded destination pictures with real individual click selection, unlocked/locked previews and previous/next controls; actual scroll acquisition; purchased upgrades; real three-purchase eligibility and required Spark Evolution; fresh/completed/Mastery quest boards; future chapter overflow; equipment; settings; Golden Light; 1920x1080,1600x900,2560x1080 and text scales 1,1.35,1.6.")),
        *Json(PolishReview()?TEXT("Bounded visual and transient interaction evidence, not a gameplay/balance suite or human-device test. Fire observations record the clock and material at screenshot request; asynchronous capture can fall on an adjacent pose and still requires image review. The sixteen fire images observe live poses independently, not a continuous video or forced timeline. Power fixtures are disposable. No saved actor transform, player profile, preference or report is edited; no EndRun, package launch or telemetry upload. Dealer atomic persistence/rollback and free-run qualification are covered by separate native tests. Zero reported text overflow alone does not certify every visual overlap."):CleanupReview()?TEXT("Bounded typography and placement review, not gameplay/balance evidence or every possible string. Fixtures, preferences, powers, damage totals and loot are disposable. One real transient Forge preview and one maximum blessing capacity are prepared solely for presentation. No destructive confirmation, reward, run completion, report export or upload is accepted. Required Evolution is photographed without spending its Spark. Existing baseline and menu modes remain unchanged. Screenshots establish alignment and contrast; zero text overflows alone does not certify every overlap."):ReworkReview()?TEXT("Bounded UI review, not gameplay or measured balance. All profiles, preferences and roster prototypes are disposable; the process-only character configuration is restored without SaveConfig. Damage, powers and loot are demo fixtures. Genuine character commitment and one Forge transaction run only on transient state. No offering, salvage, reset, reward or return transaction is accepted; no EndRun, report export or telemetry upload. Current idle assets animate via the actual UI clock; screenshot inspection establishes visual quality. The original24 mode supplies power/evolution/talent frame coverage; separate consent capture supplies the real startup prompt."):MenusOnly()?TEXT("Capture-only disposable fixtures, not gameplay, balance or transaction tests. Powers, damage totals, loot and progression shown in these menu photographs are demonstration values, not measured playtest results. Protected-item confirmation intentionally shows the production disabled drawer for a locked Unique item, which normal hammer input cannot open. Telemetry stays disabled and its automated-session status is captured honestly; no report is submitted or exported. No player profile/preferences/reports are changed, EndRun is never called and no offering, salvage, reset or result action is accepted. Reforge preview needs one genuine transaction solely on the transient fixture. Shared choice/result permutations and startup consent are documented separately."):
            TEXT("Graphics review is bounded to these samples, not all animation poses or a gameplay balance suite. Cursor images use an explicit transient pointer/hand/grasp graphics fixture; screen hit dispatch is checked separately. Offscreen unattended audio policy checks do not certify audibility, audio output latency or human keyboard/controller operation. No EndRun, packaging or final playable game launch is performed by this audit.")));
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE UNIFIED UI COMPLETE shots=%d failures=%d report=%s"),Shots.Num(),Failures,*(Folder/TEXT("Report.json")));
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueUnifiedUIAuditSubsystem::Tick(float DeltaTime)
{
    using namespace RogueUnifiedReview;if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>240){Check(false,TEXT("Bounded UI review completes before timeout"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!HUD||!Settings||!Game->Progression||!Game->Hero||!Game->Hero->Camera||Now-Started<3)return;
    auto* Telemetry=GetWorld()->GetGameInstance()->GetSubsystem<URogueTelemetrySubsystem>();
    if(MenusOnly()&&(!Telemetry||!Telemetry->AreSharingPreferencesLoaded()))return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueUnifiedUILabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        if(!FParse::Value(FCommandLine::Get(),TEXT("RogueUnifiedUIOutput="),Folder))Folder=FPaths::ProjectSavedDir()/TEXT("Validation/UnifiedUI")/FPaths::MakeValidFileName(Label);
        Folder=FPaths::ConvertRelativePathToFull(Folder);IFileManager::Get().MakeDirectory(*Folder,true);ProtectPlayerFiles();
        Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Unattended startup uses transient profiles and preferences"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        if(MenusOnly())
        {
            FString UserDir;const bool Isolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir)&&!UserDir.IsEmpty()&&
                FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(UserDir));
            Check(Isolated&&!ArtOnly()&&!FParse::Param(FCommandLine::Get(),TEXT("RogueTelemetryDeliveryAudit")),TEXT("Menu photographs require their explicit isolated UserDir and no delivery/art-only audit"));
            if(!Isolated||ArtOnly()||FParse::Param(FCommandLine::Get(),TEXT("RogueTelemetryDeliveryAudit"))){Finish();return;}
            Telemetry->SetSharingEnabled(false);const auto Delivery=Telemetry->BuildDeliveryDiagnostics();
            Check(Delivery&&Delivery->GetBoolField(TEXT("automated_session"))&&!Telemetry->IsSharingEnabled(),TEXT("Menu photographs cannot submit or deliver player telemetry"));
            if(!Delivery||!Delivery->GetBoolField(TEXT("automated_session"))||Telemetry->IsSharingEnabled()){Finish();return;}
        }
        OriginalCameraWidth=Game->Hero->Camera->OrthoWidth;OriginalCameraRotation=Game->Hero->Camera->GetRelativeRotation();
        if(!ArtOnly()&&!MenusOnly())
        {
            // Verify real coordinate hit dispatch for inert regions, including
            // prefix/suffix families. Cursor and click audio share this policy.
            int32 Index=0;
            for(FName Name:{FName(TEXT("TalentDetails")),FName(TEXT("GearDragBlock")),FName(TEXT("KeywordBlock")),FName(TEXT("KeywordShield")),FName(TEXT("KeywordChildShield")),FName(TEXT("KeywordScrollParent")),FName(TEXT("InventoryScrollArea"))})
            {
                const FVector2D At=HUD->UIOrigin+FVector2D(10.f+Index++*20.f,10.f)*HUD->UIScale;
                HUD->AddHitBox(At,FVector2D(16.f,16.f)*HUD->UIScale,Name,true,1000);
                const FVector2D Pixel=HUD->CanvasToScreen(At+FVector2D(8.f,8.f)*HUD->UIScale);
                const auto* Hit=HUD->GetHitBoxAtScreenCoordinates(Pixel,true);
                Check(Hit&&Hit->GetName()==Name&&HUD->CursorHitAt(Pixel).IsNone()&&!RogueSelectionStyle::IsActionableHit(Name),
                    TEXT("Inert hit region has neither action cursor nor click feedback: ")+Name.ToString());
            }
        }
        if(!MenusOnly())for(FName Cue:{FName(TEXT("UIHover")),FName(TEXT("UIClick")),FName(TEXT("UIUndo"))})
        {FRogueAudioPolicy Policy;Check(FRogueAudio::GetCuePolicy(Cue,Policy)&&Policy.bImmediate&&Policy.Cooldown==0.f,TEXT("UI cue is admitted immediately without replay cooldown: ")+Cue.ToString());}
    }
    if(!bPrepared){Prepare(Game,HUD,Settings);return;}
    if(Now-PreparedAt<.55||GFrameCounter<=PreparedFrame+4)return;
    if(MenusOnly()&&!bCursorPrepared){PrepareMenuPointer(Game,HUD);return;}
    if(MenusOnly()&&Scenes()[Scene].Kind==103&&Scenes()[Scene].Index==6&&MenuPointerStage==1)
    {
        FName Hit;FVector2D At;const bool Found=HUD->FindKeywordHit(TEXT("BasicDamage"),Hit,At);
        if(Found)HUD->NotifyHitBoxClick(Hit);
        Check(Found&&HUD->IsKeywordSourceCaptured(),TEXT("Glossary photograph uses the actual rendered basic-damage keyword"));
        MenuPointerStage=2;PreparedAt=Now;PreparedFrame=GFrameCounter;return;
    }
    if((ReworkReview()||CleanupReview())&&!bShot&&Scenes()[Scene].Kind==108&&Scenes()[Scene].Index==107&&MenuPointerStage==1)
    {
        const int32 Before=HUD->ResultsDetailPage;
        const bool Clicked=Click(HUD,TEXT("ResultsDetailNext"));
        Check(Clicked&&Before==0&&HUD->ResultsDetailPage==1,TEXT("Actual detail Next click advances the Moon Scythe production text to page two"));
        MenuPointerStage=2;PreparedAt=Now;PreparedFrame=GFrameCounter;return;
    }
    if(ReworkReview()&&!bShot&&Scenes()[Scene].Kind==107&&Scenes()[Scene].Index==4)
    {
        // Wait only for the other normal idle pose, with enough time inside the
        // pose for the preceding draw and the next screenshot frame to agree.
        const int32 Pose=CampfireIdlePose(Now);
        if(Pose==FirstCampfireIdlePose||CampfireIdlePose(Now-.10)!=Pose)return;
    }
    if(PolishReview()&&!bShot&&(Scenes()[Scene].Kind==8||Scenes()[Scene].Kind==109))
    {
        // Sample the middle of each live pose. This observes eight natural
        // poses; it is not a forced clock or a claim of contiguous video timing.
        const int32 Target=Scenes()[Scene].Index;const auto* Flame=FireProp(GetWorld(),TEXT("Flame"));
        if(RogueCampfireArt::FrameAt(Now)!=Target||RogueCampfireArt::FrameAt(Now-.025)!=Target||
            RogueCampfireArt::FrameAt(Now+.045)!=Target||(Flame&&Flame->GetCampfireFrame()!=Target))return;
    }
    if(!ArtOnly()&&!MenusOnly()&&!bCursorPrepared)
    {
        const auto& S=Scenes()[Scene];FName Target=S.Kind==0?FName(TEXT("TreeFit")):S.Kind==1?FName(TEXT("DestinationNext")):S.Kind==2?FName(TEXT("Boon0")):
            S.Kind==3?(S.Index==0?FName(TEXT("EvolutionParent.MoonScythe")):FName(*(TEXT("EvolutionSelect.")+RoguePowerAscension::ForParent(TEXT("MoonScythe"))[0]->Id.ToString()))):
            S.Kind==4?FName(*(TEXT("QuestNode_")+HUD->SelectedQuest.ToString())):FName(TEXT("CloseSanctuary"));
        FVector2D Pixel;if(FindHit(HUD,Target,Pixel))
        {HUD->CursorAuditState=Scene%3+1;HUD->CursorAuditPosition=Pixel;HUD->Pointer=(HUD->ScreenToCanvas(Pixel)-HUD->UIOrigin)/HUD->UIScale;PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));}
        if(S.Kind==4&&S.Index==1)
        {
            const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage);
            if(Board)for(FName Id:Board->QuestIds)if(Id!=HUD->SelectedQuest)
            {HUD->FocusedQuest=Id;HUD->bQuestKeyboardFocus=true;HUD->QuestLastPointer=HUD->Pointer;break;}
        }
        bCursorPrepared=true;PreparedAt=Now;PreparedFrame=GFrameCounter;return;
    }
    if(!bShot){Capture(Game,HUD);return;}
    if(Now-ShotAt<.3)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024&&Now-ShotAt<5)return;
    AfterCapture(Game,HUD);++Scene;
    if(Scene>=(ArtOnly()?3:Scenes().Num())){Finish();return;}bPrepared=false;
}
