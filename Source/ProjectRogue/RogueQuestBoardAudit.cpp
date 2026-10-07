#include "RogueQuestBoardAudit.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "RogueQuestLayout.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "UnrealClient.h"

namespace RogueBoardReview
{
constexpr int32 SceneCount=15,PassCount=3;
bool PressureReview(){return FParse::Param(FCommandLine::Get(),TEXT("RoguePressureQuestReview"));}
int32 ReviewScenes(){return PressureReview()?2:SceneCount;}
int32 ReviewPasses(){return PressureReview()?2:PassCount;}
int32 Width(int32 Pass){return Pass==0?1920:PressureReview()?1600:1280;}
int32 Height(int32 Pass){return Pass==0?1080:PressureReview()?900:Pass==1?720:960;}
float Reading(int32 Pass){return PressureReview()?1.f:Pass==0?1.f:1.35f;}
const TCHAR* Name(int32 Scene)
{
    if(PressureReview())return Scene==0?TEXT("Mastery-Paging"):TEXT("Causeway-No-Paging");
    const TCHAR* Names[]={TEXT("01-Fresh"),TEXT("02-First-Completion"),TEXT("03-Partial-Progress"),TEXT("04-Complete"),
        TEXT("05-Hidden-Completion"),TEXT("06-Hecate-Branches"),TEXT("07-Keiana-Complete"),TEXT("08-Mastery-Branches"),TEXT("09-Dunes-Branches"),
        TEXT("10-Undiscovered-Detail"),TEXT("11-Keyboard-Focus"),TEXT("12-Expanded-Chapters-First"),
        TEXT("13-Expanded-Chapter-IV"),TEXT("14-Expanded-Chapter-VII"),TEXT("15-Characters-After-Overflow")};
    return Names[Scene];
}
FString Json(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));
    return TEXT("\"")+Value+TEXT("\"");
}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Data;if(!FFileHelper::LoadFileToArray(Data,*Path)||Data.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};
    for(int32 I=0;I<8;++I)if(Data[I]!=Signature[I])return FIntPoint::ZeroValue;
    const auto Read=[&](int32 I){return int32((uint32(Data[I])<<24)|(uint32(Data[I+1])<<16)|(uint32(Data[I+2])<<8)|uint32(Data[I+3]));};
    return FIntPoint(Read(16),Read(20));
}
FString QuestStateText(const FRogueQuestSaveData& State)
{
    FString Result;FRogueQuestSaveData::StaticStruct()->ExportText(Result,&State,nullptr,nullptr,PPF_None,nullptr);return Result;
}
}

bool URogueQuestBoardAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueQuestBoardAudit"));}
bool URogueQuestBoardAudit::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game;}
void URogueQuestBoardAudit::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE BOARD REVIEW %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueQuestBoardAudit::ProtectPlayerFiles()
{
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved")),
        FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved"))};
    for(const auto& Root:ProtectedRoots)
    {
        TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const TCHAR* Relative:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {const FString Path=Root/Relative;if(IFileManager::Get().FileExists(*Path))Files.Add(Path);else AbsentFiles.Add(Path);}
        for(const auto& File:Files)
        {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*File),TEXT("Player file readable: ")+File);ProtectedFiles.Add(File,MoveTemp(Bytes));}
    }
}
void URogueQuestBoardAudit::Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings)
{
    using namespace RogueBoardReview;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(Scene==0)
    {
        Settings->SetInterfaceScale(Reading(Pass));
        PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),Width(Pass),Height(Pass)),false);
    }
    Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    auto* Profile=Game->Progression.Get();
    Check(!Profile->IsPersistentProfile(),TEXT("Screenshot fixture cannot write a player profile"));
    if(Profile->IsPersistentProfile()){Finish();return;}
    auto& State=Profile->QuestState;
    State=FRogueQuestSaveData();State.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    RogueQuests::InitializeBoards(State,736429);
    HUD->QuestAuditCategories.Reset();HUD->QuestChapterFirst=0;
    if(Scene>=11)
    {
        // Metadata only: no invented quest, board, unlock or saved receipt is installed.
        HUD->QuestAuditCategories=RogueQuestNavigation::Categories();
        const TCHAR* Numerals[]={TEXT("IV"),TEXT("V"),TEXT("VI"),TEXT("VII")};
        for(int32 I=0;I<4;++I)HUD->QuestAuditCategories.Add({FName(*FString::Printf(TEXT("Audit.Chapter%d"),I+4)),I+10,
            ERogueQuestCategoryGroup::Chapter,I+4,FString::Printf(TEXT("Chapter %s"),Numerals[I]),FString::Printf(TEXT("Chapter %s"),Numerals[I]),NAME_None});
    }
    const int32 Category=PressureReview()?(Scene==0?5:7):Scene==12?10:Scene==13?13:Scene==14?1:Scene==5||Scene==10?2:Scene==6?4:Scene==7?5:Scene==8?6:0;
    const int32 BoardIndex=Scene==7||(PressureReview()&&Scene==0)?FMath::Min(1,RogueQuests::BoardCount(Category)-1):0;
    const auto* Board=RogueQuests::Board(Category,BoardIndex);
    if(!Board&&Scene>=11)Board=RogueQuests::Board(0);
    if(!Board){Check(false,TEXT("Requested logical board exists"));Finish();return;}
    const FName Root=RogueQuests::BoardStarter(State,Board->Id);
    TArray<FName> Order;Order.Add(Root);
    for(int32 I=0;I<Order.Num();++I)for(FName Next:RogueQuests::BoardNeighbors(State,Order[I]))Order.AddUnique(Next);
    Check(Order.Num()==Board->QuestIds.Num(),TEXT("Every review board is connected to its center"));
    const int32 Count=Scene==0||Scene==9||Scene>=11?0:Scene==1?1:Scene==3||Scene==6?Order.Num():Scene==4?1:FMath::Max(3,Order.Num()/3);
    for(int32 I=0;I<Count;++I)
    {
        const FName Id=Scene==4?Order.Last():Order[I];
        const auto* Def=RogueQuests::Find(Id);if(!Def)continue;
        FRogueQuestProgress Entry;Entry.Id=Id;Entry.Progress=Def->Target;Entry.bCompleted=true;Entry.bRewarded=true;
        State.Progress.Add(Entry);Profile->Obols+=Def->ObolReward;
    }
    FName Selected=Scene==4||Scene==9?Order.Last():Root;
    if(Count>1&&Count<Order.Num())
        for(FName Id:Order)if(RogueQuests::IsRevealed(State,Id)&&!RogueQuests::IsCompleted(State,Id))
        {
            Selected=Id;FRogueQuestProgress Entry;Entry.Id=Id;Entry.Progress=RogueQuests::Find(Id)->Target/3;
            State.Progress.Add(Entry);break;
        }
    Check(RogueQuests::IsValidState(State),TEXT("Staged completion receipts are valid and belong only to this fixture"));
    Profile->SelectCharacter(Category==4?FName(TEXT("StyxWolf")):Category==2?FName(TEXT("Hecate")):FName(TEXT("FallenHoplite")));
    Game->Phase=ERoguePhase::Preparation;Game->bInSanctuary=true;Game->bRunOverviewOpen=false;
    Game->OpenSanctuaryMenu(9);Game->AnnouncementRemaining=0;HUD->ClearKeywordInspection();
    HUD->QuestCategory=Category;HUD->QuestPage=BoardIndex;HUD->SelectedQuest=Selected;
    if(Scene==14)HUD->QuestChapterFirst=4;
    HUD->bQuestKeyboardFocus=Scene==10;
    HUD->FocusedQuest=Scene==10?Root:Selected;
    HUD->RefreshQuestBoard(Profile);PreparedQuestState=QuestStateText(State);
    PC->SetMouseLocation(4,4);
    Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
    PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;
}
void URogueQuestBoardAudit::Capture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueBoardReview;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;PC->GetViewportSize(W,H);
    CurrentShot=FString::Printf(TEXT("%dx%d-Text%d-%s.png"),W,H,FMath::RoundToInt(Reading(Pass)*100),Name(Scene));
    const auto& State=Game->Progression->GetQuestState();const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage);
    Check(W==Width(Pass)&&H==Height(Pass),TEXT("Viewport has requested dimensions: ")+CurrentShot);
    Check(HUD->GetTextOverflowCount()==0,TEXT("All text fits: ")+CurrentShot);
    Check(FMath::IsNearlyEqual(HUD->ReadingScale,Reading(Pass)),TEXT("Correct reading scale: ")+CurrentShot);
    UTexture2D* Art=HUD->UIArt.FindRef(TEXT("QuestBoardBackground"));Check(Art&&Art->GetResource(),TEXT("Production Greek board art is bound"));
    const auto Navigation=RogueQuestNavigation::Layout(HUD->QuestCategories(),HUD->QuestCategory,HUD->QuestChapterFirst,HUD->ReadingScale);
    const TArray<int32> ExpectedCharacters={1,2,3,4,5};
    for(int32 I=0;I<ExpectedCharacters.Num();++I)
        Check(Navigation.Tabs.IsValidIndex(I)&&Navigation.Tabs[I].CategoryIndex==ExpectedCharacters[I],TEXT("Characters and Mastery stay first in the approved order"));
    Check(Navigation.Tabs.ContainsByPredicate([HUD](const auto& Tab){return Tab.CategoryIndex==HUD->QuestCategory;}),TEXT("Selected category remains visible after overflow and large text"));
    for(const auto& Category:HUD->QuestCategories())
    {
        const auto* Tab=Navigation.Tabs.FindByPredicate([&Category](const auto& T){return T.CategoryIndex==Category.CategoryIndex;});
        const auto* Hit=HUD->GetHitBoxWithName(RogueQuestNavigation::Action(Category.CategoryIndex));
        Check(Tab?Hit&&Hit->Contains(HUD->UIOrigin+Tab->Bounds.GetCenter()*HUD->UIScale):Hit==nullptr,TEXT("Only visible metadata tabs expose accurate hitboxes: ")+Category.Label);
        if(Tab)
        {
            const float TextWidth=HUD->MeasureLabel(Category.Label,16.f,true),TextHeight=HUD->MeasureLineHeight(16.f,true);
            Check(TextWidth<=Tab->Bounds.GetSize().X-24.f&&TextHeight<=Tab->Bounds.GetSize().Y-10.f,TEXT("Navigation label fits at a readable text size: ")+Category.Label);
        }
    }
    Check((HUD->GetHitBoxWithName(TEXT("QuestPreviousChapters"))!=nullptr)==Navigation.bPrevious&&(HUD->GetHitBoxWithName(TEXT("QuestNextChapters"))!=nullptr)==Navigation.bNext,TEXT("Overflow arrows expose only reachable chapter windows"));
    const bool Paging=RogueQuestNavigation::AllowsBoardPaging(HUD->QuestCategories(),HUD->QuestCategory);
    Check((HUD->GetHitBoxWithName(TEXT("QuestPreviousPage"))!=nullptr)==(Paging&&HUD->QuestPage>0)&&
        (HUD->GetHitBoxWithName(TEXT("QuestNextPage"))!=nullptr)==(Paging&&HUD->QuestPage+1<RogueQuests::BoardCount(HUD->QuestCategory)),
        TEXT("Only Mastery exposes board-page hitboxes, with correct boundaries"));
    if(!Board)
    {
        Check(Scene==12||Scene==13,TEXT("Only temporary future chapter fixtures have no board"));
        Check(HUD->SelectedQuest.IsNone()&&HUD->FocusedQuest.IsNone(),TEXT("Future navigation does not borrow an existing chapter's selection"));
        for(const auto& Def:RogueQuests::Catalog())Check(HUD->GetHitBoxWithName(FName(*(TEXT("QuestNode_")+Def.Id.ToString())))==nullptr,TEXT("Empty temporary chapters expose no real quest hitboxes"));
    }
    else
    {
    const auto* Selected=RogueQuests::Find(HUD->SelectedQuest);
    Check(Board&&Selected&&Board->QuestIds.Contains(Selected->Id),TEXT("Selection remains on the displayed logical board"));
    int32 Revealed=0;bool HitsFit=true;
    for(const auto& Def:RogueQuests::Catalog())
    {
        const auto* Box=HUD->GetHitBoxWithName(FName(*(TEXT("QuestNode_")+Def.Id.ToString())));
        if(!Board->QuestIds.Contains(Def.Id)){HitsFit&=Box==nullptr;continue;}
        const FIntPoint Cell=RogueQuests::BoardGrid(State,Def.Id);
        const FVector2D At=RogueQuestLayout::TileBounds(Cell).Min;
        HitsFit&=Box&&Box->Contains(HUD->UIOrigin+(At+FVector2D(2,2))*HUD->UIScale)&&Box->Contains(HUD->UIOrigin+(At+FVector2D(59,59))*HUD->UIScale);
        const auto View=RogueQuests::Present(State,Def.Id);Revealed+=View.bRevealed?1:0;
        if(!View.bRevealed)Check(View.Icon.IsNone()&&View.Description.IsEmpty()&&View.Story.IsEmpty()&&View.UnlockDescription.IsEmpty()&&View.Target==0&&View.Progress==0&&View.ObolReward==0,TEXT("Concealed tile exposes no metadata: ")+Def.Id.ToString());
    }
    Check(HitsFit,TEXT("Rendered hitboxes follow saved tile positions and exclude other boards"));
    Check(RogueQuests::BoardGrid(State,RogueQuests::BoardStarter(State,Board->Id))==FIntPoint(3,3),TEXT("Saved starter occupies the central tile"));
    if(Scene==0)Check(Revealed==1&&HUD->SelectedQuest==RogueQuests::BoardStarter(State,Board->Id),TEXT("Fresh board shows exactly its centered starter"));
    if(Scene==3||Scene==6)Check(Revealed==Board->QuestIds.Num(),TEXT("Completed board is fully revealed"));
    if(Scene==4)Check(!RogueQuests::IsCompleted(State,RogueQuests::BoardStarter(State,Board->Id))&&RogueQuests::IsCompleted(State,HUD->SelectedQuest),TEXT("Hidden out-of-order completion reveals its own branch without needing the starter"));
    if(Scene==9)Check(!RogueQuests::Present(State,HUD->SelectedQuest).bRevealed,TEXT("Selected concealed tile has generic undiscovered details"));
    if(Scene==10)Check(HUD->bQuestKeyboardFocus&&HUD->FocusedQuest!=HUD->SelectedQuest,TEXT("Keyboard focus is independent from the selected detail"));
    }
    Check(FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(State),RogueQuests::CompletedCount(State)*.0025,1.e-9),TEXT("XP remains 0.25 percent per unique completion"));
    Shots.Add(CurrentShot);ExpectedSizes.Add(FIntPoint(Width(Pass),Height(Pass)));
    FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);ShotAt=FPlatformTime::Seconds();bShot=true;
}
void URogueQuestBoardAudit::Finish()
{
    using namespace RogueBoardReview;if(bFinished)return;bFinished=true;
    Check(Shots.Num()==ReviewScenes()*ReviewPasses(),PressureReview()?TEXT("Mastery and Causeway captured at 1920x1080 and 1600x900"):TEXT("Every progression and expanded navigation scene captured at 1080p, enlarged 720p and enlarged 4:3"));
    for(int32 I=0;I<Shots.Num();++I)Check(PngSize(Folder/Shots[I])==ExpectedSizes[I],TEXT("PNG dimensions match requested viewport: ")+Shots[I]);
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file unchanged: ")+Pair.Key);}
    for(const auto& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No absent preference file created: ")+Path);
    for(const auto& Root:ProtectedRoots)
    {TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);for(const auto& File:Files)Check(ProtectedFiles.Contains(File),TEXT("No player save created: ")+File);}
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"fixture\":\"Staged progression on transient profiles; screenshots rendered by production quest UI, not gameplay-balance evidence\",\"checks\":["),*Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE BOARD REVIEW COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueQuestBoardAudit::Tick(float DeltaTime)
{
    using namespace RogueBoardReview;if(bFinished)return;
    const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>240){Check(false,TEXT("Focused render review completes within its time limit"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!HUD||!Settings||!Game->Progression||!Game->Hero||Now-Started<3)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueQuestBoardLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/QuestBoards")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        ProtectPlayerFiles();Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Audit starts without persistent profile or settings access"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
    }
    if(!bPrepared){Prepare(Game,HUD,Settings);return;}
    if(Now-PreparedAt<.5||GFrameCounter<=PreparedFrame+3)return;
    if(!bShot){Capture(Game,HUD);return;}
    if(Now-ShotAt<.35)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024&&Now-ShotAt<5)return;
    // Exercise the rendered node target, rather than calling a model selection directly.
    const auto* Node=HUD->GetHitBoxWithName(FName(*(TEXT("QuestNode_")+HUD->SelectedQuest.ToString())));
    if(Node)
    {
        const FIntPoint Cell=RogueQuests::BoardGrid(Game->Progression->GetQuestState(),HUD->SelectedQuest);
        const FVector2D At=RogueQuestLayout::TileCenter(Cell),Pixel=HUD->UIOrigin+At*HUD->UIScale;
        HUD->Pointer=At;
        Check(HUD->GetHitBoxAtCoordinates(Pixel,true)==Node&&HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed),TEXT("Actual screen-coordinate click selects a rendered tile"));
        HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    }
    // The same guarded action is called by mouse hits, PageUp/PageDown and
    // controller triggers. Hidden or stale actions cannot page other categories.
    const int32 OriginalPage=HUD->QuestPage;
    const bool Paging=RogueQuestNavigation::AllowsBoardPaging(HUD->QuestCategories(),HUD->QuestCategory);
    for(int32 Direction:{-1,1})
    {
        HUD->QuestPage=OriginalPage;HUD->RefreshQuestBoard(Game->Progression);
        const int32 Next=OriginalPage+Direction;
        const bool Allowed=Paging&&Next>=0&&Next<RogueQuests::BoardCount(HUD->QuestCategory);
        Check(HUD->HandleQuestClick(Direction<0?TEXT("QuestPreviousPage"):TEXT("QuestNextPage"),Game->Progression)==Allowed&&HUD->QuestPage==(Allowed?Next:OriginalPage),
            TEXT("Mouse, keyboard and controller board action guard permits only valid Mastery pages"));
    }
    HUD->QuestPage=OriginalPage;HUD->RefreshQuestBoard(Game->Progression);
    // Exercise production category click dispatch and the exact helper shared by Q/E and shoulders.
    const auto Navigation=RogueQuestNavigation::Layout(HUD->QuestCategories(),HUD->QuestCategory,HUD->QuestChapterFirst,HUD->ReadingScale);
    if(Navigation.bNext||Navigation.bPrevious)
    {
        const bool Next=Navigation.bNext;const auto Chapters=RogueQuestNavigation::Ordered(HUD->QuestCategories(),true);
        const int32 Expected=Chapters[Navigation.ChapterFirst+(Next?1:-1)*Navigation.ChapterCapacity];
        HUD->Pointer=(Next?Navigation.NextBounds:Navigation.PreviousBounds).GetCenter();
        const FVector2D Pixel=HUD->UIOrigin+HUD->Pointer*HUD->UIScale;
        Check(HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed)&&HUD->QuestCategory==Expected,TEXT("Actual overflow-arrow click selects the next reachable chapter window"));
        HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
        const auto After=RogueQuestNavigation::Layout(HUD->QuestCategories(),HUD->QuestCategory,HUD->QuestChapterFirst,HUD->ReadingScale);
        Check(After.Tabs.ContainsByPredicate([Expected](const auto& Tab){return Tab.CategoryIndex==Expected;}),TEXT("Paging keeps its selected chapter visible"));
    }
    for(const auto& Tab:Navigation.Tabs)
    {
        const FVector2D Pixel=HUD->UIOrigin+Tab.Bounds.GetCenter()*HUD->UIScale;HUD->Pointer=Tab.Bounds.GetCenter();
        Check(HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed)&&HUD->QuestCategory==Tab.CategoryIndex,TEXT("Actual screen-coordinate tab click selects its complete stable key"));
        HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    }
    const auto Order=RogueQuestNavigation::Ordered(HUD->QuestCategories());
    for(int32 I=0;I<Order.Num();++I)
    {
        HUD->HandleQuestClick(RogueQuestNavigation::Action(Order[I]).ToString(),Game->Progression);
        Check(HUD->StepQuestCategory(1,Game->Progression)&&HUD->QuestCategory==Order[(I+1)%Order.Num()],TEXT("Keyboard and controller next-category route follows the visible order"));
        Check(HUD->StepQuestCategory(-1,Game->Progression)&&HUD->QuestCategory==Order[I],TEXT("Keyboard and controller previous-category route reverses the same order"));
    }
    const int32 BeforeInvalid=HUD->QuestCategory;
    Check(!HUD->HandleQuestClick(TEXT("QuestCategory_99999999999999999999"),Game->Progression)&&HUD->QuestCategory==BeforeInvalid,TEXT("Overflowing action cannot select a partial category key"));
    Check(QuestStateText(Game->Progression->GetQuestState())==PreparedQuestState,TEXT("Navigation leaves all saved starters, tile positions and quest receipts unchanged"));
    if(++Scene>=ReviewScenes()){Scene=0;if(++Pass>=ReviewPasses()){Finish();return;}}
    bPrepared=false;
}
