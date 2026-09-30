#include "RoguePowerScrollMotionAudit.h"
#include "RogueGameMode.h"
#include "RogueArena.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RoguePowerScrolls.h"
#include "RogueExpedition.h"
#include "RogueScarcityArt.h"
#include "RoguePowerScrollMarkerLayout.h"
#include "RoguePowerScrollArt.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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
#include "UnrealClient.h"

bool URoguePowerScrollMotionAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RoguePowerScrollMotionAudit"));}
void URoguePowerScrollMotionAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("SCROLL MOTION %s"),*Checks.Last());}
void URoguePowerScrollMotionAudit::PrepareFrame(ARogueGameMode* Game)
{
    // A real moving camera circles the physical reward, then approaches and
    // collects it. This exercises the HUD projection and render loop, not a mock.
    const double Angle=Frame<180?-Frame*UE_TWO_PI/180.:0.;
    const double Radius=Frame<180?2400.:Frame<240?2400.*(239-Frame)/59.:2400.*(Frame-240)/59.;
    const FVector Target=Game->PowerScrolls->GetLocalPosition(PrimaryId);
    const FVector Offset=RogueWorldProjection::Right()*(FMath::Cos(Angle)*Radius)+
        RogueWorldProjection::Down().GetSafeNormal2D()*(FMath::Sin(Angle)*Radius/FMath::Sin(FMath::DegreesToRadians(50.)));
    Game->Hero->SetActorLocation(Target-Offset);
    if(Arena.IsValid())Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);
    Game->PowerScrolls->RefreshPresentation();
    Game->Phase=(Frame>=80&&Frame<84)?ERoguePhase::Paused:ERoguePhase::Playing;
    if(auto* Camera=Game->Hero->FindComponentByClass<UCameraComponent>())
        Camera->OrthoWidth=1500.f+300.f*FMath::Clamp((Frame-120.f)/30.f,0.f,1.f);
    if(Frame==239)
    {
        const bool Opened=Game->BeginPowerScrollChoice(PrimaryId);Check(Opened,TEXT("The moving-camera approach reaches its actual collectible scroll"));
        if(Opened)Game->ChooseBoon(0);
        bCollected=Game->PowerScrolls->IsConsumed(PrimaryId);Check(bCollected,TEXT("Collecting during the motion sequence consumes the reward"));
    }
    Game->AnnouncementRemaining=0;
    for(TActorIterator<AActor> It(GetWorld());It;++It)It->SetActorTickEnabled(false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
void URoguePowerScrollMotionAudit::VerifyFrame(ARogueGameMode* Game,ARogueHUD* HUD)
{
    if(Game->Phase!=ERoguePhase::Playing){bHadPrevious=false;return;}
    const auto& Visuals=HUD->GetPowerScrollMarkerVisuals();
    const auto* Primary=Visuals.FindByPredicate([&](const auto& V){return V.Id==PrimaryId;});
    if(bCollected)Check(Primary==nullptr,TEXT("Consumed marker is absent immediately from the rendered HUD"));
    if(Primary&&Primary->Opacity>.1f)
    {
        if(bHadPrevious)MaxStep=FMath::Max(MaxStep,FVector2D::Distance(Previous,Primary->Center));
        Previous=Primary->Center;bHadPrevious=true;
    }
    else bHadPrevious=false;
    const float Scale=FMath::Min(Width/1440.f,Height/900.f);
    const FVector2D Origin((Width-1440*Scale)*.5f,(Height-900*Scale)*.5f);
    const FBox2D View(-Origin/Scale,(FVector2D(Width,Height)-Origin)/Scale);
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    for(const auto& Visual:Visuals)
    {
        Check(View.IsInsideOrOn(Visual.Bounds.Min)&&View.IsInsideOrOn(Visual.Bounds.Max),TEXT("Rendered marker stays fully inside the viewport"));
        FVector2D Edge;RoguePowerScrollMarkerLayout::Point(Visual.PathAngle,View,62,{},Edge);
        Check(FVector2D::Distance(Visual.Center,Edge)<=24.1,TEXT("Rendered marker stays on the screen edge with only a small HUD-avoidance inset"));
        const bool bSpring=Visual.Id==URogueExpedition::ScarcityMarkerId;
        const double ArtHeight=bSpring?40.:Visual.Extent>50?45.:31.,ArtWidth=ArtHeight*(bSpring?RogueScarcityArt::SpringAspect():722./906.);
        const FVector2D HalfGlyph=FVector2D(ArtWidth,ArtHeight)*.5+FVector2D(RoguePowerScrollArt::MarkerStroke(Scale));
        const FBox2D Glyph(Visual.Center-HalfGlyph,Visual.Center+HalfGlyph);
        Check(!RoguePowerScrollMarkerLayout::CriticalValueRects().ContainsByPredicate([&](const FBox2D& Box){return Box.Intersect(Glyph);}),TEXT("Rendered scroll artwork leaves health, dodge, level and timer numbers readable"));
        FVector Target=Game->PowerScrolls->GetLocalPosition(Visual.Id);FVector2D Screen;
        if(bSpring&&Game->Expedition)Game->Expedition->GetScarcityMarker(Target);
        if(PC&&PC->ProjectWorldLocationToScreen(Target,Screen))
            Check(Visual.Direction.Equals(((Screen-Origin)/Scale-Visual.Center).GetSafeNormal(),.005),TEXT("Rendered arrow points toward its actual world reward"));
    }
}
void URoguePowerScrollMotionAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    Check(Frames.Num()==300,TEXT("Three hundred consecutive moving gameplay frames were captured"));
    Check(MaxStep<105.,FString::Printf(TEXT("Largest rendered inter-frame marker movement stays local: %.2f UI pixels"),MaxStep));
    auto Quote=[](FString Text){Text.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Text.ReplaceInline(TEXT("\""),TEXT("\\\""));return TEXT("\"")+Text+TEXT("\"");};
    FString Json=FString::Printf(TEXT("{\"passed\":%d,\"failures\":%d,\"frames\":%d,\"width\":%d,\"height\":%d,\"framesPerSecond\":30,\"maximumMarkerStep\":%.4f,\"fixture\":\"Actual rendered HUD and moving camera: full perimeter, overlapping map and combat destinations, pause/resume, zoom, approach, collection, retreat. Isolated transient profile; frozen combat.\",\"checks\":["),Checks.Num()-Failures,Failures,Frames.Num(),Width,Height,MaxStep);
    for(int32 I=0;I<Checks.Num();++I){if(I)Json+=TEXT(",");Json+=Quote(Checks[I]);}Json+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URoguePowerScrollMotionAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>240){Check(false,TEXT("Motion audit completed within four minutes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!Game||!PC||!HUD||!Game->Hero||!Game->Progression||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FString Label;FParse::Value(FCommandLine::Get(),TEXT("RoguePowerScrollMotionLabel="),Label);if(Label.IsEmpty())Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/PowerScrollMotion")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile(),TEXT("Motion audit cannot modify player progress"));if(Game->Progression->IsPersistentProfile()){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->StartRun();
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()){Settings->SetCameraShakeScale(0);Settings->SetInterfaceScale(1);}
        PrimaryId=Game->PowerScrolls->GetExplorationRewardId(0);PC->GetViewportSize(Width,Height);
        // Verify an actual arena rebase keeps the projected destination fixed,
        // before returning to the camera route used by the recorded sequence.
        Game->Hero->SetActorLocation(FVector(100000,0,0));PC->PlayerCameraManager->UpdateCamera(0);
        FVector2D Before,After;PC->ProjectWorldLocationToScreen(Game->PowerScrolls->GetLocalPosition(PrimaryId),Before);
        if(Arena.IsValid())Arena->RebaseIfNeeded();PC->PlayerCameraManager->UpdateCamera(0);
        PC->ProjectWorldLocationToScreen(Game->PowerScrolls->GetLocalPosition(PrimaryId),After);
        Check(Before.Equals(After,.5),TEXT("A real arena rebase leaves the projected reward direction unchanged"));
        const FVector Primary=Game->PowerScrolls->GetLocalPosition(PrimaryId);Game->Hero->SetActorLocation(Primary);
        if(Arena.IsValid())Arena->RefreshStreaming(Primary,true);
        Game->PowerScrolls->AwardEncounterReward(0,Primary+RogueWorldProjection::Right()*120.f);
        FApp::SetUseFixedTimeStep(true);FApp::SetFixedDeltaTime(1./30.);
    }
    if(bPending)
    {
        if(IFileManager::Get().FileSize(*(Folder/Shot))<=1024)
        {if(Now-RequestedAt>5){Check(false,TEXT("Consecutive frame capture completed"));Finish();}return;}
        Frames.Add(Shot);VerifyFrame(Game,HUD);bPending=false;
        if(++Frame>=300){Finish();return;}
    }
    PrepareFrame(Game);Shot=FString::Printf(TEXT("PowerScrollMotion-%04d.png"),Frame);
    FScreenshotRequest::RequestScreenshot(Folder/Shot,false,false,false,FIntRect(),true);RequestedAt=Now;bPending=true;
}
