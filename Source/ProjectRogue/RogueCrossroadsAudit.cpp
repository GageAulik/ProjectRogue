#include "RogueCrossroadsAudit.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueLobbyLayout.h"
#include "RogueDivinity.h"
#include "RogueRimeWardVisual.h"
#include "RogueExpedition.h"
#include "RogueWorldInteraction.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueQuests.h"
#include "RogueShrineCatalog.h"
#include "RogueDealer.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueAudio.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace
{
    FString Json(FString Text)
    {
        Text.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Text.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Text.ReplaceInline(TEXT("\n"),TEXT("\\n"));Text.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Text+TEXT("\"");
    }
    int32 Width(int32 Pass){return Pass==0?1600:1920;}
    int32 Height(int32 Pass){return Pass==0?900:1080;}
    float Reading(int32 Pass){return Pass==2?1.2f:1.f;}
}

bool URogueCrossroadsAudit::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueCrossroadsAudit"));
}
bool URogueCrossroadsAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueCrossroadsAudit::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE CROSSROADS AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}

void URogueCrossroadsAudit::Freeze()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);
        for(auto* Sprite:Sprites)Sprite->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);
        for(auto* Sprite:Art)Sprite->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}

void URogueCrossroadsAudit::Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings)
{
    const FScene& Entry=Scenes[Scene];
    if(Scene==0)
    {
        Settings->SetInterfaceScale(Reading(Pass));
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
            PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),Width(Pass),Height(Pass)),false);
    }
    Settings->SetCombatEffectsScale(.45f);
    if(Game->Phase==ERoguePhase::Interacting)Game->CancelWorldInteraction();
    if(Game->Phase==ERoguePhase::Paused)Game->TogglePause();
    if(Game->Phase==ERoguePhase::Playing||Game->Phase==ERoguePhase::ChoosingBoon)Game->EndRun(false);
    Game->ReturnToPreparation();Game->Progression->SelectCharacter(TEXT("Hecate"));
    Game->Hero->ResetForRun();Game->AnnouncementRemaining=0.f;
    HUD->ClearKeywordInspection();HUD->bConfirmRespec=false;
    if(Entry.Kind==0)
    {
        const bool bDealer=Entry.Index==1;
        Game->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(bDealer?7:8));Game->CloseSanctuaryMenu();Game->RefreshInteractionFocus();
        FRogueInteractionPrompt Prompt;
        const FName Target=bDealer?FName(TEXT("Dealer")):FName(TEXT("Quests"));
        Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==Target,
            bDealer?TEXT("The world dealer has a usable trade prompt"):TEXT("The achievement mirror offers the account-progress journal"));
        FVector VisualAnchor=FVector::ZeroVector;bool FoundAnchor=false;
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)FoundAnchor|=It->GetSceneryWorldAnchor(Target,VisualAnchor);
        Check(FoundAnchor&&!VisualAnchor.ContainsNaN(),TEXT("The station prompt is anchored to its production world art: ")+Target.ToString());
    }
    else if(Entry.Kind==1)
    {
        Game->OpenSanctuaryMenu(Entry.Index);
        Check(Game->bSanctuaryMenuOpen&&HUD->GetPreparationTab()==Entry.Index,TEXT("Public sanctuary action selects tab ")+FString::FromInt(Entry.Index));
        if(Entry.Index==1||Entry.Index==5)
        {
            HUD->InspectedCharacterId=TEXT("Hecate");HUD->RefreshEquipmentView();
            HUD->InventoryFilter=HUD->InventoryRarity=HUD->InventorySort=HUD->ItemPage=0;
            HUD->bFavoritesOnly=false;HUD->InvalidateInventoryView();
            const auto* Item=Game->Progression->Inventory.FindByPredicate([](const FRogueItem& Gear){return Gear.NamedId==TEXT("HecatesJudgment");});
            Check(Item!=nullptr,TEXT("The populated equipment fixture contains Hecate's named staff"));
            if(Item)
            {
                HUD->SelectInventoryItem(Item->Id);
                if(Entry.Index==5)
                {
                    const int32 Before=Game->Progression->Obols;
                    Check(HUD->PlaceOnAnvil(Item->Id)&&HUD->AnvilItemId==Item->Id&&HUD->CraftAffix>=0&&
                        Game->Progression->Obols==Before&&!Game->Progression->HasAnyPendingReroll(),
                        TEXT("Forge displays a real named item and modifier list without purchasing a reroll"));
                }
            }
            Check(Game->Progression->Inventory.Num()>=24,TEXT("Equipment and Forge review use a populated shared collection"));
        }
        if(Entry.Index==9){HUD->QuestCategory=0;HUD->QuestPage=0;HUD->SelectedQuest=TEXT("Shores.FirstFifty");}
        if(Entry.Index==8)
        {
            Game->Progression->EnsureDealerStock();
            Check(Game->Progression->GetDealerStock().Offers.Num()==6,TEXT("Dealer displays six real generated offers"));
        }
    }
    else if(Entry.Kind==2)
    {
        Game->OpenSanctuaryMenu(9);HUD->QuestCategory=Entry.Index;HUD->QuestPage=0;HUD->SelectedQuest=NAME_None;
        Check(RogueQuests::Category(Entry.Index).Num()>0,TEXT("A separate character storyboard exists: ")+FString::FromInt(Entry.Index));
    }
    else if(Entry.Kind==3)
    {
        Game->StartRun();Game->Hero->SetActorLocation(FVector(0,160,0));
        Game->Hero->Health=Game->Hero->Stats.MaxHealth;
        const int32 Ward=URogueDivinity::FindPower(TEXT("RimeWard"));Game->BoonRanks[Ward]=1;
        Game->Divinity->Tick(Game->Divinity->GetRimeWardRechargeDuration()+.01f);
        auto* Visual=Game->Divinity->GetRimeWardVisual();
        Check(Visual&&Visual->GetPresentation().bBubbleVisible,TEXT("The real charged ward owns a visible pixel bubble"));
        if(Visual)
        {
            Visual->Tick(Entry.Index==0?.08f:.6f);
            if(Entry.Index==2){Settings->SetCombatEffectsScale(0.f);Visual->Synchronize();}
            if(Entry.Index==3)
            {
                const float Before=Game->Hero->Health;
                Game->Hero->ReceiveDamage(500.f,TEXT("Audit.RimeWard"));Visual->Tick(.09f);
                const auto State=Visual->GetPresentation();
                Check(Game->Hero->Health==Before&&State.Shatters==1&&!State.bBubbleVisible&&State.VisibleFragments>0,
                    TEXT("An actual absorbed hit shows shards and removes protection art"));
            }
            else
            {
                const auto State=Visual->GetPresentation();
                Check(State.bBubbleVisible&&State.Formations==1&&State.Shatters==0,TEXT("Formation and idle never masquerade as a hit"));
                if(Entry.Index==2)Check(State.DetailStrength==0.f&&State.bBubbleVisible,TEXT("Real zero-effects preference preserves the essential ward outline"));
            }
        }
    }
    else if(Entry.Kind==4||Entry.Kind==5)
    {
        Game->StartRun();Game->Hero->Health=Entry.Kind==4&&Entry.Index==0?10.f:70.f;
        ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        ERogueWorldSite Kind;FVector Relative;const FIntPoint Key(-1,0);
        if(Arena&&URogueExpedition::DescribeSite(Key,Kind,Relative))
        {
            Game->Hero->SetActorLocation(FVector(double(Key.X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
                double(Key.Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0)+Relative);
            Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);Game->Expedition->RefreshPresentation();
            auto* Tree=Game->Expedition->GetFocusedSite();
            Check(Tree&&Tree->Kind==ERogueWorldSite::FruitTree&&Tree->IsUsingImportedBody()&&Tree->HasVisibleBody(),TEXT("The Fruit Tree is a real in-level illustrated site"));
            if(Entry.Kind==5)
            {
                if(Tree)Game->Hero->SetActorLocation(Tree->GetActorLocation()+FVector(70,0,0));
                Game->RefreshInteractionFocus();FRogueInteractionPrompt Prompt;
                Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("Site_-1_0")&&!Prompt.WorldAnchor.ContainsNaN(),
                    TEXT("The world Fruit Tree has a usable anchored interaction prompt"));
                Check(Tree&&FMath::IsNearlyEqual(Tree->GetActorLocation().Z,Game->Hero->GetActorLocation().Z,.01),
                    TEXT("Fruit Tree art and player use the same logical ground plane"));
            }
            else Game->InteractWorld();
        }
        if(Entry.Kind==4)
        {
            const auto Choices=Game->GetRunInteractionChoices();
            Check(Game->HasRunInteractionChoice()&&Choices.Num()==2,TEXT("Fruit interaction opens its two production offerings"));
            if(Choices.Num()==2)Check(Choices[0].bAvailable==(Entry.Index==1)&&Choices[1].bAvailable,TEXT("Fruit choice availability reflects actual health"));
        }
        else Check(Game->Phase==ERoguePhase::Playing&&!Game->HasRunInteractionChoice(),TEXT("World Fruit capture leaves its illustrated body and prompt unobscured"));
    }
    else if(Entry.Kind==6)
    {
        Game->StartRun();Game->Hero->Health=Game->Hero->Stats.MaxHealth;
        ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        const ERogueWorldSite Wanted=Entry.Index==0?ERogueWorldSite::Shrine:Entry.Index==1?ERogueWorldSite::CursedAltar:ERogueWorldSite::BurialTrial;
        bool Opened=false;
        // Discover the real deterministic site through its public description and
        // streaming APIs. No site, offering or combat state is injected privately.
        for(int32 Radius=0;Radius<=18&&!Opened;++Radius)
            for(int32 X=-Radius;X<=Radius&&!Opened;++X)
                for(int32 Y=-Radius;Y<=Radius&&!Opened;++Y)
                {
                    if(FMath::Max(FMath::Abs(X),FMath::Abs(Y))!=Radius)continue;
                    ERogueWorldSite Kind;FVector Relative;const FIntPoint Key(X,Y);
                    if(!Arena||!URogueExpedition::DescribeSite(Key,Kind,Relative)||Kind!=Wanted)continue;
                    if(Entry.Index==0&&!RogueShrines::Offerings(Key).Contains(int32(ERogueShrineGift::CharonTithe)))continue;
                    Game->Hero->SetActorLocation(FVector(double(Key.X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
                        double(Key.Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0)+Relative);
                    Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);Game->Expedition->RefreshPresentation();
                    auto* Site=Game->Expedition->GetFocusedSite();if(!Site||Site->Kind!=Wanted)continue;
                    Game->InteractWorld();Opened=Game->HasRunInteractionChoice();
                }
        Check(Opened,TEXT("The real Life-cost site opens through its production interaction: ")+Entry.Name);
        const auto Choices=Game->GetRunInteractionChoices();
        const int32 ChoiceId=Entry.Index==0?int32(ERogueShrineGift::CharonTithe):0;
        const auto* Offering=Choices.FindByPredicate([ChoiceId](const FRogueWorldChoice& Choice){return Choice.ChoiceId==ChoiceId;});
        Check(Offering&&Offering->bAvailable,TEXT("The Life-cost offering is usable with the fixture's actual current Life: ")+Entry.Name);
    }
    Game->AnnouncementRemaining=0.f;Freeze();
    PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;
}

bool URogueCrossroadsAudit::Click(ARogueHUD* HUD,FName Name,FVector2D Within)
{
    const FHUDHitBox* Box=HUD->GetHitBoxWithName(Name);
    if(!Box){Check(false,TEXT("Rendered control exists: ")+Name.ToString());return false;}
    FBox2D Bounds(ForceInit);
    for(float Y=15;Y<890;Y+=5)for(float X=15;X<1425;X+=5)
        if(Box->Contains(HUD->UIOrigin+FVector2D(X,Y)*HUD->UIScale))Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid){Check(false,TEXT("Control has a visible interior: ")+Name.ToString());return false;}
    const FVector2D Logical=Bounds.Min+Bounds.GetSize()*Within,Pixel=HUD->UIOrigin+Logical*HUD->UIScale;
    const FHUDHitBox* Hit=HUD->GetHitBoxAtCoordinates(Pixel,true);
    const bool Match=Hit&&Hit->GetName()==Name;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
    HUD->Pointer=Logical;
    const bool Dispatched=HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    Check(Match&&Dispatched,TEXT("Actual screen-coordinate click reaches ")+Name.ToString());return Match&&Dispatched;
}

void URogueCrossroadsAudit::Capture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    CurrentShot=FString::Printf(TEXT("%dx%d-Text%d-%s.png"),Width(Pass),Height(Pass),FMath::RoundToInt(Reading(Pass)*100),*Scenes[Scene].Name);
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;if(PC)PC->GetViewportSize(W,H);
    Check(W==Width(Pass)&&H==Height(Pass),TEXT("Requested viewport is active: ")+CurrentShot);
    Check(HUD->GetTextOverflowCount()==0,TEXT("Text stays within its assigned bounds: ")+CurrentShot);
    Check(FMath::IsNearlyEqual(HUD->ReadingScale,Reading(Pass)),TEXT("Requested text scale is active: ")+CurrentShot);
    const FVector2D End=HUD->UIOrigin+FVector2D(1440,900)*HUD->UIScale;
    Check(HUD->UIOrigin.X>=-.5f&&HUD->UIOrigin.Y>=-.5f&&End.X<=W+.5f&&End.Y<=H+.5f,TEXT("The complete interface fits the viewport: ")+CurrentShot);
    const auto& Entry=Scenes[Scene];
    if((Entry.Kind==1&&Entry.Index==9)||Entry.Kind==2)
    {
        const auto IDs=RogueQuests::Category(HUD->QuestCategory);bool Fits=true;
        for(int32 Index=0;Index<FMath::Min(7,IDs.Num());++Index)
        {
            const auto* Box=HUD->GetHitBoxWithName(FName(*(TEXT("QuestNode_")+IDs[Index].ToString())));
            Fits&=Box&&Box->Contains(HUD->UIOrigin+FVector2D(158+Index*66,360)*HUD->UIScale);
        }
        Check(Fits&&HUD->QuestPage==0,TEXT("Revised quest board has seven reachable columns on its first page"));
    }
    if((Entry.Kind==1&&Entry.Index!=2)||Entry.Kind==2||Entry.Kind==4)
        Check(HUD->MenuSceneMaterials.Num()==8&&HUD->MenuTheme!=INDEX_NONE,TEXT("Production illustrated menu material is active: ")+CurrentShot);
    if(Entry.Kind==4)
    {
        Check(HUD->GetHitBoxWithName(TEXT("WorldChoice1"))!=nullptr,TEXT("The free Fruit offering has a clickable pane"));
        if(Entry.Index==0)Check(HUD->GetHitBoxWithName(TEXT("WorldChoice0"))==nullptr,TEXT("An unaffordable sacrifice has no active hitbox"));
        else
        {
            const auto* Box=HUD->GetHitBoxWithName(TEXT("WorldChoice0"));
            bool FullPane=Box!=nullptr;
            for(const FVector2D Point:{FVector2D(350,370),FVector2D(1089,370),FVector2D(350,482),FVector2D(1089,482)})
                FullPane&=Box&&Box->Contains(HUD->UIOrigin+Point*HUD->UIScale);
            Check(FullPane,TEXT("The entire first offering pane is clickable, including all four interior corners"));
        }
    }
    if(Entry.Kind==4||Entry.Kind==6)
    {
        const auto Choices=Game->GetRunInteractionChoices();
        for(const auto& Choice:Choices)
            OfferingRecords.Add(FString::Printf(TEXT("{\"capture\":%s,\"choice_id\":%d,\"title\":%s,\"description\":%s,\"cost\":%s,\"available\":%s}"),
                *Json(CurrentShot),Choice.ChoiceId,*Json(Choice.Title),*Json(Choice.Description),*Json(Choice.CostText),Choice.bAvailable?TEXT("true"):TEXT("false")));
    }
    Shots.Add(CurrentShot);FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);
    ShotAt=FPlatformTime::Seconds();bShot=true;
}

void URogueCrossroadsAudit::AfterCapture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    const auto& Entry=Scenes[Scene];
    if(Entry.Kind==1&&Entry.Index==8)
    {
        auto* Profile=Game->Progression.Get();
        const auto& Stock=Profile->GetDealerStock();
        const int32 Index=Stock.Offers.IndexOfByPredicate([](const FRogueDealerOffer& Offer){return !Offer.bSold;});
        Check(Index!=INDEX_NONE,TEXT("The actual dealer has an unsold offer for the purchase check"));
        if(Index!=INDEX_NONE)
        {
            const auto Offer=Stock.Offers[Index];const FGuid Rotation=Stock.RotationId;
            const int32 Obols=Profile->Obols,Items=Profile->Inventory.Num();
            const FName Buy(*FString::Printf(TEXT("DealerBuy_%d"),Index));
            if(Click(HUD,Buy))
            {
                Check(Profile->Obols==Obols-Offer.Price&&Profile->Inventory.Num()==Items+1&&
                    Profile->FindItemIndex(Offer.Item.Id)!=INDEX_NONE&&Profile->GetDealerStock().Offers[Index].bSold,
                    TEXT("A real dealer Buy click deducts the quoted obols, grants the exact item, and marks it sold"));
                // The same rendered hitbox still exists until the next draw. This is
                // an actual rapid second click, exercising the production sold guard.
                Click(HUD,Buy);
                Check(Profile->Obols==Obols-Offer.Price&&Profile->Inventory.Num()==Items+1&&
                    Profile->GetDealerStock().RotationId==Rotation&&Profile->GetDealerStock().Offers[Index].bSold,
                    TEXT("A rapid second dealer click cannot duplicate the item, charge again, or rotate stock"));
            }
        }
    }
    if(Entry.Kind==4&&Entry.Index==1)
    {
        const float Before=Game->Hero->Health;const int32 BeforeLevel=Game->Level;
        if(Click(HUD,TEXT("WorldChoice0"),FVector2D(.08,.88)))
        {
            Check(Game->Hero->Health==Before-10.f&&Game->Phase==ERoguePhase::ChoosingBoon,TEXT("A click near the pane edge applies the real sacrifice and starts its blessing sequence"));
            int32 Count=0;while(Game->Phase==ERoguePhase::ChoosingBoon&&Count<4){Game->ChooseBoon(0);++Count;}
            Check(Count==1&&Game->Level==BeforeLevel+1,TEXT("Rendered Fruit choice resolves exactly one run level"));
        }
    }
}

void URogueCrossroadsAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    Check(Shots.Num()==Scenes.Num()*3,TEXT("Every scene completed at both resolutions and enlarged text"));
    for(const auto& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Rendered image exists: ")+Shot);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"fixture\":\"Explicit unattended transient profile; production menu and world interactions; actor motion frozen for readable captures\",\"checks\":["),*Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Shots[I]);}
    Report+=TEXT("],\"offering_text\":[")+FString::Join(OfferingRecords,TEXT(","))+TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE CROSSROADS AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueCrossroadsAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>240){Check(false,TEXT("Crossroads rendered review completes within four minutes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!HUD||!Settings||!Game->Progression||!Game->Hero||Now-Started<4.f)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueCrossroadsLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Crossroads")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Review cannot read or write the player's profile or preferences"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->Progression->Obols=10000;
        // Seed actual generated items solely in this isolated review profile. Keep
        // starter identities and every character's loadout intact as the gallery grows.
        auto* Profile=Game->Progression.Get();
        for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
            Check(Profile->SelectCharacter(Character),TEXT("The review initializes a real shared-loadout character: ")+Character.ToString());
        Profile->SelectCharacter(TEXT("Hecate"));
        FRandomStream GearRandom(13092026);
        const FName LoadoutBases[]={TEXT("BronzeCuirass"),TEXT("BronzeGreaves"),TEXT("GorgonCharm"),
            TEXT("BronzeWarBelt"),TEXT("BronzeGauntlets"),TEXT("SignetOfValor"),TEXT("MoonstoneRing"),TEXT("OracleHood")};
        TSet<FName> Missing;for(FName Base:LoadoutBases)Missing.Add(Base);
        TSet<FName> Bases;for(const auto& Item:Profile->Inventory)Bases.Add(Item.BaseId);
        TMap<FName,FGuid> LoadoutItems;
        for(int32 Attempt=0;Attempt<4096&&!Missing.IsEmpty();++Attempt)
        {
            FRogueItem Item=Profile->GenerateItem(GearRandom,8+Attempt%9,ERogueRarity::Rare);
            if(Item.NamedId.IsNone()&&Missing.Contains(Item.BaseId))
            {
                Missing.Remove(Item.BaseId);Bases.Add(Item.BaseId);LoadoutItems.Add(Item.BaseId,Item.Id);Profile->Inventory.Add(MoveTemp(Item));
            }
        }
        Check(Missing.IsEmpty(),TEXT("Real loot generation supplies armor, boots, amulet, belt, gloves and two distinct rings"));
        for(int32 Attempt=0;Attempt<4096&&Profile->Inventory.Num()<20;++Attempt)
        {
            FRogueItem Item=Profile->GenerateItem(GearRandom,3+Attempt%18,Attempt%3==0?ERogueRarity::Magic:ERogueRarity::Rare);
            if(Item.NamedId.IsNone()&&!Bases.Contains(Item.BaseId)){Bases.Add(Item.BaseId);Profile->Inventory.Add(MoveTemp(Item));}
        }
        for(FName Named:{FName(TEXT("HecatesJudgment")),FName(TEXT("StyxThorn")),FName(TEXT("Moonstring")),FName(TEXT("Earthsplitter"))})
        {
            FRogueItem Item=Profile->GenerateNamedItem(GearRandom,16,Named);
            Check(Item.Id.IsValid()&&Item.NamedId==Named,TEXT("The review uses a real named item definition: ")+Named.ToString());
            if(Named==TEXT("HecatesJudgment"))LoadoutItems.Add(Named,Item.Id);
            Profile->Inventory.Add(MoveTemp(Item));
        }
        Check(Profile->Inventory.Num()>=24&&Profile->Inventory.Num()<=28,TEXT("The shared review collection contains approximately two dozen diverse items"));
        Check(Profile->EquipCharacterItem(TEXT("Hecate"),LoadoutItems.FindRef(TEXT("HecatesJudgment")),0),TEXT("Hecate equips the actual named staff through normal compatibility rules"));
        for(int32 I=0;I<UE_ARRAY_COUNT(LoadoutBases);++I)
            Check(Profile->EquipCharacterItem(TEXT("Hecate"),LoadoutItems.FindRef(LoadoutBases[I]),I+1),
                TEXT("Hecate equips the matching armor/accessory slot: ")+LoadoutBases[I].ToString());
        for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
        {
            const auto* View=Profile->CreateCharacterView(Character);
            Check(View&&View->Inventory.Num()==Profile->Inventory.Num(),TEXT("Seeded equipment remains shared for ")+Character.ToString());
        }
        Check(Profile->GetPrimaryWeapon()==ERogueWeapon::Staff&&Profile->Equipped.Num()==9&&
            !Profile->Equipped.Contains(FGuid()),TEXT("The inspected Hecate loadout has all nine compatible slots occupied"));
        for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
        {
            FRogueQuestRunSnapshot Snapshot;Snapshot.RunId=FGuid::NewGuid();Snapshot.MapId=TEXT("ShoresOfStyx");Snapshot.CharacterId=Character;
            Snapshot.Set(ERogueQuestMetric::Descents,1);Snapshot.Set(ERogueQuestMetric::Kills,160);Snapshot.Set(ERogueQuestMetric::PowerDamage,4000);
            Game->Progression->RecordQuestProgress(Snapshot,true);
        }
        Game->Progression->EnsureDealerStock();Settings->SetCameraShakeScale(0.f);
        Scenes.Add({TEXT("00-Quest-Pedestal"),0,0});
        const TCHAR* Menus[]={TEXT("Embark"),TEXT("Equipment"),TEXT("Talents"),TEXT("Options"),TEXT("Characters"),TEXT("Forge"),TEXT("Difficulty"),TEXT("Blessing-Upgrades"),TEXT("Dealer"),TEXT("Chapter-I-Quests")};
        for(int32 I=0;I<10;++I)Scenes.Add({FString::Printf(TEXT("%02d-%s"),I+1,Menus[I]),1,I});
        for(int32 I=1;I<=4;++I)Scenes.Add({FString::Printf(TEXT("%02d-Character-Quests-%d"),I+10,I),2,I});
        const TCHAR* Ward[]={TEXT("Formation"),TEXT("Ready"),TEXT("Zero-Effects"),TEXT("Shatter")};
        for(int32 I=0;I<4;++I)Scenes.Add({FString::Printf(TEXT("%02d-Ward-%s"),I+15,Ward[I]),3,I});
        Scenes.Add({TEXT("19-Fruit-Insufficient-Health"),4,0});Scenes.Add({TEXT("20-Fruit-Choice"),4,1});
        Scenes.Add({TEXT("21-World-Dealer"),0,1});Scenes.Add({TEXT("22-World-Fruit-Tree"),5,0});
        Scenes.Add({TEXT("23-Charons-Tithe-Life-Cost"),6,0});Scenes.Add({TEXT("24-Cursed-Altar-Life-Cost"),6,1});
        Scenes.Add({TEXT("25-Burial-Trial-Life-Cost"),6,2});
        FString SceneFilter;
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueCrossroadsScene="),SceneFilter))
        {
            Scenes.RemoveAll([&](const FScene& Entry){return Entry.Name!=SceneFilter;});
            if(Scenes.IsEmpty()){Check(false,TEXT("Requested review scene exists: ")+SceneFilter);Finish();return;}
        }
    }
    if(!bPrepared){Prepare(Game,HUD,Settings);return;}
    if(Now-PreparedAt<.4||GFrameCounter<=PreparedFrame+3)return;
    if(!bShot){Capture(Game,HUD);return;}
    if(Now-ShotAt<.4)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024&&Now-ShotAt<5.)return;
    AfterCapture(Game,HUD);
    if(++Scene>=Scenes.Num()){Scene=0;if(++Pass>=3){Finish();return;}}
    bPrepared=false;
}
