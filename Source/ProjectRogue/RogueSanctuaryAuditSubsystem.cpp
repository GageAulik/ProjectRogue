#include "RogueSanctuaryAuditSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RoguePlayerController.h"
#include "RogueSettings.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
#include "RogueLobbyLayout.h"
#include "RogueWorldInteraction.h"
#include "RogueEnemy.h"
#include "RogueEncounterDirector.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShaderPrecompileMode.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

namespace
{
FString JsonQuote(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));
    return TEXT("\"")+Value+TEXT("\"");
}
}

bool URogueSanctuaryAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FParse::Param(FCommandLine::Get(),TEXT("RogueSanctuaryAudit"));}
bool URogueSanctuaryAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game;}
void URogueSanctuaryAuditSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{Super::Initialize(Collection);WallStarted=FPlatformTime::Seconds();ProtectPlayerFiles();}
void URogueSanctuaryAuditSubsystem::Check(bool Passed,const FString& Name)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE SANCTUARY %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void URogueSanctuaryAuditSubsystem::Next(int32 NewStage) {Stage=NewStage;StageTime=0;Shot=false;}
void URogueSanctuaryAuditSubsystem::ProtectPlayerFiles()
{
    OutputFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Sanctuary"));
    FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueSanctuaryLabel="),Label))OutputFolder/=FPaths::MakeValidFileName(Label);
    IFileManager::Get().MakeDirectory(*OutputFolder,true);
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved"))};
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Paths;IFileManager::Get().FindFilesRecursive(Paths,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const TCHAR* Relative:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {
            const FString Path=Root/Relative;if(IFileManager::Get().FileExists(*Path))Paths.Add(Path);else AbsentFiles.Add(Path);
        }
        for(const FString& Path:Paths)
        {
            TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Protected player file readable: ")+Path);
            ProtectedFiles.Add(Path,MoveTemp(Bytes));
        }
    }
}
void URogueSanctuaryAuditSubsystem::Screenshot(const FString& Name)
{
    if(Shot)return;Shot=true;StageTime=0;Shots.Add(Name);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(auto* H=Cast<ARogueHUD>(PC->GetHUD()))
        Check(H->GetTextOverflowCount()==0,TEXT("No text overflow: ")+Name);
    FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);
}

void URogueSanctuaryAuditSubsystem::Tick(float DeltaTime)
{
    if(Finished)return;
    Elapsed+=FMath::Max(0.f,DeltaTime);StageTime+=FMath::Max(0.f,DeltaTime);
    if(Elapsed>90.f||FPlatformTime::Seconds()-WallStarted>300.)
    {Check(false,TEXT("Sanctuary audit completed within its bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!PC||!H||!G->Hero||!G->Progression||!G->Divinity)return;
    auto* P=G->Progression.Get();auto* D=G->Divinity.Get();
    auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>();
    const auto Click=[&](const FString& Id){H->NotifyHitBoxClick(FName(*Id));};
    const auto Charges=[&](int32 R,int32 B,int32 L)
    {return D->GetChoiceCharges(TEXT("BlessingReroll"))==R&&D->GetChoiceCharges(TEXT("BlessingBanish"))==B&&D->GetChoiceCharges(TEXT("BlessingLock"))==L;};
    const auto LockedExact=[&]()
    {
        const int32 Slot=G->BoonChoices.IndexOfByKey(LockedPower);
        return Slot!=INDEX_NONE&&D->IsChoiceLocked(Slot)&&D->GetOfferedRank(Slot)==LockedRank&&
            G->BoonChoiceRarities.IsValidIndex(Slot)&&G->BoonChoiceRarities[Slot]==LockedRarity;
    };
    const auto OpenLevel=[&]()
    {G->Experience=0;G->Phase=ERoguePhase::Playing;G->AddExperience(FMath::CeilToInt(G->ExperienceForNext/.75));};
    if(!Ready)
    {
        Check(!P->IsPersistentProfile(),TEXT("Audit uses a transient profile before changing state"));
        if(P->IsPersistentProfile()){Finish();return;}
        Check(G->Phase==ERoguePhase::Preparation&&G->bInSanctuary&&!G->bArtPreview,TEXT("Normal production sanctuary is active"));
        Check(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_HostileWarning.M_HostileWarning"))!=nullptr,
            TEXT("Hostile warning material is loaded before menu captures and timed combat frames"));
        Check(P->SelectCharacter(TEXT("StyxWolf")),TEXT("Existing Keiana is available to audit"));
        ActiveCharacter=P->GetActiveCharacterId();P->Obols=20000;G->Hero->ResetForRun();
        G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(5));
        if(FParse::Param(FCommandLine::Get(),TEXT("RogueTelegraphsOnly")))
        {
            // A bounded real-cast review skips unrelated menus and retains the
            // normal gameplay camera. Prepare the production shader before
            // freezing any short warning at a particular progress sample.
            auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_HostileWarning.M_HostileWarning"));
            if(!Material){Finish();return;}
            Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);Material->EnsureIsComplete();
            TArray<UObject*> Assets={Material};FAssetCompilingManager::Get().FinishCompilationForObjects(Assets);FlushRenderingCommands();
            Check(Material->IsComplete()&&!Material->IsCompiling(),TEXT("Production warning material is compiled before frozen cast captures"));
            if(Settings){Settings->SetInterfaceScale(1.f);Settings->SetCombatEffectsScale(0.f);}
            Check(G->SelectExpedition(TEXT("ShoresOfStyx")),TEXT("Focused warning review selects Shores through normal expedition selection"));
            G->StartRun();G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);
            G->Hero->Sprite->SetComponentTickEnabled(false);G->Hero->SetMoveInput(FVector2D::ZeroVector);
            G->AnnouncementRemaining=0;TelegraphCase=0;Ready=true;Next(23);return;
        }
        if(Settings){Settings->SetCameraWidth(1030.f);Settings->SetInterfaceScale(1.f);}
        Ready=true;Next(1);return;
    }
    if(Stage!=27)G->Hero->Health=G->Hero->Stats.MaxHealth;
    // Let newly spawned body render resources settle while gameplay remains
    // frozen at zero progress. Recompiling a material already used by live
    // sprite MIDs can invalidate their bindings in an editor game instance.
    const float CaptureSettle=(Stage==24&&TelegraphSample==0)||Stage==27?1.f:Stage>=23?.18f:.65f;
    if(StageTime<CaptureSettle)return;
    if(Stage==1)
    {
        if(!Shot){G->RefreshInteractionFocus();FRogueInteractionPrompt Prompt;
            Check(G->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("DifficultyLight"),TEXT("Golden light exposes its real nearby interaction"));Screenshot(TEXT("01-Golden-Light.png"));}
        else {G->InteractSanctuary();Check(H->GetPreparationTab()==6&&G->bSanctuaryMenuOpen,TEXT("Golden light opens the difficulty menu"));Next(2);}
    }
    else if(Stage==2)
    {
        const FName Health=TEXT("EnemyHealth");
        if(DifficultyStep==0)
        {
            DifficultyAuditObols=P->Obols;Click(TEXT("DifficultyDown_EnemyHealth"));Click(TEXT("DifficultyDown_EnemyHealth"));
            Check(P->GetDifficultySelectedRank(Health)==0&&P->Obols==DifficultyAuditObols,TEXT("Zero-rank minus cannot mint a refund"));
            Screenshot(TEXT("02a-Difficulty-Zero.png"));++DifficultyStep;
        }
        else if(DifficultyStep==1)
        {
            const int32 Cost=P->GetDifficultyPurchaseCost(Health);Click(TEXT("DifficultyUp_EnemyHealth"));Click(TEXT("DifficultyUp_EnemyHealth"));
            Check(P->GetDifficultySelectedRank(Health)==1&&P->GetDifficultyUnlockedRank(Health)==1&&P->Obols==DifficultyAuditObols-Cost,
                TEXT("HUD plus buys and activates exactly one rank; same-frame duplicate input spends once"));
            ++DifficultyStep;Next(2);
        }
        else if(DifficultyStep==2)
        {
            Click(TEXT("DifficultyDown_EnemyHealth"));Click(TEXT("DifficultyDown_EnemyHealth"));
            Check(P->GetDifficultySelectedRank(Health)==0&&P->GetDifficultyUnlockedRank(Health)==0&&P->Obols==DifficultyAuditObols,
                TEXT("HUD minus removes one rank and refunds the exact amount paid; duplicate input cannot over-refund"));
            Screenshot(TEXT("02b-Difficulty-Refunded.png"));++DifficultyStep;
        }
        else if(DifficultyStep==3)
        {
            P->Obols=0;Click(TEXT("DifficultyUp_EnemyHealth"));
            Check(P->GetDifficultySelectedRank(Health)==0&&P->Obols==0,TEXT("Unaffordable plus leaves rank and obols unchanged"));
            ++DifficultyStep;Next(2);
        }
        else if(DifficultyStep==4)
        {Screenshot(TEXT("02c-Difficulty-No-Obols.png"));++DifficultyStep;}
        else if(DifficultyStep==5)
        {P->Obols=DifficultyAuditObols;Click(TEXT("DifficultyUp_EnemyHealth"));++DifficultyStep;Next(2);}
        else if(DifficultyStep==6)
        {Click(TEXT("DifficultyUp_EnemyDamage"));++DifficultyStep;Next(2);}
        else if(DifficultyStep==7)
        {Click(TEXT("DifficultyUp_EnemySpeed"));++DifficultyStep;Next(2);}
        else if(DifficultyStep==8)
        {
            const int32 Rank=P->GetDifficultySelectedRank(Health),Cost=P->GetDifficultyPurchaseCost(Health),Obols=P->Obols;
            if(Cost>=0)
            {
                Click(TEXT("DifficultyUp_EnemyHealth"));
                Check(P->GetDifficultySelectedRank(Health)==Rank+1&&P->Obols==Obols-Cost,TEXT("Each additional plus purchases one rank at its displayed tier price"));
                Next(2);
            }
            else {Screenshot(TEXT("02d-Difficulty-Max-Rank.png"));++DifficultyStep;}
        }
        else if(DifficultyStep==9)
        {
            const int32 Obols=P->Obols,Rank=P->GetDifficultySelectedRank(Health);Click(TEXT("DifficultyUp_EnemyHealth"));
            Check(P->GetDifficultySelectedRank(Health)==Rank&&P->Obols==Obols,TEXT("Max-rank plus changes neither rank nor currency"));
            ++DifficultyStep;Next(2);
        }
        else
        {
            if(P->GetDifficultySelectedRank(Health)>1)
            {
                const int32 Rank=P->GetDifficultySelectedRank(Health),Refund=P->GetDifficultyRefundAmount(Health),Obols=P->Obols;
                Click(TEXT("DifficultyDown_EnemyHealth"));
                Check(P->GetDifficultySelectedRank(Health)==Rank-1&&P->Obols==Obols+Refund,TEXT("Refunding stacked ranks returns each recorded purchase price"));Next(2);
            }
            else
            {
                Check(P->GetDifficultySelectedRank(TEXT("EnemyDamage"))==1&&P->GetDifficultySelectedRank(TEXT("EnemySpeed"))==1,
                    TEXT("Damage and movement ranks are active after purchase"));Next(3);
            }
        }
    }
    else if(Stage==3)
    {if(!Shot)Screenshot(TEXT("02-Difficulty.png"));else{if(Settings)Settings->SetInterfaceScale(1.35f);Next(4);}}
    else if(Stage==4)
    {if(!Shot)Screenshot(TEXT("03-Difficulty-Large-Text.png"));else{G->CloseSanctuaryMenu();G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(6));if(Settings)Settings->SetInterfaceScale(1.f);Next(5);}}
    else if(Stage==5)
    {
        if(!Shot){G->RefreshInteractionFocus();FRogueInteractionPrompt Prompt;
            Check(G->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("BlessingAltar"),TEXT("Blessing altar has its own real interaction"));Screenshot(TEXT("04-Blessing-Altar.png"));}
        else{G->InteractSanctuary();Check(H->GetPreparationTab()==7&&G->bSanctuaryMenuOpen,TEXT("Blessing altar opens its separate upgrade menu"));Next(6);}
    }
    else if(Stage==6)
    {
        for(int32 I=0;I<3;++I)Click(TEXT("BlessingBuy_BlessingReroll"));
        for(int32 I=0;I<2;++I)Click(TEXT("BlessingBuy_BlessingBanish"));
        Click(TEXT("BlessingBuy_BlessingLock"));
        Check(P->GetBlessingCapacity(ActiveCharacter,TEXT("BlessingReroll"))==3&&P->GetBlessingCapacity(ActiveCharacter,TEXT("BlessingBanish"))==2&&P->GetBlessingCapacity(ActiveCharacter,TEXT("BlessingLock"))==1,
            TEXT("Character altar purchases grant permanent 3 / 2 / 1 starting capacities"));Next(7);
    }
    else if(Stage==7)
    {if(!Shot)Screenshot(TEXT("05-Character-Capacities.png"));else{Click(TEXT("UpgradeCharacterNext"));Next(8);}}
    else if(Stage==8)
    {
        OtherCharacter=H->GetUpgradeCharacterId();const int32 Obols=P->Obols,Cost=P->GetBlessingPurchaseCost(OtherCharacter,TEXT("BlessingBanish"));
        Click(TEXT("BlessingBuy_BlessingBanish"));
        Check(OtherCharacter!=ActiveCharacter&&P->GetActiveCharacterId()==ActiveCharacter&&P->Obols==Obols-Cost&&P->GetBlessingCapacity(OtherCharacter,TEXT("BlessingBanish"))==1,
            TEXT("Browsing and buying another character's capacity never switches the active character"));
        const int32 RememberedObols=P->Obols,Before=P->GetBlessingCapacity(OtherCharacter,TEXT("BlessingLock"));P->Obols=0;
        Click(TEXT("BlessingBuy_BlessingLock"));
        Check(P->Obols==0&&P->GetBlessingCapacity(OtherCharacter,TEXT("BlessingLock"))==Before,TEXT("Unaffordable HUD purchase changes neither currency nor capacity"));
        P->Obols=RememberedObols;if(Settings)Settings->SetInterfaceScale(1.35f);Next(9);
    }
    else if(Stage==9)
    {if(!Shot)Screenshot(TEXT("06-Other-Character-Large-Text.png"));else{G->CloseSanctuaryMenu();G->StartRun();G->SetActorTickEnabled(false);
        Check(Charges(3,2,1),TEXT("First descent loads the active character's purchased capacities"));
        Check(G->RunDifficulty.HealthMultiplier>1.f&&G->RunDifficulty.EquipmentRarityWeightBonus>0,TEXT("Selected difficulty and equipment rarity are captured at descent"));
        const int32 SavedObols=P->Obols;
        Check(!P->PurchaseDifficultyRank(TEXT("EnemyHealth"))&&!P->RefundDifficultyRank(TEXT("EnemyHealth"))&&!P->SelectDifficultyRank(TEXT("EnemyHealth"),0)&&
            !P->PurchaseBlessingCapacity(ActiveCharacter,TEXT("BlessingLock"))&&P->Obols==SavedObols&&
            FMath::IsNearlyEqual(G->RunDifficulty.HealthMultiplier,1.2f),TEXT("A live descent blocks purchases and refunds without changing its difficulty snapshot or currency"));
        auto* Enemy=GetWorld()->SpawnActor<ARogueEnemy>(G->Hero->GetActorLocation()+FVector(3000,3000,0),FRotator::ZeroRotator);
        Check(Enemy!=nullptr,TEXT("Production enemy can be spawned for difficulty integration"));
        if(Enemy)
        {
            Enemy->Initialize(0,1.f);
            const FRogueEnemySpec Spec=G->EnemyArchetypes.IsValidIndex(0)?G->EnemyArchetypes[0]:FRogueEnemySpec();
            const float Progress=G->RunTime/FMath::Max(5.f,G->RunDuration);
            Check(FMath::IsNearlyEqual(Enemy->MaxHealth,Spec.BaseHealth*RogueEncounterDirector::DurabilityForStage(0,Progress)*1.2f,.001f)&&
                FMath::IsNearlyEqual(Enemy->ContactDamage,Spec.ContactDamage*RogueEncounterDirector::DamageForStage(0,Progress)*1.12f,.001f)&&
                FMath::IsNearlyEqual(Enemy->MoveSpeed,Spec.MoveSpeed*1.04f,.001f),TEXT("Actual enemy spawn receives 1.20 health, 1.12 damage and 1.04 speed after normal stage scaling"));
            Enemy->Destroy();
        }
        if(Settings)Settings->SetInterfaceScale(1.f);OpenLevel();Next(10);}}
    else if(Stage==10)
    {if(!Shot)Screenshot(TEXT("07-Blessing-Controls-321.png"));else{if(Settings)Settings->SetInterfaceScale(1.35f);Next(11);}}
    else if(Stage==11)
    {if(!Shot)Screenshot(TEXT("08-Blessing-Controls-Large-Text.png"));else{Next(12);}}
    else if(Stage==12)
    {
        if(G->BoonChoices.IsEmpty()){Check(false,TEXT("A live blessing offer exists"));Finish();return;}
        LockedPower=G->BoonChoices[0];LockedRank=D->GetOfferedRank(0);LockedRarity=G->BoonChoiceRarities[0];
        Click(TEXT("GiftAction_BlessingLock"));Check(H->GetArmedGiftAction()==TEXT("BlessingLock")&&Charges(3,2,1),TEXT("Arming lock does not spend a charge"));
        Click(TEXT("Boon0"));Click(TEXT("Boon0"));
        Check(G->Phase==ERoguePhase::ChoosingBoon&&LockedExact()&&Charges(3,2,0),TEXT("Lock click pins the exact offer without accepting; duplicate click spends nothing"));Next(13);
    }
    else if(Stage==13)
    {if(!Shot)Screenshot(TEXT("09-Locked-Blessing.png"));else{Click(TEXT("GiftAction_BlessingReroll"));Click(TEXT("GiftAction_BlessingReroll"));
        Check(LockedExact()&&Charges(2,2,0),TEXT("Reroll preserves the exact locked offer and duplicate input spends one charge"));Next(14);}}
    else if(Stage==14)
    {
        const int32 Other=G->BoonChoices.IndexOfByPredicate([&](int32 I){return I!=LockedPower;});
        if(Other==INDEX_NONE){Check(false,TEXT("An unlocked offer remains available"));Finish();return;}
        Click(FString::Printf(TEXT("Boon%d"),Other));Check(G->Phase==ERoguePhase::Playing,TEXT("Normal click still accepts an unlocked blessing"));
        OpenLevel();Click(TEXT("Boon0"));
        Check(G->Phase==ERoguePhase::ChoosingBoon&&LockedExact()&&Charges(2,2,0),TEXT("Next level repeats the exact locked offer; stale same-frame click cannot accept it"));Next(15);
    }
    else if(Stage==15)
    {if(!Shot)Screenshot(TEXT("10-Locked-Next-Level.png"));else{Next(16);}}
    else if(Stage==16)
    {
        const int32 Other=G->BoonChoices.IndexOfByPredicate([&](int32 I){return I!=LockedPower;});
        if(Other==INDEX_NONE){Check(false,TEXT("A banishable offer remains"));Finish();return;}
        BanishedPower=URogueDivinity::GetDefinitions()[G->BoonChoices[Other]].Id;
        const int32 OwnedBefore=D->GetRank(BanishedPower);
        Click(TEXT("GiftAction_BlessingBanish"));Click(FString::Printf(TEXT("Boon%d"),Other));Click(FString::Printf(TEXT("Boon%d"),Other));
        Check(D->IsPowerBanished(BanishedPower)&&D->GetRank(BanishedPower)==OwnedBefore&&Charges(2,1,0)&&LockedExact(),
            TEXT("Banish removes future offers, preserves acquired effects and other locked cards, and rejects duplicate consumption"));Next(17);
    }
    else if(Stage==17||Stage==18)
    {
        Click(TEXT("GiftAction_BlessingReroll"));
        Check(!G->BoonChoices.Contains(URogueDivinity::FindPower(BanishedPower))&&LockedExact(),TEXT("Later rerolls exclude the banished power and retain the locked offer"));Next(Stage+1);
    }
    else if(Stage==19)
    {
        const int32 Other=G->BoonChoices.IndexOfByPredicate([&](int32 I){return I!=LockedPower;});
        if(Other!=INDEX_NONE){Click(TEXT("GiftAction_BlessingBanish"));Click(FString::Printf(TEXT("Boon%d"),Other));}
        Check(Charges(0,0,0),TEXT("Actions consume their real per-run charge budgets"));
        Check(!D->LockChoice(-1)&&!D->BanishChoice(-1)&&!D->RerollChoices()&&Charges(0,0,0),TEXT("Invalid and exhausted actions cannot spend or create charges"));Next(20);
    }
    else if(Stage==20)
    {if(!Shot)Screenshot(TEXT("11-Exhausted-Blessing-Controls.png"));else{Click(TEXT("Boon0"));G->Phase=ERoguePhase::Playing;G->AnnouncementRemaining=0;
        const FVector C=G->Hero->GetActorLocation(),R=RogueWorldProjection::Right(),U=RogueWorldProjection::Up().GetSafeNormal2D();
        const FLinearColor Color(.98f,.29f,.08f,1);
        const FVector CircleCenter=C-R*260+U*180,ConeOrigin=C+R*115+U*100,LaneCenter=C-R*240-U*150,RingCenter=C+R*245-U*160;
        auto* Circle=ARogueWarningSigil::Spawn(GetWorld(),CircleCenter,110,15,Color);
        auto* Cone=ARogueWarningSigil::SpawnCone(GetWorld(),ConeOrigin,R,235,42,15,Color);
        auto* Lane=ARogueWarningSigil::SpawnLane(GetWorld(),LaneCenter-R*135,LaneCenter+R*135,55,15,Color);
        auto* Ring=ARogueWarningSigil::SpawnRing(GetWorld(),RingCenter,65,140,15,Color);
        Check(Circle&&Cone&&Lane&&Ring&&Circle->HasImportedArt()&&Cone->HasImportedArt()&&Lane->HasImportedArt()&&Ring->HasImportedArt(),TEXT("All four telegraph silhouettes use imported production materials on real terrain"));
        if(Circle&&Cone&&Lane&&Ring)Check(Circle->ContainsPoint(CircleCenter)&&!Circle->ContainsPoint(CircleCenter+R*125)&&
            Cone->ContainsPoint(ConeOrigin+R*100)&&!Cone->ContainsPoint(ConeOrigin-R*100)&&Lane->ContainsPoint(LaneCenter)&&!Lane->ContainsPoint(LaneCenter+U*70)&&
            !Ring->ContainsPoint(RingCenter)&&Ring->ContainsPoint(RingCenter+R*100),TEXT("Circle, cone, lane and annulus preserve their intended safe and dangerous regions"));
        if(Settings)Settings->SetInterfaceScale(1.f);Next(21);}}
    else if(Stage==21)
    {if(!Shot)Screenshot(TEXT("12-Ground-Telegraphs.png"));else{G->Phase=ERoguePhase::Preparation;G->ReturnToPreparation();G->StartRun();
        Check(Charges(3,2,1)&&!D->IsPowerBanished(BanishedPower),TEXT("A second descent restores capacities and clears the prior run's banishes"));
        OpenLevel();Next(22);}}
    else if(Stage==22)
    {
        Check(Charges(3,2,1)&&!G->BoonChoices.IsEmpty(),TEXT("Normal level-up generation does not alter restored charge budgets"));
        if(!Shot)Screenshot(TEXT("13-Second-Run-Refilled.png"));
        else
        {
            G->ChooseBoon(0);G->Phase=ERoguePhase::Playing;G->AnnouncementRemaining=0;
            G->Hero->SetActorTickEnabled(false);if(Settings)Settings->SetInterfaceScale(1.f);
            TelegraphCase=0;Next(23);
        }
    }
    else if(Stage==23)
    {if(BeginTelegraphCapture())Next(24);else Finish();}
    else if(Stage==24)
    {
        if(!Shot)
        {
            const TCHAR* Names[]={TEXT("Grave-Seal"),TEXT("Ferryman-Wake"),TEXT("Fissure-Lanes"),TEXT("Hornbreaker"),TEXT("Labyrinth-Stomp")};
            const int32 Percents[]={0,25,50,75,100};
            const float Expected=TelegraphSample*.25f;
            bool Bound=!TelegraphWarnings.IsEmpty();
            for(const auto& Warning:TelegraphWarnings)
            {
                auto* W=Warning.Get();
                if(!W){Bound=false;continue;}
                auto* Material=Cast<UMaterialInstanceDynamic>(W->Art->GetMaterial(0));
                const float Progress=Material?Material->K2_GetScalarParameterValue(TEXT("Progress")):-1.f;
                Bound=Bound&&Material&&
                    FMath::IsNearlyEqual(Progress,Expected,.002f)&&FMath::IsNearlyEqual(W->GetCastProgress(),Expected,.002f)&&
                    W->UsesAnalyticMaterial()&&W->Art->IsVisible()&&W->Art->TranslucencySortPriority==-10&&W->GetCaster()==TelegraphCaster.Get()&&
                    W->GetCastSerial()==TelegraphCaster->GetWarningCastSerial()&&
                    (TelegraphSample<4?W->GetPresentation()==ERogueWarningPresentation::Cast:W->GetPresentation()!=ERogueWarningPresentation::Cast);
            }
            Check(Bound,FString::Printf(TEXT("%s real windup presents %d%% fill on production material with no fallback ring"),Names[TelegraphCase],Percents[TelegraphSample]));
            Screenshot(FString::Printf(TEXT("14-%02d-%s-%03d.png"),TelegraphCase+1,Names[TelegraphCase],Percents[TelegraphSample]));
        }
        else if(TelegraphSample<4){AdvanceTelegraphCapture();Next(24);}
        else if(TelegraphCase==4)
        {
            for(int32 I=0;I<21;++I)
            {
                if(TelegraphCaster.IsValid())TelegraphCaster->Tick(1.f/60.f);
                for(const auto& Warning:TelegraphWarnings)if(Warning.IsValid())Warning->Tick(1.f/60.f);
            }
            Next(25);
        }
        else
        {
            ClearTelegraphCapture();
            if(++TelegraphCase<5)Next(23);else Finish();
        }
    }
    else if(Stage==25)
    {
        if(!Shot)
        {
            const auto* Enemy=TelegraphCaster.Get();bool CorrectWave=Enemy&&Enemy->GetMinibossActiveRemaining()>0.f;
            for(const auto& Ref:TelegraphWarnings)
            {
                auto* Warning=Ref.Get();if(!Warning){CorrectWave=false;continue;}
                const FVector2D Band=Warning->GetActiveRadialBand();
                CorrectWave=CorrectWave&&Warning->GetPresentation()==ERogueWarningPresentation::Active&&
                    Warning->GetActiveStyle()==ERogueWarningActiveStyle::StompWave&&Band.X>ARogueEnemy::AsterionStompInnerRadius&&
                    Band.Y<ARogueEnemy::AsterionStompOuterRadius&&!Warning->IsPointFilled(Enemy->GetMinibossOrigin());
            }
            Check(CorrectWave,TEXT("Asterion's active stomp draws its current damaging wave and leaves the center safe"));
            Screenshot(TEXT("15-Labyrinth-Stomp-Active-Wave.png"));
        }
        else
        {
            if(TelegraphCaster.IsValid())TelegraphCaster->CancelSpecialAttack();
            bool Cancelled=true;for(const auto& Warning:TelegraphWarnings)
            {if(Warning.IsValid())Warning->Tick(0.f);Cancelled=Cancelled&&(!Warning.IsValid()||Warning->IsActorBeingDestroyed());}
            Check(Cancelled,TEXT("Cancelling the real attack clears every bound active warning"));ClearTelegraphCapture();
            if(FParse::Param(FCommandLine::Get(),TEXT("RogueTelegraphsOnly")))Next(26);else Finish();
        }
    }
    else if(Stage==26)
    {
        if(!Shot)
        {
            // Previous frozen damage samples cannot advance the hero's hit
            // immunity. Start this independent contact case without that state.
            G->Hero->ResetForRun();G->Hero->SetActorTickEnabled(false);
            G->Hero->Sprite->SetComponentTickEnabled(false);
            TelegraphCase=0;
            if(!BeginTelegraphCapture()){Finish();return;}
            AdvanceTelegraphCapture();
            auto* Enemy=TelegraphCaster.Get();
            const float Remaining=Enemy->TelegraphRemaining,Health=G->Hero->Health;
            const uint32 Serial=Enemy->GetWarningCastSerial();const int32 WarningCount=Enemy->AttackWarnings.Num();
            const FVector CapturedCenter=TelegraphWarnings[0]->GetActorLocation();
            G->Hero->SetActorLocation(Enemy->GetActorLocation()+RogueWorldProjection::Right()*25.f);
            Enemy->CloseMeleeCooldownRemaining=0.f;Enemy->Tick(0.f);
            for(const auto& W:TelegraphWarnings)if(W.IsValid())W->Tick(0.f);
            Check(G->Hero->Health<Health&&Enemy->GetCloseMeleePhase()==2,
                TEXT("Near-caster contact deals its immediate real strike during an ongoing ability cast"));
            Check(Enemy->TelegraphRemaining==Remaining&&Enemy->GetWarningCastSerial()==Serial&&
                Enemy->AttackWarnings.Num()==WarningCount&&TelegraphWarnings[0]->GetActorLocation().Equals(CapturedCenter)&&
                Enemy->GetCloseMeleeVisualPhase()==0,
                TEXT("Contact preserves the captured ability warning, cast clock and main attack animation without adding a melee ground mark"));
            Next(27);
        }
    }
    else if(Stage==27)
    {
        if(!Shot)Screenshot(TEXT("16-Contact-During-Grave-Seal.png"));
        else {ClearTelegraphCapture();Finish();}
    }
}

bool URogueSanctuaryAuditSubsystem::BeginTelegraphCapture()
{
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!G||!G->Hero)return false;
    const FVector R=RogueWorldProjection::Right(),Center=FVector::ZeroVector;
    G->Hero->SetActorLocation(Center+R*80.f);
    const int32 Kind=TelegraphCase<2?5:TelegraphCase==2?10:ARogueEnemy::MinibossKind;
    const FVector Position=TelegraphCase==4?Center:Center-R*230.f;
    auto* Enemy=GetWorld()->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
    Check(Enemy!=nullptr,TEXT("A real production caster exists for timed telegraph capture"));if(!Enemy)return false;
    TelegraphCaster=Enemy;Enemy->Initialize(Kind,1.f);Enemy->SetActorTickEnabled(false);
    Enemy->Sprite->SetComponentTickEnabled(false);G->Enemies.Add(Enemy);
    if(Kind==5)G->Boss=Enemy;else if(Kind==ARogueEnemy::MinibossKind)G->Miniboss=Enemy;
    G->RunTime+=10.f;
    Enemy->AttackCountdown=0.f;
    if(TelegraphCase<2)
    {
        Enemy->WardenRecoveryRemaining=0.f;Enemy->BossPattern=TelegraphCase==0?0:2;
        Enemy->WardenPhase=TelegraphCase==0?1:2;
        if(TelegraphCase==1)Enemy->Health=Enemy->MaxHealth*.50f;
    }
    else if(TelegraphCase>=3)
    {Enemy->MinibossRecoveryRemaining=0;Enemy->MinibossPattern=TelegraphCase==3?0:1;}
    // Enter through the production actor tick so windup, animation, attack
    // serial and warning material are created by the same real combat path.
    Enemy->Tick(0.f);
    TelegraphDuration=Enemy->TelegraphRemaining;TelegraphSample=0;
    const ERogueWarningShape Shapes[]={ERogueWarningShape::Circle,ERogueWarningShape::Cone,ERogueWarningShape::Lane,ERogueWarningShape::Capsule,ERogueWarningShape::Ring};
    bool ShapesMatch=true;
    for(const auto& Actor:Enemy->AttackWarnings)
        if(auto* Warning=Cast<ARogueWarningSigil>(Actor.Get()))
        {
            Warning->SetActorTickEnabled(false);Warning->Tick(0.f);TelegraphWarnings.Add(Warning);
            ShapesMatch=ShapesMatch&&Warning->GetShape()==Shapes[TelegraphCase];
        }
    Check(TelegraphDuration>0.f&&!TelegraphWarnings.IsEmpty()&&ShapesMatch,TEXT("Native enemy attack emits only its matching analytic silhouette"));
    return TelegraphDuration>0.f&&!TelegraphWarnings.IsEmpty();
}

void URogueSanctuaryAuditSubsystem::AdvanceTelegraphCapture()
{
    auto* Enemy=TelegraphCaster.Get();if(!Enemy)return;
    TelegraphSample+=FParse::Param(FCommandLine::Get(),TEXT("RogueTelegraphsOnly"))?2:1;const float Progress=TelegraphSample*.25f;
    const float TargetRemaining=TelegraphDuration*(1.f-Progress),Dt=FMath::Max(0.f,Enemy->TelegraphRemaining-TargetRemaining);
    Enemy->Tick(Dt);Enemy->Sprite->AdvanceAnimation(Dt);
    for(const auto& Warning:TelegraphWarnings)if(Warning.IsValid())Warning->Tick(0.f);
}

void URogueSanctuaryAuditSubsystem::ClearTelegraphCapture()
{
    for(const auto& Warning:TelegraphWarnings)if(Warning.IsValid())Warning->Destroy();TelegraphWarnings.Reset();
    if(auto* Enemy=TelegraphCaster.Get())
    {
        Enemy->CancelSpecialAttack();
        if(auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>())
        {G->Enemies.Remove(Enemy);if(G->Boss==Enemy)G->Boss=nullptr;if(G->Miniboss==Enemy)G->Miniboss=nullptr;}
        Enemy->Destroy();
    }
    TelegraphCaster.Reset();
}

void URogueSanctuaryAuditSubsystem::Finish()
{
    if(Finished)return;Finished=true;ClearTelegraphCapture();
    for(const auto& Entry:ProtectedFiles)
    {
        TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Entry.Key)&&Bytes==Entry.Value,TEXT("Player file byte-preserved: ")+Entry.Key);
    }
    for(const FString& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No settings file created: ")+Path);
    for(const FString& Root:ProtectedRoots)
    {
        TArray<FString> Saves;IFileManager::Get().FindFilesRecursive(Saves,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const FString& Save:Saves)Check(ProtectedFiles.Contains(Save),TEXT("No player save created: ")+Save);
    }
    for(const FString& Name:Shots)Check(IFileManager::Get().FileSize(*(OutputFolder/Name))>0,TEXT("Screenshot written: ")+Name);
    int32 W=0,H=0;if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->GetViewportSize(W,H);
    FString Report=FString::Printf(TEXT("{\"passes\":%d,\"failures\":%d,\"seconds\":%.3f,\"viewport\":[%d,%d],\"method\":\"Opt-in production sanctuary with transient profile; public HUD actions and two descent resets, real blessing generation and analytic warnings on terrain. Native tests cover save/reload.\",\"checks\":["),Checks.Num()-Failures,Failures,Elapsed,W,H);
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueTelegraphsOnly")))Report.ReplaceInline(
        TEXT("Opt-in production sanctuary with transient profile; public HUD actions and two descent resets, real blessing generation and analytic warnings on terrain. Native tests cover save/reload."),
        TEXT("Focused actual Shores casts at 0/50/100 percent, an active stomp and contact during a captured cast, at normal gameplay zoom with optional combat effects off. No menu coverage. Screenshots require visual review."));
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=JsonQuote(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=JsonQuote(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Report.json")));
    UE_LOG(LogTemp,Display,TEXT("ROGUE SANCTUARY COMPLETE: %d passed, %d failed; %s"),Checks.Num()-Failures,Failures,*OutputFolder);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
