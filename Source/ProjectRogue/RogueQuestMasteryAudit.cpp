#include "RogueQuestMasteryAudit.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "RogueQuestLayout.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "RogueDivinity.h"
#include "RoguePowerTooltip.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"

namespace RogueQuestRenderAudit
{
constexpr int32 SceneCount=24,PassCount=6;
int32 Width(int32 Pass){return Pass%3==0?1280:Pass%3==1?1600:1920;}
int32 Height(int32 Pass){return Pass%3==0?720:Pass%3==1?900:1080;}
float Reading(int32 Pass){return Pass>=3?1.35f:1.f;}
const TCHAR* Name(int32 Scene)
{const TCHAR* Names[]={TEXT("Fresh-Hidden"),TEXT("Revealed-Progress"),TEXT("Completed-Reward"),TEXT("Mastery-Long-Objective"),TEXT("Mastery-Earned-Upgrade"),TEXT("Keiana-Restricted-Build"),TEXT("Mastery-Last-Board"),TEXT("Powers-Six-Slots"),TEXT("Passives-Ten"),TEXT("Weapon-Upgrades"),TEXT("Helmet-Equipment"),TEXT("Hover-Power-1"),TEXT("Hover-Power-2"),TEXT("Hover-Power-3"),TEXT("Hover-Power-4"),TEXT("Hover-Power-5"),TEXT("Hover-Power-6"),TEXT("Hover-Free-Weapon"),TEXT("Hover-Passives"),TEXT("Hover-Weapon-Upgrades"),TEXT("Hover-Passive-Card"),TEXT("Hover-Weapon-Card"),TEXT("Mastery-Coarse-States"),TEXT("Blessing-Diamond-Frames")};return Names[Scene];}
FString Json(FString Value)
{Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Value+TEXT("\"");}
FIntPoint PngDimensions(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};
    for(int32 I=0;I<8;++I)if(Bytes[I]!=Signature[I])return FIntPoint::ZeroValue;
    if(Bytes[12]!='I'||Bytes[13]!='H'||Bytes[14]!='D'||Bytes[15]!='R')return FIntPoint::ZeroValue;
    const auto Read=[&Bytes](int32 Offset){return int32((uint32(Bytes[Offset])<<24)|(uint32(Bytes[Offset+1])<<16)|(uint32(Bytes[Offset+2])<<8)|uint32(Bytes[Offset+3]));};
    return FIntPoint(Read(16),Read(20));
}
}
bool URogueQuestMasteryAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueQuestMasteryAudit"));}
bool URogueQuestMasteryAudit::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game;}
void URogueQuestMasteryAudit::Check(bool Passed,const FString& Description)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Passed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE QUEST RENDER %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueQuestMasteryAudit::ProtectPlayerFiles()
{
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved"))};
    for(const auto& Root:ProtectedRoots)
    {
        TArray<FString> Paths;IFileManager::Get().FindFilesRecursive(Paths,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const TCHAR* Relative:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {const FString Path=Root/Relative;if(IFileManager::Get().FileExists(*Path))Paths.Add(Path);else AbsentFiles.Add(Path);}
        for(const FString& Path:Paths)
        {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Protected player file is readable: ")+Path);ProtectedFiles.Add(Path,MoveTemp(Bytes));}
    }
}
void URogueQuestMasteryAudit::Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings)
{
    using namespace RogueQuestRenderAudit;using M=ERogueQuestMetric;
    if(Scene==0)
    {
        Settings->SetInterfaceScale(Reading(Pass));
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),Width(Pass),Height(Pass)),false);
    }
    Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    auto* Profile=Game->Progression.Get();
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Every scene has an isolated transient save"));
    if(!Profile||Profile->IsPersistentProfile()){Finish();return;}
    auto& State=Profile->QuestState;
    State=FRogueQuestSaveData();State.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    const bool BoardsReady=RogueQuests::InitializeBoards(State,915736);
    Check(BoardsReady,TEXT("Render fixtures use reproducible saved board layouts"));
    if(!BoardsReady){Finish();return;}
    Profile->SelectCharacter(Scene==5?FName(TEXT("StyxWolf")):FName(TEXT("Hecate")));
    const auto SelectQuestBoard=[&](FName Id)
    {
        const auto* Board=RogueQuests::BoardForQuest(Id);
        Check(Board!=nullptr,TEXT("Requested detail belongs to a logical board"));
        if(!Board)return;
        HUD->QuestCategory=Board->CategoryIndex;HUD->QuestPage=INDEX_NONE;
        for(int32 Index=0;Index<RogueQuests::BoardCount(Board->CategoryIndex);++Index)
            if(RogueQuests::Board(Board->CategoryIndex,Index)==Board){HUD->QuestPage=Index;break;}
        Check(HUD->QuestPage!=INDEX_NONE,TEXT("Selected detail resolves to its category board index"));
        HUD->SelectedQuest=HUD->FocusedQuest=Id;HUD->HoveredQuest=NAME_None;HUD->bQuestKeyboardFocus=false;
    };
    const auto RevealFixtureDetail=[&](FName Id)
    {
        // These isolated typography fixtures need a particular unfinished detail,
        // independent of the random starter. Retain visibility using the same
        // receipt as migrated profiles; the focused board audit covers fresh
        // discovery, and no completion, counter, reward or player save is changed.
        State.LegacyRevealedQuests.AddUnique(Id);
    };
    Game->Phase=ERoguePhase::Preparation;Game->bInSanctuary=true;Game->bRunOverviewOpen=false;
    HUD->BuildHoverId=NAME_None;HUD->BuildTooltipBounds=FBox2D(ForceInit);HUD->BuildTooltipScroll=0;HoverFrame=0;HoverSwitchFrame=0;ExpectedHover=NAME_None;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(4,4);
    if(Scene>=7)PrepareBuildScene(Game,HUD,Settings,Scene<=10?Scene-7:Scene==20?1:Scene==21?2:0);
    else
    {
    Game->OpenSanctuaryMenu(9);Game->AnnouncementRemaining=0.f;HUD->ClearKeywordInspection();HUD->QuestCategory=0;HUD->QuestPage=0;
    FRogueQuestRunSnapshot Snapshot;Snapshot.RunId=FGuid::NewGuid();Snapshot.MapId=TEXT("ShoresOfStyx");Snapshot.CharacterId=Profile->GetActiveCharacterId();Snapshot.bHasMasteryTelemetry=true;
    if(Scene>=1&&Scene<=2)
    {Snapshot.Set(M::Descents,1);Snapshot.Set(M::Kills,Scene==1?300:500);Check(Profile->RecordQuestProgress(Snapshot,true),TEXT("Review seeds actual partial/completed counters"));}
    if(Scene==3||Scene==4)
    {
        Snapshot.bFinished=true;Snapshot.Set(M::SurvivalSeconds,600);Snapshot.Set(M::DifficultyRanks,5);Snapshot.Set(M::Damage,1000000);
        FRogueQuestSourceDamage Source;Source.SourceId=Scene==3?FName(TEXT("Summon.ArmyOfForgotten")):FName(TEXT("Power.Thunderbolt"));Source.Damage=250000;Snapshot.SourceDamage.Add(Source);
        Check(Profile->RecordQuestProgress(Snapshot,true),TEXT("Review seeds a real named-source mastery through normal evaluation"));
    }
    if(Scene==5)
    {
        Snapshot.bFinished=true;Snapshot.Set(M::Descents,1);Snapshot.Set(M::DifficultyRanks,10);Snapshot.Set(M::WardenVictories,1);Snapshot.Set(M::AcquiredPowers,2);
        Check(Profile->RecordQuestProgress(Snapshot,true),TEXT("Review seeds a real character restricted-build completion"));
    }
    if(Scene==0)
    {
        const auto* Board=RogueQuests::Board(0,0);FName Hidden;
        if(Board)for(FName Id:Board->QuestIds)if(!RogueQuests::IsRevealed(State,Id)){Hidden=Id;break;}
        Check(!Hidden.IsNone(),TEXT("Fresh fixture selects an actually concealed objective"));SelectQuestBoard(Hidden);
    }
    if(Scene==1||Scene==2)
    {SelectQuestBoard(TEXT("Shores.FirstFifty"));if(Scene==1)RevealFixtureDetail(HUD->SelectedQuest);}
    if(Scene==3){SelectQuestBoard(RogueQuests::MasteryQuestId(TEXT("ArmyOfForgotten"),3));RevealFixtureDetail(HUD->SelectedQuest);}
    if(Scene==4)SelectQuestBoard(RogueQuests::MasteryQuestId(TEXT("Thunderbolt"),1));
    if(Scene==5)SelectQuestBoard(TEXT("Keiana.Focused"));
    if(Scene==6)
    {
        const auto* Board=RogueQuests::Board(5,RogueQuests::BoardCount(5)-1);
        Check(Board!=nullptr,TEXT("Final Mastery subboard exists"));
        if(Board)SelectQuestBoard(RogueQuests::BoardStarter(State,Board->Id));
    }
    }
    if(Scene==22)
    {
        Game->bRunOverviewOpen=false;Game->Phase=ERoguePhase::Preparation;Game->bInSanctuary=true;Game->OpenSanctuaryMenu(9);
        SelectQuestBoard(RogueQuests::MasteryQuestId(TEXT("EmberFan"),3));RevealFixtureDetail(HUD->SelectedQuest);
    }
    if(Scene<7||Scene==22)Check(RogueQuests::IsValidState(State),TEXT("Rendered fixture has valid quest receipts and board placement"));
    if(Scene==23)
    {
        Game->bRunOverviewOpen=false;Game->Phase=ERoguePhase::ChoosingBoon;
        Game->BoonChoices={URogueDivinity::FindPower(TEXT("Aegis")),URogueDivinity::FindPower(TEXT("PowerMight.EmberFan")),URogueDivinity::FindPower(TEXT("Staff.RunicFocus"))};
        Game->BoonChoiceRarities={ERogueRarity::Rare,ERogueRarity::Rare,ERogueRarity::Rare};
    }
    Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetActorTickEnabled(false);
    PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;
}
bool URogueQuestMasteryAudit::Click(ARogueHUD* HUD,FName Name,FVector2D Logical)
{
    const FVector2D Pixel=HUD->UIOrigin+Logical*HUD->UIScale;
    const auto* Box=HUD->GetHitBoxAtCoordinates(Pixel,true);const bool Matches=Box&&Box->GetName()==Name;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
    HUD->Pointer=Logical;const bool Sent=Matches&&HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    Check(Matches&&Sent,TEXT("Actual screen click reaches ")+Name.ToString());return Matches&&Sent;
}
void URogueQuestMasteryAudit::Capture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueQuestRenderAudit;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;if(PC)PC->GetViewportSize(W,H);
    CurrentShot=FString::Printf(TEXT("%dx%d-Text%d-%s.png"),W,H,FMath::RoundToInt(Reading(Pass)*100),Name(Scene));
    Check(W==Width(Pass)&&H==Height(Pass),FString::Printf(TEXT("Requested %dx%d viewport is actually %dx%d: %s"),Width(Pass),Height(Pass),W,H,*CurrentShot));
    Check(HUD->GetTextOverflowCount()==0,TEXT("All quest text fits: ")+CurrentShot);
    Check(FMath::IsNearlyEqual(HUD->ReadingScale,Reading(Pass)),TEXT("Text scale matches capture name: ")+CurrentShot);
    const FVector2D End=HUD->UIOrigin+FVector2D(1440,900)*HUD->UIScale;
    Check(HUD->UIOrigin.X>=-.5f&&HUD->UIOrigin.Y>=-.5f&&End.X<=W+.5f&&End.Y<=H+.5f,TEXT("Complete board and footer fit the viewport"));
    if(Scene<7||Scene==22)
    {
    UTexture2D* Art=HUD->UIArt.FindRef(TEXT("QuestBoardBackground"));Check(Art&&Art->GetResource(),TEXT("Imported original board texture is bound"));
    const auto& State=Game->Progression->GetQuestState();
    const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage);
    Check(Board!=nullptr,TEXT("Displayed logical board exists"));
    int32 Visible=0;bool Fit=true;
    for(const auto& Definition:RogueQuests::Catalog())
    {
        const auto* Box=HUD->GetHitBoxWithName(FName(*(TEXT("QuestNode_")+Definition.Id.ToString())));
        if(!Board||!Board->QuestIds.Contains(Definition.Id)){Fit&=Box==nullptr;continue;}
        ++Visible;const FIntPoint Cell=RogueQuests::BoardGrid(State,Definition.Id);
        const FBox2D Bounds=RogueQuestLayout::TileBounds(Cell);
        Fit&=RogueQuestLayout::IsCell(Cell)&&Box&&Box->Contains(HUD->UIOrigin+(Bounds.Min+FVector2D(2,2))*HUD->UIScale)&&Box->Contains(HUD->UIOrigin+(Bounds.Max-FVector2D(2,2))*HUD->UIScale);
        Fit&=RogueQuestLayout::BoardBounds().IsInsideOrOn(Bounds.Min)&&RogueQuestLayout::BoardBounds().IsInsideOrOn(Bounds.Max);
    }
    Check(Fit&&Board&&Visible==Board->QuestIds.Num(),TEXT("Only the active logical board's saved cells have correctly bounded hitboxes"));
    const auto Selected=RogueQuests::Present(State,HUD->SelectedQuest);
    Check(Board&&Board->QuestIds.Contains(Selected.Id),TEXT("Selected detail belongs to the displayed logical board"));
    if(Scene==0)Check(!Selected.bRevealed&&Selected.Description.IsEmpty()&&Selected.Icon.IsNone()&&Selected.UnlockDescription.IsEmpty(),TEXT("Hidden selected detail exposes no secret metadata"));
    if(Scene==1)Check(Selected.bRevealed&&!Selected.bCompleted&&Selected.Progress==300,TEXT("Revealed unfinished detail shows actual progress"));
    if(Scene==2)Check(Selected.bCompleted&&Selected.Progress==Selected.Target,TEXT("Completed detail shows its earned reward"));
    if(Scene==3)Check(Selected.bRevealed&&!Selected.bCompleted&&Selected.Description.Len()>150,TEXT("Long mastery objective remains visible without premature completion"));
    if(Scene==4)Check(Selected.bCompleted&&!Selected.UnlockDescription.IsEmpty(),TEXT("Earned mastery detail names the real unlocked upgrade"));
    if(Scene==5)Check(Selected.bCompleted&&HUD->QuestCategory==4,TEXT("Character-specific compound completion has its own board"));
    if(Scene==6)Check(HUD->QuestCategory==5&&HUD->QuestPage==RogueQuests::BoardCount(5)-1,TEXT("Last-board fixture displays the final Mastery school"));
    if(Scene==22)
    {
        Check(Selected.bRevealed&&!Selected.bCompleted,TEXT("Unfinished new mastery stays revealed and grayscale beside earned milestones"));
        bool HasMuted=false;for(const auto& Pair:HUD->PixelIconInstances)HasMuted|=Pair.Key.StartsWith(TEXT("0/0/1/"));
        Check(HasMuted,TEXT("Revealed unfinished new mastery icons use the same coarse sampler with grayscale enabled"));
    }
    Check(FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(Game->Progression->GetQuestState()),RogueQuests::CompletedCount(Game->Progression->GetQuestState())*.0025,1.e-9),TEXT("Footer bonus derives from all unique account completions"));
    }
    else if(Scene<=9)
    {
        Check(Game->bRunOverviewOpen&&HUD->RunOverviewTab==0&&HUD->OverviewSchool==Scene-7,TEXT("The requested live build category is displayed"));
        Check(Game->Divinity&&Game->Divinity->GetAcquiredPowerCount()==6,TEXT("The six acquired-power slots contain six powers"));
        for(const TCHAR* Id:{TEXT("OverviewSchool0"),TEXT("OverviewSchool1"),TEXT("OverviewSchool2")})Check(HUD->GetHitBoxWithName(Id)!=nullptr,FString(TEXT("A separate build category has a rendered control: "))+Id);
        int32 Passives=0,WeaponUpgrades=0;
        for(const auto& Power:URogueDivinity::GetDefinitions())if(Game->Divinity&&Game->Divinity->GetRank(Power.Id)>0)
        {Passives+=URogueDivinity::GetCategory(Power.Id)==ERoguePowerCategory::Passive?1:0;WeaponUpgrades+=URogueDivinity::GetCategory(Power.Id)==ERoguePowerCategory::WeaponUpgrade?1:0;}
        Check(Passives>=10&&WeaponUpgrades>=4,TEXT("Passives and weapon upgrades remain separate from the six-power count"));
    }
    else if(Scene==10)
    {
        Check(HUD->GetPreparationTab()==1&&HUD->InventoryFilter==8,TEXT("Equipment uses the dedicated helmet filter"));
        const auto* Helmet=Game->Progression->GetEquippedItemAtSlot(8);
        Check(Helmet&&Helmet->Slot==ERogueSlot::Head&&Helmet->BaseId==TEXT("OracleHood"),TEXT("The real Head slot displays the equipped Oracle Hood"));
        Check(HUD->GetHitBoxWithName(TEXT("GearSlot8"))!=nullptr,TEXT("The helmet equipment slot has a rendered hitbox"));
    }
    if(Scene>=11&&Scene<=21)
    {
        Check(HUD->BuildHoverId==ExpectedHover&&!ExpectedHover.IsNone(),TEXT("Real mouse hover opens the requested detail immediately: ")+ExpectedHover.ToString());
        const FBox2D Bounds=HUD->BuildTooltipBounds;
        Check(Bounds.bIsValid&&Bounds.Min.X>=20&&Bounds.Min.Y>=20&&Bounds.Max.X<=1420.1&&Bounds.Max.Y<=880.1,TEXT("Complete hover panel stays inside all screen edges"));
        if(Scene<=19)Check(Bounds.Min.X>306,TEXT("Hover details leave every icon and category in the left strip exposed"));
        FString Id=ExpectedHover.ToString();Id.RemoveFromStart(TEXT("Card:"));
        const auto Content=RoguePowerTooltip::Describe(Game,FName(*Id));
        Check(!Content.Title.IsEmpty()&&HUD->BuildTooltipText==Content.SearchableText(),TEXT("Tooltip presents the live run's complete current detail"));
        if(Scene<=16||Scene>=20)Check(HUD->BuildTooltipText.Contains(TEXT("Rank "))&&HUD->BuildTooltipText.Contains(TEXT("Rare")),TEXT("Owned icon tooltip includes its real rank and rarity"));
        if(Scene==11)Check(Content.Sections.Num()>1&&HUD->BuildTooltipText.Contains(Game->Divinity->DescribePower(URogueDivinity::FindPower(TEXT("PowerMight.EmberFan")))),TEXT("Power tooltip includes the learned specialization's live effect"));
        if(Scene==17)Check(HUD->BuildTooltipText.Contains(TEXT("Free weapon power"))&&Content.Sections.Num()>=6,TEXT("Free weapon tooltip includes the real attack and all learned upgrade effects"));
        if(Scene==18)Check(Content.Sections.Num()==10&&HUD->BuildTooltipMaxScroll>0,TEXT("All ten passive effects remain available in a scrollable enlarged panel"));
    }
    if(Scene>=7)Check(HUD->PixelIconMaterial!=nullptr&&!HUD->PixelIconInstances.IsEmpty(),TEXT("The effective32px icon sampling material is actually used by the build renderer"));
    if(Scene==23)
    {
        bool NewDiamond=false,WeaponDiamond=false;
        for(const auto& Pair:HUD->PixelIconInstances){NewDiamond|=Pair.Key.StartsWith(TEXT("0/1/0/"));WeaponDiamond|=Pair.Key.StartsWith(TEXT("10/1/0/"));}
        Check(Game->Phase==ERoguePhase::ChoosingBoon&&NewDiamond&&WeaponDiamond,TEXT("Live blessing cards draw both new power and weapon art inside the diamond mask"));
        const TCHAR* Expected[]={TEXT("Passive  /  Athena"),TEXT("Power Upgrade  /  Ares"),TEXT("Weapon Upgrade  /  Zeus")};
        for(int32 I=0;I<3;++I)
        {
            const FName SourceId(*FString::Printf(TEXT("Gift%d"),I));
            const auto* Source=HUD->LastKeywordSources.FindByPredicate([&](const auto& Entry){return Entry.Id==SourceId;});
            Check(Source&&Source->Text.StartsWith(Expected[I]),FString(TEXT("Rendered blessing and its inspector share the correct acquisition category: "))+Expected[I]);
        }
    }
    Shots.Add(CurrentShot);RequestedSizes.Add(FIntPoint(Width(Pass),Height(Pass)));ViewportSizes.Add(FIntPoint(W,H));
    FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);ShotAt=FPlatformTime::Seconds();bShot=true;
}
void URogueQuestMasteryAudit::Finish()
{
    using namespace RogueQuestRenderAudit;if(bFinished)return;bFinished=true;
    Check(Shots.Num()==SceneCount*PassCount,TEXT("Every scene was rendered at 720p, 900p and 1080p with normal and enlarged text"));
    TArray<FIntPoint> ImageSizes;
    for(int32 I=0;I<Shots.Num();++I)
    {
        Check(IFileManager::Get().FileSize(*(Folder/Shots[I]))>1024,TEXT("Rendered image exists: ")+Shots[I]);
        const FIntPoint Size=PngDimensions(Folder/Shots[I]);ImageSizes.Add(Size);
        Check(Size==ViewportSizes[I]&&Size==RequestedSizes[I]&&Size.X>0&&Size.Y>0,FString::Printf(TEXT("PNG dimensions %dx%d match the viewport and requested fixture: %s"),Size.X,Size.Y,*Shots[I]));
    }
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file is byte-for-byte unchanged: ")+Pair.Key);}
    for(const auto& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No absent preference file was created: ")+Path);
    for(const auto& Root:ProtectedRoots){TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);for(const auto& Path:Files)Check(ProtectedFiles.Contains(Path),TEXT("No player save was created: ")+Path);}
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"fixture\":\"Explicit unattended transient profiles; production quest renderer and screen-coordinate controls\",\"checks\":["),*Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Shots[I]);}Report+=TEXT("],\"captures\":[");
    for(int32 I=0;I<Shots.Num();++I)
    {
        if(I)Report+=TEXT(",");
        Report+=FString::Printf(TEXT("{\"file\":%s,\"requested_width\":%d,\"requested_height\":%d,\"viewport_width\":%d,\"viewport_height\":%d,\"png_width\":%d,\"png_height\":%d}"),*Json(Shots[I]),RequestedSizes[I].X,RequestedSizes[I].Y,ViewportSizes[I].X,ViewportSizes[I].Y,ImageSizes[I].X,ImageSizes[I].Y);
    }
    Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE QUEST RENDER COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueQuestMasteryAudit::Tick(float DeltaTime)
{
    using namespace RogueQuestRenderAudit;if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>660){Check(false,TEXT("Rendered audit completes within eleven minutes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!HUD||!Settings||!Game->Progression||!Game->Hero||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueQuestMasteryLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/QuestMastery")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        ProtectPlayerFiles();Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Audit cannot change persistent profiles or preferences"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
    }
    if(!bPrepared){Prepare(Game,HUD,Settings);return;}
    if(Now-PreparedAt<.5||GFrameCounter<=PreparedFrame+3)return;
    if(Scene>=11&&Scene<=21&&!HoverFrame)
    {
        FVector2D Logical;
        if(Scene<=16)
        {
            const int32 Slot=Scene-11;const auto Active=Game->Divinity->GetAcquiredPowerIds();
            ExpectedHover=Active.IsValidIndex(Slot)?Active[Slot]:NAME_None;Logical=FVector2D(121+(Slot%3)*66,432+(Slot/3)*70);
        }
        else if(Scene==17){ExpectedHover=TEXT("Weapon.Staff");Logical=FVector2D(125,285);}
        else if(Scene==18){ExpectedHover=TEXT("Overview.Passives");Logical=FVector2D(184,588);}
        else if(Scene==19){ExpectedHover=TEXT("Overview.WeaponUpgrades");Logical=FVector2D(184,690);}
        else
        {
            const auto Category=Scene==20?ERoguePowerCategory::Passive:ERoguePowerCategory::WeaponUpgrade;
            for(const auto& Definition:URogueDivinity::GetDefinitions())if(Game->Divinity->GetRank(Definition.Id)>0&&URogueDivinity::GetCategory(Definition.Id)==Category)
            {ExpectedHover=FName(*(TEXT("Card:")+Definition.Id.ToString()));break;}
            Logical=FVector2D(396,364);
        }
        const FVector2D Pixel=HUD->UIOrigin+Logical*HUD->UIScale;PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
        HoverFrame=GFrameCounter;return;
    }
    if(Scene>=11&&Scene<=21&&GFrameCounter<=HoverFrame+1)return;
    if(!bShot){Capture(Game,HUD);return;}
    if(Now-ShotAt<.5)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024&&Now-ShotAt<5)return;
    if(Scene==11)
    {
        if(!HoverSwitchFrame)
        {
            const FVector2D Pixel=HUD->UIOrigin+FVector2D(187,432)*HUD->UIScale;
            PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));HoverSwitchFrame=GFrameCounter;return;
        }
        if(GFrameCounter<=HoverSwitchFrame+1)return;
        const auto Active=Game->Divinity->GetAcquiredPowerIds();
        Check(Active.IsValidIndex(1)&&HUD->BuildHoverId==Active[1],TEXT("Moving directly between adjacent power icons replaces the live tooltip immediately"));
    }
    if(Scene==4)
    {
        const int32 Before=HUD->QuestPage;
        if(Click(HUD,TEXT("QuestNextPage"),FVector2D(609,291)))
        {
            const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage);
            Check(HUD->QuestPage==Before+1&&Board&&Board->QuestIds.Contains(HUD->SelectedQuest),TEXT("Next-board control advances to another logical board and selects its own quest"));
        }
    }
    if(Scene==1)
    {
        if(Click(HUD,TEXT("QuestSuggested"),RogueQuestLayout::SuggestionBounds().GetCenter()))
        {
            const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage);
            Check(RogueQuests::Present(Game->Progression->GetQuestState(),HUD->SelectedQuest).bRevealed&&Board&&Board->QuestIds.Contains(HUD->SelectedQuest),TEXT("Suggested objective selects a revealed quest on the displayed board"));
        }
    }
    if(++Scene>=SceneCount){Scene=0;if(++Pass>=PassCount){Finish();return;}}
    bPrepared=false;
}

