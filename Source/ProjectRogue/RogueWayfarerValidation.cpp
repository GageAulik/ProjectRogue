#include "RogueChronicleValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePlayerController.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RogueExpedition.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueRunReport.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueVFX.h"
#include "RogueValidationHelpers.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"

namespace RogueWayfarerAudit
{
FVector ClearLane(UWorld* World)
{
    for(int32 Y=-8;Y<=8;++Y) for(int32 X=-8;X<=8;++X)
    {
        const FVector P(X*100.,Y*100.,0);
        if(ARogueArena::ResolveMovement(P,P,40,World).Equals(P,.2)&&
            ARogueHero::HasClearMeleePath(World,P,P+FVector(300,0,0),40)) return P;
    }
    return FVector::ZeroVector;
}
void FreezeEffects(UWorld* World)
{
    if(auto* Effects=ARogueVFXSystem::Get(World,false)) Effects->SetActorTickEnabled(false);
    for(TActorIterator<ARogueWarningSigil> It(World);It;++It) It->SetActorTickEnabled(false);
}
bool GrantActualChoice(ARogueGameMode* Game,int32 Power)
{
    if(!Game->Divinity||!Game->Divinity->IsEligible(Power)) return false;
    Game->Phase=ERoguePhase::ChoosingBoon;
    Game->BoonChoices={Power};Game->BoonChoiceRarities={ERogueRarity::Legendary};
    const int32 Before=Game->BoonRank(Power);
    Game->ChooseBoon(0);
    return Game->Phase==ERoguePhase::Playing&&Game->BoonRank(Power)>Before;
}
double DamageFor(ARogueGameMode* Game,FName Source)
{
    if(!Game->RunReport) return 0.;
    const auto* Row=Game->RunReport->GetSummary().Damage.FindByPredicate([Source](const FRogueDamageEntry& E){return E.SourceId==Source;});
    return Row?Row->Damage:0.;
}
void FreezePickups(UWorld* World)
{
    for(TActorIterator<ARoguePickup> It(World);It;++It) It->SetActorTickEnabled(false);
}
bool TapControllerKey(ARoguePlayerController* PC,FKey Key)
{
    if(!PC||!PC->PlayerInput) return false;
    // PlayerTick calls Super's real input-stack processing. Processing it here
    // first would consume the key edge before the game's polling controller.
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.f));
    PC->PlayerTick(1.f/60.f);
    const bool PressObserved=PC->WasInputKeyJustPressed(Key);
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));
    PC->PlayerTick(1.f/60.f);
    return PressObserved;
}
bool ReadCursorAim(ARoguePlayerController* PC,ARogueHero* Hero,FVector& Direction)
{
    FVector RayOrigin,RayDirection,WorldPoint;
    if(!PC||!Hero||!PC->DeprojectMousePositionToWorld(RayOrigin,RayDirection)
        ||!ARoguePlayerController::IntersectAimPlane(RayOrigin,RayDirection,Hero->GetActorLocation().Z,WorldPoint)) return false;
    Direction=(WorldPoint-Hero->GetActorLocation()).GetSafeNormal2D();
    return !Direction.IsNearlyZero();
}
}

// Opt-in, transient presentation fixtures. No combat statistic, enemy durability,
// drop probability, or actual game balance is changed by this driver.
void URogueChronicleValidationSubsystem::TickWayfarer(float Dt,ARogueGameMode* G,ARogueHUD* H)
{
    using namespace RogueWayfarerAudit;
    ARogueHero* Hero=G->Hero.Get();
    switch(Stage)
    {
    case 1:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("FallenHoplite"));ClearCombatants(G);
            Hero->SetActorLocation(FVector::ZeroVector);Hero->SetMoveInput(FVector2D::ZeroVector);
            // Explicit UI contents, not a claimed normal-rule playthrough.
            G->RunTime=632.f;G->Level=28;G->Experience=31;G->ExperienceForNext=62;
            Hero->ReceiveDamage(30.f,TEXT("Audit.HUDPresentation"));
            for(int32 I=0;I<30;++I) G->Expedition->SpawnExperience(FVector(180+I%6*18,110+I/6*18,0),I%5==0?8:1);
            G->SpawnEquipmentPickup(FVector(-210,100,0),Profile->GenerateItem(G->RunRandom,8,ERogueRarity::Rare));
            for(int32 I=0;I<3;++I)
            {
                auto* Drop=GetWorld()->SpawnActor<ARoguePickup>(FVector(-200+I*200,-180,0),FRotator::ZeroRotator);
                if(!Drop) continue;
                if(I==0) Drop->InitializeHeart();else if(I==1) Drop->InitializeMagnet();else Drop->InitializeOdynLightning();
            }
            G->Expedition->RefreshPresentation();FreezePickups(GetWorld());
            TArray<FRogueMinimapMarker> Markers;
            const auto Query=G->Expedition->QueryMinimap(Hero->GetActorLocation(),2400.f,Markers);
            for(auto Kind:{ERogueMinimapKind::Experience,ERogueMinimapKind::Gear,ERogueMinimapKind::Heart,ERogueMinimapKind::Magnet,ERogueMinimapKind::OdynLightning})
                Check(Markers.ContainsByPredicate([Kind](const auto& M){return M.Kind==Kind;}),FString::Printf(TEXT("Actual minimap query includes marker kind %d"),int32(Kind)));
            Check(Query.CellsVisited<=194&&Markers.Num()<=160,TEXT("Rendered minimap uses the bounded logical query"));
            Check(Hero->GetDodgeCharges()==2&&Hero->GetMaxDodgeCharges()==2,TEXT("Compact HUD reflects both actual dodge charges"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("01-Compact-HUD-Minimap.png"))) Advance();
        break;
    case 2:
        StartFixture(G,TEXT("Hecate"));ClearCombatants(G);G->Level=30;
        // Populate maximum-content overview pages through the real eligibility
        // and acquisition paths, with prerequisites preceding dependants.
        for(int32 Pass=0;Pass<4;++Pass)
            for(int32 I=0;I<URogueDivinity::GetDefinitions().Num();++I)
                if(G->BoonRank(I)==0&&G->Divinity->IsEligible(I)) GrantActualChoice(G,I);
        for(int32 I=0;I<URogueDivinity::GetDefinitions().Num();++I)
            Check(G->BoonRank(I)>0,TEXT("Real choice fixture acquires overview power: ")+URogueDivinity::GetDefinitions()[I].Id.ToString());
        G->AnnouncementRemaining=0;H->RunOverviewTab=0;G->ToggleRunOverview();
        Check(G->bRunOverviewOpen&&G->Phase==ERoguePhase::Paused,TEXT("Tab overview opens through the real pause-preserving action"));
        Check(URogueDivinity::GetSchoolNames().Num()==9,TEXT("All nine divine schools participate in the overview audit"));
        WayfarerSchool=WayfarerPage=0;Advance();break;
    case 3:
        if(!bActionReady)
        {
            Click(H,FName(*FString::Printf(TEXT("OverviewSchool%d"),WayfarerSchool)));
            int32 Count=0;const auto& Powers=URogueDivinity::GetDefinitions();
            for(int32 I=0;I<Powers.Num();++I) if(Powers[I].SchoolIndex==WayfarerSchool&&G->BoonRank(I)>0) ++Count;
            WayfarerPages=FMath::Max(1,FMath::DivideAndRoundUp(Count,H->ReadingScale>1.15f?1:2));
            Check(Count>0&&WayfarerPages<=16,FString::Printf(TEXT("School %d has bounded nonempty acquired-power pages"),WayfarerSchool));
            bActionReady=true;Settle();break;
        }
        Check(H->OverviewSchool==WayfarerSchool&&H->OverviewPowerPage==WayfarerPage,FString::Printf(TEXT("Actual overview navigation selects school %d page %d"),WayfarerSchool,WayfarerPage));
        if(!Shot(FString::Printf(TEXT("02-School-%d-Page-%02d.png"),WayfarerSchool,WayfarerPage+1))) break;
        if(++WayfarerPage<WayfarerPages)
        {Click(H,TEXT("OverviewNext"));Settle();break;}
        WayfarerPage=0;
        if(++WayfarerSchool<URogueDivinity::GetSchoolNames().Num()) {bActionReady=false;Settle();break;}
        Check(Click(H,TEXT("CloseOverview"))&&!G->bRunOverviewOpen&&G->Phase==ERoguePhase::Playing,TEXT("Overview returns to the same active run"));
        Advance();break;
    case 4:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("FallenHoplite"));G->EndRun(false);G->ReturnToPreparation();G->OpenSanctuaryMenu(4);
            WayfarerPage=0;bActionReady=true;Settle();break;
        }
        if(WayfarerPage==0)
        {
            Click(H,TEXT("Character_StyxWolf"));
            Check(Profile->GetActiveCharacterId()==TEXT("StyxWolf")&&Hero->GetActiveWeapon()==ERogueWeapon::Sword,
                TEXT("Rendered wolf selection equips the wolf's real sword family"));
            WayfarerPage=1;Settle();break;
        }
        if(Shot(TEXT("03-Exiled-Wolf-Character.png"))) Advance();
        break;
    case 5:
        if(!bActionReady)
        {
            G->OpenSanctuaryMenu(2);WayfarerPage=0;bActionReady=true;Settle();break;
        }
        if(WayfarerPage==0)
        {
            Click(H,TEXT("TreeFit"));const auto Indices=Profile->GetActiveTalentIndices();
            Check(Indices.Num()==60,TEXT("Wolf owns one complete sixty-node talent tree"));
            TSet<FString> Regions;bool ArtReady=true;
            for(int32 Index:Indices)
            {
                FName Key;FVector2D UV,Size;
                const bool Mapped=H->TalentIconRegion(Index,Key,UV,Size);
                const auto* Texture=H->UIArt.Find(Key);
                ArtReady&=Mapped&&Texture&&IsValid(Texture->Get())&&Size.X>0&&Size.Y>0&&UV.X>=0&&UV.Y>=0&&UV.X+Size.X<=1.001&&UV.Y+Size.Y<=1.001;
                Regions.Add(FString::Printf(TEXT("%s:%.6f:%.6f"),*Key.ToString(),UV.X,UV.Y));
            }
            Check(ArtReady&&Regions.Num()==60,TEXT("All sixty wolf nodes resolve distinct in-bounds imported icon regions"));
            WayfarerPage=1;Settle();break;
        }
        if(Shot(TEXT("04-Exiled-Wolf-Talent-Tree.png"))) Advance();
        break;
    case 6:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);
            const FVector P=ClearLane(GetWorld());Hero->SetActorLocation(P);Hero->SetMoveInput(FVector2D::ZeroVector);
            const FVector EnemyPosition=P+FVector(120,0,0);auto* Enemy=G->SpawnEnemy(4,&EnemyPosition);
            Check(IsValid(Enemy),TEXT("Real wolf swipe fixture has a living unmodified elite"));
            if(!Enemy) {Finish();break;}
            Enemy->SetActorTickEnabled(false);Hero->SetManualAim(true,EnemyPosition);const float Before=Enemy->Health;
            for(int32 Step=0;Step<180&&Hero->GetReleasedMeleeStrikeCount()==0;++Step)
            {
                Hero->Tick(1.f/60.f);Hero->Sprite->AdvanceAnimation(1.f/60.f);
                if(auto* Effects=ARogueVFXSystem::Get(GetWorld(),false)) Effects->Tick(1.f/60.f);
            }
            Check(Hero->IsMeleeWeapon()&&Hero->GetActiveWeapon()==ERogueWeapon::Sword&&Hero->GetReleasedMeleeStrikeCount()>0&&Enemy->Health<Before,
                TEXT("Wolf actually releases a close sword strike and removes enemy health"));
            Check(DamageFor(G,TEXT("Weapon.Sword"))>0,TEXT("Wolf's real strike reports sword damage"));
            auto* Effects=ARogueVFXSystem::Get(GetWorld(),false);
            Check(Effects&&Effects->GetSnapshot().ActiveCount>0,TEXT("A real sword release creates visible attack effects"));
            const auto* Motion=Hero->Sprite->GetAnimationProfile();
            Check(Motion&&Motion->IsValidProfile()&&Motion->Texture.ToSoftObjectPath().ToString()==TEXT("/Game/Art/Wayfarer/T_WolfMotion.T_WolfMotion"),
                TEXT("Real wolf combat uses its valid imported motion profile"));
            Hero->Sprite->SetComponentTickEnabled(false);
            FreezeEffects(GetWorld());G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("05-Exiled-Wolf-Sword-Swipe.png"))) Advance();
        break;
    case 7:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);Hero->SetActorLocation(FVector::ZeroVector);
            Check(GrantActualChoice(G,URogueDivinity::FindPower(TEXT("RimeWard"))),TEXT("Ward fixture learns Rime Ward through an actual offered gift"));
            G->Divinity->Tick(G->Divinity->GetRimeWardRechargeDuration()+.01f);
            G->Divinity->Tick(.02f); // Presentation observes the newly completed readiness timer.
            Check(G->Divinity->IsRimeWardReady()&&G->Divinity->GetRimeWardRechargeRemaining()==0,TEXT("Rime Ward readiness follows its actual out-of-danger timer"));
            FreezeEffects(GetWorld());G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("06-Rime-Ward-Ready.png"))) Advance();
        break;
    case 8:
        if(!bActionReady)
        {
            const float Before=Hero->Health;Hero->ReceiveDamage(10.f,TEXT("Audit.WardImpact"));
            Check(Hero->Health==Before&&!G->Divinity->IsRimeWardReady()&&G->Divinity->GetRimeWardRechargeRemaining()>0,
                TEXT("One real incoming strike consumes the ready ward and absorbs the entire hit"));
            FreezeEffects(GetWorld());bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("07-Rime-Ward-Recharging.png"))) Advance();
        break;
    case 9:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);ClearGallery();Hero->SetActorLocation(FVector::ZeroVector);
            WayfarerKillsBefore=G->Kills;WayfarerTargets=0;
            for(int32 I=0;I<6;++I)
            {
                const FVector P=I==5?FVector(6000,0,0):FVector(-340+I*170,180,0);
                auto* Enemy=G->SpawnEnemy(I==4?5:I==3?4:0,&P);
                if(!Enemy) continue;
                Enemy->SetActorTickEnabled(false);GalleryActors.Add(Enemy);++WayfarerTargets;
                if(Enemy->Kind==5) G->Boss=Enemy;
            }
            Check(WayfarerTargets==6&&IsValid(G->Boss),TEXT("Lightning fixture contains normal hostiles, an elite, a final boss and a distant hostile"));
            FRogueSummonRequest Request;Request.SourceId=TEXT("AsphodelLegion");
            Check(G->Summons->SummonBurst(Request,1)==1,TEXT("Lightning fixture includes an actual allied summon"));
            for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive()) Ally->SetActorTickEnabled(false);
            for(bool Hostile:{false,true})
            {
                auto* Projectile=GetWorld()->SpawnActor<ARogueProjectile>(FVector(Hostile?200:-200,-80,0),FRotator::ZeroRotator);
                if(!Projectile) continue;
                Projectile->Initialize(FVector::ForwardVector,10.f,0,Hostile);Projectile->SetActorTickEnabled(false);GalleryActors.Add(Projectile);
            }
            if(auto* Warning=ARogueWarningSigil::Spawn(GetWorld(),FVector(200,-160,0),80.f,10.f,FLinearColor(.65f,.2f,.05f,1)))
            {Warning->SetActorTickEnabled(false);GalleryActors.Add(Warning);}
            auto* Bolt=GetWorld()->SpawnActor<ARoguePickup>(FVector(80,-100,0),FRotator::ZeroRotator);
            WayfarerBolt=Bolt;if(Bolt) {Bolt->InitializeOdynLightning();Bolt->SetActorTickEnabled(false);}
            Check(IsValid(Bolt)&&Bolt->Kind==ERoguePickupKind::OdynLightning,TEXT("Lightning pickup uses the real collectible actor"));
            FVector2D UV,Size;
            Check(Bolt&&ARoguePickup::GetOdynIconUV(UV,Size)&&Bolt->CrystalArt->GetArtTexture()&&Size.X>0&&Size.Y>0,
                TEXT("Lightning pickup resolves imported art with a measured nonempty region"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("08-Odyn-Lightning-Before.png"))) Advance();
        break;
    case 10:
        if(!bActionReady)
        {
            const float Health=Hero->Health;
            Check(WayfarerBolt.IsValid()&&WayfarerBolt->TryCollect(),TEXT("Real lightning pickup collection activates its death batch"));
            Check(G->LastOdynDefeated==WayfarerTargets&&G->Kills==WayfarerKillsBefore+WayfarerTargets,
                TEXT("Lightning defeats all existing hostiles exactly once, including the offscreen target and Warden"));
            bool Cleared=true,FriendlyIntact=false;
            for(const auto& Actor:GalleryActors)
            {
                if(!Actor.IsValid()) continue;
                if(auto* Enemy=Cast<ARogueEnemy>(Actor.Get())) Cleared&=Enemy->bDead||Enemy->IsActorBeingDestroyed();
                if(auto* Projectile=Cast<ARogueProjectile>(Actor.Get()))
                {if(Projectile->IsHostileProjectile()) Cleared&=Projectile->IsActorBeingDestroyed();else FriendlyIntact=!Projectile->IsActorBeingDestroyed();}
                if(auto* Warning=Cast<ARogueWarningSigil>(Actor.Get())) Cleared&=Warning->IsActorBeingDestroyed();
            }
            bool AllyIntact=false;for(ARogueSummon* Ally:G->Summons->GetPool()) AllyIntact|=IsValid(Ally)&&Ally->IsActive();
            Check(Cleared&&FriendlyIntact&&AllyIntact&&Hero->Health==Health,TEXT("Lightning clears hostile hazards while preserving player shots, allies and player health"));
            Check(G->bVictoryPending&&G->RunLoot.Num()==1&&G->Expedition->GetExperienceRecordCount()==WayfarerTargets,
                TEXT("All normal death rewards exist before the safe boss victory collection window"));
            Check(DamageFor(G,TEXT("Pickup.OdynLightningBolt"))>0,TEXT("Lightning credits actual removed health in the run report"));
            Check(G->InvokeOdynLightning()==0&&G->Kills==WayfarerKillsBefore+WayfarerTargets,TEXT("Pending victory cannot activate or reward the same lightning twice"));
            FreezePickups(GetWorld());FreezeEffects(GetWorld());bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("09-Odyn-Lightning-After.png"))) Advance();
        break;
    case 11:
        if(!bActionReady)
        {
            Check(RogueValidation::DrainVictoryCollection(G),TEXT("Normal physical boss XP collection and actual gift choices complete victory"));
            Check(G->Level>1&&G->RunReport&&G->RunReport->IsFinished()&&!G->bVictoryPending,TEXT("Boss XP is acquired before the final report freezes"));
            CheckSummary(G,TEXT("Wayfarer lightning victory"));bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("10-Lightning-Boss-Victory.png"))) Advance();
        break;
    case 12:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));G->EndRun(false);G->ReturnToPreparation();
            // A real catalog legendary is supplied only to this transient UI fixture.
            FRandomStream ItemRandom(81011);
            const FRogueItem Weapon=Profile->GenerateNamedItem(ItemRandom,20,TEXT("OathOfTheLost"));
            Profile->Inventory.Add(Weapon);
            Check(Weapon.Id.IsValid()&&Profile->EquipItem(Profile->Inventory.Num()-1,0),TEXT("Tab fixture legally equips the wolf's catalog legendary"));
            G->StartRun();G->SetActorTickEnabled(false);Hero->SetActorTickEnabled(false);
            if(G->Summons) G->Summons->SetComponentTickEnabled(false);
            ClearCombatants(G);G->Level=30;H->RunOverviewTab=0;G->ToggleRunOverview();
            WayfarerPage=0;bActionReady=true;Settle();break;
        }
        if(WayfarerPage==0)
        {Click(H,TEXT("OverviewTab1"));WayfarerPage=1;Settle();break;}
        if(WayfarerPage==1)
        {Click(H,TEXT("GearSlot0"));WayfarerPage=2;Settle();break;}
        {
            const FRogueItem* Weapon=Profile->GetEquippedItem(ERogueSlot::Weapon);
            const FBox2D& Bounds=H->GearTooltipBounds;
            Check(H->RunOverviewTab==1&&H->bGearReadOnly&&Weapon&&H->TooltipItemId==Weapon->Id,
                TEXT("Actual Tab equipment hover inspects the legendary without changing the run's equipment"));
            Check(Bounds.bIsValid&&Bounds.Min.X>=18&&Bounds.Min.Y>=18&&Bounds.Max.X<=1422&&Bounds.Max.Y<=882,
                TEXT("In-run equipment tooltip and its scrolling body remain inside the padded viewport"));
        }
        if(Shot(TEXT("11-Tab-Equipment-Legendary-Tooltip.png"))) Advance();
        break;
    case 13:
        if(!bActionReady)
        {
            if(H->TooltipMaxScroll>0.f)
            {
                auto* PC=UGameplayStatics::GetPlayerController(this,0);
                const FVector2D Point=H->GearTooltipBounds.GetCenter(),Pixel=H->UIOrigin+Point*H->UIScale;
                if(PC) PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));H->Pointer=Point;
                Check(PC&&PC->PlayerInput,TEXT("Tooltip audit has native player input for scrolling"));
                const int32 BeforePage=H->ItemPage;
                for(int32 I=0;I<60&&PC&&PC->PlayerInput&&H->TooltipScroll<H->TooltipMaxScroll;++I)
                    for(EInputEvent Event:{IE_Pressed,IE_Released})
                    {
                        PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseScrollDown,Event,Event==IE_Released?0.f:1.f));
                        const TArray<UInputComponent*> Empty;PC->PlayerInput->ProcessInputStack(Empty,.016f,false);
                        H->HandleGearInput(.016f);
                    }
                Check(H->ItemPage==BeforePage&&FMath::IsNearlyEqual(H->TooltipScroll,H->TooltipMaxScroll),
                    TEXT("Actual wheel input exposes the entire in-run tooltip without changing collection pages"));
            }
            bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("12-Tab-Equipment-Tooltip-Bottom.png"))) Advance();
        break;
    case 14:
        if(!bActionReady)
        {
            // Dismiss the hovered overlay before clicking a header beneath it.
            const FVector2D Point(36,24),Pixel=H->UIOrigin+Point*H->UIScale;
            if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
            H->Pointer=Point;WayfarerPage=0;bActionReady=true;Settle();break;
        }
        if(WayfarerPage==0)
        {Click(H,TEXT("OverviewTab2"));WayfarerPage=1;Settle();break;}
        if(WayfarerPage==1)
        {Click(H,TEXT("TreeFit"));WayfarerPage=2;Settle();break;}
        if(WayfarerPage==2)
        {
            const auto& Talents=URogueProgression::GetTalents();WayfarerSchool=INDEX_NONE;
            for(int32 Index:Profile->GetActiveTalentIndices())
                if(Talents[Index].bKeystone&&(WayfarerSchool==INDEX_NONE||Talents[Index].Description.Len()>Talents[WayfarerSchool].Description.Len())) WayfarerSchool=Index;
            Check(WayfarerSchool!=INDEX_NONE,TEXT("Wolf has a catalog keystone for longest-description inspection"));
            if(WayfarerSchool!=INDEX_NONE) Click(H,FName(*FString::Printf(TEXT("Talent%d"),WayfarerSchool)));
            WayfarerPage=3;Settle();break;
        }
        Check(H->RunOverviewTab==2&&H->SelectedTalent==WayfarerSchool&&Profile->GetTalentAllocationCount()==0,
            TEXT("Actual Tab talent click inspects the wolf's longest keystone without purchasing it"));
        if(Shot(TEXT("13-Tab-Wolf-Longest-Keystone.png")))
        {
            Check(Click(H,TEXT("CloseOverview"))&&G->Phase==ERoguePhase::Playing,
                TEXT("All three Tab sections return to the original playing state"));Advance();
        }
        break;
    case 15:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);
            Hero->SetActorLocation(ClearLane(GetWorld()));Hero->SetMoveInput(FVector2D::ZeroVector);
            H->RunOverviewTab=0;G->AnnouncementRemaining=0;WayfarerPage=0;
            auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
            Check(PC&&PC->PlayerInput&&GetWorld()->GetGameViewport(),TEXT("Manual aiming audit has the actual local controller, input stack and rendered viewport"));
            if(!PC||!PC->PlayerInput||!GetWorld()->GetGameViewport()) {Finish();break;}
            PC->FlushPressedKeys();PC->PlayerTick(1.f/60.f);
            if(PC->IsManualAimEnabled()) Check(TapControllerKey(PC,EKeys::B),TEXT("Real B input restores a known automatic-aim starting state"));
            // Stage zero freezes the controller and forces its cursor visible
            // for direct UI fixtures. Those fixtures bypass its cached menu
            // transitions. Re-enter real control through a complete Tab cycle;
            // do not manually hide the cursor or relax the assertion below.
            Check(TapControllerKey(PC,EKeys::Tab)&&G->bRunOverviewOpen&&G->Phase==ERoguePhase::Paused,
                TEXT("Controller fixture observes a real menu opening after directly driven UI stages"));
            Check(TapControllerKey(PC,EKeys::Tab)&&!G->bRunOverviewOpen&&G->Phase==ERoguePhase::Playing,
                TEXT("Controller fixture observes the real menu-to-play transition before aim testing"));
            Check(!PC->IsManualAimEnabled()&&!Hero->IsManualAimEnabled()&&!PC->bShowMouseCursor,
                TEXT("Controller starts the input audit in automatic aim with the cursor hidden"));
            if(PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(1.f/60.f);
            bActionReady=true;Settle();break;
        }
        if(WayfarerPage==0)
        {
            auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
            if(!PC) {Check(false,TEXT("Controller remains available for manual-aim activation"));Finish();break;}
            Check(TapControllerKey(PC,EKeys::B),TEXT("Actual controller input observes the B key press"));
            FVector2D Pixel;
            const bool Projected=PC->ProjectWorldLocationToScreen(Hero->GetActorLocation()+FVector(190,110,0),Pixel);
            Check(Projected,TEXT("Manual-aim fixture projects a visible world-space cursor target"));
            if(Projected) PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
            PC->PlayerTick(1.f/60.f);
            FVector CursorDirection;
            const bool HasDirection=ReadCursorAim(PC,Hero,CursorDirection);
            Check(PC->IsManualAimEnabled()&&Hero->IsManualAimEnabled()&&PC->bShowMouseCursor,
                TEXT("B enables controller and Hero manual aim and shows the cursor"));
            Check(HasDirection&&FVector::DotProduct(Hero->GetAimDirection(),CursorDirection)>.999f,
                TEXT("Actual mouse deprojection drives the Hero's manual world aim"));
            Check(GetWorld()->GetGameViewport()->GetMouseCaptureMode()==EMouseCaptureMode::CaptureDuringMouseDown,
                TEXT("Manual aim releases permanent mouse capture through GameAndUI input"));
            // Keep ordinary keyboard movement independent from the cursor. The
            // hero's automatic tick is disabled by the existing transient driver.
            const FVector Before=Hero->GetActorLocation();
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D,IE_Pressed,1.f));PC->PlayerTick(1.f/60.f);
            Hero->Tick(.08f);
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D,IE_Released,0.f));PC->PlayerTick(1.f/60.f);
            Check(Hero->GetActorLocation().X>Before.X+1.f&&FMath::Abs(Hero->GetActorLocation().Y-Before.Y)<.1f,
                TEXT("Actual D-key movement remains independent of manual cursor direction"));
            const bool HasMovedDirection=ReadCursorAim(PC,Hero,CursorDirection);
            Check(HasMovedDirection&&FVector::DotProduct(Hero->GetAimDirection(),CursorDirection)>.999f,
                TEXT("Manual aim updates from the new Hero position after keyboard movement"));
            WayfarerPage=1;Settle();break;
        }
        if(Shot(TEXT("14-B-Key-Manual-Aim.png"))) Advance();
        break;
    case 16:
        if(!bActionReady)
        {
            auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
            Check(TapControllerKey(PC,EKeys::Tab),TEXT("Actual Tab key opens the overview from manual play"));
            Check(G->bRunOverviewOpen&&G->Phase==ERoguePhase::Paused&&PC&&PC->IsManualAimEnabled()&&PC->bShowMouseCursor,
                TEXT("Tab pauses the run while preserving manual aim and the visible menu cursor"));
            if(!PC) {Finish();break;}
            const FVector BeforeDirection=Hero->GetAimDirection(),BeforePosition=Hero->GetActorLocation();
            const FVector2D Pixel=H->UIOrigin+FVector2D(180,300)*H->UIScale;
            PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
            PC->PlayerTick(1.f/60.f);
            Check(TapControllerKey(PC,EKeys::B),TEXT("The controller receives B while the overview is open"));
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D,IE_Pressed,1.f));PC->PlayerTick(1.f/60.f);
            Hero->Tick(.08f);
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D,IE_Released,0.f));PC->PlayerTick(1.f/60.f);
            Check(G->bRunOverviewOpen&&PC->IsManualAimEnabled()&&Hero->IsManualAimEnabled()&&PC->bShowMouseCursor,
                TEXT("B inside the menu cannot toggle the stored manual-aim preference"));
            Check(Hero->GetAimDirection().Equals(BeforeDirection,.001f)&&Hero->GetActorLocation().Equals(BeforePosition,.001f),
                TEXT("Menu cursor movement and held movement keys leave paused Hero aim and position unchanged"));
            bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("15-B-Key-Manual-Aim-Tab-Open.png"))) Advance();
        break;
    case 17:
        if(!bActionReady)
        {
            auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
            Check(TapControllerKey(PC,EKeys::Tab),TEXT("Actual Tab key closes the overview"));
            FVector CursorDirection;
            const bool HasDirection=ReadCursorAim(PC,Hero,CursorDirection);
            Check(!G->bRunOverviewOpen&&G->Phase==ERoguePhase::Playing&&PC&&PC->IsManualAimEnabled()
                &&Hero->IsManualAimEnabled()&&PC->bShowMouseCursor,
                TEXT("Tab returns to playing with manual aim and cursor visibility retained"));
            Check(HasDirection&&FVector::DotProduct(Hero->GetAimDirection(),CursorDirection)>.999f,
                TEXT("Closing the menu resumes aiming at the current mouse world position"));
            Check(GetWorld()->GetGameViewport()->GetMouseCaptureMode()==EMouseCaptureMode::CaptureDuringMouseDown,
                TEXT("Manual play retains its nonpermanent capture policy after the menu closes"));
            bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("16-B-Key-Manual-Aim-Tab-Restored.png"))) Advance();
        break;
    case 18:
        if(!bActionReady)
        {
            auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
            Check(TapControllerKey(PC,EKeys::B),TEXT("Actual second B key returns to automatic aim"));
            Check(PC&&!PC->IsManualAimEnabled()&&!Hero->IsManualAimEnabled()&&!PC->bShowMouseCursor
                &&G->Phase==ERoguePhase::Playing&&!G->bRunOverviewOpen,
                TEXT("B disables both manual-aim states and hides the cursor without opening a menu"));
            Check(GetWorld()->GetGameViewport()->GetMouseCaptureMode()==EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown,
                TEXT("Automatic aim restores permanent mouse capture through GameOnly input"));
            if(PC) PC->FlushPressedKeys();
            bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("17-B-Key-Automatic-Aim-Restored.png"))) Advance();
        break;
    default:Finish();break;
    }
}
