#include "RogueDunesVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueDunesArt.h"
#include "RogueDunesAnimation.h"
#include "RogueArena.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "RogueWarningSigil.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueActorShadowSubsystem.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace RogueDunesMotion
{
struct FClip {const TCHAR* Name;int32 Kind,Phase,Pattern;bool Reduced;bool Contact=false,Shores=false,Crowd=false;};
const FClip Clips[]={
    {TEXT("01-Dune-Hoplite"),15,1,0,false},
    {TEXT("02-Sand-Scorpion"),16,1,0,false},
    {TEXT("03-Ember-Lamia"),17,1,0,false},
    {TEXT("04-Bronze-Sentinel"),18,1,0,false},
    {TEXT("05-Sandbound-Shade"),19,1,0,false},
    {TEXT("06-Spear-Commander-Volley"),20,1,0,false},
    {TEXT("07-Scorpion-King-Burrow"),21,1,0,false},
    {TEXT("08-Oracle-Lamia-Weave"),22,1,0,false},
    {TEXT("09-Bronze-Guardian-Charge"),23,1,0,false},
    {TEXT("10-Talos-Stomp"),24,1,0,false},
    {TEXT("11-Spear-Commander-Thrust"),20,1,1,true},
    {TEXT("12-Scorpion-King-Reap"),21,1,1,true},
    {TEXT("13-Bronze-Guardian-Aftershock"),23,1,1,true},
    {TEXT("14-Talos-Solar-Lance"),24,1,1,true},
    {TEXT("15-Talos-Falling-Colonnade"),24,2,0,true},
    {TEXT("16-Talos-Furnace-Rings"),24,3,0,true},
    {TEXT("17-Crowded-Overlap-Reduced-Effects"),24,3,0,true,false,false,true},
    {TEXT("18-Shores-Spirit-Palm-Strike"),2,1,0,false,true,true},
    {TEXT("19-Shores-Archer-Bow-Strike"),7,1,0,false,true,true},
    {TEXT("20-Shores-Oracle-Staff-Jab"),11,1,0,true,true,true},
    {TEXT("21-Dunes-Shield-Skeleton-Close-Strike"),13,1,0,true,true,false}
};
constexpr float Step=1.f/30.f,IdleEnd=.6f,CastAt=1.4f;
constexpr int32 StepsPerCapture=3;
const TCHAR* Stage(const ARogueEnemy* E)
{
    if(E->bDead)return TEXT("death");
    const int32 Melee=E->GetCloseMeleePhase();
    if(Melee>0)return Melee==1?TEXT("melee warning"):Melee==2?TEXT("melee release"):TEXT("melee recovery");
    if(E->TelegraphRemaining>0.f)return TEXT("warning");
    if(E->GetWarningActiveRemaining()>0.f)return TEXT("release");
    if(E->GetDunesRecoveryRemaining()>0.f)return TEXT("recovery");
    return TEXT("locomotion");
}
}

void URogueDunesVisualAudit::PrepareMotion(ARogueGameMode* G,ARogueHUD* HUD)
{
    const auto& Clip=RogueDunesMotion::Clips[MotionClip];
    if(!Profile)
    {
        Prepare(G,HUD);if(bFinished)return;
        Check(Profile->RecordExpeditionVictory(TEXT("ShoresOfStyx")),TEXT("Motion fixture unlocks the desert with its genuine victory receipt"));
        StartMap(G,TEXT("AshenDunes"));
        Check(G->Hero->Camera->OrthoWidth==RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth),
            TEXT("Motion review retains normal gameplay camera width"));
    }
    const FName Map=Clip.Shores?TEXT("ShoresOfStyx"):TEXT("AshenDunes");
    if(G->GetActiveMapId()!=Map)StartMap(G,Map);
    ClearEnemies(G);G->Expedition->Reset();if(G->Obols)G->Obols->Reset();
    for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)It->Destroy();
    MotionActors.Reset();MotionPoses.Reset();MotionStep=MotionFrame=0;MotionClock=0;MotionDeathClock=-1;
    bMotionCast=bMotionRelease=bMotionRecovery=bMotionDeath=false;MotionMaxAnchorError=0;MotionReturnClock=-1.f;
    G->Phase=ERoguePhase::Playing;G->bVictoryPending=false;G->RunTime=600.f+30.f*MotionClip;G->AnnouncementRemaining=0;G->bRunOverviewOpen=false;
    if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())Settings->SetCombatEffectsScale(Clip.Reduced?0.f:1.f);
    const FVector Right=RogueWorldProjection::Right(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    const FVector Court=Clip.Shores?FVector::ZeroVector:
        FVector(3.0*ARogueArena::ChunkSize,2.0*ARogueArena::ChunkSize,0)+Down*260.f;
    G->Hero->SetActorLocation(Court+Right*280.f);G->Hero->Health=G->Hero->Stats.MaxHealth;
    Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);G->Expedition->RefreshPresentation();
    const FVector Position=Court-Right*180.f;
    auto* Enemy=G->SpawnEnemy(Clip.Kind,&Position);
    Check(Enemy&&Enemy->DunesArt&&Enemy->DunesArt->GetArtTexture()&&
        (Enemy->DunesArt->IsVisible()||Clip.Shores&&Enemy->Sprite->IsVisible()),
        FString::Printf(TEXT("Motion clip %s has visible production artwork"),Clip.Name));
    if(!Enemy){FinishMotion();return;}
    Enemy->DunesRecoveryRemaining=0.f;Enemy->AttackCountdown=100.f;Enemy->DunesPhase=Clip.Phase;Enemy->DunesPattern=Clip.Pattern;
    Enemy->bDunesPhasePatternComplete=false;Enemy->MoveSpeed=0.f;Enemy->UpdateDunesArt(0.f);MotionActors.Add(Enemy);
    if(Clip.Kind==ARogueEnemy::TalosKind)G->Boss=Enemy;
    if(Clip.Crowd)
    {
        // Deliberate overlap fixture, not an assertion about normal encounter
        // concurrency. Keep actual attack footprints and all clocks intact.
        for(int32 I=0;I<8;++I)
        {
            const FVector P=Court+Right*((I%4-1.5f)*150.f)+Down*(I<4?-145.f:135.f);
            auto* Extra=G->SpawnEnemy(15+I%9,&P);
            if(!Extra)continue;
            Extra->DunesRecoveryRemaining=0;Extra->AttackCountdown=100;Extra->MoveSpeed=0;MotionActors.Add(Extra);
        }
        Check(MotionActors.Num()==9,TEXT("Crowded visual fixture contains Talos and eight distinct surrounding actors"));
    }
    // Freeze automatic actor ticks so each rendered step advances the real
    // production tick exactly once below, regardless of screenshot write cost.
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* Sprite:Sprites)Sprite->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* Sprite:Art)Sprite->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {PC->SetMouseLocation(4,4);if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);PC->GetViewportSize(Width,Height);}
    IFileManager::Get().MakeDirectory(*(Folder/Clip.Name),true);bPrepared=true;PreparedAt=FPlatformTime::Seconds();
}

void URogueDunesVisualAudit::CaptureMotion(ARogueGameMode* G)
{
    const auto& Clip=RogueDunesMotion::Clips[MotionClip];
    const FString Shot=FString(Clip.Name)/FString::Printf(TEXT("frame-%04d.png"),MotionFrame++);
    Shots.Add(Shot);FScreenshotRequest::RequestScreenshot(Folder/Shot,false,false,false,FIntRect(),true);
    auto Frame=MakeShared<FJsonObject>();Frame->SetNumberField(TEXT("clip"),MotionClip);Frame->SetStringField(TEXT("image"),Shot);
    Frame->SetNumberField(TEXT("time_seconds"),MotionClock);Frame->SetNumberField(TEXT("simulation_step"),MotionStep);
    TArray<TSharedPtr<FJsonValue>> Actors;
    for(auto& Weak:MotionActors)if(auto* Enemy=Weak.Get();Enemy&&!Enemy->IsActorBeingDestroyed())
    {
        auto A=MakeShared<FJsonObject>();A->SetNumberField(TEXT("kind"),Enemy->Kind);A->SetNumberField(TEXT("frame"),Enemy->GetDunesVisualPose());
        A->SetStringField(TEXT("stage"),RogueDunesMotion::Stage(Enemy));A->SetNumberField(TEXT("attack"),Enemy->DunesAttack);
        A->SetNumberField(TEXT("phase"),Enemy->DunesPhase);A->SetNumberField(TEXT("repeat"),Enemy->DunesStep);
        A->SetNumberField(TEXT("warning_remaining"),Enemy->TelegraphRemaining);A->SetNumberField(TEXT("active_remaining"),Enemy->DunesActiveRemaining);
        A->SetNumberField(TEXT("recovery_remaining"),Enemy->DunesRecoveryRemaining);A->SetNumberField(TEXT("warnings"),Enemy->AttackWarnings.Num());
        A->SetNumberField(TEXT("footprints"),Enemy->DunesFootprints.Num());A->SetStringField(TEXT("ground"),Enemy->GetActorLocation().ToString());
        A->SetNumberField(TEXT("close_melee_phase"),Enemy->GetCloseMeleePhase());
        A->SetNumberField(TEXT("close_melee_progress"),Enemy->GetCloseMeleeProgress());
        A->SetBoolField(TEXT("original_sprite_visible"),Enemy->Sprite->IsVisible());
        A->SetNumberField(TEXT("original_sprite_frame"),Enemy->Sprite->GetFrameIndex());
        if(auto* Art=Enemy->DunesArt.Get();Art&&Art->IsVisible())
        {
            const auto Region=RogueDunesAnimation::Region(Enemy->DunesArtName,Enemy->GetDunesVisualPose());
            FVector2D Anchor=Region.Anchor;if(Art->GetRelativeScale3D().X<0)Anchor.X=1.-Anchor.X;
            const auto Size=Enemy->GetDunesArtDimensions();
            const FVector Expected=URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Anchor)+RogueWorldProjection::GroundClearanceOffset(Size.Y,Anchor);
            const float Error=FVector::Distance(Art->GetRelativeLocation(),Expected);MotionMaxAnchorError=FMath::Max(MotionMaxAnchorError,Error);
            A->SetNumberField(TEXT("anchor_offset_error"),Error);A->SetStringField(TEXT("uv"),Art->GetUVMin().ToString());
            A->SetStringField(TEXT("scale"),Art->GetRelativeScale3D().ToString());
            FRogueActorShadow Shadow;const bool HasShadow=URogueActorShadowSubsystem::Describe(Enemy->Sprite,Shadow);
            A->SetBoolField(TEXT("has_contact_shadow"),HasShadow);
            if(HasShadow)A->SetNumberField(TEXT("shadow_ground_error"),FVector::Dist2D(Shadow.Ground,Enemy->GetActorLocation()));
        }
        Actors.Add(MakeShared<FJsonValueObject>(A));
    }
    Frame->SetArrayField(TEXT("actors"),Actors);MotionFrames.Add(Frame);
}

void URogueDunesVisualAudit::FinishMotionClip(ARogueGameMode* G)
{
    const auto& Clip=RogueDunesMotion::Clips[MotionClip];
    Check(bMotionCast&&bMotionRelease&&bMotionRecovery&&(Clip.Contact?MotionReturnClock>=0.f:bMotionDeath),
        FString::Printf(TEXT("%s records %s"),Clip.Name,Clip.Contact?TEXT("immediate contact, follow-through and return to normal animation"):TEXT("full anticipation, release, recovery and death")));
    const int32 RequiredPoses=Clip.Contact?2:8;
    Check(MotionPoses.Num()>=RequiredPoses,FString::Printf(TEXT("%s uses at least %d different authored frames through its lifecycle"),Clip.Name,RequiredPoses));
    Check(MotionMaxAnchorError<.1f,FString::Printf(TEXT("%s keeps the body anchored throughout all poses (max %.3f units)"),Clip.Name,MotionMaxAnchorError));
    auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("name"),Clip.Name);Row->SetNumberField(TEXT("kind"),Clip.Kind);
    Row->SetNumberField(TEXT("phase"),Clip.Phase);Row->SetNumberField(TEXT("pattern"),Clip.Pattern);Row->SetBoolField(TEXT("optional_effects_disabled"),Clip.Reduced);
    Row->SetBoolField(TEXT("contact_melee"),Clip.Contact);Row->SetStringField(TEXT("map"),Clip.Shores?TEXT("ShoresOfStyx"):TEXT("AshenDunes"));
    Row->SetNumberField(TEXT("frame_count"),MotionFrame);Row->SetNumberField(TEXT("duration_seconds"),MotionClock);
    Row->SetNumberField(TEXT("unique_authored_frames"),MotionPoses.Num());Row->SetNumberField(TEXT("max_anchor_offset_error"),MotionMaxAnchorError);
    MotionClips.Add(Row);ClearEnemies(G);++MotionClip;bPrepared=false;
}

void URogueDunesVisualAudit::TickMotion(ARogueGameMode* G,ARogueHUD* HUD)
{
    if(MotionClip>=UE_ARRAY_COUNT(RogueDunesMotion::Clips)){FinishMotion();return;}
    if(!bPrepared){PrepareMotion(G,HUD);return;}
    // Let the first render upload a changed sprite/ground atlas before clocks move.
    if(FPlatformTime::Seconds()-PreparedAt<.3)return;
    if(MotionClock>16.f){Check(false,TEXT("Motion clip completed within sixteen gameplay seconds"));FinishMotionClip(G);return;}
    const auto& Clip=RogueDunesMotion::Clips[MotionClip];
    auto* Main=MotionActors.Num()?MotionActors[0].Get():nullptr;
    if(!Main||Main->IsActorBeingDestroyed())
    {if(bMotionDeath){FinishMotionClip(G);return;}Check(false,TEXT("Motion subject survives until its recorded death"));FinishMotionClip(G);return;}
    if(MotionClock>=RogueDunesMotion::IdleEnd&&MotionClock<RogueDunesMotion::CastAt)
        for(auto& W:MotionActors)if(auto* E=W.Get())E->MoveSpeed=G->EnemyArchetypes[E->Kind].MoveSpeed;
    if(MotionClock>=RogueDunesMotion::CastAt&&!bMotionCast)
    {
        if(Clip.Contact)
        {
            // Place the opponent at genuine reachable melee range. Production
            // proximity admission, warning, release and recovery own the rest.
            Main->SetActorLocation(G->Hero->GetActorLocation()-RogueWorldProjection::Right()*(Main->CollisionRadius+25.f));
            Main->MoveSpeed=0.f;Main->CloseMeleeCooldownRemaining=0.f;
            Main->WardenRecoveryRemaining=Main->EliteRecoveryRemaining=Main->DunesRecoveryRemaining=0.f;
            if(Main->Kind==ARogueEnemy::ShieldSkeletonKind)Main->AttackCountdown=0.f;
            Check(ARogueHero::HasClearMeleePath(Main,Main->GetActorLocation(),G->Hero->GetActorLocation(),3.f),
                TEXT("Contact animation fixture has an unobstructed real melee path"));
        }
        else for(auto& W:MotionActors)if(auto* E=W.Get()){E->DunesRecoveryRemaining=0;E->BeginDunesWarning();}
        bMotionCast=true;
        if(!Clip.Contact)Check(Main->TelegraphRemaining>=.85f,TEXT("Clip starts its selected attack with the complete production warning"));
    }
    if(bMotionCast&&!bMotionPauseChecked&&Main->TelegraphRemaining>0.f)
    {
        // A long paused tick must not consume poses, warnings or impact time.
        const float Warning=Main->TelegraphRemaining,Age=Main->DunesVisualAge;const int32 Pose=Main->GetDunesVisualPose();
        G->Phase=ERoguePhase::Paused;Main->Tick(3.f);
        for(auto& W:Main->AttackWarnings)if(auto* S=Cast<ARogueWarningSigil>(W.Get()))S->Tick(3.f);
        Check(Main->TelegraphRemaining==Warning&&Main->DunesVisualAge==Age&&Main->GetDunesVisualPose()==Pose,
            TEXT("Pause preserves the real attack clock and authored frame"));
        G->Phase=ERoguePhase::Playing;bMotionPauseChecked=true;
    }
    const double TickStart=FPlatformTime::Seconds();
    G->Hero->Health=G->Hero->Stats.MaxHealth;
    for(auto& W:MotionActors)if(auto* E=W.Get();E&&!E->IsActorBeingDestroyed())
    {
        // Special-pattern clips isolate their named action; focused contact
        // clips below separately exercise genuine proximity admission.
        if(!Clip.Contact||MotionReturnClock>=0.f)E->CloseMeleeCooldownRemaining=100.f;
        if(MotionReturnClock>=0.f)E->AttackCountdown=100.f;
        E->Tick(RogueDunesMotion::Step);E->SetActorTickEnabled(false);
        if(Clip.Contact)
        {
            E->Sprite->TickComponent(RogueDunesMotion::Step,LEVELTICK_All,nullptr);
            E->UpdateDunesArt(0.f);
        }
        if(E==Main)
        {
            if(!Clip.Contact||E->GetCloseMeleePhase()>0)MotionPoses.Add(E->GetDunesVisualPose());
            bMotionRelease|=Clip.Contact?E->GetCloseMeleePhase()==2:E->DunesActiveRemaining>0.f;
            bMotionRecovery|=bMotionRelease&&(Clip.Contact?E->GetCloseMeleePhase()==3:E->DunesRecoveryRemaining>0.f);
        }
        // Extras complete one genuine attack sequence, without a second cast
        // obscuring the main subject's recorded recovery/death.
        if(bMotionRelease&&E->DunesRecoveryRemaining>0.f)E->AttackCountdown=100.f;
    }
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It){It->SetActorTickEnabled(false);It->Tick(RogueDunesMotion::Step);}
    for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It){It->SetActorTickEnabled(false);It->Tick(RogueDunesMotion::Step);}
    MotionTickCosts.Add((FPlatformTime::Seconds()-TickStart)*1000.);
    G->RunTime+=RogueDunesMotion::Step;MotionClock+=RogueDunesMotion::Step;++MotionStep;
    if(Clip.Contact&&bMotionRecovery&&Main->GetCloseMeleePhase()==0&&MotionReturnClock<0.f)
    {
        MotionReturnClock=MotionClock;
        Check(!Clip.Shores||Main->Sprite->IsVisible()&&!Main->DunesArt->IsVisible(),
            TEXT("Shores ranged enemy restores its original animation after the close strike"));
    }
    if(!Clip.Contact&&bMotionRecovery&&!bMotionDeath&&Main->DunesRecoveryRemaining<=.001f)
    {
        // Exercise the production death transition. The isolated fixture clears
        // victory collection afterwards so the full corpse animation can run.
        Main->Health=0;Main->Die(true);G->bVictoryPending=false;G->Phase=ERoguePhase::Playing;Main->Tick(0.f);
        bMotionDeath=true;MotionDeathClock=MotionClock;
        Check(Main->AttackWarnings.IsEmpty()&&Main->DunesProjectiles.IsEmpty()&&!Main->HasCommittedAttack(),
            TEXT("Defeat clears owned warning and attack bookkeeping before corpse frames; launched shots retain their own lifetime"));
    }
    if(MotionStep%RogueDunesMotion::StepsPerCapture==0)CaptureMotion(G);
    if(Clip.Contact&&MotionReturnClock>=0.f&&MotionClock-MotionReturnClock>.4f&&MotionStep%RogueDunesMotion::StepsPerCapture!=0)
        FinishMotionClip(G);
    if(bMotionDeath&&MotionClock-MotionDeathClock>1.4f)FinishMotionClip(G);
}

void URogueDunesVisualAudit::FinishMotion()
{
    if(bFinished)return;bFinished=true;
    int32 Missing=0;for(const auto& Shot:Shots)if(IFileManager::Get().FileSize(*(Folder/Shot))<=1024)++Missing;
    Check(Missing==0,FString::Printf(TEXT("All %d sequence screenshots were saved (%d missing)"),Shots.Num(),Missing));
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetNumberField(TEXT("width"),Width);R->SetNumberField(TEXT("height"),Height);R->SetNumberField(TEXT("simulation_hz"),30);
    R->SetNumberField(TEXT("capture_fps"),10);R->SetNumberField(TEXT("camera_width"),RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth));
    R->SetStringField(TEXT("fixture"),TEXT("Isolated real expedition terrain, 30 Hz production actor/warning/projectile ticks and 10 fps rendered sequences. Hero attacks and encounter spawning are held. Initial stationary/movement intervals, selected special attack pattern and death are fixture-triggered; proximity attacks are held in those clips. Four focused contact clips place an enemy within actual melee range and let production admission, windup, release, recovery and original-animation restoration run. Attack warnings, releases, repeat volleys, recovery, death cleanup and animation clocks execute production code. Crowded clip deliberately overlaps attacks for visual stress; it does not model normal attack admission. This is presentation evidence, not a balance or renderer performance benchmark."));
    MotionTickCosts.Sort();
    if(MotionTickCosts.Num())
    {R->SetNumberField(TEXT("fixture_actor_tick_p95_ms"),MotionTickCosts[FMath::Min(MotionTickCosts.Num()-1,FMath::FloorToInt(MotionTickCosts.Num()*.95f))]);R->SetNumberField(TEXT("fixture_actor_tick_max_ms"),MotionTickCosts.Last());}
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& CheckText:Checks)Values.Add(MakeShared<FJsonValueString>(CheckText));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& Clip:MotionClips)Values.Add(MakeShared<FJsonValueObject>(Clip));R->SetArrayField(TEXT("clips"),Values);
    Values.Reset();for(const auto& Frame:MotionFrames)Values.Add(MakeShared<FJsonValueObject>(Frame));R->SetArrayField(TEXT("frames"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("MotionReport.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    // No resampling or editing of captured images. This local review page plays
    // the original PNG sequence and exposes its exact production-clock state.
    FString Page=TEXT("<!doctype html><meta charset='utf-8'><title>Ashen Dunes motion review</title><style>body{margin:24px;background:#111820;color:#eee;font:15px system-ui}button,select,input{font:inherit;margin:6px;padding:7px}#image{display:block;max-width:100%;image-rendering:pixelated}#timeline{width:55vw}pre{white-space:pre-wrap}small{color:#aebbc7}</style><h1>Ashen Dunes motion review</h1><p>Original game-rendered frames at normal gameplay zoom. Ten frames per second; thirty gameplay ticks per second.</p><select id='clips'></select><button id='play'>Play</button><button id='previous'>Previous</button><button id='next'>Next</button><input id='timeline' type='range' min='0' value='0'><p id='caption'></p><img id='image'><pre id='detail'></pre><small>Fixture controls and verification limitations are recorded in MotionReport.json.</small><script id='data' type='application/json'>");
    Page+=Json.Replace(TEXT("</"),TEXT("<\\/"));
    Page+=TEXT("</script><script>const report=JSON.parse(document.getElementById('data').textContent);const clips=document.getElementById('clips'),timeline=document.getElementById('timeline'),image=document.getElementById('image'),caption=document.getElementById('caption'),detail=document.getElementById('detail');let list=[],index=0,timer=null;report.clips.forEach((c,i)=>{let o=document.createElement('option');o.value=i;o.textContent=c.name;clips.append(o)});function show(){let f=list[index];if(!f)return;timeline.value=index;image.src=f.image;caption.textContent=report.clips[+clips.value].name+' | '+f.time_seconds.toFixed(2)+' s | '+(index+1)+' / '+list.length;detail.textContent=f.actors.map(a=>'Kind '+a.kind+' · '+a.stage+' · authored frame '+a.frame+' · attack '+a.attack+' · phase '+a.phase+' · repeat '+a.repeat+' · anchor error '+(a.anchor_offset_error||0).toFixed(3)).join('\n')}function select(){list=report.frames.filter(f=>f.clip===+clips.value);index=0;timeline.max=list.length-1;show()}function stop(){clearInterval(timer);timer=null;document.getElementById('play').textContent='Play'}clips.onchange=select;timeline.oninput=()=>{stop();index=+timeline.value;show()};document.getElementById('play').onclick=()=>{if(timer){stop();return}timer=setInterval(()=>{index=(index+1)%list.length;show()},100);document.getElementById('play').textContent='Pause'};document.getElementById('previous').onclick=()=>{stop();index=(index+list.length-1)%list.length;show()};document.getElementById('next').onclick=()=>{stop();index=(index+1)%list.length;show()};if(report.clips.length)select();</script>");
    const bool ReviewSaved=FFileHelper::SaveStringToFile(Page,*(Folder/TEXT("MotionReview.html")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved||!ReviewSaved?1:0);
}
