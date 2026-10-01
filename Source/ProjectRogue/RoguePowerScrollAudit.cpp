#include "RoguePowerScrollAudit.h"
#include "RogueGameMode.h"
#include "RogueArena.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RoguePickup.h"
#include "RogueDivinity.h"
#include "RoguePowerScrolls.h"
#include "RoguePowerScrollArt.h"
#include "RogueEncounterDirector.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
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
#include "UnrealClient.h"

bool URoguePowerScrollAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RoguePowerScrollAudit"));}
void URoguePowerScrollAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("SCROLL AUDIT %s"),*Checks.Last());}
void URoguePowerScrollAudit::GoTo(ARogueGameMode* Game,const FVector& Position)
{
    Game->Hero->SetActorLocation(Position);
    if(Arena.IsValid())Arena->RefreshStreaming(Position,true);
    Game->PowerScrolls->RefreshPresentation();
}
void URoguePowerScrollAudit::Freeze()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)It->SetActorTickEnabled(false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
bool URoguePowerScrollAudit::Collect(ARogueGameMode* Game,int64 Id)
{
    GoTo(Game,Game->PowerScrolls->GetLocalPosition(Id));
    Game->Hero->SetActorLocation(Game->PowerScrolls->GetLocalPosition(Id));
    const int32 Before=Game->Divinity->GetAcquiredPowerCount(),Level=Game->Level;const int64 XP=Game->Experience;
    const float Health=Game->Hero->Health;
    const bool Opened=Game->BeginPowerScrollChoice(Id);
    Check(Opened&&Game->BoonChoices.Num()>0&&Game->BoonChoices.Num()<=3,TEXT("Physical scroll opens one nonempty acquisition draft"));
    if(!Opened)return false;
    TSet<int32> Distinct;
    for(int32 Choice:Game->BoonChoices){Distinct.Add(Choice);Check(Game->Divinity->IsEligibleForChoice(Choice,ERogueChoiceSource::PowerScroll),TEXT("Offered power is eligible and unowned"));}
    Check(Distinct.Num()==Game->BoonChoices.Num(),TEXT("Draft contains no duplicate powers"));
    Game->ChooseBoon(0);
    const bool Added=Game->Divinity->GetAcquiredPowerCount()==Before+1&&Game->PowerScrolls->IsConsumed(Id);
    Check(Added,TEXT("Selection consumes exactly its reward and adds one power"));
    Check(Game->Level==Level&&Game->Experience==XP&&FMath::IsNearlyEqual(Game->Hero->Health,Health),TEXT("Scroll grants no level, experience, or level-up healing"));
    return Added;
}
bool URoguePowerScrollAudit::DefeatScheduled(ARogueGameMode* Game,int32 Index)
{
    Game->Phase=ERoguePhase::Playing;Game->bRunOverviewOpen=false;
    for(ARogueEnemy* Enemy:Game->Enemies)if(IsValid(Enemy))Enemy->Destroy();Game->Enemies.Reset();
    Game->RunTime=RogueEncounterDirector::PowerEncounterTime(Index,Game->RunDuration);
    Game->Tick(.01f);
    for(int32 Attempt=0;Attempt<15&&!IsValid(Game->GetPowerEncounterEnemy(Index));++Attempt)Game->Tick(1.f);
    auto* Enemy=Game->GetPowerEncounterEnemy(Index);
    Check(IsValid(Enemy),FString::Printf(TEXT("Scheduled encounter %d arrives at %.0f seconds after its cue"),Index+1,Game->RunTime));
    if(!IsValid(Enemy))return false;
    int32 GearBefore=0;for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)GearBefore+=!It->IsActorBeingDestroyed()&&It->Kind==ERoguePickupKind::Equipment;
    Game->EnemyDefeated(Enemy);Enemy->bDead=true;Enemy->Destroy();
    int32 GearAfter=0;for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)GearAfter+=!It->IsActorBeingDestroyed()&&It->Kind==ERoguePickupKind::Equipment;
    Check(GearBefore==GearAfter,TEXT("Designated encounter replaces equipment with its scroll"));
    Check(Game->PowerScrolls->IsEncounterDefeated(Index),TEXT("Defeat records its guaranteed scroll without collecting it"));
    for(ARogueEnemy* Escort:Game->Enemies)if(IsValid(Escort))Escort->Destroy();Game->Enemies.Reset();
    Game->AnnouncementRemaining=0;
    return true;
}
void URoguePowerScrollAudit::Prepare(ARogueGameMode* Game)
{
    auto* Ledger=Game->PowerScrolls.Get();
    if(Scene==0)
    {
        Check(Ledger->GetRecordCount()==6&&Ledger->GetCollectedCount()==0&&Game->Divinity->GetAcquiredPowerCount()==0,TEXT("Run starts with six unclaimed opportunities and zero powers"));
        TArray<FRoguePowerScrollMarker> Markers;Ledger->GetMarkers(Markers);Check(Markers.Num()==2,TEXT("Exactly two exploration Power Scroll destinations are marked at the start, separate from the spring"));
        Check(RoguePowerScrollArt::Texture()!=nullptr,TEXT("Original Power Scroll artwork loads in the actual executable"));
    }
    else if(Scene==1)GoTo(Game,Ledger->GetLocalPosition(Ledger->GetExplorationRewardId(0))-RogueWorldProjection::Right()*190.f);
    else if(Scene==2)
    {
        GoTo(Game,Ledger->GetLocalPosition(Ledger->GetExplorationRewardId(0)));
        Check(Game->BeginPowerScrollChoice(Ledger->GetExplorationRewardId(0)),TEXT("First map pickup opens the real choice menu"));
    }
    else if(Scene==3)
    {
        Game->ChooseBoon(0);Check(Game->Divinity->GetAcquiredPowerCount()==1,TEXT("First selection occupies one power slot"));
        Collect(Game,Ledger->GetExplorationRewardId(1));DefeatScheduled(Game,0);
        const FVector Drop=Ledger->GetLocalPosition(Ledger->GetEncounterRewardId(0));
        GoTo(Game,Drop-RogueWorldProjection::Right()*1400.f);
    }
    else if(Scene==4)GoTo(Game,Ledger->GetLocalPosition(Ledger->GetEncounterRewardId(0))-RogueWorldProjection::Right()*190.f);
    else if(Scene==5)
    {
        Collect(Game,Ledger->GetEncounterRewardId(0));
        for(int32 I=1;I<4;++I)if(DefeatScheduled(Game,I))Collect(Game,Ledger->GetEncounterRewardId(I));
        Check(Game->Divinity->GetAcquiredPowerCount()==6&&Ledger->GetCollectedCount()==6,TEXT("Two map rewards and four scheduled defeats yield six distinct powers"));
        TArray<FRoguePowerScrollMarker> Markers;Ledger->GetMarkers(Markers);Check(Markers.IsEmpty(),TEXT("Every consumed Power Scroll marker is permanently removed"));
        Game->ToggleRunOverview();
    }
    else if(Scene==6)
    {
        if(Game->bRunOverviewOpen)Game->ToggleRunOverview();Game->GrantRunLevels(1);
        Check(Game->Phase==ERoguePhase::ChoosingBoon&&Game->Divinity->GetChoiceSource()==ERogueChoiceSource::LevelUp,TEXT("Bonus level opens ordinary upgrade choices"));
        for(int32 Choice:Game->BoonChoices)Check(Game->Divinity->IsEligibleForChoice(Choice,ERogueChoiceSource::LevelUp),TEXT("Ordinary choice is an upgrade or passive"));
        Check(Game->Divinity->GetAcquiredPowerCount()==6,TEXT("Weapon progression and level-ups do not add a seventh power"));
    }
    Game->AnnouncementRemaining=0;Freeze();bPrepared=true;PreparedAt=FPlatformTime::Seconds();
}
void URoguePowerScrollAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered capture exists: ")+Name);
    Check(Shots.Num()==7,TEXT("All seven gameplay and menu captures completed"));
    auto Quote=[](FString Text){Text.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Text.ReplaceInline(TEXT("\""),TEXT("\\\""));return TEXT("\"")+Text+TEXT("\"");};
    FString Json=FString::Printf(TEXT("{\"passed\":%d,\"failures\":%d,\"width\":%d,\"height\":%d,\"fixture\":\"Transient seeded run. Real collection, choices, scheduled spawns and defeat callbacks; time advanced and combat frozen for visual review. Not a difficulty simulation.\",\"checks\":["),Checks.Num()-Failures,Failures,Width,Height);
    for(int32 I=0;I<Checks.Num();++I){if(I)Json+=TEXT(",");Json+=Quote(Checks[I]);}Json+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Json+=TEXT(",");Json+=Quote(Shots[I]);}Json+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URoguePowerScrollAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>180){Check(false,TEXT("Audit completed within three minutes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!Game||!PC||!Game->Hero||!Game->Progression||!Game->Divinity||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FString Label;FParse::Value(FCommandLine::Get(),TEXT("RoguePowerScrollLabel="),Label);
        if(Label.IsEmpty())Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/PowerScrolls")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile(),TEXT("Unattended audit cannot save player progress"));if(Game->Progression->IsPersistentProfile()){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->StartRun();
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()){Settings->SetCameraShakeScale(0);Settings->SetInterfaceScale(1.f);}
        Game->Hero->Health=Game->Hero->Stats.MaxHealth*.5f;Freeze();PC->GetViewportSize(Width,Height);
    }
    if(!bPrepared){Prepare(Game);return;}
    if(Now-PreparedAt<1.5)return;
    if(!bShot)
    {
        static const TCHAR* Names[]={TEXT("01-InitialExplorationMarkers"),TEXT("02-MapScrollWorldArt"),TEXT("03-AcquisitionChoice"),TEXT("04-SmallerEliteMarker"),TEXT("05-EliteScrollWorldArt"),TEXT("06-SixPowersAndSeparateWeapon"),TEXT("07-LevelUpUpgrades")};
        Shot=FString(Names[Scene])+TEXT(".png");Shots.Add(Shot);FScreenshotRequest::RequestScreenshot(Folder/Shot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
    }
    if(Now-ShotAt<.5||(IFileManager::Get().FileSize(*(Folder/Shot))<=1024&&Now-ShotAt<5))return;
    if(++Scene>=7){Finish();return;}bPrepared=false;bShot=false;
}
