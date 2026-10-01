#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RoguePowerUpgrades.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueProgression.h"
#include "RogueVFX.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"

namespace RogueAscensionBalance
{
constexpr float TargetLife=10000000.f,Duration=6.f,Dt=1.f/60.f;
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->MaximumEnemies=0;Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0;
        // The existing test sanctuary floor removes random scenery without
        // changing the run phase, boss resistances or production hit logic.
        Arena->SetSanctuary(true);return Mode->Divinity!=nullptr;
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
FString Cell(FString Value){Value.ReplaceInline(TEXT("\""),TEXT("\"\""));return TEXT("\"")+Value+TEXT("\"");}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAscensionBalanceTest,"ProjectRogue.Evolutions.ControlledBeforeAfterDamageCoverageAndHealing",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAscensionBalanceTest::RunTest(const FString& Parameters)
{
    using namespace RogueAscensionBalance;
    FWorld W;if(!TestTrue(TEXT("Isolated comparative balance fixture"),W.Initialize()))return false;
    auto* M=W.Mode;auto* D=M->Divinity.Get();auto* Hero=W.Hero;
    const FVector Origin(150,0,0),Aim(0,1,0),Side(1,0,0);
    TArray<FName> Parents;for(const auto& E:RoguePowerAscension::GetDefinitions())Parents.AddUnique(E.ParentId);
    TestEqual(TEXT("All 29 supported powers enter the same comparison"),Parents.Num(),29);
    TArray<FString> Rows={TEXT("parent,scenario,branch,evolution,investment,seconds,target_count,targets_damaged,total_damage,damage_per_second,ratio_to_base,hero_healing,max_control_shift,runtime_casts,runtime_hits,summon_attacks,peak_projectiles,simulation_cpu_ms,owned_upgrades")};
    int32 Cases=0;bool Finite=true,Transactions=true;
    for(FName Parent:Parents)for(int32 Investment=0;Investment<2;++Investment)for(int32 Scenario=0;Scenario<2;++Scenario)
    {
        float BaselineDamage=0.f;
        for(int32 Branch=0;Branch<3;++Branch)
        {
            for(ARogueEnemy* E:M->Enemies)if(IsValid(E))E->Destroy();M->Enemies.Reset();M->Boss=nullptr;
            for(TActorIterator<ARogueProjectile> It(W.World);It;++It)It->Destroy();if(M->Summons)M->Summons->Reset();D->Reset();
            M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
            M->BoonChoices.Reset();M->BoonChoiceRarities.Reset();M->Level=20;M->bInSanctuary=false;M->bRunOverviewOpen=false;M->bVictoryPending=false;
            M->Phase=ERoguePhase::Playing;M->RunTime=480.f;M->RunRandom.Initialize(933271);
            Hero->ResetForRun();Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,Origin+Aim*1000.f);
            const auto Give=[&](FName Id,int32 Rank){const int32 I=D->FindPower(Id);if(I!=INDEX_NONE)M->BoonRanks[I]=Rank;};
            Give(Parent,1);
            TArray<FString> Upgrades;
            for(const auto& U:RoguePowerUpgrades::GetDefinitions())if(U.ParentId==Parent&&Upgrades.Num()<3)
            {Give(U.Id,1);Upgrades.Add(U.Id.ToString()+TEXT(":1"));}
            if(Parent==TEXT("MoonScythe"))
            {
                Give(TEXT("PowerEvolution.MoonScythe.TwinMoons"),2);Give(TEXT("PowerEvolution.MoonScythe.ReturnFlight"),1);
                Upgrades.Add(TEXT("PowerEvolution.MoonScythe.TwinMoons:2"));Upgrades.Add(TEXT("PowerEvolution.MoonScythe.ReturnFlight:1"));
            }
            if(Parent==TEXT("Thunderbolt")){Give(TEXT("Stormchain"),2);Upgrades.Add(TEXT("Stormchain:2"));}
            if(Parent==TEXT("Thornlash")){Give(TEXT("PowerEvolution.Thornlash.Branching"),1);Upgrades.Add(TEXT("PowerEvolution.Thornlash.Branching:1"));}
            if(Investment)
            {
                for(const auto& Upgrade:RoguePowerUpgrades::GetDefinitions())if(Upgrade.ParentId==Parent)
                    while(D->GetRank(Upgrade.Id)<Upgrade.MaxRank)
                    {
                        M->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices();M->BoonChoices={D->FindPower(Upgrade.Id)};M->BoonChoiceRarities={ERogueRarity::Rare};
                        const bool Bought=D->AcquireChoice(0);Transactions&=Bought;if(!Bought)break;
                    }
                M->Phase=ERoguePhase::Playing;
            }
            FName Evolution;
            if(Branch>0)
            {
                const auto Choices=RoguePowerAscension::ForParent(Parent);Evolution=Choices[Branch-1]->Id;
                D->EvolutionImprovements.Add(Parent,3);D->DivineSparkCount=1;M->bRunOverviewOpen=true;M->Phase=ERoguePhase::Paused;
                Transactions&=D->TryAscend(Evolution);M->bRunOverviewOpen=false;M->Phase=ERoguePhase::Playing;
            }
            Hero->RefreshStats();Hero->Health=Hero->Stats.MaxHealth*.25f;const float InitialLife=Hero->Health;
            TArray<TWeakObjectPtr<ARogueEnemy>> Targets;TArray<FVector> Anchors;
            const auto AddTarget=[&](FVector P,int32 Kind)
            {
                auto* E=W.World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);if(!E)return;
                E->Initialize(Kind,1.f);E->Health=E->MaxHealth=TargetLife;E->Shield=E->MaxShield=0.f;
                E->MoveSpeed=0.f;E->ContactDamage=0.f;E->AttackCountdown=E->ContactCountdown=1000.f;E->SetActorTickEnabled(false);
                M->Enemies.Add(E);Targets.Add(E);Anchors.Add(P);
            };
            if(Scenario==0)
                for(int32 Ring=0;Ring<3;++Ring)for(int32 I=0;I<8;++I)AddTarget(Origin+Aim.RotateAngleAxis(I*45.f,FVector::UpVector)*(105.f+Ring*65.f),0);
            else AddTarget(Origin+Aim*130.f,5);
            if(Parent==TEXT("SoulHarvest"))D->Souls=12;
            float MaxControl=0.f;int32 PeakProjectiles=0,MaxSummonAttacks=0;
            const double Started=FPlatformTime::Seconds();
            D->Tick(.001f);D->Timers.Add(Parent,1000.f);
            if(Parent==TEXT("IonSparks")||Parent==TEXT("SearingBrand")||Parent==TEXT("Retaliation")||Parent==TEXT("FuneralRites"))D->Timers.Add(Parent,0.f);
            bool Triggered=false;
            for(int32 Step=0;Step<360;++Step)
            {
                const float Time=(Step+1)*Dt;
                if(Parent==TEXT("CinderTrail"))
                    // Walk over the target's ground in all three variants so
                    // the boss comparison measures a trail, not a near miss.
                    Hero->SetActorLocation(ARogueArena::ResolveMovement(Hero->GetActorLocation(),Origin+Aim*(FMath::Sin(Time)*170.f),24.f,M));
                else if(Parent==TEXT("MoonScythe"))
                    Hero->SetActorLocation(ARogueArena::ResolveMovement(Hero->GetActorLocation(),Origin+Side*(FMath::Sin(Time)*85.f),24.f,M));
                if(!Triggered&&Time>=(Parent==TEXT("SearingBrand")?1.2f:.2f))
                {
                    Triggered=true;auto* E=Targets.IsEmpty()?nullptr:Targets[0].Get();
                    if((Parent==TEXT("IonSparks")||Parent==TEXT("SearingBrand"))&&E)D->OnPrimaryHit(E,100.f,true);
                    else if(Parent==TEXT("Riptide")||Parent==TEXT("DivineReprisal"))D->OnPrimaryVolley(Aim,60);
                    else if(Parent==TEXT("Retaliation"))D->OnHeroDamaged(1.f);
                    else if(Parent==TEXT("FuneralRites")&&E)D->OnEnemyKilled(E->GetActorLocation(),false,false,true);
                }
                D->Tick(Dt);if(M->Summons)M->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
                int32 SummonAttacks=0;
                for(TActorIterator<ARogueSummon> It(W.World);It;++It)if(It->IsActive())
                {It->Tick(Dt);SummonAttacks+=It->GetAscensionAttackCount();}
                MaxSummonAttacks=FMath::Max(MaxSummonAttacks,SummonAttacks);
                TArray<TWeakObjectPtr<ARogueProjectile>> Shots;
                for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(!It->IsActorBeingDestroyed()&&!It->IsHostileProjectile())Shots.Add(*It);
                PeakProjectiles=FMath::Max(PeakProjectiles,Shots.Num());
                for(auto Shot:Shots)if(Shot.IsValid()&&!Shot->IsActorBeingDestroyed())Shot->Tick(Dt);
                for(int32 I=0;I<Targets.Num();++I)if(auto* E=Targets[I].Get())
                {
                    // Retain actual Burn/Decay/Bleed/slow clocks but prevent AI,
                    // crowd separation and displacement changing paired geometry.
                    MaxControl=FMath::Max(MaxControl,float(FVector::Dist2D(Anchors[I],E->GetActorLocation())));
                    E->AttackCountdown=E->ContactCountdown=1000.f;E->Tick(Dt);E->SetActorLocation(Anchors[I]+(Investment?Side*(FMath::Sin(Time*1.3f+I)*45.f):FVector::ZeroVector));
                }
                if(auto* V=ARogueVFXSystem::Get(M,false))V->Tick(Dt);
            }
            const float CpuMs=float((FPlatformTime::Seconds()-Started)*1000.0);
            float Total=0.f;int32 Damaged=0;
            for(auto Target:Targets)if(Target.IsValid())
            {const float Lost=FMath::Max(0.f,TargetLife-Target->Health);Total+=Lost;Damaged+=Lost>.01f?1:0;}
            if(Branch==0)BaselineDamage=Total;
            const float Healing=Hero->Health-InitialLife;
            Finite&=FMath::IsFinite(Total)&&FMath::IsFinite(Healing)&&FMath::IsFinite(CpuMs);
            const FString Ratio=BaselineDamage>0.f?FString::Printf(TEXT("%.5f"),Total/BaselineDamage):TEXT("n/a");
            const auto& Runtime=D->GetAscensionRuntime();
            Rows.Add(FString::Printf(TEXT("%s,%s,%d,%s,%s,%.3f,%d,%d,%.5f,%.5f,%s,%.5f,%.5f,%d,%d,%d,%d,%.4f,%s"),
                *Cell(Parent.ToString()),Scenario==0?TEXT("dense"):TEXT("boss"),Branch,*Cell(Evolution.IsNone()?TEXT("Base"):Evolution.ToString()),
                Investment?TEXT("upgraded-moving"):TEXT("baseline-stationary"),Duration,Targets.Num(),Damaged,Total,Total/Duration,*Ratio,Healing,MaxControl,Runtime.GetCommittedCastCount(),Runtime.GetDeliveredHitCount(),
                MaxSummonAttacks,PeakProjectiles,CpuMs,*Cell(FString::Join(Upgrades,TEXT(";")))));
            ++Cases;
        }
    }
    TestTrue(TEXT("Every Evolution was selected through the actual transaction"),Transactions);
    TestTrue(TEXT("All measured damage/healing/timing values are finite"),Finite);
    TestEqual(TEXT("Base plus both branches in dense and boss fixtures"),Cases,348);
    const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Ascension"));IFileManager::Get().MakeDirectory(*Folder,true);
    const FString Stem=TEXT("ControlledBalance-")+FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
    const FString CSV=Folder/(Stem+TEXT(".csv"));
    TestTrue(TEXT("Measured comparison CSV written"),FFileHelper::SaveStringToFile(FString::Join(Rows,TEXT("\n")),*CSV,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    const FString Method=TEXT("348 controlled cases: 29 parents x base/A/B x dense 24 or one Warden x low investment stationary/high investment moving. Common parent rank 1; identical chosen upgrades per parent in every form, recorded in CSV. High investment purchases both numerical tracks up to their authored maximum rank at Rare through actual choice commitment, and targets move45units sinusoidally. ")
        TEXT("Six seconds at 60 Hz after one initial timed cast; subsequent timed parent casts suppressed, persistent/summon cycles continue. Real critical/volley/hit/kill callbacks for triggered powers; Soul Harvest starts with 12 banked souls in all variants. ")
        TEXT("Cinder Trail uses the same 170-unit forward sinusoidal path in each form, passing across the boss location; Moon Scythe uses an 85-unit sideways sinusoidal path. Base Ion Sparks requires a secondary target; evolved Ion Sparks can strike the original victim when no other reachable enemy exists. ")
        TEXT("Enemies retain real resistance and status damage but movement/contact/attack clocks are disabled and positions restored each step; control displacement records maximum attempted distance. No basic weapon attacks, gear/talents or full-run AI. ")
        TEXT("Hero begins at 25% life so incidental healing is observable. Damage includes status damage inside this six-second window. Simulation CPU timing is not renderer performance or a full-run frame-budget result. Ratios show this fixed fixture only; zero baseline is n/a. No survival or final-balance claim.\n");
    TestTrue(TEXT("Comparison method limitations written"),FFileHelper::SaveStringToFile(Method,*(Folder/(Stem+TEXT(".txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    AddInfo(TEXT("Controlled Evolution measurements: ")+CSV);
    return Finite&&Transactions;
}
#endif
