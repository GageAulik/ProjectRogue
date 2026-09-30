#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerUpgrades.h"
#include "RogueDivinity.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RogueWarningSigil.h"
#include "RogueRunReport.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace RogueRetrofitBalance
{
constexpr float Dt=.05f,DummyHealth=100000.f;
struct FResult
{
    double Damage=0,HealthLost=0,ControlledSamples=0,TargetSamples=0,MeanMs=0,P95Ms=0;
    int32 EndEnemies=0,EndAllies=0,PeakAllies=0,EndProjectiles=0,PeakProjectiles=0,PeakEffects=0,EffectDrops=0;
    TArray<FRogueDamageEntry> Sources;
};
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;TArray<ARogueEnemy*> Targets;TArray<FVector> Positions;TArray<float> StartingHealth;
    FWorld()
    {
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        Mode->bArtPreview=true;Mode->StartRun();Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;
        auto& Dummy=Mode->EnemyArchetypes[0];Dummy.BaseHealth=DummyHealth;Dummy.MoveSpeed=Dummy.ContactDamage=Dummy.PhysicalResistance=0.f;
        Dummy.TypeResistances=FRogueDamageTypeValues();Dummy.Radius=23.f;
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Give(FName Id,int32 Rank,ERogueRarity Rarity)
    {const int32 I=URogueDivinity::FindPower(Id);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Rarity;}
    bool Prepare(FName Character,const TArray<FName>& Powers,int32 Count,bool Upgraded,bool Dunes)
    {
        Mode->Phase=ERoguePhase::Preparation;Mode->Divinity->Reset();Mode->Summons->Reset();
        for(TActorIterator<ARogueProjectile> It(World);It;++It)It->Destroy();
        for(TActorIterator<ARogueDunesBolt> It(World);It;++It)It->Destroy();
        for(TActorIterator<ARogueWarningSigil> It(World);It;++It)It->Destroy();
        for(auto* E:Targets)if(IsValid(E))E->Destroy();Targets.Reset();Positions.Reset();StartingHealth.Reset();Mode->Enemies.Reset();
        if(!Mode->Progression->SelectCharacter(Character))return false;
        if(Dunes&&Mode->GetActiveMapId()!=TEXT("AshenDunes"))
        {
            Mode->Progression->RecordExpeditionVictory(TEXT("ShoresOfStyx"));Mode->bInSanctuary=true;
            if(!Mode->SelectExpedition(TEXT("AshenDunes")))return false;
            Mode->StartRun();Mode->Divinity->Reset();Mode->Summons->Reset();
        }
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->Level=20;Mode->RunTime=Dunes?1080.f:0.f;Mode->Kills=0;Mode->Boss=nullptr;Mode->bVictoryPending=false;Mode->RunRandom.Initialize(931107);
        for(FName P:Powers)
        {
            const auto& Definition=URogueDivinity::GetDefinitions()[URogueDivinity::FindPower(P)];
            const int32 Rank=FMath::Min(2,Definition.MaxRank);
            Give(P,Rank,Definition.bLegendaryOnly?ERogueRarity::Legendary:ERogueRarity::Rare);
            if(Upgraded)for(const auto& U:RoguePowerUpgrades::GetDefinitions())if(U.ParentId==P)Give(U.Id,1,ERogueRarity::Rare);
        }
        Mode->Hero->SetActorLocation(FVector::ZeroVector);Mode->Hero->ResetForRun();Mode->Hero->SetMoveInput(FVector2D::ZeroVector);
        Mode->Hero->SetManualAim(true,FVector(500,0,0));Mode->Hero->Stats.MaxHealth=Mode->Hero->Health=1000000.f;
        Mode->Hero->Stats.CritChance=0.f; // Controlled critical callbacks below isolate proc supply from RNG.
        if(Powers.Contains(TEXT("UnbrokenOath")))Mode->Hero->Health=Mode->Hero->Stats.MaxHealth*.3f;
        Mode->Phase=ERoguePhase::Playing;Mode->RunReport->BeginRun(Mode);
        for(int32 I=0;I<Count;++I)
        {
            const FVector P=Dunes?FVector(170.f+75.f*(I%12),float(I/12-4)*68.f,0):Count==1?FVector(125,0,0):FVector(95.f+75.f*(I%4),float(I/4-1)*70.f,0);
            const int32 K=Dunes?ARogueEnemy::DuneHopliteKind+(I%5):0;
            auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Initialize(K,Dunes?2.f:1.f);
            if(!Dunes)E->Health=E->MaxHealth=DummyHealth;
            if(Dunes&&I%10==0)E->ConfigureDunesLateVariant(ERogueDunesLateVariant::ArmoredVanguard);
            if(Dunes&&K==ARogueEnemy::EmberLamiaKind&&I%2==0)E->ConfigureDunesLateVariant(ERogueDunesLateVariant::VeteranSpellcaster);
            E->SetActorTickEnabled(false);Targets.Add(E);Positions.Add(P);StartingHealth.Add(E->Health);Mode->Enemies.Add(E);
        }
        // Eighteen explicitly simulated non-bleeding/non-summon deaths bank
        // three souls; the first passive soul enables one real Harvest burst.
        if(Powers.Contains(TEXT("SoulHarvest")))for(int32 I=0;I<18;++I)Mode->Divinity->OnEnemyKilled(FVector::ZeroVector,false,false,false);
        return true;
    }
    FResult Run(int32 Frames,bool Dunes)
    {
        FResult R;TArray<double> Times;const float Start=Mode->RunTime;
        for(int32 F=0;F<Frames;++F)
        {
            const double Began=FPlatformTime::Seconds();Mode->RunTime=Start+(F+1)*Dt;
            if(!Dunes)for(int32 I=0;I<Targets.Num();++I)if(!Targets[I]->bDead)Targets[I]->SetActorLocation(Positions[I]);
            // Identical callback supply for reactive powers. These are explicit
            // diagnostic events, not claimed naturally occurring player procs.
            if(F%20==0&&!Targets.IsEmpty())
            {
                Mode->Divinity->OnPrimaryVolley(FVector::ForwardVector,60);
                if(!Targets[0]->bDead)Mode->Divinity->OnPrimaryHit(Targets[0],60.f,true);
                Mode->Divinity->OnHeroDamaged(1.f);
                Mode->Divinity->OnEnemyKilled(Targets[0]->GetActorLocation(),true,true,true);
            }
            Mode->Hero->SetMoveInput(F>=10&&F<20?FVector2D(1,0):FVector2D::ZeroVector);
            Mode->Hero->Tick(Dt);Mode->Divinity->Tick(Dt);Mode->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
            for(ARogueSummon* A:Mode->Summons->GetPool())if(IsValid(A)&&A->IsActive())A->Tick(Dt);
            R.EndAllies=Mode->Summons->GetSnapshot().ActiveCount;R.PeakAllies=FMath::Max(R.PeakAllies,R.EndAllies);
            TArray<ARogueProjectile*> Shots;for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Shots.Add(*It);
            R.EndProjectiles=Shots.Num();R.PeakProjectiles=FMath::Max(R.PeakProjectiles,R.EndProjectiles);
            for(auto* P:Shots)if(IsValid(P)&&!P->IsActorBeingDestroyed())P->Tick(Dt);
            for(TActorIterator<ARogueDunesBolt> It(World);It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
            for(TActorIterator<ARogueWarningSigil> It(World);It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
            for(auto* E:Targets)if(IsValid(E)&&!E->IsActorBeingDestroyed())
            {
                if(!E->bDead){++R.TargetSamples;R.ControlledSamples+=E->GetMovementSlow()>0.f?1.:0.;}E->Tick(Dt);
            }
            if(auto* VFX=ARogueVFXSystem::Get(Mode,false))
            {VFX->Tick(Dt);const auto S=VFX->GetSnapshot();R.PeakEffects=FMath::Max(R.PeakEffects,S.ActiveCount);R.EffectDrops=S.CapacityDrops;}
            Times.Add((FPlatformTime::Seconds()-Began)*1000.);
        }
        for(int32 I=0;I<Targets.Num();++I)
        {R.HealthLost+=StartingHealth[I]-Targets[I]->Health;R.EndEnemies+=Targets[I]->bDead?0:1;}
        R.Sources=Mode->RunReport->GetSummary().Damage;for(const auto& S:R.Sources)R.Damage+=S.Damage;
        for(double T:Times)R.MeanMs+=T;R.MeanMs/=FMath::Max(1,Times.Num());Times.Sort();R.P95Ms=Times[FMath::Clamp(FMath::CeilToInt(.95f*Times.Num())-1,0,Times.Num()-1)];
        return R;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRetrofitBalanceSnapshotsTest,"ProjectRogue.Divinity.RetrofitBalanceSnapshots",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRetrofitBalanceSnapshotsTest::RunTest(const FString& Parameters)
{
    using namespace RogueRetrofitBalance;FWorld W;
    const TArray<TArray<FName>> Groups={
        {TEXT("Thunderbolt"),TEXT("StaticField"),TEXT("IonSparks"),TEXT("OlympianTempest"),TEXT("BloodNova"),TEXT("WrathOfAres")},
        {TEXT("FrostNova"),TEXT("EternalWinter"),TEXT("TidalWave"),TEXT("Undertow"),TEXT("Riptide"),TEXT("Deluge")},
        {TEXT("Retaliation"),TEXT("SacredGround"),TEXT("DivineReprisal"),TEXT("UnbrokenOath"),TEXT("WildHunt"),TEXT("StolenTime")},
        {TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),TEXT("SoulHarvest"),TEXT("FuneralRites")},
        {TEXT("ArmyOfForgotten"),TEXT("ProcessionOfStyx"),TEXT("AlphaPack"),TEXT("Thornlash"),TEXT("BirdSwarm"),TEXT("StoneWard")},
        {TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"),TEXT("GraniteRing"),TEXT("MoonScythe"),TEXT("PestilentBloom")},
        {TEXT("FrozenSpikes"),TEXT("SearingBrand")}};
    FString Summary=TEXT("character,scenario,group,ordinary,seconds,powers,actual_hp_damage,hp_loss,dps,controlled_target_fraction,end_enemies,end_allies,peak_allies,end_projectiles,peak_projectiles,peak_effects,effect_capacity_drops,mean_cpu_step_ms,p95_cpu_step_ms\n");
    FString Sources=TEXT("character,scenario,group,ordinary,source,actual_hp_damage,hits,dps\n");
    FString Reference=TEXT("parent,old_raw_common_rank1,new_raw_common_rank1,theoretical_anchor_ratio,qualification\n");
    for(const auto& B:RoguePowerUpgrades::GetBaselines())if(B.SourceDamage>0.f)
    {
        const bool Wild=B.ParentId==TEXT("WildHunt");const float Old=Wild?18.f*.65f:B.LegacyConstant+B.LegacyRankCoefficient;
        Reference+=FString::Printf(TEXT("%s,%.6f,%.6f,%.6f,%s\n"),*B.ParentId.ToString(),Old,B.SourceDamage,B.SourceDamage/Old,
            Wild?TEXT("THEORETICAL ONLY; old arrow uses basic Damage18; new shared source pipeline differs"):TEXT("THEORETICAL ONLY; raw component units; delivery counts and cadence may differ"));
    }
    const auto Record=[&](FName Character,const TCHAR* Scenario,int32 Group,bool Upgraded,int32 Frames,const FResult& R)
    {
        const float Seconds=Frames*Dt;
        Summary+=FString::Printf(TEXT("%s,%s,%d,%d,%.2f,%d,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%d,%.6f,%.6f\n"),*Character.ToString(),Scenario,Group,Upgraded?1:0,Seconds,W.Mode->Divinity->GetAcquiredPowerCount(),R.Damage,R.HealthLost,R.Damage/Seconds,R.TargetSamples>0?R.ControlledSamples/R.TargetSamples:0.,R.EndEnemies,R.EndAllies,R.PeakAllies,R.EndProjectiles,R.PeakProjectiles,R.PeakEffects,R.EffectDrops,R.MeanMs,R.P95Ms);
        for(const auto& S:R.Sources)Sources+=FString::Printf(TEXT("%s,%s,%d,%d,%s,%.6f,%d,%.6f\n"),*Character.ToString(),Scenario,Group,Upgraded?1:0,*S.SourceId.ToString(),S.Damage,S.Hits,S.Damage/Seconds);
        TestTrue(TEXT("Configured probe never exceeds six acquired powers"),W.Mode->Divinity->GetAcquiredPowerCount()<=6);
        TestFalse(TEXT("No persistent profile is used"),W.Mode->Progression->IsPersistentProfile());
        TestTrue(TEXT("Actual damage is finite and nonnegative"),FMath::IsFinite(R.Damage)&&R.Damage>=0.);
        TestTrue(TEXT("Damage attribution agrees with actual target health loss"),FMath::Abs(R.Damage-R.HealthLost)<FMath::Max(1.,R.HealthLost*.002));
        TestTrue(TEXT("Effects respect the real renderer pool"),R.PeakEffects<=ARogueVFXSystem::MaximumSprites);
    };
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
        for(int32 G=0;G<Groups.Num();++G)for(int32 Layout=0;Layout<2;++Layout)for(int32 Upgrade=0;Upgrade<2;++Upgrade)
        {
            if(!TestTrue(TEXT("Prepare equal-investment transient combat probe"),W.Prepare(Character,Groups[G],Layout?12:1,Upgrade!=0,false)))return false;
            Record(Character,Layout?TEXT("pack12"):TEXT("single"),G,Upgrade!=0,40,W.Run(40,false));
        }
    const TArray<FName> Late={TEXT("Thunderbolt"),TEXT("StaticField"),TEXT("EternalWinter"),TEXT("PestilentBloom"),TEXT("SacredGround"),TEXT("AsphodelLegion")};
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {
        if(!TestTrue(TEXT("Prepare fixed late-Dunes combat workload"),W.Prepare(Character,Late,96,true,true)))return false;
        Record(Character,TEXT("late_dunes96_synthetic"),7,true,80,W.Run(80,true));
    }
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Diagnostics");IFileManager::Get().MakeDirectory(*Folder,true);
    TestTrue(TEXT("Save scenario comparisons"),FFileHelper::SaveStringToFile(Summary,*(Folder/TEXT("RetrofitBalanceSnapshots.csv"))));
    TestTrue(TEXT("Save measured source damage"),FFileHelper::SaveStringToFile(Sources,*(Folder/TEXT("RetrofitBalanceSources.csv"))));
    TestTrue(TEXT("Save separately labelled old formula reference"),FFileHelper::SaveStringToFile(Reference,*(Folder/TEXT("RetrofitLegacyAnchorReference.csv"))));
    AddInfo(TEXT("116 deterministic scenarios: four starter characters, no purchased talents/gear, equal parent rank2 Rare (Legendary-only parents remain legal rank1 Legendary), zero or two rank1 Rare ordinary cards per parent. Two seconds of actual fixed-step combat per sparse/pack case, including 0.5s of straight movement. One controlled volley60, critical60, damage-taken1 and bleeding/summon-death callback per second ensures conditional powers are sampled; Soul Harvest starts with18 harmless diagnostic death callbacks. The final four cases use96 real Dunes enemies at18minutes for4s, without encounter spawning or simulated prior progression. CPU step timing includes diagnostic scans and is not GPU frame time or a full-run survival benchmark. Legacy anchor ratios are theoretical, not a replay of old runtime."));
    AddInfo(Folder/TEXT("RetrofitBalanceSnapshots.csv"));return true;
}
#endif
