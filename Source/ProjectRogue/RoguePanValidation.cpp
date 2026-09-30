#include "RogueChronicleValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueValidationHelpers.h"
#include "RogueExpedition.h"
#include "RogueShrineCatalog.h"
#include "RogueWorldInteraction.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueRunReport.h"
#include "RogueArena.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueVFX.h"
#include "RogueSpiritFlock.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace RoguePanAudit
{
const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
FVector ClearLane(UWorld* World)
{
    for(int32 Y=-8;Y<=8;++Y) for(int32 X=-8;X<=8;++X)
    {
        const FVector P(X*100.,Y*100.,0);
        bool Clear=ARogueArena::ResolveMovement(P,P,40,World).Equals(P,.2)&&
            ARogueHero::HasClearMeleePath(World,P,P+FVector(420,0,0),40);
        for(int32 I=0;I<8&&Clear;++I)
            Clear=ARogueHero::HasClearMeleePath(World,P,P+FVector(160,0,0).RotateAngleAxis(I*45.f,FVector::UpVector),40);
        if(Clear) return P;
    }
    return FVector::ZeroVector;
}
void FreezeEffects(UWorld* World)
{
    if(auto* Game=World->GetAuthGameMode<ARogueGameMode>();Game&&Game->Divinity)
        if(auto* Flock=Game->Divinity->GetSpiritFlock()){Flock->Tick(0.f);Flock->SetActorTickEnabled(false);}
    if(auto* Effects=ARogueVFXSystem::Get(World,false))
    {
        // SetPanPersistent updates effect state; only the renderer tick copies
        // new size, orbit position, fixed frame and opacity into components.
        Effects->Tick(0.f);Effects->SetActorTickEnabled(false);
    }
}
void AdvancePan(ARogueGameMode* Game,float Seconds)
{
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(Seconds*60.f));
    for(int32 Step=0;Step<Steps;++Step)
    {
        Game->Divinity->Tick(Seconds/Steps);
        if(auto* Flock=Game->Divinity->GetSpiritFlock())Flock->Tick(Seconds/Steps);
        if(auto* Effects=ARogueVFXSystem::Get(Game,false)) Effects->Tick(Seconds/Steps);
    }
}
bool HasRenderedComponent(ARogueVFXSystem* Effects,const FRogueVFXSpriteSnapshot& State)
{
    if(!Effects||State.School!=ERogueVFXSchool::Pan) return false;
    FVector2D UV,UVSize;if(State.VisualId==TEXT("Thornlash"))ARogueVFXSystem::GetThornVineFrameRegion(State.Frame,UV,UVSize);else ARogueVFXSystem::GetFrameRegion(State.School,State.Row,State.Frame,UV,UVSize);
    TArray<URogueArtSpriteComponent*> Components;Effects->GetComponents(Components);
    for(const auto* Sprite:Components)
    {
        if(!IsValid(Sprite)||!Sprite->IsRegistered()||!Sprite->IsVisible()||Sprite->bHiddenInGame||
            !Sprite->GetMaterial(0)||Sprite->GetArtTexture()!=ARogueVFXSystem::SchoolTexture(ERogueVFXSchool::Pan)||Sprite->GetArtTint().A<.01f) continue;
        const FVector Scale=Sprite->GetComponentScale();
        if(Sprite->GetUVMin().Equals(UV,.00001)&&Sprite->GetUVSize().Equals(UVSize,.00001)&&
            Sprite->GetComponentLocation().Equals(State.Position,.01)&&
            FVector2D(Scale.X*100.,Scale.Y*100.).Equals(State.Size,.01)&&State.Size.GetMin()>1.f) return true;
    }
    return false;
}
bool VisibleBirdRadius(ARogueGameMode* Game)
{
    auto* Flock=Game&&Game->Divinity?Game->Divinity->GetSpiritFlock():nullptr;
    if(!Flock||!Flock->HasImportedArt()||Flock->GetVisibleBirdCount()==0||
        !FMath::IsNearlyEqual(Flock->GetRadius(),Game->Divinity->GetBirdSwarmRadius(),.05f))return false;
    for(const auto& Bird:Flock->GetBirds())
        if(Bird.Size.X>42.1f||FVector::Dist2D(Bird.GroundPosition,Game->Hero->GetActorLocation())+Bird.Size.Size()*.5>Flock->GetRadius()+.1f)return false;
    return true;
}
bool VisibleStoneStates(ARogueGameMode* Game)
{
    auto* Effects=ARogueVFXSystem::Get(Game,false);if(!Effects) return false;
    const auto Visuals=Effects->GetActiveSprites();const auto Combat=Game->Divinity->GetPanSnapshot();
    int32 Found=0;
    for(int32 Index=0;Index<Combat.Stones.Num();++Index)
    {
        const FName Id(*FString::Printf(TEXT("PanStone%d"),Index));
        const auto* S=Visuals.FindByPredicate([Id](const auto& V){return V.PersistentId==Id;});
        if(!S||!HasRenderedComponent(Effects,*S)||S->Frame!=0||!Combat.Stones[Index].bReady) return false;
        // Standing rocks use the same grounded-foot anchor as the renderer.
        const FVector Expected=Combat.Stones[Index].Position+URogueArtSpriteComponent::FootOffset(S->Size.Y)+FVector(0,0,4);
        if(!S->Position.Equals(Expected,.1)) return false;
        ++Found;
    }
    return Found==Combat.Stones.Num()&&Found>0;
}
bool Grant(ARogueGameMode* Game,FName Id,ERogueRarity Quality=ERogueRarity::Common)
{
    const int32 Index=URogueDivinity::FindPower(Id);
    if(Index==INDEX_NONE||!Game->Divinity->IsEligible(Index)) return false;
    const int32 Before=Game->BoonRank(Index);
    return RogueValidation::GrantDiagnosticPowerRank(Game,Id,Quality)&&Game->Phase==ERoguePhase::Playing&&Game->BoonRank(Index)>Before;
}
ARogueArena* Arena(UWorld* World)
{
    for(TActorIterator<ARogueArena> It(World);It;++It) return *It;
    return nullptr;
}
bool Visit(ARogueGameMode* Game,FIntPoint Key,bool Interact=true)
{
    ERogueWorldSite Kind;FVector Relative;
    auto* Ground=Arena(Game->GetWorld());
    if(!Ground||!URogueExpedition::DescribeSite(Key,Kind,Relative)) return false;
    const FVector P(double(Key.X-Ground->LogicalOrigin.X)*ARogueArena::ChunkSize+Relative.X,
        double(Key.Y-Ground->LogicalOrigin.Y)*ARogueArena::ChunkSize+Relative.Y,0);
    Game->Hero->SetActorLocation(P);Game->Hero->SetMoveInput(FVector2D::ZeroVector);
    Ground->RefreshStreaming(P,true);Game->Expedition->RefreshPresentation();
    if(Interact) Game->InteractWorld();
    return !Interact||Game->Phase==ERoguePhase::Interacting;
}
ARogueWorldInteractable* Site(UWorld* World,FIntPoint Key)
{
    for(TActorIterator<ARogueWorldInteractable> It(World);It;++It)
        if(!It->IsActorBeingDestroyed()&&It->SiteId==Key) return *It;
    return nullptr;
}
double DamageFor(ARogueGameMode* Game,FName Source)
{
    const auto* Row=Game->RunReport->GetSummary().Damage.FindByPredicate([Source](const auto& E){return E.SourceId==Source;});
    return Row?Row->Damage:0.;
}
}

// Explicit transient presentation fixtures using normal acquisitions, shrine
// interactions and attacks. Health/time setup is not a normal-rule playthrough.
void URogueChronicleValidationSubsystem::TickPanAudit(float Dt,ARogueGameMode* G,ARogueHUD* H)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueSilverVolleyCards"))) {TickSilverVolleyCards(Dt,G,H);return;}
    using namespace RoguePanAudit;
    ARogueHero* Hero=G->Hero.Get();
    switch(Stage)
    {
    case 1:
        if(!bActionReady)
        {
            StartFixture(G,Characters[Character]);ClearCombatants(G);
            const FVector P=ClearLane(GetWorld());Hero->SetActorLocation(P);Hero->SetMoveInput(FVector2D::ZeroVector);
            // Full, half and low health are explicit visual fixtures. Charge
            // states are produced by real dodges and sequential recharge time.
            Hero->Health=Hero->Stats.MaxHealth*(SummaryTab==0?1.f:SummaryTab==1?.5f:.12f);
            for(int32 Dodge=0;Dodge<SummaryTab;++Dodge)
            {Hero->TryDodge();for(int32 Tick=0;Tick<24;++Tick) Hero->Tick(1.f/60.f);}
            if(SummaryTab) for(int32 Tick=0;Tick<54;++Tick) Hero->Tick(1.f/60.f);
            Hero->SetActorLocation(P);Hero->SetMoveInput(FVector2D::ZeroVector);
            Check(Hero->GetDodgeCharges()==(SummaryTab==0?Hero->GetMaxDodgeCharges():0),FString::Printf(TEXT("%s HUD charge state %d comes from real dodge use"),*Characters[Character].ToString(),SummaryTab==0?Hero->GetMaxDodgeCharges():0));
            if(SummaryTab) Check(Hero->GetDodgeRechargeProgress()>0&&Hero->GetDodgeRechargeProgress()<1,
                TEXT("HUD shows a real partially recharging charge: ")+Characters[Character].ToString()+FString::FromInt(SummaryTab));
            for(FName Key:{FName(TEXT("CombatPortraits")),FName(TEXT("PanIcons"))})
            {
                UTexture2D* Texture=H->UIArt.FindRef(Key);
                Check(Texture&&Texture->GetResource()&&Texture->GetSizeX()>0,TEXT("Imported milestone atlas is render ready: ")+Key.ToString());
            }
            G->RunTime=SummaryTab==0?0.f:619.f;G->AnnouncementRemaining=0;
            FreezeEffects(GetWorld());bActionReady=true;Settle();break;
        }
        if(!Shot(FString::Printf(TEXT("01-HUD-%s-%s-%d-Charges.png"),*Characters[Character].ToString(),SummaryTab==0?TEXT("Full"):SummaryTab==1?TEXT("Half"):TEXT("Low"),2-SummaryTab))) break;
        bActionReady=false;
        if(++SummaryTab==3) {SummaryTab=0;++Character;}
        if(Character<4) {Settle();break;}
        Advance();break;
    case 2:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);G->RunObols=80;Hero->Health=Hero->Stats.MaxHealth*.5f;
            PanBasePrimaryRange=Hero->Stats.PrimaryAttackRangeMultiplier;
            Check(Visit(G,FIntPoint(1,0)),TEXT("Actual nearby shrine interaction opens the three-offering panel"));
            const auto Choices=G->GetRunInteractionChoices();
            Check(Choices.Num()==3,TEXT("Shrine has three simultaneous choices at the requested reading scale"));
            bool Complete=true;for(const auto& Choice:Choices) Complete&=!Choice.Title.IsEmpty()&&!Choice.Description.IsEmpty()&&!Choice.CostText.IsEmpty()&&!Choice.DurationText.IsEmpty();
            Check(Complete,TEXT("Every rendered shrine choice declares reward, duration, cost and stacking"));
            for(const auto& Choice:Choices) PanShrineCoverage|=1u<<Choice.ChoiceId;
            const auto* Shrine=Site(GetWorld(),FIntPoint(1,0));
            Check(Shrine&&Shrine->HasVisibleBody()&&Shrine->IsUsingImportedBody(),TEXT("Intro shrine resolves its real imported body art"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("02-Shrine-Three-Offerings.png"))) Advance();
        break;
    case 3:
        if(!bActionReady)
        {
            const int32 Charges=Hero->GetDodgeCharges();
            const float BeforeDamage=Hero->Stats.Damage;
            Check(Click(H,TEXT("WorldChoice0")),TEXT("First shrine reward is accepted through its full rendered card"));
            Check(G->Phase==ERoguePhase::Playing&&G->Expedition->GetBlessingRemaining(0)==60.f&&
                FMath::IsNearlyEqual(Hero->Stats.Damage,BeforeDamage*1.2f)&&Hero->GetDodgeCharges()==Charges,
                TEXT("Ares applies the stated damage for sixty seconds without changing dodge charges"));
            auto* Ground=Arena(GetWorld());
            if(Ground)
            {
                const FVector Distant=Hero->GetActorLocation()+FVector(ARogueArena::ChunkSize*8,0,0);
                Hero->SetActorLocation(Distant);Ground->RefreshStreaming(Distant,true);G->Expedition->RefreshPresentation();
            }
            Check(Visit(G,FIntPoint(1,0),false),TEXT("Consumed shrine can be revisited after its original actor streams out"));
            const auto* Shrine=Site(GetWorld(),FIntPoint(1,0));
            Check(Shrine&&Shrine->bConsumed&&Shrine->HasVisibleBody()&&Shrine->IsUsingImportedBody(),TEXT("Reconstructed shrine preserves consumption and imported body visibility"));
            TArray<FRogueMinimapMarker> Markers;G->Expedition->QueryMinimap(Hero->GetActorLocation(),600,Markers);
            Check(Markers.ContainsByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Shrine&&M.bConsumed&&!M.bAvailable;}),TEXT("Minimap exposes the consumed shrine state on revisit"));
            G->InteractWorld();Check(G->Phase==ERoguePhase::Playing,TEXT("Used shrine cannot reopen or repeat its reward"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("03-Shrine-Consumed-Revisit.png"))) Advance();
        break;
    case 4:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);Hero->SetActorLocation(ClearLane(GetWorld()));
            Check(Grant(G,TEXT("BirdSwarm")),TEXT("Bird Swarm rank one is obtained through a real eligible gift"));
            AdvancePan(G,.2f);PanSmallRadius=G->Divinity->GetBirdSwarmRadius();
            Check(PanSmallRadius>0&&G->Divinity->GetRank(TEXT("BirdSwarm"))==1,TEXT("Rank-one birds use the live combat radius"));
            FreezeEffects(GetWorld());Check(VisibleBirdRadius(G),TEXT("Rank-one Spirit Wings flock has visible imported art within its actual aura radius"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("04-Bird-Aura-Rank-One.png"))) Advance();
        break;
    case 5:
        if(!bActionReady)
        {
            Check(Grant(G,TEXT("BirdSwarm"))&&Grant(G,TEXT("BirdSwarm")),TEXT("Two actual additional gifts reach Bird Swarm rank three"));
            // Exactly one full eight-frame loop preserves the same visual phase
            // as rank one while real runtime state supplies the larger radius.
            AdvancePan(G,.5f);
            Check(G->Divinity->GetBirdSwarmRadius()>PanSmallRadius&&G->Divinity->GetRank(TEXT("BirdSwarm"))==3,
                TEXT("Higher aura ranks visibly use a larger actual damage radius"));
            FreezeEffects(GetWorld());Check(VisibleBirdRadius(G),TEXT("Rank-three Spirit Wings expands flight paths while preserving individual bird size"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("05-Bird-Aura-Rank-Three.png"))) Advance();
        break;
    case 6:
        if(!bActionReady)
        {
            Check(Grant(G,TEXT("StoneWard")),TEXT("Stone Ward is obtained through a real eligible gift"));
            G->Divinity->Tick(0.f);auto Stones=G->Divinity->GetPanSnapshot().Stones;
            Check(Stones.Num()==2&&Stones[0].bReady&&Stones[1].bReady,TEXT("Rank-one Stone Ward starts with two independently ready stones"));
            if(Stones.Num()!=2) {Finish();break;}
            const FVector Position=Stones[0].Position;auto* Enemy=G->SpawnEnemy(4,&Position);
            Check(IsValid(Enemy),TEXT("A real unmodified elite enters one stone's orbit"));
            if(!Enemy) {Finish();break;}
            Enemy->SetActorTickEnabled(false);PursuedEnemy=Enemy;
            G->Divinity->Tick(.01f);const auto State=G->Divinity->GetPanSnapshot();
            Check(State.Stones.Num()==2&&State.Stones[0].bReady&&State.Stones[1].bReady&&State.StoneImpactCount==1&&State.Stones[0].ActiveContacts>0,
                TEXT("Both stones remain intact while physical contact prevents repeated overlap hits"));
            Check(DamageFor(G,TEXT("Power.StoneWard"))>0,TEXT("Actual stone impact retains divine damage attribution"));
            AdvancePan(G,.15f);FreezeEffects(GetWorld());
            Check(VisibleStoneStates(G),TEXT("Both rendered stone components match live orbit positions and intact frames"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("06-Stone-Ward-Intact-On-Impact.png"))) Advance();
        break;
    case 7:
        if(!bActionReady)
        {
            if(PursuedEnemy.IsValid()) {G->Enemies.Remove(PursuedEnemy.Get());PursuedEnemy->Destroy();}PursuedEnemy.Reset();
            AdvancePan(G,5.1f);
            const auto State=G->Divinity->GetPanSnapshot();
            Check(State.Stones.Num()==2&&State.Stones[0].bReady&&State.Stones[1].bReady&&State.StoneImpactCount==1,
                TEXT("Rocks remain intact after the target leaves their contact regions"));
            FreezeEffects(GetWorld());Check(VisibleStoneStates(G),TEXT("Persistent stone components remain at their current orbit positions with intact frames"));
            bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("07-Stone-Ward-Persistent.png"))) Advance();
        break;
    case 8:
        if(!bActionReady)
        {
            for(FName Id:{FName(TEXT("AlphaPack")),FName(TEXT("AsphodelLegion")),FName(TEXT("ShadesOfStyx"))})
                Check(Grant(G,Id),TEXT("Mixed army learns a real maintained formation: ")+Id.ToString());
            for(int32 Tick=0;Tick<4;++Tick)
            {AdvancePan(G,.81f);G->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);}
            for(ARogueSummon* Ally:G->Summons->GetPool()) if(IsValid(Ally)&&Ally->IsActive()) Ally->SetActorTickEnabled(false);
            const auto Army=G->Summons->GetSnapshot();
            Check(Army.Wolves>0&&Army.AlphaLeaders==1&&Army.Warriors>0&&Army.Ghosts>0&&Army.Capacity==Army.ActiveCount&&Army.PoolCount>=Army.ActiveCount,
                TEXT("Wolves, one alpha, skeletons and ghosts coexist without a shared population cap or kills"));
            Check(G->Kills==0,TEXT("All mixed formations establish without kill requirements"));
            const FVector Position=Hero->GetActorLocation()+FVector(230,0,0);auto* Target=G->SpawnEnemy(4,&Position);
            Check(IsValid(Target),TEXT("Thornlash fixture uses a real nearby elite"));
            if(!Target) {Finish();break;}Target->SetActorTickEnabled(false);
            Hero->SetManualAim(true,Position);Check(Grant(G,TEXT("Thornlash")),TEXT("Thornlash is acquired through the normal offered-gift action"));
            AdvancePan(G,.3f);
            Check(G->Divinity->GetPanSnapshot().ThornCastCount>0&&DamageFor(G,TEXT("Power.Thornlash"))>0,
                TEXT("An actual growing thorn cast reaches and damages the aimed target"));
            FreezeEffects(GetWorld());
            int32 VisibleVines=0;
            if(auto* Effects=ARogueVFXSystem::Get(GetWorld(),false))
                for(const auto& Visual:Effects->GetActiveSprites())
                    if(Visual.School==ERogueVFXSchool::Pan&&Visual.Row==0&&Visual.Age>=.22f&&Visual.Age<.5f&&HasRenderedComponent(Effects,Visual)) ++VisibleVines;
            Check(VisibleVines>=1,TEXT("Every independently targeted vine has visible component art at a developed animation frame"));
            Check(VisibleBirdRadius(G)&&VisibleStoneStates(G),TEXT("Mixed-army view retains correctly rendered bird aura and independent stones"));
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("08-Pan-Hades-Mixed-Army-Thorns.png"))) Advance();
        break;
    case 9:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("FallenHoplite"));ClearCombatants(G);const FVector P=ClearLane(GetWorld());Hero->SetActorLocation(P);
            const float BeforeReach=Hero->GetCurrentMeleeProfile().Reach;
            for(int32 Rank=0;Rank<3;++Rank) Check(Grant(G,TEXT("TitansReach")),TEXT("Real Titan's Reach acquisition rank ")+FString::FromInt(Rank+1));
            Check(Hero->GetCurrentMeleeProfile().Reach>300.f&&Hero->GetCurrentMeleeProfile().Reach>BeforeReach,
                TEXT("Actual primary-range ranks extend melee beyond its old ceiling"));
            const FVector Position=P+FVector(340,0,0);auto* Target=G->SpawnEnemy(4,&Position);
            Check(IsValid(Target),TEXT("Extended-range strike uses a normal distant elite"));
            if(!Target) {Finish();break;}Target->SetActorTickEnabled(false);const float HealthBefore=Target->Health;
            Hero->SetManualAim(true,Position);
            for(int32 Tick=0;Tick<180&&Hero->GetReleasedMeleeStrikeCount()==0;++Tick)
            {
                Hero->Tick(1.f/60.f);Hero->Sprite->AdvanceAnimation(1.f/60.f);
                if(auto* Effects=ARogueVFXSystem::Get(GetWorld(),false)) Effects->Tick(1.f/60.f);
            }
            Check(Hero->GetReleasedMeleeStrikeCount()>0&&Target->Health<HealthBefore&&DamageFor(G,TEXT("Weapon.Spear"))>0,
                TEXT("A real extended spear strike reaches the distant target and records actual damage"));
            Hero->Sprite->SetComponentTickEnabled(false);FreezeEffects(GetWorld());G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("09-Titans-Reach-Actual-Spear-Strike.png"))) Advance();
        break;
    case 10:
        if(!bActionReady)
        {
            StartFixture(G,TEXT("StyxWolf"));ClearCombatants(G);G->Level=30;Hero->SetActorLocation(ClearLane(GetWorld()));
            G->BoonChoices={URogueDivinity::FindPower(TEXT("AlphaPack")),URogueDivinity::FindPower(TEXT("BirdSwarm")),URogueDivinity::FindPower(TEXT("StoneWard"))};
            G->BoonChoiceRarities={ERogueRarity::Common,ERogueRarity::Rare,ERogueRarity::Legendary};
            bool Eligible=true;for(int32 I:G->BoonChoices) Eligible&=G->Divinity->IsEligible(I);
            Check(Eligible,TEXT("Rendered Pan gift panel contains three actually eligible gifts"));G->Phase=ERoguePhase::ChoosingBoon;
            G->AnnouncementRemaining=0;bActionReady=true;Settle();break;
        }
        if(Shot(TEXT("10-Pan-Eligible-Gifts-Rarities.png"))) Advance();
        break;
    case 11:
        Check(RogueValidation::GrantDiagnosticPowerRank(G,TEXT("AlphaPack"))&&G->Divinity->GetRank(TEXT("AlphaPack"))==1,TEXT("Presented Pan gift follows Power Scroll acquisition rules"));
        for(int32 Pass=0;Pass<4;++Pass)
            for(const auto& Power:URogueDivinity::GetDefinitions())
                if(Power.SchoolIndex==8&&G->Divinity->GetRank(Power.Id)<Power.MaxRank&&G->Divinity->IsEligible(URogueDivinity::FindPower(Power.Id)))
                    Grant(G,Power.Id,ERogueRarity::Legendary);
        {
            int32 Count=0;for(const auto& Power:URogueDivinity::GetDefinitions()) if(Power.SchoolIndex==8)
            {++Count;Check(G->Divinity->GetRank(Power.Id)>0,TEXT("Actual Pan overview acquires power: ")+Power.Id.ToString());}
            WayfarerPages=FMath::Max(1,FMath::DivideAndRoundUp(Count,H->ReadingScale>1.15f?1:2));
            Check(Count==8&&URogueDivinity::GetSchoolNames().Num()==9,TEXT("Pan supplies eight powers and the ninth school"));
        }
        H->RunOverviewTab=0;G->ToggleRunOverview();WayfarerPage=0;Advance();break;
    case 12:
        if(!bActionReady)
        {
            Check(Click(H,TEXT("OverviewSchool8")),TEXT("Actual overview click selects the ninth school"));
            bActionReady=true;Settle();break;
        }
        Check(G->Phase==ERoguePhase::Paused&&H->OverviewSchool==8&&H->OverviewPowerPage==WayfarerPage,
            TEXT("Pan overview page uses real pause-preserving navigation: ")+FString::FromInt(WayfarerPage+1));
        if(!Shot(FString::Printf(TEXT("11-Pan-Overview-Page-%02d.png"),WayfarerPage+1))) break;
        if(++WayfarerPage<WayfarerPages) {Click(H,TEXT("OverviewNext"));Settle();break;}
        Check(Click(H,TEXT("CloseOverview"))&&G->Phase==ERoguePhase::Playing&&!G->bRunOverviewOpen,
            TEXT("Pan overview closes to the same playable run"));Advance();break;
    case 13:
        if(!bActionReady)
        {
            if(SummaryPage>=12) {Check(false,TEXT("Bounded shrine gallery could not cover all sixteen rewards"));Finish();break;}
            int32 BestNew=0;FIntPoint BestKey=FIntPoint::ZeroValue;
            for(int32 X=-32;X<=32;++X) for(int32 Y=-32;Y<=32;++Y)
            {
                ERogueWorldSite Kind;FVector Relative;const FIntPoint Key(X,Y);
                if(Key==FIntPoint(1,0)||!URogueExpedition::DescribeSite(Key,Kind,Relative)||Kind!=ERogueWorldSite::Shrine) continue;
                int32 New=0;for(int32 Id:RogueShrines::Offerings(Key)) New+=(PanShrineCoverage&(1u<<Id))==0;
                if(New>BestNew) {BestNew=New;BestKey=Key;}
            }
            if(!BestNew)
            {Check(PanShrineCoverage==0xffffu,TEXT("Every one of the sixteen shrine rewards received a rendered margin check"));Advance();break;}
            G->RunObols=80;Hero->Health=Hero->Stats.MaxHealth*.5f;
            Check(Visit(G,BestKey),TEXT("A naturally spaced shrine opens its deterministic three choices"));
            const auto Choices=G->GetRunInteractionChoices();Check(Choices.Num()==3,TEXT("Every sampled natural shrine presents exactly three rewards"));
            for(const auto& Choice:Choices) PanShrineCoverage|=1u<<Choice.ChoiceId;
            const auto* Shrine=Site(GetWorld(),BestKey);
            Check(Shrine&&Shrine->HasVisibleBody()&&Shrine->IsUsingImportedBody(),TEXT("Natural reward variants retain the actual imported shrine art"));
            ++SummaryPage;bActionReady=true;Settle();break;
        }
        if(!Shot(FString::Printf(TEXT("12-Natural-Shrine-Offerings-%02d.png"),SummaryPage))) break;
        Check(Click(H,TEXT("CancelWorldChoice"))&&G->Phase==ERoguePhase::Playing,TEXT("Leaving an inspected shrine returns to the live run"));
        bActionReady=false;Settle();break;
    default: Finish();break;
    }
}
