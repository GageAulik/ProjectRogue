#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEvolutionMaxBuildAudit.h"
#include "RogueEvolutionDamageAudit.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RogueWarningSigil.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSettings.h"
#include "RogueVFX.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Deliberately excluded from Shipping. Every fixture uses public progression,
// purchase and pickup transactions. Only the test class can change enemy pools
// and suppress phase floors/hostile attacks in the separate sustained mode.
namespace RogueBossBalanceAudit
{
constexpr float Dt=1.f/60.f;
const FVector Origin(150,0,0);
using FJson=TSharedPtr<FJsonObject>;
TSharedPtr<FJsonValue> Json(const FJson& J){return MakeShared<FJsonValueObject>(J);}
FString Serialize(const FJson& J)
{FString S;auto W=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&S);FJsonSerializer::Serialize(J.ToSharedRef(),W);return S;}
bool Save(const FString& P,const FJson& J)
{return FFileHelper::SaveStringToFile(Serialize(J)+TEXT("\n"),*P,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);}
bool Selected(const FString& Filter,const FString& Value)
{if(Filter.IsEmpty()||Filter==TEXT("all"))return true;TArray<FString> Parts;Filter.ParseIntoArray(Parts,TEXT(","),true);return Parts.ContainsByPredicate([&](const FString& P){return P.Equals(Value,ESearchCase::IgnoreCase);});}
struct FOptions
{
    FString Output,Character,Build,Boss,Mode=TEXT("all");int32 Seed=933271,Limit=MAX_int32;
    float Seconds=60.f,FightSeconds=150.f,Timeout=180.f,TalosHP=8000000.f,AeacusHP=12000000.f;
    bool ProductionHP=false,MatchedInvestment=false;
    FOptions()
    {
        const TCHAR* A=FCommandLine::Get();
        FParse::Value(A,TEXT("RogueBossAuditOutput="),Output,false);FParse::Value(A,TEXT("RogueBossAuditCharacter="),Character,false);
        FParse::Value(A,TEXT("RogueBossAuditBuild="),Build,false);FParse::Value(A,TEXT("RogueBossAuditBoss="),Boss,false);
        FParse::Value(A,TEXT("RogueBossAuditMode="),Mode,false);FParse::Value(A,TEXT("RogueBossAuditLimit="),Limit);
        FParse::Value(A,TEXT("RogueBossAuditSeed="),Seed);FParse::Value(A,TEXT("RogueBossAuditSeconds="),Seconds);
        FParse::Value(A,TEXT("RogueBossAuditFightSeconds="),FightSeconds);FParse::Value(A,TEXT("RogueBossAuditTimeout="),Timeout);
        FParse::Value(A,TEXT("RogueBossAuditTalosHP="),TalosHP);FParse::Value(A,TEXT("RogueBossAuditAeacusHP="),AeacusHP);
        ProductionHP=FParse::Param(A,TEXT("RogueBossAuditProductionHP"));
        MatchedInvestment=FParse::Param(A,TEXT("RogueBossAuditMatchedInvestment"));
        if(Output.IsEmpty())Output=FPaths::ProjectSavedDir()/TEXT("Validation/BossBalance")/FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Output=FPaths::ConvertRelativePathToFull(Output);
    }
    bool Valid()const{return Limit>0&&Seconds>=15.f&&Seconds<=120.f&&FightSeconds>=30.f&&FightSeconds<=240.f&&Timeout>0.f&&TalosHP>=1.f&&AeacusHP>=1.f&&FMath::IsFinite(TalosHP)&&FMath::IsFinite(AeacusHP);}
};
struct FWorld
{
    UWorld* World=nullptr;UGameInstance* Instance=nullptr;ARogueGameMode* M=nullptr;ARogueHero* H=nullptr;bool Initialized=false;
    bool Init()
    {
        if(!GEngine)return false;
        const auto V=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false)
            .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&V);if(!World)return false;
        auto& C=GEngine->CreateNewWorldContext(EWorldType::Game);C.SetCurrentWorld(World);Instance=NewObject<UGameInstance>(GEngine);
        C.OwningGameInstance=Instance;World->SetGameInstance(Instance);World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;M=World->GetAuthGameMode<ARogueGameMode>();H=World->SpawnActor<ARogueHero>();
        if(!M||!H)return false;World->InitializeActorsForPlay(FURL());World->BeginPlay();Instance->Init();Initialized=true;
        auto* S=Instance->GetSubsystem<URogueSettings>();if(!S)return false;S->CombatEffectsScale=0.f;S->bShowDamageNumbers=S->bShowCriticalNumbers=S->bShowHealingNumbers=false;
        M->Hero=H;M->Progression=URogueProgression::CreateTransientProfile(Instance);M->bArtPreview=true;M->StartRun();
        TArray<ARogueArena*> Arenas;for(TActorIterator<ARogueArena> It(World);It;++It)Arenas.Add(*It);for(auto* A:Arenas)A->Destroy();
        M->MaximumEnemies=128;M->LootChance=M->EliteLootChance=M->HeartDropChance=M->MagnetDropChance=M->OdynLightningDropChance=0.f;
        return M->Divinity&&!M->Progression->IsPersistentProfile();
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);if(Initialized)Instance->Shutdown();World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
struct FCase
{FName Character;FString Build,Boss,Mode,Id;bool Optimized=false,Stress=false,Matched=false;int32 Kind=0,Level=1,Improvements=0;};
TArray<FCase> Cases(const FOptions& O)
{
    TArray<FCase> Out;const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
    for(FName Ch:Characters)for(const FString& B:{FString(TEXT("ordinary")),FString(TEXT("optimized")),FString(TEXT("stress")),FString(TEXT("summons")),FString(TEXT("weapon_procs"))})
    {
        if((B==TEXT("summons")&&Ch!=TEXT("Hecate"))||(B==TEXT("weapon_procs")&&Ch!=TEXT("FallenHoplite")))continue;
        for(int32 K:{ARogueEnemy::TalosKind,ARogueEnemy::AeacusKind})for(const FString& M:{FString(TEXT("sustained")),FString(TEXT("legacy_fight")),FString(TEXT("candidate_fight"))})
        {
            FCase C;C.Character=Ch;C.Build=B;C.Mode=M;C.Kind=K;C.Boss=K==ARogueEnemy::TalosKind?TEXT("Talos"):TEXT("Aeacus");
            C.Matched=O.MatchedInvestment&&B==TEXT("ordinary");C.Optimized=B!=TEXT("ordinary")||C.Matched;C.Stress=B==TEXT("stress");C.Level=C.Stress?172:C.Optimized?(K==ARogueEnemy::TalosKind?120:151):(K==ARogueEnemy::TalosKind?60:90);
            C.Improvements=C.Level-1;C.Id=Ch.ToString()+TEXT("-")+B+(C.Matched?TEXT("-matched"):TEXT(""))+TEXT("-")+C.Boss+TEXT("-")+M;
            if(Selected(O.Character,Ch.ToString())&&Selected(O.Build,B)&&Selected(O.Boss,C.Boss)&&Selected(O.Mode,M))Out.Add(C);
        }
    }
    if(Out.Num()>O.Limit)Out.SetNum(O.Limit);return Out;
}
bool BuildFixture(FWorld& W,const FCase& C,int32 Seed,FJson& Manifest,FString& Error)
{
    Manifest=MakeShared<FJsonObject>();auto* M=W.M;auto* P=M->Progression.Get();auto* D=M->Divinity.Get();M->Phase=ERoguePhase::Preparation;M->bInSanctuary=true;
    const auto Fail=[&](const FString& S){Error=S;Manifest->SetBoolField(TEXT("success"),false);Manifest->SetStringField(TEXT("error"),S);return false;};
    if(!P->SelectCharacter(C.Character))return Fail(TEXT("Public character selection rejected"));
    P->Inventory.Reset();P->Equipped.Init(FGuid(),9);const int32 CharLevel=C.Optimized?50:30;
    const int32 GearLevel=C.Stress?20:C.Optimized?6:5;FRandomStream Random(Seed+GetTypeHash(C.Character.ToString()));TArray<FRogueItem> Gear;
    TSet<int32> Slots;
    for(int32 Attempt=0;Attempt<5000&&Slots.Num()<9;++Attempt)
    {
        const FRogueItem Item=P->GenerateItem(Random,GearLevel,ERogueRarity::Rare);
        if(!Item.Id.IsValid()||Item.Rarity!=ERogueRarity::Rare||Item.Slot==ERogueSlot::Weapon&&Item.WeaponType!=P->GetPrimaryWeapon())continue;
        int32 Slot=int32(Item.Slot);if(Item.Slot==ERogueSlot::Ring)Slot=Slots.Contains(6)?7:6;else if(Item.Slot==ERogueSlot::Head)Slot=8;
        if(Slot<0||Slot>8||Slots.Contains(Slot))continue;Slots.Add(Slot);Gear.Add(Item);
    }
    if(Slots.Num()!=9||!P->AwardRun(FGuid::NewGuid(),0,Gear,P->GetExperienceForCharacterLevel(CharLevel),C.Character))return Fail(TEXT("Public prior-run generated gear/character XP fixture rejected"));
    TArray<TSharedPtr<FJsonValue>> Equipment;
    for(const auto& Item:Gear)
    {
        const int32 Index=P->FindItemIndex(Item.Id);const int32 Slot=Item.Slot==ERogueSlot::Ring?(P->GetEquippedItemAtSlot(6)?7:6):Item.Slot==ERogueSlot::Head?8:int32(Item.Slot);
        if(Index<0||!P->EquipItem(Index,Slot))return Fail(TEXT("Public compatible generated equipment transaction rejected"));
        auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("slot"),Slot);J->SetStringField(TEXT("base"),Item.BaseId.ToString());J->SetNumberField(TEXT("level"),Item.ItemLevel);
        J->SetStringField(TEXT("rarity"),P->RarityName(Item.Rarity));J->SetStringField(TEXT("description"),P->DescribeItem(Item));Equipment.Add(Json(J));
    }
    for(int32 Pass=0;Pass<50&&P->GetAvailableTalentPoints()>0;++Pass)
    {
        bool Advanced=false;for(int32 I:P->GetActiveTalentIndices())if(P->CanBuyTalent(I)){if(!P->BuyTalent(I))return Fail(TEXT("Public talent transaction rejected"));Advanced=true;if(P->GetAvailableTalentPoints()==0)break;}
        if(!Advanced)break;
    }
    TArray<TSharedPtr<FJsonValue>> Talents;for(int32 I:P->GetActiveTalentIndices())if(P->TalentRanks.IsValidIndex(I)&&P->TalentRanks[I]>0)
    {auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("id"),P->GetTalents()[I].Id.ToString());J->SetNumberField(TEXT("rank"),P->TalentRanks[I]);Talents.Add(Json(J));}
    M->RunCharacterId=C.Character;M->ActiveMapId=C.Kind==ARogueEnemy::TalosKind?RogueMaps::Dunes():RogueMaps::Causeway();
    M->RunDuration=RogueMaps::Duration(M->ActiveMapId);M->RunTime=M->RunDuration;M->RunSeed=Seed;M->RunRandom.Initialize(Seed);M->Level=C.Level;
    M->bInSanctuary=false;D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    M->RunDifficulty=FRogueDifficultyEffects();M->EnemyHealthMultiplier=1.f;M->Phase=ERoguePhase::Playing;M->bRunOverviewOpen=false;M->bVictoryPending=false;
    W.H->ResetForRun();W.H->SetActorLocation(Origin);M->PowerScrolls->StartRun();
    TArray<FName> Parents;
    if(C.Build==TEXT("ordinary"))Parents={TEXT("MoonScythe"),TEXT("EmberFan"),TEXT("Thornlash"),TEXT("FrozenSpikes"),TEXT("BirdSwarm"),TEXT("GraniteRing")};
    else if(C.Build==TEXT("summons"))Parents={TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),TEXT("SoulHarvest"),TEXT("FuneralRites")};
    else if(C.Build==TEXT("weapon_procs"))Parents={TEXT("IonSparks"),TEXT("DivineReprisal"),TEXT("Riptide"),TEXT("SearingBrand"),TEXT("Thunderbolt"),TEXT("SacredGround")};
    else Parents={TEXT("SacredGround"),TEXT("Thunderbolt"),TEXT("StaticField"),TEXT("IonSparks"),TEXT("AlphaPack"),TEXT("DivineReprisal")};
    const ERogueRarity Quality=C.Stress?ERogueRarity::Legendary:C.Optimized?ERogueRarity::Unique:ERogueRarity::Rare;
    TArray<TSharedPtr<FJsonValue>> Purchases,Masteries;int32 Paid=0,Acquired=0;
    const auto Purchase=[&](FName Id)->bool
    {
        const int32 I=D->FindPower(Id);if(I<0)return false;const auto& Def=D->GetDefinitions()[I];const int32 Old=D->GetRank(Id);
        if(Old>=(Def.bRepeatable?5:Def.MaxRank))return false;
        const bool Acquire=D->GetCategory(Id)==ERoguePowerCategory::Power&&Old==0;
        if(!Acquire&&!C.Stress&&Paid>=C.Improvements)return false;
        if(!RogueEvolutionMaxAudit::EarnMastery(M,Id,Masteries,Error))return false;
        const ERogueChoiceSource Source=Acquire?ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp;
        const ERogueRarity R=RoguePowerEvolution::Find(Id)?ERogueRarity::Common:Def.bLegendaryOnly?ERogueRarity::Legendary:Quality;
        if(!D->IsEligibleForChoice(I,Source)||!D->HasMeaningfulUpgrade(I,R))return false;
        D->GenerateChoices(Source);M->BoonChoices={I};M->BoonChoiceRarities={R};M->Phase=ERoguePhase::ChoosingBoon;
        if(!D->AcquireChoice(0)){Error=TEXT("Public AcquireChoice rejected ")+Id.ToString();return false;}M->Phase=ERoguePhase::Playing;W.H->RefreshStats();
        if(Acquire)++Acquired;else ++Paid;auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("id"),Id.ToString());J->SetNumberField(TEXT("rank"),D->GetRank(Id));
        J->SetStringField(TEXT("rarity"),P->RarityName(R));J->SetStringField(TEXT("source"),Acquire?TEXT("PowerScroll"):TEXT("LevelUp"));Purchases.Add(Json(J));return true;
    };
    // Six scroll acquisitions are separate from the finite level-choice budget.
    for(FName Parent:Parents)if(!Purchase(Parent))return Fail(TEXT("Six-power scroll acquisition rejected: ")+Parent.ToString()+TEXT(" ")+Error);
    // Rank2, rank3 and one specialization are three actual improvements, not
    // direct writes to ownership or the evolution receipt count.
    for(FName Parent:Parents){if(!Purchase(Parent)||!Purchase(Parent)||!Purchase(FName(*(TEXT("PowerMight.")+Parent.ToString()))))return Fail(TEXT("Parent/specialization fixture rejected: ")+Parent.ToString()+TEXT(" ")+Error);}
    TArray<FName> Targets;
    const auto Add=[&](FName Id){if(D->FindPower(Id)>=0)Targets.AddUnique(Id);};
    for(FName Parent:Parents)
    {
        for(const auto& U:RoguePowerUpgrades::GetDefinitions())if(U.ParentId==Parent)Add(U.Id);
        for(const auto& Def:D->GetDefinitions())if(D->GetPowerParent(Def.Id)==Parent&&!Def.Id.ToString().StartsWith(TEXT("PowerReach.")))Add(Def.Id);
    }
    for(const TCHAR* Id:{TEXT("PredatorsFocus"),TEXT("HuntersMark"),TEXT("ExecutionersDue"),TEXT("QuickHands"),TEXT("SilverVolley"),TEXT("Aegis"),TEXT("Bulwark"),TEXT("RimeWard"),TEXT("Seafoam"),TEXT("SecondWind"),TEXT("FleetFoot"),TEXT("GravePact"),TEXT("PackBond"),TEXT("UnfinishedBusiness"),TEXT("WildGrowth"),TEXT("Farsight"),TEXT("TitansReach")})Add(Id);
    for(const auto& Def:D->GetDefinitions())if(D->GetCategory(Def.Id)==ERoguePowerCategory::WeaponUpgrade)Add(Def.Id);
    // Round-robin progression prevents combining six independent maximum
    // investments in finite-budget cases. Stress is explicitly uncapped.
    for(int32 Pass=0;Pass<15&&(C.Stress||Paid<C.Improvements);++Pass)
    {bool Advanced=false;for(FName Id:Targets){Advanced=Purchase(Id)||Advanced;if(!Error.IsEmpty())return Fail(Error);if(!C.Stress&&Paid>=C.Improvements)break;}if(!Advanced)break;}
    if(!C.Stress&&Paid>C.Improvements)return Fail(TEXT("Fixture exceeded real Level-1 improvement budget"));
    TArray<FName> Evolutions;
    if(C.Build==TEXT("ordinary"))Evolutions={TEXT("PowerAscension.MoonScythe.HarvestOrbit"),TEXT("PowerAscension.EmberFan.PhoenixDescent")};
    else if(C.Build==TEXT("summons"))Evolutions={TEXT("PowerAscension.AsphodelLegion.MyrmidonCharge"),TEXT("PowerAscension.ShadesOfStyx.SoulWeavers")};
    else if(C.Build==TEXT("weapon_procs"))Evolutions={TEXT("PowerAscension.IonSparks.LivingLightning"),TEXT("PowerAscension.DivineReprisal.SentinelsOfLight")};
    else Evolutions={TEXT("PowerAscension.SacredGround.PillarsOfJudgment"),TEXT("PowerAscension.Thunderbolt.Thunderhead")};
    D->StartDivineSpark();const int32 Allowance=RogueMaps::EvolutionOpportunities(M->ActiveMapId);TArray<TSharedPtr<FJsonValue>> EvolutionReceipts;
    if(Allowance!=D->GetDivineSparkRewardCount()||Allowance<1||Allowance>2)return Fail(TEXT("Production chapter Spark allowance mismatch"));
    for(int32 I=0;I<Allowance;++I)
    {
        FVector Marker;if(!D->GetDivineSparkMarker(Marker,I))return Fail(TEXT("Production Spark placement failed"));W.H->SetActorLocation(Marker);M->Phase=ERoguePhase::Playing;D->RefreshDivineSparkPresentation();
        const auto Defenders=M->Enemies;int32 Cleared=0;for(ARogueEnemy* E:Defenders)if(IsValid(E)&&D->IsDivineSparkGuard(E)&&!E->bDead)
        {for(int32 H=0;H<4&&!E->bDead;++H)E->TakeHit(E->MaxHealth*1000.f,false);if(E->bDead)++Cleared;}
        auto* Pickup=D->GetDivineSparkActor(I);if(Cleared!=5||!Pickup||!D->CollectDivineSpark(D->GetDivineSparkRewardId(I),Pickup))return Fail(TEXT("Actual five-guardian Spark collection failed"));Pickup->Destroy();
        M->Phase=ERoguePhase::Paused;M->bRunOverviewOpen=true;if(!D->TryAscend(Evolutions[I]))return Fail(TEXT("Public legal Evolution transaction failed"));M->Phase=ERoguePhase::Playing;M->bRunOverviewOpen=false;
        auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("id"),Evolutions[I].ToString());J->SetNumberField(TEXT("guardians_cleared"),Cleared);J->SetNumberField(TEXT("spark_index"),I);EvolutionReceipts.Add(Json(J));
    }
    for(ARogueEnemy* E:M->Enemies)if(IsValid(E))E->Destroy();M->Enemies.Reset();M->InvalidateEnemySeparation();W.H->SetActorLocation(Origin);W.H->ResetForRun();M->Phase=ERoguePhase::Playing;
    Manifest->SetBoolField(TEXT("success"),true);Manifest->SetBoolField(TEXT("transient_profile"),true);Manifest->SetBoolField(TEXT("matched_investment"),C.Matched);
    Manifest->SetStringField(TEXT("fixture_kind"),C.Stress?TEXT("Separate maximum-investment stress; no run purchase budget claim"):C.Matched?TEXT("Matched-investment ordinary power family: same run level, character level, gear and selected rarity inputs as optimized; not an empirical player percentile"):TEXT("Authored reachable finite-budget late-run loadout; not an empirical player percentile"));
    Manifest->SetStringField(TEXT("character"),C.Character.ToString());Manifest->SetNumberField(TEXT("character_level"),P->GetCharacterLevel());Manifest->SetNumberField(TEXT("talent_points"),P->GetSpentTalentPoints());
    Manifest->SetNumberField(TEXT("run_level"),C.Level);Manifest->SetNumberField(TEXT("available_level_choices"),C.Improvements);Manifest->SetNumberField(TEXT("paid_improvements"),Paid);
    Manifest->SetNumberField(TEXT("unused_level_choices"),C.Stress?0:C.Improvements-Paid);Manifest->SetNumberField(TEXT("scroll_acquisitions"),Acquired);Manifest->SetNumberField(TEXT("evolution_allowance"),Allowance);
    Manifest->SetStringField(TEXT("rarity_policy"),C.Matched?TEXT("Matched ordinary family uses Unique nonbehavior offers and Common behavior offers, identical to optimized tier. Controlled reachable rarity assumption, not the observed draft distribution."):TEXT("Uniform Rare ordinary / Unique optimized / Legendary stress selected offers; behavior upgrades Common as required. Controlled reachable rarity assumption, not the observed draft distribution."));
    Manifest->SetStringField(TEXT("selected_nonbehavior_rarity"),P->RarityName(Quality));Manifest->SetNumberField(TEXT("gear_fixture_level"),GearLevel);
    Manifest->SetStringField(TEXT("gear_policy"),C.Matched?TEXT("Matched ordinary family uses deterministically generated compatible Rare equipment level6 with identical optimized character seed; generated affixes preserved, actual EquipItem transactions."):TEXT("Deterministically generated compatible Rare equipment, levels5 ordinary /6 optimized /20 stress veteran stash; generated affixes preserved, actual EquipItem transactions."));
    Manifest->SetStringField(TEXT("mastery_policy"),TEXT("Synthetic qualified prior-run receipts through RecordQuestProgress; explicit, not measured prior combat"));
    Manifest->SetArrayField(TEXT("equipment"),Equipment);Manifest->SetArrayField(TEXT("talents"),Talents);Manifest->SetArrayField(TEXT("purchase_order"),Purchases);Manifest->SetArrayField(TEXT("mastery_fixtures"),Masteries);Manifest->SetArrayField(TEXT("evolutions"),EvolutionReceipts);
    return D->GetAcquiredPowerCount()==6&&D->GetCollectedDivineSparkCount()==Allowance;
}
struct FSource {double Damage=0,Resolved=0,Overkill=0;int32 Hits=0;};
struct FManualFrame {UWorld* World;bool Prior;FManualFrame(UWorld* W):World(W),Prior(W->bInTick){World->bInTick=true;}~FManualFrame(){World->bInTick=Prior;}};
struct FObserver {~FObserver(){RogueEvolutionDamageAudit::Observer=nullptr;}};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueBossBalanceAuditTest,"ProjectRogue.Balance.CompleteBuildBossAudit",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueBossBalanceAuditTest::RunTest(const FString&)
{
    using namespace RogueBossBalanceAudit;
    if(!FParse::Param(FCommandLine::Get(),TEXT("RogueBossBalanceAudit"))){AddInfo(TEXT("Opt-in boss matrix: supply -RogueBossBalanceAudit and a unique output directory"));return true;}
    FOptions O;if(!O.Valid()){AddError(TEXT("Invalid boss audit options"));return false;}IFileManager::Get().MakeDirectory(*O.Output,true);
    const auto Matrix=Cases(O);if(Matrix.IsEmpty()){AddError(TEXT("Boss audit filters selected no cases"));return false;}
    auto Report=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Rows;int32 Failed=0;
    Report->SetStringField(TEXT("created_utc"),FDateTime::UtcNow().ToIso8601());Report->SetStringField(TEXT("method"),TEXT("Fresh native isolated worlds; production current weapon cadence, damage, stats, summons and projectiles. 60Hz manual frames. No ambient wave director or terrain: clear boss arena fallback. Actual boss adds retained. Deterministic movement/dodge controller is not a human win-rate model. Candidate pool overrides and legacy baseline are test-only, fixed for every build. Sustained mode suppresses hostile attacks and phase floors and uses a durable half-Life pool; it is not a survival/encounter-duration test."));
    Report->SetStringField(TEXT("budget_evidence"),TEXT("Level-1 paid choices and six separate scroll acquisitions. Ordinary levels60/90 and character30 are authored representative scenarios, not measured averages. Optimized120/151 reflect observed historical pre-boss120+ Talos and final151 Causeway sensitivity; prior observations predate some spacing/cadence changes. Stress maximizes all attached tracks, repeatables5, gear20 veteran stash and character50; separate from finite-budget tuning."));
    Report->SetNumberField(TEXT("seed"),O.Seed);Report->SetNumberField(TEXT("dt"),Dt);Report->SetBoolField(TEXT("candidate_uses_production_hp"),O.ProductionHP);
    Report->SetBoolField(TEXT("matched_investment"),O.MatchedInvestment);
    Report->SetStringField(TEXT("matched_investment_method"),O.MatchedInvestment?TEXT("Ordinary family uses identical optimized tier inputs: run levels120 Talos/151 Aeacus, character50, generated Rare gear6 with same character seed, Unique nonbehavior offers and Common behavior offers. Six ordinary powers and their MoonScythe/EmberFan Evolutions retained. Paid choices remain bounded by Level-1; actual receipts/unused choices reported."):TEXT("Disabled: original ordinary60/90 lower-investment sensitivity retained unchanged; do not use its comparison to optimized120/151 as an isolated family comparison."));
    const auto Checkpoint=[&](bool Complete){Report->SetBoolField(TEXT("complete"),Complete);Report->SetNumberField(TEXT("failed"),Failed);Report->SetNumberField(TEXT("case_count"),Rows.Num());Report->SetArrayField(TEXT("cases"),Rows);return Save(O.Output/TEXT("Report.json"),Report);};
    for(const FCase& C:Matrix)
    {
        const double Began=FPlatformTime::Seconds();auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("case_id"),C.Id);Row->SetStringField(TEXT("character"),C.Character.ToString());
        Row->SetStringField(TEXT("build_kind"),C.Build);Row->SetStringField(TEXT("boss"),C.Boss);Row->SetStringField(TEXT("mode"),C.Mode);Row->SetBoolField(TEXT("stress"),C.Stress);
        Row->SetBoolField(TEXT("matched_investment"),C.Matched);
        auto Progress=MakeShared<FJsonObject>();Progress->SetStringField(TEXT("case"),C.Id);Progress->SetStringField(TEXT("status"),TEXT("running"));Save(O.Output/TEXT("Progress.json"),Progress);
        AddInfo(TEXT("Boss matrix starting ")+C.Id);FString Error,Status=TEXT("passed");FWorld W;FJson Manifest;
        if(!W.Init()){Status=TEXT("setup_failed");Error=TEXT("Isolated world setup failed");}
        else if(!BuildFixture(W,C,O.Seed,Manifest,Error))Status=TEXT("build_failed");
        if(Manifest)Row->SetObjectField(TEXT("build"),Manifest);
        if(Status==TEXT("passed"))
        {
            auto* M=W.M;auto* H=W.H;auto* D=M->Divinity.Get();const FVector P=Origin+FVector(220,0,0);auto* E=M->SpawnEnemy(C.Kind,&P);
            if(!E){Status=TEXT("spawn_failed");Error=TEXT("Production boss SpawnEnemy failed");}
            else
            {
                M->Boss=E;const float ProductionHP=E->MaxHealth,BaseHP=M->EnemyArchetypes[C.Kind].BaseHealth;
                const float LegacyHP=ProductionHP*((C.Kind==ARogueEnemy::TalosKind?33000.f:24000.f)/BaseHP);
                const bool Sustained=C.Mode==TEXT("sustained");const float Candidate=O.ProductionHP?ProductionHP:C.Kind==ARogueEnemy::TalosKind?O.TalosHP:O.AeacusHP;
                const float Pool=C.Mode==TEXT("legacy_fight")?LegacyHP:Candidate;E->Health=E->MaxHealth=Pool;
                if(Sustained)
                {
                    E->Health=5000000000.f;E->MaxHealth=10000000000.f;E->MoveSpeed=E->ContactDamage=0.f;E->AttackCountdown=E->ContactCountdown=E->CloseMeleeCooldownRemaining=1000000.f;
                    if(C.Kind==ARogueEnemy::TalosKind){E->DunesPhase=3;E->bDunesPhasePatternComplete=true;E->DunesPattern=0;E->DunesRecoveryRemaining=0.f;}
                    else {E->CausewayPhase=3;E->bCausewayPhaseComplete=true;E->CausewayPattern=0;E->CausewayRecoveryRemaining=0.f;}
                }
                H->SetManualAim(true,E->GetActorLocation());H->SetMoveInput(FVector2D::ZeroVector);M->RunReport->BeginRun(M);
                const auto Driver=H->GetCombatStats();auto DriverJson=MakeShared<FJsonObject>();DriverJson->SetNumberField(TEXT("damage_before_critical"),Driver.Damage);DriverJson->SetNumberField(TEXT("attack_interval"),Driver.AttackInterval);
                DriverJson->SetNumberField(TEXT("critical_chance"),Driver.CritChance);DriverJson->SetNumberField(TEXT("critical_multiplier"),Driver.CritMultiplier);DriverJson->SetNumberField(TEXT("max_hero_health"),H->Stats.MaxHealth);Row->SetObjectField(TEXT("driver"),DriverJson);
                Row->SetNumberField(TEXT("production_effective_hp"),ProductionHP);Row->SetNumberField(TEXT("production_base_hp"),BaseHP);Row->SetNumberField(TEXT("legacy_effective_hp"),LegacyHP);Row->SetNumberField(TEXT("candidate_effective_hp"),Candidate);Row->SetNumberField(TEXT("fight_start_hp"),Pool);
                Row->SetNumberField(TEXT("measurement_max_hp"),E->MaxHealth);Row->SetNumberField(TEXT("measurement_start_hp"),E->GetPreciseHealth());Row->SetBoolField(TEXT("suppresses_hostile_attacks"),Sustained);Row->SetBoolField(TEXT("suppresses_phase_requirements"),Sustained);
                Row->SetStringField(TEXT("sustained_condition"),Sustained?TEXT("Moving boss at220, half-Life durable pool, no hostile attacks/phase floors/exposed-core bonus. Does not sample under35% execution bonuses."):TEXT("Actual boss AI, phase gates and hostile attacks; deterministic move/dodge controller in clear arena"));
                TMap<FName,FSource> Sources;double Damage=0,Resolved=0,Overkill=0,OtherDamage=0,Opening=0,Current=0,GateSeconds=0,ExposedSeconds=0,FirstHit=-1.;
                int32 Dodges=0,PhaseTransitions=0,Patterns=0,PeakAdds=0,LastPhase=1,LastPattern=0,PeakSummons=0,Frames=0;bool NonFinite=false,ExecuteThresholdCrossed=false;float MotionAge=0.f;
                TArray<TSharedPtr<FJsonValue>> PhaseEvents,Samples;FObserver Observer;
                RogueEvolutionDamageAudit::Observer=[&](const RogueEvolutionDamageAudit::FEvent& Hit)
                {
                    if(Hit.Enemy!=E){OtherDamage+=Hit.ActualHpLost;return;}
                    if(!FMath::IsFinite(Hit.ActualHpLost)||!FMath::IsFinite(Hit.ResolvedDamage)){NonFinite=true;return;}
                    // Retain partial evidence, but never accept a sustained
                    // window that entered the execute-bonus health band.
                    if(Sustained&&E->GetPreciseHealth()<double(E->MaxHealth)*.35)ExecuteThresholdCrossed=true;
                    Damage+=Hit.ActualHpLost;Resolved+=Hit.ResolvedDamage;Overkill+=Hit.Overkill;if(Current<=5.+1.e-6)Opening+=Hit.ActualHpLost;if(FirstHit<0.&&Hit.ActualHpLost>0.)FirstHit=Current;
                    const double Fraction=Hit.SecondarySource.IsNone()?0.:FMath::Clamp(double(Hit.SecondaryFraction),0.,1.);
                    const auto Add=[&](FName Id,double F){if(F<=0.)return;auto& S=Sources.FindOrAdd(Id);S.Damage+=Hit.ActualHpLost*F;S.Resolved+=Hit.ResolvedDamage*F;S.Overkill+=Hit.Overkill*F;++S.Hits;};
                    Add(Hit.SourceId,1.-Fraction);Add(Hit.SecondarySource,Fraction);
                };
                const float Maximum=Sustained?O.Seconds:O.FightSeconds;
                for(int32 Step=0;Step<FMath::CeilToInt(Maximum/Dt);++Step)
                {
                    if(FPlatformTime::Seconds()-Began>O.Timeout){Status=TEXT("timeout");Error=TEXT("Per-case wall limit reached; partial metrics retained");break;}
                    FManualFrame Frame(W.World);M->InvalidateEnemySeparation();Current=(Step+1)*double(Dt);M->RunTime=M->RunDuration+float(Current);
                    if(Sustained)
                    {
                        MotionAge+=Dt*(1.f-FMath::Clamp(E->GetMovementSlow(),0.f,1.f));E->SetActorLocation(Origin+FVector(220,0,0).RotateAngleAxis(MotionAge*45.f,FVector::UpVector));
                        H->SetMoveInput(FVector2D::ZeroVector);E->AttackCountdown=E->ContactCountdown=E->CloseMeleeCooldownRemaining=1000000.f;
                    }
                    else
                    {
                        const FVector Delta=H->GetActorLocation()-E->GetActorLocation();const FVector Radial=Delta.GetSafeNormal2D();const FVector Side(-Radial.Y,Radial.X,0.f);
                        const float Desired=H->IsMeleeWeapon()?FMath::Clamp(H->GetCurrentMeleeProfile().Reach*.72f,180.f,310.f):360.f;
                        FVector Move=Side*(FMath::FloorToInt(float(Current)/8.f)%2?-1.f:1.f)+Radial*FMath::Clamp((Desired-Delta.Size2D())/80.f,-1.f,1.f);
                        const bool Danger=C.Kind==ARogueEnemy::TalosKind?E->DunesContainsPoint(H->GetActorLocation()):E->CausewayContainsPoint(H->GetActorLocation());
                        if(Danger)
                        {
                            double Best=-MAX_dbl;for(int32 I=0;I<16;++I)
                            {
                                const FVector Dir=FVector(1,0,0).RotateAngleAxis(I*22.5f,FVector::UpVector);const FVector To=H->GetActorLocation()+Dir*230.f;
                                const bool Unsafe=C.Kind==ARogueEnemy::TalosKind?E->DunesContainsPoint(To):E->CausewayContainsPoint(To);
                                const double Score=(Unsafe?-10000.:10000.)-FMath::Abs(FVector::Dist2D(To,E->GetActorLocation())-Desired);if(Score>Best){Best=Score;Move=Dir;}
                            }
                        }
                        Move.Normalize();H->SetMoveInput({float(Move.X),float(Move.Y)});
                        if(Danger&&E->TelegraphRemaining>.02f&&E->TelegraphRemaining<.3f&&H->GetDodgeCharges()>0&&!H->IsDodging()){H->TryDodge();++Dodges;}
                    }
                    H->SetManualAim(true,E->GetActorLocation());H->Tick(Dt);D->Tick(Dt);if(M->Summons)M->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
                    TArray<TWeakObjectPtr<ARogueSummon>> Allies;for(TActorIterator<ARogueSummon> It(W.World);It;++It)if(!It->IsActorBeingDestroyed())Allies.Add(*It);
                    int32 Active=0;for(auto Weak:Allies)if(auto* A=Weak.Get()){A->Tick(Dt);Active+=A->IsActive()?1:0;}PeakSummons=FMath::Max(PeakSummons,Active);
                    TArray<TWeakObjectPtr<ARogueProjectile>> Shots;for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(!It->IsActorBeingDestroyed()&&(!Sustained||!It->IsHostileProjectile()))Shots.Add(*It);
                    for(auto Weak:Shots)if(auto* A=Weak.Get())A->Tick(Dt);
                    if(!Sustained){TArray<TWeakObjectPtr<ARogueDunesBolt>> Bolts;for(TActorIterator<ARogueDunesBolt> It(W.World);It;++It)if(!It->IsActorBeingDestroyed())Bolts.Add(*It);for(auto Weak:Bolts)if(auto* A=Weak.Get())A->Tick(Dt);}
                    const auto Enemies=M->Enemies;for(ARogueEnemy* A:Enemies)if(IsValid(A)&&!A->IsActorBeingDestroyed())A->Tick(Dt);
                    TArray<TWeakObjectPtr<ARogueWarningSigil>> Warnings;for(TActorIterator<ARogueWarningSigil> It(W.World);It;++It)if(!It->IsActorBeingDestroyed())Warnings.Add(*It);for(auto Weak:Warnings)if(auto* A=Weak.Get())A->Tick(Dt);
                    if(auto* V=ARogueVFXSystem::Get(M,false))V->Tick(Dt);++Frames;
                    if(!Sustained)
                    {
                        const int32 Phase=C.Kind==ARogueEnemy::TalosKind?E->DunesPhase:E->CausewayPhase;const int32 Pattern=C.Kind==ARogueEnemy::TalosKind?E->DunesPattern:E->CausewayPattern;
                        if(Phase!=LastPhase){++PhaseTransitions;auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("seconds"),Current);J->SetNumberField(TEXT("phase"),Phase);J->SetNumberField(TEXT("hp"),E->GetPreciseHealth());PhaseEvents.Add(Json(J));LastPhase=Phase;if(C.Kind==ARogueEnemy::TalosKind)LastPattern=0;}
                        if(Pattern>LastPattern)Patterns+=Pattern-LastPattern;LastPattern=Pattern;
                        const float Floor=C.Kind==ARogueEnemy::TalosKind?E->GetDunesPhaseDamageFloor():E->GetCausewayPhaseDamageFloor();if(!E->bDead&&Floor>0.f&&E->GetPreciseHealth()<=Floor+FMath::Max(.1f,Floor*1.e-7f))GateSeconds+=Dt;
                        if(C.Kind==ARogueEnemy::TalosKind?E->IsDunesCoreExposed():E->CausewayRecoveryRemaining>0.f&&E->CausewayPattern>0)ExposedSeconds+=Dt;
                    }
                    M->Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& A){return !IsValid(A)||A->IsActorBeingDestroyed();});PeakAdds=FMath::Max(PeakAdds,M->Enemies.Num()-1);
                    if(Step%60==59||E->bDead||H->Health<=0.f)
                    {auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("seconds"),Current);J->SetNumberField(TEXT("boss_hp"),E->GetPreciseHealth());J->SetNumberField(TEXT("boss_damage"),Damage);J->SetNumberField(TEXT("hero_hp"),H->Health);Samples.Add(Json(J));}
                    if(NonFinite){Status=TEXT("nonfinite");Error=TEXT("Nonfinite damage event");break;}
                    if(Sustained&&(ExecuteThresholdCrossed||E->GetPreciseHealth()<double(E->MaxHealth)*.35))
                    {ExecuteThresholdCrossed=true;Status=TEXT("sustained_execute_threshold_crossed");Error=TEXT("Durable measurement entered below35% Life; excluded from valid sustained DPS calibration");break;}
                    if(E->bDead||H->Health<=0.f)break;
                    if(M->Phase!=ERoguePhase::Playing){Status=TEXT("unexpected_phase");Error=TEXT("Phase changed without boss/hero death");break;}
                }
                const double Elapsed=Frames*double(Dt);double Sum=0;TArray<TSharedPtr<FJsonValue>> SourceRows;TArray<FName> Keys;Sources.GetKeys(Keys);Keys.Sort(FNameLexicalLess());
                for(FName Id:Keys){const auto& S=Sources[Id];Sum+=S.Damage;auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("source"),Id.ToString());J->SetNumberField(TEXT("boss_hp_lost"),S.Damage);J->SetNumberField(TEXT("resolved_damage"),S.Resolved);J->SetNumberField(TEXT("overkill"),S.Overkill);J->SetNumberField(TEXT("hits"),S.Hits);SourceRows.Add(Json(J));}
                const double Tolerance=FMath::Max(.05,Damage*1.e-6);const double RunDamage=M->RunReport->GetSummary().TotalDamage;
                if(FMath::Abs(Sum-Damage)>Tolerance||FMath::Abs(Damage+OtherDamage-RunDamage)>FMath::Max(Tolerance,RunDamage*1.e-6)){Status=TEXT("ledger_mismatch");Error=TEXT("Boss attribution does not reconcile with observer/report total");}
                Row->SetNumberField(TEXT("encounter_seconds"),Elapsed);Row->SetNumberField(TEXT("damageable_seconds"),FMath::Max(0.,Elapsed-GateSeconds));Row->SetNumberField(TEXT("phase_floor_seconds"),GateSeconds);Row->SetNumberField(TEXT("exposed_seconds"),ExposedSeconds);
                Row->SetNumberField(TEXT("boss_hp_lost"),Damage);Row->SetNumberField(TEXT("boss_resolved_damage"),Resolved);Row->SetNumberField(TEXT("boss_overkill"),Overkill);Row->SetNumberField(TEXT("other_enemy_hp_lost_excluded"),OtherDamage);
                Row->SetNumberField(TEXT("boss_dps"),Elapsed>0?Damage/Elapsed:0.);Row->SetNumberField(TEXT("opening_5s_damage"),Opening);Row->SetNumberField(TEXT("sustained_after_5s_dps"),Elapsed>5?(Damage-Opening)/(Elapsed-5):0.);
                Row->SetBoolField(TEXT("boss_defeated"),E->bDead);Row->SetBoolField(TEXT("hero_died"),H->Health<=0.f);Row->SetBoolField(TEXT("time_limit_reached"),!E->bDead&&H->Health>0.f&&Elapsed>=Maximum-Dt);
                Row->SetBoolField(TEXT("sustained_execute_threshold_crossed"),ExecuteThresholdCrossed);Row->SetNumberField(TEXT("execute_threshold_hp"),double(E->MaxHealth)*.35);
                Row->SetNumberField(TEXT("first_boss_hit_seconds"),FirstHit);Row->SetNumberField(TEXT("defeat_from_first_hit_seconds"),E->bDead&&FirstHit>=0.?Elapsed-FirstHit:-1.);
                Row->SetNumberField(TEXT("hero_final_health"),H->Health);Row->SetNumberField(TEXT("incoming_damage"),M->RunReport->GetSummary().DamageTaken);Row->SetNumberField(TEXT("healing"),M->RunReport->GetSummary().TotalHealing);
                Row->SetNumberField(TEXT("dodges"),Dodges);Row->SetNumberField(TEXT("phase_transitions"),PhaseTransitions);Row->SetNumberField(TEXT("completed_attack_patterns"),Patterns);Row->SetNumberField(TEXT("peak_boss_adds"),PeakAdds);Row->SetNumberField(TEXT("peak_active_summons"),PeakSummons);
                Row->SetArrayField(TEXT("phase_events"),PhaseEvents);Row->SetArrayField(TEXT("samples"),Samples);Row->SetArrayField(TEXT("damage_sources"),SourceRows);
                if(Status==TEXT("passed")&&Sustained&&(E->bDead||Elapsed<O.Seconds-Dt)){Status=TEXT("sustained_incomplete");Error=TEXT("Durable sustained window did not complete");}
            }
        }
        Row->SetStringField(TEXT("status"),Status);Row->SetStringField(TEXT("error"),Error);Row->SetNumberField(TEXT("wall_seconds"),FPlatformTime::Seconds()-Began);
        if(Status!=TEXT("passed")){++Failed;AddError(C.Id+TEXT(": ")+Status+TEXT(" ")+Error);}Rows.Add(Json(Row));Save(O.Output/(C.Id+TEXT(".json")),Row);Checkpoint(false);
        Progress->SetStringField(TEXT("status"),Status);Save(O.Output/TEXT("Progress.json"),Progress);AddInfo(TEXT("Boss matrix completed ")+C.Id+TEXT(" ")+Status);
    }
    if(!Checkpoint(true)){AddError(TEXT("Final boss report could not be saved"));return false;}return Failed==0;
}
#endif
