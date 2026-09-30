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
        Add(TEXT("Thunderbolt"),TEXT("StormSovereign"),1,TEXT("Storm Sovereign"),TEXT("Lightning branches visibly through a large network of distinct enemies. Stormchain extends the network."));
        Add(TEXT("Thunderbolt"),TEXT("Thunderhead"),2,TEXT("Thunderhead"),TEXT("Establish a short-lived storm over an enemy group. Bolts move between its enemies before a final concentrated discharge."));
        Add(TEXT("StaticField"),TEXT("StormCage"),1,TEXT("Storm Cage"),TEXT("The traveling core unfolds into rotating storm nodes joined by damaging electrical arcs."));
        Add(TEXT("StaticField"),TEXT("BallLightning"),2,TEXT("Ball Lightning"),TEXT("A pursuing lightning sphere sends satellite sparks toward separate enemies before its final discharge."));
        Add(TEXT("IonSparks"),TEXT("LivingLightning"),1,TEXT("Living Lightning"),TEXT("Critical basic attacks launch a serpentine discharge that travels through several distinct enemies."));
        Add(TEXT("IonSparks"),TEXT("StormLoom"),2,TEXT("Storm Loom"),TEXT("Sparks briefly link struck enemies. A timed electrical surge travels through those links without creating new links."));
        Add(TEXT("BloodNova"),TEXT("CrimsonMaelstrom"),1,TEXT("Crimson Maelstrom"),TEXT("Serrated blood crescents spiral outward, damaging and bleeding enemies along their moving paths."));
        Add(TEXT("BloodNova"),TEXT("SanguineSpears"),2,TEXT("Sanguine Spears"),TEXT("Form a crown of blood spears, then launch them at separate enemies, prioritizing bleeding targets."));
        Add(TEXT("FrostNova"),TEXT("WintersCrown"),1,TEXT("Winter's Crown"),TEXT("A crown of ice lances launches outward and erupts into crystal formations at its destinations."));
        Add(TEXT("FrostNova"),TEXT("GlacialRupture"),2,TEXT("Glacial Rupture"),TEXT("An advancing frost front leaves crystals among enemies, then shatters them in a coordinated wave."));
        Add(TEXT("TidalWave"),TEXT("PoseidonsCharge"),1,TEXT("Poseidon's Charge"),TEXT("Spectral sea horses charge across parallel lanes and break into crashing surf."));
        Add(TEXT("TidalWave"),TEXT("BreakerOfShores"),2,TEXT("Breaker of Shores"),TEXT("A deep wave advances, curls upward, and crashes down beyond its initial impact."));
        Add(TEXT("Undertow"),TEXT("SovereignCurrent"),1,TEXT("Sovereign Current"),TEXT("Rotating outward currents sweep around you, opening space through controlled surges. Protected enemies resist displacement."));
        Add(TEXT("Undertow"),TEXT("AbyssalGeysers"),2,TEXT("Abyssal Geysers"),TEXT("Water eruptions form around you and send fronts outward, pushing ordinary enemies away."));
        Add(TEXT("Riptide"),TEXT("PoseidonsTrident"),1,TEXT("Poseidon's Trident"),TEXT("Every fifth basic attack releases three water prongs that diverge through separate lanes and converge in a distant impact."));
        Add(TEXT("Riptide"),TEXT("SerpentWake"),2,TEXT("Serpent Wake"),TEXT("Every fifth basic attack releases a water serpent along a curved piercing route, ending in a breaching splash."));
        Add(TEXT("Retaliation"),TEXT("BronzeAvenger"),1,TEXT("Bronze Avenger"),TEXT("Losing Life manifests a spectral guardian that sweeps nearby enemies and follows with a forward strike."));
        Add(TEXT("Retaliation"),TEXT("SpearTribunal"),2,TEXT("Spear Tribunal"),TEXT("Losing Life raises a fan of spectral spears that thrust outward in sequence."));
        Add(TEXT("SacredGround"),TEXT("AthenasProcession"),1,TEXT("Athena's Procession"),TEXT("A moving sanctuary surrounds you with marching spectral figures that deliver shared offensive pulses. Healing keeps its separate limit."));
        Add(TEXT("SacredGround"),TEXT("PillarsOfJudgment"),2,TEXT("Pillars of Judgment"),TEXT("Luminous pillars deliver coordinated strikes across the sanctuary. Their attacks share its damage budget; healing is unchanged."));
        Add(TEXT("DivineReprisal"),TEXT("SentinelsOfLight"),1,TEXT("Sentinels of Light"),TEXT("Every fourth basic attack forms spectral blades that briefly guard your perimeter before launching."));
        Add(TEXT("DivineReprisal"),TEXT("PrismaticJudgment"),2,TEXT("Prismatic Judgment"),TEXT("Sacred bolts establish impact points that release a second barrage through captured lanes."));
        Add(TEXT("AsphodelLegion"),TEXT("PhalanxOfTheDead"),1,TEXT("Phalanx of the Dead"),TEXT("Warriors march in small spear formations, brace, and strike in synchronized thrusts before repositioning."));
        Add(TEXT("AsphodelLegion"),TEXT("MyrmidonCharge"),2,TEXT("Myrmidon Charge"),TEXT("Spectral hoplites make committed charges and sweeping landings before returning to melee."));
        Add(TEXT("ShadesOfStyx"),TEXT("ChoirOfLament"),1,TEXT("Choir of Lament"),TEXT("Wailing shades release traveling spectral waves that carry their learned curse effects."));
        Add(TEXT("ShadesOfStyx"),TEXT("SoulWeavers"),2,TEXT("Soul Weavers"),TEXT("Ghosts form temporary soul tethers to enemies, then converge in coordinated spectral strikes."));
        Add(TEXT("OssuaryArchers"),TEXT("BoneBallistae"),1,TEXT("Bone Ballistae"),TEXT("Archers deploy as spectral siege bows for deliberate piercing volleys, then resume following you."));
        Add(TEXT("OssuaryArchers"),TEXT("RainOfTheOssuary"),2,TEXT("Rain of the Ossuary"),TEXT("Archers fire upward in coordinated volleys that land as bone-arrow rain over captured enemy positions."));
        Add(TEXT("GraveCaptain"),TEXT("ColossusOfTheGrave"),1,TEXT("Colossus of the Grave"),TEXT("Your captain becomes an armored colossus with sweeping strikes and committed ground slams."));
        Add(TEXT("GraveCaptain"),TEXT("StandardOfTheFallen"),2,TEXT("Standard of the Fallen"),TEXT("Your captain carries a spectral standard and alternates melee with a temporary charging formation of apparitions."));
        Add(TEXT("SoulHarvest"),TEXT("FerrymansPassage"),1,TEXT("Ferryman's Passage"),TEXT("Harvested spirits ride temporary ghostly skiffs through enemy formations, keeping their learned attacks and lifetime."));
        Add(TEXT("SoulHarvest"),TEXT("ReapingHost"),2,TEXT("Reaping Host"),TEXT("Harvested ghosts become reapers that dash through targets in coordinated passes before resuming pursuit."));
        Add(TEXT("FuneralRites"),TEXT("FuneralPyre"),1,TEXT("Funeral Pyre"),TEXT("A qualifying summon kill raises a spectral pyre that sends successive soul waves outward. These waves cannot trigger more pyres."));
        Add(TEXT("FuneralRites"),TEXT("DirgeOfTheFallen"),2,TEXT("Dirge of the Fallen"),TEXT("A qualifying summon kill releases a mourning procession that travels toward nearby enemies and ends in a funeral detonation."));
        Add(TEXT("AlphaPack"),TEXT("HoundsOfHades"),1,TEXT("Hounds of Hades"),TEXT("Your wolves take multi-headed spectral forms and alternate pursuit with coordinated pounces and sweeping bites."));
        Add(TEXT("AlphaPack"),TEXT("MoonHunt"),2,TEXT("Moon Hunt"),TEXT("Wolf attacks mark prey. The pack periodically rushes toward distinct marked enemies together."));
        Add(TEXT("Thornlash"),TEXT("HydraVines"),1,TEXT("Hydra Vines"),TEXT("Articulated vine heads strike independently targeted enemies. Learned branches visibly grow from their struck targets to new enemies."));
        Add(TEXT("Thornlash"),TEXT("LabyrinthOfThorns"),2,TEXT("Labyrinth of Thorns"),TEXT("Vines connect selected enemy positions into a temporary living network, then contract in a cutting sequence."));
        Add(TEXT("BirdSwarm"),TEXT("StymphalianFlight"),1,TEXT("Stymphalian Flight"),TEXT("Birds launch from your circling flock at separate enemies, pierce through them, and return to the ring."));
        Add(TEXT("BirdSwarm"),TEXT("MurderOfTheStorm"),2,TEXT("Murder of the Storm"),TEXT("Your circling birds divide into traveling flocks that sweep nearby enemy groups before reforming around you."));
        Add(TEXT("StoneWard"),TEXT("TitansBoulder"),1,TEXT("Titan's Boulder"),TEXT("Your intact clockwise-orbiting stones periodically raise and launch large rolling boulders toward enemy groups."));
        Add(TEXT("StoneWard"),TEXT("MountainsEmbrace"),2,TEXT("Mountain's Embrace"),TEXT("Your orbiting stones become heavy monoliths with grounded impact effects. Every new contact can still hit."));
        Add(TEXT("EmberFan"),TEXT("BreathOfTyphon"),1,TEXT("Breath of Typhon"),TEXT("An animated dragon-shaped fire stream sweeps a controlled arc during a finite attack window."));
        Add(TEXT("EmberFan"),TEXT("PhoenixDescent"),2,TEXT("Phoenix Descent"),TEXT("A phoenix travels through the crowd, rises, and dives into captured ground, leaving a brief fire footprint."));
        Add(TEXT("CinderTrail"),TEXT("RoadOfPhlegethon"),1,TEXT("Road of Phlegethon"),TEXT("Your movement paints a connected molten river. Flame surges advance along its path without multiplying overlapping trail hits."));
        Add(TEXT("CinderTrail"),TEXT("AshenPursuers"),2,TEXT("Ashen Pursuers"),TEXT("Embers gather into small creatures that peel away from your trail, pursue nearby enemies, and expire."));
        Add(TEXT("FaultLine"),TEXT("TitansUprising"),1,TEXT("Titan's Uprising"),TEXT("The advancing fissure raises sequential stone eruptions and ends in a massive uplift."));
        Add(TEXT("FaultLine"),TEXT("MoltenDivide"),2,TEXT("Molten Divide"),TEXT("A molten cleft carries visible Earth-damage pulses along its length, then closes in a final rupture. It does not apply Burning."));
        Add(TEXT("GraniteRing"),TEXT("CrownOfTheMountain"),1,TEXT("Crown of the Mountain"),TEXT("An expanding formation of stone slabs rolls through the crowd. Learned Return Wave brings the formation back."));
        Add(TEXT("GraniteRing"),TEXT("SeismicCrucible"),2,TEXT("Seismic Crucible"),TEXT("A temporary stone perimeter collapses inward in sequence and ends in a central eruption."));
        Add(TEXT("MoonScythe"),TEXT("HarvestOrbit"),1,TEXT("Harvest Orbit"),TEXT("Every crescent circles its destination in a shrinking cutting orbit before departing. Keeps Lunar Volley and learned Return Flight."));
        Add(TEXT("MoonScythe"),TEXT("SelenesDescent"),2,TEXT("Selene's Descent"),TEXT("Every crescent rises into formation, then descends through a separate cutting lane. Keeps Lunar Volley and learned Return Flight."));
        Add(TEXT("PestilentBloom"),TEXT("WanderingPlague"),1,TEXT("Wandering Plague"),TEXT("A moving grove advances on enemy concentrations with visible roots, grows, attacks, and withers."));
        Add(TEXT("PestilentBloom"),TEXT("GardenOfPersephone"),2,TEXT("Garden of Persephone"),TEXT("Connected flowers open into a living network and release coordinated spore attacks with a shared damage budget."));
        Add(TEXT("FrozenSpikes"),TEXT("GlacialColonnade"),1,TEXT("Glacial Colonnade"),TEXT("Sequential ice pillars advance along a lane, then fracture into forward traveling shards."));
        Add(TEXT("FrozenSpikes"),TEXT("WintersPursuit"),2,TEXT("Winter's Pursuit"),TEXT("Ice fronts follow separate captured enemy positions and erupt into synchronized final clusters."));
        Add(TEXT("SearingBrand"),TEXT("TyphonsBrand"),1,TEXT("Typhon's Brand"),TEXT("An eligible critical basic attack releases a finite dragon-shaped stream at its target, using banked heat. The stream cannot create new Brands."));
        Add(TEXT("SearingBrand"),TEXT("PhoenixSeal"),2,TEXT("Phoenix Seal"),TEXT("An eligible critical basic attack places a burning seal that releases a phoenix through nearby enemies before detonating."));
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
