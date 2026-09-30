#include "RogueShieldPincerVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueEnemyFormations.h"
#include "RogueShieldPincerSchedule.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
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
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace RoguePincerReview
{
const TCHAR* Names[]={TEXT("01-Fully-Offscreen-Arrival"),TEXT("02-Eight-Rank-Arrival-Overview"),
    TEXT("03-Normal-Zoom-Ten-Second-Approach"),TEXT("04-Normal-Zoom-Forty-Second-Contact"),TEXT("05-Four-Broken-Shields-Open-Lane")};
bool Outside(const UStaticMeshComponent* Mesh,FVector Hero,float Width,float Aspect)
{
    if(!Mesh||!Mesh->IsVisible())return true;
    FVector Lo,Hi;Mesh->GetLocalBounds(Lo,Hi);FBox2D Bounds(ForceInit);
    for(int32 Corner=0;Corner<8;++Corner)
        Bounds+=RogueWorldProjection::ScreenDirection(Mesh->GetComponentTransform().TransformPosition(
            FVector(Corner&1?Hi.X:Lo.X,Corner&2?Hi.Y:Lo.Y,Corner&4?Hi.Z:Lo.Z))-Hero);
    return Bounds.Min.X>Width*.5f||Bounds.Max.X<-Width*.5f||Bounds.Min.Y>Width*.5f/Aspect||Bounds.Max.Y<-Width*.5f/Aspect;
}
}
bool URogueShieldPincerVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueShieldPincerVisualAudit"));}
void URogueShieldPincerVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("PINCER VISUAL %s"),*Checks.Last());}
void URogueShieldPincerVisualAudit::Freeze()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);
}
void URogueShieldPincerVisualAudit::Advance(ARogueGameMode* G,float Seconds)
{
    for(int32 Step=0;Step<FMath::CeilToInt(Seconds*30.f);++Step)
    {
        const double TickBegan=FPlatformTime::Seconds();
        const float Dt=FMath::Min(1.f/30.f,Seconds-Step/30.f);G->RunTime+=Dt;Age+=Dt;
        G->Hero->Health=G->Hero->Stats.MaxHealth;
        const auto Copy=G->Enemies;
        for(ARogueEnemy* E:Copy)if(IsValid(E)&&!E->IsActorBeingDestroyed())
        {E->Tick(Dt);E->Sprite->TickComponent(Dt,LEVELTICK_All,nullptr);E->UpdateDunesArt(0.f);}
        for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
        TickMilliseconds.Add((FPlatformTime::Seconds()-TickBegan)*1000.0);
    }
}
void URogueShieldPincerVisualAudit::Prepare(ARogueGameMode* G)
{
    auto* H=G->Hero.Get();
    if(Scene==0)
    {
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
        Profile->RecordExpeditionVictory(TEXT("ShoresOfStyx"));G->Phase=ERoguePhase::Preparation;G->bInSanctuary=true;
        Check(G->SelectExpedition(TEXT("AshenDunes")),TEXT("Real unlocked expedition selection accepts the desert"));G->StartRun();
        Origin=H->GetActorLocation();H->Stats.MaxHealth=H->Health=100000.f;H->SetMoveInput(FVector2D::ZeroVector);
        GameplayWidth=RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth);
        H->Camera->SetOrthoWidth(GameplayWidth);H->Camera->SetRelativeRotation(RogueWorldProjection::CameraRotation());
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;It->RefreshStreaming(Origin,true);break;}
        // Hold ordinary spawning and hero attacks. Delivery itself uses the
        // production timed opportunity and its normal bounded retry policy.
        Freeze();G->RunTime=RogueShieldPincerSchedule::Due(0,G->RunDuration);
        const double DeliveryBegan=FPlatformTime::Seconds();int32 DeliveryTicks=0;
        while(!G->ShieldPincerDelivered[0]&&!G->ShieldPincerExpired[0]&&DeliveryTicks<1600&&FPlatformTime::Seconds()-DeliveryBegan<40.0)
        {G->TickShieldPincerSchedule();++DeliveryTicks;if(!G->ShieldPincerDelivered[0])G->RunTime+=1.f/30.f;}
        Diagnostics.Add(FString::Printf(TEXT("Delivery %d 30Hz scheduler ticks; total %.1fms wall time"),DeliveryTicks,(FPlatformTime::Seconds()-DeliveryBegan)*1000.0));
        Diagnostics.Add(G->GetShieldPincerDeliveryReport());
        Check(G->ShieldPincerDelivered[0],TEXT("The first timed pincer delivers within its production deadline"));
        for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&E->IsIntactShieldPincerMember())Members.Add(E);
        if(Members.IsEmpty()){Check(false,TEXT("Pincer has live actors to review"));Freeze();return;}
        const auto F=Members[0]->GetFormationSnapshot();const auto Path=F.PincerPath;
        Check(Path.IsValid()&&Path->RowsPerSide==4&&Members.Num()==8*Path->Columns,TEXT("Atomic arrival contains all eight complete ranks"));
        bool Outside=true,Ground=true,Opaque=true;const float Aspect=RogueEnemyFormations::ViewAspect(this);
        for(auto& W:Members)if(auto* E=W.Get())
        {
            Outside&=RoguePincerReview::Outside(E->Sprite,H->GetActorLocation(),GameplayWidth,Aspect)&&
                RoguePincerReview::Outside(E->ShieldSprite,H->GetActorLocation(),GameplayWidth,Aspect)&&
                RoguePincerReview::Outside(E->DunesArt,H->GetActorLocation(),GameplayWidth,Aspect);
            Ground&=ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,E);
            Opaque&=E->BlocksPlayerMovement()&&E->Sprite->SpriteTint.A>.99f;
        }
        Check(Outside,TEXT("Actual visible body and shield component bounds are fully offscreen at normal zoom"));
        Check(Ground&&Opaque,TEXT("All members arrive on clear ground with solid opaque shields"));
        bool NoWarning=true;for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())NoWarning=false;
        Check(NoWarning,TEXT("Pincer arrival creates no warning decals or indicators"));
        Check(G->PowerScrolls->GetRecordCount()==6&&G->PowerScrolls->GetDefeatedEncounterCount()==0,TEXT("Pincer arrival adds no power acquisition or champion reward"));
    }
    else if(Scene==1)
    {
        float Required=GameplayWidth;const float Aspect=RogueEnemyFormations::ViewAspect(this);
        for(auto& W:Members)if(auto* E=W.Get())
        {const auto P=RogueWorldProjection::ScreenDirection(E->GetActorLocation()-Origin);Required=FMath::Max(Required,FMath::Max(float(FMath::Abs(P.X)),float(FMath::Abs(P.Y))*Aspect)*2.35f);}
        H->Camera->SetOrthoWidth(Required);Diagnostics.Add(TEXT("Overview is diagnostic only; normal gameplay zoom is restored in later captures."));
    }
    else if(Scene==2&&!Members.IsEmpty())
    {
        H->Camera->SetOrthoWidth(GameplayWidth);Advance(G,10.f);
        Check(H->GetActorLocation().Equals(Origin,.1f),TEXT("The approach keeps the stationary player at the original camera anchor"));
    }
    else if(Scene==3&&!Members.IsEmpty())
    {
        H->Camera->SetOrthoWidth(GameplayWidth);TSet<int32> Seen;
        for(int32 Second=0;Second<30;++Second)
        {
            Advance(G,1.f);
            for(auto& W:Members)if(auto* E=W.Get();E&&E->IsIntactShieldPincerMember())
            {const auto F=E->GetFormationSnapshot();if(H->IsPointInCombatView(E->GetActorLocation(),0.f))Seen.Add(F.PincerPath->RowForSlot(F.Slot));}
        }
        Check(Seen.Num()==8,TEXT("All eight ranks enter the stationary player's normal view through real movement"));
        float Nearest[2]={BIG_NUMBER,BIG_NUMBER};
        for(auto& W:Members)if(auto* E=W.Get();E&&E->IsIntactShieldPincerMember())
        {const auto F=E->GetFormationSnapshot();const int32 Side=F.PincerPath->SideForSlot(F.Slot);if(Side>=0&&Side<2)Nearest[Side]=FMath::Min(Nearest[Side],float(FVector::Dist2D(E->GetActorLocation(),Origin)));}
        Check(Nearest[0]<160.f&&Nearest[1]<160.f,TEXT("Both opposing fronts reach threatening range of the stationary player by forty seconds"));
        Check(H->GetActorLocation().Equals(Origin,.1f),TEXT("Arrival review never moves the player to find the formation"));
        Diagnostics.Add(FString::Printf(TEXT("Approach age %.2fs; rows seen %d/8; camera width %.1f; nearest top %.1f / bottom %.1f world units"),Age,Seen.Num(),GameplayWidth,Nearest[0],Nearest[1]));
    }
    else if(Scene==4&&!Members.IsEmpty())
    {
        const auto Path=Members[0]->GetFormationSnapshot().PincerPath;const int32 Column=Path->Columns/2;
        TSet<int32> Broken;int32 Group=0;
        for(auto& W:Members)if(auto* E=W.Get();E&&E->IsIntactShieldPincerMember())
        {
            const auto F=E->GetFormationSnapshot();Group=F.GroupId;
            if(Path->SideForSlot(F.Slot)==0&&F.Slot%Path->Columns==Column)
            {E->TakeHit(E->Shield+1.f,false);Broken.Add(F.Slot);Check(!E->BlocksPlayerMovement()&&!E->bDead,TEXT("Actual damage breaks a selected shield while its owner survives"));}
        }
        Check(Broken.Num()==4,TEXT("The escape lane breaks one original slot in each of four ranks"));
        Advance(G,.7f);bool Stable=true;
        for(auto& W:Members)if(auto* E=W.Get();E&&E->IsIntactShieldPincerMember())
        {const auto F=E->GetFormationSnapshot();Stable&=F.GroupId==Group&&!Broken.Contains(F.Slot)&&F.Anchor.Equals(Origin+Path->AnchorOffset,.1f);}
        Check(Stable,TEXT("Survivors retain their original slots and fixed anchor instead of filling broken slots"));
    }
    G->AnnouncementRemaining=0;G->bRunOverviewOpen=false;Freeze();
}
void URogueShieldPincerVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Rendered capture saved: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetNumberField(TEXT("camera_width"),GameplayWidth);R->SetNumberField(TEXT("aspect"),RogueEnemyFormations::ViewAspect(this));
    if(!TickMilliseconds.IsEmpty())
    {
        TickMilliseconds.Sort();double Total=0;for(double Ms:TickMilliseconds)Total+=Ms;
        auto Timing=MakeShared<FJsonObject>();Timing->SetNumberField(TEXT("samples"),TickMilliseconds.Num());
        Timing->SetNumberField(TEXT("total_ms"),Total);Timing->SetNumberField(TEXT("mean_ms"),Total/TickMilliseconds.Num());
        Timing->SetNumberField(TEXT("p95_ms"),TickMilliseconds[FMath::Clamp(FMath::CeilToInt(TickMilliseconds.Num()*.95)-1,0,TickMilliseconds.Num()-1)]);
        Timing->SetNumberField(TEXT("maximum_ms"),TickMilliseconds.Last());
        Timing->SetStringField(TEXT("scope"),TEXT("Wall time of scripted 30Hz enemy, sprite and warning updates only; excludes renderer, hero, director and normal engine scheduling. Not a gameplay frame-rate benchmark."));
        R->SetObjectField(TEXT("scripted_update_timing"),Timing);
    }
    R->SetStringField(TEXT("fixture"),TEXT("Actual desert terrain and production timed pincer, stationary player, held ordinary spawning and hero attacks. Production actor movement/attack clocks advance at 30Hz. Overview changes only the diagnostic camera; arrival, approach and broken-lane captures use normal zoom. Scripted shield damage opens four original slots. This is presentation evidence, not a full-run balance or performance simulation."));
    TArray<TSharedPtr<FJsonValue>> Values;for(const auto& V:Checks)Values.Add(MakeShared<FJsonValueString>(V));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(const auto& V:Shots)Values.Add(MakeShared<FJsonValueString>(V));R->SetArrayField(TEXT("screenshots"),Values);
    Values.Reset();for(const auto& V:Diagnostics)Values.Add(MakeShared<FJsonValueString>(V));R->SetArrayField(TEXT("diagnostics"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueShieldPincerVisualAudit::Tick(float)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;FString Label;FParse::Value(FCommandLine::Get(),TEXT("RogueShieldPincerLabel="),Label);
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/ShieldPincer")/FPaths::MakeValidFileName(Label));
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>180){Check(false,TEXT("Bounded visual review completes"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!G||!G->Hero||!G->Progression||!G->PowerScrolls||Now-Started<4)return;
    if(Scene>=UE_ARRAY_COUNT(RoguePincerReview::Names)){Finish();return;}
    if(!bPrepared)
    {
        if(Scene==0)Check(!G->Progression->IsPersistentProfile(),TEXT("Review starts with a disposable profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        Prepare(G);
        if(Scene==0&&Members.IsEmpty())
        {
            Diagnostics.Add(TEXT("Review stopped before capture because no complete formation was delivered. Approach, contact and breach scenes were not executed."));
            Finish();return;
        }
        bPrepared=true;bShot=false;PreparedAt=FPlatformTime::Seconds();return;
    }
    if(!bShot&&Now-PreparedAt>.7)
    {const FString Name=FString(RoguePincerReview::Names[Scene])+TEXT(".png");Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;}
    if(bShot&&Now-PreparedAt>1.1){++Scene;bPrepared=false;}
}
