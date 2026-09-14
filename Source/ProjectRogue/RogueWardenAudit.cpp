#include "RogueWardenAudit.h"
#include "RogueWardenPatterns.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueWarningSigil.h"
#include "RogueArena.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "RogueSummonNavigation.h"
#include "RogueAnimationProfile.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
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

namespace RogueWardenReview
{
    FString Json(FString S){S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));return TEXT("\"")+S+TEXT("\"");}
}
bool URogueWardenAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueWardenAudit"));}
bool URogueWardenAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueWardenAudit::Check(bool bPassed,const FString& Name)
{Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!bPassed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE WARDEN AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Name);}
void URogueWardenAudit::Advance(){++Stage;StageStarted=FPlatformTime::Seconds();bPrepared=false;}
bool URogueWardenAudit::Shot(const FString& Name)
{
    if(bShotPending){bShotPending=false;return true;}
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
        if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))Check(HUD->GetTextOverflowCount()==0,TEXT("Readable boss HUD: ")+Name);
    }
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
    bShotPending=true;StageStarted=FPlatformTime::Seconds();return false;
}
void URogueWardenAudit::BeginPattern(ARogueGameMode* Game,int32 Phase,int32 Attack)
{
    Boss->CancelSpecialAttack();
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)It->Destroy();
    Game->Hero->SetActorLocation(HeroPosition);Game->Hero->Stats.MaxHealth=Game->Hero->Health=10000.f;
    Boss->SetActorLocation(BossPosition);Boss->WardenPhase=Phase;Boss->Health=Boss->MaxHealth*(Phase==1?1.f:Phase==2?.6f:.3f);
    Boss->WardenRecoveryRemaining=Boss->AttackCountdown=0.f;
    Boss->BeginWardenWarning(Attack,HeroPosition-BossPosition);
    Check(Boss->WardenAttack==Attack,TEXT("Production cast chosen for scene ")+FString::FromInt(Stage));
    if(Attack!=RogueWardenPatterns::AimedBurst)
        Check(RogueSummonNavigation::ClearSegment(HeroPosition,Boss->WardenPassagePoint,24.f,this),TEXT("Captured escape point is reachable on real ground"));
}
void URogueWardenAudit::Simulate(ARogueGameMode* Game,float Seconds)
{
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(Seconds/.025f));const float Dt=Seconds/Steps;
    for(int32 Step=0;Step<Steps;++Step)
    {
        Game->RunTime+=Dt;Boss->Tick(Dt);
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())
        {It->SetActorTickEnabled(false);It->Tick(Dt);}
        for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())
        {It->SetActorTickEnabled(false);It->Tick(0.f);}
    }
}
void URogueWardenAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered capture exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"passed\":%d,\"failures\":%d,\"fixture\":\"Transient unattended profile; real Warden Tick and swept projectiles; production ground; normal 1500 camera\",\"checks\":["),Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueWardenReview::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueWardenReview::Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE WARDEN AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueWardenAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>90){Check(false,TEXT("Boss review finishes within ninety seconds"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!PC||!Settings||!Game->Hero||!Game->Progression)return;
    if(Stage==0)
    {
        if(Now-Started<4)return;
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueWardenLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Warden")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Opt-in audit cannot write player progress or preferences"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->StartRun();
        Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        Settings->SetCameraShakeScale(0.f);Settings->SetInterfaceScale(1.f);Game->Hero->Camera->SetOrthoWidth(1500.f);
        for(ARogueEnemy* E:Game->Enemies)if(IsValid(E))E->Destroy();Game->Enemies.Reset();
        HeroPosition=Game->Hero->GetActorLocation();
        const FRogueEnemySpec& Spec=Game->EnemyArchetypes[5];
        const auto* Profile=URogueAnimationProfile::Resolve(Spec.AnimationProfileId.IsNone()?Spec.SpriteName:Spec.AnimationProfileId);
        const float SpriteSize=Spec.SpriteWidth*1.18f;
        const auto FitsBossArt=[&](FVector Candidate)
        {
            if(!Profile)return false;
            for(ERogueAnimationState State:{ERogueAnimationState::Idle,ERogueAnimationState::Move,ERogueAnimationState::Attack,ERogueAnimationState::Hit})
            {
                const auto* Clip=Profile->FindClip(State);if(!Clip)continue;
                for(int32 Frame=Clip->FirstFrame;Frame<Clip->FirstFrame+Clip->FrameCount;++Frame)
                {
                    const auto Layout=Profile->GetFrameLayout(Frame);
                    for(double X:{Layout.UVMin.X,Layout.UVMax.X})for(double Y:{Layout.UVMin.Y,Layout.UVMax.Y})for(float Facing:{-1.f,1.f})
                    {
                        const FVector Corner=Candidate+RogueWorldProjection::Right()*((X-Layout.Anchor.X)*SpriteSize*Profile->Columns*Facing)+
                            RogueWorldProjection::Down()*((Y-Layout.Anchor.Y)*SpriteSize*Profile->Rows);
                        if(!Game->Hero->IsPointInCombatView(Corner,55.f))return false;
                    }
                }
            }
            return true;
        };
        bool bFound=false;
        for(int32 Attempt=0;Attempt<12&&!bFound;++Attempt)
        {
            // Audit framing only: start below the hero and reserve room for every
            // measured attack/idle/hit frame above the boss's gameplay feet.
            const FVector Offset=RogueWorldProjection::Down().GetSafeNormal2D().RotateAngleAxis(Attempt*30.f,FVector::UpVector)*350.f;
            const FVector Candidate=HeroPosition+Offset;
            if(ARogueArena::IsPositionClear(Candidate,Spec.Radius,this)&&FitsBossArt(Candidate))
            {BossPosition=Candidate;bFound=true;}
        }
        Check(bFound,TEXT("Boss stands on dry ground with every combat frame inside the normal viewport"));if(!bFound){Finish();return;}
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It){It->RefreshStreaming(HeroPosition,true);It->SetActorTickEnabled(false);}
        Boss=Game->SpawnEnemy(5,&BossPosition);Game->Boss=Boss.Get();
        Check(Boss.IsValid(),TEXT("Live production Warden spawns"));if(!Boss.IsValid()){Finish();return;}
        Boss->SetActorTickEnabled(false);Game->RunTime=Game->RunDuration;
        Advance();return;
    }
    if(Now-StageStarted<.4)return;
    if(!Boss.IsValid()){Check(false,TEXT("Warden survives all pattern captures"));Finish();return;}
    if(!bPrepared)
    {
        bPrepared=true;
        if(Stage==1){BeginPattern(Game,1,RogueWardenPatterns::Tithe);Simulate(Game,.7f);}
        if(Stage==2){Simulate(Game,.9f);Check(Boss->WardenProjectiles.Num()>10,TEXT("First expanding ring is live while the second is warned"));}
        if(Stage==3){Simulate(Game,1.f);Check(Boss->WardenRecoveryRemaining>0.f,TEXT("Two-ring pressure ends in a vulnerable recovery window"));}
        if(Stage==4){BeginPattern(Game,2,RogueWardenPatterns::Spiral);Simulate(Game,.8f);}
        if(Stage==5){Simulate(Game,2.f);Check(Boss->WardenVolleyIndex>=3,TEXT("Counterclockwise fan advances through successive warned releases"));}
        if(Stage==6){BeginPattern(Game,2,RogueWardenPatterns::AimedBurst);Simulate(Game,.65f);}
        if(Stage==7){Simulate(Game,1.3f);Check(Boss->WardenVolleyIndex>=2,TEXT("Committed aimed bursts have staggered release timing"));}
        if(Stage==8){BeginPattern(Game,3,RogueWardenPatterns::Spiral);Simulate(Game,1.8f);Check(Boss->WardenProjectiles.Num()>12,TEXT("Final phase overlaps a sparse ring with its sweep"));}
        if(Stage==9){Simulate(Game,2.1f);Check(Boss->WardenVolleyIndex>=5,TEXT("Final combo continues through the second expanding ring"));}
        StageStarted=Now;return;
    }
    static const TCHAR* Names[]={TEXT(""),TEXT("01-Ring-Filled-Warning.png"),TEXT("02-Expanding-Ring-And-Next-Warning.png"),TEXT("03-Two-Rings-Recovery.png"),
        TEXT("04-Sweeping-Fan-Warning.png"),TEXT("05-Counterclockwise-Fan-Sequence.png"),TEXT("06-Committed-Aimed-Warning.png"),TEXT("07-Aimed-Burst-Sequence.png"),
        TEXT("08-Final-Phase-Ring-And-Fan.png"),TEXT("09-Final-Phase-Second-Ring.png")};
    if(Stage>=1&&Stage<=9){if(!Shot(Names[Stage]))return;if(Stage==9){Finish();return;}Advance();}
}
