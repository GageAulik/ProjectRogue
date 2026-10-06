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
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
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

namespace
{
// The original 25 scenes remain in their original order. These views extend
// the same production-camera fixture; they never widen or rotate the camera.
struct FCausewayDetailScene {const TCHAR* Name;FVector Hero;int32 Crowd=0;int32 IdolMotionSteps=0;int32 IdolAttackStage=0;};
const FCausewayDetailScene CausewayDetails[]={
    {TEXT("North-Core-Edge"),{-15360,770,0}},
    {TEXT("South-Core-Edge"),{-15360,-770,0}},
    {TEXT("North-Court-Transition"),{900,1280,0}},
    {TEXT("South-Court-Transition"),{900,-1280,0}},
    {TEXT("West-Former-End-Continuation"),{-23800,520,0}},
    {TEXT("East-Former-End-Continuation"),{23800,-520,0}},
    {TEXT("West-North-Broken-Gap"),{-16512,630,0}},
    {TEXT("West-South-Broken-Gap"),{-10496,-630,0}},
    {TEXT("Central-North-Broken-Gap"),{2304,630,0}},
    {TEXT("East-South-Broken-Gap"),{15616,-630,0}},
    {TEXT("East-North-Broken-Gap"),{21184,630,0}},
    {TEXT("North-Streamed-Join"),{14592,1310,0}},
    {TEXT("South-Streamed-Join"),{14592,-1310,0}},
    {TEXT("North-Wall-Damaged-Crowd"),{-15360,600,0},1},
    {TEXT("South-Wall-Damaged-Crowd"),{-15360,-770,0},-1},
    {TEXT("North-Court-Damaged-Crowd"),{0,1120,0},1},
    {TEXT("West-Extension-Damaged-Crowd"),{-25000,600,0},1},
    {TEXT("North-Join-After-Revisit"),{14592,1310,0}},
    {TEXT("North-Wall-Crowd-Moving-Quarter-Second"),{-15360,600,0},1},
    {TEXT("North-Wall-Crowd-Moving-Three-Quarter-Second"),{-15360,600,0},1},
    {TEXT("North-Join-After-Rebase"),{14592,1310,0}},
    {TEXT("North-Flush-Boundary-Actors-And-Warning"),{-15360,876,0}},
    {TEXT("Far-West-Court-Damaged-Crowd"),{-104448,1120,0},1},
    {TEXT("Far-East-Court-Damaged-Crowd"),{104448,-1280,0},-1},
    {TEXT("Far-West-Core-Continuation"),{-125000,770,0}},
    {TEXT("Far-East-Court-Streamed-Join"),{105216,1310,0}},
    {TEXT("Mobile-Idol-First-Step"),{-36864,0,0},0,1},
    {TEXT("Mobile-Idol-Second-Step"),{-36864,0,0},0,3},
    {TEXT("Mourning-Blast-Early-Warning"),{-36864,0,0},0,0,1},
    {TEXT("Mourning-Blast-Late-Warning"),{-36864,0,0},0,0,2},
    {TEXT("Mourning-Blast-Impact"),{-36864,0,0},0,0,3}
};
constexpr int32 BaselineSceneCount=25;
constexpr int32 TotalSceneCount=BaselineSceneCount+UE_ARRAY_COUNT(CausewayDetails);
bool IsRefinementScene(int32 Scene)
{
    // Original indices remain stable in filenames and metrics. The full audit
    // remains the default; the opt-in subset focuses this implementation pass.
    constexpr int32 Selected[]={18,19,29,30,38,39,45,46,47,48,49,50,51,52,53,54,55};
    for(int32 SelectedScene:Selected)if(Scene==SelectedScene)return true;
    return false;
}
FString CausewaySceneName(int32 Scene)
{
    return Scene>=BaselineSceneCount?CausewayDetails[Scene-BaselineSceneCount].Name:
        Scene<18?TEXT("Roster-Attack"):Scene==18?TEXT("West-Chalice"):Scene==19?TEXT("East-Chalice"):
        Scene==20?TEXT("Funeral-Procession"):Scene==21?TEXT("XP-Crystals"):Scene==22?TEXT("Memorial-Brazier"):
        Scene==23?TEXT("Causeway-Former-End-Continuation"):TEXT("Final-Host");
}
}

bool URogueCausewayVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueCausewayVisualAudit"));}
void URogueCausewayVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("CAUSEWAY VISUAL %s"),*Checks.Last());}

void URogueCausewayVisualAudit::Prepare(ARogueGameMode* G)
{
    FrameMilliseconds.Reset();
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
        Check(G->Divinity->GetDivineSparkDefendersRemaining(Scene-18)==5,TEXT("Distant chalice begins sealed by five guardians"));
        if(Scene==19)
        {
            const auto Defenders=G->Enemies;
            for(ARogueEnemy* Enemy:Defenders)if(G->Divinity->IsDivineSparkGuard(Enemy)&&!Enemy->bDead)
                for(int32 Hit=0;Hit<3&&!Enemy->bDead;++Hit)Enemy->TakeHit(Enemy->MaxHealth*1000.f,false);
            Check(G->Divinity->IsDivineSparkUnsealed(1),TEXT("Eastern chalice unlocks after its five actual defender deaths"));
        }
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
        G->Hero->SetActorLocation(Arena->ToLocalPosition(FVector(13824,-980,0)));
        G->RunTime=750.f;
        Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);G->Expedition->RefreshPresentation();
        G->Expedition->RefreshInteractionFocus();G->Expedition->Interact();G->Expedition->Choose(0);
        Check(G->Expedition->GetCausewayBrazierCount()==1,TEXT("The actual brazier interaction lights its persistent presentation"));
    }
    else if(Scene==23)
    {
        G->Hero->SetActorLocation(Arena->ToLocalPosition(FVector(23700,0,0)));G->RunTime=1500.f;
    }
    else if(Scene==24)
    {
        G->RunTime=1600.f;FRandomStream R(81623);
        for(int32 I=0;I<120;++I)
        {
            FVector P=Arena->ToLocalPosition(FVector(R.FRandRange(-750,750),R.FRandRange(-700,700),0));
            if(FVector::DistSquared2D(P,G->Hero->GetActorLocation())<FMath::Square(190.f))continue;
            G->SpawnEnemy(RogueCausewaySchedule::AmbientKind(1600.f,R),&P);
        }
    }
    else
    {
        const FCausewayDetailScene& Detail=CausewayDetails[Scene-BaselineSceneCount];
        G->RunTime=1800.f;
        G->Hero->SetActorLocation(Arena->ToLocalPosition(Detail.Hero));
        if(FMath::Abs(Detail.Hero.X)>30000.)Arena->RebaseIfNeeded();
        Check(RogueCausewayWorld::IsWalkable(Detail.Hero,Scene==46?24.:32.),TEXT("Detail camera remains on the real traversable deck: ")+CausewaySceneName(Scene));
        if(Scene==42||Scene==45)
        {
            const FIntPoint JoinKey=RogueCausewayWorld::ChunkFor(Detail.Hero);
            Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
            const uint32 Before=Arena->GetChunkLayoutSignature(JoinKey);
            Arena->RefreshStreaming(Arena->ToLocalPosition(FVector(-20000,0,0)),true);
            Check(Arena->GetChunkRenderedPieceCount(JoinKey)==0,TEXT("Join chunk genuinely unloads before the revisit"));
            Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
            Check(Before!=0&&Before==Arena->GetChunkLayoutSignature(JoinKey),TEXT("Revisited streamed join reconstructs the same layout"));
            if(Scene==45)
            {
                // Exercise the production manual rebase outside the local
                // capture scene, then restore the same logical camera point.
                const int32 BeforeRebase=Arena->RebaseCount;
                G->Hero->SetActorLocation(FVector(25000,0,0));Arena->RebaseIfNeeded();
                G->Hero->SetActorLocation(Arena->ToLocalPosition(Detail.Hero));
                Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
                Check(Arena->RebaseCount>BeforeRebase&&Before==Arena->GetChunkLayoutSignature(JoinKey),
                    TEXT("Manual rebase preserves the logical join layout"));
            }
        }
        if(Detail.Crowd)
        {
            // Deliberately damaged ordinary/champion/boss actors at 60-80 world
            // units from the parapet. Rows use world axes to expose real wall
            // overlap, without moving scenery or changing collision geometry.
            const int32 Kinds[]={ARogueEnemy::SepulchralArbalistKind,ARogueEnemy::OathbreakerCaptainKind,ARogueEnemy::AeacusKind,
                ARogueEnemy::OathboundHopliteKind,ARogueEnemy::WingedKeresKind,ARogueEnemy::ChainBearerKind,
                ARogueEnemy::MourningIdolKind,ARogueEnemy::GorgonSeerKind,ARogueEnemy::GraveCantorKind,
                ARogueEnemy::FuneraryColossusKind,ARogueEnemy::ErinysExecutionerKind,ARogueEnemy::GatebreakerTitanKind};
            const double Edge=RogueCausewayWorld::HalfWidthAt(Detail.Hero.X);
            for(int32 I=0;I<UE_ARRAY_COUNT(Kinds);++I)
            {
                const int32 Row=I/3,Column=I%3;
                const FVector Logical(Detail.Hero.X+(Column-1)*200.*(Detail.Crowd<0?-1.:1.),Detail.Crowd*(Edge-80.-Row*112.),0);
                const FVector P=Arena->ToLocalPosition(Logical);
                ARogueEnemy* Enemy=G->SpawnEnemy(Kinds[I],&P);
                Check(Enemy!=nullptr,FString::Printf(TEXT("Near-wall damaged kind %d spawned"),Kinds[I]));
                if(!Enemy)continue;
                Enemy->TakeHit(Enemy->MaxHealth*(.24f+.10f*(I%3)),false);
                Check(!Enemy->bDead&&Enemy->Health>0.f&&Enemy->Health<Enemy->MaxHealth,
                    FString::Printf(TEXT("Near-wall kind %d has real partial Life"),Kinds[I]));
                Check(RogueCausewayWorld::IsWalkable(Logical,Enemy->CollisionRadius),
                    FString::Printf(TEXT("Near-wall kind %d keeps its collision on the deck"),Kinds[I]));
                if(Kinds[I]==ARogueEnemy::AeacusKind)G->Boss=Enemy;
            }
            if(Scene==43||Scene==44)
            {
                const int32 Steps=Scene==43?15:45;
                for(int32 Step=0;Step<Steps;++Step)
                {
                    const auto MovingEnemies=G->Enemies;
                    for(const auto& Enemy:MovingEnemies)if(IsValid(Enemy)&&!Enemy->bDead)Enemy->Tick(1.f/60.f);
                }
                Check(G->Hero->Health>0.f,TEXT("Player survives the sampled production crowd movement"));
            }
        }
        if(Detail.IdolMotionSteps>0)
        {
            const FVector Start=G->Hero->GetActorLocation()+FVector(-520,0,0);
            auto* Idol=G->SpawnEnemy(ARogueEnemy::MourningIdolKind,&Start);
            Check(Idol!=nullptr,TEXT("Ordinary white Idol spawns in its real remote court"));
            if(Idol)
            {
                Idol->AttackCountdown=1000.f;
                for(int32 Step=0;Step<Detail.IdolMotionSteps;++Step)Idol->Tick(.1f);
                Check(Idol->GetActorLocation().X>Start.X&&Idol->GetCausewayVisualPose()>=2&&Idol->GetCausewayVisualPose()<=3,
                    TEXT("The ordinary Idol advances using the existing articulated walking frames"));
            }
        }
        if(Detail.IdolAttackStage>0)
        {
            // Preparing a scene removes actors, not the shared attack-admission
            // clock. Advance between samples so each uses natural commitment.
            G->RunTime=600.f+10.f*Detail.IdolAttackStage;
            const FVector Start=G->Hero->GetActorLocation()+FVector(-220,0,0);
            auto* Idol=G->SpawnEnemy(ARogueEnemy::MourningIdolKind,&Start);
            Check(Idol!=nullptr,TEXT("Aggressive priest spawns with the production kind and attack"));
            if(Idol)
            {
                // Isolate the attack's release from defeat or incidental melee.
                G->Hero->Stats.MaxHealth=G->Hero->Health=10000.f;
                Idol->AttackCountdown=0.f;Idol->Tick(.01f);
                Check(Idol->TelegraphRemaining>0.f,TEXT("Real close-range pursuit naturally commits the blast"));
                const float Before=G->Hero->Health;
                Idol->Tick(Detail.IdolAttackStage==1?.35f:Detail.IdolAttackStage==2?.85f:1.02f);
                Check(Idol->GetActorLocation().Equals(Start,.01f),TEXT("The priest and blast remain planted after commitment"));
                Check(Idol->CausewayFootprints.Num()==1&&Idol->CausewayFootprints[0].Radius==RogueCausewayCombat::IdolBlastRadius,
                    TEXT("The visible blast retains its actual 420-unit damaging radius"));
                Check((G->Hero->Health<Before)==(Detail.IdolAttackStage==3),TEXT("Only the impact frame removes actual player Life"));
                for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(It->GetCaster()==Idol)It->Tick(0.f);
            }
        }
        if(Scene==46)
        {
            // The hero's real terrain radius is 24; the adjacent Hoplite has
            // radius 29. Probe the legal boundary instead of stopping at the
            // more comfortable 80-unit spacing used by the crowded views.
            const FVector CasterPosition=Arena->ToLocalPosition(FVector(-15540,870,0));
            auto* Caster=G->SpawnEnemy(ARogueEnemy::OathboundHopliteKind,&CasterPosition);
            Check(Caster!=nullptr,TEXT("Flush-boundary Hoplite spawned"));
            if(Caster)
            {
                Caster->TakeHit(Caster->MaxHealth*.35f,false);
                Check(RogueCausewayWorld::IsWalkable(Arena->ToLogicalPosition(CasterPosition),Caster->CollisionRadius),TEXT("Flush-boundary Hoplite retains its legal collision clearance"));
#if WITH_DEV_AUTOMATION_TESTS
                Check(Caster->DebugBeginCausewayAttack(0),TEXT("Flush-boundary warning belongs to a real Hoplite attack"));
                Caster->Tick(.35f);
#endif
                int32 BoundWarnings=0;
                for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(It->GetCaster()==Caster){It->Tick(0.f);++BoundWarnings;}
                Check(BoundWarnings>0,TEXT("Actual hostile lane warning grazes the foreground parapet"));
            }
            const FVector ArcherPosition=Arena->ToLocalPosition(FVector(-15180,870,0));
            auto* Archer=G->SpawnEnemy(ARogueEnemy::SepulchralArbalistKind,&ArcherPosition);
            Check(Archer!=nullptr,TEXT("Flush-boundary small ranged enemy spawned"));
            if(Archer)Archer->TakeHit(Archer->MaxHealth*.4f,false);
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

void URogueCausewayVisualAudit::RecordSceneMetrics(ARogueGameMode* G,const FString& Shot)
{
    auto Data=MakeShared<FJsonObject>();Data->SetStringField(TEXT("name"),CausewaySceneName(Scene));
    Data->SetStringField(TEXT("screenshot"),Shot);Data->SetNumberField(TEXT("index"),Scene+1);
    const FVector Hero=Arena->ToLogicalPosition(G->Hero->GetActorLocation());
    Data->SetNumberField(TEXT("heroLogicalX"),Hero.X);Data->SetNumberField(TEXT("heroLogicalY"),Hero.Y);
    Data->SetNumberField(TEXT("cameraWidth"),G->Hero->Camera->OrthoWidth);
    Data->SetNumberField(TEXT("activeChunks"),Arena->GetActiveChunkCount());
    Data->SetNumberField(TEXT("activePieces"),Arena->GetActivePieceCount());
    Data->SetNumberField(TEXT("rebaseCount"),Arena->RebaseCount);
    TArray<double> RefreshMilliseconds;
    for(int32 I=0;I<16;++I){const double Before=FPlatformTime::Seconds();Arena->Tick(1.f/60.f);RefreshMilliseconds.Add((FPlatformTime::Seconds()-Before)*1000.);}
    RefreshMilliseconds.Sort();const FRogueSceneryUpdateStats Refresh=Arena->GetSceneryUpdateStats();
    auto Timing=MakeShared<FJsonObject>();Timing->SetNumberField(TEXT("samples"),RefreshMilliseconds.Num());
    Timing->SetNumberField(TEXT("arenaRefreshMedianMs"),RefreshMilliseconds[8]);
    Timing->SetNumberField(TEXT("arenaRefreshP95Ms"),RefreshMilliseconds[15]);
    Timing->SetNumberField(TEXT("sceneryLastMs"),Refresh.LastMilliseconds);
    Timing->SetNumberField(TEXT("sceneryEvaluatedProps"),Refresh.EvaluatedProps);
    Timing->SetNumberField(TEXT("sceneryProjectedProps"),Refresh.ProjectedProps);
    if(!FrameMilliseconds.IsEmpty())
    {
        FrameMilliseconds.Sort();Timing->SetNumberField(TEXT("frameIntervalSamples"),FrameMilliseconds.Num());
        Timing->SetNumberField(TEXT("frameIntervalMedianMs"),FrameMilliseconds[FrameMilliseconds.Num()/2]);
        Timing->SetNumberField(TEXT("frameIntervalP95Ms"),FrameMilliseconds[FMath::Clamp(FMath::CeilToInt(FrameMilliseconds.Num()*.95)-1,0,FrameMilliseconds.Num()-1)]);
    }
    Timing->SetStringField(TEXT("limitations"),TEXT("Uncontrolled desktop, frozen actors, one viewport. Sixteen synchronous arena refresh calls measure CPU scenery/streaming refresh only. Frame intervals include renderer/pacing; neither metric proves live crowd FPS or GPU cost."));
    Data->SetObjectField(TEXT("timing"),Timing);
    auto Scenery=MakeShared<FJsonObject>();TArray<UStaticMeshComponent*> Meshes;Arena->GetComponents(Meshes);
    for(const TCHAR* Tag:{TEXT("CausewayDeck"),TEXT("CausewayDepths"),TEXT("CausewayDepthMist"),TEXT("CausewayParapet"),TEXT("CausewayCoping"),TEXT("CausewayFoundation"),TEXT("CausewaySupports")})
    {
        int32 Count=0;for(auto* Mesh:Meshes)if(IsValid(Mesh)&&Mesh->IsRegistered()&&Mesh->IsVisible()&&Mesh->ComponentHasTag(Tag))
            Count+=Cast<UInstancedStaticMeshComponent>(Mesh)?Cast<UInstancedStaticMeshComponent>(Mesh)->GetInstanceCount():1;
        Scenery->SetNumberField(Tag,Count);
    }
    Data->SetObjectField(TEXT("sceneryInstances"),Scenery);
    TArray<TSharedPtr<FJsonValue>> Batches;
    int32 ArchitectureBatches=0;bool bAllArchitectureMaterials=true,bAllArchitectureMeshes=true,bAllArchitectureWithoutCollision=true;
    for(auto* Mesh:Meshes)if(auto* Instances=Cast<UInstancedStaticMeshComponent>(Mesh))
    {
        if(!Instances->IsRegistered()||!Instances->IsVisible()||!Instances->GetInstanceCount())continue;
        auto Batch=MakeShared<FJsonObject>();Batch->SetStringField(TEXT("name"),Instances->GetName());
        Batch->SetNumberField(TEXT("instances"),Instances->GetInstanceCount());
        Batch->SetBoolField(TEXT("noCollision"),Instances->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        Batch->SetNumberField(TEXT("boundsRadius"),Instances->Bounds.SphereRadius);
        Batch->SetNumberField(TEXT("boundsX"),Instances->Bounds.BoxExtent.X);
        Batch->SetNumberField(TEXT("boundsY"),Instances->Bounds.BoxExtent.Y);
        Batch->SetNumberField(TEXT("boundsZ"),Instances->Bounds.BoxExtent.Z);
        const UStaticMesh* StaticMesh=Instances->GetStaticMesh();
        UMaterialInterface* Material=Instances->GetMaterial(0);
        UMaterial* BaseMaterial=Material?Material->GetMaterial():nullptr;
        Batch->SetStringField(TEXT("mesh"),StaticMesh?StaticMesh->GetPathName():TEXT("None"));
        Batch->SetStringField(TEXT("material"),BaseMaterial?BaseMaterial->GetPathName():TEXT("None"));
        const bool bInstancedMaterial=BaseMaterial&&BaseMaterial->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes);
        Batch->SetBoolField(TEXT("supportsInstancing"),bInstancedMaterial);
        if(Instances->ComponentHasTag(TEXT("CausewayArchitecture")))
        {
            ++ArchitectureBatches;
            bAllArchitectureMaterials&=bInstancedMaterial&&BaseMaterial->GetPathName()==TEXT("/Game/Art/MourningCauseway/Environment/M_CausewayMasonry.M_CausewayMasonry");
            bAllArchitectureMeshes&=StaticMesh&&StaticMesh->GetPathName()==TEXT("/Game/Art/MourningCauseway/Environment/SM_CausewayBlock.SM_CausewayBlock");
            bAllArchitectureWithoutCollision&=Instances->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
        }
        Batches.Add(MakeShared<FJsonValueObject>(Batch));
    }
    Check(ArchitectureBatches>0&&bAllArchitectureMaterials,TEXT("Architecture uses the imported instancing-enabled masonry material: ")+CausewaySceneName(Scene));
    Check(ArchitectureBatches>0&&bAllArchitectureMeshes,TEXT("Architecture uses the cooked Causeway block mesh: ")+CausewaySceneName(Scene));
    Check(bAllArchitectureWithoutCollision,TEXT("Architecture remains visual only without hidden collision: ")+CausewaySceneName(Scene));
    Data->SetArrayField(TEXT("sceneryBatches"),Batches);
    TArray<TSharedPtr<FJsonValue>> Bars;auto* PC=UGameplayStatics::GetPlayerController(this,0);
    const float Scale=FMath::Clamp(FMath::Min(Width/1440.f,Height/900.f),.65f,2.5f);
    const float Edge=FMath::Max(1.f,FMath::RoundToFloat(Scale));
    const float BarHeight=FMath::Max(3.f,FMath::RoundToFloat(4.f*Scale));
    for(const auto& Enemy:G->Enemies)
    {
        if(!IsValid(Enemy)||Enemy->bDead||Enemy->Health<=0.f)continue;
        const UMeshComponent* Body=Enemy->GetVisibleBodyComponent();if(!Body||!PC)continue;
        FVector Top;if(!Enemy->GetVisibleBodyOverheadAnchor(Top))continue;
        FVector2D Screen;if(!PC->ProjectWorldLocationToScreen(Top,Screen,false))continue;
        const float W=FMath::RoundToFloat((Enemy==G->Boss?54.f:36.f)*Scale),H=BarHeight+Edge*2.f;
        const float X=FMath::RoundToFloat(Screen.X-W*.5f-Edge),Y=FMath::RoundToFloat(Screen.Y-FMath::RoundToFloat(5.f*Scale)-H);
        if(X<0||Y<0||X+W+2*Edge>Width||Y+H>Height)continue;
        auto Bar=MakeShared<FJsonObject>();Bar->SetNumberField(TEXT("kind"),Enemy->Kind);
        Bar->SetNumberField(TEXT("healthRatio"),Enemy->Health/Enemy->MaxHealth);
        Bar->SetNumberField(TEXT("x"),X);Bar->SetNumberField(TEXT("y"),Y);
        Bar->SetNumberField(TEXT("width"),W+Edge*2);Bar->SetNumberField(TEXT("height"),H);
        Bar->SetNumberField(TEXT("fillWidth"),FMath::Max(1.f,FMath::RoundToFloat(W*Enemy->Health/Enemy->MaxHealth)));
        Bar->SetNumberField(TEXT("edge"),Edge);Bar->SetStringField(TEXT("body"),Body->GetName());
        Bars.Add(MakeShared<FJsonValueObject>(Bar));
    }
    Data->SetArrayField(TEXT("expectedEnemyBars"),Bars);
    // Expected bounds are metadata for screenshot pixel checks, not evidence
    // that Canvas emitted a bar. The external capture check verifies its pixels.
    if(Scene>=BaselineSceneCount&&CausewayDetails[Scene-BaselineSceneCount].Crowd)
        Check(Bars.Num()==12,TEXT("All twelve damaged crowd actors have onscreen bar bounds: ")+CausewaySceneName(Scene));
    SceneMetrics.Add(Data);
}

void URogueCausewayVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Game-rendered capture saved: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("failures"),Failures);R->SetNumberField(TEXT("checks"),Checks.Num());
    R->SetNumberField(TEXT("width"),Width);R->SetNumberField(TEXT("height"),Height);
    R->SetStringField(TEXT("fixture"),TEXT("Transient profile; production map, actors, art, attack warnings and release states at unchanged gameplay camera. Frozen capture fixture, not a balance simulation."));
    R->SetStringField(TEXT("selection"),bIdolOnly?TEXT("CausewayIdolOnly"):bRefinementOnly?TEXT("CausewayRefinementOnly"):TEXT("Full"));
    TArray<TSharedPtr<FJsonValue>> A;for(const FString& C:Checks)A.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("results"),A);
    A.Reset();for(const FString& S:Shots)A.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),A);
    A.Reset();for(const auto& S:SceneMetrics)A.Add(MakeShared<FJsonValueObject>(S));R->SetArrayField(TEXT("scenes"),A);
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
        bRefinementOnly=FParse::Param(FCommandLine::Get(),TEXT("CausewayRefinementOnly"));
        bIdolOnly=FParse::Param(FCommandLine::Get(),TEXT("CausewayIdolOnly"));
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
            TEXT("/Game/Art/MourningCauseway/Warnings/M_CausewayWarning.M_CausewayWarning"),TEXT("/Game/Art/MourningCauseway/Warnings/M_CausewayRibbonWarning.M_CausewayRibbonWarning"),
            TEXT("/Game/Art/MourningCauseway/Environment/M_CausewayStone.M_CausewayStone"),TEXT("/Game/Art/MourningCauseway/Environment/M_CausewayMasonry.M_CausewayMasonry"),
            TEXT("/Game/Art/MourningCauseway/Environment/M_CausewayWater.M_CausewayWater"),TEXT("/Game/Art/MourningCauseway/Environment/M_CausewayMist.M_CausewayMist")})
        {
            auto* M=LoadObject<UMaterialInterface>(nullptr,Path);
            Check(M!=nullptr,FString(TEXT("Imported material: "))+Path);
            if(M){Materials.Add(M);Assets.Add(M);Warm.Add(M);}
        }
        auto* Block=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Art/MourningCauseway/Environment/SM_CausewayBlock.SM_CausewayBlock"));
        Check(Block!=nullptr,TEXT("Imported native Causeway block mesh"));if(Block){Assets.Add(Block);Warm.Add(Block);}
        FAssetCompilingManager::Get().FinishCompilationForObjects(Warm);
        for(auto* M:Materials){M->GetMaterial()->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);M->EnsureIsComplete();}
        FlushRenderingCommands();
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()){Settings->CameraShakeScale=0.f;Settings->InterfaceScale=1.f;}
        Check(G->SelectExpedition(RogueMaps::Causeway()),TEXT("Dunes victory unlocks Causeway selection"));G->StartRun();
        Check(G->RunDuration==1800.f&&G->Divinity->GetDivineSparkRewardCount()==2&&G->PowerScrolls->GetRecordCount()==6,TEXT("Normal run starts with 30 minutes, two chalices and six acquisition records"));
        PC->GetViewportSize(Width,Height);bReady=true;return;
    }
    if(bIdolOnly)while(Scene<TotalSceneCount&&(Scene<BaselineSceneCount||CausewayDetails[Scene-BaselineSceneCount].IdolMotionSteps==0&&CausewayDetails[Scene-BaselineSceneCount].IdolAttackStage==0))++Scene;
    else if(bRefinementOnly)while(Scene<TotalSceneCount&&!IsRefinementScene(Scene))++Scene;
    if(Scene>=TotalSceneCount){Finish();return;}
    if(!bPrepared){Prepare(G);bPrepared=true;bShot=false;PreparedAt=FPlatformTime::Seconds();return;}
    if(!bShot&&DeltaSeconds>0.f)FrameMilliseconds.Add(double(DeltaSeconds)*1000.);
    if(!bShot&&Now-PreparedAt>1.2)
    {
        const FString Name=FString::Printf(TEXT("%02d-%s.png"),Scene+1,*CausewaySceneName(Scene));
        RecordSceneMetrics(G,Name);
        Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;
    }
    if(bShot&&Now-PreparedAt>1.8){++Scene;bPrepared=false;}
}
