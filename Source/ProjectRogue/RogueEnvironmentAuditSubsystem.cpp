#include "RogueEnvironmentAuditSubsystem.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RoguePickup.h"
#include "RogueHUD.h"
#include "RoguePlayerController.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueExpedition.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueMinimap.h"
#include "RogueEnvironmentLayout.h"
#include "RogueLobbyLayout.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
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
#include "InputCoreTypes.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"

namespace
{
FString EnvironmentAuditJson(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));
    return TEXT("\"")+Value+TEXT("\"");
}
FVector OriginOffset(const ARogueArena* Arena)
{
    return FVector(double(Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,double(Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0);
}
}

bool URogueEnvironmentAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FParse::Param(FCommandLine::Get(),TEXT("RogueEnvironmentAudit"));
}
bool URogueEnvironmentAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game;}
void URogueEnvironmentAuditSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);WallStarted=FPlatformTime::Seconds();ProtectPlayerFiles();
}
void URogueEnvironmentAuditSubsystem::Check(bool Passed,const FString& Name)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE ENVIRONMENT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueEnvironmentAuditSubsystem::ProtectPlayerFiles()
{
    OutputFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Environment"));
    FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueEnvironmentLabel="),Label))OutputFolder/=FPaths::MakeValidFileName(Label);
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
        {
            TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Readable protected player file: ")+Path);
            ProtectedFiles.Add(Path,MoveTemp(Bytes));
        }
    }
}
void URogueEnvironmentAuditSubsystem::Next(int32 NextStage) {Stage=NextStage;StageTime=0;bShot=false;}
void URogueEnvironmentAuditSubsystem::Screenshot(const FString& Name)
{
    if(bShot)return;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))
        Check(HUD->GetTextOverflowCount()==0,TEXT("No UI text overflow in ")+Name);
    bShot=true;StageTime=0;Shots.Add(Name);
    FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
}
void URogueEnvironmentAuditSubsystem::CheckPresentation(ARogueGameMode* Game,ARogueArena* Arena,const FString& Context)
{
    Check(!Game->bArtPreview,TEXT("Normal production presentation remains active: ")+Context);
    Check(Game->Hero->Camera&&Game->Hero->Camera->GetComponentRotation().Equals(FRotator(-50,-45,0),.02f),TEXT("Approved production camera: ")+Context);
    Check(Game->Hero->Sprite&&Game->Hero->Sprite->IsVisible(),TEXT("Original player sprite remains visible: ")+Context);
    TSet<FName> Textures;int32 Live=0,Missing=0;
    TInlineComponentArray<URogueArtSpriteComponent*> Art(Arena);
    for(const auto* Piece:Art)
    {
        if(!IsValid(Piece)||!Piece->IsRegistered()||!Piece->IsVisible())continue;
        ++Live;
        if(Piece->GetArtTexture()&&Piece->GetMaterial(0))Textures.Add(Piece->GetArtTexture()->GetFName());else ++Missing;
    }
    // Expedition stations belong to their actual interactable actors, rather
    // than decorative copies attached to the terrain actor.
    if(!Arena->bSanctuary)
        for(TActorIterator<ARogueWorldInteractable> It(GetWorld());It;++It)
            if(!It->IsActorBeingDestroyed()&&It->Art&&It->Art->IsVisible()&&It->Art->GetArtTexture()&&It->Art->GetMaterial(0))
                Textures.Add(It->Art->GetArtTexture()->GetFName());
    Check(Live>0&&Missing==0,TEXT("Visible environment sprites retain loaded textures and materials: ")+Context);
    if(Arena->bSanctuary)
    {
        for(const TCHAR* Name:{TEXT("T_Lobby_AchievementMirror"),TEXT("T_Lobby_Forge"),TEXT("T_Lobby_Dealer"),
            TEXT("T_Lobby_Armory"),TEXT("T_Lobby_TalentShrine"),TEXT("T_Lobby_BlessingAltar"),
            TEXT("T_Lobby_DifficultyShrine"),TEXT("T_Lobby_Column"),TEXT("T_Lobby_Campfire")})
            Check(Textures.Contains(FName(Name)),FString::Printf(TEXT("Authored lobby uses native %s: %s"),Name,*Context));
        TSet<FName> Materials;
        TInlineComponentArray<UStaticMeshComponent*> Meshes(Arena);
        for(const auto* Piece:Meshes)
            if(IsValid(Piece)&&Piece->IsRegistered()&&Piece->IsVisible())
                if(auto* Material=Piece->GetMaterial(0);Material&&Material->GetMaterial())
                    Materials.Add(Material->GetMaterial()->GetFName());
        for(const TCHAR* Name:{TEXT("M_LobbySprite"),TEXT("M_LobbyEmission"),TEXT("M_LobbyStone"),TEXT("M_LobbyCourt"),TEXT("M_LobbyWater")})
            Check(Materials.Contains(FName(Name)),FString::Printf(TEXT("Authored lobby uses %s: %s"),Name,*Context));
        const auto* Fire=Art.FindByPredicate([](const URogueArtSpriteComponent* Piece)
            {return IsValid(Piece)&&Piece->IsVisible()&&Piece->ComponentHasTag(TEXT("LobbyCampfire"));});
        Check(Fire&&(*Fire)->GetUVSize().Equals(FVector2D(.25,.5),.00001),
            TEXT("Lobby fire uses the approved eight-frame 4-by-2 atlas: ")+Context);
    }
    else
    {
        for(const TCHAR* Name:{TEXT("T_Architecture"),TEXT("T_Nature"),TEXT("T_Stations")})
            Check(Textures.Contains(FName(Name)),FString::Printf(TEXT("Actual environment uses %s: %s"),Name,*Context));
        Check(Arena->GetAmbientAnimationCount()>0,TEXT("Ambient environmental animation is active: ")+Context);
        Check(Arena->GetActiveChunkCount()>0&&Arena->GetActiveChunkCount()<=FMath::Square(ARogueArena::StreamRadius*2+1),TEXT("Terrain presentation remains bounded: ")+Context);
    }
}
void URogueEnvironmentAuditSubsystem::CheckSites(ARogueGameMode* Game,ARogueArena* Arena,bool bRemember)
{
    int32 Visible=0,Reachable=0,Remembered=0;
    TArray<FRogueMinimapMarker> Markers;
    Game->Expedition->QueryMinimap(Game->Hero->GetActorLocation(),10000.f,Markers,1000);
    for(TActorIterator<ARogueWorldInteractable> It(GetWorld());It;++It)
    {
        if(It->IsActorBeingDestroyed())continue;
        ++Visible;const FVector Location=It->GetActorLocation();
        Check(It->HasVisibleBody(),TEXT("Streamed site body visible: ")+It->GetSiteName());
        // Test collision independently of the generation layout: the actual site
        // and all four approaches must remain accessible to a player-size circle.
        bool Open=ARogueArena::ResolveMovement(Location,Location,24.f,Game).Equals(Location,.1f);
        for(const FVector Direction:{FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0)})
        {
            const FVector Approach=Location+Direction*100.f;
            Open&=ARogueArena::ResolveMovement(Approach,Location,24.f,Game).Equals(Location,.1f);
        }
        if(Open)++Reachable;
        const FVector Logical=Location+OriginOffset(Arena);
        if(bRemember)SitePositions.Add(It->SiteId,Logical);
        else if(const FVector* Before=SitePositions.Find(It->SiteId))
        {
            ++Remembered;Check(Before->Equals(Logical,.1f),TEXT("Revisited site retains its logical position: ")+It->GetSiteName());
        }
        if(FVector::DistSquared2D(Location,Game->Hero->GetActorLocation())<FMath::Square(1800.f))
            Check(Markers.ContainsByPredicate([&](const FRogueMinimapMarker& Marker){return Marker.WorldPosition.Equals(Location,.1f);}),TEXT("Visible nearby site has a correctly positioned minimap marker: ")+It->GetSiteName());
    }
    Check(Visible>0&&Reachable==Visible,TEXT("Loaded sites have clear real collision approaches"));
    if(!bRemember)Check(Remembered>0,TEXT("Original sites reconstructed after streaming and rebase"));
}
void URogueEnvironmentAuditSubsystem::CheckNoLobbyParallax(ARogueArena* Arena,const FString& Context)
{
    TArray<FRogueParallaxSnapshot> Layers;Arena->GetParallaxSnapshots(Layers);
    int32 Tagged=0;TInlineComponentArray<URogueArtSpriteComponent*> Art(Arena);
    for(const auto* Piece:Art)if(IsValid(Piece)&&Piece->ComponentHasTag(TEXT("LobbyParallax")))++Tagged;
    Check(Layers.IsEmpty()&&Tagged==0&&Arena->GetForegroundFadeCount()==0,
        TEXT("Lobby has no active parallax layers or tagged foreground components: ")+Context);
}
void URogueEnvironmentAuditSubsystem::CheckHUD(ARogueGameMode* Game,ARoguePlayerController* PC,const FString& Context,float ExpectedXP,bool bObjective)
{
    auto* HUD=Cast<ARogueHUD>(PC->GetHUD());if(!HUD){Check(false,TEXT("HUD exists for ")+Context);return;}
    const FBox2D Timer=HUD->GetTimerHUDRect(),XP=HUD->GetExperienceHUDRect(),Objective=HUD->GetObjectiveHUDRect();
    const float Ratio=FMath::Clamp(float(Game->Experience)/FMath::Max(1,Game->ExperienceForNext),0.f,1.f);
    Check(FMath::IsNearlyEqual(Ratio,ExpectedXP,.001f),TEXT("Actual XP state matches captured fill: ")+Context);
    Check(Timer.bIsValid&&FMath::IsNearlyEqual(Timer.GetCenter().X,720.,.01)&&Timer.Min.Y>=0&&Timer.Max.Y<70,
        TEXT("Timer is compact and centered at the top: ")+Context);
    Check(XP.bIsValid&&XP.Min.X>0&&XP.Max.X<1440&&XP.Min.Y>850&&XP.Max.Y<900&&XP.GetSize().Y>=10,
        TEXT("Framed XP bar has bottom and side margins: ")+Context);
    Check(Objective.bIsValid==bObjective,TEXT("Objective bounds match the real active objective: ")+Context);
    if(bObjective)
        Check(FMath::IsNearlyEqual(Objective.GetCenter().X,720.,.01)&&Objective.Min.Y>=Timer.Max.Y+4&&Objective.Max.Y<200&&Objective.GetSize().X<600,
            TEXT("Objective sits below the timer in its own centered region: ")+Context);
    Check(HUD->GetTextOverflowCount()==0,TEXT("HUD timer, XP and objective text fit their bounds: ")+Context);
    HUDDiagnostics.Add(FString::Printf(TEXT("{\"stage\":%s,\"timeSeconds\":%.2f,\"xpRatio\":%.4f,\"objective\":%s,\"objectiveProgress\":%.4f,\"timerBounds\":[%.2f,%.2f,%.2f,%.2f],\"xpBounds\":[%.2f,%.2f,%.2f,%.2f],\"objectiveBounds\":[%.2f,%.2f,%.2f,%.2f]}"),
        *EnvironmentAuditJson(Context),Game->RunTime,Ratio,*EnvironmentAuditJson(Game->GetWorldObjectiveText()),Game->GetWorldObjectiveProgress(),
        Timer.Min.X,Timer.Min.Y,Timer.Max.X,Timer.Max.Y,XP.Min.X,XP.Min.Y,XP.Max.X,XP.Max.Y,
        Objective.bIsValid?Objective.Min.X:0.,Objective.bIsValid?Objective.Min.Y:0.,Objective.bIsValid?Objective.Max.X:0.,Objective.bIsValid?Objective.Max.Y:0.));
}
void URogueEnvironmentAuditSubsystem::PrepareHUDCapture(ARogueGameMode* Game,ARogueArena* Arena)
{
    SavedRunTime=Game->RunTime;SavedExperience=Game->Experience;SavedExperienceForNext=Game->ExperienceForNext;SavedLevel=Game->Level;
    if(const auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())SavedReadingScale=Settings->InterfaceScale;
    bool Found=false;FIntPoint Key;FVector Relative;
    for(int32 Radius=0;Radius<=16&&!Found;++Radius)for(int32 Y=-Radius;Y<=Radius&&!Found;++Y)for(int32 X=-Radius;X<=Radius&&!Found;++X)
    {
        if(FMath::Max(FMath::Abs(X),FMath::Abs(Y))!=Radius)continue;
        ERogueWorldSite Kind;FVector P;
        if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,P)&&Kind==ERogueWorldSite::SurvivalTrial)
        {Found=true;Key={X,Y};Relative=P;}
    }
    Check(Found,TEXT("An existing survival trial is available for the objective HUD review"));
    if(Found)
    {
        const FVector Logical=FVector(double(Key.X)*ARogueArena::ChunkSize,double(Key.Y)*ARogueArena::ChunkSize,0)+Relative;
        Game->Hero->SetActorLocation(Logical-OriginOffset(Arena));Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);
        Arena->RebaseIfNeeded();Game->Expedition->RefreshPresentation();Game->RefreshInteractionFocus();
        ObjectiveCenter=Game->Hero->GetActorLocation();
        Game->InteractWorld();Check(Game->HasRunInteractionChoice(),TEXT("The actual trial choice opens for HUD review"));
        Game->ChooseWorldInteraction(0);
        Check(Game->Expedition->HasActiveEncounter()&&!Game->GetWorldObjectiveText().IsEmpty(),TEXT("Accepting the trial activates the real objective HUD"));
        Game->Expedition->Tick(12.f);
        Check(Game->GetWorldObjectiveProgress()>.3f&&Game->GetWorldObjectiveProgress()<.4f,TEXT("Objective capture uses real elapsed trial progress"));
    }
    // Freeze only this isolated audit scene. Direct display values avoid XP
    // awards or director/boss triggers while showing full fill and long clocks.
    Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It)It->SetActorTickEnabled(false);
    for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)It->SetActorTickEnabled(false);
    Game->Phase=ERoguePhase::Playing;Game->ExperienceForNext=1000000;Game->Experience=370000;Game->RunTime=45.f;
}
void URogueEnvironmentAuditSubsystem::RestoreHUDCapture(ARogueGameMode* Game)
{
    Game->RunTime=SavedRunTime;Game->Experience=SavedExperience;Game->ExperienceForNext=SavedExperienceForNext;Game->Level=SavedLevel;
    if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())Settings->SetInterfaceScale(SavedReadingScale);
    Game->SetActorTickEnabled(true);Game->Hero->SetActorTickEnabled(true);
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It)It->SetActorTickEnabled(true);
    for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)It->SetActorTickEnabled(true);
}
void URogueEnvironmentAuditSubsystem::SetRiverKeys(ARoguePlayerController* PC,bool bPressed)
{
    const EInputEvent Event=bPressed?IE_Pressed:IE_Released;const float Value=bPressed?1.f:0.f;
    if(FMath::Abs(RiverScreenInput.X)>.05)
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(RiverScreenInput.X>0?EKeys::D:EKeys::A,Event,Value));
    if(FMath::Abs(RiverScreenInput.Y)>.05)
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(RiverScreenInput.Y>0?EKeys::S:EKeys::W,Event,Value));
}

void URogueEnvironmentAuditSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;
    const double TickWall=FPlatformTime::Seconds();
    const double FrameMilliseconds=LastTickWall>0?(TickWall-LastTickWall)*1000.:0.;LastTickWall=TickWall;
    Elapsed+=FMath::Max(0.f,DeltaTime);StageTime+=FMath::Max(0.f,DeltaTime);
    if(Stage==14&&!bShot&&StageTime>.5f&&StageTime<=3.5f&&FrameMilliseconds>0)CombatFrameMilliseconds.Add(FrameMilliseconds);
    if(Elapsed>120.f||FPlatformTime::Seconds()-WallStarted>300.)
    {Check(false,TEXT("Production environment audit completed within its bound"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
    if(!Game||!PC||!Arena||!Game->Hero||!Game->Progression||!Game->Expedition)return;
    if(AmbientWitness.IsValid()&&!AmbientWitness->GetUVMin().Equals(AmbientInitialUV,.00001))bAmbientAdvanced=true;
    if(!bReady)
    {
        Check(!Game->Progression->IsPersistentProfile(),TEXT("Audit starts with a nonpersistent profile before any gameplay"));
        if(Game->Progression->IsPersistentProfile()){Finish();return;}
        Check(Game->bInSanctuary&&Game->Phase==ERoguePhase::Preparation&&!Game->bArtPreview,TEXT("Audit begins in the normal sanctuary"));
        Check(Game->Progression->SelectCharacter(TEXT("StyxWolf")),TEXT("Temporary profile selects existing Keiana"));
        Game->Hero->ResetForRun();LobbyStart=Game->Hero->GetActorLocation();
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())
        {
            // Exercise both normal setters' save paths, then use the approved
            // default view. The explicit audit guard must suppress persistence.
            Settings->SetCameraWidth(1100.f);Settings->SetCameraWidth(1030.f);
        }
        bReady=true;Next(1);return;
    }
    // Audit-only health protection keeps visual traversal deterministic without
    // altering combat damage, enemy behaviour or any production default.
    Game->Hero->Health=Game->Hero->Stats.MaxHealth;
    if(Stage==1&&StageTime>.9f&&!bShot)
    {
        TInlineComponentArray<URogueArtSpriteComponent*> Art(Arena);
        for(auto* Piece:Art)if(Piece&&Piece->IsVisible()&&Piece->ComponentHasTag(TEXT("LobbyCampfire")))
        {AmbientWitness=Piece;AmbientInitialUV=Piece->GetUVMin();break;}
        Check(AmbientWitness.IsValid(),TEXT("The world campfire is available to witness its real manually driven animation"));
        CheckPresentation(Game,Arena,TEXT("sanctuary"));Screenshot(TEXT("01-Sanctuary.png"));
    }
    else if(Stage==1&&bShot&&StageTime>.6f)
    {
        CheckNoLobbyParallax(Arena,TEXT("initial sanctuary"));
        TInlineComponentArray<URogueArtSpriteComponent*> Art(Arena);
        for(auto* Piece:Art)if(Piece&&Piece->ComponentHasTag(TEXT("Quests")))
        {OcclusionWitness=Piece;InitialOpacity=Piece->GetArtTint().A;OcclusionStartPosition=Piece->GetComponentLocation();break;}
        Check(OcclusionWitness.IsValid(),TEXT("The grounded achievement mirror is available to verify retained world occlusion"));
        const FVector Behind=RogueLobbyLayout::StationFoot(8)+RogueWorldProjection::Forward().GetSafeNormal2D()*100.f;
        Check(ARogueArena::ResolveMovement(Behind,Behind,24.f,Game).Equals(Behind,.1f),TEXT("Mirror occlusion review uses a real walkable lobby position"));
        Game->Hero->SetActorLocation(Behind);Next(2);
    }
    else if(Stage==2&&StageTime>.8f&&!bShot)
    {
        OccludedOpacity=OcclusionWitness.IsValid()?OcclusionWitness->GetArtTint().A:1.f;
        Check(OcclusionWitness.IsValid()&&OccludedOpacity<InitialOpacity-.05f&&
            OcclusionWitness->GetComponentLocation().Equals(OcclusionStartPosition,.01f),
            TEXT("Ordinary world art fades over the player without parallax movement"));
        CheckNoLobbyParallax(Arena,TEXT("ordinary world occlusion"));Screenshot(TEXT("02-World-Occlusion.png"));
    }
    else if(Stage==2&&bShot&&StageTime>.5f){Game->Hero->SetActorLocation(LobbyStart);Next(3);}
    else if(Stage==3&&StageTime>.8f)
    {
        Check(OcclusionWitness.IsValid()&&OcclusionWitness->GetArtTint().A>OccludedOpacity+.05f&&
            OcclusionWitness->GetComponentLocation().Equals(OcclusionStartPosition,.01f),
            TEXT("Grounded achievement mirror opacity recovers when the player moves clear"));
        Next(5);
    }
    else if(Stage==5&&StageTime>.2f)
    {
        const FName Id(RogueLobbyLayout::Stations()[StationIndex].Id);
        const FVector Desired=RogueLobbyLayout::StationApproach(StationIndex);
        Game->Hero->SetActorLocation(ARogueArena::ResolveMovement(Desired,Desired,24.f,Game));Game->RefreshInteractionFocus();
        Check(Game->Hero->GetActorLocation().Equals(Desired,.1f),TEXT("Authored lobby station approach remains clear: ")+Id.ToString());
        if(StationIndex==0)
        {
            Game->Tick(1.f/60.f);
            Check(!Game->IsInsideDescentPool()&&!Game->bSanctuaryMenuOpen,TEXT("The pool shoreline leaves destination selection closed"));
            Game->Hero->SetActorLocation(RogueLobbyLayout::ToWorld(170,930));Game->Tick(1.f/60.f);
            const auto* HUD=Cast<ARogueHUD>(PC->GetHUD());
            Check(Game->IsInsideDescentPool()&&Game->IsPoolDestinationSession()&&Game->bSanctuaryMenuOpen&&
                HUD&&HUD->GetPreparationTab()==0&&Game->Phase==ERoguePhase::Preparation,
                TEXT("Entering the authored water opens the existing destination interface without starting a run"));
            Game->CloseSanctuaryMenu();Game->Tick(1.f/60.f);
            Check(!Game->bSanctuaryMenuOpen&&!Game->IsDescentPoolEntryArmed(),TEXT("Cancelling in the pool suppresses immediate destination reopening"));
            Game->Hero->SetActorLocation(Desired);Game->Tick(1.f/60.f);
            Check(Game->IsDescentPoolEntryArmed(),TEXT("Leaving the pool rearms its next deliberate entry"));
        }
        else
        {
            FRogueInteractionPrompt Prompt;
            Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==Id,TEXT("Existing lobby interaction focus retained at the authored approach: ")+Id.ToString());
            Game->InteractSanctuary();Check(Game->bSanctuaryMenuOpen,TEXT("Existing lobby station opens its interface: ")+Id.ToString());
        }
        Game->CloseSanctuaryMenu();Next(19);
    }
    else if(Stage==19&&StageTime>.75f&&!bShot)
    {
        Screenshot(FString::Printf(TEXT("04-Lobby-%s.png"),RogueLobbyLayout::Stations()[StationIndex].Id));
    }
    else if(Stage==19&&bShot&&StageTime>.45f)
    {
        if(++StationIndex<5)Next(5);
        else{Game->Hero->SetActorLocation(RogueLobbyLayout::ToWorld(-560,240));Next(6);}
    }
    else if(Stage==6&&StageTime>.8f&&!bShot)
    {
        Check(bAmbientAdvanced,TEXT("The approved world campfire advances through distinct native atlas frames"));
        CheckNoLobbyParallax(Arena,TEXT("column edge review"));Screenshot(TEXT("03-Column-Against-Stone.png"));
    }
    else if(Stage==6&&bShot&&StageTime>.5f)
    {
        ArchitectureViewIndex=0;ArchitecturePositions.Reset();
        TInlineComponentArray<URogueArtSpriteComponent*> Art(Arena);FVector Foot;float Best=MAX_flt;
        // Find the real column closest to the court center. Derive its foot
        // from its native canvas and the same grounding transform as runtime,
        // rather than keeping coordinates for the removed historical arch.
        for(auto* Piece:Art)if(Piece&&Piece->ComponentHasTag(TEXT("LobbyColumn"))&&Piece->GetArtTexture())
        {
            const auto* Texture=Piece->GetArtTexture();const FVector2D Size(Texture->GetSizeX()*RogueLobbyLayout::WorldUnitsPerNativePixel,
                Texture->GetSizeY()*RogueLobbyLayout::WorldUnitsPerNativePixel);
            const FVector2D Anchor(.5,100./104.);
            const FVector Candidate=Piece->GetComponentLocation()-RogueWorldProjection::AnchorOffset(Size.X,Size.Y,Anchor)-
                RogueWorldProjection::GroundClearanceOffset(Size.Y,Anchor);
            if(Candidate.SizeSquared2D()<Best){Best=Candidate.SizeSquared2D();Foot=Candidate;ArchitectureWitness=Piece;}
        }
        Check(ArchitectureWitness.IsValid(),TEXT("The authored native column remains available for architecture review"));
        if(!ArchitectureWitness.IsValid()){Finish();return;}
        for(float Down:{-80.f,0.f,80.f})
            ArchitecturePositions.Add(Foot+RogueWorldProjection::Right()*100.f+RogueWorldProjection::Down().GetSafeNormal2D()*Down);
        Game->Hero->SetActorLocation(ArchitecturePositions[0]);Next(30);
    }
    else if(Stage==30&&StageTime>.75f&&!bShot)
    {
        const TCHAR* Names[]={TEXT("Behind"),TEXT("Side"),TEXT("Front")};
        const FVector Position=Game->Hero->GetActorLocation();
        Check(Position.Equals(ArchitecturePositions[ArchitectureViewIndex],.5f)&&ARogueArena::ResolveMovement(Position,Position,24.f,Game).Equals(Position,.1f),
            FString::Printf(TEXT("Column %s review stands beside its real clear approach"),Names[ArchitectureViewIndex]));
        const auto* Column=ArchitectureWitness.Get();
        Check(Column&&Column->IsVisible()&&Column->GetArtTexture()&&Column->GetArtTexture()->GetFName()==TEXT("T_Lobby_Column"),
            TEXT("The complete authored column remains imported and visible"));
        if(Column)
        {
            bool ClearOfFloor=true;
            for(float X:{-50.f,50.f})for(float Y:{-50.f,50.f})
                ClearOfFloor&=Column->GetComponentTransform().TransformPosition(FVector(X,Y,0)).Z>=1.9f;
            Check(ClearOfFloor,TEXT("Column quad including both lower corners is clear of the opaque floor"));
        }
        Screenshot(FString::Printf(TEXT("04-Column-%s.png"),Names[ArchitectureViewIndex]));
    }
    else if(Stage==30&&bShot&&StageTime>.45f)
    {
        if(++ArchitectureViewIndex<ArchitecturePositions.Num())
        {
            Check(ARogueArena::ResolveMovement(ArchitecturePositions[ArchitectureViewIndex-1],ArchitecturePositions[ArchitectureViewIndex],24.f,Game).Equals(ArchitecturePositions[ArchitectureViewIndex],.1f),
                TEXT("The next column approach segment remains clear of authored scenery colliders"));
            Game->Hero->SetActorLocation(ArchitecturePositions[ArchitectureViewIndex]);Next(30);
        }
        else
        {
            Game->StartRun();Check(Game->Phase==ERoguePhase::Playing&&!Game->bInSanctuary&&!Arena->bSanctuary,TEXT("Normal descent starts the production expedition"));
            Game->ExperienceForNext=MAX_int32;OriginalSeed=Game->RunSeed;OriginalRebases=Arena->RebaseCount;
            Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);Next(7);
        }
    }
    else if(Stage==7&&StageTime>1.2f&&!bShot)
    {
        CheckPresentation(Game,Arena,TEXT("first level"));CheckSites(Game,Arena,true);
        OriginalChunk=Arena->GetLogicalChunk(Game->Hero->GetActorLocation());OriginalSignature=Arena->GetChunkLayoutSignature(OriginalChunk);
        Check(OriginalSignature!=0,TEXT("Generated starting chunk exposes a nonempty actual layout"));SeedSignatures.Add(OriginalSignature);
        auto* Camera=Game->Hero->Camera.Get();FVector2D A,B;int32 W,H;PC->GetViewportSize(W,H);
        const FVector Origin=Game->Hero->GetActorLocation();
        PC->ProjectWorldLocationToScreen(Origin,A);PC->ProjectWorldLocationToScreen(Origin+RogueWorldProjection::Right()*100.,B);
        Check(FMath::IsNearlyEqual((B-A).Size(),double(W)*100./Camera->OrthoWidth,1.),TEXT("Actual camera preserves horizontal world scale"));
        for(const FVector Direction:{FVector(1,0,0),FVector(0,1,0),FVector(-1,1,0)})
        {
            PC->ProjectWorldLocationToScreen(Origin+Direction*100.,B);
            const FVector2D Screen=(B-A).GetSafeNormal(),Map=RogueMinimap::ProjectWorldVector(Direction).GetSafeNormal();
            Check(FVector2D::DotProduct(Screen,Map)>.999f,TEXT("Minimap and player arrow use the same bearing as real screen projection"));
        }
        Screenshot(TEXT("05-First-Level.png"));
    }
    else if(Stage==7&&bShot&&StageTime>.6f)
    {
        MoveStart=Game->Hero->GetActorLocation();PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W,IE_Pressed,1.f));Next(8);
    }
    else if(Stage==8&&StageTime>.3f)
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W,IE_Released,0.f));PC->PlayerTick(1.f/60.f);
        const FVector Delta=Game->Hero->GetActorLocation()-MoveStart;
        const FVector2D Screen=RogueMinimap::ProjectWorldVector(Delta);
        Check(Screen.Y< -30.f&&FMath::Abs(Screen.X)<10.f,TEXT("Actual W input moves toward screen-up in the normal level"));
        Game->Hero->SetActorLocation(FVector(ARogueArena::ChunkSize*30.,ARogueArena::ChunkSize*12.,0));
        Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);Arena->RebaseIfNeeded();Game->Expedition->RefreshPresentation();Next(9);
    }
    else if(Stage==9&&StageTime>1.f&&!bShot)
    {
        Check(Arena->RebaseCount>OriginalRebases&&Arena->LogicalOrigin!=FIntPoint::ZeroValue,TEXT("Long-distance traversal rebases the actual production world"));
        Check(Arena->GetChunkLayoutSignature(OriginalChunk)==0,TEXT("Original terrain unloads beyond streaming range"));
        CheckPresentation(Game,Arena,TEXT("distant rebased terrain"));Screenshot(TEXT("06-Distant-Level.png"));
    }
    else if(Stage==9&&bShot&&StageTime>.6f)
    {
        Game->Hero->SetActorLocation(-OriginOffset(Arena));Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);
        Arena->RebaseIfNeeded();Game->Expedition->RefreshPresentation();Next(10);
    }
    else if(Stage==10&&StageTime>.8f)
    {
        Check(Arena->GetChunkLayoutSignature(OriginalChunk)==OriginalSignature,TEXT("Revisiting the initial chunk after rebase reconstructs exactly the same layout"));
        CheckSites(Game,Arena,false);
        ARogueWorldInteractable* Shrine=nullptr;
        for(TActorIterator<ARogueWorldInteractable> It(GetWorld());It;++It)
            if(!It->IsActorBeingDestroyed()&&It->SiteId==FIntPoint(1,0)){Shrine=*It;break;}
        Check(Shrine!=nullptr,TEXT("The initial blessing shrine is reconstructed"));
        if(Shrine){Game->Hero->SetActorLocation(Shrine->GetActorLocation()+FVector(0,80,0));Game->RefreshInteractionFocus();}
        Next(11);
    }
    else if(Stage==11&&StageTime>.8f&&!bShot)
    {
        FRogueInteractionPrompt Prompt;Check(Game->GetFocusedInteraction(Prompt),TEXT("Revisited shrine keeps its nearby interaction prompt"));
        Game->InteractWorld();Check(Game->HasRunInteractionChoice(),TEXT("Revisited shrine opens its real blessing choices"));Game->CancelWorldInteraction();
        Screenshot(TEXT("07-Shrine-Revisited.png"));
    }
    else if(Stage==11&&bShot&&StageTime>.6f)
    {
        SeedIndex=0;Next(12);
    }
    else if(Stage==12&&StageTime>.8f)
    {
        if(SeedIndex>0)
        {
            const uint32 Signature=Arena->GetChunkLayoutSignature(FIntPoint::ZeroValue);
            Check(Signature!=0,TEXT("Additional run seed creates loaded terrain"));SeedSignatures.Add(Signature);
        }
        if(SeedIndex==3)
        {
            Check(SeedSignatures.Num()>=3,TEXT("Different run seeds produce different environment layouts"));
            Game->RunSeed=OriginalSeed;Game->Hero->SetActorLocation(FVector::ZeroVector);Arena->SetSanctuary(false);
            Arena->RefreshStreaming(FVector::ZeroVector,true);Game->Expedition->Reset();Game->Expedition->RefreshPresentation();Next(13);
        }
        else
        {
            const int32 Seeds[]={271828,314159,161803};Game->RunSeed=Seeds[SeedIndex++];Game->Hero->SetActorLocation(FVector::ZeroVector);
            Arena->SetSanctuary(false);Arena->RefreshStreaming(FVector::ZeroVector,true);Game->Expedition->Reset();Game->Expedition->RefreshPresentation();StageTime=0;
        }
    }
    else if(Stage==13&&StageTime>.8f)
    {
        Check(Arena->GetChunkLayoutSignature(FIntPoint::ZeroValue)==OriginalSignature,TEXT("Restoring the original run seed restores its layout after other seeds"));
        for(int32 I=0;I<24;++I)
        {
            const float Angle=2.f*PI*I/24.f;
            const FVector Raw=Game->Hero->GetActorLocation()+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(310.f+30.f*(I%3));
            const FVector Location=ARogueArena::ResolveMovement(Raw,Raw,32.f,Game);Game->SpawnEnemy(I%4,&Location);
        }
        Next(14);
    }
    else if(Stage==14&&StageTime>3.5f&&!bShot)
    {
        if(!CombatFrameMilliseconds.IsEmpty())
        {
            double Total=0.;for(double Ms:CombatFrameMilliseconds)Total+=Ms;
            CombatAverageFPS=1000.*CombatFrameMilliseconds.Num()/FMath::Max(.001,Total);
            CombatFrameMilliseconds.Sort();
            const int32 P95=FMath::Clamp(FMath::CeilToInt(CombatFrameMilliseconds.Num()*.95)-1,0,CombatFrameMilliseconds.Num()-1);
            CombatP95Milliseconds=CombatFrameMilliseconds[P95];
        }
        Check(CombatFrameMilliseconds.Num()>=10,TEXT("Observed rendered combat timing samples exclude the first half second after spawning"));
        UE_LOG(LogTemp,Display,TEXT("ROGUE ENVIRONMENT COMBAT TIMING samples=%d averageFPS=%.2f p95ms=%.3f enemies=%d"),
            CombatFrameMilliseconds.Num(),CombatAverageFPS,CombatP95Milliseconds,Game->Enemies.Num());
        const FRogueSceneryUpdateStats Scenery=Arena->GetSceneryUpdateStats();
        SceneryTimingRecord=FString::Printf(TEXT("{\"lastMilliseconds\":%.5f,\"lifetimeMeanMilliseconds\":%.5f,\"lifetimeMaximumMilliseconds\":%.5f,\"evaluatedProps\":%d,\"projectedProps\":%d,\"lifetimeSamples\":%llu,\"activePieces\":%d,\"activeChunks\":%d,\"livingEnemies\":%d}"),
            Scenery.LastMilliseconds,Scenery.MeanMilliseconds,Scenery.MaximumMilliseconds,Scenery.EvaluatedProps,Scenery.ProjectedProps,
            static_cast<unsigned long long>(Scenery.Samples),Arena->GetActivePieceCount(),Arena->GetActiveChunkCount(),Game->Enemies.Num());
        UE_LOG(LogTemp,Display,TEXT("ROGUE ENVIRONMENT SCENERY CPU %s"),*SceneryTimingRecord);
        Check(Game->Enemies.Num()>=12,TEXT("Existing enemy roster animates and fights in the revised level"));
        CheckPresentation(Game,Arena,TEXT("busy combat"));Screenshot(TEXT("08-Combat.png"));
    }
    else if(Stage==14&&bShot&&StageTime>.6f)
    {
        RiverReturnLogical=Game->Hero->GetActorLocation()+OriginOffset(Arena);
        bool Found=false;
        // Every seven-column band contains a river for the current real seed.
        // Search symmetrically around the start so this remains a short trip.
        for(int32 Distance=0;Distance<=3&&!Found;++Distance)for(int32 Sign:{1,-1})
        {
            const FIntPoint Key(Distance*Sign,0);
            const auto Layout=RogueEnvironmentLayout::Generate(Key,Game->RunSeed,{});
            if(!Layout.bRiver)continue;
            RiverCenter=FVector(double(Key.X)*ARogueArena::ChunkSize+Layout.RiverX,0,0)-OriginOffset(Arena);
            Found=true;break;
        }
        Check(Found,TEXT("Current run seed contains a deterministic river and ford"));
        if(!Found){Game->Phase=ERoguePhase::Preparation;Game->ReturnToPreparation();Next(15);}
        else
        {
            RiverStart=RiverCenter-FVector(210,0,0);RiverEnd=RiverCenter+FVector(210,0,0);
            Game->Hero->SetActorLocation(RiverStart);Arena->RefreshStreaming(RiverStart,true);Game->Expedition->RefreshPresentation();Next(16);
        }
    }
    else if(Stage==15&&StageTime>.8f&&!bShot)
    {
        Check(Game->bInSanctuary&&Arena->bSanctuary,TEXT("Returning to the normal lobby reconstructs its scenery"));
        CheckPresentation(Game,Arena,TEXT("returned sanctuary"));CheckNoLobbyParallax(Arena,TEXT("returned sanctuary"));Screenshot(TEXT("09-Returned-Lobby.png"));
    }
    else if(Stage==15&&bShot&&StageTime>.6f)Finish();
    else if(Stage==16&&StageTime>.9f)
    {
        URogueGroundComponent* Water=nullptr;
        TInlineComponentArray<URogueGroundComponent*> Ground(Arena);
        for(auto* Piece:Ground)
            if(Piece&&Piece->Surface==TEXT("Water")&&FVector::DistSquared2D(Piece->GetComponentLocation(),RiverCenter)<1.){Water=Piece;break;}
        auto* Material=Water?Cast<UMaterialInstanceDynamic>(Water->GetMaterial(0)):nullptr;
        UTexture* Texture=Material?Material->K2_GetTextureParameterValue(TEXT("GroundTexture")):nullptr;
        Check(Water&&Water->IsRegistered()&&Water->IsVisible()&&Material&&Material->GetMaterial()&&Material->GetMaterial()->GetFName()==TEXT("M_StyxWater")&&
            Texture&&Texture->GetFName()==TEXT("T_Riverbed"),TEXT("The visible seeded river uses the imported animated-water material and riverbed art"));
        bool Clear=true;
        for(int32 Step=0;Step<=21;++Step)
        {
            const FVector Sample=FMath::Lerp(RiverStart,RiverEnd,Step/21.);
            Clear&=ARogueArena::ResolveMovement(Sample,Sample,24.f,Game).Equals(Sample,.1f);
        }
        Check(Clear&&ARogueArena::ResolveMovement(RiverStart,RiverEnd,24.f,Game).Equals(RiverEnd,.1f),TEXT("Actual collision leaves the full bank-to-bank ford traversable"));
        const FVector Direction=(RiverEnd-RiverStart).GetSafeNormal2D();
        RiverScreenInput=FVector2D(FVector::DotProduct(Direction,RogueWorldProjection::Right()),
            FVector::DotProduct(Direction,RogueWorldProjection::Down().GetSafeNormal2D()));
        const FVector2D KeyInput(FMath::Abs(RiverScreenInput.X)>.05?FMath::Sign(RiverScreenInput.X):0.,
            FMath::Abs(RiverScreenInput.Y)>.05?FMath::Sign(RiverScreenInput.Y):0.);
        const FVector KeyDirection=RogueWorldProjection::ScreenMoveToWorld(KeyInput).GetSafeNormal2D();
        Check(FVector::DotProduct(KeyDirection,Direction)>.999f,TEXT("Audit keys point across the ford in the actual production camera basis"));
        UE_LOG(LogTemp,Display,TEXT("ROGUE ENVIRONMENT FORD START start=%s end=%s actual=%s screenInput=%s worldKeyDirection=%s phase=%d speed=%.3f"),
            *RiverStart.ToString(),*RiverEnd.ToString(),*Game->Hero->GetActorLocation().ToString(),*RiverScreenInput.ToString(),*KeyDirection.ToString(),int32(Game->Phase),Game->Hero->GetEffectiveMoveSpeed());
        SetRiverKeys(PC,true);
        Next(17);
    }
    else if(Stage==17&&(Game->Hero->GetActorLocation().X>=RiverEnd.X-12.f||StageTime>4.f))
    {
        const FVector Position=Game->Hero->GetActorLocation();
        RiverCrossingRecord=FString::Printf(TEXT("{\"start\":[%.3f,%.3f,%.3f],\"end\":[%.3f,%.3f,%.3f],\"actual\":[%.3f,%.3f,%.3f],\"screenInput\":[%.5f,%.5f],\"elapsed\":%.3f,\"effectiveMoveSpeed\":%.3f,\"phase\":%d,\"keysHeldWASD\":[%s,%s,%s,%s]}"),
            RiverStart.X,RiverStart.Y,RiverStart.Z,RiverEnd.X,RiverEnd.Y,RiverEnd.Z,Position.X,Position.Y,Position.Z,
            RiverScreenInput.X,RiverScreenInput.Y,StageTime,Game->Hero->GetEffectiveMoveSpeed(),int32(Game->Phase),
            PC->IsInputKeyDown(EKeys::W)?TEXT("true"):TEXT("false"),PC->IsInputKeyDown(EKeys::A)?TEXT("true"):TEXT("false"),
            PC->IsInputKeyDown(EKeys::S)?TEXT("true"):TEXT("false"),PC->IsInputKeyDown(EKeys::D)?TEXT("true"):TEXT("false"));
        UE_LOG(LogTemp,Display,TEXT("ROGUE ENVIRONMENT FORD END %s"),*RiverCrossingRecord);
        SetRiverKeys(PC,false);PC->PlayerTick(1.f/60.f);
        Check(Position.X>=RiverEnd.X-12.f&&FMath::Abs(Position.Y-RiverEnd.Y)<15.f,TEXT("Real normal-controller movement crosses the ford from bank to bank"));
        Next(18);
    }
    else if(Stage==18&&StageTime>.8f&&!bShot)Screenshot(TEXT("10-River-Ford.png"));
    else if(Stage==18&&bShot&&StageTime>.6f)
    {
        Game->Hero->SetActorLocation(RiverReturnLogical-OriginOffset(Arena));
        Arena->RefreshStreaming(Game->Hero->GetActorLocation(),true);Game->Expedition->RefreshPresentation();
        Check((Game->Hero->GetActorLocation()+OriginOffset(Arena)).Equals(RiverReturnLogical,.1f),TEXT("River review returns to the previous logical gameplay position"));
        PrepareHUDCapture(Game,Arena);Next(20);
    }
    else if(Stage==20&&StageTime>.8f&&!bShot)
    {
        CheckHUD(Game,PC,TEXT("partial XP and active trial"),.37f,true);Screenshot(TEXT("11-HUD-Partial-XP-Objective.png"));
    }
    else if(Stage==20&&bShot&&StageTime>.5f)
    {
        Game->Experience=Game->ExperienceForNext;Game->RunTime=754.f;Game->Level=35;
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())Settings->SetInterfaceScale(1.35f);
        Next(21);
    }
    else if(Stage==21&&StageTime>.8f&&!bShot)
    {
        CheckHUD(Game,PC,TEXT("full XP and long timer"),1.f,true);Screenshot(TEXT("12-HUD-Full-XP-Long-Timer.png"));
    }
    else if(Stage==21&&bShot&&StageTime>.5f)
    {
        const FVector Desired=ObjectiveCenter+RogueWorldProjection::Right()*700.f;
        Game->Hero->SetActorLocation(ARogueArena::ResolveMovement(Desired,Desired,24.f,Game));
        const float Before=Game->GetWorldObjectiveProgress();Game->Expedition->Tick(1.f);
        Check(FVector::DistSquared2D(Game->Hero->GetActorLocation(),ObjectiveCenter)>FMath::Square(600.f)&&
            Game->GetWorldObjectiveText().Contains(TEXT("Return"))&&FMath::IsNearlyEqual(Game->GetWorldObjectiveProgress(),Before),
            TEXT("Leaving the existing objective zone shows its real return warning and pauses progress"));
        Game->Experience=370000;Next(22);
    }
    else if(Stage==22&&StageTime>.8f&&!bShot)
    {
        CheckHUD(Game,PC,TEXT("outside the objective zone"),.37f,true);Screenshot(TEXT("13-HUD-Objective-Return.png"));
    }
    else if(Stage==22&&bShot&&StageTime>.5f)
    {
        RestoreHUDCapture(Game);Game->Phase=ERoguePhase::Preparation;Game->ReturnToPreparation();Next(15);
    }
}

void URogueEnvironmentAuditSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;
    if(auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0)))
        for(const FKey Key:{EKeys::W,EKeys::A,EKeys::D,EKeys::S})PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));
    for(const auto& Entry:ProtectedFiles)
    {
        TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Entry.Key)&&Bytes==Entry.Value,TEXT("Player file is byte-preserved: ")+Entry.Key);
    }
    for(const FString& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No settings file created: ")+Path);
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Saves;IFileManager::Get().FindFilesRecursive(Saves,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const FString& Save:Saves)Check(ProtectedFiles.Contains(Save),TEXT("No player save created: ")+Save);
    }
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>0,TEXT("Screenshot written: ")+Name);
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;if(PC)PC->GetViewportSize(W,H);
    const auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    const double CameraWidth=Game&&Game->Hero&&Game->Hero->Camera?Game->Hero->Camera->OrthoWidth:0.;
    FString Report=FString::Printf(TEXT("{\"passes\":%d,\"failures\":%d,\"seconds\":%.3f,\"viewport\":[%d,%d],\"cameraWidth\":%.3f,\"combatTiming\":{\"samples\":%d,\"averageFPS\":%.3f,\"p95Milliseconds\":%.3f,\"method\":\"Observed world tick wall intervals over three seconds, excluding the first 0.5 seconds after spawning 24 existing enemies; no baseline comparison\"},\"method\":\"Normal sanctuary and expedition with transient profile, real input, streaming, rebasing, site interactions and multiple terrain seeds; audit-only traversal and health protection\",\"checks\":["),
        Checks.Num()-Failures,Failures,Elapsed,W,H,CameraWidth,CombatFrameMilliseconds.Num(),CombatAverageFPS,CombatP95Milliseconds);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=EnvironmentAuditJson(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=EnvironmentAuditJson(Shots[I]);}Report+=TEXT("],\"hudCaptures\":[");
    for(int32 I=0;I<HUDDiagnostics.Num();++I){if(I)Report+=TEXT(",");Report+=HUDDiagnostics[I];}
    Report+=TEXT("],\"sceneryTimingAtCombatCapture\":")+SceneryTimingRecord+TEXT(",\"riverCrossing\":")+RiverCrossingRecord+TEXT("}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")));
    UE_LOG(LogTemp,Display,TEXT("ROGUE ENVIRONMENT COMPLETE: %d passed, %d failed; %s"),Checks.Num()-Failures,Failures,*OutputFolder);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
