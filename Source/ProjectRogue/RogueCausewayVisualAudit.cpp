#include "RogueCausewayVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueMaps.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueCausewayArt.h"
#include "RogueCausewayCombat.h"
#include "RogueCausewaySchedule.h"
#include "RogueCausewayWorld.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueSettings.h"
#include "RogueWarningSigil.h"
#include "RogueDunesBolt.h"
#include "RogueAudio.h"
#include "RogueVFX.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "MaterialShaderPrecompileMode.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

bool URogueCausewayVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueCausewayVisualAudit"));}
void URogueCausewayVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("CAUSEWAY VISUAL %s"),*Checks.Last());}

void URogueCausewayVisualAudit::Prepare(ARogueGameMode* G)
{
    ARogueVFXSystem::ResetWorld(this);
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It){It->CancelSpecialAttack();It->Destroy();}
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It)It->Destroy();
    G->Enemies.Reset();G->Boss=nullptr;G->Miniboss=nullptr;G->InvalidateEnemySeparation();
    G->Phase=ERoguePhase::Playing;G->AnnouncementRemaining=0;G->bRunOverviewOpen=false;
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    G->Hero->SetActorLocation(Arena->ToLocalPosition(FVector::ZeroVector));
    G->Hero->Health=G->Hero->Stats.MaxHealth;
    G->Hero->SetMoveInput(FVector2D::ZeroVector);
    if(Scene<18)
    {
        const int32 Group=Scene/3,Pose=Scene%3;
        const int32 First=Group==5?41:25+Group*3,Count=Group==5?1:Group==4?4:3;
        G->Hero->SetActorLocation(Arena->ToLocalPosition(Down*210.f));
        G->RunTime=Group<2?120.f:Group==2?1200.f:Group==3?1500.f:Group==4?1020.f:1800.f;
        for(int32 I=0;I<Count;++I)
        {
            const FVector P=Arena->ToLocalPosition(Right*((I-(Count-1)*.5f)*235.f)+Down*(Group==4?230.f:120.f));
            ARogueEnemy* Enemy=G->SpawnEnemy(First+I,&P);
            Check(Enemy!=nullptr,FString::Printf(TEXT("Production kind %d spawned"),First+I));if(!Enemy)continue;
            TArray<URogueArtSpriteComponent*> Components;Enemy->GetComponents(Components);
            bool Found=false;for(auto* Art:Components)if(Art->IsVisible()&&Art->GetArtTexture()&&Art->GetArtTexture()->GetPathName().Contains(TEXT("MourningCauseway")))Found=true;
            Check(Found,FString::Printf(TEXT("Production kind %d has imported visible art"),First+I));
            if(First==41)G->Boss=Enemy;
#if WITH_DEV_AUTOMATION_TESTS
            if(Pose>0)
            {
                if(Enemy->Kind==ARogueEnemy::GraveCantorKind)
                {
                    const FVector CorpsePosition=P+Right*80.f;
                    if(auto* Victim=G->SpawnEnemy(ARogueEnemy::OathboundHopliteKind,&CorpsePosition))
                        Victim->TakeHit(Victim->MaxHealth*100.f,false);
                }
                Check(Enemy->DebugBeginCausewayAttack(0,First==41?3:1),TEXT("Authored attack enters its warning"));
                if(Pose==2)Enemy->Tick(Enemy->TelegraphRemaining+.02f);
            }
#endif
        }
    }
    else if(Scene==18||Scene==19)
    {
        FVector Position;Check(G->Divinity->GetDivineSparkMarker(Position,Scene-18),TEXT("Independent chalice remains available"));
        G->Hero->SetActorLocation(Position+Down*150.f);Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
        G->Divinity->Tick(.3f);Check(G->Divinity->GetDivineSparkActor(Scene-18)!=nullptr,TEXT("Approaching a chalice restores its real pickup"));
        G->RunTime=Scene==18?600.f:900.f;
    }
    else if(Scene==20)
    {
        G->RunTime=60.f;G->ResetCausewaySchedule();G->TickCausewayProcessions();
        Check(G->Enemies.Num()==RogueCausewaySchedule::ProcessionMembers*2,TEXT("Both original processions spawn in their own reserved slots"));
        G->Hero->SetActorLocation(Arena->ToLocalPosition(FVector(-22500,0,0)));
    }
    else if(Scene==21)
    {
        G->RunTime=1450.f;const FVector Center=Arena->ToLocalPosition(FVector::ZeroVector);
        G->Expedition->Reset();Arena->RefreshStreaming(Center,true);
        for(int32 I=0;I<800;++I)G->Expedition->SpawnExperience(Center+Right*((I%32-15.5f)*24.f)+Down*((I/32-12.f)*22.f),3);
        G->Hero->SetActorLocation(Center+Down*540.f);
        for(int32 I=0;I<20;++I)G->Expedition->Tick(.2f);
        Check(G->Expedition->GetOutstandingExperience()==2400,TEXT("Dense ground field retains all 2400 raw XP"));
    }
    else if(Scene==22)
    {
        G->Hero->SetActorLocation(Arena->ToLocalPosition(FVector(4608,-980,0)));
        G->RunTime=750.f;
        Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);G->Expedition->RefreshPresentation();
        G->Expedition->RefreshInteractionFocus();G->Expedition->Interact();G->Expedition->Choose(0);
        Check(G->Expedition->GetCausewayBrazierCount()==1,TEXT("The actual brazier interaction lights its persistent presentation"));
    }
    else if(Scene==23)
    {
        G->Hero->SetActorLocation(Arena->ToLocalPosition(FVector(23700,0,0)));G->RunTime=1500.f;
    }
    else
    {
        G->RunTime=1600.f;FRandomStream R(81623);
        for(int32 I=0;I<120;++I)
        {
            FVector P=Arena->ToLocalPosition(FVector(R.FRandRange(-750,750),R.FRandRange(-700,700),0));
            if(FVector::DistSquared2D(P,G->Hero->GetActorLocation())<FMath::Square(190.f))continue;
            G->SpawnEnemy(RogueCausewaySchedule::AmbientKind(1600.f,R),&P);
        }
    }
    Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);G->Expedition->RefreshPresentation();G->Divinity->Tick(.3f);G->PowerScrolls->Tick(.3f);
    G->Hero->Camera->SetOrthoWidth(RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth));
    G->Hero->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* C:Sprites)C->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* C:Art)C->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)){PC->SetMouseLocation(4,4);if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);}
}

void URogueCausewayVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Game-rendered capture saved: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("failures"),Failures);R->SetNumberField(TEXT("checks"),Checks.Num());
    R->SetNumberField(TEXT("width"),Width);R->SetNumberField(TEXT("height"),Height);
    R->SetStringField(TEXT("fixture"),TEXT("Transient profile; production map, actors, art, attack warnings and release states at unchanged gameplay camera. Frozen capture fixture, not a balance simulation."));
    TArray<TSharedPtr<FJsonValue>> A;for(const FString& C:Checks)A.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("results"),A);
    A.Reset();for(const FString& S:Shots)A.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),A);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueCausewayVisualAudit::Tick(float DeltaSeconds)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;FString Label,UserDir;FParse::Value(FCommandLine::Get(),TEXT("CausewayLabel="),Label);
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/MourningCauseway/Visual")/FPaths::MakeValidFileName(Label));
        IFileManager::Get().MakeDirectory(*Folder,true);
        Check(FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir)&&!UserDir.IsEmpty(),TEXT("Explicit isolated UserDir"));
        if(Failures){Finish();return;}
    }
    if(Now-Started>240.){Check(false,TEXT("Capture completed within four minutes"));Finish();return;}
    ARogueGameMode* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!G||!G->Hero||!G->Progression||!G->Divinity||!G->Expedition||!G->PowerScrolls||!PC||Now-Started<4.)return;
    if(!bReady)
    {
        Check(!G->Progression->IsPersistentProfile(),TEXT("Startup profile is isolated"));if(Failures){Finish();return;}
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
        Profile->RecordExpeditionVictory(RogueMaps::Shores());Profile->RecordExpeditionVictory(RogueMaps::Dunes());
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        Check(Arena.IsValid(),TEXT("Production streaming arena present"));if(!Arena.IsValid()){Finish();return;}
        TArray<UObject*> Warm;TArray<UMaterialInterface*> Materials;
        for(const auto& S:RogueCausewayArt::Sheets)
        {
            auto* T=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Art/MourningCauseway/%s/T_%s.T_%s"),S.Directory,S.Name,S.Name));
            Check(T!=nullptr,FString(TEXT("Imported asset: "))+S.Name);if(T){Assets.Add(T);Warm.Add(T);}
        }
        for(const TCHAR* Path:{TEXT("/Game/Art/MourningCauseway/Animation/M_CausewayAnimation.M_CausewayAnimation"),TEXT("/Game/Art/AshenDunes/M_DunesWarning.M_DunesWarning"),
            TEXT("/Game/Art/MourningCauseway/Warnings/M_CausewayWarning.M_CausewayWarning"),TEXT("/Game/Art/MourningCauseway/Warnings/M_CausewayRibbonWarning.M_CausewayRibbonWarning")})
        {
            auto* M=LoadObject<UMaterialInterface>(nullptr,Path);
            Check(M!=nullptr,FString(TEXT("Imported material: "))+Path);
            if(M){Materials.Add(M);Assets.Add(M);Warm.Add(M);}
        }
        FAssetCompilingManager::Get().FinishCompilationForObjects(Warm);
        for(auto* M:Materials){M->GetMaterial()->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);M->EnsureIsComplete();}
        FlushRenderingCommands();
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()){Settings->CameraShakeScale=0.f;Settings->InterfaceScale=1.f;}
        Check(G->SelectExpedition(RogueMaps::Causeway()),TEXT("Dunes victory unlocks Causeway selection"));G->StartRun();
        Check(G->RunDuration==1800.f&&G->Divinity->GetDivineSparkRewardCount()==2&&G->PowerScrolls->GetRecordCount()==6,TEXT("Normal run starts with 30 minutes, two chalices and six acquisition records"));
        PC->GetViewportSize(Width,Height);bReady=true;return;
    }
    if(Scene>=25){Finish();return;}
    if(!bPrepared){Prepare(G);bPrepared=true;bShot=false;PreparedAt=FPlatformTime::Seconds();return;}
    if(!bShot&&Now-PreparedAt>1.2)
    {
        const FString Name=FString::Printf(TEXT("%02d-%s.png"),Scene+1,Scene<18?TEXT("Roster-Attack"):Scene==18?TEXT("West-Chalice"):Scene==19?TEXT("East-Chalice"):Scene==20?TEXT("Funeral-Procession"):Scene==21?TEXT("XP-Crystals"):Scene==22?TEXT("Memorial-Brazier"):Scene==23?TEXT("Causeway-End"):TEXT("Final-Host"));
        Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;
    }
    if(bShot&&Now-PreparedAt>1.8){++Scene;bPrepared=false;}
}
