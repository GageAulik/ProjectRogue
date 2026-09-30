#include "RogueShrineCatalog.h"
#include "RogueArena.h"
#include "RogueHealingBalance.h"

const TArray<FRogueShrineGiftDefinition>& RogueShrines::Catalog()
{
    using G=ERogueShrineGift;
    static const TArray<FRogueShrineGiftDefinition> Gifts={
        {G::AresFavor,TEXT("AresFavor"),TEXT("Ares' Favor"),TEXT("Deal 20% more basic attack damage and damage with powers."),60,0,1},
        {G::DemeterMercy,TEXT("DemeterMercy"),TEXT("Demeter's Mercy"),FString::Printf(TEXT("Restore +%.0f Life now. Cannot exceed Maximum Life."),RogueHealingBalance::ShrineLife),0,0,2},
        {G::HermesPassage,TEXT("HermesPassage"),TEXT("Hermes' Passage"),TEXT("Gain 10% movement speed and 50% pickup reach."),75,0,7},
        {G::PanGiantstep,TEXT("PanGiantstep"),TEXT("Pan's Giantstep"),TEXT("Gain +40% attack and spell radius and +15% basic attack range. Move 6% slower."),60,0,8},
        {G::ArtemisFarsight,TEXT("ArtemisFarsight"),TEXT("Artemis' Farsight"),TEXT("Basic attack range +30%. Melee attacks reach farther too."),60,0,5},
        {G::HephaestusTempo,TEXT("HephaestusTempo"),TEXT("Hephaestus' Tempo"),TEXT("Basic attacks repeat 20% faster. Basic attacks and damaging powers deal 8% less damage."),50,0,1},
        {G::AthenaAegis,TEXT("AthenaAegis"),TEXT("Athena's Aegis"),TEXT("Take 18% less incoming damage."),60,0,4},
        {G::HermesSecondBreath,TEXT("HermesSecondBreath"),TEXT("Hermes' Second Breath"),TEXT("Dodge recharge bonus +20% for 60s. Cannot reduce recharge below 3.5s or refill your charge immediately."),60,0,7},
        {G::StyxIronResolve,TEXT("StyxIronResolve"),TEXT("Iron Resolve"),TEXT("Take 30% less incoming damage, but move 12% slower."),45,0,4},
        {G::HadesLegion,TEXT("HadesLegion"),TEXT("Hades' Legion"),TEXT("Summons deal 25% more damage. Maintain 2 Bound Shades while this blessing lasts."),75,0,6},
        {G::PanWildChorus,TEXT("PanWildChorus"),TEXT("Pan's Wild Chorus"),TEXT("Summons attack 25% faster and last 25% longer."),60,0,8},
        {G::PersephoneShelter,TEXT("PersephoneShelter"),TEXT("Persephone's Shelter"),TEXT("Summons gain 40% health and duration. You take 8% more damage."),75,0,6},
        {G::ApolloHarmony,TEXT("ApolloHarmony"),TEXT("Apollo's Harmony"),TEXT("Gain +20% area. Summons deal 12% more damage."),60,0,8},
        {G::MnemosyneMemory,TEXT("MnemosyneMemory"),TEXT("Mnemosyne's Memory"),TEXT("Collected experience grants 30% more XP. Applies only while this blessing lasts."),75,0,7},
        {G::CharonTithe,TEXT("CharonTithe"),TEXT("Charon's Tithe"),TEXT("Grants +22 obol coins on the ground."),0,RogueHealingBalance::WorldSacrificeLife,6},
        {G::PoseidonGathering,TEXT("PoseidonGathering"),TEXT("Poseidon's Gathering"),TEXT("All uncollected XP and obol coins fly to you. Future drops are unaffected."),0,0,3}
    };
    return Gifts;
}
const FRogueShrineGiftDefinition* RogueShrines::Find(int32 Id)
{ return Catalog().IsValidIndex(Id)?&Catalog()[Id]:nullptr; }

TArray<int32> RogueShrines::Offerings(FIntPoint Key)
{
    // Choose three different roles from the full catalog. Logical-site seeds
    // keep reopening and streamed reconstruction stable without rerolling.
    if(Key==FIntPoint(1,0)) return {0,1,2};
    static const int32 Groups[4][4]={{0,3,4,5},{1,6,7,8},{9,10,11,12},{2,13,14,15}};
    FRandomStream Random(int32(ARogueArena::ChunkSeed(Key,27149)));
    TArray<int32> Roles={0,1,2,3};
    for(int32 I=Roles.Num()-1;I>0;--I) Roles.Swap(I,Random.RandRange(0,I));
    TArray<int32> Result;
    for(int32 I=0;I<3;++I) Result.Add(Groups[Roles[I]][Random.RandRange(0,3)]);
    // All choices are free of obol costs. Three different roles also guarantee
    // a usable timed gift when healing, gathering, or a health sacrifice is unavailable.
    return Result;
}

bool RogueShrines::KeepNaturalShrine(FIntPoint Key)
{
    // This filter only removes original shrine candidates: other discovery and
    // trial distributions stay unchanged. Priority thinning enforces a gap.
    const auto Candidate=[](FIntPoint K)
    {
        const uint32 Seed=ARogueArena::ChunkSeed(K,1897);
        return Seed%192!=0&&Seed%32!=3&&Seed%32!=11&&Seed%32!=19&&Seed%8<3&&
            (Seed>>7)%3==1&&ARogueArena::ChunkSeed(K,9311)%100<60;
    };
    if(FMath::Abs(Key.X-1)+FMath::Abs(Key.Y)<=1||!Candidate(Key)) return false;
    const uint32 Priority=ARogueArena::ChunkSeed(Key,571);
    for(FIntPoint Offset:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)})
        if(Candidate(Key+Offset)&&ARogueArena::ChunkSeed(Key+Offset,571)<=Priority) return false;
    return true;
}
