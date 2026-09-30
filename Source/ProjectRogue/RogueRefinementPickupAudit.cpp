#include "RogueRefinementPickupAudit.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueScarcityArt.h"
#include "RogueWorldProjection.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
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
#include "UnrealClient.h"

namespace RoguePickupReview
{
const TCHAR* Names[]={TEXT("01-Five-Rarity-Beams-And-Spring-Outline"),TEXT("02-After-World-Rebase"),TEXT("03-Claimed-And-Removed")};
}

bool URogueRefinementPickupAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueRefinementPickupAudit"));}
void URogueRefinementPickupAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("PICKUP REVIEW %s"),*Checks.Last());}

void URogueRefinementPickupAudit::Prepare(ARogueGameMode* G,ARogueHUD* HUD)
{
    // StartRun must see Preparation: assigning Playing first makes its normal
    // re-entry guard return before it creates either exploration ledger.
    if(Scene>0)G->Phase=ERoguePhase::Playing;
    G->bRunOverviewOpen=false;G->AnnouncementRemaining=0;
    if(Scene==0)
    {
        G->StartRun();
        const bool bStarted=G->Phase==ERoguePhase::Playing&&G->RunId.IsValid()&&!G->bInSanctuary;
        Check(bStarted,TEXT("Normal run start creates a live run outside the sanctuary"));
        if(!bStarted){Finish();return;}
        Check(G->PowerScrolls&&G->PowerScrolls->GetRecordCount()==6,TEXT("Normal run start initializes all six Power Scroll opportunities"));
        G->AnnouncementRemaining=0;
        G->Hero->SetActorLocation(FVector::ZeroVector);G->Hero->SetMoveInput(FVector2D::ZeroVector);
        G->Hero->Camera->SetOrthoWidth(1500);G->Hero->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()){Settings->InterfaceScale=1;Settings->CameraShakeScale=0;}
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        if(Arena.IsValid())Arena->RefreshStreaming(FVector::ZeroVector,true);
        G->Expedition->RefreshPresentation();FRandomStream Random(250926);
        FVector SpringPosition;
        Check(G->Expedition->GetScarcityMarker(SpringPosition)&&FVector::Dist2D(SpringPosition,G->Hero->GetActorLocation())>1900.f,
            TEXT("Normal run start creates an unclaimed offscreen Spring destination"));
        const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
        for(int32 Index=0;Index<5;++Index)
        {
            FRogueItem Item=G->Progression->GenerateItem(Random,6);Item.Rarity=static_cast<ERogueRarity>(Index);
            auto* Drop=GetWorld()->SpawnActor<ARoguePickup>(Right*((Index-2)*205.f)+Down*90.f,FRotator::ZeroRotator);
            Drop->InitializeEquipment(Item);Gear.Add(Drop);
            BeamOffsets.Add(Drop->EquipmentBeam->GetComponentLocation()-Drop->GetActorLocation());
            auto* Material=Cast<UMaterialInstanceDynamic>(Drop->EquipmentBeam->GetMaterial(0));FLinearColor Color;
            Check(Drop->EquipmentBeam->IsVisible()&&Material&&Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")),Color)&&Color.Equals(URogueProgression::RarityColor(Item.Rarity)),
                FString::Printf(TEXT("Rarity %d uses its exact existing color in one owned beam"),Index));
            Check(Drop->Sprite->GetSpriteWidth()==(Index>=3?63.f:58.f),TEXT("Ground gear retains the approved small dimensions"));
        }
        for(int32 Index=0;Index<4;++Index)
        {
            auto* Drop=GetWorld()->SpawnActor<ARoguePickup>(Right*((Index-1.5f)*165.f)+Down*300.f,FRotator::ZeroRotator);
            if(Index==0)Drop->InitializeExperience(1);else if(Index==1)Drop->InitializeObols(1);
            else if(Index==2)Drop->InitializeHeart();else Drop->InitializePowerScroll(0);
            Controls.Add(Drop);Check(!Drop->EquipmentBeam->IsVisible(),TEXT("XP, coin, heart and Power Scroll controls have no equipment beam"));
        }
    }
    if(Scene==1)
    {
        // Exercise the engine's real world-offset propagation, including the
        // Spring ledger and every component, without changing camera framing.
        Check(GetWorld()->SetNewWorldOrigin(GetWorld()->OriginLocation+FIntVector(4096,-2304,0)),TEXT("Engine world-origin shift succeeds"));
        for(int32 I=0;I<Gear.Num();++I)if(auto* Drop=Gear[I].Get())
            Check(Drop->EquipmentBeam->IsVisible()&&(Drop->EquipmentBeam->GetComponentLocation()-Drop->GetActorLocation()).Equals(BeamOffsets[I],.01),TEXT("Rebased beam retains its exact ground anchor"));
    }
    if(Scene==2)
    {
        for(const auto& Weak:Gear)if(auto* Drop=Weak.Get())
        {Check(Drop->TryCollect(),TEXT("Genuine pickup collection succeeds"));Check(!Drop->EquipmentBeam->IsVisible(),TEXT("Collected beam disappears immediately"));}
        for(const auto& Weak:Controls)if(auto* Drop=Weak.Get())Drop->Destroy();
        const FVector Return=G->Hero->GetActorLocation();
        G->Hero->SetActorLocation(G->Expedition->GetScarcityObjectivePosition());
        if(Arena.IsValid())Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
        G->Expedition->RefreshPresentation();G->Expedition->RefreshInteractionFocus();
        auto* Spring=G->Expedition->GetScarcityObjectiveActor();
        Check(Spring&&G->Expedition->GetFocusedSite()==Spring,TEXT("Rebased Spring streams and receives normal interaction focus"));
        G->Expedition->Interact();
        Check(G->Phase==ERoguePhase::Interacting&&G->Expedition->GetChoices().Num()==2,TEXT("Normal Spring interaction exposes both gifts"));
        G->Expedition->Choose(1);
        Check(G->Expedition->IsScarcityObjectiveClaimed(),TEXT("The normal Spring choice consumes its reward"));
        G->Hero->SetActorLocation(Return);if(Arena.IsValid())Arena->RefreshStreaming(Return,true);
        G->Expedition->RefreshPresentation();G->AnnouncementRemaining=0;
        int32 VisibleBeams=0;for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)if(It->EquipmentBeam->IsVisible())++VisibleBeams;
        Check(VisibleBeams==0,TEXT("No beam remains after all equipment is collected"));
    }
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);
}

void URogueRefinementPickupAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Saved game-rendered capture: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetNumberField(TEXT("width"),Width);R->SetNumberField(TEXT("height"),Height);
    R->SetStringField(TEXT("fixture"),TEXT("Five equipment rarity colors above unchanged small gear; XP/coin/heart/scroll controls; Spring 64px outline; real engine rebase; collection and Spring consumption."));
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueRefinementPickupAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/RefinementPickups"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueRefinementPickupLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>75){Check(false,TEXT("Pickup review completed within time limit"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!HUD||!G->Hero||!G->Progression||!G->Expedition||Now-Started<4)return;
    if(Scene>=UE_ARRAY_COUNT(RoguePickupReview::Names)){Finish();return;}
    if(!bPrepared)
    {
        Check(!G->Progression->IsPersistentProfile(),TEXT("Review cannot modify a persistent player profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        PC->GetViewportSize(Width,Height);Prepare(G,HUD);bPrepared=true;bShot=false;PreparedAt=Now;return;
    }
    if(!bShot&&Now-PreparedAt>1.1)
    {
        const auto* Marker=HUD->GetPowerScrollMarkerVisuals().FindByPredicate([](const auto& V){return V.Id==URogueExpedition::ScarcityMarkerId;});
        if(Scene<2)
        {
            if(HUD->SpringMarkerOutlineDrawFrame+1<GFrameCounter&&Now-PreparedAt<15)return;
            Check(Marker&&Marker->Opacity>.99f,TEXT("Unclaimed Spring retains its smooth offscreen marker"));
            Check(HUD->SpringMarkerOutlineDrawFrame+1>=GFrameCounter,TEXT("The 64px silhouette outline was actually rendered this frame"));
            const auto Bounds=HUD->SpringIconLastBounds;
            Check(HUD->SpringIconDrawFrame+1>=GFrameCounter&&Bounds.bIsValid&&FMath::IsNearlyEqual(float(Bounds.GetSize().X/Bounds.GetSize().Y),RogueScarcityArt::SpringAspect(),.001f),TEXT("Spring RGB still renders through its original aspect-correct 64px path"));
            float Opacity=0;Check(HUD->SpringMarkerOutlineInstance&&HUD->SpringMarkerOutlineInstance->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Opacity")),Opacity)&&Marker&&FMath::IsNearlyEqual(Opacity,Marker->Opacity),TEXT("Outline opacity follows the icon fade"));
        }
        else Check(!Marker&&HUD->SpringMarkerOutlineDrawFrame+1<GFrameCounter,TEXT("Claimed Spring has neither an icon nor an orphan outline"));
        const FString Name=FString(RoguePickupReview::Names[Scene])+TEXT(".png");Shots.Add(Name);
        FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;
    }
    if(bShot&&Now-PreparedAt>1.8){++Scene;bPrepared=false;}
}
