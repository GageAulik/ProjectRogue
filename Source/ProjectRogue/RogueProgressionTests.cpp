#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueTalentTestHelpers.h"
#include "RogueSaveGame.h"
#include "RogueCharacterDefinition.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueStatsTest, "ProjectRogue.Progression.PermanentStatAggregation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePrimaryRangeTest, "ProjectRogue.Progression.PrimaryRangeAndWolfBuildChoices", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLootTest, "ProjectRogue.Progression.LootDistributionAndCompatibility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSaveTest, "ProjectRogue.Progression.PersistenceAndDuplicateRewards", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLoadoutTest, "ProjectRogue.Progression.AllocationBudgetAndRespec", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTalentGraphTest, "ProjectRogue.Progression.UnifiedRankedTreeReachability", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWolfFoundationTest, "ProjectRogue.Progression.WolfExtendsVersionSixWithoutReset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCharacterFoundationTest, "ProjectRogue.Progression.CharacterFamiliesAndIsolation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCraftingTest, "ProjectRogue.Progression.ForgeTransactionsAndProtection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueNamedGearTest, "ProjectRogue.Progression.NamedWeaponFamilies", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCurrentProfileTest, "ProjectRogue.Progression.VersionSixValidationAndDurability", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace RogueProgressionTests
{
    FRogueItem Item(FName Base, ERogueSlot Slot, ERogueWeapon Weapon, ERogueAffix A, float X, ERogueAffix B, float Y)
    {
        FRogueItem I; I.Id = FGuid::NewGuid(); I.Name = TEXT("Automation equipment"); I.BaseId = Base;
        I.Slot = Slot; I.WeaponType = Weapon; I.ItemLevel = 10; I.Rarity = ERogueRarity::Rare;
        FRogueAffixRoll R; R.Type = A; R.Value = X; I.Affixes.Add(R); R.Type = B; R.Value = Y; I.Affixes.Add(R);
        return I;
    }
    void MaximumLevel(URogueProgression* P)
    { P->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(50)); }

    bool PrepareTalent(URogueProgression* P,int32 Index)
    { return RogueTalentFixtures::PrepareNextRank(P,Index); }
    bool BuyPath(URogueProgression* P,int32 Index)
    { MaximumLevel(P); return RogueTalentFixtures::BuyThroughRank(P,Index); }

    int32 LevelOneRoot(URogueProgression* P)
    {
        for(int32 Index:P->GetActiveTalentIndices()) if(P->GetTalents()[Index].Tier==0) return Index;
        return INDEX_NONE;
    }

    // Freeze the pre-fix v5 prerequisite graph so compatibility tests cannot
    // accidentally manufacture historical saves using today's branching rules.
    TArray<int32> LegacyParents(int32 Index)
    {
        static const int32 Parents[20][2]={
            {-1,-1},{0,-1},{0,-1},{1,-1},{2,-1},{3,4},{3,-1},{4,-1},{6,-1},{7,-1},
            {6,7},{10,-1},{10,-1},{11,-1},{12,-1},{11,12},{13,-1},{14,-1},{16,-1},{17,-1}
        };
        const int32 CharacterStart=(Index/60)*60, Route=(Index%60)/20, Local=Index%20;
        const int32 RouteStart=CharacterStart+Route*20;
        TArray<int32> Result;
        for(int32 Parent:Parents[Local]) { if(Parent>=0) { Result.Add(RouteStart+Parent); } }
        if(Local==0&&Route>0) { Result.Add(CharacterStart); }
        if(Local==15&&Route>0) { Result.Add(CharacterStart+(Route-1)*20+5); }
        return Result;
    }
    void AddLegacyPath(int32 Index,TSet<int32>& Owned)
    {
        if(Owned.Contains(Index)) { return; }
        Owned.Add(Index);
        for(int32 Parent:LegacyParents(Index)) { AddLegacyPath(Parent,Owned); }
    }

    // Read the public result of aggregation, rather than reproducing its formulas.
    // Attack rate/recovery are normalized so a positive modifier increases this value.
    bool ReadModifiedStat(const FRogueStats& S, const FRogueTalentModifier& M, float& Value)
    {
        switch (M.Effect)
        {
        case ERogueTalentEffect::ExecuteDamage: Value=S.ExecuteDamageMultiplier; return true;
        case ERogueTalentEffect::KillHeal: Value=S.KillHeal; return true;
        case ERogueTalentEffect::DodgeHeal: Value=S.DodgeHeal; return true;
        case ERogueTalentEffect::DodgeCost: Value=S.DodgeCostMultiplier; return true;
        case ERogueTalentEffect::Experience: Value=S.ExperienceMultiplier; return true;
        case ERogueTalentEffect::PickupRadius: Value=S.PickupRadiusMultiplier; return true;
        case ERogueTalentEffect::HealthPickup: Value=S.HealthPickupMultiplier; return true;
        case ERogueTalentEffect::MagnetDrop: Value=S.MagnetDropMultiplier; return true;
        case ERogueTalentEffect::WeaponBleed: Value=S.WeaponBleedFraction; return true;
        case ERogueTalentEffect::WeaponVsBleeding: Value=S.WeaponVsBleedingBonus; return true;
        case ERogueTalentEffect::WeaponVsControlled: Value=S.WeaponVsControlledBonus; return true;
        case ERogueTalentEffect::DodgeAttackDamage: Value=S.DodgeAttackDamageBonus; return true;
        case ERogueTalentEffect::FinisherDamage: Value=S.FinisherDamageBonus; return true;
        case ERogueTalentEffect::IndependentPowerDamage: Value=S.IndependentPowerDamageBonus; return true;
        case ERogueTalentEffect::MeleeEcho: Value=S.MeleeEchoCount; return true;
        case ERogueTalentEffect::PowerEcho: Value=S.bPowerEcho ? 1.f : 0.f; return true;
        case ERogueTalentEffect::WeaponSlow: Value=S.WeaponSlowFraction; return true;
        case ERogueTalentEffect::Stat: break;
        default: return false;
        }
        switch (M.Stat)
        {
        case ERogueAffix::Strength: Value=S.Damage*S.BasicAttackDamageMultiplier; return true;
        case ERogueAffix::Stamina: Value=S.MaxStamina; return true;
        case ERogueAffix::MaxHealth: Value=S.MaxHealth; return true;
        case ERogueAffix::AttackSpeed: Value=1.f/S.AttackInterval; return true;
        case ERogueAffix::MoveSpeed: Value=S.MoveSpeed; return true;
        case ERogueAffix::CritChance: Value=S.CritChance; return true;
        case ERogueAffix::CritDamage: Value=S.CritMultiplier; return true;
        case ERogueAffix::ExtraProjectiles: Value=S.ProjectileCount; return true;
        case ERogueAffix::Pierce: Value=S.Pierce; return true;
        case ERogueAffix::Area: Value=S.AreaMultiplier; return true;
        case ERogueAffix::Cooldown: Value=1.f-S.CooldownMultiplier; return true;
        case ERogueAffix::ChainCount: Value=S.ChainCount; return true;
        case ERogueAffix::ChainRange: Value=S.ChainRange; return true;
        case ERogueAffix::ChainDamageRetention: Value=S.ChainDamageRetention; return true;
        case ERogueAffix::SummonDamage: Value=S.SummonDamageMultiplier; return true;
        case ERogueAffix::SummonAttackSpeed: Value=S.SummonAttackSpeedMultiplier; return true;
        case ERogueAffix::SummonCapacity: Value=S.SummonCapacityBonus; return true;
        case ERogueAffix::SummonDuration: Value=S.SummonDurationMultiplier; return true;
        case ERogueAffix::SummonHealth: Value=S.SummonHealthMultiplier; return true;
        case ERogueAffix::PrimaryAttackRange: Value=S.PrimaryAttackRangeMultiplier; return true;
        default: return false;
        }
    }
}

bool FRogueStatsTest::RunTest(const FString& Parameters)
{
    using A = ERogueAffix;
    auto* P = NewObject<URogueProgression>(NewObject<UGameInstance>()); P->ResetProfile();
    TestEqual(TEXT("Spear implicit base power is present"), P->CalculateStats({}).Damage, 20.f);
    const auto Equip = [&](FRogueItem I) { return P->EquipItem(P->Inventory.Add(I)); };
    TestTrue(TEXT("Valid rare spear equips"), Equip(RogueProgressionTests::Item(TEXT("HopliteSpear"),ERogueSlot::Weapon,ERogueWeapon::Spear,A::Strength,20,A::AttackSpeed,20)));
    TestTrue(TEXT("Valid armor equips"), Equip(RogueProgressionTests::Item(TEXT("BronzeCuirass"),ERogueSlot::Armor,ERogueWeapon::Spear,A::Stamina,40,A::MaxHealth,30)));
    TestTrue(TEXT("Valid boots equip"), Equip(RogueProgressionTests::Item(TEXT("StygianSandals"),ERogueSlot::Boots,ERogueWeapon::Spear,A::MoveSpeed,10,A::Cooldown,8)));
    TestTrue(TEXT("Valid amulet equips"), Equip(RogueProgressionTests::Item(TEXT("LaurelAmulet"),ERogueSlot::Amulet,ERogueWeapon::Spear,A::CritChance,6,A::CritDamage,20)));
    P->TalentRanks[P->FindTalentIndex(TEXT("Hoplite.BronzeDiscipline"))]=1;
    P->TalentRanks[P->FindTalentIndex(TEXT("Hoplite.PointFirst"))]=1;
    const FRogueStats S = P->CalculateStats({});
    TestTrue(TEXT("Strength sums after the shared reduced basic-attack baseline"), FMath::IsNearlyEqual(S.Damage*S.BasicAttackDamageMultiplier,38.f*.56f*1.25f,.001f));
    TestEqual(TEXT("Strength does not increase the base used by independent powers"),S.Damage,38.f);
    const auto BasicDamage=[&](){const FRogueStats Stats=P->CalculateStats({});return Stats.Damage*Stats.BasicAttackDamageMultiplier;};
    TestTrue(TEXT("Attack speed divides interval once"), FMath::IsNearlyEqual(S.AttackInterval,.72f/1.2f,.00001f));
    TestEqual(TEXT("Health includes base armor and affix"),S.MaxHealth,170.f);
    TestEqual(TEXT("Stamina includes amulet and affix"),S.MaxStamina,155.f);
    TestTrue(TEXT("Movement includes boots and percentage affix"),FMath::IsNearlyEqual(S.MoveSpeed,420.f*1.215f,.001f));
    TestTrue(TEXT("Critical values use percentage points"),FMath::IsNearlyEqual(S.CritChance,.11f) && FMath::IsNearlyEqual(S.CritMultiplier,1.7f));
    TestTrue(TEXT("Recovery independent of primary interval"),FMath::IsNearlyEqual(S.CooldownMultiplier,.92f));
    TArray<int32> Powers; Powers.Init(3,P->GetBoons().Num());
    const FRogueStats WithoutDuplicatedPowers=P->CalculateStats(Powers);
    TestEqual(TEXT("Run power ranks do not leak into permanent damage"),WithoutDuplicatedPowers.Damage*WithoutDuplicatedPowers.BasicAttackDamageMultiplier,S.Damage*S.BasicAttackDamageMultiplier);
    TestEqual(TEXT("Run power ranks do not duplicate projectiles"),WithoutDuplicatedPowers.ProjectileCount,S.ProjectileCount);
    P->Inventory.Swap(0,3); TestEqual(TEXT("Saved equipment IDs survive inventory ordering"),BasicDamage(),S.Damage*S.BasicAttackDamageMultiplier);
    P->TalentRanks[P->FindTalentIndex(TEXT("Hecate.FirstFlame"))]=1;
    TestFalse(TEXT("Foreign ranks cannot satisfy HasTalent"),P->HasTalent(TEXT("Hecate.FirstFlame")));
    TestEqual(TEXT("Foreign ranks never modify stats"),BasicDamage(),S.Damage*S.BasicAttackDamageMultiplier);
    P->ResetProfile();
    const auto ChainItem=RogueProgressionTests::Item(TEXT("HopliteSpear"),ERogueSlot::Weapon,ERogueWeapon::Spear,A::ChainCount,1,A::ChainDamageRetention,5);
    TestTrue(TEXT("Chain affixes equip"),Equip(ChainItem));
    TestTrue(TEXT("Chain range amulet equips"),Equip(RogueProgressionTests::Item(TEXT("LaurelAmulet"),ERogueSlot::Amulet,ERogueWeapon::Spear,A::ChainRange,20,A::SummonDamage,20)));
    const FRogueStats C=P->CalculateStats({});
    TestEqual(TEXT("Melee chain gear does not add unused chain jumps"),C.ChainCount,0);
    TestTrue(TEXT("Melee chain count improves attack speed"),FMath::IsNearlyEqual(C.AttackInterval,.72f/1.06f,.00001f));
    TestTrue(TEXT("Melee retention gear improves the reduced basic-attack baseline"),FMath::IsNearlyEqual(C.Damage*C.BasicAttackDamageMultiplier,38.f*.56f*1.05f,.001f));
    TestTrue(TEXT("Melee chain range becomes basic attack range"),FMath::IsNearlyEqual(C.PrimaryAttackRangeMultiplier,1.2f));
    TestTrue(TEXT("Default ranged fields are not themselves converted"),FMath::IsNearlyEqual(C.ChainRange,360.f)&&FMath::IsNearlyEqual(C.ChainDamageRetention,.75f));
    TestTrue(TEXT("Summon damage applies its own pool"),FMath::IsNearlyEqual(C.SummonDamageMultiplier,1.2f));
    P->SelectCharacter(TEXT("Atalanta"));
    TestTrue(TEXT("Ranged chain weapon equips"),Equip(RogueProgressionTests::Item(TEXT("HuntingBow"),ERogueSlot::Weapon,ERogueWeapon::Bow,A::ChainCount,1,A::ChainDamageRetention,5)));
    TestTrue(TEXT("Ranged chain amulet equips"),Equip(RogueProgressionTests::Item(TEXT("LaurelAmulet"),ERogueSlot::Amulet,ERogueWeapon::Spear,A::ChainRange,20,A::SummonDamage,20)));
    const FRogueStats Ranged=P->CalculateStats({});
    TestTrue(TEXT("Ranged chain count, range and retention retain their original mechanics"),Ranged.ChainCount==1&&FMath::IsNearlyEqual(Ranged.ChainRange,432.f,.001f)&&FMath::IsNearlyEqual(Ranged.ChainDamageRetention,.75f));
    P->SelectCharacter(TEXT("Hecate"));
    P->TalentRanks.Init(0,P->GetTalents().Num());
    P->TalentRanks[P->FindTalentIndex(TEXT("Hecate.ArmyCommander"))]=1;
    const FRogueStats Army=P->CalculateStats({});
    TestEqual(TEXT("Commander records two passive Bound Shades"),Army.SummonCapacityBonus,2);
    TestTrue(TEXT("Commander tradeoff applies once"),FMath::IsNearlyEqual(Army.SummonDamageMultiplier,.9f));
    P->TalentRanks.Init(0,P->GetTalents().Num()); P->TalentRanks[P->FindTalentIndex(TEXT("Hecate.UndyingHost"))]=1;
    const FRogueStats Host=P->CalculateStats({});
    TestTrue(TEXT("Host duration, health and speed tradeoff all aggregate"),FMath::IsNearlyEqual(Host.SummonDurationMultiplier,1.75f) && FMath::IsNearlyEqual(Host.SummonHealthMultiplier,1.5f) && FMath::IsNearlyEqual(Host.SummonAttackSpeedMultiplier,.85f));
    auto* TalentEcho=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());TalentEcho->SelectCharacter(TEXT("Hecate"));
    TalentEcho->TalentRanks[TalentEcho->FindTalentIndex(TEXT("Hecate.SplitEmber"))]=1;
    const FRogueStats TalentEchoStats=TalentEcho->CalculateStats({});
    TestTrue(TEXT("Split Ember grants one Power Echo without changing the basic attack"),
        TalentEchoStats.bPowerEcho&&!TalentEchoStats.bBasicAttackEcho&&FMath::IsNearlyEqual(TalentEchoStats.GetEchoDamageMultiplier(),.58f,.0001f));
    auto* GearEcho=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());GearEcho->SelectCharacter(TEXT("Hecate"));
    const int32 EchoStaffIndex=GearEcho->FindItemIndex(GearEcho->Equipped[0]);
    if(!TestTrue(TEXT("Hecate's equipped staff is available for legacy-affix aggregation"),GearEcho->Inventory.IsValidIndex(EchoStaffIndex)))return false;
    FRogueItem& EchoStaff=GearEcho->Inventory[EchoStaffIndex];EchoStaff.Rarity=ERogueRarity::Rare;
    FRogueAffixRoll EchoRoll;EchoRoll.Type=A::ExtraProjectiles;EchoRoll.Value=1;EchoStaff.Affixes.Add(EchoRoll);
    EchoRoll.Type=A::CritChance;EchoStaff.Affixes.Add(EchoRoll);
    const FRogueStats GearEchoStats=GearEcho->CalculateStats({});
    TestTrue(TEXT("Legacy extra-projectile gear grants one basic and one Power Echo"),
        GearEchoStats.bBasicAttackEcho&&GearEchoStats.bPowerEcho&&FMath::IsNearlyEqual(GearEchoStats.GetEchoDamageMultiplier(),.55f,.0001f));
    TestTrue(TEXT("Standalone profile remains isolated"),P->SaveSlot.IsEmpty());
    return true;
}

bool FRoguePrimaryRangeTest::RunTest(const FString& Parameters)
{
    using A=ERogueAffix;
    auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    TestTrue(TEXT("Range test starts on the legal wolf loadout"),P->SelectCharacter(TEXT("StyxWolf")));
    TestEqual(TEXT("New affix appends after every persisted legacy affix"),int32(A::PrimaryAttackRange),19);
    const FRogueStats Baseline=P->CalculateStats({});
    const FRogueItem Sword=RogueProgressionTests::Item(TEXT("ExilesSword"),ERogueSlot::Weapon,ERogueWeapon::Sword,A::PrimaryAttackRange,15,A::Strength,20);
    const FRogueItem Ring=RogueProgressionTests::Item(TEXT("SignetOfValor"),ERogueSlot::Ring,ERogueWeapon::Spear,A::PrimaryAttackRange,20,A::CritChance,5);
    TestTrue(TEXT("Legal range sword and ring equip"),P->EquipItem(P->Inventory.Add(Sword))&&P->EquipItem(P->Inventory.Add(Ring),6));
    const FRogueStats Gear=P->CalculateStats({});
    TestTrue(TEXT("Two gear range bonuses add rather than multiply"),FMath::IsNearlyEqual(Gear.PrimaryAttackRangeMultiplier,1.35f,.0001f));
    TestEqual(TEXT("Primary reach does not silently modify chain search"),Gear.ChainRange,Baseline.ChainRange);
    TestEqual(TEXT("Primary reach does not silently modify divine area"),Gear.AreaMultiplier,Baseline.AreaMultiplier);
    const auto Options=P->GetRerollOptions(P->FindItemIndex(Sword.Id),0);
    TestTrue(TEXT("Forge offers its truthful range and bounds"),Options.ContainsByPredicate([](const FRogueRerollOption& O){return O.Type==A::PrimaryAttackRange&&O.Minimum==10&&O.Maximum==20;}));
    TestTrue(TEXT("Unequipping range gear removes just its additive contribution"),P->UnequipSlot(6)&&FMath::IsNearlyEqual(P->CalculateStats({}).PrimaryAttackRangeMultiplier,1.15f,.0001f));
    for(const auto& Talent:P->GetTalents())
    {
        if(Talent.CharacterId!=TEXT("StyxWolf")||!Talent.Modifiers.ContainsByPredicate([](const FRogueTalentModifier& M){return M.Effect==ERogueTalentEffect::Stat&&M.Stat==A::PrimaryAttackRange;})) continue;
        auto* Build=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
        Build->SelectCharacter(TEXT("StyxWolf")); RogueProgressionTests::MaximumLevel(Build);
        const int32 Index=Build->FindTalentIndex(Talent.Id);
        if(!TestTrue(TEXT("Range talent has a legal ranked path"),RogueProgressionTests::PrepareTalent(Build,Index))) continue;
        const auto Before=Build->CalculateStats({});
        TestTrue(TEXT("Range rank purchases"),Build->BuyTalent(Index));
        const auto After=Build->CalculateStats({});
        TestTrue(TEXT("Range rank increases basic-attack reach"),After.PrimaryAttackRangeMultiplier>Before.PrimaryAttackRangeMultiplier);
        TestEqual(TEXT("Range talent does not change chain reach"),After.ChainRange,Before.ChainRange);
    }
    return true;
}

bool FRogueLootTest::RunTest(const FString& Parameters)
{
    using A=ERogueAffix;
    auto* P=NewObject<URogueProgression>(NewObject<UGameInstance>()); P->ResetProfile();
    FRandomStream R(7919); int32 Counts[5]={}; int32 Extra=0; TSet<FGuid> Ids; TSet<A> Seen; TSet<FName> Bases;
    TArray<TArray<A>> Allowed={
        {A::Strength,A::AttackSpeed,A::CritChance,A::CritDamage,A::ExtraProjectiles,A::Pierce,A::Area,A::ChainCount,A::ChainRange,A::ChainDamageRetention,A::SummonDamage,A::SummonAttackSpeed,A::SummonCapacity,A::SummonDuration,A::SummonHealth,A::PrimaryAttackRange},
        {A::Strength,A::Stamina,A::MaxHealth,A::SummonHealth,A::SummonCapacity},
        {A::Stamina,A::MaxHealth,A::MoveSpeed,A::Cooldown,A::SummonDuration},
        {A::Strength,A::Stamina,A::MaxHealth,A::CritChance,A::CritDamage,A::Area,A::Cooldown,A::ChainCount,A::ChainRange,A::ChainDamageRetention,A::SummonDamage,A::SummonAttackSpeed,A::SummonCapacity,A::SummonDuration,A::SummonHealth,A::PrimaryAttackRange},
        {A::Strength,A::Stamina,A::MaxHealth,A::Cooldown,A::SummonHealth},
        {A::Strength,A::AttackSpeed,A::CritChance,A::CritDamage,A::Pierce,A::SummonDamage,A::SummonAttackSpeed,A::PrimaryAttackRange},
        {A::Strength,A::Stamina,A::MaxHealth,A::CritChance,A::CritDamage,A::Area,A::Cooldown,A::ChainCount,A::ChainRange,A::ChainDamageRetention,A::SummonDamage,A::SummonAttackSpeed,A::SummonCapacity,A::SummonDuration,A::SummonHealth,A::PrimaryAttackRange}
    };
    Allowed.Add({A::MaxHealth,A::Stamina,A::Cooldown,A::CritChance,A::SummonHealth});
    for(int32 Slot:{0,3,6,7})
        for(A Type:{A::PhysicalDamage,A::MagicDamage,A::FireDamage,A::LightningDamage,A::IceDamage,A::EarthDamage})Allowed[Slot].Add(Type);
    for(int32 N=0;N<16000;++N)
    {
        const FRogueItem I=P->GenerateItem(R,1+N%20); ++Counts[int32(I.Rarity)];
        TestTrue(TEXT("Every generated identity is unique"),I.Id.IsValid()&&!Ids.Contains(I.Id)); Ids.Add(I.Id); Bases.Add(I.BaseId);
        TestEqual(TEXT("Rarity grants exact ordinary affix count"),I.Affixes.Num(),FMath::Min(2,int32(I.Rarity)));
        TestTrue(TEXT("Item descriptions include bases"),P->DescribeItem(I).Contains(TEXT("Base:")));
        TSet<A> Local;
        for(const auto& Affix:I.Affixes)
        {
            TestTrue(TEXT("Affix follows published slot rules"),Allowed[int32(I.Slot)].Contains(Affix.Type));
            TestTrue(TEXT("No duplicated or invalid ordinary rolls"),!Local.Contains(Affix.Type)&&FMath::IsFinite(Affix.Value)&&Affix.Value>0&&Affix.Value==FMath::RoundToFloat(Affix.Value));
            Local.Add(Affix.Type); Seen.Add(Affix.Type);
            TestFalse(TEXT("All rolled modifiers have player-facing descriptions"),P->DescribeAffix(Affix).Contains(TEXT("Unknown")));
            if(Affix.Type==A::ExtraProjectiles) { ++Extra; TestTrue(TEXT("Extra projectiles remain rare-or-better weapons only"),I.Rarity>=ERogueRarity::Rare&&I.Slot==ERogueSlot::Weapon&&Affix.Value==1); }
        }
    }
    TestTrue(TEXT("Common distribution near55%"),Counts[0]>8000&&Counts[0]<9600);
    TestTrue(TEXT("Magic distribution near35%"),Counts[1]>5000&&Counts[1]<6200);
    TestTrue(TEXT("Rare distribution near9%"),Counts[2]>1200&&Counts[2]<1700);
    TestTrue(TEXT("Unique distribution near0.9%"),Counts[3]>=95&&Counts[3]<=195);
    TestTrue(TEXT("Legendary distribution near0.1%"),Counts[4]>=4&&Counts[4]<=32);
    TestTrue(TEXT("Extra projectiles occur at uncommon weight"),Extra>0&&Extra<(Counts[2]+Counts[3]+Counts[4])/25);
    TestEqual(TEXT("All26 functional affixes can roll"),Seen.Num(),26);
    TestEqual(TEXT("All33 bases can roll"),Bases.Num(),33);
    for(int32 I=0;I<64;++I) { TestTrue(TEXT("Rarity floor is bounded and guaranteed"),P->GenerateItem(R,5,ERogueRarity::Unique).Rarity>=ERogueRarity::Unique); }
    return true;
}

bool FRogueTalentGraphTest::RunTest(const FString& Parameters)
{
    const auto& Catalog=URogueProgression::GetTalents();
    TSet<FName> Ids;
    for(const auto& D:Catalog)
    {
        TestFalse(TEXT("Talent stable IDs are unique"),Ids.Contains(D.Id)); Ids.Add(D.Id);
        TestTrue(TEXT("Supported rank bounds"),D.MaxRank==1||D.MaxRank==3||D.MaxRank==5);
        TestTrue(TEXT("Tiers and point requirements are nonnegative"),D.Tier>=0&&D.RequiredPointsSpent>=0);
        for(FName Parent:D.PrerequisiteIds)
        {
            const int32 I=URogueProgression::FindTalentIndex(Parent);
            TestTrue(TEXT("Prerequisite belongs to the same character in an earlier tier"),Catalog.IsValidIndex(I)&&Catalog[I].CharacterId==D.CharacterId&&Catalog[I].Tier<D.Tier);
        }
    }
    for(const auto* Character:URogueProgression::GetAvailableCharacters())
    {
        auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
        P->SelectCharacter(Character->CharacterId);
        const auto Active=P->GetActiveTalentIndices(); int32 Keys=0,Roots=0;
        for(int32 Index:Active)
        {
            const auto& D=Catalog[Index]; Keys+=D.bKeystone?1:0; Roots+=D.Tier==0?1:0;
            auto* Build=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
            Build->SelectCharacter(Character->CharacterId); RogueProgressionTests::MaximumLevel(Build);
            if(D.RequiredPointsSpent>0) TestFalse(TEXT("Earned points alone cannot bypass tier investment"),Build->BuyTalent(Index));
            if(!TestTrue(*FString::Printf(TEXT("%s has a legal funded path"),*D.Id.ToString()),RogueProgressionTests::PrepareTalent(Build,Index))) continue;
            const int32 Before=Build->GetSpentTalentPoints(),Bank=Build->Obols;
            TestTrue(TEXT("A valid click purchases exactly one rank"),Build->BuyTalent(Index));
            TestEqual(TEXT("A click spends exactly one point"),Build->GetSpentTalentPoints(),Before+1);
            TestEqual(TEXT("Talent purchases spend no obols"),Build->Obols,Bank);
            for(int32 Rank=2;Rank<=D.MaxRank;++Rank) TestTrue(TEXT("Further ranks purchase independently"),Build->BuyTalent(Index));
            TestEqual(TEXT("Maximum rank is enforced"),Build->GetTalentRank(D.Id),D.MaxRank);
            TestFalse(TEXT("A maxed node rejects another purchase"),Build->BuyTalent(Index));
        }
        TestTrue(TEXT("Several entry choices begin the character tree"),Roots>=3&&Roots<=5);
        TestEqual(TEXT("All six established keystones remain"),Keys,6);
        // Three keystones can share the unified investment; the retired global cap must not reappear.
        RogueProgressionTests::MaximumLevel(P);
        int32 BoughtKeys=0;
        for(int32 Index:Active) if(Catalog[Index].bKeystone&&BoughtKeys<3)
        {
            TestTrue(TEXT("Three keystones fit the unified tree and earned-point budget"),RogueProgressionTests::BuyPath(P,Index));
            ++BoughtKeys;
        }
        TestEqual(TEXT("At least three keystones coexist without a global cap"),P->GetKeystoneAllocationCount(),3);
        const FString Slot=TEXT("ProjectRogue_UnifiedTree_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
        P->SaveSlot=Slot;
        TestTrue(TEXT("Unified multi-keystone build passes real save validation"),P->Save());
        auto* Reload=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>()); Reload->SaveSlot=Slot;
        TestTrue(TEXT("Unified multi-keystone build reloads"),Reload->LoadProfile());
        TestEqual(TEXT("Reload retains every allocated rank"),Reload->GetSpentTalentPoints(),P->GetSpentTalentPoints());
        TestEqual(TEXT("Reload keeps three keystones without a global cap"),Reload->GetKeystoneAllocationCount(),3);
    }
    return true;
}

bool FRogueLoadoutTest::RunTest(const FString& Parameters)
{
    auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    TestEqual(TEXT("Level one begins with one available point"),P->GetAvailableTalentPoints(),1);
    TestTrue(TEXT("The first rank spends its earned point"),P->BuyTalent(RogueProgressionTests::LevelOneRoot(P)));
    TestFalse(TEXT("No rank can exceed earned points"),P->BuyTalent(RogueProgressionTests::LevelOneRoot(P)));
    RogueProgressionTests::MaximumLevel(P);
    while(P->GetAvailableTalentPoints()>0)
    {
        bool Advanced=false;
        for(int32 I:P->GetActiveTalentIndices()) if(P->CanBuyTalent(I)) { Advanced=P->BuyTalent(I); break; }
        if(!Advanced) break;
    }
    TestEqual(TEXT("Level fifty supports fifty allocated ranks"),P->GetSpentTalentPoints(),50);
    TestEqual(TEXT("A fifty-point reset costs five hundred obols"),P->GetRespecCost(),500);
    P->Obols=499; TestFalse(TEXT("Unaffordable reset preserves all ranks"),P->RespecTalents());
    TestEqual(TEXT("Rejected reset preserves spent points"),P->GetSpentTalentPoints(),50);
    P->Obols=500; TestTrue(TEXT("Paid reset restores all available points"),P->RespecTalents());
    TestEqual(TEXT("Reset consumes its actual fee"),P->Obols,0);
    TestEqual(TEXT("Reset preserves earned level"),P->GetCharacterLevel(),50);
    TestEqual(TEXT("All earned points are available after reset"),P->GetAvailableTalentPoints(),50);
    TestFalse(TEXT("An empty reset cannot charge twice"),P->RespecTalents());
    TestFalse(TEXT("An invalid index is rejected"),P->BuyTalent(999));
    TestFalse(TEXT("Another character's root is rejected"),P->BuyTalent(P->FindTalentIndex(TEXT("Hecate.FirstFlame"))));
    return true;
}

bool FRogueCharacterFoundationTest::RunTest(const FString& Parameters)
{
    auto* P=NewObject<URogueProgression>(NewObject<UGameInstance>()); P->ResetProfile();
    TestEqual(TEXT("Four native heroes available immediately"),P->GetAvailableCharacters().Num(),4);
    const FGuid HopliteWeapon=P->Equipped[0]; const FGuid Receipt=FGuid::NewGuid();
    P->AwardRun(Receipt,500,{}); P->BuyTalent(0);
    const int32 Bank=P->Obols; TestTrue(TEXT("Select Hecate"),P->SelectCharacter(TEXT("Hecate")));
    TestTrue(TEXT("Hecate has magical staff identity"),P->GetCharacterDefinition()->bPrimaryIsMagical&&P->GetCharacterDefinition()->PrimaryWeapon==ERogueWeapon::Staff);
    TestEqual(TEXT("Hecate health baseline remains distinct"),P->CalculateStats({}).MaxHealth,80.f);
    TestFalse(TEXT("Hecate cannot inherit Hoplite talents"),P->HasTalent(TEXT("Hoplite.BronzeDiscipline")));
    TestEqual(TEXT("Character change shares the same bank"),P->Obols,Bank);
    TestFalse(TEXT("Account reward cannot duplicate across characters"),P->AwardRun(Receipt,500,{}));
    TestTrue(TEXT("Select Atalanta"),P->SelectCharacter(TEXT("Atalanta")));
    TestTrue(TEXT("Atalanta equips only a bow"),P->GetEquippedItem(ERogueSlot::Weapon)->WeaponType==ERogueWeapon::Bow);
    TestEqual(TEXT("Atalanta has her own movement baseline"),P->CalculateStats({}).MoveSpeed,460.f);
    TestEqual(TEXT("Atalanta declares her signature"),P->GetCharacterDefinition()->SignatureAbilityId,FName(TEXT("Windborne")));
    FRandomStream R(87); const int32 Wrong=P->Inventory.Add(P->GenerateNamedItem(R,3,TEXT("StyxThorn")));
    const FGuid Before=P->Equipped[0]; TestFalse(TEXT("Wrong weapon family cannot equip"),P->CanEquipItem(Wrong));
    TestFalse(TEXT("Forged direct equip request cannot bypass family gate"),P->EquipItem(Wrong));
    TestFalse(TEXT("Family gate exposes player-facing reason"),P->GetItemEquipLockReason(Wrong).IsEmpty());
    TestEqual(TEXT("Rejected family leaves equipment unchanged"),P->Equipped[0],Before);
    TestEqual(TEXT("Incompatible comparison cannot invent usable stats"),P->CalculateStatsWithItem(Wrong,{}).Damage,P->CalculateStats({}).Damage);
    P->SelectCharacter(TEXT("FallenHoplite")); TestEqual(TEXT("Original equipment retained"),P->Equipped[0],HopliteWeapon);
    TestTrue(TEXT("Original personal purchase retained"),P->HasTalent(TEXT("Hoplite.BronzeDiscipline")));
    return true;
}

bool FRogueSaveTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_CurrentPersistence_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* P=NewObject<URogueProgression>(NewObject<UGameInstance>()); P->ResetProfile(); P->SaveSlot=Slot;
    FRandomStream R(307); const FRogueItem Loot=P->GenerateItem(R,8); const FGuid Run=FGuid::NewGuid();
    TestTrue(TEXT("Run reward granted once"),P->AwardRun(Run,500,{Loot})); TestFalse(TEXT("Repeated reward rejected"),P->AwardRun(Run,500,{Loot}));
    P->BuyTalent(0); const FGuid Weapon=P->Equipped[0];
    P->SelectCharacter(TEXT("Hecate")); P->BuyTalent(P->FindTalentIndex(TEXT("Hecate.FirstFlame"))); P->SelectCharacter(TEXT("Atalanta")); P->BuyTalent(RogueProgressionTests::LevelOneRoot(P)); P->SelectCharacter(TEXT("FallenHoplite"));
    const int32 FinalBank=P->Obols; TestTrue(TEXT("Three-character save persists"),P->Save());
    auto* Q=NewObject<URogueProgression>(NewObject<UGameInstance>()); Q->ResetProfile(); Q->SaveSlot=Slot;
    TestTrue(TEXT("Current save reloads"),Q->LoadProfile()); TestEqual(TEXT("Reloaded account exact"),Q->Obols,FinalBank);
    TestEqual(TEXT("Persistent item identity exact"),Q->Equipped[0],Weapon); TestTrue(TEXT("Collected loot retained"),Q->FindItemIndex(Loot.Id)>=0);
    TestFalse(TEXT("Reloaded receipt prevents duplicate reward"),Q->AwardRun(Run,500,{Loot}));
    Q->SelectCharacter(TEXT("Hecate")); TestTrue(TEXT("Hecate build persists"),Q->HasTalent(TEXT("Hecate.FirstFlame")));
    Q->SelectCharacter(TEXT("Atalanta")); TestTrue(TEXT("Atalanta build persists"),Q->GetSpentTalentPoints()==1);
    // A failed first write retains a single in-memory receipt, and retry persists it without duplication.
    const FString OriginalName=Q->Inventory[0].Name; Q->Inventory[0].Name.Empty(); const FGuid RetryRun=FGuid::NewGuid();
    TestTrue(TEXT("Earned reward stays in memory during a save failure"),Q->AwardRun(RetryRun,37,{}));
    TestFalse(TEXT("Validation failure is visible"),Q->LastSaveSucceeded); const int32 After=Q->Obols;
    Q->Inventory[0].Name=OriginalName; TestFalse(TEXT("Retry never applies the same reward twice"),Q->AwardRun(RetryRun,37,{}));
    TestTrue(TEXT("Retry persists the original receipt"),Q->LastSaveSucceeded); TestEqual(TEXT("Retry does not increase bank"),Q->Obols,After);
    return true;
}

bool FRogueCraftingTest::RunTest(const FString& Parameters)
{
    const FString Slot = TEXT("ProjectRogue_Forge_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
    auto* Profile = NewObject<URogueProgression>(NewObject<UGameInstance>());
    Profile->ResetProfile(); Profile->SaveSlot = Slot; Profile->Obols = 10000;
    FRandomStream Random(144);
    const FRogueItem Original = Profile->GenerateNamedItem(Random, 6, TEXT("Moonstring"));
    const int32 Index = Profile->Inventory.Add(Original);
    TestTrue(TEXT("Initial forge profile saves"), Profile->Save());
    TestFalse(TEXT("Equipped items cannot be salvaged"), Profile->CanSalvageItem(0));
    TestTrue(TEXT("A spare relic can initially be salvaged"), Profile->CanSalvageItem(Index));
    TestTrue(TEXT("Mark item as favorite"), Profile->SetItemFavorite(Index, true));
    TestFalse(TEXT("Favorites are protected from salvage"), Profile->SalvageItem(Index));
    TestTrue(TEXT("Lock item"), Profile->SetItemLocked(Index, true));
    TestFalse(TEXT("Locked items cannot be rerolled"), Profile->BeginReroll(Index, 0));
    TestTrue(TEXT("Unlock item"), Profile->SetItemLocked(Index, false));
    const auto Filtered = Profile->GetInventoryView(ERogueInventorySort::Rarity, 0, 3, true);
    TestTrue(TEXT("Combined filters preserve stable inventory indices"), Filtered.Num() == 1 && Filtered[0] == Index);
    TestEqual(TEXT("Sorting does not move saved equipment"), Profile->Inventory[0].Id, Profile->Equipped[0]);
    const int32 Cost = Profile->GetRerollCost(Index);
    TestEqual(TEXT("Upfront first price is base + level + rarity"), Cost, 83);
    Profile->Obols = 0;
    const auto Options = Profile->GetRerollOptions(Index, 0);
    TestFalse(TEXT("Unaffordable quotes explain their lock"), Profile->GetRerollLockReason(Index, 0).IsEmpty());
    TestTrue(TEXT("Unaffordable previews still disclose all possible modifiers"), Options.Num() >= 4);
    for (const auto& Option : Options)
    {
        TestTrue(TEXT("Disclosed pools exclude the untouched second modifier"), Option.Type != Original.Affixes[1].Type);
        TestTrue(TEXT("Every disclosed range is valid"), Option.Minimum > 0 && Option.Maximum >= Option.Minimum);
        TestEqual(TEXT("Projectile modifier remains uncommon in crafting"), Option.Weight, Option.Type == ERogueAffix::ExtraProjectiles ? 1 : 10);
    }
    Profile->Obols = 10000;
    TestTrue(TEXT("Favorite items may be deliberately crafted"), Profile->BeginReroll(Index, 0));
    const FRoguePendingReroll First = Profile->GetPendingReroll();
    TestEqual(TEXT("First proposal charges exactly once"), Profile->Obols, 10000 - Cost);
    TestEqual(TEXT("First payment permanently chooses slot zero"), Profile->Inventory[Index].RerollSlot, 0);
    TestEqual(TEXT("One paid attempt is recorded before deciding"), Profile->Inventory[Index].RerollCount, 1);
    TestEqual(TEXT("Old modifier remains equipped while choice is pending"), Profile->Inventory[Index].Affixes[0].Value, Original.Affixes[0].Value);
    TestFalse(TEXT("Pending proposal prevents duplicate payment"), Profile->BeginReroll(Index, 0));
    TestFalse(TEXT("Pending item cannot be salvaged"), Profile->CanSalvageItem(Index));
    TestFalse(TEXT("An unresolved paid proposal blocks changing the active hero"), Profile->SelectCharacter(TEXT("Hecate")));
    auto* OtherCharacter=Profile->CreateCharacterView(TEXT("Hecate"));
    TestTrue(TEXT("Another character can still be inspected without changing the active hero"),OtherCharacter&&!OtherCharacter->HasPendingReroll());
    TestEqual(TEXT("Character selection cannot duplicate or refund payment"), Profile->Obols, 10000 - Cost);
    TestTrue(TEXT("Return to the owner of the pending item"), Profile->SelectCharacter(TEXT("FallenHoplite")));
    TestEqual(TEXT("Pending identity survives character selection"), Profile->GetPendingReroll().TransactionId, First.TransactionId);

    auto* Reloaded = NewObject<URogueProgression>(NewObject<UGameInstance>());
    Reloaded->ResetProfile(); Reloaded->SaveSlot = Slot;
    if (!TestTrue(TEXT("Paid pending proposal reloads"), Reloaded->LoadProfile())) { return false; }
    TestEqual(TEXT("Reload does not reroll the candidate"), Reloaded->GetPendingReroll().NewRoll.Value, First.NewRoll.Value);
    TestTrue(TEXT("Reload restores the exact candidate type"), Reloaded->GetPendingReroll().NewRoll.Type == First.NewRoll.Type);
    TestEqual(TEXT("Reload does not charge again"), Reloaded->Obols, 10000 - Cost);
    TestFalse(TEXT("A stale or forged choice cannot resolve another transaction"), Reloaded->ResolveReroll(FGuid::NewGuid(), true));
    TestTrue(TEXT("Keep original resolves the paid proposal"), Reloaded->ResolveReroll(First.TransactionId, false));
    TestFalse(TEXT("The same callback cannot resolve twice"), Reloaded->ResolveReroll(First.TransactionId, true));
    TestEqual(TEXT("Keeping the original preserves its modifier"), Reloaded->Inventory[Index].Affixes[0].Value, First.OldRoll.Value);
    TestEqual(TEXT("Keeping the original still records the paid attempt"), Reloaded->GetRerollCost(Index), Cost + 25);
    TestFalse(TEXT("The untouched ordinary slot remains permanently unavailable"), Reloaded->BeginReroll(Index, 1));
    TestTrue(TEXT("The same ordinary slot can be paid for again"), Reloaded->BeginReroll(Index, 0));
    const auto Second = Reloaded->GetPendingReroll();
    TestTrue(TEXT("Each proposed replacement differs from its old exact roll"), Second.NewRoll.Type != Second.OldRoll.Type || Second.NewRoll.Value != Second.OldRoll.Value);
    TestTrue(TEXT("Accept the paid replacement"), Reloaded->ResolveReroll(Second.TransactionId, true));
    TestTrue(TEXT("Accepted replacement is the exact offered value and type"), Reloaded->Inventory[Index].Affixes[0].Type == Second.NewRoll.Type && Reloaded->Inventory[Index].Affixes[0].Value == Second.NewRoll.Value);
    TestTrue(TEXT("The untouched modifier is preserved"), Reloaded->Inventory[Index].Affixes[1].Type == Original.Affixes[1].Type && Reloaded->Inventory[Index].Affixes[1].Value == Original.Affixes[1].Value);
    TestEqual(TEXT("Crafting cannot alter the named power"), Reloaded->Inventory[Index].SpecialEffectId, Original.SpecialEffectId);
    TestEqual(TEXT("Crafting cannot alter the base"), Reloaded->Inventory[Index].BaseId, Original.BaseId);
    TestTrue(TEXT("Crafting cannot alter rarity"), Reloaded->Inventory[Index].Rarity == Original.Rarity);

    // Make another item invalid so the real save validator rejects the transaction after mutation.
    // This exercises rollback without depending on machine-specific filesystem permissions.
    const FString OriginalName = Reloaded->Inventory[0].Name;
    Reloaded->Inventory[0].Name.Empty();
    const int32 Balance = Reloaded->Obols, Attempts = Reloaded->Inventory[Index].RerollCount;
    TestFalse(TEXT("Failed durable payment cannot expose an uncommitted roll"), Reloaded->BeginReroll(Index, 0));
    TestEqual(TEXT("Failed durable payment restores bank"), Reloaded->Obols, Balance);
    TestEqual(TEXT("Failed durable payment restores attempt history"), Reloaded->Inventory[Index].RerollCount, Attempts);
    TestFalse(TEXT("Failed durable payment has no pending candidate"), Reloaded->HasPendingReroll());
    Reloaded->Inventory[0].Name = OriginalName;
    TestTrue(TEXT("Crafting remains usable after the failed transaction"), Reloaded->BeginReroll(Index, 0));
    const auto Third = Reloaded->GetPendingReroll();
    Reloaded->Inventory[0].Name.Empty();
    TestFalse(TEXT("Failed resolution preserves the paid proposal"), Reloaded->ResolveReroll(Third.TransactionId, true));
    TestEqual(TEXT("Resolution failure restores pending identity"), Reloaded->GetPendingReroll().TransactionId, Third.TransactionId);
    TestTrue(TEXT("Resolution failure keeps the old active modifier"), Reloaded->Inventory[Index].Affixes[0].Type == Third.OldRoll.Type && Reloaded->Inventory[Index].Affixes[0].Value == Third.OldRoll.Value);
    Reloaded->Inventory[0].Name = OriginalName;
    TestTrue(TEXT("Retry resolves the same paid proposal without another charge"), Reloaded->ResolveReroll(Third.TransactionId, true));
    TestTrue(TEXT("Removing favorite protection allows explicit salvage"), Reloaded->SetItemFavorite(Index, false));
    const int32 Salvage = Reloaded->GetSalvageValue(Index), BeforeSalvage = Reloaded->Obols;
    TestTrue(TEXT("Unprotected spare relic can be salvaged"), Reloaded->SalvageItem(Index));
    TestEqual(TEXT("Salvage grants its exact value once"), Reloaded->Obols, BeforeSalvage + Salvage);
    TestEqual(TEXT("Salvaged item identity no longer exists"), Reloaded->FindItemIndex(Original.Id), INDEX_NONE);
    return true;
}


bool FRogueNamedGearTest::RunTest(const FString& Parameters)
{
    auto* P=NewObject<URogueProgression>(NewObject<UGameInstance>()); P->ResetProfile(); FRandomStream R(8083);
    TestEqual(TEXT("Existing nine weapons and four new signature weapons are available"),P->GetNamedWeapons().Num(),13);
    TestEqual(TEXT("The original ten named items plus sixteen scarcity items are available"),P->GetNamedEquipment().Num(),26);
    TSet<FName> Ids,Effects; TSet<ERogueWeapon> Unique,Legendary;
    for(const auto& D:P->GetNamedWeapons())
    {
        const FRogueItem I=P->GenerateNamedItem(R,12,D.Id);
        TestTrue(TEXT("Named identities are unique and disclose a concrete power"),I.Id.IsValid()&&!Ids.Contains(I.NamedId)&&!I.SpecialEffectId.IsNone()&&!D.EffectDescription.IsEmpty());
        Ids.Add(I.NamedId); Effects.Add(I.SpecialEffectId);
        (I.Rarity==ERogueRarity::Unique?Unique:Legendary).Add(I.WeaponType);
        TestEqual(TEXT("Named power does not replace ordinary forge slots"),I.Affixes.Num(),2);
        TestTrue(TEXT("Tooltips disclose immutable named power"),P->DescribeItem(I).Contains(D.EffectDescription));
        const FName Character=I.WeaponType==ERogueWeapon::Spear?FName(TEXT("FallenHoplite")):I.WeaponType==ERogueWeapon::Bow?FName(TEXT("Atalanta")):I.WeaponType==ERogueWeapon::Sword?FName(TEXT("StyxWolf")):FName(TEXT("Hecate"));
        P->SelectCharacter(Character);
        const int32 Index=P->Inventory.Add(I); TestTrue(TEXT("Every named weapon equips on its correct family"),P->EquipItem(Index));
        TestEqual(TEXT("Named icon identity is stable"),P->GetItemIconName(I),D.Id);
        TestFalse(TEXT("Equipped relic cannot be salvaged"),P->CanSalvageItem(Index));
    }
    TestEqual(TEXT("Every weapon family has a Unique"),Unique.Num(),4); TestEqual(TEXT("Every weapon family has a Legendary"),Legendary.Num(),4);
    TestEqual(TEXT("The seven legacy weapon effects and four new distinct effects remain available"),Effects.Num(),11);
    TestFalse(TEXT("Unknown named factory ID fails safely"),P->GenerateNamedItem(R,3,TEXT("UnknownNamedWeapon")).Id.IsValid());
    TestEqual(TEXT("Unique retains orange rarity index"),int32(ERogueRarity::Unique),3);
    TestEqual(TEXT("Legendary retains red rarity index"),int32(ERogueRarity::Legendary),4);
    P->SelectCharacter(TEXT("StyxWolf"));
    const FRogueItem Sword=P->GenerateNamedItem(R,12,TEXT("Earthsplitter"));
    FRogueItem Plain=Sword; Plain.Id=FGuid::NewGuid(); Plain.Name=TEXT("Control sword");
    Plain.Rarity=ERogueRarity::Rare; Plain.NamedId=Plain.SpecialEffectId=NAME_None;
    TestTrue(TEXT("Identical ordinary sword equips as comparison control"),P->EquipItem(P->Inventory.Add(Plain)));
    const FRogueStats PlainStats=P->CalculateStats({});
    const int32 SwordIndex=P->Inventory.Add(Sword);
    const FRogueStats SwordPreview=P->CalculateStatsWithItem(SwordIndex,{});
    TestTrue(TEXT("Earthsplitter preview includes its range, damage and slower cycle"),
        FMath::IsNearlyEqual(SwordPreview.Damage*SwordPreview.BasicAttackDamageMultiplier,PlainStats.Damage*PlainStats.BasicAttackDamageMultiplier*1.6f,.001f)&&
        FMath::IsNearlyEqual(SwordPreview.PrimaryAttackRangeMultiplier*SwordPreview.BonusAttackRangeMultiplier,PlainStats.PrimaryAttackRangeMultiplier*PlainStats.BonusAttackRangeMultiplier*1.6f,.001f)&&
        FMath::IsNearlyEqual(SwordPreview.AttackInterval,PlainStats.AttackInterval*1.4f,.00001f));
    TestFalse(TEXT("Preview does not equip an effect"),P->HasEquippedEffect(TEXT("Earthsplitter")));
    TestEqual(TEXT("Earthsplitter leaves independently scaled divine damage unchanged"),SwordPreview.Damage,PlainStats.Damage);
    TestTrue(TEXT("Earthsplitter equips"),P->EquipItem(SwordIndex));
    TestEqual(TEXT("Equipped sword stats match preview"),P->CalculateStats({}).BasicAttackDamageMultiplier,SwordPreview.BasicAttackDamageMultiplier);
    const FRogueItem Bond=P->GenerateNamedItem(R,12,TEXT("PackwardensBond"));
    TestTrue(TEXT("Named wolf relic is a real necklace"),Bond.Id.IsValid()&&Bond.Slot==ERogueSlot::Amulet);
    const int32 BondIndex=P->Inventory.Add(Bond);
    const FRogueStats BondPreview=P->CalculateStatsWithItem(BondIndex,{});
    TestTrue(TEXT("Accessory comparison includes its bonded-pair marker and wolf-specific benefits"),BondPreview.WolfLimitOverride==2&&BondPreview.WolfDamageMultiplier==2.f&&BondPreview.WolfHealthMultiplier==2.5f);
    TestTrue(TEXT("Named necklace equips in its actual slot"),P->EquipItem(BondIndex));
    TestTrue(TEXT("Effects are read from weapon and accessory slots"),P->HasEquippedEffect(TEXT("Earthsplitter"))&&P->HasEquippedEffect(TEXT("PackwardensBond")));
    TestEqual(TEXT("Accessory keeps its unique icon"),P->GetItemIconName(Bond),FName(TEXT("PackwardensBond")));
    P->Obols=10000;
    TestTrue(TEXT("Unique necklace supports normal modifier crafting"),P->BeginReroll(BondIndex,0));
    TestTrue(TEXT("Keeping necklace modifier closes actual transaction"),P->ResolveReroll(P->GetPendingReroll().TransactionId,false));
    TestTrue(TEXT("Crafting preserves the necklace's immutable bonded-pair power"),P->HasEquippedEffect(TEXT("PackwardensBond"))&&P->CalculateStats({}).WolfLimitOverride==2);
    const FString RelicSlot=TEXT("ProjectRogue_AscendantRelics_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(RelicSlot,0); };
    P->SaveSlot=RelicSlot;
    TestTrue(TEXT("Weapon and accessory unique save together"),P->Save());
    auto* Reloaded=NewObject<URogueProgression>(NewObject<UGameInstance>()); Reloaded->ResetProfile(); Reloaded->SaveSlot=RelicSlot;
    TestTrue(TEXT("Accessory passes real saved-item validation"),Reloaded->LoadProfile());
    TestTrue(TEXT("Both equipped unique identities and powers survive reload"),Reloaded->HasEquippedEffect(TEXT("Earthsplitter"))&&Reloaded->HasEquippedEffect(TEXT("PackwardensBond"))&&Reloaded->GetEquippedItem(ERogueSlot::Amulet)->Id==Bond.Id);
    TestTrue(TEXT("Reloaded necklace can be unequipped"),Reloaded->UnequipSlot(3));
    const FRogueStats WithoutBond=Reloaded->CalculateStats({});
    TestTrue(TEXT("Unequipping removes all wolf-specific effects"),WithoutBond.WolfLimitOverride==-1&&WithoutBond.WolfDamageMultiplier==1.f&&WithoutBond.WolfHealthMultiplier==1.f);
    return true;
}

bool FRogueCurrentProfileTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_V5_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* TestGameInstance=NewObject<UGameInstance>();
    auto* P=NewObject<URogueProgression>(TestGameInstance); P->ResetProfile(); P->SaveSlot=Slot; P->Obols=10000;
    TestTrue(TEXT("Version6 profile saves explicitly"),P->Save());
    auto* Data=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Saved current schema is readable"),Data)) {return false;}
    TestEqual(TEXT("Current schema is explicit"),Data->Version,URogueSaveGame::CurrentVersion);
    const auto Reject=[&](URogueSaveGame* Bad,const TCHAR* Reason)
    {
        TestTrue(TEXT("Write isolated invalid fixture"),UGameplayStatics::SaveGameToSlot(Bad,Slot,0));
        TArray<uint8> Before,After; UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
        auto* Q=NewObject<URogueProgression>(NewObject<UGameInstance>()); Q->ResetProfile(); Q->SaveSlot=Slot;
        AddExpectedError(TEXT("ProjectRogue profile could not be read or has an unsupported version"),EAutomationExpectedErrorFlags::Contains,1);
        TestFalse(Reason,Q->LoadProfile()); TestFalse(TEXT("Rejected file is protected from writes"),Q->Save());
        TestTrue(TEXT("Rejected file remains byte-exact"),UGameplayStatics::LoadDataFromSlot(After,Slot,0)&&Before==After);
    };
    for(int32 Version:{0,4,999}) {auto* Bad=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage()); Bad->Version=Version; Reject(Bad,TEXT("Missing and unsupported versions remain protected"));}
    auto* Foreign=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage());
    FRogueTalentPurchase Purchase; Purchase.TalentId=TEXT("Hecate.FirstFlame"); Purchase.PaidCost=20;
    Foreign->Characters[0].TalentPurchases.Add(Purchase); Reject(Foreign,TEXT("Foreign talent ownership rejected"));
    auto* Overspent=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage());
    for(int32 I=0;I<31;++I) {Purchase.TalentId=P->GetTalents()[I].Id; Purchase.PaidCost=P->GetTalents()[I].Cost; Overspent->Characters[0].TalentPurchases.Add(Purchase);}
    Reject(Overspent,TEXT("Over-budget profile rejected"));
    auto* OverRank=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage());
    OverRank->Characters[0].CharacterExperience=P->GetExperienceForCharacterLevel(50);
    FRogueTalentPurchase Excess; Excess.TalentId=P->GetTalents()[0].Id; Excess.Rank=P->GetTalents()[0].MaxRank+1;
    OverRank->Characters[0].TalentPurchases.Add(Excess);
    Reject(OverRank,TEXT("A saved rank cannot exceed the talent maximum even with enough earned points"));
    auto* SelfFunded=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage());
    auto& SelfFundedCharacter=SelfFunded->Characters[0];
    SelfFundedCharacter.CharacterExperience=P->GetExperienceForCharacterLevel(50);
    int32 TierOneNodes=0;
    for(int32 Index:P->GetActiveTalentIndices())
    {
        const auto& Talent=P->GetTalents()[Index];
        if(Talent.Tier!=1||Talent.MaxRank<3)continue;
        FRogueTalentPurchase Child;Child.TalentId=Talent.Id;Child.Rank=Talent.MaxRank;
        Child.RulesRevision=URogueProgression::CurrentTalentRulesRevision;
        SelfFundedCharacter.TalentPurchases.Add(Child);
        if(++TierOneNodes==2)break;
    }
    TestEqual(TEXT("Malformed gate fixture has two ranked first-tier talents and no earlier points"),TierOneNodes,2);
    Reject(SelfFunded,TEXT("Ranks in a tier cannot pay for that tier's own gate through a current-rule save"));
    auto* Missing=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage()); Missing->Characters[0].Equipped[0]=FGuid(); Reject(Missing,TEXT("Missing primary weapon rejected"));
    auto* CrossFamily=DuplicateObject<URogueSaveGame>(Data,GetTransientPackage());
    FRandomStream R(21); const FRogueItem Bow=P->GenerateNamedItem(R,5,TEXT("Moonstring"));
    CrossFamily->Account.Inventory.Add(Bow); CrossFamily->Characters[0].Equipped[0]=Bow.Id;
    Reject(CrossFamily,TEXT("Wrong equipped family cannot bypass the runtime gate through a save"));

    // Restore valid data, then make an unrelated item invalid to exercise real save-failure rollback.
    TestTrue(TEXT("Restore valid test profile"),P->Save());
    const FString Name=P->Inventory[0].Name; P->Inventory[0].Name.Empty(); const int32 Bank=P->Obols;
    TestFalse(TEXT("Failed durable talent purchase rolls back"),P->BuyTalent(0));
    TestEqual(TEXT("Failed purchase preserves bank"),P->Obols,Bank); TestEqual(TEXT("Failed purchase preserves points"),P->GetTalentAllocationCount(),0);
    const FGuid Equipped=P->Equipped[0]; TestFalse(TEXT("Failed durable equip rolls back"),P->EquipItem(1)); TestEqual(TEXT("Failed equip preserves old identity"),P->Equipped[0],Equipped);
    P->Inventory[0].Name=Name; TestTrue(TEXT("Purchase works after recovery"),P->BuyTalent(0));
    P->Inventory[0].Name.Empty(); const int32 AfterBuy=P->Obols;
    TestFalse(TEXT("Failed durable respec rolls back"),P->RespecTalents()); TestEqual(TEXT("Failed respec preserves bank"),P->Obols,AfterBuy);
    TestEqual(TEXT("Failed respec preserves purchased point"),P->GetTalentAllocationCount(),1);
    P->Inventory[0].Name=Name;
    const int32 CraftIndex=P->Inventory.Add(P->GenerateNamedItem(R,6,TEXT("StyxThorn")));
    TestTrue(TEXT("Pending current-schema transaction saves"),P->BeginReroll(CraftIndex,0));
    auto* Pending=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Pending fixture exists"),Pending)) {return false;}
    ++Pending->Characters[0].PendingReroll.PaidCost;
    Reject(Pending,TEXT("Forged paid price cannot load"));
    return true;
}

bool FRogueWolfFoundationTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_WolfExtension_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI);
    P->SaveSlot=Slot; P->Obols=10000; FRandomStream R(9371); const FGuid Receipt=FGuid::NewGuid();
    TestTrue(TEXT("Existing account reward is recorded"),P->AwardRun(Receipt,17,{}));
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Atalanta")),FName(TEXT("Hecate"))})
    {
        TestTrue(TEXT("Build an existing three-character account"),P->SelectCharacter(Character));
        TestTrue(TEXT("Existing root purchase is stored"),P->BuyTalent(RogueProgressionTests::LevelOneRoot(P)));
        TestTrue(TEXT("Existing item protection is stored"),P->SetItemFavorite(0,true)&&P->SetItemLocked(0,true));
    }
    const FRogueItem OldRelic=P->GenerateNamedItem(R,8,TEXT("HecatesJudgment"));
    TestTrue(TEXT("Pre-wolf earned relic enters account"),P->AwardRun(FGuid::NewGuid(),0,{OldRelic}));
    TestTrue(TEXT("Existing character has a paid forge offer"),P->BeginReroll(P->FindItemIndex(OldRelic.Id),0));
    const FRoguePendingReroll Offer=P->GetPendingReroll(); const int32 PaidBank=P->Obols;
    auto* Before=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Existing version6 fixture saves"),Before)) return false;
    TestEqual(TEXT("No fourth character is eagerly added to old saves"),Before->Characters.Num(),3);
    TArray<uint8> OldBytes,LoadedBytes; UGameplayStatics::LoadDataFromSlot(OldBytes,Slot,0);
    auto* Q=URogueProgression::CreateTransientProfile(GI); Q->SaveSlot=Slot;
    if(!TestTrue(TEXT("Three-character version6 loads with expanded catalog"),Q->LoadProfile())) return false;
    TestTrue(TEXT("Load is byte-preserving, with no schema migration"),UGameplayStatics::LoadDataFromSlot(LoadedBytes,Slot,0)&&LoadedBytes==OldBytes);
    TestEqual(TEXT("Existing active hero stays active"),Q->GetActiveCharacterId(),FName(TEXT("Hecate")));
    TestEqual(TEXT("Existing bank retains its paid amount"),Q->Obols,PaidBank);
    TestEqual(TEXT("Pending transaction identity remains exact"),Q->GetPendingReroll().TransactionId,Offer.TransactionId);
    TestTrue(TEXT("Existing pending transaction still blocks new hero selection"),Q->HasAnyPendingReroll()&&!Q->SelectCharacter(TEXT("StyxWolf")));
    auto* Preview=Q->CreateCharacterView(TEXT("StyxWolf"));
    if(!TestNotNull(TEXT("Wolf is available for independent preview"),Preview)) return false;
    TestEqual(TEXT("New character preview includes shared gear plus two uncommitted sword starters"),Preview->Inventory.Num(),Q->Inventory.Num()+2);
    TestTrue(TEXT("Preview does not write the player account"),UGameplayStatics::LoadDataFromSlot(LoadedBytes,Slot,0)&&LoadedBytes==OldBytes);
    TestTrue(TEXT("Old pending choice resolves exactly once"),Q->ResolveReroll(Offer.TransactionId,false)&&!Q->ResolveReroll(Offer.TransactionId,false));
    TestEqual(TEXT("No charge to resolve retained offer"),Q->Obols,PaidBank);
    Before=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Resolved original account reloads"),Before)) return false;
    TestTrue(TEXT("Selecting the Wolf appends only his own profile"),Q->SelectCharacter(TEXT("StyxWolf")));
    auto* After=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Extended account persists"),After)) return false;
    TestEqual(TEXT("Schema uses the current compatible version"),After->Version,URogueSaveGame::CurrentVersion);
    TestEqual(TEXT("Exactly one character appended"),After->Characters.Num(),4);
    TestEqual(TEXT("Adding a hero neither spends nor grants Obols"),After->Account.Obols,Before->Account.Obols);
    for(const auto& Old:Before->Characters)
    {
        const auto* Kept=After->Characters.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==Old.CharacterId;});
        if(!TestNotNull(TEXT("Every original character remains"),Kept)) continue;
        FString A,B; FRogueCharacterSaveData::StaticStruct()->ExportText(A,&Old,nullptr,nullptr,PPF_None,nullptr);
        FRogueCharacterSaveData::StaticStruct()->ExportText(B,Kept,nullptr,nullptr,PPF_None,nullptr);
        TestEqual(TEXT("All original items, equipped IDs, talents, prices, locks and forge history stay exact"),B,A);
    }
    TestTrue(TEXT("Original account reward remains idempotent"),After->Account.RewardedRuns.Contains(Receipt)&&!Q->AwardRun(Receipt,17,{}));
    TestEqual(TEXT("Wolf sword enum appends without renumbering"),int32(ERogueWeapon::Sword),3);
    const auto* Definition=Q->GetCharacterDefinition();
    TestTrue(TEXT("Wolf has legal physical sword identity"),URogueProgression::IsCharacterDefinitionUsable(*Definition)&&Definition->PrimaryWeapon==ERogueWeapon::Sword&&!Definition->bPrimaryIsMagical);
    TestEqual(TEXT("Wolf native dodge is declarative"),Definition->DodgeAbilityId,FName(TEXT("WolfLunge")));
    TestEqual(TEXT("Wolf native signature is declarative"),Definition->SignatureAbilityId,FName(TEXT("ExilesFang")));
    TestTrue(TEXT("Wolf retains an independently owned talent catalog"),!Q->GetActiveTalentIndices().IsEmpty());
    int32 NewStarters=0;
    for(const auto& Item:Q->Inventory)if(!Before->Account.Inventory.ContainsByPredicate([&](const FRogueItem& I){return I.Id==Item.Id;}))
    {++NewStarters;TestTrue(TEXT("New starters are Common swords"),Item.Rarity==ERogueRarity::Common&&Item.WeaponType==ERogueWeapon::Sword);}
    TestEqual(TEXT("Selecting the new character adds exactly two starters to shared gear"),NewStarters,2);
    const int32 Wrong=Q->Inventory.Add(Q->GenerateNamedItem(R,6,TEXT("StyxThorn")));
    TestFalse(TEXT("Wolf cannot equip an old spear family"),Q->EquipItem(Wrong));
    const int32 Key=Q->FindTalentIndex(TEXT("StyxWolf.RiverRunner"));
    TestTrue(TEXT("River Runner has a purchasable connected path"),(RogueProgressionTests::MaximumLevel(Q),RogueProgressionTests::PrepareTalent(Q,Key)));
    const FRogueStats StatsBefore=Q->CalculateStats({});
    TestTrue(TEXT("River Runner purchases normally"),Q->BuyTalent(Key));
    const FRogueStats StatsAfter=Q->CalculateStats({});
    TestTrue(TEXT("River Runner adds its recharge bonus exactly once"),FMath::IsNearlyEqual(StatsAfter.DodgeCostMultiplier,StatsBefore.DodgeCostMultiplier-.30f,.0001f));
    TestTrue(TEXT("River Runner pays its disclosed strength tradeoff"),StatsAfter.Damage*StatsAfter.BasicAttackDamageMultiplier<StatsBefore.Damage*StatsBefore.BasicAttackDamageMultiplier);
    FRogueAffixRoll Extra; Extra.Type=ERogueAffix::ExtraProjectiles; Extra.Value=1;
    const FString EchoDescription=Q->DescribeAffix(Extra,ERogueWeapon::Sword);
    TestTrue(TEXT("Legacy extra-attack affix grants the shared Echo rule"),EchoDescription.Contains(TEXT("Basic attacks and Powers Echo once")));
    Extra.Type=ERogueAffix::Stamina;
    TestTrue(TEXT("Stamina discloses dodge recharge semantics"),Q->DescribeAffix(Extra,ERogueWeapon::Sword).Contains(TEXT("dodge recharge")));
    const int32 Sweep=Q->FindTalentIndex(TEXT("StyxWolf.LonePredator"));
    TestTrue(TEXT("Existing stable sweep key has a legal second-key path"),RogueProgressionTests::BuyPath(Q,Sweep));
    const int32 Investment=Q->GetRespecRefund(),FinalBank=Q->Obols;
    const float Reach=Q->CalculateStats({}).PrimaryAttackRangeMultiplier;
    const FGuid WolfWeapon=Q->Equipped[0];
    auto* Reload=URogueProgression::CreateTransientProfile(GI); Reload->SaveSlot=Slot;
    TestTrue(TEXT("Wolf identity, sword and purchased tree survive reload"),Reload->LoadProfile()&&Reload->GetActiveCharacterId()==TEXT("StyxWolf")&&Reload->Equipped[0]==WolfWeapon&&Reload->HasTalent(TEXT("StyxWolf.RiverRunner")));
    TestEqual(TEXT("Reload does not duplicate starters"),Reload->Inventory.Num(),Q->Inventory.Num());
    TestTrue(TEXT("Stable pre-Pan keystone identity survives with its new effect"),Reload->HasTalent(TEXT("StyxWolf.LonePredator"))&&FMath::IsNearlyEqual(Reload->CalculateStats({}).PrimaryAttackRangeMultiplier,Reach,.0001f));
    TestEqual(TEXT("Retained range build keeps its exact paid investment"),Reload->GetRespecRefund(),Investment);
    TestEqual(TEXT("Retained range build keeps all remaining currency"),Reload->Obols,FinalBank);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueConvertedMeleeCraftingTest,"ProjectRogue.Progression.MeleeForgeOffersChangeTheirEffect",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueConvertedMeleeCraftingTest::RunTest(const FString& Parameters)
{
    using A=ERogueAffix;
    auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    const auto AddItem=[&](FName Base,ERogueSlot Slot,ERogueWeapon Weapon,A Affix)
    {
        FRogueItem Item=RogueProgressionTests::Item(Base,Slot,Weapon,Affix,Affix==A::Pierce?1.f:6.f,A::CritChance,2.f);
        Item.ItemLevel=1;
        return P->Inventory.Add(Item);
    };
    const int32 Spear=AddItem(TEXT("HopliteSpear"),ERogueSlot::Weapon,ERogueWeapon::Spear,A::Strength);
    const int32 Sword=AddItem(TEXT("ExilesSword"),ERogueSlot::Weapon,ERogueWeapon::Sword,A::Strength);
    const int32 Bow=AddItem(TEXT("HuntingBow"),ERogueSlot::Weapon,ERogueWeapon::Bow,A::Strength);
    const int32 Gloves=AddItem(TEXT("BronzeGauntlets"),ERogueSlot::Gloves,ERogueWeapon::Spear,A::Strength);
    const auto OffersPierce=[&](int32 Index){return P->GetRerollOptions(Index,0).ContainsByPredicate([](const FRogueRerollOption& O){return O.Type==A::Pierce;});};
    TestFalse(TEXT("Spear pool omits a fixed pierce roll identical to its damage bonus"),OffersPierce(Spear));
    TestFalse(TEXT("Sword pool omits that same ineffective paid outcome"),OffersPierce(Sword));
    TestTrue(TEXT("Bow keeps the mechanically distinct ranged pierce outcome"),OffersPierce(Bow));
    TestTrue(TEXT("Shared gloves retain pierce for ranged character transfers"),OffersPierce(Gloves));
    P->SelectCharacter(TEXT("StyxWolf"));
    const int32 Index=AddItem(TEXT("ExilesSword"),ERogueSlot::Weapon,ERogueWeapon::Sword,A::Pierce);
    if(!TestTrue(TEXT("Legacy pierce sword still equips without rewriting its saved affix"),P->EquipItem(Index)))return false;
    P->Obols=10000000;
    int32 DamageOffers=0; bool bCheckedAcceptedDamage=false;
    const auto BasicDamage=[&](){const FRogueStats Stats=P->CalculateStats({});return Stats.Damage*Stats.BasicAttackDamageMultiplier;};
    const float OriginalDamage=BasicDamage();
    for(int32 Attempt=0;Attempt<384;++Attempt)
    {
        if(!TestTrue(TEXT("Normal paid forge produces a proposal"),P->BeginReroll(Index,0)))return false;
        const FRoguePendingReroll Offer=P->GetPendingReroll();
        const bool bDamage=Offer.NewRoll.Type==A::Strength;
        if(bDamage)
        {
            ++DamageOffers;
            TestTrue(TEXT("A different raw damage modifier cannot repeat the old six-percent benefit"),Offer.NewRoll.Value!=6.f);
        }
        const bool Accept=bDamage&&!bCheckedAcceptedDamage;
        if(!TestTrue(TEXT("The actual transaction resolves once"),P->ResolveReroll(Offer.TransactionId,Accept)))return false;
        if(Accept)
        {
            TestFalse(TEXT("Accepting the replacement changes actual equipped attack damage"),FMath::IsNearlyEqual(BasicDamage(),OriginalDamage));
            bCheckedAcceptedDamage=true;
            // Restore this isolated fixture's old roll for the next paid offer.
            P->Inventory[Index].Affixes[0]=Offer.OldRoll;
        }
    }
    TestTrue(TEXT("Variable-range damage outcomes remain available and were exercised"),DamageOffers>0&&bCheckedAcceptedDamage);
    TestEqual(TEXT("Keeping later outcomes preserves the original persisted affix kind"),P->Inventory[Index].Affixes[0].Type,A::Pierce);
    return true;
}

#endif
