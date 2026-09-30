#include "RogueScarcityVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueScarcityItems.h"
#include "RogueDealer.h"
#include "RogueScarcityArt.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"

namespace RogueScarcityReview
{
const TCHAR* Names[]={TEXT("01-Named-Items-And-Helm-References"),TEXT("02-Smaller-Equipment-On-Ground"),
    TEXT("03-Three-Exploration-Markers"),TEXT("04-Ambrosial-Spring-World"),TEXT("05-Spring-Choices"),
    TEXT("06-Spring-Choices-Large-Text"),TEXT("07-Claimed-Spring"),TEXT("08-Named-Collection"),
    TEXT("09-Equipped-Named-Helm-Tooltip"),TEXT("10-Named-Forge-Anvil"),TEXT("11-Named-Dealer-Offer"),TEXT("12-Named-Salvage-View")};
}

bool URogueScarcityVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueScarcityVisualAudit"));}
void URogueScarcityVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("SCARCITY VISUAL %s"),*Checks.Last());}

void URogueScarcityVisualAudit::Prepare(ARogueGameMode* G,ARogueHUD* HUD)
{
    G->bInSanctuary=false;G->bRunOverviewOpen=false;G->Phase=ERoguePhase::Playing;G->AnnouncementRemaining=0;
    G->Hero->Camera->SetOrthoWidth(1500);G->Hero->SetMoveInput(FVector2D::ZeroVector);
    auto* E=G->Expedition.Get();auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>();
    if(Settings){Settings->InterfaceScale=Scene==5?1.3f:1.f;Settings->CameraShakeScale=0.f;}
    if(Scene==1)
    {
        const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
        FRandomStream Random(180417);
        int32 Index=0;
        for(const auto& Item:RogueScarcityItems::Catalog())
        {
            const FVector P=Right*((Index%4-1.5f)*170.f)+Down*((Index/4-1.5f)*155.f);
            auto* Drop=GetWorld()->SpawnActor<ARoguePickup>(P,FRotator::ZeroRotator);
            Drop->InitializeEquipment(G->Progression->GenerateNamedItem(Random,8,Item.Id));
            Check(Drop->Sprite->GetSpriteWidth()==63.f&&Drop->Sprite->GetSpriteHeight()==63.f,TEXT("Named ground artwork uses half-sized 63-unit presentation: ")+Item.Id.ToString());
            Check(Drop->Halo->GetSpriteWidth()<=45.f&&Drop->RarityBadge->GetSpriteWidth()==12.f,TEXT("Ground halo and named badge scale with the smaller item: ")+Item.Id.ToString());
            ++Index;
        }
        // Center the frozen review on the full grid so all sixteen drops fit.
        G->Hero->SetActorLocation(FVector::ZeroVector);G->Hero->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
    }
    if(Scene==2)
    {
        for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)if(It->Kind==ERoguePickupKind::Equipment)It->Destroy();
        G->Hero->SetActorLocation(FVector::ZeroVector);G->Hero->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
        if(Arena.IsValid())Arena->RefreshStreaming(FVector::ZeroVector,true);
        E->RefreshPresentation();
        FVector Position;Check(E->GetScarcityMarker(Position),TEXT("An unclaimed spring has its own initial exploration marker"));
        TArray<FRoguePowerScrollMarker> Scrolls;G->PowerScrolls->GetMarkers(Scrolls);
        Check(Scrolls.Num()==2&&G->PowerScrolls->GetRecordCount()==6,TEXT("Two exploration scrolls and six scroll opportunities remain unchanged"));
    }
    if(Scene==3)
    {
        const FVector Position=E->GetScarcityObjectivePosition();
        G->Hero->SetActorLocation(Position+RogueWorldProjection::Down().GetSafeNormal2D()*145.f);
        if(Arena.IsValid())Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
        E->RefreshPresentation();
        auto* Site=E->GetScarcityObjectiveActor();
        Check(Site&&Site->IsUsingImportedBody()&&Site->Art->GetArtTexture()==RogueScarcityArt::SpringTexture(),TEXT("The real streamed spring uses its distinct imported artwork"));
        auto* Material=Site?Cast<UMaterialInstanceDynamic>(Site->Art->GetMaterial(0)):nullptr;float Grid=0,Fit=0;
        Check(Material&&Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Grid")),Grid)&&
            Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Fit")),Fit)&&Grid==64.f&&Fit==1.f,
            TEXT("Spring world art uses its explicit 64px sampler without changing the measured bounds"));
        Check(E->GetFocusedSite()==Site&&Site&&Site->IsInteractionFocused(),TEXT("Actual focused interaction prompt belongs to the spring"));
        Check(Site&&ARogueArena::IsPositionClear(Site->GetActorLocation(),30.f,G),TEXT("Spring is on reachable open ground"));
    }
    if(Scene==4||Scene==5)
    {
        E->RefreshInteractionFocus();E->Interact();
        const auto Choices=E->GetChoices();Check(Choices.Num()==2,TEXT("Actual spring interaction opens exactly two choices"));
        Check(Choices.Num()==2&&Choices[0].Description.Contains(TEXT("+1 Life"))&&Choices[1].Description.Contains(TEXT("+20")),TEXT("Choice UI describes the correct signed rewards"));
    }
    if(Scene==6)
    {
        // Reopen through the same normal focus path before selecting.
        E->RefreshInteractionFocus();E->Interact();G->Hero->Health=20.5f;E->Choose(0);
        Check(E->IsScarcityObjectiveClaimed()&&E->GetScarcityObjectiveChoice()==0,TEXT("Actual choice consumes exactly the regeneration gift"));
        Check(G->Hero->Health==20.5f,TEXT("Selecting regeneration grants no immediate healing"));
        FVector Marker;Check(!E->GetScarcityMarker(Marker),TEXT("Claimed spring removes its exploration marker"));
        Check(E->GetScarcityObjectiveActor()&&E->GetScarcityObjectiveActor()->bConsumed,TEXT("World spring is visibly marked consumed"));
    }
    if(Scene>=7)
    {
        auto* P=G->Progression.Get();
        G->Phase=ERoguePhase::Preparation;G->bInSanctuary=true;G->bRunOverviewOpen=false;
        P->SelectCharacter(TEXT("Hecate"));P->Obols=25000;G->Hero->RefreshStats();
        if(Arena.IsValid())Arena->SetSanctuary(true);
        G->Hero->SetActorLocation(FVector(0,230,0));
        HUD->ClearKeywordInspection();HUD->InspectedCharacterId=TEXT("Hecate");
        if(Scene==7)
        {
            FRandomStream Random(180418);
            for(const auto& Definition:RogueScarcityItems::Catalog())
            {
                const auto Item=P->GenerateNamedItem(Random,8,Definition.Id);const int32 Index=P->Inventory.Add(Item);
                if(Definition.Id==TEXT("ThreefoldWick")){ForgeItem=Item.Id;Check(P->EquipItem(Index),TEXT("Actual named staff equips onto Hecate"));}
                if(Definition.Id==TEXT("VeilOfEchoes")){EquippedItem=Item.Id;Check(P->EquipItem(Index),TEXT("Actual named helm equips onto Hecate"));}
                if(Definition.Id==TEXT("MourningThread"))CollectionItem=Item.Id;
            }
        }
        const int32 Tab=(Scene==9||Scene==11)?5:Scene==10?8:1;
        G->OpenSanctuaryMenu(Tab);
        HUD->PreparationTab=Tab;HUD->RefreshEquipmentView();
        HUD->InventoryFilter=HUD->InventoryRarity=HUD->InventorySort=HUD->ItemPage=0;
        HUD->bFavoritesOnly=false;HUD->InvalidateInventoryView();HUD->TooltipItemId.Invalidate();HUD->GearTooltipBounds=FBox2D(ForceInit);
        if(Scene==7)HUD->SelectInventoryItem(CollectionItem);
        if(Scene==9)
        {
            HUD->SetForgeTab(0);const int32 Before=P->Obols;
            Check(HUD->PlaceOnAnvil(ForgeItem)&&HUD->AnvilItemId==ForgeItem&&P->Obols==Before&&!P->HasAnyPendingReroll(),
                TEXT("Actual named staff appears on the reforge anvil without spending or altering it"));
        }
        if(Scene==11)HUD->SetForgeTab(1);
        if(Scene==10)
        {
            int32 OfferIndex=INDEX_NONE;
            // Search deterministic genuine dealer rotations; no forced production rarity or stock mutation.
            for(int32 Attempt=0;Attempt<2000&&OfferIndex==INDEX_NONE;++Attempt)
            {
                P->PrepareDealerRunRefresh(FGuid(180418,Attempt+1,541,974),180.f,100,true);
                OfferIndex=P->GetDealerStock().Offers.IndexOfByPredicate([](const auto& Offer){return RogueScarcityItems::ArtIndex(Offer.Item.NamedId)!=INDEX_NONE;});
            }
            Check(OfferIndex!=INDEX_NONE,TEXT("Normal dealer generation can produce one of the new named items"));
            if(OfferIndex!=INDEX_NONE)
            {
                const auto& Stock=P->GetDealerStock();HUD->DealerViewedRotation=Stock.RotationId;HUD->DealerSelectedOffer=OfferIndex;
                const auto& Definition=RogueScarcityItems::Catalog()[RogueScarcityItems::ArtIndex(Stock.Offers[OfferIndex].Item.NamedId)];
                HUD->DealerCharacterId=Definition.CharacterId;HUD->RefreshDealerView(P);
                Check(P->GetDealerPurchaseReason(OfferIndex).IsEmpty(),TEXT("The genuine named dealer offer remains normally purchasable"));
            }
        }
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(10,10);
    }
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);
}

void URogueScarcityVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Saved actual rendered screenshot: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetNumberField(TEXT("width"),Width);R->SetNumberField(TEXT("height"),Height);
    R->SetStringField(TEXT("fixture"),TEXT("Actual imported item icons, production ground pickups, streamed spring, exploration markers and normal interaction menu; isolated profile and frozen combat."));
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueScarcityVisualAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/ScarcityVisual"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueScarcityLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>100){Check(false,TEXT("Visual audit completed within its time limit"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!HUD||!G->Hero||!G->Progression||!G->Expedition||Now-Started<4)return;
    if(Scene>=UE_ARRAY_COUNT(RogueScarcityReview::Names)){Finish();return;}
    if(!bPrepared)
    {
        Check(!G->Progression->IsPersistentProfile(),TEXT("Visual review cannot alter the player's profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        if(Scene==0)
        {
            G->StartRun();PC->GetViewportSize(Width,Height);
            for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
            HUD->SampledIconCells=HUD->FallbackIconCells=0;
            HUD->SampledScarcityIconCells=HUD->FallbackScarcityIconCells=0;
            Check(RogueScarcityItems::Catalog().Num()==16,TEXT("There are exactly sixteen new named-art identities"));
        }
        Prepare(G,HUD);bPrepared=true;bShot=false;bPointerSet=false;PreparedAt=Now;return;
    }
    if(Scene==8&&!bPointerSet&&Now-PreparedAt>.3)
    {
        const auto* Region=HUD->GearRegions.FindByPredicate([&](const FRogueGearRegion& R){return R.ItemId==EquippedItem&&R.Slot==8;});
        Check(Region!=nullptr,TEXT("Named equipped helm has a rendered slot hit region"));
        if(Region)
        {
            const FVector2D Pixel=HUD->UIOrigin+Region->Bounds.GetCenter()*HUD->UIScale;
            PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
            HUD->HandleGearInput(.016f);
        }
        bPointerSet=true;
    }
    if(!bShot&&Now-PreparedAt>1.1)
    {
        if(Scene==0)
        {
            const bool Sampled=HUD->SampledScarcityIconCells==0xffffu&&(HUD->SampledIconCells&0xf000u)==0xf000u;
            const bool NoFallback=HUD->FallbackScarcityIconCells==0&&(HUD->FallbackIconCells&0xf000u)==0;
            if((!Sampled||!NoFallback)&&Now-PreparedAt<15.f)return;
            Check(Sampled,TEXT("All sixteen new icons and four reference helms render through the actual 32px sampler"));
            Check(NoFallback,TEXT("Art comparison uses no high-resolution texture fallback"));
        }
        if(Scene==2)Check(HUD->GetPowerScrollMarkerVisuals().Num()==3,TEXT("Rendered initial HUD shows two scrolls and one distinct spring marker"));
        if(Scene==2||Scene==4||Scene==5)
        {
            const auto Bounds=HUD->SpringIconLastBounds;
            Check(HUD->SpringIconDrawFrame+1>=GFrameCounter&&HUD->SpringIconDrawCount>=(Scene==2?1:3),TEXT("Spring marker and menu use the actual 64px sampled UI path"));
            Check(Bounds.bIsValid&&FMath::IsNearlyEqual(float(Bounds.GetSize().X/Bounds.GetSize().Y),RogueScarcityArt::SpringAspect(),.001f),TEXT("Spring UI preserves its measured source aspect ratio"));
        }
        if(Scene==1)
        {
            int32 VisibleItems=0;
            for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)if(It->Kind==ERoguePickupKind::Equipment)
            {
                FVector2D Screen;
                if(PC->ProjectWorldLocationToScreen(It->GetActorLocation(),Screen)&&Screen.X>70&&Screen.Y>100&&Screen.X<Width-70&&Screen.Y<Height-140)++VisibleItems;
            }
            Check(VisibleItems==16,TEXT("All sixteen ground items fit inside the review viewport"));
        }
        if(Scene==3||Scene==6)Check(!HUD->GetPowerScrollMarkerVisuals().ContainsByPredicate([](const auto& V){return V.Id==URogueExpedition::ScarcityMarkerId;}),TEXT("On-screen or consumed spring has no edge icon"));
        if(Scene==7)Check(HUD->GearRegions.ContainsByPredicate([&](const auto& R){return R.ItemId==CollectionItem&&R.Slot==INDEX_NONE;}),TEXT("New named collection item is present in its real grid"));
        if(Scene==8)
        {
            const auto& Bounds=HUD->GearTooltipBounds;
            Check(Bounds.bIsValid&&Bounds.Min.X>=0&&Bounds.Min.Y>=0&&Bounds.Max.X<=1440&&Bounds.Max.Y<=900,TEXT("Actual named-item tooltip remains inside the screen"));
            Check(HUD->TooltipItemId==EquippedItem,TEXT("Actual pointer hover displays the equipped named helm's tooltip"));
        }
        if(Scene==10)
        {
            const auto& Offers=G->Progression->GetDealerStock().Offers;
            Check(Offers.IsValidIndex(HUD->DealerSelectedOffer)&&HUD->TooltipItemId==Offers[HUD->DealerSelectedOffer].Item.Id,
                TEXT("Dealer renders the new named offer's actual comparison tooltip"));
        }
        Check(HUD->GetTextOverflowCount()==0,FString(TEXT("No text overflow in "))+RogueScarcityReview::Names[Scene]);
        const FString Name=FString(RogueScarcityReview::Names[Scene])+TEXT(".png");Shots.Add(Name);
        FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;
    }
    if(bShot&&Now-PreparedAt>1.7){++Scene;bPrepared=false;}
}
