#include "RogueDivinity.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerUpgrades.h"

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
        Add(TEXT("StaticField"),TEXT("Static Field"),0,TEXT("A slow storm core travels across the battlefield, pulsing lightning that slows and electrifies enemies. Electrified enemies take more lightning damage."));
        Add(TEXT("IonSparks"),TEXT("Ion Sparks"),0,TEXT("Critical basic attacks send lightning to another nearby enemy."));
        Add(TEXT("HighVoltage"),TEXT("High Voltage"),0,TEXT("Thunderbolt deals more damage and jumps farther."),0);
        Add(TEXT("OlympianTempest"),TEXT("Olympian Tempest"),0,TEXT("A lightning storm repeatedly strikes up to eight enemies."),0,true);
        Add(TEXT("Rend"),TEXT("Rend"),1,TEXT("Basic attacks make enemies bleed for 3 seconds. Repeated hits refresh the strongest bleed."));
        Add(TEXT("BloodNova"),TEXT("Blood Nova"),1,TEXT("A burst repeatedly damages nearby enemies and makes them bleed."));
        Add(TEXT("ExecutionersDue"),TEXT("Executioner's Due"),1,TEXT("Basic attacks deal more damage to enemies below 35% health."));
        Add(TEXT("CrimsonFeast"),TEXT("Crimson Feast"),1,TEXT("Restore a small amount of Life when a bleeding enemy dies; 8s healing cooldown."),6);
        Add(TEXT("WarCry"),TEXT("War Cry"),1,TEXT("Periodically gain attack speed and basic attack damage for 4 seconds."));
        Add(TEXT("WrathOfAres"),TEXT("Wrath of Ares"),1,TEXT("Bleeding enemies explode when killed. These explosions cannot trigger more explosions."),6,true);
        Add(TEXT("FrostNova"),TEXT("Frost Nova"),2,TEXT("A frost burst repeatedly damages and slows nearby enemies."));
        Add(TEXT("Winterbite"),TEXT("Winterbite"),2,TEXT("Basic attacks slow enemies for 2 seconds."));
        Add(TEXT("GlacialTrail"),TEXT("Glacial Trail"),2,TEXT("Dodging releases a frost burst that damages and slows nearby enemies."));
        Add(TEXT("DeepFreeze"),TEXT("Deep Freeze"),2,TEXT("Frost Nova reaches farther and slows enemies more."),12);
        Add(TEXT("RimeWard"),TEXT("Rime Ward"),2,TEXT("Avoid being hit to gain a shield that blocks one entire hit. Any hit restarts its cooldown."));
        Add(TEXT("EternalWinter"),TEXT("Eternal Winter"),2,TEXT("Gather orbiting ice, then release a targeted hail cluster when you stop or its charge ends. Enemies struck are heavily slowed."),12,true);
        Add(TEXT("TidalWave"),TEXT("Tidal Wave"),3,TEXT("A broad crest advances toward a captured enemy position, damaging and slowing enemies along its path. Solid terrain stops the wave."));
        Add(TEXT("Undertow"),TEXT("Undertow"),3,TEXT("Repeatedly damage, slow and knock nearby enemies away from you. Solid terrain stops the knockback. Elites, bosses and intact shield-ring members cannot be knocked back."));
        Add(TEXT("Seafoam"),TEXT("Seafoam"),3,TEXT("Restore a small amount of Life every 20s while injured. Power cooldown bonuses do not shorten this interval."));
        Add(TEXT("Breakwater"),TEXT("Breakwater"),3,TEXT("Dodging grants 2 seconds of damage reduction."));
        Add(TEXT("Riptide"),TEXT("Riptide"),3,TEXT("Every fifth basic attack releases a narrow water lance that pierces and slows enemies."));
        Add(TEXT("Deluge"),TEXT("Deluge"),3,TEXT("A rain salvo lands in distinct water impacts, damaging and slowing enemies. Casting restores a small amount of Life."),18,true);
        Add(TEXT("Aegis"),TEXT("Aegis"),4,TEXT("Take less damage."));
        Add(TEXT("Retaliation"),TEXT("Retaliation"),4,TEXT("Losing health triggers a strike against nearby enemies."));
        Add(TEXT("SacredGround"),TEXT("Sacred Ground"),4,TEXT("A sanctuary shares its pulse damage among nearby enemies and restores a small amount of Life."));
        Add(TEXT("Bulwark"),TEXT("Bulwark"),4,TEXT("Gain maximum health. Take less damage while below half health."));
        Add(TEXT("DivineReprisal"),TEXT("Divine Reprisal"),4,TEXT("Every fourth basic attack fires two sacred bolts that travel forward and briefly linger."));
        Add(TEXT("UnbrokenOath"),TEXT("Unbroken Oath"),4,TEXT("Below 35% health, recover health and release a protective burst when this power is ready."),24,true);
        Add(TEXT("HuntersMark"),TEXT("Hunter's Mark"),5,TEXT("Critical basic attacks mark enemies for 4 seconds. Marked enemies take more damage."));
        Add(TEXT("Ricochet"),TEXT("Ricochet"),5,TEXT("Basic attack projectiles jump to new enemies after piercing their targets."));
        Add(TEXT("Farsight"),TEXT("Farsight"),5,TEXT("Basic attacks reach farther. Projectiles move faster, jump farther and lose less damage with each jump."));
        Add(TEXT("SilverVolley"),TEXT("Silver Volley"),5,TEXT("Your basic attacks Echo once. Further ranks and rarity increase Echo damage."));
        Add(TEXT("PredatorsFocus"),TEXT("Predator's Focus"),5,TEXT("Increase critical hit chance and critical hit damage."));
        Add(TEXT("WildHunt"),TEXT("Wild Hunt"),5,TEXT("Every third basic attack fires five individually aimed arrows that jump between enemies. These arrows cannot trigger basic attack effects."),31,true);
        Add(TEXT("AsphodelLegion"),TEXT("Asphodel Legion"),6,TEXT("Summon skeleton warriors to fight for you. Fallen warriors are replaced automatically."));
        Add(TEXT("ShadesOfStyx"),TEXT("Shades of Styx"),6,TEXT("Summon ghosts that pass through obstacles and curse enemies with close attacks. Fallen ghosts are replaced automatically."));
        Add(TEXT("OssuaryArchers"),TEXT("Ossuary Archers"),6,TEXT("Summon skeleton archers whose bone arrows deal physical damage. Fallen archers are replaced automatically."));
        Add(TEXT("GraveCaptain"),TEXT("Grave Captain"),6,TEXT("Summon one armored skeleton captain with a sweeping attack. The captain is replaced automatically."));
        Add(TEXT("GravePact"),TEXT("Grave Pact"),6,TEXT("Increase summon damage and attack speed, and maintain one Bound Shade per rank. Requires an army or wolf pack."));
        Add(TEXT("SoulHarvest"),TEXT("Soul Harvest"),6,TEXT("Gain souls from kills and over time, storing up to eight. Every four souls summon a group of temporary ghosts, at most once every 2s."));
        Add(TEXT("UnfinishedBusiness"),TEXT("Unfinished Business"),6,TEXT("Increase summon lifetime and health. Requires an army or wolf pack."));
        Add(TEXT("FuneralRites"),TEXT("Funeral Rites"),6,TEXT("Summon kills trigger a burst that damages and curses nearby enemies. The burst cannot trigger itself."));
        Add(TEXT("ArmyOfForgotten"),TEXT("Army of the Forgotten"),6,TEXT("Summon six veteran skeletons. Fallen veterans reform automatically."),36,true);
        Add(TEXT("ProcessionOfStyx"),TEXT("Procession of Styx"),6,TEXT("Summon six ghosts and strengthen all ghosts. Fallen ghosts reform automatically."),37,true);
        Add(TEXT("FleetFoot"),TEXT("Fleet Foot"),7,TEXT("Increase movement speed."));
        Add(TEXT("QuickHands"),TEXT("Quick Hands"),7,TEXT("Increase attack speed."));
        Add(TEXT("Slipstream"),TEXT("Slipstream"),7,TEXT("Dodging increases movement speed and attack speed for 1.5s."));
        Add(TEXT("SecondWind"),TEXT("Second Wind"),7,TEXT("Dodging restores a small amount of Life, at most once every 12s. Dodge charges recharge faster."));
        Add(TEXT("MessengerWings"),TEXT("Messenger Wings"),7,TEXT("Collect pickups from farther away and gain more XP."));
        Add(TEXT("StolenTime"),TEXT("Stolen Time"),7,TEXT("Shorten power cooldowns. Time rifts arm, then discharge when they expire or you touch them after arming."),46,true);
        // Append only: existing run-power indices and school emblem indices stay stable.
        Add(TEXT("TitansReach"),TEXT("Titan's Reach"),1,TEXT("Basic attacks reach farther. Melee strikes cover a wider area and basic-attack projectiles grow larger. Power range and chain jump distance stay unchanged."));
        D.Last().IconIndex=89;
        Add(TEXT("AlphaPack"),TEXT("Alpha"),8,TEXT("Summon a wolf pack to chase and bite enemies. Fallen wolves are replaced automatically."));
        Add(TEXT("Thornlash"),TEXT("Thornlash"),8,TEXT("Send vines to separate nearby enemies, regardless of your aim. Vines pierce and slow enemies along their paths, hitting each enemy once per cast. Elites and bosses resist the slow."));
        Add(TEXT("BirdSwarm"),TEXT("Bird Swarm"),8,TEXT("Birds circle you and repeatedly damage nearby enemies. Higher ranks and rarities increase their range and damage."));
        Add(TEXT("StoneWard"),TEXT("Stone Ward"),8,TEXT("Intact rocks orbit clockwise and damage every enemy they touch. Each rock can hit again as soon as it leaves and makes new contact."));
        Add(TEXT("WildGrowth"),TEXT("Wild Growth"),8,TEXT("Increase the range of Thornlash, Bird Swarm and Stone Ward. Requires one of these powers."));
        Add(TEXT("PackBond"),TEXT("Pack Bond"),8,TEXT("Increase damage and attack speed for all summons. Requires an army or wolf pack."));
        Add(TEXT("LivingStone"),TEXT("Living Stone"),8,TEXT("Stone Ward rocks orbit faster. Gain maximum health."),56);
        Add(TEXT("WildConcord"),TEXT("Wild Concord"),8,TEXT("Strengthen your Pan powers and add one wolf and rock to powers you own. Requires two active Pan powers."),-1,true);
        for(int32 Index=53;Index<=60;++Index) D[Index].IconIndex=80+Index-53;
        // Mastery expansion: append-only catalog and art identities.
        Add(TEXT("EmberFan"),TEXT("Ember Fan"),1,TEXT("Send a short traveling fan of fire ahead of you. Enemies struck burn for 3 seconds."));D.Last().IconIndex=90;
        Add(TEXT("CinderTrail"),TEXT("Cinder Trail"),7,TEXT("Leave scattered flames along a connected trail of embers as you move. Higher ranks widen the patches, extend their lifetime and improve damage and tick speed. Overlapping patches do not stack damage."));D.Last().IconIndex=91;
        Add(TEXT("FaultLine"),TEXT("Fault Line"),3,TEXT("A fissure travels forward along the ground, striking each enemy once with earth damage."));D.Last().IconIndex=92;
        Add(TEXT("GraniteRing"),TEXT("Granite Ring"),8,TEXT("An expanding stone ring strikes each enemy once. Fight near the advancing edge to catch more enemies."));D.Last().IconIndex=93;
        Add(TEXT("MoonScythe"),TEXT("Moon Scythe"),2,TEXT("Launch a spinning crescent of magic ahead of you. Pierces enemies, striking each once, and stops at solid terrain."));D.Last().IconIndex=94;
        Add(TEXT("PestilentBloom"),TEXT("Pestilent Bloom"),6,TEXT("Plant a seed near an enemy cluster. It roots, grows into a stationary bloom, pulses magic damage and Decay, then withers."));D.Last().IconIndex=95;
        Add(TEXT("FrozenSpikes"),TEXT("Frozen Spikes"),2,TEXT("A short sequence of ice eruptions advances along a captured lane. Enemies struck are chilled."));D.Last().IconIndex=96;
        Add(TEXT("SearingBrand"),TEXT("Searing Brand"),1,TEXT("After recovering, bank heat for your next critical basic hit. It releases a traveling fire strike and burning against the struck enemy."));D.Last().IconIndex=97;
        auto Weapon=[&](const TCHAR* Id,const TCHAR* Name,int School,const TCHAR* Description,int Icon,int MaxRank=3)
        {Add(Id,Name,School,Description);D.Last().IconIndex=Icon;D.Last().MaxRank=MaxRank;};
        Weapon(TEXT("Bow.DrawStrength"),TEXT("Draw Strength"),5,TEXT("Shoot Arrow deals more damage."),98);
        Weapon(TEXT("Bow.Fletching"),TEXT("True Fletching"),5,TEXT("Shoot Arrow flies faster and farther."),98);
        Weapon(TEXT("Bow.Broadheads"),TEXT("Broadheads"),5,TEXT("Shoot Arrow pierces additional enemies."),98);
        Weapon(TEXT("Bow.TwinShot"),TEXT("Twin Shot"),5,TEXT("Shoot Arrow Echoes once. Each rank adds +6% Echo damage. Requires Shoot Arrow Mastery I."),98,2);
        Weapon(TEXT("Spear.TemperedPoint"),TEXT("Tempered Point"),1,TEXT("Spear Thrust deals more damage."),99);
        Weapon(TEXT("Spear.LongHaft"),TEXT("Long Haft"),1,TEXT("Spear Thrust reaches farther and hits a wider line. Every third attack's thrown spear travels farther and grows larger."),99);
        Weapon(TEXT("Spear.Flurry"),TEXT("Spear Flurry"),1,TEXT("Spear Thrust repeats more quickly."),99);
        Weapon(TEXT("Spear.Impale"),TEXT("Impale"),1,TEXT("Spear Thrust deals more damage to enemies below 35% health. Requires Spear Thrust Mastery I."),99,2);
        Weapon(TEXT("Staff.RunicFocus"),TEXT("Runic Focus"),0,TEXT("Staff Bolt deals more damage."),100);
        Weapon(TEXT("Staff.SwiftIncantation"),TEXT("Swift Incantation"),0,TEXT("Staff Bolt fires more quickly."),100);
        Weapon(TEXT("Staff.ArcaneReach"),TEXT("Arcane Reach"),0,TEXT("Staff Bolt travels farther and chains to another enemy at each rank."),100);
        Weapon(TEXT("Staff.Resonance"),TEXT("Resonance"),0,TEXT("Staff Bolt impacts burst against nearby enemies. Bursts cannot trigger further bursts. Requires Staff Bolt Mastery I."),100,2);
        Weapon(TEXT("Sword.HonedEdge"),TEXT("Honed Edge"),4,TEXT("Sword Slash deals more damage."),101);
        Weapon(TEXT("Sword.WideArc"),TEXT("Wide Arc"),4,TEXT("Sword Slash reaches farther across its sweeping arc."),101);
        Weapon(TEXT("Sword.MeasuredCuts"),TEXT("Measured Cuts"),4,TEXT("Sword Slash repeats more quickly."),101);
        Weapon(TEXT("Sword.MoonDance"),TEXT("Moonlit Renewal"),4,TEXT("Continuously regenerate Life. Ranks and rarity increase regeneration. Requires Sword Slash Mastery I."),94,2);
        const int32 Foundations=D.Num();
        for(int32 Index=0;Index<Foundations;++Index)
        {
            // Keep the historical Glacial Trail children in their original
            // positions even though their parent now belongs to passives.
            if(GetCategory(D[Index].Id)!=ERoguePowerCategory::Power&&D[Index].Id!=TEXT("GlacialTrail"))continue;
            const FRogueBoonDefinition Parent=D[Index];
            const FString MightId=TEXT("PowerMight.")+Parent.Id.ToString(),ReachId=TEXT("PowerReach.")+Parent.Id.ToString();
            const FString MightName=Parent.Name+TEXT(": Potency"),ReachName=Parent.Name+TEXT(": Breadth");
            Add(*MightId,*MightName,Parent.SchoolIndex,TEXT("Specialize this power for more damage at the cost of area. For summons, the drawback reduces health and lifetime. Choose Potency or Breadth this run."),Index);
            D.Last().MaxRank=1;D.Last().IconIndex=Parent.IconIndex;
            if(Parent.Id==TEXT("SearingBrand"))D.Last().Description=TEXT("Searing Brand deals more damage but takes longer to recharge. Choose Potency or Breadth this run.");
            if(Parent.Id==TEXT("CinderTrail"))D.Last().Description=TEXT("Cinder Trail deals more damage in narrower patches. Choose Potency or Breadth this run.");
            Add(*ReachId,*ReachName,Parent.SchoolIndex,TEXT("Specialize this power for more area and faster readiness at the cost of damage. For summons, the benefit increases health and lifetime. Choose Potency or Breadth this run."),Index);
            D.Last().MaxRank=1;D.Last().IconIndex=Parent.IconIndex;
            if(Parent.Id==TEXT("SearingBrand"))D.Last().Description=TEXT("Searing Brand recharges faster but deals less damage. Choose Potency or Breadth this run.");
            if(Parent.Id==TEXT("CinderTrail"))D.Last().Description=TEXT("Cinder Trail patches grow wider, last longer and damage enemies more often, but each hit deals less damage. Choose Potency or Breadth this run.");
        }
        // New upgrades append after every legacy entry. Saved indices and
        // mastery identities are never shifted by a category correction.
        for(const auto& Evolution:RoguePowerEvolution::GetDefinitions())
        {
            const int32 ParentIndex=D.IndexOfByPredicate([&](const FRogueBoonDefinition& B){return B.Id==Evolution.ParentId;});
            if(ParentIndex==INDEX_NONE)continue;
            const FRogueBoonDefinition Parent=D[ParentIndex];
            Add(*Evolution.Id.ToString(),*(Parent.Name+TEXT(": ")+Evolution.Name),Parent.SchoolIndex,*Evolution.Description,ParentIndex);
            D.Last().MaxRank=1;D.Last().IconIndex=Parent.IconIndex;
            D.Last().bRepeatable=Evolution.Id==TEXT("PowerEvolution.MoonScythe.TwinMoons");
        }
        for(const auto& Upgrade:RoguePowerUpgrades::GetDefinitions())
        {
            const int32 ParentIndex=D.IndexOfByPredicate([&](const FRogueBoonDefinition& B){return B.Id==Upgrade.ParentId;});
            if(ParentIndex==INDEX_NONE)continue;
            const FRogueBoonDefinition Parent=D[ParentIndex];
            Add(*Upgrade.Id.ToString(),*(Parent.Name+TEXT(": ")+Upgrade.Name),Parent.SchoolIndex,*Upgrade.Description,ParentIndex);
            D.Last().MaxRank=Upgrade.MaxRank;D.Last().IconIndex=Parent.IconIndex;
        }
        return D;
    }();
    return Definitions;
}
