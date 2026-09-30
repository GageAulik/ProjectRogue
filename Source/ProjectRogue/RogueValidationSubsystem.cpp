#include "RogueValidationSubsystem.h"
#include "RogueValidationHelpers.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueArena.h"
#include "RogueSettings.h"
#include "RogueExpedition.h"
#include "RoguePickup.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldInteraction.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#include "RHI.h"

bool URogueValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer) && FParse::Param(FCommandLine::Get(),TEXT("RogueSmoke"));
}
bool URogueValidationSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType==EWorldType::Game || WorldType==EWorldType::PIE;
}
void URogueValidationSubsystem::Check(bool bPassed,const FString& Name)
{
    Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Name);
    Failures+=bPassed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE SMOKE %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueValidationSubsystem::Shot(const FString& Name)
{
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Validation");
    IFileManager::Get().MakeDirectory(*Folder,true);
    if(GEngine && GEngine->GameViewport)
        FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
}
void URogueValidationSubsystem::Finish()
{
    FrameTimes.Sort();
    double Sum=0; for(float Frame:FrameTimes) Sum+=Frame;
    const double Mean=FrameTimes.Num()?Sum/FrameTimes.Num():0;
    const float P95=FrameTimes.Num()?FrameTimes[FMath::Clamp(FMath::FloorToInt(FrameTimes.Num()*.95f),0,FrameTimes.Num()-1)]:0;
    FString Report=FString::Printf(TEXT("ProjectRogue scripted smoke validation\nFailures: %d\nCPU: %s\nGPU: %s\nSampled frames: %d\nCrowd range: %d-%d\nMean frame: %.3f ms (%.1f FPS)\n95th percentile frame: %.3f ms\n\nThis is a scripted stress sample with automated movement, replenished health, forced upgrade coverage and an accelerated boss transition. It does not establish normal-run balance.\n\n"),Failures,*FPlatformMisc::GetCPUBrand(),*GRHIAdapterName,FrameTimes.Num(),MinimumCrowd,MaximumCrowd,Mean,Mean>0?1000./Mean:0,P95);
    for(const FString& Entry:Checks) Report+=Entry+TEXT("\n");
    if(GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
    {
        const FIntPoint ViewSize=GEngine->GameViewport->Viewport->GetSizeXY();
        const FIntPoint RenderSize=GEngine->GameViewport->Viewport->GetRenderTargetTextureSizeXY();
        Report+=FString::Printf(TEXT("\nViewport resolution: %d x %d\nRender target resolution: %d x %d\n"),ViewSize.X,ViewSize.Y,RenderSize.X,RenderSize.Y);
    }
    FFileHelper::SaveStringToFile(Report,*(FPaths::ProjectSavedDir()/TEXT("Validation/SmokeReport.txt")));
    UE_LOG(LogTemp,Display,TEXT("ROGUE SMOKE COMPLETE failures=%d mean_ms=%.3f p95_ms=%.3f max_enemies=%d"),Failures,Mean,P95,MaximumCrowd);
    FPlatformMisc::RequestExitWithStatus(false,Failures?1:0);
}

void URogueValidationSubsystem::SetupAnimationInspection(int32 WeaponIndex)
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Game || !Game->Hero || !Game->Progression) return;
    if(Game->Phase==ERoguePhase::Paused) Game->TogglePause();
    if(Game->Phase==ERoguePhase::Playing) Game->EndRun(false);
    Game->ReturnToPreparation();
    Game->Progression->EquipItem(WeaponIndex);
    Game->StartRun();
    Game->Hero->SetMoveInput(FVector2D::ZeroVector);
    Game->Hero->SetActorLocation(FVector(0,160,0));
    const FVector Positions[]={FVector(260,-130,0),FVector(0,-130,0),FVector(-260,-130,0)};
    const int32 Kinds[]={5,10,11};
    for(int32 I=0;I<3;++I) if(auto* Enemy=Game->SpawnEnemy(Kinds[I],&Positions[I]))
    {
        Enemy->Sprite->PlayAnimation(ERogueAnimationState::Attack,true,1.f);
        Enemy->Sprite->AdvanceAnimation(.501f);
    }
    Game->Hero->Sprite->PlayAnimation(ERogueAnimationState::Attack,true,1.f);
    Game->Hero->Sprite->AdvanceAnimation(WeaponIndex==0?.251f:.501f);
    Game->TogglePause();
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=false;
}
void URogueValidationSubsystem::Tick(float DeltaTime)
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Game || !Game->Hero || !Game->Progression) return;
    Elapsed+=DeltaTime;
    const double Now=FPlatformTime::Seconds();
    const float FrameMs=LastFrame>0?float((Now-LastFrame)*1000.):0;
    LastFrame=Now;
    auto* Hero=Game->Hero.Get();
    auto* Profile=Game->Progression.Get();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>();
    ARogueArena* Arena=nullptr;
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It) { Arena=*It; break; }
    if(Stage>=16 && Stage<25) Hero->Health=Hero->Stats.MaxHealth;
    if(Elapsed>7 && Stage<10)
    {
        Hero->Health=Hero->Stats.MaxHealth; // Only the test driver replenishes health.
        const float Angle=Elapsed*.30f;
        const FVector2D Target(650*FMath::Cos(Angle),500*FMath::Sin(Angle));
        const FVector P=Hero->GetActorLocation();
        Hero->SetMoveInput((Target-FVector2D(P.X,P.Y)).GetSafeNormal());
        if(Elapsed-LastDodge>4 && Game->Phase==ERoguePhase::Playing) { Hero->TryDodge(); LastDodge=Elapsed; }
    }
    if(Game->Phase==ERoguePhase::ChoosingBoon && Elapsed>16)
    {
        ChoiceWait+=DeltaTime;
        if(ChoiceWait>.25f) { Game->ChooseBoon(0); ChoiceWait=0; }
    }
    if(Stage==0 && Elapsed>3)
    {
        Check(Game->Phase==ERoguePhase::Preparation,TEXT("Preparation screen reached"));
        Check(Hero->Sprite!=nullptr,TEXT("Hero sprite component exists"));
        Check(Game->bInSanctuary && !Game->bSanctuaryMenuOpen,TEXT("Fresh game opens in walkable sanctuary"));
        Check(Hero->Camera && FMath::IsNearlyEqual(Hero->Camera->OrthoWidth,1030.f),TEXT("Default camera uses closer zoom"));
        Check(Profile->Inventory.Num()==3,TEXT("Three starter weapon choices available"));
        StartInventory=Profile->Inventory.Num(); StartObols=Profile->Obols;
        Shot(TEXT("01-Sanctuary.png")); Stage=1;
    }
    if(Stage==1 && Elapsed>6)
    {
        Game->StartRun();
        MovementStart=Hero->GetActorLocation();
        Check(Game->Phase==ERoguePhase::Playing,TEXT("Start enters active combat"));
        const float Health=Hero->Health;
        Hero->ReceiveDamage(8);
        Check(Hero->Health<Health,TEXT("Damage reduces health"));
        const float Stamina=Hero->Stamina;
        Hero->TryDodge();
        Check(Hero->Stamina<Stamina && Hero->IsDodging(),TEXT("Dodge spends stamina and grants dodge state"));
        Stage=2;
    }
    if(Stage==2 && Elapsed>12)
    {
        Check(FVector::Dist2D(MovementStart,Hero->GetActorLocation())>100,TEXT("Movement changes position"));
        Game->AddExperience(FMath::CeilToInt(Game->ExperienceForNext/.75));
        Check(Game->Phase==ERoguePhase::ChoosingBoon && Game->BoonChoices.Num()>0,TEXT("Experience opens eligible upgrade choices"));
        Stage=3;
    }
    if(Stage==3 && Elapsed>14) { Shot(TEXT("02-DivineChoice.png")); Stage=4; }
    if(Stage==4 && Elapsed>18)
    {
        Game->TogglePause();
        Check(Game->Phase==ERoguePhase::Paused,TEXT("Pause stops active run"));
        Shot(TEXT("03-Pause.png")); Stage=5;
    }
    if(Stage==5 && Elapsed>20)
    {
        Game->TogglePause();
        Check(Game->Phase==ERoguePhase::Playing,TEXT("Resume restores active run"));
        Game->CollectItem(Profile->GenerateItem(Game->RunRandom,3));
        Game->BoonRanks.Init(2,12); Hero->RefreshStats();
        for(int32 Kind=0;Kind<12;++Kind)
        {
            if(Kind==5) continue;
            const FVector Location=Hero->GetActorLocation()+FVector(-420+(Kind%6)*145,-190+(Kind/6)*350,0);
            auto* Enemy=Game->SpawnEnemy(Kind,&Location);
            Check(Enemy && Enemy->Kind==Kind,FString::Printf(TEXT("Enemy archetype %d spawns"),Kind));
        }
        Stage=6;
    }
    if(Stage==6 && Elapsed>23 && Elapsed<46 && Game->Phase==ERoguePhase::Playing)
    {
        if(Elapsed-LastFill>1.f)
        {
            while(Game->Enemies.Num()<Game->MaximumEnemies)
            {
                const int32 Kind=Game->Enemies.Num()%12;
                if(!Game->SpawnEnemy(Kind==5?0:Kind)) break;
            }
            LastFill=Elapsed;
        }
        MaximumCrowd=FMath::Max(MaximumCrowd,Game->Enemies.Num());
        MinimumCrowd=FMath::Min(MinimumCrowd,Game->Enemies.Num());
        if(Elapsed>27 && FrameMs>0) FrameTimes.Add(FrameMs);
    }
    if(Stage==6 && Elapsed>33 && Elapsed<33.1f) Shot(TEXT("04-Crowd.png"));
    if(Stage==6 && Elapsed>46)
    {
        Check(Game->Kills>0,TEXT("Automatic attacks kill enemies"));
        Check(Game->RunLoot.Num()>0,TEXT("Equipment collected during run"));
        Game->RunTime=Game->RunDuration-1.f; Stage=7;
    }
    if(Stage==7 && Elapsed>51)
    {
        Check(IsValid(Game->Boss),TEXT("Final boss arrives at run deadline"));
        if(Game->Boss)
        {
            Hero->SetActorLocation(Game->Boss->GetActorLocation()+FVector(0,250,0));
            Hero->SetMoveInput(FVector2D::ZeroVector);
        }
        Shot(TEXT("05-Boss.png")); Stage=8;
    }
    if(Stage==8 && Elapsed>55)
    {
        if(Game->Boss) Game->Boss->TakeHit(1000000.f,false);
        Check(RogueValidation::DrainVictoryCollection(Game),TEXT("Boss crystal and ordinary choices complete victory"));
        Check(Profile->Inventory.Num()>StartInventory && Profile->Obols>StartObols,TEXT("Victory awards inventory and currency"));
        const int32 Obols=Profile->Obols,Items=Profile->Inventory.Num();
        Game->EndRun(true);
        Check(Obols==Profile->Obols && Items==Profile->Inventory.Num(),TEXT("Repeated end-run does not duplicate rewards"));
        Shot(TEXT("06-Victory.png")); Stage=9;
    }
    if(Stage==9 && Elapsed>59)
    {
        Game->ReturnToPreparation();
        Game->OpenSanctuaryMenu(1);
        Check(Game->bInSanctuary && Arena && Arena->bSanctuary,TEXT("Returning after victory restores sanctuary"));
        if(Profile->Inventory.Num()>1) Check(Profile->EquipItem(Profile->Inventory.Num()-1),TEXT("Recovered gear equips between runs"));
        Stage=10;
    }
    if(Stage==10 && Elapsed>61) { Shot(TEXT("07-Inventory.png")); Stage=11; }
    if(Stage==11 && Elapsed>62) { Game->OpenSanctuaryMenu(2); Stage=12; }
    if(Stage==12 && Elapsed>63)
    {
        Check(Profile->BuyTalent(0),TEXT("Earned currency buys permanent talent"));
        Shot(TEXT("08-Talents.png")); Stage=13;
    }
    if(Stage==13 && Elapsed>65)
    {
        Game->StartRun();
        bool bReset=Game->Level==1 && Game->RunLoot.IsEmpty();
        for(int32 Rank:Game->BoonRanks) bReset &= Rank==0;
        Check(bReset,TEXT("New run clears temporary upgrades and rewards"));
        Hero->ReceiveDamage(100000.f);
        Check(Game->Phase==ERoguePhase::Defeat,TEXT("Lethal damage enters defeat"));
        Stage=14;
    }
    if(Stage==14 && Elapsed>67) { Shot(TEXT("09-Defeat.png")); Stage=15; }
    if(Stage==15 && Elapsed>70)
    {
        Game->ReturnToPreparation();
        Check(Profile->EquipItem(1),TEXT("Starting bow equips"));
        Game->StartRun();
        Check(Hero->GetActiveWeapon()==ERogueWeapon::Bow,TEXT("Bow attack profile active"));
        for(int32 I=0;I<8;++I) { const FVector P(260+(I%3)*50,-130+(I/3)*90,0); Game->SpawnEnemy(0,&P); }
        Stage=16;
    }
    if(Stage==16 && Elapsed>74) { Shot(TEXT("10-Bow.png")); Stage=17; }
    if(Stage==17 && Elapsed>76)
    {
        if(Game->Phase==ERoguePhase::ChoosingBoon) Game->ChooseBoon(0);
        Game->EndRun(false); Game->ReturnToPreparation();
        Check(Profile->EquipItem(2),TEXT("Starting staff equips"));
        Game->StartRun();
        Check(Hero->GetActiveWeapon()==ERogueWeapon::Staff,TEXT("Staff attack profile active"));
        for(int32 I=0;I<8;++I) { const FVector P(260+(I%3)*25,-90+(I/3)*35,0); Game->SpawnEnemy(1,&P); }
        Stage=18;
    }
    if(Stage==18 && Elapsed>80) { Shot(TEXT("11-Staff.png")); Stage=19; }
    if(Stage==19 && Elapsed>82)
    {
        Hero->SetMoveInput(FVector2D::ZeroVector);
        Hero->SetActorLocation(FVector(38*ARogueArena::ChunkSize,-20*ARogueArena::ChunkSize,0));
        Stage=20;
    }
    if(Stage==20 && Elapsed>86)
    {
        Check(Arena && Arena->GetActiveChunkCount()==25,TEXT("Long travel retains a bounded 25 terrain chunks"));
        Check(Arena && Arena->RebaseCount>0 && Hero->GetActorLocation().Size2D()<24576,TEXT("Long travel rebases local coordinates"));
        Check(Arena && Arena->GetLogicalChunk(Hero->GetActorLocation())==FIntPoint(38,-20),TEXT("Rebasing preserves logical terrain location"));
        Shot(TEXT("12-EndlessRiver.png")); Stage=21;
    }
    if(Stage==21 && Elapsed>89)
    {
        Game->EndRun(false); Game->ReturnToPreparation(); Game->OpenSanctuaryMenu(3);
        if(Settings) { Settings->SetCameraWidth(760); Settings->SetInterfaceScale(1.35f); }
        Stage=22;
    }
    if(Stage==22 && Elapsed>91)
    {
        Check(Hero->Camera && FMath::IsNearlyEqual(Hero->Camera->OrthoWidth,760.f),TEXT("Adjustable zoom changes active camera"));
        Shot(TEXT("13-ViewingSettings.png")); Stage=23;
    }
    if(Stage==23 && Elapsed>93) { Game->OpenSanctuaryMenu(1); Shot(TEXT("14-InventoryLargeText.png")); Stage=24; }
    if(Stage==24 && Elapsed>95) { Game->OpenSanctuaryMenu(2); Shot(TEXT("15-TalentsLargeText.png")); Stage=25; }
    if(Stage==25 && Elapsed>97)
    {
        Check(!Profile->SalvageItem(2),TEXT("Equipped staff protected from salvage"));
        if(Settings) { Settings->SetCameraWidth(1030); Settings->SetInterfaceScale(1.f); }
        Game->CloseSanctuaryMenu();
        Check(Game->bInSanctuary && !Game->bSanctuaryMenuOpen,TEXT("Menus close back to safe sanctuary walking"));
        Shot(TEXT("16-ReturnSanctuary.png")); Stage=26;
    }
    if(Stage==26 && Elapsed>99)
    {
        if(Settings) Settings->SetInterfaceScale(1.35f);
        Game->StartRun(); Game->TogglePause(); Stage=27;
    }
    if(Stage==27 && Elapsed>101) { Shot(TEXT("17-PauseLargeText.png")); Stage=28; }
    if(Stage==28 && Elapsed>103)
    {
        if(HUD) HUD->NotifyHitBoxClick(TEXT("PauseSettings"));
        Stage=29;
    }
    if(Stage==29 && Elapsed>105) { Shot(TEXT("18-PauseSettingsLargeText.png")); Stage=30; }
    if(Stage==30 && Elapsed>107)
    {
        if(HUD) HUD->ClosePauseSettings();
        Game->TogglePause();
        Hero->SetMoveInput(FVector2D::ZeroVector);
        Hero->Health=Hero->Stats.MaxHealth;
        for(int32 I=0;I<24;++I)
        {
            const float A=float(I)*2*PI/24;
            Game->SpawnExperience(Hero->GetActorLocation()+FVector(FMath::Cos(A),FMath::Sin(A),0)*340.f,1);
        }
        Game->Expedition->RefreshPresentation();
        auto* Heart=GetWorld()->SpawnActor<ARoguePickup>(Hero->GetActorLocation()+FVector(-160,-90,0),FRotator::ZeroRotator);
        Heart->InitializeHeart();
        auto* Magnet=GetWorld()->SpawnActor<ARoguePickup>(Hero->GetActorLocation()+FVector(170,100,0),FRotator::ZeroRotator);
        Magnet->InitializeMagnet();
        Game->SpawnEquipmentPickup(Hero->GetActorLocation()+FVector(300,-160,0),Profile->GenerateItem(Game->RunRandom,3));
        Check(Hero->Sprite->GetAnimationProfile()!=nullptr,TEXT("Hero resolves an actual frame animation profile"));
        Check(URogueProgression::GetTalents().Num()>=60,TEXT("Permanent graph contains at least 60 talents"));
        Stage=31;
    }
    if(Stage==31 && Elapsed>109) { Shot(TEXT("19-LargerPickups.png")); Stage=32; }
    if(Stage==32 && Elapsed>111)
    {
        for(int32 I=0;I<400;++I) Game->SpawnExperience(FVector(150000+I*100,90000,0),1);
        MagnetShardsBefore=Game->Expedition->GetCollectedShardCount();
        MagnetAudioBefore=FRogueAudio::GetXPDiagnostics(Game).RequestedEvents;
        Check(Game->Expedition->ActivateMagnet()>=400,TEXT("Global magnet includes hundreds of distant shards"));
        Stage=33;
    }
    if(Stage==33 && Elapsed>111.10f) { Shot(TEXT("20-MagnetFlight.png")); Stage=34; }
    if(Stage==34 && Elapsed>124)
    {
        Check(Game->Expedition->GetCollectedShardCount()>=MagnetShardsBefore+400,TEXT("Distant magnet shards physically arrive across level choices"));
        const FRogueXPDiagnostics Audio=FRogueAudio::GetXPDiagnostics(Game);
        Check(Audio.RequestedEvents>=MagnetAudioBefore+400&&Audio.CompletedEvents+Audio.DiscardedEvents>=MagnetAudioBefore+400&&Audio.QueuedBytes==0,
            TEXT("Every distant shard requests immediate playback without building a deferred audio backlog"));
        if(Game->Phase==ERoguePhase::ChoosingBoon) Game->ChooseBoon(0);
        Hero->Health=Hero->Stats.MaxHealth;
        ERogueWorldSite Kind; FVector Position;
        URogueExpedition::DescribeSite(FIntPoint::ZeroValue,Kind,Position);
        Hero->SetActorLocation(Position);
        if(Arena) Arena->RefreshStreaming(Position,true);
        Game->Expedition->RefreshPresentation(); Game->InteractWorld();
        Check(Game->HasRunInteractionChoice(),TEXT("Treasure encounter opens its reward panel"));
        Stage=35;
    }
    if(Stage==35 && Elapsed>126) { Shot(TEXT("21-Reliquary.png")); Stage=36; }
    if(Stage==36 && Elapsed>129)
    {
        Game->ChooseWorldInteraction(0);
        ERogueWorldSite Kind; FVector Position; URogueExpedition::DescribeSite(FIntPoint(1,0),Kind,Position);
        Position+=FVector(1536,0,0); Hero->SetActorLocation(Position);
        if(Arena) Arena->RefreshStreaming(Position,true);
        Game->Expedition->RefreshPresentation(); Game->InteractWorld(); Stage=37;
    }
    if(Stage==37 && Elapsed>131) { Shot(TEXT("22-DivineShrine.png")); Stage=38; }
    if(Stage==38 && Elapsed>134)
    {
        Game->ChooseWorldInteraction(2);
        ERogueWorldSite Kind; FVector Position; URogueExpedition::DescribeSite(FIntPoint(0,1),Kind,Position);
        Position+=FVector(0,1536,0); Hero->SetActorLocation(Position); Hero->Health=Hero->Stats.MaxHealth;
        if(Arena) Arena->RefreshStreaming(Position,true);
        Game->Expedition->RefreshPresentation(); Game->InteractWorld(); Stage=39;
    }
    if(Stage==39 && Elapsed>136) { Shot(TEXT("23-BloodOath.png")); Stage=40; }
    if(Stage==40 && Elapsed>139)
    {
        Game->CancelWorldInteraction();
        if(Game->Phase==ERoguePhase::ChoosingBoon) Game->ChooseBoon(0);
        Game->EndRun(false); Game->ReturnToPreparation(); Game->OpenSanctuaryMenu(2);
        if(HUD) HUD->NotifyHitBoxClick(TEXT("TreeFit")); Stage=41;
    }
    if(Stage==41 && Elapsed>141) { Shot(TEXT("24-TalentOverview.png")); Stage=42; }
    if(Stage==42 && Elapsed>143)
    {
        if(HUD) { HUD->NotifyHitBoxClick(TEXT("Branch1")); HUD->NotifyHitBoxClick(TEXT("TreeNext")); HUD->NotifyHitBoxClick(TEXT("TreeFocus")); }
        Stage=43;
    }
    if(Stage==43 && Elapsed>145) { Shot(TEXT("25-TalentFocus.png")); Stage=44; }
    if(Stage==44 && Elapsed>147) { SetupAnimationInspection(0); Stage=45; }
    if(Stage==45 && Elapsed>149)
    {
        Shot(TEXT("26-SpearAnticipation.png")); Stage=46;
    }
    if(Stage==46 && Elapsed>150) { Hero->Sprite->AdvanceAnimation(.25f); Stage=47; }
    if(Stage==47 && Elapsed>151) { Shot(TEXT("27-SpearRelease.png")); Stage=48; }
    if(Stage==48 && Elapsed>153) { SetupAnimationInspection(1); Stage=49; }
    if(Stage==49 && Elapsed>155) { Shot(TEXT("28-BowRelease.png")); Stage=50; }
    if(Stage==50 && Elapsed>157) { SetupAnimationInspection(2); Stage=51; }
    if(Stage==51 && Elapsed>159) { Shot(TEXT("29-StaffRelease.png")); Stage=52; }
    if(Stage==52 && Elapsed>161)
    {
        Game->TogglePause(); Game->EndRun(false); Game->ReturnToPreparation();
        if(HUD) HUD->bShowHUD=true;
        Settings->SetInterfaceScale(1.f); Game->OpenSanctuaryMenu(4); Stage=53;
    }
    if(Stage==53 && Elapsed>163) { Shot(TEXT("30-CharacterSelection.png")); Stage=54; }
    if(Stage==54 && Elapsed>165)
    {
        if(HUD) HUD->NotifyHitBoxClick(TEXT("Character_Hecate"));
        Check(Profile->GetActiveCharacterId()==TEXT("Hecate"),TEXT("Character menu selects the spellcaster"));
        Check(Profile->Inventory.Num()==3 && Hero->Stats.MaxHealth==80.f,TEXT("Spellcaster starts with distinct fresh progression and health"));
        Stage=55;
    }
    if(Stage==55 && Elapsed>167) { Shot(TEXT("31-HecateSelected.png")); Stage=56; }
    if(Stage==56 && Elapsed>169)
    {
        Game->StartRun(); MovementStart=Hero->GetActorLocation(); Hero->SetMoveInput(FVector2D(.6f,.8f));
        for(int32 I=0;I<6;++I) {const FVector P=Hero->GetActorLocation()+FVector(300,-200+I*85,0);Game->SpawnEnemy(I%2?1:0,&P);}
        Stage=57;
    }
    if(Stage>=57 && Stage<59) Hero->Health=Hero->Stats.MaxHealth;
    if(Stage==57 && Elapsed>172)
    {
        const float BeforeStamina=Hero->Stamina;
        const FVector Before=Hero->GetActorLocation(); Hero->TryDodge();
        Check(Hero->Stamina<BeforeStamina && FVector::Dist2D(Before,Hero->GetActorLocation())>200.f,TEXT("Spellcaster dodge spends stamina and blinks"));
        Check(FVector::Dist2D(MovementStart,Hero->GetActorLocation())>100.f,TEXT("Spellcaster moves in a real run"));
        Shot(TEXT("32-HecateCombat.png")); Stage=58;
    }
    if(Stage==58 && Elapsed>174)
    {
        while(Game->Phase==ERoguePhase::ChoosingBoon) Game->ChooseBoon(0);
        if(Game->Phase==ERoguePhase::Playing) Game->TogglePause();
        if(HUD) HUD->bShowHUD=false;
        Hero->Sprite->PlayAnimation(ERogueAnimationState::Move,true,1.f); Hero->Sprite->AdvanceAnimation(.251f); Stage=59;
    }
    if(Stage==59 && Elapsed>176) { Shot(TEXT("33-HecateMove.png")); Stage=60; }
    if(Stage==60 && Elapsed>178)
    { Hero->Sprite->AdvanceAnimation(.5f); Shot(TEXT("34-HecateMoveAlternate.png")); Stage=61; }
    if(Stage==61 && Elapsed>180)
    { Hero->Sprite->PlayAnimation(ERogueAnimationState::Attack,true,1.f); Hero->Sprite->AdvanceAnimation(.501f); Stage=62; }
    if(Stage==62 && Elapsed>182) { Shot(TEXT("35-HecateCast.png")); Stage=63; }
    if(Stage==63 && Elapsed>184)
    {
        Game->TogglePause(); Game->EndRun(false); Game->ReturnToPreparation(); Profile->SelectCharacter(TEXT("FallenHoplite")); Hero->ResetForRun();
        if(HUD) HUD->bShowHUD=true;
        for(const auto& Named:URogueProgression::GetNamedWeapons())
        { const FRogueItem Item=Profile->GenerateNamedItem(Game->RunRandom,8,Named.Id); Profile->Inventory.Add(Item); RelicSmokeItem=Item.Id; }
        Profile->Obols=2000; // Deliberate transient UI test funds; normal-rule balance uses a separate driver.
        const int32 Index=Profile->FindItemIndex(RelicSmokeItem); Profile->SetItemFavorite(Index,true); Profile->SetItemLocked(Index,true);
        Game->OpenSanctuaryMenu(1); if(HUD) HUD->SelectInventoryItem(RelicSmokeItem);
        Check(!Profile->CanSalvageItem(Index),TEXT("Protected named equipment cannot be salvaged")); Stage=64;
    }
    if(Stage==64 && Elapsed>186) { Shot(TEXT("36-NamedEquipment.png")); Stage=65; }
    if(Stage==65 && Elapsed>188)
    {
        if(HUD) { HUD->NotifyHitBoxClick(TEXT("LockItem")); HUD->NotifyHitBoxClick(TEXT("GoForge")); HUD->NotifyHitBoxClick(TEXT("Affix0")); }
        const int32 Index=Profile->FindItemIndex(RelicSmokeItem); RelicSmokeCost=Profile->GetRerollCost(Index); RelicSmokeObols=Profile->Obols;
        Check(HUD && HUD->GetPreparationTab()==5 && HUD->GetSelectedCraftAffix()==0,TEXT("Equipment opens the selected modifier in the forge")); Stage=66;
    }
    if(Stage==66 && Elapsed>190) { Shot(TEXT("37-ForgeOptions.png")); Stage=67; }
    if(Stage==67 && Elapsed>192)
    {
        if(HUD) HUD->NotifyHitBoxClick(TEXT("BeginReroll"));
        RelicSmokeTransaction=Profile->GetPendingReroll().TransactionId;
        Check(Profile->HasPendingReroll() && Profile->Obols==RelicSmokeObols-RelicSmokeCost,TEXT("Forge charges the disclosed price and presents old/new choice"));
        Game->StartRun();
        Check(Game->Phase==ERoguePhase::Preparation && HUD && HUD->GetPreparationTab()==5,TEXT("Pending crafting choice prevents a descent and returns to forge")); Stage=68;
    }
    if(Stage==68 && Elapsed>194) { Shot(TEXT("38-ForgeChoice.png")); Stage=69; }
    if(Stage==69 && Elapsed>196) { Settings->SetInterfaceScale(1.35f); Stage=70; }
    if(Stage==70 && Elapsed>198) { Shot(TEXT("39-ForgeChoiceLargeText.png")); Stage=71; }
    if(Stage==71 && Elapsed>200)
    {
        if(HUD) HUD->NotifyHitBoxClick(TEXT("AcceptNewRoll"));
        const int32 Index=Profile->FindItemIndex(RelicSmokeItem);
        Check(!Profile->HasPendingReroll() && Profile->Inventory[Index].RerollSlot==0 && Profile->Inventory[Index].RerollCount==1,TEXT("Accepting crafted modifier retains item identity and chosen slot"));
        Check(!Profile->ResolveReroll(RelicSmokeTransaction,true),TEXT("A resolved crafting transaction cannot apply twice"));
        Check(Profile->GetRerollCost(Index)>RelicSmokeCost,TEXT("Repeat crafting shows an increased price"));
        if(HUD) {HUD->NotifyHitBoxClick(TEXT("BeginReroll"));HUD->NotifyHitBoxClick(TEXT("KeepOldRoll"));}
        Check(!Profile->HasPendingReroll() && Profile->Inventory[Index].RerollCount==2,TEXT("The same modifier can be rerolled again and the old result retained"));
        Stage=72;
    }
    if(Stage==72 && Elapsed>202)
    {
        Settings->SetInterfaceScale(1.f); Profile->EquipItem(Profile->FindItemIndex(RelicSmokeItem)); Game->StartRun();
        Check(!Profile->BeginReroll(Profile->FindItemIndex(RelicSmokeItem),0),TEXT("Crafting cannot spend currency during a run"));
        bool Found=false;
        for(int32 Y=-40;Y<=40 && !Found;++Y) for(int32 X=-40;X<=40 && !Found;++X)
        {
            ERogueWorldSite Kind; FVector Local;
            if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Local) && Kind==ERogueWorldSite::RelicGuardian)
            {
                Hero->SetActorLocation(FVector(X*1536.,Y*1536.,0)+Local); Arena->RebaseIfNeeded();
                Arena->RefreshStreaming(Hero->GetActorLocation(),true); Game->Expedition->RefreshPresentation();
                Game->InteractWorld(); RelicSmokeCenter=Hero->GetActorLocation(); Found=true;
            }
        }
        Check(Found && Game->HasRunInteractionChoice(),TEXT("Rare authored vault offers a disclosed guardian challenge")); Stage=73;
    }
    if(Stage==73 && Elapsed>204) { Shot(TEXT("40-VaultOffer.png")); Stage=74; }
    if(Stage==74 && Elapsed>206)
    { Game->ChooseWorldInteraction(0); Check(Game->Expedition->HasActiveEncounter(),TEXT("Vault starts with its own guardian objective")); Stage=75; }
    if(Stage>=75 && Stage<78) Hero->Health=Hero->Stats.MaxHealth;
    if(Stage==75 && Elapsed>208) { Shot(TEXT("41-VaultActive.png")); Stage=76; }
    if(Stage==76 && Elapsed>210)
    {
        while(Game->Phase==ERoguePhase::ChoosingBoon) Game->ChooseBoon(0);
        Hero->SetMoveInput(FVector2D::ZeroVector); Hero->SetActorLocation(RelicSmokeCenter+FVector(440,0,0));
        TArray<ARogueEnemy*> Guardians;
        for(ARogueEnemy* Enemy:Game->Enemies) if(Game->Expedition->IsEncounterEnemy(Enemy)) Guardians.Add(Enemy);
        for(ARogueEnemy* Enemy:Guardians) Enemy->TakeHit(1000000.f,false);
        Game->Expedition->Tick(.1f);
        Check(!Game->Expedition->HasActiveEncounter() && Game->Expedition->GetPendingRewardCount()==1,TEXT("Completed vault produces one persistent named weapon reward")); Stage=77;
    }
    if(Stage==77 && Elapsed>212) { Shot(TEXT("42-NamedWorldReward.png")); Stage=78; }
    if(Stage==78 && Elapsed>214)
    {
        while(Game->Phase==ERoguePhase::ChoosingBoon) Game->ChooseBoon(0);
        Game->EndRun(false); Game->ReturnToPreparation(); Game->StartRun(); Game->TogglePause();
        if(HUD) HUD->bShowHUD=false;
        Hero->Sprite->PlayAnimation(ERogueAnimationState::Move,true,1.f); Hero->Sprite->AdvanceAnimation(.251f); Stage=79;
    }
    if(Stage==79 && Elapsed>216) { Shot(TEXT("43-HopliteMove.png")); Stage=80; }
    if(Stage==80 && Elapsed>218) { Hero->Sprite->AdvanceAnimation(.5f); Stage=81; }
    if(Stage==81 && Elapsed>220) { Shot(TEXT("44-HopliteMoveAlternate.png")); Stage=82; }
    if(Stage==82 && Elapsed>222)
    {
        SetupAnimationInspection(0);
        Hero->Sprite->PlayAnimation(ERogueAnimationState::Move,true,1.f); Stage=83;
    }
    if(Stage==83 && Elapsed>224) { Shot(TEXT("45-HopliteSpearMove0.png")); Stage=84; }
    if(Stage==84 && Elapsed>226) { Hero->Sprite->AdvanceAnimation(.251f); Shot(TEXT("46-HopliteSpearMove1.png")); Stage=85; }
    if(Stage==85 && Elapsed>228) { Hero->Sprite->AdvanceAnimation(.25f); Shot(TEXT("47-HopliteSpearMove2.png")); Stage=86; }
    if(Stage==86 && Elapsed>230) { Hero->Sprite->AdvanceAnimation(.25f); Shot(TEXT("48-HopliteSpearMove3.png")); Stage=87; }
    if(Stage==87 && Elapsed>232)
    {
        Game->TogglePause(); Game->EndRun(false); Game->ReturnToPreparation();
        Profile->SelectCharacter(TEXT("Hecate")); Hero->ResetForRun();
        SetupAnimationInspection(0); // Hecate's starting staff is her first inventory entry.
        Hero->Sprite->PlayAnimation(ERogueAnimationState::Dodge,true,1.f); Hero->Sprite->AdvanceAnimation(.251f); Stage=88;
    }
    if(Stage==88 && Elapsed>234) { Shot(TEXT("49-HecateBlink1.png")); Stage=89; }
    if(Stage==89 && Elapsed>236) { Hero->Sprite->AdvanceAnimation(.25f); Shot(TEXT("50-HecateBlink2.png")); Stage=90; }
    if(Stage==90 && Elapsed>238) { Finish(); Stage=91; }
    if(Elapsed>265 && Stage<91) { Check(false,TEXT("Smoke run exceeded time budget")); Finish(); Stage=91; }
}
