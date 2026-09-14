#include "RogueChronicleValidationSubsystem.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RogueRunReport.h"
#include "RogueEncounterDirector.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueSettings.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "RogueVFX.h"
#include "RogueSpriteComponent.h"
#include "RogueValidationHelpers.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "CoreGlobals.h"
#include "UnrealClient.h"

namespace RogueChronicleAudit
{
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta")};
    FString Json(FString Value)
    {
        Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
        Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));
        Value.ReplaceInline(TEXT("\t"),TEXT("\\t"));return TEXT("\"")+Value+TEXT("\"");
    }
    double DamageFor(const URogueRunReport* Report,FName Id)
    {
        if(!Report) return 0.0;
        const auto* Entry=Report->GetSummary().Damage.FindByPredicate([Id](const FRogueDamageEntry& Row){return Row.SourceId==Id;});
        return Entry?Entry->Damage:0.0;
    }
}

bool URogueChronicleValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const TCHAR* Cmd=FCommandLine::Get();
    if(!Super::ShouldCreateSubsystem(Outer)||(!FParse::Param(Cmd,TEXT("RogueChronicleAudit"))&&!FParse::Param(Cmd,TEXT("RoguePursuitAudit"))&&!FParse::Param(Cmd,TEXT("RogueWayfarerAudit"))&&!FParse::Param(Cmd,TEXT("RoguePanAudit")))||!FApp::IsUnattended()) return false;
    for(const TCHAR* Other:{TEXT("RogueGearAudit"),TEXT("RogueTalentAudit"),TEXT("RogueRefinement"),TEXT("RogueUIPolish"),TEXT("RogueAscension"),TEXT("RogueSmoke"),TEXT("RogueBalance")})
        if(FParse::Param(Cmd,Other)) return false;
    return true;
}
bool URogueChronicleValidationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
void URogueChronicleValidationSubsystem::Check(bool bPassed,const FString& Name)
{
    if(const int32* Existing=CheckIndices.Find(Name))
    {
        if(!bPassed&&Checks[*Existing].StartsWith(TEXT("PASS ")))
        {Checks[*Existing]=TEXT("FAIL ")+Name;++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE CHRONICLE AUDIT FAIL: %s"),*Name);}
        return;
    }
    CheckIndices.Add(Name,Checks.Num());Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Name);
    if(!bPassed) ++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE CHRONICLE AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueChronicleValidationSubsystem::Settle() { PreparedFrame=GFrameCounter;StageTime=Elapsed; }
void URogueChronicleValidationSubsystem::Advance() { ++Stage;bActionReady=false;Settle(); }
bool URogueChronicleValidationSubsystem::Settled() const { return GFrameCounter>PreparedFrame+2&&Elapsed-StageTime>.25f; }
bool URogueChronicleValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name)) return Elapsed>=ShotHoldUntil;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) if(auto* H=Cast<ARogueHUD>(PC->GetHUD()))
    {
        Check(H->GetTextOverflowCount()==0,TEXT("Rendered text remains inside supplied bounds: ")+Name);
        Check(H->HasImportedFonts()&&H->HasChronicleArt(),TEXT("Imported HUD art and fonts ready: ")+Name);
        Check(FMath::IsNearlyEqual(H->ReadingScale,InterfaceScale),TEXT("Requested reading scale is active: ")+Name);
        const FVector2D End=H->UIOrigin+FVector2D(1440,900)*H->UIScale;
        int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
        Check(H->UIOrigin.X>=-.5f&&H->UIOrigin.Y>=-.5f&&End.X<=Width+.5f&&End.Y<=Height+.5f,
            TEXT("Logical HUD fits the actual viewport: ")+Name);
    }
    Shots.Add(Name);ShotHoldUntil=Elapsed+.4f;
    if(GEngine&&GEngine->GameViewport) FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
    return false;
}
bool URogueChronicleValidationSubsystem::Click(ARogueHUD* H,FName Name)
{
    const FHUDHitBox* Box=H->GetHitBoxWithName(Name);
    if(!Box) {Check(false,TEXT("Rendered summary control exists: ")+Name.ToString());return false;}
    FBox2D Bounds(ForceInit);
    for(float Y=20;Y<885;Y+=5) for(float X=20;X<1420;X+=5)
        if(Box->Contains(H->UIOrigin+FVector2D(X,Y)*H->UIScale)) Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid) {Check(false,TEXT("Summary control has a visible interior: ")+Name.ToString());return false;}
    const FVector2D Logical=Bounds.GetCenter(),Pixel=H->UIOrigin+Logical*H->UIScale;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(PC) PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));H->Pointer=Logical;
    const FHUDHitBox* Hit=H->GetHitBoxAtCoordinates(Pixel,true);
    const bool Correct=Hit&&Hit->GetName()==Name;
    const bool Dispatched=H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    Check(Correct&&Dispatched,TEXT("Actual screen-coordinate summary click: ")+Name.ToString());
    return Correct&&Dispatched;
}
void URogueChronicleValidationSubsystem::ProtectPlayerFiles()
{
    TArray<FString> Roots={FPaths::ProjectSavedDir()};
    FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());FPaths::NormalizeDirectoryName(Directory);
    for(int32 Depth=0;Depth<7;++Depth)
    {
        if(IFileManager::Get().FileExists(*(Directory/TEXT("ProjectRogue.uproject"))))
        {Roots.AddUnique(Directory/TEXT("Saved"));Roots.AddUnique(Directory/TEXT("Packaged/Windows/ProjectRogue/Saved"));break;}
        const FString Parent=FPaths::GetPath(Directory);if(Parent==Directory||Parent.IsEmpty()) break;Directory=Parent;
    }
    for(const FString& Root:Roots)
    for(const TCHAR* Relative:{TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),
        TEXT("SaveGames/ProjectRogue_Profile_02_v5_backup.sav"),TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
    {
        const FString Path=FPaths::ConvertRelativePathToFull(Root/Relative);
        if(ProtectedFiles.Contains(Path)||AbsentFiles.Contains(Path)) continue;
        if(!IFileManager::Get().FileExists(*Path)) {AbsentFiles.Add(Path);continue;}
        TArray<uint8> Bytes;const bool Read=FFileHelper::LoadFileToArray(Bytes,*Path);
        Check(Read,TEXT("Read-only player-file snapshot: ")+Path);if(Read) ProtectedFiles.Add(Path,MoveTemp(Bytes));
    }
}
void URogueChronicleValidationSubsystem::StartFixture(ARogueGameMode* G,FName CharacterId)
{
    if(G->Phase==ERoguePhase::Paused) G->TogglePause();
    if(G->Phase==ERoguePhase::Interacting) G->CancelWorldInteraction();
    if(G->Phase==ERoguePhase::Playing||G->Phase==ERoguePhase::ChoosingBoon) G->EndRun(false);
    if(G->Phase!=ERoguePhase::Preparation) G->ReturnToPreparation();
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
    Check(Profile->SelectCharacter(CharacterId),TEXT("Transient fixture selects ")+CharacterId.ToString());
    G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);
    if(G->Hero->Sprite) G->Hero->Sprite->SetComponentTickEnabled(true);
    if(G->Summons) G->Summons->SetComponentTickEnabled(false);
    Check(G->Phase==ERoguePhase::Playing&&G->RunReport&&!G->RunReport->IsFinished(),TEXT("Actual StartRun creates a fresh recording report: ")+CharacterId.ToString());
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Fixture character remains explicitly nonpersistent: ")+CharacterId.ToString());
}
void URogueChronicleValidationSubsystem::ClearCombatants(ARogueGameMode* G)
{
    if(auto* Effects=ARogueVFXSystem::Get(GetWorld(),false))
    {Effects->Reset();Effects->SetActorTickEnabled(true);}
    TArray<AActor*> Remove;
    for(TActorIterator<ARogueEnemy> It(GetWorld());It;++It) Remove.Add(*It);
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) Remove.Add(*It);
    for(TActorIterator<ARoguePickup> It(GetWorld());It;++It) Remove.Add(*It);
    for(TActorIterator<ARogueCombatEffect> It(GetWorld());It;++It) Remove.Add(*It);
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) Remove.Add(*It);
    for(AActor* Actor:Remove) Actor->Destroy();
    G->Enemies.Reset();G->Boss=nullptr;
    if(G->Summons) G->Summons->Reset();
}
void URogueChronicleValidationSubsystem::CheckSummary(ARogueGameMode* G,const FString& Context)
{
    if(!G->RunReport) {Check(false,Context+TEXT(": report exists"));return;}
    const auto& S=G->RunReport->GetSummary();
    double Total=0.0;TSet<FName> Sources;bool Valid=true;
    for(const auto& Row:S.Damage)
    {Total+=Row.Damage;Valid&=!Row.SourceId.IsNone()&&Row.Damage>0&&Row.Hits>0&&!Sources.Contains(Row.SourceId);Sources.Add(Row.SourceId);}
    Check(Valid&&FMath::Abs(Total-S.TotalDamage)<.01,Context+TEXT(": unique positive source rows sum to actual total damage"));
    Check(S.bComplete&&S.RunId==G->RunId&&S.Seed==G->RunSeed,Context+TEXT(": complete report preserves run identity and encounter seed"));
    Check(S.CharacterId==Profile->GetActiveCharacterId()&&S.Level==G->Level&&S.Kills==G->Kills,Context+TEXT(": summary uses the actual character, level and kill totals"));
    bool Recent=S.RecentHits.Num()<=12;for(const auto& Hit:S.RecentHits) Recent&=Hit.Time>=S.Duration-10.01f&&Hit.Time<=S.Duration+.01f&&Hit.Damage>0.f;
    Check(Recent,Context+TEXT(": recent damage is bounded to twelve hits in the final ten seconds"));
    Check(!G->RunReport->BuildReportText().IsEmpty(),Context+TEXT(": complete text report is available"));
}
void URogueChronicleValidationSubsystem::CheckActualAttribution(ARogueGameMode* G)
{
    ClearCombatants(G);
    const FVector Position=G->Hero->GetActorLocation()+FVector(150,0,0);
    ARogueEnemy* Target=G->SpawnEnemy(0,&Position);
    Check(IsValid(Target),TEXT("Attribution fixture spawns an actual enemy"));if(!Target) return;
    Target->SetActorTickEnabled(false);
    if(G->Hero->IsMeleeWeapon()) Target->Health=1.f; // Explicit overkill fixture; attack stats stay unchanged.
    const float HealthBefore=Target->Health;
    const FName WeaponSource=URogueRunReport::WeaponSource(G->Hero->GetActiveWeapon());
    ARogueProjectile* ShotActor=G->Hero->IsMeleeWeapon()?nullptr:ARogueProjectile::SpawnBounded(GetWorld(),Position-FVector(120,0,0));
    if(ShotActor)
    {
        ShotActor->SetActorTickEnabled(false);
        ShotActor->InitializeWeapon(FVector::ForwardVector,100000.f,0,G->Hero->GetActiveWeapon(),1.f,500.f);
        ShotActor->SetDamageSource(WeaponSource);
        ShotActor->Tick(.2f);
    }
    if(G->Hero->IsMeleeWeapon())
        for(int32 Step=0;Step<180&&!Target->bDead;++Step) G->Hero->Tick(1.f/60.f);
    Check((ShotActor||G->Hero->GetReleasedMeleeStrikeCount()>0)&&Target->bDead&&FMath::Abs(RogueChronicleAudit::DamageFor(G->RunReport,WeaponSource)-HealthBefore)<.01,
        TEXT("A real class primary attack credits actual health lost without overkill"));
    const double Total=G->RunReport->GetSummary().TotalDamage;const int32 Kills=G->Kills;
    Target->TakeHit(100000.f,false,0.f,false,WeaponSource);
    Check(G->Kills==Kills&&G->RunReport->GetSummary().TotalDamage==Total,TEXT("Repeated impact on a dead enemy cannot duplicate damage or kills"));
    for(int32 Choice=0;Choice<64&&G->Phase==ERoguePhase::ChoosingBoon;++Choice) G->ChooseBoon(0);
    Target=G->SpawnEnemy(0,&Position);
    if(Target)
    {
        Target->SetActorTickEnabled(false);const float Before=Target->Health;
        const FName Source=URogueRunReport::SummonSource(TEXT("AsphodelLegion"));
        Target->TakeHit(100000.f,false,0.f,true,Source);
        Check(Target->bDead&&G->Kills==Kills+1&&FMath::Abs(RogueChronicleAudit::DamageFor(G->RunReport,Source)-Before)<.01,
            TEXT("Summon-owned killing blow credits its formation and exactly one normal enemy reward"));
    }
    ClearCombatants(G);
    for(int32 Choice=0;Choice<64&&G->Phase==ERoguePhase::ChoosingBoon;++Choice) G->ChooseBoon(0);
    G->RunTime=12.f;
    const float HeroHealth=G->Hero->Health;
    G->Hero->ReceiveDamage(7.f,TEXT("Enemy.Shade.Contact"));
    Check(FMath::IsNearlyEqual(G->Hero->Health,HeroHealth-7.f)&&FMath::Abs(G->RunReport->GetSummary().DamageTaken-7.0)<.01,
        TEXT("Hero damage records actual incoming health loss and its attacker"));
    G->Hero->ReceiveDamage(999.f,TEXT("Enemy.Shade.Contact"));
    Check(FMath::Abs(G->RunReport->GetSummary().DamageTaken-7.0)<.01,TEXT("Invulnerable repeat contact records no phantom incoming damage"));
    G->Hero->Tick(.8f);G->RunTime=13.f;
    G->Hero->ReceiveDamage(100000.f,TEXT("Warden.GraveSeal"));
    Check(G->Phase==ERoguePhase::Defeat&&G->Hero->Health==0.f,TEXT("Actual fatal health loss finishes the run as defeat"));
    CheckSummary(G,TEXT("Actual projectile/contact fixture"));
    const auto& Summary=G->RunReport->GetSummary();
    Check(Summary.RecentHits.Num()==2&&Summary.RecentHits.Last().bFatal&&Summary.RecentHits.Last().SourceId==TEXT("Warden.GraveSeal")&&
        FMath::Abs(Summary.DamageTaken-HeroHealth)<.01,TEXT("Fatal attribution includes only remaining health and preserves the killing source"));
    const FString Report=G->RunReport->BuildReportText();const int32 Obols=Profile->Obols;
    G->RunReport->RecordDamage(TEXT("Effect.LateCallback"),100.f);G->EndRun(false);
    Check(Report==G->RunReport->BuildReportText()&&Profile->Obols==Obols,TEXT("Late callbacks and repeated EndRun cannot mutate a frozen report or reward twice"));
    FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("ActualAttribution.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
void URogueChronicleValidationSubsystem::PrepareSummary(ARogueGameMode* G,int32 CharacterIndex)
{
    StartFixture(G,RogueChronicleAudit::Characters[CharacterIndex]);G->EndRun(false);G->ReturnToPreparation();
    // This is an explicitly synthetic, legally equipped maximum-content UI
    // fixture. Its granted currency/levels are never described as earned play.
    Profile->Obols=100000;FRandomStream Random(32771+CharacterIndex);
    const FName Relic=CharacterIndex==0?TEXT("AegisOfDawn"):CharacterIndex==1?TEXT("HecatesJudgment"):TEXT("ArtemisLastLight");
    Profile->Inventory.Add(Profile->GenerateNamedItem(Random,35,Relic));Profile->EquipItem(Profile->Inventory.Num()-1,0);
    for(int32 Slot=1;Slot<URogueProgression::GetEquipmentSlotCount();++Slot)
    {
        for(int32 Attempt=0;Attempt<5000;++Attempt)
        {
            FRogueItem Item=Profile->GenerateItem(Random,35,ERogueRarity::Rare);
            if(int32(Item.Slot)!=(Slot==7?6:Slot)) continue;
            Profile->Inventory.Add(Item);Check(Profile->EquipItem(Profile->Inventory.Num()-1,Slot),TEXT("Summary fixture equips slot ")+FString::FromInt(Slot));break;
        }
    }
    for(int32 Purchase=0;Purchase<30;++Purchase)
    {
        bool Bought=false;
        for(int32 Index:Profile->GetActiveTalentIndices()) if(Profile->CanBuyTalent(Index)) {Bought=Profile->BuyTalent(Index);if(Bought) break;}
        if(!Bought) break;
    }
    G->StartRun();G->Hero->SetActorTickEnabled(false);if(G->Summons) G->Summons->SetComponentTickEnabled(false);
    G->Level=42;
    const auto& Powers=URogueDivinity::GetDefinitions();
    for(int32 Index=0;Index<Powers.Num();++Index)
    {
        // Use normal eligibility/rank limits, including prerequisite powers.
        for(int32 Rank=0;Rank<Powers[Index].MaxRank;++Rank)
        {
            if(!G->Divinity->IsEligible(Index)) break;
            G->Phase=ERoguePhase::ChoosingBoon;G->BoonChoices={Index};G->BoonChoiceRarities={ERogueRarity::Legendary};
            const bool Acquired=G->Divinity->AcquireChoice(0);G->Phase=ERoguePhase::Playing;if(!Acquired) break;
        }
    }
    G->Hero->RefreshStats();G->RunTime=CharacterIndex==2?488.f:942.f;
    for(int32 I=0;I<18;++I) G->CollectItem(Profile->GenerateItem(Random,26,ERogueRarity::Rare));
    // Fixed known contributions exercise every category and pagination. Their
    // input is declared synthetic; actual health-loss accounting is checked in
    // the separate real projectile/contact fixture above.
    G->RunReport->RecordDamage(URogueRunReport::WeaponSource(G->Hero->GetActiveWeapon()),123456.75f);
    for(int32 I=0;I<Powers.Num();++I) if(G->BoonRank(I)>0) G->RunReport->RecordDamage(URogueRunReport::PowerSource(Powers[I].Id),7200.f+I*13.25f);
    G->RunReport->RecordDamage(URogueRunReport::SummonSource(TEXT("AsphodelLegion")),67250.5f);
    G->RunReport->RecordDamage(URogueRunReport::SummonSource(TEXT("ShadesOfStyx")),57112.25f);
    G->RunReport->RecordDamage(URogueRunReport::EffectSource(TEXT("HecateHex")),2811.5f);
    for(int32 I=0;I<16;++I) G->RunReport->RecordIncoming(TEXT("Enemy.Archer.Volley"),2.f,G->RunTime-11.f+I*.7f,false);
    G->Kills=2345;G->RunObols=4321;
    if(CharacterIndex==0) G->Hero->ReceiveDamage(100000.f,TEXT("Warden.FerrymanWake"));
    else G->EndRun(CharacterIndex==1);
    CheckSummary(G,RogueChronicleAudit::Characters[CharacterIndex].ToString());
    const auto& S=G->RunReport->GetSummary();
    Check(S.Equipment.Num()==URogueProgression::GetEquipmentSlotCount()&&S.Loot.Num()>=18&&S.Powers.Num()>=40&&S.Talents.Num()>0,
        TEXT("Full detached build contains equipment, powers, talents and recovered loot: ")+S.CharacterId.ToString());
    Check(S.bVictory==(CharacterIndex==1)&&S.bAbandoned==(CharacterIndex==2),TEXT("Victory, defeat and retreat remain distinct outcomes: ")+S.CharacterId.ToString());
    FrozenReport=G->RunReport->BuildReportText();
    Check(FrozenReport.Contains(S.CharacterId.ToString())&&FrozenReport.Contains(S.RunId.ToString())&&FrozenReport.Contains(FString::FromInt(S.Seed)),
        TEXT("Copy report includes character, run ID and actual encounter seed: ")+S.CharacterId.ToString());
    const FString File=OutputFolder/(S.CharacterId.ToString()+TEXT("-SyntheticBuild.txt"));
    Check(FFileHelper::SaveStringToFile(FrozenReport,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("Synthetic report export saved: ")+S.CharacterId.ToString());
}
void URogueChronicleValidationSubsystem::Finish()
{
    if(bFinished) return;bFinished=true;
    if(bClipboardCaptured) {FPlatformApplicationMisc::ClipboardCopy(*OriginalClipboard);bClipboardCaptured=false;OriginalClipboard.Reset();}
    if(OutputFolder.IsEmpty()) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Chronicle");
    for(const auto& Pair:ProtectedFiles)
    {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file preserved byte-for-byte: ")+Pair.Key);}
    for(const FString& Path:AbsentFiles) Check(!IFileManager::Get().FileExists(*Path),TEXT("No player file was created: ")+Path);
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Every fixture and reward stayed in an explicitly transient profile"));
    for(const FString& Name:Shots)
        Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>1024&&IFileManager::Get().GetTimeStamp(*(OutputFolder/Name))>=StartedUtc,TEXT("Fresh rendered screenshot exists: ")+Name);
    FIntPoint View=FIntPoint::ZeroValue,Render=FIntPoint::ZeroValue;
    if(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport)
    {View=GEngine->GameViewport->Viewport->GetSizeXY();Render=GEngine->GameViewport->Viewport->GetRenderTargetTextureSizeXY();}
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"method\":\"Explicit synthetic encounter, damage and build fixtures using real runtime APIs and rendered hitbox dispatch. Health/time setup and seeded build contents are presentation/testing fixtures, not normal-rule progression or human playtesting. Clipboard content is checked then restored; no prior clipboard content is logged.\",\"passed\":%d,\"failures\":%d,\"elapsed_seconds\":%.3f,\"interface_scale\":%.2f,\"viewport\":[%d,%d],\"render_target\":[%d,%d],\"checks\":["),
        *RogueChronicleAudit::Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,Elapsed,InterfaceScale,View.X,View.Y,Render.X,Render.Y);
    for(int32 I=0;I<Checks.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueChronicleAudit::Json(Checks[I]);}
    Report+=TEXT("],\"screenshots\":[");for(int32 I=0;I<Shots.Num();++I) {if(I) Report+=TEXT(",");Report+=RogueChronicleAudit::Json(Shots[I]);}Report+=TEXT("]}");
    IFileManager::Get().MakeDirectory(*OutputFolder,true);
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE CHRONICLE AUDIT COMPLETE checks=%d failures=%d report_saved=%d"),Checks.Num(),Failures,Saved);
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueWayfarerAudit")))
        UE_LOG(LogTemp,Display,TEXT("ROGUE WAYFARER AUDIT COMPLETE checks=%d failures=%d report_saved=%d"),Checks.Num(),Failures,Saved);
    if(FParse::Param(FCommandLine::Get(),TEXT("RoguePanAudit")))
        UE_LOG(LogTemp,Display,TEXT("ROGUE PAN AUDIT COMPLETE checks=%d failures=%d report_saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}

void URogueChronicleValidationSubsystem::Tick(float Dt)
{
    if(bFinished) return;if(WallStart==0.0) WallStart=FPlatformTime::Seconds();Elapsed+=Dt;
    if(Elapsed>240.f||FPlatformTime::Seconds()-WallStart>300.0) {Check(false,TEXT("Bounded Chronicle audit timed out"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;if(!G||!G->Hero||!G->Progression||!H) return;
    if(PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(.016f);
    if(Stage>0&&!Settled()) return;
    if(Stage>0&&FParse::Param(FCommandLine::Get(),TEXT("RoguePanAudit"))) {TickPanAudit(Dt,G,H);return;}
    if(Stage>0&&FParse::Param(FCommandLine::Get(),TEXT("RogueWayfarerAudit"))) {TickWayfarer(Dt,G,H);return;}
    if(Stage>0&&FParse::Param(FCommandLine::Get(),TEXT("RoguePursuitAudit"))) {TickPursuit(Dt,G,H);return;}
    switch(Stage)
    {
    case 0:
        if(Elapsed<2.f) break;
        StartedUtc=FDateTime::UtcNow();OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Chronicle");
        if(FParse::Param(FCommandLine::Get(),TEXT("RoguePursuitAudit"))) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Pursuit");
        if(FParse::Param(FCommandLine::Get(),TEXT("RogueWayfarerAudit"))) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Wayfarer");
        if(FParse::Param(FCommandLine::Get(),TEXT("RoguePanAudit"))) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/Pan");
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueChronicleLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RoguePursuitLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueWayfarerLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        {FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RoguePanLabel="),Label)) OutputFolder/=FPaths::MakeValidFileName(Label);}
        IFileManager::Get().MakeDirectory(*OutputFolder,true);ProtectPlayerFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Unattended startup bypassed ordinary player save loading"));
        PC->SetActorTickEnabled(false);G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->bShowMouseCursor=true;
        FParse::Value(FCommandLine::Get(),TEXT("RogueChronicleScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        FParse::Value(FCommandLine::Get(),TEXT("RoguePursuitScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        FParse::Value(FCommandLine::Get(),TEXT("RogueWayfarerScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        FParse::Value(FCommandLine::Get(),TEXT("RoguePanScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>()) Settings->SetInterfaceScale(InterfaceScale);
        Advance();break;
    case 1:
    {
        StartFixture(G,TEXT("FallenHoplite"));CheckActualAttribution(G);
        // Exercise normal movement and class-specific dodge controls in a clear
        // synthetic lane, without adjusting the class's movement or stamina stats.
        for(FName CharacterId:RogueChronicleAudit::Characters)
        {
            StartFixture(G,CharacterId);FVector Start=FVector::ZeroVector;bool Found=false;
            for(int32 Y=-4;Y<=4&&!Found;++Y) for(int32 X=-4;X<=4&&!Found;++X)
            {
                const FVector Candidate(X*100.f,Y*100.f,0.f),End=Candidate+FVector(430,0,0);
                Found=ARogueArena::ResolveMovement(Candidate,Candidate,24.f,this).Equals(Candidate,.2f)&&
                    ARogueArena::ResolveMovement(Candidate,End,24.f,this).Equals(End,.2f);if(Found) Start=Candidate;
            }
            Check(Found,TEXT("Clear control-test lane found: ")+CharacterId.ToString());
            G->Hero->SetActorLocation(Start);G->Hero->SetMoveInput(FVector2D(1,0));
            const float Speed=G->Hero->GetCombatStats().MoveSpeed;G->Hero->Tick(1.f/60.f);
            Check(FMath::Abs(FVector::Dist2D(Start,G->Hero->GetActorLocation())-Speed/60.f)<.6f,TEXT("Unmodified class walking speed reaches actual movement: ")+CharacterId.ToString());
            const float Before=G->Hero->Stamina;const FVector DodgeStart=G->Hero->GetActorLocation();
            G->Hero->TryDodge();const float Paid=Before-G->Hero->Stamina;G->Hero->TryDodge();
            Check(G->Hero->IsDodging()&&Paid>0.f&&FMath::IsNearlyEqual(Before-G->Hero->Stamina,Paid),TEXT("Dodge responds once and cannot double-spend stamina: ")+CharacterId.ToString());
            for(int32 Step=0;Step<8;++Step) G->Hero->Tick(1.f/60.f);
            Check(FVector::Dist2D(DodgeStart,G->Hero->GetActorLocation())>120.f&&G->Hero->IsInvulnerable(),TEXT("Class dodge moves and preserves its defensive window: ")+CharacterId.ToString());
        }
        StartFixture(G,TEXT("FallenHoplite"));G->AnnouncementRemaining=0.f;
        Advance();break;
    }
    case 2:
        if(!Shot(TEXT("01-HUD-FullMeters.png"))) break;
        G->Hero->Health=G->Hero->Stats.MaxHealth*.23f;G->Hero->Stamina=G->Hero->Stats.MaxStamina*.31f;
        G->RunTime=619.f;G->Level=28;G->Experience=19;G->ExperienceForNext=62;
        G->Announce(TEXT("LOST PROCESSION • An oracle advances behind its escort"),10.f);
        Advance();break;
    case 3:
    {
        Check(!G->GetEncounterChapterName().IsEmpty()&&!G->GetEncounterBeatText().IsEmpty(),TEXT("Active encounter exposes readable chapter and pressure/recovery context"));
        if(!Shot(TEXT("02-HUD-LowMeters-Encounter.png"))) break;
        if(!bActionReady)
        {
        bool Repeatable=true;TSet<int32> Chapters;int32 RecoverySamples=0;
        for(int32 Time=0;Time<900;Time+=5)
        {
            const auto A=RogueEncounterDirector::Evaluate(float(Time),900.f,G->RunSeed),B=RogueEncounterDirector::Evaluate(float(Time),900.f,G->RunSeed);
            Repeatable&=A.Chapter==B.Chapter&&A.Formation==B.Formation&&A.bRecovery==B.bRecovery&&FMath::IsNearlyEqual(A.SpawnInterval,B.SpawnInterval);
            Chapters.Add(A.Chapter);if(A.bRecovery) ++RecoverySamples;
        }
        Check(Repeatable&&Chapters.Num()==6&&RecoverySamples>0,TEXT("Fifteen-minute timeline revisits six deterministic chapters with recovery windows"));
        G->Hero->ResetForRun();G->Hero->SetActorLocation(FVector::ZeroVector);ClearCombatants(G);
        G->RunTime=G->RunDuration-.05f;G->Tick(.1f);
        Check(IsValid(G->Boss)&&G->Boss->Kind==5,TEXT("Actual encounter scheduler spawns the Warden at the run deadline"));
        if(!IsValid(G->Boss)) {Finish();break;}
        const FVector Arrival=G->Boss->GetActorLocation();
        Check(G->Hero->IsPointInCombatView(Arrival,FMath::Max(65.f,G->Boss->CollisionRadius)),
            TEXT("Actual Warden arrival is inside the combat view before gallery relocation"));
        Check(FVector::Dist2D(G->Hero->GetActorLocation(),Arrival)>=G->GetWardenArrivalMinimumDistance()-.1f,
            TEXT("Actual Warden arrival preserves the camera-scaled minimum separation"));
        Check(G->Boss->GetWardenRecoveryRemaining()>=2.39f&&G->Boss->TelegraphRemaining<=0.f,
            TEXT("Actual Warden arrival grants the complete 2.4-second opening"));
        Check(ARogueArena::ResolveMovement(Arrival,Arrival,G->Boss->CollisionRadius+6.f,this).Equals(Arrival,.5f),
            TEXT("Actual Warden arrival fits terrain at its full collision radius"));
        for(ARogueEnemy* Enemy:G->Enemies) if(IsValid(Enemy)) Enemy->SetActorTickEnabled(false);
        bActionReady=true;Settle();break;
        }
        if(!Shot(TEXT("02b-Warden-ActualArrival.png"))) break;
        G->Boss->SetActorLocation(FVector(240,0,0));BossPhase=1;Advance();break;
    }
    case 4:
    {
        auto* Boss=G->Boss.Get();if(!IsValid(Boss)) {Check(false,TEXT("Warden remains available for phase gallery"));Finish();break;}
        if(!bActionReady)
        {
            G->Hero->SetActorLocation(FVector::ZeroVector);G->Hero->Health=G->Hero->Stats.MaxHealth;
            Boss->SetActorLocation(FVector(240,0,0));Boss->Health=Boss->MaxHealth*(BossPhase==1?1.f:BossPhase==2?.60f:.30f);
            const int32 DesiredAttack=BossPhase==2?2:0;
            for(int32 Step=0;Step<800;++Step)
            {
                if(Boss->GetWardenPhase()==BossPhase&&Boss->TelegraphRemaining>0.f&&Boss->GetWardenAttackId()==DesiredAttack) break;
                if(Boss->TelegraphRemaining>0.f&&Boss->GetWardenAttackId()!=DesiredAttack)
                {
                    // Advance an earlier pattern with the hero safely outside
                    // its captured geometry; all phases use their real state machine.
                    G->Hero->SetActorLocation(FVector(-1200,-1200,0));Boss->Tick(Boss->TelegraphRemaining+.01f);
                    G->Hero->SetActorLocation(FVector::ZeroVector);Boss->SetActorLocation(FVector(240,0,0));
                    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) It->Destroy();
                }
                else Boss->Tick(.05f);
            }
            Check(Boss->GetWardenPhase()==BossPhase&&Boss->TelegraphRemaining>0.f&&Boss->GetWardenAttackId()==DesiredAttack,
                FString::Printf(TEXT("Actual phase %d reaches its intended warning pattern"),BossPhase));
            const float Before=G->Hero->Health;Boss->Tick(.05f);
            Check(FMath::IsNearlyEqual(G->Hero->Health,Before)&&Boss->TelegraphRemaining>0.f,
                FString::Printf(TEXT("Phase %d anticipation does not apply early damage"),BossPhase));
            for(TActorIterator<ARogueCombatEffect> It(GetWorld());It;++It) It->SetActorTickEnabled(false);
            for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) It->SetActorTickEnabled(false);
            bActionReady=true;Settle();break;
        }
        if(!Shot(FString::Printf(TEXT("03-Warden-Phase%d-Warning.png"),BossPhase))) break;
        const float Remaining=Boss->TelegraphRemaining;const FVector Captured=Boss->TelegraphTarget;
        G->Phase=ERoguePhase::Paused;Boss->Tick(.5f);
        Check(FMath::IsNearlyEqual(Boss->TelegraphRemaining,Remaining)&&Boss->TelegraphTarget.Equals(Captured),
            FString::Printf(TEXT("Phase %d warning time and captured target freeze while paused"),BossPhase));
        G->Phase=ERoguePhase::Playing;G->Hero->SetActorLocation(FVector(-1200,-1200,0));Boss->Tick(Remaining+.01f);
        Check(Boss->GetWardenRecoveryRemaining()>1.f&&Boss->TelegraphRemaining<=0.f,
            FString::Printf(TEXT("Phase %d release creates a visible retaliation opening"),BossPhase));
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) It->Destroy();
        G->Hero->SetActorLocation(FVector::ZeroVector);
        if(++BossPhase<=3) {bActionReady=false;Settle();break;}
        const int32 BeforeKills=G->Kills;Boss->TakeHit(10000000.f,false,0.f,false,TEXT("Weapon.Spear"));
        Check(G->bVictoryPending,TEXT("Warden death begins the safe final crystal collection window"));
        Check(RogueValidation::DrainVictoryCollection(G),TEXT("Final crystal and normal boon choices finish before victory"));
        Check(G->Phase==ERoguePhase::Victory&&G->Kills==BeforeKills+1&&G->RunLoot.Num()>0,TEXT("Actual Warden death ends in victory and secures the boss loot"));
        CheckSummary(G,TEXT("Three-phase synthetic Warden encounter"));Advance();break;
    }
    case 5:
        if(!Shot(TEXT("04-Warden-ActualVictory.png"))) break;
        StartFixture(G,TEXT("Hecate"));
        for(FName Id:{FName(TEXT("AsphodelLegion")),FName(TEXT("ShadesOfStyx"))})
        {
            const int32 Index=URogueDivinity::FindPower(Id);G->Phase=ERoguePhase::ChoosingBoon;
            G->BoonChoices={Index};G->BoonChoiceRarities={ERogueRarity::Common};
            Check(G->Divinity->AcquireChoice(0),TEXT("Army fixture acquires eligible foundation through its real API: ")+Id.ToString());G->Phase=ERoguePhase::Playing;
        }
        G->Hero->RefreshStats();G->Divinity->Tick(.1f);G->Summons->TickComponent(.1f,LEVELTICK_All,nullptr);
        for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)) Ally->SetActorTickEnabled(false);
        for(int32 I=0;I<6;++I)
        {const FVector Location(170.f+(I%3)*80.f,-110.f+(I/3)*140.f,0.f);if(auto* Enemy=G->SpawnEnemy(0,&Location)) Enemy->SetActorTickEnabled(false);}
        Advance();break;
    case 6:
        if(!bActionReady)
        {
            for(int32 Step=0;Step<80;++Step)
            {
                for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)) Ally->Tick(.05f);
                for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) if(!It->IsActorBeingDestroyed()) {It->SetActorTickEnabled(false);It->Tick(.05f);}
            }
            const auto Army=G->Summons->GetSnapshot();
            Check(Army.ActiveCount>0&&Army.Warriors>0&&Army.Ghosts>0&&Army.ActiveCount<=Army.Capacity,TEXT("Real mixed Hades formations coexist within shared capacity"));
            Check(RogueChronicleAudit::DamageFor(G->RunReport,TEXT("Summon.AsphodelLegion"))>0.0||RogueChronicleAudit::DamageFor(G->RunReport,TEXT("Summon.ShadesOfStyx"))>0.0,
                TEXT("Actual ally AI attacks reach summon damage attribution"));
            G->AnnouncementRemaining=0.f;bActionReady=true;Settle();break;
        }
        if(!Shot(TEXT("05-Hecate-MixedArmy-HUD.png"))) break;
        G->EndRun(false);Character=0;Advance();break;
    case 7:
        PrepareSummary(G,Character);SummaryTab=SummaryPage=0;Advance();break;
    case 8:
    {
        const FString Prefix=RogueChronicleAudit::Characters[Character].ToString();
        if(!bActionReady)
        {Click(H,FName(*FString::Printf(TEXT("ResultsTab%d"),SummaryTab)));bActionReady=true;SummaryPage=0;Settle();break;}
        Check(H->ResultsTab==SummaryTab&&H->ResultsPage==SummaryPage,Prefix+FString::Printf(TEXT(": selected tab %d page %d is the rendered state"),SummaryTab,SummaryPage));
        const FString Name=Prefix+FString::Printf(TEXT("-Tab%d-Page%02d.png"),SummaryTab,SummaryPage+1);
        if(!Shot(Name)) break;
        Check(G->RunReport->BuildReportText()==FrozenReport,Prefix+TEXT(": browsing summary pages does not mutate the frozen build"));
        if(H->GetHitBoxWithName(TEXT("ResultsNext")))
        {
            if(SummaryPage>=63) {Check(false,Prefix+TEXT(": summary pagination terminates within 64 pages per tab"));Finish();break;}
            Click(H,TEXT("ResultsNext"));++SummaryPage;Settle();break;
        }
        if(SummaryPage>0)
        {
            const int32 Before=H->ResultsPage;Click(H,TEXT("ResultsPrev"));
            Check(H->ResultsPage==Before-1,Prefix+FString::Printf(TEXT(": previous page routes on tab %d"),SummaryTab));
        }
        if(++SummaryTab<3) {bActionReady=false;Settle();break;}
        Advance();break;
    }
    case 9:
        if(!bActionReady)
        {
            FPlatformApplicationMisc::ClipboardPaste(OriginalClipboard);bClipboardCaptured=true;
            Click(H,TEXT("CopyRunReport"));FString Copied;FPlatformApplicationMisc::ClipboardPaste(Copied);
            Check(Copied==FrozenReport&&H->bReportCopied,TEXT("Copy control exports exact complete detached report: ")+RogueChronicleAudit::Characters[Character].ToString());
            FPlatformApplicationMisc::ClipboardCopy(*OriginalClipboard);OriginalClipboard.Reset();bClipboardCaptured=false;
            bActionReady=true;Settle();break;
        }
        if(!Shot(RogueChronicleAudit::Characters[Character].ToString()+TEXT("-ReportCopied.png"))) break;
        Advance();break;
    case 10:
    {
        const FString Prefix=RogueChronicleAudit::Characters[Character].ToString();const int32 Obols=Profile->Obols;
        G->EndRun(true);G->RunReport->RecordDamage(TEXT("Effect.LateCallback"),1000000.f);
        Check(G->RunReport->BuildReportText()==FrozenReport&&Profile->Obols==Obols,Prefix+TEXT(": repeated completion cannot change report or reward"));
        Click(H,TEXT("Return"));
        if(!Profile->Inventory.IsEmpty()) Profile->Inventory[0].Name=TEXT("Synthetic later inventory mutation");
        Profile->SelectCharacter(RogueChronicleAudit::Characters[(Character+1)%3]);
        Check(G->Phase==ERoguePhase::Preparation&&G->RunReport->BuildReportText()==FrozenReport,Prefix+TEXT(": returning and changing loadout preserves the completed build snapshot"));
        if(++Character<3) {Stage=7;bActionReady=false;Settle();} else Advance();
        break;
    }
    case 11:Finish();break;
    }
}
