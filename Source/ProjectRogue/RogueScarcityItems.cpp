#include "RogueScarcityItems.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueVFX.h"
#include "RogueDivinity.h"

const TArray<RogueScarcityItems::FDefinition>& RogueScarcityItems::Catalog()
{
    static const TArray<FDefinition> Items={
        {TEXT("Gatebreaker"),TEXT("FallenHoplite"),TEXT("HopliteSpear"),TEXT("Gatebreaker"),ERogueRarity::Unique,
            TEXT("Spear hits deal 40% more damage to shields. Shield-breaking hits do not spill into Life.")},
        {TEXT("AshenHeel"),TEXT("FallenHoplite"),TEXT("BronzeGreaves"),TEXT("Ashen Heel"),ERogueRarity::Unique,
            TEXT("Direct spear hits against enemies below 50% Life slow them by 20% for 1.5s.")},
        {TEXT("LastRank"),TEXT("FallenHoplite"),TEXT("SignetOfValor"),TEXT("Last Rank"),ERogueRarity::Legendary,
            TEXT("Spear hits deal 25% more damage to bleeding enemies at least 150 units away. Stay at spear's reach.")},
        {TEXT("Oathplate"),TEXT("FallenHoplite"),TEXT("BronzeCuirass"),TEXT("Oathplate"),ERogueRarity::Legendary,
            TEXT("After losing Life, your next direct spear hit within 3s curses its target for 3s: damage taken +10%. Once every 6s. Curses do not stack.")},
        {TEXT("ThreefoldWick"),TEXT("Hecate"),TEXT("OracleStaff"),TEXT("Threefold Wick"),ERogueRarity::Unique,
            TEXT("Every third staff attack burns its first direct target for 15% basic attack damage per second for 2s. Repeated burns refresh; they do not stack.")},
        {TEXT("MourningThread"),TEXT("Hecate"),TEXT("OracleSash"),TEXT("Mourning Thread"),ERogueRarity::Unique,
            TEXT("A direct staff hit against a cursed enemy applies Decay for 20% basic attack damage per second for 2s. Once every 3s; does not stack.")},
        {TEXT("VeilOfEchoes"),TEXT("Hecate"),TEXT("OracleHood"),TEXT("Veil of Echoes"),ERogueRarity::Legendary,
            TEXT("Direct staff hits against burning enemies spread a weaker burn to 2 other enemies within 160 units: 10% basic attack damage per second for 2s. Once every 4s.")},
        {TEXT("ChoirmastersSeal"),TEXT("Hecate"),TEXT("SpiritSeal"),TEXT("Choirmaster's Seal"),ERogueRarity::Legendary,
            TEXT("When a summon hits a cursed enemy, that attack Echoes once at your current Echo damage as Magic damage. Once every 2s across all summons. Echoes cannot trigger other effects. Requires a summon power.")},
        {TEXT("FarshoreString"),TEXT("Atalanta"),TEXT("HuntingBow"),TEXT("Farshore String"),ERogueRarity::Unique,
            TEXT("A direct arrow hit from at least 450 units away slows its target by 35% for 1s. Once every 2s.")},
        {TEXT("BriarKnuckles"),TEXT("Atalanta"),TEXT("ArchersGloves"),TEXT("Briar Knuckles"),ERogueRarity::Unique,
            TEXT("A direct critical arrow hit against a slowed enemy strikes 2 other enemies within 120 units for 25% basic attack damage. Once every 3s. These hits cannot trigger other effects.")},
        {TEXT("PursuersKnot"),TEXT("Atalanta"),TEXT("LaurelAmulet"),TEXT("Pursuer's Knot"),ERogueRarity::Legendary,
            TEXT("Your latest direct arrow hit marks one quarry for 3s. Direct hits from acquired powers deal 15% more damage to that quarry. Damage over time is unaffected.")},
        {TEXT("DuskquiverBelt"),TEXT("Atalanta"),TEXT("HuntersBelt"),TEXT("Duskquiver Belt"),ERogueRarity::Legendary,
            TEXT("After dodging, your next direct arrow hit within 3s ricochets to 2 other enemies within 240 units for 25% basic attack damage. Once every 6s. Ricochets cannot trigger other effects.")},
        {TEXT("GravetideFang"),TEXT("StyxWolf"),TEXT("ExilesSword"),TEXT("Gravetide Fang"),ERogueRarity::Unique,
            TEXT("Every third sword attack Echoes once at your current Echo damage. The Echo cannot trigger other effects.")},
        {TEXT("Huntscar"),TEXT("StyxWolf"),TEXT("GuardianScale"),TEXT("Huntscar"),ERogueRarity::Unique,
            TEXT("While wielding a sword, losing Life strikes up to 3 enemies within 150 units for 20% basic attack damage. Once every 8s. These hits cannot trigger other effects.")},
        {TEXT("MoonpackLoop"),TEXT("StyxWolf"),TEXT("MoonstoneRing"),TEXT("Moonpack Loop"),ERogueRarity::Legendary,
            TEXT("Wolf hits mark one bleeding enemy for 2s. Your next direct sword hit against it deals 20% more damage and consumes the mark. Requires Alpha.")},
        {TEXT("RedWake"),TEXT("StyxWolf"),TEXT("BronzeGauntlets"),TEXT("Red Wake"),ERogueRarity::Legendary,
            TEXT("Killing a bleeding enemy with a direct sword hit strikes 2 other enemies within 160 units for 25% basic attack damage after 0.25s. Once every 3s. These hits cannot trigger other effects.")}
    };
    return Items;
}

int32 RogueScarcityItems::ArtIndex(FName Id)
{
    return Catalog().IndexOfByPredicate([Id](const FDefinition& Definition){return Definition.Id==Id;});
}

namespace
{
    bool CanRun(const ARogueGameMode* Mode)
    {
        return Mode&&Mode->Hero&&Mode->Hero->Health>0.f&&Mode->Phase==ERoguePhase::Playing&&!Mode->bVictoryPending;
    }
    TArray<ARogueEnemy*> Neighbors(ARogueGameMode* Mode,FVector Origin,float Radius,ARogueEnemy* Excluded,int32 Limit)
    {
        TArray<ARogueEnemy*> Targets;
        for(ARogueEnemy* Enemy:Mode->Enemies)
            if(IsValid(Enemy)&&!Enemy->bDead&&Enemy!=Excluded&&FVector::DistSquared2D(Origin,Enemy->GetActorLocation())<=FMath::Square(Radius)&&
                ARogueHero::HasClearMeleePath(Mode,Origin,Enemy->GetActorLocation()))Targets.AddUnique(Enemy);
        Targets.Sort([Origin](const ARogueEnemy& A,const ARogueEnemy& B)
        {
            const double DA=FVector::DistSquared2D(Origin,A.GetActorLocation()),DB=FVector::DistSquared2D(Origin,B.GetActorLocation());
            return DA==DB?A.GetUniqueID()<B.GetUniqueID():DA<DB;
        });
        if(Targets.Num()>Limit)Targets.SetNum(Limit);
        return Targets;
    }
    bool WeaponHit(const FRogueDamageHit& Hit,ERogueWeapon Weapon)
    {
        return !Hit.bFromSummon&&Hit.SourceId==URogueRunReport::WeaponSource(Weapon)&&
            EnumHasAnyFlags(Hit.Delivery,ERogueDamageDelivery::Weapon)&&!EnumHasAnyFlags(Hit.Delivery,ERogueDamageDelivery::DamageOverTime);
    }
    void Burn(ARogueEnemy* Enemy,FName Id,float DPS)
    {
        FRogueStatusPayload Status;Status.Effect=ERogueStatusEffect::Burning;Status.Duration=2.f;Status.DPS=DPS;
        Enemy->ApplyStatus(Status,URogueRunReport::EffectSource(Id));
    }
    bool FirstThirdVolleyContact(const FRogueDamageHit& Hit,int32 ItemIndex)
    {
        if(Hit.WeaponVolley<=0||Hit.WeaponVolley%3!=0||!Hit.EquipmentVolley)return false;
        const uint32 Bit=1u<<ItemIndex;
        if((Hit.EquipmentVolley->NamedItemTriggeredMask&Bit)!=0)return false;
        Hit.EquipmentVolley->NamedItemTriggeredMask|=Bit;
        return true;
    }
    bool IsAcquiredPowerSource(const ARogueGameMode* Mode,FName Source)
    {
        if(!Mode->Divinity)return false;
        FString Id=Source.ToString();
        if(!Id.RemoveFromStart(TEXT("Power.")))return false;
        FName Power(*Id);
        if(Mode->Divinity->GetRank(Power)<=0)return false;
        // Legacy upgrades may produce a packet under their own stable ID.
        // Follow actual parent metadata, not a textual prefix or old school label.
        for(int32 Depth=0;Depth<8;++Depth)
        {
            const auto Category=URogueDivinity::GetCategory(Power);
            if(Category==ERoguePowerCategory::Power)return Mode->Divinity->GetRank(Power)>0;
            if(Category!=ERoguePowerCategory::PowerUpgrade)return false;
            Power=URogueDivinity::GetPowerParent(Power);
            if(Power.IsNone())return false;
        }
        return false;
    }
}

void FRogueScarcityItemState::Reset(){*this=FRogueScarcityItemState();}

void FRogueScarcityItemState::Refresh(const ARogueGameMode* Mode)
{
    Mask=0;
    if(!Mode||!Mode->Progression)return;
    for(int32 Slot=0;Slot<URogueProgression::GetEquipmentSlotCount();++Slot)
        if(const FRogueItem* Item=Mode->Progression->GetEquippedItemAtSlot(Slot))
        {
            const int32 Index=RogueScarcityItems::ArtIndex(Item->SpecialEffectId);
            if(Index!=INDEX_NONE)Mask|=1u<<Index;
        }
}

bool FRogueScarcityItemState::Has(FName Id)const
{
    const int32 Index=RogueScarcityItems::ArtIndex(Id);
    return Index!=INDEX_NONE&&(Mask&(1u<<Index))!=0;
}

bool FRogueScarcityItemState::Ready(int32 Index,float Time,float Cooldown)
{
    if(Time+KINDA_SMALL_NUMBER<Cooldowns[Index])return false;
    Cooldowns[Index]=Time+Cooldown;
    return true;
}

void FRogueScarcityItemState::Echo(ARogueGameMode* Mode,ARogueEnemy* Enemy,FName Id,float Damage,ERogueDamageType Type,float Delay)
{
    if(!CanRun(Mode)||!IsValid(Enemy)||Enemy->bDead||Damage<=0.f)return;
    if(Delay>0.f)
    {
        // At most two delayed families can be active; their minimum intervals
        // keep normal occupancy below four. A hard limit also bounds malformed callers.
        if(Pending.Num()<8)Pending.Add({Enemy,Id,Mode->RunTime+Delay,Damage,Type});
        return;
    }
    FRogueDamageHit Packet;Packet.Amount=Damage;Packet.SourceId=URogueRunReport::EffectSource(Id);Packet.Type=Type;
    Packet.bAllowStatus=false;Packet.bAllowEquipmentProcs=false;Packet.bIsEcho=true;
    Enemy->TakeTypedHit(Packet);
    ARogueVFXSystem::Impact(Mode,Type==ERogueDamageType::Magic?ERogueVFXSchool::Hades:ERogueVFXSchool::Ares,Enemy->GetActorLocation(),38.f);
}

void FRogueScarcityItemState::Tick(ARogueGameMode* Mode)
{
    if(!CanRun(Mode))return;
    // Remove before delivery: an echo may kill a target or finish the encounter.
    for(int32 I=Pending.Num()-1;I>=0;--I)
    {
        if(Pending[I].Due>Mode->RunTime)continue;
        const FPending Hit=Pending[I];Pending.RemoveAt(I);
        if(Has(Hit.Id))Echo(Mode,Hit.Target.Get(),Hit.Id,Hit.Damage,Hit.Type);
    }
    if(HandledHurt==HurtSerial)return;
    HandledHurt=HurtSerial;
    if(Has(TEXT("Huntscar"))&&Mode->Hero->GetActiveWeapon()==ERogueWeapon::Sword&&Ready(13,Mode->RunTime,8.f))
        for(ARogueEnemy* Target:Neighbors(Mode,Mode->Hero->GetActorLocation(),150.f,nullptr,3))
            Echo(Mode,Target,TEXT("Huntscar"),Mode->Hero->GetCombatStats().Damage*.2f,ERogueDamageType::Physical);
}

void FRogueScarcityItemState::ModifyHit(ARogueGameMode* Mode,ARogueEnemy* Enemy,FRogueDamageHit& Hit)
{
    if(!Mask||!CanRun(Mode)||!Enemy||Hit.bIsEcho||EnumHasAnyFlags(Hit.Delivery,ERogueDamageDelivery::DamageOverTime))return;
    const double Distance=FVector::Dist2D(Mode->Hero->GetActorLocation(),Enemy->GetActorLocation());
    if(WeaponHit(Hit,ERogueWeapon::Spear))
    {
        if(Has(TEXT("Gatebreaker"))&&Enemy->Shield>0.f)Hit.Amount*=1.4f;
        if(Has(TEXT("LastRank"))&&Enemy->IsBleeding()&&Distance>=150.f)Hit.Amount*=1.25f;
    }
    if(Hit.bAllowEquipmentProcs&&WeaponHit(Hit,ERogueWeapon::Sword)&&Has(TEXT("MoonpackLoop"))&&
        PackTarget.Get()==Enemy&&Mode->RunTime<PackUntil&&Enemy->Shield<=0.f)
    {
        Hit.Amount*=1.2f;PackTarget.Reset();PackUntil=0.f;
    }
    if(Has(TEXT("PursuersKnot"))&&Quarry.Get()==Enemy&&Mode->RunTime<QuarryUntil&&!Hit.bFromSummon&&IsAcquiredPowerSource(Mode,Hit.SourceId))
        Hit.Amount*=1.15f;
}

void FRogueScarcityItemState::AfterHit(ARogueGameMode* Mode,ARogueEnemy* Enemy,const FRogueDamageHit& Hit,
    double LifeBefore,float ShieldBefore,bool bWasBleeding,bool bWasBurning)
{
    if(!Mask||!CanRun(Mode)||!IsValid(Enemy)||ShieldBefore>0.f||LifeBefore<=Enemy->GetPreciseHealth()||!Hit.bAllowEquipmentProcs||
        EnumHasAnyFlags(Hit.Delivery,ERogueDamageDelivery::DamageOverTime))return;
    const float Now=Mode->RunTime,Base=Mode->Hero->GetCombatStats().Damage;
    const bool Spear=WeaponHit(Hit,ERogueWeapon::Spear),Staff=WeaponHit(Hit,ERogueWeapon::Staff),
        Bow=WeaponHit(Hit,ERogueWeapon::Bow),Sword=WeaponHit(Hit,ERogueWeapon::Sword);
    const FVector Origin=Enemy->GetActorLocation();
    if(Spear)
    {
        if(Has(TEXT("AshenHeel"))&&LifeBefore<Enemy->MaxHealth*.5f&&!Enemy->bDead)Enemy->ApplySlow(.2f,1.5f);
        if(Has(TEXT("Oathplate"))&&!Enemy->bDead&&HurtSerial!=ConsumedOathHurt&&Now-LastHurt<=3.f&&Ready(3,Now,6.f))
        {ConsumedOathHurt=HurtSerial;Enemy->ApplyHex(3.f,.1f);}
    }
    if(Staff)
    {
        if(Has(TEXT("ThreefoldWick"))&&FirstThirdVolleyContact(Hit,4))
            if(!Enemy->bDead)Burn(Enemy,TEXT("ThreefoldWick"),Base*.15f);
        if(Has(TEXT("MourningThread"))&&!Enemy->bDead&&Enemy->IsHexed()&&Ready(5,Now,3.f))
        {
            FRogueStatusPayload Status;Status.Effect=ERogueStatusEffect::Decay;Status.Duration=2.f;Status.DPS=Base*.2f;
            Enemy->ApplyStatus(Status,URogueRunReport::EffectSource(TEXT("MourningThread")));
        }
        if(Has(TEXT("VeilOfEchoes"))&&bWasBurning&&Ready(6,Now,4.f))
            for(ARogueEnemy* Target:Neighbors(Mode,Origin,160.f,Enemy,2))
            {Burn(Target,TEXT("VeilOfEchoes"),Base*.1f);ARogueVFXSystem::Link(Mode,TEXT("EmberFan"),Origin,Target->GetActorLocation(),10.f);}
    }
    if(Hit.bFromSummon&&Enemy->IsHexed()&&Has(TEXT("ChoirmastersSeal"))&&!Hit.bEchoWillFollow&&Ready(7,Now,2.f))
        Echo(Mode,Enemy,TEXT("ChoirmastersSeal"),Hit.Amount*Mode->Hero->Stats.GetEchoDamageMultiplier(),ERogueDamageType::Magic);
    if(Bow)
    {
        if(Has(TEXT("FarshoreString"))&&!Enemy->bDead&&FVector::Dist2D(Mode->Hero->GetActorLocation(),Origin)>=450.f&&Ready(8,Now,2.f))Enemy->ApplySlow(.35f,1.f);
        if(Has(TEXT("BriarKnuckles"))&&Hit.bCritical&&Enemy->GetMovementSlow()>0.f&&Ready(9,Now,3.f))
            for(ARogueEnemy* Target:Neighbors(Mode,Origin,120.f,Enemy,2))
            {ARogueVFXSystem::Link(Mode,TEXT("Thornlash"),Origin,Target->GetActorLocation(),10.f);Echo(Mode,Target,TEXT("BriarKnuckles"),Base*.25f,ERogueDamageType::Physical);}
        if(Has(TEXT("PursuersKnot"))&&!Enemy->bDead){Quarry=Enemy;QuarryUntil=Now+3.f;}
        if(Has(TEXT("DuskquiverBelt"))&&DodgeSerial!=ConsumedDodge&&Now-LastDodge<=3.f&&Ready(11,Now,6.f))
        {
            ConsumedDodge=DodgeSerial;
            for(ARogueEnemy* Target:Neighbors(Mode,Origin,240.f,Enemy,2))
            {ARogueVFXSystem::Link(Mode,TEXT("SilverVolley"),Origin,Target->GetActorLocation(),10.f);Echo(Mode,Target,TEXT("DuskquiverBelt"),Base*.25f,ERogueDamageType::Physical);}
        }
    }
    if(Sword)
    {
        if(Has(TEXT("RedWake"))&&Enemy->Health<=0.f&&bWasBleeding&&Ready(15,Now,3.f))
            for(ARogueEnemy* Target:Neighbors(Mode,Origin,160.f,Enemy,2))
            {ARogueVFXSystem::Link(Mode,TEXT("Rend"),Origin,Target->GetActorLocation(),10.f);Echo(Mode,Target,TEXT("RedWake"),Base*.25f,ERogueDamageType::Physical,.25f);}
    }
    if(Hit.bFromSummon&&Hit.SourceId==TEXT("Summon.AlphaPack")&&bWasBleeding&&!Enemy->bDead&&Has(TEXT("MoonpackLoop")))
    {PackTarget=Enemy;PackUntil=Now+2.f;}
}
