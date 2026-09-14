#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCombatTypes.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "Engine/Canvas.h"
#include "RogueCanvasClip.h"

namespace RogueOverviewUI
{
    const FLinearColor Ivory(.93f,.86f,.69f,1),Gold(.83f,.58f,.25f,1),Muted(.58f,.59f,.53f,1),Teal(.22f,.72f,.60f,1);
}

void ARogueHUD::DrawRunOverview(ARogueGameMode* Game,URogueProgression* Progression)
{
    if (RunOverviewTab==2 && Progression) { DrawTalents(Progression); return; }
    using namespace RogueOverviewUI;
    DrawRect(FLinearColor(.003f,.006f,.009f,.91f),0,0,Canvas->SizeX,Canvas->SizeY);
    DrawMenuBackdrop(RunOverviewTab==1?1:2);
    Panel(72,38,1296,142,true);
    Ornament(0,650,23,140,58);
    Label(TEXT("THE CURRENT DESCENT"),98,63,28,Ivory,1050,false,43,true);
    const URogueCharacterDefinition* Character=Progression?Progression->GetCharacterDefinition():nullptr;
    Label(FString::Printf(TEXT("%s  /  Run level %d  /  %d slain  /  %d obols  /  %d gear"),Character?*Character->DisplayName.ToString():TEXT("The exile"),Game->Level,Game->Kills,Game->RunObols,Game->RunLoot.Num()),100,103,13,Muted,1120,false,25);
    const TCHAR* Tabs[]={TEXT("Divine powers"),TEXT("Equipment"),TEXT("Permanent talents")};
    for(int32 I=0;I<3;++I) Button(FName(*FString::Printf(TEXT("OverviewTab%d"),I)),Tabs[I],94+I*231,132,217,34,true,RunOverviewTab==I);
    Button(TEXT("CloseOverview"),TEXT("RETURN  [TAB / ESC]"),1076,132,264,34);
    if(RunOverviewTab==0) DrawRunPowers(Game);
    else if(RunOverviewTab==1) DrawRunEquipment(Game,Progression);
    else DrawTalents(Progression);
    Label(TEXT("Hold ALT to inspect underlined terms. Equipment and talents stay fixed during the descent."),720,849,13,Gold,1170,true,27);
}

void ARogueHUD::DrawRunPowers(ARogueGameMode* Game)
{
    using namespace RogueOverviewUI;
    const auto& Catalog=URogueProgression::GetBoons();
    const auto& Schools=URogueDivinity::GetSchoolNames();
    if(Schools.IsEmpty()) return;
    OverviewSchool=FMath::Clamp(OverviewSchool,0,Schools.Num()-1);
    Panel(72,190,234,627); Panel(322,190,716,627,true); Panel(1054,190,314,627);
    Label(TEXT("DIVINE SCHOOLS"),92,215,15,Gold,192,false,33,true);
    for(int32 I=0;I<Schools.Num();++I)
    {
        int32 Owned=0; for(int32 J=0;J<Catalog.Num();++J) if(Catalog[J].SchoolIndex==I&&Game->BoonRank(J)>0) ++Owned;
        const float Step=FMath::Min(60.f,540.f/Schools.Num()),Y=258+I*Step;
        Button(FName(*FString::Printf(TEXT("OverviewSchool%d"),I)),TEXT(""),87,Y,204,Step-4,true,OverviewSchool==I);
        PixelIconFrame(93,Y+4,43,OverviewSchool==I);
        PowerIcon(I==8?88:52+I,96,Y+7,37,Owned?FLinearColor::White:FLinearColor(.55f,.55f,.55f,1));
        Label(Schools[I],144,Y+3,16,OverviewSchool==I?Ivory:Muted,137,false,24,true);
        Label(FString::Printf(TEXT("%d learned"),Owned),145,Y+29,10,Gold,130,false,20);
    }
    TArray<int32> OwnedPowers;
    for(int32 I=0;I<Catalog.Num();++I) if(Catalog[I].SchoolIndex==OverviewSchool&&Game->BoonRank(I)>0) OwnedPowers.Add(I);
    // Expanded reading keeps the chosen font size by giving a power a full page.
    const int32 CardsPerPage=ReadingScale>1.15f?1:2;
    const int32 PageCount=FMath::Max(1,FMath::DivideAndRoundUp(OwnedPowers.Num(),CardsPerPage));
    OverviewPowerPage=FMath::Clamp(OverviewPowerPage,0,PageCount-1);
    Label(Schools[OverviewSchool].ToUpper(),350,216,24,Ivory,653,false,42,true);
    Label(TEXT("Rank, rarity and current effect"),350,257,13,Muted,646,false,27);
    if(OwnedPowers.IsEmpty())
    {
        PixelIconFrame(598,364,164,true);
        PowerIcon(OverviewSchool==8?88:52+OverviewSchool,604,370,152,FLinearColor(.62f,.62f,.62f,1));
        Label(TEXT("No gifts from this school yet"),680,548,24,Ivory,626,true,80);
        Label(TEXT("The next level may offer a new path."),680,650,17,Muted,600,true,65);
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
        const float TextX=X+108.f,TextWidth=Width-108.f-Padding;
        float TextY=Y+22.f;
        TextY+=Label(Power.Name,TextX,TextY,20,Ivory,TextWidth,false,52,true)+8.f;
        const ERogueRarity Rarity=Game->BoonRarities.IsValidIndex(Index)?Game->BoonRarities[Index]:ERogueRarity::Common;
        TextY+=Label(FString::Printf(TEXT("%s  /  Rank %d of %d"),*URogueProgression::RarityName(Rarity),Game->BoonRank(Index),Power.MaxRank),TextX,TextY,12,URogueProgression::RarityColor(Rarity),TextWidth,false,30)+12.f;
        Label(Game->Divinity?Game->Divinity->DescribePower(Index):Power.Description,TextX,TextY,16,Ivory,TextWidth,false,Y+Height-24.f-TextY);
        EndKeywordSource();
    }
    Button(TEXT("OverviewPrev"),TEXT("PREVIOUS"),350,762,175,33,OverviewPowerPage>0);
    Label(FString::Printf(TEXT("%d / %d"),OverviewPowerPage+1,PageCount),680,770,13,Muted,160,true,24);
    Button(TEXT("OverviewNext"),TEXT("NEXT"),823,762,175,33,OverviewPowerPage+1<PageCount);
    BeginKeywordSource(TEXT("BuildStats"),TEXT("Current build stats"),FBox2D(FVector2D(1054,190),FVector2D(1368,817)));
    Label(TEXT("COMBAT"),1076,214,17,Gold,268,false,32,true);
    const ARogueHero* Hero=IsValid(Game->Hero)?Game->Hero.Get():nullptr;
    const FRogueStats Common=Hero?Hero->Stats:FRogueStats();
    const FRogueStats Attack=Hero?Hero->GetCombatStats():FRogueStats();
    const FRogueSummonSnapshot Summons=Game->Summons?Game->Summons->GetSnapshot():FRogueSummonSnapshot();
    auto Stat=[&](const FString& Name,const FString& Value,float Y)
    { Label(Name,1076,Y,14,Muted,185,false,25); Label(Value,1313,Y,15,Ivory,70,true,25); };
    FRogueProjectileOptions PrimaryOptions;
    if(Game->Divinity) Game->Divinity->ConfigurePrimaryProjectile(PrimaryOptions);
    Stat(TEXT("Basic attack damage"),FString::Printf(TEXT("%.0f"),Attack.Damage*PrimaryOptions.DamageMultiplier),258);
    Stat(TEXT("Time between attacks"),FString::Printf(TEXT("%.2fs"),Attack.AttackInterval),288);
    Stat(TEXT("Critical hit chance"),FString::Printf(TEXT("%.0f%%"),Attack.CritChance*100),318);
    const bool bMelee=Hero&&Hero->IsMeleeWeapon();
    const FRogueMeleeProfile Melee=Hero?Hero->GetCurrentMeleeProfile():FRogueMeleeProfile();
    if(bMelee)Stat(TEXT("Attacks per cycle"),FString::FromInt(Attack.ProjectileCount),348);
    else Stat(TEXT("Projectiles / pierce"),FString::Printf(TEXT("%d / %d"),Attack.ProjectileCount,Attack.Pierce),348);
    Meander(1076,385,267,Gold);
    Ornament(13,1073,408,29,29); Label(bMelee?TEXT("MELEE ATTACKS"):TEXT("PROJECTILE REACH"),1114,410,15,Gold,225,false,28,true);
    if(bMelee)Label(TEXT("Hit all enemies within reach."),1076,452,13,Muted,268,false,27);
    else Stat(TEXT("Chain jumps"),FString::FromInt(Common.ChainCount),452);
    Stat(TEXT("Basic attack range"),FString::Printf(TEXT("%.0f"),bMelee?Melee.Reach:ARogueHero::GetPrimaryProjectileRange(Attack)),482);
    if(bMelee)Label(TEXT("Terrain blocks attacks."),1076,512,13,Muted,268,false,27);
    else Stat(TEXT("Chain jump distance"),FString::Printf(TEXT("%.0f"),Common.ChainRange),512);
    Meander(1076,551,267,Gold);
    Ornament(14,1073,574,29,29); Label(FString::Printf(TEXT("SUMMONS  %d / %d"),Summons.ActiveCount,Summons.Capacity),1114,576,15,Gold,224,false,29,true);
    Label(FString::Printf(TEXT("%d warriors  /  %d archers\n%d ghosts  /  %d captains\n%d wolves  /  %d alpha"),Summons.Warriors,Summons.Archers,Summons.Ghosts,Summons.Captains,Summons.Wolves,Summons.AlphaLeaders),1076,617,13,Ivory,268,false,82);
    Label(FString::Printf(TEXT("Damage x%.2f  /  Speed x%.2f\nHealth x%.2f  /  Lifetime x%.2f"),Common.SummonDamageMultiplier,Common.SummonAttackSpeedMultiplier,Common.SummonHealthMultiplier,Common.SummonDurationMultiplier),1076,710,13,Muted,268,false,73);
    if(Common.WolfLimitOverride>=0)
        Label(FString::Printf(TEXT("Wolf limit %d / damage x%.1f / health x%.1f"),Common.WolfLimitOverride,Common.WolfDamageMultiplier,Common.WolfHealthMultiplier),1076,778,10,Gold,268,false,28);
    EndKeywordSource();
}

void ARogueHUD::DrawRunEquipment(ARogueGameMode* Game,URogueProgression* Progression)
{
    DrawInventory(Progression);
}
