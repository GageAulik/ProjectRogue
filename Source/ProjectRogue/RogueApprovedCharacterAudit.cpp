#include "RogueApprovedCharacterAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueArena.h"
#include "RogueCharacterDefinition.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "RogueWorldProjection.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace RogueApprovedReview
{
const FName Ids[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
const ERogueAnimationState States[]={ERogueAnimationState::Idle,ERogueAnimationState::Move,ERogueAnimationState::Attack,
    ERogueAnimationState::Dodge,ERogueAnimationState::Hit,ERogueAnimationState::Death};
const TCHAR* Names[]={TEXT("Idle"),TEXT("Move"),TEXT("Attack"),TEXT("Dodge"),TEXT("Hit"),TEXT("Death")};
FString Json(FString S)
{S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));return TEXT("\"")+S+TEXT("\"");}
}
bool URogueApprovedCharacterAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueApprovedCharacterAudit"));}
bool URogueApprovedCharacterAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueApprovedCharacterAudit::Check(bool Passed,const FString& Description)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("APPROVED CAST %s %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueApprovedCharacterAudit::FreezeActors()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0);PC&&PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
void URogueApprovedCharacterAudit::Prepare(ARogueGameMode* Game)
{
    using namespace RogueApprovedReview;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?::Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!HUD){Check(false,TEXT("Production HUD exists"));Finish();return;}
    if(Stage<4)
    {
        Game->OpenSanctuaryMenu(4);HUD->bShowHUD=true;
        const FName Active=Game->Progression->GetActiveCharacterId();
        HUD->NotifyHitBoxClick(FName(*(TEXT("CharacterPreview_")+Ids[Stage].ToString())));
        Check(Game->bSanctuaryMenuOpen&&HUD->GetPreparationTab()==4,TEXT("Production Campfire opens"));
        Check(Game->Progression->GetActiveCharacterId()==Active,TEXT("Campfire preview leaves saved identity unchanged"));
        CurrentShot=FString::Printf(TEXT("%02d-Campfire-%s.png"),Stage,*Ids[Stage].ToString());
    }
    else
    {
        if(Stage==4)
        {
            Game->CloseSanctuaryMenu();Game->StartRun();Game->AnnouncementRemaining=0;
            Check(!Game->bInSanctuary&&Game->Phase==ERoguePhase::Playing,TEXT("Real expedition starts"));
            ARogueHero* PlayerHero=Game->Hero.Get();PlayerHero->SetActorHiddenInGame(true);HUD->bShowHUD=false;
            const FVector Start=PlayerHero->GetActorLocation();FVector Origin=Start;bool bClear=false;
            ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
            // Find collision-clear ground for the isolated review fixture.
            // Elevated scenery can still overlap in screen space; inspect captures.
            for(int32 Ring=0;Ring<=12&&!bClear;++Ring)for(int32 Sample=0;Sample<(Ring?16:1)&&!bClear;++Sample)
            {
                const FVector Candidate=Start+FVector::ForwardVector.RotateAngleAxis(Sample*22.5f,FVector::UpVector)*(Ring*256.f);
                if(Arena)Arena->RefreshStreaming(Candidate,true);
                bool bRowClear=true;
                for(int32 I=0;I<4&&bRowClear;++I)
                    bRowClear=ARogueArena::IsPositionClear(Candidate+RogueWorldProjection::Right()*((I-1.5f)*290.f),180.f,this);
                if(bRowClear){Origin=Candidate;bClear=true;}
            }
            Check(bClear,TEXT("All four fixture ground positions pass terrain collision clearance"));
            if(!bClear){Finish();return;}
            PlayerHero->SetActorLocation(Origin);
            for(int32 I=0;I<4;++I)
            {
                const auto* Definition=URogueCharacterConfiguration::FindDefinition(Ids[I]);
                const FTransform Transform(FRotator::ZeroRotator,Origin+RogueWorldProjection::Right()*((I-1.5f)*290.f));
                auto* Hero=GetWorld()->SpawnActorDeferred<ARogueHero>(ARogueHero::StaticClass(),Transform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                if(!Hero||!Definition){Check(false,TEXT("Four real hero owners and definitions exist"));Finish();return;}
                Hero->AutoPossessPlayer=EAutoReceiveInput::Disabled;
                Hero->FinishSpawning(Transform);Game->Hero=PlayerHero;
                Hero->SetActorEnableCollision(false);Hero->Sprite->SetSprite(Definition->SpriteName,Definition->VisualWidth,Definition->VisualHeight);
                Check(Hero->Sprite->SetAnimationProfile(Definition->AnimationProfileId),TEXT("Production profile resolves: ")+Ids[I].ToString());
                Check(Hero->Sprite->IsActorBodySprite(),TEXT("Real actor body participates in grounded shadow rendering"));
                Cast.Add(Hero);GroundPositions.Add(Hero->GetActorLocation());
            }
            PC->SetViewTarget(PlayerHero);
            Check(PC->GetPawn()==PlayerHero&&Game->Hero==PlayerHero,TEXT("Fixture actors preserve the real player and camera owner"));
        }
        const int32 Sample=Stage-4,State=(Sample%24)/4,Pose=Sample%4;const float Facing=Sample<24?1.f:-1.f;
        for(int32 I=0;I<Cast.Num();++I)
        {
            auto* Sprite=Cast[I]->Sprite.Get();auto* Profile=Sprite->GetAnimationProfile();
            const auto* Clip=Profile?Profile->FindClip(States[State]):nullptr;
            if(!Clip){Check(false,TEXT("All six clips load"));Finish();return;}
            // Finish the previous one-shot before requesting Hit, matching its combat guard.
            Sprite->AdvanceAnimation(10.f);Sprite->SetFacing(Facing);Sprite->PlayAnimation(States[State],true);
            Sprite->AdvanceAnimation((Pose+.05f)/Clip->FramesPerSecond);
            Check(Sprite->GetFrameIndex()==Clip->FirstFrame+Pose,TEXT("Requested authored pose is rendered: ")+Ids[I].ToString());
            Check(Cast[I]->GetActorLocation().Equals(GroundPositions[I],.001),TEXT("Pose and facing preserve the gameplay foot position"));
        }
        Check(FMath::IsNearlyEqual(Game->Hero->Camera->OrthoWidth,1500.f,.01f)&&Game->Hero->Camera->GetComponentRotation().Equals(RogueWorldProjection::CameraRotation(),.01f),TEXT("Approved gameplay camera remains at its normal 1500-unit width"));
        CurrentShot=FString::Printf(TEXT("%02d-%s-%s-Pose%d.png"),Stage,Sample<24?TEXT("Right"):TEXT("Left"),Names[State],Pose+1);
    }
    FreezeActors();bPrepared=true;PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;
}
void URogueApprovedCharacterAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    Check(Shots.Num()==52,TEXT("Four campfire views and all 192 directional character poses captured"));
    TArray<FString> EncodedChecks,EncodedShots;for(const auto& S:Checks)EncodedChecks.Add(RogueApprovedReview::Json(S));for(const auto& S:Shots)EncodedShots.Add(RogueApprovedReview::Json(S));
    const FString Report=FString::Printf(TEXT("{\"passed\":%d,\"failures\":%d,\"width\":1920,\"height\":1080,\"camera_width\":1500,\"fixture\":\"Production Campfire plus four stationary real hero owners on expedition terrain; manually sampled authored poses, not a human playthrough\",\"checks\":[%s],\"shots\":[%s]}"),Checks.Num()-Failures,Failures,*FString::Join(EncodedChecks,TEXT(",")),*FString::Join(EncodedShots,TEXT(",")));
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueApprovedCharacterAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>240){Check(false,TEXT("Bounded renderer review completes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!PC||!Settings||!Game->Hero||!Game->Progression||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FParse::Value(FCommandLine::Get(),TEXT("RogueApprovedCharacterOutput="),Folder);
        if(Folder.IsEmpty())Folder=FPaths::ProjectSavedDir()/TEXT("Validation/ApprovedCharacters");
        Folder=FPaths::ConvertRelativePathToFull(Folder);IFileManager::Get().MakeDirectory(*Folder,true);
        // Settings::Initialize disables persistence for unattended processes.
        // The launch wrapper independently hashes real saves and preferences.
        Check(!Game->Progression->IsPersistentProfile()&&FApp::IsUnattended(),TEXT("Transient profile in the unattended preferences mode"));
        if(Game->Progression->IsPersistentProfile()||!FApp::IsUnattended()){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
        Settings->SetCameraShakeScale(0);PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),false);
    }
    if(!bPrepared){Prepare(Game);return;}
    if(GFrameCounter<=PreparedFrame+2||Now-PreparedAt<.15)return;
    if(!bShot)
    {
        int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);Check(Width==1920&&Height==1080,TEXT("Actual capture resolution is 1920 by 1080"));
        FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
    }
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024)
    {if(Now-ShotAt<8)return;Check(false,TEXT("Renderer screenshot was written"));Finish();return;}
    Shots.Add(CurrentShot);++Stage;bPrepared=bShot=false;if(Stage>=52)Finish();
}
