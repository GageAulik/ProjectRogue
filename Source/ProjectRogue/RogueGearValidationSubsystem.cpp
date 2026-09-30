#include "RogueGearValidationSubsystem.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueWorldInteraction.h"
#include "RogueEquipmentArtRegions.h"
#include "RogueItemArt.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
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
#include "CoreGlobals.h"
#include "UnrealClient.h"

namespace RogueGearAudit
{
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta")};
    const FName Loadout[]={TEXT("AshSpear"),TEXT("BronzeCuirass"),TEXT("BronzeGreaves"),TEXT("GorgonCharm"),
        TEXT("BronzeWarBelt"),TEXT("BronzeGauntlets"),TEXT("SignetOfValor"),TEXT("MoonstoneRing"),TEXT("CorinthianHelm")};
    FString Json(FString Value)
    {
        Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));
        return TEXT("\"")+Value+TEXT("\"");
    }
    FString Stats(const FRogueStats& Value)
    { FString Out;FRogueStats::StaticStruct()->ExportText(Out,&Value,nullptr,nullptr,PPF_None,nullptr);return Out; }
    void Input(APlayerController* PC,FKey Key,EInputEvent Event)
    {
        if(!PC||!PC->PlayerInput) return;
        PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Event==IE_Released?0.f:1.f));
        const TArray<UInputComponent*> Empty;PC->PlayerInput->ProcessInputStack(Empty,.016f,false);
    }
}

bool URogueGearValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const TCHAR* Cmd=FCommandLine::Get();
    return Super::ShouldCreateSubsystem(Outer)&&FParse::Param(Cmd,TEXT("RogueGearAudit"))&&FParse::Param(Cmd,TEXT("unattended"))
        &&!FParse::Param(Cmd,TEXT("RogueTalentAudit"))&&!FParse::Param(Cmd,TEXT("RogueRefinement"))
        &&!FParse::Param(Cmd,TEXT("RogueUIPolish"))&&!FParse::Param(Cmd,TEXT("RogueAscension"))
        &&!FParse::Param(Cmd,TEXT("RogueSmoke"))&&!FParse::Param(Cmd,TEXT("RogueBalance"));
}
bool URogueGearValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
void URogueGearValidationSubsystem::Check(bool Passed,const FString& Name)
{
    if(const int32* Existing=CheckIndices.Find(Name))
    {
        // Screenshot requests wait across several frames. Repeated observations
        // are one assertion, with any failure sticky rather than overwritten.
        if(!Passed&&Checks[*Existing].StartsWith(TEXT("PASS ")))
        {
            Checks[*Existing]=TEXT("FAIL ")+Name;++Failures;
            UE_LOG(LogTemp,Display,TEXT("ROGUE GEAR AUDIT FAIL: %s"),*Name);
        }
        return;
    }
    CheckIndices.Add(Name,Checks.Num());Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!Passed) ++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE GEAR AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueGearValidationSubsystem::Advance() { ++Stage;PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=false; }
bool URogueGearValidationSubsystem::Settled() const { return GFrameCounter>PreparedFrame+2&&Elapsed-StageTime>.25f; }
bool URogueGearValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name)) return Elapsed>=ShotHoldUntil;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) if(auto* H=Cast<ARogueHUD>(PC->GetHUD()))
        Check(H->GetTextOverflowCount()==0,TEXT("Rendered text stays bounded: ")+Name);
    Shots.Add(Name);ShotHoldUntil=Elapsed+.4f;
    if(GEngine&&GEngine->GameViewport) FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
    return false;
}
void URogueGearValidationSubsystem::ProtectPlayerFiles()
{
    TArray<FString> Roots={FPaths::ProjectSavedDir()};
    FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());FPaths::NormalizeDirectoryName(Directory);
    for(int32 Depth=0;Depth<7;++Depth)
    {
        if(IFileManager::Get().FileExists(*(Directory/TEXT("ProjectRogue.uproject"))))
        {Roots.AddUnique(Directory/TEXT("Saved"));Roots.AddUnique(Directory/TEXT("Packaged/Windows/ProjectRogue/Saved"));break;}
        const FString Parent=FPaths::GetPath(Directory);if(Parent==Directory||Parent.IsEmpty()) break;Directory=Parent;
    }
    for(const FString& Root:Roots)
    for(const TCHAR* Relative:{TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),
        TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
    {
        const FString Path=FPaths::ConvertRelativePathToFull(Root/Relative);
        if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path)) continue;
        if(!IFileManager::Get().FileExists(*Path)) {AbsentFiles.Add(Path);continue;}
        TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
        Check(Read,TEXT("Read-only player-file snapshot: ")+Path);if(Read) ProtectedFiles.Add(Path,MoveTemp(Bytes));
    }
}
FString URogueGearValidationSubsystem::Fingerprint() const
{
    if(!Profile) return TEXT("No profile");
    FString Value=FString::Printf(TEXT("%d|%s|"),Profile->Obols,*Profile->GetActiveCharacterId().ToString());
    for(FName CharacterId:RogueGearAudit::Characters)
    {
        URogueProgression* View=Profile->CreateCharacterView(CharacterId);if(!View) return TEXT("Invalid view");
        Value+=CharacterId.ToString();
        for(const FGuid& Id:View->Equipped) Value+=Id.ToString()+TEXT("|");
        for(const FRogueItem& I:View->Inventory)
        {FString Export;FRogueItem::StaticStruct()->ExportText(Export,&I,nullptr,nullptr,PPF_None,nullptr);Value+=Export;}
        for(int32 Rank:View->TalentRanks) Value+=FString::FromInt(Rank)+TEXT(",");
        FString Pending;const auto& P=View->GetPendingReroll();FRoguePendingReroll::StaticStruct()->ExportText(Pending,&P,nullptr,nullptr,PPF_None,nullptr);Value+=Pending;
    }
    return Value;
}
void URogueGearValidationSubsystem::SeedProfile(ARogueGameMode* G,ARogueHUD* H)
{
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;Profile->Obols=100000;
    FRandomStream Random(91423);
    for(FName CharacterId:RogueGearAudit::Characters)
    {
        Check(Profile->SelectCharacter(CharacterId),TEXT("Seed an isolated character loadout and shared collection: ")+CharacterId.ToString());
        TSet<FName> MissingBases;
        for(FName Base:RogueGearAudit::Loadout) MissingBases.Add(Base);
        for(FName Base:{FName(TEXT("HuntersBelt")),FName(TEXT("SerpentCoilRing")),FName(TEXT("LaurelLoop")),FName(TEXT("OracleSash"))}) MissingBases.Add(Base);
        TSet<FName> Bases;
        for(const auto& I:Profile->Inventory) if(I.NamedId.IsNone()) {Bases.Add(I.BaseId);MissingBases.Remove(I.BaseId);}
        // Keep a dense gallery, but a count cannot prove required fixture IDs
        // exist when new ordinary bases are added to the runtime catalog.
        constexpr int32 MinimumOrdinaryVariety=27;
        for(int32 Attempt=0;Attempt<20000&&(Bases.Num()<MinimumOrdinaryVariety||!MissingBases.IsEmpty());++Attempt)
        {
            FRogueItem I=Profile->GenerateItem(Random,20,ERogueRarity::Rare);
            if(I.NamedId.IsNone()&&!Bases.Contains(I.BaseId)) {Bases.Add(I.BaseId);MissingBases.Remove(I.BaseId);Profile->Inventory.Add(I);}
        }
        Check(Bases.Num()>=MinimumOrdinaryVariety&&MissingBases.IsEmpty(),TEXT("Ordinary gallery includes every requested base and sufficient item variety: ")+CharacterId.ToString());
        for(const auto& Named:Profile->GetNamedEquipment()) Profile->Inventory.Add(Profile->GenerateNamedItem(Random,20,Named.Id));
        // Add enough older filler to exercise pagination for the shared gallery.
        for(int32 Extra=0;Extra<25;++Extra) Profile->Inventory.Insert(Profile->GenerateItem(Random,20,ERogueRarity::Rare),0);
        Check(Profile->Inventory.Num()>RogueGearLayout::PerPage,TEXT("Fixture exercises collection pagination: ")+CharacterId.ToString());
    }
    Check(Profile->SelectCharacter(RogueGearAudit::Characters[0]),TEXT("Return the active gameplay identity to the Hoplite"));
    // Shared ownership accumulates every character's gallery. Place the exact
    // interaction probes together at its newest end, rather than assuming each
    // character still has a separate first page. Reorder existing fixture
    // records only: preserve their GUIDs, affixes and equipped references.
    TArray<FName> ProbeNames;
    for(FName Name:RogueGearAudit::Loadout) ProbeNames.Add(Name);
    for(FName Name:{FName(TEXT("HuntersBelt")),FName(TEXT("SerpentCoilRing")),FName(TEXT("LaurelLoop")),
        FName(TEXT("OracleSash")),FName(TEXT("StyxThorn")),FName(TEXT("HecatesJudgment"))}) ProbeNames.Add(Name);
    TArray<FGuid> ProbeIds;
    for(FName Name:ProbeNames)
    {
        int32 Found=INDEX_NONE;
        for(int32 Index=Profile->Inventory.Num()-1;Index>=0;--Index)
        {
            const FRogueItem& I=Profile->Inventory[Index];
            if(I.NamedId==Name||(I.NamedId.IsNone()&&I.BaseId==Name)) {Found=Index;break;}
        }
        Check(Found!=INDEX_NONE,TEXT("Shared gallery contains the pointer probe: ")+Name.ToString());
        if(Found==INDEX_NONE) continue;
        FRogueItem Probe=Profile->Inventory[Found];ProbeIds.Add(Probe.Id);
        Profile->Inventory.RemoveAt(Found);Profile->Inventory.Add(MoveTemp(Probe));
    }
    G->Hero->RefreshStats();G->OpenSanctuaryMenu(1);H->EquipmentView();
    H->InventoryFilter=H->InventoryRarity=H->InventorySort=H->ItemPage=0;H->bFavoritesOnly=false;H->InvalidateInventoryView();
    const auto& Visible=H->VisibleInventory(H->EquipmentView());
    bool ProbesOnFirstPage=ProbeIds.Num()==ProbeNames.Num();
    for(const FGuid& Id:ProbeIds)
    {
        const int32 Position=Visible.Find(H->EquipmentView()->FindItemIndex(Id));
        ProbesOnFirstPage&=Position>=0&&Position<RogueGearLayout::PerPage;
    }
    Check(ProbesOnFirstPage,TEXT("Every deliberate pointer probe is on the first shared collection page"));
    ActiveStats=RogueGearAudit::Stats(G->Hero->Stats);PointAt(H,FVector2D(800,80));
}
FGuid URogueGearValidationSubsystem::Item(ARogueHUD* H,FName BaseOrNamed) const
{
    if(auto* View=H->EquipmentView())
        // Older pagination filler can share a base. Prefer the deliberately
        // authored newest fixture, which remains on the first collection page.
        for(int32 Index=View->Inventory.Num()-1;Index>=0;--Index)
        {
            const FRogueItem& I=View->Inventory[Index];
            if(I.NamedId==BaseOrNamed||(I.NamedId.IsNone()&&I.BaseId==BaseOrNamed)) return I.Id;
        }
    return FGuid();
}
bool URogueGearValidationSubsystem::PointAt(ARogueHUD* H,FVector2D Logical)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC) return false;
    const FVector2D Pixel=H->UIOrigin+Logical*H->UIScale;
    PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));H->Pointer=Logical;
    float X=0,Y=0;return PC->GetMousePosition(X,Y)&&FVector2D::Distance(FVector2D(X,Y),Pixel)<2.f;
}
bool URogueGearValidationSubsystem::Click(ARogueHUD* H,FName Name)
{
    const FHUDHitBox* Box=H->GetHitBoxWithName(Name);
    if(!Box) {Check(false,TEXT("Rendered native control exists: ")+Name.ToString());return false;}
    FBox2D Bounds(ForceInit);
    // UE's FHUDHitBox only exposes Contains(). Discover this live rectangle,
    // rather than duplicating a menu layout that can change with typography.
    for(float Y=100;Y<865;Y+=6) for(float X=64;X<1378;X+=6)
        if(Box->Contains(H->UIOrigin+FVector2D(X,Y)*H->UIScale)) Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid) {Check(false,TEXT("Native control has an on-screen interior: ")+Name.ToString());return false;}
    FVector2D Center=Bounds.GetCenter();
    float Best=MAX_flt;bool Found=false;
    for(float Y=Bounds.Min.Y;Y<=Bounds.Max.Y;Y+=6) for(float X=Bounds.Min.X;X<=Bounds.Max.X;X+=6)
    {
        const FVector2D P(X,Y);const auto* Hit=H->GetHitBoxAtCoordinates(H->UIOrigin+P*H->UIScale,true);
        const float Distance=FVector2D::DistSquared(P,Bounds.GetCenter());
        if(Hit&&Hit->GetName()==Name&&Distance<Best) {Center=P;Best=Distance;Found=true;}
    }
    const FVector2D Pixel=H->UIOrigin+Center*H->UIScale;
    const FHUDHitBox* Hit=H->GetHitBoxAtCoordinates(Pixel,true);
    const bool Correct=Found&&Hit&&Hit->GetName()==Name&&PointAt(H,Center);
    const bool Dispatched=H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    Check(Correct&&Dispatched,TEXT("Native screen-coordinate click: ")+Name.ToString());return Correct&&Dispatched;
}
bool URogueGearValidationSubsystem::ClickItem(ARogueHUD* H,FGuid Id,int32 Slot)
{
    if(!Id.IsValid()) {Check(false,TEXT("Requested source item has a valid GUID"));return false;}
    const FRogueGearRegion* R=H->GearRegions.FindByPredicate([&](const FRogueGearRegion& V){return V.ItemId==Id&&V.Slot==Slot;});
    if(!R) {Check(false,TEXT("Rendered source item region exists"));return false;}
    const FName Name=R->HitId;const FVector2D Center=R->Bounds.GetCenter();
    const FVector2D Pixel=H->UIOrigin+Center*H->UIScale;const FHUDHitBox* Hit=H->GetHitBoxAtCoordinates(Pixel,true);
    const bool Correct=PointAt(H,Center)&&Hit&&Hit->GetName()==Name;
    const bool Dispatched=H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    Check(Correct&&Dispatched&&H->SelectedItemId==Id,TEXT("Native item-center click selects its stable GUID: ")+Name.ToString());
    return Correct&&Dispatched&&H->SelectedItemId==Id;
}
bool URogueGearValidationSubsystem::Drag(ARogueHUD* H,FGuid Id,int32 FromSlot,FVector2D Destination)
{
    if(!ClickItem(H,Id,FromSlot)) return false;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    const bool Captured=H->bGearDragPending&&H->GearDragItem==Id&&H->GearDragSlot==FromSlot&&H->GearDragCharacter==H->InspectedCharacterId;
    RogueGearAudit::Input(PC,EKeys::LeftMouseButton,IE_Pressed);
    const bool Moved=PointAt(H,Destination);H->HandleGearInput(.016f);
    const bool Crossed=H->bGearDragging&&!H->bGearDragPending;
    RogueGearAudit::Input(PC,EKeys::LeftMouseButton,IE_Released);H->HandleGearInput(.016f);
    H->UpdateAndDispatchHitBoxClickEvents(H->UIOrigin+Destination*H->UIScale,IE_Released);
    const bool Ended=!H->bGearDragging&&!H->bGearDragPending;
    Check(Captured&&Moved&&Crossed&&Ended,TEXT("Real drag source, movement threshold and release routing"));
    return Captured&&Moved&&Crossed&&Ended;
}
bool URogueGearValidationSubsystem::Press(ARogueHUD* H,FKey Key)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC||!PC->PlayerInput) return false;
    RogueGearAudit::Input(PC,Key,IE_Pressed);const bool Pressed=PC->WasInputKeyJustPressed(Key);H->HandleGearInput(.016f);
    RogueGearAudit::Input(PC,Key,IE_Released);H->HandleGearInput(.016f);
    Check(Pressed,TEXT("Processed native key reaches equipment input: ")+Key.ToString());return Pressed;
}
bool URogueGearValidationSubsystem::HoverItem(ARogueHUD* H,FGuid Id,int32 Slot)
{
    const FRogueGearRegion* R=H->GearRegions.FindByPredicate([&](const FRogueGearRegion& V){return V.ItemId==Id&&V.Slot==Slot;});
    if(!R) {Check(false,TEXT("Visible hover item exists"));return false;}
    const bool Pointed=PointAt(H,R->Bounds.GetCenter());H->HandleGearInput(.016f);return Pointed;
}
void URogueGearValidationSubsystem::CheckTooltip(ARogueHUD* H,const FString& Name)
{
    const FBox2D& B=H->GearTooltipBounds;
    const bool Bounded=B.bIsValid&&B.Min.X>=0&&B.Min.Y>=0&&B.Max.X<=1440&&B.Max.Y<=900;
    // Text overflow is checked separately for the entire rendered screenshot;
    // an unrelated small inventory badge must not be misreported as clipping.
    Check(H->TooltipItemId.IsValid()&&Bounded,TEXT("Hovered equipment tooltip stays inside the native viewport: ")+Name);
}

void URogueGearValidationSubsystem::Finish()
{
    if(bFinished) return;bFinished=true;
    if(OutputFolder.IsEmpty()) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/GearAudit");
    for(const auto& Pair:ProtectedFiles)
    {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);}
    for(const FString& Path:AbsentFiles) Check(!IFileManager::Get().FileExists(*Path),TEXT("No new player file written: ")+Path);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("All inventory and forge transactions remained explicitly transient"));
    for(const FString& Name:Shots)
        Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>1024&&IFileManager::Get().GetTimeStamp(*(OutputFolder/Name))>=StartedUtc,TEXT("Fresh screenshot exists: ")+Name);
    FIntPoint View=FIntPoint::ZeroValue,Render=FIntPoint::ZeroValue;
    if(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport)
    {View=GEngine->GameViewport->Viewport->GetSizeXY();Render=GEngine->GameViewport->Viewport->GetRenderTargetTextureSizeXY();}
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Native rendered hitbox-center dispatch and processed simulated key events. Drag probes traverse real item press, pointer movement threshold and release handling. Explicitly transient generated profiles; no claim of physical OS mouse gesture or save-migration coverage.\",\"passed\":%d,\"failures\":%d,\"elapsed_seconds\":%.3f,\"interface_scale\":%.2f,\"viewport\":[%d,%d],\"render_target\":[%d,%d],\"checks\":["),
        *RogueGearAudit::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,Elapsed,InterfaceScale,View.X,View.Y,Render.X,Render.Y);
    for(int32 I=0;I<Checks.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueGearAudit::Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 I=0;I<Shots.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueGearAudit::Json(Shots[I]);}Report+=TEXT("]}");
    IFileManager::Get().MakeDirectory(*OutputFolder,true);
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE GEAR AUDIT COMPLETE checks=%d failures=%d report_saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueGearValidationSubsystem::Tick(float Dt)
{
    if(bFinished) return;if(WallStart==0) WallStart=FPlatformTime::Seconds();Elapsed+=Dt;
    if(Elapsed>100||FPlatformTime::Seconds()-WallStart>120) {Check(false,TEXT("Bounded equipment audit timed out"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;if(!G||!G->Hero||!G->Progression||!H) return;
    if(Stage>1&&!Settled()) return;
    // A normal user moves away to dismiss a previous tooltip before clicking a
    // covered control. Give that pointer change its own real rendered frame.
    const bool KeepHover=Stage==9||Stage==11||Stage==34||Stage==37||Stage==41||Stage==43;
    if(Stage>1&&!bStageInputReady&&!KeepHover)
    {PointAt(H,FVector2D(800,80));H->HandleGearInput(.016f);PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=true;return;}
    switch(Stage)
    {
    case 0:
        if(Elapsed<2.f) break;
        StartedUtc=FDateTime::UtcNow();OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/GearAudit");
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueGearLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        IFileManager::Get().MakeDirectory(*OutputFolder,true);ProtectPlayerFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Unattended startup bypassed ordinary player profiles"));
        PC->SetActorTickEnabled(false);G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->bShowMouseCursor=true;
        FParse::Value(FCommandLine::Get(),TEXT("RogueGearScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()) Settings->SetInterfaceScale(InterfaceScale);
        Advance();break;
    case 1: SeedProfile(G,H);Advance();break;
    case 2:
    {
        Check(H->IsGearOpen()&&H->GearView&&!H->GearView->IsPersistentProfile(),TEXT("Equipment screen uses a detached nonpersistent character view"));
        if(!H->GearView) {Finish();break;}
        Check(H->HasAllUIArt()&&H->HasImportedFonts()&&FMath::IsNearlyEqual(H->ReadingScale,InterfaceScale),TEXT("Actual rendered gear UI loads imported art/fonts at requested scale"));
        bool Mapped=true;for(const auto& I:Profile->Inventory) {FVector2D UV,Span;Mapped&=RogueItemArt::GetUV(URogueProgression::GetItemIconName(I),UV,Span)&&UV.X>=0&&UV.Y>=0&&UV.X+Span.X<=1.001f&&UV.Y+Span.Y<=1.001f;}
        Check(Mapped,TEXT("All seeded ordinary and named item illustrations have bounded imported UVs"));
        Check(H->GearRegions.FilterByPredicate([](const FRogueGearRegion& R){return R.Slot>=0;}).Num()==URogueProgression::GetEquipmentSlotCount(),TEXT("All nine equipment slots, including Head, have actual pointer regions"));
        if(!Shot(TEXT("01-EquipmentCollection.png"))) break;SlotCursor=0;Advance();break;
    }
    case 3:
    {
        const FGuid Id=Item(H,RogueGearAudit::Loadout[SlotCursor]);
        const bool Dragged=Drag(H,Id,INDEX_NONE,RogueGearLayout::Slot(SlotCursor).GetCenter());
        Check(Id.IsValid()&&Dragged&&Profile->Equipped.IsValidIndex(SlotCursor)&&Profile->Equipped[SlotCursor]==Id,
            TEXT("Drop equips the requested slot: ")+URogueProgression::EquipmentSlotName(SlotCursor));
        ++SlotCursor;PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=false;if(SlotCursor==UE_ARRAY_COUNT(RogueGearAudit::Loadout)) Advance();break;
    }
    case 4:
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("02-NineSlotsEquipped.png"))) break;
        BeforeState=Fingerprint();FocusItem=Item(H,TEXT("HuntersBelt"));Drag(H,FocusItem,INDEX_NONE,RogueGearLayout::Slot(2).GetCenter());
        Check(Fingerprint()==BeforeState,TEXT("Wrong-category drop leaves every inventory and slot unchanged"));Advance();break;
    case 5:
        FocusItem=Item(H,TEXT("BronzeGauntlets"));Drag(H,FocusItem,5,RogueGearLayout::Collection().GetCenter());
        Check(!Profile->GetEquippedItemAtSlot(5)&&Profile->FindItemIndex(FocusItem)!=INDEX_NONE,TEXT("Dragging worn gloves to the collection unequips without deleting them"));
        BeforeState=Fingerprint();Drag(H,Item(H,TEXT("AshSpear")),0,RogueGearLayout::Collection().GetCenter());
        Check(Fingerprint()==BeforeState,TEXT("The primary weapon cannot be removed through drag routing"));Advance();break;
    case 6:
        BeforeState=Fingerprint();ClickItem(H,FocusItem);H->HandleGearInput(.016f);
        Check(Fingerprint()==BeforeState&&!H->bGearDragging&&!H->bGearDragPending,TEXT("An ordinary click and release selects without equipping"));
        HoverItem(H,FocusItem);Press(H,EKeys::RightMouseButton);
        Check(Profile->GetEquippedItemAtSlot(5)&&Profile->Equipped[5]==FocusItem,TEXT("Right-click equips a hovered compatible collection item"));Advance();break;
    case 7:
        SecondRing=Item(H,TEXT("MoonstoneRing"));ThirdRing=Item(H,TEXT("SerpentCoilRing"));
        ClickItem(H,SecondRing,7);H->CancelGearDrag();
        Check(H->RingReplacementSlot==7,TEXT("Clicking Ring II establishes an explicit replacement target"));
        {auto* V=H->EquipmentView();BeforeState=RogueGearAudit::Stats(V->CalculateStatsWithItem(V->FindItemIndex(ThirdRing),{},7));}
        HoverItem(H,ThirdRing);Press(H,EKeys::RightMouseButton);
        Check(ThirdRing.IsValid()&&Item(H,TEXT("SignetOfValor")).IsValid()&&Profile->Equipped[7]==ThirdRing&&Profile->Equipped[6]==Item(H,TEXT("SignetOfValor")),TEXT("Right-click replacement changes Ring II and preserves Ring I"));
        Check(RogueGearAudit::Stats(Profile->CalculateStats({}))==BeforeState,TEXT("Ring II comparison matches the resulting authoritative stats"));Advance();break;
    case 8:
        HoverItem(H,SecondRing);Advance();break;
    case 9:
        if(TooltipPass==0)
        {
            CheckTooltip(H,TEXT("ring replacement"));
            if(!Shot(TEXT("03-RingComparison.png"))) break;
            BeforeState=Fingerprint();const FGuid Tooltip=H->TooltipItemId;
            PointAt(H,H->GearTooltipBounds.GetCenter());Press(H,EKeys::RightMouseButton);Press(H,EKeys::L);Press(H,EKeys::F);
            Check(Fingerprint()==BeforeState&&H->TooltipItemId==Tooltip,TEXT("Tooltip body shields underlying items from right-click, lock and favorite actions"));
            if(H->TooltipMaxScroll>0)
            {
                const int32 Page=H->ItemPage;const float Before=H->TooltipScroll;Press(H,EKeys::MouseScrollDown);
                Check(H->TooltipScroll>Before&&H->ItemPage==Page,TEXT("Mouse wheel over an overflowing tooltip scrolls its content instead of collection pages"));
                for(int32 I=0;I<40;++I) {RogueGearAudit::Input(PC,EKeys::MouseScrollDown,IE_Pressed);H->HandleGearInput(.016f);RogueGearAudit::Input(PC,EKeys::MouseScrollDown,IE_Released);H->HandleGearInput(.016f);}
            }
            PreparedFrame=GFrameCounter;StageTime=Elapsed;TooltipPass=1;break;
        }
        if(TooltipPass==1)
        {
            CheckTooltip(H,TEXT("ring comparison body"));
            Check(FMath::IsNearlyEqual(H->TooltipScroll,H->TooltipMaxScroll),TEXT("Comparison has no inaccessible content below its viewport"));
            if(!Shot(TEXT("03b-RingComparisonBottom.png"))) break;
            PointAt(H,FVector2D(800,80));H->HandleGearInput(.016f);PreparedFrame=GFrameCounter;StageTime=Elapsed;TooltipPass=2;break;
        }
        {const bool Dragged=Drag(H,ThirdRing,7,RogueGearLayout::Slot(6).GetCenter());
        Check(ThirdRing.IsValid()&&Item(H,TEXT("SignetOfValor")).IsValid()&&Dragged&&Profile->Equipped[6]==ThirdRing&&Profile->Equipped[7]==Item(H,TEXT("SignetOfValor")),TEXT("Moving a worn ring to the other occupied hand swaps both stable GUIDs"));}
        FocusItem=Item(H,TEXT("LaurelLoop"));HoverItem(H,FocusItem);Press(H,EKeys::L);Advance();break;
    case 10:
        {auto* V=H->EquipmentView();const int32 I=V->FindItemIndex(FocusItem);
        Check(V->Inventory.IsValidIndex(I)&&V->Inventory[I].bLocked&&!V->CanSalvageItem(I),TEXT("L locks the hovered item and blocks salvage"));}
        ClickItem(H,FocusItem);H->CancelGearDrag();BeforeState=Fingerprint();H->HandleGearClick(TEXT("Salvage"));
        H->HandleSalvageClick(TEXT("SalvageHammer"));H->HammerSalvageItem(FocusItem);
        Check(H->IsSalvageOpen()&&Fingerprint()==BeforeState,TEXT("The salvage shortcut opens its tab and a hammer request cannot destroy a locked item"));
        G->OpenSanctuaryMenu(1);TooltipPass=0;Advance();break;
    case 11:
        if(TooltipPass==0)
        {HoverItem(H,FocusItem);TooltipPass=1;PreparedFrame=GFrameCounter;StageTime=Elapsed;break;}
        CheckTooltip(H,TEXT("locked item"));if(!Shot(TEXT("04-LockedTooltip.png"))) break;
        Press(H,EKeys::L);Press(H,EKeys::F);Advance();break;
    case 12:
        {auto* V=H->EquipmentView();const int32 I=V->FindItemIndex(FocusItem);
        Check(V->Inventory.IsValidIndex(I)&&V->Inventory[I].bFavorite&&!V->Inventory[I].bLocked&&!V->CanSalvageItem(I),TEXT("F favorites the hovered item and retains salvage protection"));}
        Click(H,TEXT("FavoritesOnly"));Advance();break;
    case 13:
        Check(H->bFavoritesOnly&&H->VisibleInventory(H->EquipmentView()).Num()==1,TEXT("Favorites filter retains only the protected item"));
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("05-FavoriteCollection.png"))) break;
        Click(H,TEXT("FavoritesOnly"));Advance();break;
    case 14:
        if(SalvageStep==0)
        {
            HoverItem(H,FocusItem);Press(H,EKeys::F);ClickItem(H,FocusItem);H->CancelGearDrag();
            BeforeObols=Profile->Obols;BeforeCount=H->EquipmentView()->Inventory.Num();ExpectedCost=H->EquipmentView()->GetSalvageValue(H->EquipmentView()->FindItemIndex(FocusItem));
            // Let the refreshed collection render after removing Favorite.
            SalvageStep=1;PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=false;break;
        }
        Click(H,TEXT("Salvage"));
        Check(H->IsSalvageOpen()&&!H->bSalvageHammer&&Profile->Obols==BeforeObols&&Profile->Inventory.Num()==BeforeCount,TEXT("Opening Salvage changes no inventory or currency and leaves the hammer inactive"));Advance();break;
    case 15:
        if(!Shot(TEXT("06-SalvagePreview.png"))) break;
        Click(H,TEXT("SalvageHammer"));
        {const FRogueGearRegion* Region=H->GearRegions.FindByPredicate([&](const FRogueGearRegion& R){return R.ItemId==FocusItem&&R.Slot==INDEX_NONE;});
        Check(Region!=nullptr,TEXT("Salvage collection renders the ordinary hammer target"));
        if(Region) {const FName HitId=Region->HitId;Click(H,HitId);}}
        Check(Profile->FindItemIndex(FocusItem)==INDEX_NONE&&Profile->Inventory.Num()==BeforeCount-1&&Profile->Obols==BeforeObols+ExpectedCost&&H->bSalvageHammer&&!H->ConfirmSalvageItemId.IsValid(),TEXT("One ordinary hammer click removes exactly one item, grants the shown value and retains the hammer without confirmation"));
        G->OpenSanctuaryMenu(1);
        Click(H,TEXT("SortItems"));Advance();break;
    case 16:
        {auto* V=H->EquipmentView();auto Expected=V->GetInventoryView(ERogueInventorySort::Rarity);
        Check(H->InventorySort==1&&H->VisibleInventory(V)==Expected,TEXT("Rarity sorting preserves authoritative order across the shared collection"));}
        Click(H,TEXT("NextItems"));Advance();break;
    case 17:
        Check(H->ItemPage==1,TEXT("Collection next-page control reaches remaining items"));
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("07-CollectionPageTwo.png"))) break;
        Click(H,TEXT("PrevItems"));Click(H,TEXT("FilterItems"));Advance();break;
    case 18:
        {auto* V=H->EquipmentView();bool Weapons=true;for(int32 I:H->VisibleInventory(V)) Weapons&=V->Inventory[I].Slot==ERogueSlot::Weapon;
        Check(H->InventoryFilter==1&&Weapons,TEXT("Category filtering shows only matching item icons"));}
        BeforeState=Fingerprint();Click(H,TEXT("GearNextHero"));Advance();break;
    case 19:
        Check(H->InspectedCharacterId==TEXT("Hecate")&&Profile->GetActiveCharacterId()==TEXT("FallenHoplite")&&Fingerprint()==BeforeState,
            TEXT("Browsing Hecate changes the inspected loadout without switching gameplay identity or modifying shared gear"));
        H->InventoryFilter=H->InventorySort=0;H->InvalidateInventoryView();FocusItem=Item(H,TEXT("StyxThorn"));H->SelectInventoryItem(FocusItem);Advance();break;
    case 20:
        {auto* V=H->EquipmentView();const int32 I=V->FindItemIndex(FocusItem);
        Check(I!=INDEX_NONE&&!V->IsItemCompatible(I)&&H->VisibleInventory(V).Contains(I),TEXT("Shared collection displays incompatible weapon families with their existing compatibility state"));}
        PointAt(H,FVector2D(800,80));Advance();break;
    case 21:
        if(!Shot(TEXT("08-HecateCompatibleCollection.png"))) break;
        BeforeState=Fingerprint();H->EquipInspectedItem(FocusItem);
        Check(Fingerprint()==BeforeState&&!H->EquipmentView()->GetItemCompatibilityReason(H->EquipmentView()->FindItemIndex(FocusItem)).IsEmpty(),TEXT("A visible incompatible shared weapon cannot bypass the family restriction"));
        ActiveStats=RogueGearAudit::Stats(G->Hero->Stats);FocusItem=Item(H,TEXT("OracleSash"));HoverItem(H,FocusItem);Press(H,EKeys::RightMouseButton);Advance();break;
    case 22:
        Check(FocusItem.IsValid()&&H->EquipmentView()->Equipped[4]==FocusItem&&Profile->GetActiveCharacterId()==TEXT("FallenHoplite")&&RogueGearAudit::Stats(G->Hero->Stats)==ActiveStats,
            TEXT("Equipping an inspected inactive character changes only her loadout and leaves the live hero stats intact"));
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("09-HecateEquipment.png"))) break;
        Click(H,TEXT("GearNextHero"));Advance();break;
    case 23:
        Check(H->InspectedCharacterId==TEXT("Atalanta")&&Profile->GetActiveCharacterId()==TEXT("FallenHoplite"),TEXT("Third character is reachable through ordinary equipment arrows"));
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("10-AtalantaEquipment.png"))) break;
        Click(H,TEXT("GearPrevHero"));G->OpenSanctuaryMenu(5);Advance();break;
    case 24:
        Check(H->bGearForge&&H->InspectedCharacterId==TEXT("Hecate"),TEXT("Forge preserves the browsed character instead of switching the active hero"));
        FocusItem=Item(H,TEXT("HecatesJudgment"));BeforeObols=Profile->Obols;Drag(H,FocusItem,INDEX_NONE,RogueGearLayout::Anvil().GetCenter());
        Check(FocusItem.IsValid()&&H->AnvilItemId==FocusItem&&Profile->Obols==BeforeObols&&!H->EquipmentView()->HasPendingReroll(),TEXT("Dropping a named staff onto the illustrated anvil costs nothing"));Advance();break;
    case 25:
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("11-ForgeAnvil.png"))) break;
        Click(H,TEXT("Affix1"));Click(H,TEXT("ForgePool"));Advance();break;
    case 26:
        {auto* V=H->EquipmentView();const int32 I=V->FindItemIndex(FocusItem);const auto Pool=V->GetRerollOptions(I,H->CraftAffix);
        bool Valid=!Pool.IsEmpty();for(const auto& R:Pool) Valid&=R.Minimum<=R.Maximum&&R.Weight>0;
        Check(H->CraftAffix==1&&H->bCraftPoolOpen&&Valid,TEXT("Selected modifier exposes real possible replacements and numeric ranges before payment"));
        ExpectedCost=V->GetRerollCost(I);BeforeObols=Profile->Obols;}
        if(!Shot(TEXT("12-ForgeRanges.png"))) break;Click(H,TEXT("ForgePool"));Advance();break;
    case 27:
        Click(H,TEXT("BeginReroll"));
        {auto* V=H->EquipmentView();const auto P=V->GetPendingReroll();Transaction=P.TransactionId;ExpectedRoll=P.NewRoll;
        Check(V->HasPendingReroll()&&P.ItemId==FocusItem&&P.AffixIndex==1&&P.PaidCost==ExpectedCost&&Profile->Obols==BeforeObols-ExpectedCost,
            TEXT("Native forge purchase charges shared currency exactly once for the inspected inactive character"));}
        BeforeState=Fingerprint();H->HandleGearClick(TEXT("BeginReroll"));
        Check(Fingerprint()==BeforeState,TEXT("Repeated payment request while an offer waits neither rerolls nor charges again"));Advance();break;
    case 28:
        if(!Shot(TEXT("13-ForgePaidChoice.png"))) break;
        Check(!H->GetHitBoxWithName(TEXT("GearNextHero"))&&!H->GetHitBoxWithName(TEXT("GearPrevHero")),TEXT("Forge has Reforge and Salvage modes without character selector controls"));
        G->OpenSanctuaryMenu(1);Advance();break;
    case 29:
        if(H->InspectedCharacterId==TEXT("Hecate"))
        {Click(H,TEXT("GearNextHero"));PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=false;break;}
        Check(H->InspectedCharacterId==TEXT("Atalanta")&&!H->EquipmentView()->HasPendingReroll()&&Profile->HasAnyPendingReroll(),
            TEXT("Browsing another loadout preserves the originating character's pending forge offer"));
        BeforeState=Fingerprint();G->StartRun();Check(Fingerprint()==BeforeState&&G->Phase==ERoguePhase::Preparation,TEXT("Unresolved forge offer blocks beginning a run without losing the offer"));
        Click(H,TEXT("ResumeForge"));Advance();break;
    case 30:
        Check(H->PreparationTab==5&&H->ForgeTab==0&&H->InspectedCharacterId==TEXT("Hecate")&&H->EquipmentView()->HasPendingReroll()&&H->EquipmentView()->GetPendingReroll().TransactionId==Transaction,TEXT("Resume Forge returns to Reforge and restores the inactive character's exact paid choice"));
        Click(H,TEXT("AcceptNewRoll"));Advance();break;
    case 31:
        {auto* V=H->EquipmentView();const int32 I=V->FindItemIndex(FocusItem);
        if(!V->Inventory.IsValidIndex(I)||!V->Inventory[I].Affixes.IsValidIndex(1)) {Check(false,TEXT("Forged item and selected modifier remain valid"));Finish();break;}
        const auto& R=V->Inventory[I];
        Check(!Profile->HasAnyPendingReroll()&&R.RerollSlot==1&&R.RerollCount==1&&R.Affixes[1].Type==ExpectedRoll.Type&&R.Affixes[1].Value==ExpectedRoll.Value,
            TEXT("Accept installs exactly the offered modifier and locks its ordinary affix slot"));ExpectedCost=V->GetRerollCost(I);BeforeObols=Profile->Obols;ExpectedRoll=R.Affixes[1];}
        Click(H,TEXT("BeginReroll"));Advance();break;
    case 32:
        Check(H->EquipmentView()->HasPendingReroll()&&Profile->Obols==BeforeObols-ExpectedCost,TEXT("A subsequent paid attempt uses the displayed increasing price"));
        Click(H,TEXT("KeepOldRoll"));Advance();break;
    case 33:
        {auto* V=H->EquipmentView();const int32 I=V->FindItemIndex(FocusItem);
        if(!V->Inventory.IsValidIndex(I)||!V->Inventory[I].Affixes.IsValidIndex(1)) {Check(false,TEXT("Kept item and selected modifier remain valid"));Finish();break;}
        const auto& R=V->Inventory[I];
        Check(!Profile->HasAnyPendingReroll()&&R.RerollCount==2&&R.Affixes[1].Type==ExpectedRoll.Type&&R.Affixes[1].Value==ExpectedRoll.Value,
            TEXT("Keeping the original retains its exact modifier and records the paid attempt"));}
        HoverItem(H,FocusItem);Advance();break;
    case 34:
        CheckTooltip(H,TEXT("named staff after forging"));if(!Shot(TEXT("14-ForgeNamedTooltip.png"))) break;
        G->OpenSanctuaryMenu(1);Character=0;Advance();break;
    case 35:
        if(Character==0)
        {Click(H,TEXT("GearPrevHero"));Character=1;PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=false;break;}
        if(Character==2) {Click(H,TEXT("OverviewTab1"));Advance();break;}
        Check(Profile->GetActiveCharacterId()==TEXT("FallenHoplite")&&H->InspectedCharacterId==TEXT("FallenHoplite"),TEXT("Complete browsing and forge flow leaves the original active hero selected"));
        // Simulate new authoritative progress while a detached equipment view
        // was cached, then use the real close/open input routes to rebuild it.
        {FRandomStream R(8031);const FRogueItem Late=Profile->GenerateItem(R,20,ERogueRarity::Rare);FocusItem=Late.Id;Profile->Inventory.Add(Late);
        const auto Nodes=Profile->GetActiveTalentIndices();if(!Nodes.IsEmpty()) Check(Profile->BuyTalent(Nodes[0]),TEXT("Authoritative owner progression changes after the old equipment snapshot"));}
        BeforeState=RogueGearAudit::Stats(Profile->CalculateStats({}));
        G->CloseSanctuaryMenu();H->HandleGearInput(.016f);
        G->StartRun();Check(G->Phase==ERoguePhase::Playing,TEXT("Run becomes available after resolving all forge choices"));
        G->ToggleRunOverview();Character=2;PreparedFrame=GFrameCounter;StageTime=Elapsed;bStageInputReady=false;break;
    case 36:
        Check(G->bRunOverviewOpen&&H->bGearReadOnly&&H->IsGearOpen(),TEXT("Run equipment inspection is read-only"));
        Check(H->EquipmentView()->FindItemIndex(FocusItem)!=INDEX_NONE&&RogueGearAudit::Stats(H->EquipmentView()->CalculateStats({}))==BeforeState,
            TEXT("Reopened equipment view reflects new authoritative inventory and talent stats"));
        FocusItem=Item(H,TEXT("HuntersBelt"));HoverItem(H,FocusItem);BeforeState=Fingerprint();Press(H,EKeys::RightMouseButton);Press(H,EKeys::L);H->HandleGearClick(TEXT("Salvage"));
        Check(Fingerprint()==BeforeState,TEXT("Run overview blocks equip, lock and salvage mutations"));Advance();break;
    case 37:
        CheckTooltip(H,TEXT("run overview"));if(!Shot(TEXT("15-RunReadOnlyTooltip.png"))) break;
        Click(H,TEXT("GearNextHero"));Advance();break;
    case 38:
        Check(H->InspectedCharacterId==TEXT("Hecate")&&Profile->GetActiveCharacterId()==TEXT("FallenHoplite"),TEXT("Read-only run inspection can browse an inactive character"));
        PointAt(H,FVector2D(800,80));if(!Shot(TEXT("16-RunHecateInspection.png"))) break;
        G->ToggleRunOverview();G->EndRun(false);G->ReturnToPreparation();G->OpenSanctuaryMenu(1);Advance();break;
    case 39:
        Check(G->bInSanctuary&&G->Phase==ERoguePhase::Preparation,TEXT("Audit returns through the legal terminal-run sanctuary flow"));
        if(H->InspectedCharacterId!=TEXT("FallenHoplite")) Click(H,TEXT("GearPrevHero"));
        H->InventoryFilter=H->InventoryRarity=H->InventorySort=H->ItemPage=0;H->bFavoritesOnly=false;H->InvalidateInventoryView();Advance();break;
    case 40:
        // Hovering a worn right-hand ring exercises right-edge placement. Its
        // panel must move left while retaining its complete scrollable content.
        HoverItem(H,H->EquipmentView()->Equipped[7],7);Advance();break;
    case 41:
        CheckTooltip(H,TEXT("right-edge equipped ring"));if(!Shot(TEXT("17-RightEdgeEquippedTooltip.png"))) break;
        Click(H,TEXT("NextItems"));Advance();break;
    case 42:
        {const FRogueGearRegion* Last=nullptr;for(const auto& R:H->GearRegions) if(R.Slot==INDEX_NONE&&R.ItemId.IsValid()) Last=&R;
        if(Last) {FocusItem=Last->ItemId;HoverItem(H,FocusItem);}else Check(false,TEXT("Final collection page has hoverable item art"));}
        Advance();break;
    case 43:
        CheckTooltip(H,TEXT("final-page collection edge"));if(!Shot(TEXT("18-CollectionEdgeTooltip.png"))) break;
        Advance();break;
    case 44:
        G->CloseSanctuaryMenu();H->HandleGearInput(.016f);G->Hero->SetActorLocation(FVector(390,555,0));
        if(PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(.016f);
        G->RefreshInteractionFocus();Advance();break;
    case 45:
        {FRogueInteractionPrompt Prompt;Check(G->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("Forge")&&!Prompt.ObjectName.IsEmpty()&&!Prompt.Action.IsEmpty(),
            TEXT("Sanctuary near-object prompt names the focused forge and its actual action"));}
        if(!Shot(TEXT("19-SanctuaryForgePrompt.png"))) break;
        G->InteractSanctuary();
        {FRogueInteractionPrompt Prompt;Check(G->bSanctuaryMenuOpen&&H->GetPreparationTab()==5&&!G->GetFocusedInteraction(Prompt),TEXT("Interacting with the displayed forge opens that menu and suppresses the world prompt"));}
        Advance();break;
    case 46:
        G->CloseSanctuaryMenu();G->StartRun();
        {ERogueWorldSite Kind;FVector Position;Check(URogueExpedition::DescribeSite(FIntPoint::ZeroValue,Kind,Position),TEXT("Starting reliquary has deterministic authored site data"));
        G->Hero->SetActorLocation(Position+FVector(0,130,0));for(TActorIterator<ARogueArena> It(GetWorld());It;++It) It->RefreshStreaming(G->Hero->GetActorLocation(),true);}
        if(G->Expedition) G->Expedition->RefreshPresentation();G->RefreshInteractionFocus();
        if(PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(.016f);Advance();break;
    case 47:
        {FRogueInteractionPrompt Prompt;const ARogueWorldInteractable* Site=G->Expedition?G->Expedition->GetFocusedSite():nullptr;
        Check(G->GetFocusedInteraction(Prompt)&&Site&&Site->Kind==ERogueWorldSite::Treasure&&Prompt.ObjectName==Site->GetSiteName(),
            TEXT("Run near-object prompt names the same focused reliquary as interaction routing"));}
        if(!Shot(TEXT("20-RunReliquaryPrompt.png"))) break;
        G->InteractWorld();
        {FRogueInteractionPrompt Prompt;Check(G->Phase==ERoguePhase::Interacting&&G->HasRunInteractionChoice()&&!G->GetFocusedInteraction(Prompt),TEXT("Using the displayed run target opens its choice and suppresses the nearby prompt"));}
        Advance();break;
    case 48:
        if(!Shot(TEXT("21-ReliquaryChoice.png"))) break;
        G->CancelWorldInteraction();G->EndRun(false);G->ReturnToPreparation();Advance();break;
    case 49:
        {
            FRogueItem Shared;Shared.Id=FGuid::NewGuid();Shared.BaseId=TEXT("MoonstoneRing");Shared.Name=TEXT("Shared forge audit ring");
            Shared.Slot=ERogueSlot::Ring;Shared.ItemLevel=10;Shared.Rarity=ERogueRarity::Rare;
            FRogueAffixRoll Roll;Roll.Type=ERogueAffix::CritChance;Roll.Value=6;Shared.Affixes.Add(Roll);
            Roll.Type=ERogueAffix::ChainRange;Roll.Value=20;Shared.Affixes.Add(Roll);
            Profile->Inventory.Add(Shared);FocusItem=Shared.Id;
            Check(Profile->EquipCharacterItem(TEXT("FallenHoplite"),FocusItem,6)&&Profile->EquipCharacterItem(TEXT("Hecate"),FocusItem,6),
                TEXT("Shared forge fixture equips one accessory GUID in two character loadouts"));
            G->Hero->RefreshStats();ActiveStats=RogueGearAudit::Stats(G->Hero->Stats);
            G->OpenSanctuaryMenu(5);H->InspectedCharacterId=TEXT("Hecate");H->RefreshEquipmentView();H->AnvilItemId=FocusItem;H->CraftAffix=0;
            Check(Profile->BeginCharacterReroll(TEXT("Hecate"),FocusItem,0),TEXT("Inactive character opens a paid offer on the active hero's shared accessory"));
            H->RefreshEquipmentView();Advance();break;
        }
    case 50:
        Click(H,TEXT("AcceptNewRoll"));Advance();break;
    case 51:
        {
            auto Expected=Profile->CalculateStats(G->BoonRanks);G->ApplyWorldBonuses(Expected);
            Check(!Profile->HasAnyPendingReroll()&&RogueGearAudit::Stats(G->Hero->Stats)==RogueGearAudit::Stats(Expected),
                TEXT("Accepting a shared forge change through the inactive hero immediately refreshes the active hero's live stats"));
            Check(H->InspectedCharacterId==TEXT("Hecate")&&Profile->GetActiveCharacterId()==TEXT("FallenHoplite"),
                TEXT("Shared forge stat refresh does not switch the inspected or played character"));
            Advance();break;
        }
    case 52:
        if(Elapsed-StageTime>.6f) Finish();break;
    }
}
