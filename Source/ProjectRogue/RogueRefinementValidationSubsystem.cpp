#include "RogueRefinementValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueBlessingLayout.h"
#include "RogueProgression.h"
#include "RogueTalentTestHelpers.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueArena.h"
#include "RogueSettings.h"
#include "RogueDivinity.h"
#include "RogueExpedition.h"
#include "RogueVFX.h"
#include "RogueItemArt.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldInteraction.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUDHitBox.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "CoreGlobals.h"
#include "UnrealClient.h"

// Read-only calculation used by the actual HUD renderer in RogueHealthBars.cpp.
namespace RogueHealthBars { float VisibleRatio(float Health,float Maximum,float Remaining,float Duration); }

namespace RogueRefinementValidation
{
    FString Json(FString Text)
    {
        Text.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Text.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Text.ReplaceInline(TEXT("\r"),TEXT("\\r"));Text.ReplaceInline(TEXT("\n"),TEXT("\\n"));
        return TEXT("\"")+Text+TEXT("\"");
    }
    FName TalentBox(int32 Index) { return FName(*FString::Printf(TEXT("Talent%d"),Index)); }
    int32 TotalRanks(const ARogueGameMode* Game) { int32 Total=0;for(int32 Rank:Game->BoonRanks) Total+=Rank;return Total; }
    ARogueArena* Arena(UWorld* World) { for(TActorIterator<ARogueArena> It(World);It;++It) return *It;return nullptr; }
    const FName StationTags[]={TEXT("Gate"),TEXT("Armory"),TEXT("Shrine"),TEXT("Archive"),TEXT("Anvil")};
    const FVector StationPositions[]={FVector(0,-440,0),FVector(-390,-35,0),FVector(390,-35,0),FVector(-390,420,0),FVector(390,420,0)};
}

bool URogueRefinementValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FParse::Param(FCommandLine::Get(),TEXT("RogueRefinement"))&&
        FParse::Param(FCommandLine::Get(),TEXT("unattended"))&&!FParse::Param(FCommandLine::Get(),TEXT("RogueUIPolish"))&&
        !FParse::Param(FCommandLine::Get(),TEXT("RogueAscension"))&&!FParse::Param(FCommandLine::Get(),TEXT("RogueSmoke"))&&
        !FParse::Param(FCommandLine::Get(),TEXT("RogueBalance"));
}
bool URogueRefinementValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
void URogueRefinementValidationSubsystem::Check(bool Passed,const FString& Name)
{
    const FString Entry=FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name;
    if(Checks.Contains(Entry)) return;
    Checks.Add(Entry);if(!Passed) ++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE REFINEMENT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueRefinementValidationSubsystem::Advance() { ++Stage;StageTime=Elapsed; }
bool URogueRefinementValidationSubsystem::Wait(float Seconds) const { return Elapsed-StageTime>=Seconds; }
bool URogueRefinementValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name)) return Elapsed>=ShotHoldUntil;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))
        Check(HUD->GetTextOverflowCount()==0,TEXT("Rendered text stays inside its measured bounds: ")+Name);
    ShotHoldUntil=Elapsed+.15f;Shots.Add(Name);
    if(GEngine&&GEngine->GameViewport) FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
    return false;
}
void URogueRefinementValidationSubsystem::ProtectPlayerFiles()
{
    TArray<FString> Roots={FPaths::ProjectSavedDir()};
    FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());FPaths::NormalizeDirectoryName(Directory);
    // A packaged run also protects the adjacent source project's real saves.
    for(int32 Depth=0;Depth<7;++Depth)
    {
        if(IFileManager::Get().FileExists(*(Directory/TEXT("ProjectRogue.uproject"))))
        {Roots.AddUnique(Directory/TEXT("Saved"));Roots.AddUnique(Directory/TEXT("Packaged/Windows/ProjectRogue/Saved"));break;}
        const FString Parent=FPaths::GetPath(Directory);if(Parent==Directory||Parent.IsEmpty()) break;Directory=Parent;
    }
    for(const FString& Root:Roots)
    for(const TCHAR* Relative:{TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
    {
        const FString Path=FPaths::ConvertRelativePathToFull(Root/Relative);
        if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path)) continue;
        if(!IFileManager::Get().FileExists(*Path)) {AbsentFiles.Add(Path);continue;}
        TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
        Check(Read,TEXT("Read-only player-file snapshot: ")+Path);if(Read) ProtectedFiles.Add(Path,MoveTemp(Bytes));
    }
}
FString URogueRefinementValidationSubsystem::InventoryFingerprint() const
{
    if(!Profile) return TEXT("No profile");
    FString Value=FString::Printf(TEXT("%d|%s|"),Profile->Obols,*Profile->GetActiveCharacterId().ToString());
    for(const FGuid& Id:Profile->Equipped) Value+=Id.ToString()+TEXT("|");
    for(const FRogueItem& Item:Profile->Inventory)
    {FString Export;FRogueItem::StaticStruct()->ExportText(Export,&Item,nullptr,nullptr,PPF_None,nullptr);Value+=Export+TEXT("\n");}
    for(int32 Rank:Profile->TalentRanks) Value+=FString::FromInt(Rank)+TEXT(",");
    return Value;
}
void URogueRefinementValidationSubsystem::CheckItemArt()
{
    const FName Bases[]={TEXT("HopliteSpear"),TEXT("AshSpear"),TEXT("HuntingBow"),TEXT("CretanBow"),TEXT("StoneStaff"),TEXT("OracleStaff"),TEXT("ExilesSword"),TEXT("RiversteelSword"),
        TEXT("BronzeCuirass"),TEXT("LinenCuirass"),TEXT("GuardianScale"),TEXT("StygianSandals"),TEXT("PilgrimSandals"),TEXT("BronzeGreaves"),
        TEXT("LaurelAmulet"),TEXT("GorgonCharm"),TEXT("RiverstoneAmulet")};
    TSet<FString> Regions;bool Valid=true;FString OrdinarySwordRegion;
    for(FName Id:Bases)
    {
        FVector2D UV,Size;const bool Mapped=RogueItemArt::GetUV(Id,UV,Size);
        const FString Path=RogueItemArt::TexturePath(Id);
        const FString Key=FString::Printf(TEXT("%s|%.6f|%.6f"),*Path,UV.X,UV.Y);
        const bool SharedOrdinarySword=Id==TEXT("RiversteelSword")&&!OrdinarySwordRegion.IsEmpty()&&Key==OrdinarySwordRegion;
        Valid=Valid&&Mapped&&RogueItemArt::HasIcon(Id)&&UV.X>=0&&UV.Y>=0&&
            Size.X>0&&Size.Y>0&&UV.X+Size.X<=1.00001&&UV.Y+Size.Y<=1.00001&&(!Regions.Contains(Key)||SharedOrdinarySword)&&LoadObject<UTexture2D>(nullptr,*Path);
        if(Id==TEXT("ExilesSword")) OrdinarySwordRegion=Key;
        Regions.Add(Key);
    }
    const int32 OrdinaryRegions=Regions.Num();
    Check(Valid&&OrdinaryRegions>=16&&OrdinaryRegions<=17,TEXT("Seventeen ordinary bases have imported artwork; only the two ordinary swords may share a region"));
    int32 FamilyCounts[4]={2,2,2,2};const int32 NamedCount=URogueProgression::GetNamedWeapons().Num();bool NamedValid=NamedCount>=9;
    for(const auto& Definition:URogueProgression::GetNamedWeapons())
    {
        FVector2D UV,Size;const FString Path=RogueItemArt::TexturePath(Definition.Id);
        const bool Mapped=RogueItemArt::GetUV(Definition.Id,UV,Size);
        const FString Key=FString::Printf(TEXT("%s|%.6f|%.6f"),*Path,UV.X,UV.Y);
        NamedValid=NamedValid&&Mapped&&RogueItemArt::HasIcon(Definition.Id)&&!Regions.Contains(Key)&&LoadObject<UTexture2D>(nullptr,*Path);
        Regions.Add(Key);
        FRandomStream Random(781);const FRogueItem Item=Profile->GenerateNamedItem(Random,6,Definition.Id);
        const int32 Family=static_cast<int32>(Item.WeaponType);if(Family>=0&&Family<static_cast<int32>(UE_ARRAY_COUNT(FamilyCounts))) ++FamilyCounts[Family];else NamedValid=false;
        NamedValid=NamedValid&&URogueProgression::GetItemIconName(Item)==Definition.Id;
    }
    Check(NamedValid&&Regions.Num()==OrdinaryRegions+NamedCount,TEXT("All named weapons retain distinct illustrations separate from ordinary weapons"));
    bool AllFamilies=true;for(int32 Count:FamilyCounts)AllFamilies&=Count>=4;
    Check(AllFamilies,TEXT("All four weapon families have two ordinary bases and at least two separately illustrated named weapons"));
    const FString Before=InventoryFingerprint();bool Stable=true;
    for(const FRogueItem& Item:Profile->Inventory)
    {
        const FName First=URogueProgression::GetItemIconName(Item);
        for(int32 Repeat=0;Repeat<8;++Repeat) Stable=Stable&&URogueProgression::GetItemIconName(Item)==First&&RogueItemArt::HasIcon(First);
    }
    Check(Stable&&InventoryFingerprint()==Before,TEXT("Repeated artwork lookup preserves item identity, rolls, gear and currency"));
    for(int32 Index=0;Index<Profile->Inventory.Num();++Index) if(Profile->IsItemEquipped(Index))
    {Check(!Profile->SalvageItem(Index)&&InventoryFingerprint()==Before,TEXT("Equipment art changes do not weaken equipped-item salvage protection"));break;}
}
void URogueRefinementValidationSubsystem::ShowEquipment(ARogueGameMode* Game,ARogueHUD* HUD,FName Character)
{
    Game->OpenSanctuaryMenu(4);HUD->NotifyHitBoxClick(FName(*(TEXT("Character_")+Character.ToString())));
    const FRogueItem* Equipped=Profile->GetEquippedItem(ERogueSlot::Weapon);
    const ERogueWeapon Family=Equipped?Equipped->WeaponType:ERogueWeapon::Spear;
    TSet<FName> Bases,Named;
    for(const auto& Item:Profile->Inventory)
    {
        if(Item.Slot==ERogueSlot::Weapon&&Item.WeaponType!=Family) continue;
        if(Item.NamedId.IsNone()) Bases.Add(Item.BaseId);else Named.Add(Item.NamedId);
    }
    // Populate this transient character with genuine catalog-generated samples;
    // IDs, implicit bases, rolls, requirements and item stats remain native data.
    FRandomStream Random(41591);
    for(int32 Attempt=0;Attempt<1024&&Bases.Num()<11;++Attempt)
    {
        const FRogueItem Item=Profile->GenerateItem(Random,6,ERogueRarity::Rare);
        if(!Item.NamedId.IsNone()||(Item.Slot==ERogueSlot::Weapon&&Item.WeaponType!=Family)||Bases.Contains(Item.BaseId)) continue;
        Bases.Add(Item.BaseId);Profile->Inventory.Add(Item);
    }
    FGuid Selected;
    for(const auto& Definition:URogueProgression::GetNamedWeapons())
    {
        const FRogueItem Item=Profile->GenerateNamedItem(Random,6,Definition.Id);
        if(Item.WeaponType!=Family) continue;
        if(!Named.Contains(Item.NamedId)) {Profile->Inventory.Add(Item);Named.Add(Item.NamedId);}
        if(Item.Rarity==ERogueRarity::Legendary)
            for(const auto& Existing:Profile->Inventory) if(Existing.NamedId==Item.NamedId) Selected=Existing.Id;
    }
    Check(Bases.Num()==11&&Named.Num()==2,TEXT("Native inventory fixture contains four weapon identities and nine accessory bases: ")+Character.ToString());
    TSet<FName> Marked;
    for(int32 Index=0;Index<Profile->Inventory.Num();++Index)
    {
        const auto& Item=Profile->Inventory[Index];const FName Identity=Item.NamedId.IsNone()?Item.BaseId:Item.NamedId;
        const bool Favorite=Item.Slot==ERogueSlot::Weapon&&Item.WeaponType==Family&&!Marked.Contains(Identity);
        Profile->SetItemFavorite(Index,Favorite);if(Favorite) Marked.Add(Identity);
    }
    HUD->InventoryFilter=1;HUD->InventoryRarity=0;HUD->InventorySort=1;HUD->bFavoritesOnly=true;HUD->ItemPage=0;
    HUD->SelectInventoryItem(Selected);HUD->InvalidateInventoryView();Game->OpenSanctuaryMenu(1);
}
bool URogueRefinementValidationSubsystem::BuyPath(int32 Index)
{
    return RogueTalentFixtures::BuyThroughRank(Profile,Index);
}

void URogueRefinementValidationSubsystem::OpenTree(ARogueGameMode* Game,ARogueHUD* HUD,FName Character,FName Keystone)
{
    Game->OpenSanctuaryMenu(4);HUD->NotifyHitBoxClick(FName(*(TEXT("Character_")+Character.ToString())));
    Check(Profile->GetActiveCharacterId()==Character,TEXT("Native character selection: ")+Character.ToString());
    Check(BuyPath(URogueProgression::FindTalentIndex(Keystone)),TEXT("Legal purchases reach a displayed keystone: ")+Character.ToString());
    HUD->SelectedTalent=INDEX_NONE;HUD->bTalentViewInitialized=false;Game->OpenSanctuaryMenu(2);
}
void URogueRefinementValidationSubsystem::FocusTalent(ARogueHUD* HUD,FName Id)
{
    const int32 Index=URogueProgression::FindTalentIndex(Id);
    HUD->NotifyHitBoxClick(RogueRefinementValidation::TalentBox(Index));HUD->NotifyHitBoxClick(TEXT("TreeFocus"));
    Check(HUD->SelectedTalent==Index&&FMath::IsNearlyEqual(HUD->TalentZoom,.95f,.001f),TEXT("Quiet focus shortcut keeps the selected talent readable: ")+Id.ToString());
}
void URogueRefinementValidationSubsystem::CheckTree(ARogueHUD* HUD,bool bFull)
{
    bool Unified=HUD->GetHitBoxWithName(TEXT("TreeFit"))!=nullptr;
    for(FName Id:{FName(TEXT("Branch0")),FName(TEXT("Branch1")),FName(TEXT("Branch2")),FName(TEXT("TreeNext")),FName(TEXT("TreePrev")),FName(TEXT("TreeFocus")),FName(TEXT("TreeIn")),FName(TEXT("TreeOut"))})
        Unified=Unified&&HUD->GetHitBoxWithName(Id)==nullptr;
    Check(Unified,TEXT("Unified tree exposes one fit control without branch or oversized navigation buttons"));
    const auto Nodes=Profile->GetActiveTalentIndices();int32 Visible=0;bool Bounded=true;
    for(int32 Index:Nodes) if(const FHUDHitBox* Box=HUD->GetHitBoxWithName(RogueRefinementValidation::TalentBox(Index)))
    {
        ++Visible;
        for(FVector2D Outside:{FVector2D(123,500),FVector2D(897,500),FVector2D(500,249),FVector2D(500,752)})
            Bounded=Bounded&&!Box->Contains(HUD->UIOrigin+Outside*HUD->UIScale);
    }
    const FString Character=Profile->GetActiveCharacterId().ToString();
    Check(Bounded,TEXT("Talent hitboxes stay inside the clipped graph: ")+Character);
    if(bFull) Check(Nodes.Num()==60&&Visible==60,TEXT("Fit Tree exposes all sixty nodes: ")+Character);
    else Check(FMath::IsNearlyEqual(HUD->TalentZoom,.85f,.001f)&&Visible>5&&Visible<60,TEXT("Default talent view prioritizes readable illustrated nodes: ")+Character);
}
void URogueRefinementValidationSubsystem::SnapshotAmbient()
{
    AmbientFrames.Reset();
    for(TObjectIterator<URogueArtSpriteComponent> It;It;++It)
        if(It->GetWorld()==GetWorld()&&It->IsRegistered()&&It->IsFlipbookActive()&&It->ComponentHasTag(TEXT("AmbientMotion")))
            AmbientFrames.Add({*It,It->GetFrameIndex()});
}
void URogueRefinementValidationSubsystem::CheckAmbient(bool bShouldAdvance,const FString& Name)
{
    int32 Changed=0,Valid=0;
    for(const auto& Sample:AmbientFrames) if(Sample.Sprite.IsValid()) {++Valid;if(Sample.Sprite->GetFrameIndex()!=Sample.Frame) ++Changed;}
    Check(Valid>0&&(bShouldAdvance?Changed>0:Changed==0),Name);
}
void URogueRefinementValidationSubsystem::SetupCards(ARogueGameMode* Game,ARogueHUD* HUD,int32 SchoolIndex)
{
    Game->BoonChoices.Reset();Game->BoonChoiceRarities.Reset();
    const auto& Definitions=URogueDivinity::GetDefinitions();
    for(int32 Index=0;Index<Definitions.Num()&&Game->BoonChoices.Num()<3;++Index) if(Definitions[Index].SchoolIndex==SchoolIndex)
    {Game->BoonChoices.Add(Index);Game->BoonChoiceRarities.Add(static_cast<ERogueRarity>((SchoolIndex*3+Game->BoonChoices.Num()-1)%5));}
    if(SchoolIndex==6)
    {
        for(int32 Slot=0;Slot<Game->BoonChoices.Num();++Slot)
        {Game->BoonRanks[Game->BoonChoices[Slot]]=Slot==2?2:3;Game->BoonRarities[Game->BoonChoices[Slot]]=ERogueRarity::Rare;}
        Game->BoonChoiceRarities={ERogueRarity::Legendary,ERogueRarity::Legendary,ERogueRarity::Unique};
    }
    Game->Hero->RefreshStats();Game->Phase=ERoguePhase::ChoosingBoon;HUD->GiftFocus=0;HUD->bGiftKeyboardFocus=false;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) PC->SetMouseLocation(8,8);
}
void URogueRefinementValidationSubsystem::CheckCardTargets(ARogueHUD* HUD)
{
    const ARogueGameMode* Game=HUD->Mode();
    const int32 Count=Game?FMath::Min(3,Game->BoonChoices.Num()):0;
    bool Valid=Count>0;
    for(int32 Slot=0;Slot<Count;++Slot)
    {
        const FName Id(*FString::Printf(TEXT("Boon%d"),Slot));const FHUDHitBox* Box=HUD->GetHitBoxWithName(Id);
        const FBox2D Bounds=RogueBlessingLayout::CardBounds(Slot,Count);
        const FVector2D Min=Bounds.Min+FVector2D(2,2),Max=Bounds.Max-FVector2D(2,2),Center=Bounds.GetCenter();
        // Check the whole native envelope, including transparent diamond corners.
        for(FVector2D Point:{Min,FVector2D(Max.X,Min.Y),Max,FVector2D(Min.X,Max.Y),
            FVector2D(Center.X,Min.Y),FVector2D(Max.X,Center.Y),FVector2D(Center.X,Max.Y),FVector2D(Min.X,Center.Y),Center})
        {
            const FVector2D Pixel=HUD->UIOrigin+Point*HUD->UIScale;
            const FHUDHitBox* Hit=HUD->GetHitBoxAtCoordinates(Pixel,true);
            const bool PointValid=Box&&Box->Contains(Pixel)&&Hit&&Hit->GetName()==Id;
            if(!PointValid) UE_LOG(LogTemp,Error,TEXT("ROGUE CARD TARGET %s at %.1f,%.1f resolved %s"),*Id.ToString(),Point.X,Point.Y,Hit?*Hit->GetName().ToString():TEXT("none"));
            Valid=Valid&&PointValid;
        }
    }
    Check(Valid,TEXT("Entire boon panes, including their bodies and corners, resolve to the correct native click target"));
}
void URogueRefinementValidationSubsystem::CheckVFXMappings()
{
    const auto& Definitions=URogueDivinity::GetDefinitions();const auto& Mappings=ARogueVFXSystem::PowerMappings();
    TSet<FName> Ids;bool Valid=!Definitions.IsEmpty()&&Mappings.Num()==Definitions.Num();
    for(const auto& Definition:Definitions)
    {
        const auto* Mapping=ARogueVFXSystem::FindPower(Definition.Id);
        Valid=Valid&&Mapping&&static_cast<int32>(Mapping->School)==Definition.SchoolIndex&&!Mapping->Trigger.IsEmpty()&&!Mapping->Presentation.IsEmpty()&&!Ids.Contains(Definition.Id);
        Ids.Add(Definition.Id);
    }
    Check(Valid&&Ids.Num()==URogueProgression::GetBoons().Num(),TEXT("Every catalog power has one school-correct authored VFX and trigger mapping"));
    TSet<UTexture2D*> Textures;for(int32 Index=0;Index<URogueDivinity::GetSchoolNames().Num();++Index) if(auto* Texture=ARogueVFXSystem::SchoolTexture(static_cast<ERogueVFXSchool>(Index))) Textures.Add(Texture);
    Check(Textures.Num()==URogueDivinity::GetSchoolNames().Num()&&ARogueVFXSystem::Get(this)->HasAllSchoolArt(),TEXT("All distinct imported VFX sheets are available"));
}
void URogueRefinementValidationSubsystem::EmitSchoolGallery(ARogueGameMode* Game,int32 SchoolIndex)
{
    ARogueVFXSystem* VFX=ARogueVFXSystem::Get(this);VFX->Reset();
    const FVector Center=Game->Hero->GetActorLocation();const FVector Right(1,0,0),Up(0,1,0);
    int32 Cell=0;
    for(const auto& Mapping:ARogueVFXSystem::PowerMappings()) if(static_cast<int32>(Mapping.School)==SchoolIndex)
    {
        const FVector Position=Center+Right*((Cell%4-1.5f)*170)+Up*((Cell/4-1.f)*160);
        ARogueVFXSystem::PlayPower(this,Mapping.PowerId,Position,60,FVector(0,-1,0));++Cell;
    }
    VFXAcceptedBefore=VFX->GetSnapshot().Accepted;VFXFramesBefore=VFX->GetSnapshot().FrameChanges;
    Check(Cell>0&&VFX->GetSnapshot().ActiveCount>0,TEXT("School gallery emitted real cosmetic effects: ")+URogueDivinity::GetSchoolNames()[SchoolIndex]);
    Game->Announce(URogueDivinity::GetSchoolNames()[SchoolIndex]+TEXT(" — visual effects study"),2.f);
}

void URogueRefinementValidationSubsystem::SnapshotLobby()
{
    LobbySamples.Reset();
    ARogueArena* Arena=RogueRefinementValidation::Arena(GetWorld());
    for(TObjectIterator<URogueArtSpriteComponent> It;It;++It)
        if(It->GetWorld()==GetWorld()&&It->GetOwner()==Arena&&It->IsRegistered())
            LobbySamples.Add({*It,It->GetArtTexture(),It->GetMaterial(0)});
    Check(LobbySamples.Num()>20,TEXT("Sanctuary scenery snapshot contains its actual imported components"));
}
void URogueRefinementValidationSubsystem::CheckLobby(const FString& Context)
{
    const ARogueArena* Arena=RogueRefinementValidation::Arena(GetWorld());
    int32 Floors=0;int32 FloorPriority=MAX_int32;bool Retained=!LobbySamples.IsEmpty();
    for(const auto& Sample:LobbySamples)
    {
        if(!Sample.Sprite.IsValid()) {Retained=false;continue;}
        const auto* Sprite=Sample.Sprite.Get();
        UTexture* ParameterTexture=nullptr;
        Retained=Retained&&Sample.Texture.IsValid()&&Sample.Material.IsValid()&&Sprite->IsRegistered()&&Sprite->IsVisible()&&
            Sprite->GetArtTexture()==Sample.Texture.Get()&&Sprite->GetMaterial(0)==Sample.Material.Get()&&
            Sample.Material->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("AtlasTexture")),ParameterTexture)&&ParameterTexture==Sample.Texture.Get();
        if(Sprite->ComponentHasTag(TEXT("SanctuaryFloor"))) {++Floors;FloorPriority=Sprite->TranslucencySortPriority;}
    }
    bool Ordered=Floors==1;
    for(const auto& Sample:LobbySamples) if(Sample.Sprite.IsValid()&&!Sample.Sprite->ComponentHasTag(TEXT("SanctuaryFloor")))
        Ordered=Ordered&&FloorPriority<Sample.Sprite->TranslucencySortPriority;
    Check(Retained&&Arena&&Arena->GetActivePieceCount()==SanctuaryPieces,TEXT("Scenery, textures and bound materials remain live: ")+Context);
    Check(Ordered,TEXT("The sanctuary floor sorts behind every upright prop and flame: ")+Context);
}
void URogueRefinementValidationSubsystem::MoveToLobbyStation(ARogueGameMode* Game)
{
    const FVector Anchor=RogueRefinementValidation::StationPositions[LobbyVisit/2];
    const FVector Desired=Anchor+FVector(0,LobbyVisit%2==0?-120:120,0);
    Game->Hero->SetActorLocation(ARogueArena::ResolveMovement(Desired,Desired,28,this));
    Game->Hero->SetMoveInput(FVector2D::ZeroVector);
}
void URogueRefinementValidationSubsystem::CheckLobbyStation()
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);const FName Tag=RogueRefinementValidation::StationTags[LobbyVisit/2];
    FVector2D Size=FVector2D::ZeroVector;if(GEngine&&GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Size);
    bool Visible=false;
    for(const auto& Sample:LobbySamples) if(Sample.Sprite.IsValid()&&Sample.Sprite->ComponentHasTag(Tag))
    {
        FVector2D Screen;const auto* Sprite=Sample.Sprite.Get();
        Visible=PC&&PC->ProjectWorldLocationToScreen(Sprite->Bounds.Origin,Screen,false)&&Screen.X>16&&Screen.X<Size.X-16&&Screen.Y>16&&Screen.Y<Size.Y-16&&
            Sprite->IsVisible()&&Sprite->GetLastRenderTimeOnScreen()>=GetWorld()->GetTimeSeconds()-.5f;
        break;
    }
    Check(Visible,FString::Printf(TEXT("Station reaches the renderer from the %s approach: %s"),LobbyVisit%2==0?TEXT("north"):TEXT("south"),*Tag.ToString()));
}
void URogueRefinementValidationSubsystem::CheckFonts(ARogueHUD* HUD,const FString& Context)
{
    Check(HUD->HasImportedFonts(),TEXT("Imported body and display fonts remain loaded: ")+Context);
    const float Body=HUD->MeasureLabel(TEXT("The Shores of Styx"),20,false),Display=HUD->MeasureLabel(TEXT("The Shores of Styx"),20,true);
    const float BodyHeight=HUD->MeasureLineHeight(20,false),DisplayHeight=HUD->MeasureLineHeight(20,true);
    const float Larger=HUD->MeasureLineHeight(26,false),Longer=HUD->MeasureLabel(TEXT("The Shores of Styx — sanctuary"),20,false);
    UE_LOG(LogTemp,Display,TEXT("ROGUE FONT METRICS %s: body=%.3f display=%.3f body_height=%.3f display_height=%.3f larger=%.3f longer=%.3f ui_scale=%.3f reading_scale=%.3f"),
        *Context,Body,Display,BodyHeight,DisplayHeight,Larger,Longer,HUD->UIScale,HUD->ReadingScale);
    Check(FMath::IsFinite(Body)&&FMath::IsFinite(Display)&&Body>0&&Display>0&&FMath::IsFinite(BodyHeight)&&FMath::IsFinite(DisplayHeight)&&BodyHeight>0&&DisplayHeight>0&&
        FMath::IsFinite(Longer)&&FMath::IsFinite(Larger)&&Longer>Body&&Larger>BodyHeight,
        TEXT("Imported font measurement is finite and responds to content/size: ")+Context);
}

void URogueRefinementValidationSubsystem::Finish()
{
    if(bFinished) return;bFinished=true;
    if(OutputFolder.IsEmpty()) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Refinement");
    for(const auto& Pair:ProtectedFiles)
    {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);}
    for(const FString& Path:AbsentFiles) Check(!IFileManager::Get().FileExists(*Path),TEXT("No new player file written: ")+Path);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Validation profile remained explicitly in memory"));
    for(const FString& Name:Shots) Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>1024&&IFileManager::Get().GetTimeStamp(*(OutputFolder/Name))>=StartedUtc,TEXT("Fresh rendered capture saved: ")+Name);
    FIntPoint View=FIntPoint::ZeroValue,Render=FIntPoint::ZeroValue;
    if(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport)
    {View=GEngine->GameViewport->Viewport->GetSizeXY();Render=GEngine->GameViewport->Viewport->GetRenderTargetTextureSizeXY();}
    float Mean=0,P95=0;for(float Value:FrameTimes) Mean+=Value;if(!FrameTimes.IsEmpty()) {Mean/=FrameTimes.Num();FrameTimes.Sort();P95=FrameTimes[FMath::FloorToInt((FrameTimes.Num()-1)*.95f)];}
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Unattended rendered validation using an explicit transient profile, test-funded legal talent purchases, forced boon rarity fixtures, direct cosmetic gallery emission, forced crowd replenishment and synthetic health replenishment. This is not balance or human playtesting.\",\"passed\":%d,\"failures\":%d,\"elapsed_seconds\":%.3f,\"wall_seconds\":%.3f,\"rendered_frames\":%llu,\"interface_scale\":%.2f,\"viewport\":[%d,%d],\"render_target\":[%d,%d],\"stress\":{\"frames\":%d,\"mean_ms\":%.3f,\"mean_fps\":%.2f,\"p95_ms\":%.3f,\"maximum_enemies\":%d,\"maximum_vfx\":%d},\"checks\":["),
        *RogueRefinementValidation::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,Elapsed,FPlatformTime::Seconds()-StartedSeconds,
        static_cast<unsigned long long>(GFrameCounter-StartedFrame),InterfaceScale,View.X,View.Y,Render.X,Render.Y,StressFrames,Mean,Mean>0?1000/Mean:0,P95,MaximumEnemies,MaximumVFX);
    for(int32 Index=0;Index<Checks.Num();++Index) {if(Index) Report+=TEXT(",");Report+=RogueRefinementValidation::Json(Checks[Index]);}
    Report+=FString::Printf(TEXT("],\"overhead_bars\":{\"hero_health\":%.4f,\"enemy_health\":%.4f,\"ally_before\":%.4f,\"ally_after_lifetime\":%.4f,\"ally_after_damage\":%.4f},\"screenshots\":["),HeroBarRatio,EnemyBarRatio,AllyBarBefore,AllyBarDrained,AllyBarDamaged);
    for(int32 Index=0;Index<Shots.Num();++Index) {if(Index) Report+=TEXT(",");Report+=RogueRefinementValidation::Json(Shots[Index]);}Report+=TEXT("]}");
    IFileManager::Get().MakeDirectory(*OutputFolder,true);
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE REFINEMENT COMPLETE checks=%d failures=%d report_saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueRefinementValidationSubsystem::Tick(float Dt)
{
    if(bFinished) return;
    if(StartedSeconds==0) {StartedSeconds=FPlatformTime::Seconds();StartedFrame=GFrameCounter;StartedUtc=FDateTime::UtcNow();}
    Elapsed+=Dt;
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;auto* Arena=RogueRefinementValidation::Arena(GetWorld());
    if(!G||!G->Hero||!G->Progression||!G->Divinity||!G->Expedition||!G->Summons||!H||!Arena)
    {if(Elapsed>25) {Check(false,TEXT("Required interface and gameplay systems initialized"));Finish();}return;}
    if(Elapsed>115||FPlatformTime::Seconds()-StartedSeconds>130) {Check(false,TEXT("Refinement driver completed within its bounded duration"));Finish();return;}
    if(bStress)
    {
        G->Hero->Health=G->Hero->Stats.MaxHealth;G->Hero->Stamina=G->Hero->Stats.MaxStamina;
        G->Hero->SetMoveInput(FVector2D(FMath::Cos(Elapsed*.7f),FMath::Sin(Elapsed*.7f)));
        if(Elapsed>=StressSpawnAt)
        {
            StressSpawnAt=Elapsed+.5f;
            for(int32 Count=G->Enemies.Num();Count<160;++Count)
            {const FVector P=G->Hero->GetActorLocation()+FVector(420+(Count%4)*75,0,0).RotateAngleAxis(Count*137.5f,FVector::UpVector);const int32 Kind=Count%11;G->SpawnEnemy(Kind>=5?Kind+1:Kind,&P);}
        }
        MaximumEnemies=FMath::Max(MaximumEnemies,G->Enemies.Num());MaximumVFX=FMath::Max(MaximumVFX,ARogueVFXSystem::Get(this)->GetSnapshot().ActiveCount);
        if(Dt>0&&Dt<1.f) FrameTimes.Add(Dt*1000);++StressFrames;
    }
    switch(Stage)
    {
    case 0:
        if(Elapsed<2) break;
        OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Refinement");
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueRefinementLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        IFileManager::Get().MakeDirectory(*OutputFolder,true);ProtectPlayerFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Unattended launch bypasses the ordinary player profile"));
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;Profile->Obols=30000;
        PC->SetActorTickEnabled(false);PC->bShowMouseCursor=true;G->Hero->ResetForRun();
        FParse::Value(FCommandLine::Get(),TEXT("RogueRefinementScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()) Settings->SetInterfaceScale(InterfaceScale);
        G->CloseSanctuaryMenu();SanctuaryPieces=Arena->GetActivePieceCount();SnapshotAmbient();Advance();break;
    case 1:
        if(!Wait(.23f)||!Shot(TEXT("01-SanctuaryAnimated.png"))) break;
        Check(FMath::IsNearlyEqual(H->ReadingScale,InterfaceScale,.001f),TEXT("Rendered interface uses the requested text scale"));
        Check(H->HasAllUIArt(),TEXT("All original and refinement interface art is loaded"));
        CheckFonts(H,TEXT("initial sanctuary"));
        CheckAmbient(true,TEXT("Sanctuary candle and portal animation advances"));
        {TSet<int32> Rows;for(const auto& Sample:AmbientFrames) if(Sample.Sprite.IsValid()) Rows.Add(Sample.Sprite->GetFlipbookRow());Check(Rows.Contains(0)&&Rows.Contains(3),TEXT("Sanctuary contains both warm fire and animated portal artwork"));}
        G->Phase=ERoguePhase::Paused;SnapshotAmbient();Advance();break;
    case 2:
        if(!Wait(.25f)||!Shot(TEXT("02-SanctuaryAnimationPaused.png"))) break;
        CheckAmbient(false,TEXT("Ambient flipbooks stop while paused"));G->Phase=ERoguePhase::Preparation;
        CheckItemArt();OpenTree(G,H,TEXT("FallenHoplite"),TEXT("Hoplite.Counterthrust"));Advance();break;
    case 3: if(!Wait(.55f)||!Shot(TEXT("03-HopliteTreeDefault.png"))) break;CheckTree(H,false);H->NotifyHitBoxClick(TEXT("TreeFit"));Advance();break;
    case 4: if(!Wait(.4f)||!Shot(TEXT("04-HopliteTreeFull.png"))) break;CheckTree(H,true);FocusTalent(H,TEXT("Hoplite.Counterthrust"));Advance();break;
    case 5: if(!Wait(.4f)||!Shot(TEXT("05-HopliteKeystone.png"))) break;OpenTree(G,H,TEXT("Hecate"),TEXT("Hecate.ArmyCommander"));Advance();break;
    case 6: if(!Wait(.5f)||!Shot(TEXT("06-HecateTreeDefault.png"))) break;CheckTree(H,false);H->NotifyHitBoxClick(TEXT("TreeFit"));Advance();break;
    case 7: if(!Wait(.4f)||!Shot(TEXT("07-HecateTreeFull.png"))) break;CheckTree(H,true);FocusTalent(H,TEXT("Hecate.UndyingHost"));Advance();break;
    case 8:
        if(!Wait(.4f)||!Shot(TEXT("08-HecateLockedKeystone.png"))) break;
        {const FString Before=InventoryFingerprint();H->NotifyHitBoxClick(TEXT("LearnTalent"));Check(!Profile->CanBuyTalent(H->SelectedTalent)&&Before==InventoryFingerprint(),TEXT("Locked keystone cannot spend or alter the unified tree"));}
        OpenTree(G,H,TEXT("Atalanta"),TEXT("Atalanta.HuntersRelay"));Advance();break;
    case 9: if(!Wait(.5f)||!Shot(TEXT("09-AtalantaTreeDefault.png"))) break;CheckTree(H,false);H->NotifyHitBoxClick(TEXT("TreeFit"));Advance();break;
    case 10: if(!Wait(.4f)||!Shot(TEXT("10-AtalantaTreeFull.png"))) break;CheckTree(H,true);FocusTalent(H,TEXT("Atalanta.HuntersRelay"));Advance();break;
    case 11:
        if(!Wait(.4f)||!Shot(TEXT("11-AtalantaKeystone.png"))) break;
        G->StartRun();G->MaximumEnemies=0;G->Level=15;G->Experience=0;G->ExperienceForNext=MAX_int32;
        School=0;SetupCards(G,H,School);Advance();break;
    case 12:
        if(!Wait(.9f)||!Shot(FString::Printf(TEXT("12-%d-%sCards.png"),School,*URogueDivinity::GetSchoolNames()[School]))) break;
        CheckCardTargets(H);
        {const FVector2D Point=H->UIOrigin+FVector2D(294,630)*H->UIScale;PC->SetMouseLocation(FMath::RoundToInt(Point.X),FMath::RoundToInt(Point.Y));}
        Advance();break;
    case 13:
        if(!H->bGiftKeyboardFocus)
        {
            if(!Wait(.2f)||!Shot(FString::Printf(TEXT("12a-%d-%sMouseHover.png"),School,*URogueDivinity::GetSchoolNames()[School]))) break;
            Check(H->GetGiftHover()==0&&H->GetGiftFocus()==0,TEXT("Mouse hover follows the full card body: ")+URogueDivinity::GetSchoolNames()[School]);
            H->GiftFocus=1;H->bGiftKeyboardFocus=true;StageTime=Elapsed;
        }
        if(!Wait(.45f)||!Shot(FString::Printf(TEXT("13-%d-%sHoverFocus.png"),School,*URogueDivinity::GetSchoolNames()[School]))) break;
        Check(H->GetGiftHover()==0&&H->GetGiftFocus()==1,TEXT("Independent mouse-hover and keyboard-focus presentation: ")+URogueDivinity::GetSchoolNames()[School]);
        if(++School<URogueDivinity::GetSchoolNames().Num()) {SetupCards(G,H,School);Stage=12;StageTime=Elapsed;break;}
        {
            // Choose a bounded worst-content fixture from the real descriptions.
            // Ordinary powers use owned max rank plus a legal quality upgrade;
            // legendary-only powers remain unowned and show their initial offer.
            const auto& Definitions=URogueDivinity::GetDefinitions();
            for(int32 I=0;I<Definitions.Num();++I) {G->BoonRanks[I]=Definitions[I].bLegendaryOnly?0:Definitions[I].MaxRank;G->BoonRarities[I]=ERogueRarity::Rare;}
            G->Hero->RefreshStats();TArray<TPair<int32,int32>> Lengths;
            for(int32 I=0;I<Definitions.Num();++I)
            {G->BoonChoices={I};G->BoonChoiceRarities={ERogueRarity::Legendary};Lengths.Emplace(I,G->Divinity->DescribeChoice(0).Len());}
            Lengths.Sort([](const auto& A,const auto& B){return A.Value>B.Value;});
            G->BoonChoices.Reset();G->BoonChoiceRarities.Reset();
            for(int32 I=0;I<FMath::Min(3,Lengths.Num());++I)
            {
                G->BoonChoices.Add(Lengths[I].Key);G->BoonChoiceRarities.Add(ERogueRarity::Legendary);
                UE_LOG(LogTemp,Display,TEXT("ROGUE LONG CARD %s description_characters=%d"),*Definitions[Lengths[I].Key].Id.ToString(),Lengths[I].Value);
            }
            H->GiftFocus=0;H->bGiftKeyboardFocus=false;PC->SetMouseLocation(8,8);
        }
        Stage=52;StageTime=Elapsed;break;
    case 14:
        if(!Wait(.3f)) break;
        {
            const int32 Before=RogueRefinementValidation::TotalRanks(G);VFXAcceptedBefore=ARogueVFXSystem::Get(this)->GetSnapshot().Accepted;
            const FVector2D Point=H->UIOrigin+FVector2D(294,630)*H->UIScale;const auto* Hit=H->GetHitBoxAtCoordinates(Point,true);
            Check(Hit&&Hit->GetName()==TEXT("Boon0"),TEXT("A card-body click resolves through the actual HUD hitbox"));
            if(Hit) H->NotifyHitBoxClick(Hit->GetName());
            Check(RogueRefinementValidation::TotalRanks(G)==Before+1&&G->BoonRank(46)==1,TEXT("One native card click grants exactly one offered gift"));
            G->BoonChoices={47,50,46};G->BoonChoiceRarities={ERogueRarity::Common,ERogueRarity::Common,ERogueRarity::Magic};G->Phase=ERoguePhase::ChoosingBoon;
            Check(!H->ChooseGift(0)&&RogueRefinementValidation::TotalRanks(G)==Before+1,TEXT("Same-frame repeated input cannot accept the queued unrendered offer"));
            G->BoonChoices.Reset();G->BoonChoiceRarities.Reset();G->Phase=ERoguePhase::Playing;
        }
        Advance();break;
    case 15:
        if(!Wait(.35f)||!Shot(TEXT("15-PassiveAcquisitionEffect.png"))) break;
        Check(ARogueVFXSystem::Get(this)->GetSnapshot().Accepted>VFXAcceptedBefore,TEXT("Native passive acquisition produces cosmetic feedback on the playing tick"));
        CheckVFXMappings();G->BoonRanks.Init(0,URogueProgression::GetBoons().Num());G->Divinity->Reset();G->Hero->RefreshStats();School=0;EmitSchoolGallery(G,School);Advance();break;
    case 16:
        if(!Wait(.06f)||!Shot(FString::Printf(TEXT("16-%d-%sEffectsA.png"),School,*URogueDivinity::GetSchoolNames()[School]))) break;
        Advance();break;
    case 17:
        if(!Shot(FString::Printf(TEXT("17-%d-%sEffectsB.png"),School,*URogueDivinity::GetSchoolNames()[School]))) break;
        Check(ARogueVFXSystem::Get(this)->GetSnapshot().FrameChanges>VFXFramesBefore,TEXT("Authored effect frames advance between gallery captures: ")+URogueDivinity::GetSchoolNames()[School]);
        Advance();break;
    case 18:
        if(!Wait(1.55f)) break;
        if(++School<URogueDivinity::GetSchoolNames().Num()) {EmitSchoolGallery(G,School);Stage=16;StageTime=Elapsed;break;}
        ARogueVFXSystem::PlayPower(this,TEXT("StolenTime"),G->Hero->GetActorLocation(),110);
        {const auto S=ARogueVFXSystem::Get(this)->GetSnapshot();VFXFramesBefore=S.FrameChanges;VFXActiveBefore=S.ActiveCount;}
        G->Phase=ERoguePhase::Paused;SnapshotAmbient();FrozenTime=G->RunTime;Advance();break;
    case 19:
        if(!Wait(.3f)||!Shot(TEXT("19-EffectsPaused.png"))) break;
        {const auto S=ARogueVFXSystem::Get(this)->GetSnapshot();Check(VFXActiveBefore>0&&S.ActiveCount==VFXActiveBefore&&S.FrameChanges==VFXFramesBefore&&G->RunTime==FrozenTime,TEXT("Paused effects preserve their active frames and world timer"));}
        CheckAmbient(false,TEXT("Level ambient fire freezes with the paused effects"));G->Phase=ERoguePhase::Playing;
        {
            bool Found=false;
            for(int32 X=-6;X<=6&&!Found;++X) for(int32 Y=-6;Y<=6&&!Found;++Y)
            {ERogueWorldSite Kind;FVector Relative;if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Relative)&&URogueExpedition::IsTrial(Kind))
                {const FVector P=FVector((X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,(Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0)+Relative;G->Hero->SetActorLocation(P);Arena->RefreshStreaming(P,true);G->Expedition->RefreshPresentation();Found=true;}}
            Check(Found,TEXT("A deterministic trial location is available for candle-marker inspection"));
        }
        Advance();break;
    case 20:
        if(!Wait(.6f)||!Shot(TEXT("20-TrialCandleMarkers.png"))) break;
        {
            int32 Markers=0;bool Valid=true;
            for(TObjectIterator<URogueArtSpriteComponent> It;It;++It) if(It->GetWorld()==GetWorld()&&It->IsRegistered()&&It->ComponentHasTag(TEXT("TrialBoundary")))
                {++Markers;Valid=Valid&&It->GetArtTexture()!=nullptr&&It->ComponentHasTag(TEXT("Candles"));}
            Check(Valid&&Markers>0&&Markers%12==0,TEXT("Trial boundaries use complete twelve-candle rings with real imported art"));
            InitialRebases=Arena->RebaseCount;
        }
        G->Hero->SetActorLocation(FVector(0,0,0));Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);G->Expedition->RefreshPresentation();
        for(int32 Index=0;Index<G->BoonRanks.Num();++Index) {G->BoonRanks[Index]=URogueDivinity::GetDefinitions()[Index].MaxRank;G->BoonRarities[Index]=URogueDivinity::GetDefinitions()[Index].bLegendaryOnly?ERogueRarity::Legendary:ERogueRarity::Rare;}
        G->Hero->RefreshStats();G->MaximumEnemies=180;G->EnemyHealthMultiplier=4;G->Experience=0;G->ExperienceForNext=MAX_int32;bStress=true;StressSpawnAt=0;Advance();break;
    case 21:
        if(Wait(6)) Shot(TEXT("21-CrowdEffects.png"));
        if(Wait(15)) Shot(TEXT("22-CrowdEffectsLate.png"));
        if(!Wait(20)) break;
        bStress=false;G->Hero->SetMoveInput(FVector2D::ZeroVector);
        Check(StressFrames>100&&MaximumEnemies>=140,TEXT("Synthetic rendered stress sustained a measured crowd"));
        {const auto S=ARogueVFXSystem::Get(this)->GetSnapshot();Check(S.PoolCount<=ARogueVFXSystem::MaximumSprites&&MaximumVFX<=ARogueVFXSystem::MaximumSprites,TEXT("Cosmetic effects remain within the 160-sprite pool during crowd combat"));}
        Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
        ReturnChunk=Arena->GetLogicalChunk(G->Hero->GetActorLocation());InitialStreamPieces=Arena->GetActivePieceCount();
        G->Hero->SetActorLocation(G->Hero->GetActorLocation()+FVector(27000,0,0));Advance();break;
    case 22:
        if(!Wait(1.f)||!Shot(TEXT("23-RebasedEffects.png"))) break;
        Check(Arena->RebaseCount>InitialRebases&&Arena->GetActiveChunkCount()<=FMath::Square(ARogueArena::StreamRadius*2+1),TEXT("Long travel rebases while retaining the bounded terrain window"));
        {
            const FVector P((ReturnChunk.X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,(ReturnChunk.Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0);
            G->Hero->SetActorLocation(P);Arena->RefreshStreaming(P,true);G->Expedition->RefreshPresentation();
            Check(Arena->GetActivePieceCount()==InitialStreamPieces,TEXT("A terrain round trip restores the exact component count without retained travel scenery"));
        }
        G->EndRun(false);G->ReturnToPreparation();G->OpenSanctuaryMenu(1);Advance();break;
    case 23:
        if(!Wait(.6f)||!Shot(TEXT("24-EquipmentAfterRun.png"))) break;
        Check(G->bInSanctuary&&Arena->GetActiveChunkCount()==0&&Arena->GetActivePieceCount()==SanctuaryPieces,TEXT("Returning clears streamed chunks and restores the original sanctuary component count"));
        Check(ARogueVFXSystem::Get(this)->GetSnapshot().ActiveCount==0,TEXT("Returning to sanctuary releases all active combat effects"));CheckItemArt();Advance();break;
    case 24: ShowEquipment(G,H,TEXT("FallenHoplite"));Advance();break;
    case 25: if(!Wait(.5f)||!Shot(TEXT("25-HopliteWeaponArt.png"))) break;CheckItemArt();ShowEquipment(G,H,TEXT("Hecate"));Advance();break;
    case 26: if(!Wait(.5f)||!Shot(TEXT("26-HecateWeaponArt.png"))) break;CheckItemArt();ShowEquipment(G,H,TEXT("Atalanta"));Advance();break;
    case 27:
        if(!Wait(.5f)||!Shot(TEXT("27-AtalantaWeaponArt.png"))) break;
        CheckItemArt();H->InventoryFilter=0;H->InventorySort=2;H->bFavoritesOnly=false;H->ItemPage=1;H->SelectInventoryItem(FGuid());H->InvalidateInventoryView();Advance();break;
    case 28:
        if(!Wait(.5f)||!Shot(TEXT("28-AccessoryArtwork.png"))) break;
        H->ItemPage=2;H->SelectInventoryItem(FGuid());Advance();break;
    case 29: if(!Wait(.5f)||!Shot(TEXT("29-AccessoryArtworkLast.png"))) break;Advance();break;
    case 30:
        G->StartRun();G->MaximumEnemies=1;G->EnemyHealthMultiplier=1;G->ExperienceForNext=MAX_int32;
        // Freeze movement and outgoing attacks for a legible diagnostic scene;
        // damage APIs and the ally's natural gameplay lifetime remain active.
        G->Hero->ReceiveDamage(G->Hero->Stats.MaxHealth*.35f);G->Hero->SetActorTickEnabled(false);
        HeroBarRatio=RogueHealthBars::VisibleRatio(G->Hero->Health,G->Hero->Stats.MaxHealth,0,0);
        {
            const FVector Position=G->Hero->GetActorLocation()+FVector(200,35,0);
            BarEnemy=G->SpawnEnemy(0,&Position);G->MaximumEnemies=0;
            if(BarEnemy.IsValid())
            {
                BarEnemy->SetActorTickEnabled(false);BarEnemy->TakeHit(BarEnemy->MaxHealth*.4f,false);
                EnemyBarRatio=RogueHealthBars::VisibleRatio(BarEnemy->Health,BarEnemy->MaxHealth,0,0);
            }
            FRogueSummonRequest Request;Request.SourceId=TEXT("RefinementHealthBars");Request.Kind=ERogueSummonKind::SkeletonWarrior;
            Request.Duration=8.f;Request.MaxHealth=100.f;Request.Damage=0;Request.MoveSpeed=0;Request.AttackInterval=10000;Request.AttackRange=0;
            Check(G->Summons->SummonBurst(Request,1)==1,TEXT("A genuine finite-lived ally is available for overhead-bar inspection"));
            for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==Request.SourceId)
            {BarAlly=Ally;Ally->SetActorLocation(G->Hero->GetActorLocation()+FVector(-200,35,0));break;}
        }
        Check(BarEnemy.IsValid()&&FMath::IsNearlyEqual(HeroBarRatio,.65f,.001f)&&FMath::IsNearlyEqual(EnemyBarRatio,.6f,.001f),TEXT("Actual damage lowers the green player and red enemy bars to their exact health ratios"));
        Advance();break;
    case 31:
        if(!Wait(.5f)||!Shot(TEXT("30-OverheadBarsBefore.png"))) break;
        if(BarAlly.IsValid())
        {
            AllyLifetimeBefore=BarAlly->GetRemainingLifetime();
            AllyBarBefore=RogueHealthBars::VisibleRatio(BarAlly->Health,BarAlly->MaxHealth,AllyLifetimeBefore,BarAlly->GetFullDuration());
        }
        Check(BarAlly.IsValid()&&BarAlly->IsActive()&&AllyBarBefore>.7f&&AllyBarBefore<=1.f,TEXT("The green temporary ally begins with a bounded readable duration bar"));
        Advance();break;
    case 32:
        if(!Wait(3.f)||!Shot(TEXT("31-OverheadBarsDurationDrain.png"))) break;
        if(BarAlly.IsValid())
            AllyBarDrained=RogueHealthBars::VisibleRatio(BarAlly->Health,BarAlly->MaxHealth,BarAlly->GetRemainingLifetime(),BarAlly->GetFullDuration());
        Check(BarAlly.IsValid()&&BarAlly->IsActive()&&BarAlly->Health==BarAlly->MaxHealth&&BarAlly->GetRemainingLifetime()<AllyLifetimeBefore&&AllyBarDrained<AllyBarBefore-.1f&&AllyBarDrained>0,
            TEXT("A healthy temporary ally's visible bar drains with real elapsed gameplay lifetime"));
        if(BarAlly.IsValid())
        {
            BarAlly->ReceiveDamage(BarAlly->MaxHealth*.85f);
            AllyBarDamaged=RogueHealthBars::VisibleRatio(BarAlly->Health,BarAlly->MaxHealth,BarAlly->GetRemainingLifetime(),BarAlly->GetFullDuration());
        }
        Check(BarAlly.IsValid()&&BarAlly->IsActive()&&FMath::IsNearlyEqual(AllyBarDamaged,.15f,.001f)&&AllyBarDamaged<AllyBarDrained,
            TEXT("Actual ally damage further reduces the same displayed lifetime-and-health bar"));
        Advance();break;
    case 33:
        if(!Wait(.35f)||!Shot(TEXT("32-OverheadBarsAfterDamage.png"))) break;
        G->Hero->SetActorTickEnabled(true);G->EndRun(false);G->ReturnToPreparation();Advance();break;
    case 34:
        G->CloseSanctuaryMenu();G->Hero->SetActorLocation(FVector(0,230,0));G->Hero->Camera->SetOrthoWidth(1030.f);
        SnapshotLobby();Advance();break;
    case 35:
        if(!Wait(.45f)||!Shot(TEXT("33-LobbyBeforeGarbageCollection.png"))) break;
        CheckLobby(TEXT("before collection"));CollectGarbage(RF_NoFlags,true);Advance();break;
    case 36:
        if(!Wait(.6f)||!Shot(TEXT("34-LobbyAfterGarbageCollection.png"))) break;
        CheckLobby(TEXT("after full garbage collection"));CheckFonts(H,TEXT("after full garbage collection"));
        LobbyVisit=0;MoveToLobbyStation(G);Advance();break;
    case 37:
        if(!Wait(.4f)||!Shot(FString::Printf(TEXT("35-%d-Lobby%s%s.png"),LobbyVisit,*RogueRefinementValidation::StationTags[LobbyVisit/2].ToString(),LobbyVisit%2==0?TEXT("North"):TEXT("South")))) break;
        CheckLobbyStation();
        if(++LobbyVisit<10) {MoveToLobbyStation(G);StageTime=Elapsed;break;}
        G->Hero->SetActorLocation(FVector(0,230,0));Advance();break;
    case 38:
        if(!Wait(.45f)||!Shot(TEXT("36-LobbyAfterCameraRoundTrip.png"))) break;
        CheckLobby(TEXT("after station camera round trips"));G->OpenSanctuaryMenu(0);Advance();break;
    case 39:
        if(!Wait(.45f)||!Shot(TEXT("37-TypographyEmbark.png"))) break;
        CheckFonts(H,TEXT("embark"));G->OpenSanctuaryMenu(4);Advance();break;
    case 40:
        if(!Wait(.45f)||!Shot(TEXT("38-TypographyCharacters.png"))) break;
        CheckFonts(H,TEXT("characters"));G->OpenSanctuaryMenu(3);Advance();break;
    case 41:
        if(!Wait(.45f)||!Shot(TEXT("39-TypographySettings.png"))) break;
        CheckFonts(H,TEXT("settings"));G->OpenSanctuaryMenu(4);H->NotifyHitBoxClick(TEXT("Character_Hecate"));
        for(const auto& Item:Profile->Inventory) if(Item.NamedId==TEXT("HecatesJudgment")) {H->SelectInventoryItem(Item.Id);break;}
        G->OpenSanctuaryMenu(5);
        {
            // Selecting in the collection does not place gear on the anvil.
            // Follow the same free TO FORGE action used by the live interface.
            const int32 BeforeObols=Profile->Obols;const FGuid ItemId=H->GetSelectedInventoryItemId();
            H->NotifyHitBoxClick(TEXT("GoForge"));
            Check(ItemId.IsValid()&&H->AnvilItemId==ItemId&&Profile->Obols==BeforeObols&&!Profile->HasPendingReroll(),
                TEXT("Native TO FORGE action places the typography item on the anvil without charging"));
        }
        H->CraftAffix=0;H->CraftPoolPage=0;H->bCraftPoolOpen=true;Advance();break;
    case 42:
        if(!Wait(.45f)||!Shot(TEXT("40-TypographyForgePool.png"))) break;
        CheckFonts(H,TEXT("forge outcomes"));
        {
            const int32 Index=Profile->FindItemIndex(H->AnvilItemId),Cost=Profile->GetRerollCost(Index),BeforeObols=Profile->Obols;
            Check(H->GetHitBoxWithName(TEXT("BeginReroll"))!=nullptr&&Profile->GetRerollLockReason(Index,H->CraftAffix).IsEmpty(),
                TEXT("Typography forge fixture exposes its eligible native payment control"));
            H->NotifyHitBoxClick(TEXT("BeginReroll"));
            const auto& Pending=Profile->GetPendingReroll();
            Check(Profile->HasPendingReroll()&&Cost>0&&Profile->Obols==BeforeObols-Cost&&Pending.ItemId==H->AnvilItemId&&Pending.PaidCost==Cost,
                TEXT("Native forge payment opens the typography choice fixture"));
        }
        Advance();break;
    case 43:
        if(!Wait(.45f)||!Shot(TEXT("41-TypographyForgeChoice.png"))) break;
        CheckFonts(H,TEXT("forge choice"));H->NotifyHitBoxClick(TEXT("KeepOldRoll"));
        Check(!Profile->HasPendingReroll(),TEXT("The staged forge choice resolves through its ordinary action"));
        G->StartRun();G->MaximumEnemies=0;G->ExperienceForNext=MAX_int32;
        for(int32 Index:{36,37,38,40,44,45}) {G->BoonRanks[Index]=URogueDivinity::GetDefinitions()[Index].MaxRank;G->BoonRarities[Index]=ERogueRarity::Legendary;}
        G->Hero->RefreshStats();G->ToggleRunOverview();H->RunOverviewTab=0;H->OverviewSchool=6;H->OverviewPowerPage=0;Advance();break;
    case 44:
        if(!Wait(.45f)||!Shot(TEXT("42-TypographyRunPowers.png"))) break;
        CheckFonts(H,TEXT("run powers"));H->NotifyHitBoxClick(TEXT("OverviewTab1"));Advance();break;
    case 45:
        if(!Wait(.45f)||!Shot(TEXT("43-TypographyRunEquipment.png"))) break;
        CheckFonts(H,TEXT("run equipment"));H->NotifyHitBoxClick(TEXT("OverviewTab2"));Advance();break;
    case 46:
        if(!Wait(.45f)||!Shot(TEXT("44-TypographyRunTalents.png"))) break;
        CheckFonts(H,TEXT("run talents"));G->ToggleRunOverview();G->TogglePause();Advance();break;
    case 47:
        if(!Wait(.45f)||!Shot(TEXT("45-TypographyPause.png"))) break;
        CheckFonts(H,TEXT("pause"));H->NotifyHitBoxClick(TEXT("PauseSettings"));Advance();break;
    case 48:
        if(!Wait(.45f)||!Shot(TEXT("46-TypographyPauseSettings.png"))) break;
        CheckFonts(H,TEXT("pause settings"));H->NotifyHitBoxClick(TEXT("BackPauseSettings"));G->TogglePause();
        {
            ERogueWorldSite Kind;FVector Relative;const FIntPoint Key(1,0);
            if(URogueExpedition::DescribeSite(Key,Kind,Relative))
            {
                const FVector Position((Key.X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize+Relative.X,(Key.Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize+Relative.Y,0);
                G->Hero->SetActorLocation(Position);Arena->RefreshStreaming(Position,true);G->Expedition->RefreshPresentation();G->InteractWorld();
            }
        }
        Advance();break;
    case 49:
        if(!Wait(.45f)||!Shot(TEXT("47-TypographyWorldOffering.png"))) break;
        CheckFonts(H,TEXT("world offering"));Check(G->Phase==ERoguePhase::Interacting,TEXT("The typography offering is an actual native interaction"));
        G->CancelWorldInteraction();
        {FRandomStream Random(417);for(FName Id:{FName(TEXT("HecatesJudgment")),FName(TEXT("ArtemisLastLight")),FName(TEXT("AegisOfDawn")),FName(TEXT("EmberOfHecate"))}) G->CollectItem(Profile->GenerateNamedItem(Random,8,Id));}
        G->EndRun(false);Advance();break;
    case 50:
        if(!Wait(.45f)||!Shot(TEXT("48-TypographyResults.png"))) break;
        CheckFonts(H,TEXT("results"));G->ReturnToPreparation();Advance();break;
    case 51: if(Elapsed>=62&&Wait(.4f)) Finish();break;
    case 52:
        if(!Wait(.45f)||!Shot(TEXT("14-LongestAuthoritativeDescriptions.png"))) break;
        CheckCardTargets(H);
        G->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());G->BoonRarities.Init(ERogueRarity::Common,G->BoonRanks.Num());G->Divinity->Reset();G->Hero->RefreshStats();
        G->BoonChoices={46,47,50};G->BoonChoiceRarities={ERogueRarity::Common,ERogueRarity::Magic,ERogueRarity::Rare};G->Phase=ERoguePhase::ChoosingBoon;
        Stage=14;StageTime=Elapsed;break;
    }
}
