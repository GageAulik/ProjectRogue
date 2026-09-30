#if WITH_DEV_AUTOMATION_TESTS

#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerTooltip.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace RogueLunarVolleyTests
{
const FName VolleyId(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
const FVector Origin(150,0,0);

struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        if(!GEngine)return;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World)return;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return;
        Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        if(!Mode||!Hero||!Arena){Mode=nullptr;return;}
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->Phase=ERoguePhase::Preparation;Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->Progression->Obols=100000;
        for(const auto& Upgrade:RogueSanctuaryUpgrades::BlessingCatalog())for(int32 Rank=0;Rank<4;++Rank)
            Mode->Progression->PurchaseBlessingCapacity(TEXT("FallenHoplite"),Upgrade.Id);
        Mode->StartRun();Mode->MaximumEnemies=0;Mode->LootChance=0;Arena->SetSanctuary(true);
        Reset();
    }
    ~FWorld()
    {
        if(!World||!GEngine)return;
        World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    }
    TArray<ARogueProjectile*> Shots() const
    {
        TArray<ARogueProjectile*> Result;
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Result.Add(*It);
        return Result;
    }
    void Reset()
    {
        for(auto* Shot:Shots())Shot->Destroy();
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();Mode->Enemies.Reset();
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();Mode->Phase=ERoguePhase::Playing;Mode->Level=20;
        Mode->Hero->ResetForRun();Mode->Hero->Stats=FRogueStats();Mode->Hero->Stats.Damage=18.f;Mode->Hero->Stats.CritChance=0.f;
        Mode->Hero->SetActorLocation(Origin);Mode->Hero->SetMoveInput(FVector2D::ZeroVector);
        Mode->Hero->SetManualAim(true,Origin+FVector(0,1000,0));Mode->RunRandom.Initialize(260930);
        Mode->RunReport->BeginRun(Mode);
    }
    void Give(FName Id,int32 Rank=1){Mode->BoonRanks[URogueDivinity::FindPower(Id)]=Rank;}
    ARogueEnemy* EnemyAt(FVector Position)
    {
        auto* Enemy=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        if(!Enemy)return nullptr;
        Enemy->Initialize(0,1.f);Enemy->Health=Enemy->MaxHealth=10000.f;Enemy->CollisionRadius=20.f;
        Enemy->SetActorTickEnabled(false);Mode->Enemies.Add(Enemy);return Enemy;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLunarVolleyChoicesTest,
    "ProjectRogue.Divinity.LunarVolleyRepeatableChoicesLocksBanishAndReset",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueLunarVolleyChoicesTest::RunTest(const FString& Parameters)
{
    using namespace RogueLunarVolleyTests;
    FWorld W;if(!TestNotNull(TEXT("Lunar Volley choice fixture"),W.Mode))return false;
    auto* M=W.Mode;auto* D=M->Divinity.Get();const auto& Definitions=D->GetDefinitions();
    const int32 Volley=D->FindPower(VolleyId),Moon=D->FindPower(TEXT("MoonScythe"));
    if(!TestTrue(TEXT("Preserved upgrade and parent identities exist"),Definitions.IsValidIndex(Volley)&&Definitions.IsValidIndex(Moon)))return false;
    TestEqual(TEXT("Lunar Volley preserves its existing saved catalog index"),Volley,239);
    TestEqual(TEXT("The renamed upgrade retains its parent-qualified display name"),Definitions[Volley].Name,FString(TEXT("Moon Scythe: Lunar Volley")));
    TestFalse(TEXT("The player-facing name no longer promises exactly two blades"),Definitions[Volley].Name.Contains(TEXT("Twin Moons")));
    TestTrue(TEXT("The existing definition explicitly supports repeated acquisition"),Definitions[Volley].bRepeatable);
    TestFalse(TEXT("An unowned Moon Scythe cannot receive Lunar Volley"),D->IsEligibleForChoice(Volley,ERogueChoiceSource::LevelUp));
    W.Give(TEXT("MoonScythe"));
    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.Lunar.SourceBoundary"));M->Phase=ERoguePhase::ChoosingBoon;
    M->BoonChoices={Volley};M->BoonChoiceRarities={ERogueRarity::Common};
    TestFalse(TEXT("A forged scroll cannot acquire Lunar Volley"),D->AcquireChoice(0));
    TestFalse(TEXT("A forged scroll cannot lock or banish Lunar Volley"),D->LockChoice(0)||D->BanishChoice(0));
    D->StartRunChoices();
    // Leave one legal repeated choice to exercise the actual small-pool path,
    // including random Common rolls after the old one-rank limit was reached.
    for(const auto& Definition:Definitions)if(Definition.Id!=VolleyId)D->BanishedPowers.Add(Definition.Id);
    for(int32 Rank=0;Rank<=20;++Rank)
    {
        M->RunRandom.Initialize(93000+Rank);D->GenerateChoices();M->Phase=ERoguePhase::ChoosingBoon;
        if(!TestTrue(FString::Printf(TEXT("Rank %d still generates its repeated upgrade"),Rank),M->BoonChoices.Num()==1&&M->BoonChoices[0]==Volley))return false;
        TestEqual(TEXT("Every repetition offers exactly the next rank"),D->GetOfferedRank(0),Rank+1);
        TestEqual(TEXT("Repeated offers stay Common without rarity-only promotion"),int(M->BoonChoiceRarities[0]),int(ERogueRarity::Common));
        TestEqual(TEXT("The live count is one base blade plus every acquired rank"),D->GetMoonScytheProfile().ProjectileCount,Rank+1);
        const FString Preview=D->DescribeChoice(0);
        TestTrue(TEXT("Choice preview reports the real current and next crescent counts"),
            Preview.Contains(FString::Printf(TEXT("Now: %d crescent"),Rank+1))&&Preview.Contains(FString::Printf(TEXT("Next: %d crescent"),Rank+2)));
        TestTrue(TEXT("Every next rank preserves the explicit seventy percent per-blade drawback"),Preview.Contains(TEXT("each deals 70%")));
        TestFalse(TEXT("Repeated choice text never claims the upgrade is maxed"),Preview.Contains(TEXT("Max rank")));
        const int32 Seed=M->RunRandom.GetCurrentSeed(),Charges=D->GetChoiceCharges(TEXT("BlessingReroll"));
        TestFalse(TEXT("A sole Common-only repeated card has no false rarity reroll"),D->RerollChoices());
        TestTrue(TEXT("A no-op reroll preserves its charge and random stream"),Charges==D->GetChoiceCharges(TEXT("BlessingReroll"))&&Seed==M->RunRandom.GetCurrentSeed());
        if(Rank<20)
        {
            TestTrue(TEXT("The normal choice API acquires another rank"),D->AcquireChoice(0));
            TestEqual(TEXT("The acquired rank advances beyond the former cap"),D->GetRank(VolleyId),Rank+1);
            TestFalse(TEXT("The consumed choice cannot apply twice"),D->AcquireChoice(0));
        }
    }
    TestEqual(TEXT("Twenty upgrades still occupy one acquired Power slot"),D->GetAcquiredPowerCount(),1);
    const auto Tooltip=RoguePowerTooltip::Describe(M,VolleyId);
    TestTrue(TEXT("Rank twenty tooltip has no obsolete one-rank maximum"),Tooltip.Title==Definitions[Volley].Name&&Tooltip.Title.Contains(TEXT("Lunar Volley"))&&Tooltip.Metadata.Contains(TEXT("Rank 20"))&&
        !Tooltip.Metadata.Contains(TEXT("of 1"))&&!Tooltip.Metadata.Contains(TEXT("Max rank")));
    const auto ParentTooltip=RoguePowerTooltip::Describe(M,TEXT("MoonScythe"));
    const auto* Nested=ParentTooltip.Sections.FindByPredicate([&](const FRoguePowerTooltipSection& Section){return Section.Heading==Definitions[Volley].Name;});
    TestTrue(TEXT("Moon Scythe's nested upgrade also reports the uncapped owned rank"),Nested&&Nested->Detail.Contains(TEXT("Rank 20"))&&!Nested->Detail.Contains(TEXT("of 1")));

    D->StartRunChoices();D->GenerateChoices();M->BoonChoices={Volley};M->BoonChoiceRarities={ERogueRarity::Legendary};
    const int32 LockCharges=D->GetChoiceCharges(TEXT("BlessingLock"));
    TestFalse(TEXT("A forged rarity promotion cannot acquire the repeatable upgrade"),D->AcquireChoice(0));
    TestFalse(TEXT("A forged rarity promotion cannot be locked or banished"),D->LockChoice(0)||D->BanishChoice(0));
    TestEqual(TEXT("Invalid rarity does not consume a lock"),D->GetChoiceCharges(TEXT("BlessingLock")),LockCharges);
    M->BoonChoices={Volley,D->FindPower(TEXT("FleetFoot"))};M->BoonChoiceRarities={ERogueRarity::Common,ERogueRarity::Common};
    TestTrue(TEXT("Rank twenty-one can be locked"),D->LockChoice(0));
    TestFalse(TEXT("A locked repeating card cannot be banished"),D->BanishChoice(0));
    TestTrue(TEXT("Reroll can replace the unlocked cards around the lock"),D->RerollChoices());
    int32 Slot=M->BoonChoices.IndexOfByKey(Volley);
    TestTrue(TEXT("Reroll preserves exact next rank and Common rarity"),Slot>=0&&D->IsChoiceLocked(Slot)&&D->GetOfferedRank(Slot)==21&&M->BoonChoiceRarities[Slot]==ERogueRarity::Common);
    // A separate scroll draft cannot consume or age an ordinary level lock.
    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.Lunar.InterveningScroll"));
    TestFalse(TEXT("Generated scroll drafts exclude Lunar Volley"),M->BoonChoices.Contains(Volley));
    D->SuspendChoices();D->GenerateChoices();Slot=M->BoonChoices.IndexOfByKey(Volley);
    TestTrue(TEXT("The lock survives across the scroll boundary at rank twenty-one"),Slot>=0&&D->IsChoiceLocked(Slot)&&D->GetOfferedRank(Slot)==21);
    TestTrue(TEXT("The carried rank twenty-one is acquired normally"),Slot>=0&&D->AcquireChoice(Slot));
    TestEqual(TEXT("Acquiring the lock advances the live count to twenty-two"),D->GetMoonScytheProfile().ProjectileCount,22);
    TestTrue(TEXT("Acquiring the repeated card releases its lock"),D->LockedOffers.IsEmpty());
    D->GenerateChoices();M->BoonChoices={Volley};M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("An owned repeating upgrade can be banished"),D->BanishChoice(0));
    TestTrue(TEXT("Banish preserves earned blades while excluding future repetitions"),D->GetRank(VolleyId)==21&&D->GetMoonScytheProfile().ProjectileCount==22&&!D->IsEligible(Volley));
    for(int32 Generation=0;Generation<8;++Generation){D->GenerateChoices();TestFalse(TEXT("Future drafts respect the Lunar Volley banish"),M->BoonChoices.Contains(Volley));}
    D->Reset();TestTrue(TEXT("An effect reset neither forgets the banish nor loses earned ranks"),D->IsPowerBanished(VolleyId)&&D->GetRank(VolleyId)==21);
    M->Phase=ERoguePhase::Defeat;M->ReturnToPreparation();M->StartRun();
    TestTrue(TEXT("A real new run clears earned repeated ranks and the prior banish"),D->GetRank(VolleyId)==0&&!D->IsPowerBanished(VolleyId)&&D->GetMoonScytheProfile().ProjectileCount==1);
    TestEqual(TEXT("The new run restores purchased choice charges"),D->GetChoiceCharges(TEXT("BlessingBanish")),4);
    TestFalse(TEXT("Resetting the run also restores the parent ownership gate"),D->IsEligibleForChoice(Volley,ERogueChoiceSource::LevelUp));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLunarVolleyProjectileTest,
    "ProjectRogue.Divinity.LunarVolleyCountsFanReturnLineageAndEcho",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueLunarVolleyProjectileTest::RunTest(const FString& Parameters)
{
    using namespace RogueLunarVolleyTests;
    FWorld W;if(!TestNotNull(TEXT("Lunar Volley projectile fixture"),W.Mode))return false;
    auto* M=W.Mode;auto* D=M->Divinity.Get();
    TestFalse(TEXT("The fixture never writes the player's saved profile"),M->Progression->IsPersistentProfile());
    for(int32 Rank:{0,1,2,5,10,20})
    {
        W.Reset();W.Give(TEXT("MoonScythe"));const auto Base=D->GetMoonScytheProfile();W.Give(VolleyId,Rank);
        const auto Profile=D->GetMoonScytheProfile();D->Tick(0.f);const auto Blades=W.Shots();
        if(!TestEqual(FString::Printf(TEXT("Rank %d creates all %d real blades"),Rank,Rank+1),Blades.Num(),Rank+1))return false;
        TestTrue(TEXT("Upgrade count never changes cast cooldown, travel range or speed"),FMath::IsNearlyEqual(Profile.Cooldown,Base.Cooldown)&&
            FMath::IsNearlyEqual(Profile.TravelRange,Base.TravelRange)&&FMath::IsNearlyEqual(Profile.Speed,Base.Speed));
        float MinimumAngle=180.f,MaximumAngle=-180.f;TArray<float> Angles;
        for(auto* Blade:Blades)
        {
            TestTrue(TEXT("Every added blade retains seventy percent damage after the first upgrade"),FMath::IsNearlyEqual(Blade->Damage,Base.Damage*(Rank>0?.7f:1.f)));
            TestTrue(TEXT("Each blade keeps the Power source and excludes weapon procs"),Blade->GetDamageSource()==TEXT("Power.MoonScythe")&&
                Blade->GetDamageType()==ERogueDamageType::Magic&&!Blade->IsPrimaryProjectile()&&!Blade->Options.bAllowProcs&&Blade->Options.SplitCount==0&&Blade->ChainsRemaining==0);
            const float Angle=FMath::RadiansToDegrees(FMath::Atan2(float(Blade->Velocity.X),float(Blade->Velocity.Y)));
            MinimumAngle=FMath::Min(MinimumAngle,Angle);MaximumAngle=FMath::Max(MaximumAngle,Angle);Angles.Add(Angle);
        }
        Angles.Sort();
        TestTrue(TEXT("All ranks preserve a centered sixteen-degree total fan"),Rank==0?FMath::IsNearlyZero(Angles[0],.001f):
            FMath::IsNearlyEqual(MinimumAngle,-8.f,.001f)&&FMath::IsNearlyEqual(MaximumAngle,8.f,.001f));
        for(int32 I=1;I<Angles.Num();++I)TestTrue(TEXT("Blade directions are distinct and evenly spaced within the existing fan"),FMath::IsNearlyEqual(Angles[I]-Angles[I-1],16.f/Rank,.001f));
        TestTrue(TEXT("One complete volley consumes exactly one ordinary cooldown"),FMath::IsNearlyEqual(D->GetCooldownRemaining(TEXT("MoonScythe")),Profile.Cooldown));
    }

    W.Reset();W.Give(TEXT("MoonScythe"));W.Give(VolleyId,20);W.Give(TEXT("PowerEvolution.MoonScythe.ReturnFlight"));
    M->Hero->Stats.bPowerEcho=true;
    auto* Target=W.EnemyAt(Origin+FVector(0,200,0));if(!TestNotNull(TEXT("Return and Echo target"),Target))return false;
    M->Enemies.Add(Target); // A duplicate registry entry must not multiply any pass.
    const auto Profile=D->GetMoonScytheProfile();D->Tick(0.f);const auto Blades=W.Shots();
    if(!TestEqual(TEXT("The return/Echo fixture has twenty-one actual blades"),Blades.Num(),21))return false;
    const float PerBladeLoss=Profile.Damage*(1.f-Target->GetResistance(ERogueDamageType::Magic));
    for(auto* Blade:Blades)
    {
        const auto Root=Blade->MakeDamageHit();
        TestTrue(TEXT("Each outbound blade is an eligible root Power hit"),Root.bAllowEcho&&!Root.bIsEcho&&!Root.bAllowEquipmentProcs);
        Blade->Tick(Profile.TravelRange/Profile.Speed);
        TestTrue(TEXT("Every blade enters return with exactly half of its own outbound damage"),Blade->IsMoonReturning()&&FMath::IsNearlyEqual(Blade->Damage,Profile.Damage*.5f));
        const auto Return=Blade->MakeDamageHit();
        TestTrue(TEXT("Return hits retain attribution without creating Echo or weapon descendants"),Return.SourceId==Root.SourceId&&!Return.bAllowEcho&&!Return.bAllowEquipmentProcs);
    }
    TestTrue(TEXT("All twenty-one outbound blades independently hit the target once"),FMath::IsNearlyEqual(10000.f-Target->Health,21.f*PerBladeLoss,.03f));
    const float AfterOutbound=Target->Health;
    for(auto* Blade:Blades)Blade->Tick(.01f);
    TestEqual(TEXT("Overlapping return frames cannot reuse the outbound contact"),Target->Health,AfterOutbound);
    M->Hero->SetActorLocation(Origin+FVector(20,0,0));
    for(auto* Blade:Blades)
    {
        Blade->Tick(2.f);
        TestTrue(TEXT("Each blade independently reaches the moved owner"),Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(M->Hero->GetActorLocation(),.01));
    }
    TestTrue(TEXT("Separate blade lineages allow exactly twenty-one full and twenty-one half hits"),FMath::IsNearlyEqual(10000.f-Target->Health,21.f*PerBladeLoss*1.5f,.04f));
    D->Tick(.201f);
    TestTrue(TEXT("Echo repeats each outbound hit once and cannot repeat the return pass"),FMath::IsNearlyEqual(10000.f-Target->Health,21.f*PerBladeLoss*2.f,.05f));
    const float AfterEcho=Target->Health;D->Tick(.25f);
    TestEqual(TEXT("The high-count volley cannot recursively Echo"),Target->Health,AfterEcho);
    const auto* Report=M->RunReport->GetSummary().Damage.FindByPredicate([](const FRogueDamageEntry& Entry){return Entry.SourceId==TEXT("Power.MoonScythe");});
    TestTrue(TEXT("Telemetry includes all sixty-three credited hits under Moon Scythe"),Report&&Report->Hits==63&&FMath::IsNearlyEqual(Report->Damage,double(21.f*PerBladeLoss*2.f),.05));

    W.Reset();W.Give(TEXT("MoonScythe"));W.Give(VolleyId,20);D->Tick(0.f);
    TestEqual(TEXT("The independent budget fixture starts with twenty-one blades"),W.Shots().Num(),21);
    for(int32 I=0;I<384;++I)
        if(!TestNotNull(TEXT("Moon Scythes do not consume an ordinary projectile slot"),ARogueProjectile::SpawnBounded(W.World,Origin)))return false;
    TestNull(TEXT("The ordinary projectile safety budget remains intact"),ARogueProjectile::SpawnBounded(W.World,Origin));
    D->Reset();D->Tick(0.f);
    const auto Filled=W.Shots();int32 MoonCount=0;for(auto* Shot:Filled)MoonCount+=Shot->GetSpellVisualId()==TEXT("MoonScythe")?1:0;
    TestTrue(TEXT("A full ordinary projectile pool cannot truncate a second twenty-one-blade volley"),Filled.Num()==426&&MoonCount==42);
    TestTrue(TEXT("The complete volley consumes its ordinary cooldown despite the full separate pool"),FMath::IsNearlyEqual(D->GetCooldownRemaining(TEXT("MoonScythe")),Profile.Cooldown));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLunarVolleyTickCostTest,
    "ProjectRogue.Divinity.LunarVolleyBoundedProjectileTickCost",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueLunarVolleyTickCostTest::RunTest(const FString& Parameters)
{
    using namespace RogueLunarVolleyTests;
    FWorld W;if(!TestNotNull(TEXT("Bounded Lunar Volley timing fixture"),W.Mode))return false;
    constexpr int32 MeasuredSamples=6,Frames=300;constexpr float Step=1.f/120.f;
    TArray<double> Samples[2];
    for(int32 Trial=-1;Trial<MeasuredSamples;++Trial)for(int32 Case=0;Case<2;++Case)
    {
        W.Reset();W.Give(TEXT("MoonScythe"));W.Give(VolleyId,Case==0?0:20);W.Give(TEXT("PowerEvolution.MoonScythe.ReturnFlight"));
        // Static targets exercise the real swept collision and per-pass hit
        // history. Setup, spawning, AI, rendering and run simulation are excluded.
        for(int32 Row=0;Row<8;++Row)for(int32 Column=-1;Column<=1;++Column)
            W.EnemyAt(Origin+FVector(Column*35.f,100.f+Row*45.f,0));
        W.Mode->Divinity->Tick(0.f);const auto Blades=W.Shots();
        if(!TestEqual(TEXT("Each measured sample has its full production projectile count"),Blades.Num(),Case==0?1:21))return false;
        const double Start=FPlatformTime::Seconds();
        for(int32 Frame=0;Frame<Frames;++Frame)for(auto* Blade:Blades)if(!Blade->IsActorBeingDestroyed())Blade->Tick(Step);
        const double Milliseconds=(FPlatformTime::Seconds()-Start)*1000.;
        if(Trial>=0)Samples[Case].Add(Milliseconds);
        TestTrue(TEXT("Every measured outbound and return flight completes within the bounded interval"),W.Shots().IsEmpty());
    }
    double Median[2]={};
    for(int32 Case=0;Case<2;++Case)
    {
        Samples[Case].Sort();Median[Case]=(Samples[Case][MeasuredSamples/2-1]+Samples[Case][MeasuredSamples/2])*.5;
        TestTrue(TEXT("Measured projectile tick duration is finite and positive"),FMath::IsFinite(Median[Case])&&Median[Case]>0.);
        AddInfo(FString::Printf(TEXT("LunarVolleyTickCost blades=%d enemies=24 simulated_seconds=2.5 samples=%d median_ms=%.4f min_ms=%.4f max_ms=%.4f median_ms_per_simulated_frame=%.6f; actual projectile Tick only, no rendering/AI/full-run benchmark"),
            Case==0?1:21,MeasuredSamples,Median[Case],Samples[Case][0],Samples[Case].Last(),Median[Case]/Frames));
    }
    AddInfo(FString::Printf(TEXT("LunarVolleyTickCost 21_to_1_median_ratio=%.3f incremental_ms_per_simulated_frame=%.6f"),Median[1]/Median[0],(Median[1]-Median[0])/Frames));
    return true;
}

#endif
