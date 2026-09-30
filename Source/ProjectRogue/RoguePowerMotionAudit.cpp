#include "RoguePowerMotionAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RoguePowerTooltip.h"
#include "RogueNumberFormatting.h"
#include "RogueMasteryMotion.h"
#include "RogueSettings.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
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

namespace RoguePowerMotionReview
{
constexpr int32 FPS=15,PowerCount=17,StandardClipCount=PowerCount+3,LunarClipCount=4,ClipCount=StandardClipCount+LunarClipCount;
bool Lunar(int32 Clip){return Clip>=StandardClipCount;}
int32 LunarRank(int32 Clip){const int32 Ranks[]={0,2,5,20};return Ranks[FMath::Clamp(Clip-StandardClipCount,0,LunarClipCount-1)];}
bool Dense(int32 Clip){return Clip<PowerCount||Lunar(Clip);}
constexpr float TargetLife=100000.f;
FName Power(int32 Clip)
{
    if(Lunar(Clip))return TEXT("MoonScythe");
    const TCHAR* Ids[]={TEXT("TidalWave"),TEXT("PestilentBloom"),TEXT("SearingBrand"),TEXT("StaticField"),
        TEXT("EternalWinter"),TEXT("FrozenSpikes"),TEXT("EmberFan"),TEXT("Riptide"),TEXT("DivineReprisal"),
        TEXT("WildHunt"),TEXT("IonSparks"),TEXT("Deluge"),TEXT("StolenTime"),TEXT("Retaliation"),TEXT("SacredGround"),TEXT("BloodNova"),TEXT("OlympianTempest")};
    return Ids[FMath::Clamp(Clip<PowerCount?Clip:Clip-PowerCount,0,PowerCount-1)];
}
FString ClipName(int32 Clip)
{
    return Lunar(Clip)?FString::Printf(TEXT("MoonScythe-%02dBlades"),LunarRank(Clip)+1):
        Power(Clip).ToString()+(Dense(Clip)?TEXT("-Dense"):TEXT("-Sparse"));
}
float Duration(int32 Clip){return Power(Clip)==TEXT("PestilentBloom")?5.2f:Power(Clip)==TEXT("EternalWinter")?4.f:3.4f;}
int32 Frames(int32 Clip){return FMath::CeilToInt(Duration(Clip)*FPS)+1;}
FName FilterPower()
{
    static const FName Filter=[](){FString Value;FParse::Value(FCommandLine::Get(),TEXT("RoguePowerMotionOnly="),Value);return FName(*Value);}();
    return Filter;
}
// Lunar ranks are an explicitly requested bounded review, not extra work in the broad motion run.
bool Included(int32 Clip){return FilterPower().IsNone()?Clip<StandardClipCount:Power(Clip)==FilterPower();}
int32 NextClip(int32 Current){for(int32 I=Current+1;I<ClipCount;++I)if(Included(I))return I;return ClipCount;}
int32 PlannedClips(){int32 Count=0;for(int32 I=0;I<ClipCount;++I)Count+=Included(I)?1:0;return Count;}
bool MatchingVisual(FName Id,FName VisualId)
{
    return VisualId==Id||(Id==TEXT("FrozenSpikes")&&VisualId==TEXT("FrozenSpikesWarning"))||
        (Id==TEXT("EmberFan")&&VisualId==TEXT("EmberFront"))||
        (Id==TEXT("SearingBrand")&&(VisualId==TEXT("SearingReady")||VisualId==TEXT("SearingStrike")))||
        (Id==TEXT("PestilentBloom")&&(VisualId==TEXT("BloomSeed")||VisualId==TEXT("BloomOutline")));
}
FString Json(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Value+TEXT("\"");
}
FString JsonArray(const TArray<FString>& Entries){return TEXT("[")+FString::Join(Entries,TEXT(","))+TEXT("]");}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};for(int32 I=0;I<8;++I)if(Bytes[I]!=Signature[I])return FIntPoint::ZeroValue;
    const auto Read=[&](int32 I){return int32((uint32(Bytes[I])<<24)|(uint32(Bytes[I+1])<<16)|(uint32(Bytes[I+2])<<8)|uint32(Bytes[I+3]));};
    return FIntPoint(Read(16),Read(20));
}
}

bool URoguePowerMotionAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RoguePowerMotionAudit"));}
bool URoguePowerMotionAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URoguePowerMotionAudit::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE POWER MOTION %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URoguePowerMotionAudit::ProtectPlayerFiles()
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
void URoguePowerMotionAudit::FreezeActors()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* Sprite:Sprites)Sprite->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* Sprite:Art)Sprite->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
bool URoguePowerMotionAudit::FindFixtureGround(ARogueGameMode* Game)
{
    const FVector Start=Game->Hero->GetActorLocation();Aim=RogueWorldProjection::Right().GetSafeNormal2D();Side=RogueWorldProjection::Down().GetSafeNormal2D();
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(GetWorld());It;++It){Arena=*It;break;}
    for(int32 Ring=0;Ring<=5;++Ring)for(int32 SampleIndex=0;SampleIndex<(Ring?16:1);++SampleIndex)
    {
        const FVector Candidate=Start+FVector::ForwardVector.RotateAngleAxis(SampleIndex*22.5f,FVector::UpVector)*(Ring*256.f);
        if(Arena)Arena->RefreshStreaming(Candidate,true);
        bool Clear=ARogueArena::IsPositionClear(Candidate,36.f,this);
        for(int32 Row=-2;Row<=2&&Clear;++Row)for(int32 Column=0;Column<5&&Clear;++Column)
        {
            const FVector Target=Candidate+Aim*(140.f+Column*70.f)+Side*(Row*70.f);
            Clear=ARogueArena::IsPositionClear(Target,25.f,this)&&ARogueHero::HasClearMeleePath(this,Candidate,Target,8.f);
        }
        Clear&=ARogueHero::HasClearMeleePath(this,Candidate,Candidate+Side*180.f,36.f);
        for(int32 Column=0;Column<3&&Clear;++Column)
        {
            const FVector Target=Candidate+Aim*(140.f+Column*140.f)+Side*(Column==0?-45.f:Column==1?45.f:0.f);
            Clear=ARogueArena::IsPositionClear(Target,25.f,this)&&ARogueHero::HasClearMeleePath(this,Candidate,Target,8.f);
        }
        if(Clear){Origin=Candidate;return true;}
    }
    return false;
}
void URoguePowerMotionAudit::Prepare(ARogueGameMode* Game)
{
    using namespace RoguePowerMotionReview;const FName Id=Power(Clip);auto* Hero=Game->Hero.Get();auto* D=Game->Divinity.Get();
    Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    Check(!Game->Progression->IsPersistentProfile(),TEXT("Transient profile: ")+ClipName(Clip));
    if(Game->Progression->IsPersistentProfile()){Finish();return;}
    Game->Phase=ERoguePhase::Preparation;Game->Progression->SelectCharacter(TEXT("Hecate"));
    for(ARogueEnemy* Enemy:Game->Enemies)if(IsValid(Enemy))Enemy->Destroy();Game->Enemies.Reset();Game->Boss=nullptr;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    if(Game->Summons)Game->Summons->Reset();
    Game->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Game->BoonRarities.Init(ERogueRarity::Common,Game->BoonRanks.Num());
    D->Reset();ARogueVFXSystem::ResetWorld(this);Game->Phase=ERoguePhase::Playing;Game->bRunOverviewOpen=false;Game->AnnouncementRemaining=0.f;
    Hero->ResetForRun();Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->Health=Hero->Stats.MaxHealth=10000.f;
    Hero->SetManualAim(true,Origin+Aim*1000.f);Hero->Sprite->SetWorldFacing(Aim);
    // All clips use the same numerical baseline, including powers whose live
    // acquisition is Legendary-only. This fixture does not test or change offers.
    const int32 PowerIndex=URogueDivinity::FindPower(Id);
    Check(Game->BoonRanks.IsValidIndex(PowerIndex),TEXT("Baseline fixture resolves the real catalog power: ")+Id.ToString());
    if(!Game->BoonRanks.IsValidIndex(PowerIndex)){Finish();return;}
    Game->BoonRanks[PowerIndex]=1;Game->BoonRarities[PowerIndex]=ERogueRarity::Common;
    if(Lunar(Clip))
    {
        const int32 Upgrade=URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
        Check(Game->BoonRanks.IsValidIndex(Upgrade),TEXT("Lunar Volley keeps its established upgrade identity"));
        if(!Game->BoonRanks.IsValidIndex(Upgrade)){Finish();return;}
        Game->BoonRanks[Upgrade]=LunarRank(Clip);
        Check(D->GetMoonScytheProfile().ProjectileCount==LunarRank(Clip)+1,TEXT("Lunar profile resolves the requested blade count"));
    }
    Hero->RefreshStats();
    Check(D->GetAcquiredPowerCount()==1,TEXT("Clip has exactly one independent power"));
    Hero->Health=Hero->Stats.MaxHealth;
    Targets.Reset();ProjectileOrigins.Reset();FrameReports.Reset();Frame=0;SimulationTime=0.f;FirstDamageAt=-1.f;
    MaximumTravel=MaximumBloomRadius=0.f;MaximumProjectiles=MaximumClusters=VisualFrames=0;
    bTriggered=bObservedDelivery=bObservedTravel=bObservedRelease=bObservedArming=bObservedBloomGrowth=bObservedBloomWither=bObservedHeat=false;
    const auto SpawnTarget=[&](FVector At)
    {
        auto* Enemy=GetWorld()->SpawnActor<ARogueEnemy>(At,FRotator::ZeroRotator);if(!Enemy)return;
        Enemy->Initialize(0,1);Enemy->Health=Enemy->MaxHealth=TargetLife;Enemy->SetActorTickEnabled(false);Game->Enemies.Add(Enemy);Targets.Add(Enemy);
    };
    if(Dense(Clip))
        for(int32 Row=-2;Row<=2;++Row)for(int32 Column=0;Column<5;++Column)SpawnTarget(Origin+Aim*(140.f+Column*70.f)+Side*(Row*70.f));
    else for(int32 Column=0;Column<3;++Column)SpawnTarget(Origin+Aim*(140.f+Column*140.f)+Side*(Column==0?-45.f:Column==1?45.f:0.f));
    Check(Targets.Num()==(Dense(Clip)?25:3),TEXT("Controlled sparse/dense target layout is complete"));
    // First real tick creates timer-driven casts. Block only subsequent casts;
    // the captured delivery continues through its normal production state machine.
    D->Tick(.001f);D->Timers.Add(Id,1000.f);
    if(Id==TEXT("IonSparks")||Id==TEXT("SearingBrand")||Id==TEXT("Retaliation"))D->Timers.Add(Id,0.f);
    ARogueVFXSystem::Get(this)->Tick(.001f);Sample(Game,false);FreezeActors();
    PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;
}
void URoguePowerMotionAudit::Advance(ARogueGameMode* Game)
{
    using namespace RoguePowerMotionReview;const FName Id=Power(Clip);auto* D=Game->Divinity.Get();auto* Hero=Game->Hero.Get();
    // Four 60 Hz collision steps per 15 fps output frame; screenshot IO does not advance combat.
    for(int32 Step=0;Step<4;++Step)
    {
        constexpr float Dt=1.f/60.f;SimulationTime+=Dt;
        if(Id==TEXT("EternalWinter")&&Dense(Clip)&&SimulationTime<2.6f)
        {
            const FVector Next=ARogueArena::ResolveMovement(Hero->GetActorLocation(),Hero->GetActorLocation()+Side*Dt*55.f,24.f,this);
            Hero->SetActorLocation(Next);
        }
        if(Id==TEXT("StolenTime")&&Dense(Clip)&&SimulationTime>=1.f&&SimulationTime<1.1f)
            for(const auto& Cast:D->MotionPowers)if(Cast.Id==Id)Hero->SetActorLocation(ARogueArena::ResolveMovement(Hero->GetActorLocation(),Cast.End,24.f,this));
        if(!bTriggered&&SimulationTime>=(Id==TEXT("SearingBrand")?1.2f:.2f))
        {
            bTriggered=true;auto* Target=Targets.IsEmpty()?nullptr:Targets[0].Get();
            if(Id==TEXT("IonSparks")||Id==TEXT("SearingBrand"))
            {
                const float Before=Target?Target->Health:0.f;if(Target)D->OnPrimaryHit(Target,100.f,true);
                if(Id==TEXT("SearingBrand"))Check(Target&&Target->Health==Before,TEXT("Searing Brand does not retain the old immediate hit before travel"));
            }
            else if(Id==TEXT("Riptide")||Id==TEXT("DivineReprisal")||Id==TEXT("WildHunt"))D->OnPrimaryVolley(Aim,60);
            else if(Id==TEXT("Retaliation"))D->OnHeroDamaged(1.f);
            Sample(Game,false);
        }
        D->Tick(Dt);
        TArray<TWeakObjectPtr<ARogueProjectile>> Projectiles;
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())Projectiles.Add(*It);
        for(const auto& Projectile:Projectiles)if(Projectile.IsValid()&&!Projectile->IsActorBeingDestroyed())Projectile->Tick(Dt);
        ARogueVFXSystem::Get(this)->Tick(Dt);Hero->Sprite->AdvanceAnimation(Dt);
        Sample(Game,false);
    }
    FreezeActors();PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bShot=false;
}
void URoguePowerMotionAudit::Sample(ARogueGameMode* Game,bool bRecordFrame)
{
    using namespace RoguePowerMotionReview;const FName Id=Power(Clip);auto* D=Game->Divinity.Get();float Damage=0.f;
    for(const auto& Target:Targets)if(Target.IsValid())Damage+=TargetLife-Target->Health;
    if(Damage>0.f&&FirstDamageAt<0.f)FirstDamageAt=SimulationTime;
    int32 ActiveMotion=0,ActiveGround=0,Projectiles=0;float LivingRadius=0.f;
    TArray<FString> Rendered;
    for(const auto& Cast:D->MotionPowers)if(Cast.Id==Id)
    {
        ++ActiveMotion;bObservedDelivery=true;
        MaximumTravel=FMath::Max(MaximumTravel,float(FVector::Dist2D(Cast.Origin,Cast.Position)));
        bObservedRelease|=Cast.bReleased;bObservedArming|=Id==TEXT("StolenTime")&&Cast.Age>=.45f;
    }
    for(const auto& Ground:D->GroundPowers)if(Ground.Id==Id&&!Ground.bSecondary)
    {
        ++ActiveGround;bObservedDelivery=true;MaximumClusters=FMath::Max(MaximumClusters,Ground.NextCluster);
        if(Id==TEXT("PestilentBloom")&&Ground.Age>=Ground.TravelDuration)
        {
            LivingRadius=Ground.Radius*RogueMasteryMotion::BloomRadiusScale(Ground.Age-Ground.TravelDuration,Ground.Duration-Ground.TravelDuration,Ground.GrowthDuration);
            if(MaximumBloomRadius>0.f&&LivingRadius>MaximumBloomRadius+1.f)bObservedBloomGrowth=true;
            if(MaximumBloomRadius>Ground.Radius*.8f&&LivingRadius<MaximumBloomRadius*.65f)bObservedBloomWither=true;
            MaximumBloomRadius=FMath::Max(MaximumBloomRadius,LivingRadius);
        }
        if(Id==TEXT("EmberFan"))MaximumTravel=FMath::Max(MaximumTravel,Ground.Radius*FMath::Clamp(Ground.Age/Ground.Duration,0.f,1.f));
    }
    if(Id==TEXT("SearingBrand"))
    {
        bObservedHeat|=D->SearingReadyHeat>0.f;
        for(const auto& Strike:D->BankedFireStrikes){bObservedDelivery=true;MaximumTravel=FMath::Max(MaximumTravel,float(FVector::Dist2D(Strike.Origin,Strike.Position)));}
    }
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&!It->IsHostileProjectile()&&It->GetSpellVisualId()==Id)
    {
        ++Projectiles;bObservedDelivery=true;const TWeakObjectPtr<ARogueProjectile> Key(*It);
        const FVector* From=ProjectileOrigins.Find(Key);
        if(From)MaximumTravel=FMath::Max(MaximumTravel,float(FVector::Dist2D(*From,It->GetActorLocation())));
        else ProjectileOrigins.Add(Key,It->GetActorLocation());
        if(bRecordFrame&&It->SpellSprite&&It->SpellSprite->IsVisible()&&It->SpellSprite->GetArtTexture())
        {
            const FVector At=It->GetActorLocation()-Origin;
            Rendered.Add(FString::Printf(TEXT("{\"kind\":\"projectile\",\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"art_frame\":%d}"),At.X,At.Y,At.Z,It->GetSpellFrameIndex()));
        }
    }
    MaximumProjectiles=FMath::Max(MaximumProjectiles,Projectiles);bObservedTravel|=MaximumTravel>5.f;
    const auto Sprites=ARogueVFXSystem::Get(this)->GetActiveSprites();
    if(bRecordFrame)
    {
        for(const auto& Sprite:Sprites)if(MatchingVisual(Id,Sprite.VisualId))
        {
            const FVector At=Sprite.Position-Origin;
            Rendered.Add(FString::Printf(TEXT("{\"kind\":\"effect\",\"id\":%s,\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"width\":%.3f,\"height\":%.3f,\"art_frame\":%d}"),
                *Json(Sprite.VisualId.ToString()),At.X,At.Y,At.Z,Sprite.Size.X,Sprite.Size.Y,Sprite.Frame));
        }
        VisualFrames+=!Rendered.IsEmpty()?1:0;
        FrameReports.Add(FString::Printf(TEXT("{\"frame\":%d,\"seconds\":%.4f,\"damage\":%.4f,\"motion_casts\":%d,\"ground_casts\":%d,\"projectiles\":%d,\"vfx_sprites\":%d,\"living_radius\":%.4f,\"max_travel\":%.4f,\"rendered\":%s}"),
            Frame,SimulationTime,Damage,ActiveMotion,ActiveGround,Projectiles,Sprites.Num(),LivingRadius,MaximumTravel,*JsonArray(Rendered)));
    }
}
void URoguePowerMotionAudit::FinishClip(ARogueGameMode* Game)
{
    using namespace RoguePowerMotionReview;const FName Id=Power(Clip);const FString Name=ClipName(Clip);float Damage=0.f;int32 Damaged=0;
    for(const auto& Target:Targets)if(Target.IsValid()){const float Loss=TargetLife-Target->Health;Damage+=Loss;Damaged+=Loss>0.f?1:0;}
    Check(Damage>0.f&&Damaged>0,TEXT("Real collision damages controlled enemies: ")+Name);
    Check(bObservedDelivery,TEXT("Production delivery state observed: ")+Name);
    Check(VisualFrames>0,TEXT("Actual gameplay art is present in captured frames: ")+Name);
    if(Id==TEXT("TidalWave")||Id==TEXT("StaticField")||Id==TEXT("Riptide")||Id==TEXT("IonSparks")||Id==TEXT("SearingBrand")||Id==TEXT("DivineReprisal")||Id==TEXT("WildHunt")||Id==TEXT("EmberFan")||Id==TEXT("MoonScythe"))
        Check(bObservedTravel,TEXT("A captured delivery advances before completion: ")+Name);
    if(Id==TEXT("PestilentBloom"))Check(bObservedBloomGrowth&&bObservedBloomWither&&FirstDamageAt>=.30f,TEXT("Bloom roots after flight, grows, damages and withers"));
    if(Id==TEXT("EternalWinter"))Check(bObservedRelease,TEXT("Ice mass releases for the stationary/continuously moving fixture"));
    if(Id==TEXT("FrozenSpikes"))Check(MaximumClusters>0&&FirstDamageAt>=.4f,TEXT("Frozen lane advances after its warning"));
    if(Id==TEXT("StolenTime"))Check(bObservedArming&&FirstDamageAt>=(Dense(Clip)?.9f:2.9f),TEXT("Rift arms before touch or timed detonation"));
    if(Id==TEXT("SearingBrand"))Check(bObservedHeat&&FirstDamageAt>1.2f,TEXT("Ready-state heat precedes the traveling critical trigger"));
    if(Id==TEXT("DivineReprisal"))Check(MaximumProjectiles>=2,TEXT("Fourth-attack trigger releases the two real bolts"));
    if(Id==TEXT("WildHunt"))Check(MaximumProjectiles>=5,TEXT("Third-attack trigger releases the real arrow volley"));
    if(Lunar(Clip))Check(MaximumProjectiles==LunarRank(Clip)+1,TEXT("Actual independent Moon Scythe projectile count matches Lunar Volley rank: ")+Name);
    Check(FMath::IsNearlyEqual(Game->Hero->Camera->OrthoWidth,CameraWidth,.01f)&&Game->Hero->Camera->GetComponentRotation().Equals(CameraRotation,.01f),TEXT("Normal game zoom and approved camera rotation are unchanged"));
    const FString FramePath=Folder/(Name+TEXT("-Frames.json"));
    Check(FFileHelper::SaveStringToFile(JsonArray(FrameReports),*FramePath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("Per-frame collision and delivery observations saved: ")+Name);
    ClipReports.Add(FString::Printf(TEXT("{\"name\":%s,\"power\":%s,\"density\":%s,\"frames\":%d,\"fps\":%d,\"seconds\":%.4f,\"damage\":%.4f,\"damaged_targets\":%d,\"first_damage_seconds\":%.4f,\"max_travel\":%.4f,\"maximum_projectiles\":%d,\"lunar_volley_rank\":%d}"),
        *Json(Name),*Json(Id.ToString()),*Json(Dense(Clip)?TEXT("dense"):TEXT("sparse")),Frames(Clip),FPS,SimulationTime,Damage,Damaged,FirstDamageAt,MaximumTravel,MaximumProjectiles,Lunar(Clip)?LunarRank(Clip):-1));
}
void URoguePowerMotionAudit::PrepareCadenceCard(ARogueGameMode* Game)
{
    using namespace RoguePowerMotionReview;
    ++CadenceCard;auto* D=Game->Divinity.Get();D->Reset();
    Game->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Game->BoonRarities.Init(ERogueRarity::Common,Game->BoonRanks.Num());
    const int32 Parent=URogueDivinity::FindPower(TEXT("Thunderbolt"));
    const int32 Upgrade=CadenceCard==1?URogueDivinity::FindPower(TEXT("PowerUpgrade.Thunderbolt.Cadence")):Parent;
    Check(Game->BoonRanks.IsValidIndex(Parent)&&Game->BoonRanks.IsValidIndex(Upgrade),TEXT("Cadence review resolves real power choices"));
    if(!Game->BoonRanks.IsValidIndex(Parent)||!Game->BoonRanks.IsValidIndex(Upgrade)){Finish();return;}
    Game->BoonRanks[Parent]=1;Game->Hero->RefreshStats();Game->Phase=ERoguePhase::ChoosingBoon;Game->ActivePowerScrollId=0;
    D->GenerateChoices(ERogueChoiceSource::LevelUp);Game->BoonChoices={Upgrade};Game->BoonChoiceRarities={ERogueRarity::Common};
    const auto& Definition=URogueDivinity::GetDefinitions()[Upgrade];
    const float Before=D->GetPowerCadenceSeconds(TEXT("Thunderbolt"));
    const float After=D->GetPowerCadenceSeconds(TEXT("Thunderbolt"),Definition.Id,D->GetNextRank(Upgrade),ERogueRarity::Common);
    const FString Choice=D->DescribeChoice(0);
    Check(FMath::IsNearlyEqual(Before,3.f,.0001f),TEXT("Cadence card starts from the real three-second Thunderbolt interval"));
    if(CadenceCard==1)
    {
        Check(FMath::IsNearlyEqual(After,3.f/1.1f,.0001f),TEXT("Common Swiftness predicts the actual ten-percent attack-rate gain"));
        Check(Choice.Contains(RogueNumberFormatting::SecondsComparison(Before,After)),TEXT("Swiftness choice includes the exact shared seconds comparison"));
    }
    else
    {
        Check(FMath::IsNearlyEqual(Before,After,.0001f)&&D->GetNextRank(Upgrade)==2,TEXT("Thunderbolt damage rank does not silently accelerate its clock"));
        Check(Choice.Contains(TEXT("Now:"))&&Choice.Contains(TEXT("Next:")),TEXT("Damage-only card retains its current and next descriptions"));
    }
    PendingCardShot=CadenceCard==1?TEXT("Thunderbolt-Swiftness-UpgradeCard.png"):TEXT("Thunderbolt-DamageRank-UpgradeCard.png");
    CardReports.Add(FString::Printf(TEXT("{\"file\":%s,\"power\":%s,\"current_rank\":%d,\"next_rank\":%d,\"current_seconds\":%.6f,\"next_seconds\":%.6f,\"choice\":%s}"),
        *Json(PendingCardShot),*Json(Definition.Id.ToString()),Game->BoonRank(Upgrade),D->GetNextRank(Upgrade),Before,After,*Json(Choice)));
    bCapturingCard=true;bShot=false;PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;
}
void URoguePowerMotionAudit::Finish()
{
    using namespace RoguePowerMotionReview;if(bFinished)return;bFinished=true;
    Check(ClipReports.Num()==PlannedClips(),TEXT("Every requested dense and priority sparse recording completed"));
    int32 Expected=0;for(int32 I=0;I<ClipCount;++I)if(Included(I))Expected+=Frames(I);
    Check(Shots.Num()==Expected,TEXT("Every requested motion frame was captured"));
    if(FilterPower()==TEXT("MoonScythe"))Check(CardShots.Num()==LunarClipCount+2,TEXT("Every Lunar Volley and focused cadence upgrade card was captured"));
    bool Sizes=true;for(const auto& Shot:Shots)Sizes&=PngSize(Folder/Shot)==FIntPoint(1920,1080);Check(Sizes,TEXT("Every PNG has the requested full gameplay resolution"));
    if(!CardShots.IsEmpty()){bool CardSizes=true;for(const auto& Shot:CardShots)CardSizes&=PngSize(Folder/Shot)==FIntPoint(1920,1080);Check(CardSizes,TEXT("Every upgrade card has the requested resolution"));}
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Player file unchanged: ")+Pair.Key);}
    for(const auto& Path:AbsentFiles)Check(!IFileManager::Get().FileExists(*Path),TEXT("No absent preference file created: ")+Path);
    for(const auto& Root:ProtectedRoots)
    {TArray<FString> Files;IFileManager::Get().FindFilesRecursive(Files,*(Root/TEXT("SaveGames")),TEXT("*.sav"),true,false);for(const auto& File:Files)Check(ProtectedFiles.Contains(File),TEXT("No player save created: ")+File);}
    TArray<FString> QuotedChecks;for(const auto& Entry:Checks)QuotedChecks.Add(Json(Entry));
    const FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"capture_fps\":%d,\"simulation_hz\":60,\"width\":1920,\"height\":1080,\"camera_width\":%.4f,\"selected_power\":%s,\"fixture\":\"Direct transient Common rank-one powers, including otherwise Legendary-only powers; Moon Scythe filter adds Lunar Volley ranks 0/2/5/20; stationary 100000-Life enemies; real damage and VFX; fixed-step delivery; not acquisition, balance or human-playtest evidence\",\"checks\":%s,\"clips\":%s,\"cards\":%s}"),
        *Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,FPS,CameraWidth,*Json(FilterPower().IsNone()?FString():FilterPower().ToString()),*JsonArray(QuotedChecks),*JsonArray(ClipReports),*JsonArray(CardReports));
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);UE_LOG(LogTemp,Display,TEXT("ROGUE POWER MOTION COMPLETE checks=%d failures=%d saved=%d"),Checks.Num(),Failures,Saved);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URoguePowerMotionAudit::Tick(float DeltaTime)
{
    using namespace RoguePowerMotionReview;if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>1200){Check(false,TEXT("Motion recording completes within its time limit"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!PC||!Settings||!Game->Hero||!Game->Progression||!Game->Divinity||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RoguePowerMotionLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/PowerMotion")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Clip=NextClip(-1);Check(Clip<ClipCount,TEXT("Requested power filter resolves a real review power"));
        if(Clip>=ClipCount){Finish();return;}
        ProtectPlayerFiles();Check(!Game->Progression->IsPersistentProfile()&&!Settings->bPersistent,TEXT("Audit starts without persistent profile or preference access"));
        if(Game->Progression->IsPersistentProfile()||Settings->bPersistent){Finish();return;}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->StartRun();
        Settings->SetCameraShakeScale(0);Settings->SetCombatEffectsScale(1.f);Settings->SetShowDamageNumbers(false);
        PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),false);if(PC->GetHUD())PC->GetHUD()->bShowHUD=false;
        CameraWidth=Game->Hero->Camera->OrthoWidth;CameraRotation=Game->Hero->Camera->GetComponentRotation();
        Check(FMath::IsNearlyEqual(CameraWidth,RogueWorldProjection::CameraWidthFromPreference(Settings->CameraWidth),.01f),TEXT("Capture starts at the normal preference-derived gameplay zoom"));
        const bool Clear=FindFixtureGround(Game);Check(Clear,TEXT("Seeded production terrain has clear hero, movement and enemy positions"));
        if(!Clear){Finish();return;}FreezeActors();return;
    }
    if(!bPrepared){Prepare(Game);return;}
    if(bCapturingCard)
    {
        if(GFrameCounter<=PreparedFrame+2||Now-PreparedAt<.4)return;
        if(!bShot)
        {
            CurrentShot=PendingCardShot;CardShots.Add(CurrentShot);
            FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
        }
        if(Now-ShotAt<.025)return;
        if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024)
        {if(Now-ShotAt<5)return;Check(false,TEXT("Upgrade card was not written: ")+CurrentShot);Finish();return;}
        if(Lunar(Clip)&&Clip==ClipCount-1&&CadenceCard<2){PrepareCadenceCard(Game);return;}
        bCapturingCard=false;if(PC->GetHUD())PC->GetHUD()->bShowHUD=false;
        Clip=NextClip(Clip);if(Clip>=ClipCount){Finish();return;}bPrepared=false;return;
    }
    if(GFrameCounter<=PreparedFrame+2||Now-PreparedAt<(Frame==0?.4:.025))return;
    if(!bShot)
    {
        int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
        if(Frame==0)Check(Width==1920&&Height==1080,TEXT("Actual viewport is 1920 by 1080: ")+ClipName(Clip));
        CurrentShot=FString::Printf(TEXT("%s-%04d.png"),*ClipName(Clip),Frame);Shots.Add(CurrentShot);Sample(Game,true);
        FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
    }
    if(Now-ShotAt<.025)return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024)
    {if(Now-ShotAt<5)return;Check(false,TEXT("Screenshot frame was not written: ")+CurrentShot);Finish();return;}
    if(++Frame>=Frames(Clip))
    {
        FinishClip(Game);
        if(Lunar(Clip))
        {
            const int32 Upgrade=URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
            Game->Phase=ERoguePhase::ChoosingBoon;Game->ActivePowerScrollId=0;Game->Divinity->GenerateChoices(ERogueChoiceSource::LevelUp);
            Game->BoonChoices={Upgrade};Game->BoonChoiceRarities={ERogueRarity::Common};
            const FString Choice=Game->Divinity->DescribeChoice(0);
            const auto Tooltip=RoguePowerTooltip::Describe(Game,TEXT("PowerEvolution.MoonScythe.TwinMoons"));
            Check(Game->Divinity->GetNextRank(Upgrade)==LunarRank(Clip)+1,TEXT("Repeatable upgrade card advances beyond the old single rank"));
            Check(!Choice.Contains(TEXT("Max rank"))&&!Choice.Contains(TEXT("Twin Moons")),TEXT("Lunar Volley choice uses its current name and no maximum-rank claim"));
            if(LunarRank(Clip)>0)Check(Tooltip.Title==URogueDivinity::GetDefinitions()[Upgrade].Name&&Tooltip.Metadata.EndsWith(FString::Printf(TEXT("Rank %d"),LunarRank(Clip))),TEXT("Owned repeatable tooltip keeps its catalog name and omits a finite rank denominator"));
            CardReports.Add(FString::Printf(TEXT("{\"file\":%s,\"current_rank\":%d,\"next_rank\":%d,\"choice\":%s,\"owned_tooltip\":%s}"),
                *Json(ClipName(Clip)+TEXT("-UpgradeCard.png")),LunarRank(Clip),Game->Divinity->GetNextRank(Upgrade),*Json(Choice),*Json(Tooltip.SearchableText())));
            PendingCardShot=ClipName(Clip)+TEXT("-UpgradeCard.png");
            PC->SetMouseLocation(4,4);if(PC->GetHUD())PC->GetHUD()->bShowHUD=true;
            bCapturingCard=true;bShot=false;PreparedAt=Now;PreparedFrame=GFrameCounter;return;
        }
        Clip=NextClip(Clip);if(Clip>=ClipCount){Finish();return;}bPrepared=false;return;
    }
    Advance(Game);
}
