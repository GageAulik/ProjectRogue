#include "RoguePowerEvolution.h"

namespace RoguePowerEvolution
{
bool UsesWeaponCadence(FName Parent)
{
    return Parent==TEXT("IonSparks")||Parent==TEXT("Riptide")||Parent==TEXT("DivineReprisal")||
        Parent==TEXT("WildHunt")||Parent==TEXT("SearingBrand");
}
FSpecializationProfile Specialization(FName Parent,float Potency,float Breadth)
{
    Potency=FMath::Clamp(Potency,0.f,2.1f);Breadth=FMath::Clamp(Breadth,0.f,2.1f);
    FSpecializationProfile Result;
    if(UsesWeaponCadence(Parent))
    {
        // Keep the existing weapon-triggered scaling: the new autonomous-power
        // payoff must not silently multiply a high-cadence weapon a second time.
        Result.Damage=FMath::Max(.5f,1.f+.4f*Potency-.1f*Breadth);
        Result.Area=Parent==TEXT("SearingBrand")?1.f:FMath::Max(.5f,1.f+.2f*Breadth-.08f*Potency);
        Result.Tempo=Parent==TEXT("SearingBrand")?FMath::Max(.4f,1.f+.2f*Potency-.2f*Breadth):FMath::Max(.5f,1.f-.05f*Breadth);
        return Result;
    }
    Result.Damage=1.f+FMath::Min(.9f,.5f*Potency)-FMath::Min(.1f,.05f*Breadth);
    Result.Area=1.f+FMath::Min(.5f,.3f*Breadth)-FMath::Min(.12f,.08f*Potency);
    Result.Tempo=1.f-FMath::Min(.2f,.1f*Breadth);
    return Result;
}
FName MakeId(FName Parent,const TCHAR* Key)
{
    return FName(*(TEXT("PowerEvolution.")+Parent.ToString()+TEXT(".")+Key));
}

const TArray<FDefinition>& GetDefinitions()
{
    static const TArray<FDefinition> Definitions=[]
    {
        TArray<FDefinition> Result;
        const auto Add=[&](const TCHAR* Parent,const TCHAR* Key,const TCHAR* Name,const TCHAR* Description)
        {
            Result.Add({MakeId(Parent,Key),FName(Parent),Name,Description});
        };
        Add(TEXT("Thunderbolt"),TEXT("Conduction"),TEXT("Conduction"),TEXT("When Thunderbolt strikes an electrified enemy, discharge 40% of its hit damage to up to 3 other enemies within 140 range. Once per cast."));
        Add(TEXT("Thunderbolt"),TEXT("StormMemory"),TEXT("Storm Memory"),TEXT("Each Thunderbolt strike Echoes once after 0.45s against the same surviving enemy."));
        Add(TEXT("StaticField"),TEXT("Echo"),TEXT("Resonant Pulse"),TEXT("Every third Static Field pulse Echoes once after 0.6s."));
        Add(TEXT("StaticField"),TEXT("Perimeter"),TEXT("Charged Perimeter"),TEXT("Enemies in Static Field's outer half are slowed by 65% for 3s and take 15% more Static Field damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("IonSparks"),TEXT("Grounding"),TEXT("Grounding"),TEXT("When Ion Sparks reaches another enemy, electrify the original enemy for 3s: +15% lightning damage taken."));
        Add(TEXT("IonSparks"),TEXT("Fork"),TEXT("Forked Spark"),TEXT("Ion Sparks jumps to a second distinct enemy within 450 range, dealing 50% of the first spark's damage."));
        Add(TEXT("OlympianTempest"),TEXT("StormFocus"),TEXT("Storm Focus"),TEXT("Each storm strike Echoes once after 0.4s against the same surviving enemy."));
        Add(TEXT("OlympianTempest"),TEXT("StormBrand"),TEXT("Storm Brand"),TEXT("Enemies struck by Olympian Tempest are electrified for 3s: +15% lightning damage taken."));
        Add(TEXT("BloodNova"),TEXT("BloodPrice"),TEXT("Blood Price"),TEXT("For each already bleeding enemy hit by Blood Nova, restore +0.1 Life, up to +0.3 Life. Healing cooldown: 12s."));
        Add(TEXT("BloodNova"),TEXT("OpenWounds"),TEXT("Open Wounds"),TEXT("Against already bleeding enemies, Blood Nova applies a 100% stronger bleed for 3s. Bleeds refresh the strongest effect."));
        Add(TEXT("WrathOfAres"),TEXT("BloodInheritance"),TEXT("Blood Inheritance"),TEXT("Wrath of Ares explosions also apply bleeding for 3s, dealing 3 damage per second before power scaling. Bleeds refresh the strongest effect."));
        Add(TEXT("WrathOfAres"),TEXT("LastRites"),TEXT("Last Rites"),TEXT("The explosion Echoes once after 0.6s at its original center."));
        Add(TEXT("FrostNova"),TEXT("Brittle"),TEXT("Brittle"),TEXT("Frost Nova deals 25% more hit damage to enemies that are already chilled or slowed."));
        Add(TEXT("FrostNova"),TEXT("ColdSnap"),TEXT("Cold Snap"),TEXT("Frost Nova Echoes once after 0.65s at its original center with 70% radius."));
        Add(TEXT("EternalWinter"),TEXT("Whiteout"),TEXT("Whiteout"),TEXT("The blizzard Echoes once after 0.75s at its original center."));
        Add(TEXT("EternalWinter"),TEXT("WinterShelter"),TEXT("Winter Shelter"),TEXT("Casting Eternal Winter grants 15% damage reduction for 2s. Repeated casts refresh the duration."));
        Add(TEXT("TidalWave"),TEXT("Ebb"),TEXT("Ebb"),TEXT("Tidal Wave Echoes once after 0.7s at its original center."));
        Add(TEXT("TidalWave"),TEXT("Crest"),TEXT("Crest"),TEXT("Tidal Wave pushes ordinary enemies up to 65 distance away. Struck enemies take 15% more Tidal Wave damage for 3s. Solid terrain stops the push; elites and bosses cannot be pushed."));
        Add(TEXT("Undertow"),TEXT("RiptideWell"),TEXT("Deep Undertow"),TEXT("Undertow knocks ordinary enemies 60 distance farther away, up to 150 total. Ordinary enemies hit take 15% more Undertow damage for 3s. Solid terrain stops the knockback; elites, bosses and intact shield-ring members cannot be knocked back."));
        Add(TEXT("Undertow"),TEXT("Pressure"),TEXT("Crushing Pressure"),TEXT("Enemies in Undertow's inner half take 25% more damage from the pulse."));
        Add(TEXT("Riptide"),TEXT("TwinWake"),TEXT("Twin Wake"),TEXT("Riptide creates two side waves, 140 distance to either side, each with 100 radius and 30% damage."));
        Add(TEXT("Riptide"),TEXT("RecedingWater"),TEXT("Receding Water"),TEXT("Riptide Echoes once after 0.6s at its original center."));
        Add(TEXT("Deluge"),TEXT("Aftertide"),TEXT("Aftertide"),TEXT("Deluge Echoes once after 1s at its original center. The Echo grants no additional healing."));
        Add(TEXT("Deluge"),TEXT("Sanctuary"),TEXT("Calm Waters"),TEXT("If you remain within the original surge after 1s, restore +0.2 Life. Healing cooldown: 12s."));
        Add(TEXT("Retaliation"),TEXT("Counterblast"),TEXT("Counterblast"),TEXT("Retaliation Echoes once after 0.5s at its original center."));
        Add(TEXT("Retaliation"),TEXT("Resolve"),TEXT("Resolve"),TEXT("When Retaliation triggers, gain 15% damage reduction for 1.5s. Repeated triggers refresh the duration."));
        Add(TEXT("SacredGround"),TEXT("Consecration"),TEXT("Consecration"),TEXT("Sacred Ground Echoes once after 0.8s at its original center. The Echo grants no additional healing."));
        Add(TEXT("SacredGround"),TEXT("Mercy"),TEXT("Mercy"),TEXT("For each enemy hit by Sacred Ground, restore +0.1 additional Life, up to +0.2 Life. Healing cooldown: 12s."));
        Add(TEXT("DivineReprisal"),TEXT("Binding"),TEXT("Binding Light"),TEXT("Sacred bolts slow enemies by 25% for 2s. Affected enemies take 15% more Divine Reprisal damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("DivineReprisal"),TEXT("Crossfire"),TEXT("Crossfire"),TEXT("Aim the two sacred bolts at distinct nearby enemies within 700 range when available."));
        Add(TEXT("UnbrokenOath"),TEXT("EarlyOath"),TEXT("Vigilant Oath"),TEXT("Unbroken Oath can trigger below 45% Life instead of 35%. Its existing cooldown still applies."));
        Add(TEXT("UnbrokenOath"),TEXT("Respite"),TEXT("Respite"),TEXT("After Unbroken Oath triggers, restore +0.1 Life after 1s, 2s and 3s. Healing sequence cooldown: 40s."));
        Add(TEXT("WildHunt"),TEXT("BarbedFlight"),TEXT("Barbed Flight"),TEXT("Wild Hunt's original arrows apply bleeding for 3s, dealing 3 damage per second before power scaling. Split arrows do not bleed. Bleeds refresh the strongest effect."));
        Add(TEXT("WildHunt"),TEXT("ScatteringHunt"),TEXT("Scattering Hunt"),TEXT("A Wild Hunt arrow's first impact creates two weaker arrows dealing 35% damage. These arrows cannot split again or trigger basic attack effects."));
        Add(TEXT("FuneralRites"),TEXT("Mourning"),TEXT("Mourning"),TEXT("The funeral burst Echoes once after 0.7s at its original center."));
        Add(TEXT("FuneralRites"),TEXT("Communion"),TEXT("Communion"),TEXT("When Funeral Rites triggers, restore +0.1 Life. Healing cooldown: 8s."));
        Add(TEXT("StolenTime"),TEXT("TimeEcho"),TEXT("Time Echo"),TEXT("The time pulse Echoes once after 1s at its original center."));
        Add(TEXT("StolenTime"),TEXT("BorrowedMoment"),TEXT("Borrowed Moment"),TEXT("After the time pulse, gain +15% movement speed for 1.5s. Temporary movement bonuses combine up to +20%. Repeated pulses refresh the duration."));
        Add(TEXT("EmberFan"),TEXT("Flashover"),TEXT("Flashover"),TEXT("Ember Fan deals 35% more hit damage to enemies that are already burning."));
        Add(TEXT("EmberFan"),TEXT("Backdraft"),TEXT("Backdraft"),TEXT("The fire cone Echoes once after 0.35s at its original position and direction."));
        Add(TEXT("CinderTrail"),TEXT("BankedHeat"),TEXT("Banked Heat"),TEXT("Each consecutive trail hit against an enemy adds 10% damage, up to 50%. The bonus resets when that enemy leaves the fire."));
        Add(TEXT("CinderTrail"),TEXT("ClingingAsh"),TEXT("Clinging Ash"),TEXT("Trail hits slow enemies by 20% for 1s and make them take 15% more Cinder Trail damage during that time. Elites and bosses resist the slow. Overlapping patches share one damage interval."));
        Add(TEXT("FaultLine"),TEXT("Aftershock"),TEXT("Aftershock"),TEXT("After the fissure finishes, it Echoes once along the same path after 0.5s. Each fissure hits each enemy once."));
        Add(TEXT("FaultLine"),TEXT("Fracture"),TEXT("Fracture"),TEXT("Enemies struck by Fault Line take 15% more Fault Line damage for 2s. Repeated hits refresh the effect."));
        Add(TEXT("GraniteRing"),TEXT("ReturnWave"),TEXT("Return Wave"),TEXT("After expanding, the stone ring contracts with 50% damage. Each enemy can be struck once during each pass."));
        Add(TEXT("GraniteRing"),TEXT("Resonance"),TEXT("Stone Resonance"),TEXT("Enemies struck in Granite Ring's outer half are slowed by 25% for 2s and take 15% more Granite Ring damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("MoonScythe"),TEXT("ReturnFlight"),TEXT("Return Flight"),TEXT("At maximum distance or on hitting terrain, the crescent returns to you at 50% damage, following you as you move. It hits each enemy once per pass and returns through terrain without dealing damage inside it."));
        Add(TEXT("MoonScythe"),TEXT("Moonwake"),TEXT("Moonwake"),TEXT("Crescent hits slow enemies by 25% for 2s and make them take 15% more Moon Scythe damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("PestilentBloom"),TEXT("Contagion"),TEXT("Contagion"),TEXT("When an enemy dies inside a bloom, spread Decay to up to 3 other enemies within 100 range. Once per second across all blooms; Decay refreshes its strongest effect."));
        Add(TEXT("PestilentBloom"),TEXT("Wither"),TEXT("Wither"),TEXT("Enemies hit inside a bloom are slowed by 20% for 1s and take 15% more Pestilent Bloom damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("FrozenSpikes"),TEXT("SecondEruption"),TEXT("Second Eruption"),TEXT("The eruption Echoes once after 0.4s at the original marked ground."));
        Add(TEXT("FrozenSpikes"),TEXT("Brittle"),TEXT("Brittle Ice"),TEXT("Frozen Spikes deals 25% more hit damage to enemies that are already chilled or slowed."));
        Add(TEXT("SearingBrand"),TEXT("Flashover"),TEXT("Kindled Burst"),TEXT("Branding an already burning enemy creates a 90-radius burst dealing 35% of the brand's hit damage. The burst cannot trigger another brand."));
        Add(TEXT("SearingBrand"),TEXT("LingeringBrand"),TEXT("Lingering Brand"),TEXT("Searing Brand's burning lasts 5s instead of 3s. Repeated burning refreshes the strongest effect."));
        Add(TEXT("Thornlash"),TEXT("Branching"),TEXT("Branching Vines"),TEXT("Each primary vine sends branches from its target to up to 2 other enemies within 100 range, outside the primary paths. Branches grow for 0.18s and deal 40% damage along their paths. Each enemy is hit once per cast; branches cannot branch again."));
        Add(TEXT("Thornlash"),TEXT("Barbs"),TEXT("Hooked Barbs"),TEXT("Thornlash applies bleeding for 3s, dealing 20% of each hit's damage per second. Weaker branches apply weaker bleeds. Bleeds refresh the strongest effect."));
        Add(TEXT("BirdSwarm"),TEXT("Harrier"),TEXT("Harrier Flight"),TEXT("Every third Bird Swarm pulse deals 90% more damage."));
        Add(TEXT("BirdSwarm"),TEXT("Hamstring"),TEXT("Clipping Wings"),TEXT("Bird Swarm pulses slow enemies by 20% for 1s and make them take 15% more Bird Swarm damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("StoneWard"),TEXT("ChargedImpact"),TEXT("Charged Impact"),TEXT("Every third hit from each rock deals 90% more damage and slows its target by 30% for 1s. Elites and bosses resist the slow."));
        Add(TEXT("StoneWard"),TEXT("Shards"),TEXT("Stone Shards"),TEXT("Each rock contact sends one shard at another enemy within 90 range, dealing 30% damage. Shards cannot create more shards and do not prevent later rock contact damage."));
        Add(TEXT("AsphodelLegion"),TEXT("Cleave"),TEXT("Legion Cleave"),TEXT("Every third warrior attack cleaves up to 2 additional enemies within 80 range for 90% damage."));
        Add(TEXT("AsphodelLegion"),TEXT("ShieldWall"),TEXT("Shield Wall"),TEXT("While within 240 distance of you, Asphodel Legion warriors take 35% less damage and deal 15% more damage."));
        Add(TEXT("ShadesOfStyx"),TEXT("Haunting"),TEXT("Haunting"),TEXT("Ghost attacks make their target take 20% more summon damage for 3s, replacing the usual 10%. Repeated hits refresh the effect."));
        Add(TEXT("ShadesOfStyx"),TEXT("SoulChill"),TEXT("Soul Chill"),TEXT("Ghost attacks slow enemies by 25% for 1s and make them take 20% more Shades of Styx damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("OssuaryArchers"),TEXT("BarbedArrow"),TEXT("Barbed Arrows"),TEXT("Bone arrows apply bleeding for 3s, dealing 25% of the arrow's damage per second. Bleeds refresh the strongest effect."));
        Add(TEXT("OssuaryArchers"),TEXT("Crossfire"),TEXT("Archer Crossfire"),TEXT("Every third archer attack Echoes once after 0.2s against the same surviving target."));
        Add(TEXT("GraveCaptain"),TEXT("CommandingBlow"),TEXT("Commanding Blow"),TEXT("Every third captain attack deals 100% more damage."));
        Add(TEXT("GraveCaptain"),TEXT("CrushingBlow"),TEXT("Crushing Blow"),TEXT("Captain attacks slow enemies by 30% for 1.5s and make them take 20% more Grave Captain damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("AlphaPack"),TEXT("PackTactics"),TEXT("Pack Tactics"),TEXT("Wolf attacks deal 20% more damage while another wolf is within 150 distance of the attacker."));
        Add(TEXT("AlphaPack"),TEXT("Hamstring"),TEXT("Hamstring"),TEXT("Wolf bites slow enemies by 25% for 1s and make them take 10% more Alpha Pack damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("ArmyOfForgotten"),TEXT("VeteranCleave"),TEXT("Veteran Cleave"),TEXT("Every third veteran attack cleaves up to 2 additional enemies within 80 range for 90% damage."));
        Add(TEXT("ArmyOfForgotten"),TEXT("LastStand"),TEXT("Last Stand"),TEXT("Veterans below 50% Life deal 60% more attack damage and take 30% less damage."));
        Add(TEXT("ProcessionOfStyx"),TEXT("GraveChill"),TEXT("Grave Chill"),TEXT("Procession ghosts slow enemies by 30% for 1.5s and make them take 20% more Procession of Styx damage during that time. Elites and bosses resist the slow."));
        Add(TEXT("ProcessionOfStyx"),TEXT("HauntingEcho"),TEXT("Haunting Echo"),TEXT("Every third Procession ghost attack Echoes once after 0.2s using the captured attack shape."));
        Add(TEXT("SoulHarvest"),TEXT("SoulRend"),TEXT("Soul Rend"),TEXT("Harvested ghosts apply bleeding for 3s, dealing 20% of their attack damage per second. Bleeds refresh the strongest effect."));
        Add(TEXT("SoulHarvest"),TEXT("HarvestEcho"),TEXT("Harvest Echo"),TEXT("Every third harvested ghost attack Echoes once after 0.2s using the captured attack shape."));
        // Append new upgrades so existing run arrays and catalog identities keep
        // their original indices.
        Add(TEXT("MoonScythe"),TEXT("TwinMoons"),TEXT("Lunar Volley"),TEXT("Each rank adds one simultaneous crescent in a narrow spread. Each crescent deals 70% of the usual damage and gains your Moon Scythe upgrades. Can be learned repeatedly."));
        return Result;
    }();
    return Definitions;
}

const FDefinition* Find(FName Id)
{
    // Unknown IDs remain unknown; never parse arbitrary strings into a parent.
    static const TMap<FName,int32> Index=[]
    {
        TMap<FName,int32> Result;
        const auto& Definitions=GetDefinitions();
        for(int32 I=0;I<Definitions.Num();++I)Result.Add(Definitions[I].Id,I);
        return Result;
    }();
    const int32* Found=Index.Find(Id);
    return Found?&GetDefinitions()[*Found]:nullptr;
}

bool MeetsCapabilities(FName Id,TFunctionRef<int32(FName)> Rank,float RepeatPeriod)
{
    const auto* Definition=Find(Id);if(!Definition)return true;
    const FName Parent=Definition->ParentId;
    const auto Has=[&](const TCHAR* Source,const TCHAR* Key){return Rank(Source)>0&&Rank(MakeId(Source,Key))>0;};
    const auto Other=[&](std::initializer_list<const TCHAR*> Sources)
    {for(const TCHAR* Source:Sources)if(Parent!=FName(Source)&&Rank(Source)>0)return true;return false;};
    if(Id==MakeId(TEXT("Thunderbolt"),TEXT("Conduction")))
        return Rank(TEXT("StaticField"))>0||Has(TEXT("IonSparks"),TEXT("Grounding"))||Has(TEXT("OlympianTempest"),TEXT("StormBrand"));
    if(Id==MakeId(TEXT("EmberFan"),TEXT("Flashover")))
        return RepeatPeriod<3.f||Has(TEXT("EmberFan"),TEXT("Backdraft"))||Other({TEXT("CinderTrail"),TEXT("SearingBrand")});
    if(Id==MakeId(TEXT("BloodNova"),TEXT("BloodPrice"))||Id==MakeId(TEXT("BloodNova"),TEXT("OpenWounds")))
        return RepeatPeriod<3.f||Rank(TEXT("Rend"))>0||Has(TEXT("WrathOfAres"),TEXT("BloodInheritance"))||
            Has(TEXT("WildHunt"),TEXT("BarbedFlight"))||Has(TEXT("Thornlash"),TEXT("Barbs"))||
            Has(TEXT("OssuaryArchers"),TEXT("BarbedArrow"))||Has(TEXT("SoulHarvest"),TEXT("SoulRend"));
    const bool Frost=Id==MakeId(TEXT("FrostNova"),TEXT("Brittle")),Spikes=Id==MakeId(TEXT("FrozenSpikes"),TEXT("Brittle"));
    if(Frost||Spikes)
        return RepeatPeriod<(Frost?3.f:2.f)||Has(Frost?TEXT("FrostNova"):TEXT("FrozenSpikes"),Frost?TEXT("ColdSnap"):TEXT("SecondEruption"))||
            Other({TEXT("FrostNova"),TEXT("Winterbite"),TEXT("GlacialTrail"),TEXT("EternalWinter"),TEXT("TidalWave"),TEXT("Undertow"),
                TEXT("Riptide"),TEXT("Deluge"),TEXT("UnbrokenOath"),TEXT("StolenTime"),TEXT("Thornlash"),TEXT("FrozenSpikes")})||
            Rank(TEXT("StaticField"))>0||
            Has(TEXT("CinderTrail"),TEXT("ClingingAsh"))||Has(TEXT("GraniteRing"),TEXT("Resonance"))||Has(TEXT("PestilentBloom"),TEXT("Wither"))||
            Has(TEXT("MoonScythe"),TEXT("Moonwake"))||Has(TEXT("DivineReprisal"),TEXT("Binding"))||Has(TEXT("BirdSwarm"),TEXT("Hamstring"))||
            Has(TEXT("StoneWard"),TEXT("ChargedImpact"))||Has(TEXT("ShadesOfStyx"),TEXT("SoulChill"))||Has(TEXT("GraveCaptain"),TEXT("CrushingBlow"))||
            Has(TEXT("AlphaPack"),TEXT("Hamstring"))||Has(TEXT("ProcessionOfStyx"),TEXT("GraveChill"));
    return true;
}

FString CapabilityRequirementText(FName Id)
{
    if(Id==MakeId(TEXT("Thunderbolt"),TEXT("Conduction")))return TEXT("Requires Static Field, Ion Sparks with Grounding, or Olympian Tempest with Storm Brand.");
    if(Id==MakeId(TEXT("EmberFan"),TEXT("Flashover")))return TEXT("Requires another source of burning, Backdraft, or a fire-cone cooldown shorter than 3s.");
    if(Id==MakeId(TEXT("BloodNova"),TEXT("BloodPrice"))||Id==MakeId(TEXT("BloodNova"),TEXT("OpenWounds")))return TEXT("Requires another source of bleeding or a Blood Nova cooldown shorter than 3s.");
    if(Id==MakeId(TEXT("FrostNova"),TEXT("Brittle")))return TEXT("Requires another source of chill or slow, Cold Snap, or a Frost Nova cooldown shorter than 3s.");
    if(Id==MakeId(TEXT("FrozenSpikes"),TEXT("Brittle")))return TEXT("Requires another source of chill or slow, Second Eruption, or a Frozen Spikes cooldown shorter than 2s.");
    return FString();
}
}
