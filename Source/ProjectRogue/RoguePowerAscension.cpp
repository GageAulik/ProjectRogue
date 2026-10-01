#include "RoguePowerAscension.h"

namespace RoguePowerAscension
{
const TArray<FDefinition>& GetDefinitions()
{
    static const TArray<FDefinition> Definitions=[]
    {
        TArray<FDefinition> Out;
        auto Add=[&](const TCHAR* Parent,const TCHAR* Key,int32 Branch,const TCHAR* Name,const TCHAR* Description)
        {
            FDefinition D;D.ParentId=Parent;D.Branch=Branch;D.Name=Name;D.Description=Description;
            D.Id=FName(*(FString(TEXT("PowerAscension."))+Parent+TEXT(".")+Key));Out.Add(MoveTemp(D));
        };
        Add(TEXT("Thunderbolt"),TEXT("StormSovereign"),1,TEXT("Storm Sovereign"),TEXT("Unleash branching lightning through several generations of enemies, followed by seeking overload strikes. Stormchain adds branches, generations and repeated attacks, including against a lone enemy."));
        Add(TEXT("Thunderbolt"),TEXT("Thunderhead"),2,TEXT("Thunderhead"),TEXT("Raise a pursuing storm that repeatedly branches between enemies and strikes its victims with concentrated discharges. Stormchain adds more waves and larger branching networks."));
        Add(TEXT("StaticField"),TEXT("StormCage"),1,TEXT("Storm Cage"),TEXT("Storm cages spread across enemy groups, pulsing through their centers while rotating edges and seeking nodes attack. Faster pulses create more cages. Each further pulse against the same enemy deals 35% less damage during that storm."));
        Add(TEXT("StaticField"),TEXT("BallLightning"),2,TEXT("Ball Lightning"),TEXT("Pursuing lightning cores burst into wide pulses and three satellites before a final discharge. Faster pulses create more cores. Each further pulse against the same enemy deals 35% less damage during that storm; the final discharge keeps full damage."));
        Add(TEXT("IonSparks"),TEXT("LivingLightning"),1,TEXT("Living Lightning"),TEXT("Critical basic attacks release two branching lightning networks. Fork expands every network. When no other enemy is nearby, the lightning concentrates on the original victim."));
        Add(TEXT("IonSparks"),TEXT("StormLoom"),2,TEXT("Storm Loom"),TEXT("Critical basic attacks weave three branching networks and send a separate surge to every linked enemy. Fork expands the networks; a lone victim receives concentrated repeated strikes."));
        Add(TEXT("BloodNova"),TEXT("CrimsonMaelstrom"),1,TEXT("Crimson Maelstrom"),TEXT("Three crowns of six blood crescents spiral outward, then collapse in a final wave. Each enemy can be struck once by each crown and once by the collapse."));
        Add(TEXT("BloodNova"),TEXT("SanguineSpears"),2,TEXT("Sanguine Spears"),TEXT("Eight seeking blood spears strike in three waves across separate enemy groups, favoring bleeding prey. Each wave can hit an enemy once, even where spears cross."));
        Add(TEXT("FrostNova"),TEXT("WintersCrown"),1,TEXT("Winter's Crown"),TEXT("Eight seeking ice lances spread across enemy groups and erupt into crystal formations. Each enemy can take one lance hit and one crystal hit per cast."));
        Add(TEXT("FrostNova"),TEXT("GlacialRupture"),2,TEXT("Glacial Rupture"),TEXT("An enlarged frost front sweeps outward, followed by ten seeking crystal eruptions. Each enemy can take one hit from the front and one from the eruptions."));
        Add(TEXT("TidalWave"),TEXT("PoseidonsCharge"),1,TEXT("Poseidon's Charge"),TEXT("Three spectral sea horses charge across separate lanes. Each deals full charge damage before a powerful crashing surf impact."));
        Add(TEXT("TidalWave"),TEXT("BreakerOfShores"),2,TEXT("Breaker of Shores"),TEXT("A deep wave advances through enemies, curls upward, then delivers a second powerful crash across a wider area."));
        Add(TEXT("Undertow"),TEXT("SovereignCurrent"),1,TEXT("Sovereign Current"),TEXT("Five increasingly wide outward currents sweep around you, each delivering its own damaging surge. Protected enemies resist displacement."));
        Add(TEXT("Undertow"),TEXT("AbyssalGeysers"),2,TEXT("Abyssal Geysers"),TEXT("Eight seeking water eruptions strike independently before a final outward front. Ordinary enemies are pushed away from you."));
        Add(TEXT("Riptide"),TEXT("PoseidonsTrident"),1,TEXT("Poseidon's Trident"),TEXT("Every fifth basic attack releases three independently damaging water prongs that diverge and reconverge in a powerful distant impact."));
        Add(TEXT("Riptide"),TEXT("SerpentWake"),2,TEXT("Serpent Wake"),TEXT("Every fifth basic attack releases a piercing water serpent that breaches in a powerful splash, then pursues a living enemy for another strike."));
        Add(TEXT("Retaliation"),TEXT("BronzeAvenger"),1,TEXT("Bronze Avenger"),TEXT("Losing Life manifests a large spectral guardian that sweeps nearby enemies, then delivers a powerful advancing strike."));
        Add(TEXT("Retaliation"),TEXT("SpearTribunal"),2,TEXT("Spear Tribunal"),TEXT("Losing Life raises seven seeking spectral spears. Each thrust deals its own damage, converging on remaining enemies when the crowd thins."));
        Add(TEXT("SacredGround"),TEXT("AthenasProcession"),1,TEXT("Athena's Procession"),TEXT("Twelve spectral guardians charge in three waves and sweep their targets. The procession shares increased cast damage across its attacks and intended victims. Healing keeps its separate cooldown and limit."));
        Add(TEXT("SacredGround"),TEXT("PillarsOfJudgment"),2,TEXT("Pillars of Judgment"),TEXT("Twelve seeking pillars strike, link to another victim and trigger a second impact. The barrage shares increased cast damage across its attacks and intended victims. A lone enemy receives the concentrated barrage. Healing is unchanged."));
        Add(TEXT("DivineReprisal"),TEXT("SentinelsOfLight"),1,TEXT("Sentinels of Light"),TEXT("Every fourth basic attack forms two spectral blades that guard your perimeter, then independently pursue enemies with powerful piercing launches."));
        Add(TEXT("DivineReprisal"),TEXT("PrismaticJudgment"),2,TEXT("Prismatic Judgment"),TEXT("Two powerful sacred bolts establish separate impact points. Each point releases its own crossing barrage through the enemy group."));
        Add(TEXT("AsphodelLegion"),TEXT("PhalanxOfTheDead"),1,TEXT("Phalanx of the Dead"),TEXT("Warriors brace in spear formations and deliver three synchronized piercing thrusts. Every thrust deals its own damage before they reposition."));
        Add(TEXT("AsphodelLegion"),TEXT("MyrmidonCharge"),2,TEXT("Myrmidon Charge"),TEXT("Each hoplite charges beside two damaging spectral allies, then lands with a wide sweeping strike."));
        Add(TEXT("ShadesOfStyx"),TEXT("ChoirOfLament"),1,TEXT("Choir of Lament"),TEXT("Each wailing shade releases three independently seeking spectral waves. Every wave carries learned curse effects and finds another enemy if its target dies."));
        Add(TEXT("ShadesOfStyx"),TEXT("SoulWeavers"),2,TEXT("Soul Weavers"),TEXT("Each shade weaves five seeking soul tethers. Every tether damages enemies three times, then erupts at its victim before the shade converges."));
        Add(TEXT("OssuaryArchers"),TEXT("BoneBallistae"),1,TEXT("Bone Ballistae"),TEXT("Spectral siege bows launch three independently damaging piercing bolts. Each bolt ends in a separate bone-shattering impact."));
        Add(TEXT("OssuaryArchers"),TEXT("RainOfTheOssuary"),2,TEXT("Rain of the Ossuary"),TEXT("Each siege bow launches seven rising arrows that track enemies during ascent, then land in separate damaging bursts."));
        Add(TEXT("GraveCaptain"),TEXT("ColossusOfTheGrave"),1,TEXT("Colossus of the Grave"),TEXT("An armored colossus delivers a wide sweep, a heavy ground slam and an expanding damaging shockwave. Each phase can strike again."));
        Add(TEXT("GraveCaptain"),TEXT("StandardOfTheFallen"),2,TEXT("Standard of the Fallen"),TEXT("Your standard-bearing captain strikes in melee, then sends five spectral warriors charging through enemies. Every warrior deals its own damage."));
        Add(TEXT("SoulHarvest"),TEXT("FerrymansPassage"),1,TEXT("Ferryman's Passage"),TEXT("Harvested spirits ride ghostly skiffs through enemy formations, accompanied by two damaging spectral reapers. Each passage retains learned effects and lifetime."));
        Add(TEXT("SoulHarvest"),TEXT("ReapingHost"),2,TEXT("Reaping Host"),TEXT("Harvested ghosts become reapers that make three damaging scythe passes through their target lane before resuming pursuit."));
        Add(TEXT("FuneralRites"),TEXT("FuneralPyre"),1,TEXT("Funeral Pyre"),TEXT("A qualifying summon kill raises a spectral pyre that releases three powerful expanding soul waves. These attacks cannot trigger more pyres."));
        Add(TEXT("FuneralRites"),TEXT("DirgeOfTheFallen"),2,TEXT("Dirge of the Fallen"),TEXT("A qualifying summon kill releases a seeking spectral procession that pierces enemies and erupts in a large funeral detonation."));
        Add(TEXT("AlphaPack"),TEXT("HoundsOfHades"),1,TEXT("Hounds of Hades"),TEXT("Multi-headed hounds pounce through enemies, deliver three separate sweeping bites and end in a powerful landing."));
        Add(TEXT("AlphaPack"),TEXT("MoonHunt"),2,TEXT("Moon Hunt"),TEXT("Two wolf attacks mark prey. Every third attack rushes toward marked prey beside two damaging spectral hounds, ending in a sweeping landing."));
        Add(TEXT("Thornlash"),TEXT("HydraVines"),1,TEXT("Hydra Vines"),TEXT("Seeking Hydra heads strike distinct enemies, then bite twice more. Crossing vines cannot hit the same enemy twice in one strike. Learned branches seek new enemies at 40% of the opening strike damage."));
        Add(TEXT("Thornlash"),TEXT("LabyrinthOfThorns"),2,TEXT("Labyrinth of Thorns"),TEXT("Vines connect distinct living enemies into a cutting network, then contract for another strike. Each enemy can be hit once during each phase; learned branches seek new victims."));
        Add(TEXT("BirdSwarm"),TEXT("StymphalianFlight"),1,TEXT("Stymphalian Flight"),TEXT("Twelve birds launch at enemies, pierce beyond them and cut through the crowd again while returning to your flock. Every bird deals its own damage."));
        Add(TEXT("BirdSwarm"),TEXT("MurderOfTheStorm"),2,TEXT("Murder of the Storm"),TEXT("Five large flocks sweep along curved paths through enemies, then deal another attack on their return. Each flock owns its own strikes."));
        Add(TEXT("StoneWard"),TEXT("TitansBoulder"),1,TEXT("Titan's Boulder"),TEXT("Every intact orbiting stone periodically launches a seeking boulder that pierces enemies and ends in a powerful impact. Orbit speed accelerates these volleys."));
        Add(TEXT("StoneWard"),TEXT("MountainsEmbrace"),2,TEXT("Mountain's Embrace"),TEXT("Your orbiting stones become heavy monoliths with wider contact attacks. Three outward shockwaves and one seeking impact per stone accompany each periodic eruption."));
        Add(TEXT("EmberFan"),TEXT("BreathOfTyphon"),1,TEXT("Breath of Typhon"),TEXT("A large dragon releases six independently damaging fire streams, sweeping between living enemies. A lone enemy can receive every stream."));
        Add(TEXT("EmberFan"),TEXT("PhoenixDescent"),2,TEXT("Phoenix Descent"),TEXT("A phoenix pursues enemies, dives into a powerful landing and delivers three further fire eruptions. Every phase deals its own damage."));
        Add(TEXT("CinderTrail"),TEXT("RoadOfPhlegethon"),1,TEXT("Road of Phlegethon"),TEXT("Your full-strength burning trail becomes a molten river. Connected patches launch additional independently damaging flame surges along the path."));
        Add(TEXT("CinderTrail"),TEXT("AshenPursuers"),2,TEXT("Ashen Pursuers"),TEXT("Your full-strength burning trail releases seeking ember creatures. More surviving patches add pursuers; each creature delivers its own attack."));
        Add(TEXT("FaultLine"),TEXT("TitansUprising"),1,TEXT("Titan's Uprising"),TEXT("Six advancing stone eruptions each deal their own damage before a massive final uplift. Enemies caught by successive eruptions are struck again."));
        Add(TEXT("FaultLine"),TEXT("MoltenDivide"),2,TEXT("Molten Divide"),TEXT("A wide cleft delivers four powerful Earth-damage pulses, then closes in a final rupture. It does not apply Burning."));
        Add(TEXT("GraniteRing"),TEXT("CrownOfTheMountain"),1,TEXT("Crown of the Mountain"),TEXT("Ten independently damaging stone slabs roll outward, then release seeking shards. Learned Return Wave adds a separate return attack for every slab."));
        Add(TEXT("GraniteRing"),TEXT("SeismicCrucible"),2,TEXT("Seismic Crucible"),TEXT("A wide stone perimeter strikes outward, collapses inward and ends in a large central eruption. Each phase delivers a powerful separate attack."));
        Add(TEXT("MoonScythe"),TEXT("HarvestOrbit"),1,TEXT("Harvest Orbit"),TEXT("Every seeking crescent circles a living enemy in three shrinking revolutions, dealing damage each revolution. Keeps unlimited Lunar Volley and learned Return Flight."));
        Add(TEXT("MoonScythe"),TEXT("SelenesDescent"),2,TEXT("Selene's Descent"),TEXT("Every crescent seeks its own enemy while rising, then descends in a powerful cut and wide landing burst. Keeps unlimited Lunar Volley and learned Return Flight."));
        Add(TEXT("PestilentBloom"),TEXT("WanderingPlague"),1,TEXT("Wandering Plague"),TEXT("A pursuing grove advances through enemy groups while sending seeking spore attacks. Faster attacks add more pulses during its lifetime; Early Blossom grows its reach sooner."));
        Add(TEXT("PestilentBloom"),TEXT("GardenOfPersephone"),2,TEXT("Garden of Persephone"),TEXT("Four connected flowers attack independently throughout their lifetime. Overlapping flowers deal additional damage; faster attacks add more pulses and Early Blossom grows their reach sooner."));
        Add(TEXT("FrozenSpikes"),TEXT("GlacialColonnade"),1,TEXT("Glacial Colonnade"),TEXT("Six large ice pillars advance along a lane. Each pillar deals its own impact and releases a separate damaging shard."));
        Add(TEXT("FrozenSpikes"),TEXT("WintersPursuit"),2,TEXT("Winter's Pursuit"),TEXT("Up to three ice fronts advance toward separate enemy groups. Six smaller eruptions lead to each powerful crystal cluster. Fewer remaining enemies produce fewer fronts."));
        Add(TEXT("SearingBrand"),TEXT("TyphonsBrand"),1,TEXT("Typhon's Brand"),TEXT("An eligible critical basic attack releases six seeking dragon streams, each carrying the captured banked heat. These streams cannot create new Brands."));
        Add(TEXT("SearingBrand"),TEXT("PhoenixSeal"),2,TEXT("Phoenix Seal"),TEXT("An eligible critical basic attack places a powerful seal, releases a seeking phoenix and triggers a landing followed by three fire eruptions. Every attack retains captured banked heat."));
        return Out;
    }();
    return Definitions;
}
const FDefinition* Find(FName Id)
{return GetDefinitions().FindByPredicate([Id](const FDefinition& D){return D.Id==Id;});}
TArray<const FDefinition*> ForParent(FName Parent)
{
    TArray<const FDefinition*> Out;
    for(const FDefinition& D:GetDefinitions())if(D.ParentId==Parent)Out.Add(&D);
    return Out;
}
bool SupportsParent(FName Parent)
{return GetDefinitions().ContainsByPredicate([Parent](const FDefinition& D){return D.ParentId==Parent;});}
}
