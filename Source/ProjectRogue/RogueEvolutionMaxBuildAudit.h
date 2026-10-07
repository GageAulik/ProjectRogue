#pragma once

// Audit fixtures only. Never seed production ownership, cadence or mastery receipts.
#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueMaps.h"
#include "RoguePickup.h"
#include "RoguePowerAscension.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerUpgrades.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "RogueRunReport.h"

namespace RogueEvolutionMaxAudit
{
constexpr int32 RepeatablePurchaseLimit=5;
struct FBuildResult
{
    bool Success=false;
    FString Error;
    TSharedPtr<FJsonObject> Manifest;
    // Raw catalog parent IDs, before Power./Summon. telemetry prefixes. Support
    // never belongs in the focal damage numerator, even when it enables a proc.
    TSet<FName> OwnedSources;
    TSet<FName> SupportSources;
};

inline TSharedPtr<FJsonValue> Json(const TSharedPtr<FJsonObject>& Object)
{return MakeShared<FJsonValueObject>(Object);}
inline TSharedPtr<FJsonValue> Json(FName Id)
{return MakeShared<FJsonValueString>(Id.ToString());}
inline bool IsFormation(FName Id)
{
    return Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||
        Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack");
}
inline bool UsesBasicAttackDriver(FName Id)
{return Id==TEXT("IonSparks")||Id==TEXT("SearingBrand")||Id==TEXT("Riptide")||Id==TEXT("DivineReprisal");}
inline bool HasLearnedEcho(FName Id)
{
    // These behaviors use the global GetEchoDamageMultiplier consumer. Return
    // Flight and Return Wave retain fixed return coefficients and are not Echo.
    for(const TCHAR* Parent:{TEXT("Thunderbolt"),TEXT("StaticField"),TEXT("FrostNova"),TEXT("TidalWave"),
        TEXT("Riptide"),TEXT("Retaliation"),TEXT("SacredGround"),TEXT("FuneralRites"),TEXT("EmberFan"),
        TEXT("FaultLine"),TEXT("FrozenSpikes"),TEXT("OssuaryArchers"),TEXT("SoulHarvest")})
        if(Id==FName(Parent))return true;
    return false;
}

inline bool ValidateCatalog(FString& Error,TSharedPtr<FJsonObject>* Manifest=nullptr)
{
    Error.Reset();auto Report=MakeShared<FJsonObject>();
    const auto& Definitions=URogueDivinity::GetDefinitions();
    TSet<FName> Ids,Parents,Evolutions;TArray<TSharedPtr<FJsonValue>> Entries;int32 IndependentPowers=0;
    for(const auto& D:Definitions)
    {
        if(D.Id.IsNone()||Ids.Contains(D.Id)||D.MaxRank<1)
        {Error=TEXT("Invalid or duplicate blessing catalog entry: ")+D.Id.ToString();break;}
        Ids.Add(D.Id);
        IndependentPowers+=URogueDivinity::GetCategory(D.Id)==ERoguePowerCategory::Power?1:0;
        if(D.bRepeatable&&D.Id!=TEXT("PowerEvolution.MoonScythe.TwinMoons"))
        {Error=TEXT("New repeatable track requires an explicit audit policy: ")+D.Id.ToString();break;}
    }
    if(Error.IsEmpty()&&(IndependentPowers!=38||RoguePowerUpgrades::GetDefinitions().Num()!=76))
        Error=TEXT("Expected 38 independent powers and 76 ordinary numerical tracks.");
    for(const auto& U:RoguePowerUpgrades::GetDefinitions())
        if(Error.IsEmpty()&&(!Ids.Contains(U.Id)||!Ids.Contains(U.ParentId)||U.MaxRank<1))
            Error=TEXT("Missing or invalid numerical upgrade: ")+U.Id.ToString();
    for(const auto& E:RoguePowerAscension::GetDefinitions())
    {
        if(!Error.IsEmpty())break;
        if(Evolutions.Contains(E.Id)||!Ids.Contains(E.ParentId)||E.Branch<1||E.Branch>2||
            URogueDivinity::GetCategory(E.ParentId)!=ERoguePowerCategory::Power)
        {Error=TEXT("Invalid Evolution catalog entry: ")+E.Id.ToString();break;}
        Evolutions.Add(E.Id);Parents.Add(E.ParentId);
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("id"),E.Id.ToString());
        Row->SetStringField(TEXT("parent"),E.ParentId.ToString());Row->SetNumberField(TEXT("branch"),E.Branch);Entries.Add(Json(Row));
    }
    if(Error.IsEmpty()&&(Evolutions.Num()!=58||Parents.Num()!=29))Error=TEXT("Expected exactly 58 Evolutions on 29 parents.");
    for(FName Parent:Parents)
    {
        if(!Error.IsEmpty())break;
        const auto Branches=RoguePowerAscension::ForParent(Parent);
        int32 NumericTracks=0;for(const auto& U:RoguePowerUpgrades::GetDefinitions())if(U.ParentId==Parent)++NumericTracks;
        if(Branches.Num()!=2||Branches[0]->Branch==Branches[1]->Branch||NumericTracks!=2)
            Error=TEXT("Expected two distinct Evolutions and two numerical tracks for ")+Parent.ToString();
        for(const TCHAR* Prefix:{TEXT("PowerMight."),TEXT("PowerReach.")})
            if(!Ids.Contains(FName(*(FString(Prefix)+Parent.ToString()))))Error=TEXT("Missing specialization for ")+Parent.ToString();
    }
    Report->SetBoolField(TEXT("passed"),Error.IsEmpty());Report->SetStringField(TEXT("error"),Error);
    Report->SetNumberField(TEXT("evolution_count"),Evolutions.Num());Report->SetNumberField(TEXT("parent_count"),Parents.Num());
    Report->SetNumberField(TEXT("independent_power_count"),IndependentPowers);Report->SetNumberField(TEXT("numerical_track_count"),RoguePowerUpgrades::GetDefinitions().Num());
    Report->SetNumberField(TEXT("repeatable_total_purchases"),RepeatablePurchaseLimit);Report->SetArrayField(TEXT("evolutions"),Entries);
    if(Manifest)*Manifest=Report;return Error.IsEmpty();
}

// Collect only after real purchases establish eligibility. Refresh just the
// objective presentation, without advancing any measured attack clock.
inline bool BankSpark(ARogueGameMode* Game,FString& Error)
{
    if(!Game||!Game->Divinity||!Game->Hero||!Game->PowerScrolls)
    {Error=TEXT("Spark fixture requires Hero, Divinity and initialized PowerScrolls.");return false;}
    auto* D=Game->Divinity.Get();
    if(D->GetDivineSparkCount()!=0){Error=TEXT("Spark fixture must start without a banked reward.");return false;}
    // Shores has no Evolution pickup. Fixtures earn the currency in a legal
    // Dunes context, then restore their independent damage-test environment.
    TGuardValue<FName> Map(Game->ActiveMapId,RogueMaps::Dunes());
    TGuardValue<int32> Population(Game->MaximumEnemies,FMath::Max(1,Game->MaximumEnemies));
    D->StartDivineSpark();FVector Marker;
    if(!D->GetDivineSparkMarker(Marker)){Error=TEXT("Real Divine Spark placement failed.");return false;}
    const FVector Previous=Game->Hero->GetActorLocation();const auto PreviousPhase=Game->Phase;
    Game->Hero->SetActorLocation(Marker);Game->Phase=ERoguePhase::Playing;D->RefreshDivineSparkPresentation();
    const auto Defenders=Game->Enemies;
    for(ARogueEnemy* Enemy:Defenders)if(IsValid(Enemy)&&D->IsDivineSparkGuard(Enemy)&&!Enemy->bDead)
    {
        Game->Phase=ERoguePhase::Playing;
        for(int32 Hit=0;Hit<3&&!Enemy->bDead;++Hit)Enemy->TakeHit(Enemy->MaxHealth*1000.f,false);
    }
    Game->Phase=ERoguePhase::Playing;
    auto* Pickup=D->GetDivineSparkActor();
    const bool Collected=Pickup&&D->CollectDivineSpark(D->GetDivineSparkRewardId(),Pickup);
    if(Collected)Pickup->Destroy();
    Game->Hero->SetActorLocation(Previous);if(!Collected)Game->Phase=PreviousPhase;
    if(!Collected||D->GetDivineSparkCount()!=1){Error=TEXT("Real Divine Spark actor collection was rejected.");return false;}
    return true;
}

inline bool Ascend(ARogueGameMode* Game,FName Evolution,FString& Error)
{
    Error.Reset();
    if(!Game||!Game->Progression||Game->Progression->IsPersistentProfile()||!Game->Divinity)
    {Error=TEXT("Evolution audit requires a detached transient profile.");return false;}
    if(Game->Divinity->GetDivineSparkCount()==0&&!BankSpark(Game,Error))return false;
    const auto PreviousPhase=Game->Phase;const bool PreviousOverview=Game->bRunOverviewOpen;
    Game->Phase=ERoguePhase::Paused;Game->bRunOverviewOpen=true;
    const bool Accepted=Game->Divinity->TryAscend(Evolution);
    if(!Accepted){Game->Phase=PreviousPhase;Game->bRunOverviewOpen=PreviousOverview;}
    if(!Accepted)Error=TEXT("TryAscend rejected the earned Spark/upgrade fixture: ")+Evolution.ToString();
    return Accepted;
}

inline bool EarnMastery(ARogueGameMode* Game,FName Upgrade,TArray<TSharedPtr<FJsonValue>>& Receipts,FString& Error)
{
    const FName QuestId=URogueDivinity::GetMasteryRequirement(Upgrade);
    if(QuestId.IsNone()||RogueQuests::IsCompleted(Game->Progression->GetQuestState(),QuestId))return true;
    const auto* Quest=RogueQuests::Find(QuestId);
    if(!Quest||Quest->DamageSource.IsNone()){Error=TEXT("Missing mastery definition for ")+Upgrade.ToString();return false;}
    FRogueQuestRunSnapshot Snapshot;Snapshot.RunId=FGuid(0x4d415842,GetTypeHash(QuestId),0,uint32(Quest->MasteryTier));
    Snapshot.MapId=Quest->MapId;Snapshot.CharacterId=Quest->CharacterId.IsNone()?RogueQuests::CategoryCharacter(1):Quest->CharacterId;
    Snapshot.bFinished=true;Snapshot.bHasMasteryTelemetry=true;
    Snapshot.Set(ERogueQuestMetric::Damage,Quest->Target);Snapshot.SourceDamage.Add({Quest->DamageSource,Quest->Target});
    auto Evidence=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Requirements;
    for(const auto& Requirement:Quest->Requirements)
    {
        Snapshot.Set(Requirement.Metric,FMath::Max(Snapshot.Get(Requirement.Metric),Requirement.Minimum));
        auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("metric"),int32(Requirement.Metric));
        Row->SetNumberField(TEXT("value"),double(Snapshot.Get(Requirement.Metric)));Requirements.Add(Json(Row));
    }
    const bool Recorded=Game->Progression->RecordQuestProgress(Snapshot,false);
    const bool Completed=RogueQuests::IsCompleted(Game->Progression->GetQuestState(),QuestId);
    Evidence->SetStringField(TEXT("quest_id"),QuestId.ToString());Evidence->SetStringField(TEXT("required_by"),Upgrade.ToString());
    Evidence->SetStringField(TEXT("evidence_kind"),TEXT("Synthetic qualified prior-run fixture submitted through RecordQuestProgress; not measured combat"));
    Evidence->SetStringField(TEXT("run_id"),Snapshot.RunId.ToString());Evidence->SetStringField(TEXT("map_id"),Snapshot.MapId.ToString());
    Evidence->SetStringField(TEXT("character_id"),Snapshot.CharacterId.ToString());Evidence->SetStringField(TEXT("damage_source"),Quest->DamageSource.ToString());
    Evidence->SetNumberField(TEXT("source_damage"),double(Quest->Target));Evidence->SetNumberField(TEXT("total_damage"),double(Quest->Target));
    Evidence->SetNumberField(TEXT("source_share_percent"),100);Evidence->SetBoolField(TEXT("finished"),true);
    Evidence->SetBoolField(TEXT("has_mastery_telemetry"),true);Evidence->SetArrayField(TEXT("requirements"),Requirements);
    Evidence->SetBoolField(TEXT("record_accepted"),Recorded);Evidence->SetBoolField(TEXT("completed"),Completed);Receipts.Add(Json(Evidence));
    if(!Recorded||!Completed){Error=TEXT("Qualified transient mastery fixture was rejected: ")+QuestId.ToString();return false;}
    return true;
}

inline bool Build(ARogueGameMode* Game,FName Parent,bool Breadth,FBuildResult& Out,const FString& Budget=TEXT("max"))
{
    Out=FBuildResult();Out.Manifest=MakeShared<FJsonObject>();auto Manifest=Out.Manifest;
    const bool Bounded=Budget!=TEXT("max");
    const int32 PurchaseBudget=Budget==TEXT("early")?3:Budget==TEXT("mid")?8:Budget==TEXT("late")?16:MAX_int32;
    const ERogueRarity RarityCeiling=Budget==TEXT("early")?ERogueRarity::Common:Budget==TEXT("mid")?ERogueRarity::Rare:Budget==TEXT("late")?ERogueRarity::Unique:ERogueRarity::Legendary;
    int32 ImprovementPurchases=0,Acquisitions=0;
    TArray<TSharedPtr<FJsonValue>> Purchases,Masteries,Owned,Exclusions;
    const auto Fail=[&](const FString& Reason)
    {
        Out.Error=Reason;Manifest->SetBoolField(TEXT("success"),false);Manifest->SetStringField(TEXT("error"),Reason);
        Manifest->SetArrayField(TEXT("purchase_order"),Purchases);Manifest->SetArrayField(TEXT("mastery_fixtures"),Masteries);return false;
    };
    FString CatalogError;if(!ValidateCatalog(CatalogError))return Fail(CatalogError);
    if(!Game||!Game->Hero||!Game->Divinity||!Game->Progression||Game->Progression->IsPersistentProfile())
        return Fail(TEXT("Build requires Hero, initialized Divinity and a nonpersistent transient profile."));
    if(Game->Level<8||Game->bInSanctuary||!Game->bArtPreview||!RoguePowerAscension::SupportsParent(Parent))
        return Fail(TEXT("Build requires a supported Evolution parent, run level at least 8, an active expedition and the audit art-preview flag."));
    for(const FGuid& Item:Game->Progression->Equipped)if(Item.IsValid())return Fail(TEXT("Equipped gear must be neutral before Build."));
    for(int32 Rank:Game->Progression->TalentRanks)if(Rank>0)return Fail(TEXT("Permanent talents must be neutral before Build."));
    if(Game->Progression->GetTalentAllocationCount()!=0)return Fail(TEXT("The character must have no permanent talent allocation."));
    for(int32 Rank:Game->BoonRanks)if(Rank!=0)return Fail(TEXT("Build requires empty ownership; it never overwrites existing purchases."));
    auto* D=Game->Divinity.Get();const auto& Definitions=D->GetDefinitions();
    if(Game->BoonRanks.Num()!=Definitions.Num()||Game->BoonRarities.Num()!=Definitions.Num())return Fail(TEXT("Run catalog arrays must be initialized before Build."));
    Manifest->SetStringField(TEXT("parent_id"),Parent.ToString());Manifest->SetStringField(TEXT("specialization"),Breadth?TEXT("Breadth"):TEXT("Potency"));
    Manifest->SetNumberField(TEXT("run_level"),Game->Level);Manifest->SetNumberField(TEXT("seed"),Game->RunSeed);
    Manifest->SetStringField(TEXT("character_id"),Game->Progression->GetActiveCharacterId().ToString());
    Manifest->SetStringField(TEXT("weapon_source"),D->GetWeaponPowerId(Game->Hero->GetActiveWeapon()).ToString());
    Manifest->SetBoolField(TEXT("transient_profile"),true);Manifest->SetNumberField(TEXT("equipped_items"),0);Manifest->SetNumberField(TEXT("permanent_talent_ranks"),0);
    Manifest->SetStringField(TEXT("budget"),Budget);Manifest->SetNumberField(TEXT("improvement_budget"),Bounded?PurchaseBudget:-1);
    Manifest->SetStringField(TEXT("rarity_ceiling"),URogueProgression::RarityName(RarityCeiling));
    Manifest->SetStringField(TEXT("purchase_policy"),Bounded?
        TEXT("Fixed LevelUp transaction budget; scroll acquisitions counted separately. Parent rank two, selected specialization, then round-robin focal numerical/behavioral ranks and shared support. Highest legal constant rarity under the tier ceiling; no promotions. Prior-run mastery fixture remains explicit. This is a reachable purchase budget, not a probability claim about drafts."):
        TEXT("Deterministic offered cards; normal eligibility and AcquireChoice; highest legal rarity on each rank purchase; no intermediate rarity promotions"));
    Manifest->SetNumberField(TEXT("repeatable_total_purchases"),RepeatablePurchaseLimit);
    Manifest->SetStringField(TEXT("attribution_policy"),TEXT("Only the focal parent enters focal damage. Basic weapon, prerequisite armies and passive summons are separate supporting sources."));
    Manifest->SetNumberField(TEXT("banked_sparks_before_evolution"),D->GetDivineSparkCount());
    Manifest->SetStringField(TEXT("spark_acquisition"),TEXT("Collection deferred to Ascend after real purchases; base controls never collect; actual guardian clear and pickup transaction before measured combat"));

    TMap<FName,FString> Roles,Reasons;TMap<FName,int32> Targets;
    const auto Add=[&](FName Id,const TCHAR* Role,const TCHAR* Reason,int32 Limit=INDEX_NONE)
    {
        const int32 Index=D->FindPower(Id);if(!Definitions.IsValidIndex(Index))return false;
        if(Targets.Contains(Id)){Reasons.FindChecked(Id)+=FString(TEXT("; "))+Reason;return true;}
        const auto& Definition=Definitions[Index];Roles.Add(Id,Role);Reasons.Add(Id,Reason);
        Targets.Add(Id,Limit>=0?Limit:(Definition.bRepeatable?RepeatablePurchaseLimit:Definition.MaxRank));return true;
    };
    TArray<FName> Prerequisites;
    const auto Prerequisite=[&](FName Id,const TCHAR* Reason)
    {
        Add(Id,TEXT("prerequisite_driver"),Reason,1);Prerequisites.AddUnique(Id);Out.SupportSources.Add(Id);
    };
    // Minimal legal dependencies enable all applicable focal behaviors without
    // turning the supporting independent powers into additional max builds.
    if(Parent==TEXT("FuneralRites"))
        Prerequisite(TEXT("AsphodelLegion"),TEXT("One rank is required to own Funeral Rites and produce real summon kills; supporting damage is separate"));
    if(Parent==TEXT("Thunderbolt"))
        Prerequisite(TEXT("StaticField"),TEXT("One rank supplies the legal Conduction prerequisite and real Electrified status; supporting damage is separate"));
    const bool Pan=Parent==TEXT("AlphaPack")||Parent==TEXT("Thornlash")||Parent==TEXT("BirdSwarm")||Parent==TEXT("StoneWard");
    if(Pan)
        Prerequisite(Parent==TEXT("AlphaPack")?FName(TEXT("StoneWard")):FName(TEXT("AlphaPack")),
            TEXT("One rank supplies the second active Pan power required by Wild Concord; supporting damage is separate"));
    Add(Parent,TEXT("focal_parent"),TEXT("Maximum legal parent rank and rarity"));Out.OwnedSources.Add(Parent);
    const FName Specialization(*(FString(Breadth?TEXT("PowerReach."):TEXT("PowerMight."))+Parent.ToString()));
    const FName Opposite(*(FString(Breadth?TEXT("PowerMight."):TEXT("PowerReach."))+Parent.ToString()));
    for(const auto& Definition:Definitions)
        if(D->GetPowerParent(Definition.Id)==Parent&&Definition.Id!=Opposite&&Definition.Id!=Specialization)
            Add(Definition.Id,TEXT("focal_upgrade"),TEXT("Attached to the focal parent; production capability and rarity gates are retained"));

    Add(TEXT("HuntersMark"),TEXT("shared_passive"),TEXT("Critical basic hits apply a target damage-taken multiplier that benefits the focal power"));
    Add(TEXT("PredatorsFocus"),TEXT("shared_trigger_support"),TEXT("Legal critical chance supports Hunter's Mark and critical-trigger powers; no forced critical chance"));
    if(!IsFormation(Parent))
        Add(TEXT("ExecutionersDue"),TEXT("shared_passive"),TEXT("Actual Enemy::TakeTypedHit consumer boosts non-summon, non-periodic hits below 35% Life, including powers; current basic-only description understates that consumer"));
    if(HasLearnedEcho(Parent))
        Add(TEXT("SilverVolley"),TEXT("shared_passive"),TEXT("Global EchoDamageBonus raises this parent's learned Echo damage through GetEchoDamageMultiplier; extra basic weapon damage remains separate"));
    if(IsFormation(Parent)||Parent==TEXT("FuneralRites"))
    {
        Add(TEXT("GravePact"),TEXT("shared_passive"),TEXT("Summon damage and attack speed; its Bound Shades remain separately attributed support"));
        Add(TEXT("PackBond"),TEXT("shared_passive"),TEXT("Summon damage and attack speed through the shared summon stat consumer"));
        Add(TEXT("UnfinishedBusiness"),TEXT("shared_passive"),TEXT("Summon health and lifetime, including the real Funeral Rites trigger army"));
        Out.SupportSources.Add(TEXT("PassiveBoundShades"));
    }
    if(Parent==TEXT("Thornlash")||Parent==TEXT("BirdSwarm")||Parent==TEXT("StoneWard"))
        Add(TEXT("WildGrowth"),TEXT("shared_passive"),TEXT("Direct Pan area/range consumer for this focal parent"));
    if(Pan)Add(TEXT("WildConcord"),TEXT("shared_passive"),TEXT("Direct Pan damage and area; an extra owned wolf/rock, with a minimal second-Pan prerequisite"));
    if(Parent==TEXT("BloodNova"))Add(TEXT("Rend"),TEXT("shared_status_support"),TEXT("Real weapon bleeding supplies Blood Price/Open Wounds conditions"));
    if(Parent==TEXT("FrostNova")||Parent==TEXT("FrozenSpikes"))
        Add(TEXT("Winterbite"),TEXT("shared_status_support"),TEXT("Real weapon slow supplies Brittle's pre-existing chill/slow condition"));
    if(Parent==TEXT("CinderTrail"))Add(TEXT("FleetFoot"),TEXT("shared_movement_support"),TEXT("Movement supports trail placement; does not multiply the damage clock"));
    if(UsesBasicAttackDriver(Parent))
    {
        for(const TCHAR* Id:{TEXT("QuickHands"),TEXT("WarCry"),TEXT("Slipstream"),TEXT("Farsight"),TEXT("Ricochet"),TEXT("SilverVolley"),TEXT("TitansReach")})
            Add(Id,TEXT("basic_attack_driver_upgrade"),TEXT("Compatible legal attack-driver speed, delivery, range or Echo; weapon damage remains outside focal attribution"));
        const FName Weapon=D->GetWeaponPowerId(Game->Hero->GetActiveWeapon());Out.SupportSources.Add(Weapon);
        for(const auto& Definition:Definitions)if(D->GetCategory(Definition.Id)==ERoguePowerCategory::WeaponUpgrade&&D->GetPowerParent(Definition.Id)==Weapon)
            Add(Definition.Id,TEXT("basic_attack_driver_upgrade"),TEXT("Active weapon attachment; every real purchase improves its attack cadence, including healing-only attachments"));
    }
    Add(Specialization,TEXT("focal_specialization"),TEXT("Mutually exclusive specialization with an earned transient mastery prerequisite"));

    const auto Buy=[&](FName Id)->bool
    {
        const int32 Index=D->FindPower(Id);
        if(!EarnMastery(Game,Id,Masteries,Out.Error))return false;
        const bool Acquisition=D->GetCategory(Id)==ERoguePowerCategory::Power&&D->GetRank(Id)==0;
        const auto Source=Acquisition?ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp;
        if(!D->IsEligibleForChoice(Index,Source)){Out.Error=TEXT("Purchase is not eligible: ")+Id.ToString();return false;}
        ERogueRarity Quality=ERogueRarity::Common;bool Found=false;
        for(int32 Q=int32(RarityCeiling);Q>=0;--Q)
            if(D->HasMeaningfulUpgrade(Index,static_cast<ERogueRarity>(Q)))
            {Quality=static_cast<ERogueRarity>(Q);Found=true;break;}
        if(!Found){Out.Error=TEXT("No legal meaningful rarity: ")+Id.ToString();return false;}
        auto Purchase=MakeShared<FJsonObject>();const int32 Before=D->GetRank(Id);const int32 Expected=D->GetNextRank(Index);
        if(Expected<=Before){Out.Error=TEXT("Rank purchase route cannot progress: ")+Id.ToString();return false;}
        Purchase->SetNumberField(TEXT("order"),Purchases.Num()+1);Purchase->SetStringField(TEXT("id"),Id.ToString());
        Purchase->SetStringField(TEXT("role"),Roles.FindRef(Id));Purchase->SetStringField(TEXT("reason"),Reasons.FindRef(Id));
        Purchase->SetStringField(TEXT("choice_source"),Acquisition?TEXT("PowerScroll"):TEXT("LevelUp"));
        Purchase->SetNumberField(TEXT("rank_before"),Before);Purchase->SetNumberField(TEXT("rarity_before_index"),int32(D->GetRarity(Id)));
        Purchase->SetStringField(TEXT("offered_rarity"),URogueProgression::RarityName(Quality));
        Purchase->SetNumberField(TEXT("offered_rarity_index"),int32(Quality));
        Purchase->SetNumberField(TEXT("focal_cadence_before"),D->GetPowerCadenceInvestment(Parent));
        Purchase->SetNumberField(TEXT("focal_interval_before"),D->GetPowerCadenceSeconds(Parent));
        const FName CadenceParent=D->GetCategory(Id)==ERoguePowerCategory::Power?Id:
            D->GetPowerParent(Id).IsNone()?Id:D->GetPowerParent(Id);
        Purchase->SetStringField(TEXT("cadence_parent"),CadenceParent.ToString());
        Purchase->SetNumberField(TEXT("source_cadence_before"),D->GetPowerCadenceInvestment(CadenceParent));
        Purchase->SetNumberField(TEXT("source_cadence_improvements_before"),double(D->GetPowerCadenceImprovementCount(CadenceParent)));
        Game->bRunOverviewOpen=false;Game->Phase=ERoguePhase::Playing;D->GenerateChoices(Source);
        Game->BoonChoices={Index};Game->BoonChoiceRarities={Quality};Game->Phase=ERoguePhase::ChoosingBoon;
        const bool Accepted=D->AcquireChoice(0);Game->Phase=ERoguePhase::Playing;Game->Hero->RefreshStats();
        Purchase->SetBoolField(TEXT("accepted"),Accepted);Purchase->SetNumberField(TEXT("rank_after"),D->GetRank(Id));
        Purchase->SetNumberField(TEXT("rarity_after_index"),int32(D->GetRarity(Id)));
        Purchase->SetNumberField(TEXT("focal_cadence_after"),D->GetPowerCadenceInvestment(Parent));
        Purchase->SetNumberField(TEXT("focal_interval_after"),D->GetPowerCadenceSeconds(Parent));
        Purchase->SetNumberField(TEXT("focal_cadence_improvements_after"),double(D->GetPowerCadenceImprovementCount(Parent)));
        Purchase->SetNumberField(TEXT("source_cadence_after"),D->GetPowerCadenceInvestment(CadenceParent));
        Purchase->SetNumberField(TEXT("source_cadence_improvements_after"),double(D->GetPowerCadenceImprovementCount(CadenceParent)));
        Purchases.Add(Json(Purchase));
        if(!Accepted||D->GetRank(Id)!=Expected||D->GetRarity(Id)!=Quality)
        {Out.Error=TEXT("AcquireChoice did not commit the expected rank/rarity: ")+Id.ToString();return false;}
        if(Acquisition)++Acquisitions;else ++ImprovementPurchases;
        return true;
    };
    // Deterministic order: prerequisite, parent ranks, ordinary tracks, behaviors,
    // shared support, then specialization. Capability-dependent behavior waits
    // for previous cadence/status purchases, never receives forced ownership.
    TArray<FName> Order=Prerequisites;Order.Add(Parent);
    for(const auto& Definition:Definitions)if(Targets.Contains(Definition.Id)&&Definition.Id!=Parent&&
        Definition.Id!=Specialization&&!Order.Contains(Definition.Id)&&!RoguePowerEvolution::Find(Definition.Id))Order.Add(Definition.Id);
    for(const auto& Definition:Definitions)if(Targets.Contains(Definition.Id)&&RoguePowerEvolution::Find(Definition.Id))Order.Add(Definition.Id);
    Order.Add(Specialization);
    if(!Bounded)for(FName Id:Order)
    {
        while(D->GetRank(Id)<Targets.FindRef(Id))if(!Buy(Id))return Fail(Out.Error);
    }
    else
    {
        for(FName Id:Prerequisites)if(!Buy(Id))return Fail(Out.Error);
        if(!Buy(Parent)||!Buy(Parent)||!Buy(Specialization))return Fail(Out.Error);
        TArray<FName> BudgetOrder;
        // Breadth/Potency consumes one of the finite improvements, never a
        // free injected stat. Focal tracks take priority over shared supports.
        for(FName Id:Order)if(Id!=Parent&&Id!=Specialization&&!Prerequisites.Contains(Id)&&D->GetPowerParent(Id)==Parent)BudgetOrder.Add(Id);
        BudgetOrder.Add(Parent);
        for(FName Id:Order)if(!BudgetOrder.Contains(Id)&&Id!=Specialization&&!Prerequisites.Contains(Id))BudgetOrder.Add(Id);
        while(ImprovementPurchases<PurchaseBudget)
        {
            bool Advanced=false;
            for(FName Id:BudgetOrder)
            {
                if(ImprovementPurchases>=PurchaseBudget)break;
                if(D->GetRank(Id)>=Targets.FindRef(Id))continue;
                if(D->GetEvolutionImprovementCount(Parent)<3&&Id!=Parent&&D->GetPowerParent(Id)!=Parent)continue;
                const int32 Index=D->FindPower(Id);
                if(!EarnMastery(Game,Id,Masteries,Out.Error))return Fail(Out.Error);
                if(!D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp))continue;
                bool Meaningful=false;for(int32 Q=int32(RarityCeiling);Q>=0;--Q)Meaningful|=D->HasMeaningfulUpgrade(Index,static_cast<ERogueRarity>(Q));
                if(!Meaningful)continue;
                if(!Buy(Id))return Fail(Out.Error);Advanced=true;
            }
            if(!Advanced)return Fail(TEXT("Legal rank tracks exhausted before the declared bounded purchase budget."));
        }
    }
    if(!Bounded)for(const auto& Target:Targets)
    {
        const auto& Definition=Definitions[D->FindPower(Target.Key)];
        const auto RequiredQuality=RoguePowerEvolution::Find(Target.Key)?ERogueRarity::Common:ERogueRarity::Legendary;
        if(D->GetRank(Target.Key)!=Target.Value||D->GetRarity(Target.Key)!=RequiredQuality)
            return Fail(TEXT("Final ownership does not match its legal maximum/policy: ")+Target.Key.ToString());
        if(Definition.bRepeatable)
        {
            int32 Count=0;for(const auto& Purchase:Purchases)if(Purchase->AsObject()->GetStringField(TEXT("id"))==Target.Key.ToString())++Count;
            if(Count!=RepeatablePurchaseLimit)return Fail(TEXT("Repeatable track must receive exactly five total real purchases."));
        }
    }
    if(!D->IsEvolutionEligible(Parent))return Fail(TEXT("Actual purchases did not earn Evolution eligibility."));
    if(D->GetAcquiredPowerCount()!=Prerequisites.Num()+1)return Fail(TEXT("Unexpected unrelated independent power in fixture."));
    TArray<TSharedPtr<FJsonValue>> PowerIds,SupportIds,PrerequisiteIds;
    for(const auto& Definition:Definitions)
    {
        const int32 Rank=D->GetRank(Definition.Id);
        if(Rank>0)
        {
            auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("id"),Definition.Id.ToString());Row->SetStringField(TEXT("role"),Roles.FindRef(Definition.Id));
            Row->SetNumberField(TEXT("rank"),Rank);Row->SetNumberField(TEXT("rank_cap"),Definition.MaxRank);Row->SetBoolField(TEXT("uncapped"),Definition.bRepeatable);
            Row->SetNumberField(TEXT("audit_target_rank"),Bounded?Rank:Targets.FindRef(Definition.Id));Row->SetStringField(TEXT("rarity"),URogueProgression::RarityName(D->GetRarity(Definition.Id)));
            Row->SetNumberField(TEXT("rarity_index"),int32(D->GetRarity(Definition.Id)));Row->SetStringField(TEXT("effect"),D->DescribePower(D->FindPower(Definition.Id)));
            Row->SetStringField(TEXT("reason"),Reasons.FindRef(Definition.Id));Owned.Add(Json(Row));
            if(D->GetCategory(Definition.Id)==ERoguePowerCategory::Passive)Out.SupportSources.Add(Definition.Id);
            if(D->GetCategory(Definition.Id)==ERoguePowerCategory::Power)PowerIds.Add(Json(Definition.Id));
            continue;
        }
        FString Reason;
        if(Bounded&&Targets.Contains(Definition.Id))Reason=TEXT("Compatible but outside the fixed purchase/rarity budget; not forced into ownership.");
        else if(Definition.Id==Opposite)Reason=TEXT("Mutually exclusive with the selected specialization; measured in its own case.");
        else if(Definition.Id==TEXT("WildConcord"))Reason=TEXT("No direct focal Pan effect in this build; acquiring two unrelated Pan powers is outside the audit.");
        else if(Definition.Id==TEXT("StolenTime"))Reason=TEXT("Global cooldown benefit belongs to another independent power, outside the focal build.");
        else if(D->GetCategory(Definition.Id)==ERoguePowerCategory::Passive)Reason=TEXT("No direct focal effect or required trigger role in this build; healing, defense, reward and unrelated weapon/status passives remain neutral.");
        else if(D->GetCategory(Definition.Id)==ERoguePowerCategory::WeaponUpgrade)Reason=TEXT("Not an attachment to a required active basic-attack driver.");
        else Reason=TEXT("Belongs to an unrelated independent power.");
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("id"),Definition.Id.ToString());Row->SetStringField(TEXT("reason"),Reason);Exclusions.Add(Json(Row));
    }
    TArray<FName> SortedSupport=Out.SupportSources.Array();SortedSupport.Sort(FNameLexicalLess());for(FName Id:SortedSupport)SupportIds.Add(Json(Id));
    for(FName Id:Prerequisites)PrerequisiteIds.Add(Json(Id));
    Manifest->SetArrayField(TEXT("purchase_order"),Purchases);Manifest->SetArrayField(TEXT("mastery_fixtures"),Masteries);
    Manifest->SetArrayField(TEXT("owned_entries"),Owned);Manifest->SetArrayField(TEXT("owned_power_ids"),PowerIds);
    Manifest->SetArrayField(TEXT("support_sources"),SupportIds);Manifest->SetArrayField(TEXT("prerequisite_driver_sources"),PrerequisiteIds);Manifest->SetArrayField(TEXT("exclusions"),Exclusions);
    Manifest->SetNumberField(TEXT("purchase_count"),Purchases.Num());Manifest->SetNumberField(TEXT("focal_cadence_investment"),D->GetPowerCadenceInvestment(Parent));
    Manifest->SetNumberField(TEXT("improvement_purchase_count"),ImprovementPurchases);Manifest->SetNumberField(TEXT("scroll_acquisition_count"),Acquisitions);
    Manifest->SetNumberField(TEXT("focal_cadence_improvements"),double(D->GetPowerCadenceImprovementCount(Parent)));
    Manifest->SetNumberField(TEXT("evolution_eligibility_improvements"),D->GetEvolutionImprovementCount(Parent));
    Manifest->SetNumberField(TEXT("focal_tempo_multiplier"),D->GetPowerTempoMultiplier(Parent));Manifest->SetNumberField(TEXT("focal_cadence_seconds"),D->GetPowerCadenceSeconds(Parent));
    Manifest->SetNumberField(TEXT("weapon_attack_seconds"),Game->Hero->GetCombatStats().AttackInterval);
    Manifest->SetBoolField(TEXT("success"),true);Manifest->SetStringField(TEXT("error"),TEXT(""));Out.Success=true;return true;
}
}
#endif
