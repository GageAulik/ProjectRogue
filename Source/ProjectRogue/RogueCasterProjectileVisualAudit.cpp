#include "RogueCasterProjectileVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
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

namespace {const TCHAR* CaptureNames[]={TEXT("01-Eight-Travel-Headings"),TEXT("02-Four-Flicker-Frames-And-Staff"),TEXT("03-Actual-Caster-And-Elder-Volley")};}
bool URogueCasterProjectileVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueCasterProjectileVisualAudit"));}
void URogueCasterProjectileVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("CASTER ART %s"),*Checks.Last());}
void URogueCasterProjectileVisualAudit::Prepare(ARogueGameMode* G)
{
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    for(ARogueEnemy* Enemy:G->Enemies)if(IsValid(Enemy))Enemy->Destroy();G->Enemies.Reset();G->Boss=nullptr;
    G->Phase=ERoguePhase::Playing;G->bInSanctuary=false;G->bRunOverviewOpen=false;G->AnnouncementRemaining=0;G->Level=10;G->RunTime=30;
    auto* Hero=G->Hero.Get();Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);
    Hero->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());Hero->Camera->SetRelativeRotation(RogueWorldProjection::CameraRotation());Hero->Camera->SetOrthoWidth(1500);
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    auto Ember=[&](FVector Position,FVector Direction,int32 Frame)
    {
        auto* P=ARogueProjectile::SpawnBounded(GetWorld(),Position);
        Check(P!=nullptr,TEXT("Production projectile spawned"));if(!P)return;
        P->Initialize(Direction,17,0,true,330);P->SetDamageSource(TEXT("Enemy.Caster.Volley"));P->SetCasterProjectileVisual();
        P->SpellAge=Frame/10.f+.001f;P->UpdateCasterProjectileVisual(0);
        Check(P->HasCasterProjectileVisual()&&P->SpellSprite->GetArtTexture()&&P->SpellSprite->IsVisible()&&!P->Sprite->IsVisible(),TEXT("Imported caster body replaces placeholder"));
        Check(P->GetSpellFrameIndex()==Frame,TEXT("Requested authored animation frame is rendered"));
        Check(RogueWorldProjection::ScreenDirection(P->GetCasterVisualCoreLocation()-Position).IsNearlyZero(.01),TEXT("Core and collision are projected together"));
    };
    if(Scene==0)
    {
        for(int32 I=0;I<8;++I)
        {const FVector Direction=Right.RotateAngleAxis(I*45.f,FVector::UpVector);Ember(Origin+Direction*245,Direction,I%4);}
    }
    else if(Scene==1)
    {
        for(int32 I=0;I<4;++I)
        {
            Ember(Origin+Right*((I-1.5f)*170)+Down*-130,Right,I);
            auto* Staff=ARogueProjectile::SpawnBounded(GetWorld(),Origin+Right*((I-1.5f)*170)+Down*150);
            if(Staff){Staff->InitializeWeapon(Right,17,0,ERogueWeapon::Staff,1,900);Staff->Tick(.001f);
                Check(!Staff->HasCasterProjectileVisual()&&Staff->SpellSprite->GetArtTexture()&&Staff->SpellSprite->GetArtTexture()->GetPathName().Contains(TEXT("Host/T_BasicProjectiles")),TEXT("Existing purple player staff provides gameplay-scale comparison"));}
        }
    }
    else
    {
        for(int32 I=0;I<2;++I)
        {
            auto* Enemy=GetWorld()->SpawnActor<ARogueEnemy>(Origin+Right*(I==0?-290.f:290.f)-Down*110,FRotator::ZeroRotator);
            Enemy->Initialize(I==0?2:11,1);G->Enemies.Add(Enemy);
            const FVector Aim=(Origin-Enemy->GetActorLocation()).GetSafeNormal2D();
            Enemy->Sprite->SetWorldFacing(Aim);Enemy->FireOrb(Aim,330);
        }
        int32 Count=0;
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())
        {It->Tick(.2f);++Count;Check(It->HasCasterProjectileVisual()&&It->GetHitRadius()==16,TEXT("Real caster firing path uses ember artwork with original hit radius"));}
        Check(Count==2,TEXT("Ordinary and elite caster each produce one real projectile"));
    }
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->PlayerCameraManager->UpdateCamera(0);
}
void URogueCasterProjectileVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Rendered screenshot saved: ")+Shot);
    auto Report=MakeShared<FJsonObject>();Report->SetNumberField(TEXT("passed"),Checks.Num()-Failures);Report->SetNumberField(TEXT("failures"),Failures);
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));Report->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));Report->SetArrayField(TEXT("screenshots"),Values);
    FString Json;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueCasterProjectileVisualAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/CasterProjectileVisual"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueCasterLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>60){Check(false,TEXT("Bounded visual review finishes"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!G||!G->Hero||!G->Progression||!G->Divinity||Now-Started<4)return;
    if(Scene>=UE_ARRAY_COUNT(CaptureNames)){Finish();return;}
    if(!bPrepared)
    {
        Check(!G->Progression->IsPersistentProfile(),TEXT("Visual fixture uses a disposable profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        if(Scene==0)
        {
            G->StartRun();Origin=G->Hero->GetActorLocation();
            for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Origin,true);
        }
        Prepare(G);bPrepared=true;bShot=false;PreparedAt=Now;return;
    }
    if(!bShot&&Now-PreparedAt>1)
    {const FString Name=FString(CaptureNames[Scene])+TEXT(".png");Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;}
    if(bShot&&Now-PreparedAt>1.5){++Scene;bPrepared=false;}
}
