#include "RogueLightingValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueProjectile.h"
#include "RogueWarningSigil.h"
#include "RogueWardenPatterns.h"
#include "RogueWorldProjection.h"
#include "RogueVFX.h"
#include "RogueLightingSubsystem.h"
#include "RogueActorShadowSubsystem.h"
#include "RogueWorldInteraction.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/Texture2D.h"
#include "UnrealClient.h"
#include "ShaderCompiler.h"

namespace RogueLightingReview
{
    FString Json(FString Value)
    {
        Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));
        return TEXT("\"")+Value+TEXT("\"");
    }
    FString Point(FVector P) { return FString::Printf(TEXT("[%.3f,%.3f,%.3f]"),P.X,P.Y,P.Z); }
    int32 EnabledForRound(int32 Round) { static const int32 Order[]={0,1,1,0};return Order[FMath::Clamp(Round,0,3)]; }
}

bool URogueLightingValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&
        FParse::Param(FCommandLine::Get(),TEXT("RogueLightingAudit"));
}
bool URogueLightingValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }

void URogueLightingValidationSubsystem::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE LIGHTING AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}

void URogueLightingValidationSubsystem::SetEnabled(bool Enabled)
{
    if(auto* CVar=IConsoleManager::Get().FindConsoleVariable(TEXT("rogue.Lighting.Enabled")))
        CVar->Set(Enabled?1:0,ECVF_SetByCode);
    // The paired review freezes animation/movement, but switches must still
    // refresh the baseline hover offset and scenery's shadow presentation.
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->Tick(0.f);
    for(TActorIterator<ARogueWorldInteractable> It(GetWorld());It;++It)It->Tick(0.f);
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);
        for(auto* Sprite:Sprites)Sprite->TickComponent(0.f,LEVELTICK_All,nullptr);
    }
}

FString URogueLightingValidationSubsystem::SceneFingerprint() const
{
    TArray<FString> Actors;
    const auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(Game&&Game->Hero)
    {
        const auto* Camera=Game->Hero->Camera.Get();
        Actors.Add(TEXT("hero|")+RogueLightingReview::Point(Game->Hero->GetActorLocation()));
        Actors.Add(FString::Printf(TEXT("camera|%.3f|%.3f|%.3f|%.3f"),Camera->GetComponentRotation().Pitch,
            Camera->GetComponentRotation().Yaw,Camera->GetComponentRotation().Roll,Camera->OrthoWidth));
    }
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())
        Actors.Add(It->GetName()+TEXT("|")+RogueLightingReview::Point(It->GetActorLocation())+TEXT("|")+FString::FromInt(It->Sprite->GetFrameIndex()));
    for(TActorIterator<ARogueSummon> It(GetWorld());It;++It)if(It->IsActive())
        Actors.Add(It->GetName()+TEXT("|")+RogueLightingReview::Point(It->GetActorLocation())+TEXT("|")+FString::FromInt(It->Sprite->GetFrameIndex()));
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())
        Actors.Add(It->GetName()+TEXT("|")+RogueLightingReview::Point(It->GetActorLocation()));
    Actors.Sort();return FString::Join(Actors,TEXT("\n"));
}

void URogueLightingValidationSubsystem::FreezePresentation()
{
    // Gameplay poses stay identical between samples. The actual renderer, light
    // subsystem and shadow components keep ticking; this is a render-cost review.
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> CharacterSprites;It->GetComponents(CharacterSprites);
        for(auto* Sprite:CharacterSprites)Sprite->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> ArtSprites;It->GetComponents(ArtSprites);
        for(auto* Sprite:ArtSprites)Sprite->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}

void URogueLightingValidationSubsystem::PrepareScene(ARogueGameMode* Game)
{
    if(bViewportAudit){PrepareViewportScene(Game);return;}
    static const TCHAR* Names[]={TEXT("01-Sanctuary"),TEXT("02-Ground-And-Flying"),TEXT("03-Dense-Wave"),TEXT("04-Boss-Warnings")};
    SceneName=Names[Scene];SetEnabled(true);
    for(ARogueEnemy* E:Game->Enemies)if(IsValid(E))E->Destroy();Game->Enemies.Reset();Game->Boss=nullptr;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)It->Destroy();
    if(Game->Summons){Game->Summons->Reset();Game->Summons->SetComponentTickEnabled(false);}
    ARogueVFXSystem::ResetWorld(this);
    if(Scene==0)
    {
        Game->CloseSanctuaryMenu();Game->Hero->SetActorLocation(FVector(0,50,0));
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Game->Hero->GetActorLocation(),true);
    }
    else
    {
        if(Scene==1){Game->StartRun();ArenaCenter=Game->Hero->GetActorLocation();}
        Game->Hero->SetActorLocation(ArenaCenter);Game->Hero->Stats.MaxHealth=Game->Hero->Health=10000.f;
        Game->RunTime=Scene==3?Game->RunDuration:180.f;Game->AnnouncementRemaining=0.f;
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(ArenaCenter,true);
        if(Scene==1||Scene==2)
        {
            // Real ground summons require a free formation position. Establish
            // allies before surrounding them with the stationary stress crowd.
            if(Game->Summons)
            {
                FRogueSummonRequest Request;Request.SourceId=FName(*FString::Printf(TEXT("LightingReview%d"),Scene));Request.Duration=600.f;
                Request.Kind=ERogueSummonKind::SkeletonWarrior;Game->Summons->SummonBurst(Request,2);
                Request.Kind=ERogueSummonKind::Ghost;Game->Summons->SummonBurst(Request,2);
                int32 Index=0;for(ARogueSummon* Ally:Game->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive())
                {Ally->SetActorTickEnabled(false);++Index;}
                Check(Index==4,TEXT("Ground and spectral allied summons are visible: ")+SceneName);
            }
            const int32 Desired=Scene==1?8:144;
            int32 Spawned=0;
            for(int32 Attempt=0;Attempt<Desired*12&&Spawned<Desired;++Attempt)
            {
                const int32 Kind=Spawned%5==0?ARogueEnemy::WhirlBatKind:Spawned%5==1?ARogueEnemy::ShieldSkeletonKind:Spawned%5==2?9:Spawned%5==3?0:1;
                const float Ring=Scene==1?180.f+65.f*(Attempt/8):145.f+58.f*(Attempt/20);
                const float Angle=Attempt*137.50776f;
                const FVector Position=ArenaCenter+RogueWorldProjection::ScreenMoveToWorld(FVector2D(FMath::Cos(FMath::DegreesToRadians(Angle))*Ring,FMath::Sin(FMath::DegreesToRadians(Angle))*Ring*.65f));
                if(Ring>650.f)break;
                bool AllyClear=true;if(Game->Summons)for(ARogueSummon* Ally:Game->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive())
                    AllyClear&=FVector::DistSquared2D(Position,Ally->GetActorLocation())>FMath::Square(68.f);
                if(!AllyClear)continue;
                if(auto* Enemy=Game->SpawnEnemy(Kind,&Position)){Enemy->SetActorTickEnabled(false);++Spawned;}
            }
            Check(Spawned>=(Scene==1?6:100),TEXT("Production enemy fixture population: ")+SceneName+TEXT(" = ")+FString::FromInt(Spawned));
        }
        else
        {
            const FVector Wanted=ArenaCenter+RogueWorldProjection::ScreenMoveToWorld(FVector2D(30,200));
            FVector Position=ARogueArena::ResolveMovement(Wanted,Wanted,65.f,this);
            ARogueEnemy* Boss=Game->SpawnEnemy(5,&Position);Game->Boss=Boss;
            Check(Boss!=nullptr,TEXT("Production Warden fixture exists"));
            if(Boss)
            {
                Boss->SetActorTickEnabled(false);Boss->WardenPhase=3;Boss->Health=Boss->MaxHealth*.3f;
                Boss->WardenRecoveryRemaining=Boss->AttackCountdown=0.f;
                Boss->BeginWardenWarning(RogueWardenPatterns::Spiral,ArenaCenter-Position);
                for(int32 Step=0;Step<72;++Step)
                {
                    Game->RunTime+=.025f;Boss->Tick(.025f);
                    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()){It->SetActorTickEnabled(false);It->Tick(.025f);}
                    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()){It->SetActorTickEnabled(false);It->Tick(0.f);}
                }
                Check(Boss->WardenProjectiles.Num()>12,TEXT("Boss snapshot contains actual overlapping ring/fan projectiles"));
                if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())
                {
                    Settings->SetCombatEffectsScale(0.f);
                    int32 SoulBolts=0;bool Visible=true,Grounded=true,Materials=true,Unmoved=true;
                    const float HeroHealth=Game->Hero->Health;
                    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)
                    {
                        if(It->IsActorBeingDestroyed()||!It->GetDamageSource().ToString().StartsWith(TEXT("Enemy.Warden.")))continue;
                        const FVector Before=It->GetActorLocation();
                        // Presentation-only refresh avoids a zero-length combat
                        // sweep consuming a bolt already touching the player.
                        It->UpdateWardenSoulVisual(0.f);++SoulBolts;
                        Visible&=It->HasWardenSoulVisual()&&It->SpellSprite->IsVisible()&&!It->SpellSprite->bHiddenInGame&&It->SpellSprite->GetArtTint().A>.99f;
                        Grounded&=RogueWorldProjection::ScreenDirection(It->GetWardenVisualCoreLocation()-Before).IsNearlyZero(.01f);
                        auto* Material=It->SpellSprite->GetMaterial(0);auto* Texture=It->SpellSprite->GetArtTexture();
                        Materials&=Texture&&Texture->GetPathName().Contains(TEXT("WardenProjectile/T_WardenSoulBolt"))&&
                            Material&&Material->GetMaterial()&&Material->GetMaterial()->GetPathName().Contains(TEXT("WardenProjectile/M_WardenSoulBolt"));
                        Unmoved&=It->GetActorLocation().Equals(Before,.001f);
                    }
                    Check(SoulBolts>12&&Visible&&Materials,TEXT("Essential Warden soul-bolt artwork remains visible with optional effect strength zero"));
                    Check(Grounded&&Unmoved&&Game->Hero->Health==HeroHealth,TEXT("Zero-strength presentation review preserves projectile hit centers, positions and player health"));
                    if(auto* Lighting=GetWorld()->GetSubsystem<URogueLightingSubsystem>())
                    {
                        Lighting->ClearPulses();URogueLightingSubsystem::Pulse(this,ArenaCenter,FLinearColor::Red,240.f,.5f,.4f);
                        Check(Lighting->GetPulseCount()==0,TEXT("Actual zero effect-strength setting suppresses optional combat light pulses"));
                        Settings->SetCombatEffectsScale(1.f);
                        URogueLightingSubsystem::Pulse(this,ArenaCenter,FLinearColor::Red,240.f,.5f,.4f);
                        Check(Lighting->GetPulseCount()==1,TEXT("Restoring actual effect strength permits combat lighting"));Lighting->ClearPulses();
                    }
                    Settings->SetCombatEffectsScale(1.f);
                    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&It->HasWardenSoulVisual())It->UpdateWardenSoulVisual(0.f);
                }
            }
        }
    }
    Game->Hero->Camera->SetOrthoWidth(1500.f);Game->Hero->Sprite->AdvanceAnimation(0.f);
    Game->Hero->SetActorTickEnabled(false);Game->SetActorTickEnabled(false);
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->SetActorTickEnabled(false);
    if(Game->Summons)Game->Summons->SetComponentTickEnabled(false);
    FreezePresentation();Fingerprint=SceneFingerprint();
    Check(Game->Hero->Camera->GetComponentRotation().Equals(RogueWorldProjection::CameraRotation(),.01f),TEXT("Approved camera projection is unchanged: ")+SceneName);
    int32 Enemies=0,Flying=0,Projectiles=0;
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()){++Enemies;Flying+=ARogueEnemy::IsFlyingKind(It->Kind)?1:0;}
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())++Projectiles;
    SceneRecords.Add(FString::Printf(TEXT("{\"scene\":%s,\"enemy_count\":%d,\"flying_count\":%d,\"projectile_count\":%d,\"hero\":%s,\"camera_pitch\":-50,\"camera_yaw\":-45,\"camera_width\":1500}"),
        *RogueLightingReview::Json(SceneName),Enemies,Flying,Projectiles,*RogueLightingReview::Point(Game->Hero->GetActorLocation())));
    Round=0;BeginRound();bPrepared=true;
}

void URogueLightingValidationSubsystem::PrepareViewportScene(ARogueGameMode* Game)
{
    static const TCHAR* Names[]={TEXT("01-Sanctuary-Viewport"),TEXT("02-Shores-Viewport"),TEXT("03-Dunes-Viewport"),TEXT("04-Causeway-Viewport")};
    SceneName=Names[Scene];SetEnabled(true);
    for(const auto& Fixture:ViewportFixtures)if(Fixture.IsValid())Fixture->Destroy();
    ViewportFixtures.Reset();ViewportEmitters.Reset();
    if(!Game->bInSanctuary){Game->EndRun(false);Game->ReturnToPreparation();}
    if(Scene>0)
    {
        Game->Progression->RecordExpeditionVictory(TEXT("ShoresOfStyx"));
        Game->Progression->RecordExpeditionVictory(TEXT("AshenDunes"));
        const FName Map=Scene==1?TEXT("ShoresOfStyx"):Scene==2?TEXT("AshenDunes"):TEXT("MourningCauseway");
        Check(Game->SelectExpedition(Map),TEXT("Production map selection accepts viewport fixture: ")+Map.ToString());
        Game->StartRun();Check(Game->GetActiveMapId()==Map,TEXT("The intended chapter owns the actual receiver materials"));
    }
    Game->CloseSanctuaryMenu();Game->AnnouncementRemaining=0.f;
    Game->Hero->SetActorLocation(FVector::ZeroVector);Game->Hero->SetMoveInput(FVector2D::ZeroVector);
    const float Width=Scene==0?1500.f:RogueWorldProjection::CameraWidthFromPreference(1500.f);
    Game->Hero->Camera->SetOrthoWidth(Width);
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(FVector::ZeroVector,true);
    int32 W=0,H=0;if(auto* PC=GetWorld()->GetFirstPlayerController())PC->GetViewportSize(W,H);
    const float Aspect=W>0&&H>0?float(W)/H:16.f/9.f;
    // A complete twelve-source perimeter reproduces the former eight-slot
    // failure. These are real imported, lit props over each chapter's actual
    // ground; no fake screenshot lights or modified gameplay proximity rules.
    for(int32 I=0;I<12;++I)
    {
        const float Angle=I*UE_TWO_PI/12.f;
        const FVector P=RogueWorldProjection::Right()*(FMath::Cos(Angle)*(Width*.5f-35.f))+
            RogueWorldProjection::Up().GetSafeNormal2D()*(FMath::Sin(Angle)*(Width*.5f/Aspect-35.f)/RogueWorldProjection::Up().Size2D());
        auto* Site=GetWorld()->SpawnActor<ARogueWorldInteractable>(P,FRotator::ZeroRotator);
        if(!Site){Check(false,TEXT("Perimeter prop spawned"));continue;}
        // A memorial's consumed flag represents a deliberately lit fixture;
        // ordinary unlit memorials retain their production activation behavior.
        Site->Initialize({1000+I,1000},Scene==3?ERogueWorldSite::MemorialBrazier:ERogueWorldSite::Shrine,Scene==3);
        ViewportFixtures.Add(Site);ViewportEmitters.Add(Site->Flame);
    }
    for(ARogueEnemy* Enemy:Game->Enemies)if(IsValid(Enemy))Enemy->Destroy();Game->Enemies.Reset();Game->Boss=nullptr;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    ARogueVFXSystem::ResetWorld(this);
    Game->SetActorTickEnabled(false);FreezePresentation();Fingerprint=SceneFingerprint();
    SceneRecords.Add(FString::Printf(TEXT("{\"scene\":%s,\"camera_width\":%.2f,\"aspect\":%.4f,\"perimeter_emitters\":%d,\"fixture\":\"real imported perimeter props over actual chapter ground\"}"),
        *RogueLightingReview::Json(SceneName),Width,Aspect,ViewportEmitters.Num()));
    Round=0;BeginRound();bPrepared=true;
}

void URogueLightingValidationSubsystem::BeginRound()
{
    SetEnabled(RogueLightingReview::EnabledForRound(Round)!=0);Frames=0;Mode=0;
    if(auto* Lighting=GetWorld()->GetSubsystem<URogueLightingSubsystem>())Lighting->ClearPulses();
    PhaseStarted=FPlatformTime::Seconds();LastFrame=0;
    CurrentTiming=FTiming();CurrentTiming.Scene=SceneName;CurrentTiming.Round=Round;
    CurrentTiming.Enabled=RogueLightingReview::EnabledForRound(Round);
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It)CurrentTiming.Enemies+=!It->IsActorBeingDestroyed()?1:0;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)CurrentTiming.Projectiles+=!It->IsActorBeingDestroyed()?1:0;
}

void URogueLightingValidationSubsystem::Capture(const FString& Name)
{
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
        if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))Check(HUD->GetTextOverflowCount()==0,TEXT("HUD fits during lighting capture: ")+Name);
    }
    Check(SceneFingerprint()==Fingerprint,TEXT("Identical actor positions, frames and camera: ")+Name);
    RecordMaterialState(Name);
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
}

void URogueLightingValidationSubsystem::RecordMaterialState(const FString& Name)
{
    auto* Collection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/Art/Lighting/MPC_RogueLighting.MPC_RogueLighting"));
    auto* Parameters=Collection?GetWorld()->GetParameterCollectionInstance(Collection):nullptr;
    float Enabled=-1.f;bool Valid=Parameters&&Parameters->GetScalarParameterValue(TEXT("LightingEnabled"),Enabled);
    Valid&=FMath::IsNearlyEqual(Enabled,float(RogueLightingReview::EnabledForRound(Round)));
    FString Slots;int32 PopulatedSources=0;
    for(int32 Slot=0;Slot<URogueLightingSubsystem::MaximumLights;++Slot)
    {
        FLinearColor Position=FLinearColor::Transparent,Color=FLinearColor::Transparent;
        Valid&=Parameters&&Parameters->GetVectorParameterValue(FName(*FString::Printf(TEXT("LightPosition%d"),Slot)),Position);
        Valid&=Parameters&&Parameters->GetVectorParameterValue(FName(*FString::Printf(TEXT("LightColor%d"),Slot)),Color);
        if(Slot<URogueLightingSubsystem::MaximumPersistentLights&&Position.A>=40.f&&Color.A>.01f&&
            FMath::Max3(Color.R,Color.G,Color.B)>.01f)++PopulatedSources;
        if(Slot)Slots+=TEXT(",");
        Slots+=FString::Printf(TEXT("{\"slot\":%d,\"position_radius\":[%.3f,%.3f,%.3f,%.3f],\"color_intensity\":[%.5f,%.5f,%.5f,%.5f]}"),Slot,
            Position.R,Position.G,Position.B,Position.A,Color.R,Color.G,Color.B,Color.A);
    }
    Check(Valid,TEXT("Actual world material parameters contain expected enable state and every bounded light slot: ")+Name);
    if(Scene==0&&Round==1)
        Check(PopulatedSources>0,TEXT("The renderer's current sanctuary material collection contains populated local-light slots"));
    if(Round==0)
        Check(FMath::IsNearlyZero(Enabled),TEXT("The renderer's current material collection actually disables lighting for the baseline: ")+Name);
    float HeroReceive=-1.f;FString HeroMaterial;const auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(Game&&Game->Hero&&Game->Hero->Sprite)
    {
        auto* Material=Game->Hero->Sprite->GetMaterial(0);HeroMaterial=GetPathNameSafe(Material);
        Check(Material&&Material->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("LightingReceive")),HeroReceive)&&HeroReceive>.99f,
            TEXT("Hero's actual material receives local lighting: ")+Name);
    }
    int32 GroundChecked=0,GroundReceivers=0;FString FirstGround;float FirstGroundValue=-1;
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)
    {
        TArray<URogueGroundComponent*> Ground;It->GetComponents(Ground);
        for(auto* Piece:Ground)
        {
            if(!Piece->bTextured)continue;
            if(auto* Material=Piece->GetMaterial(0))
            {
                float Receive=-1;++GroundChecked;
                const bool Found=Material->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("LightingReceive")),Receive);
                if(Found&&Receive>.99f)++GroundReceivers;
                if(FirstGround.IsEmpty()){FirstGround=GetPathNameSafe(Material);FirstGroundValue=Receive;}
            }
        }
    }
    Check(GroundChecked>0&&GroundReceivers==GroundChecked,TEXT("Actual textured ground materials receive lighting: ")+Name);
    MaterialRecords.Add(FString::Printf(TEXT("{\"capture\":%s,\"enabled\":%.2f,\"populated_persistent_slots\":%d,\"hero_material\":%s,\"hero_receive\":%.2f,\"ground_checked\":%d,\"ground_receivers\":%d,\"first_ground_material\":%s,\"first_ground_receive\":%.2f,\"slots\":[%s]}"),
        *RogueLightingReview::Json(Name),Enabled,PopulatedSources,*RogueLightingReview::Json(HeroMaterial),HeroReceive,GroundChecked,GroundReceivers,*RogueLightingReview::Json(FirstGround),FirstGroundValue,*Slots));
}

void URogueLightingValidationSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;SetEnabled(true);
    Check(Shots.Num()==8&&SceneRecords.Num()==4&&Timings.Num()==16,TEXT("All four paired scenes and sixteen timing samples completed"));
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"fixture\":\"Opt-in transient profile; production terrain, actors and renderer; gameplay poses held fixed for identical paired scenes; normal camera; no claims about human difficulty or complete moving-run performance\",\"timing_method\":\"Platform-clock frame intervals, shader readiness and at least 3 seconds plus 60 warmup frames before each %d-frame sample; balanced disabled/enabled/enabled/disabled order; screenshots outside measured samples; includes renderer and presentation subsystem cost, excludes moving enemy AI\",\"baseline_switch\":\"rogue.Lighting.Enabled=0\",\"scenes\":[%s],\"timings\":["),
        *RogueLightingReview::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,SampleFrames,*FString::Join(SceneRecords,TEXT(",")));
    for(int32 Index=0;Index<Timings.Num();++Index)
    {
        const FTiming& Timing=Timings[Index];TArray<double> Sorted=Timing.Milliseconds;Sorted.Sort();
        double Total=0;for(double Value:Sorted)Total+=Value;const double Mean=Sorted.IsEmpty()?0:Total/Sorted.Num();
        const double Median=Sorted.IsEmpty()?0:Sorted[Sorted.Num()/2];
        const double P95=Sorted.IsEmpty()?0:Sorted[FMath::Min(Sorted.Num()-1,FMath::FloorToInt(Sorted.Num()*.95f))];
        if(Index)Report+=TEXT(",");
        Report+=FString::Printf(TEXT("{\"scene\":%s,\"round\":%d,\"enabled\":%d,\"frames\":%d,\"enemy_count\":%d,\"projectile_count\":%d,\"mean_ms\":%.4f,\"median_ms\":%.4f,\"p95_ms\":%.4f}"),
            *RogueLightingReview::Json(Timing.Scene),Timing.Round,Timing.Enabled,Sorted.Num(),Timing.Enemies,Timing.Projectiles,Mean,Median,P95);
    }
    Report+=TEXT("],\"checks\":[");for(int32 Index=0;Index<Checks.Num();++Index){if(Index)Report+=TEXT(",");Report+=RogueLightingReview::Json(Checks[Index]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 Index=0;Index<Shots.Num();++Index){if(Index)Report+=TEXT(",");Report+=RogueLightingReview::Json(Shots[Index]);}
    Report+=TEXT("],\"material_states\":[")+FString::Join(MaterialRecords,TEXT(","))+TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE LIGHTING AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueLightingValidationSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>360){Check(false,TEXT("Lighting review completes inside six minutes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!PC||!Settings||!Game->Progression||!Game->Hero||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueLightingLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Lighting")/FPaths::MakeValidFileName(Label));
        IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Review cannot write player progress or preferences"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        Check(IConsoleManager::Get().FindConsoleVariable(TEXT("rogue.Lighting.Enabled"))!=nullptr,TEXT("Lighting comparison switch is registered"));
        if(!IConsoleManager::Get().FindConsoleVariable(TEXT("rogue.Lighting.Enabled"))){Finish();return;}
        FParse::Value(FCommandLine::Get(),TEXT("RogueLightingSampleFrames="),SampleFrames);SampleFrames=FMath::Clamp(SampleFrames,120,600);
        bViewportAudit=FParse::Param(FCommandLine::Get(),TEXT("RogueLightingViewportAudit"));
        Settings->SetCameraShakeScale(0.f);Settings->SetInterfaceScale(1.f);
        if(auto* Limit=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))Limit->Set(0,ECVF_SetByCode);
        if(auto* VSync=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))VSync->Set(0,ECVF_SetByCode);
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
        Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
    }
    if(!bPrepared){PrepareScene(Game);return;}
    if(Mode==0)
    {
        // Fast offscreen frames do not establish first-use shader readiness.
        // Keep identical prop artwork loaded before either paired sample.
        if(Now-PhaseStarted<3.0 || (GShaderCompilingManager&&GShaderCompilingManager->IsCompiling()))
        {Frames=0;return;}
        if(++Frames<60)return;Frames=0;Mode=1;LastFrame=Now;return;
    }
    if(Mode==1)
    {
        CurrentTiming.Milliseconds.Add((Now-LastFrame)*1000.);LastFrame=Now;
        if(++Frames<SampleFrames)return;
        Check(SceneFingerprint()==Fingerprint,TEXT("Stable fixture throughout sample: ")+SceneName+TEXT(" round ")+FString::FromInt(Round));
        if(auto* Lighting=GetWorld()->GetSubsystem<URogueLightingSubsystem>())
        {
            Check(Lighting->HasLightingMaterial(),TEXT("Lighting parameter material is loaded: ")+SceneName+TEXT(" round ")+FString::FromInt(Round));
            Check(Lighting->GetActiveLightCount()<=URogueLightingSubsystem::MaximumLights&&Lighting->GetPulseCount()<=URogueLightingSubsystem::MaximumPulses,
                TEXT("Visible light/pulse budgets remain bounded: ")+SceneName+TEXT(" round ")+FString::FromInt(Round));
            if(Scene==0&&CurrentTiming.Enabled)
                Check(Lighting->GetSourceCount()>0&&Lighting->GetActiveLightCount()>0,TEXT("Real sanctuary emitters are registered and active: round ")+FString::FromInt(Round));
            if(bViewportAudit&&CurrentTiming.Enabled)
            {
                for(const auto& Emitter:ViewportEmitters)
                    Check(Emitter.IsValid()&&Emitter->IsVisible()&&Lighting->HasPersistentLight(Emitter.Get()),
                        TEXT("A visible perimeter source is illuminated before approaching it: ")+SceneName);
                Check(Lighting->GetVisibleCandidateCount()<=URogueLightingSubsystem::MaximumPersistentLights,
                    TEXT("The representative viewport fits the persistent-light budget: ")+SceneName);
            }
            if(!CurrentTiming.Enabled)Check(Lighting->GetActiveLightCount()==0,TEXT("Comparison baseline disables active lights: ")+SceneName+TEXT(" round ")+FString::FromInt(Round));
        }
        if(auto* Shadows=GetWorld()->GetSubsystem<URogueActorShadowSubsystem>())
        {
            Check(Shadows->GetRegisteredCount()>0&&Shadows->GetVisibleCount()<=URogueActorShadowSubsystem::MaximumVisibleShadows,
                TEXT("Living cast registers within the shadow budget: ")+SceneName+TEXT(" round ")+FString::FromInt(Round));
            Check(CurrentTiming.Enabled?Shadows->GetVisibleCount()>0:Shadows->GetVisibleCount()==0,
                TEXT("Actor shadows obey the paired comparison switch: ")+SceneName+TEXT(" round ")+FString::FromInt(Round));
        }
        Timings.Add(MoveTemp(CurrentTiming));Mode=2;PhaseStarted=Now;
        if(Round<2)Capture(SceneName+(Round==0?TEXT("-Before.png"):TEXT("-After.png")));return;
    }
    if(Now-PhaseStarted<.35)return;
    if(++Round<4){BeginRound();return;}
    if(++Scene>=4){Finish();return;}bPrepared=false;
}
