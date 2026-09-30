#include "RogueHostVisualAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueHUD.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueVFX.h"
#include "RogueWorldProjection.h"
#include "RogueValidationHelpers.h"
#include "RogueEncounterDirector.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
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

namespace RogueHostReview
{
const TCHAR* Names[]={TEXT("01-Helms-Equipment"),TEXT("02-Helms-Forge"),TEXT("03-Restless-Host"),
    TEXT("04-Arrows-Eight-Directions"),TEXT("05-Spears-Eight-Directions"),TEXT("06-Staff-Bolts-Eight-Directions"),
    TEXT("07-Stone-Ward-Six"),TEXT("08-Stone-Ward-Seven"),TEXT("09-Thornlash-Growing-Down"),
    TEXT("10-Thornlash-Primary-Endpoints"),TEXT("11-Thornlash-Branch-Endpoints"),TEXT("12-Shield-Enclosure")};
}
bool URogueHostVisualAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueHostVisualAudit"));}
void URogueHostVisualAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;}
void URogueHostVisualAudit::Prepare(ARogueGameMode* G,ARogueHUD* HUD)
{
    auto* P=G->Progression.Get();auto* H=G->Hero.Get();auto* D=G->Divinity.Get();
    G->Phase=ERoguePhase::Preparation;G->bInSanctuary=true;G->bRunOverviewOpen=false;
    P->SelectCharacter(TEXT("Hecate"));
    for(ARogueEnemy* Enemy:G->Enemies)if(IsValid(Enemy))Enemy->Destroy();G->Enemies.Reset();G->Boss=nullptr;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    G->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());G->BoonRarities.Init(ERogueRarity::Common,G->BoonRanks.Num());
    D->Reset();ARogueVFXSystem::ResetWorld(G);H->ResetForRun();G->AnnouncementRemaining=0;
    if(Scene<2)
    {
        if(Scene==0)
        {
            FRandomStream Loot(170918);TSet<FName> Bases;
            for(int32 Attempt=0;Attempt<2000&&Bases.Num()<4;++Attempt)
            {
                auto Item=P->GenerateItem(Loot,12,ERogueRarity::Rare);
                if(Item.Slot!=ERogueSlot::Head||Bases.Contains(Item.BaseId))continue;
                Bases.Add(Item.BaseId);const int32 Index=P->Inventory.Add(Item);
                if(Item.BaseId==TEXT("CorinthianHelm")){P->EquipItem(Index,8);HUD->SelectedItem=Index;HUD->SelectedItemId=Item.Id;}
            }
            Check(Bases.Num()==4,TEXT("Four real generated helm families are available"));
        }
        G->OpenSanctuaryMenu(Scene==0?1:5);HUD->PreparationTab=Scene==0?1:5;
        HUD->InventoryFilter=8;HUD->InventoryRarity=0;HUD->ItemPage=0;HUD->bFavoritesOnly=false;
        HUD->InspectedCharacterId=P->GetActiveCharacterId();HUD->RefreshEquipmentView();return;
    }
    if(Scene==2)
    {
        P->Obols=10000;for(int32 Rank=P->GetDifficultySelectedRank(TEXT("RestlessHost"));Rank<5;++Rank)
            Check(P->PurchaseDifficultyRank(TEXT("RestlessHost")),TEXT("Preview purchases an actual refundable difficulty rank"));
        G->OpenSanctuaryMenu(6);HUD->PreparationTab=6;return;
    }
    G->bInSanctuary=false;G->Phase=ERoguePhase::Playing;G->Level=35;G->RunTime=400;
    H->SetActorLocation(Origin);H->SetMoveInput(FVector2D::ZeroVector);H->Health=H->Stats.MaxHealth=100000;
    H->Camera->SetOrthoWidth(1500);H->Camera->SetRelativeRotation(RogueWorldProjection::CameraRotation());
    const FVector Right=RogueWorldProjection::Right().GetSafeNormal2D(),Down=RogueWorldProjection::Down().GetSafeNormal2D();
    H->SetManualAim(true,Origin+Down*800);H->Sprite->SetWorldFacing(Down);
    auto Grant=[&](FName Id,int32 Count=1,ERogueRarity Rarity=ERogueRarity::Common)
    {for(int32 I=0;I<Count;++I)Check(RogueValidation::GrantDiagnosticPowerRank(G,Id,Rarity),TEXT("Eligible diagnostic rank: ")+Id.ToString());};
    auto EnemyAt=[&](FVector Point)
    {
        auto* E=GetWorld()->SpawnActor<ARogueEnemy>(Point,FRotator::ZeroRotator);
        E->Initialize(0,1);E->Health=E->MaxHealth=100000;E->CollisionRadius=10;G->Enemies.Add(E);E->SetActorTickEnabled(false);return E;
    };
    auto Advance=[&](float Time)
    {for(int32 I=0;I<FMath::RoundToInt(Time*120);++I){D->Tick(1.f/120);ARogueVFXSystem::Get(G)->Tick(1.f/120);}};
    if(Scene>=3&&Scene<=5)
    {
        const ERogueWeapon Weapon=Scene==3?ERogueWeapon::Bow:Scene==4?ERogueWeapon::Spear:ERogueWeapon::Staff;
        for(int32 I=0;I<8;++I)
        {
            const FVector Direction=Right.RotateAngleAxis(I*45.f,FVector::UpVector);
            auto* Shot=ARogueProjectile::SpawnBounded(GetWorld(),Origin+Direction*200);
            Shot->InitializeWeapon(Direction,20,1,Weapon,1,900);Shot->Tick(.035f);Shot->SetActorTickEnabled(false);
            Check(Shot->FindComponentByClass<URogueArtSpriteComponent>()->GetArtTexture()!=nullptr,TEXT("Traveling basic projectile has authored art"));
        }
    }
    else if(Scene==6||Scene==7)
    {
        Grant(TEXT("StoneWard"),3);if(Scene==7){Grant(TEXT("Thornlash"));Grant(TEXT("WildConcord"),1,ERogueRarity::Legendary);}
        Advance(Scene==6?.08f:.42f);Check(D->GetStoneWardCount()==(Scene==6?6:7),TEXT("Rendered Ward count matches six or Legendary seven"));
    }
    else if(Scene>=8&&Scene<=10)
    {
        Grant(TEXT("Thornlash"),3);Grant(TEXT("PowerEvolution.Thornlash.Branching"));
        // Equal-radius primary targets stay nearer than every branch candidate.
        for(int32 I=0;I<5;++I)
        {
            const FVector Radial=Down.RotateAngleAxis((I-2)*30.f,FVector::UpVector);
            const FVector Tangent=Radial.RotateAngleAxis(90,FVector::UpVector);
            EnemyAt(Origin+Radial*230);
            EnemyAt(Origin+Radial*295+Tangent*45);
            EnemyAt(Origin+Radial*295-Tangent*45);
        }
        Advance(Scene==8?.15f:Scene==9?.32f:.46f);
        const auto Pan=D->GetPanSnapshot();
        Check(Pan.ThornCastCount>0&&!Pan.Vines.IsEmpty(),TEXT("Actual targeted Thornlash cast is captured"));
        if(Scene==10)Check(Pan.Vines.ContainsByPredicate([](const auto& V){return V.bBranch&&V.Progress>=.99f;}),TEXT("Branch screenshot contains a completed source-to-target connection"));
    }
    else if(Scene==11)
    {
        G->MaximumEnemies=540;
        H->SetActorLocation(FVector(1792,0,0));
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(H->GetActorLocation(),true);
        Check(G->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing)>0,TEXT("Complete shield enclosure spawns on real terrain"));
        H->Camera->SetOrthoWidth(3800); // Review-only zoom to inspect the entire offscreen arrival ring.
    }
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->PlayerCameraManager->UpdateCamera(0);
}
void URogueHostVisualAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const FString& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Saved rendered capture: ")+Shot);
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    TArray<TSharedPtr<FJsonValue>> Values;for(auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("checks"),Values);
    Values.Reset();for(auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),Values);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueHostVisualAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/HostVisual"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueHostLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>100){Check(false,TEXT("Visual audit completes within time bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!HUD||!G->Hero||!G->Divinity||!G->Progression||Now-Started<4)return;
    if(Scene>=UE_ARRAY_COUNT(RogueHostReview::Names)){Finish();return;}
    if(!bPrepared)
    {
        if(Scene<2){HUD->SampledIconCells=0;HUD->FallbackIconCells=0;}
        Check(!G->Progression->IsPersistentProfile(),TEXT("Visual review cannot write the player's profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        if(Scene==0)
        {
            G->StartRun();Origin=G->Hero->GetActorLocation();
            // Locate a naturally open floor for the endpoint review, retaining
            // normal map generation rather than removing obstructing scenery.
            bool Found=false;
            for(int32 Y=-12;Y<=12&&!Found;++Y)for(int32 X=-12;X<=12&&!Found;++X)
            {
                const FVector Candidate=Origin+FVector(X*160.f,Y*160.f,0);
                bool Clear=ARogueArena::IsPositionClear(Candidate,40,G);
                for(int32 Lane=-2;Lane<=2&&Clear;++Lane)
                    Clear=ARogueHero::HasClearMeleePath(G,Candidate,Candidate+RogueWorldProjection::Right()*Lane*115.f+RogueWorldProjection::Down().GetSafeNormal2D()*350,35);
                if(Clear){Origin=Candidate;Found=true;}
            }
            Check(Found,TEXT("Endpoint review uses naturally clear terrain"));
        }
        Prepare(G,HUD);bPrepared=true;bShot=false;PreparedAt=Now;return;
    }
    if(!bShot&&Now-PreparedAt>1.0)
    {
        if(Scene<2)
        {
            const bool Sampled=(HUD->SampledIconCells&0xF000u)==0xF000u;
            const bool NoFallback=(HUD->FallbackIconCells&0xF000u)==0;
            if((!Sampled||!NoFallback)&&Now-PreparedAt<12.0)return;
            Check(Sampled,TEXT("All four helms render through the coarse material sampler"));
            Check(NoFallback,TEXT("Helm capture does not use the full-resolution fallback"));
        }
        FString Name=FString(RogueHostReview::Names[Scene])+TEXT(".png");Shots.Add(Name);
        FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;
    }
    if(bShot&&Now-PreparedAt>1.5){++Scene;bPrepared=false;}
}
