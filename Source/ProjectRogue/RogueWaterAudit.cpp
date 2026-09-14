#include "RogueWaterAudit.h"
#include "RogueWaterTerrain.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RogueExpedition.h"
#include "RogueWorldInteraction.h"
#include "RogueWorldProjection.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace RogueWaterReview
{
    FString Json(FString S)
    {S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+S+TEXT("\"");}
    FString Point(FVector P){return FString::Printf(TEXT("[%.3f,%.3f,%.3f]"),P.X,P.Y,P.Z);}
}
bool URogueWaterAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueWaterAudit"));}
bool URogueWaterAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueWaterAudit::Check(bool bPassed,const FString& Description)
{Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!bPassed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE WATER AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueWaterAudit::Advance(){++Stage;StageStarted=FPlatformTime::Seconds();}
bool URogueWaterAudit::Shot(const FString& Name)
{
    if(bShotPending){bShotPending=false;return true;}
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(auto* H=Cast<ARogueHUD>(PC->GetHUD()))
        Check(H->GetTextOverflowCount()==0,TEXT("No HUD overflow: ")+Name);
    Check(!IFileManager::Get().FileExists(*(Folder/Name)),TEXT("Fresh capture path: ")+Name);
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
    bShotPending=true;StageStarted=FPlatformTime::Seconds();return false;
}
bool URogueWaterAudit::FindRiver(ARogueGameMode* Game,ARogueArena* Arena)
{
    Seed=Arena->DecorationSeed;
    LogicalOffset=FVector(double(Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,double(Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0);
    int32 BuiltCandidates=0;
    const auto ClearPath=[&](FVector A,FVector B)
    {
        if(!ARogueArena::IsWaterPathClear(A,B,24.f,this))return false;
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,B)/16.f));
        for(int32 I=0;I<=Steps;++I)if(!ARogueArena::IsPositionClear(FMath::Lerp(A,B,double(I)/Steps),24.f,this))return false;
        return true;
    };
    for(int32 Index=0;Index<15;++Index)
    {
        const int32 Column=Index==0?0:(Index+1)/2*(Index%2?1:-1);
        if(!RogueWaterTerrain::HasRiver(Column,Seed))continue;
        for(int32 Row=0;Row<10;++Row)
        {
            ERogueWorldSite Kind;FVector Relative;
            if(URogueExpedition::DescribeSite(FIntPoint(Column,Row),Kind,Relative)||URogueExpedition::DescribeSite(FIntPoint(Column,Row+1),Kind,Relative))continue;
            const double X=double(Column)*ARogueArena::ChunkSize+RogueWaterTerrain::RiverOffset(Column,Seed);
            const double Y=double(Row)*ARogueArena::ChunkSize;
            BridgeCenter=FVector(X,Y,0)-LogicalOffset;
            Arena->RefreshStreaming(BridgeCenter,true);
            if(++BuiltCandidates>8)return false;
            for(double Along:{360.,420.,550.})
            {
                RiverCenter=BridgeCenter+FVector(0,Along,0);
                StartPosition=RiverCenter-FVector(310,0,0);
                const FVector Shore=RiverCenter-FVector(RogueWaterTerrain::HalfWidth+24.1,0,0);
                const FVector Entry=BridgeCenter-FVector(RogueWaterTerrain::HalfWidth+42.,0,0);
                FarBank=BridgeCenter+FVector(270,0,0);
                if(!RogueWaterTerrain::IsBlocked(RiverCenter+LogicalOffset,24,Seed)||!ClearPath(StartPosition,Shore)||!ClearPath(Shore,Entry)||!ClearPath(Entry,FarBank))continue;
                Game->Hero->SetActorLocation(StartPosition);Arena->RefreshStreaming(StartPosition,true);
                bool BridgeArt=false;
                TArray<UStaticMeshComponent*> Components;Arena->GetComponents(Components);
                for(const auto* C:Components)if(C&&C->ComponentHasTag(TEXT("RiverBridge"))&&FVector::DistSquared2D(C->GetComponentLocation(),BridgeCenter)<FMath::Square(10.f)){BridgeArt=true;break;}
                Check(BridgeArt,TEXT("Chosen dry crossing has the production bright stone bridge mesh"));
                return BridgeArt;
            }
        }
    }
    return false;
}
bool URogueWaterAudit::WalkTo(ARogueGameMode* Game,FVector Goal,float MaximumSeconds)
{
    constexpr float Dt=.025f;
    int32 Still=0;
    for(int32 I=0;I<FMath::CeilToInt(MaximumSeconds/Dt);++I)
    {
        const FVector Before=Game->Hero->GetActorLocation(),Delta=Goal-Before;
        if(Delta.Size2D()<3.f){Game->Hero->SetMoveInput(FVector2D::ZeroVector);return true;}
        const FVector Direction=Delta.GetSafeNormal2D();
        const float Input=FMath::Min(1.f,float(Delta.Size2D())/FMath::Max(.01f,Game->Hero->GetEffectiveMoveSpeed()*Dt));
        Game->Hero->SetMoveInput(FVector2D(Direction.X,Direction.Y)*Input);Game->Hero->Tick(Dt);
        const FVector After=Game->Hero->GetActorLocation();++MovementSamples;
        if(RogueWaterTerrain::IsBlocked(After+LogicalOffset,24.f,Seed)||!ARogueArena::IsWaterPathClear(Before,After,24.f,this))++BlockedSamples;
        Still=After.Equals(Before,.01f)?Still+1:0;if(Still>=5)break;
    }
    Game->Hero->SetMoveInput(FVector2D::ZeroVector);return FVector::Dist2D(Game->Hero->GetActorLocation(),Goal)<3.f;
}
void URogueWaterAudit::Sample(ARogueGameMode* Game,const FString& Name)
{
    if(!Snapshots.IsEmpty())Snapshots+=TEXT(",");
    const auto Rotation=Game->Hero->Camera->GetComponentRotation();
    Snapshots+=FString::Printf(TEXT("{\"scene\":%s,\"hero\":%s,\"river\":%s,\"bridge\":%s,\"water_blocked\":%s,\"camera_width\":%.2f,\"camera_pitch\":%.2f,\"camera_yaw\":%.2f}"),
        *RogueWaterReview::Json(Name),*RogueWaterReview::Point(Game->Hero->GetActorLocation()),*RogueWaterReview::Point(RiverCenter),*RogueWaterReview::Point(BridgeCenter),
        RogueWaterTerrain::IsBlocked(Game->Hero->GetActorLocation()+LogicalOffset,24.f,Seed)?TEXT("true"):TEXT("false"),Game->Hero->Camera->OrthoWidth,Rotation.Pitch,Rotation.Yaw);
}
void URogueWaterAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"seed\":%d,\"passed\":%d,\"failures\":%d,\"movement_samples\":%d,\"blocked_water_samples\":%d,\"snapshots\":[%s],\"checks\":["),
        *RogueWaterReview::Json(FDateTime::UtcNow().ToIso8601()),Seed,Checks.Num()-Failures,Failures,MovementSamples,BlockedSamples,*Snapshots);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueWaterReview::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueWaterReview::Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE WATER AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueWaterAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>90){Check(false,TEXT("Water review completes inside its bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* S=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!G||!PC||!S||!G->Hero||!G->Progression)return;
    if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(DeltaTime);
    if(Stage==0)
    {
        if(Now-Started<4)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/WaterAudit"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueWaterLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!G->Progression->IsPersistentProfile()&&!S->bPersistent,TEXT("Opt-in unattended review cannot write player progress or preferences"));
        if(G->Progression->IsPersistentProfile()||S->bPersistent){Finish();return;}
        G->Progression->SelectCharacter(TEXT("StyxWolf"));S->SetCameraWidth(1030.f);S->SetCameraShakeScale(0.f);S->SetInterfaceScale(1.f);
        G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);G->Hero->Camera->SetOrthoWidth(1500.f);
        ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        if(!Arena){Check(false,TEXT("Production terrain exists"));Finish();return;}
        Arena->SetActorTickEnabled(false);
        for(ARogueEnemy* E:G->Enemies)if(IsValid(E))E->SetActorTickEnabled(false);
        const bool Found=FindRiver(G,Arena);Check(Found,TEXT("Site-free real river has clear walking bank and bridge approaches"));
        if(!Found){Finish();return;}
        const auto Rotation=G->Hero->Camera->GetComponentRotation();
        Check(FMath::IsNearlyEqual(Rotation.Pitch,-50.,.01)&&FMath::IsNearlyEqual(Rotation.Yaw,-45.,.01)&&FMath::IsNearlyEqual(G->Hero->Camera->OrthoWidth,1500.f),TEXT("Camera preserves the approved 50-degree view at normal width"));
        Sample(G,TEXT("Before shore"));Advance();return;
    }
    if(Now-StageStarted<.75)return;
    if(Stage==1)
    {
        if(!Shot(TEXT("01-River-And-Bank-Before.png")))return;
        const bool ReachedWetGoal=WalkTo(G,RiverCenter,2.f);
        const FVector Shore=G->Hero->GetActorLocation();
        Check(!ReachedWetGoal&&Shore.X<=RiverCenter.X-RogueWaterTerrain::HalfWidth-24.+.1&&Shore.X>StartPosition.X+70.,TEXT("Real walking advances to the shoreline and stops before water"));
        G->Hero->SetMoveInput(FVector2D(1,0));const int32 Charges=G->Hero->GetDodgeCharges();G->Hero->TryDodge();
        for(int32 I=0;I<16;++I)
        {
            const FVector Before=G->Hero->GetActorLocation();G->Hero->Tick(.025f);++MovementSamples;
            if(RogueWaterTerrain::IsBlocked(G->Hero->GetActorLocation()+LogicalOffset,24.f,Seed)||!ARogueArena::IsWaterPathClear(Before,G->Hero->GetActorLocation(),24.f,this))++BlockedSamples;
        }
        G->Hero->SetMoveInput(FVector2D::ZeroVector);
        Check(G->Hero->GetDodgeCharges()==Charges-1&&G->Hero->GetActorLocation().Equals(Shore,.2f),TEXT("Actual dodge spends a charge but cannot move through the bank"));
        Sample(G,TEXT("Walking and dodge stopped"));Advance();return;
    }
    if(Stage==2)
    {
        if(!Shot(TEXT("02-Shore-Stops-Walk-And-Dodge.png")))return;
        const FVector Goal=RiverCenter+FVector(270,0,0);
        const FVector Entry=ARogueArena::FindGroundSteeringTarget(G->Hero->GetActorLocation(),Goal,24.f,this);
        Check(FMath::Abs(Entry.Y-BridgeCenter.Y)<1.f&&Entry.X<BridgeCenter.X&&ARogueArena::IsWaterPathClear(G->Hero->GetActorLocation(),Entry,24.f,this),TEXT("Production water steering supplies a reachable bridge approach"));
        Check(WalkTo(G,Entry,6.f),TEXT("Hero walks along the bank to the bridge approach"));
        Check(ARogueArena::IsWaterPathClear(Entry,BridgeCenter,24.f,this)&&WalkTo(G,BridgeCenter,3.f),TEXT("Hero walks onto the real bright stone crossing"));
        Sample(G,TEXT("On bridge"));Advance();return;
    }
    if(Stage==3)
    {
        if(!Shot(TEXT("03-Hero-On-Stone-Bridge.png")))return;
        Check(ARogueArena::IsWaterPathClear(BridgeCenter,FarBank,24.f,this)&&WalkTo(G,FarBank,3.f),TEXT("Hero crosses the bridge and reaches the opposite bank"));
        Sample(G,TEXT("Opposite bank"));Advance();return;
    }
    if(Stage==4)
    {
        if(!Shot(TEXT("04-Opposite-Bank-After-Crossing.png")))return;
        Check(MovementSamples>30&&BlockedSamples==0,TEXT("Every actual walking and dodge sample remains on navigable ground"));
        Finish();
    }
}
