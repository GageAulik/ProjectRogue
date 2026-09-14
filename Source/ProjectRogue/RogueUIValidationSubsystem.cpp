#include "RogueUIValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueTalentTestHelpers.h"
#include "RogueHero.h"
#include "RogueSettings.h"
#include "RogueDivinity.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/Class.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace RogueUIValidation
{
    FString Json(FString Text)
    {
        Text.ReplaceInline(TEXT("\\"),TEXT("\\\\")); Text.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Text.ReplaceInline(TEXT("\r"),TEXT("\\r")); Text.ReplaceInline(TEXT("\n"),TEXT("\\n"));
        return TEXT("\"")+Text+TEXT("\"");
    }
    FName SlotBox(int32 Slot) { return FName(*FString::Printf(TEXT("Slot%d"),Slot)); }
    FName TalentBox(int32 Index) { return FName(*FString::Printf(TEXT("Talent%d"),Index)); }
}

bool URogueUIValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer) && FParse::Param(FCommandLine::Get(),TEXT("RogueUIPolish")) &&
        FParse::Param(FCommandLine::Get(),TEXT("unattended")) && !FParse::Param(FCommandLine::Get(),TEXT("RogueAscension")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("RogueSmoke")) && !FParse::Param(FCommandLine::Get(),TEXT("RogueBalance"));
}
bool URogueUIValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
void URogueUIValidationSubsystem::Check(bool Passed,const FString& Name)
{
    const FString Entry=FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name;
    if(Checks.Contains(Entry)) return;
    Checks.Add(Entry); if(!Passed) ++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE UI %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
bool URogueUIValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name)) return Elapsed>=ShotHoldUntil;
    ShotHoldUntil=Elapsed+.15f; Shots.Add(Name);
    if(GEngine&&GEngine->GameViewport) FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
    return false;
}
void URogueUIValidationSubsystem::ProtectPlayerFiles()
{
    const FString Roots[]={FPaths::ProjectSavedDir(),FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved")};
    for(const FString& Root:Roots)
    {
        const TCHAR* RelativeFiles[]={TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),
            TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")};
        for(const TCHAR* Relative:RelativeFiles)
        {
            const FString Path=FPaths::ConvertRelativePathToFull(Root/Relative);
            if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path)) continue;
            if(!IFileManager::Get().FileExists(*Path)) { AbsentFiles.Add(Path); continue; }
            TArray<uint8> Bytes;
            const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
            Check(Read,TEXT("Read-only player-file snapshot: ")+Path);
            if(Read) ProtectedFiles.Add(Path,MoveTemp(Bytes));
        }
    }
}
FString URogueUIValidationSubsystem::InventoryFingerprint() const
{
    if(!Profile) return TEXT("No profile");
    FString Result=FString::Printf(TEXT("%d|%s|"),Profile->Obols,*Profile->GetActiveCharacterId().ToString());
    for(const FGuid& Id:Profile->Equipped) Result+=Id.ToString()+TEXT("|");
    for(const FRogueItem& Item:Profile->Inventory)
    {
        FString Value;
        FRogueItem::StaticStruct()->ExportText(Value,&Item,nullptr,nullptr,PPF_None,nullptr);
        Result+=Value+TEXT("\n");
    }
    for(int32 Rank:Profile->TalentRanks) Result+=FString::FromInt(Rank)+TEXT(",");
    return Result;
}
void URogueUIValidationSubsystem::CheckFilters(ARogueHUD* H)
{
    const FString Before=InventoryFingerprint();
    for(int32 Slot=0;Slot<4;++Slot)
    {
        const FString Name=URogueProgression::SlotName(static_cast<ERogueSlot>(Slot));
        const FHUDHitBox* Box=H->GetHitBoxWithName(RogueUIValidation::SlotBox(Slot));
        const FVector2D Corner=H->UIOrigin+FVector2D(72+Slot*328.f,186)*H->UIScale;
        Check(Box&&Box->Contains(Corner+FVector2D(2,2)*H->UIScale)&&
            Box->Contains(Corner+FVector2D(310,86)*H->UIScale),TEXT("Whole panel has a click target: ")+Name);
        if(Slot>0) Check(Profile->GetEquippedItem(static_cast<ERogueSlot>(Slot))==nullptr,TEXT("Empty equipped slot fixture: ")+Name);
        H->InventoryFilter=0; H->InventoryRarity=3; H->InventorySort=3; H->bFavoritesOnly=true; H->ItemPage=3;
        H->SelectInventoryItem(FGuid()); H->InvalidateInventoryView();
        H->NotifyHitBoxClick(RogueUIValidation::SlotBox(Slot));
        Check(H->InventoryFilter==Slot+1&&H->ItemPage==0,TEXT("Category click filters and resets pagination: ")+Name);
        Check(H->InventoryRarity==3&&H->InventorySort==3&&H->bFavoritesOnly,TEXT("Category retains rarity, favorites and ordering: ")+Name);
        const TArray<int32> Expected=Profile->GetInventoryView(ERogueInventorySort::Name,Slot,static_cast<int32>(ERogueRarity::Rare),true);
        Check(!Expected.IsEmpty()&&H->VisibleInventory(Profile)==Expected,TEXT("Category collection matches the combined filters: ")+Name);
        H->NotifyHitBoxClick(RogueUIValidation::SlotBox(Slot));
        Check(H->InventoryFilter==0&&H->ItemPage==0,TEXT("Clicking the selected category returns to All: ")+Name);
        Check(H->InventoryRarity==3&&H->InventorySort==3&&H->bFavoritesOnly,TEXT("Returning to All preserves other filters: ")+Name);
    }
    Check(InventoryFingerprint()==Before,TEXT("Category filters do not equip, spend or mutate item data"));
    H->InventoryFilter=H->InventoryRarity=H->InventorySort=0; H->bFavoritesOnly=false; H->ItemPage=0;
    H->SelectInventoryItem(FGuid()); H->InvalidateInventoryView();
}
bool URogueUIValidationSubsystem::BuyPath(int32 Index)
{
    return RogueTalentFixtures::BuyThroughRank(Profile,Index);
}

void URogueUIValidationSubsystem::SelectCharacterTree(ARogueGameMode* G,ARogueHUD* H,FName CharacterId,FName KeystoneId)
{
    G->OpenSanctuaryMenu(4);
    H->NotifyHitBoxClick(FName(*(TEXT("Character_")+CharacterId.ToString())));
    Check(Profile->GetActiveCharacterId()==CharacterId,TEXT("Native character selection: ")+CharacterId.ToString());
    Check(BuyPath(URogueProgression::FindTalentIndex(KeystoneId)),TEXT("Legal native purchases reach the displayed keystone: ")+CharacterId.ToString());
    G->OpenSanctuaryMenu(2);
    const auto Nodes=Profile->GetActiveTalentIndices();
    if(!Nodes.IsEmpty()) H->NotifyHitBoxClick(RogueUIValidation::TalentBox(Nodes[0]));
    H->NotifyHitBoxClick(TEXT("TreeFit"));
}
void URogueUIValidationSubsystem::FocusTalent(ARogueHUD* H,FName Id)
{
    const int32 Index=URogueProgression::FindTalentIndex(Id);
    H->NotifyHitBoxClick(RogueUIValidation::TalentBox(Index)); H->NotifyHitBoxClick(TEXT("TreeFocus"));
    Check(H->SelectedTalent==Index&&FMath::IsNearlyEqual(H->TalentZoom,.95f,.001f),TEXT("Focus selects a readable node: ")+Id.ToString());
}
void URogueUIValidationSubsystem::CheckFullTree(ARogueHUD* H)
{
    const auto Nodes=Profile->GetActiveTalentIndices(); int32 Visible=0;
    for(int32 Index:Nodes) if(H->GetHitBoxWithName(RogueUIValidation::TalentBox(Index))) ++Visible;
    Check(Nodes.Num()==60&&Visible==60,TEXT("Overview displays all sixty clickable icons: ")+Profile->GetActiveCharacterId().ToString());
    Check(H->TalentZoom>.2f&&H->TalentZoom<.6f,TEXT("Compact icon tree fits at an overview scale: ")+Profile->GetActiveCharacterId().ToString());
}
void URogueUIValidationSubsystem::CheckLockedTalent(ARogueHUD* H,FName Id)
{
    const int32 Index=URogueProgression::FindTalentIndex(Id);
    Check(H->SelectedTalent==Index&&!Profile->CanBuyTalent(Index)&&!Profile->GetTalentLockReason(Index).IsEmpty(),TEXT("Alternative keystone displays an authoritative locked state: ")+Id.ToString());
    const FString Before=InventoryFingerprint(); H->NotifyHitBoxClick(TEXT("LearnTalent"));
    Check(InventoryFingerprint()==Before,TEXT("Locked keystone click cannot spend or allocate: ")+Id.ToString());
}
void URogueUIValidationSubsystem::CheckIconMappings(ARogueHUD* H)
{
    const FName Required[]={TEXT("StonePanel"),TEXT("BlessingCard"),TEXT("Button"),TEXT("Ornaments"),TEXT("PowerIcons"),TEXT("CharacterPortraits"),
        TEXT("TalentHoplite"),TEXT("TalentHecate"),TEXT("TalentAtalanta"),TEXT("TalentWolf"),TEXT("TreeHoplite"),TEXT("TreeHecate"),TEXT("TreeAtalanta"),TEXT("TreeWolf")};
    bool Loaded=H->HasAllUIArt();
    for(FName Name:Required) Loaded=Loaded&&IsValid(H->UIArt.FindRef(Name));
    Check(Loaded,TEXT("The current imported interface bundle and retained talent textures are loaded"));
    bool MutedMaterials=H->TalentLockedMaterials.Num()==4;
    for(FName Name:{FName(TEXT("TalentHoplite")),FName(TEXT("TalentHecate")),FName(TEXT("TalentAtalanta")),FName(TEXT("TalentWolf"))})
        MutedMaterials=MutedMaterials&&IsValid(H->TalentLockedMaterials.FindRef(Name));
    Check(MutedMaterials,TEXT("All four character materials for desaturated locked icons are loaded"));
    const auto& Talents=URogueProgression::GetTalents(); bool Valid=Talents.Num()==240;
    TMap<FName,int32> Counts; TSet<FString> Regions;
    for(int32 Index=0;Index<Talents.Num();++Index)
    {
        FName Texture; FVector2D UV,Size;
        const bool Mapped=ARogueHUD::TalentIconRegion(Index,Texture,UV,Size);
        const FName Expected=Talents[Index].CharacterId==TEXT("FallenHoplite")?FName(TEXT("TalentHoplite")):
            Talents[Index].CharacterId==TEXT("Hecate")?FName(TEXT("TalentHecate")):Talents[Index].CharacterId==TEXT("Atalanta")?FName(TEXT("TalentAtalanta")):
            Talents[Index].CharacterId==TEXT("StyxWolf")?FName(TEXT("TalentWolf")):NAME_None;
        const FString Key=FString::Printf(TEXT("%s:%.6f:%.6f"),*Texture.ToString(),UV.X,UV.Y);
        Valid=Valid&&Mapped&&!Expected.IsNone()&&Texture==Expected&&IsValid(H->UIArt.FindRef(Texture))&&
            UV.X>=0&&UV.Y>=0&&Size.X>0&&Size.Y>0&&UV.X+Size.X<=1.00001&&UV.Y+Size.Y<=1.00001&&!Regions.Contains(Key);
        Regions.Add(Key); ++Counts.FindOrAdd(Talents[Index].CharacterId);
    }
    Check(Valid&&Regions.Num()==240,TEXT("All 240 talents map to distinct valid character-atlas regions"));
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
        Check(Counts.FindRef(Character)==60,TEXT("Sixty mapped talent icons: ")+Character.ToString());
    FName Texture; FVector2D UV,Size;
    Check(!ARogueHUD::TalentIconRegion(INDEX_NONE,Texture,UV,Size)&&!ARogueHUD::TalentIconRegion(Talents.Num(),Texture,UV,Size),TEXT("Out-of-range talent icons are rejected"));
}

void URogueUIValidationSubsystem::Finish()
{
    if(bFinished) return; bFinished=true;
    if(OutputFolder.IsEmpty()) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/UIPolish");
    for(const auto& Pair:ProtectedFiles)
    {
        TArray<uint8> Bytes;
        Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);
    }
    for(const FString& Path:AbsentFiles) Check(!IFileManager::Get().FileExists(*Path),TEXT("No new player file written: ")+Path);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Driver profile remained explicitly in memory"));
    for(const FString& Name:Shots)
    {
        const FString Path=OutputFolder/Name;
        Check(IFileManager::Get().FileSize(*Path)>1024&&IFileManager::Get().GetTimeStamp(*Path)>=StartedUtc,TEXT("Fresh rendered capture saved: ")+Name);
    }
    FIntPoint View=FIntPoint::ZeroValue,Render=FIntPoint::ZeroValue;
    if(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport)
    {View=GEngine->GameViewport->Viewport->GetSizeXY();Render=GEngine->GameViewport->Viewport->GetRenderTargetTextureSizeXY();}
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Opt-in rendered UI validation with an explicit in-memory profile, generated test inventory and legal test-funded talent purchases. No human gameplay or balance claim.\",\"passed\":%d,\"failures\":%d,\"elapsed_seconds\":%.3f,\"interface_scale\":%.2f,\"viewport\":[%d,%d],\"render_target\":[%d,%d],\"checks\":["),
        *RogueUIValidation::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,Elapsed,InterfaceScale,View.X,View.Y,Render.X,Render.Y);
    for(int32 I=0;I<Checks.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueUIValidation::Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueUIValidation::Json(Shots[I]);}
    Report+=TEXT("]}");
    IFileManager::Get().MakeDirectory(*OutputFolder,true);
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE UI COMPLETE checks=%d failures=%d report_saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueUIValidationSubsystem::Tick(float Dt)
{
    if(bFinished) return;
    Elapsed+=Dt;
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    auto* PC=UGameplayStatics::GetPlayerController(this,0); auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!G->Hero||!G->Progression||!G->Divinity||!H)
    {if(Elapsed>25) {Check(false,TEXT("Required UI and gameplay systems initialized"));Finish();}return;}
    if(Elapsed>58) {Check(false,TEXT("UI driver completed within fifty-eight seconds"));Finish();return;}
    switch(Stage)
    {
    case 0:
        if(Elapsed<2) break;
        StartedUtc=FDateTime::UtcNow(); OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/UIPolish");
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueUILabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        IFileManager::Get().MakeDirectory(*OutputFolder,true); ProtectPlayerFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Unattended launch bypasses the ordinary player profile"));
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance()); G->Progression=Profile;
        Profile->Obols=30000; PC->SetActorTickEnabled(false); G->Hero->ResetForRun();
        FParse::Value(FCommandLine::Get(),TEXT("RogueUIScale="),InterfaceScale); InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()) Settings->SetInterfaceScale(InterfaceScale);
        {
            FRandomStream Random(73013); int32 Counts[4]={0,0,0,0};
            for(int32 Roll=0;Roll<512;++Roll)
            {
                FRogueItem Item=Profile->GenerateItem(Random,5,ERogueRarity::Rare);
                const int32 Slot=static_cast<int32>(Item.Slot);
                if(Item.Rarity!=ERogueRarity::Rare||Slot<0||Slot>=4||Counts[Slot]>=8) continue;
                Item.bFavorite=Counts[Slot]<5; Profile->Inventory.Add(Item); ++Counts[Slot];
                if(Counts[0]==8&&Counts[1]==8&&Counts[2]==8&&Counts[3]==8) break;
            }
            Check(Counts[0]==8&&Counts[1]==8&&Counts[2]==8&&Counts[3]==8,TEXT("Generated varied category and favorite fixtures in bounded rolls"));
        }
        H->InventoryFilter=H->InventoryRarity=H->InventorySort=0; H->bFavoritesOnly=false;
        H->SelectInventoryItem(FGuid()); H->InvalidateInventoryView(); G->OpenSanctuaryMenu(1); ++Stage; break;
    case 1:
        if(Elapsed<4) break;
        Check(FMath::IsNearlyEqual(H->ReadingScale,InterfaceScale,.001f),TEXT("Rendered interface uses the requested text scale"));
        CheckIconMappings(H); CheckFilters(H); ++Stage; break;
    case 2: if(Elapsed<6||!Shot(TEXT("01-InventoryAll.png"))) break; H->NotifyHitBoxClick(TEXT("Slot0")); ++Stage; break;
    case 3: if(Elapsed<7||!Shot(TEXT("02-InventoryWeapons.png"))) break; H->NotifyHitBoxClick(TEXT("Slot1")); ++Stage; break;
    case 4: if(Elapsed<8||!Shot(TEXT("03-InventoryArmorEmptySlot.png"))) break; H->NotifyHitBoxClick(TEXT("Slot2")); ++Stage; break;
    case 5: if(Elapsed<9||!Shot(TEXT("04-InventoryBootsEmptySlot.png"))) break; H->NotifyHitBoxClick(TEXT("Slot3")); ++Stage; break;
    case 6:
        if(Elapsed<10||!Shot(TEXT("05-InventoryAmuletsEmptySlot.png"))) break;
        H->NotifyHitBoxClick(TEXT("Slot3")); G->OpenSanctuaryMenu(5);
        {
            const FString Before=InventoryFingerprint(); const int32 Filter=H->InventoryFilter,Page=H->ItemPage;
            const FGuid Selected=H->SelectedItemId; H->NotifyHitBoxClick(TEXT("Slot1"));
            Check(H->InventoryFilter==Filter&&H->ItemPage==Page&&H->SelectedItemId==Selected&&InventoryFingerprint()==Before,TEXT("Forge ignores category hitboxes without changing selection or items"));
        }
        ++Stage;break;
    case 7:
        if(Elapsed<12||!Shot(TEXT("06-ForgeCategoryGuard.png"))) break;
        SelectCharacterTree(G,H,TEXT("FallenHoplite"),TEXT("Hoplite.Counterthrust")); ++Stage;break;
    case 8: if(Elapsed<14||!Shot(TEXT("07-HopliteTreeFull.png"))) break; CheckFullTree(H); FocusTalent(H,TEXT("Hoplite.Counterthrust")); ++Stage;break;
    case 9: if(Elapsed<16||!Shot(TEXT("08-HopliteKeystoneLearned.png"))) break; FocusTalent(H,TEXT("Hoplite.PhalanxOfTheFallen")); ++Stage;break;
    case 10:
        if(Elapsed<18||!Shot(TEXT("09-HopliteKeystoneLocked.png"))) break;
        CheckLockedTalent(H,TEXT("Hoplite.PhalanxOfTheFallen")); SelectCharacterTree(G,H,TEXT("Hecate"),TEXT("Hecate.ArmyCommander")); ++Stage;break;
    case 11: if(Elapsed<20||!Shot(TEXT("10-HecateTreeFull.png"))) break; CheckFullTree(H); FocusTalent(H,TEXT("Hecate.ArmyCommander")); ++Stage;break;
    case 12: if(Elapsed<22||!Shot(TEXT("11-HecateKeystoneLearned.png"))) break; FocusTalent(H,TEXT("Hecate.UndyingHost")); ++Stage;break;
    case 13:
        if(Elapsed<24||!Shot(TEXT("12-HecateKeystoneLocked.png"))) break;
        CheckLockedTalent(H,TEXT("Hecate.UndyingHost")); SelectCharacterTree(G,H,TEXT("Atalanta"),TEXT("Atalanta.HuntersRelay")); ++Stage;break;
    case 14: if(Elapsed<26||!Shot(TEXT("13-AtalantaTreeFull.png"))) break; CheckFullTree(H); FocusTalent(H,TEXT("Atalanta.HuntersRelay")); ++Stage;break;
    case 15: if(Elapsed<28||!Shot(TEXT("14-AtalantaKeystoneLearned.png"))) break; FocusTalent(H,TEXT("Atalanta.MoonboundArrows")); ++Stage;break;
    case 16:
        if(Elapsed<30||!Shot(TEXT("15-AtalantaKeystoneLocked.png"))) break;
        CheckLockedTalent(H,TEXT("Atalanta.MoonboundArrows")); G->StartRun(); G->ToggleRunOverview(); H->NotifyHitBoxClick(TEXT("OverviewTab1"));
        {
            const FString Before=InventoryFingerprint(); const int32 Filter=H->InventoryFilter,Page=H->ItemPage;
            const FGuid Selected=H->SelectedItemId; H->NotifyHitBoxClick(TEXT("Slot2"));
            Check(G->bRunOverviewOpen&&H->InventoryFilter==Filter&&H->ItemPage==Page&&H->SelectedItemId==Selected&&InventoryFingerprint()==Before,TEXT("Run overview ignores category hitboxes without changing equipment"));
            FrozenRunTime=G->RunTime;
        }
        ++Stage;break;
    case 17:
        if(Elapsed<32||!Shot(TEXT("16-ReadOnlyRunEquipment.png"))) break;
        Check(FMath::IsNearlyEqual(G->RunTime,FrozenRunTime,.001f),TEXT("Equipment overview keeps world time frozen"));
        G->ToggleRunOverview(); G->EndRun(false); G->ReturnToPreparation();
        SelectCharacterTree(G,H,TEXT("Hecate"),TEXT("Hecate.ArmyCommander")); G->StartRun();
        {
            const int32 Legion=URogueDivinity::FindPower(TEXT("AsphodelLegion")),Shades=URogueDivinity::FindPower(TEXT("ShadesOfStyx")),Archers=URogueDivinity::FindPower(TEXT("OssuaryArchers"));
            const bool Valid=G->BoonRanks.IsValidIndex(Legion)&&G->BoonRanks.IsValidIndex(Shades)&&G->BoonRanks.IsValidIndex(Archers);
            Check(Valid,TEXT("Long Hades card fixture resolves authoritative power IDs"));
            if(Valid)
            {
                G->BoonRanks[Legion]=3; G->BoonRarities[Legion]=ERogueRarity::Rare;
                G->BoonRanks[Shades]=3; G->BoonRarities[Shades]=ERogueRarity::Unique;
                G->BoonRanks[Archers]=2; G->BoonRarities[Archers]=ERogueRarity::Rare;
                G->Hero->RefreshStats(); G->BoonChoices={Legion,Shades,Archers};
                G->BoonChoiceRarities={ERogueRarity::Legendary,ERogueRarity::Legendary,ERogueRarity::Unique};
                G->Phase=ERoguePhase::ChoosingBoon; FrozenRunTime=G->RunTime;
            }
        }
        ++Stage;break;
    case 18:
        if(Elapsed<35||!Shot(TEXT("17-HadesLongBoonCards.png"))) break;
        Check(G->Phase==ERoguePhase::ChoosingBoon&&FMath::IsNearlyEqual(G->RunTime,FrozenRunTime,.001f),TEXT("Long boon cards preserve the frozen choice phase"));
        G->ToggleRunOverview(); H->NotifyHitBoxClick(TEXT("OverviewSchool6")); ++Stage;break;
    case 19:
        if(Elapsed<37||!Shot(TEXT("18-HadesPowerOverview.png"))) break;
        G->ToggleRunOverview(); Check(G->Phase==ERoguePhase::ChoosingBoon,TEXT("Closing power overview restores the pending card offer"));
        G->ChooseBoon(0); G->EndRun(false); G->ReturnToPreparation(); G->OpenSanctuaryMenu(3); ++Stage;break;
    case 20: if(Elapsed<40||!Shot(TEXT("19-SettingsTextScale.png"))) break; G->OpenSanctuaryMenu(4); ++Stage;break;
    case 21: if(Elapsed<43||!Shot(TEXT("20-CharacterPortraits.png"))) break; ++Stage;break;
    case 22: if(Elapsed>=46) Finish();break;
    }
}
