#include "RogueKeywordValidationSubsystem.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RoguePlayerController.h"
#include "RogueDivinity.h"
#include "RogueSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/HUDHitBox.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace RogueKeywordAudit
{
    FString Json(FString Value)
    {
        Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));return TEXT("\"")+Value+TEXT("\"");
    }
    void Input(APlayerController* PC,FKey Key,EInputEvent Event)
    {
        if(!PC||!PC->PlayerInput)return;
        PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Event==IE_Released?0.f:1.f));
        const TArray<UInputComponent*> Empty;PC->PlayerInput->ProcessInputStack(Empty,.016f,false);
    }
}
bool URogueKeywordValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const TCHAR* Cmd=FCommandLine::Get();
    return Super::ShouldCreateSubsystem(Outer)&&FParse::Param(Cmd,TEXT("RogueKeywordAudit"))&&FParse::Param(Cmd,TEXT("unattended"))
        &&!FParse::Param(Cmd,TEXT("RogueGearAudit"))&&!FParse::Param(Cmd,TEXT("RogueUnboundAudit"))
        &&!FParse::Param(Cmd,TEXT("RogueSmoke"))&&!FParse::Param(Cmd,TEXT("RogueBalance"))&&!FParse::Param(Cmd,TEXT("RoguePanAudit"));
}
bool URogueKeywordValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game;}
void URogueKeywordValidationSubsystem::Check(bool Passed,const FString& Name)
{
    if(const int32* Existing=CheckIndices.Find(Name))
    {if(!Passed&&Checks[*Existing].StartsWith(TEXT("PASS "))){Checks[*Existing]=TEXT("FAIL ")+Name;++Failures;}return;}
    CheckIndices.Add(Name,Checks.Num());Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE KEYWORD AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueKeywordValidationSubsystem::Advance(){++Stage;StageFrame=GFrameCounter;StageTime=Elapsed;}
void URogueKeywordValidationSubsystem::ProtectFiles()
{
    TArray<FString> Roots={FPaths::ProjectSavedDir()};
    FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());FPaths::NormalizeDirectoryName(Directory);
    for(int32 Depth=0;Depth<7;++Depth)
    {
        if(IFileManager::Get().FileExists(*(Directory/TEXT("ProjectRogue.uproject"))))
        {Roots.AddUnique(Directory/TEXT("Saved"));Roots.AddUnique(Directory/TEXT("Packaged/Windows/ProjectRogue/Saved"));break;}
        const FString Parent=FPaths::GetPath(Directory);if(Parent==Directory||Parent.IsEmpty())break;Directory=Parent;
    }
    for(const auto& Root:Roots)for(const TCHAR* Relative:{TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),
        TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
    {
        const FString Path=FPaths::ConvertRelativePathToFull(Root/Relative);
        if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path))continue;
        if(!IFileManager::Get().FileExists(*Path)){AbsentFiles.Add(Path);continue;}
        TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
        Check(Read,TEXT("Read-only player-file snapshot: ")+Path);if(Read)ProtectedFiles.Add(Path,MoveTemp(Bytes));
    }
}
bool URogueKeywordValidationSubsystem::Point(ARogueHUD* H,FVector2D Logical)
{
    auto* PC=H->GetOwningPlayerController();if(!PC)return false;
    const FVector2D Pixel=H->UIOrigin+Logical*H->UIScale;
    PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));H->Pointer=Logical;
    float X=0,Y=0;return PC->GetMousePosition(X,Y)&&FVector2D::Distance(FVector2D(X,Y),Pixel)<2.f;
}
bool URogueKeywordValidationSubsystem::Hover(ARogueHUD* H,FGuid Id)
{
    const auto* Region=H->GearRegions.FindByPredicate([Id](const FRogueGearRegion& R){return R.ItemId==Id&&R.Slot==INDEX_NONE;});
    const bool Found=Region&&Point(H,Region->Bounds.GetCenter());Check(Found,TEXT("Native collection contains hover fixture: ")+Id.ToString());return Found;
}
bool URogueKeywordValidationSubsystem::ClickTerm(ARogueHUD* H,FName Id)
{
    FName Hit;FVector2D Position;
    const bool Found=H->FindKeywordHit(Id,Hit,Position);Check(Found,TEXT("Measured rendered keyword has a topmost clickable hit: ")+Id.ToString()+TEXT(" at stage ")+FString::FromInt(Stage));
    if(!Found)return false;
    auto* PC=H->GetOwningPlayerController();PC->SetMouseLocation(FMath::RoundToInt(Position.X),FMath::RoundToInt(Position.Y));
    // This routes through the real live hitbox registry and HUD notification.
    H->UpdateAndDispatchHitBoxClickEvents(Position,IE_Pressed);
    H->UpdateAndDispatchHitBoxClickEvents(Position,IE_Released);
    Check(H->GetInspectedKeyword()==Id,TEXT("Native hit dispatch opens the requested definition: ")+Id.ToString()+TEXT(" at stage ")+FString::FromInt(Stage));return true;
}
void URogueKeywordValidationSubsystem::Release(ARogueHUD* H)
{
    H->UpdateKeywordInspection(false,true);H->UpdateKeywordInspection(false,true);H->UpdateKeywordInspection(false,true);
    Check(!H->IsKeywordInspectionActive()&&!H->IsKeywordInputBlocked()&&H->GetKeywordDepth()==0,TEXT("ALT release clears its source, history and drained input"));
}
void URogueKeywordValidationSubsystem::CheckHeld(ARogueHUD* H,const FString& Label)
{
    const auto& Root=H->FrozenKeywordSource.Bounds;const auto& Child=H->KeywordChildBounds;
    Check(H->IsKeywordSourceCaptured()&&H->GetKeywordCharacter()==TEXT("StyxWolf"),TEXT("Held source retains the inspected Keiana context: ")+Label);
    Check(Root.bIsValid&&Child.bIsValid&&Root.Min.X>=0&&Root.Min.Y>=0&&Root.Max.X<=1440&&Root.Max.Y<=900&&
        Child.Min.X>=0&&Child.Min.Y>=0&&Child.Max.X<=1440&&Child.Max.Y<=900,TEXT("Source and definition stay within viewport: ")+Label);
    Check(Child.Min.X>=Root.Max.X||Child.Max.X<=Root.Min.X,TEXT("Definition sits beside the original source without covering it: ")+Label);
    bool LinksBounded=!H->KeywordHitBounds.IsEmpty();
    for(const auto& Pair:H->KeywordHitBounds)
    {
        const auto& B=Pair.Value;
        LinksBounded&=(RogueGearLayout::Contains(Root,B.Min)&&RogueGearLayout::Contains(Root,B.Max))||
            (RogueGearLayout::Contains(Child,B.Min)&&RogueGearLayout::Contains(Child,B.Max));
    }
    Check(LinksBounded,TEXT("Every measured keyword fragment is clipped to its visible source or child: ")+Label);
    Check(H->GetTextOverflowCount()==0,TEXT("Measured source and child text have no overflow: ")+Label);
}
bool URogueKeywordValidationSubsystem::Shot(ARogueHUD* H,const FString& Name)
{
    if(Shots.Contains(Name))return Elapsed>=ShotHold;
    Check(H->HasImportedFonts()&&H->HasAllUIArt(),TEXT("Imported fonts and interface art loaded: ")+Name);
    Check(H->GetTextOverflowCount()==0,TEXT("Rendered text stays bounded: ")+Name);
    Shots.Add(Name);ShotHold=Elapsed+.55f;
    FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);return false;
}
FString URogueKeywordValidationSubsystem::Fingerprint() const
{
    if(!Profile)return TEXT("Missing profile");
    FString Result=FString::Printf(TEXT("%s|%d|"),*Profile->GetActiveCharacterId().ToString(),Profile->Obols);
    for(const auto& Id:Profile->Equipped)Result+=Id.ToString();
    for(const auto& Item:Profile->Inventory){FString S;FRogueItem::StaticStruct()->ExportText(S,&Item,nullptr,nullptr,PPF_None,nullptr);Result+=S;}
    for(int32 Rank:Profile->TalentRanks)Result+=FString::FromInt(Rank)+TEXT(",");
    FString Pending;const auto& R=Profile->GetPendingReroll();FRoguePendingReroll::StaticStruct()->ExportText(Pending,&R,nullptr,nullptr,PPF_None,nullptr);return Result+Pending;
}
void URogueKeywordValidationSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;if(Folder.IsEmpty())Folder=FPaths::ProjectSavedDir()/TEXT("Validation/KeywordAudit");
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);}
    for(const auto& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No new player file written: ")+Path);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Audit used an explicitly transient progression profile"));
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024&&IFileManager::Get().GetTimeStamp(*(Folder/Name))>=StartedUtc,TEXT("Fresh screenshot exists: ")+Name);
    FIntPoint Size=FIntPoint::ZeroValue;if(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport)Size=GEngine->GameViewport->Viewport->GetSizeXY();
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Rendered keyword hitbox dispatch with native simulated Alt state and cursor placement. Controller tick is disabled; no physical OS Alt-key claim. Explicit in-memory profile, no save migration or gameplay balance claim.\",\"passed\":%d,\"failures\":%d,\"elapsed_seconds\":%.3f,\"interface_scale\":%.2f,\"viewport\":[%d,%d],\"checks\":["),
        *RogueKeywordAudit::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,Elapsed,InterfaceScale,Size.X,Size.Y);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueKeywordAudit::Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueKeywordAudit::Json(Shots[I]);}Report+=TEXT("]}");
    IFileManager::Get().MakeDirectory(*Folder,true);const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE KEYWORD AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueKeywordValidationSubsystem::Tick(float Dt)
{
    if(bFinished)return;if(WallStart==0)WallStart=FPlatformTime::Seconds();Elapsed+=Dt;
    if(Elapsed>65||FPlatformTime::Seconds()-WallStart>85){Check(false,TEXT("Bounded keyword audit timed out"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;if(!G||!G->Hero||!G->Progression||!H)return;
    if(Stage>0&&(GFrameCounter<=StageFrame+3||Elapsed-StageTime<.55f))return;
    switch(Stage)
    {
    case 0:
        if(Elapsed<2.f)break;
        StartedUtc=FDateTime::UtcNow();Folder=FPaths::ProjectSavedDir()/TEXT("Validation/KeywordAudit");
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueKeywordLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);}
        IFileManager::Get().MakeDirectory(*Folder,true);ProtectFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Unattended startup did not open the ordinary player profile"));
        PC->SetActorTickEnabled(false);PC->bShowMouseCursor=true;PC->SetManualAimEnabled(true);G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);
        FParse::Value(FCommandLine::Get(),TEXT("RogueKeywordScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* S=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())S->SetInterfaceScale(InterfaceScale);
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;Profile->Obols=10000;
        Check(Profile->SelectCharacter(TEXT("StyxWolf")),TEXT("Explicit transient fixture selects Keiana"));
        {FRandomStream Random(922618);auto Item=Profile->GenerateNamedItem(Random,20,TEXT("Earthsplitter"));
        // Author a deterministic, compatible ordinary roll so the first
        // visible source always includes a Basic attack damage link.
        if(!Item.Affixes.ContainsByPredicate([](const FRogueAffixRoll& R){return R.Type==ERogueAffix::Strength;}))
        {FRogueAffixRoll R;R.Type=ERogueAffix::Strength;R.Value=35.f;if(Item.Affixes.IsEmpty())Item.Affixes.Add(R);else Item.Affixes[0]=R;}
        Sword=Item.Id;Profile->Inventory.Add(Item);Item=Profile->GenerateNamedItem(Random,20,TEXT("PackwardensBond"));Bond=Item.Id;Profile->Inventory.Add(Item);}
        G->Hero->RefreshStats();G->OpenSanctuaryMenu(1);H->InventoryFilter=H->InventoryRarity=H->InventorySort=H->ItemPage=0;H->InvalidateInventoryView();
        Point(H,FVector2D(25,25));BeforeState=Fingerprint();Advance();break;
    case 1:
        Check(FMath::IsNearlyEqual(H->ReadingScale,InterfaceScale),TEXT("Actual HUD uses the requested reading scale"));
        if(!Shot(H,TEXT("01-Collection.png")))break;
        H->UpdateKeywordInspection(true,true);
        Check(H->IsKeywordInspectionActive()&&!H->IsKeywordSourceCaptured(),TEXT("ALT pressed outside all sources waits for a genuine hover"));
        Hover(H,Sword);Advance();break;
    case 2:
        H->UpdateKeywordInspection(true,true);Check(H->IsKeywordSourceCaptured()&&H->FrozenKeywordGearRegion.ItemId==Sword,TEXT("First rendered item hover captures the Earthsplitter tooltip"));
        HeldBounds=H->FrozenKeywordSource.Bounds;Advance();break;
    case 3:
        CheckHeld(H,TEXT("Earthsplitter root"));if(!Shot(H,TEXT("02-HeldEarthsplitter.png")))break;
        Point(H,FVector2D(25,25));H->UpdateKeywordInspection(true,true);Advance();break;
    case 4:
        Check(H->FrozenKeywordSource.Bounds==HeldBounds&&H->GearTooltipBounds==HeldBounds&&H->TooltipItemId==Sword,TEXT("Moving away preserves the actual rendered item tooltip and anchor"));
        ClickTerm(H,TEXT("BasicDamage"));Advance();break;
    case 5:
        CheckHeld(H,TEXT("Basic attack damage child"));if(!Shot(H,TEXT("03-GearBasicDamage.png")))break;
        ClickTerm(H,TEXT("SummonDamage"));Advance();break;
    case 6:
        Check(H->GetKeywordDepth()==2,TEXT("A related rendered term opens nested navigation"));CheckHeld(H,TEXT("Nested summon damage"));
        if(!Shot(H,TEXT("04-NestedSummonDamage.png")))break;
        H->NotifyHitBoxClick(TEXT("BeginReroll"));H->NotifyHitBoxClick(TEXT("GearNextHero"));H->NotifyHitBoxClick(TEXT("LearnTalent"));
        RogueKeywordAudit::Input(PC,EKeys::RightMouseButton,IE_Pressed);H->HandleGearInput(.016f);RogueKeywordAudit::Input(PC,EKeys::RightMouseButton,IE_Released);
        Check(Fingerprint()==BeforeState&&H->GetKeywordCharacter()==TEXT("StyxWolf"),TEXT("Inspection consumes underlying equip, forge, talent and character actions"));
        Check(H->GetHitBoxWithName(TEXT("KeywordBack"))!=nullptr,TEXT("Rendered child exposes its Back control"));H->NotifyHitBoxClick(TEXT("KeywordBack"));Advance();break;
    case 7:
        Check(H->GetKeywordDepth()==1&&H->GetInspectedKeyword()==TEXT("BasicDamage"),TEXT("Back returns to the exact parent definition"));
        if(!Shot(H,TEXT("05-BackToParent.png")))break;Release(H);Point(H,FVector2D(25,25));Advance();break;
    case 8: Hover(H,Bond);Advance();break;
    case 9: H->UpdateKeywordInspection(true,true);Advance();break;
    case 10:
        Check(H->FrozenKeywordGearRegion.ItemId==Bond,TEXT("A fresh Alt hold captures Packwarden's Bond independently"));
        if(!Shot(H,TEXT("06-HeldBond.png")))break;ClickTerm(H,TEXT("WolfLimit"));Advance();break;
    case 11:
        CheckHeld(H,TEXT("Wolf-specific definition"));if(!Shot(H,TEXT("07-WolfLimit.png")))break;
        Release(H);Point(H,FVector2D(25,25));G->OpenSanctuaryMenu(5);H->EquipmentView();H->AnvilItemId=Sword;H->CraftAffix=0;Advance();break;
    case 12:
        Check(H->EquipmentView()->GetRerollLockReason(H->EquipmentView()->FindItemIndex(Sword),0).IsEmpty(),TEXT("Forge fixture could normally purchase a reroll"));
        Point(H,FVector2D(1215,510));H->UpdateKeywordInspection(true,true);Advance();break;
    case 13:
        Check(H->FrozenKeywordSource.Id==TEXT("Forge"),TEXT("Forge description is a genuine held source"));
        H->NotifyHitBoxClick(TEXT("BeginReroll"));H->HandleGearClick(TEXT("BeginReroll"));
        Check(Fingerprint()==BeforeState&&!Profile->HasAnyPendingReroll(),TEXT("A valid affordable forge action cannot charge through inspection"));
        if(!Shot(H,TEXT("08-ForgeInspection.png")))break;Release(H);Point(H,FVector2D(25,25));G->OpenSanctuaryMenu(2);
        H->NotifyHitBoxClick(FName(*FString::Printf(TEXT("Talent%d"),URogueProgression::FindTalentIndex(TEXT("StyxWolf.ExilesDiscipline")))));H->NotifyHitBoxClick(TEXT("TreeFocus"));Advance();break;
    case 14: Point(H,FVector2D(1130,420));H->UpdateKeywordInspection(true,true);Advance();break;
    case 15:
        Check(Profile->CanBuyTalent(H->SelectedTalent),TEXT("Selected talent is affordable before the blocked click"));
        H->NotifyHitBoxClick(TEXT("LearnTalent"));Check(Fingerprint()==BeforeState,TEXT("Held talent inspection blocks an otherwise legal purchase"));
        ClickTerm(H,TEXT("BasicDamage"));Advance();break;
    case 16:
        CheckHeld(H,TEXT("Selected talent"));if(!Shot(H,TEXT("09-TalentDefinition.png")))break;Release(H);Point(H,FVector2D(25,25));
        G->bInSanctuary=false;G->bSanctuaryMenuOpen=false;G->bRunOverviewOpen=false;G->Phase=ERoguePhase::ChoosingBoon;
        G->BoonChoices={URogueDivinity::FindPower(TEXT("OssuaryArchers")),URogueDivinity::FindPower(TEXT("AlphaPack")),URogueDivinity::FindPower(TEXT("TitansReach"))};
        G->BoonChoiceRarities={ERogueRarity::Rare,ERogueRarity::Unique,ERogueRarity::Rare};Advance();break;
    case 17:
        Check(!G->BoonChoices.Contains(INDEX_NONE),TEXT("Audit uses three real current divine gift IDs"));
        Point(H,FVector2D(275,480));H->UpdateKeywordInspection(true,true);Advance();break;
    case 18:
        Check(H->FrozenKeywordSource.Id==TEXT("Gift0"),TEXT("The long Hades blessing is captured in its original card"));
        ClickTerm(H,TEXT("Summon"));Advance();break;
    case 19:
        CheckHeld(H,TEXT("Long Hades blessing"));Check(!H->ChooseGift(0)&&G->Phase==ERoguePhase::ChoosingBoon,TEXT("Keyword clicks cannot accept the underlying blessing"));
        if(!Shot(H,TEXT("10-BlessingDefinition.png")))break;Release(H);Point(H,FVector2D(25,25));
        {const int32 Power=URogueDivinity::FindPower(TEXT("OssuaryArchers"));if(G->BoonRanks.IsValidIndex(Power))G->BoonRanks[Power]=2;}
        G->ToggleRunOverview();H->NotifyHitBoxClick(TEXT("OverviewTab0"));H->NotifyHitBoxClick(TEXT("OverviewSchool6"));Advance();break;
    case 20: Point(H,FVector2D(1200,310));H->UpdateKeywordInspection(true,true);Advance();break;
    case 21: ClickTerm(H,TEXT("AttackInterval"));Advance();break;
    case 22:
        CheckHeld(H,TEXT("Tab build stats"));if(!Shot(H,TEXT("11-TabStatsDefinition.png")))break;
        Release(H);G->ToggleRunOverview();Check(G->Phase==ERoguePhase::ChoosingBoon,TEXT("Closing Tab restores the original blessing phase"));
        Check(Fingerprint()==BeforeState&&PC->IsManualAimEnabled(),TEXT("All inspection leaves inventory, currency, talents and B manual aim unchanged"));
        Point(H,FVector2D(275,480));H->UpdateKeywordInspection(true,true);Advance();break;
    case 23:
        H->UpdateKeywordInspection(true,true);Check(H->IsKeywordSourceCaptured(),TEXT("Focus-loss probe starts from an actually captured blessing"));
        H->UpdateKeywordInspection(true,false);Check(!H->IsKeywordInspectionActive(),TEXT("Focus loss clears the captured source"));
        H->UpdateKeywordInspection(true,true);Check(!H->IsKeywordInspectionActive(),TEXT("Focus return does not reopen a still-held Alt key"));
        Release(H);Advance();break;
    case 24: Finish();break;
    }
}
