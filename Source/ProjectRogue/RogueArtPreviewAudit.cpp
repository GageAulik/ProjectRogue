#include "RogueArtPreviewSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RoguePlayerController.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueExpedition.h"
#include "RogueArtSpriteComponent.h"
#include "RogueArtPreviewProjection.h"
#include "RogueArtPreviewCharacterComponent.h"
#include "RogueSpiritFlock.h"
#include "RogueSettings.h"
#include "RogueVFX.h"
#include "RoguePickup.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "InputCoreTypes.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
FString Json(FString Text)
{Text.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Text.ReplaceInline(TEXT("\""),TEXT("\\\""));Text.ReplaceInline(TEXT("\n"),TEXT("\\n"));Text.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Text+TEXT("\"");}
void Tap(ARoguePlayerController* PC,FKey Key)
{
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.f));PC->PlayerTick(1.f/60.f);
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));PC->PlayerTick(1.f/60.f);
}
}
void URogueArtPreviewSubsystem::Check(bool Passed,const FString& Name)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE ART PREVIEW %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueArtPreviewSubsystem::ProtectPlayerFiles()
{
    OutputFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/ArtPreview"));
    FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueArtPreviewLabel="),Label))OutputFolder/=FPaths::MakeValidFileName(Label);
    IFileManager::Get().MakeDirectory(*OutputFolder,true);
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved"))};
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Paths;IFileManager::Get().FindFilesRecursive(Paths,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const TCHAR* Relative:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {
            const FString Path=Root/Relative;if(IFileManager::Get().FileExists(*Path))Paths.Add(Path);else AbsentFiles.Add(Path);
        }
        for(const FString& Path:Paths)
        {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Readable protected player file: ")+Path);ProtectedFiles.Add(Path,MoveTemp(Bytes));}
    }
}
bool URogueArtPreviewSubsystem::Shot(const FString& Name)
{
    if(bAuditShot)return StageTime>=.55f;
    CheckArchitectureProjection(Name);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))
        Check(HUD->GetTextOverflowCount()==0,TEXT("Preview labels stay within their margins: ")+Name);
    Shots.Add(Name);bAuditShot=true;StageTime=0;
    FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);return false;
}
void URogueArtPreviewSubsystem::CheckArchitectureProjection(const FString& CaptureName)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Material=Arch?Cast<UMaterialInstanceDynamic>(Arch->GetMaterial(0)):nullptr;
    const bool Imported=Material&&Material->GetMaterial()&&Material->GetMaterial()->GetName()==TEXT("M_ArtPreviewArch");
    Check(Imported,TEXT("Arch uses the imported two-anchor material: ")+CaptureName);
    if(!Imported||!PC)return;
    const float A=Material->K2_GetScalarParameterValue(TEXT("ArchVerticalScale"));
    const float B=Material->K2_GetScalarParameterValue(TEXT("ArchShear"));
    const float Width=Material->K2_GetScalarParameterValue(TEXT("ArchWidth"));
    const float Height=Material->K2_GetScalarParameterValue(TEXT("ArchHeight"));
    const FLinearColor DownParameter=Material->K2_GetVectorParameterValue(TEXT("ArchWorldDown"));
    const FVector Down(DownParameter.R,DownParameter.G,DownParameter.B);
    Check(FMath::IsNearlyEqual(Width,RogueArtPreviewProjection::Width,.01f)&&FMath::IsNearlyEqual(Height,RogueArtPreviewProjection::Height,.01f)&&
        Down.Equals(-GetViewUp(),.001f),TEXT("Actual arch material dimensions and facing match the live camera: ")+CaptureName);
    // Read the real component transform and material inputs, then evaluate the
    // vertex displacement used by the imported shader. The independent oracle
    // is each unchanged collision point projected by the actual player camera.
    const auto Vertex=[&](FVector2D UV)
    {
        return Arch->GetComponentTransform().TransformPosition(FVector((UV.X-.5)*100.,(UV.Y-.5)*100.,0))+
            Down*((A-1.f)*(UV.Y-.5)*Height+B*(UV.X-.5)*Width);
    };
    if(AuditPillarPositions.IsEmpty())AuditPillarPositions=Pillars;
    const FVector2D Feet[]={RogueArtPreviewProjection::LeftFoot(),RogueArtPreviewProjection::RightFoot()};
    Check(Pillars.Num()==2&&AuditPillarPositions.Num()==2,TEXT("Arch retains exactly two collision piers: ")+CaptureName);
    if(Pillars.Num()!=2||AuditPillarPositions.Num()!=2)return;
    for(int32 Index=0;Index<2;++Index)
    {
        FVector2D Painted=FVector2D::ZeroVector,Ground=FVector2D::ZeroVector,Top=FVector2D::ZeroVector;
        const bool Projected=PC->ProjectWorldLocationToScreen(Vertex(Feet[Index]),Painted)&&
            PC->ProjectWorldLocationToScreen(Pillars[Index],Ground)&&
            PC->ProjectWorldLocationToScreen(Vertex(Feet[Index]-FVector2D(0,.25)),Top);
        Check(Projected&&FVector2D::Distance(Painted,Ground)<.75f&&Pillars[Index].Equals(AuditPillarPositions[Index],.01f),
            FString::Printf(TEXT("Pier %d painted foot stays on its fixed projected collision point: %s"),Index+1,*CaptureName));
        Check(Projected&&FMath::Abs(Top.X-Painted.X)<.5&&Top.Y<Painted.Y-30.,
            FString::Printf(TEXT("Pier %d stays upright in the live camera: %s"),Index+1,*CaptureName));
    }
}
void URogueArtPreviewSubsystem::TickAudit(float Dt)
{
    StageTime+=FMath::Max(0.f,Dt);
    if(Elapsed>45.f||FPlatformTime::Seconds()-WallStarted>120.f)
    {Check(false,TEXT("Bounded art preview completed on time"));FinishAudit();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    if(!Game||!Game->Hero||!PC||!Flock)return;
    if(Stage==1&&StageTime>=1.2f&&!bAuditShot)
    {
        Check(bOblique&&Game->Hero->Camera->GetRelativeRotation().Equals(FRotator(-50,-45,0),.01f),TEXT("New oblique camera is the default"));
        FVector2D ProjectionA,ProjectionB;int32 ViewWidth=0,ViewHeight=0;PC->GetViewportSize(ViewWidth,ViewHeight);
        PC->ProjectWorldLocationToScreen(Game->Hero->GetActorLocation(),ProjectionA);
        PC->ProjectWorldLocationToScreen(Game->Hero->GetActorLocation()+GetViewRight()*100.f,ProjectionB);
        Check(FMath::IsNearlyEqual((ProjectionB-ProjectionA).Size(),double(ViewWidth)*100./CameraWidth,1.),TEXT("Actual screen projection preserves the chosen horizontal camera width"));
        Check(Flock->GetVisibleBirdCount()==10&&FMath::IsNearlyEqual(Flock->GetRadius(),Game->Divinity->GetBirdSwarmRadius(),.01f),TEXT("Rank one flock follows the actual aura radius"));
        Check(Game->Divinity->GetRank(TEXT("BirdSwarm"))==1&&Game->Divinity->GetPanSnapshot().BirdPulseCount>0,TEXT("Real Bird Swarm timing runs in the playable scene"));
        InitialRadius=Flock->GetRadius();if(!Flock->GetBirds().IsEmpty())InitialBirdSize=Flock->GetBirds()[0].Size;
        if(auto* FX=ARogueVFXSystem::Get(Game,false))Check(!FX->GetActiveSprites().ContainsByPredicate([](const auto& Sprite){return Sprite.PersistentId==TEXT("PanBirdSwarm");}),TEXT("Legacy ground flock is absent only in the preview"));
        for(const FVector& Pillar:Pillars)
        {
            Check(!ResolveMovement(Pillar,Pillar,24).Equals(Pillar,.5f),TEXT("Painted pier has a grounded collision footprint"));
            Check(!ARogueHero::HasClearMeleePath(Game,Pillar-FVector(90,0,0),Pillar+FVector(90,0,0),3),TEXT("Melee cannot pass through the same pier"));
        }
        const FVector Gap=(Pillars[0]+Pillars[1])*.5;
        Check(ResolveMovement(Gap,Gap,24).Equals(Gap,.5f),TEXT("Arch opening remains walkable"));
        Shot(TEXT("01-Oblique-Rank1.png"));return;
    }
    if(Stage==1&&bAuditShot&&StageTime>=.55f)
    {
        Tap(PC,EKeys::Three);Flock->Tick(0);Check(BirdRank==3&&Game->Divinity->GetRank(TEXT("BirdSwarm"))==3,TEXT("Actual rank-three control grants three real gifts"));
        Check(Flock->GetRadius()>InitialRadius&&!Flock->GetBirds().IsEmpty()&&Flock->GetBirds()[0].Size.Equals(InitialBirdSize,.01f),TEXT("Rank growth widens paths without enlarging individual birds"));
        Stage=2;StageTime=0;bAuditShot=false;
    }
    else if(Stage==2&&StageTime>=1.f&&!bAuditShot)Shot(TEXT("02-Oblique-Rank3.png"));
    else if(Stage==2&&bAuditShot&&StageTime>=.55f)
    {
        const FVector Position=Game->Hero->GetActorLocation();Tap(PC,EKeys::C);Flock->Tick(0);
        Check(!bOblique&&Game->Hero->Camera->GetRelativeRotation().Equals(FRotator(-60,-45,0),.01f)&&Game->Hero->GetActorLocation().Equals(Position,.01f),TEXT("Camera control changes pitch while preserving the ground direction and gameplay coordinates"));
        Stage=3;StageTime=0;bAuditShot=false;
    }
    else if(Stage==3&&StageTime>=.7f&&!bAuditShot)Shot(TEXT("03-Steeper-Rank3.png"));
    else if(Stage==3&&bAuditShot&&StageTime>=.55f)
    {Tap(PC,EKeys::One);Check(Game->Divinity->GetRank(TEXT("BirdSwarm"))==1,TEXT("Rank-one control returns through fresh real acquisitions"));Stage=4;StageTime=0;bAuditShot=false;}
    else if(Stage==4&&StageTime>=.7f&&!bAuditShot)Shot(TEXT("04-Steeper-Rank1.png"));
    else if(Stage==4&&bAuditShot&&StageTime>=.55f)
    {
        Tap(PC,EKeys::C);Tap(PC,EKeys::R);Stage=5;StageTime=0;bAuditShot=false;
        Check(Game->Kills==0&&Game->RunLoot.IsEmpty()&&Game->Hero->Health==Game->Hero->Stats.MaxHealth,TEXT("Reset control refreshes the transient sparring scene"));
    }
    else if(Stage==5&&!bAuditShot&&IsValid(SparringEnemy)&&SparringEnemy->TelegraphRemaining>.3f)
    {
        Check(SparringEnemy->Kind==4&&SparringEnemy->HasCommittedAttack(),TEXT("Sparring opponent produces a genuine directional attack warning"));
        Shot(TEXT("05-Oblique-Warning.png"));
    }
    else if(Stage==5&&bAuditShot&&StageTime>=.55f)
    {
        Tap(PC,EKeys::Escape);const float Clock=Flock->GetElapsedTime();
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())
        {
            const float Original=Settings->CombatEffectsScale;Settings->CombatEffectsScale=0;Flock->Tick(0);
            Check(Flock->GetVisibleBirdCount()==0&&Flock->GetElapsedTime()==Clock,TEXT("Disabled effects hide the flock while paused without advancing animation"));
            Settings->CombatEffectsScale=Original;Flock->Tick(0);
            Check(Flock->GetVisibleBirdCount()==10&&Flock->GetElapsedTime()==Clock,TEXT("Restoring effects while paused restores the same live flock"));
        }
        Tap(PC,EKeys::Escape);
        const FVector Gap=(Pillars[0]+Pillars[1])*.5;
        Game->Hero->SetActorLocation(Gap-GetViewUp().GetSafeNormal2D()*75.f);AuditMoveStart=Game->Hero->GetActorLocation();
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W,IE_Pressed,1.f));Stage=6;StageTime=0;bAuditShot=false;
    }
    else if(Stage==6&&StageTime>=.46f&&!bAuditShot)
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W,IE_Released,0.f));PC->PlayerTick(1.f/60.f);
        const FVector Movement=Game->Hero->GetActorLocation()-AuditMoveStart;
        Check(Movement.Size2D()>90.f&&FVector::DotProduct(Movement.GetSafeNormal2D(),GetViewUp().GetSafeNormal2D())>.95f,TEXT("W moves Keiana toward screen-up through the real arch opening"));
        UpdateArchitecture();Check(Arch&&Arch->GetArtTint().A<1.f,TEXT("Foreground arch preserves the player silhouette while its feet remain solid"));
        Shot(TEXT("06-Arch-Passage.png"));
    }
    else if(Stage==6&&bAuditShot&&StageTime>=.55f)
    {
        const int32 BeforeRespawn=Respawns;const int32 BeforeKills=Game->Kills;
        if(IsValid(SparringEnemy)&&!SparringEnemy->bDead)SparringEnemy->TakeHit(SparringEnemy->Health+100.f,false,0,false,TEXT("Effect.ArtPreviewAudit"));
        Check(Game->Kills==BeforeKills+1&&Game->RunObols==0&&Game->RunLoot.IsEmpty()&&Game->Expedition->GetOutstandingExperience()==0,TEXT("Real sparring death has no loot or progression rewards"));
        InitialRadius=float(BeforeRespawn);Stage=7;StageTime=0;bAuditShot=false;
    }
    else if(Stage==7&&StageTime>=2.4f)
    {
        Check(Respawns>int32(InitialRadius)&&IsValid(SparringEnemy)&&!SparringEnemy->bDead,TEXT("One living sparring opponent respawns after its real death"));
        int32 Alive=0;for(const ARogueEnemy* Enemy:Game->Enemies)if(IsValid(Enemy)&&!Enemy->bDead)++Alive;
        Check(Alive==1,TEXT("Preview never accumulates an enemy wave"));
        int32 Pickups=0;for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())++Pickups;
        Check(Pickups==0,TEXT("No expedition pickups materialize in the isolated court"));
        FinishAudit();
    }
}

void URogueArtPreviewSubsystem::FinishAudit()
{
    if(bFinished||!bAudit)return;bFinished=true;
    for(const auto& Entry:ProtectedFiles)
    {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Entry.Key)&&Bytes==Entry.Value,TEXT("Player file unchanged: ")+Entry.Key);}
    for(const FString& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No settings file created: ")+Path);
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Saves;IFileManager::Get().FindFilesRecursive(Saves,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const FString& Save:Saves)Check(ProtectedFiles.Contains(Save),TEXT("No player save created: ")+Save);
    }
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>0,TEXT("Screenshot written: ")+Name);
    FString Report=FString::Printf(TEXT("{\"passes\":%d,\"failures\":%d,\"seconds\":%.3f,\"method\":\"Isolated playable art court with real combat, rank acquisition, movement and warning states\",\"checks\":["),Checks.Num()-Failures,Failures,Elapsed);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")));
    UE_LOG(LogTemp,Display,TEXT("ROGUE ART PREVIEW COMPLETE: %d passed, %d failed; %s"),Checks.Num()-Failures,Failures,*OutputFolder);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
