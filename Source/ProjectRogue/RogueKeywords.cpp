#include "RogueKeywords.h"

const TArray<FRogueKeyword>& RogueKeywords::Catalog()
{
    static const TArray<FRogueKeyword> Entries={
        {TEXT("AmbrosialSpring"),TEXT("Ambrosial Spring"),TEXT("One exploration destination in each descent. Choose either +1 Life regeneration per second or +20 Maximum Life for that run. Neither choice immediately restores Life. The gift resets next run and uses no power slot."),{}},
        {TEXT("PowerScroll"),TEXT("Power Scroll"),TEXT("Choose one new power from up to three offers. Each run has two exploration scrolls and four scrolls from designated timed encounters. Your weapon uses no power slot. Level-ups improve your weapon, acquired powers and passives."),{TEXT("Power Scrolls")}},
        {TEXT("DirectHit"),TEXT("Direct hit"),TEXT("An attack's direct contact with an enemy. Named equipment triggers exclude damage over time, splash, split children and Echoes. Triggered equipment damage cannot trigger another equipment effect."),{TEXT("direct hits"),TEXT("direct spear hit"),TEXT("direct staff hit"),TEXT("direct arrow hit"),TEXT("direct sword hit"),TEXT("direct critical arrow hit")}},
        {TEXT("Quarry"),TEXT("Quarry"),TEXT("The single living target most recently marked by Pursuer's Knot. Direct acquired-power hits deal 15% more damage to it for 3s. Marking another target replaces the previous quarry; periodic damage is unchanged."),{}},
        {TEXT("Decay"),TEXT("Decay"),TEXT("Magic damage over time. The effect states its damage and duration. The strongest active Decay is retained; repeated applications can refresh its duration but do not create additional stacks."),{}},
        {TEXT("BasicAttack"),TEXT("Basic attack"),TEXT("Your character's normal weapon attack. Attack speed controls how often it repeats. Basic attack range controls how far it reaches. Powers and summons have their own attacks."),{TEXT("basic attacks"),TEXT("sword attack"),TEXT("spear attack")}},
        {TEXT("BasicDamage"),TEXT("Basic attack damage"),TEXT("Damage dealt by a normal weapon hit before the target's defenses. Critical hits and conditional effects can change that hit. Summon damage is separate."),{TEXT("base damage")}},
        {TEXT("Strength"),TEXT("Strength"),TEXT("Improves basic attack damage. Gear and talent descriptions show this bonus as Basic attack damage. Summon damage is separate."),{}},
        {TEXT("AttackSpeed"),TEXT("Attack speed"),TEXT("Makes basic attacks repeat more often. Permanent bonuses have diminishing returns above +20% and no gameplay maximum. The build screen shows your resulting time between attacks."),{}},
        {TEXT("AttackInterval"),TEXT("Time between attacks"),TEXT("Seconds between basic attacks after all modifiers. Attack speed has no gameplay cap; a 0.001s safeguard only prevents timer failure. A pending Echo never delays the next basic attack."),{TEXT("attack interval")}},
        {TEXT("AttackRange"),TEXT("Basic attack range"),TEXT("How far your basic attack reaches. Melee attacks reach farther; ranged shots travel farther. Ordinary range bonuses cap at 5x; named bonuses apply afterward. Chain jump distance and summon range stay separate. Terrain can still stop an attack."),{TEXT("melee reach")}},
        {TEXT("AttackCycle"),TEXT("Echo"),TEXT("One reduced-damage repeat of an eligible basic attack, Power or summon attack. A root action can Echo once. Base Echo damage is 50%; bonuses add percentage points with no gameplay maximum. Echoes cannot Echo or trigger secondary effects."),{TEXT("Echoes"),TEXT("melee echoes"),TEXT("attacks per cycle"),TEXT("attack per cycle")}},
        {TEXT("Projectile"),TEXT("Basic attack projectile"),TEXT("A ranged shot such as an arrow or Staff Bolt. An Echo fires one reduced-damage root projectile after the original; it does not reproduce split or chain children."),{TEXT("basic attack projectiles"),TEXT("projectiles"),TEXT("projectile"),TEXT("arrows"),TEXT("arrow")}},
        {TEXT("Pierce"),TEXT("Pierce"),TEXT("Lets a ranged weapon projectile continue through an enemy and hit another, retaining 75% damage per pierced target. Each point adds one enemy it can pass through."),{TEXT("enemies pierced"),TEXT("pierced"),TEXT("piercing")}},
        {TEXT("ChainCount"),TEXT("Chain jumps"),TEXT("After a ranged hit, a projectile can jump to another nearby enemy. Weapon projectiles in the same volley share the jump limit. Chain jump distance controls the search; damage kept per chain controls the damage after each jump."),{TEXT("chain jump")}},
        {TEXT("ChainRange"),TEXT("Chain jump distance"),TEXT("How far a ranged projectile can search for its next chain target. It does not increase basic attack range or spell radius."),{}},
        {TEXT("ChainDamage"),TEXT("Damage kept per chain"),TEXT("The share of a projectile's incoming damage kept after each chain jump. For example, 75% means the next target takes three quarters of the previous hit's damage."),{TEXT("each chain keeps"),TEXT("retained damage")}},
        {TEXT("CritChance"),TEXT("Critical hit chance"),TEXT("The chance for a hit to become a critical hit. Critical hit damage determines how much damage that hit deals."),{TEXT("critical chance")}},
        {TEXT("CritDamage"),TEXT("Critical hit damage"),TEXT("Damage dealt by a critical hit, compared with the same ordinary hit. A displayed 150% critical hit damage means one and a half times ordinary damage."),{TEXT("critical damage"),TEXT("critical hits"),TEXT("critical hit")}},
        {TEXT("Health"),TEXT("Health"),TEXT("How much damage the affected creature can survive. Your character reaching zero health ends the descent; an enemy or summoned ally reaching zero health dies. Maximum health raises that creature's health pool. Healing restores missing health."),{TEXT("maximum health"),TEXT("healing")}},
        {TEXT("Stamina"),TEXT("Stamina"),TEXT("Improves dodge recharge. More Stamina shortens the time needed to refill a dodge charge; it does not grant another charge."),{}},
        {TEXT("DodgeCharge"),TEXT("Dodge charge"),TEXT("One available dodge. A dodge spends one charge. Dodge recharge refills spent charges one at a time."),{TEXT("dodge charges"),TEXT("dodging"),TEXT("dodge")}},
        {TEXT("DodgeRecharge"),TEXT("Dodge recharge"),TEXT("Time needed to refill your one dodge charge: 6s before bonuses, no less than 3.5s. Stamina has diminishing returns; dodge recharge bonuses add together. Power cooldown bonuses do not affect it."),{}},
        {TEXT("PowerCooldown"),TEXT("Power cooldown"),TEXT("Time before a timed power activates again. Lower time is better. Powers with a fixed tick or their own recovery rule say so in their description."),{TEXT("cooldown")}},
        {TEXT("Area"),TEXT("Attack and spell radius"),TEXT("Expands affected attack areas and spell radii. This is separate from basic attack range and chain jump distance. A power's description explains any special area rule."),{TEXT("attack / spell radius"),TEXT("spell radius"),TEXT("area radius"),TEXT("radius")}},
        {TEXT("MoveSpeed"),TEXT("Movement speed"),TEXT("How quickly your character moves. Ordinary bonuses add together with diminishing returns above +20%, up to +50% sustained movement. Temporary movement bonuses add up to another +20%. Drawbacks still apply. It does not increase attack speed or dodge recharge."),{}},
        {TEXT("Summon"),TEXT("Summon"),TEXT("An ally that fights for you. Formations and passive summons add together without a shared population limit. Timed allies leave when their summon lifetime ends."),{TEXT("summons"),TEXT("allies"),TEXT("ally")}},
        {TEXT("SummonLimit"),TEXT("Passive summon"),TEXT("An automatically maintained ally granted by equipment, a talent, a Power or a shrine. Each listed summon is added to the army; there is no shared summon limit."),{TEXT("passive summons"),TEXT("summon slots"),TEXT("army capacity"),TEXT("summon capacity")}},
        {TEXT("SummonDamage"),TEXT("Summon damage"),TEXT("Damage dealt by your summoned allies. Basic attack damage does not automatically improve it. Wolf damage can add a separate wolf-only bonus."),{TEXT("all-summon damage")}},
        {TEXT("SummonSpeed"),TEXT("Summon attack speed"),TEXT("How quickly summoned allies repeat their attacks. This does not change your basic attack speed."),{TEXT("all-summon attack speed")}},
        {TEXT("SummonHealth"),TEXT("Summon health"),TEXT("How much damage summoned allies can survive. Wolf health can add a separate wolf-only bonus."),{}},
        {TEXT("SummonLifetime"),TEXT("Summon lifetime"),TEXT("How long a timed summoned ally stays. Its green bar also drains as time runs out. Extra lifetime does not make an ally permanent."),{TEXT("summon duration")}},
        {TEXT("WolfLimit"),TEXT("Bonded wolves"),TEXT("Packwarden's Bond maintains and empowers its bonded pair. Wolves from Alpha Pack and other sources remain active in addition to them; there is no wolf limit."),{}},
        {TEXT("WolfDamage"),TEXT("Wolf damage"),TEXT("A damage bonus for summoned wolves only. It combines with summon damage; it does not improve Keiana's sword attacks."),{}},
        {TEXT("WolfHealth"),TEXT("Wolf health"),TEXT("A health bonus for summoned wolves only. It combines with summon health; it does not increase your character's health."),{}},
        {TEXT("Bleed"),TEXT("Bleeding"),TEXT("Damage dealt over time to an affected enemy. The effect states its damage and lifetime. Repeated hits can refresh bleeding; follow the source's stacking rule."),{TEXT("bleed"),TEXT("bleeding damage")}},
        {TEXT("Curse"),TEXT("Curse"),TEXT("A harmful effect placed on an enemy. A curse that says enemies take more damage increases damage received for its stated lifetime; repeated applications do not stack unless stated."),{TEXT("cursed"),TEXT("curses")}},
        {TEXT("Slow"),TEXT("Slow"),TEXT("Reduces an enemy's movement speed for the stated time. Elites and bosses can resist control; Thornlash shows their reduced strength and duration."),{TEXT("slows"),TEXT("slowed")}},
        {TEXT("Shield"),TEXT("Shield"),TEXT("Protection against damage. Some shields absorb a stated amount; Rime Ward blocks one entire hit, regardless of its damage. A timed shield expires when its duration ends. The source explains which rule applies."),{TEXT("shields")}},
        {TEXT("Rank"),TEXT("Rank"),TEXT("An upgrade to a power or talent. More ranks improve the listed effects. Talent nodes show learned / total ranks. Power rarity is separate; a rarity upgrade at Max rank does not add another rank."),{TEXT("ranks"),TEXT("max rank")}},
        {TEXT("Rarity"),TEXT("Rarity"),TEXT("Common, Magic, Rare, Unique and Legendary. Higher power rarity strengthens its rank values. Equipment rarity controls its modifier pool and possible named effects."),{}},
        {TEXT("XP"),TEXT("Run XP"),TEXT("Experience collected from pickups during a descent. It raises your run level and offers divine gifts. It resets each run and is separate from character XP."),{TEXT("XP"),TEXT("experience")}},
        {TEXT("CharacterXP"),TEXT("Character XP"),TEXT("Permanent experience earned by the character who played a run. Kills, active survival, completed trials and victory contribute. Defeat and retreat retain earned progress. Pickup XP bonuses do not increase this reward."),{TEXT("permanent XP")}},
        {TEXT("CharacterLevel"),TEXT("Character level"),TEXT("Your character's permanent progression across runs. Each character level grants one talent point. A talent reset preserves this level and all earned points."),{}},
        {TEXT("RunLevel"),TEXT("Run level"),TEXT("Your level within the current descent. Pickups increase it and grant divine blessing choices. It starts over when you begin another run; character level is permanent."),{}},
        {TEXT("TalentPoints"),TEXT("Talent points"),TEXT("Points earned from character levels. Click an available talent to spend one point on one rank. The counter shows available points / total earned: 6/12 means six points remain from twelve earned."),{TEXT("talent point")}},
        {TEXT("TalentRank"),TEXT("Talent rank"),TEXT("The number of points allocated to one talent. A 2/5 talent has two ranks learned and can receive three more. Points spent in earlier tiers across the tree unlock higher tiers."),{TEXT("talent ranks")}},
        {TEXT("Obols"),TEXT("Obols"),TEXT("Currency used for talent resets, refundable difficulty ranks, blessing charges, forging and some run offerings. Sanctuary purchases use your recovered obols. A run offering uses the run obols shown for that descent."),{TEXT("obol")}},
        {TEXT("DifficultyRank"),TEXT("Difficulty rank"),TEXT("An account-wide upgrade that makes enemies harder and improves equipment rarity. In the sanctuary, plus buys and activates one rank; minus removes the highest rank and refunds its original obol price. Each descent keeps its starting difficulty."),{TEXT("difficulty ranks")}},
        {TEXT("EnemySpawnRate"),TEXT("Enemy spawn rate"),TEXT("How often ordinary enemies arrive. Restless Host adds 10% per rank to their normal rate, up to 50%. The first minute stays unchanged; the bonus ramps in during the second minute. It does not add timed champions, Power Scrolls, trial waves or bosses. Each descent keeps its starting rank."),{TEXT("ordinary enemy spawn rate"),TEXT("Restless Host")}},
        {TEXT("EquipmentRarity"),TEXT("Equipment rarity"),TEXT("Difficulty bonuses increase the relative selection weight of Magic, Rare, Unique and Legendary equipment compared with Common. This improves the chance of better equipment; it does not add drops, guarantee a rarity, or add percentage points to a drop chance. Guaranteed minimum rarities still apply."),{TEXT("equipment rarity weight"),TEXT("loot rarity")}},
        {TEXT("BlessingReroll"),TEXT("Blessing reroll"),TEXT("Spend one run charge to replace unlocked blessing choices. Locked offers stay. Permanent capacity purchases refill your charges at the beginning of every run."),{TEXT("blessing rerolls")}},
        {TEXT("BlessingBanish"),TEXT("Banish"),TEXT("Spend one run charge to exclude a power from future offers for the rest of this run. Its current card is replaced when an alternative exists. Ranks and effects already acquired are kept. Permanent capacity refills at the start of each run."),{TEXT("banishes"),TEXT("banished")}},
        {TEXT("BlessingLock"),TEXT("Blessing lock"),TEXT("Spend one run charge to preserve the exact power, offered rank and rarity through rerolls and the next choice of the same kind. Choose another blessing to carry it forward. Taking the held blessing clears the reservation; after its promised appearance the reservation expires unless locked again."),{TEXT("blessing locks"),TEXT("lock charge"),TEXT("locks")}},
        {TEXT("Keystone"),TEXT("Keystone"),TEXT("A major permanent talent with a distinctive effect or drawback. Learn multiple keystones when your talent points, tier investment and linked prerequisites allow it."),{TEXT("keystones")}},
        {TEXT("Modifier"),TEXT("Modifier"),TEXT("A stat bonus rolled on equipment. The forge rerolls one chosen ordinary modifier; base stats, rarity and named effects stay fixed."),{TEXT("modifiers"),TEXT("affix")}},
        {TEXT("Reroll"),TEXT("Reroll"),TEXT("On the blessing screen, spend a run charge to replace unlocked choices. At the forge, pay obols to reveal a replacement for one equipment modifier, then keep the old roll or accept the new one. Later forge rerolls use the same modifier slot and cost more."),{TEXT("rerolls"),TEXT("reforge")}},
        {TEXT("Locked"),TEXT("Locked"),TEXT("A locked blessing is reserved through rerolls and the next choice of the same kind. A locked equipment item cannot be salvaged or rerolled, but can still be equipped. Equipment locks and blessing charges are separate."),{TEXT("lock item")}},
        {TEXT("Favorite"),TEXT("Favorite"),TEXT("Marks equipment for easy filtering and protects it from salvage. Favorite alone does not prevent rerolling; lock the item for forge protection."),{TEXT("favorites")}}
    };
    return Entries;
}

const FRogueKeyword* RogueKeywords::Find(FName Id)
{ return Catalog().FindByPredicate([Id](const FRogueKeyword& Entry){return Entry.Id==Id;}); }

FString RogueKeywords::Describe(FName Id,ERogueWeapon Weapon)
{
    const bool bMelee=Weapon==ERogueWeapon::Spear||Weapon==ERogueWeapon::Sword;
    if(bMelee)
    {
        if(Id==TEXT("AttackRange")) return TEXT("Makes your melee attack reach farther and broadens its attack shape, up to that weapon's limits. Ordinary range bonuses cap at 5x; named bonuses apply afterward. Every enemy within the attack can be hit. Terrain still blocks it; chain jump distance and summon range are separate.");
        if(Id==TEXT("Pierce")) return TEXT("For this melee character, a piercing modifier becomes basic attack damage. Melee attacks already hit every enemy within reach; terrain still blocks them.");
        if(Id==TEXT("ChainCount")) return TEXT("For this melee character, chain-count modifiers become attack speed. Melee attacks already hit every enemy within reach.");
        if(Id==TEXT("ChainRange")) return TEXT("For this melee character, chain-distance modifiers become basic attack range. Ranged characters use this stat to search for the next chain target.");
        if(Id==TEXT("ChainDamage")) return TEXT("For this melee character, retained-chain-damage modifiers become basic attack damage. All enemies reached by a melee attack take the same hit before their defenses.");
    }
    const auto* Entry=Find(Id); return Entry?Entry->Description:FString();
}

TArray<FRogueKeywordMatch> RogueKeywords::Match(const FString& Text)
{
    TArray<FRogueKeywordMatch> Result;
    const auto Word=[](TCHAR C){return FChar::IsAlnum(C)||C==TEXT('_');};
    for(int32 Start=0;Start<Text.Len();)
    {
        int32 BestLength=0;FName BestId;
        if(Start==0||!Word(Text[Start-1])) for(const auto& Entry:Catalog())
        {
            const auto Consider=[&](const FString& Alias)
            {
                const int32 Length=Alias.Len();
                if(Length<=BestLength||Start+Length>Text.Len()) return;
                if(Start+Length<Text.Len()&&Word(Text[Start+Length])) return;
                if(FCString::Strnicmp(*Text+Start,*Alias,Length)==0) {BestLength=Length;BestId=Entry.Id;}
            };
            Consider(Entry.Name);for(const FString& Alias:Entry.Aliases) Consider(Alias);
        }
        if(BestLength) {Result.Add({BestId,Start,BestLength});Start+=BestLength;} else ++Start;
    }
    return Result;
}

bool FRogueKeywordHistory::Open(FName Id)
{
    if(!RogueKeywords::Find(Id)||Current()==Id) return false;
    const int32 Existing=Entries.Find(Id);
    if(Existing!=INDEX_NONE) Entries.SetNum(Existing+1);
    else {if(Entries.Num()>=12) Entries.RemoveAt(0);Entries.Add(Id);}
    return true;
}
bool FRogueKeywordHistory::Back()
{if(Entries.IsEmpty())return false;Entries.Pop();return true;}
