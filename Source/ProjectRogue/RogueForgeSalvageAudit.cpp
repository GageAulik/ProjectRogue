#include "RogueForgeSalvageAudit.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace RogueForgeSalvageAudit
{
    void Input(APlayerController* PC,FKey Key,EInputEvent Event)
    {
        if(!PC||!PC->PlayerInput)return;
        PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Event==IE_Released?0.f:1.f));
        const TArray<UInputComponent*> Empty;PC->PlayerInput->ProcessInputStack(Empty,.016f,false);
    }
}

bool URogueForgeSalvageAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueForgeSalvageAudit"));}
void URogueForgeSalvageAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("FORGE SALVAGE AUDIT %s"),*Checks.Last());}
bool URogueForgeSalvageAudit::PointAt(ARogueHUD* HUD,FVector2D Position)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC)return false;
    const FVector2D Pixel=HUD->UIOrigin+Position*HUD->UIScale;HUD->Pointer=Position;
    PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
    float X=0,Y=0;return PC->GetMousePosition(X,Y)&&FVector2D::Distance(FVector2D(X,Y),Pixel)<2.f;
}
bool URogueForgeSalvageAudit::Click(ARogueHUD* HUD,FName Id,bool bHold)
{
    const FHUDHitBox* Box=HUD->GetHitBoxWithName(Id);
    if(!Box){Check(false,TEXT("Rendered control exists: ")+Id.ToString());return false;}
    FBox2D Bounds(ForceInit);
    for(float Y=0;Y<900;Y+=6)for(float X=0;X<1440;X+=6)
        if(Box->Contains(HUD->UIOrigin+FVector2D(X,Y)*HUD->UIScale))Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid){Check(false,TEXT("Control has a visible interior: ")+Id.ToString());return false;}
    FVector2D Center=Bounds.GetCenter();float Best=MAX_flt;bool Found=false;
    for(float Y=Bounds.Min.Y;Y<=Bounds.Max.Y;Y+=6)for(float X=Bounds.Min.X;X<=Bounds.Max.X;X+=6)
    {
        const FVector2D P(X,Y);const auto* Hit=HUD->GetHitBoxAtCoordinates(HUD->UIOrigin+P*HUD->UIScale,true);
        const float Distance=FVector2D::DistSquared(P,Bounds.GetCenter());
        if(Hit&&Hit->GetName()==Id&&Distance<Best){Center=P;Best=Distance;Found=true;}
    }
    const bool Correct=Found&&PointAt(HUD,Center);
    if(!Correct){Check(false,TEXT("Control receives the native pointer: ")+Id.ToString());return false;}
    const FVector2D Pixel=HUD->UIOrigin+Center*HUD->UIScale;
    if(bHold)RogueForgeSalvageAudit::Input(UGameplayStatics::GetPlayerController(this,0),EKeys::LeftMouseButton,IE_Pressed);
    const bool Dispatched=HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    if(!bHold)HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    HUD->HandleGearInput(.016f);
    Check(Correct&&Dispatched,TEXT("Native screen-coordinate click: ")+Id.ToString());return Correct&&Dispatched;
}
bool URogueForgeSalvageAudit::ClickItem(ARogueHUD* HUD,const FGuid& Id,bool bHold)
{
    const auto* Region=HUD->GearRegions.FindByPredicate([&](const FRogueGearRegion& R){return R.ItemId==Id&&R.Slot==INDEX_NONE;});
    if(!Region){Check(false,TEXT("Visible target retains its exact item GUID"));return false;}
    return Click(HUD,Region->HitId,bHold);
}
void URogueForgeSalvageAudit::ReleasePointer(ARogueHUD* HUD)
{
    RogueForgeSalvageAudit::Input(UGameplayStatics::GetPlayerController(this,0),EKeys::LeftMouseButton,IE_Released);
    HUD->UpdateAndDispatchHitBoxClickEvents(HUD->UIOrigin+HUD->Pointer*HUD->UIScale,IE_Released);
    HUD->HandleGearInput(.016f);
    Check(!HUD->bSalvageClickDrain,TEXT("A real left-button release clears salvage input draining"));
}
bool URogueForgeSalvageAudit::Press(ARogueHUD* HUD,FKey Key)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC||!PC->PlayerInput)return false;
    RogueForgeSalvageAudit::Input(PC,Key,IE_Pressed);const bool Pressed=PC->WasInputKeyJustPressed(Key);HUD->HandleGearInput(.016f);
    RogueForgeSalvageAudit::Input(PC,Key,IE_Released);HUD->HandleGearInput(.016f);
    Check(Pressed,TEXT("Processed native input: ")+Key.ToString());return Pressed;
}
void URogueForgeSalvageAudit::Focus(ARogueHUD* HUD,const FGuid& Id)
{HUD->SelectInventoryItem(Id);PointAt(HUD,FVector2D(800,80));HUD->HandleGearInput(.016f);}

void URogueForgeSalvageAudit::Seed(ARogueGameMode* Game,ARogueHUD* HUD)
{
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->Progression=Profile;Profile->Obols=200000;
    Check(Profile->SelectCharacter(TEXT("Hecate")),TEXT("Fixture initializes another real character loadout"));OtherEquipped=Profile->Equipped[0];
    Check(Profile->SelectCharacter(TEXT("FallenHoplite")),TEXT("Fixture returns the played character without discarding the other loadout"));
    FRandomStream Random(94711);
    auto Add=[&](ERogueRarity Rarity,int32 Slot=INDEX_NONE)
    {
        for(int32 Attempt=0;Attempt<2000;++Attempt)
        {
            FRogueItem Item=Profile->GenerateItem(Random,9,Rarity);
            if(Item.Rarity!=Rarity||(Slot!=INDEX_NONE&&int32(Item.Slot)!=Slot))continue;
            const FGuid Id=Item.Id;Profile->Inventory.Add(MoveTemp(Item));return Id;
        }
        Check(false,TEXT("Seeded item generation finds requested rarity and slot"));return FGuid();
    };
    for(int32 I=0;I<48;++I)Add(ERogueRarity::Magic,int32(ERogueSlot::Boots));
    for(int32 I=0;I<12;++I)Add(ERogueRarity::Rare,int32(ERogueSlot::Armor));
    Common=Add(ERogueRarity::Common);Magic=Add(ERogueRarity::Magic);Rare=Add(ERogueRarity::Rare);
    Locked=Add(ERogueRarity::Rare);Favorite=Add(ERogueRarity::Rare);Pending=Add(ERogueRarity::Rare);Spare=Add(ERogueRarity::Rare);
    Unique=Profile->Inventory.Add_GetRef(Profile->GenerateNamedItem(Random,9,TEXT("Moonstring"))).Id;
    Legendary=Profile->Inventory.Add_GetRef(Profile->GenerateNamedItem(Random,9,TEXT("HecatesJudgment"))).Id;
    Check(Profile->SetItemLocked(Profile->FindItemIndex(Locked),true)&&Profile->SetItemFavorite(Profile->FindItemIndex(Favorite),true),TEXT("Fixture stores genuine lock and favorite protections"));
    Check(Profile->BeginCharacterReroll(TEXT("Hecate"),Pending,0),TEXT("Another hero owns a real paid pending reforge offer"));
    // Put the owned, inactive hero's equipped item beside the other pointer probes.
    const int32 Other=Profile->FindItemIndex(OtherEquipped);
    Check(Profile->Inventory.IsValidIndex(Other),TEXT("Other hero's equipped GUID resolves in the shared collection"));
    if(Profile->Inventory.IsValidIndex(Other))
    {const FRogueItem EquippedCopy=Profile->Inventory[Other];Profile->Inventory.RemoveAt(Other);Profile->Inventory.Add(EquippedCopy);}
    Check(!Profile->IsPersistentProfile()&&Profile->Save(),TEXT("Fixture stays transient and passes normal save validation"));
    Game->Hero->RefreshStats();Game->OpenSanctuaryMenu(5);HUD->InspectedCharacterId=Profile->GetActiveCharacterId();HUD->RefreshEquipmentView();
    HUD->InventoryFilter=HUD->InventoryRarity=HUD->InventorySort=HUD->ItemPage=0;HUD->bFavoritesOnly=false;HUD->InvalidateInventoryView();HUD->SetForgeTab(0);
}

void URogueForgeSalvageAudit::Prepare(ARogueGameMode* Game,ARogueHUD* HUD)
{
    if(Stage==0)Seed(Game,HUD);
    else if(Stage==1)
    {
        Check(!HUD->GetHitBoxWithName(TEXT("GearPrevHero"))&&!HUD->GetHitBoxWithName(TEXT("GearNextHero")),TEXT("Forge has no character navigation controls"));
        Click(HUD,TEXT("ForgeSalvageTab"));
    }
    else if(Stage==2){Click(HUD,TEXT("SalvageHammer"));Check(HUD->bSalvageHammer,TEXT("Hammer arms visibly"));Focus(HUD,Rare);}
    else if(Stage>=3&&Stage<=5)
    {
        if(Stage==5)
        {
            Check(UGameplayStatics::GetPlayerController(this,0)->IsInputKeyDown(EKeys::LeftMouseButton)&&HUD->bSalvageClickDrain,TEXT("Held Common-item click remains drained across rendered frames"));
            HUD->NotifyHitBoxClick(FName(*FString::Printf(TEXT("GearItem%d"),Profile->FindItemIndex(Spare))));
            HUD->HammerSalvageItem(Spare);
            Check(Profile->Inventory.Num()==HeldCount&&Profile->Obols==HeldObols&&Profile->FindItemIndex(Spare)!=INDEX_NONE,TEXT("Holding left-click cannot destroy a second row after Common salvage"));
            ReleasePointer(HUD);
        }
        const FGuid Id=Stage==3?Rare:Stage==4?Common:Magic;const int32 Value=Profile->GetSalvageValue(Profile->FindItemIndex(Id));
        const int32 Balance=Profile->Obols;ClickItem(HUD,Id,Stage==4);
        if(Stage==4){HeldCount=Profile->Inventory.Num();HeldObols=Profile->Obols;}
        Check(Profile->FindItemIndex(Id)==INDEX_NONE&&Profile->Obols==Balance+Value&&!HUD->ConfirmSalvageItemId.IsValid(),TEXT("One intentional hammer click salvages one ordinary item without a dialog"));
        Check(HUD->bSalvageHammer&&!HUD->bGearDragging&&!HUD->bGearDragPending,TEXT("Hammer stays armed without starting an equipment drag"));
        Focus(HUD,Stage==3?Common:Stage==4?Magic:Locked);
    }
    else if(Stage==6)
    {
        const int32 Count=Profile->Inventory.Num(),Balance=Profile->Obols;
        for(const FGuid& Id:{Locked,Favorite,OtherEquipped,Pending})ClickItem(HUD,Id);
        Check(Profile->Inventory.Num()==Count&&Profile->Obols==Balance,TEXT("Hammer preserves locked, favorite, other-character-equipped and pending-reforge items"));Focus(HUD,Unique);
    }
    else if(Stage==7)
    {
        BeforeObols=Profile->Obols;BeforeCount=Profile->Inventory.Num();ClickItem(HUD,Unique);
        Check(HUD->ConfirmSalvageItemId==Unique&&Profile->Inventory.Num()==BeforeCount&&Profile->Obols==BeforeObols,TEXT("Unique gear opens a confirmation for its exact identity without deleting it"));
    }
    else if(Stage==8)
    {
        // Deliberately deliver an underlying row action while the modal is open.
        // The real handler must reject this even if input routing delivers it late.
        HUD->HandleGearClick(FString::Printf(TEXT("GearItem%d"),Profile->FindItemIndex(Spare)));
        Check(Profile->FindItemIndex(Spare)!=INDEX_NONE&&HUD->ConfirmSalvageItemId==Unique&&Profile->Obols==BeforeObols,TEXT("Confirmation consumes underlying item actions without click-through"));
        Press(HUD,EKeys::RightMouseButton);
        Check(!HUD->ConfirmSalvageItemId.IsValid()&&Profile->FindItemIndex(Unique)!=INDEX_NONE&&Profile->Obols==BeforeObols,TEXT("Right-click cancels the confirmation without salvaging or equipping"));
        Press(HUD,EKeys::Escape);Check(!HUD->bSalvageHammer,TEXT("Escape exits Hammer mode"));
    }
    else if(Stage==9){Click(HUD,TEXT("SalvageHammer"));Focus(HUD,Unique);}
    else if(Stage==10){ClickItem(HUD,Unique);ExpectedValue=Profile->GetSalvageValue(Profile->FindItemIndex(Unique));BeforeObols=Profile->Obols;}
    else if(Stage==11)
    {
        Click(HUD,TEXT("ConfirmSalvageItem"));
        Check(Profile->FindItemIndex(Unique)==INDEX_NONE&&Profile->Obols==BeforeObols+ExpectedValue,TEXT("Unique confirmation removes and pays exactly the named item"));
        const int32 Balance=Profile->Obols;HUD->HandleGearClick(TEXT("ConfirmSalvageItem"));
        Check(Profile->Obols==Balance&&Profile->FindItemIndex(Spare)!=INDEX_NONE,TEXT("A repeated confirmation cannot spend the next inventory row"));Focus(HUD,Legendary);
    }
    else if(Stage==12)
    {
        if(!HUD->bSalvageHammer)Click(HUD,TEXT("SalvageHammer"));ClickItem(HUD,Legendary);
        Check(HUD->ConfirmSalvageItemId==Legendary&&Profile->FindItemIndex(Legendary)!=INDEX_NONE,TEXT("Legendary gear also requires its own individual confirmation"));
    }
    else if(Stage==13)
    {
        Click(HUD,TEXT("CancelSalvageItem"));Press(HUD,EKeys::Escape);
        HUD->InventoryFilter=int32(ERogueSlot::Boots)+1;HUD->InventoryRarity=int32(ERogueRarity::Magic)+1;HUD->bFavoritesOnly=false;HUD->ItemPage=0;HUD->InvalidateInventoryView();
        FRogueSalvageFilter Filter;Filter.SlotFilter=int32(ERogueSlot::Boots);Filter.RarityFilter=int32(ERogueRarity::Magic);
        BulkQuote=Profile->GetSalvageQuote(Filter,ERogueSalvageBatch::All);BeforeCount=Profile->Inventory.Num();BeforeObols=Profile->Obols;
        Check(BulkQuote.CanSalvage()&&BulkQuote.ItemIds.Num()>RogueGearLayout::PerPage,TEXT("Filtered batch includes eligible Magic boots on more than one page"));
    }
    else if(Stage==14)
    {
        Click(HUD,TEXT("SalvageAll"),true);bool Removed=true;for(const FGuid& Id:BulkQuote.ItemIds)Removed&=Profile->FindItemIndex(Id)==INDEX_NONE;
        HeldCount=Profile->Inventory.Num();HeldObols=Profile->Obols;
        Check(Removed&&Profile->Inventory.Num()==BeforeCount-BulkQuote.ItemIds.Num()&&int64(Profile->Obols)==int64(BeforeObols)+BulkQuote.Obols,TEXT("Filtered Salvage All removes and pays the exact full multi-page quote"));
        Check(Profile->FindItemIndex(Legendary)!=INDEX_NONE&&Profile->FindItemIndex(Spare)!=INDEX_NONE&&Profile->FindItemIndex(Pending)!=INDEX_NONE,TEXT("Filtered bulk leaves other categories, high rarities and paid offers intact"));
    }
    else if(Stage==15)
    {
        Check(!HUD->GetHitBoxWithName(TEXT("SalvageAll")),TEXT("An empty filtered batch is disabled"));
        Check(UGameplayStatics::GetPlayerController(this,0)->IsInputKeyDown(EKeys::LeftMouseButton)&&HUD->bSalvageClickDrain,TEXT("Held bulk click remains drained across rendered frames"));
        HUD->InventoryFilter=HUD->InventoryRarity=0;HUD->InvalidateInventoryView();
        Check(Profile->GetSalvageQuote(FRogueSalvageFilter(),ERogueSalvageBatch::Rare).CanSalvage(),TEXT("The held-bulk follow-up has real eligible Rare targets"));
        HUD->NotifyHitBoxClick(TEXT("SalvageRare"));HUD->HandleSalvageClick(TEXT("SalvageRare"));
        Check(Profile->Inventory.Num()==HeldCount&&Profile->Obols==HeldObols,TEXT("Holding left-click cannot trigger a second eligible bulk operation"));ReleasePointer(HUD);
        HUD->InventoryFilter=HUD->InventoryRarity=0;HUD->bFavoritesOnly=true;HUD->InvalidateInventoryView();
    }
    else if(Stage==16)
    {
        Check(!HUD->GetHitBoxWithName(TEXT("SalvageAll"))&&!HUD->GetHitBoxWithName(TEXT("SalvageRare")),TEXT("Favorites-only filtering cannot expose destructive bulk controls"));
        HUD->InventoryFilter=HUD->InventoryRarity=0;HUD->bFavoritesOnly=false;HUD->InvalidateInventoryView();
        Click(HUD,TEXT("SalvageHammer"));Click(HUD,TEXT("ForgeReforgeTab"));
        Check(HUD->ForgeTab==0&&!HUD->bSalvageHammer&&!HUD->ConfirmSalvageItemId.IsValid(),TEXT("Leaving Salvage clears armed and confirmation state"));
    }
    else if(Stage==17)
    {
        Check(Profile->HasAnyPendingReroll(),TEXT("Other hero's paid reforge survived every salvage path"));Click(HUD,TEXT("ResumeForge"));
        Check(HUD->EquipmentView()&&HUD->EquipmentView()->HasPendingReroll()&&HUD->EquipmentView()->GetPendingReroll().ItemId==Pending&&Profile->GetActiveCharacterId()==TEXT("FallenHoplite"),TEXT("Resume opens the exact other-hero paid offer without changing the played hero"));
    }
    else if(Stage==18)
    {
        BeforeObols=Profile->Obols;Click(HUD,TEXT("KeepOldRoll"));
        Check(!Profile->HasAnyPendingReroll()&&Profile->Obols==BeforeObols&&Profile->FindItemIndex(Pending)!=INDEX_NONE,TEXT("The resumed paid offer resolves normally without another charge"));
    }
    else if(Stage==19){Click(HUD,TEXT("ForgeSalvageTab"));}
    else if(Stage==20)
    {
        Click(HUD,TEXT("SalvageHammer"));Game->CloseSanctuaryMenu();HUD->HandleGearInput(.016f);
        Check(!HUD->bSalvageHammer&&!HUD->ConfirmSalvageItemId.IsValid(),TEXT("Closing the sanctuary menu clears Hammer state"));Game->OpenSanctuaryMenu(5);HUD->SetForgeTab(1);
    }
    else if(Stage==21)
    {
        HUD->InventoryFilter=int32(ERogueSlot::Armor)+1;HUD->InventoryRarity=int32(ERogueRarity::Rare)+1;HUD->ItemPage=0;HUD->InvalidateInventoryView();
    }
    else if(Stage==22)
    {
        Check(!HUD->GetHitBoxWithName(TEXT("SalvageCommon"))&&HUD->GetHitBoxWithName(TEXT("SalvageRare")),TEXT("Rare Armor filters disable Common while retaining eligible Rare salvage"));
        const int32 Count=Profile->Inventory.Num(),Balance=Profile->Obols;HUD->HandleSalvageClick(TEXT("SalvageCommon"));
        Check(Profile->Inventory.Num()==Count&&Profile->Obols==Balance,TEXT("A stale Common action cannot bypass Rare Armor filter intersection"));
    }
    PointAt(HUD,FVector2D(800,80));HUD->HandleGearInput(.016f);bPrepared=true;PreparedAt=FPlatformTime::Seconds();
}

void URogueForgeSalvageAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered capture exists: ")+Name);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Audit never attaches a persistent player profile"));
    TSharedRef<FJsonObject> Report=MakeShared<FJsonObject>();Report->SetNumberField(TEXT("passed"),Checks.Num()-Failures);Report->SetNumberField(TEXT("failures"),Failures);
    Report->SetNumberField(TEXT("width"),Width);Report->SetNumberField(TEXT("height"),Height);
    Report->SetStringField(TEXT("fixture"),TEXT("Disposable transient account with real protected loadouts, paid reforge and native UI hitbox/key input. No player profile is modified."));
    TArray<TSharedPtr<FJsonValue>> Rows;for(const FString& Value:Checks)Rows.Add(MakeShared<FJsonValueString>(Value));Report->SetArrayField(TEXT("checks"),Rows);
    Rows.Reset();for(const FString& Value:Shots)Rows.Add(MakeShared<FJsonValueString>(Value));Report->SetArrayField(TEXT("screenshots"),Rows);
    FString Json;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueForgeSalvageAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>150){Check(false,TEXT("Audit completed within its bounded runtime"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!Game||!PC||!HUD||!Game->Hero||!Game->Progression||Now-Started<3)return;
    if(Folder.IsEmpty())
    {
        FString Label;FParse::Value(FCommandLine::Get(),TEXT("RogueForgeSalvageLabel="),Label);if(Label.IsEmpty())Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/ForgeSalvage")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile(),TEXT("Unattended startup bypasses ordinary player saves"));if(Game->Progression->IsPersistentProfile()){Finish();return;}
        PC->SetActorTickEnabled(false);Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);PC->bShowMouseCursor=true;PC->GetViewportSize(Width,Height);
        Check((Width==1920&&Height==1080)||(Width==1600&&Height==900),TEXT("Viewport is one of the two requested review sizes"));
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())Settings->SetInterfaceScale(1.f);
    }
    if(!bPrepared){Prepare(Game,HUD);return;}
    if(Now-PreparedAt<.5)return;
    static const TMap<int32,FString> Capture={{0,TEXT("01-Reforge")},{1,TEXT("02-Salvage")},{2,TEXT("03-Hammer")},{7,TEXT("04-UniqueConfirmation")},
        {12,TEXT("05-LegendaryConfirmation")},{13,TEXT("06-FilteredMultiPageBatch")},{15,TEXT("07-ProtectedFavoritesFilter")},{17,TEXT("08-OtherHeroPaidReforge")},{20,TEXT("09-CleanReopen")},{21,TEXT("10-RareArmorCommonDisabled")}};
    if(const FString* Name=Capture.Find(Stage))
    {
        if(!bShot)
        {
            Check(HUD->GetTextOverflowCount()==0,TEXT("Rendered text stays within its bounds: ")+*Name);
            Shot=*Name+TEXT(".png");Shots.Add(Shot);FScreenshotRequest::RequestScreenshot(Folder/Shot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
        }
        if(Now-ShotAt<.4||(IFileManager::Get().FileSize(*(Folder/Shot))<=1024&&Now-ShotAt<5))return;
    }
    if(++Stage>22){Finish();return;}bPrepared=false;bShot=false;
}
