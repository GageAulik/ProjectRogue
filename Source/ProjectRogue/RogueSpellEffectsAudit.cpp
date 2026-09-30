#include "RogueSpellEffectsAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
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
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"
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

namespace RogueSpellReview
{
constexpr int32 SceneCount=20;
constexpr int32 EmberCaptureCount=25;
constexpr float EmberCaptureFPS=30.f;
constexpr int32 GroundFramesPerPower=17;
constexpr int32 GroundCaptureCount=GroundFramesPerPower*2;
const TCHAR* Name(int32 Scene)
{
    static const TCHAR* Names[]={TEXT("01-EmberFan-FireCone"),TEXT("02-CinderTrail-MovingFireLine"),
        TEXT("03-FaultLine-Early"),TEXT("04-FaultLine-Middle"),TEXT("05-FaultLine-Late"),TEXT("06-FaultLine-CrossDirection"),
        TEXT("07-GraniteRing-Early"),TEXT("08-GraniteRing-Middle"),TEXT("09-GraniteRing-Late"),TEXT("10-MoonScythe"),
        TEXT("11-PestilentBloom"),TEXT("12-FrozenSpikes-Warning"),TEXT("13-FrozenSpikes-Eruption"),TEXT("14-SearingBrand-CriticalProc"),
        TEXT("15-StoneWard-IntactAfterHit"),TEXT("16-Spear-ThirdRelease"),TEXT("17-StaffBolt-Normal"),TEXT("18-StaffBolt-TitansReach"),
        TEXT("19-Keiana-OutwardSwordSweep"),TEXT("20-EightEffects-Overview")};
    return Names[FMath::Clamp(Scene,0,SceneCount-1)];
}
FString Json(FString Value)
{
    Value.ReplaceInline(TEXT("\\"),TEXT("\\\\"));Value.ReplaceInline(TEXT("\""),TEXT("\\\""));
    Value.ReplaceInline(TEXT("\n"),TEXT("\\n"));Value.ReplaceInline(TEXT("\r"),TEXT("\\r"));return TEXT("\"")+Value+TEXT("\"");
}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    if(Bytes[0]!=137||Bytes[1]!='P'||Bytes[2]!='N'||Bytes[3]!='G')return FIntPoint::ZeroValue;
    auto Read=[&](int32 I){return int32(uint32(Bytes[I])<<24|uint32(Bytes[I+1])<<16|uint32(Bytes[I+2])<<8|uint32(Bytes[I+3]));};
    return FIntPoint(Read(16),Read(20));
}
}

bool URogueSpellEffectsAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&(FParse::Param(FCommandLine::Get(),TEXT("RogueSpellEffectsAudit"))||FParse::Param(FCommandLine::Get(),TEXT("RogueEmberAnimationAudit"))||FParse::Param(FCommandLine::Get(),TEXT("RogueMoonAnimationAudit"))||FParse::Param(FCommandLine::Get(),TEXT("RogueGroundAnimationAudit")));}
bool URogueSpellEffectsAudit::DoesSupportWorldType(EWorldType::Type Type) const{return Type==EWorldType::Game;}
void URogueSpellEffectsAudit::Check(bool Passed,const FString& Description)
{
    Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Description);if(!Passed)++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE SPELL REVIEW %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
}
void URogueSpellEffectsAudit::FreezePresentation()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* Sprite:Sprites)Sprite->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* Sprite:Art)Sprite->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
}
void URogueSpellEffectsAudit::Prepare(ARogueGameMode* Game)
{
    auto* Hero=Game->Hero.Get();auto* D=Game->Divinity.Get();
    Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    // Character browsing has the same sanctuary-only guard as loadout changes.
    // Establish that phase before selecting the transient scene's actual hero.
    Game->Phase=ERoguePhase::Preparation;
    const FName Character=bGroundAnimation?FName(TEXT("Hecate")):Scene==15?FName(TEXT("FallenHoplite")):Scene==18?FName(TEXT("StyxWolf")):FName(TEXT("Hecate"));
    Check(Game->Progression->SelectCharacter(Character)&&Game->Progression->GetActiveCharacterId()==Character,TEXT("Scene selects its actual character: ")+Character.ToString());
    for(ARogueEnemy* Enemy:Game->Enemies)if(IsValid(Enemy))Enemy->Destroy();Game->Enemies.Reset();Game->Boss=nullptr;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    if(Game->Summons)Game->Summons->Reset();
    Game->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Game->BoonRarities.Init(ERogueRarity::Common,Game->BoonRanks.Num());
    D->Reset();ARogueVFXSystem::ResetWorld(this);
    Game->Phase=ERoguePhase::Playing;Game->bRunOverviewOpen=false;Game->AnnouncementRemaining=0;
    Hero->ResetForRun();Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->Health=Hero->Stats.MaxHealth=10000;
    const ERogueWeapon ExpectedWeapon=bGroundAnimation?ERogueWeapon::Staff:Scene==15?ERogueWeapon::Spear:Scene==18?ERogueWeapon::Sword:ERogueWeapon::Staff;
    Check(Hero->GetActiveWeapon()==ExpectedWeapon,TEXT("Hero reset uses the selected character's real weapon family"));
    Hero->Camera->SetOrthoWidth(1500.f);Hero->Camera->SetRelativeRotation(RogueWorldProjection::CameraRotation());
    const FVector Right=RogueWorldProjection::Right().GetSafeNormal2D();
    const FVector Down=RogueWorldProjection::Down().GetSafeNormal2D();
    const FVector Aim=!bGroundAnimation&&Scene==5?-Down:Right;
    Hero->SetManualAim(true,Origin+Aim*1000.f);Hero->Sprite->SetWorldFacing(Aim);
    auto Give=[&](FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {
        const int32 Index=URogueDivinity::FindPower(Id);if(Index!=INDEX_NONE){Game->BoonRanks[Index]=Rank;Game->BoonRarities[Index]=Rarity;}return Index!=INDEX_NONE;
    };
    auto EnemyAt=[&](FVector Position)
    {
        auto* Enemy=GetWorld()->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        if(Enemy){Enemy->Initialize(0,1);Enemy->Health=Enemy->MaxHealth=100000;Enemy->SetActorTickEnabled(false);Game->Enemies.Add(Enemy);}return Enemy;
    };
    auto* V=ARogueVFXSystem::Get(this);
    if(bGroundAnimation)
    {
        const FName Id=Scene<RogueSpellReview::GroundFramesPerPower?TEXT("PestilentBloom"):TEXT("FaultLine");
        Give(Id);D->Tick(.01f);V->Tick(0.f);
        Check(V->GetActiveSprites().ContainsByPredicate([Id](const auto& S){return S.VisualId==Id&&!S.PersistentId.IsNone();}),TEXT("Real cast creates the animated persistent spell: ")+Id.ToString());
    }
    else if(bMoonAnimation||Scene==9)
    {
        PrepareMoon(Game);
        if(!bMoonAnimation)if(MoonProjectile.IsValid()){MoonProjectile->Tick(.3f);V->Tick(.3f);}
    }
    else if(Scene==0||Scene==10||Scene==11||Scene==12)
    {
        const FName Id=Scene==0?TEXT("EmberFan"):Scene==10?TEXT("PestilentBloom"):TEXT("FrozenSpikes");
        Give(Id);
        if(bEmberAnimation)
        {
            // Learning a rank emits a separate 32-unit acquisition flourish
            // before its first real cast. Capture the next natural cooldown
            // release so this timeline contains only the aimed gameplay cone.
            D->Tick(.01f);V->Reset();
            D->Tick(D->GetCooldownRemaining(Id)+.01f);
        }
        else D->Tick(Scene==12?.50f:.12f);
        V->Tick(bEmberAnimation?0.f:Scene==0?.10f:0.f);
        const FName Expected=Scene==11?FName(TEXT("FrozenSpikesWarning")):Id;
        Check(V->GetActiveSprites().ContainsByPredicate([Expected](const FRogueVFXSpriteSnapshot& S){return S.VisualId==Expected;}),TEXT("A real power tick creates its authored effect: ")+Expected.ToString());
    }
    else if(Scene==1)
    {
        Give(TEXT("CinderTrail"),3);Hero->SetActorLocation(Origin-Right*280.f);D->Tick(.01f);
        const auto TrailProfile=D->GetCinderTrailProfile();float PathLength=0.f;FVector Previous=Hero->GetActorLocation();
        for(int32 Step=1;Step<=18;++Step)
        {
            const FVector Position=Origin+Right*(-280.f+Step*28.f)+Down*(FMath::Sin(Step*.22f)*35.f);
            PathLength+=FVector::Dist2D(Previous,Position);Previous=Position;
            Hero->SetActorLocation(Position);D->Tick(.055f);V->Tick(.055f);
        }
        const auto Patches=D->GetCinderTrailSnapshot();
        const int32 ExpectedPatches=1+FMath::FloorToInt(PathLength/TrailProfile.Spacing);
        Check(Patches.Num()==ExpectedPatches&&Patches.Num()>=2&&Patches.Num()<8,
            FString::Printf(TEXT("Sparse fire placement follows measured %.1f-unit path at %.1f-unit spacing: %d of %d patches"),PathLength,TrailProfile.Spacing,Patches.Num(),ExpectedPatches));
        bool Connected=Patches.Num()>=2;
        for(int32 I=1;I<Patches.Num();++I)Connected&=FVector::Dist2D(Patches[I-1].Position,Patches[I].Position)<=Patches[I-1].Radius+Patches[I].Radius;
        Check(Connected,TEXT("Actual movement creates overlapping persistent patches forming one connected fire trail"));
        // The camera remains at the moving hero, exactly as it does during play.
    }
    else if(Scene>=2&&Scene<=8)
    {
        const bool Ring=Scene>=6;const FName Id=Ring?FName(TEXT("GraniteRing")):FName(TEXT("FaultLine"));
        Give(Id);const float Seconds=Ring?(Scene==6?.20f:Scene==7?.50f:.85f):(Scene==2?.13f:Scene==3?.33f:.55f);
        D->Tick(Seconds);V->Tick(0.f);
        const auto Sprites=V->GetActiveSprites();
        Check(Sprites.ContainsByPredicate([Id](const FRogueVFXSpriteSnapshot& S){return S.VisualId==Id&&!S.PersistentId.IsNone()&&S.Facing==ERogueVFXFacing::Ground;}),TEXT("Real growing wave remains anchored on the game ground: ")+Id.ToString());
    }
    else if(Scene==13)
    {
        Give(TEXT("SearingBrand"),2);auto* Target=EnemyAt(Origin+Right*180.f);
        if(Target){D->OnPrimaryHit(Target,20.f,true);V->Tick(.06f);Check(Target->Health<Target->MaxHealth,TEXT("An actual critical-hit hook applies Searing Brand damage"));}
        Check(V->GetActiveSprites().ContainsByPredicate([](const FRogueVFXSpriteSnapshot& S){return S.VisualId==TEXT("SearingBrand");}),TEXT("Searing Brand artwork follows its real proc"));
    }
    else if(Scene==14)
    {
        Give(TEXT("StoneWard"),3);D->Tick(.01f);const auto Before=D->GetPanSnapshot();
        if(!Before.Stones.IsEmpty())EnemyAt(Before.Stones[0].Position);
        D->Tick(.03f);V->Tick(.03f);const auto After=D->GetPanSnapshot();
        bool Intact=!After.Stones.IsEmpty();for(const auto& Stone:After.Stones)Intact&=Stone.bReady;
        Check(Intact&&After.Stones.Num()==Before.Stones.Num()&&After.StoneImpactCount>Before.StoneImpactCount,TEXT("All Stone Ward rocks remain visible and ready after an actual collision"));
    }
    else if(Scene==15)
    {
        Hero->Stats.CritChance=0;Hero->Stats.ProjectileCount=1;
        for(int32 Frame=0;Frame<600&&Hero->GetReleasedPrimaryAttackCount()<3;++Frame)
        {Hero->Tick(1.f/120.f);Hero->Sprite->AdvanceAnimation(1.f/120.f);V->Tick(1.f/120.f);}
        int32 Count=0;for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&It->IsPrimaryProjectile())
        {++Count;It->Tick(.20f);It->SetActorTickEnabled(false);}
        Check(Count==1&&Hero->GetReleasedMeleeStrikeCount()==2&&Hero->GetReleasedPrimaryAttackCount()==3,TEXT("Real third release is a flying spear after two melee thrusts"));
    }
    else if(Scene==16||Scene==17)
    {
        if(Scene==17){Give(TEXT("TitansReach"),3,ERogueRarity::Legendary);Hero->RefreshStats();}
        Hero->FireWeapon();int32 Count=0;float Radius=0;
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&It->IsPrimaryProjectile())
        {++Count;Radius=It->GetHitRadius();It->Tick(.28f);Check(It->SpellSprite->GetArtTexture()!=nullptr&&It->SpellSprite->IsVisible(),TEXT("The live staff projectile displays imported spell art"));}
        Check(Count==1&&(Scene==16?FMath::IsNearlyEqual(Radius,20.f):Radius>25.f),TEXT("Staff baseline and Titan's Reach use their actual corresponding hit size"));
    }
    else if(Scene==18)
    {
        Hero->FireWeapon();Hero->Sprite->PlayAnimation(ERogueAnimationState::Attack,true,.24f);Hero->Sprite->AdvanceAnimation(.10f);V->Tick(.08f);
        Check(Hero->GetReleasedMeleeStrikeCount()==1,TEXT("Keiana capture uses an actual released sword sweep"));
    }
    else
    {
        const FName Ids[]={TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"),TEXT("GraniteRing"),TEXT("MoonScythe"),TEXT("PestilentBloom"),TEXT("FrozenSpikes"),TEXT("SearingBrand")};
        for(int32 I=0;I<8;++I)
        {
            const FVector Position=Origin+Right*((I%4-1.5f)*285.f)+Down*(I<4?-135.f:155.f);
            if(I==4)
            {
                // This overview arranges art for comparison; it is not a live
                // cast. Use the real projectile's dedicated art at a fixed slot.
                if(auto* Moon=ARogueProjectile::SpawnBounded(GetWorld(),Position))
                {Moon->InitializeMoonScythe(Right,D->GetMoonScytheProfile(1));Moon->SetActorTickEnabled(false);}
            }
            else if(I==0||I==7)ARogueVFXSystem::PlayPower(this,Ids[I],Position,100.f,Right);
            else ARogueVFXSystem::SetMasteryPersistent(this,Ids[I],Ids[I],Position,I==2?185.f:100.f,Right,true,.5f);
        }
        V->Tick(.08f);int32 Authored=0;for(const auto& S:V->GetActiveSprites())Authored+=!S.VisualId.IsNone();
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)
            if(!It->IsActorBeingDestroyed()&&It->GetSpellVisualId()==TEXT("MoonScythe")&&It->SpellSprite->GetArtTexture()&&It->SpellSprite->IsVisible())++Authored;
        Check(Authored>=8,TEXT("Presentation-only overview contains all eight separately authored spell effects"));
    }
    Check(!Game->Progression->IsPersistentProfile(),FString(TEXT("Scene uses an isolated transient profile: "))+(bGroundAnimation?(Scene<RogueSpellReview::GroundFramesPerPower?TEXT("Pestilent Bloom"):TEXT("Fault Line")):RogueSpellReview::Name(Scene)));
    Check(FMath::IsNearlyEqual(Hero->Camera->GetComponentRotation().Pitch,-50.f,.01f)&&FMath::IsNearlyEqual(Hero->Camera->GetComponentRotation().Yaw,-45.f,.01f),TEXT("Approved world camera is retained"));
    FreezePresentation();PreparedAt=FPlatformTime::Seconds();PreparedFrame=GFrameCounter;bPrepared=true;bShot=false;
    if(bEmberAnimation)CheckEmberFrame();
    if(bMoonAnimation)CheckMoonFrame();
}
void URogueSpellEffectsAudit::PrepareMoon(ARogueGameMode* Game)
{
    auto* Hero=Game->Hero.Get();auto* D=Game->Divinity.Get();auto* V=ARogueVFXSystem::Get(this);
    const int32 Index=URogueDivinity::FindPower(TEXT("MoonScythe"));
    Check(Index!=INDEX_NONE,TEXT("Moon Scythe is present in the actual power catalog"));if(Index==INDEX_NONE)return;
    Game->BoonRanks[Index]=1;Game->BoonRarities[Index]=ERogueRarity::Common;
    // Find a real clear lane in the seeded level. Do not disable terrain collision
    // just to make a projectile reach its range in a presentation capture.
    const FVector Right=RogueWorldProjection::Right().GetSafeNormal2D();bool Clear=false;
    const auto Profile=D->GetMoonScytheProfile();
    const float Range=Profile.TravelRange,Radius=Profile.Radius;
    for(int32 Step=0;Step<16;++Step)
    {
        const FVector Aim=Right.RotateAngleAxis(Step*22.5f,FVector::UpVector);
        if(ARogueHero::HasClearMeleePath(this,Origin,Origin+Aim*Range,Radius))
        {MoonAim=Aim;Clear=true;break;}
    }
    Check(Clear,TEXT("The actual map contains a clear lane for the complete Moon Scythe flight"));
    Hero->SetManualAim(true,Origin+MoonAim*1000.f);Hero->Sprite->SetWorldFacing(MoonAim);
    // Settle acquisition presentation and observe the next real cooldown release.
    D->Tick(.01f);V->Reset();
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(It->GetSpellVisualId()==TEXT("MoonScythe"))It->Destroy();
    D->Tick(D->GetCooldownRemaining(TEXT("MoonScythe"))+.01f);
    int32 Count=0;
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)
        if(!It->IsActorBeingDestroyed()&&It->GetSpellVisualId()==TEXT("MoonScythe")){MoonProjectile=*It;++Count;}
    Check(Count==1&&MoonProjectile.IsValid(),TEXT("A real Moon Scythe cooldown releases exactly one travelling projectile"));
    if(!MoonProjectile.IsValid())return;
    auto* Moon=MoonProjectile.Get();Moon->SetActorTickEnabled(false);MoonOrigin=MoonPreviousPosition=Moon->GetActorLocation();
    MoonFlightSeconds=Moon->GetMaximumTravelDistance()/420.f;MoonSimulationAge=0.f;
    MoonLoopCooldownSeconds=Profile.Cooldown;bMoonExpiryCaptured=false;
    MoonCaptureFrameCount=FMath::Max(46,FMath::CeilToInt((MoonFlightSeconds+.2f)*RogueSpellReview::EmberCaptureFPS)+1);
    Check(FMath::IsNearlyEqual(Moon->GetMaximumTravelDistance(),Range,.01f)&&FMath::IsNearlyEqual(Moon->GetHitRadius(),Radius,.01f),
        FString::Printf(TEXT("Captured real Hecate loadout: area %.3f, Moon range %.2f, radius %.2f, flight %.5fs, cooldown %.3fs, %d captures"),Hero->Stats.AreaMultiplier,Range,Radius,MoonFlightSeconds,MoonLoopCooldownSeconds,MoonCaptureFrameCount));
    MoonInitialRotation=Moon->SpellSprite->GetComponentQuat();MoonInitialScale=Moon->SpellSprite->GetComponentScale();
    MoonUVSize=Moon->SpellSprite->GetUVSize();MoonPreviousFrame=INDEX_NONE;MoonFrameUVs.Reset();
    Check(MoonInitialRotation.Equals(URogueArtSpriteComponent::BillboardRotation().Quaternion(),.0001f),TEXT("Authored Moon animation faces the approved camera without rotating its textured quad"));
    Check(FVector::Dist2D(MoonOrigin,Origin)<60.f,TEXT("Moon Scythe begins beside the casting player"));
    Check(!Moon->IsPrimaryProjectile()&&Moon->SpellSprite->GetArtTexture()!=nullptr&&Moon->SpellSprite->IsVisible(),TEXT("Moon Scythe is a power projectile with visible imported artwork"));
    Check(Moon->SpellSprite->GetArtTexture()&&Moon->SpellSprite->GetArtTexture()->GetPathName()==TEXT("/Game/Art/SpellEffects/T_MoonScytheAnimation.T_MoonScytheAnimation"),TEXT("The actual Moon projectile uses its dedicated eight-frame animation texture"));
    Check(!V->GetActiveSprites().ContainsByPredicate([](const auto& S){return S.VisualId==TEXT("MoonScythe");}),TEXT("Real Moon Scythe cast has no duplicate instant fan effect"));
}
void URogueSpellEffectsAudit::CheckMoonFrame()
{
    // The runtime accumulates the float steps we supplied. At exact loop
    // boundaries, Scene / FPS and repeated float addition can fall on opposite
    // sides of a frame edge; compare against the actual simulation clock.
    const float Age=MoonSimulationAge;
    Check(FMath::IsNearlyEqual(Age,Scene/RogueSpellReview::EmberCaptureFPS,.00001f),TEXT("Moon capture simulation time stays on the requested 30 fps timeline"));
    const bool Active=MoonProjectile.IsValid()&&!MoonProjectile->IsActorBeingDestroyed();
    if(Age+KINDA_SMALL_NUMBER<MoonFlightSeconds)
    {
        Check(Active,FString::Printf(TEXT("Actual Moon projectile remains in flight at %.3f seconds"),Age));
        if(!Active)return;
        auto* Moon=MoonProjectile.Get();const FVector Position=Moon->GetActorLocation();
        const FVector Delta=Position-MoonOrigin;
        const FQuat ArtRotation=Moon->SpellSprite->GetComponentQuat();
        Check(ArtRotation.Equals(MoonInitialRotation,.0001f)&&Moon->SpellSprite->GetComponentScale().Equals(MoonInitialScale,.0001f),
            FString::Printf(TEXT("Moon capture %02d keeps a fixed quad pose and size while the authored art animates"),Scene));
        const int32 ExpectedFrame=FMath::FloorToInt(Age*16.f)%8;
        const int32 ActualFrame=Moon->GetSpellFrameIndex();const FVector2D UV=Moon->SpellSprite->GetUVMin();
        Check(ActualFrame==ExpectedFrame,
            FString::Printf(TEXT("Moon capture %02d at %.7f seconds displays authored frame %d (actual %d, UV %.6f,%.6f)"),Scene,Age,ExpectedFrame,ActualFrame,UV.X,UV.Y));
        Check(Moon->SpellSprite->GetUVSize().Equals(MoonUVSize,.000001f)&&UV.X>=0&&UV.Y>=0&&UV.X+MoonUVSize.X<=1.000001&&UV.Y+MoonUVSize.Y<=1.000001,
            TEXT("Moon animation retains consistent sampling bounds inside the imported sheet"));
        if(const auto* PreviousUV=MoonFrameUVs.Find(ActualFrame))Check(UV.Equals(*PreviousUV,.000001f),TEXT("Looping to an authored Moon frame restores the same UV region"));
        else MoonFrameUVs.Add(ActualFrame,UV);
        if(MoonPreviousFrame!=INDEX_NONE&&ActualFrame!=MoonPreviousFrame)
            Check(!UV.Equals(MoonPreviousUV,.000001f),TEXT("A Moon frame change advances its actual sampled artwork"));
        Check(FVector::Dist2D(Position,MoonOrigin+MoonAim*(Age*420.f))<.1f,
            FString::Printf(TEXT("Moon capture %02d moves along its committed cast heading (%.1f units travelled)"),Scene,Delta.Size2D()));
        if(Scene>0)
        {
            Check(FVector::DotProduct(Position-MoonPreviousPosition,MoonAim)>0.f,
                FString::Printf(TEXT("Moon capture %02d travels outward while its drawn animation plays"),Scene));
        }
        if(Scene==6)
        {
            auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();Game->Phase=ERoguePhase::Paused;Moon->Tick(1.f);
            Check(Moon->GetActorLocation().Equals(Position,.0001f)&&Moon->GetSpellFrameIndex()==ActualFrame&&Moon->SpellSprite->GetUVMin().Equals(UV,.000001f),
                TEXT("Pause freezes Moon travel and its displayed authored frame"));Game->Phase=ERoguePhase::Playing;
        }
        MoonPreviousPosition=Position;MoonPreviousFrame=ActualFrame;MoonPreviousUV=UV;
    }
    else
    {
        Check(!Active,FString::Printf(TEXT("Moon capture %02d shows clean expiry after its finite %.3f-second flight"),Scene,MoonFlightSeconds));
        if(!Active)bMoonExpiryCaptured=true;
    }
}
void URogueSpellEffectsAudit::CheckEmberFrame()
{
    const auto Sprites=ARogueVFXSystem::Get(this)->GetActiveSprites();
    const auto* Cone=Sprites.FindByPredicate([](const FRogueVFXSpriteSnapshot& S){return S.VisualId==TEXT("EmberFan");});
    const int32 ConeCount=Sprites.FilterByPredicate([](const FRogueVFXSpriteSnapshot& S){return S.VisualId==TEXT("EmberFan");}).Num();
    const float Age=Scene/RogueSpellReview::EmberCaptureFPS;
    if(Age<.42f)
    {
        const int32 Expected=FMath::Clamp(FMath::FloorToInt(6.f*Age/.42f),0,5);
        Check(ConeCount==1&&Cone&&Cone->Frame==Expected&&FMath::IsNearlyEqual(Cone->Age,Age,.001f),
            FString::Printf(TEXT("Actual game capture %02d at %.3f seconds displays authored frame %d"),Scene,Age,Expected));
        if(Cone)
        {
            const FVector Direction=RogueWorldProjection::Right().GetSafeNormal2D();
            const double AimDot=FVector::DotProduct(Cone->Rotation.GetAxisX(),Direction);
            const double OriginError=FVector::Dist2D(Cone->Position-Direction*Cone->Size.X*.5f,Origin);
            Check(Cone->Facing==ERogueVFXFacing::Ground&&AimDot>.9999f&&OriginError<.01f,
                FString::Printf(TEXT("Animated cone retains its real cast origin, aim and ground projection (aim dot %.6f, origin error %.6f, %d cone)"),AimDot,OriginError,ConeCount));
        }
    }
    else Check(!Cone,FString::Printf(TEXT("Capture %02d shows clean expiry after the unchanged .42-second lifetime"),Scene));
}
void URogueSpellEffectsAudit::Finish()
{
    if(bFinished)return;bFinished=true;using namespace RogueSpellReview;
    if(bMoonAnimation)Check(MoonFrameUVs.Num()==8,TEXT("The real projectile displayed all eight distinct authored animation frames"));
    if(bMoonAnimation)Check(bMoonExpiryCaptured,TEXT("The captured sequence visibly includes the Moon projectile's genuine range expiry"));
    Check(Shots.Num()==(bGroundAnimation?GroundCaptureCount:bMoonAnimation?MoonCaptureFrameCount:bEmberAnimation?EmberCaptureCount:SceneCount),
        bGroundAnimation?FString(TEXT("All 34 fixed-time screenshots of the two real anchored casts and expiry completed")):bMoonAnimation?FString::Printf(TEXT("All %d fixed-time screenshots of the actual Moon flight and expired tail completed"),MoonCaptureFrameCount):bEmberAnimation?FString(TEXT("All 25 fixed-time screenshots of the same actual Ember cast completed")):FString(TEXT("All twenty real-world effect and weapon captures completed")));
    for(const auto& Shot:Shots)Check(PngSize(Folder/Shot)==FIntPoint(1920,1080),TEXT("Screenshot exists at the requested 1920x1080: ")+Shot);
    for(const auto& Pair:ProtectedFiles){TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Pair.Key)&&Bytes==Pair.Value,TEXT("Existing save unchanged: ")+Pair.Key);}
    const FString Fixture=bGroundAnimation?TEXT("Two real anchored casts on the seeded map. Bloom samples 0..4 seconds at .25s steps; Fault Line samples 0...8 seconds at .05s steps. Each includes expiry. Only the cast and its visual renderer advance; screenshots require visual review."):bMoonAnimation?TEXT("Same real Moon Scythe cooldown-triggered projectile on the actual seeded map, advanced at 30 fps while unrelated actors are frozen. The capture preserves Hecate's real starting loadout and continues at least .2 seconds beyond its scaled flight duration. Translation, eight authored frames at 16 fps, fixed quad pose, pause and visible expiry are checked. Human image review must verify the drawn counterclockwise motion and perspective."):bEmberAnimation?TEXT("Same real Ember Fan cast on the actual level floor, advanced manually at 30 fps while other actors are frozen. Screenshots 0000 through 0024 represent simulation time 0 through .8 seconds. Human image review remains necessary."):TEXT("Transient profiles on the actual level floor; gameplay-driven individual spells and weapon releases; final overview is presentation-only. Human image review remains necessary.");
    const int32 FPS=bEmberAnimation||bMoonAnimation?30:0;
    const float CaptureDuration=FPS?float(Shots.Num())/FPS:0.f;
    FString Report=FString::Printf(TEXT("{\"created_utc\":%s,\"passed\":%d,\"failures\":%d,\"fixture\":%s,\"capture_fps\":%d,\"capture_frame_count\":%d,\"capture_duration_seconds\":%.7f,\"last_capture_time_seconds\":%.7f,\"loop_cooldown_seconds\":%.7f,\"checks\":["),*Json(FDateTime::UtcNow().ToIso8601()),Checks.Num()-Failures,Failures,*Json(Fixture),FPS,Shots.Num(),CaptureDuration,FPS?float(FMath::Max(0,Shots.Num()-1))/FPS:0.f,bMoonAnimation?MoonLoopCooldownSeconds:0.f);
    for(int32 I=0;I<Checks.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Checks[I]);}Report+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)Report+=TEXT(",");Report+=Json(Shots[I]);}Report+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueSpellEffectsAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>180){Check(false,TEXT("Spell review finishes within three minutes"));Finish();return;}
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    if(!Game||!PC||!Settings||!Game->Hero||!Game->Progression||!Game->Divinity||Now-Started<4)return;
    if(Folder.IsEmpty())
    {
        bEmberAnimation=FParse::Param(FCommandLine::Get(),TEXT("RogueEmberAnimationAudit"));
        bMoonAnimation=FParse::Param(FCommandLine::Get(),TEXT("RogueMoonAnimationAudit"));
        bGroundAnimation=FParse::Param(FCommandLine::Get(),TEXT("RogueGroundAnimationAudit"));
        FString Label;if(!FParse::Value(FCommandLine::Get(),TEXT("RogueSpellEffectsLabel="),Label))Label=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/SpellEffects")/FPaths::MakeValidFileName(Label));IFileManager::Get().MakeDirectory(*Folder,true);
        Check(!Game->Progression->IsPersistentProfile(),TEXT("Unattended startup disables persistent player progress"));
        if(Game->Progression->IsPersistentProfile()){Finish();return;}
        TArray<FString> Paths;IFileManager::Get().FindFilesRecursive(Paths,*(FPaths::ProjectSavedDir()/TEXT("SaveGames")),TEXT("*.sav"),true,false);
        for(const auto& Path:Paths){TArray<uint8> Bytes;if(FFileHelper::LoadFileToArray(Bytes,*Path))ProtectedFiles.Add(Path,MoveTemp(Bytes));}
        Game->Progression=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());Game->StartRun();Origin=Game->Hero->GetActorLocation();
        Settings->SetCameraShakeScale(0);Settings->SetCombatEffectsScale(1.f);Settings->SetInterfaceScale(1.f);
        PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),false);if(PC->GetHUD())PC->GetHUD()->bShowHUD=false;
        Check(ARogueVFXSystem::MasteryEffectTexture()!=nullptr,TEXT("The production spell-effect atlas loads in this executable"));
        // Prime each custom material branch before freezing short-lived spells.
        // Source textures and shader maps must complete before the first review
        // image, rather than letting the initial effects vanish during compile.
        const FName Ids[]={TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"),TEXT("GraniteRing"),TEXT("MoonScythe"),TEXT("PestilentBloom"),TEXT("FrozenSpikes"),TEXT("SearingBrand")};
        for(int32 I=0;I<8;++I)ARogueVFXSystem::SetMasteryPersistent(this,Ids[I],Ids[I],Origin+RogueWorldProjection::Right()*(I-3.5f)*60.f,35.f,RogueWorldProjection::Right(),true,.5f);
        TArray<UObject*> Assets;
        if(auto* Texture=ARogueVFXSystem::MasteryEffectTexture())Assets.Add(Texture);
        if(auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_EmberFan.T_EmberFan")))Assets.Add(Texture);
        if(auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_MoonScytheAnimation.T_MoonScytheAnimation")))Assets.Add(Texture);
        if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SpellEffects/M_SpellEffects.M_SpellEffects"))){Assets.Add(Material);Material->EnsureIsComplete();}
        if(bMoonAnimation)if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Refinement/M_RogueRefinement.M_RogueRefinement"))){Assets.Add(Material);Material->EnsureIsComplete();}
        FAssetCompilingManager::Get().FinishCompilationForObjects(Assets);
        FlushRenderingCommands();WarmupAt=Now;
        FreezePresentation();
        return;
    }
    if(!bArtWarmed)
    {
        auto* Texture=ARogueVFXSystem::MasteryEffectTexture();
        auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SpellEffects/M_SpellEffects.M_SpellEffects"));
        if(Now-WarmupAt<2.f||!Texture||!Texture->GetResource()||!Material||!Material->IsComplete())return;
        Check(true,TEXT("Spell texture render resource and compiled material are ready before the first capture"));bArtWarmed=true;
    }
    if(!bPrepared){Prepare(Game);return;}
    const bool Animation=bEmberAnimation||bMoonAnimation||bGroundAnimation;
    if(Now-PreparedAt<(Animation?.15:1.)||GFrameCounter<=PreparedFrame+(Animation?4:12))return;
    if(!bShot)
    {
        int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);Check(Width==1920&&Height==1080,TEXT("Actual viewport matches requested capture dimensions"));
        CurrentShot=bGroundAnimation?FString::Printf(TEXT("%s-%04d.png"),Scene<RogueSpellReview::GroundFramesPerPower?TEXT("Bloom"):TEXT("FaultLine"),Scene%RogueSpellReview::GroundFramesPerPower):bMoonAnimation?FString::Printf(TEXT("MoonScythe-%04d.png"),Scene):bEmberAnimation?FString::Printf(TEXT("EmberFan-%04d.png"),Scene):FString(RogueSpellReview::Name(Scene))+TEXT(".png");Shots.Add(CurrentShot);
        FScreenshotRequest::RequestScreenshot(Folder/CurrentShot,false,false,false,FIntRect(),true);bShot=true;ShotAt=Now;return;
    }
    if(Now-ShotAt<(Animation?.05:.45))return;
    if(IFileManager::Get().FileSize(*(Folder/CurrentShot))<=1024&&Now-ShotAt<5)return;
    if(bGroundAnimation)
    {
        ++Scene;
        if(Scene>=RogueSpellReview::GroundCaptureCount){Finish();return;}
        if(Scene==RogueSpellReview::GroundFramesPerPower){bPrepared=false;return;}
        const bool Bloom=Scene<RogueSpellReview::GroundFramesPerPower;
        const float Step=Bloom?.25f:.05f;
        Game->Divinity->Tick(Step);auto* V=ARogueVFXSystem::Get(this);V->Tick(Step);
        const auto Active=V->GetActiveSprites();
        const FName Id=Bloom?TEXT("PestilentBloom"):TEXT("FaultLine");
        const int32 Frame=Scene%RogueSpellReview::GroundFramesPerPower;
        if(Frame==RogueSpellReview::GroundFramesPerPower-1)
            Check(!Active.ContainsByPredicate([Id](const auto& S){return S.VisualId==Id&&!S.PersistentId.IsNone();}),TEXT("The expired cast releases its animated material: ")+Id.ToString());
        PreparedAt=Now;PreparedFrame=GFrameCounter;bShot=false;return;
    }
    if(bEmberAnimation)
    {
        if(++Scene>=RogueSpellReview::EmberCaptureCount){Finish();return;}
        ARogueVFXSystem::Get(this)->Tick(1.f/RogueSpellReview::EmberCaptureFPS);CheckEmberFrame();
        PreparedAt=Now;PreparedFrame=GFrameCounter;bShot=false;return;
    }
    if(bMoonAnimation)
    {
        if(++Scene>=MoonCaptureFrameCount){Finish();return;}
        const float Step=1.f/RogueSpellReview::EmberCaptureFPS;MoonSimulationAge+=Step;
        if(MoonProjectile.IsValid()&&!MoonProjectile->IsActorBeingDestroyed())MoonProjectile->Tick(Step);
        ARogueVFXSystem::Get(this)->Tick(1.f/RogueSpellReview::EmberCaptureFPS);CheckMoonFrame();
        PreparedAt=Now;PreparedFrame=GFrameCounter;bShot=false;return;
    }
    if(++Scene>=RogueSpellReview::SceneCount){Finish();return;}bPrepared=false;
}
