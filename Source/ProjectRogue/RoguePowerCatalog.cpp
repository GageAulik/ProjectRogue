#include "RogueDivinity.h"

const TArray<FString>& URogueDivinity::GetSchoolNames()
{
    static const TArray<FString> Names={TEXT("Zeus"),TEXT("Ares"),TEXT("Demeter"),TEXT("Poseidon"),TEXT("Athena"),TEXT("Artemis"),TEXT("Hades"),TEXT("Hermes"),TEXT("Pan")};
    return Names;
}

const TArray<FRogueBoonDefinition>& URogueDivinity::GetDefinitions()
{
    static const TArray<FRogueBoonDefinition> Definitions=[]
    {
        TArray<FRogueBoonDefinition> D;
        auto Add=[&](const TCHAR* Id,const TCHAR* Name,int School,const TCHAR* Description,int Prerequisite=-1,bool Legendary=false)
        {
            FRogueBoonDefinition B; B.Id=Id; B.Name=Name; B.SchoolIndex=School; B.Deity=GetSchoolNames()[School];
            B.IconIndex=D.Num(); B.Description=Description; B.Prerequisite=Prerequisite; B.bLegendaryOnly=Legendary; B.MaxRank=Legendary?1:3; D.Add(B);
        };
        Add(TEXT("Thunderbolt"),TEXT("Thunderbolt"),0,TEXT("Lightning repeatedly strikes the nearest enemy."));
        Add(TEXT("Stormchain"),TEXT("Stormchain"),0,TEXT("Thunderbolt jumps to more nearby enemies. Each jump hits a new target."),0);
        Add(TEXT("StaticField"),TEXT("Static Field"),0,TEXT("An electric pulse repeatedly damages and slows nearby enemies."));
        Add(TEXT("IonSparks"),TEXT("Ion Sparks"),0,TEXT("Critical basic attacks send lightning to another nearby enemy."));
        Add(TEXT("HighVoltage"),TEXT("High Voltage"),0,TEXT("Thunderbolt deals more damage and jumps farther."),0);
        Add(TEXT("OlympianTempest"),TEXT("Olympian Tempest"),0,TEXT("A lightning storm repeatedly strikes up to eight enemies."),0,true);
        Add(TEXT("Rend"),TEXT("Rend"),1,TEXT("Basic attacks make enemies bleed for 3 seconds. Repeated hits refresh the strongest bleed."));
        Add(TEXT("BloodNova"),TEXT("Blood Nova"),1,TEXT("A burst repeatedly damages nearby enemies and makes them bleed."));
        Add(TEXT("ExecutionersDue"),TEXT("Executioner's Due"),1,TEXT("Basic attacks deal more damage to enemies below 35% health."));
        Add(TEXT("CrimsonFeast"),TEXT("Crimson Feast"),1,TEXT("Recover health when a bleeding enemy dies, at most once per second."),6);
        Add(TEXT("WarCry"),TEXT("War Cry"),1,TEXT("Periodically gain attack speed and basic attack damage for 4 seconds."));
        Add(TEXT("WrathOfAres"),TEXT("Wrath of Ares"),1,TEXT("Bleeding enemies explode when killed. These explosions cannot trigger more explosions."),6,true);
        Add(TEXT("FrostNova"),TEXT("Frost Nova"),2,TEXT("A frost burst repeatedly damages and slows nearby enemies."));
        Add(TEXT("Winterbite"),TEXT("Winterbite"),2,TEXT("Basic attacks slow enemies for 2 seconds."));
        Add(TEXT("GlacialTrail"),TEXT("Glacial Trail"),2,TEXT("Dodging releases a frost burst that damages and slows nearby enemies."));
        Add(TEXT("DeepFreeze"),TEXT("Deep Freeze"),2,TEXT("Frost Nova reaches farther and slows enemies more."),12);
        Add(TEXT("RimeWard"),TEXT("Rime Ward"),2,TEXT("Avoid being hit to gain a shield that blocks one entire hit. Any hit restarts its cooldown."));
        Add(TEXT("EternalWinter"),TEXT("Eternal Winter"),2,TEXT("A wide blizzard repeatedly damages and heavily slows enemies within its radius."),12,true);
        Add(TEXT("TidalWave"),TEXT("Tidal Wave"),3,TEXT("A wave repeatedly damages and slows enemies around your nearest target."));
        Add(TEXT("Undertow"),TEXT("Undertow"),3,TEXT("Repeatedly damage, slow and pull nearby enemies toward you. Elites and bosses cannot be pulled."));
        Add(TEXT("Seafoam"),TEXT("Seafoam"),3,TEXT("Recover health at regular intervals."));
        Add(TEXT("Breakwater"),TEXT("Breakwater"),3,TEXT("Dodging grants 2 seconds of damage reduction."));
        Add(TEXT("Riptide"),TEXT("Riptide"),3,TEXT("Every fifth basic attack creates a wave ahead of you, damaging and slowing enemies."));
        Add(TEXT("Deluge"),TEXT("Deluge"),3,TEXT("A wide surge repeatedly damages and slows enemies, then restores your health."),18,true);
        Add(TEXT("Aegis"),TEXT("Aegis"),4,TEXT("Take less damage."));
        Add(TEXT("Retaliation"),TEXT("Retaliation"),4,TEXT("Losing health triggers a strike against nearby enemies."));
        Add(TEXT("SacredGround"),TEXT("Sacred Ground"),4,TEXT("Repeatedly damage nearby enemies and restore your health."));
        Add(TEXT("Bulwark"),TEXT("Bulwark"),4,TEXT("Gain maximum health. Take less damage while below half health."));
        Add(TEXT("DivineReprisal"),TEXT("Divine Reprisal"),4,TEXT("Every fourth basic attack fires two sacred bolts beside your attack."));
        Add(TEXT("UnbrokenOath"),TEXT("Unbroken Oath"),4,TEXT("Below 35% health, recover health and release a protective burst when this power is ready."),24,true);
        Add(TEXT("HuntersMark"),TEXT("Hunter's Mark"),5,TEXT("Critical basic attacks mark enemies for 4 seconds. Marked enemies take more damage."));
        Add(TEXT("Ricochet"),TEXT("Ricochet"),5,TEXT("Basic attack projectiles jump to new enemies after piercing their targets."));
        Add(TEXT("Farsight"),TEXT("Farsight"),5,TEXT("Basic attacks reach farther. Projectiles move faster, jump farther and lose less damage with each jump."));
        Add(TEXT("SilverVolley"),TEXT("Silver Volley"),5,TEXT("Increase the number of basic attacks."));
        Add(TEXT("PredatorsFocus"),TEXT("Predator's Focus"),5,TEXT("Increase critical hit chance and critical hit damage."));
        Add(TEXT("WildHunt"),TEXT("Wild Hunt"),5,TEXT("Every third basic attack fires five arrows that jump between enemies. These arrows cannot trigger basic attack effects."),31,true);
        Add(TEXT("AsphodelLegion"),TEXT("Asphodel Legion"),6,TEXT("Summon skeleton warriors to fight for you. Fallen warriors are replaced automatically."));
        Add(TEXT("ShadesOfStyx"),TEXT("Shades of Styx"),6,TEXT("Summon ghosts that pass through obstacles and curse enemies with close attacks. Fallen ghosts are replaced automatically."));
        Add(TEXT("OssuaryArchers"),TEXT("Ossuary Archers"),6,TEXT("Summon skeleton archers whose bone arrows deal physical damage. Fallen archers are replaced automatically."));
        Add(TEXT("GraveCaptain"),TEXT("Grave Captain"),6,TEXT("Summon one armored skeleton captain with a sweeping attack. The captain is replaced automatically."));
        Add(TEXT("GravePact"),TEXT("Grave Pact"),6,TEXT("Increase summon damage, attack speed and your summon limit. Requires an army or wolf pack."));
        Add(TEXT("SoulHarvest"),TEXT("Soul Harvest"),6,TEXT("Gain souls from kills and over time. Three souls summon temporary ghosts."));
        Add(TEXT("UnfinishedBusiness"),TEXT("Unfinished Business"),6,TEXT("Increase summon lifetime and health. Requires an army or wolf pack."));
        Add(TEXT("FuneralRites"),TEXT("Funeral Rites"),6,TEXT("Summon kills trigger a burst that damages and curses nearby enemies. The burst cannot trigger itself."));
        Add(TEXT("ArmyOfForgotten"),TEXT("Army of the Forgotten"),6,TEXT("Summon six veteran skeletons and raise your summon limit. Fallen veterans are replaced automatically."),36,true);
        Add(TEXT("ProcessionOfStyx"),TEXT("Procession of Styx"),6,TEXT("Summon six ghosts, raise your summon limit and strengthen all ghosts. Fallen ghosts are replaced automatically."),37,true);
        Add(TEXT("FleetFoot"),TEXT("Fleet Foot"),7,TEXT("Increase movement speed."));
        Add(TEXT("QuickHands"),TEXT("Quick Hands"),7,TEXT("Increase attack speed."));
        Add(TEXT("Slipstream"),TEXT("Slipstream"),7,TEXT("Dodging increases movement speed and attack speed for 3 seconds."));
        Add(TEXT("SecondWind"),TEXT("Second Wind"),7,TEXT("Dodging restores health. Dodge charges recharge faster."));
        Add(TEXT("MessengerWings"),TEXT("Messenger Wings"),7,TEXT("Collect pickups from farther away and gain more XP."));
        Add(TEXT("StolenTime"),TEXT("Stolen Time"),7,TEXT("Shorten power cooldowns. A time pulse repeatedly damages and slows nearby enemies."),46,true);
        // Append only: existing run-power indices and school emblem indices stay stable.
        Add(TEXT("TitansReach"),TEXT("Titan's Reach"),1,TEXT("Basic attacks reach farther and hit a wider area. Power range and jump distance stay unchanged."));
        D.Last().IconIndex=89;
        Add(TEXT("AlphaPack"),TEXT("Alpha"),8,TEXT("Summon a wolf pack to chase and bite enemies. Fallen wolves are replaced automatically."));
        Add(TEXT("Thornlash"),TEXT("Thornlash"),8,TEXT("Repeatedly send vines ahead to damage and slow enemies, hitting each enemy once. Elites and bosses resist the slow."));
        Add(TEXT("BirdSwarm"),TEXT("Bird Swarm"),8,TEXT("Birds circle you and damage nearby enemies every second. Higher ranks and rarities increase their range and damage."));
        Add(TEXT("StoneWard"),TEXT("Stone Ward"),8,TEXT("Rocks orbit you and shatter on hitting an enemy. Each rock reforms before it can strike again."));
        Add(TEXT("WildGrowth"),TEXT("Wild Growth"),8,TEXT("Increase the range of Thornlash, Bird Swarm and Stone Ward. Requires one of these powers."));
        Add(TEXT("PackBond"),TEXT("Pack Bond"),8,TEXT("Increase damage and attack speed for all summons. Requires an army or wolf pack."));
        Add(TEXT("LivingStone"),TEXT("Living Stone"),8,TEXT("Stone Ward rocks reform faster. Gain maximum health."),56);
        Add(TEXT("WildConcord"),TEXT("Wild Concord"),8,TEXT("Strengthen your Pan powers and add one wolf and rock to powers you own. Requires two active Pan powers."),-1,true);
        for(int32 Index=53;Index<=60;++Index) D[Index].IconIndex=80+Index-53;
        return D;
    }();
    return Definitions;
}
