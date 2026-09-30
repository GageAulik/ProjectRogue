#include "RogueAscensionValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueTalentTestHelpers.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RogueSettings.h"
#include "RogueDivinity.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RogueProjectile.h"
#include "RogueValidationHelpers.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueSpriteComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#include "RHI.h"

namespace RogueAscension
{
    FString JsonString(FString S)
    {
        S.ReplaceInline(TEXT("\\"),TEXT("\\\\")); S.ReplaceInline(TEXT("\""),TEXT("\\\""));
        S.ReplaceInline(TEXT("\r"),TEXT("\\r")); S.ReplaceInline(TEXT("\n"),TEXT("\\n"));
        return TEXT("\"")+S+TEXT("\"");
    }
}

bool URogueAscensionValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer) && FParse::Param(FCommandLine::Get(),TEXT("RogueAscension")) &&
        FParse::Param(FCommandLine::Get(),TEXT("unattended")) && !FParse::Param(FCommandLine::Get(),TEXT("RogueSmoke"));
}
bool URogueAscensionValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
FString URogueAscensionValidationSubsystem::Folder() const { return OutputFolder.IsEmpty()?FPaths::ProjectSavedDir()/TEXT("Validation/Ascension"):OutputFolder; }
void URogueAscensionValidationSubsystem::Check(bool Passed,const FString& Name)
{
    const FString Entry=FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name;
    if(Checks.Contains(Entry)) return;
    Checks.Add(Entry); if(!Passed) ++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE ASCENSION %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
bool URogueAscensionValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name)) return Elapsed>=ShotHoldUntil;
    ShotHoldUntil=Elapsed+.12f;
    IFileManager::Get().MakeDirectory(*Folder(),true); Shots.Add(Name);
    if(GEngine&&GEngine->GameViewport) FScreenshotRequest::RequestScreenshot(Folder()/Name,false,false,false,FIntRect(),true);
    return false; // Keep this panel alive until at least one rendered frame has captured it.
}
void URogueAscensionValidationSubsystem::CaptureProtectedFiles()
{
    const FString Roots[]={FPaths::ProjectSavedDir(),FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved")};
    for(const auto& Root:Roots)
    {
        for(const TCHAR* Slot:{TEXT("ProjectRogue_Profile_01.sav"),TEXT("ProjectRogue_Profile_02.sav")})
        {
            const FString Path=FPaths::ConvertRelativePathToFull(Root/TEXT("SaveGames")/Slot);
            if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path)) continue;
            if(IFileManager::Get().FileExists(*Path))
            {
                TArray<uint8> Data; const bool Read=FFileHelper::LoadFileToArray(Data,*Path);
                Check(Read,TEXT("Read-only snapshot of player file: ")+Path);
                if(Read) ProtectedFiles.Add(Path,MoveTemp(Data));
            }
            else AbsentFiles.Add(Path);
        }
    }
}
bool URogueAscensionValidationSubsystem::BuyPath(int32 Index)
{
    return RogueTalentFixtures::BuyThroughRank(TransientProfile,Index);
}

void URogueAscensionValidationSubsystem::ChooseCharacter(FName Id,FName First,FName Second)
{
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>(); if(!G||!TransientProfile) return;
    auto* PC=UGameplayStatics::GetPlayerController(this,0); auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    G->OpenSanctuaryMenu(4);
    if(H) H->NotifyHitBoxClick(FName(*(TEXT("Character_")+Id.ToString())));
    Check(TransientProfile->GetActiveCharacterId()==Id,TEXT("Native character selection: ")+Id.ToString());
    Check(TransientProfile->GetActiveTalentIndices().Num()==60,TEXT("Exactly60 active talent nodes: ")+Id.ToString());
    Check(BuyPath(TransientProfile->FindTalentIndex(First))&&BuyPath(TransientProfile->FindTalentIndex(Second)),TEXT("Legal prerequisite purchases reach two keystones: ")+Id.ToString());
    Check(TransientProfile->GetKeystoneAllocationCount()==2&&TransientProfile->GetTalentAllocationCount()<=30,TEXT("Allocation limits hold: ")+Id.ToString());
    Check(TransientProfile->EquipItem(0),TEXT("Native family starter equip: ")+Id.ToString());
    G->OpenSanctuaryMenu(2);
    if(H)
    {
        // Establish a valid selection before fitting. First draw otherwise replaces
        // the overview with its automatic initial focus after a character change.
        const TArray<int32> ActiveTalents=TransientProfile->GetActiveTalentIndices();
        if(!ActiveTalents.IsEmpty()) H->NotifyHitBoxClick(FName(*FString::Printf(TEXT("Talent%d"),ActiveTalents[0])));
        H->NotifyHitBoxClick(TEXT("TreeFit"));
    }
}
void URogueAscensionValidationSubsystem::SetPower(FName Id,int32 Rank,ERogueRarity Quality)
{
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>(); const int32 I=URogueDivinity::FindPower(Id);
    if(!G||!G->BoonRanks.IsValidIndex(I)||!G->BoonRarities.IsValidIndex(I)) { Check(false,TEXT("Power exists: ")+Id.ToString()); return; }
    G->BoonRanks[I]=FMath::Clamp(Rank,0,URogueDivinity::GetDefinitions()[I].MaxRank); G->BoonRarities[I]=Quality;
}
void URogueAscensionValidationSubsystem::SavePauseSnapshot()
{
    const auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>(); if(!G||!G->Hero) return;
    SavedRunTime=G->RunTime; SavedHeroPosition=G->Hero->GetActorLocation(); FrozenAllies.Reset();
    if(G->Summons) for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive()) FrozenAllies.Add(Ally,Ally->GetActorLocation());
}
bool URogueAscensionValidationSubsystem::IsPauseSnapshotUnchanged() const
{
    const auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>(); if(!G||!G->Hero) return false;
    if(!FMath::IsNearlyEqual(G->RunTime,SavedRunTime,.001f)||!G->Hero->GetActorLocation().Equals(SavedHeroPosition,.01f)) return false;
    for(const auto& Pair:FrozenAllies) if(!Pair.Key.IsValid()||!Pair.Key->IsActive()||!Pair.Key->GetActorLocation().Equals(Pair.Value,.01f)) return false;
    return true;
}

void URogueAscensionValidationSubsystem::Finish()
{
    if(bFinished) return; bFinished=true;
    for(const auto& Pair:ProtectedFiles)
    {
        TArray<uint8> Current;
        Check(FFileHelper::LoadFileToArray(Current,*Pair.Key)&&Current==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);
    }
    for(const FString& Path:AbsentFiles) Check(!IFileManager::Get().FileExists(*Path),TEXT("No new normal profile written: ")+Path);
    Check(TransientProfile&&!TransientProfile->IsPersistentProfile(),TEXT("Driver profile remained explicitly transient"));
    for(const FString& Name:Shots) Check(IFileManager::Get().FileSize(*(Folder()/Name))>1024,TEXT("Rendered screenshot saved: ")+Name);
    FrameTimes.Sort(); double Sum=0; for(float T:FrameTimes) Sum+=T;
    const double Mean=FrameTimes.IsEmpty()?0:Sum/FrameTimes.Num();
    const float P95=FrameTimes.IsEmpty()?0:FrameTimes[FMath::Clamp(FMath::FloorToInt(FrameTimes.Num()*.95f),0,FrameTimes.Num()-1)];
    FIntPoint View=FIntPoint::ZeroValue,Render=FIntPoint::ZeroValue;
    if(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport)
    { View=GEngine->GameViewport->Viewport->GetSizeXY(); Render=GEngine->GameViewport->Viewport->GetRenderTargetTextureSizeXY(); }
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Rendered feature smoke with test-only currency, powers, replenished health, synthetic crowd and accelerated boss. Not normal-rule balance or human playtesting.\",\"failures\":%d,\"passed\":%d,\"elapsed_seconds\":%.3f,\"interface_scale\":%.2f,\"viewport\":[%d,%d],\"render_target\":[%d,%d],\"cpu\":%s,\"gpu\":%s,\"frames\":%d,\"mean_ms\":%.3f,\"p95_ms\":%.3f,\"min_enemies\":%d,\"max_enemies\":%d,\"max_summons\":%d,\"max_projectiles\":%d,\"observed_primary_chain_jumps\":%d,\"checks\":["),
        *RogueAscension::JsonString(FDateTime::UtcNow().ToIso8601()),Failures,Checks.Num()-Failures,Elapsed,InterfaceScale,View.X,View.Y,Render.X,Render.Y,
        *RogueAscension::JsonString(FPlatformMisc::GetCPUBrand()),*RogueAscension::JsonString(GRHIAdapterName),FrameTimes.Num(),Mean,P95,MinimumEnemies==MAX_int32?0:MinimumEnemies,MaximumEnemies,MaximumSummons,MaximumProjectiles,MaximumChains);
    for(int32 I=0;I<Checks.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueAscension::JsonString(Checks[I]);}
    Report+=TEXT("],\"screenshots\":["); for(int32 I=0;I<Shots.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueAscension::JsonString(Shots[I]);} Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder()/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE ASCENSION COMPLETE checks=%d failures=%d report_saved=%d mean_ms=%.3f p95_ms=%.3f"),Checks.Num(),Failures,Saved,Mean,P95);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueAscensionValidationSubsystem::Tick(float Dt)
{
    if(bFinished) return;
    Elapsed+=Dt;
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!G||!G->Hero||!G->Progression||!G->Divinity||!G->Summons)
    { if(Elapsed>30) {Check(false,TEXT("Required gameplay systems initialized"));Finish();} return; }
    auto* Hero=G->Hero.Get(); auto* PC=UGameplayStatics::GetPlayerController(this,0); auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>();
    ARogueArena* Arena=nullptr; for(TActorIterator<ARogueArena> It(GetWorld());It;++It) {Arena=*It;break;}
    const double Now=FPlatformTime::Seconds(); const float FrameMs=LastFrame>0?float((Now-LastFrame)*1000):0;LastFrame=Now;
    if(Elapsed>155) {Check(false,TEXT("Driver finished within155seconds"));Finish();return;}
    if(G->Phase==ERoguePhase::ChoosingBoon&&!bHoldChoice&&!G->bRunOverviewOpen&&Elapsed-LastChoice>.2f)
    {G->ChooseBoon(0);LastChoice=Elapsed;}
    if(G->Phase==ERoguePhase::Playing) Hero->Health=Hero->Stats.MaxHealth;
    int32 Projectiles=0;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)
    {
        ++Projectiles;
        if(Stage>=10&&Stage<=11&&It->IsPrimaryProjectile()) MaximumChains=FMath::Max(MaximumChains,It->GetCompletedChainCount());
    }
    MaximumProjectiles=FMath::Max(MaximumProjectiles,Projectiles);
    MaximumSummons=FMath::Max(MaximumSummons,G->Summons->GetSnapshot().ActiveCount);
    if(bStress&&G->Phase==ERoguePhase::Playing)
    {
        Hero->SetMoveInput(FVector2D(FMath::Cos(Elapsed*.35f),FMath::Sin(Elapsed*.35f))*.55f);
        if(Elapsed-LastDodge>4) {Hero->TryDodge();LastDodge=Elapsed;}
        if(Elapsed-LastFill>.75f)
        {
            for(int32 N=0;N<180&&G->Enemies.Num()<G->MaximumEnemies;++N)
            {const int32 K=G->Enemies.Num()%12; if(!G->SpawnEnemy(K==5?0:K)) break;}
            LastFill=Elapsed;
        }
        MaximumEnemies=FMath::Max(MaximumEnemies,G->Enemies.Num()); MinimumEnemies=FMath::Min(MinimumEnemies,G->Enemies.Num());
        if(FrameMs>0) FrameTimes.Add(FrameMs);
        if(Elapsed>77&&!bStressShotOne) {Shot(TEXT("20-ArmiesCrowd.png"));bStressShotOne=true;}
        if(Elapsed>88&&!bStressShotTwo) {Shot(TEXT("21-CrowdPowers.png"));bStressShotTwo=true;}
        if(Elapsed>98&&!bStressShotThree) {Shot(TEXT("22-CrowdLate.png"));bStressShotThree=true;}
    }
    const auto Focus=[&](FName Id){if(H){H->NotifyHitBoxClick(FName(*FString::Printf(TEXT("Talent%d"),TransientProfile->FindTalentIndex(Id))));H->NotifyHitBoxClick(TEXT("TreeFocus"));}};
    const auto EnterChoice=[&](TArray<int32> Indices,TArray<ERogueRarity> Rarities){G->BoonChoices=MoveTemp(Indices);G->BoonChoiceRarities=MoveTemp(Rarities);G->Phase=ERoguePhase::ChoosingBoon;bHoldChoice=true;};
    switch(Stage)
    {
    case 0: if(Elapsed<2) break;
        OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Ascension");
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueAscensionLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        IFileManager::Get().MakeDirectory(*Folder(),true); CaptureProtectedFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Unattended launch disables normal-profile persistence"));
        TransientProfile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance()); G->Progression=TransientProfile;
        TransientProfile->Obols=30000; Hero->ResetForRun(); if(PC) PC->SetActorTickEnabled(false);
        FParse::Value(FCommandLine::Get(),TEXT("RogueAscensionScale="),InterfaceScale); InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(Settings) Settings->SetInterfaceScale(InterfaceScale);
        Check(H&&Hero->Sprite&&Arena,TEXT("Rendered HUD, hero sprite and terrain initialized"));
        Check(G->Phase==ERoguePhase::Preparation&&G->bInSanctuary,TEXT("Walkable sanctuary reached"));
        Check(TransientProfile->GetAvailableCharacters().Num()==3,TEXT("All three native heroes are available")); ++Stage; break;
    case 1: if(Elapsed<4) break; if(!Shot(TEXT("01-Sanctuary.png"))) break; G->OpenSanctuaryMenu(4); ++Stage; break;
    case 2: if(Elapsed<6) break; if(!Shot(TEXT("02-CharacterSelection.png"))) break; Check(H&&H->HasAllUIArt(),TEXT("All six imported UI art textures loaded")); ChooseCharacter(TEXT("FallenHoplite"),TEXT("Hoplite.PiercingJudgment"),TEXT("Hoplite.Counterthrust")); ++Stage; break;
    case 3: if(Elapsed<8) break; if(!Shot(TEXT("03-HopliteTree.png"))) break;Focus(TEXT("Hoplite.Counterthrust"));++Stage;break;
    case 4: if(Elapsed<10) break;if(!Shot(TEXT("04-HopliteKeystone.png"))) break;G->StartRun();
        for(int32 I=0;I<5;++I) {const FVector P(210+(I%2)*80,-140+(I/2)*100,0);if(auto* E=G->SpawnEnemy(0,&P)){E->Health=E->MaxHealth=10000;E->SetActorTickEnabled(false);}}
        Stage=40;break;
    case 40: if(Elapsed<13) break;if(!Shot(TEXT("04b-HopliteCombat.png"))) break;
        Check(Hero->GetActiveWeapon()==ERogueWeapon::Spear&&Hero->Sprite->GetAnimationProfile()!=nullptr,TEXT("Hoplite spear combat and animation profile are active"));
        G->EndRun(false);G->ReturnToPreparation();ChooseCharacter(TEXT("Hecate"),TEXT("Hecate.TwinRoads"),TEXT("Hecate.ArmyCommander"));Stage=5;break;
    case 5: if(Elapsed<12) break;if(!Shot(TEXT("05-HecateTree.png"))) break;Focus(TEXT("Hecate.ArmyCommander"));++Stage;break;
    case 6: if(Elapsed<14) break;if(!Shot(TEXT("06-HecateKeystone.png"))) break;ChooseCharacter(TEXT("Atalanta"),TEXT("Atalanta.HuntersRelay"),TEXT("Atalanta.Windrunner"));++Stage;break;
    case 7: if(Elapsed<16) break;if(!Shot(TEXT("07-AtalantaTree.png"))) break;Focus(TEXT("Atalanta.HuntersRelay"));++Stage;break;
    case 8: if(Elapsed<18) break;if(!Shot(TEXT("08-AtalantaKeystone.png"))) break;G->OpenSanctuaryMenu(1);if(H)H->SelectInventoryItem(TransientProfile->Equipped[0]);++Stage;break;
    case 9: if(Elapsed<20) break;if(!Shot(TEXT("09-AtalantaEquipment.png"))) break;G->StartRun();Hero->SetActorLocation(FVector(0,180,0));Hero->SetMoveInput(FVector2D::ZeroVector);++Stage;break;
    case 10: if(Elapsed<23) break;
        Check(Hero->GetActiveWeapon()==ERogueWeapon::Bow&&!Hero->IsMagicalPrimary(),TEXT("Atalanta uses the physical bow attack profile"));
        Check(TransientProfile->GetEquippedItem(ERogueSlot::Weapon)->Rarity==ERogueRarity::Common,TEXT("Ordinary chain demonstration uses a Common bow"));
        Check(Hero->Stats.ChainCount>0,TEXT("Permanent archer talents supply chain jumps without legendary gear"));
        for(int32 I=0;I<4;++I) {const FVector P=Hero->GetActorLocation()+FVector(180+(I%2)*140,-80-(I/2)*160,0);if(auto* E=G->SpawnEnemy(0,&P)){E->Health=E->MaxHealth=100000;E->SetActorTickEnabled(false);ChainTargets.Add(E);}}
        ++Stage;break;
    case 11: if(Elapsed<29) break;if(!Shot(TEXT("10-OrdinaryBowChains.png"))) break;Check(MaximumChains>0,TEXT("Live primary bow projectiles completed actual chain jumps"));
        G->ToggleRunOverview();SavePauseSnapshot();Check(G->bRunOverviewOpen&&G->Phase==ERoguePhase::Paused,TEXT("Tab overview pauses active combat"));++Stage;break;
    case 12: if(Elapsed<32) break;Check(IsPauseSnapshotUnchanged(),TEXT("Overview freezes run time and player position"));if(H)H->NotifyHitBoxClick(TEXT("OverviewTab2"));++Stage;break;
    case 13: if(Elapsed<34) break;if(!Shot(TEXT("11-RunTalentInspection.png"))) break;
        {const int32 Before=TransientProfile->GetTalentAllocationCount();if(H)H->NotifyHitBoxClick(TEXT("LearnTalent"));Check(TransientProfile->GetTalentAllocationCount()==Before,TEXT("Run talent inspection cannot spend permanent points"));}
        if(H)H->NotifyHitBoxClick(TEXT("OverviewTab1"));++Stage;break;
    case 14: if(Elapsed<36) break;if(!Shot(TEXT("12-RunEquipment.png"))) break;G->ToggleRunOverview();Check(G->Phase==ERoguePhase::Playing,TEXT("Overview restores active combat"));
        G->BoonRanks.Init(0,URogueProgression::GetBoons().Num());G->BoonRarities.Init(ERogueRarity::Common,URogueProgression::GetBoons().Num());G->Experience=0;G->Divinity->Reset();Hero->RefreshStats();
        EnterChoice({0,47,36},{ERogueRarity::Common,ERogueRarity::Magic,ERogueRarity::Rare});SavePauseSnapshot();++Stage;break;
    case 15: if(Elapsed<39) break;if(!Shot(TEXT("13-CommonMagicRareChoices.png"))) break;Check(IsPauseSnapshotUnchanged(),TEXT("Choosing a boon freezes world time"));G->ToggleRunOverview();++Stage;break;
    case 16: if(Elapsed<41) break;Check(G->bRunOverviewOpen&&G->Phase==ERoguePhase::Paused,TEXT("Overview opens over a pending boon choice"));G->ToggleRunOverview();
        Check(G->Phase==ERoguePhase::ChoosingBoon&&G->BoonChoices.Num()==3&&G->BoonChoices[2]==36,TEXT("Closing overview restores the exact boon offer"));G->ChooseBoon(0);
        Check(G->BoonRank(0)==1&&G->BoonRarities[0]==ERogueRarity::Common,TEXT("Native choice records rank and rarity separately"));
        EnterChoice({0,2,6},{ERogueRarity::Unique,ERogueRarity::Legendary,ERogueRarity::Rare});++Stage;break;
    case 17: if(Elapsed<44) break;if(!Shot(TEXT("14-UniqueLegendaryChoices.png"))) break;G->ChooseBoon(1);bHoldChoice=false;
        Check(G->BoonRank(2)==1&&G->BoonRarities[2]==ERogueRarity::Legendary,TEXT("Red quality is stored without becoming another power ID"));++Stage;break;
    case 18: if(Elapsed<46) break;
        {ERogueWorldSite Kind;FVector P;if(URogueExpedition::DescribeSite(FIntPoint::ZeroValue,Kind,P)){Hero->SetActorLocation(P);if(Arena)Arena->RefreshStreaming(P,true);G->Expedition->RefreshPresentation();G->InteractWorld();}}
        Check(G->Phase==ERoguePhase::Interacting&&G->HasRunInteractionChoice(),TEXT("A real world site opens its interaction choice"));InteractionTitle=G->GetRunInteractionTitle();SavePauseSnapshot();++Stage;break;
    case 19: if(Elapsed<48) break;if(!Shot(TEXT("15-WorldInteraction.png"))) break;G->ToggleRunOverview();++Stage;break;
    case 20: if(Elapsed<50) break;Check(IsPauseSnapshotUnchanged(),TEXT("World-interaction overview freezes time"));G->ToggleRunOverview();
        Check(G->Phase==ERoguePhase::Interacting&&G->GetRunInteractionTitle()==InteractionTitle&&G->HasRunInteractionChoice(),TEXT("Overview restores the same world choice"));G->CancelWorldInteraction();
        G->TogglePause();G->ToggleRunOverview();G->ToggleRunOverview();Check(G->Phase==ERoguePhase::Paused,TEXT("Overview also preserves an existing pause"));G->TogglePause();++Stage;break;
    case 21: if(Elapsed<52) break;G->EndRun(false);G->ReturnToPreparation();G->OpenSanctuaryMenu(4);if(H)H->NotifyHitBoxClick(TEXT("Character_Hecate"));G->StartRun();G->Level=15;
        SetPower(TEXT("AsphodelLegion"),3,ERogueRarity::Rare);SetPower(TEXT("ShadesOfStyx"),3,ERogueRarity::Unique);SetPower(TEXT("OssuaryArchers"),2,ERogueRarity::Rare);
        SetPower(TEXT("GraveCaptain"),1,ERogueRarity::Magic);SetPower(TEXT("GravePact"),2,ERogueRarity::Magic);SetPower(TEXT("SoulHarvest"),2,ERogueRarity::Unique);
        SetPower(TEXT("ArmyOfForgotten"),1,ERogueRarity::Legendary);SetPower(TEXT("ProcessionOfStyx"),1,ERogueRarity::Legendary);Hero->RefreshStats();
        for(int32 I=0;I<16;++I) {const FVector P=Hero->GetActorLocation()+FVector(320,0,0).RotateAngleAxis(I*22.5f,FVector::UpVector);G->SpawnEnemy(I%4,&P);}++Stage;break;
    case 22: if(Elapsed<57) break;
        {const auto S=G->Summons->GetSnapshot();Check(S.Warriors>0&&S.Ghosts>0&&S.Archers>0&&S.Captains>0,TEXT("Skeleton warriors, ghosts, archers and captain coexist"));Check(S.ActiveCount>24&&S.Capacity==S.ActiveCount&&S.PoolCount>=S.ActiveCount,TEXT("Expanded armies coexist beyond the former shared actor pool"));}
        Check(Hero->GetActiveWeapon()==ERogueWeapon::Staff&&Hero->IsMagicalPrimary(),TEXT("Hecate's magical staff profile is active"));if(!Shot(TEXT("16-HecateArmies.png"))) break;++Stage;break;
    case 23: if(Elapsed<59) break;G->ToggleRunOverview();if(H){H->NotifyHitBoxClick(TEXT("OverviewTab0"));H->NotifyHitBoxClick(TEXT("OverviewSchool6"));}SavePauseSnapshot();++Stage;break;
    case 24: if(Elapsed<61) break;if(!Shot(TEXT("17-HadesPowerDetails.png"))) break;if(H)H->NotifyHitBoxClick(TEXT("OverviewNext"));++Stage;break;
    case 25: if(Elapsed<63) break;if(!Shot(TEXT("18-HadesPowerDetailsPage2.png"))) break;if(H){H->NotifyHitBoxClick(TEXT("OverviewTab2"));H->NotifyHitBoxClick(TEXT("TreeFit"));}++Stage;break;
    case 26: if(Elapsed<65) break;if(!Shot(TEXT("19-HecateRunTree.png"))) break;Check(IsPauseSnapshotUnchanged(),TEXT("Maintained armies remain frozen throughout overview inspection"));G->ToggleRunOverview();
        EnterChoice({36,37,38},{ERogueRarity::Legendary,ERogueRarity::Legendary,ERogueRarity::Unique});++Stage;break;
    case 27: if(Elapsed<69) break;if(!Shot(TEXT("19b-HadesBoonCards.png"))) break;G->ChooseBoon(2);bHoldChoice=false;bStress=true;LastFill=0;++Stage;break;
    case 28: if(Elapsed<103) break;bStress=false;Hero->SetMoveInput(FVector2D::ZeroVector);
        Check(FrameTimes.Num()>100&&MaximumEnemies>=140,TEXT("Rendered stress sustained a measured large crowd"));
        Check(MaximumProjectiles<=384&&MaximumSummons>24,TEXT("Projectile safety remains bounded while the uncapped army stays expanded"));
        Check(G->Kills>0,TEXT("Ordinary combat attacks and armies defeated enemies"));
        if(Arena){RebaseBefore=Arena->RebaseCount;Hero->SetActorLocation(FVector(27000,0,0));}++Stage;break;
    case 29: if(Elapsed<108) break;
        Check(Arena&&Arena->RebaseCount>RebaseBefore&&Arena->GetActiveChunkCount()<=25,TEXT("Travel rebases the living battlefield with bounded terrain"));
        Check(G->Summons->GetSnapshot().ActiveCount>0,TEXT("Summoned allies survive world rebasing"));if(!Shot(TEXT("23-RebasedArmies.png"))) break;G->RunTime=G->RunDuration-.5f;++Stage;break;
    case 30: if(Elapsed<113) break;Check(IsValid(G->Boss)||G->Phase==ERoguePhase::Victory,TEXT("Warden arrives at the advanced test deadline"));
        if(IsValid(G->Boss))Hero->SetActorLocation(G->Boss->GetActorLocation()+FVector(0,260,0));if(!Shot(TEXT("24-Warden.png"))) break;++Stage;break;
    case 31: if(Elapsed<117) break;if(IsValid(G->Boss)&&!G->Boss->bDead)G->Boss->TakeHit(1000000,false);
        Check(RogueValidation::DrainVictoryCollection(G),TEXT("Warden crystal and ordinary choices complete the run"));RewardBank=TransientProfile->Obols;RewardInventory=TransientProfile->Inventory.Num();G->EndRun(true);
        Check(TransientProfile->Obols==RewardBank&&TransientProfile->Inventory.Num()==RewardInventory,TEXT("Repeated completion cannot duplicate rewards"));if(!Shot(TEXT("25-Victory.png"))) break;++Stage;break;
    case 32: if(Elapsed<121) break;G->ReturnToPreparation();Check(G->bInSanctuary&&G->Summons->GetSnapshot().ActiveCount==0,TEXT("Return clears armies and restores sanctuary"));
        {FRandomStream R(1827);const int32 I=TransientProfile->Inventory.Add(TransientProfile->GenerateNamedItem(R,6,TEXT("HecatesJudgment")));ForgeItem=TransientProfile->Inventory[I].Id;
        TransientProfile->SetItemFavorite(I,true);TransientProfile->Obols=10000;G->OpenSanctuaryMenu(5);if(H){H->SelectInventoryItem(ForgeItem);H->NotifyHitBoxClick(TEXT("Affix0"));}ForgePrice=TransientProfile->GetRerollCost(I);ForgeBank=TransientProfile->Obols;}
        ++Stage;break;
    case 33: if(Elapsed<124) break;if(!Shot(TEXT("26-ForgeQuote.png"))) break;
        {const int32 I=TransientProfile->FindItemIndex(ForgeItem);Check(TransientProfile->BeginReroll(I,0),TEXT("Favorite item can enter a native paid forge transaction"));ForgeTransaction=TransientProfile->GetPendingReroll().TransactionId;
        Check(TransientProfile->Obols==ForgeBank-ForgePrice,TEXT("Forge payment uses the displayed exact cost"));G->StartRun();Check(G->Phase==ERoguePhase::Preparation,TEXT("Pending forge choice prevents starting a run"));}
        ++Stage;break;
    case 34: if(Elapsed<128) break;if(!Shot(TEXT("27-ForgePendingChoice.png"))) break;Check(TransientProfile->ResolveReroll(ForgeTransaction,true),TEXT("Native forge accepts the persisted candidate"));
        Check(!TransientProfile->ResolveReroll(ForgeTransaction,true),TEXT("Repeated forge confirmation cannot resolve twice"));G->OpenSanctuaryMenu(3);++Stage;break;
    case 35: if(Elapsed<132) break;if(!Shot(TEXT("28-Settings.png"))) break;G->OpenSanctuaryMenu(4);++Stage;break;
    case 36: if(Elapsed<136) break;if(!Shot(TEXT("29-CharactersAfterRun.png"))) break;Check(TransientProfile->Save(),TEXT("Transient progression durability path remains usable"));++Stage;break;
    case 37: if(Elapsed<142) break;Finish();break;
    }
}
