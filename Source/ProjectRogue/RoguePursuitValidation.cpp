#include "RogueChronicleValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RoguePickup.h"
#include "RogueExperience.h"
#include "RogueExpedition.h"
#include "RogueWorldInteraction.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueProjectile.h"
#include "RogueWarningSigil.h"
#include "RogueVFX.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueRunReport.h"
#include "RogueValidationHelpers.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"

namespace RoguePursuitAudit
{
const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta")};
bool TextureCompiling(const UTexture2D* Texture)
{
#if WITH_EDITOR
    return Texture&&Texture->IsCompiling();
#else
    return false;
#endif
}
UStaticMeshComponent* SiteBody(ARogueWorldInteractable* Site)
{
    if(!Site) return nullptr;
    return Site->Kind==ERogueWorldSite::Treasure?static_cast<UStaticMeshComponent*>(Site->Sprite.Get()):Site->Art.Get();
}
bool HasAuthoredSiteBody(ARogueWorldInteractable* Site)
{
    auto* Body=SiteBody(Site);
    auto* Material=Body?Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0)):nullptr;
    UTexture* Texture=Material?Material->K2_GetTextureParameterValue(TEXT("AtlasTexture")):nullptr;
    if(!Site||!Site->HasVisibleBody()||!Body||!Body->IsVisible()||!Body->IsRegistered()||!Body->GetStaticMesh()||!Texture) return false;
    FVector2D UV,Size;
    if(Site->Kind==ERogueWorldSite::Treasure)
    {
        FVector2D Max;
        if(Site->Sprite->SpriteName!=TEXT("Loot")||Texture->GetPathName()!=TEXT("/Game/Art/T_RogueAtlas.T_RogueAtlas")||
            !URogueSpriteComponent::GetAtlasUV(TEXT("Loot"),UV,Max)) return false;
        Size=Max-UV;
    }
    else
    {
        if(!Site->IsUsingImportedBody()||Texture!=Site->Art->GetArtTexture()||
            Texture->GetPathName()!=TEXT("/Game/Art/Refinement/T_SanctuaryProps.T_SanctuaryProps")) return false;
        UV=Site->Art->GetUVMin();Size=Site->Art->GetUVSize();
    }
    return FMath::IsNearlyEqual(Material->K2_GetScalarParameterValue(TEXT("UOffset")),float(UV.X),.0001f)&&
        FMath::IsNearlyEqual(Material->K2_GetScalarParameterValue(TEXT("VOffset")),float(UV.Y),.0001f)&&
        FMath::IsNearlyEqual(Material->K2_GetScalarParameterValue(TEXT("UScale")),float(Size.X),.0001f)&&
        FMath::IsNearlyEqual(Material->K2_GetScalarParameterValue(TEXT("VScale")),float(Size.Y),.0001f)&&
        Material->K2_GetVectorParameterValue(TEXT("Tint")).A>=.99f;
}
FString SiteRenderDiagnostic(ARogueWorldInteractable* Site)
{
    auto* Body=SiteBody(Site);auto* Material=Body?Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0)):nullptr;
    auto* Texture=Material?Material->K2_GetTextureParameterValue(TEXT("AtlasTexture")):nullptr;
    return FString::Printf(TEXT("site=%s actor=%s component=%s texture=%s material=%s registered=%d render_state=%d last_on_screen=%.3f"),
        *GetNameSafe(Site),Site?*Site->GetActorLocation().ToCompactString():TEXT("none"),
        Body?*Body->GetComponentLocation().ToCompactString():TEXT("none"),*GetPathNameSafe(Texture),*GetNameSafe(Material),
        Body&&Body->IsRegistered(),Body&&Body->IsRenderStateCreated(),Body?Body->GetLastRenderTimeOnScreen():-1.f);
}
double DamageFor(const URogueRunReport* Report,FName Id)
{
    if(!Report) return 0;
    const auto* Row=Report->GetSummary().Damage.FindByPredicate([Id](const FRogueDamageEntry& E){return E.SourceId==Id;});
    return Row?Row->Damage:0;
}
ARogueArena* Arena(UWorld* World)
{
    for(TActorIterator<ARogueArena> It(World);It;++It) return *It;
    return nullptr;
}
void FreezeEffects(UWorld* World)
{
    for(TActorIterator<ARogueCombatEffect> It(World);It;++It) It->SetActorTickEnabled(false);
    for(TActorIterator<ARogueWarningSigil> It(World);It;++It) It->SetActorTickEnabled(false);
    if(auto* Effects=ARogueVFXSystem::Get(World,false)) Effects->SetActorTickEnabled(false);
}
void ResetEffects(UWorld* World)
{
    if(auto* Effects=ARogueVFXSystem::Get(World,false))
    {Effects->Reset();Effects->SetActorTickEnabled(true);}
}
void AdvanceEffects(UWorld* World,float DeltaSeconds)
{
    if(auto* Effects=ARogueVFXSystem::Get(World,false)) Effects->Tick(DeltaSeconds);
}
FVector ClearLane(UWorld* World)
{
    for(int32 Y=-8;Y<=8;++Y) for(int32 X=-8;X<=8;++X)
    {
        const FVector P(X*100.,Y*100.,0),Q=P+FVector(650,0,0);
        if(ARogueArena::ResolveMovement(P,P,40,World).Equals(P,.2)&&
            ARogueHero::HasClearMeleePath(World,P,Q,40)) return P;
    }
    return FVector::ZeroVector;
}
}

void URogueChronicleValidationSubsystem::ClearGallery()
{
    for(auto& Actor:GalleryActors) if(Actor.IsValid()) Actor->Destroy();
    GalleryActors.Reset();
}

void URogueChronicleValidationSubsystem::TickPursuit(float Dt,ARogueGameMode* G,ARogueHUD* H)
{
    auto* Hero=G->Hero.Get();auto* Arena=RoguePursuitAudit::Arena(GetWorld());
    switch(Stage)
    {
    case 1:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("FallenHoplite"));ClearCombatants(G);
            Hero->SetActorLocation(FVector::ZeroVector);Hero->SetMoveInput(FVector2D::ZeroVector);
            for(int32 I=0;I<RogueExperience::TierCount;++I)
            {
                const auto& Tier=RogueExperience::GetTiers()[I];
                auto* Crystal=GetWorld()->SpawnActor<ARoguePickup>();
                if(!Crystal) {Check(false,TEXT("Five-tier crystal actor spawned"));continue;}
                Crystal->SetActorLocation(FVector(-360+I*180,100,0));Crystal->InitializeExperience(Tier.Amount);
                Crystal->SetActorTickEnabled(false);GalleryActors.Add(Crystal);
                Check(Crystal->ExperienceTier==I&&Crystal->ExperienceAmount==Tier.Amount,
                    FString::Printf(TEXT("XP tier %d preserves exact value and visual tier"),I));
                const FVector2D ExpectedUV(float(Tier.SourceRect.Min.X)/RogueExperience::ArtWidth,float(Tier.SourceRect.Min.Y)/RogueExperience::ArtHeight);
                Check(Crystal->CrystalArt->GetUVMin().Equals(ExpectedUV,.0001)&&Crystal->Halo->IsVisible()&&
                    Crystal->Halo->SpriteTint.Equals(FLinearColor(Tier.Color.R*.09f,Tier.Color.G*.09f,Tier.Color.B*.09f,1),.001f),FString::Printf(TEXT("XP tier %d has the correct unclipped UV and matching halo"),I));
            }
            G->Announce(TEXT("CRYSTAL GALLERY  •  1 / 3 / 8 / 25 / 75 XP"),60.f);
            bActionReady=true;Settle();break;
        }
        {
            // In editor game worlds LoadObject can return a compiling texture:
            // GetSizeX/Y then expose placeholder dimensions until a later frame.
            bool Compiling=false;
            for(const auto& Actor:GalleryActors) if(auto* Crystal=Cast<ARoguePickup>(Actor.Get()))
                Compiling|=RoguePursuitAudit::TextureCompiling(Crystal->CrystalArt->GetArtTexture());
            if(Compiling&&Elapsed-StageTime<15.f) break;
            Check(!Compiling,TEXT("XP texture finishes asynchronous compilation before its rendered checks"));
            for(const auto& Actor:GalleryActors) if(auto* Crystal=Cast<ARoguePickup>(Actor.Get()))
            {
                auto* Texture=Crystal->CrystalArt->GetArtTexture();
                auto* Material=Cast<UMaterialInstanceDynamic>(Crystal->CrystalArt->GetMaterial(0));
                const FIntPoint Imported=Texture?Texture->GetImportedSize():FIntPoint::ZeroValue;
                Check(Crystal->IsUsingExperienceArt()&&Crystal->CrystalArt->GetStaticMesh()&&Texture&&Material&&
                    Texture->GetPathName()==TEXT("/Game/Art/Pursuit/T_ExperienceCrystals.T_ExperienceCrystals")&&
                    Imported==FIntPoint(RogueExperience::ArtWidth,RogueExperience::ArtHeight)&&
                    Texture->GetSizeX()==RogueExperience::ArtWidth&&Texture->GetSizeY()==RogueExperience::ArtHeight&&
                    Texture->GetResource()&&Material->K2_GetTextureParameterValue(TEXT("AtlasTexture"))==Texture,
                    FString::Printf(TEXT("XP tier %d uses the ready imported measured crystal sheet and bound material"),Crystal->ExperienceTier));
                Check(true,FString::Printf(TEXT("XP tier %d texture diagnostic: asset=%s imported=%dx%d runtime=%dx%d compiling=%d resource=%d material=%s"),
                    Crystal->ExperienceTier,*GetPathNameSafe(Texture),Imported.X,Imported.Y,Texture?Texture->GetSizeX():0,Texture?Texture->GetSizeY():0,
                    RoguePursuitAudit::TextureCompiling(Texture),Texture&&Texture->GetResource(),*GetNameSafe(Material)));
            }
        }
        if(!Shot(TEXT("01-Five-Experience-Tiers.png"))) break;
        ClearGallery();Character=0;Advance();break;
    case 2:
        if(!bActionReady)
        {
            ClearGallery();StartFixture(G,TEXT("FallenHoplite"));ClearCombatants(G);
            const ERogueWorldSite Desired=ERogueWorldSite(Character);FIntPoint Key=FIntPoint::ZeroValue;FVector Relative=FVector::ZeroVector;bool Found=false;
            for(int32 Y=-20;Y<=20&&!Found;++Y) for(int32 X=-20;X<=20&&!Found;++X)
            {
                ERogueWorldSite Kind;FVector Local;
                if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Local)&&Kind==Desired)
                {Key=FIntPoint(X,Y);Relative=Local;Found=true;}
            }
            Check(Found,FString::Printf(TEXT("Real expedition ledger provides world site kind %d"),Character));
            if(!Found) {Finish();break;}
            const FVector Center=FVector(Key.X*1536.,Key.Y*1536.,0)+Relative;
            Hero->SetActorLocation(Center+FVector(0,150,0));
            if(Arena) Arena->RefreshStreaming(Hero->GetActorLocation(),true);
            G->Expedition->RefreshPresentation();G->RefreshInteractionFocus();
            FRogueInteractionPrompt Prompt;
            Check(G->GetFocusedInteraction(Prompt)&&!Prompt.ObjectName.IsEmpty()&&!Prompt.Action.IsEmpty(),
                FString::Printf(TEXT("World site %d has a real nearby interaction prompt"),Character));
            auto* Fresh=G->Expedition->GetFocusedSite();
            Check(Fresh&&Fresh->Kind==Desired&&RoguePursuitAudit::HasAuthoredSiteBody(Fresh),
                FString::Printf(TEXT("Fresh world site %d binds its authored body atlas, UVs and material"),Character));
            if(Fresh) Check(true,TEXT("Fresh site diagnostic: ")+Fresh->GetVisualDiagnostic());
            for(int32 State=1;State<=2;++State)
            {
                auto* Site=GetWorld()->SpawnActor<ARogueWorldInteractable>();if(!Site) continue;
                Site->SetActorLocation(Center+FVector(State==1?-340:340,0,0));Site->Initialize(Key,Desired,false);
                if(State==1) Site->SetConsumed();else Site->SetOutcome(false);
                GalleryActors.Add(Site);
                Check(RoguePursuitAudit::HasAuthoredSiteBody(Site),
                    FString::Printf(TEXT("World site %d state %d retains its authored atlas, UVs and full material opacity"),Character,State));
                Check(true,TEXT("Used/failed site diagnostic: ")+Site->GetVisualDiagnostic());
            }
            G->Announce(TEXT("SITE GALLERY  •  USED / FRESH / FAILED"),60.f);
            bActionReady=true;Settle();break;
        }
        if(!Shots.Contains(FString::Printf(TEXT("02-WorldSite-%d-Fresh-Used-Failed.png"),Character)))
        {
            TArray<ARogueWorldInteractable*> Sites={G->Expedition->GetFocusedSite()};
            for(const auto& Actor:GalleryActors) if(auto* Site=Cast<ARogueWorldInteractable>(Actor.Get())) Sites.Add(Site);
            for(int32 Index=0;Index<Sites.Num();++Index)
            {
                auto* Body=RoguePursuitAudit::SiteBody(Sites[Index]);
                // Actual renderer feedback catches stale proxies after origin shifts;
                // visibility flags and CPU transforms alone do not prove this.
                Check(Body&&Body->IsRenderStateCreated()&&Body->GetLastRenderTimeOnScreen()>0.f&&
                    Body->GetLastRenderTimeOnScreen()>=GetWorld()->GetTimeSeconds()-.5f,
                    FString::Printf(TEXT("World site %d visual %d has recent on-screen renderer feedback"),Character,Index));
                Check(true,TEXT("Site renderer diagnostic: ")+RoguePursuitAudit::SiteRenderDiagnostic(Sites[Index]));
            }
        }
        if(!Shot(FString::Printf(TEXT("02-WorldSite-%d-Fresh-Used-Failed.png"),Character))) break;
        if(++Character<7) {bActionReady=false;Settle();break;}
        ClearGallery();Character=0;Advance();break;
    case 3:
        if(!bActionReady)
        {
            StartFixture(G,RoguePursuitAudit::Characters[Character]);ClearCombatants(G);
            const FVector Origin=RoguePursuitAudit::ClearLane(GetWorld());Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);
            if(Arena) Arena->RefreshStreaming(Origin,true);
            // Explicit presentation build: enough surviving targets to show each
            // real class attack. This is independent of the normal balance bot.
            if(Character==0) Hero->Stats.ProjectileCount=3;
            if(Character==2) Hero->Stats.ChainCount=3;
            for(int32 I=0;I<5;++I)
            {
                const FVector Position=Origin+FVector(135+I*95,(I%2)*85,0);
                if(auto* E=G->SpawnEnemy(0,&Position)) {E->Health=E->MaxHealth=100000;E->SetActorTickEnabled(false);}
            }
            if(Character==1)
            {
                for(FName Id:{FName(TEXT("AsphodelLegion")),FName(TEXT("ShadesOfStyx"))})
                {
                    G->Phase=ERoguePhase::ChoosingBoon;G->BoonChoices={URogueDivinity::FindPower(Id)};G->BoonChoiceRarities={ERogueRarity::Common};
                    Check(G->Divinity->AcquireChoice(0),TEXT("Hecate gallery acquires actual formation: ")+Id.ToString());G->Phase=ERoguePhase::Playing;
                }
                Hero->RefreshStats();G->Divinity->Tick(.1f);G->Summons->TickComponent(.1f,LEVELTICK_All,nullptr);
            }
            int32 Chains=0,PrimarySpearShots=0;
            for(int32 Step=0;Step<210;++Step)
            {
                Hero->Tick(1.f/60.f);
                Hero->Sprite->AdvanceAnimation(1.f/60.f);
                if(Character==1) for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)) {Ally->SetActorTickEnabled(false);Ally->Tick(1.f/60.f);}
                for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) if(!It->IsActorBeingDestroyed())
                {
                    It->SetActorTickEnabled(false);It->Tick(1.f/60.f);Chains=FMath::Max(Chains,It->GetCompletedChainCount());
                    if(Character==0&&It->IsPrimaryProjectile()&&It->GetDamageSource()==TEXT("Weapon.Spear")) ++PrimarySpearShots;
                }
                RoguePursuitAudit::AdvanceEffects(GetWorld(),1.f/60.f);
            }
            const FName Source=URogueRunReport::WeaponSource(Hero->GetActiveWeapon());
            Check(RoguePursuitAudit::DamageFor(G->RunReport,Source)>0,TEXT("Actual class primary reaches damage attribution: ")+Source.ToString());
            if(Character==0)
            {
                Check(Hero->GetReleasedMeleeStrikeCount()>=3&&PrimarySpearShots==0&&Hero->GetPendingMeleeFollowups()==0,
                    TEXT("Hoplite releases independently timed melee strikes without projectiles or buffered bursts"));
                const float ExpectedInterval=Hero->Stats.AttackInterval/3.f;
                Check(FMath::IsNearlyEqual(Hero->GetCombatStats().AttackInterval,ExpectedInterval,.0001f),
                    TEXT("Three melee attacks divide the ordinary spear interval by three"));
                // Reach a real anticipation frame, then cancel it through the normal dodge API.
                for(int32 Step=0;Step<240&&!Hero->IsPrimaryAttackPending();++Step)
                {Hero->Tick(1.f/60.f);Hero->Sprite->AdvanceAnimation(1.f/60.f);RoguePursuitAudit::AdvanceEffects(GetWorld(),1.f/60.f);}
                const bool HadWindup=Hero->IsPrimaryAttackPending();
                const int32 BeforeDodge=Hero->GetReleasedMeleeStrikeCount();
                const int32 BeforeCharges=Hero->GetDodgeCharges();
                Hero->TryDodge();
                Check(HadWindup&&Hero->IsDodging()&&!Hero->IsPrimaryAttackPending()&&Hero->GetDodgeCharges()==BeforeCharges-1,
                    TEXT("A real dodge spends one charge and cancels the pending independent melee strike"));
                Hero->Tick(.05f);Hero->Sprite->AdvanceAnimation(.05f);
                Check(Hero->GetReleasedMeleeStrikeCount()==BeforeDodge,TEXT("Cancelled anticipation deals no melee damage during the dodge"));
                for(int32 Step=0;Step<120&&Hero->IsDodging();++Step)
                {Hero->Tick(1.f/60.f);Hero->Sprite->AdvanceAnimation(1.f/60.f);RoguePursuitAudit::AdvanceEffects(GetWorld(),1.f/60.f);}
                Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);
                RoguePursuitAudit::ResetEffects(GetWorld());
                for(TActorIterator<ARogueCombatEffect> It(GetWorld());It;++It) It->Destroy();
                const int32 BeforeCapture=Hero->GetReleasedMeleeStrikeCount();
                // Advance the character's actual animation clock with each simulated step.
                // Stop on the next real release, preserving its pose and short-lived thrust.
                for(int32 Step=0;Step<240&&Hero->GetReleasedMeleeStrikeCount()==BeforeCapture;++Step)
                {Hero->Tick(1.f/60.f);Hero->Sprite->AdvanceAnimation(1.f/60.f);RoguePursuitAudit::AdvanceEffects(GetWorld(),1.f/60.f);}
                const auto* Effects=ARogueVFXSystem::Get(GetWorld(),false);
                const auto Sprites=Effects?Effects->GetActiveSprites():TArray<FRogueVFXSpriteSnapshot>();
                Check(Hero->GetReleasedMeleeStrikeCount()==BeforeCapture+1&&Hero->GetLastMeleeHitCount()>0&&!Hero->IsDodging()&&
                    Sprites.ContainsByPredicate([](const FRogueVFXSpriteSnapshot& Sprite)
                    {return Sprite.School==ERogueVFXSchool::Ares&&Sprite.Row==0&&Sprite.Size.X>100&&Sprite.Age<.14f;}),
                    TEXT("Melee screenshot captures a newly released real thrust after the separate dodge test"));
                // Preserve the simulated release frame while the renderer settles.
                Hero->Sprite->SetComponentTickEnabled(false);
            }
            if(Character==2) Check(Chains>0,TEXT("Actual primary bow arrows complete chain jumps"));
            if(Character==1)
            {
                const auto Army=G->Summons->GetSnapshot();
                Check(Army.Warriors>0&&Army.Ghosts>0&&Army.ActiveCount<=Army.Capacity,TEXT("Hecate maintains both real Hades armies within capacity"));
                Check(RoguePursuitAudit::DamageFor(G->RunReport,TEXT("Summon.AsphodelLegion"))+
                    RoguePursuitAudit::DamageFor(G->RunReport,TEXT("Summon.ShadesOfStyx"))>0,TEXT("Real army attacks reach their own damage sources"));
            }
            RoguePursuitAudit::FreezeEffects(GetWorld());G->AnnouncementRemaining=0;
            bActionReady=true;Settle();break;
        }
        if(Character==0)
        {
            const auto* Effects=ARogueVFXSystem::Get(GetWorld(),false);
            Check(Effects&&!Effects->IsActorTickEnabled()&&Effects->GetSnapshot().ActiveCount>0&&
                !Hero->Sprite->IsComponentTickEnabled()&&Hero->Sprite->GetAnimationState()==ERogueAnimationState::Attack,
                TEXT("Actual melee release art and attack pose remain frozen through screenshot settling"));
        }
        if(!Shot(FString::Printf(TEXT("03-Class-%s-ActualCombat.png"),*RoguePursuitAudit::Characters[Character].ToString()))) break;
        Hero->Sprite->SetComponentTickEnabled(true);RoguePursuitAudit::ResetEffects(GetWorld());
        if(++Character<3) {bActionReady=false;Settle();break;}
        Advance();break;
    case 4:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("FallenHoplite"));ClearCombatants(G);Hero->SetActorLocation(FVector::ZeroVector);
            if(Arena) Arena->RefreshStreaming(FVector::ZeroVector,true);
            G->RunTime=G->RunDuration-.05f;G->Tick(.1f);
            Check(IsValid(G->Boss),TEXT("Warden arrives through the actual deadline scheduler"));
            if(!G->Boss) {Finish();break;}
            const FVector P=G->Boss->GetActorLocation();
            Check(Hero->IsPointInCombatView(P,FMath::Max(65.f,G->Boss->CollisionRadius))&&
                FVector::Dist2D(Hero->GetActorLocation(),P)>=G->GetWardenArrivalMinimumDistance()-.1f,
                TEXT("Actual Warden arrival is visible with safe camera-scaled separation"));
            Check(G->Boss->GetWardenRecoveryRemaining()>=2.39f,TEXT("Actual Warden arrival preserves the full opening recovery"));
            for(ARogueEnemy* E:G->Enemies) if(IsValid(E)) E->SetActorTickEnabled(false);
            bActionReady=true;Settle();break;
        }
        if(!Shot(TEXT("04-Warden-ActualArrival.png"))) break;
        BossPhase=1;Advance();break;
    case 5:
    {
        auto* Boss=G->Boss.Get();if(!IsValid(Boss)) {Check(false,TEXT("Warden available for warning fixtures"));Finish();break;}
        if(!bActionReady)
        {
            RoguePursuitAudit::ResetEffects(GetWorld());
            for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) It->Destroy();
            for(TActorIterator<ARogueCombatEffect> It(GetWorld());It;++It) It->Destroy();
            Hero->SetActorLocation(FVector::ZeroVector);Boss->SetActorLocation(FVector(240,0,0));
            Boss->Health=Boss->MaxHealth*(BossPhase==1?1.f:BossPhase==2?.6f:.3f);
            const int32 Pattern=BossPhase==2?2:0;
            for(int32 Step=0;Step<800;++Step)
            {
                if(Boss->GetWardenPhase()==BossPhase&&Boss->TelegraphRemaining>0&&Boss->GetWardenAttackId()==Pattern) break;
                if(Boss->TelegraphRemaining>0&&Boss->GetWardenAttackId()!=Pattern)
                {
                    Hero->SetActorLocation(FVector(-1200,-1200,0));Boss->Tick(Boss->TelegraphRemaining+.01f);
                    Hero->SetActorLocation(FVector::ZeroVector);Boss->SetActorLocation(FVector(240,0,0));
                    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) It->Destroy();
                    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) It->Destroy();
                }
                else Boss->Tick(.05f);
            }
            Check(Boss->GetWardenPhase()==BossPhase&&Boss->TelegraphRemaining>0&&Boss->GetWardenAttackId()==Pattern,
                FString::Printf(TEXT("Real Warden phase %d reaches its warning state"),BossPhase));
            int32 Sigils=0;bool Imported=true;
            for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) if(!It->IsActorBeingDestroyed()) {++Sigils;Imported&=It->HasImportedArt();}
            Check(Sigils>0&&Imported,FString::Printf(TEXT("Phase %d warnings render imported sigils"),BossPhase));
            RoguePursuitAudit::FreezeEffects(GetWorld());bActionReady=true;Settle();break;
        }
        if(!Shot(FString::Printf(TEXT("05-Warden-Phase%d-ImportedWarning.png"),BossPhase))) break;
        const float Remaining=Boss->TelegraphRemaining;const FVector Target=Boss->TelegraphTarget;
        G->Phase=ERoguePhase::Paused;Boss->Tick(.5f);
        bool Frozen=true;for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)
        {const float Before=It->GetRemainingTime();It->Tick(.5f);Frozen&=FMath::IsNearlyEqual(Before,It->GetRemainingTime());}
        Check(Frozen&&FMath::IsNearlyEqual(Remaining,Boss->TelegraphRemaining)&&Target.Equals(Boss->TelegraphTarget),
            FString::Printf(TEXT("Phase %d sigils and captured attack geometry freeze together on pause"),BossPhase));
        G->Phase=ERoguePhase::Playing;Hero->SetActorLocation(FVector(-1200,-1200,0));Boss->Tick(Remaining+.01f);
        Check(Boss->GetWardenRecoveryRemaining()>1.f,FString::Printf(TEXT("Phase %d warning releases into retaliation recovery"),BossPhase));
        for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) It->Destroy();Hero->SetActorLocation(FVector::ZeroVector);
        if(++BossPhase<=3) {bActionReady=false;Settle();break;}
        const float EndTime=G->RunTime;const int32 Kills=G->Kills;Boss->TakeHit(10000000,false,0,false,TEXT("Weapon.Spear"));
        Check(G->bVictoryPending&&G->Kills==Kills+1,TEXT("Warden rewards trigger one safe crystal collection window"));
        Check(RogueValidation::DrainVictoryCollection(G)&&G->Level>1&&FMath::IsNearlyEqual(G->RunTime,EndTime),
            TEXT("Boss XP grants ordinary run levels before victory while combat time remains frozen"));
        RoguePursuitAudit::ResetEffects(GetWorld());
        CheckSummary(G,TEXT("Pursuit Warden fixture"));Advance();break;
    }
    case 6:
        if(!Shot(TEXT("06-Warden-XPCollected-Victory.png"))) break;
        Advance();break;
    case 7:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("FallenHoplite"));ClearCombatants(G);Hero->SetActorLocation(FVector::ZeroVector);
            G->MaximumEnemies=1;const FVector P(-1600,0,0);PursuedEnemy=G->SpawnEnemy(0,&P);
            auto* E=PursuedEnemy.Get();if(!E) {Check(false,TEXT("Wounded pursuit actor spawned"));Finish();break;}
            E->SetActorTickEnabled(false);E->TakeHit(E->MaxHealth*.25f,false,0,false,TEXT("Weapon.Spear"));
            const float Wounded=E->Health,Maximum=E->MaxHealth;const FVector Old=E->GetActorLocation();const int32 Kills=G->Kills;
            const int64 XP=G->Expedition->GetOutstandingExperience();
            for(int32 Step=0;Step<120&&G->GetPursuitSnapshot().Reentries==0;++Step)
            {
                Hero->SetActorLocation(FVector(Step*55.f,0,0));if(Arena) Arena->RefreshStreaming(Hero->GetActorLocation());G->Tick(.1f);
            }
            Check(IsValid(E)&&!E->GetActorLocation().Equals(Old)&&G->GetPursuitSnapshot().Reentries>0,
                TEXT("Sustained real director updates relocate the original pursuing actor"));
            Check(FMath::IsNearlyEqual(E->Health,Wounded)&&FMath::IsNearlyEqual(E->MaxHealth,Maximum)&&G->Kills==Kills&&G->Expedition->GetOutstandingExperience()==XP,
                TEXT("Pursuit preserves wounds, maximum HP, kill count and XP ledger"));
            Check(FRoguePursuit::IsOutsideView(Hero,E->GetActorLocation(),160),TEXT("Pursuit arrival begins beyond the visible sprite margin"));
            for(int32 Step=0;Step<200&&!Hero->IsPointInCombatView(E->GetActorLocation(),80.f);++Step) E->Tick(.05f);
            Check(Hero->IsPointInCombatView(E->GetActorLocation(),80.f)&&FMath::IsNearlyEqual(E->Health,Wounded),
                TEXT("The same wounded pursuer walks naturally back into camera view"));
            G->Announce(TEXT("PURSUIT  •  The same wounded enemy returns"),60.f);bActionReady=true;Settle();break;
        }
        if(!Shot(TEXT("07-Wounded-Pursuer-Returns.png"))) break;
        G->MaximumEnemies=180;Advance();break;
    case 8:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("Hecate"));ClearCombatants(G);Hero->SetActorLocation(FVector::ZeroVector);
            if(Arena) Arena->RefreshStreaming(FVector::ZeroVector,true);
            // Explicit bounded load fixture, not balance: high HP prevents the
            // sample ending before sustained actor/render cost can be measured.
            Hero->Stats.MaxHealth=1000000;Hero->Health=1000000;Hero->SetActorTickEnabled(true);
            for(int32 I=0;I<160;++I)
            {
                const float Angle=I*2*PI/160;const FVector P(FMath::Cos(Angle)*(450+(I%4)*80),FMath::Sin(Angle)*(450+(I%4)*80),0);
                if(auto* E=G->SpawnEnemy(I%12==5?0:I%12,&P)) E->Health=E->MaxHealth=1000000;
            }
            G->Summons->SetBaseCapacity(24);FRogueSummonRequest Request;Request.MaxHealth=1000000;Request.Duration=60;Request.Damage=12;
            Request.SourceId=TEXT("AsphodelLegion");G->Summons->SummonBurst(Request,12);
            Request.Kind=ERogueSummonKind::Ghost;Request.SourceId=TEXT("ShadesOfStyx");G->Summons->SummonBurst(Request,12);
            G->Summons->SetComponentTickEnabled(true);
            for(int32 I=0;I<512;++I)
            {
                const float Angle=I*2*PI/512;G->Expedition->SpawnExperience(FVector(FMath::Cos(Angle)*(500+I%7*25),FMath::Sin(Angle)*(500+I%7*25),0),RogueExperience::GetTiers()[I%5].Amount);
            }
            G->Expedition->RefreshPresentation();G->AnnouncementRemaining=0;
            StressStartedWall=StressLastWall=FPlatformTime::Seconds();bActionReady=true;break;
        }
        {
            const double Now=FPlatformTime::Seconds();
            StressFrameMilliseconds.Add((Now-StressLastWall)*1000.);StressLastWall=Now;
            int32 Enemies=0,Projectiles=0;
            for(ARogueEnemy* E:G->Enemies) if(IsValid(E)&&!E->bDead) ++Enemies;
            for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) if(!It->IsActorBeingDestroyed()) ++Projectiles;
            for(int32 I=Projectiles;I<320;++I)
            {
                const float Angle=I*2*PI/320;const FVector P(FMath::Cos(Angle)*700,FMath::Sin(Angle)*700,0);
                auto* Projectile=ARogueProjectile::SpawnBounded(GetWorld(),P);if(!Projectile) break;
                Projectile->Initialize(FVector(-FMath::Sin(Angle),FMath::Cos(Angle),0),1,0,false,70);++Projectiles;
            }
            G->Expedition->Tick(Dt);
            StressMinEnemies=FMath::Min(StressMinEnemies,Enemies);StressMaxEnemies=FMath::Max(StressMaxEnemies,Enemies);
            StressMaxProjectiles=FMath::Max(StressMaxProjectiles,Projectiles);StressMaxAllies=FMath::Max(StressMaxAllies,G->Summons->GetSnapshot().ActiveCount);
            StressMaxXP=FMath::Max(StressMaxXP,G->Expedition->GetActiveShardCount());
            if(StressFrameMilliseconds.Num()<360&&Now-StressStartedWall<8.) break;
            Check(StressFrameMilliseconds.Num()>=60&&StressMinEnemies>=140,TEXT("Separate stress fixture measures sustained high enemy counts"));
            Check(StressMaxProjectiles>=300&&StressMaxProjectiles<=384&&StressMaxAllies==24&&StressMaxXP==G->MaximumExperiencePickups,
                TEXT("Stress reaches projectile, ally and XP loads while preserving pool ceilings"));
            TArray<double> Sorted=StressFrameMilliseconds;Sorted.Sort();double Sum=0;for(double V:Sorted) Sum+=V;
            const double Mean=Sum/FMath::Max(1,Sorted.Num()),P95=Sorted[FMath::Clamp(FMath::CeilToInt(Sorted.Num()*.95)-1,0,Sorted.Num()-1)];
            const FString Report=FString::Printf(TEXT("{\"method\":\"Explicit synthetic load fixture: 160 high-health enemies, high-health hero/allies, 320 projectiles maintained, 512 XP ledger records. Actual wall time between rendered engine ticks, not fixed simulation delta or a GPU-only measurement. Excludes setup and screenshot holding. No normal-balance or human-playtest claim.\",\"samples\":%d,\"wall_seconds\":%.3f,\"mean_frame_ms\":%.3f,\"p95_frame_ms\":%.3f,\"min_enemies\":%d,\"max_enemies\":%d,\"max_projectiles\":%d,\"max_allies\":%d,\"max_xp_actors\":%d,\"xp_records\":%d,\"projectile_ceiling\":384,\"ally_ceiling\":24,\"xp_actor_ceiling\":%d}"),
                Sorted.Num(),Now-StressStartedWall,Mean,P95,StressMinEnemies,StressMaxEnemies,StressMaxProjectiles,StressMaxAllies,StressMaxXP,G->Expedition->GetExperienceRecordCount(),G->MaximumExperiencePickups);
            Check(FFileHelper::SaveStringToFile(Report,*(OutputFolder/TEXT("Stress.json"))),TEXT("Actual stress timing and pool counts are saved separately"));
            Hero->SetActorTickEnabled(false);G->Summons->SetComponentTickEnabled(false);
            for(ARogueEnemy* E:G->Enemies) if(IsValid(E)) E->SetActorTickEnabled(false);
            for(ARogueSummon* A:G->Summons->GetPool()) if(IsValid(A)) A->SetActorTickEnabled(false);
            for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It) It->SetActorTickEnabled(false);
            RoguePursuitAudit::FreezeEffects(GetWorld());
            Advance();break;
        }
    case 9:
        if(!Shot(TEXT("08-Bounded-Synthetic-Stress.png"))) break;
        Advance();break;
    case 10:Finish();break;
    }
}
