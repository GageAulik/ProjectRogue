#include "RogueDunesVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueWorldInteraction.h"
#include "RogueDunesArt.h"
#include "RogueDunesAnimation.h"
#include "RogueWarningSigil.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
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
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShaderPrecompileMode.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"

namespace RogueDunesReview
{
constexpr int32 Seed=270927;
const TCHAR* Names[]={TEXT("01-Embark-Locked"),TEXT("02-Embark-Unlocked"),TEXT("03-Shores-Scale-Reference"),
    TEXT("04-Dunes-Terrain-And-Five-Monsters"),TEXT("05-Four-Dunes-Elites"),TEXT("06-Talos-And-Player"),
    TEXT("07-Buried-Treasury"),TEXT("08-Broken-Obelisk"),TEXT("09-Buried-Vault"),TEXT("10-Oracle"),TEXT("11-Oracle-Choices"),
    TEXT("12-Talos-Stomp-Warning"),TEXT("13-Talos-Solar-Lance-Cover"),TEXT("14-Talos-Falling-Columns-Impact"),TEXT("15-Talos-Gapped-Ring-Impact")};
}

bool URogueDunesVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&
        FParse::Param(FCommandLine::Get(),TEXT("RogueDunesVisualAudit"));
}
void URogueDunesVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("DUNES VISUAL %s"),*Checks.Last());}

bool URogueDunesVisualAudit::PrewarmAssets()
{
    TArray<UObject*> Assets;
    TArray<UMaterialInterface*> Materials;
    TArray<UTexture2D*> Textures;
    for(const TCHAR* Name:{TEXT("DunesActor"),TEXT("DunesProp"),TEXT("DesertGround"),TEXT("DuneHoplite"),TEXT("SandScorpion"),
        TEXT("EmberLamia"),TEXT("BronzeSentinel"),TEXT("SandboundShade"),TEXT("SpearCommander"),TEXT("ScorpionKing"),
        TEXT("OracleLamia"),TEXT("BronzeGuardian"),TEXT("Talos"),TEXT("DuneColumn"),TEXT("DuneArch"),TEXT("DuneStatue"),
        TEXT("DuneObelisk"),TEXT("DuneTreasury"),TEXT("DuneOracle")})
    {
        auto* Material=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Art/AshenDunes/M_%s.M_%s"),Name,Name));
        Check(Material!=nullptr,FString::Printf(TEXT("Prewarm material loads: %s"),Name));
        if(Material){Materials.Add(Material);Assets.Add(Material);WarmAssets.Add(Material);}
    }
    for(const TCHAR* Name:{TEXT("DesertGround"),TEXT("DunesRoster"),TEXT("DunesProps"),TEXT("Talos")})
    {
        auto* Texture=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Art/AshenDunes/T_%s.T_%s"),Name,Name));
        Check(Texture!=nullptr,FString::Printf(TEXT("Prewarm texture loads: %s"),Name));
        if(Texture){Textures.Add(Texture);Assets.Add(Texture);WarmAssets.Add(Texture);}
    }
    auto* Warning=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_HostileWarning.M_HostileWarning"));
    Check(Warning!=nullptr,TEXT("Essential warning material loads before combat captures"));
    if(Warning){Materials.Add(Warning);Assets.Add(Warning);WarmAssets.Add(Warning);}
    for(const TCHAR* Name:{TEXT("DuneHoplite"),TEXT("SandScorpion"),TEXT("EmberLamia"),TEXT("BronzeSentinel"),TEXT("SandboundShade"),
        TEXT("SpearCommander"),TEXT("ScorpionKing"),TEXT("OracleLamia"),TEXT("BronzeGuardian"),TEXT("Talos")})
    {
        auto* Texture=RogueDunesAnimation::Texture(Name);
        Check(Texture!=nullptr,FString::Printf(TEXT("Prewarm animation sheet loads: %s"),Name));
        if(Texture){Textures.Add(Texture);Assets.Add(Texture);WarmAssets.Add(Texture);}
    }
    auto* DunesWarningMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/AshenDunes/M_DunesWarning.M_DunesWarning"));
    Check(DunesWarningMaterial!=nullptr,TEXT("Dunes warning material loads before motion captures"));
    if(DunesWarningMaterial){Materials.Add(DunesWarningMaterial);Assets.Add(DunesWarningMaterial);WarmAssets.Add(DunesWarningMaterial);}
    auto* DunesAnimationMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/AshenDunes/Animation/M_DunesAnimation.M_DunesAnimation"));
    Check(DunesAnimationMaterial!=nullptr,TEXT("Measured-frame animation material loads before motion captures"));
    if(DunesAnimationMaterial){Materials.Add(DunesAnimationMaterial);Assets.Add(DunesAnimationMaterial);WarmAssets.Add(DunesAnimationMaterial);}
    for(const TCHAR* Name:{TEXT("Spirit"),TEXT("Archer"),TEXT("Oracle")})
    {
        auto* Texture=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Art/AshenDunes/ContactMelee/T_%sMelee.T_%sMelee"),Name,Name));
        Check(Texture!=nullptr,FString::Printf(TEXT("Prewarm contact melee sheet loads: %s"),Name));
        if(Texture){Textures.Add(Texture);Assets.Add(Texture);WarmAssets.Add(Texture);}
    }
    FAssetCompilingManager::Get().FinishCompilationForObjects(Assets);
    TSet<UMaterial*> Compiled;
    for(auto* Interface:Materials)
    {
        if(auto* Material=Interface->GetMaterial();Material&&!Compiled.Contains(Material))
        {Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);Compiled.Add(Material);}
        Interface->EnsureIsComplete();
    }
    FAssetCompilingManager::Get().FinishCompilationForObjects(Assets);
    for(auto* Texture:Textures){Texture->SetForceMipLevelsToBeResident(120.f);Texture->WaitForStreaming();}
    FlushRenderingCommands();
    for(auto* Material:Materials)
        Check(Material->IsComplete()&&!Material->IsCompiling(),TEXT("Shader ready before any Dunes sprite is configured: ")+Material->GetName());
    for(auto* Texture:Textures)
        Check(Texture->GetResource()!=nullptr&&Texture->GetSizeX()>0&&Texture->GetSizeY()>0&&Texture->IsFullyStreamedIn(),
            TEXT("Resident texture has a real render resource and dimensions: ")+Texture->GetName());
    return Failures==0;
}

void URogueDunesVisualAudit::DescribeArt(URogueArtSpriteComponent* Art,const FString& Label)
{
    if(!Art)return;
    auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("scene"),Scene);Row->SetStringField(TEXT("label"),Label);
    Row->SetStringField(TEXT("component"),Art->GetPathName());Row->SetBoolField(TEXT("visible"),Art->IsVisible());
    Row->SetBoolField(TEXT("registered"),Art->IsRegistered());
    const FVector Scale=Art->GetComponentScale();
    Row->SetNumberField(TEXT("world_width"),FMath::Abs(Scale.X)*100.f);Row->SetNumberField(TEXT("world_height"),FMath::Abs(Scale.Y)*100.f);
    Row->SetStringField(TEXT("world_location"),Art->GetComponentLocation().ToString());
    const auto UV=Art->GetUVMin(),Size=Art->GetUVSize();
    Row->SetNumberField(TEXT("uv_min_x"),UV.X);Row->SetNumberField(TEXT("uv_min_y"),UV.Y);
    Row->SetNumberField(TEXT("uv_size_x"),Size.X);Row->SetNumberField(TEXT("uv_size_y"),Size.Y);
    if(auto* Texture=Art->GetArtTexture())
    {
        Row->SetStringField(TEXT("texture"),Texture->GetPathName());Row->SetNumberField(TEXT("texture_platform_x"),Texture->GetSizeX());
        Row->SetNumberField(TEXT("texture_platform_y"),Texture->GetSizeY());Row->SetBoolField(TEXT("texture_resource_ready"),Texture->GetResource()!=nullptr);
        Row->SetBoolField(TEXT("texture_resident"),Texture->IsFullyStreamedIn());
    }
    if(auto* M=Cast<UMaterialInstanceDynamic>(Art->GetMaterial(0)))
    {
        M->EnsureIsComplete();
        Check(M->IsComplete()&&!M->IsCompiling(),TEXT("Live sprite shader ready for capture: ")+Label);
        Row->SetStringField(TEXT("material"),M->GetPathName());
        Row->SetStringField(TEXT("base_material"),M->GetMaterial()?M->GetMaterial()->GetPathName():TEXT("missing"));
        Row->SetBoolField(TEXT("shader_ready"),M->IsComplete()&&!M->IsCompiling());
        auto Scalars=MakeShared<FJsonObject>();
        for(const TCHAR* Parameter:{TEXT("UOffset"),TEXT("VOffset"),TEXT("UScale"),TEXT("VScale"),TEXT("GridX"),TEXT("GridY"),TEXT("LightingReceive"),TEXT("Opacity")})
        {float Value=0;if(M->GetScalarParameterValue(FMaterialParameterInfo(Parameter),Value))Scalars->SetNumberField(Parameter,Value);}
        Row->SetObjectField(TEXT("scalars"),Scalars);FLinearColor Tint;
        if(M->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")),Tint))Row->SetStringField(TEXT("tint"),Tint.ToString());
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        FBox2D Bounds(ForceInit);bool Projected=true;
        for(const FVector Corner:{FVector(-50,-50,0),FVector(-50,50,0),FVector(50,-50,0),FVector(50,50,0)})
        {FVector2D Pixel;Projected&=PC->ProjectWorldLocationToScreen(Art->GetComponentTransform().TransformPosition(Corner),Pixel);Bounds+=Pixel;}
        Row->SetBoolField(TEXT("projected"),Projected);Row->SetStringField(TEXT("screen_min"),Bounds.Min.ToString());Row->SetStringField(TEXT("screen_max"),Bounds.Max.ToString());
    }
    ArtDiagnostics.Add(Row);
}

void URogueDunesVisualAudit::CaptureArtDiagnostics(ARogueGameMode* G)
{
    if(Scene<3)return;
    for(ARogueEnemy* Enemy:G->Enemies)if(IsValid(Enemy)&&!Enemy->IsActorBeingDestroyed())
    {
        DescribeArt(Enemy->DunesArt,FString::Printf(TEXT("EnemyKind%d"),Enemy->Kind));
        if(Scene>=11)
        {
            auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("scene"),Scene);
            Row->SetNumberField(TEXT("attack"),Enemy->DunesAttack);Row->SetNumberField(TEXT("pose"),Enemy->GetDunesVisualPose());
            Row->SetNumberField(TEXT("phase"),Enemy->DunesPhase);Row->SetNumberField(TEXT("footprints"),Enemy->DunesFootprints.Num());
            Row->SetNumberField(TEXT("warnings"),Enemy->AttackWarnings.Num());ArtDiagnostics.Add(Row);
            for(auto& W:Enemy->AttackWarnings)if(auto* Sigil=Cast<ARogueWarningSigil>(W.Get()))DescribeArt(Sigil->Art,TEXT("EssentialAttackFootprint"));
            for(URogueArtSpriteComponent* Column:Enemy->DunesColumns)DescribeArt(Column,TEXT("FallingColumn"));
        }
    }
    if(auto* Site=G->Expedition->GetFocusedSite())DescribeArt(Site->Art,Site->GetSiteName());
    if(Arena.IsValid())
    {
        TArray<URogueArtSpriteComponent*> Components;Arena->GetComponents(Components);
        TSet<FName> Captured;
        for(auto* Art:Components)
            for(FName Tag:{FName(TEXT("DuneColumn")),FName(TEXT("DuneArch")),FName(TEXT("DuneStatue"))})
                if(Art->ComponentHasTag(Tag)&&!Captured.Contains(Tag))
                {DescribeArt(Art,Tag.ToString());Captured.Add(Tag);}
    }
    FlushRenderingCommands();
}

void URogueDunesVisualAudit::ClearEnemies(ARogueGameMode* G)
{
    // These captures freeze warning ticks too, so remove the previous cast
    // synchronously instead of waiting for its ordinary orphan cleanup tick.
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It){It->CancelSpecialAttack();It->Destroy();}
    G->Enemies.Reset();G->Boss=nullptr;G->Miniboss=nullptr;
}

void URogueDunesVisualAudit::StartMap(ARogueGameMode* G,FName Map)
{
    if(!G->bInSanctuary){G->EndRun(false);G->ReturnToPreparation();}
    Check(G->SelectExpedition(Map),TEXT("Normal expedition selection accepts ")+Map.ToString());
    G->StartRun();Check(!G->bInSanctuary&&G->Phase==ERoguePhase::Playing&&G->GetActiveMapId()==Map,TEXT("Normal start activates ")+Map.ToString());
    G->RunSeed=RogueDunesReview::Seed;G->RunRandom.Initialize(RogueDunesReview::Seed);
    G->Hero->SetActorLocation(FVector::ZeroVector);G->Hero->SetMoveInput(FVector2D::ZeroVector);
    if(Arena.IsValid())Arena->SetSanctuary(false);
    G->Expedition->Reset();G->PowerScrolls->StartRun();G->Expedition->StartScarcityObjective();G->Expedition->RefreshPresentation();
    Check(G->PowerScrolls->GetRecordCount()==6,TEXT("Normal six-scroll presentation retained"));
    ClearEnemies(G);
}

void URogueDunesVisualAudit::Prepare(ARogueGameMode* G,ARogueHUD* HUD)
{
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    if(Scene==0||(bCombatOnly&&!Profile))
    {
        Check(!G->Progression->IsPersistentProfile(),TEXT("Startup used an isolated profile before preparing the visual audit"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
        Check(Profile&&!Profile->IsPersistentProfile(),TEXT("All captures use a fresh transient profile"));
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        Check(Arena.IsValid(),TEXT("Real streamed arena is present"));
        if(!Arena.IsValid()){Finish();return;}
        G->Phase=ERoguePhase::Preparation;G->bInSanctuary=true;G->Hero->ResetForRun();
        G->OpenSanctuaryMenu(0);HUD->SetPreparationTab(0);
        Check(!Profile->IsExpeditionUnlocked(TEXT("AshenDunes")),TEXT("Fresh profile shows the desert lock"));
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())
        {Settings->InterfaceScale=1.f;Settings->CameraShakeScale=0.f;Settings->CameraWidth=GetDefault<URogueSettings>()->CameraWidth;}
        if(bCombatOnly)Check(Profile->RecordExpeditionVictory(TEXT("ShoresOfStyx")),TEXT("Combat-only fixture unlocks Dunes through the normal victory receipt"));
    }
    if(Scene==1)
    {
        Check(Profile->RecordExpeditionVictory(TEXT("ShoresOfStyx")),TEXT("A genuine first-expedition receipt unlocks the selection"));
        Check(G->SelectExpedition(TEXT("AshenDunes")),TEXT("Unlocked desert can be selected"));
        G->OpenSanctuaryMenu(0);HUD->SetPreparationTab(0);
    }
    if(Scene==2||Scene==3)
    {
        StartMap(G,Scene==2?TEXT("ShoresOfStyx"):TEXT("AshenDunes"));
        const int32 Count=Scene==2?3:5;
        for(int32 I=0;I<Count;++I)
        {
            const FVector P=Right*((I-(Count-1)*.5f)*165.f)-Down*65.f;
            ARogueEnemy* Enemy=G->SpawnEnemy(Scene==2?I:ARogueEnemy::DuneHopliteKind+I,&P);
            Check(Enemy!=nullptr,FString::Printf(TEXT("Roster member %d spawned at ordinary gameplay scale"),I));
            if(Enemy&&Scene==3)Check(Enemy->DunesArt&&Enemy->DunesArt->IsVisible()&&Enemy->DunesArt->GetArtTexture(),
                FString::Printf(TEXT("New roster member %d renders imported artwork"),I));
        }
        G->Hero->SetActorLocation(Down*180.f);
    }
    if(Scene==4||Scene==5)
    {
        ClearEnemies(G);G->Phase=ERoguePhase::Playing;G->RunTime=Scene==4?600.f:1200.f;
        const int32 Count=Scene==4?4:1;
        for(int32 I=0;I<Count;++I)
        {
            const FVector P=Right*((I-(Count-1)*.5f)*220.f)+Down*(Scene==5?30.f:-20.f);
            auto* Enemy=G->SpawnEnemy(Scene==4?ARogueEnemy::SpearCommanderKind+I:ARogueEnemy::TalosKind,&P);
            Check(Enemy&&Enemy->DunesArt&&Enemy->DunesArt->IsVisible()&&Enemy->DunesArt->GetArtTexture(),
                FString::Printf(TEXT("Elite/boss %d renders its own imported silhouette"),I));
            if(Scene==5)G->Boss=Enemy;
        }
        G->Hero->SetActorLocation(Down*160.f);
    }
    if(Scene>=6&&Scene<=9)
    {
        ClearEnemies(G);G->Phase=ERoguePhase::Playing;G->RunTime=0;
        const FIntPoint Keys[]={{2,0},{1,2},{3,2},{0,2}};
        const FIntPoint Key=Keys[Scene-6];
        const FVector Center(double(Key.X)*ARogueArena::ChunkSize,double(Key.Y)*ARogueArena::ChunkSize,0);
        G->Hero->SetActorLocation(Center+Down*130.f);Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
        G->Expedition->RefreshPresentation();
        auto* Site=G->Expedition->GetFocusedSite();
        Check(Site&&Site->SiteId==Key&&Site->IsUsingImportedBody(),TEXT("Actual streamed discovery has imported art and the matching interaction focus"));
        Check(ARogueArena::IsPositionClear(Center,48,G),TEXT("Discovery court is reachable"));
    }
    if(Scene==10)
    {
        G->Expedition->RefreshInteractionFocus();G->Expedition->Interact();
        Check(G->Expedition->HasChoice()&&G->Expedition->GetChoices().Num()==2,TEXT("The real Oracle presents its two Life offerings"));
    }
    if(Scene>=11)PrepareCombat(G);
    G->AnnouncementRemaining=0;G->bRunOverviewOpen=false;
    G->Hero->Camera->SetOrthoWidth(RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth));
    G->Hero->Camera->SetRelativeLocation(RogueWorldProjection::CameraLocation());
    // Freeze fixture actors only. HUD rendering and the subsystem's wall-clock
    // capture progression remain active; no automatic attack can spoil comparison.
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {PC->SetMouseLocation(4,4);if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);}
}

void URogueDunesVisualAudit::PrepareCombat(ARogueGameMode* G)
{
    if(Scene==11)StartMap(G,TEXT("AshenDunes"));
    ClearEnemies(G);G->Phase=ERoguePhase::Playing;G->RunTime=1200.f;
    if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())
    {Settings->SetCombatEffectsScale(0.f);Check(Settings->CombatEffectsScale==0.f,TEXT("Optional combat effects disabled through the actual viewing setting"));}
    const FVector Right=RogueWorldProjection::Right(),Side(-Right.Y,Right.X,0);
    // Discovery courts are real, clear terrain. No arena collision is disabled.
    const FVector Court(3.0*ARogueArena::ChunkSize,2.0*ARogueArena::ChunkSize,0);
    FVector Player=Court,BossPosition=Court-Right*300.f,Cover=FVector::ZeroVector;
    if(Scene==14){BossPosition=Court;Player=Court+Right*210.f;}
    if(Scene==12)
    {
        // Use an actual streamed column, with clear ground on both sides.
        G->Hero->SetActorLocation(FVector::ZeroVector);Arena->RefreshStreaming(FVector::ZeroVector,true);
        TArray<URogueArtSpriteComponent*> Props;Arena->GetComponents(Props);bool Found=false;
        for(auto* Art:Props)if(Art->ComponentHasTag(TEXT("DuneColumn")))
        {
            const FVector Scale=Art->GetComponentScale();const auto Region=RogueDunesArt::Region(TEXT("DuneColumn"));
            const FVector Foot=Art->GetComponentLocation()-URogueArtSpriteComponent::AnchorOffset(FMath::Abs(Scale.X)*100.f,FMath::Abs(Scale.Y)*100.f,Region.Anchor)-
                RogueWorldProjection::GroundClearanceOffset(FMath::Abs(Scale.Y)*100.f,Region.Anchor);
            const FVector Start=Foot-Right*330.f,End=Foot+Right*220.f;
            if(!ARogueArena::IsPositionClear(Start,85.f,G)||!ARogueArena::IsPositionClear(End,30.f,G)||
                !ARogueHero::HasClearMeleePath(G,Start,Foot-Right*80.f,35.f))continue;
            Cover=Foot;BossPosition=Start;Player=End;Found=true;break;
        }
        Check(Found,TEXT("Solar Lance fixture finds real, intact pillar cover between Talos and the player"));
        if(!Found)return;
    }
    G->Hero->SetActorLocation(Player);Arena->RefreshStreaming(Player,true);G->Expedition->RefreshPresentation();
    auto* Talos=G->SpawnEnemy(ARogueEnemy::TalosKind,&BossPosition);G->Boss=Talos;
    Check(Talos!=nullptr,TEXT("Combat fixture spawns production Talos at normal gameplay scale"));if(!Talos)return;
    Talos->DunesRecoveryRemaining=0;Talos->DunesPhase=Scene==13?2:Scene==14?3:1;
    Talos->DunesPattern=Scene==12?1:0;Talos->bDunesPhasePatternComplete=false;
    Talos->BeginDunesWarning();
    if(Scene==12)
    {
        // Advance the real three-shot sequence to its central, cover-clipped shot.
        Talos->TelegraphRemaining=0;Talos->ReleaseDunesAttack();Talos->FinishDunesAttack();
        Check(Talos->DunesStep==1&&Talos->DunesFootprints.Num()==1,TEXT("Solar Lance central shot has one captured lane"));
        if(Talos->DunesFootprints.Num()==1)
        {
            const auto& F=Talos->DunesFootprints[0];
            Check(F.Shape==1&&FVector::Dist2D(F.B,Cover)<90.f&&FVector::Dist2D(F.A,F.B)<400.f&&
                !Talos->DunesContainsPoint(Player)&&!ARogueArena::IsPositionClear(Cover,5.f,G),
                TEXT("Solar Lance visible lane stops at solid pillar cover; the player behind it is outside real damage geometry"));
        }
    }
    if(Scene==11)Check(Talos->DunesFootprints.Num()==1&&Talos->DunesFootprints[0].Shape==0&&
        FMath::IsNearlyEqual(Talos->DunesFootprints[0].Radius,125.f)&&Talos->DunesContainsPoint(Player),TEXT("Stomp captures its actual target and 125-unit damage circle"));
    if(Scene==13)
    {
        Check(Talos->DunesFootprints.Num()==3&&Talos->DunesColumns.Num()>=3&&Talos->DunesColumnLanes.Num()==Talos->DunesColumns.Num(),
            TEXT("Falling Colonnade uses aligned column pieces for all three captured damage lanes"));
        G->Hero->SetActorLocation(Player+Side*105.f);
        Check(!Talos->DunesContainsPoint(G->Hero->GetActorLocation()),TEXT("The player stands in a real gap between falling-column lanes"));
    }
    if(Scene==14)
        Check(Talos->DunesFootprints.Num()==8&&!Talos->DunesContainsPoint(Court+Right*210.f)&&
            !Talos->DunesContainsPoint(Court-Right*210.f)&&!Talos->DunesContainsPoint(Court)&&Talos->DunesContainsPoint(Court+Side*210.f),
            TEXT("Furnace Rings has eight warned chords, two opposed safe openings, a safe center and dangerous side arcs"));
    const bool Impact=Scene>=13;
    Talos->TelegraphRemaining=Impact?0.f:Talos->DunesWindup*.3f;
    if(Impact)Talos->ReleaseDunesAttack();
    Talos->UpdateDunesArt(0.f);
    const int32 Pose=Talos->GetDunesVisualPose();const auto PoseRegion=RogueDunesAnimation::Region(TEXT("Talos"),Pose);
    const int32 AttackStart=4+Talos->DunesAttack*4;
    Check(Pose>=AttackStart&&Pose<AttackStart+4&&Talos->DunesArt&&Talos->DunesArt->GetUVMin().Equals(PoseRegion.UVMin)&&
        Talos->DunesArt->GetUVSize().Equals(PoseRegion.UVSize),TEXT("Capture uses Talos's attack-specific authored warning/impact pose cell"));
    Check(Talos->AttackWarnings.Num()==Talos->DunesFootprints.Num()&&!Talos->DunesFootprints.IsEmpty(),TEXT("Every real damage footprint has exactly one essential warning"));
    int32 VisibleLeaders=0;
    for(int32 I=0;I<Talos->AttackWarnings.Num();++I)
    {
        auto* Sigil=Cast<ARogueWarningSigil>(Talos->AttackWarnings[I].Get());
        if(Sigil)Sigil->Tick(0.f);
        if(Sigil&&Sigil->IsDunesVisualLeader()&&Sigil->Art->IsVisible())++VisibleLeaders;
        Check(Sigil&&Sigil->HasImportedArt()&&Sigil->GetCaster()==Talos&&
            Sigil->GetPresentation()==(Impact?ERogueWarningPresentation::Active:ERogueWarningPresentation::Cast)&&
            (Impact?Sigil->GetActiveImpactStrength()>0.f:Sigil->GetCastProgress()>.6f),TEXT("Essential geometry remains visible at the actual cast or impact clock with optional effects off"));
        if(Sigil&&Talos->DunesFootprints.IsValidIndex(I))
        {
            const auto& F=Talos->DunesFootprints[I];const FVector Sample=F.Shape==0?F.A:(F.A+F.B)*.5f;
            bool CoveredByVisibleLeader=false;
            for(auto& W:Talos->AttackWarnings)if(auto* Leader=Cast<ARogueWarningSigil>(W.Get()))
                CoveredByVisibleLeader|=Leader->IsDunesVisualLeader()&&Leader->Art->IsVisible()&&Leader->ContainsDunesPresentationPoint(Sample);
            Check(Sigil->ContainsPoint(Sample)&&Talos->DunesContainsPoint(Sample)&&CoveredByVisibleLeader,
                TEXT("Every real damage footprint is covered by a visible composed warning at the same sample point"));
        }
    }
    Check(VisibleLeaders>0,TEXT("The captured attack retains visible essential warning geometry with optional effects off"));
}

void URogueDunesVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Saved game-rendered screenshot: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetNumberField(TEXT("width"),Width);R->SetNumberField(TEXT("height"),Height);R->SetNumberField(TEXT("seed"),RogueDunesReview::Seed);
    R->SetNumberField(TEXT("camera_width"),RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth));
    R->SetBoolField(TEXT("combat_only"),bCombatOnly);
    R->SetStringField(TEXT("fixture"),TEXT("Production unlocked Dunes map; frozen actual Talos stomp, covered Solar Lance, falling columns and gapped-ring casts/impacts with optional combat effects off. Full mode also captures Embark, Shores, roster, elites and discoveries. Screenshots still require human visual review."));
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),Values);
    Values.Reset();for(const auto& D:ArtDiagnostics)Values.Add(MakeShared<FJsonValueObject>(D));R->SetArrayField(TEXT("art_diagnostics"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueDunesVisualAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/DunesVisual"));
        bMotion=FParse::Param(FCommandLine::Get(),TEXT("RogueDunesMotionAudit"));
        bCombatOnly=FParse::Param(FCommandLine::Get(),TEXT("RogueDunesVisualCombatOnly"));if(bCombatOnly&&!bMotion)Scene=11;
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueDunesVisualLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FString UserDir;Check(FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir)&&!UserDir.IsEmpty(),TEXT("Audit invocation specifies an isolated UserDir"));
        if(Failures){Finish();return;}
    }
    if(Now-Started>(bMotion?600.:100.)){Check(false,TEXT("Visual audit completed within its time limit"));if(bMotion)FinishMotion();else Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!HUD||!G->Hero||!G->Progression||!G->Expedition||!G->PowerScrolls||Now-Started<4)return;
    if(!bAssetsWarm)
    {
        if(!PrewarmAssets()){Finish();return;}
        bAssetsWarm=true;Started=FPlatformTime::Seconds();return;
    }
    if(bMotion){TickMotion(G,HUD);return;}
    if(Scene>=UE_ARRAY_COUNT(RogueDunesReview::Names)){Finish();return;}
    if(!bPrepared)
    {PC->GetViewportSize(Width,Height);Prepare(G,HUD);bPrepared=true;bShot=false;PreparedAt=Now;return;}
    if(!bShot&&Now-PreparedAt>1.5)
    {
        CaptureArtDiagnostics(G);
        Check(HUD->GetTextOverflowCount()==0,TEXT("HUD text remains inside its bounds"));
        const FString Name=FString(RogueDunesReview::Names[Scene])+TEXT(".png");Shots.Add(Name);
        FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;
    }
    if(bShot&&Now-PreparedAt>2.2){++Scene;bPrepared=false;}
}
