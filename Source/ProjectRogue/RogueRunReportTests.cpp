#if WITH_DEV_AUTOMATION_TESTS

#include "RogueRunReport.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RoguePassageBalance.h"
#include "RogueEncounterDirector.h"
#include "RogueMaps.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRunReportSnapshotTest, "ProjectRogue.Chronicle.ImmutableRunSnapshot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRunDamageAttributionTest, "ProjectRogue.Chronicle.ActualDamageAndBleedAttribution", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRunEvolutionHistoryTest,"ProjectRogue.Chronicle.EvolutionTimingInvestmentAndDamageWindows",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

namespace
{
struct FReportWorld
{
    UWorld* World = nullptr;
    ARogueGameMode* Mode = nullptr;
    ARogueHero* Hero = nullptr;
    FReportWorld()
    {
        if (!GEngine) return;
        const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
        if (!World) return;
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World);
        UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
        Context.OwningGameInstance = Instance;
        World->SetGameInstance(Instance);
        Mode = World->SpawnActor<ARogueGameMode>();
        Hero = World->SpawnActor<ARogueHero>();
        if (!Mode || !Hero) return;
        Mode->Hero = Hero;
        Mode->Progression = URogueProgression::CreateTransientProfile(Instance);
        Mode->Phase = ERoguePhase::Playing;
        Mode->bInSanctuary = false;
        Mode->RunId = FGuid::NewGuid();
        Mode->RunSeed = 410821;
        Mode->RunRandom.Initialize(Mode->RunSeed);
        Mode->LootChance = Mode->EliteLootChance = Mode->HeartDropChance = Mode->MagnetDropChance = 0.f;
        Mode->BoonRanks.Init(0, URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common, Mode->BoonRanks.Num());
        Mode->RunReport = NewObject<URogueRunReport>(Mode);
        Mode->RunReport->BeginRun(Mode);
    }
    ~FReportWorld()
    {
        if (!World) return;
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }
};
double DamageFor(const URogueRunReport* Report, FName SourceId)
{
    const auto* Entry = Report->GetSummary().Damage.FindByPredicate([SourceId](const FRogueDamageEntry& Row) { return Row.SourceId == SourceId; });
    return Entry ? Entry->Damage : 0.0;
}
}

bool FRogueRunReportSnapshotTest::RunTest(const FString& Parameters)
{
    FReportWorld F;
    if (!TestNotNull(TEXT("Isolated run fixture"), F.Mode) || !F.Hero) return false;
    auto* Report = F.Mode->RunReport.Get();
    TestFalse(TEXT("Reports never initialize a persistent save"), F.Mode->Progression->IsPersistentProfile());
    const FGuid RunId = F.Mode->RunId;
    F.Mode->RunTime = 75.f; F.Mode->Level = 6; F.Mode->Kills = 34; F.Mode->RunObols = 18;
    const int32 Power = URogueDivinity::FindPower(TEXT("Thunderbolt"));
    F.Mode->BoonRanks[Power] = 2; F.Mode->BoonRarities[Power] = ERogueRarity::Legendary;
    const auto Active = F.Mode->Progression->GetActiveTalentIndices();
    if (!Active.IsEmpty()) F.Mode->Progression->TalentRanks[Active[0]] = 3;
    F.Mode->RunCharacterExperienceEarned=123; F.Mode->RunCharacterLevelBefore=4; F.Mode->RunCharacterLevelAfter=5;
    FRogueItem Item; Item.Id = FGuid::NewGuid(); Item.Name = TEXT("Snapshot relic"); Item.Rarity = ERogueRarity::Unique;
    F.Mode->RunLoot.Add(Item);
    Report->RecordDamage(TEXT("Weapon.Spear"), 90.f);
    Report->RecordDamage(TEXT("Power.Thunderbolt"), 30.f);
    Report->RecordDamage(TEXT("Weapon.Spear"), 10.f);
    Report->RecordDamage(TEXT("Power.Thunderbolt"), -20.f);
    Report->RecordIncoming(TEXT("Enemy.Hound.Contact"), 5.f, 40.f, false);
    Report->RecordIncoming(TEXT("Warden.GraveSeal"), 12.f, 74.f, false);
    Report->RecordHealing(TEXT("Power.Seafoam"),.1f);
    Report->RecordHealing(TEXT("Power.Seafoam"),.2f);
    Report->RecordHealing(TEXT("Pickup.Heart"),12.5f);
    Report->RecordHealing(TEXT("Power.Seafoam"),-20.f);
    Report->FinishRun(F.Mode, false);
    const FRogueRunSummary& S = Report->GetSummary();
    TestEqual(TEXT("Run report preserves collected currency without inventing a time payout"),S.Obols,18);
    TestTrue(TEXT("Living voluntary end is a retreat, not a death"), S.bAbandoned && S.Outcome == TEXT("Retreated") && S.CauseOfDeath.IsEmpty());
    TestEqual(TEXT("Report records the initial explicit seed"), S.Seed, 410821);
    TestTrue(TEXT("Reward identity is retained"), S.RunId == RunId);
    TestEqual(TEXT("Repeated sources aggregate once"), S.Damage.Num(), 2);
    TestEqual(TEXT("Only valid positive actual damage contributes"), S.TotalDamage, 130.0);
    TestEqual(TEXT("Damage rows sort by largest contribution"), S.Damage[0].SourceId, FName(TEXT("Weapon.Spear")));
    TestEqual(TEXT("Recent incoming excludes stale hits but total includes them"), S.RecentHits.Num(), 1);
    TestEqual(TEXT("Actual incoming total"), S.DamageTaken, 17.0);
    TestTrue(TEXT("Fractional healing retains exact positive actual deltas"),FMath::IsNearlyEqual(S.TotalHealing,12.8,.00001)&&S.Healing.Num()==2);
    TestEqual(TEXT("Power rank is detached"), S.Powers[0].Rank, 2);
    TestTrue(TEXT("Power rarity is detached"), S.Powers[0].Rarity == ERogueRarity::Legendary);
    TestFalse(TEXT("Starter equipment is captured"), S.Equipment.IsEmpty());
    TestEqual(TEXT("Allocated talents are captured"), S.Talents.Num(), Active.IsEmpty() ? 0 : 1);
    if(!S.Talents.IsEmpty())
    {
        TestEqual(TEXT("Talent rank is detached"),S.Talents[0].Rank,3);
        TestEqual(TEXT("Talent maximum rank is detached"),S.Talents[0].MaxRank,URogueProgression::GetTalents()[Active[0]].MaxRank);
        TestEqual(TEXT("Report describes the actual total ranked effect"),S.Talents[0].Description,URogueProgression::DescribeTalentRank(Active[0],3));
    }
    TestEqual(TEXT("Permanent XP reward is detached"),S.CharacterExperienceEarned,int64(123));
    TestEqual(TEXT("Permanent level result is detached"),S.CharacterLevelAfter,5);
    const FString Frozen = Report->BuildReportText();
    TestTrue(TEXT("Export includes version and seed"), Frozen.Contains(TEXT("Version:")) && Frozen.Contains(TEXT("410821")));
    TestTrue(TEXT("Export includes full final power and recovered equipment"), Frozen.Contains(TEXT("Thunderbolt")) && Frozen.Contains(TEXT("Snapshot relic")) && Frozen.Contains(TEXT("Legendary")));
    TestTrue(TEXT("Export explains passive attribution and seed limit"), Frozen.Contains(TEXT("Passive stat bonuses")) && Frozen.Contains(TEXT("not a replay")));
    F.Mode->RunLoot[0].Name = TEXT("Changed later"); F.Mode->BoonRanks[Power] = 0;
    F.Mode->RunObols = 999; F.Mode->RunSeed = 22; F.Mode->RunCharacterExperienceEarned=999;
    if(!Active.IsEmpty()) F.Mode->Progression->TalentRanks[Active[0]]=0;
    Report->RecordDamage(TEXT("Power.Thunderbolt"), 999.f);
    Report->RecordIncoming(TEXT("Late hit"), 999.f, 100.f, true);
    Report->RecordHealing(TEXT("Pickup.Heart"),999.f);
    Report->FinishRun(F.Mode, true);
    TestEqual(TEXT("Post-finish input and second finish cannot alter the report"), Report->BuildReportText(), Frozen);
    Report->BeginRun(F.Mode);
    TestFalse(TEXT("A new run resets completion"), Report->IsFinished());
    TestEqual(TEXT("A new run resets totals"), Report->GetSummary().TotalDamage, 0.0);
    TestTrue(TEXT("A new run also resets all healing source totals"),Report->GetSummary().TotalHealing==0.0&&Report->GetSummary().Healing.IsEmpty());
    TestTrue(TEXT("A new run clears final cause"), Report->GetSummary().CauseOfDeath.IsEmpty());
    return true;
}

bool FRogueRunDamageAttributionTest::RunTest(const FString& Parameters)
{
    FReportWorld F;
    if (!TestNotNull(TEXT("Isolated damage fixture"), F.Mode) || !F.Hero) return false;
    F.Hero->Mode = F.Mode;
    F.Hero->Health = F.Hero->Stats.MaxHealth = 100.f;
    const auto MakeEnemy = [&](float Health, float Resistance)
    {
        ARogueEnemy* Enemy = F.World->SpawnActor<ARogueEnemy>(FVector(3000.f, 0.f, 0.f), FRotator::ZeroRotator);
        Enemy->Mode = F.Mode; Enemy->Initialize(0, 1.f);
        Enemy->Health = Enemy->MaxHealth = Health; Enemy->PhysicalResistance = Resistance;
        Enemy->TypeResistances=FRogueDamageTypeValues(); // The fixture controls only the resistance under test.
        F.Mode->Enemies.Add(Enemy);
        return Enemy;
    };
    auto* Report = F.Mode->RunReport.Get();
    ARogueEnemy* Armored = MakeEnemy(10.f, .5f);
    Armored->TakeHit(12.f, true, 0.f, false, TEXT("Weapon.Spear"));
    TestEqual(TEXT("Physical resistance counted after mitigation"), DamageFor(Report, TEXT("Weapon.Spear")), 6.0);
    Armored->TakeHit(100.f, true, 0.f, false, TEXT("Weapon.Spear"));
    Armored->TakeHit(100.f, true, 0.f, false, TEXT("Weapon.Spear"));
    TestEqual(TEXT("Overkill and repeated dead hits do not inflate damage"), DamageFor(Report, TEXT("Weapon.Spear")), 10.0);
    TestEqual(TEXT("Only one kill is awarded"), F.Mode->Kills, 1);
    Report->BeginRun(F.Mode);
    ARogueEnemy* Bleeding = MakeEnemy(100.f, .8f);
    Bleeding->TakeHit(1.f, false, 20.f, false, TEXT("Weapon.Spear"), TEXT("Power.Rend"), 8.f);
    Bleeding->Tick(.5f);
    TestEqual(TEXT("One DOT tick has one health subtraction"), Bleeding->Health, 89.f);
    TestEqual(TEXT("Weapon keeps its 60 percent DOT share"), DamageFor(Report, TEXT("Weapon.Spear")), 7.0);
    TestEqual(TEXT("Rend owns only its 40 percent DOT share"), DamageFor(Report, TEXT("Power.Rend")), 4.0);
    Bleeding->TakeHit(1.f, false, 4.f, false, TEXT("Power.BloodNova"));
    Bleeding->Tick(.5f);
    TestEqual(TEXT("A weaker refresh does not steal the existing DOT's ownership"), DamageFor(Report, TEXT("Power.Rend")), 8.0);
    TestEqual(TEXT("Weaker Physical Blood Nova contributes only its armor-mitigated direct hit"), DamageFor(Report, TEXT("Power.BloodNova")), .2);
    TestEqual(TEXT("Rows sum to actual combined health lost"), Report->GetSummary().TotalDamage, 21.2);
    Report->BeginRun(F.Mode);
    ARogueEnemy* SummonVictim = MakeEnemy(9.f, 0.f);
    SummonVictim->TakeHit(200.f, false, 0.f, true, TEXT("Summon.AsphodelLegion"));
    TestEqual(TEXT("Summon source owns clamped kill damage"), DamageFor(Report, TEXT("Summon.AsphodelLegion")), 9.0);
    TestTrue(TEXT("Summon classification remains separate from weapon"), Report->GetSummary().Damage[0].Category == ERogueDamageCategory::Summon);
    F.Hero->AbsorbRemaining = 8.f;
    F.Hero->ReceiveDamage(10.f, TEXT("Enemy.Hound.Contact"));
    TestEqual(TEXT("Shielded incoming records only lost health"), Report->GetSummary().DamageTaken, 2.0);
    F.Hero->ReceiveDamage(50.f, TEXT("Enemy.Hound.Contact"));
    TestEqual(TEXT("Invulnerability is excluded from incoming damage"), Report->GetSummary().DamageTaken, 2.0);
    F.Hero->InvulnerabilityRemaining = 0.f; F.Mode->RunTime = 5.f;
    F.Hero->ReceiveDamage(10000.f, TEXT("Warden.GraveSeal"));
    TestTrue(TEXT("Fatal incoming finishes the real run"), Report->IsFinished() && !Report->GetSummary().bAbandoned);
    TestEqual(TEXT("Incoming overkill clamps to remaining hero health"), Report->GetSummary().DamageTaken, 100.0);
    TestEqual(TEXT("Fatal source survives final snapshot"), Report->GetSummary().CauseOfDeath, FString(TEXT("Stygian Warden - Grave Seal")));
    // Life grows only at initialization. The old difficulty input continues to
    // control movement/contact exactly as before this health-only adjustment.
    for(FName Map:{FName(TEXT("ShoresOfStyx")),FName(TEXT("AshenDunes")),FName(TEXT("MourningCauseway"))})
    {
        F.Mode->ActiveMapId=Map;F.Mode->RunDuration=RogueMaps::Duration(Map);
        float LastHealth=0.f;
        for(float Time=0.f;Time<=F.Mode->RunDuration;Time+=300.f)
        {
            F.Mode->RunTime=Time;
            auto* E=MakeEnemy(100.f,0.f);E->Initialize(ARogueEnemy::ShieldSkeletonKind,2.f);
            const auto& Spec=F.Mode->EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind];
            const float Progress=Time/F.Mode->RunDuration;
            const float LegacyLife=Spec.BaseHealth*2.f*RogueEncounterDirector::DurabilityForStage(E->Kind,Progress)*(Map==TEXT("AshenDunes")?RogueMaps::OrdinaryHealth(Progress):1.f);
            TestTrue(TEXT("Spawn life applies the separate curve exactly once"),FMath::IsNearlyEqual(E->MaxHealth,LegacyLife*RoguePassageBalance::HealthGrowth(Map,Progress),.01f));
            TestTrue(TEXT("Same archetype grows at each five-minute checkpoint"),E->MaxHealth>LastHealth);LastHealth=E->MaxHealth;
            TestTrue(TEXT("Shield follows the same health factor once"),FMath::IsNearlyEqual(E->MaxShield/E->MaxHealth,Spec.BaseShield/Spec.BaseHealth,.001f));
            TestTrue(TEXT("Health tuning leaves movement unchanged"),FMath::IsNearlyEqual(E->MoveSpeed,Spec.MoveSpeed*1.1f));
            TestTrue(TEXT("Health tuning leaves contact unchanged"),FMath::IsNearlyEqual(E->ContactDamage,Spec.ContactDamage*1.1f*RogueEncounterDirector::DamageForStage(E->Kind,Progress)*(Map==TEXT("AshenDunes")?1.1f:1.f),.001f));
            E->Health*=.5f;const float Damaged=E->Health;F.Mode->RunTime+=120.f;
            TestEqual(TEXT("Later run time cannot heal an existing enemy"),E->Health,Damaged);
            E->Destroy();
        }
    }
    return true;
}

bool FRogueRunEvolutionHistoryTest::RunTest(const FString& Parameters)
{
    FReportWorld F;if(!F.Mode)return false;auto* R=F.Mode->RunReport.Get();
    const FName Parent=TEXT("MoonScythe");const auto Branches=RoguePowerAscension::ForParent(Parent);
    if(!TestFalse(TEXT("Catalog contains Moon Evolutions"),Branches.IsEmpty()))return false;
    F.Mode->RunTime=20.f;R->RecordPowerPurchase(Parent,true,F.Mode->RunTime);
    R->RecordDamage(R->PowerSource(Parent),12.f);
    for(int32 I=0;I<3;++I)R->RecordPowerPurchase(Parent,false,30.f+I);
    R->RecordEvolution(Parent,Branches[0]->Id,100.f);
    R->RecordEvolution(Parent,Branches[1]->Id,101.f);
    for(int32 I=0;I<7;++I)R->RecordPowerPurchase(Parent,false,110.f+I);
    F.Mode->RunTime=130.f;R->RecordDamage(R->PowerSource(Parent),35.f);
    const int32 Volley=URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));F.Mode->BoonRanks[Volley]=7;
    R->RecordBossHit(1,TEXT("Aeacus"),1800.f,false);R->RecordBossHit(1,TEXT("Aeacus"),1818.f,true);
    F.Mode->RunTime=1818.f;R->FinishRun(F.Mode,true);
    const auto& H=R->GetSummary().PowerHistory[0];
    TestEqual(TEXT("Acquisition time retained"),H.AcquiredAt,20.f);
    TestEqual(TEXT("First committed branch is retained"),H.EvolutionId,Branches[0]->Id);
    TestEqual(TEXT("Evolution purchase count excludes acquisition"),H.ImprovementsAtEvolution,int64(3));
    TestEqual(TEXT("Investments keep counting beyond eligibility threshold"),H.Improvements,int64(10));
    TestEqual(TEXT("Pre-evolution actual damage"),H.BeforeDamage,12.);
    TestEqual(TEXT("Post-evolution actual damage"),H.AfterDamage,35.);
    TestEqual(TEXT("Minute windows retain exact contribution"),H.DamageByMinute.FindRef(2),35.);
    const FString Frozen=R->BuildReportText();
    TestTrue(TEXT("Unlimited upgrades don't print seven of one"),Frozen.Contains(TEXT("rank 7 (repeatable)"))&&!Frozen.Contains(TEXT("rank 7/1")));
    TestTrue(TEXT("Boss engagement is damage to defeat, not spawn delay"),Frozen.Contains(TEXT("duration 18.0s")));
    R->RecordPowerPurchase(Parent,false,2000.f);R->RecordBossHit(1,TEXT("Aeacus"),2000.f,true);
    TestEqual(TEXT("Finished history is immutable"),R->BuildReportText(),Frozen);
    R->BeginRun(F.Mode);TestEqual(TEXT("Next run clears history"),R->GetSummary().PowerHistory.Num(),0);
    return true;
}

#endif
