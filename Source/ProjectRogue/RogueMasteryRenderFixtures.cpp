#include "RogueQuestMasteryAudit.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "RogueSettings.h"
#include "RogueValidationHelpers.h"

void URogueQuestMasteryAudit::PrepareBuildScene(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings,int32 Kind)
{
    auto* Profile=Game->Progression.Get();
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Build screenshot fixture uses an isolated profile"));
    if(!Profile||Profile->IsPersistentProfile())return;
    HUD->ClearKeywordInspection();Game->AnnouncementRemaining=0.f;
    Game->bRunOverviewOpen=false;Game->Phase=ERoguePhase::Preparation;Game->bInSanctuary=true;
    // The preceding build screenshot leaves the game paused. Select only after
    // returning to preparation, so the real loadout guard permits the change.
    Check(Profile->SelectCharacter(TEXT("Hecate")),TEXT("Build fixture selects Hecate through the preparation loadout rules"));
    Game->Hero->RefreshStats();
    Check(Game->Hero->GetActiveWeapon()==ERogueWeapon::Staff,TEXT("Build fixture has an equipped staff before acquiring its weapon upgrades"));
    if(Kind==3)
    {
        FRandomStream Loot(150915);TSet<FName> Bases;int32 Selected=INDEX_NONE;
        for(int32 Attempt=0;Attempt<1800&&Bases.Num()<4;++Attempt)
        {
            FRogueItem Item=Profile->GenerateItem(Loot,12,ERogueRarity::Rare);
            if(Item.Slot!=ERogueSlot::Head||Bases.Contains(Item.BaseId))continue;
            Bases.Add(Item.BaseId);const int32 Index=Profile->Inventory.Add(Item);
            if(Item.BaseId==TEXT("OracleHood"))Selected=Index;
        }
        Check(Bases.Num()==4&&Profile->Inventory.IsValidIndex(Selected),TEXT("All four real generated helm bases appear in collection"));
        if(Profile->Inventory.IsValidIndex(Selected))
        {
            Check(Profile->EquipItem(Selected,8),TEXT("Generated Oracle's Hood equips through ordinary transaction"));
            HUD->SelectedItem=Selected;HUD->SelectedItemId=Profile->Inventory[Selected].Id;
        }
        Game->OpenSanctuaryMenu(1);HUD->PreparationTab=1;HUD->InventoryFilter=8;HUD->InventoryRarity=0;HUD->ItemPage=0;HUD->bFavoritesOnly=false;
        HUD->InspectedCharacterId=Profile->GetActiveCharacterId();HUD->RefreshEquipmentView();
        Check(Profile->GetEquippedItemAtSlot(8)&&Profile->GetEquippedItemAtSlot(8)->Slot==ERogueSlot::Head,TEXT("Ninth displayed loadout position contains an actual helm"));
        return;
    }
    FRogueQuestRunSnapshot Mastery;Mastery.RunId=FGuid::NewGuid();Mastery.MapId=TEXT("ShoresOfStyx");Mastery.CharacterId=Profile->GetActiveCharacterId();Mastery.bHasMasteryTelemetry=true;Mastery.bFinished=true;
    Mastery.Set(ERogueQuestMetric::SurvivalSeconds,900);Mastery.Set(ERogueQuestMetric::DifficultyRanks,10);Mastery.Set(ERogueQuestMetric::WardenVictories,1);Mastery.Set(ERogueQuestMetric::Damage,500000);
    FRogueQuestSourceDamage WeaponDamage;WeaponDamage.SourceId=TEXT("Weapon.Staff");WeaponDamage.Damage=250000;Mastery.SourceDamage.Add(WeaponDamage);
    FRogueQuestSourceDamage EmberDamage;EmberDamage.SourceId=TEXT("Power.EmberFan");EmberDamage.Damage=250000;Mastery.SourceDamage.Add(EmberDamage);
    Check(Profile->RecordQuestProgress(Mastery,true),TEXT("Build fixture earns weapon and fire mastery through real quest evaluation"));
    Game->StartRun();Game->Level=18;Game->RunTime=480.f;Game->Kills=960;Game->RunObols=84;
    auto* Powers=Game->Divinity.Get();
    Check(Powers!=nullptr,TEXT("Build fixture owns the production power system"));if(!Powers)return;
    auto Acquire=[&](FName Id,int32 Ranks)
    {
        for(int32 Rank=0;Rank<Ranks;++Rank)
        {
            Check(RogueValidation::GrantDiagnosticPowerRank(Game,Id,ERogueRarity::Rare),TEXT("Rendered allocation uses actual acquisition rules: ")+Id.ToString());
        }
    };
    for(FName Id:{FName(TEXT("EmberFan")),FName(TEXT("CinderTrail")),FName(TEXT("FaultLine")),FName(TEXT("GraniteRing")),FName(TEXT("PestilentBloom")),FName(TEXT("FrozenSpikes"))})Acquire(Id,Id==TEXT("EmberFan")?3:2);
    for(FName Id:{FName(TEXT("Aegis")),FName(TEXT("Rend")),FName(TEXT("Winterbite")),FName(TEXT("FleetFoot")),FName(TEXT("QuickHands")),FName(TEXT("Bulwark")),FName(TEXT("RimeWard")),FName(TEXT("PredatorsFocus")),FName(TEXT("MessengerWings")),FName(TEXT("Farsight"))})Acquire(Id,2);
    for(FName Id:{FName(TEXT("Staff.RunicFocus")),FName(TEXT("Staff.SwiftIncantation")),FName(TEXT("Staff.ArcaneReach")),FName(TEXT("Staff.Resonance"))})Acquire(Id,1);
    Acquire(TEXT("PowerMight.EmberFan"),1);
    Game->Hero->RefreshStats();Game->Phase=ERoguePhase::Playing;Game->ToggleRunOverview();
    HUD->RunOverviewTab=0;HUD->OverviewSchool=FMath::Clamp(Kind,0,2);HUD->OverviewPowerPage=0;
    Check(Game->bRunOverviewOpen&&Game->Phase==ERoguePhase::Paused,TEXT("Build review uses the live paused overview"));
    Check(Powers->GetAcquiredPowerCount()==6,TEXT("Six powers coexist with ten passives and the free weapon track"));
    Check(!Powers->IsEligible(Powers->FindPower(TEXT("MoonScythe"))),TEXT("Displayed filled power strip cannot acquire a seventh power"));
}
