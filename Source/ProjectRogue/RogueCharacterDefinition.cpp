#include "RogueCharacterDefinition.h"
#include "RogueProgression.h"
#include "RogueWeaponBalance.h"

URogueCharacterDefinition::URogueCharacterDefinition()
{
    DisplayName = FText::FromString(TEXT("Fallen Hoplite"));
    Description = FText::FromString(TEXT("A bronze-clad warrior seeking a path out of the Underworld. Innate Life regeneration +0.5 per second."));
    BaseStats.BasicAttackDamageMultiplier = .56f;
    const auto Add = [this](FName Base, const TCHAR* Name, bool bEquip)
    {
        FRogueStartingEquipment Entry;
        Entry.BaseId = Base; Entry.Name = Name; Entry.bEquip = bEquip;
        StartingEquipment.Add(Entry);
    };
    Add(TEXT("HopliteSpear"), TEXT("Weathered Hoplite Spear"), true);
    Add(TEXT("AshSpear"), TEXT("Training Ash Spear"), false);
}

bool URogueCharacterDefinition::IsDefinitionValid() const
{
    if (CharacterId.IsNone() || DisplayName.IsEmpty() || SpriteName.IsNone() || AnimationProfileId.IsNone() ||
        !FMath::IsFinite(VisualWidth) || !FMath::IsFinite(VisualHeight) || VisualWidth < 16 || VisualHeight < 16 ||
        VisualWidth > 300 || VisualHeight > 300 || StartingEquipment.IsEmpty()) { return false; }
    const float Values[] = { BaseStats.MaxHealth, BaseStats.HealthRegenerationPerSecond, BaseStats.MaxStamina, BaseStats.MoveSpeed, BaseStats.Damage,
        BaseStats.BasicAttackDamageMultiplier, BaseStats.AttackInterval, BaseStats.CritChance, BaseStats.CritMultiplier, BaseStats.AreaMultiplier,
        BaseStats.CooldownMultiplier, BaseStats.ExecuteDamageMultiplier, BaseStats.KillHeal, BaseStats.DodgeHeal,
        BaseStats.DodgeCostMultiplier, BaseStats.ExperienceMultiplier, BaseStats.PickupRadiusMultiplier,
        BaseStats.HealthPickupMultiplier, BaseStats.MagnetDropMultiplier, BaseStats.ChainRange,
        BaseStats.ChainDamageRetention, BaseStats.SummonDamageMultiplier, BaseStats.SummonAttackSpeedMultiplier,
        BaseStats.SummonDurationMultiplier, BaseStats.SummonHealthMultiplier, BaseStats.PrimaryAttackRangeMultiplier };
    for (float Value : Values) { if (!FMath::IsFinite(Value) || Value < 0.f) { return false; } }
    if (BaseStats.MaxHealth < 25 || BaseStats.MaxStamina < 35 || BaseStats.MoveSpeed < 50 || BaseStats.Damage <= 0 ||
        BaseStats.BasicAttackDamageMultiplier <= 0 ||
        BaseStats.AttackInterval < RogueWeaponBalance::TechnicalIntervalSafeguard || BaseStats.CritChance > .75f || BaseStats.CritMultiplier < 1 ||
        BaseStats.ProjectileCount < 1 || BaseStats.ProjectileCount > 8 || BaseStats.Pierce < 0 || BaseStats.Pierce > 6 ||
        BaseStats.AreaMultiplier <= 0 || BaseStats.CooldownMultiplier <= 0 || BaseStats.DodgeCostMultiplier <= 0 ||
        BaseStats.ExperienceMultiplier <= 0 || BaseStats.PickupRadiusMultiplier <= 0 || BaseStats.HealthPickupMultiplier <= 0 ||
        BaseStats.MagnetDropMultiplier <= 0 || BaseStats.ChainCount < 0 || BaseStats.ChainCount > 8 ||
        BaseStats.ChainRange < 50 || BaseStats.ChainRange > 900 || BaseStats.ChainDamageRetention > 1 ||
        BaseStats.SummonCapacityBonus < 0 ||
        BaseStats.SummonDamageMultiplier <= 0 || BaseStats.SummonAttackSpeedMultiplier <= 0 ||
        BaseStats.SummonDurationMultiplier <= 0 || BaseStats.SummonHealthMultiplier <= 0 ||
        BaseStats.PrimaryAttackRangeMultiplier < .25f || BaseStats.PrimaryAttackRangeMultiplier > 5.f ||
        static_cast<uint8>(PrimaryWeapon) > static_cast<uint8>(ERogueWeapon::Sword)) { return false; }
    for (const FRogueStartingEquipment& Entry : StartingEquipment)
    {
        if (Entry.BaseId.IsNone() || Entry.Name.IsEmpty() || Entry.Name.Len() > 128) { return false; }
    }
    return true;
}

URogueHecateDefinition::URogueHecateDefinition()
{
    CharacterId = TEXT("Hecate"); DisplayName = FText::FromString(TEXT("Hecate"));
    Description = FText::FromString(TEXT("A witch of the crossroads. Magic attacks; every fourth volley releases an 80% power hex burst that slows by 25% for 2 seconds. Dodge blinks 300 units. Lower health, greater stamina and area."));
    SpriteName = AnimationProfileId = TEXT("Hecate"); bPrimaryIsMagical = true;
    PrimaryWeapon = ERogueWeapon::Staff;
    DodgeAbilityId = TEXT("Blink"); SignatureAbilityId = TEXT("HexPulse");
    BaseStats.MaxHealth = 80.f; BaseStats.MaxStamina = 110.f; BaseStats.AreaMultiplier = 1.15f;
    StartingEquipment.Reset();
    FRogueStartingEquipment Staff; Staff.BaseId = TEXT("OracleStaff"); Staff.Name = TEXT("Crossroads Initiate's Staff"); Staff.bEquip = true;
    StartingEquipment.Add(Staff);
    FRogueStartingEquipment Stone; Stone.BaseId = TEXT("StoneStaff"); Stone.Name = TEXT("Unlit Crossroads Staff"); StartingEquipment.Add(Stone);
}

URogueAtalantaDefinition::URogueAtalantaDefinition()
{
    CharacterId = TEXT("Atalanta"); DisplayName = FText::FromString(TEXT("Atalanta"));
    Description = FText::FromString(TEXT("A swift huntress wielding bows. Every third volley gains one chain jump. Swift Step moves faster during a dodge. Routes develop chaining, precision and mobile archery."));
    SpriteName = AnimationProfileId = TEXT("Atalanta"); PrimaryWeapon = ERogueWeapon::Bow;
    DodgeAbilityId = TEXT("SwiftStep"); SignatureAbilityId = TEXT("Windborne");
    BaseStats.MaxHealth = 90.f; BaseStats.MoveSpeed = 460.f;
    StartingEquipment.Reset();
    FRogueStartingEquipment Bow; Bow.BaseId = TEXT("HuntingBow"); Bow.Name = TEXT("Arcadian Hunting Bow"); Bow.bEquip = true;
    StartingEquipment.Add(Bow);
    FRogueStartingEquipment Cretan; Cretan.BaseId = TEXT("CretanBow"); Cretan.Name = TEXT("Training Cretan Bow"); StartingEquipment.Add(Cretan);
}

URogueStyxWolfDefinition::URogueStyxWolfDefinition()
{
    CharacterId = TEXT("StyxWolf"); DisplayName = FText::FromString(TEXT("Keiana"));
    Description = FText::FromString(TEXT("An exiled wolf-warrior with a sweeping sword. Every fourth sword strike deals 40% more damage. Wolf Lunge dodges 10% faster with the same charge budget. Routes develop close combat, pursuit and survival."));
    SpriteName = AnimationProfileId = TEXT("StyxWolf"); PrimaryWeapon = ERogueWeapon::Sword;
    DodgeAbilityId = TEXT("WolfLunge"); SignatureAbilityId = TEXT("ExilesFang");
    BaseStats.MaxHealth = 110.f; BaseStats.MaxStamina = 100.f; BaseStats.MoveSpeed = 440.f;
    VisualWidth = VisualHeight = 116.f;
    StartingEquipment.Reset();
    FRogueStartingEquipment Sword; Sword.BaseId = TEXT("ExilesSword"); Sword.Name = TEXT("The Exile's Weathered Sword"); Sword.bEquip = true;
    StartingEquipment.Add(Sword);
    FRogueStartingEquipment River; River.BaseId = TEXT("RiversteelSword"); River.Name = TEXT("Training Riversteel Sword"); StartingEquipment.Add(River);
}

TArray<const URogueCharacterDefinition*> URogueCharacterConfiguration::GetDefinitions()
{
    TArray<const URogueCharacterDefinition*> Result;
    // A configured asset may customize the current identity by using its stable ID.
    for (const auto& Reference : GetDefault<URogueCharacterConfiguration>()->CharacterDefinitions)
    {
        const URogueCharacterDefinition* Definition = Reference.LoadSynchronous();
        if (Definition && URogueProgression::IsCharacterDefinitionUsable(*Definition) && !Result.ContainsByPredicate([Definition](const URogueCharacterDefinition* Other)
            { return Other->CharacterId == Definition->CharacterId; })) { Result.Add(Definition); }
    }
    const URogueCharacterDefinition* Hoplite = GetDefault<URogueCharacterDefinition>();
    if (!Result.ContainsByPredicate([Hoplite](const URogueCharacterDefinition* Other) { return Other->CharacterId == Hoplite->CharacterId; })) { Result.Add(Hoplite); }
    const URogueCharacterDefinition* Hecate = GetDefault<URogueHecateDefinition>();
    if (!Result.ContainsByPredicate([Hecate](const URogueCharacterDefinition* Other) { return Other->CharacterId == Hecate->CharacterId; })) { Result.Add(Hecate); }
    const URogueCharacterDefinition* Atalanta = GetDefault<URogueAtalantaDefinition>();
    if (!Result.ContainsByPredicate([Atalanta](const URogueCharacterDefinition* Other) { return Other->CharacterId == Atalanta->CharacterId; })) { Result.Add(Atalanta); }
    const URogueCharacterDefinition* Wolf = GetDefault<URogueStyxWolfDefinition>();
    if (!Result.ContainsByPredicate([Wolf](const URogueCharacterDefinition* Other) { return Other->CharacterId == Wolf->CharacterId; })) { Result.Add(Wolf); }
    return Result;
}

const URogueCharacterDefinition* URogueCharacterConfiguration::FindDefinition(FName Id)
{
    for (const URogueCharacterDefinition* Definition : GetDefinitions()) { if (Definition->CharacterId == Id) { return Definition; } }
    return nullptr;
}

const URogueCharacterDefinition* URogueCharacterConfiguration::GetDefaultDefinition()
{
    if (const URogueCharacterDefinition* Configured = FindDefinition(GetDefault<URogueCharacterConfiguration>()->DefaultCharacterId)) { return Configured; }
    return GetDefault<URogueCharacterDefinition>();
}
