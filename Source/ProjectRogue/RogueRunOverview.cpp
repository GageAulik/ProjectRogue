#include "RogueHUD.h"
#include "RogueNumberFormatting.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCombatTypes.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RogueMaps.h"
#include "RogueSummonDirector.h"
#include "Engine/Canvas.h"
#include "RogueCanvasClip.h"

namespace RogueOverviewUI
{
    const FLinearColor Ivory(.93f,.86f,.69f,1),Gold(.83f,.58f,.25f,1),Muted(.58f,.59f,.53f,1),Teal(.22f,.72f,.60f,1);
}

void ARogueHUD::ClearRunOverviewFocus()
{
    ClearKeywordInspection();
    KeywordSources.Reset(); LastKeywordSources.Reset(); KeywordHitIds.Reset(); KeywordHitBounds.Reset();
    CancelGearDrag(); GearRegions.Reset(); TooltipItemId.Invalidate();
    BuildHoverRegions.Reset(); BuildHoverId=NAME_None; BuildTooltipText.Reset();
    BuildTooltipBounds=BuildHoverSource=FBox2D(ForceInit); BuildTooltipScroll=BuildTooltipMaxScroll=0.f;
    SelectedTalent=PendingTalentPurchase=INDEX_NONE;
    bTalentKeyboardFocus=bTalentDragging=bTalentPanPending=bConfirmRespec=false;
    bTalentViewInitialized=false;
}

void ARogueHUD::ResetRunOverview()
{
    bEvolutionSelectionOpen=false;SelectedEvolutionParent=NAME_None;EvolutionFocus=0;bEvolutionKeyboardFocus=false;
    ClearRunOverviewFocus();
    RunOverviewTab=OverviewParentTab=OverviewSchool=OverviewPowerPage=0;
}

void ARogueHUD::SetRunOverviewTab(int32 Tab)
{
    Tab=FMath::Clamp(Tab,0,2);
    if(Tab==2&&RunOverviewTab!=2) OverviewParentTab=RunOverviewTab;
    ClearRunOverviewFocus();
    RunOverviewTab=Tab;
}

bool ARogueHUD::NavigateRunOverviewBack()
{
    if(auto* Game=Mode();Game&&Game->Divinity&&Game->Divinity->IsEvolutionChoiceRequired())
    {SelectedEvolutionParent=NAME_None;bEvolutionSelectionOpen=true;return true;}
    if(bEvolutionSelectionOpen)
    {
        if(!SelectedEvolutionParent.IsNone())SelectedEvolutionParent=NAME_None;
        else bEvolutionSelectionOpen=false;
        return true;
    }
    // Keyword inspection normally consumes Escape in the controller first.
    // Keep the same modal-first behavior for other callers of this action.
    if(IsKeywordInspectionActive()) { ClearKeywordInspection(); return true; }
    if(bConfirmRespec) { bConfirmRespec=false; return true; }
    if(RunOverviewTab!=2) return false;
    SetRunOverviewTab(OverviewParentTab);
    return true;
}

void ARogueHUD::DrawRunOverview(ARogueGameMode* Game,URogueProgression* Progression)
{
    if(Game->Divinity&&Game->Divinity->IsEvolutionChoiceRequired())bEvolutionSelectionOpen=true;
    if(bEvolutionSelectionOpen){DrawEvolutionChoices(Game);return;}
    if (RunOverviewTab==2 && Progression) { DrawTalents(Progression); return; }
    using namespace RogueOverviewUI;
    DrawRect(FLinearColor(.003f,.006f,.009f,.91f),0,0,Canvas->SizeX,Canvas->SizeY);
    DrawMenuBackdrop(RunOverviewTab==1?1:2);
    Panel(72,38,1296,142,true);
    Ornament(0,650,23,140,58);
    Label(TEXT("THE CURRENT DESCENT"),98,63,28,Ivory,1050,false,43,true);
    const URogueCharacterDefinition* Character=Progression?Progression->GetCharacterDefinition():nullptr;
    Label(FString::Printf(TEXT("%s  /  Run level %d  /  %d slain  /  %d obols  /  %d gear"),Character?*Character->DisplayName.ToString():TEXT("The exile"),Game->Level,Game->Kills,Game->RunObols,Game->RunLoot.Num()),100,103,13,Muted,1120,false,25);
    const TCHAR* Tabs[]={TEXT("Powers"),TEXT("Equipment"),TEXT("Permanent talents")};
    for(int32 I=0;I<3;++I) Button(FName(*FString::Printf(TEXT("OverviewTab%d"),I)),Tabs[I],94+I*231,132,217,40,true,RunOverviewTab==I);
    Button(TEXT("CloseOverview"),TEXT("RETURN  [TAB / ESC]"),1076,132,264,40);
    if(RunOverviewTab==0) DrawRunPowers(Game);
    else if(RunOverviewTab==1) DrawRunEquipment(Game,Progression);
    else DrawTalents(Progression);
    Label(TEXT("Hold ALT to inspect underlined terms. Equipment and talents stay fixed during the descent."),720,849,13,Gold,1170,true,27);
    if(RunOverviewTab==0)DrawRunPowerTooltip(Game);
}

void ARogueHUD::DrawRunPowers(ARogueGameMode* Game)
{
    using namespace RogueOverviewUI;
    const auto& Catalog=URogueProgression::GetBoons();
    URogueDivinity* Powers=Game->Divinity;
    BuildHoverRegions.Reset();
    OverviewSchool=FMath::Clamp(OverviewSchool,0,2);
    Panel(72,190,234,627); Panel(322,190,716,627,true); Panel(1054,190,314,627);
    const ERogueWeapon Weapon=Game->Progression?Game->Progression->GetPrimaryWeapon():ERogueWeapon::Spear;
    const int32 WeaponArt=Weapon==ERogueWeapon::Bow?98:Weapon==ERogueWeapon::Spear?99:Weapon==ERogueWeapon::Staff?100:101;
    Label(TEXT("WEAPON POWER"),92,212,16,Gold,192,false,30,true);
    PixelIconFrame(92,253,64,true);PowerIcon(WeaponArt,97,258,54);
    Label(URogueDivinity::GetWeaponPowerName(Weapon),166,254,15,Ivory,124,false,46,true);
    Label(TEXT("Free / no slot"),166,302,11,Teal,125,false,26);
    BuildHoverRegions.Add(URogueDivinity::GetWeaponPowerId(Weapon),FBox2D(FVector2D(92,253),FVector2D(291,335)));
    const auto Active=Powers?Powers->GetAcquiredPowerIds():TArray<FName>();
    Button(TEXT("OverviewSchool0"),FString::Printf(TEXT("POWERS %d / 6"),Active.Num()),87,352,204,40,true,OverviewSchool==0);
    for(int32 Slot=0;Slot<6;++Slot)
    {
        const float X=92+(Slot%3)*66,Y=403+(Slot/3)*70;
        PixelIconFrame(X,Y,58,Active.IsValidIndex(Slot));
        if(Active.IsValidIndex(Slot))
        {
            const auto* Definition=Catalog.FindByPredicate([&](const auto& D){return D.Id==Active[Slot];});
            if(Definition)PowerIcon(Definition->IconIndex,X+5,Y+5,48);
            BuildHoverRegions.Add(Active[Slot],FBox2D(FVector2D(X,Y),FVector2D(X+58,Y+58)));
        }
        else Label(FString::FromInt(Slot+1),X+29,Y+16,16,Muted,40,true,26);
    }
    int32 PassiveCount=0;
    TArray<int32> OwnedPowers;
    for(int32 I=0;I<Catalog.Num();++I)
    {
        if(Game->BoonRank(I)<=0)continue;
        const auto Category=URogueDivinity::GetCategory(Catalog[I].Id);
        if(Category==ERoguePowerCategory::Passive)++PassiveCount;
        const FName Parent=URogueDivinity::GetPowerParent(Catalog[I].Id);
        const bool PassiveChild=!Parent.IsNone()&&URogueDivinity::GetCategory(Parent)==ERoguePowerCategory::Passive;
        const bool Match=OverviewSchool==0?(Category==ERoguePowerCategory::Power||(Category==ERoguePowerCategory::PowerUpgrade&&!PassiveChild)):
            OverviewSchool==1?(Category==ERoguePowerCategory::Passive||PassiveChild):Category==ERoguePowerCategory::WeaponUpgrade;
        if(Match)OwnedPowers.Add(I);
    }
    Button(TEXT("OverviewSchool1"),FString::Printf(TEXT("PASSIVES %d"),PassiveCount),87,567,204,40,true,OverviewSchool==1);
    BuildHoverRegions.Add(TEXT("Overview.Passives"),FBox2D(FVector2D(87,567),FVector2D(291,607)));
    Label(TEXT("No passive slot limit"),189,614,12,Muted,192,true,29);
    Button(TEXT("OverviewSchool2"),TEXT("WEAPON UPGRADES"),87,671,204,40,true,OverviewSchool==2);
    BuildHoverRegions.Add(TEXT("Overview.WeaponUpgrades"),FBox2D(FVector2D(87,671),FVector2D(291,711)));
    if(Powers&&RogueMaps::EvolutionOpportunities(Game->GetActiveMapId())>0)
    {
        Button(TEXT("OpenEvolution"),TEXT("EVOLVE A POWER"),87,729,204,38,
            Powers->GetDivineSparkCount()>0&&!Powers->GetEligibleEvolutionPowers().IsEmpty());
        Label(FString::Printf(TEXT("Divine Sparks: %d"),Powers->GetDivineSparkCount()),189,771,11,Gold,192,true,20);
        Label(FString::Printf(TEXT("Eligible powers: %d"),Powers->GetEligibleEvolutionPowers().Num()),189,794,11,Muted,192,true,20);
    }
    // At 720p the minimum readable raster size needs the same full-page space
    // as enlarged reading. Keep every live effect rather than clipping a card.
    const int32 CardsPerPage=ReadingScale>1.15f||UIScale<1.f?1:2;
    const int32 PageCount=FMath::Max(1,FMath::DivideAndRoundUp(OwnedPowers.Num(),CardsPerPage));
    OverviewPowerPage=FMath::Clamp(OverviewPowerPage,0,PageCount-1);
    Label(OverviewSchool==0?TEXT("POWERS"):OverviewSchool==1?TEXT("PASSIVES"):TEXT("WEAPON UPGRADES"),350,216,24,Ivory,653,false,42,true);
    Label(TEXT("Rank, rarity and current effect"),350,257,13,Muted,646,false,27);
    if(OwnedPowers.IsEmpty())
    {
        PixelIconFrame(598,364,164,true);
        PowerIcon(OverviewSchool==2?WeaponArt:52,604,370,152,FLinearColor(.62f,.62f,.62f,1));
        Label(OverviewSchool==2?URogueDivinity::GetWeaponPowerName(Weapon):TEXT("No choices learned yet"),680,548,24,Ivory,626,true,80);
        Label(OverviewSchool==2&&Powers?Powers->DescribeWeaponPower():TEXT("The next level may offer a new path."),680,644,15,Muted,600,true,100);
    }
    for(int32 Row=0;Row<CardsPerPage;++Row)
    {
        const int32 Position=OverviewPowerPage*CardsPerPage+Row; if(!OwnedPowers.IsValidIndex(Position)) break;
        const int32 Index=OwnedPowers[Position]; const auto& Power=Catalog[Index];
        const float Y=302+Row*224.f,Height=CardsPerPage==1?438.f:214.f;
        constexpr float X=340.f,Width=680.f,Padding=24.f;
        BeginKeywordSource(FName(*FString::Printf(TEXT("OverviewPower%d"),Index)),Power.Name,FBox2D(FVector2D(X,Y),FVector2D(X+Width,Y+Height)));
        ArtFrame(TEXT("StonePanel"),96,11,X,Y,Width,Height);
        FRogueCanvasClip Clip(Canvas,UIOrigin,UIScale,FBox2D(FVector2D(X+Padding,Y+18),FVector2D(X+Width-Padding,Y+Height-18)));
        DiamondPowerIcon(Power.IconIndex,X+Padding,Y+30,64);
        // Each displayed passive, specialization or weapon upgrade has its own
        // immediate details; the six-slot strip remains an independent source.
        BuildHoverRegions.Add(FName(*(TEXT("Card:")+Power.Id.ToString())),FBox2D(FVector2D(X+Padding,Y+22),FVector2D(X+98,Y+104)));
        const float TextX=X+108.f,TextWidth=Width-108.f-Padding;
        float TextY=Y+22.f;
        TextY+=Label(Power.Name,TextX,TextY,20,Ivory,TextWidth,false,52,true)+8.f;
        const ERogueRarity Rarity=Game->BoonRarities.IsValidIndex(Index)?Game->BoonRarities[Index]:ERogueRarity::Common;
        const FString RankText=Power.bRepeatable?FString::Printf(TEXT("Rank %d"),Game->BoonRank(Index)):
            FString::Printf(TEXT("Rank %d of %d"),Game->BoonRank(Index),Power.MaxRank);
        TextY+=Label(FString::Printf(TEXT("%s / %s / %s"),*URogueDivinity::GetCategoryName(Power.Id),*URogueProgression::RarityName(Rarity),*RankText),TextX,TextY,12,URogueProgression::RarityColor(Rarity),TextWidth,false,30)+8.f;
        if(Powers)
        {
            const FString Progress=Powers->GetEvolutionProgressText(Power.Id);
            if(!Progress.IsEmpty())TextY+=Label(Progress,TextX,TextY,12,Gold,TextWidth,false,32)+6.f;
        }
        Label(Game->Divinity?Game->Divinity->DescribePower(Index):Power.Description,TextX,TextY,16,Ivory,TextWidth,false,Y+Height-24.f-TextY);
        EndKeywordSource();
    }
    Button(TEXT("OverviewPrev"),TEXT("PREVIOUS"),350,762,175,40,OverviewPowerPage>0);
    Label(FString::Printf(TEXT("%d / %d"),OverviewPowerPage+1,PageCount),680,770,13,Muted,160,true,29);
    Button(TEXT("OverviewNext"),TEXT("NEXT"),823,762,175,40,OverviewPowerPage+1<PageCount);
    BeginKeywordSource(TEXT("BuildStats"),TEXT("Current build stats"),FBox2D(FVector2D(1054,190),FVector2D(1368,817)));
    Label(TEXT("COMBAT"),1076,214,17,Gold,268,false,32,true);
    const ARogueHero* Hero=IsValid(Game->Hero)?Game->Hero.Get():nullptr;
    const FRogueStats Common=Hero?Hero->Stats:FRogueStats();
    const FRogueStats Attack=Hero?Hero->GetCombatStats():FRogueStats();
    const FRogueSummonSnapshot Summons=Game->Summons?Game->Summons->GetSnapshot():FRogueSummonSnapshot();
    auto Stat=[&](const FString& Name,const FString& Value,float Y)
    { Label(Name,1076,Y,14,Muted,185,false,29); Label(Value,1313,Y,15,Ivory,70,true,29); };
    FRogueProjectileOptions PrimaryOptions;
    if(Game->Divinity) Game->Divinity->ConfigurePrimaryProjectile(PrimaryOptions);
    Stat(TEXT("Basic attack damage"),RogueNumberFormatting::Whole(Attack.Damage*PrimaryOptions.DamageMultiplier),258);
    Stat(TEXT("Time between attacks"),FString::Printf(TEXT("%.2fs"),Attack.AttackInterval),288);
    Stat(TEXT("Critical hit chance"),FString::Printf(TEXT("%.0f%%"),Attack.CritChance*100),318);
    const bool bMelee=Hero&&Hero->IsMeleeWeapon();
    const FRogueMeleeProfile Melee=Hero?Hero->GetCurrentMeleeProfile():FRogueMeleeProfile();
    const FString BasicEcho=Attack.bBasicAttackEcho?FString::Printf(TEXT("%.0f%%"),Attack.GetEchoDamageMultiplier()*100.f):TEXT("OFF");
    const FString PowerEcho=Common.bPowerEcho?FString::Printf(TEXT("%.0f%%"),Common.GetEchoDamageMultiplier()*100.f):TEXT("OFF");
    if(bMelee)Stat(TEXT("Basic / Power Echo"),BasicEcho+TEXT(" / ")+PowerEcho,348);
    else Stat(TEXT("Echo B/P / pierce"),FString::Printf(TEXT("%s/%s/%d"),*BasicEcho,*PowerEcho,Attack.Pierce),348);
    Meander(1076,385,267,Gold);
    Ornament(13,1073,408,29,29); Label(bMelee?TEXT("MELEE ATTACKS"):TEXT("PROJECTILE REACH"),1114,410,15,Gold,225,false,28,true);
    if(bMelee)Label(TEXT("Hit all enemies within reach."),1076,452,13,Muted,268,false,27);
    else Stat(TEXT("Chain jumps"),FString::FromInt(Common.ChainCount),452);
    Stat(TEXT("Basic attack range"),FString::Printf(TEXT("%.0f"),bMelee?Melee.Reach:ARogueHero::GetPrimaryProjectileRange(Attack)),482);
    if(bMelee)Label(TEXT("Terrain blocks attacks."),1076,512,13,Muted,268,false,27);
    else Stat(TEXT("Chain jump distance"),FString::Printf(TEXT("%.0f"),Common.ChainRange),512);
    Meander(1076,551,267,Gold);
    Ornament(14,1073,574,29,29); Label(FString::Printf(TEXT("SUMMONS  %d"),Summons.ActiveCount),1114,576,15,Gold,224,false,29,true);
    Label(FString::Printf(TEXT("%d warriors  /  %d archers\n%d ghosts  /  %d captains\n%d wolves  /  %d alpha"),Summons.Warriors,Summons.Archers,Summons.Ghosts,Summons.Captains,Summons.Wolves,Summons.AlphaLeaders),1076,617,13,Ivory,268,false,82);
    Label(FString::Printf(TEXT("Damage %+.0f%%  /  Speed %+.0f%%\nHealth %+.0f%%  /  Lifetime %+.0f%%"),100*(Common.SummonDamageMultiplier-1),100*(Common.SummonAttackSpeedMultiplier-1),100*(Common.SummonHealthMultiplier-1),100*(Common.SummonDurationMultiplier-1)),1076,710,13,Muted,268,false,73);
    if(Common.WolfLimitOverride>=0)
        Label(FString::Printf(TEXT("2 bonded Alpha / damage %+.0f%% / health %+.0f%%"),100*(Common.WolfDamageMultiplier-1),100*(Common.WolfHealthMultiplier-1)),1076,778,10,Gold,268,false,28);
    EndKeywordSource();
}

void ARogueHUD::DrawRunEquipment(ARogueGameMode* Game,URogueProgression* Progression)
{
    DrawInventory(Progression);
}
