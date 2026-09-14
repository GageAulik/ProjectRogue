#include "RogueCombatWavesAuditSubsystem.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSummon.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "RogueWorldProjection.h"
#include "RogueArena.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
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

namespace RogueCombatAudit
{
    FString Json(FString S)
    {S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+S+TEXT("\"");}
}
bool URogueCombatWavesAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueCombatWavesAudit"));}
bool URogueCombatWavesAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueCombatWavesAuditSubsystem::Check(bool bPassed,const FString& Description)
{Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!bPassed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE COMBAT AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Description);}
void URogueCombatWavesAuditSubsystem::Advance(){++Stage;StageStarted=FPlatformTime::Seconds();}
FVector2D URogueCombatWavesAuditSubsystem::Pixel(FVector2D Logical) const
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;if(PC)PC->GetViewportSize(W,H);
    const float S=FMath::Min(W/1440.f,H/900.f);return FVector2D((W-1440*S)*.5f,(H-900*S)*.5f)+Logical*S;
}
bool URogueCombatWavesAuditSubsystem::Click(ARogueHUD* HUD,FName Name,FVector2D Logical)
{
    const FVector2D P=Pixel(Logical);auto* PC=UGameplayStatics::GetPlayerController(this,0);
    PC->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
    const auto* Hit=HUD->GetHitBoxAtCoordinates(P,true);const bool bCorrect=Hit&&Hit->GetName()==Name;
    const bool bSent=bCorrect&&HUD->UpdateAndDispatchHitBoxClickEvents(P,IE_Pressed);
    HUD->UpdateAndDispatchHitBoxClickEvents(P,IE_Released);
    Check(bCorrect&&bSent,TEXT("Rendered screen-coordinate control: ")+Name.ToString());return bCorrect&&bSent;
}
bool URogueCombatWavesAuditSubsystem::Shot(ARogueHUD* HUD,const FString& Name)
{
    if(bShotPending){bShotPending=false;return true;}
    Check(HUD->GetTextOverflowCount()==0,TEXT("Zero text overflow: ")+Name);
    const FString Path=Folder/Name;Check(!IFileManager::Get().FileExists(*Path),TEXT("Fresh screenshot path: ")+Name);
    Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Path,false,false,false,FIntRect(),true);
    bShotPending=true;StageStarted=FPlatformTime::Seconds();return false;
}
void URogueCombatWavesAuditSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;
    if(auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>()){Text->bAuditHold=false;Text->Clear();}
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot exists: ")+Name);
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"reading_scale\":%.2f,\"passed\":%d,\"failures\":%d,\"dense_draw_samples\":%d,\"dense_draw_cpu_mean_ms\":%.6f,\"actual_events\":[%s],\"checks\":["),*RogueCombatAudit::Json(FDateTime::UtcNow().ToIso8601()),ReadingScale,Checks.Num()-Failures,Failures,DenseDrawSamples,DenseDrawMilliseconds,*Samples);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=RogueCombatAudit::Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=RogueCombatAudit::Json(Shots[I]);}Report+=TEXT("]}");
    const bool bSaved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE COMBAT AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,bSaved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!bSaved?1:0);
}
void URogueCombatWavesAuditSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>70){Check(false,TEXT("Combat audit completed inside its time bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* S=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>();
    if(!G||!PC||!H||!S||!Text||!G->Progression||!G->Hero)return;
    if(Stage==0)
    {
        if(Now-Started<4)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/CombatWaves"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueCombatLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FParse::Value(FCommandLine::Get(),TEXT("RogueCombatScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);
        Check(!G->Progression->IsPersistentProfile()&&!S->bPersistent,TEXT("Opt-in unattended audit cannot write player progress or preferences"));
        if(G->Progression->IsPersistentProfile()||S->bPersistent){Finish();return;}
        Check(S->bShowDamageNumbers&&S->bShowCriticalNumbers&&S->bShowHealingNumbers,TEXT("All three combat categories default on"));
        S->SetInterfaceScale(ReadingScale);G->Progression->SelectCharacter(TEXT("StyxWolf"));G->OpenSanctuaryMenu(3);
        G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        Advance();return;
    }
    if(Now-StageStarted<.75)return;
    if(Stage==1)
    {
        if(!Shot(H,TEXT("01-Sanctuary-Combat-Options.png")))return;
        Click(H,TEXT("ToggleHealingNumbers"),FVector2D(1085,700));
        Check(!S->bShowHealingNumbers&&S->bShowDamageNumbers&&S->bShowCriticalNumbers,TEXT("Sanctuary toggle changes only healing immediately"));
        Click(H,TEXT("ToggleHealingNumbers"),FVector2D(1085,700));
        Check(S->bShowHealingNumbers,TEXT("Sanctuary toggle restores healing"));
        G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);
        Text->Clear();Text->bAuditHold=true;
        const FVector Center=G->Hero->GetActorLocation();
        auto MakeEnemy=[&](int32 Kind,FVector2D Offset)
        {
            const FVector Desired=Center+RogueWorldProjection::ScreenMoveToWorld(Offset);
            const FVector Position=ARogueArena::ResolveMovement(Desired,Desired,35.f,this);
            auto* E=G->SpawnEnemy(Kind,&Position);if(E)E->SetActorTickEnabled(false);return E;
        };
        auto* Normal=MakeEnemy(0,FVector2D(-280,-80));auto* Critical=MakeEnemy(0,FVector2D(-90,-180));
        auto* Shielded=MakeEnemy(ARogueEnemy::ShieldSkeletonKind,FVector2D(265,-90));
        auto* Ally=GetWorld()->SpawnActor<ARogueSummon>();
        Check(Normal&&Critical&&Shielded&&Ally,TEXT("Real enemy and ally fixtures spawn"));
        if(!Normal||!Critical||!Shielded||!Ally){Finish();return;}
        Normal->Health=Normal->MaxHealth=100;Critical->Health=Critical->MaxHealth=100;
        const float NormalBefore=Normal->Health,CriticalBefore=Critical->Health;
        Normal->TakeHit(12.f,false,0,false,TEXT("Weapon.Sword"));
        Critical->TakeHit(27.f,false,0,false,TEXT("Weapon.Sword"),NAME_None,0,true);
        FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::AlphaWolf;Request.SourceId=TEXT("AlphaPack");Request.MaxHealth=100;Request.Duration=100;
        Ally->SetActorLocation(Center+RogueWorldProjection::ScreenMoveToWorld(FVector2D(190,110)));
        Ally->Activate(Request,G,0);Ally->SetActorTickEnabled(false);Ally->Health=Ally->MaxHealth-22;
        G->Hero->Health=G->Hero->Stats.MaxHealth-18;G->Hero->Heal(1000);Ally->Heal(1000);
        const int32 BeforeOverheal=Text->GetEvents().Num();G->Hero->Heal(1000);Ally->Heal(1000);
        Check(Text->GetEvents().Num()==BeforeOverheal,TEXT("Actual overheal does not create a label"));
        const float ShieldBefore=Shielded->Shield,ShieldHealthBefore=Shielded->Health;
        const int32 LabelsBeforeShield=Text->GetEvents().Num();
        Check(ShieldBefore>0,TEXT("Shield fixture starts with its real shield pool"));
        Shielded->TakeHit(FMath::Min(30.f,ShieldBefore*.25f),false,0,false,TEXT("Weapon.Sword"));
        const auto Has=[&](ERogueCombatTextKind Kind,float Amount)
        {return Text->GetEvents().ContainsByPredicate([&](const auto& E){return E.Kind==Kind&&FMath::IsNearlyEqual(E.Amount,Amount,.001f);});};
        Check(Has(ERogueCombatTextKind::NormalDamage,NormalBefore-Normal->Health),TEXT("Normal white label equals real health lost"));
        Check(Has(ERogueCombatTextKind::CriticalDamage,CriticalBefore-Critical->Health),TEXT("Real critical damage carries the red burst marker"));
        Check(Has(ERogueCombatTextKind::Healing,18)&&Has(ERogueCombatTextKind::Healing,22),TEXT("Hero and allied healing retain separate actual deltas and heart markers"));
        Check(Shielded->Health==ShieldHealthBefore&&Text->GetEvents().Num()==LabelsBeforeShield,TEXT("Shield absorption preserves health and creates no combat number"));
        for(const auto& E:Text->GetEvents())
        {
            if(!Samples.IsEmpty())Samples+=TEXT(",");
            Samples+=FString::Printf(TEXT("{\"kind\":%d,\"amount\":%.6f,\"shield\":false,\"display\":%s}"),int32(E.Kind),E.Amount,*RogueCombatAudit::Json(E.DisplayText));
        }
        Advance();return;
    }
    if(Stage==2)
    {
        if(!Shot(H,TEXT("02-Actual-Damage-Critical-Healing-Shield.png")))return;
        G->TogglePause();Text->bAuditHold=false;
        PausedAge=Text->GetEvents().IsEmpty()?-1.f:Text->GetEvents()[0].Age;
        Check(G->Phase==ERoguePhase::Paused,TEXT("Production pause freezes gameplay"));Advance();return;
    }
    if(Stage==3)
    {
        Check(!Text->GetEvents().IsEmpty()&&Text->GetEvents()[0].Age==PausedAge,TEXT("Real pause keeps combat feedback ages fixed"));
        Click(H,TEXT("PauseSettings"),FVector2D(840,642));
        Check(H->IsPauseSettingsOpen(),TEXT("Pause options open through the rendered menu"));Advance();return;
    }
    if(Stage==4)
    {
        if(!Shot(H,TEXT("03-Paused-Combat-Options.png")))return;
        Click(H,TEXT("ToggleDamageNumbers"),FVector2D(353,700));
        Check(!S->bShowDamageNumbers&&S->bShowCriticalNumbers&&S->bShowHealingNumbers,TEXT("Pause normal toggle changes no other category"));
        Check(!URogueCombatTextSubsystem::IsVisible(ERogueCombatTextKind::NormalDamage,S),TEXT("Normal damage hides in the current frame"));
        Advance();return;
    }
    if(Stage==5)
    {
        Check(!Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::NormalDamage;}),TEXT("Disabled normal labels clear while paused"));
        Check(Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::CriticalDamage;})&&Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::Healing;}),TEXT("Critical and healing labels survive normal damage hiding"));
        Click(H,TEXT("ToggleCriticalNumbers"),FVector2D(723,700));
        Click(H,TEXT("ToggleHealingNumbers"),FVector2D(1093,700));Advance();return;
    }
    if(Stage==6)
    {
        Check(Text->GetEvents().IsEmpty(),TEXT("All disabled categories clear their paused labels"));
        if(!Shot(H,TEXT("04-All-Categories-Disabled.png")))return;
        Click(H,TEXT("ResetView"),FVector2D(342,791));
        Check(S->bShowDamageNumbers&&S->bShowCriticalNumbers&&S->bShowHealingNumbers,TEXT("Rendered restore defaults enables every category"));
        Check(Text->GetEvents().IsEmpty(),TEXT("Restoring visibility does not resurrect old feedback"));
        S->SetInterfaceScale(ReadingScale);Advance();return;
    }
    if(Stage==7)
    {
        if(!Shot(H,TEXT("05-Restored-Combat-Options.png")))return;
        Click(H,TEXT("BackPauseSettings"),FVector2D(1220,132));
        Check(!H->IsPauseSettingsOpen()&&G->Phase==ERoguePhase::Paused,TEXT("Back closes options while preserving pause"));
        Advance();return;
    }
    if(Stage==8)
    {
        Click(H,TEXT("Resume"),FVector2D(840,514));
        Check(G->Phase==ERoguePhase::Playing,TEXT("Resume returns to gameplay through its actual hitbox"));
        Text->bAuditHold=true;Text->Clear();
        const FVector Center=G->Hero->GetActorLocation();
        for(int32 I=0;I<12;++I)
        {
            const FVector Desired=Center+RogueWorldProjection::ScreenMoveToWorld(FVector2D((I%4-1.5f)*200,(I/4-1.f)*145));
            const FVector Position=ARogueArena::ResolveMovement(Desired,Desired,35.f,this);
            if(auto* E=G->SpawnEnemy(0,&Position))
            {
                E->SetActorTickEnabled(false);E->Health=E->MaxHealth=1000;
                for(int32 Hit=0;Hit<8;++Hit)E->TakeHit(12.f+Hit,false,0,false,TEXT("Weapon.Sword"),NAME_None,0,Hit==7);
            }
        }
        Check(Text->GetEvents().Num()==URogueCombatTextSubsystem::MaxEvents,TEXT("Dense real damage reaches but does not exceed the 96-label budget"));
        Text->AuditDrawMilliseconds=0;Text->AuditDrawSamples=0;
        Advance();return;
    }
    if(Stage==9)
    {
        if(!Shot(H,TEXT("06-Dense-96-Actual-Hits.png")))return;
        DenseDrawSamples=Text->AuditDrawSamples;
        DenseDrawMilliseconds=DenseDrawSamples?Text->AuditDrawMilliseconds/DenseDrawSamples:0;
        Check(DenseDrawSamples>0&&FMath::IsFinite(DenseDrawMilliseconds),TEXT("Dense feedback records actual CPU canvas submission cost across rendered frames"));
        G->Phase=ERoguePhase::Victory;Text->Tick(0);
        Check(Text->GetEvents().IsEmpty(),TEXT("Victory clears final-hit labels instead of leaving them frozen"));
        G->Phase=ERoguePhase::Playing;
        for(ARogueEnemy* E:G->Enemies)if(E&&!E->bDead){E->TakeHit(2,false,0,false,TEXT("Weapon.Sword"));break;}
        Check(!Text->GetEvents().IsEmpty(),TEXT("Defeat lifecycle check begins with a real health-loss event"));
        G->Phase=ERoguePhase::Defeat;Text->Tick(0);
        Check(Text->GetEvents().IsEmpty(),TEXT("Defeat clears final-hit labels instead of leaving them frozen"));
        Finish();
    }
}
