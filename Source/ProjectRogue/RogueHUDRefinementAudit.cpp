#include "RogueHUDRefinementAudit.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueWorldInteraction.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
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

namespace RogueHUDRefine
{
    FString Json(FString S)
    {S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+S+TEXT("\"");}
}
bool URogueHUDRefinementAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueHUDRefinementAudit"));}
bool URogueHUDRefinementAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueHUDRefinementAudit::Check(bool bPassed,const FString& Description)
{Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!bPassed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE HUD REFINEMENT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueHUDRefinementAudit::Advance(){++Stage;StageStarted=FPlatformTime::Seconds();}
FVector2D URogueHUDRefinementAudit::Pixel(FVector2D Logical) const
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;if(PC)PC->GetViewportSize(W,H);
    const float S=FMath::Min(W/1440.f,H/900.f);return FVector2D((W-1440*S)*.5f,(H-900*S)*.5f)+Logical*S;
}
bool URogueHUDRefinementAudit::Click(ARogueHUD* HUD,FName Name,FVector2D Logical)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);const FVector2D P=Pixel(Logical);
    PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
    const auto* Hit=HUD->GetHitBoxAtCoordinates(P,true);const bool Correct=Hit&&Hit->GetName()==Name;
    const bool Sent=Correct&&HUD->UpdateAndDispatchHitBoxClickEvents(P,IE_Pressed);
    HUD->UpdateAndDispatchHitBoxClickEvents(P,IE_Released);Check(Correct&&Sent,TEXT("Actual rendered control: ")+Name.ToString());return Correct&&Sent;
}
bool URogueHUDRefinementAudit::Shot(ARogueHUD* HUD,const FString& Name)
{
    if(bShotPending){bShotPending=false;return true;}
    Check(HUD->GetTextOverflowCount()==0,TEXT("Zero text overflow: ")+Name);
    Check(!IFileManager::Get().FileExists(*(Folder/Name)),TEXT("Fresh screenshot path: ")+Name);
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
    bShotPending=true;StageStarted=FPlatformTime::Seconds();return false;
}
bool URogueHUDRefinementAudit::OpenSite(ARogueGameMode* Game,ERogueWorldSite Desired)
{
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
    if(!Arena||!Game->Expedition)return false;
    for(int32 Radius=0;Radius<=16;++Radius)for(int32 Y=-Radius;Y<=Radius;++Y)for(int32 X=-Radius;X<=Radius;++X)
    {
        if(FMath::Max(FMath::Abs(X),FMath::Abs(Y))!=Radius)continue;
        ERogueWorldSite Kind;FVector Relative;
        if(!URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Relative)||Kind!=Desired)continue;
        const FVector Position(double(X-Arena->LogicalOrigin.X)*ARogueArena::ChunkSize+Relative.X,double(Y-Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize+Relative.Y,0);
        Game->Hero->SetActorLocation(Position);Arena->RefreshStreaming(Position,true);Game->Expedition->RefreshPresentation();Game->RefreshInteractionFocus();
        Game->InteractWorld();return Game->Phase==ERoguePhase::Interacting;
    }
    return false;
}
void URogueHUDRefinementAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"reading_scale\":%.2f,\"passed\":%d,\"failures\":%d,\"checks\":["),*RogueHUDRefine::Json(FDateTime::UtcNow().ToIso8601()),ReadingScale,Checks.Num()-Failures,Failures);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueHUDRefine::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueHUDRefine::Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE HUD REFINEMENT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueHUDRefinementAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>65){Check(false,TEXT("HUD refinement audit finishes inside its bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* S=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!G||!PC||!H||!S||!G->Hero||!G->Progression||!G->Obols)return;
    if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(DeltaTime);
    if(Stage==0)
    {
        if(Now-Started<4)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/HUDRefinement"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueHUDLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FParse::Value(FCommandLine::Get(),TEXT("RogueHUDScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);
        Check(!G->Progression->IsPersistentProfile(),TEXT("Unattended audit cannot alter the player's saved profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        S->SetInterfaceScale(ReadingScale);G->Progression->Obols=4000;G->Progression->SelectCharacter(TEXT("StyxWolf"));
        G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);G->RunTime=754.f;
        Advance();return;
    }
    if(Now-StageStarted<.75)return;
    if(Stage==1)
    {
        Check(G->RunObols==0&&G->Progression->Obols==4000,TEXT("New run shows zero collected obols independently of the bank"));
        const auto Timer=H->GetTimerHUDRect();Check(Timer.GetSize().X<144&&Timer.GetSize().Y>35,TEXT("Timer is narrower and taller"));
        Check(H->UIArt.FindRef(TEXT("RunObolCoin"))!=nullptr,TEXT("Minimap counter uses the existing obol coin texture"));
        if(!Shot(H,TEXT("01-Timer-Zero-Run-Obols.png")))return;
        const int64 Coin=G->SpawnObols(G->Hero->GetActorLocation(),137);
        Check(Coin>0&&G->RunObols==0,TEXT("Spawning a real ground coin does not credit the HUD balance"));
        G->Obols->RefreshPresentation();
        Advance();return;
    }
    if(Stage==2)
    {
        Check(G->RunObols==137&&G->Obols->GetOutstandingAmount()==0,TEXT("Actual pickup updates the run counter to137 and clears its ground record"));
        Check(G->Progression->Obols==4000,TEXT("Coin pickup does not substitute the account balance"));
        if(!Shot(H,TEXT("02-Collected-Run-Obols.png")))return;
        Check(OpenSite(G,ERogueWorldSite::SurvivalTrial),TEXT("Real survival trial opens for timer/objective overlap review"));
        if(G->Phase!=ERoguePhase::Interacting){Finish();return;}
        G->ChooseWorldInteraction(0);G->Expedition->Tick(12.f);
        for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It)It->SetActorTickEnabled(false);
        Advance();return;
    }
    if(Stage==3)
    {
        Check(G->Expedition->HasActiveEncounter()&&G->GetWorldObjectiveProgress()>.3f,TEXT("Objective HUD shows real elapsed trial progress"));
        Check(H->GetObjectiveHUDRect().bIsValid&&!H->GetTimerHUDRect().Intersect(H->GetObjectiveHUDRect()),TEXT("Taller timer and active objective have separate bounds"));
        if(!Shot(H,TEXT("03-Timer-Objective-Gutter.png")))return;
        // Finish the real run before returning; both transition methods correctly
        // reject an active run, so calling them directly would keep its currency.
        const FGuid PreviousRun=G->RunId;G->EndRun(false);
        Check(G->Phase==ERoguePhase::Defeat,TEXT("Completed run reaches the actual result phase before returning"));
        G->ReturnToPreparation();
        Check(G->Phase==ERoguePhase::Preparation&&G->bInSanctuary,TEXT("Completed run returns through the real sanctuary transition"));
        G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);G->RunTime=754.f;
        const bool NewRun=G->Phase==ERoguePhase::Playing&&G->RunId!=PreviousRun&&G->RunObols==0;
        Check(NewRun,TEXT("Starting a distinct run resets the minimap currency counter"));
        if(!NewRun){Finish();return;}
        G->ToggleRunOverview();Advance();return;
    }
    if(Stage==4)
    {
        Check(G->bRunOverviewOpen&&H->GetRunOverviewTab()==0,TEXT("Tab overview opens its actual divine schools panel"));
        if(!Shot(H,TEXT("04-God-Icons-Stone-Bronze-Frames.png")))return;
        Click(H,TEXT("OverviewSchool8"),FVector2D(183,764));Advance();return;
    }
    if(Stage==5)
    {
        Check(H->OverviewSchool==8,TEXT("Pan school selects through its real rendered card"));
        if(!Shot(H,TEXT("05-Pan-Central-Emblem.png")))return;
        Click(H,TEXT("CloseOverview"),FVector2D(1200,148));
        G->Hero->Health=G->Hero->Stats.MaxHealth*.65f;
        Check(OpenSite(G,ERogueWorldSite::Shrine),TEXT("Actual Crossroads opens with zero collected obols"));
        ShrineUsed=G->Expedition->GetUsedSiteCount();Advance();return;
    }
    if(Stage==6)
    {
        const auto Choices=G->GetRunInteractionChoices();Check(Choices.Num()==3&&G->RunObols==0,TEXT("Free shrine displays exactly three offers at zero balance"));
        bool Clean=true;for(const auto& C:Choices)Clean&=!C.CostText.StartsWith(TEXT("Cost"),ESearchCase::IgnoreCase)&&!C.CostText.Contains(TEXT("run obols"),ESearchCase::IgnoreCase)&&!C.CostText.Contains(TEXT("No cost"));
        Check(Clean,TEXT("Shrine card footers contain no price or repeated free-cost labels"));
        if(!Shot(H,TEXT("06-Free-Shrine-Framed-Offerings.png")))return;
        int32 ChoiceIndex=INDEX_NONE;
        for(int32 I=0;I<Choices.Num();++I)if(Choices[I].bAvailable&&Choices[I].CostText.IsEmpty()){ChoiceIndex=I;break;}
        if(ChoiceIndex==INDEX_NONE)for(int32 I=0;I<Choices.Num();++I)if(Choices[I].bAvailable){ChoiceIndex=I;break;}
        Check(ChoiceIndex!=INDEX_NONE,TEXT("A genuine free offering is selectable at zero balance"));
        if(ChoiceIndex==INDEX_NONE){Finish();return;}
        const auto& Choice=Choices[ChoiceIndex];const float X=112.f+ChoiceIndex*414.f;
        const auto* Hit=H->GetHitBoxWithName(FName(*FString::Printf(TEXT("WorldChoice%d"),Choice.ChoiceId)));
        bool FullPane=Hit!=nullptr;
        for(const auto& P:{FVector2D(X+3,224),FVector2D(X+385,224),FVector2D(X+3,764),FVector2D(X+385,764)})FullPane&=Hit&&Hit->Contains(Pixel(P));
        Check(FullPane,TEXT("Offering artwork and all four pane corners share the selection target"));
        Click(H,FName(*FString::Printf(TEXT("WorldChoice%d"),Choice.ChoiceId)),FVector2D(X+194,535));
        Check(G->Phase==ERoguePhase::Playing&&G->Expedition->GetUsedSiteCount()==ShrineUsed+1&&G->RunObols==0,TEXT("Whole-pane click applies one free offering without spending currency"));
        Finish();
    }
}
