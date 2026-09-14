#include "RogueArtPreviewSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RoguePlayerController.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueHUD.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueArtPreviewCharacterComponent.h"
#include "RogueSpiritFlock.h"
#include "RogueVFX.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"

bool URogueArtPreviewSubsystem::IsRequested()
{ return FParse::Param(FCommandLine::Get(),TEXT("RogueArtPreview"))||FParse::Param(FCommandLine::Get(),TEXT("RogueArtPreviewAudit")); }
bool URogueArtPreviewSubsystem::IsPreviewWorld(const UWorld* World)
{ return World&&World->WorldType==EWorldType::Game&&IsRequested(); }
bool URogueArtPreviewSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{ return Super::ShouldCreateSubsystem(Outer)&&IsRequested(); }
bool URogueArtPreviewSubsystem::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game;}
FRotator URogueArtPreviewSubsystem::GetCameraRotation() const {return FRotator(bOblique?-50.f:-60.f,-45.f,0.f);}
FVector URogueArtPreviewSubsystem::GetViewRight() const {return FRotationMatrix(GetCameraRotation()).GetUnitAxis(EAxis::Y);}
FVector URogueArtPreviewSubsystem::GetViewUp() const {return FRotationMatrix(GetCameraRotation()).GetUnitAxis(EAxis::Z);}

void URogueArtPreviewSubsystem::InitializeScene(ARogueGameMode* Game)
{
    bAudit=FParse::Param(FCommandLine::Get(),TEXT("RogueArtPreviewAudit"));
    if(bAudit)ProtectPlayerFiles();
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    Profile->SelectCharacter(TEXT("StyxWolf"));Game->Progression=Profile;Game->bArtPreview=true;
    for(TActorIterator<AActor> It(GetWorld());It;++It)
        if(Cast<ARogueArena>(*It)||Cast<AStaticMeshActor>(*It))
        {
            HiddenActors.Add(*It);It->SetActorHiddenInGame(true);It->SetActorTickEnabled(false);
            TInlineComponentArray<UActorComponent*> Components(*It);
            for(UActorComponent* Component:Components)Component->SetComponentTickEnabled(false);
        }
    BuildRoom();
    bReady=true;ResetScene();
    HeroStudy=URogueArtPreviewCharacterComponent::Attach(Game->Hero,Game->Hero->Sprite,TEXT("Keiana"));
    Flock=GetWorld()->SpawnActor<ARogueSpiritFlock>();if(Flock)Flock->Initialize(Game->Hero);
    if(bAudit)
    {
        Check(!Profile->IsPersistentProfile()&&Game->Progression==Profile,TEXT("Preview owns a detached Keiana profile"));
        Check(Floor&&Floor->GetArtTexture()&&Arch&&Arch->GetArtTexture(),TEXT("New court and arch artwork is imported"));
        Check(HeroStudy&&HeroStudy->HasMeasuredStudy(),TEXT("Keiana uses measured painted animation while real combat timing remains active"));
        Check(Flock&&Flock->HasImportedArt(),TEXT("Spirit Wings uses imported individual bird art"));
        for(const AActor* Hidden:HiddenActors)Check(Hidden->IsHidden()&&!Hidden->IsActorTickEnabled(),TEXT("Original world presentation is disabled"));
        Stage=1;StageTime=0;
    }
}

void URogueArtPreviewSubsystem::ResetScene()
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!Game||!Game->Hero)return;
    Game->Phase=ERoguePhase::Preparation;Game->StartRun();
    SparringEnemy=nullptr;RespawnDelay=ResetDelay=0;
    Game->Hero->SetActorLocation(FVector(-42.426f,42.426f,0));Game->Hero->SetMoveInput(FVector2D::ZeroVector);
    Game->AnnouncementRemaining=0;Game->Announcement.Reset();
    SetCamera(bOblique);SetBirdRank(BirdRank);SpawnSparringEnemy();
    if(Flock)Flock->Initialize(Game->Hero);
    if(HeroStudy)HeroStudy->UpdatePresentation(0);
}

void URogueArtPreviewSubsystem::SpawnSparringEnemy()
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!Game||!Game->Hero)return;
    const FVector Position(141.421f,-141.421f,0);
    SparringEnemy=Game->SpawnEnemy(4,&Position);
    if(SparringEnemy)
    {
        URogueArtPreviewCharacterComponent::Attach(SparringEnemy,SparringEnemy->Sprite,TEXT("Hoplite"));
        ++Respawns;
    }
}

void URogueArtPreviewSubsystem::SetBirdRank(int32 Rank)
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!Game||!Game->Divinity||!Game->Hero)return;
    BirdRank=FMath::Clamp(Rank,1,3);const bool Paused=Game->Phase==ERoguePhase::Paused;
    Game->Divinity->Reset();Game->BoonRanks.Init(0,URogueProgression::GetBoons().Num());
    Game->BoonRarities.Init(ERogueRarity::Common,Game->BoonRanks.Num());
    const int32 Index=URogueDivinity::FindPower(TEXT("BirdSwarm"));
    const float Health=Game->Hero->Health;
    for(int32 I=0;I<BirdRank&&Index!=INDEX_NONE;++I)
    {
        Game->Phase=ERoguePhase::ChoosingBoon;Game->BoonChoices={Index};Game->BoonChoiceRarities={ERogueRarity::Common};Game->ChooseBoon(0);
    }
    Game->Hero->Health=Health;Game->Phase=Paused?ERoguePhase::Paused:ERoguePhase::Playing;
    Game->AnnouncementRemaining=0;Game->BoonChoices.Reset();Game->BoonChoiceRarities.Reset();
}

void URogueArtPreviewSubsystem::SetCamera(bool Oblique)
{
    bOblique=Oblique;
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!Game||!Game->Hero||!Game->Hero->Camera)return;
    Game->Hero->Camera->SetRelativeRotation(GetCameraRotation());
    Game->Hero->Camera->SetRelativeLocation(-GetCameraRotation().Vector()*2000.f);
    Game->Hero->Camera->bConstrainAspectRatio=false;
    Game->Hero->Camera->bOverrideAspectRatioAxisConstraint=true;
    Game->Hero->Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    Game->Hero->Camera->SetOrthoWidth(CameraWidth);
}

void URogueArtPreviewSubsystem::HandleInput(ARoguePlayerController* PC,float DeltaTime)
{
    if(!PC)return;
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!bReady||!Game||!Game->Hero)return;
    if(PC->WasInputKeyJustPressed(EKeys::C))SetCamera(!bOblique);
    const bool ZoomIn=PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)||PC->WasInputKeyJustPressed(EKeys::Equals)||PC->WasInputKeyJustPressed(EKeys::Add);
    const bool ZoomOut=PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)||PC->WasInputKeyJustPressed(EKeys::Hyphen)||PC->WasInputKeyJustPressed(EKeys::Subtract);
    if(ZoomIn||ZoomOut){CameraWidth=FMath::Clamp(CameraWidth+(ZoomOut?100.f:-100.f),1200.f,2100.f);SetCamera(bOblique);}
    if(PC->WasInputKeyJustPressed(EKeys::R))ResetScene();
    for(int32 I=0;I<3;++I)
    {
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
        if(PC->WasInputKeyJustPressed(Keys[I]))SetBirdRank(I+1);
    }
    if(PC->WasInputKeyJustPressed(EKeys::Escape))Game->TogglePause();
    if(PC->WasInputKeyJustPressed(EKeys::B))bManualAim=!bManualAim;
    PC->SetManualAimEnabled(bManualAim);
    if(PC->bShowMouseCursor!=bManualAim)
    {
        PC->bShowMouseCursor=bManualAim;
        if(bManualAim){FInputModeGameAndUI Input;Input.SetHideCursorDuringCapture(false);PC->SetInputMode(Input);}
        else{FInputModeGameOnly Input;Input.SetConsumeCaptureMouseDown(false);PC->SetInputMode(Input);}
    }
    FVector2D Move=FVector2D::ZeroVector;
    if(Game->Phase==ERoguePhase::Playing)
    {
        const float Right=(PC->IsInputKeyDown(EKeys::D)||PC->IsInputKeyDown(EKeys::Right)?1.f:0.f)-(PC->IsInputKeyDown(EKeys::A)||PC->IsInputKeyDown(EKeys::Left)?1.f:0.f);
        const float Up=(PC->IsInputKeyDown(EKeys::W)||PC->IsInputKeyDown(EKeys::Up)?1.f:0.f)-(PC->IsInputKeyDown(EKeys::S)||PC->IsInputKeyDown(EKeys::Down)?1.f:0.f);
        const FVector WorldMove=GetViewRight().GetSafeNormal2D()*Right+GetViewUp().GetSafeNormal2D()*Up;
        Move=FVector2D(WorldMove.X,WorldMove.Y).GetClampedToMaxSize(1.f);
        FVector AimPoint=Game->Hero->GetActorLocation()+Game->Hero->GetAimDirection()*100.f,Ray,Direction;
        if(bManualAim&&PC->DeprojectMousePositionToWorld(Ray,Direction))ARoguePlayerController::IntersectAimPlane(Ray,Direction,0,AimPoint);
        Game->Hero->SetManualAim(bManualAim,AimPoint);
    }
    Game->Hero->SetMoveInput(Move);
    if(Game->Phase==ERoguePhase::Playing&&PC->WasInputKeyJustPressed(EKeys::SpaceBar))Game->Hero->TryDodge();
}

void URogueArtPreviewSubsystem::Tick(float Dt)
{
    if(bFinished)return;Elapsed+=FMath::Max(0.f,Dt);if(WallStarted==0)WallStarted=FPlatformTime::Seconds();
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Game||!Game->Hero||!Game->Divinity||!Game->Summons||!GetWorld()->HasBegunPlay())return;
    if(!bReady){if(Elapsed>=2.f)InitializeScene(Game);return;}
    if(Game->Phase==ERoguePhase::Defeat)
    {ResetDelay+=Dt;if(ResetDelay>=1.2f)ResetScene();}
    if(Game->Phase==ERoguePhase::Playing&&(!IsValid(SparringEnemy)||SparringEnemy->bDead))
    {RespawnDelay+=Dt;if(RespawnDelay>=2.0f){RespawnDelay=0;SpawnSparringEnemy();}}
    UpdateArchitecture();
    if(bAudit)TickAudit(Dt);
}

void URogueArtPreviewSubsystem::DrawHUD(ARogueHUD* HUD)
{
    if(!HUD)return;
    const auto Text=[&](const FString& Value,float X,float Y,float Size,FLinearColor Color,float Width)
    {
        for(const FVector2D D:{FVector2D(-1,0),FVector2D(1,0),FVector2D(0,-1),FVector2D(0,1)})
            HUD->Label(Value,X+D.X,Y+D.Y,Size,FLinearColor(.003f,.006f,.008f,.95f),Width,false,40);
        HUD->Label(Value,X,Y,Size,Color,Width,false,40);
    };
    Text(TEXT("ART PREVIEW"),28,24,17,FLinearColor(.85f,.73f,.47f,1),310);
    Text(bOblique?TEXT("Oblique view / 50 degrees"):TEXT("Steeper view / 60 degrees"),28,54,12,FLinearColor(.77f,.81f,.76f,1),330);
    Text(FString::Printf(TEXT("Bird Swarm / Rank %d"),BirdRank),28,80,12,FLinearColor(.53f,.86f,.72f,1),310);
    Text(TEXT("WASD Move    Space Dodge    B Aim"),28,796,12,FLinearColor(.87f,.88f,.81f,1),510);
    Text(TEXT("1 / 2 / 3 Bird rank    C Camera    Wheel Zoom    R Reset"),28,824,12,FLinearColor(.87f,.88f,.81f,1),700);
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(Game&&Game->Hero)
        Text(FString::Printf(TEXT("Keiana   %.0f / %.0f health    %d / 2 dodges%s"),FMath::Max(0.f,Game->Hero->Health),Game->Hero->Stats.MaxHealth,
            Game->Hero->GetDodgeCharges(),Game->Phase==ERoguePhase::Paused?TEXT("    Paused / Esc to resume"):TEXT("")),28,856,12,FLinearColor(.65f,.83f,.70f,1),720);
}

void URogueArtPreviewSubsystem::Deinitialize()
{
    if(Flock)Flock->Destroy();if(Room)Room->Destroy();
    Super::Deinitialize();
}
