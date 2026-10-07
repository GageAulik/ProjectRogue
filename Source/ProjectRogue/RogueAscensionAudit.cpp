#include "RogueAscensionAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RoguePowerUpgrades.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerScrolls.h"
#include "RogueExpedition.h"
#include "RogueSettings.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueVFX.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "RogueHUD.h"
#include "RoguePickup.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "RogueDivineSparkArt.h"
#include "RogueMaps.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
#include "UObject/StrongObjectPtr.h"

namespace RogueAscensionReview
{
int32 CaptureFPS()
{
    int32 Rate=4;FParse::Value(FCommandLine::Get(),TEXT("RogueAscensionCaptureFPS="),Rate);
    return Rate==12?12:4;
}
int32 CaptureFrames(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionCompact"))?3:CaptureFPS()*5+1;}
constexpr float TargetLife=10000000.f;
FString AscensionJson(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Value+TEXT("\"");
}
FString Array(const TArray<FString>& Values){return TEXT("[")+FString::Join(Values,TEXT(","))+TEXT("]");}
FString ClipName(FName Id){return Id.ToString().Replace(TEXT("PowerAscension."),TEXT(""));}
bool BossScene(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionBoss"));}
bool InvestedScene(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionInvested"));}
bool ReducedScene(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionReduced"));}
bool UIOnly(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionUIOnly"));}
bool CatalogScene(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionCatalog"));}
bool CompactScene(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionCompact"));}
bool RoadStress(){return FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionRoadStress"));}
struct FPresentationMaterials
{
    TArray<TStrongObjectPtr<UMaterialInterface>> Materials;
    double LoadedAt=FPlatformTime::Seconds();bool bLogged=false;
    FPresentationMaterials()
    {
        for(const TCHAR* Path:{TEXT("/Game/Art/SpellEffects/M_MoltenRiver.M_MoltenRiver"),TEXT("/Game/Art/SpellEffects/M_PowerThread.M_PowerThread"),TEXT("/Game/Art/SpellEffects/M_PowerContour.M_PowerContour")})
        {
            auto* Material=LoadObject<UMaterialInterface>(nullptr,Path);Materials.Emplace(Material);
#if WITH_EDITOR
            // UE's on-demand shader path can load an incomplete map without
            // queuing compilation until draw demand. The readiness gate runs
            // before that first draw, so explicitly queue these audit shaders.
            if(auto* Base=Cast<UMaterial>(Material);Base&&!Base->IsComplete()&&!Base->IsCompiling())
            {FMaterialUpdateContext Update;Update.AddMaterial(Base);Base->ForceRecompileForRendering(EMaterialShaderPrecompileMode::Background);}
#endif
        }
    }
    bool Ready() const
    {for(const auto& Material:Materials)if(!Material.IsValid()||!Material->IsComplete()||Material->IsCompiling())return false;return true;}
    FString State() const
    {
        TArray<FString> States;for(const auto& Material:Materials)States.Add(FString::Printf(TEXT("%s loaded=%d complete=%d compiling=%d"),
            Material.IsValid()?*Material->GetName():TEXT("missing material"),Material.IsValid(),Material.IsValid()&&Material->IsComplete(),Material.IsValid()&&Material->IsCompiling()));
        return FString::Join(States,TEXT("; "));
    }
};
FPresentationMaterials& PresentationMaterials(){static FPresentationMaterials Resident;return Resident;}
bool Companion(FName Id)
{return Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack")||Id==TEXT("ArmyOfForgotten")||Id==TEXT("ProcessionOfStyx");}
const RoguePowerAscension::FDefinition* CaptureDefinition(FName Id)
{
    if(const auto* Evolution=RoguePowerAscension::Find(Id))return Evolution;
    if(!CatalogScene())return nullptr;
    static const TArray<RoguePowerAscension::FDefinition> Parents=[]
    {
        TArray<RoguePowerAscension::FDefinition> Out;
        for(const auto& P:URogueDivinity::GetDefinitions())if(URogueDivinity::GetCategory(P.Id)==ERoguePowerCategory::Power&&!Companion(P.Id))
        {auto& D=Out.AddDefaulted_GetRef();D.Id=D.ParentId=P.Id;D.Name=P.Name;D.Description=P.Description;}
        return Out;
    }();
    return Parents.FindByPredicate([Id](const auto& D){return D.Id==Id;});
}
}
bool URogueAscensionAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueAscensionAudit"));}
bool URogueAscensionAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueAscensionAudit::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE ASCENSION AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueAscensionAudit::ProtectPlayerFiles()
{
    ProtectedRoots={FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved")),FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Packaged/Windows/ProjectRogue/Saved"))};
    for(const auto& Root:ProtectedRoots)
    {
        TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const TCHAR* Relative:{TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
        {const FString Path=Root/Relative;if(IFileManager::Get().FileExists(*Path))Files.Add(Path);else AbsentFiles.Add(Path);}
        for(const auto& File:Files){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*File),TEXT("Player file readable: ")+File);ProtectedFiles.Add(File,MoveTemp(Bytes));}
    }
}
void URogueAscensionAudit::FreezeActors()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* Sprite:Sprites)Sprite->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* Sprite:Art)Sprite->SetComponentTickEnabled(false);
    }
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(Game&&Game->Summons)Game->Summons->SetComponentTickEnabled(false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
bool URogueAscensionAudit::FindFixtureGround(ARogueGameMode* Game)
{
    Aim=RogueWorldProjection::Right().GetSafeNormal2D();Side=RogueWorldProjection::Down().GetSafeNormal2D();
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
    const FVector Start=Game->Hero->GetActorLocation();
    for(int32 Ring=0;Ring<=8;++Ring)for(int32 I=0;I<(Ring?24:1);++I)
    {
        const FVector Candidate=Start+FVector::ForwardVector.RotateAngleAxis(I*15.f,FVector::UpVector)*(Ring*256.f);
        if(Arena)Arena->RefreshStreaming(Candidate,true);
        bool Clear=ARogueArena::IsPositionClear(Candidate,36.f,this);
        for(int32 J=0;J<16&&Clear;++J)
        {
            const FVector P=Candidate+Aim.RotateAngleAxis(J*22.5f,FVector::UpVector)*230.f;
            Clear=ARogueArena::IsPositionClear(P,24.f,this)&&ARogueHero::HasClearMeleePath(this,Candidate,P,8.f);
        }
        if(Clear){Origin=Candidate;return true;}
    }
    return false;
}
void URogueAscensionAudit::Prepare(ARogueGameMode* Game)
{
    using namespace RogueAscensionReview;const auto* Definition=CaptureDefinition(Selected[Clip]);
    if(!Definition){Check(false,TEXT("Requested branch exists"));Finish();return;}
    auto* D=Game->Divinity.Get();auto* Hero=Game->Hero.Get();
    Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->Progression->SelectCharacter(TEXT("Hecate"));
    for(ARogueEnemy* Enemy:Game->Enemies)if(IsValid(Enemy))Enemy->Destroy();Game->Enemies.Reset();Game->Boss=nullptr;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();if(Game->Summons)Game->Summons->Reset();
    D->Reset();Game->BoonRanks.Init(0,D->GetDefinitions().Num());Game->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    Game->BoonChoices.Reset();Game->BoonChoiceRarities.Reset();Game->ActivePowerScrollId=0;Game->AnnouncementRemaining=0.f;
    Hero->ResetForRun();Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,Origin+Aim*1000.f);
    Hero->Sprite->SetWorldFacing(Aim);Game->Level=20;Game->RunTime=480.f;
    Game->BoonRanks[D->FindPower(Definition->ParentId)]=1;
    // Isolated visual fixture seeds earned eligibility; state automation exercises purchases.
    if(Definition->Branch)
    {
        D->EvolutionImprovements.Add(Definition->ParentId,3);D->DivineSparkCount=1;
        Game->bRunOverviewOpen=true;Game->Phase=ERoguePhase::Paused;
        Check(D->TryAscend(Definition->Id),TEXT("Real selection transaction commits: ")+Definition->Id.ToString());
    }
    Game->bRunOverviewOpen=false;Game->Phase=ERoguePhase::Playing;D->EvolutionNotices.Reset();
    const auto Give=[&](FName Id,int32 Rank=1){const int32 Index=D->FindPower(Id);if(Index!=INDEX_NONE)Game->BoonRanks[Index]=Rank;};
    if(Definition->ParentId==TEXT("MoonScythe"))
    {Give(TEXT("PowerEvolution.MoonScythe.TwinMoons"),2);Give(TEXT("PowerEvolution.MoonScythe.ReturnFlight"));}
    if(Definition->ParentId==TEXT("Thornlash"))Give(TEXT("PowerEvolution.Thornlash.Branching"));
    if(Definition->ParentId==TEXT("Thunderbolt"))Give(TEXT("Stormchain"),2);
    if(InvestedScene())
    {
        if(Definition->ParentId==TEXT("FuneralRites"))
        {
            // Funeral Rites requires supporting summon ownership even when
            // its parent rank is already seeded. Acquire a real compatible
            // support Power through the production scroll transaction. Keep
            // this soul reserve dormant so its damage/art cannot contaminate
            // the isolated Funeral Rites presentation capture.
            const int32 Support=D->FindPower(TEXT("SoulHarvest"));
            Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices(ERogueChoiceSource::PowerScroll);
            Game->BoonChoices={Support};Game->BoonChoiceRarities={ERogueRarity::Common};
            Check(D->AcquireChoice(0),TEXT("Actual supporting summon ownership for invested Funeral Rites: SoulHarvest"));
            D->Souls=D->SoulKills=0;D->Timers.Add(TEXT("PassiveSoul"),1000.f);
        }
        const auto Buy=[&](int32 Index)
        {
            const ERogueRarity Quality=RoguePowerEvolution::Find(D->GetDefinitions()[Index].Id)?ERogueRarity::Common:ERogueRarity::Legendary;
            Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();Game->BoonChoices={Index};Game->BoonChoiceRarities={Quality};
            const bool Acquired=D->AcquireChoice(0);Check(Acquired,TEXT("Actual invested purchase: ")+D->GetDefinitions()[Index].Id.ToString());return Acquired;
        };
        const int32 ParentIndex=D->FindPower(Definition->ParentId);const auto& Parent=D->GetDefinitions()[ParentIndex];
        if(!Parent.bLegendaryOnly)
            while(D->GetRank(Parent.Id)<Parent.MaxRank)if(!Buy(ParentIndex))break;
        Game->BoonRarities[ParentIndex]=ERogueRarity::Legendary;
        // Preserve exclusions and mastery gates. Repeatable legal tracks receive
        // five purchases; record actual owned ranks rather than claiming every
        // mutually exclusive specialization can coexist.
        for(int32 Pass=0;Pass<2;++Pass)for(int32 Index=0;Index<D->GetDefinitions().Num();++Index)
        {
            const auto& Upgrade=D->GetDefinitions()[Index];if(D->GetPowerParent(Upgrade.Id)!=Parent.Id)continue;
            const int32 Limit=Upgrade.MaxRank>0?Upgrade.MaxRank:5;
            while(D->GetRank(Upgrade.Id)<Limit&&D->IsEligible(Index))if(!Buy(Index))break;
        }
        Game->Phase=ERoguePhase::Playing;D->EvolutionNotices.Reset();
    }
    Hero->RefreshStats();Hero->Health=Hero->Stats.MaxHealth;
    Targets.Reset();ProjectileOrigins.Reset();FrameReports.Reset();Frame=0;SimulationTime=Damage=MaxTravel=0.f;
    MaxProjectiles=MaxSummonAttacks=VisualFrames=0;bTriggered=false;
    const auto Add=[&](FVector P,int32 Kind)
    {
        if(!ARogueArena::IsPositionClear(P,24.f,this))return;
        auto* Enemy=GetWorld()->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);if(!Enemy)return;
        Enemy->Initialize(Kind,1.f);Enemy->Health=Enemy->MaxHealth=TargetLife;Enemy->SetActorTickEnabled(false);
        Game->Enemies.Add(Enemy);Targets.Add(Enemy);
    };
    if(BossScene())Add(Origin+Aim*130.f,5);
    else
    {
    for(int32 Ring=0;Ring<3;++Ring)for(int32 I=0;I<12;++I)
        Add(Origin+Aim.RotateAngleAxis(I*30.f,FVector::UpVector)*(100.f+Ring*75.f),0);
    for(int32 Row=-1;Row<=1;++Row)for(int32 I=0;I<4;++I)Add(Origin+Aim*(320.f+I*70.f)+Side*(Row*65.f),0);
    Add(Origin+Aim*300.f+Side*100.f,4);
    }
    Check(Targets.Num()>=(BossScene()?1:24),TEXT("Requested target scene has reachable enemies: ")+ClipName(Definition->Id));
    TargetOrigins.Reset();for(auto E:Targets)TargetOrigins.Add(E->GetActorLocation());
    if(Definition->ParentId==TEXT("SoulHarvest"))D->Souls=12;
    D->Tick(.001f);if(!InvestedScene())D->Timers.Add(Definition->ParentId,1000.f);
    if(Definition->ParentId==TEXT("IonSparks")||Definition->ParentId==TEXT("SearingBrand")||Definition->ParentId==TEXT("Retaliation")||Definition->ParentId==TEXT("FuneralRites")||Definition->ParentId==TEXT("WrathOfAres"))D->Timers.Add(Definition->ParentId,0.f);
    if(RoadStress()&&Definition->ParentId==TEXT("CinderTrail"))
    {
        // Presentation stress, deliberately separate from legal movement/build
        // evidence: 64 overlapping capsules with a short captured expiry.
        D->CinderPatches.Reset();D->bCinderTracking=true;D->CinderLastPosition=Hero->GetActorLocation();
        const auto Profile=D->GetCinderTrailProfile();float Along=0.f;
        for(int32 I=0;I<64;++I)
        {
            const FVector At=Origin+Aim.RotateAngleAxis(I*1080.f/63.f,FVector::UpVector)*145.f;
            if(I)Along+=FVector::Dist2D(D->CinderPatches.Last().Origin,At);
            auto& Patch=D->CinderPatches.AddDefaulted_GetRef();Patch.Origin=At;Patch.VisualKey=FName(*FString::Printf(TEXT("RoadStress%d"),I));
            Patch.Radius=Profile.Radius;Patch.Duration=4.2f;Patch.VisualDistance=Along;
        }
        D->TickCinderTrail(0.f);
    }
    ARogueVFXSystem::Get(this)->Tick(.001f);Sample(Game);FreezeActors();
    bPrepared=true;bShot=false;PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;
    if(CompactScene())Advance(Game);
}
void URogueAscensionAudit::Advance(ARogueGameMode* Game)
{
    const auto* Definition=RogueAscensionReview::CaptureDefinition(Selected[Clip]);if(!Definition)return;
    const FName Id=Definition->ParentId;auto* D=Game->Divinity.Get();auto* Hero=Game->Hero.Get();
    const bool Triggered=Id==TEXT("IonSparks")||Id==TEXT("Retaliation")||Id==TEXT("Riptide")||Id==TEXT("DivineReprisal")||Id==TEXT("FuneralRites")||Id==TEXT("WildHunt")||Id==TEXT("WrathOfAres")||Id==TEXT("UnbrokenOath");
    const float Samples[]={Id==TEXT("SearingBrand")?1.3f:Triggered?.25f:.1f,1.7f,4.8f};
    const int32 Steps=RogueAscensionReview::CompactScene()?FMath::Max(0,FMath::RoundToInt((Samples[FMath::Clamp(Frame,0,2)]-SimulationTime)*60.f)):60/RogueAscensionReview::CaptureFPS();
    for(int32 Step=0;Step<Steps;++Step)
    {
        constexpr float Dt=1.f/60.f;SimulationTime+=Dt;
        if(Id==TEXT("CinderTrail")||Id==TEXT("MoonScythe"))
        {
            const float MoveTime=RogueAscensionReview::RoadStress()?FMath::Min(2.2f,SimulationTime):SimulationTime;
            const FVector Desired=Id==TEXT("CinderTrail")?Origin+Aim*(FMath::Sin(MoveTime)*170.f)+Side*(FMath::Sin(MoveTime*2.f)*65.f):Origin+Side*85.f*FMath::Sin(MoveTime);
            Hero->SetActorLocation(ARogueArena::ResolveMovement(Hero->GetActorLocation(),Desired,24.f,this));
            if(RogueAscensionReview::RoadStress())D->CinderLastPosition=Hero->GetActorLocation();
        }
        if(!bTriggered&&SimulationTime>=(Id==TEXT("SearingBrand")?1.2f:.2f))
        {
            bTriggered=true;auto* Target=Targets.IsEmpty()?nullptr:Targets[0].Get();
            if((Id==TEXT("IonSparks")||Id==TEXT("SearingBrand"))&&Target)D->OnPrimaryHit(Target,100.f,true);
            else if(Id==TEXT("Riptide")||Id==TEXT("DivineReprisal")||Id==TEXT("WildHunt"))D->OnPrimaryVolley(Aim,60);
            else if(Id==TEXT("Retaliation"))D->OnHeroDamaged(1.f);
            else if(Id==TEXT("FuneralRites")&&Target)D->OnEnemyKilled(Target->GetActorLocation(),false,false,true);
            else if(Id==TEXT("WrathOfAres")&&Target)D->OnEnemyKilled(Target->GetActorLocation(),true,false,false);
            else if(Id==TEXT("UnbrokenOath")){Hero->Health=Hero->Stats.MaxHealth*.1f;D->Timers.Add(Id,0.f);}
        }
        for(int32 I=0;I<Targets.Num();++I)if(auto* E=Targets[I].Get();IsValid(E)&&!E->bDead)
            E->SetActorLocation(ARogueArena::ResolveMovement(E->GetActorLocation(),TargetOrigins[I]+Side*(FMath::Sin(SimulationTime*1.3f+I)*45.f),E->CollisionRadius,this));
        D->Tick(Dt);
        if(Game->Summons)Game->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
        TArray<TWeakObjectPtr<ARogueSummon>> Allies;
        for(TActorIterator<ARogueSummon> It(GetWorld());It;++It)if(It->IsActive())Allies.Add(*It);
        for(auto Ally:Allies)if(Ally.IsValid())Ally->Tick(Dt);
        TArray<TWeakObjectPtr<ARogueProjectile>> Projectiles;
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())Projectiles.Add(*It);
        for(auto Shot:Projectiles)if(Shot.IsValid()&&!Shot->IsActorBeingDestroyed())Shot->Tick(Dt);
        ARogueVFXSystem::Get(this)->Tick(Dt);Hero->Sprite->AdvanceAnimation(Dt);Sample(Game);
    }
    FreezeActors();bShot=false;PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;
}
void URogueAscensionAudit::Sample(ARogueGameMode* Game)
{
    using namespace RogueAscensionReview;Damage=0.f;
    for(auto Target:Targets)if(Target.IsValid())Damage+=FMath::Max(0.f,TargetLife-Target->Health);
    int32 Projectiles=0,SummonAttacks=0;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())
    {
        ++Projectiles;auto& Start=ProjectileOrigins.FindOrAdd(*It,It->GetActorLocation());
        MaxTravel=FMath::Max(MaxTravel,float(FVector::Dist2D(Start,It->GetActorLocation())));
    }
    for(TActorIterator<ARogueSummon> It(GetWorld());It;++It)if(It->IsActive())SummonAttacks+=It->GetAscensionAttackCount();
    MaxProjectiles=FMath::Max(MaxProjectiles,Projectiles);MaxSummonAttacks=FMath::Max(MaxSummonAttacks,SummonAttacks);
    if(auto* VFX=ARogueVFXSystem::Get(this,false))VisualFrames=FMath::Max(VisualFrames,VFX->GetSnapshot().FrameChanges);
}
void URogueAscensionAudit::FinishClip(ARogueGameMode* Game)
{
    using namespace RogueAscensionReview;Sample(Game);const auto& Runtime=Game->Divinity->GetAscensionRuntime();
    const auto* Definition=CaptureDefinition(Selected[Clip]);
    const bool Delivered=Damage>0.f;Check(Delivered,TEXT("Recorded actual enemy damage: ")+ClipName(Selected[Clip]));
    Check((Definition->Branch==0&&Delivered)||Runtime.GetCommittedCastCount()>0||MaxSummonAttacks>0||MaxProjectiles>0,
        TEXT("Observed transformed cast, projectile or summon attack: ")+ClipName(Selected[Clip]));
    ClipReports.Add(FString::Printf(TEXT("{\"id\":%s,\"parent\":%s,\"branch\":%d,\"frames\":%d,\"seconds\":%.4f,\"actual_damage\":%.4f,\"casts\":%d,\"hits\":%d,\"summon_attacks\":%d,\"max_projectiles\":%d,\"max_projectile_travel\":%.4f,\"vfx_frame_changes\":%d,\"frame_observations\":%s}"),
        *AscensionJson(Selected[Clip].ToString()),*AscensionJson(Definition->ParentId.ToString()),Definition->Branch,Frame,SimulationTime,Damage,
        Runtime.GetCommittedCastCount(),Runtime.GetDeliveredHitCount(),MaxSummonAttacks,MaxProjectiles,MaxTravel,VisualFrames,*Array(FrameReports)));
}
void URogueAscensionAudit::PrepareUI(ARogueGameMode* Game)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!HUD){Check(false,TEXT("Real game HUD available for evolution UI"));Finish();return;}
    auto* D=Game->Divinity.Get();auto* Hero=Game->Hero.Get();
    if(UIStage==0)
    {
        Game->bRunOverviewOpen=false;Game->Phase=ERoguePhase::Playing;
        Game->ActiveMapId=RogueMaps::Dunes();Game->MaximumEnemies=FMath::Max(1,Game->MaximumEnemies);
        D->Reset();if(Game->Summons)Game->Summons->Reset();
        for(ARogueEnemy* E:Game->Enemies)if(IsValid(E))E->Destroy();Game->Enemies.Reset();
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
        Game->BoonRanks.Init(0,D->GetDefinitions().Num());Game->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
        Hero->SetActorLocation(Origin);
        // UI capture teleports while actor ticking is suspended. Refresh the
        // destination floor before capturing the second resolution's marker.
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)
        {It->SetExpeditionMap(RogueMaps::Dunes());It->RefreshStreaming(Origin,true);}
        D->StartDivineSpark();HUD->ResetRunOverview();
        PC->ConsoleCommand(Resolution==0?TEXT("r.SetRes 1920x1080w"):TEXT("r.SetRes 1600x900w"),false);
        CurrentShot=FString::Printf(TEXT("UI-%d-SparkMarker.png"),Resolution==0?1920:1600);
    }
    else if(UIStage==1)
    {
        FVector P;if(D->GetDivineSparkMarker(P))
        {
            Hero->SetActorLocation(P-Side*160.f);
            for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Hero->GetActorLocation(),true);
            D->TickDivineSpark(1.f);
            Check(D->GetDivineSparkActor()!=nullptr,TEXT("Actual Spark actor appears on reachable terrain"));
            auto* Spark=D->GetDivineSparkActor();
            auto* Shell=Spark?Spark->DivineSparkShield.Get():nullptr;
            Check(Spark&&Spark->IsDivineSparkShielded()&&Shell&&Shell->IsRegistered()&&Shell->IsVisible()&&Shell->GetStaticMesh()&&Shell->GetMaterial(0),
                TEXT("Ineligible Spark owns a registered visible shield mesh and player-bubble material"));
            if(Shell)UE_LOG(LogTemp,Display,TEXT("ROGUE SPARK SHELL visible=%d registered=%d mesh=%s material=%s scale=%s location=%s"),
                Shell->IsVisible(),Shell->IsRegistered(),*GetNameSafe(Shell->GetStaticMesh()),*GetNameSafe(Shell->GetMaterial(0)),
                *Shell->GetComponentScale().ToString(),*Shell->GetComponentLocation().ToString());
        }
        CurrentShot=FString::Printf(TEXT("UI-%d-SparkWorld.png"),Resolution==0?1920:1600);
    }
    else if(UIStage==2)
    {
        Hero->SetActorLocation(Origin);
        Game->BoonRanks[D->FindPower(TEXT("MoonScythe"))]=1;D->StartRunChoices();
        const int32 Volley=D->FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
        for(int32 I=0;I<3;++I)
        {
            Game->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();Game->BoonChoices={Volley};Game->BoonChoiceRarities={ERogueRarity::Common};
            Check(D->AcquireChoice(0),TEXT("UI fixture purchases Lunar Volley through actual commitment"));
        }
        D->GenerateChoices();Game->BoonChoices={Volley};Game->BoonChoiceRarities={ERogueRarity::Common};Game->Phase=ERoguePhase::ChoosingBoon;
        D->EvolutionNoticeRemaining=30.f;
        CurrentShot=FString::Printf(TEXT("UI-%d-QueuedThirdUpgradeNotice.png"),Resolution==0?1920:1600);
    }
    else if(UIStage==3)
    {
        Game->Phase=ERoguePhase::Playing;D->EvolutionNotices.Reset();
        FVector P;D->GetDivineSparkMarker(P);Hero->SetActorLocation(P-Side*160.f);
        for(TActorIterator<ARogueArena> It(GetWorld());It;++It)It->RefreshStreaming(Hero->GetActorLocation(),true);
        D->RefreshDivineSparkPresentation();
        const auto Guards=Game->Enemies;
        for(ARogueEnemy* E:Guards)if(IsValid(E)&&D->IsDivineSparkGuard(E))
            for(int32 Hit=0;Hit<3&&!E->bDead;++Hit)E->TakeHit(E->MaxHealth*1000.f,false);
        if(auto* Spark=D->GetDivineSparkActor())
        {Spark->Tick(.4f);Check(!Spark->IsDivineSparkShielded(),TEXT("Guard defeat plus three upgrades drops the actual world shield"));}
        D->EvolutionNotices.Reset();Game->AnnouncementRemaining=0.f;
        CurrentShot=FString::Printf(TEXT("UI-%d-SparkShieldDropped.png"),Resolution==0?1920:1600);
    }
    else if(UIStage==4)
    {
        if(auto* Spark=D->GetDivineSparkActor())
        {Hero->SetActorLocation(Spark->GetActorLocation());Check(Spark->TryCollect(),TEXT("UI fixture uses genuine eligible pickup"));}
        Check(D->IsEvolutionChoiceRequired()&&Game->bRunOverviewOpen&&Game->Phase==ERoguePhase::Paused,TEXT("Pickup immediately opens mandatory selection"));
        Game->ToggleRunOverview();Game->TogglePause();HUD->NavigateRunOverviewBack();
        Check(D->IsEvolutionChoiceRequired()&&Game->Phase==ERoguePhase::Paused,TEXT("Back and pause cannot dismiss the required selection"));
        CurrentShot=FString::Printf(TEXT("UI-%d-MandatoryEvolution.png"),Resolution==0?1920:1600);
    }
    else if(UIStage==5)
    {
        for(FName Id:{FName(TEXT("Thunderbolt")),FName(TEXT("BirdSwarm")),FName(TEXT("StoneWard")),FName(TEXT("Thornlash")),FName(TEXT("AlphaPack"))})
        {Game->BoonRanks[D->FindPower(Id)]=1;D->EvolutionImprovements.Add(Id,3);}
        HUD->NotifyHitBoxClick(TEXT("OpenEvolution"));
        CurrentShot=FString::Printf(TEXT("UI-%d-AllSixEligible.png"),Resolution==0?1920:1600);
    }
    else if(UIStage==6)
    {
        HUD->NotifyHitBoxClick(TEXT("EvolutionParent.MoonScythe"));
        CurrentShot=FString::Printf(TEXT("UI-%d-BranchChoice.png"),Resolution==0?1920:1600);
    }
    else
    {
        HUD->NotifyHitBoxClick(FName(*(TEXT("EvolutionSelect.")+RoguePowerAscension::ForParent(TEXT("MoonScythe"))[0]->Id.ToString())));
        Check(!D->IsEvolutionChoiceRequired()&&!Game->bRunOverviewOpen&&Game->Phase==ERoguePhase::Playing&&D->GetDivineSparkCount()==0,
            TEXT("Valid selection spends once and resumes immediately"));
        CurrentShot=FString::Printf(TEXT("UI-%d-EvolutionCommitted.png"),Resolution==0?1920:1600);
    }
    HUD->bShowHUD=true;PC->SetMouseLocation(4,4);FreezeActors();bPrepared=true;bShot=false;PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;
}
void URogueAscensionAudit::Finish()
{
    using namespace RogueAscensionReview;if(bFinished)return;bFinished=true;
    Check(UIOnly()||ClipReports.Num()==Selected.Num(),TEXT("Every requested Evolution clip completed"));
    Check(UIOnly()||Shots.Num()==Selected.Num()*CaptureFrames(),TEXT("Every requested sampled gameplay frame was captured"));
    Check(CatalogScene()||RoadStress()||UIShots.Num()==16,TEXT("Requested UI or catalog capture scope completed"));
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file unchanged: ")+Pair.Key);}
    for(const auto& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No absent preferences created: ")+Path);
    for(const auto& Root:ProtectedRoots)
    {TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);for(const auto& File:Files)Check(ProtectedFiles.Contains(File),TEXT("No player save created: ")+File);}
    TArray<FString> QuotedChecks,QuotedUI;for(const auto& Entry:Checks)QuotedChecks.Add(AscensionJson(Entry));for(const auto& Entry:UIShots)QuotedUI.Add(AscensionJson(Entry));
    const FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"capture_fps\":%d,\"simulation_hz\":60,\"camera_width\":%.4f,\"catalog_scene\":%s,\"compact_samples\":%s,\"invested_scene\":%s,\"reduced_effects\":%s,\"road_overlap_stress\":%s,\"fixture\":\"Transient parent powers, seeded earned eligibility for real Evolution transactions, controlled high-Life moving targets, fixed-step production attacks and real trigger callbacks. Invested uses maximum parent rank/rarity and legal compatible upgrades, five purchases for repeatable tracks; exclusions/mastery gates remain. Invested Funeral Rites actually acquires supporting SoulHarvest ownership and holds its passive soul reserve dormant to isolate Funeral Rites damage and art. Compact captures sample initial release, 1.7s and 4.8s, not uniform video. Road stress seeds 64 synthetic overlapping live patches expiring at 4.2s and suppresses new painting; movement turns then stops at 2.2s. Not acquisition, balance or human-playtest evidence.\",\"checks\":%s,\"clips\":%s,\"ui_shots\":%s}"),
        *AscensionJson(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,CaptureFPS(),CameraWidth,CatalogScene()?TEXT("true"):TEXT("false"),CompactScene()?TEXT("true"):TEXT("false"),InvestedScene()?TEXT("true"):TEXT("false"),ReducedScene()?TEXT("true"):TEXT("false"),RoadStress()?TEXT("true"):TEXT("false"),*Array(QuotedChecks),*Array(ClipReports),*Array(QuotedUI));
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE ASCENSION AUDIT COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueAscensionAudit::Tick(float DeltaTime)
{
    using namespace RogueAscensionReview;if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>2400){Check(false,TEXT("Evolution recording finishes within its time limit"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!PC||!Settings||!Game->Hero||!Game->Progression||!Game->Divinity||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueAscensionLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Ascension")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        FString Filter;FParse::Value(FCommandLine::Get(),TEXT("RogueAscensionOnly="),Filter,false);int32 Branch=0;FParse::Value(FCommandLine::Get(),TEXT("RogueAscensionBranch="),Branch);
        TArray<FString> Parents;Filter.ParseIntoArray(Parents,TEXT(","),true);
        if(CatalogScene()&&!Branch)for(const auto& P:URogueDivinity::GetDefinitions())
            if(URogueDivinity::GetCategory(P.Id)==ERoguePowerCategory::Power&&!Companion(P.Id)&&(Parents.IsEmpty()||Parents.Contains(P.Id.ToString())))Selected.Add(P.Id);
        for(const auto& Definition:RoguePowerAscension::GetDefinitions())if((Parents.IsEmpty()||Parents.Contains(Definition.ParentId.ToString()))&&(!Branch||Definition.Branch==Branch)&&(!CatalogScene()||!Companion(Definition.ParentId)))Selected.Add(Definition.Id);
        Check(!Selected.IsEmpty(),TEXT("Power/branch filter resolves real Evolutions"));
        ProtectPlayerFiles();Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Detached profile and preferences before capture"));
        if(Selected.IsEmpty()||Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->StartRun();
        // Keep the UI assets resident throughout the long combat capture pass.
        // Editor texture/material compilation must finish before an evidence shot.
        SparkCaptureTexture=RogueDivineSparkArt::Texture();
        SparkCaptureMaterial=RogueDivineSparkArt::MarkerMaterial();
        Settings->SetCameraShakeScale(0);Settings->SetCombatEffectsScale(ReducedScene()?.2f:1.f);Settings->SetShowDamageNumbers(false);
        PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),false);if(PC->GetHUD())PC->GetHUD()->bShowHUD=false;
        CameraWidth=Game->Hero->Camera->OrthoWidth;
        Check(FMath::IsNearlyEqual(CameraWidth,RogueWorldProjection::CameraWidthFromPreference(Settings->CameraWidth),.01f),TEXT("Normal gameplay zoom retained"));
        const bool Clear=FindFixtureGround(Game);Check(Clear,TEXT("Production terrain supplies reachable dense target positions"));
        if(!Clear){Finish();return;}bUI=UIOnly();FreezeActors();return;
    }
    if(!bUI&&(CatalogScene()||CompactScene()||RoadStress()))
    {
        // Compact sampling advances production simulation rapidly. Keep the
        // three native materials resident and wait for their real shader maps
        // before even preparing the first release, rather than photographing
        // fallback materials and calling a missing effect visually approved.
        auto& Art=PresentationMaterials();
        if(!Art.Ready())
        {
            if(!Art.bLogged){UE_LOG(LogTemp,Display,TEXT("ROGUE ASCENSION waiting for native material shader maps: %s"),*Art.State());Art.bLogged=true;}
            if(Now-Art.LoadedAt<60.f)return;
            Check(false,TEXT("Native presentation materials load and finish shader compilation within 60 seconds: ")+Art.State());Finish();return;
        }
    }
    if(!bPrepared){if(bUI)PrepareUI(Game);else Prepare(Game);return;}
    if(GFrameCounter<=PreparedFrame+(bUI||Frame==0?2:0)||Now-PreparedAt<(bUI||Frame==0?.4:.025))return;
    if(bUI&&UIStage<=1&&!bShot)
    {
        bool bTextureCompiling=false;
#if WITH_EDITOR
        bTextureCompiling=SparkCaptureTexture&&SparkCaptureTexture->IsCompiling();
#endif
        bool bArtReady=SparkCaptureTexture&&SparkCaptureTexture->GetResource()&&SparkCaptureMaterial&&
            SparkCaptureMaterial->IsComplete()&&!SparkCaptureMaterial->IsCompiling()&&!bTextureCompiling;
        if(UIStage==1)
        {
            auto* Spark=Game->Divinity->GetDivineSparkActor();
            auto* Shell=Spark?Spark->DivineSparkShield.Get():nullptr;
            auto* Material=Shell?Shell->GetMaterial(0):nullptr;
            bArtReady&=Material&&Material->IsComplete()&&!Material->IsCompiling();
        }
        if(!bArtReady)
        {
            const FString State=FString::Printf(TEXT("Spark readiness: texture=%d resource=%d texture_compiling=%d material=%d material_complete=%d material_compiling=%d"),
                SparkCaptureTexture!=nullptr,SparkCaptureTexture&&SparkCaptureTexture->GetResource()!=nullptr,bTextureCompiling,
                SparkCaptureMaterial!=nullptr,SparkCaptureMaterial&&SparkCaptureMaterial->IsComplete(),SparkCaptureMaterial&&SparkCaptureMaterial->IsCompiling());
            if(!bSparkReadinessLogged){UE_LOG(LogTemp,Display,TEXT("ROGUE ASCENSION %s"),*State);bSparkReadinessLogged=true;}
            if(Now-PreparedAt<60.f)return;
            Check(false,State);Finish();return;
        }
    }
    if(!bShot)
    {
        if(bUI)UIShots.Add(CurrentShot);
        else
        {
            CurrentShot=FString::Printf(TEXT("%s-%04d.png"),*ClipName(Selected[Clip]),Frame);Shots.Add(CurrentShot);Sample(Game);
            const auto* V=ARogueVFXSystem::Get(this,false);const auto River=V?V->GetMoltenRiverSnapshot():FRogueMoltenRiverSnapshot();
            FrameReports.Add(FString::Printf(TEXT("{\"frame\":%d,\"time\":%.5f,\"damage\":%.5f,\"hits\":%d,\"summon_attacks\":%d,\"travel\":%.4f,\"active_vfx\":%d,\"molten_nodes\":%d,\"molten_visual_age\":%.4f}"),
                Frame,SimulationTime,Damage,Game->Divinity->GetAscensionRuntime().GetDeliveredHitCount(),MaxSummonAttacks,MaxTravel,V?V->GetSnapshot().ActiveCount+(River.bVisible?1:0):0,River.Nodes,River.VisualAge));
        }
        FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
    }
    if(Now-ShotAt<.025)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024)
    {if(Now-ShotAt<5)return;Check(false,TEXT("Screenshot not written: ")+CurrentShot);Finish();return;}
    if(bUI)
    {
        if(++UIStage>=8){UIStage=0;if(++Resolution>=2){Finish();return;}}
        bPrepared=false;return;
    }
    if(++Frame>=CaptureFrames())
    {
        FinishClip(Game);if(++Clip>=Selected.Num()){if(CatalogScene()||RoadStress()){Finish();return;}bUI=true;}bPrepared=false;return;
    }
    Advance(Game);
}
