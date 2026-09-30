#include "RogueProgression.h"

namespace RogueTalents
{
    using A = ERogueAffix;
    using E = ERogueTalentEffect;

    FRogueTalentModifier S(A Stat, float Value)
    { FRogueTalentModifier M; M.Stat = Stat; M.Value = Value; return M; }
    FRogueTalentModifier U(E Effect, float Value)
    { FRogueTalentModifier M; M.Effect = Effect; M.Value = Value; return M; }

    FString Describe(const FRogueTalentModifier& M, FName Character)
    {
        const float V = M.Value;
        switch (M.Effect)
        {
        case E::Stat:
        {
            FRogueAffixRoll Roll; Roll.Type = M.Stat; Roll.Value = V;
            const ERogueWeapon Weapon = Character == TEXT("FallenHoplite") ? ERogueWeapon::Spear :
                Character == TEXT("StyxWolf") ? ERogueWeapon::Sword : Character == TEXT("Hecate") ? ERogueWeapon::Staff : ERogueWeapon::Bow;
            return URogueProgression::DescribeAffix(Roll, Weapon);
        }
        case E::ExecuteDamage: return FString::Printf(TEXT("Deal %.0f%% more direct damage to enemies below 35%% health"), V * 100);
        case E::KillHeal: return FString::Printf(TEXT("Kills restore +%s Life (shared 8s cooldown; combined maximum +0.5 Life)"), *FString::SanitizeFloat(V * FRogueStats::CombatHealingFactor, 0));
        case E::DodgeHeal: return FString::Printf(TEXT("Dodging restores +%s Life (shared 12s cooldown; combined maximum +0.5 Life)"), *FString::SanitizeFloat(V * FRogueStats::CombatHealingFactor, 0));
        case E::DodgeCost: return FString::Printf(TEXT("Dodge recharge bonus +%.0f%%"), (1 - V) * 100);
        case E::Experience: return FString::Printf(TEXT("XP from pickups +%.0f%%"), V * 100);
        case E::PickupRadius: return FString::Printf(TEXT("Pickup range +%.0f%%"), V * 100);
        case E::HealthPickup: return FString::Printf(TEXT("Hearts heal %.0f%% more"), V * 100);
        case E::WeaponBleed: return FString::Printf(TEXT("Basic attacks cause bleeding for 3s: %.0f%% basic attack damage per second"), V*100);
        case E::WeaponVsBleeding: return FString::Printf(TEXT("Basic attacks deal +%.0f%% damage to bleeding enemies"), V*100);
        case E::WeaponVsControlled: return FString::Printf(TEXT("Basic attacks deal +%.0f%% damage to slowed or cursed enemies"), V*100);
        case E::DodgeAttackDamage: return FString::Printf(TEXT("After dodging, basic attack damage +%.0f%% for 3s"), V*100);
        case E::FinisherDamage: return FString::Printf(TEXT("Every third basic attack deals +%.0f%% damage"), V*100);
        case E::IndependentPowerDamage: return FString::Printf(TEXT("Independent powers deal +%.0f%% damage"), V*100);
        case E::MeleeEcho:
        {
            const TCHAR* Attack = Character == TEXT("FallenHoplite") ? TEXT("Spear attacks") :
                Character == TEXT("StyxWolf") ? TEXT("Sword attacks") : Character == TEXT("Hecate") ? TEXT("Staff Bolts") : TEXT("Arrows");
            return FString::Printf(TEXT("%s Echo once at 50%% damage\nEcho damage +%.0f%% (50%% → %.0f%%)"), Attack, V, 50.f + V);
        }
        case E::SummonEcho: return TEXT("Summon attacks Echo once at 50% damage");
        case E::EchoDamage: return FString::Printf(TEXT("Echo damage +%.0f%% (50%% → %.0f%%)"), V, 50.f + V);
        case E::PowerEcho: return FString::Printf(TEXT("Your Powers Echo once at 50%% damage\nEcho damage +%.0f%% (50%% → %.0f%%)"), V, 50.f + V);
        case E::WeaponSlow: return FString::Printf(TEXT("Basic attacks slow enemies by %.0f%% for 2s"), V*100);
        case E::MagnetDrop: return FString::Printf(TEXT("Magnet drops are %.0f%% more likely"), V * 100);
        default: return FString();
        }
    }
}

const TArray<FRogueTalentDefinition>& URogueProgression::GetTalents()
{
    using namespace RogueTalents;
    static const TArray<FRogueTalentDefinition> Definitions = []
    {
        TArray<FRogueTalentDefinition> T;
        T.Reserve(240);
        FName Character;
        int32 CharacterStart = 0;
        FString Route;
        const auto StartCharacter = [&](FName Id) { Character = Id; CharacterStart = T.Num(); };
        const auto StartRoute = [&](const TCHAR* Name) { Route = Name; };
        const auto Add = [&](const TCHAR* Id, const TCHAR* Name, TArray<FRogueTalentModifier> Mods, const TCHAR* KeystoneText = nullptr)
        {
            FRogueTalentDefinition D;
            D.Id = Id; D.Name = Name; D.CharacterId = Character; D.Branch = Route;
            D.Modifiers = MoveTemp(Mods); D.bKeystone = KeystoneText != nullptr;
            D.Cost = 0;
            D.IconIndex = T.Num() - CharacterStart;
            if (KeystoneText) { D.Description = KeystoneText; D.ExclusiveGroup = FName(*(Character.ToString() + TEXT(".") + Route + TEXT(".Oath"))); }
            else
            {
                TArray<FString> Descriptions;
                for (const auto& M : D.Modifiers) { Descriptions.Add(Describe(M, Character)); }
                D.Description = FString::Join(Descriptions, TEXT("\n"));
            }
            T.Add(MoveTemp(D));
        };

        StartCharacter(TEXT("FallenHoplite"));
        StartRoute(TEXT("Piercing Valor"));
        Add(TEXT("Hoplite.BronzeDiscipline"), TEXT("Bronze Discipline"), {S(A::Strength,5)});
        Add(TEXT("Hoplite.PointFirst"), TEXT("Point First"), {S(A::AttackSpeed,5)});
        Add(TEXT("Hoplite.EagleSight"), TEXT("Eagle Sight"), {S(A::CritChance,2)});
        Add(TEXT("Hoplite.AshShaft"), TEXT("Ash Shaft"), {S(A::Strength,6)});
        Add(TEXT("Hoplite.MeasuredForce"), TEXT("Measured Force"), {S(A::CritDamage,12)});
        Add(TEXT("Hoplite.SoldiersGeometry"), TEXT("Soldier's Geometry"), {S(A::Area,8),S(A::Strength,3)});
        Add(TEXT("Hoplite.Drillmaster"), TEXT("Drillmaster"), {S(A::AttackSpeed,6)});
        Add(TEXT("Hoplite.OpeningWound"), TEXT("Opening Wound"), {U(E::ExecuteDamage,.12f)});
        Add(TEXT("Hoplite.SecondRank"), TEXT("Second Rank"), {S(A::ExtraProjectiles,1)});
        Add(TEXT("Hoplite.BronzeHorizon"), TEXT("Bronze Horizon"), {S(A::PrimaryAttackRange,12),S(A::AttackSpeed,4)});
        Add(TEXT("Hoplite.VeteransGrip"), TEXT("Veteran's Grip"), {S(A::Strength,8)});
        Add(TEXT("Hoplite.SeamFinder"), TEXT("Seam Finder"), {S(A::CritChance,3)});
        Add(TEXT("Hoplite.ThroughTheRanks"), TEXT("Through the Ranks"), {S(A::Strength,6)});
        Add(TEXT("Hoplite.DecisiveThrust"), TEXT("Decisive Thrust"), {S(A::CritDamage,15)});
        Add(TEXT("Hoplite.EfficientMotion"), TEXT("Efficient Motion"), {S(A::AttackSpeed,4),S(A::Stamina,8)});
        Add(TEXT("Hoplite.BattlefieldReading"), TEXT("Battlefield Reading"), {U(E::Experience,.08f),U(E::PickupRadius,.1f)});
        Add(TEXT("Hoplite.SpearheadOath"), TEXT("Spearhead Oath"), {S(A::Strength,10),U(E::ExecuteDamage,.08f)});
        Add(TEXT("Hoplite.UnbrokenRhythm"), TEXT("Unbroken Rhythm"), {S(A::AttackSpeed,8),S(A::Cooldown,3)});
        Add(TEXT("Hoplite.PiercingJudgment"), TEXT("Piercing Judgment"), {U(E::RuntimeKeystone,1)}, TEXT("Every fifth spear attack:\n+50% damage and +25% basic attack range."));
        Add(TEXT("Hoplite.BloodHarvest"), TEXT("Blood Harvest"), {U(E::RuntimeKeystone,1)}, TEXT("Killing a bleeding enemy adds +0.1 Life to kill recovery (shared 8s cooldown; combined maximum +0.5 Life).\nBleed damage +25%."));

        StartRoute(TEXT("Unbroken Phalanx"));
        Add(TEXT("Hoplite.ShieldBearing"), TEXT("Shield Bearing"), {S(A::MaxHealth,14)});
        Add(TEXT("Hoplite.DeepBreath"), TEXT("Deep Breath"), {S(A::Stamina,12)});
        Add(TEXT("Hoplite.HardenedLinen"), TEXT("Hardened Linen"), {S(A::MaxHealth,16)});
        Add(TEXT("Hoplite.MeasuredRetreat"), TEXT("Measured Retreat"), {U(E::DodgeCost,.94f)});
        Add(TEXT("Hoplite.CampPhysician"), TEXT("Camp Physician"), {U(E::HealthPickup,.15f)});
        Add(TEXT("Hoplite.HoldFormation"), TEXT("Hold Formation"), {S(A::MaxHealth,12),S(A::Stamina,8)});
        Add(TEXT("Hoplite.ReadyGuard"), TEXT("Ready Guard"), {S(A::Cooldown,4)});
        Add(TEXT("Hoplite.SecondWind"), TEXT("Second Wind"), {U(E::DodgeHeal,.1f)});
        Add(TEXT("Hoplite.BronzeGreaveDrill"), TEXT("Bronze Greave Drill"), {S(A::MoveSpeed,2)});
        Add(TEXT("Hoplite.AmbrosialRation"), TEXT("Ambrosial Ration"), {U(E::HealthPickup,.15f),U(E::PickupRadius,.08f)});
        Add(TEXT("Hoplite.SharedResolve"), TEXT("Shared Resolve"), {S(A::MaxHealth,20)});
        Add(TEXT("Hoplite.FootworkMemory"), TEXT("Footwork Memory"), {U(E::DodgeCost,.94f),S(A::Stamina,8)});
        Add(TEXT("Hoplite.ScarsOfStyx"), TEXT("Scars of Styx"), {U(E::KillHeal,.1f)});
        Add(TEXT("Hoplite.BracedRecovery"), TEXT("Braced Recovery"), {S(A::Cooldown,5)});
        Add(TEXT("Hoplite.IronLungs"), TEXT("Iron Lungs"), {S(A::Stamina,18)});
        Add(TEXT("Hoplite.VeteransShelter"), TEXT("Veteran's Shelter"), {S(A::MaxHealth,18),S(A::Strength,5)});
        Add(TEXT("Hoplite.PatientDefiance"), TEXT("Patient Defiance"), {U(E::DodgeHeal,.2f)});
        Add(TEXT("Hoplite.StandTogether"), TEXT("Stand Together"), {S(A::MaxHealth,24),U(E::HealthPickup,.1f)});
        Add(TEXT("Hoplite.Counterthrust"), TEXT("Counterthrust"), {U(E::RuntimeKeystone,1)}, TEXT("Your next basic attack within 3s after dodging deals 70% more damage."));
        Add(TEXT("Hoplite.PhalanxOfTheFallen"), TEXT("Phalanx of the Fallen"), {U(E::RuntimeKeystone,1)}, TEXT("Dodging grants a 25-health shield for 3s.\nDodging again refreshes it."));

        StartRoute(TEXT("Crimson Legacy"));
        Add(TEXT("Hoplite.RedResolve"), TEXT("Red Resolve"), {S(A::Strength,5)});
        Add(TEXT("Hoplite.HungryEdge"), TEXT("Hungry Edge"), {U(E::KillHeal,.1f)});
        Add(TEXT("Hoplite.WarCry"), TEXT("War Cry"), {S(A::Area,8)});
        Add(TEXT("Hoplite.CopperTribute"), TEXT("Copper Tribute"), {S(A::Strength,7)});
        Add(TEXT("Hoplite.PursuitOfShades"), TEXT("Pursuit of Shades"), {S(A::MoveSpeed,2)});
        Add(TEXT("Hoplite.RedLessons"), TEXT("Red Lessons"), {U(E::Experience,.08f)});
        Add(TEXT("Hoplite.MortalPressure"), TEXT("Mortal Pressure"), {U(E::ExecuteDamage,.12f)});
        Add(TEXT("Hoplite.BattleTempo"), TEXT("Battle Tempo"), {S(A::AttackSpeed,5)});
        Add(TEXT("Hoplite.VictorsBreath"), TEXT("Victor's Breath"), {U(E::KillHeal,.1f),S(A::Stamina,8)});
        Add(TEXT("Hoplite.RiverSpoils"), TEXT("River Spoils"), {U(E::PickupRadius,.12f)});
        Add(TEXT("Hoplite.HemorrhagicForce"), TEXT("Hemorrhagic Force"), {S(A::Strength,9)});
        Add(TEXT("Hoplite.SanguineReach"), TEXT("Sanguine Reach"), {S(A::Area,10)});
        Add(TEXT("Hoplite.LastCut"), TEXT("Last Cut"), {U(E::ExecuteDamage,.15f)});
        Add(TEXT("Hoplite.BloodAndBronze"), TEXT("Blood and Bronze"), {S(A::Strength,5),S(A::MaxHealth,12)});
        Add(TEXT("Hoplite.RelentlessAdvance"), TEXT("Relentless Advance"), {S(A::AttackSpeed,7)});
        Add(TEXT("Hoplite.VictoryLibation"), TEXT("Victory Libation"), {U(E::HealthPickup,.2f),U(E::MagnetDrop,.15f)});
        Add(TEXT("Hoplite.PyreOfHeroes"), TEXT("Pyre of Heroes"), {S(A::Strength,10),S(A::CritDamage,10)});
        Add(TEXT("Hoplite.BattlefieldReaping"), TEXT("Battlefield Reaping"), {S(A::Area,12),U(E::KillHeal,.1f)});
        Add(TEXT("Hoplite.AchillesWager"), TEXT("Achilles' Wager"), {U(E::RuntimeKeystone,1)}, TEXT("Below 35% health:\nBasic attacks deal 40% more damage, but you take 20% more damage."));
        Add(TEXT("Hoplite.CrimsonTide"), TEXT("Crimson Tide"), {U(E::RuntimeKeystone,1)}, TEXT("Every sixth basic attack: blood burst (200 radius).\n70% basic attack damage, plus 20% per second as bleeding for 3s."));

        StartCharacter(TEXT("Hecate"));
        StartRoute(TEXT("Crossroads Sorcery"));
        Add(TEXT("Hecate.FirstFlame"), TEXT("First Flame"), {S(A::Strength,5)});
        Add(TEXT("Hecate.CinderCadence"), TEXT("Cinder Cadence"), {S(A::AttackSpeed,5)});
        Add(TEXT("Hecate.ChalkCircle"), TEXT("Chalk Circle"), {S(A::Area,8)});
        Add(TEXT("Hecate.SplitEmber"), TEXT("Split Ember"), {S(A::ExtraProjectiles,1)});
        Add(TEXT("Hecate.ArcaneFocus"), TEXT("Arcane Focus"), {S(A::CritChance,2)});
        Add(TEXT("Hecate.ThreeWayStudy"), TEXT("Three-Way Study"), {U(E::Experience,.08f)});
        Add(TEXT("Hecate.SearingScript"), TEXT("Searing Script"), {S(A::Strength,8)});
        Add(TEXT("Hecate.SigilTiming"), TEXT("Sigil Timing"), {S(A::Cooldown,4)});
        Add(TEXT("Hecate.CrackedObelisk"), TEXT("Cracked Obelisk"), {S(A::Pierce,1)});
        Add(TEXT("Hecate.CinderHalo"), TEXT("Cinder Halo"), {S(A::Area,10)});
        Add(TEXT("Hecate.RitualMomentum"), TEXT("Ritual Momentum"), {S(A::AttackSpeed,6)});
        Add(TEXT("Hecate.SearingInsight"), TEXT("Searing Insight"), {S(A::CritDamage,15)});
        Add(TEXT("Hecate.MoonlitReserve"), TEXT("Moonlit Reserve"), {S(A::Stamina,14)});
        Add(TEXT("Hecate.DoubleIncantation"), TEXT("Double Incantation"), {S(A::ExtraProjectiles,1)});
        Add(TEXT("Hecate.WideCrossroads"), TEXT("Wide Crossroads"), {S(A::Area,12)});
        Add(TEXT("Hecate.AncientArithmetic"), TEXT("Ancient Arithmetic"), {S(A::Strength,5),S(A::Cooldown,3)});
        Add(TEXT("Hecate.ForkedDestiny"), TEXT("Forked Destiny"), {S(A::AttackSpeed,7),S(A::CritChance,2)});
        Add(TEXT("Hecate.EmberCrown"), TEXT("Ember Crown"), {S(A::Strength,10),S(A::Area,8)});
        Add(TEXT("Hecate.TwinRoads"), TEXT("Twin Roads"), {U(E::RuntimeKeystone,1)}, TEXT("Every fourth staff attack fires up to 2 extra bolts."));
        Add(TEXT("Hecate.CrossroadsFlame"), TEXT("Crossroads Flame"), {U(E::RuntimeKeystone,1)}, TEXT("Blink creates a magic burst where you land.\n80% basic attack damage; 180 radius."));

        StartRoute(TEXT("Curses and Offerings"));
        Add(TEXT("Hecate.WhisperedName"), TEXT("Whispered Name"), {S(A::Cooldown,3)});
        Add(TEXT("Hecate.AshenMark"), TEXT("Ashen Mark"), {S(A::Strength,6)});
        Add(TEXT("Hecate.QuietOffering"), TEXT("Quiet Offering"), {U(E::HealthPickup,.15f)});
        Add(TEXT("Hecate.LastWord"), TEXT("Last Word"), {U(E::ExecuteDamage,.12f)});
        Add(TEXT("Hecate.WitchsBreath"), TEXT("Witch's Breath"), {S(A::MaxHealth,12)});
        Add(TEXT("Hecate.SoulCartography"), TEXT("Soul Cartography"), {U(E::PickupRadius,.12f)});
        Add(TEXT("Hecate.Unraveling"), TEXT("Unraveling"), {S(A::CritDamage,12)});
        Add(TEXT("Hecate.BlackSalt"), TEXT("Black Salt"), {U(E::DodgeHeal,.1f)});
        Add(TEXT("Hecate.EchoingOmen"), TEXT("Echoing Omen"), {S(A::ChainCount,1)});
        Add(TEXT("Hecate.RiverVeil"), TEXT("River Veil"), {U(E::DodgeCost,.94f),S(A::Stamina,8)});
        Add(TEXT("Hecate.NamesOfTheDead"), TEXT("Names of the Dead"), {S(A::Strength,8)});
        Add(TEXT("Hecate.GraveCertainty"), TEXT("Grave Certainty"), {U(E::ExecuteDamage,.15f)});
        Add(TEXT("Hecate.CupOfNight"), TEXT("Cup of Night"), {U(E::KillHeal,.1f)});
        Add(TEXT("Hecate.LingeringMalediction"), TEXT("Lingering Malediction"), {S(A::Cooldown,5)});
        Add(TEXT("Hecate.KindledMercy"), TEXT("Kindled Mercy"), {U(E::HealthPickup,.2f)});
        Add(TEXT("Hecate.ThresholdBargain"), TEXT("Threshold Bargain"), {U(E::Experience,.1f),U(E::MagnetDrop,.15f)});
        Add(TEXT("Hecate.SovereignGlyph"), TEXT("Sovereign Glyph"), {S(A::Strength,10),S(A::Area,8)});
        Add(TEXT("Hecate.SoulTithe"), TEXT("Soul Tithe"), {S(A::MaxHealth,18),U(E::KillHeal,.1f)});
        Add(TEXT("Hecate.HexDominion"), TEXT("Hex Dominion"), {U(E::RuntimeKeystone,1)}, TEXT("Basic attacks curse enemies for 4s.\nCursed enemies take 20% more damage. Does not stack."));
        Add(TEXT("Hecate.SoulConduit"), TEXT("Soul Conduit"), {U(E::RuntimeKeystone,1)}, TEXT("Killing a cursed enemy adds +0.1 Life to kill recovery (shared 8s cooldown; combined maximum +0.5 Life)."));

        StartRoute(TEXT("Procession of Spirits"));
        Add(TEXT("Hecate.FirstPact"), TEXT("First Pact"), {S(A::SummonDamage,5)});
        Add(TEXT("Hecate.RestlessServants"), TEXT("Restless Servants"), {S(A::SummonAttackSpeed,4)});
        Add(TEXT("Hecate.BoundLantern"), TEXT("Bound Lantern"), {S(A::SummonDuration,12)});
        Add(TEXT("Hecate.CovenCircle"), TEXT("Coven Circle"), {S(A::SummonCapacity,1)});
        Add(TEXT("Hecate.EctoplasmicWeave"), TEXT("Ectoplasmic Weave"), {S(A::SummonHealth,18)});
        Add(TEXT("Hecate.SharedRites"), TEXT("Shared Rites"), {S(A::SummonDamage,4),S(A::Strength,3)});
        Add(TEXT("Hecate.SpiritDrill"), TEXT("Spirit Drill"), {S(A::SummonAttackSpeed,4)});
        Add(TEXT("Hecate.LongVigil"), TEXT("Long Vigil"), {S(A::SummonDuration,15)});
        Add(TEXT("Hecate.WraithFangs"), TEXT("Wraith Fangs"), {S(A::SummonDamage,6)});
        Add(TEXT("Hecate.AncestralShell"), TEXT("Ancestral Shell"), {S(A::SummonHealth,20)});
        Add(TEXT("Hecate.UnseenLegion"), TEXT("Unseen Legion"), {S(A::SummonCapacity,1)});
        Add(TEXT("Hecate.BellOfCommand"), TEXT("Bell of Command"), {S(A::SummonAttackSpeed,5)});
        Add(TEXT("Hecate.SoulStitching"), TEXT("Soul Stitching"), {S(A::SummonHealth,22)});
        Add(TEXT("Hecate.CaptainsPact"), TEXT("Captain's Pact"), {S(A::SummonDamage,12)});
        Add(TEXT("Hecate.LanternWithoutDawn"), TEXT("Lantern Without Dawn"), {S(A::SummonDuration,18)});
        Add(TEXT("Hecate.LivingAndDeparted"), TEXT("Living and Departed"), {S(A::MaxHealth,12),S(A::SummonHealth,12)});
        Add(TEXT("Hecate.MusterAtMidnight"), TEXT("Muster at Midnight"), {S(A::SummonDamage,10),S(A::SummonAttackSpeed,6)});
        Add(TEXT("Hecate.EternalVigil"), TEXT("Eternal Vigil"), {S(A::SummonDuration,15),S(A::SummonHealth,15)});
        Add(TEXT("Hecate.ArmyCommander"), TEXT("Army Commander"), {S(A::SummonCapacity,2),S(A::SummonDamage,-10)}, TEXT("Start each run with 2 Bound Shades.\nSummon damage -10%."));
        Add(TEXT("Hecate.UndyingHost"), TEXT("Undying Host"), {S(A::SummonDuration,75),S(A::SummonHealth,50),S(A::SummonAttackSpeed,-15)}, TEXT("Summon lifetime +75% and health +50%.\nSummon attack speed -15%."));

        StartCharacter(TEXT("Atalanta"));
        StartRoute(TEXT("Moonlit Relay"));
        Add(TEXT("Atalanta.BentMoon"), TEXT("Bent Moon"), {S(A::ChainCount,1)});
        Add(TEXT("Atalanta.LongArc"), TEXT("Long Arc"), {S(A::ChainRange,10)});
        Add(TEXT("Atalanta.SilverContinuity"), TEXT("Silver Continuity"), {S(A::ChainDamageRetention,3)});
        Add(TEXT("Atalanta.BranchingFlight"), TEXT("Branching Flight"), {S(A::ExtraProjectiles,1)});
        Add(TEXT("Atalanta.FollowThrough"), TEXT("Follow Through"), {S(A::Strength,5)});
        Add(TEXT("Atalanta.ConstellationMap"), TEXT("Constellation Map"), {U(E::PickupRadius,.12f)});
        Add(TEXT("Atalanta.StarToStar"), TEXT("Star to Star"), {S(A::ChainCount,1)});
        Add(TEXT("Atalanta.SilverMomentum"), TEXT("Silver Momentum"), {S(A::AttackSpeed,4)});
        Add(TEXT("Atalanta.WideCanopy"), TEXT("Wide Canopy"), {S(A::ChainRange,12)});
        Add(TEXT("Atalanta.WholeShaft"), TEXT("Whole Shaft"), {S(A::ChainDamageRetention,4)});
        Add(TEXT("Atalanta.HuntersNetwork"), TEXT("Hunter's Network"), {S(A::Strength,8)});
        Add(TEXT("Atalanta.RelayDiscipline"), TEXT("Relay Discipline"), {S(A::ChainRange,15)});
        Add(TEXT("Atalanta.LastGlimmer"), TEXT("Last Glimmer"), {S(A::ChainDamageRetention,4)});
        Add(TEXT("Atalanta.ManyTrails"), TEXT("Many Trails"), {S(A::ChainCount,1)});
        Add(TEXT("Atalanta.MoonlitTempo"), TEXT("Moonlit Tempo"), {S(A::AttackSpeed,7)});
        Add(TEXT("Atalanta.TrackTheFallen"), TEXT("Track the Fallen"), {U(E::Experience,.08f),U(E::MagnetDrop,.15f)});
        Add(TEXT("Atalanta.UnbrokenFlight"), TEXT("Unbroken Flight"), {S(A::ChainDamageRetention,5),S(A::Strength,5)});
        Add(TEXT("Atalanta.CrescentReach"), TEXT("Crescent Reach"), {S(A::ChainRange,18),S(A::Area,8)});
        Add(TEXT("Atalanta.HuntersRelay"), TEXT("Hunter's Relay"), {S(A::ChainCount,2),S(A::ChainDamageRetention,15),S(A::Strength,-15)}, TEXT("Arrows chain to 2 more enemies.\nEach chain keeps +15% damage.\nBasic attack damage -15%."));
        Add(TEXT("Atalanta.MoonboundArrows"), TEXT("Moonbound Arrows"), {U(E::RuntimeKeystone,1)}, TEXT("Chained arrows slow enemies by 25% for 2s."));

        StartRoute(TEXT("Patient Hunt"));
        Add(TEXT("Atalanta.SteadyDraw"), TEXT("Steady Draw"), {S(A::CritChance,2)});
        Add(TEXT("Atalanta.BoarhideString"), TEXT("Boarhide String"), {S(A::Strength,5)});
        Add(TEXT("Atalanta.MeasuredAim"), TEXT("Measured Aim"), {S(A::CritDamage,12)});
        Add(TEXT("Atalanta.FletchersEye"), TEXT("Fletcher's Eye"), {S(A::CritChance,3)});
        Add(TEXT("Atalanta.SilentBreath"), TEXT("Silent Breath"), {S(A::Stamina,12)});
        Add(TEXT("Atalanta.FieldLessons"), TEXT("Field Lessons"), {U(E::Experience,.08f)});
        Add(TEXT("Atalanta.SunderedHide"), TEXT("Sundered Hide"), {S(A::Pierce,1)});
        Add(TEXT("Atalanta.MercifulFinish"), TEXT("Merciful Finish"), {U(E::ExecuteDamage,.12f)});
        Add(TEXT("Atalanta.TwinNock"), TEXT("Twin Nock"), {S(A::ExtraProjectiles,1)});
        Add(TEXT("Atalanta.PredatorsMemory"), TEXT("Predator's Memory"), {S(A::CritDamage,14)});
        Add(TEXT("Atalanta.TruestArrow"), TEXT("Truest Arrow"), {S(A::Strength,8)});
        Add(TEXT("Atalanta.GoldenSight"), TEXT("Golden Sight"), {S(A::CritChance,3)});
        Add(TEXT("Atalanta.DrawAndRelease"), TEXT("Draw and Release"), {S(A::AttackSpeed,4)});
        Add(TEXT("Atalanta.ArcadianJudgment"), TEXT("Arcadian Judgment"), {S(A::CritDamage,18)});
        Add(TEXT("Atalanta.FinalQuarry"), TEXT("Final Quarry"), {U(E::ExecuteDamage,.15f)});
        Add(TEXT("Atalanta.Sightlines"), TEXT("Sightlines"), {S(A::ChainRange,10),U(E::PickupRadius,.1f)});
        Add(TEXT("Atalanta.UnerringFocus"), TEXT("Unerring Focus"), {S(A::CritChance,4),S(A::Strength,5)});
        Add(TEXT("Atalanta.FullQuiver"), TEXT("Full Quiver"), {S(A::AttackSpeed,8),S(A::Stamina,10)});
        Add(TEXT("Atalanta.HuntersPatience"), TEXT("Hunter's Patience"), {U(E::RuntimeKeystone,1)}, TEXT("Stand still for 1s:\n+35% basic attack damage and +15% critical hit chance. Ends when you move."));
        Add(TEXT("Atalanta.TwinTrails"), TEXT("Twin Trails"), {U(E::RuntimeKeystone,1)}, TEXT("Every fourth bow attack fires up to 2 extra arrows."));

        StartRoute(TEXT("Fleet Pursuit"));
        Add(TEXT("Atalanta.FleetAnkles"), TEXT("Fleet Ankles"), {S(A::MoveSpeed,2)});
        Add(TEXT("Atalanta.RunnersLungs"), TEXT("Runner's Lungs"), {S(A::Stamina,12)});
        Add(TEXT("Atalanta.TrailMedicine"), TEXT("Trail Medicine"), {U(E::HealthPickup,.15f)});
        Add(TEXT("Atalanta.QuietLanding"), TEXT("Quiet Landing"), {U(E::DodgeCost,.94f)});
        Add(TEXT("Atalanta.Thornproof"), TEXT("Thornproof"), {S(A::MaxHealth,14)});
        Add(TEXT("Atalanta.PathfindersSatchel"), TEXT("Pathfinder's Satchel"), {U(E::PickupRadius,.15f)});
        Add(TEXT("Atalanta.RecoveredStride"), TEXT("Recovered Stride"), {S(A::Cooldown,4)});
        Add(TEXT("Atalanta.HealingGait"), TEXT("Healing Gait"), {U(E::DodgeHeal,.1f)});
        Add(TEXT("Atalanta.LowBranches"), TEXT("Low Branches"), {S(A::MoveSpeed,2),S(A::Stamina,8)});
        Add(TEXT("Atalanta.FreshTracks"), TEXT("Fresh Tracks"), {U(E::MagnetDrop,.15f)});
        Add(TEXT("Atalanta.LongPursuit"), TEXT("Long Pursuit"), {S(A::Stamina,18)});
        Add(TEXT("Atalanta.EffortlessBound"), TEXT("Effortless Bound"), {U(E::DodgeCost,.94f)});
        Add(TEXT("Atalanta.HareAndHound"), TEXT("Hare and Hound"), {S(A::AttackSpeed,6)});
        Add(TEXT("Atalanta.RejoiningTrail"), TEXT("Rejoining Trail"), {U(E::DodgeHeal,.2f)});
        Add(TEXT("Atalanta.WildRecovery"), TEXT("Wild Recovery"), {S(A::Cooldown,5)});
        Add(TEXT("Atalanta.HuntWithoutEnd"), TEXT("Hunt Without End"), {S(A::MaxHealth,14),U(E::Experience,.08f)});
        Add(TEXT("Atalanta.RaceTheDawn"), TEXT("Race the Dawn"), {S(A::MoveSpeed,3),S(A::AttackSpeed,4)});
        Add(TEXT("Atalanta.TurningShot"), TEXT("Turning Shot"), {S(A::ChainRange,12),U(E::DodgeHeal,.1f)});
        Add(TEXT("Atalanta.Windrunner"), TEXT("Windrunner"), {U(E::RuntimeKeystone,1)}, TEXT("After dodging, attack speed +25% for 3s and movement speed +12% for 1.5s. Temporary movement bonuses combine up to +20%."));
        Add(TEXT("Atalanta.FleetReprisal"), TEXT("Fleet Reprisal"), {U(E::RuntimeKeystone,1)}, TEXT("Your next basic attack after dodging chains to 2 more enemies."));
        // Append only: all existing character indices and stable IDs remain unchanged.
        StartCharacter(TEXT("StyxWolf"));
        StartRoute(TEXT("Feral Sword"));
        Add(TEXT("StyxWolf.ExilesDiscipline"), TEXT("Exile's Discipline"), {S(A::Strength,4)});
        Add(TEXT("StyxWolf.FirstFang"), TEXT("First Fang"), {S(A::AttackSpeed,4)});
        Add(TEXT("StyxWolf.KeenScent"), TEXT("Keen Scent"), {S(A::CritChance,2)});
        Add(TEXT("StyxWolf.WideBite"), TEXT("Wide Bite"), {S(A::Strength,6)});
        Add(TEXT("StyxWolf.SilverEdge"), TEXT("Silver Edge"), {S(A::CritDamage,12)});
        Add(TEXT("StyxWolf.CrescentPractice"), TEXT("Crescent Practice"), {S(A::PrimaryAttackRange,8),S(A::Strength,3)});
        Add(TEXT("StyxWolf.FangAndClaw"), TEXT("Fang and Claw"), {S(A::AttackSpeed,6)});
        Add(TEXT("StyxWolf.WoundedQuarry"), TEXT("Wounded Quarry"), {U(E::ExecuteDamage,.08f)});
        Add(TEXT("StyxWolf.UnceasingCuts"), TEXT("Unceasing Cuts"), {S(A::ExtraProjectiles,1)});
        Add(TEXT("StyxWolf.HuntersSweep"), TEXT("Hunter's Sweep"), {S(A::AttackSpeed,6)});
        Add(TEXT("StyxWolf.TemperedExile"), TEXT("Tempered Exile"), {S(A::Strength,8)});
        Add(TEXT("StyxWolf.FeralPrecision"), TEXT("Feral Precision"), {S(A::CritChance,3)});
        Add(TEXT("StyxWolf.SplitTheCircle"), TEXT("Split the Circle"), {S(A::Strength,6)});
        Add(TEXT("StyxWolf.RiversteelMemory"), TEXT("Riversteel Memory"), {S(A::CritDamage,15)});
        Add(TEXT("StyxWolf.LongFang"), TEXT("Long Fang"), {S(A::PrimaryAttackRange,12)});
        Add(TEXT("StyxWolf.PreysLastLesson"), TEXT("Prey's Last Lesson"), {U(E::Experience,.08f),U(E::PickupRadius,.1f)});
        Add(TEXT("StyxWolf.EdgeOfBanishment"), TEXT("Edge of Banishment"), {S(A::Strength,10),U(E::ExecuteDamage,.08f)});
        Add(TEXT("StyxWolf.BloodiedRhythm"), TEXT("Bloodied Rhythm"), {S(A::AttackSpeed,8),S(A::Strength,4)});
        // Preserve the purchased ID and exclusivity; this route now offers a true wide-sweep build.
        Add(TEXT("StyxWolf.LonePredator"), TEXT("Colossus Fang"), {S(A::PrimaryAttackRange,35),S(A::AttackSpeed,-25),U(E::RuntimeKeystone,1)}, TEXT("Basic attack range +35%.\nSweep up to 25 degrees wider.\nAttack speed -25%."));
        Add(TEXT("StyxWolf.BloodMoon"), TEXT("Blood Moon"), {U(E::RuntimeKeystone,1)}, TEXT("Every fifth sword attack causes bleeding for 3s.\n30% basic attack damage per second."));

        StartRoute(TEXT("River Pursuit"));
        Add(TEXT("StyxWolf.ShoreboundStride"), TEXT("Shorebound Stride"), {S(A::MoveSpeed,2)});
        Add(TEXT("StyxWolf.DeepHowl"), TEXT("Deep Howl"), {S(A::Stamina,12)});
        Add(TEXT("StyxWolf.CrossingRations"), TEXT("Crossing Rations"), {U(E::HealthPickup,.15f)});
        Add(TEXT("StyxWolf.SurePaw"), TEXT("Sure Paw"), {U(E::DodgeCost,.94f)});
        Add(TEXT("StyxWolf.BrushRunner"), TEXT("Brush Runner"), {S(A::MaxHealth,14)});
        Add(TEXT("StyxWolf.ScavengersScent"), TEXT("Scavenger's Scent"), {U(E::PickupRadius,.15f)});
        Add(TEXT("StyxWolf.ReturningBreath"), TEXT("Returning Breath"), {S(A::Cooldown,4)});
        Add(TEXT("StyxWolf.MoonwaterStep"), TEXT("Moonwater Step"), {U(E::DodgeHeal,.1f)});
        Add(TEXT("StyxWolf.SkimmingReeds"), TEXT("Skimming Reeds"), {S(A::MoveSpeed,2),S(A::Stamina,8)});
        Add(TEXT("StyxWolf.FerrymansTrail"), TEXT("Ferryman's Trail"), {U(E::MagnetDrop,.15f)});
        Add(TEXT("StyxWolf.UntiringTracker"), TEXT("Untiring Tracker"), {S(A::Stamina,18)});
        Add(TEXT("StyxWolf.LightOnStone"), TEXT("Light on Stone"), {U(E::DodgeCost,.94f)});
        Add(TEXT("StyxWolf.CutAndPursue"), TEXT("Cut and Pursue"), {S(A::AttackSpeed,6)});
        Add(TEXT("StyxWolf.SilverLanding"), TEXT("Silver Landing"), {U(E::DodgeHeal,.2f)});
        Add(TEXT("StyxWolf.TidewardRecovery"), TEXT("Tideward Recovery"), {S(A::Cooldown,5)});
        Add(TEXT("StyxWolf.RoadsOfExile"), TEXT("Roads of Exile"), {S(A::MaxHealth,14),U(E::Experience,.08f)});
        Add(TEXT("StyxWolf.OutrunTheOars"), TEXT("Outrun the Oars"), {S(A::MoveSpeed,3),S(A::AttackSpeed,4)});
        Add(TEXT("StyxWolf.TurningFang"), TEXT("Turning Fang"), {S(A::PrimaryAttackRange,15),U(E::DodgeHeal,.1f)});
        Add(TEXT("StyxWolf.MoonlitReprisal"), TEXT("Moonlit Reprisal"), {U(E::RuntimeKeystone,1)}, TEXT("Your next sword attack within 3s after dodging deals 35% more damage."));
        Add(TEXT("StyxWolf.RiverRunner"), TEXT("River Runner"), {U(E::DodgeCost,.70f),S(A::Strength,-10)}, TEXT("Dodge recharge bonus +30%.\nBasic attack damage -10%."));

        StartRoute(TEXT("Last Pack"));
        Add(TEXT("StyxWolf.WeatheredPelt"), TEXT("Weathered Pelt"), {S(A::MaxHealth,14)});
        Add(TEXT("StyxWolf.PacklessResolve"), TEXT("Packless Resolve"), {S(A::Stamina,12)});
        Add(TEXT("StyxWolf.UndercoatOfAsh"), TEXT("Undercoat of Ash"), {S(A::MaxHealth,16)});
        Add(TEXT("StyxWolf.HuntersSustenance"), TEXT("Hunter's Sustenance"), {U(E::KillHeal,.1f)});
        Add(TEXT("StyxWolf.BitterHerbs"), TEXT("Bitter Herbs"), {U(E::HealthPickup,.15f)});
        Add(TEXT("StyxWolf.ScarredButStanding"), TEXT("Scarred but Standing"), {S(A::MaxHealth,12),S(A::Strength,3)});
        Add(TEXT("StyxWolf.GuardTheThroat"), TEXT("Guard the Throat"), {S(A::Cooldown,4)});
        Add(TEXT("StyxWolf.BreathThroughPain"), TEXT("Breath Through Pain"), {S(A::Stamina,14)});
        Add(TEXT("StyxWolf.HungerRemembered"), TEXT("Hunger Remembered"), {U(E::EchoDamage,4)});
        Add(TEXT("StyxWolf.GatherTheRemnants"), TEXT("Gather the Remnants"), {U(E::PickupRadius,.12f)});
        Add(TEXT("StyxWolf.RefuseTheGrave"), TEXT("Refuse the Grave"), {S(A::MaxHealth,20)});
        Add(TEXT("StyxWolf.EchoOfThePack"), TEXT("Echo of the Pack"), {S(A::Strength,7),S(A::Area,6)});
        Add(TEXT("StyxWolf.FeastOfSurvival"), TEXT("Feast of Survival"), {U(E::KillHeal,.1f)});
        Add(TEXT("StyxWolf.WinteredNerves"), TEXT("Wintered Nerves"), {S(A::Cooldown,5)});
        Add(TEXT("StyxWolf.UnyieldingRibs"), TEXT("Unyielding Ribs"), {S(A::MaxHealth,22)});
        Add(TEXT("StyxWolf.MercyAmongRuins"), TEXT("Mercy Among Ruins"), {U(E::HealthPickup,.2f),U(E::MagnetDrop,.1f)});
        Add(TEXT("StyxWolf.FinalDefiance"), TEXT("Final Defiance"), {S(A::Strength,10),U(E::ExecuteDamage,.1f)});
        Add(TEXT("StyxWolf.NeverForgotten"), TEXT("Never Forgotten"), {S(A::MaxHealth,24),U(E::KillHeal,.1f)});
        Add(TEXT("StyxWolf.Gravehide"), TEXT("Gravehide"), {U(E::RuntimeKeystone,1)}, TEXT("After losing health, take 25% less damage for 2s.\nCooldown: 6s."));
        Add(TEXT("StyxWolf.LastOfThePack"), TEXT("Last of the Pack"), {U(E::RuntimeKeystone,1)}, TEXT("Below 40% health, your sword attacks are 30% faster."));
        // Original IDs and icon cells above remain the authoring source. Repeated
        // small bonuses are consolidated below; legacy saves migrate separately.
        check(T.Num() == 240);
        const int32 Keep[12][12] = {
            {0,1,2,4,5,7,8,9,14,16,18,19},
            {0,1,3,4,5,7,6,9,11,17,18,19},
            {0,1,2,4,5,6,7,8,13,16,18,19},
            {0,1,2,3,4,7,8,11,15,16,18,19},
            {0,1,2,3,4,6,8,9,13,16,18,19},
            {0,1,2,3,4,5,7,8,15,16,18,19},
            {0,1,2,3,4,6,7,9,15,16,18,19},
            {0,1,2,4,5,6,7,8,12,16,18,19},
            {0,1,2,3,4,5,6,7,12,16,18,19},
            {0,1,2,4,5,7,8,9,14,16,18,19},
            {0,1,2,3,4,5,6,7,12,17,18,19},
            {0,1,3,4,5,6,7,8,11,16,18,19}
        };
        TArray<FRogueTalentDefinition> Compact;
        Compact.Reserve(144);
        for(int32 BranchIndex=0;BranchIndex<12;++BranchIndex)
        {
            for(int32 Slot=0;Slot<12;++Slot)
            {
                FRogueTalentDefinition D=T[BranchIndex*20+Keep[BranchIndex][Slot]];
                D.MaxRank=D.bKeystone?1:Slot==0?5:3;
                for(const auto& M:D.Modifiers)
                    if(M.Effect==E::Stat&&(M.Stat==A::ExtraProjectiles||M.Stat==A::Pierce||M.Stat==A::ChainCount||M.Stat==A::SummonCapacity)) D.MaxRank=1;
                D.ExclusiveGroup=NAME_None;
                Compact.Add(MoveTemp(D));
            }
        }
        const auto Specialize=[&](int32 BranchIndex,const TCHAR* Id,const TCHAR* Name,TArray<FRogueTalentModifier> Mods)
        {
            auto& D=Compact[BranchIndex*12+9];
            D.Id=Id;D.Name=Name;D.Modifiers=MoveTemp(Mods);D.MaxRank=1;
            TArray<FString> Lines;for(const auto& M:D.Modifiers) Lines.Add(Describe(M,D.CharacterId));
            D.Description=FString::Join(Lines,TEXT("\n"));
        };
        // Preserve the compact catalog's existing optional tradeoffs and effects.
        Specialize(0,TEXT("Hoplite.ColossusDrill"),TEXT("Colossus Drill"),{S(A::PrimaryAttackRange,45),S(A::Area,20),S(A::AttackSpeed,-12)});
        Specialize(1,TEXT("Hoplite.AnchorOfBronze"),TEXT("Anchor of Bronze"),{S(A::MaxHealth,70),S(A::Stamina,25),S(A::MoveSpeed,-6)});
        Specialize(2,TEXT("Hoplite.CrimsonOffering"),TEXT("Crimson Offering"),{U(E::ExecuteDamage,.40f),U(E::KillHeal,.2f),S(A::MaxHealth,-20)});
        Specialize(3,TEXT("Hecate.ForkedRitual"),TEXT("Forked Ritual"),{U(E::PowerEcho,20),S(A::Area,20),S(A::Strength,-15)});
        Specialize(4,TEXT("Hecate.WitchingHour"),TEXT("Witching Hour"),{S(A::Cooldown,18),U(E::ExecuteDamage,.25f),S(A::MaxHealth,-20)});
        Specialize(5,TEXT("Hecate.BoundCourt"),TEXT("Bound Court"),{S(A::SummonDamage,25),S(A::SummonHealth,40),S(A::SummonAttackSpeed,-15)});
        Specialize(6,TEXT("Atalanta.SilverWeb"),TEXT("Silver Web"),{S(A::ChainCount,2),S(A::ChainRange,35),S(A::AttackSpeed,-12)});
        Specialize(7,TEXT("Atalanta.HeavyDraw"),TEXT("Heavy Draw"),{S(A::CritDamage,65),S(A::PrimaryAttackRange,25),S(A::AttackSpeed,-15)});
        Specialize(8,TEXT("Atalanta.LightQuiver"),TEXT("Light Quiver"),{S(A::MoveSpeed,6),S(A::AttackSpeed,25),S(A::MaxHealth,-20)});
        Specialize(9,TEXT("StyxWolf.FellingStroke"),TEXT("Felling Stroke"),{S(A::PrimaryAttackRange,25),S(A::Area,15),S(A::AttackSpeed,-20)});
        Specialize(10,TEXT("StyxWolf.HuntersRush"),TEXT("Hunter's Rush"),{U(E::DodgeCost,.8f),U(E::DodgeAttackDamage,.20f),S(A::MaxHealth,-20)});
        Specialize(11,TEXT("StyxWolf.PackOath"),TEXT("Pack Oath"),{S(A::SummonHealth,25),S(A::Strength,-12),U(E::RuntimeKeystone,1)});
        // Replace stacking nodes in place: IDs, icon cells, ranks and graph positions survive.
        const auto Rework=[&](const TCHAR* Id,TArray<FRogueTalentModifier> Mods,const TCHAR* Text=nullptr)
        {
            auto* D=Compact.FindByPredicate([&](const FRogueTalentDefinition& Entry){return Entry.Id==Id;});
            check(D); D->Modifiers=MoveTemp(Mods);
            TArray<FString> Lines;for(const auto& M:D->Modifiers){const FString Line=Describe(M,D->CharacterId);if(!Line.IsEmpty())Lines.Add(Line);}
            D->Description=Text?Text:FString::Join(Lines,TEXT("\n"));
        };
        Rework(TEXT("Hoplite.PointFirst"),{U(E::WeaponBleed,.04f)});
        Rework(TEXT("Hoplite.SecondRank"),{U(E::MeleeEcho,8)});
        Rework(TEXT("Hoplite.BattleTempo"),{U(E::FinisherDamage,.15f)});
        Rework(TEXT("Hecate.CinderCadence"),{U(E::IndependentPowerDamage,.05f)});
        Rework(TEXT("Hecate.SplitEmber"),{U(E::PowerEcho,8)});
        Rework(TEXT("Hecate.AncientArithmetic"),{U(E::IndependentPowerDamage,.05f),S(A::Cooldown,3)});
        Rework(TEXT("Hecate.AshenMark"),{U(E::IndependentPowerDamage,.06f)});
        Rework(TEXT("Hecate.Unraveling"),{U(E::WeaponSlow,.06f)});
        Rework(TEXT("Hecate.CovenCircle"),{S(A::SummonCapacity,1)},TEXT("Start each run with 1 Bound Shade."));
        Rework(TEXT("Hecate.TwinRoads"),{U(E::RuntimeKeystone,1)},TEXT("Every fourth Staff Bolt Echoes once.\nThat Echo gains +20% damage (50% → 70%). Multiple sources never create a second Echo."));
        Rework(TEXT("Hecate.HexDominion"),{U(E::RuntimeKeystone,1)},TEXT("Basic attacks curse enemies for 4s. Independent powers and summons deal 20% more damage to cursed enemies."));
        Rework(TEXT("Atalanta.SilverContinuity"),{S(A::ChainRange,5)});
        Rework(TEXT("Atalanta.BranchingFlight"),{U(E::WeaponSlow,.15f)});
        Rework(TEXT("Atalanta.WholeShaft"),{S(A::PrimaryAttackRange,8)});
        Rework(TEXT("Atalanta.HuntersRelay"),{S(A::ChainCount,2),S(A::Strength,-15)},TEXT("Basic attack volleys share 2 extra chain jumps. Each jump keeps at most 75% damage. Basic attack damage -15%."));
        Rework(TEXT("Atalanta.TwinNock"),{U(E::FinisherDamage,.35f)});
        Rework(TEXT("Atalanta.HeavyDraw"),{S(A::PrimaryAttackRange,25),S(A::AttackSpeed,-15),U(E::RuntimeKeystone,1)},TEXT("Fire only one heavy arrow: +50% basic attack damage and +25% basic attack range. Attack speed -15%. Other extra-projectile bonuses do not add arrows."));
        Rework(TEXT("Atalanta.TwinTrails"),{U(E::RuntimeKeystone,1)},TEXT("Every fourth bow attack deals 65% more damage. No additional arrows."));
        Rework(TEXT("Atalanta.HareAndHound"),{U(E::DodgeAttackDamage,.1f)});
        Rework(TEXT("Atalanta.LightQuiver"),{S(A::MoveSpeed,6),U(E::DodgeAttackDamage,.35f),S(A::MaxHealth,-20)});
        Rework(TEXT("Atalanta.Windrunner"),{U(E::RuntimeKeystone,1)},TEXT("For 3s after dodging, basic attacks slow enemies by 25% for 2s. Movement speed +12% for 1.5s after dodging. Temporary movement bonuses combine up to +20%."));
        Rework(TEXT("StyxWolf.UnceasingCuts"),{U(E::MeleeEcho,8)});
        Rework(TEXT("StyxWolf.HuntersSweep"),{U(E::FinisherDamage,.10f)});
        Rework(TEXT("StyxWolf.CutAndPursue"),{U(E::DodgeAttackDamage,.06f)});
        Rework(TEXT("StyxWolf.HuntersRush"),{U(E::DodgeCost,.8f),U(E::DodgeAttackDamage,.20f),S(A::MaxHealth,-20)});
        Rework(TEXT("StyxWolf.EchoOfThePack"),{U(E::SummonEcho,1),U(E::EchoDamage,4),S(A::SummonHealth,8)});
        Rework(TEXT("StyxWolf.PackOath"),{S(A::SummonHealth,25),S(A::Strength,-12),U(E::RuntimeKeystone,1)},TEXT("Start each run with 2 Alpha wolves.\nSummon health +25%.\nBasic attack damage -12%."));
        Rework(TEXT("StyxWolf.LastOfThePack"),{U(E::RuntimeKeystone,1)},TEXT("Below 40% health, take 15% less damage."));
        // Authored placements are fixed per character; -1 is a deliberate arrow cell.
        // Local indices retain each talent's stable ID, icon cell and gameplay effects.
        const int32 Layouts[4][8][5]={
            { // Fallen Hoplite
                {0,2,24,13,15},
                {-1,3,5,16,25},
                {9,4,6,12,26},
                {7,8,27,-1,17},
                {28,1,29,21,18},
                {30,-1,32,19,14},
                {11,10,23,20,-1},
                {31,34,33,35,22}
            },
            { // Hecate
                {0,12,4,16,26},
                {2,13,7,14,27},
                {3,5,15,18,28},
                {6,8,17,29,25},
                {24,9,19,1,-1},
                {-1,22,30,-1,35},
                {34,-1,20,10,31},
                {21,23,11,32,33}
            },
            { // Atalanta
                {0,13,24,25,1},
                {2,12,3,8,-1},
                {4,-1,14,28,9},
                {5,21,6,15,29},
                {20,7,17,16,30},
                {-1,18,27,26,32},
                {23,10,-1,11,31},
                {22,34,35,19,33}
            },
            { // Keiana
                {0,24,2,12,25},
                {1,26,14,3,17},
                {5,16,6,18,13},
                {8,27,9,28,-1},
                {19,7,29,4,21},
                {15,-1,30,-1,31},
                {-1,11,20,10,23},
                {22,34,32,35,33}
            }
        };
        const int32 ArrowPairs[4][4][2]={
            {{0,9},{12,21},{1,10},{14,22}}, // Hoplite
            {{25,35},{24,34},{1,10},{22,23}}, // Hecate
            {{1,9},{12,21},{20,23},{27,35}}, // Atalanta
            {{13,21},{7,11},{4,10},{15,22}} // Keiana
        };
        for(int32 Hero=0;Hero<4;++Hero)
        {
            TSet<int32> Placed;
            for(int32 Tier=0;Tier<8;++Tier) for(int32 Col=0;Col<5;++Col)
            {
                const int32 Local=Layouts[Hero][Tier][Col];
                if(Local==INDEX_NONE) continue;
                check(Local>=0&&Local<36&&!Placed.Contains(Local));
                Placed.Add(Local);
                auto& D=Compact[Hero*36+Local];
                D.Tier=Tier; D.RequiredPointsSpent=Tier*5;
                D.GraphPosition=FVector2D(Col*168,Tier*140);
                D.PrerequisiteIds.Reset(); D.Prerequisite=INDEX_NONE;
            }
            check(Placed.Num()==36);
            // Only these authored arrows impose a prerequisite. A source must be
            // fully ranked; unrelated nodes depend solely on earlier-tier points.
            for(const auto& Pair:ArrowPairs[Hero])
            {
                const int32 SourceIndex=Hero*36+Pair[0], TargetIndex=Hero*36+Pair[1];
                const auto& Source=Compact[SourceIndex]; auto& Target=Compact[TargetIndex];
                const int32 Column=FMath::RoundToInt(Source.GraphPosition.X/168);
                check(Target.Tier==Source.Tier+2&&Target.GraphPosition.X==Source.GraphPosition.X);
                check(Layouts[Hero][Source.Tier+1][Column]==INDEX_NONE);
                Target.PrerequisiteIds.Add(Source.Id); Target.Prerequisite=SourceIndex;
            }
        }
        return Compact;
    }();
    return Definitions;
}

FString URogueProgression::DescribeTalentRank(int32 TalentIndex,int32 Rank)
{
    const auto& Catalog=GetTalents();
    if(!Catalog.IsValidIndex(TalentIndex)||Rank<=0) return TEXT("Not learned");
    const auto& Talent=Catalog[TalentIndex];
    Rank=FMath::Clamp(Rank,1,Talent.MaxRank);
    if(Talent.bKeystone || (Talent.MaxRank==1 && Talent.Modifiers.ContainsByPredicate([](const FRogueTalentModifier& M){return M.Effect==ERogueTalentEffect::RuntimeKeystone;}))) return Talent.Description;
    TArray<FString> Lines;
    for(auto Modifier:Talent.Modifiers)
    {
        Modifier.Value=Modifier.Effect==ERogueTalentEffect::DodgeCost?FMath::Max(0.f,1.f-(1.f-Modifier.Value)*Rank):Modifier.Value*Rank;
        const FString Line=RogueTalents::Describe(Modifier,Talent.CharacterId);
        if(!Line.IsEmpty()) Lines.Add(Line);
    }
    return FString::Join(Lines,TEXT("\n"));
}
