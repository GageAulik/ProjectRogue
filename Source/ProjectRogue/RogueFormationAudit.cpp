#include "RogueFormationAudit.h"
#include "RogueEnemy.h"
#include "RogueEnemyFormations.h"
#include "RogueEncounterDirector.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueSpriteComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueWarningSigil.h"
#include "RogueProjectile.h"
#include "RoguePickup.h"
#include "RogueObolLedger.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/App.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace RogueFormationAudit
{
    FString Json(FString S)
    {S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+S+TEXT("\"");}
    FString Point(FVector P){return FString::Printf(TEXT("[%.3f,%.3f,%.3f]"),P.X,P.Y,P.Z);}
}
bool URogueFormationAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueFormationAudit"));}
bool URogueFormationAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueFormationAudit::Check(bool Passed,const FString& Description)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Passed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE FORMATION AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueFormationAudit::Advance(){++Stage;StageStarted=FPlatformTime::Seconds();bPrepared=false;}
bool URogueFormationAudit::Shot(const FString& Name)
{
    if(bShotPending){bShotPending=false;return true;}
    if(const auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>())if(G->Hero)
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(G->Hero->GetActorLocation(),true);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))
        Check(HUD->GetTextOverflowCount()==0,TEXT("No HUD overflow: ")+Name);
    Check(!IFileManager::Get().FileExists(*(Folder/Name)),TEXT("Fresh screenshot path: ")+Name);
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
    bShotPending=true;StageStarted=FPlatformTime::Seconds();return false;
}
void URogueFormationAudit::ClearScene(ARogueGameMode* G)
{
    for(ARogueEnemy* E:G->Enemies)if(IsValid(E))E->Destroy();G->Enemies.Reset();Wave.Reset();InitialPositions.Reset();
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    if(auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>())Text->Clear();
    G->Hero->SetActorLocation(Center);G->Hero->ResetForRun();G->Hero->Stats.MaxHealth=G->Hero->Health=10000.f;
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Center,true);
    G->Hero->Camera->SetOrthoWidth(1500.f);G->RunTime+=5.f;
}
void URogueFormationAudit::CaptureWave(ARogueGameMode* G)
{
    Wave.Reset();InitialPositions.Reset();
    for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&!E->bDead)
    {E->SetActorTickEnabled(false);Wave.Add(E);InitialPositions.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());}
}
void URogueFormationAudit::Simulate(ARogueGameMode* G,float Seconds)
{
    // Drive the actual enemy Tick in bounded 50ms steps while the normal director is disabled.
    for(int32 I=0;I<FMath::CeilToInt(Seconds/.05f);++I)
    {
        // Arena Tick stays disabled to keep the audit deterministic, but motion still needs
        // the real streamed terrain at the player's current location, including new blockers.
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(G->Hero->GetActorLocation(),true);
        G->RunTime+=.05f;for(const auto& Weak:Wave)if(auto* E=Weak.Get())if(!E->bDead&&!E->IsActorBeingDestroyed())E->Tick(.05f);
        // Elite support may be created by a group's own attack; it must not start an unrelated automatic simulation.
        for(ARogueEnemy* E:G->Enemies)if(IsValid(E))E->SetActorTickEnabled(false);
    }
}
void URogueFormationAudit::Sample(const FString& Name)
{
    const auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Samples.IsEmpty())Samples+=TEXT(",");Samples+=TEXT("{\"scene\":")+RogueFormationAudit::Json(Name)+TEXT(",\"hero_position\":")+RogueFormationAudit::Point(G&&G->Hero?G->Hero->GetActorLocation():FVector::ZeroVector)+TEXT(",\"members\":[");
    bool First=true;for(const auto& Weak:Wave)if(const auto* E=Weak.Get())
    {
        const auto F=E->GetFormationSnapshot();if(!First)Samples+=TEXT(",");First=false;
        Samples+=FString::Printf(TEXT("{\"kind\":%d,\"group\":%d,\"slot\":%d,\"active\":%s,\"phase\":%d,\"age\":%.3f,\"radius\":%.3f,\"position\":%s,\"anchor\":%s,\"spawn_anchor\":%s,\"target\":%s,\"flight_direction\":%s,\"shield\":%.3f,\"health\":%.3f,\"body_frame\":%d,\"shield_frame\":%d,\"shield_visible\":%s}"),
            E->Kind,F.GroupId,F.Slot,F.bActive?TEXT("true"):TEXT("false"),int32(F.Phase),F.Age,F.Radius,*RogueFormationAudit::Point(E->GetActorLocation()),*RogueFormationAudit::Point(F.Anchor),*RogueFormationAudit::Point(F.SpawnAnchor),*RogueFormationAudit::Point(F.Target),*RogueFormationAudit::Point(F.FlightDirection),E->Shield,E->Health,E->Sprite->GetFrameIndex(),E->ShieldSprite->GetFrameIndex(),E->ShieldSprite->IsVisible()?TEXT("true"):TEXT("false"));
    }
    Samples+=TEXT("]}");
}
void URogueFormationAudit::SampleSprite(const FString& Name,URogueSpriteComponent* Sprite)
{
    if(!Sprite)return;
    auto* Material=Cast<UMaterialInstanceDynamic>(Sprite->GetMaterial(0));
    auto* Texture=Material?Material->K2_GetTextureParameterValue(TEXT("AtlasTexture")):nullptr;
    auto* Profile=Sprite->GetAnimationProfile();const FLinearColor Tint=Material?Material->K2_GetVectorParameterValue(TEXT("Tint")):FLinearColor::Transparent;
    const FString Data=FString::Printf(TEXT("{\"name\":%s,\"sprite\":%s,\"profile\":%s,\"profile_pointer\":%s,\"texture\":%s,\"material\":%s,\"visible\":%s,\"hidden_in_game\":%s,\"frame\":%d,\"relative_position\":%s,\"world_position\":%s,\"relative_scale\":%s,\"world_scale\":%s,\"bounds_origin\":%s,\"bounds_extent\":%s,\"uv\":[%.5f,%.5f,%.5f,%.5f],\"tint\":[%.3f,%.3f,%.3f,%.3f]}"),
        *RogueFormationAudit::Json(Name),*RogueFormationAudit::Json(Sprite->SpriteName.ToString()),*RogueFormationAudit::Json(GetPathNameSafe(Profile)),*RogueFormationAudit::Json(FString::Printf(TEXT("%p"),Profile)),
        *RogueFormationAudit::Json(GetPathNameSafe(Texture)),*RogueFormationAudit::Json(GetPathNameSafe(Material)),Sprite->IsVisible()?TEXT("true"):TEXT("false"),Sprite->bHiddenInGame?TEXT("true"):TEXT("false"),Sprite->GetFrameIndex(),
        *RogueFormationAudit::Point(Sprite->GetRelativeLocation()),*RogueFormationAudit::Point(Sprite->GetComponentLocation()),*RogueFormationAudit::Point(Sprite->GetRelativeScale3D()),*RogueFormationAudit::Point(Sprite->GetComponentScale()),
        *RogueFormationAudit::Point(Sprite->Bounds.Origin),*RogueFormationAudit::Point(Sprite->Bounds.BoxExtent),
        Material?Material->K2_GetScalarParameterValue(TEXT("UScale")):0.f,Material?Material->K2_GetScalarParameterValue(TEXT("VScale")):0.f,
        Material?Material->K2_GetScalarParameterValue(TEXT("UOffset")):0.f,Material?Material->K2_GetScalarParameterValue(TEXT("VOffset")):0.f,Tint.R,Tint.G,Tint.B,Tint.A);
    if(!SpriteSamples.IsEmpty())SpriteSamples+=TEXT(",");SpriteSamples+=Data;UE_LOG(LogTemp,Display,TEXT("ROGUE FORMATION SPRITE %s"),*Data);
}
void URogueFormationAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"fixture\":\"Transient profile; production arena terrain; real spawn and enemy Tick; director and player automation disabled; camera framing only is audit-specific\",\"snapshots\":[%s],\"checks\":["),*RogueFormationAudit::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,*Samples);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueFormationAudit::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueFormationAudit::Json(Shots[I]);}Report+=TEXT("],\"sprite_diagnostics\":[")+SpriteSamples+TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE FORMATION AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueFormationAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>90){Check(false,TEXT("Formation audit completed inside its time bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* S=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!G||!PC||!S||!G->Progression||!G->Hero)return;
    if(Stage==0)
    {
        if(Now-Started<4)return;
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueFormationLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/CombatWaves")/(TEXT("Formation")+FPaths::MakeValidFileName(Label)));
        IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!G->Progression->IsPersistentProfile()&&!S->bPersistent,TEXT("Audit cannot write player progress or preferences"));
        if(G->Progression->IsPersistentProfile()||S->bPersistent){Finish();return;}
        G->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->StartRun();
        G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        Center=G->Hero->GetActorLocation();G->Hero->Stats.MaxHealth=G->Hero->Health=10000.f;
        int32 Arenas=0;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){++Arenas;It->RefreshStreaming(Center,true);It->SetActorTickEnabled(false);}
        Check(Arenas>0,TEXT("Motion and screenshots retain real level terrain"));Advance();return;
    }
    if(Now-StageStarted<.4)return;
    if(Stage==1)
    {
        if(!bPrepared)
        {
            bPrepared=true;ClearScene(G);const int32 Expected=RogueEnemyFormations::RingMemberCount(1500.f,30.f,RogueEnemyFormations::ViewAspect(this));
            Check(G->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing)==Expected,TEXT("Production spawner places the complete sealed ring on level terrain"));CaptureWave(G);
            if(Wave.IsEmpty()){Finish();return;}InitialRadius=Wave[0]->GetFormationSnapshot().Radius;
            bool Anchored=true;for(const auto& Weak:Wave)if(auto* E=Weak.Get())Anchored&=E->GetFormationSnapshot().Anchor.Equals(Center)&&!E->CanRelocateForPursuit();
            Check(Anchored,TEXT("Ring slots initialize one shared center and resist pursuit recycling"));
            int32 ViewW=0,ViewH=0;PC->GetViewportSize(ViewW,ViewH);if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
            bool Outside=true;const float UIS=FMath::Clamp(FMath::Min(ViewW/1440.f,ViewH/900.f),.65f,2.5f);
            for(const auto& Weak:Wave)if(auto* E=Weak.Get())
            {
                Outside&=RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-Center,1500.f,RogueEnemyFormations::ViewAspect(this));
                for(auto* Sprite:{E->Sprite.Get(),E->ShieldSprite.Get()})
                {
                    FBox2D Bounds(ForceInit);for(float X:{-50.f,50.f})for(float Y:{-50.f,50.f})
                    {FVector2D P;PC->ProjectWorldLocationToScreen(Sprite->GetComponentTransform().TransformPosition(FVector(X,Y,0)),P,false);Bounds+=P;}
                    Outside&=Bounds.Max.X<0||Bounds.Min.X>ViewW||Bounds.Max.Y<0||Bounds.Min.Y>ViewH;
                }
                FVector Top=E->Sprite->GetComponentTransform().TransformPosition(FVector(0,-50,0));Top-=RogueWorldProjection::Right()*FVector::DotProduct(Top-E->GetActorLocation(),RogueWorldProjection::Right());
                FVector2D Bar;PC->ProjectWorldLocationToScreen(Top,Bar,false);const float BarHalf=20.f*UIS,Above=14.f*UIS;
                Outside&=Bar.X+BarHalf<0||Bar.X-BarHalf>ViewW||Bar.Y<0||Bar.Y-Above>ViewH;
            }
            Check(Outside,TEXT("Actual projected body, shield and healthbar rectangles are entirely offscreen at spawn"));
            G->Hero->Camera->SetOrthoWidth(1500.f);Sample(TEXT("RingOffscreenArrival"));
        }
        if(ArrivalShots==0)
        {
            if(!Shot(TEXT("01-Ring-Offscreen.png")))return;
            ArrivalShots=1;Simulate(G,18.f);Sample(TEXT("RingFirstApproach"));StageStarted=Now;return;
        }
        if(Shot(TEXT("01b-Ring-Approach.png")))Advance();return;
    }
    if(Stage==2)
    {
        if(!bPrepared)
        {
            bPrepared=true;Simulate(G,37.f);float ActualContraction=0;int32 Count=0;
            for(const auto& Weak:Wave)if(auto* E=Weak.Get()){ActualContraction+=FVector::Dist2D(InitialPositions[E->GetFormationSnapshot().Slot],Center)-FVector::Dist2D(E->GetActorLocation(),Center);++Count;}
            Check(Count>0&&ActualContraction/Count>250.f,TEXT("Actual ring members slowly approach from outside the view while routing terrain"));
            Check(Wave[0]->GetFormationSnapshot().Radius<InitialRadius-500.f,TEXT("Offscreen arrival contracts toward its dense safe holding circle"));
            int32 DensePairs=0,Pairs=0;bool WaterSafe=true;for(const auto& A:Wave)if(A.IsValid())
            {
                WaterSafe&=ARogueArena::IsWaterPathClear(A->GetActorLocation(),A->GetActorLocation(),A->CollisionRadius,this);
                for(const auto& B:Wave)if(B.IsValid()&&B->GetFormationSnapshot().Slot==(A->GetFormationSnapshot().Slot+1)%A->GetFormationSnapshot().MemberCount)
                {++Pairs;const float Gap=FVector::Dist2D(A->GetActorLocation(),B->GetActorLocation());DensePairs+=Gap>=59.9f&&Gap<=96.f;}
            }
            Check(Pairs>0&&DensePairs>=Pairs*.6f,TEXT("Most actual adjacent slots form the approaching circular wall despite terrain detours"));Check(WaterSafe,TEXT("Ground ring actors never stand in blocked water"));
            G->Hero->Camera->SetOrthoWidth(1500.f);Sample(TEXT("RingClosingNormalZoom"));
        }
        if(Shot(TEXT("02-Ring-Closing.png")))Advance();return;
    }
    if(Stage==3)
    {
        if(!bPrepared)
        {
            bPrepared=true;ARogueEnemy* Broken=nullptr;float BestScore=-MAX_flt;
            // Pick a visible side of the ring with a clear retreat; the audit keeps all real terrain.
            for(const auto& Weak:Wave)if(auto* E=Weak.Get())
            {
                const FVector Outward=(E->GetActorLocation()-Center).GetSafeNormal2D();const FVector Aside(-Outward.Y,Outward.X,0);
                const FVector Retreat=E->GetActorLocation()+(Outward*.8f+Aside*(E->GetFormationSnapshot().Slot%2?.6f:-.6f))*90.f;
                const FVector2D Screen=RogueWorldProjection::ScreenDirection(E->GetActorLocation()-Center);const float Score=Screen.X-2.f*FMath::Abs(Screen.Y);
                if(Score>BestScore&&ARogueArena::IsPositionClear(Retreat,E->CollisionRadius,this)&&ARogueArena::ResolveMovement(E->GetActorLocation(),Retreat,E->CollisionRadius,this).Equals(Retreat,.1f))
                {Broken=E;BestScore=Score;}
            }
            if(!Broken){Check(false,TEXT("Dense ring contains a clear visible slot for the broken-passage fixture"));Finish();return;}
            MissingSlot=Broken->GetFormationSnapshot().Slot;const float Health=Broken->Health;const FVector FormerSlot=Broken->GetActorLocation();
            Broken->TakeHit(Broken->Shield*3.f,false);Check(Broken->Shield==0.f&&Broken->Health==Health&&!Broken->HasActiveFormation(),TEXT("Breaking hit preserves health and releases exactly its ring slot"));
            Simulate(G,.8f);Check(FVector::Dist2D(Broken->GetActorLocation(),FormerSlot)>65.f&&Broken->GetShieldBreakStaggerRemaining()>0.f,TEXT("The broken skeleton visibly stumbles out of its slot during the safe stagger"));
            bool StayedFixed=true;
            for(int32 I=1;I<=100;++I)
            {
                G->Hero->SetActorLocation(Center+FVector(300,180,0)*(I/100.f));Simulate(G,.05f);
                for(const auto& Weak:Wave)if(auto* E=Weak.Get())if(E->HasActiveFormation())
                    StayedFixed&=E->GetFormationSnapshot().Anchor.Equals(Center,.01f)&&E->GetFormationSnapshot().SpawnAnchor.Equals(Center,.01f);
            }
            Check(StayedFixed,TEXT("Every ring center remains fixed while the player moves inside the enclosure"));
            Sample(TEXT("RingFixedCenterWithPersistentGap"));
            // Place the audit hero beyond the enclosure to verify that it cannot be recentered
            // after escape. Native tests additionally exercise camera movement and world rebasing.
            const FVector Outside=Center+FVector(800,0,0);
            G->Hero->SetActorLocation(ARogueArena::ResolveMovement(Outside,Outside,24.f,this));Simulate(G,2.f);
            Check(FVector::Dist2D(G->Hero->GetActorLocation(),Center)>700.f,TEXT("Escape fixture places the player beyond the ring on dry terrain"));
            int32 Active=0;bool Stable=true;for(const auto& Weak:Wave)if(auto* E=Weak.Get())if(E->HasActiveFormation())
            {++Active;const auto F=E->GetFormationSnapshot();Stable&=F.Slot!=MissingSlot&&F.Anchor.Equals(Center,.01f)&&F.SpawnAnchor.Equals(Center,.01f)&&!E->CanRelocateForPursuit();}
            Check(Active==Wave.Num()-1&&Stable,TEXT("Escaping leaves the ring centered on its original location with its broken opening intact"));G->Hero->Camera->SetOrthoWidth(1500.f);Sample(TEXT("RingFixedCenterAfterEscape"));
        }
        if(Shot(TEXT("03-Ring-Fixed-Center-After-Escape.png")))Advance();return;
    }
    if(Stage==4)
    {
        if(!bPrepared)
        {
            bPrepared=true;ClearScene(G);G->RunTime=FMath::Max(G->RunTime,RogueEncounterDirector::SkeletonArcherUnlockTime);
            Check(G->SpawnEncounterFormation(ERogueEncounterFormation::ShieldCompany)>=6,TEXT("Separate wall formation spawns through the production API after archers unlock"));CaptureWave(G);Simulate(G,10.f);
            int32 Front=0,Rear=0;for(const auto& Weak:Wave)if(auto* E=Weak.Get()){Front+=E->GetFormationSnapshot().Role==ERogueEnemyFormationRole::ShieldWall;Rear+=E->GetFormationSnapshot().Role==ERogueEnemyFormationRole::WallArcher;}
            Check(Front>=3&&Rear>=1,TEXT("Wall retains a shield front and distinct rear archer support"));G->Hero->Camera->SetOrthoWidth(3400.f);Sample(TEXT("ShieldWall"));
        }
        if(Shot(TEXT("04-Shield-Wall.png")))Advance();return;
    }
    if(Stage==5)
    {
        if(!bPrepared)
        {
            bPrepared=true;ClearScene(G);Check(G->SpawnEncounterFormation(ERogueEncounterFormation::HoundPursuit)>=3,TEXT("Hound pursuit uses the production group spawner"));CaptureWave(G);
            bool Engaged=false;for(int32 I=0;I<360&&!Engaged;++I){Simulate(G,.05f);for(const auto& Weak:Wave)if(auto* E=Weak.Get())Engaged|=E->Kind==9&&E->GetHoundPhase()==ERogueHoundPhase::Telegraph;}
            Check(Engaged,TEXT("At least one real hound reaches orbit, tightens, and gives its lunge warning"));G->Hero->Camera->SetOrthoWidth(1800.f);Sample(TEXT("HoundLungeWarning"));
        }
        if(Shot(TEXT("05-Hound-Lunge-Warning.png")))Advance();return;
    }
    if(Stage==6)
    {
        if(!bPrepared)
        {
            bPrepared=true;ClearScene(G);Check(G->SpawnEncounterFormation(ERogueEncounterFormation::BatWhirl)>=10,TEXT("Bat wave arrives as several streams on actual terrain"));CaptureWave(G);G->Hero->Camera->SetOrthoWidth(4200.f);Sample(TEXT("BatArrival"));
        }
        if(Shot(TEXT("06-Bat-Arrival.png")))Advance();return;
    }
    if(Stage==7)
    {
        if(!bPrepared)
        {
            bPrepared=true;const float Health=G->Hero->Health;int32 CurvedSamples=0,CounterclockwiseSamples=0;
            float InitialMean=0.f,FinalMean=0.f;int32 Count=0;
            for(const auto& Weak:Wave)if(auto* E=Weak.Get()){InitialMean+=FVector::Dist2D(E->GetActorLocation(),G->Hero->GetActorLocation());++Count;}
            for(int32 I=1;I<=60;++I)
            {
                TMap<int32,FVector> BeforePositions;for(const auto& Weak:Wave)if(auto* E=Weak.Get())BeforePositions.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());
                Simulate(G,.05f);
                for(const auto& Weak:Wave)if(auto* E=Weak.Get())
                {
                    const FVector Before=BeforePositions[E->GetFormationSnapshot().Slot];
                    const FVector2D From=RogueWorldProjection::ScreenDirection(Before-G->Hero->GetActorLocation());
                    const FVector2D To=RogueWorldProjection::ScreenDirection(E->GetActorLocation()-G->Hero->GetActorLocation());
                    if(FVector::DistSquared2D(Before,E->GetActorLocation())>.01f)
                    {++CurvedSamples;CounterclockwiseSamples+=FMath::FindDeltaAngleRadians(FMath::Atan2(From.Y,From.X),FMath::Atan2(To.Y,To.X))<-.0001f;}
                }
                if(I%10==0)Sample(FString::Printf(TEXT("BatStationaryApproach%02d"),I/10));
            }
            for(const auto& Weak:Wave)if(auto* E=Weak.Get())FinalMean+=FVector::Dist2D(E->GetActorLocation(),G->Hero->GetActorLocation());
            Check(Count>0&&FinalMean<InitialMean-150.f*Count,TEXT("Actual bats visibly converge during their opening curved approach"));
            Check(CurvedSamples>200&&CounterclockwiseSamples>=CurvedSamples*.8f,TEXT("Projected flight visibly curves counterclockwise while allowing local terrain detours"));
            Check(G->Hero->Health==Health,TEXT("The distant curved approach causes no remote damage"));
            G->Hero->Camera->SetOrthoWidth(1500.f);Sample(TEXT("BatCounterclockwiseApproachNormalZoom"));
        }
        if(Shot(TEXT("07-Bat-Curved-Approach.png")))Advance();return;
    }
    if(Stage==8)
    {
        if(!bPrepared)
        {
            bPrepared=true;float Travel=0.f;bool ContactOnly=true,IndependentHeadings=false,BoundedSteps=true,TracksCurrentGoal=true;
            for(int32 I=1;I<=160;++I)
            {
                TMap<int32,FVector> BeforePositions;for(const auto& Weak:Wave)if(auto* E=Weak.Get())BeforePositions.Add(E->GetFormationSnapshot().Slot,E->GetActorLocation());
                const float Heading=I*.05f*378.f/340.f;const FVector Before=G->Hero->GetActorLocation();
                const FVector Desired=Before+FVector(FMath::Cos(Heading),FMath::Sin(Heading),0)*378.f*.05f;
                const FVector Next=ARogueArena::ResolveMovement(Before,Desired,24.f,this);Travel+=FVector::Dist2D(Before,Next);G->Hero->SetActorLocation(Next);
                const float BeforeHealth=G->Hero->Health;Simulate(G,.05f);bool CouldContact=false;TSet<int32> Headings;
                for(const auto& Weak:Wave)if(auto* E=Weak.Get())
                {
                    const auto F=E->GetFormationSnapshot();const FVector From=BeforePositions[F.Slot],To=E->GetActorLocation(),Motion=To-From;
                    BoundedSteps&=Motion.Size2D()<=E->MoveSpeed*1.35f*.05f+2.f;
                    CouldContact|=FVector::Dist2D(FMath::ClosestPointOnSegment(Next,From,To),Next)<=E->CollisionRadius+24.1f;
                    if(F.Phase!=ERogueEnemyFormationPhase::Departure)TracksCurrentGoal&=F.Anchor.Equals(Next,.05f);
                    if(Motion.SizeSquared2D()>.01f)Headings.Add(FMath::FloorToInt(FMath::Atan2(Motion.Y,Motion.X)*6.f/PI));
                }
                if(I<20)IndependentHeadings|=Headings.Num()>=3;
                ContactOnly&=G->Hero->Health==BeforeHealth||CouldContact;
                // Record the actual trajectory every half second, including the player's path.
                if(I%10==0)Sample(FString::Printf(TEXT("BatMovingTargetPursuit%02d"),I/10));
            }
            Check(Travel>1800.f&&TracksCurrentGoal,TEXT("Flying pursuers retarget the moving player through ordinary-speed running and turns"));
            Check(BoundedSteps&&IndependentHeadings,TEXT("Each bat keeps its own bounded flight velocity instead of inheriting player displacement"));
            Check(ContactOnly,TEXT("Every hit during moving-target pursuit corresponds to a flight segment that actually reaches the player"));
            G->Hero->Camera->SetOrthoWidth(1500.f);Sample(TEXT("BatCurvedPursuitAfterRunning"));
        }
        if(Shot(TEXT("08-Bat-Moving-Target-Pursuit.png")))Advance();return;
    }
    if(Stage==9)
    {
        if(!bPrepared)
        {
            bPrepared=true;ClearScene(G);G->Hero->Camera->SetOrthoWidth(1500.f);const int32 BeforeCoins=G->RunObols;
            for(int32 I=0;I<4;++I)
            {
                FVector P=Center+RogueWorldProjection::ScreenMoveToWorld(FVector2D(-330.f+I*220.f,-120.f));P=ARogueArena::ResolveMovement(P,P,35.f,this);
                if(auto* E=G->SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&P))
                {
                    E->SetActorTickEnabled(false);const float Health=E->Health;if(I>0)E->TakeHit(E->Shield*(I==1?.45f:I==2?.8f:3.f),false);Check(E->Health==Health,TEXT("Each visible shield wear stage preserves body health"));
                    Check(E->ShieldSprite->IsVisible()==(I<3),TEXT("Runtime overlay visibility exactly matches shield durability"));
                    E->Sprite->PlayAnimation(ERogueAnimationState::Idle,true);E->Sprite->SetComponentTickEnabled(false);
                    SampleSprite(FString::Printf(TEXT("ShieldStage%d.Body"),I),E->Sprite);SampleSprite(FString::Printf(TEXT("ShieldStage%d.Overlay"),I),E->ShieldSprite);
                }
                G->SpawnObols(Center+RogueWorldProjection::ScreenMoveToWorld(FVector2D(-330.f+I*220.f,80.f)),4*(I+1));
            }
            if(G->Obols)G->Obols->RefreshPresentation();CaptureWave(G);
            Check(Wave.Num()==4,TEXT("Intact, cracked, heavily cracked and broken skeletons render together"));
            int32 Coins=0;for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)if(It->Kind==ERoguePickupKind::Obol)
            {
                It->SetActorTickEnabled(false);++Coins;SampleSprite(FString::Printf(TEXT("GroundCoin%d"),Coins),It->Sprite);
                const FVector Scale=It->Sprite->GetComponentScale();Check(FMath::Abs(Scale.X)>.01f&&Scale.Y>.01f&&Scale.Z>.01f&&It->Sprite->Bounds.BoxExtent.SizeSquared()>1.f,TEXT("Ground coin has nonzero visible plane dimensions"));
            }
            if(auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>())Text->Clear();
            Check(Coins>=3&&G->RunObols==BeforeCoins,TEXT("Visible ground coins award nothing until collection"));Sample(TEXT("ShieldStagesAndCoins"));
            // Let newly loaded coin textures and visibility updates reach the renderer before requesting the detail frame.
            StageStarted=Now;return;
        }
        if(Shot(TEXT("09-Shield-Stages-And-Coins.png")))Advance();return;
    }
    if(Stage==10)
    {
        if(!bPrepared)
        {
            bPrepared=true;ClearScene(G);FVector P=Center+FVector(0,-45,0);auto* E=G->SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&P);CaptureWave(G);
            if(!E){Check(false,TEXT("Melee detail fixture spawns on level terrain"));Finish();return;}
            const float Health=G->Hero->Health;for(int32 I=0;I<100&&E->TelegraphRemaining<=0.f;++I)Simulate(G,.05f);
            Simulate(G,.2f);Check(E->TelegraphRemaining>0.f&&G->Hero->Health==Health,TEXT("Real shield melee fills its local warning before any damage"));
            G->Hero->Camera->SetOrthoWidth(900.f);Sample(TEXT("ShieldMeleeWarning"));
        }
        if(Shot(TEXT("10-Shield-Melee-Warning.png")))Advance();return;
    }
    if(Stage==11)
    {
        ClearScene(G);FVector P=Center+FVector(0,-200,0);auto* E=G->SpawnEnemy(ARogueEnemy::WhirlBatKind,&P);
        if(E)
        {
            E->SetActorTickEnabled(false);const float Health=G->Hero->Health;E->Tick(0.f);
            Check(G->Hero->Health==Health,TEXT("A bat fixture at 200 units has no remote attack"));
            E->SetActorLocation(Center);E->Tick(0.f);Check(G->Hero->Health<Health,TEXT("The same bat causes damage only when actually placed in contact"));
            Check(E->GetFormationSnapshot().Phase==ERogueEnemyFormationPhase::Departure,TEXT("A bat peels away after real contact so later arrivals have room"));
            const float After=G->Hero->Health;E->Tick(.1f);Check(G->Hero->Health==After,TEXT("Actual contact still respects its cooldown"));
            const int32 Kills=G->Kills;E->TakeHit(10000.f,false);Check(E->bDead&&G->Kills==Kills+1,TEXT("Flying enemy can be killed and awards normal defeat credit"));
        }
        else Check(false,TEXT("Contact-only flight fixture spawns"));
        Finish();
    }
}
