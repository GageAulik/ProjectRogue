#include "RogueUnifiedUIAudit.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RoguePickup.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"
#include "RogueDivinity.h"
#include "RoguePowerScrolls.h"
#include "RoguePowerAscension.h"
#include "RogueDestinationLayout.h"
#include "RogueSelectionStyle.h"
#include "RogueWaterTerrain.h"
#include "RogueDunesWorld.h"
#include "RogueCausewayWorld.h"
#include "RogueWorldProjection.h"
#include "RogueQuestLayout.h"
#include "RogueQuests.h"
#include "RogueWorldInteraction.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueAudio.h"
#include "RogueAudioSchedule.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "UnrealClient.h"

namespace RogueUnifiedReview
{
bool ArtOnly(){return FParse::Param(FCommandLine::Get(),TEXT("RogueDestinationArtOnly"));}
constexpr int32 Seed=736429;
struct FScene { const TCHAR* Name; int32 Kind,Index,Width,Height; float Reading; };
const TArray<FScene>& Scenes()
{
    // 24 samples: deliberately bounded, with additional scale/aspect samples
    // concentrated on the widest tree, longest copy and navigation overflow.
    static const TArray<FScene> All={
        {TEXT("Talent-Hoplite"),0,0,1920,1080,1.f},{TEXT("Talent-Hecate"),0,1,1920,1080,1.f},
        {TEXT("Talent-Atalanta"),0,2,1920,1080,1.f},{TEXT("Talent-Keiana"),0,3,1920,1080,1.f},
        {TEXT("Destination-Shores"),1,0,1920,1080,1.f},{TEXT("Destination-Dunes"),1,1,1920,1080,1.f},
        {TEXT("Destination-Causeway"),1,2,1920,1080,1.f},{TEXT("Destination-Locked"),1,3,1920,1080,1.f},
        {TEXT("Power-Acquisition"),2,0,1920,1080,1.f},{TEXT("Power-Upgrade"),2,1,1920,1080,1.f},
        {TEXT("Evolution-Required-Parent"),3,0,1920,1080,1.f},{TEXT("Evolution-Required-Branches"),3,1,1920,1080,1.f},
        {TEXT("Quests-Incomplete"),4,0,1920,1080,1.f},{TEXT("Quests-Completed"),4,1,1920,1080,1.f},
        {TEXT("Quests-Mastery"),4,2,1920,1080,1.f},{TEXT("Equipment"),5,0,1920,1080,1.f},
        {TEXT("Settings"),6,0,1920,1080,1.f},{TEXT("Golden-Light-Prompt"),7,0,1920,1080,1.f},
        {TEXT("Golden-Light-Prompt-Text135"),7,0,1600,900,1.35f},{TEXT("Evolution-Branches-Text135"),3,1,1600,900,1.35f},
        {TEXT("Quests-Completed-Text135"),4,1,1600,900,1.35f},{TEXT("Talent-Keiana-Ultrawide-Text160"),0,3,2560,1080,1.6f},
        {TEXT("Destination-Causeway-Ultrawide-Text160"),1,2,2560,1080,1.6f},{TEXT("Quests-Overflow-Ultrawide-Text160"),4,3,2560,1080,1.6f}
    };return All;
}
FString Json(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Value+TEXT("\"");
}
FString Array(const TArray<FString>& Values){return TEXT("[")+FString::Join(Values,TEXT(","))+TEXT("]");}
FString QuestText(const FRogueQuestSaveData& State)
{FString Out;FRogueQuestSaveData::StaticStruct()->ExportText(Out,&State,nullptr,nullptr,PPF_None,nullptr);return Out;}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};for(int32 I=0;I<8;++I)if(Bytes[I]!=Signature[I])return FIntPoint::ZeroValue;
    const auto Read=[&](int32 I){return int32((uint32(Bytes[I])<<24)|(uint32(Bytes[I+1])<<16)|(uint32(Bytes[I+2])<<8)|uint32(Bytes[I+3]));};
    return FIntPoint(Read(16),Read(20));
}
}

bool URogueUnifiedUIAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueUnifiedUIAudit"));}
bool URogueUnifiedUIAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueUnifiedUIAuditSubsystem::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE UNIFIED UI %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueUnifiedUIAuditSubsystem::ProtectPlayerFiles()
{
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved")),
        FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved")),FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir())};
    for(const auto& Root:ProtectedRoots)
    {
        TArray<FString> Files;
        for(const TCHAR* Directory:{TEXT("SaveGames"),TEXT("Reports"),TEXT("PlaytestReports")})
        {
            // FindFilesRecursive resets its output array; preserve each earlier
            // directory's snapshot before enumerating the next one.
            TArray<FString> DirectoryFiles;
            IFileManager::Get().FindFilesRecursive(DirectoryFiles,*(Root/Directory),TEXT("*"),true,false);
            for(const auto& Path:DirectoryFiles)Files.AddUnique(Path);
        }
        for(const TCHAR* Name:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {const FString Path=Root/Name;if(IFileManager::Get().FileExists(*Path))Files.AddUnique(Path);else ProtectedFiles.Add(Path,TArray<uint8>());}
        for(const auto& Path:Files)
        {TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Protected player file readable: ")+Path);ProtectedFiles.Add(Path,MoveTemp(Bytes));ExistingProtectedFiles.Add(Path);
            ProtectedTimestamps.Add(Path,IFileManager::Get().GetTimeStamp(*Path));}
    }
    for(const TCHAR* Reference:{TEXT("ArtSource/AscensionMenus/AscensionTreeScene.png"),
        TEXT("Saved/Validation/MenuOverhaul/1600Normal-02/04-Embark-Level.png"),TEXT("Saved/Validation/MenuOverhaul/1600Normal-02/01-Options.png"),
        TEXT("Saved/Validation/QuestBoardRuns/Navigation01User/Saved/Validation/QuestBoards/Navigation01/1280x720-Text135-01-Fresh.png")})
        if(IFileManager::Get().FileExists(*(FPaths::ProjectDir()/Reference)))BeforeReferences.Add(RogueUnifiedReview::Json(Reference));
}
void URogueUnifiedUIAuditSubsystem::FreezeActors(bool bHideCombat)
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
        if(bHideCombat&&(It->IsA<ARogueHero>()||It->IsA<ARogueEnemy>()||It->IsA<ARogueProjectile>()||It->IsA<ARogueDunesBolt>()||
            It->IsA<ARoguePickup>()||It->IsA<ARogueSummon>()||It->IsA<ARogueVFXSystem>()))It->SetActorHiddenInGame(true);
    }
    if(auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();Game&&Game->Summons)Game->Summons->SetComponentTickEnabled(false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0);PC&&PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
void URogueUnifiedUIAuditSubsystem::ReturnToSanctuary(ARogueGameMode* Game)
{
    // The fixture is discarded, never finished: EndRun would create actual run
    // rewards/reports. ReturnToPreparation itself clears production run actors.
    Game->Phase=ERoguePhase::Defeat;Game->ReturnToPreparation();
    Game->Hero->SetActorHiddenInGame(false);Game->bRunOverviewOpen=false;Game->AnnouncementRemaining=0.f;
}
bool URogueUnifiedUIAuditSubsystem::PreparePowerRun(ARogueGameMode* Game,bool bAcquire,bool bRequiredEvolution)
{
    using namespace RogueUnifiedReview;
    Game->Progression->RecordExpeditionVictory(TEXT("ShoresOfStyx"));
    Check(Game->SelectExpedition(TEXT("AshenDunes")),TEXT("Real expedition selection accepts the transient unlocked Dunes"));Game->StartRun();
    if(Game->Phase!=ERoguePhase::Playing){Check(false,TEXT("Actual run starts for power choices"));return false;}
    Game->Level=20;auto* D=Game->Divinity.Get();auto* Scrolls=Game->PowerScrolls.Get();
    if(!D||!Scrolls){Check(false,TEXT("Production power and scroll systems exist"));return false;}
    const int64 ScrollId=Scrolls->GetExplorationRewardId(0);
    const FVector Location=Scrolls->GetLocalPosition(ScrollId);Game->Hero->SetActorLocation(Location);
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Location,true);
    Scrolls->RefreshPresentation();
    Check(Game->BeginPowerScrollChoice(ScrollId),TEXT("Actual nearby exploration scroll reserves a Power choice"));
    Game->BoonChoices={D->FindPower(TEXT("MoonScythe")),D->FindPower(TEXT("EmberFan")),D->FindPower(TEXT("PestilentBloom"))};
    Game->BoonChoiceRarities.Init(ERogueRarity::Common,3);
    if(!bAcquire)return true;
    Game->ChooseBoon(0);
    Check(D->GetRank(TEXT("MoonScythe"))==1&&Scrolls->IsConsumed(ScrollId)&&D->GetEvolutionImprovementCount(TEXT("MoonScythe"))==0,
        TEXT("Actual acquisition spends one scroll and grants no upgrade eligibility"));
    const int32 Volley=D->FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
    for(int32 Purchase=0;Purchase<3;++Purchase)
    {
        Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();Game->BoonChoices={Volley};Game->BoonChoiceRarities={ERogueRarity::Common};
        Check(D->AcquireChoice(0),TEXT("Lunar Volley improvement uses the real commitment transaction"));
    }
    Check(D->GetEvolutionImprovementCount(TEXT("MoonScythe"))==3&&D->IsEvolutionEligible(TEXT("MoonScythe")),TEXT("Three committed purchases establish real Evolution eligibility"));
    D->EvolutionNotices.Reset();D->EvolutionNoticeRemaining=0.f;
    if(!bRequiredEvolution)
    {
        Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();
        Game->BoonChoices={Volley,D->FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight")),D->FindPower(TEXT("PowerUpgrade.MoonScythe.Big"))};
        Game->BoonChoiceRarities.Init(ERogueRarity::Common,3);return true;
    }
    Game->Phase=ERoguePhase::Playing;
    FVector SparkAt;if(!D->GetDivineSparkMarker(SparkAt)){Check(false,TEXT("Actual Spark has a reachable marker"));return false;}
    Game->Hero->SetActorLocation(SparkAt+FVector(0,160,0));
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(SparkAt,true);
    D->RefreshDivineSparkPresentation();
    const auto Guards=Game->Enemies;
    for(ARogueEnemy* Enemy:Guards)if(IsValid(Enemy)&&D->IsDivineSparkGuard(Enemy))
        for(int32 Hit=0;Hit<3&&!Enemy->bDead;++Hit)Enemy->TakeHit(Enemy->MaxHealth*1000.f,false);
    D->RefreshDivineSparkPresentation();
    auto* Spark=D->GetDivineSparkActor();
    if(Spark){Spark->Tick(.4f);Game->Hero->SetActorLocation(Spark->GetActorLocation());Check(Spark->TryCollect(),TEXT("Actual unsealed Spark collection opens required Evolution"));}
    else Check(false,TEXT("Production Spark actor exists at its marker"));
    D->EvolutionNotices.Reset();D->EvolutionNoticeRemaining=0.f;Game->AnnouncementRemaining=0.f;
    Check(D->IsEvolutionChoiceRequired()&&Game->bRunOverviewOpen&&Game->Phase==ERoguePhase::Paused,TEXT("Required Evolution is genuinely funded and pauses combat"));
    return D->IsEvolutionChoiceRequired();
}
void URogueUnifiedUIAuditSubsystem::Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings)
{
    using namespace RogueUnifiedReview;
    ReturnToSanctuary(Game);Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    auto* P=Game->Progression.Get();Check(!P->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Fixture has no persistent profile or preferences"));
    if(P->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
    P->Obols=1000;HUD->ClearKeywordInspection();HUD->ResetRunOverview();HUD->SelectedTalent=INDEX_NONE;HUD->bTalentViewInitialized=false;
    HUD->InspectedCharacterId=P->GetActiveCharacterId();HUD->RefreshEquipmentView();HUD->QuestAuditCategories.Reset();HUD->QuestChapterFirst=0;
    HUD->CursorAuditState=0;HUD->bShowHUD=!ArtOnly();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(ArtOnly())
    {
        Settings->InterfaceScale=1.f;PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),false);
        P->RecordExpeditionVictory(TEXT("ShoresOfStyx"));P->RecordExpeditionVictory(TEXT("AshenDunes"));
        const auto& Destination=RogueDestinationLayout::Catalog()[Scene];Check(Game->SelectExpedition(Destination.Id),TEXT("Actual scenic destination selection: ")+Destination.Id.ToString());
        Game->StartRun();Check(Game->Phase==ERoguePhase::Playing&&Game->GetActiveMapId()==Destination.Id,TEXT("Actual scenic map starts with production geometry"));
        FVector At=FVector::ZeroVector;
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)
        {
            if(Scene==0)
            {
                // The crossing, banks and water are actual seeded Shores terrain.
                // A spawn-center sample can contain only paving and small props.
                bool Found=false;
                for(int32 Distance=0;Distance<=7&&!Found;++Distance)for(int32 Side:{1,-1})
                {
                    const int32 Column=Distance*Side;if(!RogueWaterTerrain::HasRiver(Column,Game->RunSeed))continue;
                    At=FVector(double(Column)*ARogueArena::ChunkSize+RogueWaterTerrain::RiverOffset(Column,Game->RunSeed)-90.,0,0);
                    Found=true;break;
                }
                Check(Found,TEXT("Scenic Shores anchor selects a real seeded river crossing"));
            }
            else if(Scene==1)
            {
                // Pick existing production architecture nearest the continuous
                // dry river, rather than creating a decorative capture-only prop.
                It->RefreshStreaming(Game->Hero->GetActorLocation(),true);
                TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);
                double Best=DBL_MAX;URogueArtSpriteComponent* Landmark=nullptr;
                for(auto* Piece:Art)if(Piece&&Piece->ComponentHasTag(TEXT("DuneArch")))
                {
                    const FVector Logical=It->ToLogicalPosition(Piece->GetComponentLocation());
                    const double Score=FMath::Abs(Logical.Y-RogueDunesWorld::RiverY(Logical.X,Game->RunSeed))+Logical.Size2D()*.08;
                    if(Score<Best){Best=Score;Landmark=Piece;}
                }
                Check(Landmark!=nullptr,TEXT("Scenic Dunes anchor selects a real Greek arch beside the dry river"));
                if(Landmark)
                {At=It->ToLogicalPosition(Landmark->GetComponentLocation())+RogueWorldProjection::Down().GetSafeNormal2D()*90.;At.Z=0.;}
            }
            else
            {
                // The +Y exterior faces the unchanged production camera. This
                // scenic anchor is outside the deck so the foundation, open arches
                // and water below enter the image instead of a full floor sample.
                At=FVector(6000,RogueCausewayWorld::HalfWidthAt(6000)+220.,0);
                Check(!RogueCausewayWorld::IsWalkable(At),TEXT("Scenic Causeway anchor is beside the real exterior wall at logical x=6000"));
            }
            ScenicLogicalPosition=At;At=It->ToLocalPosition(At);Game->Hero->SetActorLocation(At);It->RefreshStreaming(At,true);
            Check(It->GetActiveChunkCount()>0,TEXT("Actual map chunks are streamed around the scenic camera"));break;
        }
        Check(Game->RunSeed==Seed,TEXT("Scenic maps use the chosen reproducible seed"));
        CurrentShot=Destination.Art.ToString()+TEXT(".png");FreezeActors(true);
    }
    else
    {
        const auto& S=Scenes()[Scene];Settings->InterfaceScale=S.Reading;
        PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),S.Width,S.Height),false);
        CurrentShot=FString::Printf(TEXT("%02d-%dx%d-Text%d-%s.png"),Scene+1,S.Width,S.Height,FMath::RoundToInt(S.Reading*100),S.Name);
        if(S.Kind==0)
        {
            const FName Heroes[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
            P->SelectCharacter(Heroes[S.Index]);Game->Hero->RefreshStats();HUD->InspectedCharacterId=Heroes[S.Index];HUD->RefreshEquipmentView();Game->OpenSanctuaryMenu(2);
        }
        else if(S.Kind==1)
        {
            if(S.Index!=3){P->RecordExpeditionVictory(TEXT("ShoresOfStyx"));P->RecordExpeditionVictory(TEXT("AshenDunes"));}
            Game->SelectExpedition(TEXT("ShoresOfStyx"));Game->OpenSanctuaryMenu(0);HUD->DestinationPreviewMap=TEXT("ShoresOfStyx");
            for(int32 I=0;I<(S.Index==3?2:S.Index);++I)HUD->StepDestination(1);
        }
        else if(S.Kind==2||S.Kind==3)
        {
            PreparePowerRun(Game,S.Kind==3||S.Index==1,S.Kind==3);
            if(S.Kind==3)
            {
                HUD->NotifyHitBoxClick(TEXT("OpenEvolution"));
                if(S.Index==1)HUD->NotifyHitBoxClick(TEXT("EvolutionParent.MoonScythe"));
            }
        }
        else if(S.Kind==4)
        {
            auto& State=P->QuestState;State=FRogueQuestSaveData();State.CatalogRevision=RogueQuests::CurrentCatalogRevision;RogueQuests::InitializeBoards(State,Seed);
            const int32 Category=S.Index==2?5:1;const auto* Board=RogueQuests::Board(Category);
            if(Board&&S.Index==1)for(FName Id:Board->QuestIds)
            {FRogueQuestProgress Entry;Entry.Id=Id;Entry.Progress=RogueQuests::Find(Id)->Target;Entry.bCompleted=Entry.bRewarded=true;State.Progress.Add(Entry);}
            if(S.Index==3)
            {
                HUD->QuestAuditCategories=RogueQuestNavigation::Categories();const TCHAR* Numerals[]={TEXT("IV"),TEXT("V"),TEXT("VI"),TEXT("VII")};
                for(int32 I=0;I<4;++I)HUD->QuestAuditCategories.Add({FName(*FString::Printf(TEXT("Audit.Chapter%d"),I+4)),I+10,ERogueQuestCategoryGroup::Chapter,I+4,FString::Printf(TEXT("Chapter %s"),Numerals[I]),TEXT("Future chapter navigation fixture"),NAME_None});
            }
            Check(RogueQuests::IsValidState(State),TEXT("Quest completion/discovery fixture is valid"));
            Game->OpenSanctuaryMenu(9);HUD->QuestCategory=Category;HUD->QuestPage=0;HUD->SelectedQuest=NAME_None;HUD->RefreshQuestBoard(P);
        }
        else if(S.Kind==5){Game->OpenSanctuaryMenu(1);HUD->SelectInventoryItem(P->Inventory.IsEmpty()?FGuid():P->Inventory[0].Id);}
        else if(S.Kind==6)Game->OpenSanctuaryMenu(3);
        else
        {Game->CloseSanctuaryMenu();Game->Hero->SetActorLocation(FVector(0,70,0));Game->SanctuaryFocus=INDEX_NONE;Game->RefreshInteractionFocus();FRogueInteractionPrompt Prompt;
            Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("DifficultyLight")&&Prompt.ObjectName==TEXT("Golden Light"),TEXT("Actual Golden Light focus drives the nearby prompt"));}
        FreezeActors();
    }
    PreparedQuestState=QuestText(P->GetQuestState());PreparedObols=P->Obols;PreparedTalentRanks=P->TalentRanks;PreparedEquipped=P->Equipped;
    PC->SetMouseLocation(4,4);PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;bCursorPrepared=false;
}
bool URogueUnifiedUIAuditSubsystem::FindHit(ARogueHUD* HUD,FName Name,FVector2D& Pixel) const
{
    const auto* Box=HUD->GetHitBoxWithName(Name);if(!Box)return false;FBox2D Bounds(ForceInit);
    for(float Y=10;Y<890;Y+=6)for(float X=10;X<1430;X+=6)if(Box->Contains(HUD->UIOrigin+FVector2D(X,Y)*HUD->UIScale))Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid)return false;Pixel=HUD->UIOrigin+Bounds.GetCenter()*HUD->UIScale;return true;
}
bool URogueUnifiedUIAuditSubsystem::Click(ARogueHUD* HUD,FName Name)
{
    FVector2D Pixel;if(!FindHit(HUD,Name,Pixel)){Check(false,TEXT("Rendered action available: ")+Name.ToString());return false;}
    HUD->Pointer=(Pixel-HUD->UIOrigin)/HUD->UIScale;const auto* Hit=HUD->GetHitBoxAtCoordinates(Pixel,true);
    const bool Correct=Hit&&Hit->GetName()==Name&&HUD->CursorHitAt(Pixel)==Name;
    const bool Dispatched=HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    Check(Correct&&Dispatched,TEXT("Actual screen-coordinate click and cursor target agree: ")+Name.ToString());return Correct&&Dispatched;
}
void URogueUnifiedUIAuditSubsystem::Capture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueUnifiedReview;auto* PC=UGameplayStatics::GetPlayerController(this,0);int32 W=0,H=0;PC->GetViewportSize(W,H);
    const FIntPoint Expected=ArtOnly()?FIntPoint(1920,1080):FIntPoint(Scenes()[Scene].Width,Scenes()[Scene].Height);
    Check(FIntPoint(W,H)==Expected,TEXT("Requested viewport active: ")+CurrentShot);
    Check(FMath::IsNearlyEqual(Game->Hero->Camera->OrthoWidth,OriginalCameraWidth)&&Game->Hero->Camera->GetRelativeRotation().Equals(OriginalCameraRotation),TEXT("Production camera projection and zoom unchanged"));
    Check(!Game->Progression->IsPersistentProfile(),TEXT("Capture uses a disposable profile"));
    if(!ArtOnly())
    {
        Check(HUD->GetTextOverflowCount()==0,TEXT("Text fits allocated surfaces: ")+CurrentShot);
        Check(FMath::IsNearlyEqual(HUD->ReadingScale,Scenes()[Scene].Reading),TEXT("Requested reading scale is rendered"));
        const FVector2D Bottom=HUD->UIOrigin+FVector2D(1440,900)*HUD->UIScale;
        Check(HUD->UIOrigin.X>=-.5f&&HUD->UIOrigin.Y>=-.5f&&Bottom.X<=W+.5f&&Bottom.Y<=H+.5f,TEXT("Complete logical UI remains inside the viewport"));
        if(HUD->CursorAuditState)Check(HUD->CursorDrawState==HUD->CursorAuditState&&HUD->CursorDrawFrame+2>=GFrameCounter,TEXT("Custom cursor fixture is actually drawn above the menu"));
        const auto& S=Scenes()[Scene];
        if(S.Kind==1)
        {
            const auto& Catalog=RogueDestinationLayout::Catalog();
            Check(HUD->GetDestinationPreviewMapId()==Catalog[S.Index==3?2:S.Index].Id,TEXT("Destination preview matches the requested actual map"));
            TSet<FName> ArtIds;TSet<UTexture2D*> Textures;
            for(int32 Index=0;Index<FMath::Min(3,Catalog.Num());++Index)
            {
                const auto& Entry=Catalog[Index];UTexture2D* Texture=HUD->UIArt.FindRef(Entry.Art).Get();
                Check(Texture&&!ArtIds.Contains(Entry.Art)&&!Textures.Contains(Texture),TEXT("Destination picture owns distinct loaded production art: ")+Entry.Id.ToString()+TEXT(" / ")+Entry.Art.ToString()+TEXT(" / ")+(Texture?Texture->GetPathName():TEXT("missing")));
                ArtIds.Add(Entry.Art);if(Texture)Textures.Add(Texture);
                FVector2D Pixel;Check(FindHit(HUD,FName(*(TEXT("Expedition_")+Entry.Id.ToString())),Pixel),TEXT("Actual destination picture has its own rendered selectable hit region: ")+Entry.Id.ToString());
            }
            Check(ArtIds.Num()==3&&Textures.Num()==3,TEXT("All three current destination pictures show different production textures"));
        }
        if(S.Kind==3)Check(Game->Divinity->IsEvolutionChoiceRequired()&&Game->Divinity->GetDivineSparkCount()==1,TEXT("Captured Evolution remains required and funded"));
        if(S.Kind==4)
        {const bool Paging=RogueQuestNavigation::AllowsBoardPaging(HUD->QuestCategories(),HUD->QuestCategory);
            Check((HUD->GetHitBoxWithName(TEXT("QuestNextPage"))!=nullptr)==(Paging&&RogueQuests::BoardCount(HUD->QuestCategory)>1),TEXT("Only Mastery exposes further board pages"));
            if(S.Index==1)
                Check(HUD->bQuestKeyboardFocus&&HUD->FocusedQuest!=HUD->SelectedQuest&&!HUD->FocusedQuest.IsNone()&&HUD->UIArt.FindRef(TEXT("RefinementUI")),
                    TEXT("Completed-board capture shows keyboard focus separate from selection using the original painted square frame"));}
        if(S.Kind==7)
        {
            FRogueInteractionPrompt Prompt;FVector2D FootPixel;
            Check(Game->GetFocusedInteraction(Prompt)&&Prompt.TargetId==TEXT("DifficultyLight")&&Prompt.ObjectName==TEXT("Golden Light")&&Prompt.Action==TEXT("Choose difficulty")&&
                PC->ProjectWorldLocationToScreen(Prompt.WorldPosition,FootPixel,false)&&FootPixel.X>=0&&FootPixel.Y>=0&&FootPixel.X<W&&FootPixel.Y<H,
                TEXT("Actual Golden Light name/action and grounded prompt remain in the requested normal/enlarged viewport"));
        }
    }
    else Check(!HUD->bShowHUD&&Game->Hero->IsHidden(),TEXT("Scenic source hides the HUD and hero"));
    const bool ProfileStable=Game->Progression->Obols==PreparedObols&&Game->Progression->TalentRanks==PreparedTalentRanks&&Game->Progression->Equipped==PreparedEquipped&&QuestText(Game->Progression->GetQuestState())==PreparedQuestState;
    Check(ProfileStable,TEXT("Rendering preserves prepared costs, talents, equipment and quest progress"));
    Observations.Add(FString::Printf(TEXT("{\"file\":%s,\"width\":%d,\"height\":%d,\"reading_scale\":%.2f,\"map\":%s,\"camera_width\":%.3f,\"cursor_state\":%d,\"text_overflows\":%d,\"scenic_logical_anchor\":[%.3f,%.3f,%.3f]}"),
        *Json(CurrentShot),W,H,HUD->ReadingScale,*Json(Game->GetActiveMapId().ToString()),Game->Hero->Camera->OrthoWidth,HUD->CursorDrawState,ArtOnly()?0:HUD->GetTextOverflowCount(),ScenicLogicalPosition.X,ScenicLogicalPosition.Y,ScenicLogicalPosition.Z));
    Shots.Add(CurrentShot);ExpectedSizes.Add(Expected);FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);
    ShotAt=FPlatformTime::Seconds();bShot=true;
}
void URogueUnifiedUIAuditSubsystem::AfterCapture(ARogueGameMode* Game,ARogueHUD* HUD)
{
    using namespace RogueUnifiedReview;if(ArtOnly())return;const auto& S=Scenes()[Scene];auto* P=Game->Progression.Get();
    if(S.Kind==0){const int32 Before=P->Obols;Click(HUD,TEXT("TreeFit"));Check(Before==P->Obols&&P->TalentRanks==PreparedTalentRanks,TEXT("Fit tree never buys a talent or spends obols"));}
    if(S.Kind==1)
    {
        const FName Preview=HUD->GetDestinationPreviewMapId(),Selected=Game->SelectedMapId;
        if(S.Index==3)
        {Check(!HUD->GetHitBoxWithName(TEXT("Start")),TEXT("Locked destination supplies no enabled Enter hitbox"));HUD->NotifyHitBoxClick(TEXT("Start"));
            Check(Game->Phase==ERoguePhase::Preparation&&Game->SelectedMapId==Selected&&P->Obols==PreparedObols,TEXT("Stale Enter action cannot start a locked preview"));}
        Click(HUD,TEXT("DestinationNext"));const int32 Next=RogueDestinationLayout::Step(RogueDestinationLayout::Index(Preview),1);
        Check(HUD->GetDestinationPreviewMapId()==RogueDestinationLayout::Catalog()[Next].Id,TEXT("Next arrow advances the real carousel"));
        Click(HUD,TEXT("DestinationPrev"));Check(HUD->GetDestinationPreviewMapId()==Preview,TEXT("Previous arrow restores the preview"));
        const auto& Catalog=RogueDestinationLayout::Catalog();
        for(int32 Index=0;Index<FMath::Min(3,Catalog.Num());++Index)
        {
            const auto& Entry=Catalog[Index];const FName BeforeSelected=Game->SelectedMapId;
            const bool Unlocked=P->IsExpeditionUnlocked(Entry.Id);
            Click(HUD,FName(*(TEXT("Expedition_")+Entry.Id.ToString())));
            Check(HUD->GetDestinationPreviewMapId()==Entry.Id&&Game->SelectedMapId==(Unlocked?Entry.Id:BeforeSelected)&&Game->Phase==ERoguePhase::Preparation,
                TEXT("Real picture click previews its own map and selects it only when unlocked: ")+Entry.Id.ToString());
            if(!Unlocked)
            {
                HUD->NotifyHitBoxClick(TEXT("Start"));
                Check(Game->Phase==ERoguePhase::Preparation&&Game->SelectedMapId==BeforeSelected&&HUD->GetDestinationPreviewMapId()==Entry.Id&&P->Obols==PreparedObols,
                    TEXT("Locked picture remains inspectable and rejects even a stale Enter action: ")+Entry.Id.ToString());
            }
        }
        Click(HUD,FName(*(TEXT("Expedition_")+Preview.ToString())));
        Check(HUD->GetDestinationPreviewMapId()==Preview,TEXT("Direct picture selection restores the captured destination"));
    }
    if(S.Kind==3)
    {
        Game->TogglePause();Game->ToggleRunOverview();if(S.Index==0)HUD->NavigateRunOverviewBack();
        Check(Game->Divinity->IsEvolutionChoiceRequired()&&Game->Phase==ERoguePhase::Paused,TEXT("Back and pause cannot dismiss required Evolution"));
        if(S.Index==0){Click(HUD,TEXT("EvolutionParent.MoonScythe"));Check(HUD->SelectedEvolutionParent==TEXT("MoonScythe"),TEXT("Rendered parent control selects the eligible power"));}
        else
        {const auto Branches=RoguePowerAscension::ForParent(TEXT("MoonScythe"));if(!Branches.IsEmpty())Click(HUD,FName(*(TEXT("EvolutionSelect.")+Branches[0]->Id.ToString())));
            Check(!Game->Divinity->IsEvolutionChoiceRequired()&&Game->Divinity->GetDivineSparkCount()==0&&Game->Phase==ERoguePhase::Playing,TEXT("Rendered Evolution control spends once and resumes combat"));}
    }
    if(S.Kind==4)
    {
        const FName Before=HUD->SelectedQuest;Click(HUD,FName(*(TEXT("QuestNode_")+Before.ToString())));
        Check(QuestText(P->GetQuestState())==PreparedQuestState&&P->Obols==PreparedObols,TEXT("Inspecting a quest cannot grant completion or duplicate its reward"));
        if(S.Index==2){Click(HUD,TEXT("QuestNextPage"));Check(HUD->QuestPage==1,TEXT("Actual Mastery page control advances one logical board"));}
        else{const int32 Page=HUD->QuestPage;Check(!HUD->HandleQuestClick(TEXT("QuestNextPage"),P)&&HUD->QuestPage==Page,TEXT("Non-Mastery board paging remains rejected"));}
        if(S.Index==3){Click(HUD,TEXT("QuestNextChapters"));const auto Nav=RogueQuestNavigation::Layout(HUD->QuestCategories(),HUD->QuestCategory,HUD->QuestChapterFirst,HUD->ReadingScale);
            Check(Nav.ChapterFirst>0&&Nav.Tabs[0].CategoryIndex==1,TEXT("Future chapter overflow leaves character navigation in place"));}
    }
    Check(P->Obols==PreparedObols&&QuestText(P->GetQuestState())==PreparedQuestState,TEXT("UI inspection/navigation never spends obols or changes quest receipts"));
}
void URogueUnifiedUIAuditSubsystem::Finish()
{
    using namespace RogueUnifiedReview;if(bFinished)return;bFinished=true;
    Check(Shots.Num()==(ArtOnly()?3:Scenes().Num()),TEXT("Every bounded capture completed"));
    for(int32 I=0;I<Shots.Num();++I)Check(PngSize(Folder/Shots[I])==ExpectedSizes[I],TEXT("Saved PNG has requested dimensions: ")+Shots[I]);
    TArray<FString> FileEvidence;
    for(const auto& Pair:ProtectedFiles)
    {
        TArray<uint8> Bytes;const bool Existed=ExistingProtectedFiles.Contains(Pair.Key);
        const bool Readable=Existed&&FFileHelper::LoadFileToArray(Bytes,*Pair.Key);
        const FDateTime BeforeTime=ProtectedTimestamps.FindRef(Pair.Key),AfterTime=IFileManager::Get().GetTimeStamp(*Pair.Key);
        Check(Existed?Readable&&Bytes==Pair.Value&&BeforeTime==AfterTime:!IFileManager::Get().FileExists(*Pair.Key),TEXT("Player profile/preferences/report bytes and modification time unchanged: ")+Pair.Key);
        if(Existed)FileEvidence.Add(FString::Printf(TEXT("{\"path\":%s,\"before_bytes\":%d,\"after_bytes\":%d,\"before_sha1\":%s,\"after_sha1\":%s,\"before_modified_utc\":%s,\"after_modified_utc\":%s,\"bytes_equal\":%s}"),
            *Json(Pair.Key),Pair.Value.Num(),Bytes.Num(),*Json(FSHA1::HashBuffer(Pair.Value.GetData(),Pair.Value.Num()).ToString()),
            *Json(Readable?FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num()).ToString():TEXT("unreadable")),
            *Json(BeforeTime.ToIso8601()),*Json(AfterTime.ToIso8601()),Readable&&Bytes==Pair.Value?TEXT("true"):TEXT("false")));
    }
    for(const auto& Root:ProtectedRoots)for(const TCHAR* Directory:{TEXT("SaveGames"),TEXT("Reports"),TEXT("PlaytestReports")})
    {TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/Directory),TEXT("*"),true,false);for(const auto& File:Files)Check(ExistingProtectedFiles.Contains(File),TEXT("No player save or run report created: ")+File);}
    TArray<FString> CheckJson,ShotJson;for(const auto& C:Checks)CheckJson.Add(Json(C));for(const auto& S:Shots)ShotJson.Add(Json(S));
    const FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"mode\":%s,\"seed\":%d,\"passed\":%d,\"failures\":%d,\"checks\":%s,\"screenshots\":%s,\"observations\":%s,\"before_references\":%s,\"protected_file_evidence\":%s,\"coverage\":%s,\"limits\":%s}"),
        *Json(FDateTime::UtcNow().ToIso8601()),*Json(ArtOnly()?TEXT("destination_art_only"):TEXT("unified_ui")),Seed,Checks.Num()-Failures,Failures,
        *Array(CheckJson),*Array(ShotJson),*Array(Observations),*Array(BeforeReferences),*Array(FileEvidence),
        *Json(ArtOnly()?TEXT("Three real production destinations at normal fixed camera, chosen seed, actors/HUD hidden. Shores seeded river crossing; Dunes production Greek arch near dry river; Causeway logical x=6000 beside its +Y exterior wall and depths. Scenic anchors are recorded; screenshot inspection still establishes composition quality."):
            TEXT("Four character talent trees; three distinct loaded destination pictures with real individual click selection, unlocked/locked previews and previous/next controls; actual scroll acquisition; purchased upgrades; real three-purchase eligibility and required Spark Evolution; fresh/completed/Mastery quest boards; future chapter overflow; equipment; settings; Golden Light; 1920x1080,1600x900,2560x1080 and text scales 1,1.35,1.6.")),
        *Json(TEXT("Graphics review is bounded to these samples, not all animation poses or a gameplay balance suite. Cursor images use an explicit transient pointer/hand/grasp graphics fixture; screen hit dispatch is checked separately. Offscreen unattended audio policy checks do not certify audibility, audio output latency or human keyboard/controller operation. No EndRun, packaging or final playable game launch is performed by this audit.")));
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE UNIFIED UI COMPLETE shots=%d failures=%d report=%s"),Shots.Num(),Failures,*(Folder/TEXT("Report.json")));
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueUnifiedUIAuditSubsystem::Tick(float DeltaTime)
{
    using namespace RogueUnifiedReview;if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>240){Check(false,TEXT("Bounded UI review completes before timeout"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!HUD||!Settings||!Game->Progression||!Game->Hero||!Game->Hero->Camera||Now-Started<3)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueUnifiedUILabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        if(!FParse::Value(FCommandLine::Get(),TEXT("RogueUnifiedUIOutput="),Folder))Folder=FPaths::ProjectSavedDir()/TEXT("Validation/UnifiedUI")/FPaths::MakeValidFileName(Label);
        Folder=FPaths::ConvertRelativePathToFull(Folder);IFileManager::Get().MakeDirectory(*Folder,true);ProtectPlayerFiles();
        Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Unattended startup uses transient profiles and preferences"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        OriginalCameraWidth=Game->Hero->Camera->OrthoWidth;OriginalCameraRotation=Game->Hero->Camera->GetRelativeRotation();
        if(!ArtOnly())
        {
            // Verify real coordinate hit dispatch for inert regions, including
            // prefix/suffix families. Cursor and click audio share this policy.
            int32 Index=0;
            for(FName Name:{FName(TEXT("TalentDetails")),FName(TEXT("GearDragBlock")),FName(TEXT("KeywordBlock")),FName(TEXT("KeywordShield")),FName(TEXT("KeywordChildShield")),FName(TEXT("KeywordScrollParent")),FName(TEXT("InventoryScrollArea"))})
            {
                const FVector2D At=HUD->UIOrigin+FVector2D(10.f+Index++*20.f,10.f)*HUD->UIScale;
                HUD->AddHitBox(At,FVector2D(16.f,16.f)*HUD->UIScale,Name,true,1000);
                const FVector2D Pixel=At+FVector2D(8.f,8.f)*HUD->UIScale;
                const auto* Hit=HUD->GetHitBoxAtCoordinates(Pixel,true);
                Check(Hit&&Hit->GetName()==Name&&HUD->CursorHitAt(Pixel).IsNone()&&!RogueSelectionStyle::IsActionableHit(Name),
                    TEXT("Inert hit region has neither action cursor nor click feedback: ")+Name.ToString());
            }
        }
        for(FName Cue:{FName(TEXT("UIHover")),FName(TEXT("UIClick")),FName(TEXT("UIUndo"))})
        {FRogueAudioPolicy Policy;Check(FRogueAudio::GetCuePolicy(Cue,Policy)&&Policy.bImmediate&&Policy.Cooldown==0.f,TEXT("UI cue is admitted immediately without replay cooldown: ")+Cue.ToString());}
    }
    if(!bPrepared){Prepare(Game,HUD,Settings);return;}
    if(Now-PreparedAt<.55||GFrameCounter<=PreparedFrame+4)return;
    if(!ArtOnly()&&!bCursorPrepared)
    {
        const auto& S=Scenes()[Scene];FName Target=S.Kind==0?FName(TEXT("TreeFit")):S.Kind==1?FName(TEXT("DestinationNext")):S.Kind==2?FName(TEXT("Boon0")):
            S.Kind==3?(S.Index==0?FName(TEXT("EvolutionParent.MoonScythe")):FName(*(TEXT("EvolutionSelect.")+RoguePowerAscension::ForParent(TEXT("MoonScythe"))[0]->Id.ToString()))):
            S.Kind==4?FName(*(TEXT("QuestNode_")+HUD->SelectedQuest.ToString())):FName(TEXT("CloseSanctuary"));
        FVector2D Pixel;if(FindHit(HUD,Target,Pixel))
        {HUD->CursorAuditState=Scene%3+1;HUD->CursorAuditPosition=Pixel;HUD->Pointer=(Pixel-HUD->UIOrigin)/HUD->UIScale;PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));}
        if(S.Kind==4&&S.Index==1)
        {
            const auto* Board=RogueQuests::Board(HUD->QuestCategory,HUD->QuestPage);
            if(Board)for(FName Id:Board->QuestIds)if(Id!=HUD->SelectedQuest)
            {HUD->FocusedQuest=Id;HUD->bQuestKeyboardFocus=true;HUD->QuestLastPointer=HUD->Pointer;break;}
        }
        bCursorPrepared=true;PreparedAt=Now;PreparedFrame=GFrameCounter;return;
    }
    if(!bShot){Capture(Game,HUD);return;}
    if(Now-ShotAt<.3)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024&&Now-ShotAt<5)return;
    AfterCapture(Game,HUD);++Scene;
    if(Scene>=(ArtOnly()?3:Scenes().Num())){Finish();return;}bPrepared=false;
}
