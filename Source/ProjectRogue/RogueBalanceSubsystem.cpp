#include "RogueBalanceSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCharacterDefinition.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueEnemy.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueProgression.h"
#include "RogueArena.h"
#include "RogueRunReport.h"
#include "RogueWarningSigil.h"
#include "RoguePowerScrolls.h"
#include "RogueRotation.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
FString BalanceJson(const TSharedRef<FJsonObject>& Object)
{
    FString Result;
    FJsonSerializer::Serialize(Object,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result));
    return Result;
}

TSharedRef<FJsonObject> BalanceStats(const FRogueStats& Stats)
{
    const auto Result=MakeShared<FJsonObject>();
#define BALANCE_STAT(Field) Result->SetNumberField(TEXT(#Field),Stats.Field)
    BALANCE_STAT(MaxHealth); BALANCE_STAT(MaxStamina); BALANCE_STAT(MoveSpeed);
    BALANCE_STAT(HealthRegenerationPerSecond);
    BALANCE_STAT(MovementBaseSpeed); BALANCE_STAT(MovementBonus); BALANCE_STAT(MovementTemporaryBonus); BALANCE_STAT(MovementPenalty);
    BALANCE_STAT(Damage); BALANCE_STAT(BasicAttackDamageMultiplier); BALANCE_STAT(AttackInterval);
    BALANCE_STAT(CritChance); BALANCE_STAT(CritMultiplier); BALANCE_STAT(AreaMultiplier);
    BALANCE_STAT(PrimaryAttackRangeMultiplier); BALANCE_STAT(BonusAttackRangeMultiplier); BALANCE_STAT(CooldownMultiplier);
    BALANCE_STAT(ProjectileCount); BALANCE_STAT(MeleeEchoCount); BALANCE_STAT(EchoDamageBonus);
    BALANCE_STAT(WeaponBleedFraction); BALANCE_STAT(WeaponVsBleedingBonus); BALANCE_STAT(WeaponVsControlledBonus);
    BALANCE_STAT(DodgeAttackDamageBonus); BALANCE_STAT(FinisherDamageBonus); BALANCE_STAT(IndependentPowerDamageBonus); BALANCE_STAT(WeaponSlowFraction);
    BALANCE_STAT(Pierce); BALANCE_STAT(ExecuteDamageMultiplier); BALANCE_STAT(KillHeal); BALANCE_STAT(DodgeHeal); BALANCE_STAT(DodgeCostMultiplier);
    BALANCE_STAT(ExperienceMultiplier); BALANCE_STAT(PickupRadiusMultiplier); BALANCE_STAT(HealthPickupMultiplier); BALANCE_STAT(MagnetDropMultiplier);
    BALANCE_STAT(ChainCount); BALANCE_STAT(ChainRange); BALANCE_STAT(ChainDamageRetention);
    BALANCE_STAT(SummonDamageMultiplier); BALANCE_STAT(SummonAttackSpeedMultiplier); BALANCE_STAT(SummonCapacityBonus);
    BALANCE_STAT(SummonDurationMultiplier); BALANCE_STAT(SummonHealthMultiplier);
    BALANCE_STAT(WolfLimitOverride); BALANCE_STAT(WolfDamageMultiplier); BALANCE_STAT(WolfHealthMultiplier);
#undef BALANCE_STAT
    Result->SetBoolField(TEXT("bBasicAttackEcho"),Stats.bBasicAttackEcho);
    Result->SetBoolField(TEXT("bPowerEcho"),Stats.bPowerEcho);
    Result->SetBoolField(TEXT("bSummonAttackEcho"),Stats.bSummonAttackEcho);
    const auto Types=MakeShared<FJsonObject>();
    for(const auto Type:{ERogueDamageType::Physical,ERogueDamageType::Magic,ERogueDamageType::Fire,ERogueDamageType::Lightning,ERogueDamageType::Ice,ERogueDamageType::Earth})
        Types->SetNumberField(RogueDamage::TypeName(Type),Stats.DamageTypeBonuses.Get(Type));
    Result->SetObjectField(TEXT("DamageTypeBonuses"),Types);
    return Result;
}

FString BalanceDeliveryName(ERogueDamageDelivery Delivery)
{
    switch(Delivery)
    {
    case ERogueDamageDelivery::Melee:return TEXT("Melee");
    case ERogueDamageDelivery::Projectile:return TEXT("Projectile");
    case ERogueDamageDelivery::Area:return TEXT("Area");
    case ERogueDamageDelivery::Summon:return TEXT("Summon");
    case ERogueDamageDelivery::Weapon:return TEXT("Weapon");
    case ERogueDamageDelivery::DamageOverTime:return TEXT("DamageOverTime");
    default:return TEXT("None");
    }
}
}

bool URogueBalanceSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    // Unattended progression initialization skips the real player's save slot entirely.
    // A second, noninitialized progression object also guarantees an empty save slot per attempt.
    return Super::ShouldCreateSubsystem(Outer) && FParse::Param(FCommandLine::Get(), TEXT("RogueBalance")) &&
        FApp::IsUnattended() && !FParse::Param(FCommandLine::Get(), TEXT("RogueSmoke"));
}

bool URogueBalanceSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game;
}

FString URogueBalanceSubsystem::ScenarioName() const
{
    if(!Comparison.IsEmpty())return TEXT("comparison_")+Comparison.ToLower();
    return bConfiguredVeteran?TEXT("configured_veteran"):Attempt<BaselineAttempts?TEXT("starter"):TEXT("earned_progression_retry");
}

void URogueBalanceSubsystem::ConfigureComparison()
{
    // Same legal level budget in every arm; unspent points are intentional.
    TemporaryProfile->AwardRun(FGuid::NewGuid(),0,{},
        URogueProgression::GetExperienceForCharacterLevel(ConfiguredCharacterLevel),BalanceCharacterId);
    if(Comparison==TEXT("Baseline")||Comparison==TEXT("Talents"))return;
    FRandomStream GearRandom(131071);
    TArray<FRogueItem> Gear;
    for(int32 Draw=0;Draw<4096&&Gear.Num()<96;++Draw)
    {
        FRogueItem Item=TemporaryProfile->GenerateItem(GearRandom,ConfiguredGearLevel,ERogueRarity::Rare);
        if(Item.Rarity==ERogueRarity::Rare&&Item.NamedId.IsNone())Gear.Add(Item);
    }
    TemporaryProfile->AwardRun(FGuid::NewGuid(),0,Gear);
}

FString URogueBalanceSubsystem::CaptureComparisonSnapshot(ARogueGameMode* Mode,const FString& Label) const
{
    const auto Result=MakeShared<FJsonObject>();
    Result->SetStringField(TEXT("label"),Label);
    Result->SetNumberField(TEXT("run_seconds"),Mode->RunTime);
    Result->SetNumberField(TEXT("level"),Mode->Level);
    Result->SetNumberField(TEXT("xp_remaining"),Mode->Experience);
    Result->SetNumberField(TEXT("xp_for_next"),Mode->ExperienceForNext);
    // The driver cancels Fruit Tree/world interaction menus. Fractional pickup XP
    // is private to the game mode, so this integer reconstruction omits <1 XP.
    int64 EquivalentXP=Mode->Experience;
    for(int32 Level=1;Level<Mode->Level;++Level)EquivalentXP+=Level==1?6:6+Level*2;
    Result->SetNumberField(TEXT("inferred_run_xp"),double(EquivalentXP));
    Result->SetStringField(TEXT("xp_method"),TEXT("Consumed level thresholds plus remaining integer XP; excludes the private fractional remainder (<1 XP). Valid without fixed-level grants; this driver cancels world interactions."));
    Result->SetNumberField(TEXT("character_level"),TemporaryProfile->GetCharacterLevel());
    Result->SetNumberField(TEXT("character_xp"),double(TemporaryProfile->GetCharacterExperience()));
    Result->SetNumberField(TEXT("talent_points_spent"),TemporaryProfile->GetSpentTalentPoints());
    Result->SetNumberField(TEXT("talent_points_available"),TemporaryProfile->GetAvailableTalentPoints());
    Result->SetNumberField(TEXT("quest_count"),RogueQuests::CompletedCount(TemporaryProfile->GetQuestState()));
    Result->SetNumberField(TEXT("quest_xp_bonus"),RogueQuests::GetExperienceBonus(TemporaryProfile->GetQuestState()));
    Result->SetNumberField(TEXT("obols"),TemporaryProfile->Obols);
    Result->SetNumberField(TEXT("health"),Mode->Hero->Health);
    Result->SetObjectField(TEXT("stats"),BalanceStats(Mode->Hero->Stats));
    Result->SetNumberField(TEXT("kills"),Mode->Kills);
    Result->SetNumberField(TEXT("collected_scrolls"),Mode->PowerScrolls?Mode->PowerScrolls->GetCollectedCount():0);
    Result->SetNumberField(TEXT("power_slots"),Mode->Divinity?Mode->Divinity->GetAcquiredPowerCount():0);
    if(Mode->RunReport)
    {
        Result->SetNumberField(TEXT("actual_damage_dealt"),Mode->RunReport->GetSummary().TotalDamage);
        Result->SetNumberField(TEXT("actual_damage_taken"),Mode->RunReport->GetSummary().DamageTaken);
    }
    TArray<TSharedPtr<FJsonValue>> Equipment;
    for(int32 Slot=0;Slot<URogueProgression::GetEquipmentSlotCount();++Slot)
    {
        const auto Entry=MakeShared<FJsonObject>();Entry->SetNumberField(TEXT("slot"),Slot);
        const FRogueItem* Item=TemporaryProfile->GetEquippedItemAtSlot(Slot);
        Entry->SetBoolField(TEXT("equipped"),Item!=nullptr);
        if(Item)
        {
            Entry->SetStringField(TEXT("item_id"),Item->Id.ToString());
            Entry->SetStringField(TEXT("name"),Item->Name);
            Entry->SetStringField(TEXT("base_id"),Item->BaseId.ToString());
            Entry->SetStringField(TEXT("named_id"),Item->NamedId.ToString());
            Entry->SetStringField(TEXT("special_effect_id"),Item->SpecialEffectId.ToString());
            Entry->SetNumberField(TEXT("item_level"),Item->ItemLevel);
            Entry->SetStringField(TEXT("rarity"),StaticEnum<ERogueRarity>()->GetNameStringByValue(int64(Item->Rarity)));
            Entry->SetStringField(TEXT("weapon"),URogueProgression::WeaponName(Item->WeaponType));
            TArray<TSharedPtr<FJsonValue>> Affixes;
            for(const auto& Affix:Item->Affixes)
            {
                const auto Roll=MakeShared<FJsonObject>();
                Roll->SetStringField(TEXT("id"),StaticEnum<ERogueAffix>()->GetNameStringByValue(int64(Affix.Type)));
                Roll->SetNumberField(TEXT("value"),Affix.Value);Affixes.Add(MakeShared<FJsonValueObject>(Roll));
            }
            Entry->SetArrayField(TEXT("affixes"),Affixes);
        }
        Equipment.Add(MakeShared<FJsonValueObject>(Entry));
    }
    Result->SetArrayField(TEXT("equipment"),Equipment);
    TArray<TSharedPtr<FJsonValue>> Talents;
    for(const auto& Talent:URogueProgression::GetTalents())if(TemporaryProfile->GetTalentRank(Talent.Id)>0)
    {
        const auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("id"),Talent.Id.ToString());
        Entry->SetNumberField(TEXT("rank"),TemporaryProfile->GetTalentRank(Talent.Id));
        Talents.Add(MakeShared<FJsonValueObject>(Entry));
    }
    Result->SetArrayField(TEXT("talents"),Talents);
    TArray<TSharedPtr<FJsonValue>> Powers;
    const auto& Catalog=URogueDivinity::GetDefinitions();
    for(int32 Index=0;Index<Catalog.Num();++Index)if(Mode->BoonRank(Index)>0)
    {
        const auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("id"),Catalog[Index].Id.ToString());
        Entry->SetNumberField(TEXT("rank"),Mode->BoonRank(Index));
        if(Mode->BoonRarities.IsValidIndex(Index))Entry->SetStringField(TEXT("rarity"),StaticEnum<ERogueRarity>()->GetNameStringByValue(int64(Mode->BoonRarities[Index])));
        Powers.Add(MakeShared<FJsonValueObject>(Entry));
    }
    Result->SetArrayField(TEXT("chosen_upgrades"),Powers);
    return BalanceJson(Result);
}

FString URogueBalanceSubsystem::CaptureComparisonDamage(ARogueGameMode* Mode) const
{
    const auto Result=MakeShared<FJsonObject>();
    Result->SetStringField(TEXT("echo_accounting"),TEXT("Echo retains original source/type and is already included once in actual damage. Existing telemetry has no separate Echo flag/counter; no standalone Echo total can be inferred."));
    Result->SetStringField(TEXT("delivery_accounting"),TEXT("Delivery tags overlap; do not sum them. Category/source/type totals partition actual health damage."));
    Result->SetBoolField(TEXT("echo_separately_measurable"),false);
    if(!Mode->RunReport)return BalanceJson(Result);
    const auto& Summary=Mode->RunReport->GetSummary();
    Result->SetStringField(TEXT("cause_of_death"),Summary.CauseOfDeath);
    Result->SetNumberField(TEXT("total_actual_damage"),Summary.TotalDamage);
    const auto Categories=MakeShared<FJsonObject>();const auto Types=MakeShared<FJsonObject>();
    const auto Deliveries=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Sources;
    TMap<FString,double> CategoryTotals,DeliveryTotals;
    for(const auto& Damage:Summary.Damage)
    {
        const auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("id"),Damage.SourceId.ToString());
        const FString Category=URogueRunReport::CategoryName(Damage.Category);
        Entry->SetStringField(TEXT("category"),Category);Entry->SetNumberField(TEXT("damage"),Damage.Damage);
        Entry->SetNumberField(TEXT("hits"),Damage.Hits);CategoryTotals.FindOrAdd(Category)+=Damage.Damage;
        const auto SourceTypes=MakeShared<FJsonObject>();const auto SourceDelivery=MakeShared<FJsonObject>();
        for(const auto& Pair:Damage.DamageByType)SourceTypes->SetNumberField(RogueDamage::TypeName(Pair.Key),Pair.Value);
        for(const auto& Pair:Damage.DamageByDelivery)
        {
            const FString Name=BalanceDeliveryName(Pair.Key);
            SourceDelivery->SetNumberField(Name,Pair.Value);DeliveryTotals.FindOrAdd(Name)+=Pair.Value;
        }
        Entry->SetObjectField(TEXT("types"),SourceTypes);Entry->SetObjectField(TEXT("delivery_tags"),SourceDelivery);
        Sources.Add(MakeShared<FJsonValueObject>(Entry));
    }
    for(const auto& Pair:CategoryTotals)Categories->SetNumberField(Pair.Key,Pair.Value);
    for(const auto& Pair:DeliveryTotals)Deliveries->SetNumberField(Pair.Key,Pair.Value);
    for(const auto& Pair:Summary.DamageByType)Types->SetNumberField(RogueDamage::TypeName(Pair.Key),Pair.Value);
    Result->SetObjectField(TEXT("categories"),Categories);Result->SetObjectField(TEXT("types"),Types);
    Result->SetObjectField(TEXT("delivery_tags"),Deliveries);Result->SetArrayField(TEXT("sources"),Sources);
    TArray<TSharedPtr<FJsonValue>> RecentHits;
    for(const auto& Hit:Summary.RecentHits)
    {
        const auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("source_id"),Hit.SourceId.ToString());
        Entry->SetNumberField(TEXT("damage"),Hit.Damage);Entry->SetNumberField(TEXT("run_seconds"),Hit.Time);
        Entry->SetBoolField(TEXT("fatal"),Hit.bFatal);RecentHits.Add(MakeShared<FJsonValueObject>(Entry));
    }
    Result->SetArrayField(TEXT("recent_incoming_hits"),RecentHits);
    return BalanceJson(Result);
}

void URogueBalanceSubsystem::ConfigureVeteran()
{
    // Explicit benchmark fixtures only. No claim that these receipts were earned,
    // and this transient profile cannot touch the player's account or platform.
    TemporaryProfile->AwardRun(FGuid::NewGuid(),100000,{},
        URogueProgression::GetExperienceForCharacterLevel(ConfiguredCharacterLevel),BalanceCharacterId);
    FRandomStream GearRandom(131071);
    TArray<FRogueItem> Gear;
    for(int32 Index=0;Index<96;++Index)
        Gear.Add(TemporaryProfile->GenerateItem(GearRandom,ConfiguredGearLevel,ERogueRarity::Rare));
    TemporaryProfile->AwardRun(FGuid::NewGuid(),0,Gear);
    int32 Remaining=ConfiguredDifficultyRanks;
    while(Remaining>0)
    {
        bool Bought=false;
        for(const auto& D:RogueSanctuaryUpgrades::DifficultyCatalog())
            if(Remaining>0&&TemporaryProfile->PurchaseDifficultyRank(D.Id)){--Remaining;Bought=true;}
        if(!Bought)break;
    }
    while(TemporaryProfile->GetDifficultySelectedRank(TEXT("RestlessHost"))<ConfiguredRestlessHostRank)
        if(!TemporaryProfile->PurchaseDifficultyRank(TEXT("RestlessHost")))break;
    auto& QuestState=TemporaryProfile->QuestState;
    QuestState=FRogueQuestSaveData();QuestState.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    for(const auto& D:RogueQuests::Catalog())
    {
        if(QuestState.Progress.Num()>=ConfiguredQuestCount)break;
        FRogueQuestProgress P;P.Id=D.Id;P.Progress=D.Target;P.bCompleted=P.bRewarded=true;QuestState.Progress.Add(P);
    }
    check(RogueQuests::IsValidState(QuestState));
}

void URogueBalanceSubsystem::StartAttempt(ARogueGameMode* Mode)
{
    if (Mode->Phase != ERoguePhase::Preparation) Mode->ReturnToPreparation();
    const bool bEarnedRetry=!bConfiguredVeteran&&Attempt>=BaselineAttempts;
    TemporaryProfile = bEarnedRetry?EarnedProfile.Get():URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
    Mode->Progression = TemporaryProfile;
    TemporaryProfile->SelectCharacter(BalanceCharacterId);
    if(!bEarnedRetry)TemporaryProfile->Inventory = StarterInventory;
    TemporaryProfile->Equipped.Init(FGuid(), URogueProgression::GetEquipmentSlotCount());
    TemporaryProfile->TalentRanks.Init(0, URogueProgression::GetTalents().Num());
    if(!bEarnedRetry)TemporaryProfile->Obols=0;
    if(!Comparison.IsEmpty())ConfigureComparison();
    else if(bConfiguredVeteran)ConfigureVeteran();
    ActiveWeapon = TemporaryProfile->GetCharacterDefinition()->PrimaryWeapon;
    ActiveBuild = BalanceCharacterId==TEXT("Hecate") ? (Attempt==0?TEXT("skeleton_army"):TEXT("ghost_army")) : BalanceCharacterId==TEXT("Atalanta")?TEXT("chaining_archer"):BalanceCharacterId==TEXT("StyxWolf")?TEXT("close_swordsman"):TEXT("spear_warrior");
    FoundationTime=LegendaryTime=-1.f; MaximumAllies=MaximumGhosts=MaximumSkeletons=0;
    MaximumWardenPhase=WardenAttackMask=MaximumTalosPhase=TalosAttackMask=0;
    for (int32 Index = 0; Index < TemporaryProfile->Inventory.Num(); ++Index)
    {
        const FRogueItem& Item = TemporaryProfile->Inventory[Index];
        if (Item.Slot == ERogueSlot::Weapon && Item.WeaponType == ActiveWeapon)
        { TemporaryProfile->EquipItem(Index); break; }
    }
    if (bEarnedRetry||bConfiguredVeteran)
    {
        // Equip through the same sanctuary API. The scenario label distinguishes
        // actual baseline rewards from explicitly configured benchmark gear.
        const bool bComparisonGear=Comparison!=TEXT("Baseline")&&Comparison!=TEXT("Talents");
        for (int32 Index = StarterInventory.Num(); bComparisonGear&&Index < TemporaryProfile->Inventory.Num(); ++Index)
        {
            const FRogueItem& Item = TemporaryProfile->Inventory[Index];
            if (Item.Slot == ERogueSlot::Weapon && Item.WeaponType != ActiveWeapon) continue;
            const FRogueStats Before = TemporaryProfile->CalculateStats({});
            const FRogueStats After = TemporaryProfile->CalculateStatsWithItem(Index, {});
            const auto Value = [](const FRogueStats& Stats)
            {
                const float EchoScale=Stats.bBasicAttackEcho?Stats.GetEchoDamageMultiplier():0.f;
                return Stats.Damage * Stats.BasicAttackDamageMultiplier * (1.f + Stats.CritChance * (Stats.CritMultiplier - 1.f)) / Stats.AttackInterval *
                    (1.f + EchoScale) + Stats.MaxHealth * .25f + Stats.MoveSpeed * ARogueHero::MovementPacingMultiplier * .1f;
            };
            if (Value(After) > Value(Before)) TemporaryProfile->EquipItem(Index);
        }
        if(Comparison==TEXT("Signature"))
        {
            ComparisonSignatureId=BalanceCharacterId==TEXT("Hecate")?FName(TEXT("EmberOfHecate")):
                BalanceCharacterId==TEXT("Atalanta")?FName(TEXT("Moonstring")):
                BalanceCharacterId==TEXT("StyxWolf")?FName(TEXT("Earthsplitter")):FName(TEXT("StyxThorn"));
            FRandomStream SignatureRandom(131071);
            const FRogueItem Signature=TemporaryProfile->GenerateNamedItem(SignatureRandom,ConfiguredGearLevel,ComparisonSignatureId);
            TemporaryProfile->AwardRun(FGuid::NewGuid(),0,{Signature});
            const bool bEquipped=TemporaryProfile->EquipItem(TemporaryProfile->FindItemIndex(Signature.Id));
            UE_LOG(LogTemp,Display,TEXT("ROGUE BALANCE SIGNATURE id=%s equipped=%d"),*ComparisonSignatureId.ToString(),bEquipped);
            if(!bEquipped){bFinished=true;FPlatformMisc::RequestExitWithStatus(false,2);return;}
        }
        bool bPurchased = Comparison.IsEmpty()||Comparison==TEXT("Talents")||Comparison==TEXT("Combined")||Comparison==TEXT("Signature");
        while (bPurchased)
        {
            bPurchased = false;
            const auto& Talents = URogueProgression::GetTalents();
            for (int32 Index = 0; Index < Talents.Num(); ++Index)
                if (TemporaryProfile->CanBuyTalent(Index) && TemporaryProfile->BuyTalent(Index)) { bPurchased = true; break; }
        }
    }
    StartingObols = TemporaryProfile->Obols;
    StartingCharacterLevel=TemporaryProfile->GetCharacterLevel();
    MaximumPowers=WeaponUpgradeChoices=0;StartingQuestCount=RogueQuests::CompletedCount(TemporaryProfile->GetQuestState());
    AcquisitionChoices=InvalidChoiceOffers=InvalidAcquisitionChanges=MaximumCollectedScrolls=MaximumDefeatedChampions=0;
    DecisionCountdown = 0.f; AttemptElapsed = 0.f; ObservedHealthLoss = 0.f;
    Dodges = MaximumEnemies = ChoiceCount = 0; NextProgressLog = 60.f;
    BossFirstSeen = -1.f; MinimumBossHealth = 0.f; MaximumDelta = 0.f;
    PreviousInput = FVector2D::ZeroVector;
    // Explicit unattended fixture only. Account unlock proof carries no quest XP,
    // gear, damage or healing bonus and can never reach the human save slot.
    if(TemporaryProfile->IsPersistentProfile()||(BalanceMapId==TEXT("AshenDunes")&&!TemporaryProfile->RecordExpeditionVictory(TEXT("ShoresOfStyx")))||!Mode->SelectExpedition(BalanceMapId))
    {UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE expedition fixture could not be selected safely"));bFinished=true;FPlatformMisc::RequestExitWithStatus(false,2);return;}
    Mode->StartRun();
    if(!Comparison.IsEmpty())
    {
        ComparisonSnapshots.Reset();ScrollAcquisitions.Reset();NextComparisonCheckpoint=0;bComparisonBossSnapshot=false;
        StartingSnapshot=CaptureComparisonSnapshot(Mode,TEXT("start"));
        UE_LOG(LogTemp,Display,TEXT("ROGUE BALANCE COMPARISON case=%s start=%s"),*Comparison,*StartingSnapshot);
    }
    // StartRun owns both encounter and loot seeds. Pass -RogueRunSeed=131071
    // for a reproducible baseline; never reseed after the report has begun.
    RoamAnchor = LastDecisionPosition = Mode->Hero->GetActorLocation();
    LastHealth = MinimumHealth = Mode->Hero->Health;
    StartedWallTime = FPlatformTime::Seconds();
    bAttemptActive = true;
    UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE START attempt=%d scenario=%s weapon=%s duration=%.1f talents=%d"),
        Attempt, *ScenarioName(), *URogueProgression::WeaponName(ActiveWeapon),
        Mode->RunDuration, TemporaryProfile->TalentRanks.FilterByPredicate([](int32 Rank) { return Rank > 0; }).Num());
}

void URogueBalanceSubsystem::ChooseBoon(ARogueGameMode* Mode)
{
    if(!Mode->Divinity||Mode->BoonChoices.IsEmpty())return;
    const TArray<FName> Priority=ActiveBuild==TEXT("skeleton_army") ? TArray<FName>{TEXT("AsphodelLegion"),TEXT("GravePact"),TEXT("Staff.RunicFocus"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),TEXT("UnfinishedBusiness"),TEXT("ArmyOfForgotten"),TEXT("FrozenSpikes"),TEXT("Aegis"),TEXT("MessengerWings")} :
        ActiveBuild==TEXT("ghost_army") ? TArray<FName>{TEXT("ShadesOfStyx"),TEXT("GravePact"),TEXT("Staff.RunicFocus"),TEXT("UnfinishedBusiness"),TEXT("ProcessionOfStyx"),TEXT("PestilentBloom"),TEXT("MoonScythe"),TEXT("Aegis"),TEXT("MessengerWings")} :
        ActiveBuild==TEXT("chaining_archer") ? TArray<FName>{TEXT("Bow.DrawStrength"),TEXT("Bow.Broadheads"),TEXT("Ricochet"),TEXT("PredatorsFocus"),TEXT("WildHunt"),TEXT("FrozenSpikes"),TEXT("GraniteRing"),TEXT("CinderTrail"),TEXT("Aegis"),TEXT("MessengerWings")} :
        ActiveBuild==TEXT("close_swordsman") ? TArray<FName>{TEXT("Sword.HonedEdge"),TEXT("Sword.WideArc"),TEXT("Sword.MeasuredCuts"),TEXT("MoonScythe"),TEXT("BloodNova"),TEXT("StoneWard"),TEXT("EmberFan"),TEXT("Aegis"),TEXT("MessengerWings")} :
        TArray<FName>{TEXT("Spear.TemperedPoint"),TEXT("Spear.Flurry"),TEXT("Rend"),TEXT("BloodNova"),TEXT("FaultLine"),TEXT("EmberFan"),TEXT("StoneWard"),TEXT("WarCry"),TEXT("Aegis"),TEXT("MessengerWings")};
    int32 BestSlot=0;float BestScore=-1.f;
    const auto& Catalog=URogueDivinity::GetDefinitions();
    const auto Source=Mode->Divinity->GetChoiceSource();
    const FName RewardId=Mode->Divinity->GetChoiceRewardId();
    const int32 PreviousPowers=Mode->Divinity->GetAcquiredPowerCount();
    if(bFullFlow)BestSlot=INDEX_NONE;
    for(int32 Slot=0;Slot<Mode->BoonChoices.Num();++Slot)
    {
        const int32 I=Mode->BoonChoices[Slot];if(!Catalog.IsValidIndex(I))continue;
        if(bFullFlow&&!Mode->Divinity->IsEligibleForChoice(I,Source)){++InvalidChoiceOffers;continue;}
        const FName Id=Catalog[I].Id;const int32 P=Priority.Find(Id);
        float Score=P==INDEX_NONE?0.f:float(Priority.Num()-P)*10.f;
        const ERoguePowerCategory Category=URogueDivinity::GetCategory(Id);
        if(Category==ERoguePowerCategory::WeaponUpgrade)Score+=35.f;
        if(Category==ERoguePowerCategory::PowerUpgrade)Score+=25.f;
        if(Category==ERoguePowerCategory::Power&&Mode->BoonRank(I)==0&&Mode->Divinity->GetAcquiredPowerCount()<4)Score+=20.f;
        if(Id==Priority[0]&&Mode->BoonRank(I)==0)Score+=1000.f;
        if(Mode->BoonRank(I)>0)Score+=10.f;
        if(bFullFlow)
        {
            const FName Parent=URogueDivinity::GetPowerParent(Id);
            if(Id==TEXT("StoneWard")||Id==TEXT("Thornlash"))Score+=1200.f;
            else if(Parent==TEXT("StoneWard")||Parent==TEXT("Thornlash"))Score+=1000.f;
            else if(Id==TEXT("WildGrowth"))Score+=800.f;
        }
        if(Score>BestScore){BestScore=Score;BestSlot=Slot;}
    }
    if(BestSlot==INDEX_NONE){FinishAttempt(Mode,TEXT("invalid_choice_screen"));return;}
    const int32 Chosen=Mode->BoonChoices[BestSlot];
    if(Catalog.IsValidIndex(Chosen))
    {
        if(Catalog[Chosen].Id==Priority[0]&&FoundationTime<0.f)FoundationTime=Mode->RunTime;
        if(URogueDivinity::GetCategory(Catalog[Chosen].Id)==ERoguePowerCategory::WeaponUpgrade)++WeaponUpgradeChoices;
    }
    if(Mode->BoonChoiceRarities.IsValidIndex(BestSlot)&&Mode->BoonChoiceRarities[BestSlot]==ERogueRarity::Legendary&&LegendaryTime<0.f)LegendaryTime=Mode->RunTime;
    const ERogueRarity ChosenRarity=Mode->BoonChoiceRarities.IsValidIndex(BestSlot)?Mode->BoonChoiceRarities[BestSlot]:ERogueRarity::Common;
    Mode->ChooseBoon(BestSlot);
    if(bFullFlow)
    {
        const int32 Expected=PreviousPowers+(Source==ERogueChoiceSource::PowerScroll?1:0);
        if(Source==ERogueChoiceSource::PowerScroll)++AcquisitionChoices;
        if(Mode->Divinity->GetAcquiredPowerCount()!=Expected)++InvalidAcquisitionChanges;
        if(!Comparison.IsEmpty()&&Source==ERogueChoiceSource::PowerScroll&&Mode->Divinity->GetAcquiredPowerCount()==Expected&&Catalog.IsValidIndex(Chosen))
        {
            const auto Acquisition=MakeShared<FJsonObject>();
            Acquisition->SetNumberField(TEXT("run_seconds"),Mode->RunTime);
            Acquisition->SetStringField(TEXT("reward_id"),RewardId.ToString());
            Acquisition->SetStringField(TEXT("power_id"),Catalog[Chosen].Id.ToString());
            Acquisition->SetStringField(TEXT("rarity"),StaticEnum<ERogueRarity>()->GetNameStringByValue(int64(ChosenRarity)));
            ScrollAcquisitions.Add(BalanceJson(Acquisition));
        }
    }
    ++ChoiceCount;
}

void URogueBalanceSubsystem::DecideMovement(ARogueGameMode* Mode, ARogueHero* Hero)
{
    const FVector Origin = Hero->GetActorLocation();
    const bool bMelee=Hero->IsMeleeWeapon();
    // Keep the fallback patrol local, including across world-origin rebases.
    const FVector SinceDecision = Origin - LastDecisionPosition;
    if (SinceDecision.SizeSquared2D() > FMath::Square(12000.f)) RoamAnchor += SinceDecision;
    LastDecisionPosition = Origin;
    FVector Goal = RoamAnchor + FVector(FMath::Cos(RogueRotation::CounterClockwise(Mode->RunTime*.16f)), FMath::Sin(RogueRotation::CounterClockwise(Mode->RunTime*.16f)), 0.f) * 200.f;
    ARogueEnemy* Target = IsValid(Mode->Boss) && !Mode->Boss->bDead ? Mode->Boss.Get() : Mode->FindNearestEnemy(Origin, 3000.f);
    ARogueEnemy* Champion=bFullFlow?Mode->GetPowerEncounterEnemy(Mode->GetNextPowerEncounterIndex()):nullptr;
    if(IsValid(Champion)&&!Champion->bDead&&!Champion->IsActorBeingDestroyed())Target=Champion;
    if (Target)
    {
        const FVector TargetPosition = Target->GetActorLocation();
        FVector Away = (Origin - TargetPosition).GetSafeNormal2D();
        if (Away.IsNearlyZero()) Away = FVector::ForwardVector;
        // Close into the visible attack area, then circle the target rather than outrun it.
        const float Orbit=bMelee?Hero->GetCurrentMeleeProfile().Reach*.78f+Target->CollisionRadius:255.f;
        Goal = TargetPosition + Away.RotateAngleAxis(RogueRotation::CounterClockwise(22.f), FVector::UpVector) * Orbit;
    }
    float BestPickupScore = 0.f;
    for (TActorIterator<ARoguePickup> It(GetWorld()); It; ++It)
    {
        if (It->IsActorBeingDestroyed()) continue;
        const FVector Position = It->GetActorLocation();
        const float Distance = FVector::Dist2D(Position, Origin);
        if (Distance > 600.f) continue;
        float Value = It->Kind == ERoguePickupKind::Experience ? FMath::Min(8.f, float(It->ExperienceAmount)) :
            It->Kind == ERoguePickupKind::Equipment ? 12.f : It->Kind == ERoguePickupKind::Magnet ? 25.f :
            Hero->Health < Hero->Stats.MaxHealth * .85f ? 40.f : 0.f;
        float Danger = 0.f;
        for (ARogueEnemy* Enemy : Mode->Enemies)
            if (IsValid(Enemy) && !Enemy->bDead && FVector::DistSquared2D(Position, Enemy->GetActorLocation()) < FMath::Square(Enemy->CollisionRadius + 65.f)) Danger += 4.f;
        const float Score = Value / (1.f + Distance / 80.f + Danger);
        if (Score > BestPickupScore) { BestPickupScore = Score; Goal = Position; }
    }
    if(bFullFlow)
    {
        // Seek actual durable rewards through ordinary movement. Ground steering
        // uses the same bridge routes as the game; no teleports or direct grants.
        TArray<FRoguePowerScrollMarker> Markers;if(Mode->PowerScrolls)Mode->PowerScrolls->GetMarkers(Markers);
        const FRoguePowerScrollMarker* Nearest=nullptr;float NearestDistance=BIG_NUMBER;
        for(const auto& Marker:Markers)
        {
            const float Distance=FVector::DistSquared2D(Origin,Marker.Position);
            if(Distance<NearestDistance){Nearest=&Marker;NearestDistance=Distance;}
        }
        if(Nearest&&(!IsValid(Champion)||Champion->bDead||NearestDistance<FMath::Square(900.f)))Goal=Nearest->Position;
        else if(IsValid(Champion)&&!Champion->bDead)
        {
            const FVector Away=(Origin-Champion->GetActorLocation()).GetSafeNormal2D();
            Goal=Champion->GetActorLocation()+Away*(bMelee?Hero->GetCurrentMeleeProfile().Reach*.75f:250.f);
        }
        Goal=ARogueArena::FindGroundSteeringTarget(Origin,Goal,24.f,this);
        if(Target)Hero->SetManualAim(true,Target->GetActorLocation());
        else Hero->SetManualAim(false,Origin);
    }
    TArray<FVector> Incoming;
    for (TActorIterator<ARogueProjectile> It(GetWorld()); It; ++It)
    {
        if (!It->IsActorBeingDestroyed() && It->IsHostileProjectile() &&
            FVector::DistSquared2D(Origin, It->GetActorLocation()) < 250000.f) Incoming.Add(It->GetActorLocation());
    }
    TArray<ARogueWarningSigil*> Warnings;
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)
        if(!It->IsActorBeingDestroyed()&&It->GetRemainingTime()>0.f&&FVector::DistSquared2D(Origin,It->GetActorLocation())<FMath::Square(1200.f))Warnings.Add(*It);
    float BestScore = -BIG_NUMBER;
    FVector2D BestDirection = FVector2D::ZeroVector;
    float NearestDanger = BIG_NUMBER;
    bool bStandingInWarning = false;
    for (int32 Sample = 0; Sample < 33; ++Sample)
    {
        const float Angle = Sample * (2.f * PI / 32.f);
        const FVector Direction=Sample==32?FVector::ZeroVector:FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
        const FVector Intended = Origin + Direction * Hero->GetEffectiveMoveSpeed() * .3f;
        const FVector Candidate = ARogueArena::ResolveMovement(Origin, Intended, 24.f, this);
        float Score = -FVector::Dist2D(Candidate, Goal) * .065f + FVector2D::DotProduct(FVector2D(Direction.X, Direction.Y), PreviousInput) * 1.4f;
        // A safe planted combo is useful in melee; danger penalties still win.
        if(bMelee&&Sample==32&&Hero->GetPendingMeleeFollowups()>0) Score+=3.f;
        if (FVector::DistSquared2D(Candidate, Intended) > 144.f) Score -= 70.f;
        for (ARogueEnemy* Enemy : Mode->Enemies)
        {
            if (!IsValid(Enemy) || Enemy->bDead) continue;
            const FVector EnemyPosition = Enemy->GetActorLocation();
            const float Distance = FVector::Dist2D(Candidate, EnemyPosition) - Enemy->CollisionRadius - 24.f;
            NearestDanger = FMath::Min(NearestDanger, float(FVector::Dist2D(Origin, EnemyPosition)) - Enemy->CollisionRadius - 24.f);
            const float AvoidanceDistance=bMelee?75.f:175.f;
            if (Distance < AvoidanceDistance) Score -= FMath::Square(FMath::Max(0.f, AvoidanceDistance - Distance)) * .02f;
            if (Distance < 25.f) Score -= 500.f;
        }
        // Read the actual visible telegraph geometry rather than reconstructing
        // obsolete boss cones. This covers captured projectile lanes and Asterion.
        for(ARogueWarningSigil* Warning:Warnings)
        {
            if(Warning->ContainsPoint(Candidate))Score-=650.f;
            if(Warning->ContainsPoint(Origin))bStandingInWarning=true;
        }

        for (const FVector& Shot : Incoming)
        {
            const float Distance = FVector::Dist2D(Candidate, Shot);
            if (Distance < 120.f) Score -= FMath::Square(120.f - Distance) * .018f;
            NearestDanger = FMath::Min(NearestDanger, float(FVector::Dist2D(Origin, Shot)) - 35.f);
        }
        if (Score > BestScore) { BestScore = Score; BestDirection = FVector2D(Direction.X, Direction.Y); }
    }
    PreviousInput = BestDirection;
    Hero->SetMoveInput(BestDirection);
    if ((NearestDanger < (bMelee?40.f:70.f) || bStandingInWarning) && !Hero->IsDodging())
    {
        const float Before = Hero->Stamina;
        Hero->TryDodge();
        if (Hero->Stamina < Before) ++Dodges;
    }
}

void URogueBalanceSubsystem::FinishAttempt(ARogueGameMode* Mode, const FString& Outcome)
{
    if (Mode->Phase == ERoguePhase::Playing || Mode->Phase == ERoguePhase::ChoosingBoon)
        Mode->EndRun(false); // A timeout ends normally before the next sanctuary/start transition.
    const bool bDeadline = BossFirstSeen >= 0.f;
    if (bDeadline) ++SuccessfulDeadlineAttempts;
    const FString Scenario = ScenarioName();
    const FString Weapon = URogueProgression::WeaponName(ActiveWeapon);
    FString Report = FString::Printf(TEXT("{\"character\":\"%s\",\"scenario\":\"%s\",\"weapon\":\"%s\",\"outcome\":\"%s\",\"seed\":%d,\"run_seconds\":%.3f,\"wall_seconds\":%.3f,\"level\":%d,\"kills\":%d,\"loot_collected\":%d,\"obols_awarded\":%d,\"minimum_health\":%.3f,\"observed_health_loss\":%.3f,\"dodges\":%d,\"boon_choices\":%d,\"max_enemies\":%d,\"boss_first_seen_seconds\":%.3f,\"minimum_boss_health\":%.3f,\"max_tick_delta\":%.6f}"),
        *BalanceCharacterId.ToString(), *Scenario, *Weapon, *Outcome, Mode->RunSeed, Mode->RunTime, FPlatformTime::Seconds() - StartedWallTime, Mode->Level, Mode->Kills,
        Mode->RunLoot.Num(), TemporaryProfile->Obols - StartingObols, MinimumHealth, ObservedHealthLoss, Dodges, ChoiceCount,
        MaximumEnemies, BossFirstSeen, MinimumBossHealth, MaximumDelta);
    Report.RemoveFromEnd(TEXT("}"));
    Report+=FString::Printf(TEXT(",\"build\":\"%s\",\"foundation_seconds\":%.2f,\"first_legendary_seconds\":%.2f,\"maximum_allies\":%d,\"maximum_skeletons\":%d,\"maximum_ghosts\":%d,\"maximum_warden_phase\":%d,\"warden_attack_mask\":%d,\"actual_damage_taken\":%.3f,\"actual_damage_dealt\":%.3f}"),
        *ActiveBuild,FoundationTime,LegendaryTime,MaximumAllies,MaximumSkeletons,MaximumGhosts,MaximumWardenPhase,WardenAttackMask,
        Mode->RunReport?Mode->RunReport->GetSummary().DamageTaken:0.0,Mode->RunReport?Mode->RunReport->GetSummary().TotalDamage:0.0);
    Report.RemoveFromEnd(TEXT("}"));
    Report+=FString::Printf(TEXT(",\"starting_character_level\":%d,\"ending_character_level\":%d,\"starting_quest_count\":%d,\"difficulty_ranks\":%d,\"configured_gear_level\":%d,\"character_xp_earned\":%lld}"),
        StartingCharacterLevel,TemporaryProfile->GetCharacterLevel(),StartingQuestCount,Mode->RunDifficultyRanks,
        bConfiguredVeteran?ConfiguredGearLevel:0,Mode->RunCharacterExperienceEarned);
    Report.RemoveFromEnd(TEXT("}"));
    Report+=FString::Printf(TEXT(",\"maximum_power_slots\":%d,\"weapon_upgrade_choices\":%d,\"quests_completed\":%d,\"achievement_xp_bonus\":%.4f,\"damage_sources\":["),
        MaximumPowers,WeaponUpgradeChoices,RogueQuests::CompletedCount(TemporaryProfile->GetQuestState())-StartingQuestCount,RogueQuests::GetExperienceBonus(TemporaryProfile->GetQuestState()));
    if(Mode->RunReport)
    {
        const auto& Damage=Mode->RunReport->GetSummary().Damage;
        for(int32 Index=0;Index<Damage.Num();++Index)
            Report+=FString::Printf(TEXT("%s{\"id\":\"%s\",\"damage\":%.3f}"),Index?TEXT(","):TEXT(""),*Damage[Index].SourceId.ToString(),Damage[Index].Damage);
    }
    Report+=FString::Printf(TEXT("],\"actual_healing\":%.6f,\"healing_sources\":["),
        Mode->RunReport?Mode->RunReport->GetSummary().TotalHealing:0.0);
    if(Mode->RunReport)
    {
        const auto& Healing=Mode->RunReport->GetSummary().Healing;
        for(int32 Index=0;Index<Healing.Num();++Index)
            Report+=FString::Printf(TEXT("%s{\"id\":\"%s\",\"life\":%.6f,\"applications\":%d}"),
                Index?TEXT(","):TEXT(""),*Healing[Index].SourceId.ToString(),Healing[Index].Life,Healing[Index].Applications);
    }
    Report+=TEXT("],\"chosen_upgrades\":[");
    const auto& Catalog=URogueDivinity::GetDefinitions();bool bFirst=true;
    for(int32 Index=0;Index<Catalog.Num();++Index)if(Mode->BoonRank(Index)>0)
    {
        Report+=FString::Printf(TEXT("%s{\"id\":\"%s\",\"rank\":%d}"),bFirst?TEXT(""):TEXT(","),*Catalog[Index].Id.ToString(),Mode->BoonRank(Index));bFirst=false;
    }
    Report+=TEXT("]}");
    Report.RemoveFromEnd(TEXT("}"));
    Report+=FString::Printf(TEXT(",\"full_flow_driver\":%s,\"diagnostic_life\":%.1f,\"restless_host_rank\":%d,\"population_limit\":%d,\"collected_scrolls\":%d,\"defeated_scroll_champions\":%d,\"acquisition_choices\":%d,\"invalid_choice_offers\":%d,\"invalid_acquisition_changes\":%d,\"stone_ward_rank\":%d,\"thornlash_rank\":%d,\"six_scroll_flow_completed\":%s}"),
        bFullFlow?TEXT("true"):TEXT("false"),DiagnosticLife,TemporaryProfile->GetDifficultySelectedRank(TEXT("RestlessHost")),Mode->GetEnemyPopulationLimit(),
        MaximumCollectedScrolls,MaximumDefeatedChampions,AcquisitionChoices,InvalidChoiceOffers,InvalidAcquisitionChanges,
        Mode->Divinity?Mode->Divinity->GetRank(TEXT("StoneWard")):0,Mode->Divinity?Mode->Divinity->GetRank(TEXT("Thornlash")):0,
        MaximumCollectedScrolls==6&&MaximumDefeatedChampions==4&&AcquisitionChoices==6&&MaximumPowers==6&&InvalidChoiceOffers==0&&InvalidAcquisitionChanges==0?TEXT("true"):TEXT("false"));
    if(!Comparison.IsEmpty())
    {
        ComparisonSnapshots.Add(CaptureComparisonSnapshot(Mode,TEXT("final")));
        Report.RemoveFromEnd(TEXT("}"));
        Report+=FString::Printf(TEXT(",\"comparison\":\"%s\",\"signature_id\":\"%s\",\"start_snapshot\":%s,\"snapshots\":[%s],\"scroll_acquisitions\":[%s],\"damage_telemetry\":%s,\"quest_tracking_enabled\":%s,\"comparison_method\":\"One attempt; level 25 with 25 legal talent points; level-6 gear selected from 96 deterministic unnamed Rare candidates, gear seed 131071. No initial currency, quests or difficulty. Talents follow first-legal catalog order. All cases use the same full-flow movement and Stone Ward/Thornlash preference. Signature replaces only the weapon with a generated level-6 Unique; its affixes and effect both change. Quest tracking follows the existing unattended flag and is not overridden.\"}"),
            *Comparison,*ComparisonSignatureId.ToString(),*StartingSnapshot,*FString::Join(ComparisonSnapshots,TEXT(",")),
            *FString::Join(ScrollAcquisitions,TEXT(",")),*CaptureComparisonDamage(Mode),
            FParse::Param(FCommandLine::Get(),TEXT("RogueQuestAudit"))?TEXT("true"):TEXT("false"));
    }
    Report.RemoveFromEnd(TEXT("}"));
    Report+=FString::Printf(TEXT(",\"map_id\":\"%s\",\"scheduled_boss_seconds\":%.1f,\"map_unlock_fixture\":%s,\"maximum_talos_phase\":%d,\"talos_attack_mask\":%d}"),
        *BalanceMapId.ToString(),Mode->RunDuration,BalanceMapId==TEXT("AshenDunes")?TEXT("true"):TEXT("false"),MaximumTalosPhase,TalosAttackMask);
    Reports.Add(Report);
    const FString Folder = OutputFolder / BalanceCharacterId.ToString();
    IFileManager::Get().MakeDirectory(*Folder, true);
    FFileHelper::SaveStringToFile(Report, *(Folder / FString::Printf(TEXT("%02d-%s.json"), Attempt, *Weapon)));
    if(Mode->RunReport&&Mode->RunReport->IsFinished())
        FFileHelper::SaveStringToFile(Mode->RunReport->BuildReportText(),*(Folder/FString::Printf(TEXT("%02d-%s-PlaytestReport.txt"),Attempt,*Weapon)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE RESULT %s"), *Report);
    if (!bConfiguredVeteran&&Attempt < BaselineAttempts)
    {
        // Reconstruct one legal cumulative account from independent starter runs.
        // Award only original run currency here; quest rewards are evaluated once
        // against the cumulative receipts and are never copied/paid a second time.
        EarnedProfile->AwardRun(Mode->RunId,Mode->RunObols,Mode->RunLoot,Mode->RunCharacterExperienceEarned,
            BalanceCharacterId,Mode->RunTime,Mode->Kills,Outcome==TEXT("victory"));
        EarnedProfile->RecordQuestProgress(TemporaryProfile->GetQuestState().ActiveRun,true);
    }
    ++Attempt;
    bAttemptActive = false;
    if (bConfiguredVeteran||Attempt >= BaselineAttempts+1 || (Attempt == BaselineAttempts && SuccessfulDeadlineAttempts > 0)) Finish();
}

void URogueBalanceSubsystem::Finish()
{
    bFinished = true;
    const FString Report = TEXT("{\"method\":\"Unattended bot, fixed-step engine simulation. Starter and earned_progression_retry use actual rewards. Configured_veteran explicitly seeds logged starting progression and is not earned gameplay. Full-flow seeks physical scrolls and designated champions and chooses only real eligible offers, preferring Stone Ward and Thornlash without guaranteeing them. A positive diagnostic_life explicitly replaces maximum Life for coverage; such a run is not survival or win-rate evidence. No damage, kill, power, run-time or duration grants during combat. Observed health loss is a sampled lower bound when healing and damage coincide. No human playtest claim.\",\"results\":[") +
        FString::Join(Reports, TEXT(",")) + TEXT("]}");
    FFileHelper::SaveStringToFile(Report, *(OutputFolder / BalanceCharacterId.ToString() / TEXT("Report.json")));
    UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE COMPLETE attempts=%d deadline_coverage=%d"), Reports.Num(), SuccessfulDeadlineAttempts);
    FPlatformMisc::RequestExitWithStatus(false, 0);
}

void URogueBalanceSubsystem::Tick(float DeltaTime)
{
    if (bFinished) return;
    ARogueGameMode* Mode = GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if (!Mode || !Mode->Hero || !Mode->Progression) return;
    if (!bInitialized)
    {
        if(Mode->Progression->IsPersistentProfile())
        {UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE requires a nonpersistent unattended profile"));FPlatformMisc::RequestExitWithStatus(false,2);bFinished=true;return;}
        OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/AscensionBalance");
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceLabel="),Label)) OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/ChronicleBalance")/FPaths::MakeValidFileName(Label);
        FString Character;
        FString RequestedMap;
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceMap="),RequestedMap))BalanceMapId=FName(*RequestedMap);
        if(BalanceMapId!=TEXT("ShoresOfStyx")&&BalanceMapId!=TEXT("AshenDunes"))
        {UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE unknown expedition"));FPlatformMisc::RequestExitWithStatus(false,2);bFinished=true;return;}
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceCharacter="),Character)) BalanceCharacterId=FName(*Character);
        if(!Mode->Progression->SelectCharacter(BalanceCharacterId) && Mode->Progression->GetActiveCharacterId()!=BalanceCharacterId)
        {
            UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE unknown character %s"),*BalanceCharacterId.ToString());
            FPlatformMisc::RequestExitWithStatus(false,2); bFinished=true; return;
        }
        BaselineAttempts=BalanceCharacterId==TEXT("Hecate")?2:1;
        StarterInventory = Mode->Progression->Inventory;
        FString Profile;
        bFullFlow=FParse::Param(FCommandLine::Get(),TEXT("RogueBalanceFullFlow"));
        FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceRestlessHost="),ConfiguredRestlessHostRank);
        ConfiguredRestlessHostRank=FMath::Clamp(ConfiguredRestlessHostRank,0,5);
        if(bFullFlow)FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceDiagnosticLife="),DiagnosticLife);
        DiagnosticLife=FMath::Clamp(DiagnosticLife,0.f,1000000.f);
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceProfile="),Profile))
        {
            if(!Profile.Equals(TEXT("Veteran"),ESearchCase::IgnoreCase))
            {UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE unknown explicit profile %s"),*Profile);FPlatformMisc::RequestExitWithStatus(false,2);bFinished=true;return;}
            bConfiguredVeteran=true;
            FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceCharacterLevel="),ConfiguredCharacterLevel);
            FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceGearLevel="),ConfiguredGearLevel);
            FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceDifficulty="),ConfiguredDifficultyRanks);
            FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceQuestCount="),ConfiguredQuestCount);
            ConfiguredCharacterLevel=FMath::Clamp(ConfiguredCharacterLevel,1,50);
            ConfiguredGearLevel=FMath::Clamp(ConfiguredGearLevel,1,20);
            int32 AvailableRanks=0;for(const auto& D:RogueSanctuaryUpgrades::DifficultyCatalog())AvailableRanks+=D.RankCosts.Num();
            ConfiguredDifficultyRanks=FMath::Clamp(ConfiguredDifficultyRanks,0,AvailableRanks);
            ConfiguredQuestCount=FMath::Clamp(ConfiguredQuestCount,0,RogueQuests::Catalog().Num());
        }
        FString RequestedComparison;
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceComparison="),RequestedComparison))
        {
            for(const TCHAR* Name:{TEXT("Baseline"),TEXT("Gear"),TEXT("Talents"),TEXT("Combined"),TEXT("Signature")})
                if(RequestedComparison.Equals(Name,ESearchCase::IgnoreCase)){Comparison=Name;break;}
            float RequestedLife=0.f;FParse::Value(FCommandLine::Get(),TEXT("RogueBalanceDiagnosticLife="),RequestedLife);
            if(Comparison.IsEmpty()||!FMath::IsFinite(RequestedLife)||RequestedLife!=0.f)
            {UE_LOG(LogTemp,Error,TEXT("ROGUE BALANCE comparison requires a known case and no diagnostic Life override"));FPlatformMisc::RequestExitWithStatus(false,2);bFinished=true;return;}
            // Comparison fixtures deliberately ignore the legacy Veteran defaults.
            // Every arm starts with the same XP budget and zero currency/quests/difficulty.
            bConfiguredVeteran=true;bFullFlow=true;BaselineAttempts=1;
            ConfiguredCharacterLevel=25;ConfiguredGearLevel=6;ConfiguredDifficultyRanks=ConfiguredQuestCount=ConfiguredRestlessHostRank=0;
            DiagnosticLife=0.f;
        }
        EarnedProfile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());
        EarnedProfile->SelectCharacter(BalanceCharacterId);EarnedProfile->Inventory=StarterInventory;EarnedProfile->Obols=0;
        if (APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0)) Controller->SetActorTickEnabled(false);
        bInitialized = true;
    }
    if (!bAttemptActive) { StartAttempt(Mode); return; }
    ARogueHero* Hero = Mode->Hero;
    MaximumDelta = FMath::Max(MaximumDelta, DeltaTime);
    ObservedHealthLoss += FMath::Max(0.f, LastHealth - Hero->Health);
    MinimumHealth = FMath::Min(MinimumHealth, Hero->Health);
    LastHealth = Hero->Health;
    MaximumEnemies = FMath::Max(MaximumEnemies, Mode->Enemies.Num());
    if(Mode->Divinity)MaximumPowers=FMath::Max(MaximumPowers,Mode->Divinity->GetAcquiredPowerCount());
    if(Mode->PowerScrolls)
    {
        MaximumCollectedScrolls=FMath::Max(MaximumCollectedScrolls,Mode->PowerScrolls->GetCollectedCount());
        MaximumDefeatedChampions=FMath::Max(MaximumDefeatedChampions,Mode->PowerScrolls->GetDefeatedEncounterCount());
    }
    if(Mode->Summons){const auto Army=Mode->Summons->GetSnapshot();MaximumAllies=FMath::Max(MaximumAllies,Army.ActiveCount);MaximumSkeletons=FMath::Max(MaximumSkeletons,Army.Warriors+Army.Archers+Army.Captains);MaximumGhosts=FMath::Max(MaximumGhosts,Army.Ghosts);}

    if(!Comparison.IsEmpty())
    {
        static const float Times[]={60.f,300.f,600.f};
        static const TCHAR* Labels[]={TEXT("minute_1"),TEXT("minute_5"),TEXT("minute_10")};
        while(NextComparisonCheckpoint<3&&Mode->RunTime>=Times[NextComparisonCheckpoint])
            ComparisonSnapshots.Add(CaptureComparisonSnapshot(Mode,Labels[NextComparisonCheckpoint++]));
        if(Mode->Boss&&!bComparisonBossSnapshot)
        {ComparisonSnapshots.Add(CaptureComparisonSnapshot(Mode,TEXT("boss_spawn")));bComparisonBossSnapshot=true;}
    }

    if (Mode->Boss)
    {
        if(Mode->IsAshenDunes())
        {
            MaximumTalosPhase=FMath::Max(MaximumTalosPhase,Mode->Boss->GetDunesPhase());
            if(Mode->Boss->TelegraphRemaining>0.f)TalosAttackMask|=1<<Mode->Boss->GetDunesAttackId();
        }
        else
        {
            MaximumWardenPhase=FMath::Max(MaximumWardenPhase,Mode->Boss->GetWardenPhase());
            if(Mode->Boss->TelegraphRemaining>0.f)WardenAttackMask|=1<<Mode->Boss->GetWardenAttackId();
        }
        if (BossFirstSeen < 0.f) { BossFirstSeen = Mode->RunTime; MinimumBossHealth = Mode->Boss->Health; }
        MinimumBossHealth = FMath::Min(MinimumBossHealth, Mode->Boss->Health);
    }
    if (Mode->Phase == ERoguePhase::Defeat || Mode->Phase == ERoguePhase::Victory)
    { FinishAttempt(Mode, Mode->Phase == ERoguePhase::Victory ? TEXT("victory") : TEXT("defeat")); return; }
    if (Mode->Phase == ERoguePhase::ChoosingBoon) { ChooseBoon(Mode); return; }
    if (Mode->Phase == ERoguePhase::Interacting) { Mode->CancelWorldInteraction(); return; }
    if (Mode->Phase != ERoguePhase::Playing) return;
    AttemptElapsed += DeltaTime;
    if (Mode->RunTime >= NextProgressLog)
    {
        UE_LOG(LogTemp, Display, TEXT("ROGUE BALANCE PROGRESS weapon=%s time=%.0f level=%d kills=%d hp=%.1f enemies=%d"),
            *URogueProgression::WeaponName(ActiveWeapon), Mode->RunTime, Mode->Level, Mode->Kills, Hero->Health, Mode->Enemies.Num());
        NextProgressLog += 60.f;
    }
    // A normal Warden encounter gets ten additional minutes before an honest timeout report.
    if (!Mode->bVictoryPending&&Mode->RunTime > Mode->RunDuration + 600.f) { FinishAttempt(Mode, TEXT("boss_timeout")); return; }
    if(AttemptElapsed>Mode->RunDuration+660.f) {FinishAttempt(Mode,TEXT("collection_or_simulation_timeout"));return;}
    DecisionCountdown -= DeltaTime;
    if (DecisionCountdown <= 0.f) { DecideMovement(Mode, Hero); DecisionCountdown = .08f; }
}
