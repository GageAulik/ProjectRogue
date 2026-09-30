#include "RogueUnboundValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueValidationHelpers.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueRunReport.h"
#include "RogueArena.h"
#include "RogueSpriteComponent.h"
#include "RogueVFX.h"
#include "RogueProjectile.h"
#include "RogueWarningSigil.h"
#include "RogueSettings.h"
#include "RogueHUD.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "CoreGlobals.h"
#include "UnrealClient.h"

namespace RogueUnboundAudit
{
FString Json(FString Text)
{
    Text.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Text.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Text.ReplaceInline(TEXT("\r"),TEXT("\\r"));Text.ReplaceInline(TEXT("\n"),TEXT("\\n"));
    return TEXT("\"")+Text+TEXT("\"");
}
double Damage(ARogueGameMode* Game,FName Id)
{
    if(!Game->RunReport) return 0.;
    const auto* Row=Game->RunReport->GetSummary().Damage.FindByPredicate([Id](const auto& Entry){return Entry.SourceId==Id;});
    return Row?Row->Damage:0.;
}
void AdvanceSprite(URogueSpriteComponent* Sprite,float Dt)
{
    if(Sprite) {Sprite->SetComponentTickEnabled(false);Sprite->AdvanceAnimation(Dt);}
}
}

bool URogueUnboundValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const TCHAR* Cmd=FCommandLine::Get();
    if(!Super::ShouldCreateSubsystem(Outer)||!FParse::Param(Cmd,TEXT("RogueUnboundAudit"))||!FApp::IsUnattended()) return false;
    for(const TCHAR* Other:{TEXT("RogueSmoke"),TEXT("RogueBalance"),TEXT("RogueChronicleAudit"),TEXT("RoguePursuitAudit"),
        TEXT("RogueWayfarerAudit"),TEXT("RoguePanAudit"),TEXT("RogueGearAudit"),TEXT("RogueTalentAudit"),TEXT("RogueRefinement"),TEXT("RogueUIPolish"),TEXT("RogueAscension")})
        if(FParse::Param(Cmd,Other)) return false;
    return true;
}
bool URogueUnboundValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
void URogueUnboundValidationSubsystem::Check(bool bPassed,const FString& Name)
{
    Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!bPassed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE UNBOUND %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueUnboundValidationSubsystem::Advance()
{
    ++Stage;bPrepared=bObserved=false;PreparedFrame=GFrameCounter;StageStarted=Elapsed;
}
bool URogueUnboundValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name)) return Elapsed>=ShotHoldUntil;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) if(auto* HUD=Cast<ARogueHUD>(PC->GetHUD()))
        Check(HUD->GetTextOverflowCount()==0,TEXT("Rendered HUD text remains bounded: ")+Name);
    Shots.Add(Name);ShotHoldUntil=Elapsed+.45f;
    FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
    return false;
}
void URogueUnboundValidationSubsystem::ProtectPlayerFiles()
{
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),
        FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved"))};
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Saves;IFileManager::Get().FindFilesRecursive(Saves,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const FString& Path:Saves)
        {
            TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
            Check(Read,TEXT("Read-only player save snapshot: ")+Path);if(Read)ProtectedFiles.Add(Path,MoveTemp(Bytes));
        }
        for(const TCHAR* Relative:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {
            const FString Path=Root/Relative;
            if(!IFileManager::Get().FileExists(*Path)) {AbsentFiles.Add(Path);continue;}
            TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
            Check(Read,TEXT("Read-only settings snapshot: ")+Path);if(Read)ProtectedFiles.Add(Path,MoveTemp(Bytes));
        }
    }
}
void URogueUnboundValidationSubsystem::StartFixture(ARogueGameMode* Game,FName Character,FName NamedWeapon)
{
    if(Game->Phase==ERoguePhase::Paused)Game->TogglePause();
    if(Game->Phase==ERoguePhase::Interacting)Game->CancelWorldInteraction();
    if(Game->Phase==ERoguePhase::Playing||Game->Phase==ERoguePhase::ChoosingBoon)Game->EndRun(false);
    if(Game->Phase!=ERoguePhase::Preparation)Game->ReturnToPreparation();
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->Progression=Profile;
    Check(Profile->SelectCharacter(Character),TEXT("Real character selection on a detached profile: ")+Character.ToString());
    if(!NamedWeapon.IsNone())
    {
        FRandomStream Random(91731);
        const int32 Index=Profile->Inventory.Add(Profile->GenerateNamedItem(Random,1,NamedWeapon));
        Check(Profile->EquipItem(Index,0),TEXT("Real named weapon equips: ")+NamedWeapon.ToString());
    }
    Game->StartRun();Game->SetActorTickEnabled(false);Game->Hero->SetActorTickEnabled(false);
    Game->Hero->SetActorLocation(FVector::ZeroVector);Game->Hero->SetMoveInput(FVector2D::ZeroVector);
    Game->Hero->Camera->OrthoWidth=1500.f;Game->Hero->Stats.CritChance=0.f;
    Game->Hero->SetManualAim(true,FVector(1000,0,0));
    RogueUnboundAudit::AdvanceSprite(Game->Hero->Sprite,0.f);
    Game->Summons->SetComponentTickEnabled(false);Game->AnnouncementRemaining=0.f;
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It) {It->SetSanctuary(true);It->SetActorTickEnabled(false);}
    if(auto* FX=ARogueVFXSystem::Get(Game,false)) {FX->Reset();FX->SetActorTickEnabled(false);}
    Crowd.Reset();Elite=nullptr;
    Check(!Profile->IsPersistentProfile()&&Game->Phase==ERoguePhase::Playing,
        TEXT("Fixture uses an actual run and cannot persist player progression: ")+Character.ToString());
}
ARogueEnemy* URogueUnboundValidationSubsystem::Enemy(ARogueGameMode* Game,int32 Kind,const FVector& Position)
{
    ARogueEnemy* Body=Game->SpawnEnemy(Kind,&Position);
    if(Body)
    {
        Body->Health=Body->MaxHealth=10000.f;Body->SetActorTickEnabled(false);
        RogueUnboundAudit::AdvanceSprite(Body->Sprite,0.f);
    }
    return Body;
}
bool URogueUnboundValidationSubsystem::Grant(ARogueGameMode* Game,FName Power)
{
    const int32 Index=URogueDivinity::FindPower(Power);
    if(Index==INDEX_NONE||!Game->Divinity->IsEligible(Index))return false;
    const int32 Before=Game->BoonRank(Index);
    return RogueValidation::GrantDiagnosticPowerRank(Game,Power)&&Game->Phase==ERoguePhase::Playing&&Game->BoonRank(Index)==Before+1;
}
void URogueUnboundValidationSubsystem::AdvanceEffects(float Dt)
{
    if(auto* Effects=ARogueVFXSystem::Get(GetWorld(),false)) {Effects->SetActorTickEnabled(false);Effects->Tick(Dt);}
    for(TActorIterator<ARogueCombatEffect> It(GetWorld());It;++It) {It->SetActorTickEnabled(false);It->Tick(Dt);}
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) {It->SetActorTickEnabled(false);It->Tick(Dt);}
}
void URogueUnboundValidationSubsystem::AdvanceArmies(ARogueGameMode* Game,float Seconds)
{
    const int32 Steps=FMath::CeilToInt(Seconds*60.f);
    for(int32 Step=0;Step<Steps;++Step)
    {
        const float Dt=Seconds/Steps;Game->RunTime+=Dt;
        Game->Divinity->Tick(Dt);Game->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
        for(ARogueSummon* Ally:Game->Summons->GetPool()) if(IsValid(Ally))
        {Ally->SetActorTickEnabled(false);Ally->Tick(Dt);RogueUnboundAudit::AdvanceSprite(Ally->Sprite,Dt);}
        AdvanceEffects(Dt);
    }
    AdvanceEffects(0.f);
}
void URogueUnboundValidationSubsystem::CheckArmies(ARogueGameMode* Game,bool bNecklace)
{
    const FRogueSummonSnapshot Snapshot=Game->Summons->GetSnapshot();
    const FString Context=bNecklace?TEXT("Packwarden's Bond"):TEXT("Ordinary mixed army");
    const int32 ExpectedWolves=bNecklace?6:4;
    Check(Snapshot.Wolves==ExpectedWolves&&Snapshot.AlphaLeaders==1,Context+TEXT(": maintained and bonded wolves coexist with one visible leader"));
    Check(Snapshot.Warriors==2&&Snapshot.Capacity==Snapshot.ActiveCount&&Snapshot.PoolCount>=Snapshot.ActiveCount,Context+TEXT(": Hades formation keeps its own bodies without a shared population cap"));
    if(bNecklace)Check(Game->Summons->GetWolfLimit()>Snapshot.Wolves&&Game->Hero->Stats.WolfDamageMultiplier==2.f&&Game->Hero->Stats.WolfHealthMultiplier==2.5f,
        Context+TEXT(": bonded pair is maintained without becoming a wolf cap, with double damage and 2.5-times health"));
    int32 Wolves=0,BondedWolves=0,OrdinaryWolves=0;TSet<FName> BondMarks;
    for(const ARogueSummon* Ally:Game->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive())
    {
        const FRogueSummonRequest& Base=Ally->GetBaseRequest();const FRogueStats& Stats=Game->Hero->Stats;
        const bool Wolf=Ally->GetKind()==ERogueSummonKind::AlphaWolf;
        const bool Bonded=Wolf&&Ally->GetSourceId()==TEXT("PackwardensBond");
        const float Damage=Base.Damage*Stats.SummonDamageMultiplier*(Bonded?Stats.WolfDamageMultiplier:1.f);
        const float Health=Base.MaxHealth*Stats.SummonHealthMultiplier*(Bonded?Stats.WolfHealthMultiplier:1.f);
        Check(FMath::IsNearlyEqual(Ally->GetAttackDamage(),Damage,.01f)&&FMath::IsNearlyEqual(Ally->MaxHealth,Health,.01f),
            FString::Printf(TEXT("%s: ally %s has the actual type-specific damage and health"),*Context,*Ally->GetName()));
        Check(FMath::IsNearlyEqual(Ally->GetFullDuration(),Base.Duration*Stats.SummonDurationMultiplier,.01f),Context+TEXT(": item does not secretly change summon lifetime"));
        Check(Ally->Sprite&&Ally->Sprite->GetAnimationProfile()&&Ally->Sprite->IsVisible(),Context+TEXT(": live ally has a visible authored animation profile"));
        if(Wolf)
        {
            ++Wolves;
            Bonded?++BondedWolves:++OrdinaryWolves;
            Check(Ally->IsPackwardenBound()==Bonded&&Ally->BondMark&&Ally->BondMark->IsVisible()==Bonded,
                Context+TEXT(": original wolf animation has the correct item-specific mark state"));
            if(Bonded)
            {
                BondMarks.Add(Ally->BondMark->SpriteName);
                Check(FMath::IsNearlyEqual(Ally->Sprite->GetSpriteHeight(),Ally->IsPackLeader()?134.f:120.f,.01f),Context+TEXT(": the leader and companion have distinct readable silhouettes"));
            }
        }
    }
    Check(Wolves==ExpectedWolves,Context+TEXT(": telemetry agrees with actual active wolf actors"));
    if(bNecklace)Check(BondedWolves==2&&OrdinaryWolves==4&&BondMarks.Num()==2,Context+TEXT(": two marked bonded wolves coexist with the four-wolf Alpha Pack"));
}
void URogueUnboundValidationSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;
    if(OutputFolder.IsEmpty())
    {OutputFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Unbound"));IFileManager::Get().MakeDirectory(*OutputFolder,true);}
    for(const auto& Entry:ProtectedFiles)
    {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Entry.Key)&&Bytes==Entry.Value,TEXT("Player file unchanged: ")+Entry.Key);}
    for(const FString& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No settings file created: ")+Path);
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Saves;IFileManager::Get().FindFilesRecursive(Saves,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const FString& Save:Saves)Check(ProtectedFiles.Contains(Save),TEXT("No player save created: ")+Save);
    }
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>0,TEXT("Screenshot written: ")+Name);
    int32 Width=0,Height=0;if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->GetViewportSize(Width,Height);
    FString Report=FString::Printf(TEXT("{\"method\":\"Unattended transient real-runtime fixtures; synthetic crowd health and scene setup, not a balance or human playthrough\",\"passes\":%d,\"failures\":%d,\"seconds\":%.3f,\"width\":%d,\"height\":%d,\"text_scale\":%.2f,\"checks\":["),Checks.Num()-Failures,Failures,Elapsed,Width,Height,InterfaceScale);
    for(int32 Index=0;Index<Checks.Num();++Index){if(Index)Report+=TEXT(",");Report+=RogueUnboundAudit::Json(Checks[Index]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 Index=0;Index<Shots.Num();++Index){if(Index)Report+=TEXT(",");Report+=RogueUnboundAudit::Json(Shots[Index]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")));
    UE_LOG(LogTemp,Display,TEXT("ROGUE UNBOUND COMPLETE: %d passed, %d failed; %s"),Checks.Num()-Failures,Failures,*OutputFolder);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueUnboundValidationSubsystem::Tick(float Dt)
{
    if(bFinished)return;Elapsed+=FMath::Max(0.f,Dt);if(WallStarted==0.)WallStarted=FPlatformTime::Seconds();
    if(Elapsed>90.f||FPlatformTime::Seconds()-WallStarted>180.){Check(false,TEXT("Bounded audit completed before timeout"));Finish();return;}
    ARogueGameMode* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!Game||!Game->Hero||!Game->Progression||!Game->Summons||!PC||!GEngine||!GEngine->GameViewport)return;
    if(Stage==0)
    {
        int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);if(Width<800||Height<600||Elapsed<3.f)return;
        OutputFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Unbound"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueUnboundLabel="),Label))OutputFolder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*OutputFolder,true);ProtectPlayerFiles();
        FParse::Value(FCommandLine::Get(),TEXT("RogueUnboundScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())
        {Settings->SetCameraWidth(1500.f);Settings->SetInterfaceScale(InterfaceScale);}
        Check(!Game->Progression->IsPersistentProfile(),TEXT("Unattended bootstrap already isolates the ordinary profile"));Advance();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueMinibossAudit"))){TickMiniboss(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueFissureAudit"))){TickFissure(Dt);return;}
    if(Stage>11)
    {
        if(Game->Phase==ERoguePhase::Playing)Game->EndRun(false);
        Game->ReturnToPreparation();
        Check(Game->Summons->GetSnapshot().ActiveCount==0&&Game->Enemies.IsEmpty(),TEXT("Returning to sanctuary clears the actual army and hostile bodies"));
        Finish();return;
    }
    if(!bPrepared)
    {
        if(Stage==1||Stage==2)
        {
            StartFixture(Game,Stage==1?FName(TEXT("FallenHoplite")):FName(TEXT("StyxWolf")),Stage==2?FName(TEXT("Earthsplitter")):NAME_None);
            const FRogueMeleeProfile Shape=Game->Hero->GetCurrentMeleeProfile();
            for(int32 Index=0;Index<48;++Index)
            {
                const FVector P=Stage==1?FVector(65+(Index%8)*12,-25+(Index/8)*10,0):
                    FVector::ForwardVector.RotateAngleAxis(-70.f+(Index%16)*(140.f/15.f),FVector::UpVector)*(Shape.Reach*(.45f+.15f*(Index/16)));
                if(auto* Body=Enemy(Game,0,P))Crowd.Add(Body);
            }
            Check(Crowd.Num()==48,TEXT("Actual forty-eight-body crowd spawned for attack scene ")+FString::FromInt(Stage));
        }
        else if(Stage==3)
        {
            StartFixture(Game,TEXT("StyxWolf"));
            for(int32 Rank=0;Rank<3;++Rank)Check(Grant(Game,TEXT("AlphaPack")),TEXT("Alpha Pack acquired through a real Common-rank choice"));
            Check(Grant(Game,TEXT("AsphodelLegion")),TEXT("Hades foundation acquired alongside Alpha Pack without a kill prerequisite"));
            for(int32 Index=0;Index<3;++Index)if(auto* Body=Enemy(Game,0,FVector(210,Index*85-85,0)))Crowd.Add(Body);
        }
        else if(Stage==4)
        {
            Game->Phase=ERoguePhase::Preparation;FRandomStream Random(78221);
            const int32 Index=Profile->Inventory.Add(Profile->GenerateNamedItem(Random,1,TEXT("PackwardensBond")));
            Check(Profile->EquipItem(Index,3),TEXT("Real Packwarden's Bond equips in the amulet slot"));
            Game->Hero->RefreshStats();Game->Phase=ERoguePhase::Playing;
        }
        else if(Stage==11)
        {
            StartFixture(Game,TEXT("StyxWolf"),TEXT("Earthsplitter"));
            for(int32 Rank=0;Rank<3;++Rank)Check(Grant(Game,TEXT("TitansReach")),TEXT("Open-ground fracture scene acquires a real Common Titan's Reach rank"));
            Game->Hero->Stats.CritChance=0.f;
            const FRogueMeleeProfile Shape=Game->Hero->GetCurrentMeleeProfile();
            for(TActorIterator<ARogueArena> It(GetWorld());It;++It){It->SetSanctuary(false);It->RefreshStreaming(FVector::ZeroVector,true);}
            // Pick clear existing terrain, rather than hiding props or changing collision.
            FVector Origin(300,300,0);bool Found=false;
            for(int32 Y=-512;Y<=512&&!Found;Y+=128)for(int32 X=-512;X<=512;X+=128)
            {
                const FVector Candidate(X,Y,0);bool Clear=true;
                for(int32 Ray=-2;Ray<=2&&Clear;++Ray)
                {
                    const FVector Direction=FVector::ForwardVector.RotateAngleAxis(Shape.HalfAngleDegrees*.35f*Ray,FVector::UpVector);
                    Clear=ARogueHero::GetClearMeleeReach(Game->Hero,Candidate,Direction,Shape.Reach,Shape.Reach*(84.f/710.f))>=Shape.Reach-.1f;
                }
                if(Clear){Origin=Candidate;Found=true;break;}
            }
            Check(Found,TEXT("The open-ground fracture scene finds five unobstructed real terrain paths"));
            Game->Hero->SetActorLocation(Origin);Game->Hero->SetManualAim(true,Origin+FVector(1000,0,0));
            if(auto* Body=Enemy(Game,0,Origin+FVector(Shape.Reach*.94f,0,0)))Crowd.Add(Body);
            Check(Crowd.Num()==1&&Shape.Reach>450.f,TEXT("One outer-edge target leaves the upgraded Earthsplitter sweep unobscured"));
        }
        else if(Stage%2==1)
        {
            StartFixture(Game,TEXT("FallenHoplite"));
            const int32 Kind=Stage==5?4:Stage==7?10:11;
            Game->Hero->SetActorLocation(FVector(Kind==11?400:200,0,0));
            Elite=Enemy(Game,Kind,FVector::ZeroVector);
            Check(IsValid(Elite),TEXT("Actual elite actor initialized: ")+FString::FromInt(Kind));
            if(Kind==11)for(int32 Side:{-1,1})if(auto* Body=Enemy(Game,0,FVector(80,Side*100,0)))Crowd.Add(Body);
        }
        bPrepared=true;PreparedFrame=GFrameCounter;StageStarted=Elapsed;return;
    }
    if(GFrameCounter<=PreparedFrame+3||Elapsed-StageStarted<.3f)return;
    if(!bObserved)
    {
        if(Stage<=2)
        {
            Game->Hero->SetManualAim(true,FVector(1000,0,0));Game->Hero->SetMoveInput(FVector2D::ZeroVector);
            const float Damage=Game->Hero->GetCombatStats().Damage;
            for(int32 Step=0;Step<240&&Game->Hero->GetReleasedMeleeStrikeCount()==0;++Step)
            {Game->Hero->Tick(1.f/60.f);RogueUnboundAudit::AdvanceSprite(Game->Hero->Sprite,1.f/60.f);AdvanceEffects(1.f/60.f);}
            Check(Game->Hero->GetReleasedMeleeStrikeCount()==1&&Game->Hero->GetLastMeleeHitCount()==48,TEXT("One real released attack hits all forty-eight enemies: ")+FString::FromInt(Stage));
            for(const ARogueEnemy* Body:Crowd)Check(IsValid(Body)&&FMath::IsNearlyEqual(Body->Health,10000.f-Damage,.01f),
                TEXT("Full damage exactly once for crowd actor: ")+GetNameSafe(Body));
            const FName Source=URogueRunReport::WeaponSource(Game->Hero->GetActiveWeapon());
            Check(FMath::IsNearlyEqual(RogueUnboundAudit::Damage(Game,Source),double(Damage*48.f),.1),TEXT("All crowd damage uses actual basic-attack attribution: ")+Source.ToString());
            if(Stage==2)
            {
                const auto Normal=ARogueHero::GetMeleeProfile(Game->Hero->GetCombatStats(),1.f,ERogueWeapon::Sword);
                Check(FMath::IsNearlyEqual(Game->Hero->GetCurrentMeleeProfile().HalfAngleDegrees,Normal.HalfAngleDegrees+10.f,.001f),TEXT("Equipped Earthsplitter supplies its actual twenty-degree wider sweep"));
                auto* FX=ARogueVFXSystem::Get(Game,false);int32 Cracks=0;
                if(FX)for(const auto& Piece:FX->GetActiveSprites())if(Piece.VisualId==TEXT("Earthsplitter"))
                {
                    ++Cracks;
                    Check(Piece.Facing==ERogueVFXFacing::Ground&&Piece.Size.X<=Normal.Reach+.1f,TEXT("Earthsplitter fissure is grounded and within actual attack reach"));
                }
                Check(Cracks==5,TEXT("One crowded Earthsplitter attack uses exactly five sparse fractures"));
                Check(ARogueVFXSystem::EarthsplitterTexture()!=nullptr,TEXT("Original measured fracture animation is imported"));
                // Explicit overlap fixture: the real warning renderer stays above
                // the friendly giant swing; it adds no synthetic damage event.
                const auto* Warning=ARogueWarningSigil::Spawn(GetWorld(),Game->Hero->GetActorLocation()+FVector(100,0,0),130.f,3.f,FLinearColor::Red);
                Check(Warning&&Warning->HasImportedArt(),TEXT("Actual hostile warning art is present during the giant swing"));
                AdvanceEffects(.24f);bool Advanced=false;
                if(FX)for(const auto& Piece:FX->GetActiveSprites())Advanced|=Piece.VisualId==TEXT("Earthsplitter")&&Piece.Frame==2;
                Check(Advanced,TEXT("Fracture sheet reaches its measured full-length frame in the rendered scene"));
            }
            else AdvanceEffects(.035f);
        }
        else if(Stage==3||Stage==4)
        {
            AdvanceArmies(Game,6.f);CheckArmies(Game,Stage==4);
            Check(RogueUnboundAudit::Damage(Game,TEXT("Summon.AlphaPack"))>0.,TEXT("Real Alpha attacks deal attributed damage in army scene ")+FString::FromInt(Stage));
        }
        else if(Stage==11)
        {
            const FVector Origin=Game->Hero->GetActorLocation();
            Game->Hero->SetManualAim(true,Origin+FVector(1000,0,0));Game->Hero->SetMoveInput(FVector2D::ZeroVector);
            const float Damage=Game->Hero->GetCombatStats().Damage;
            for(int32 Step=0;Step<240&&Game->Hero->GetReleasedMeleeStrikeCount()==0;++Step)
            {Game->Hero->Tick(1.f/60.f);RogueUnboundAudit::AdvanceSprite(Game->Hero->Sprite,1.f/60.f);AdvanceEffects(1.f/60.f);}
            Check(Game->Hero->GetReleasedMeleeStrikeCount()==1&&Game->Hero->GetLastMeleeHitCount()==1,TEXT("The clear-ground scene uses one actual equipped sword release"));
            for(const ARogueEnemy* Body:Crowd)Check(IsValid(Body)&&FMath::IsNearlyEqual(Body->Health,10000.f-Damage,.01f),TEXT("Clear-ground presentation preserves exact basic attack damage"));
            AdvanceEffects(.24f);int32 FullCracks=0;
            if(auto* FX=ARogueVFXSystem::Get(Game,false))for(const auto& Piece:FX->GetActiveSprites())if(Piece.VisualId==TEXT("Earthsplitter"))
            {
                ++FullCracks;
                Check(Piece.Frame==2&&Piece.Facing==ERogueVFXFacing::Ground&&FMath::IsNearlyEqual(float(Piece.Size.X),Game->Hero->GetCurrentMeleeProfile().Reach,.1f),
                    TEXT("Open-ground capture shows the full authored crack frame at the real upgraded reach"));
            }
            Check(FullCracks==5,TEXT("All five open-ground fractures are rendered without crowd occlusion"));
            // Presentation-only framing fits the complete wide fan above the HUD.
            // It changes neither the range nor the live attack's damage calculation.
            PC->SetActorTickEnabled(false);
            const float FramingReach=Game->Hero->GetCurrentMeleeProfile().Reach;
            Game->Hero->Camera->SetOrthoWidth(FMath::Max(1800.f,FramingReach*4.2f));
            Game->Hero->Camera->SetRelativeLocation(FVector(FramingReach*.42f,1000.f+FramingReach*.22f,1732.f));
        }
        else if(IsValid(Elite))
        {
            const bool Warning=Stage%2==1;
            for(int32 Step=0;Step<600;++Step)
            {
                Game->RunTime+=1.f/60.f;Elite->Tick(1.f/60.f);RogueUnboundAudit::AdvanceSprite(Elite->Sprite,1.f/60.f);AdvanceEffects(1.f/60.f);
                const bool Reached=Warning?Elite->TelegraphRemaining>0.f:
                    Elite->Kind==4?Elite->GetEliteRecoveryRemaining()>0.f:Elite->GetEliteActiveRemaining()>0.f;
                if(Reached)break;
            }
            if(Warning)Check(Elite->TelegraphRemaining>0.f,TEXT("Elite enters its actual timed warning: ")+FString::FromInt(Elite->Kind));
            else
            {
                // One real active tick applies lane/rally effects after the warning release.
                Elite->Tick(1.f/60.f);RogueUnboundAudit::AdvanceSprite(Elite->Sprite,1.f/60.f);AdvanceEffects(1.f/60.f);
                if(Elite->Kind==4)Check(!Elite->IsShieldRaised()&&Elite->GetEliteRecoveryRemaining()>0.f,TEXT("Shield bash releases into an exposed recovery window"));
                if(Elite->Kind==10)Check(Elite->GetEliteActiveRemaining()>0.f&&Elite->GetEliteLaneCenters().Num()==2,TEXT("Controller keeps two captured active damage lanes"));
                if(Elite->Kind==11)
                {
                    bool Rallied=!Crowd.IsEmpty();for(const ARogueEnemy* Body:Crowd)Rallied&=IsValid(Body)&&Body->IsRallied();
                    Check(Elite->GetEliteActiveRemaining()>0.f&&Rallied,TEXT("Commander rally actually buffs nearby ordinary enemies"));
                    for(ARogueEnemy* Body:Game->Enemies)if(IsValid(Body))Body->SetActorTickEnabled(false);
                }
            }
            Check(Game->Hero->Health>0.f&&Game->Phase==ERoguePhase::Playing,TEXT("Elite presentation remains in a live combat phase"));
            AdvanceEffects(0.f);
        }
        bObserved=true;PreparedFrame=GFrameCounter;StageStarted=Elapsed;return;
    }
    static const TCHAR* Names[]={TEXT(""),TEXT("01-Spear-UnlimitedCrowd.png"),TEXT("02-Earthsplitter-UnlimitedCrowd.png"),
        TEXT("03-Alpha-And-Hades.png"),TEXT("04-Packwardens-Bond.png"),TEXT("05-Shield-Warning.png"),TEXT("06-Shield-Exposed.png"),
        TEXT("07-Controller-Warning.png"),TEXT("08-Controller-ActiveLanes.png"),TEXT("09-Commander-Warning.png"),TEXT("10-Commander-Rally.png"),TEXT("11-Earthsplitter-OpenGround.png")};
    if(Shot(Names[Stage]))Advance();
}
