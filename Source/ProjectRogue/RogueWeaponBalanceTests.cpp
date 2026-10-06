#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWeaponBalance.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWeaponBalanceTest,"ProjectRogue.Balance.WeaponCyclesSecondariesSharedChainsAndTalentRoutes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWeaponBalanceTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("The first twenty permanent speed points retain full value"),RogueWeaponBalance::PermanentAttackSpeed(20.f),20.f);
    TestEqual(TEXT("Fifty raw permanent speed points yield thirty-five effective points"),RogueWeaponBalance::PermanentAttackSpeed(50.f),35.f);
    TestEqual(TEXT("Extreme permanent speed keeps scaling after diminishing returns"),RogueWeaponBalance::PermanentAttackSpeed(1000.f),510.f);
    TestTrue(TEXT("Permanent attack speed has no positive gameplay cap"),RogueWeaponBalance::PermanentAttackSpeed(2000.f)>RogueWeaponBalance::PermanentAttackSpeed(1000.f));
    TestEqual(TEXT("Heavy Draw drawback survives an extreme positive speed pool"),RogueWeaponBalance::PermanentAttackSpeed(150.f,-15.f),70.f);
    TestEqual(TEXT("Stacked drawbacks retain a finite interval denominator"),RogueWeaponBalance::PermanentAttackSpeed(150.f,-1000.f),-60.f);
    TestEqual(TEXT("Negative speed tradeoffs are retained"),RogueWeaponBalance::PermanentAttackSpeed(-25.f),-25.f);
    for(ERogueWeapon Weapon:{ERogueWeapon::Spear,ERogueWeapon::Sword,ERogueWeapon::Bow,ERogueWeapon::Staff})
    {
        FRogueStats Fresh;const float Original=Fresh.AttackInterval*ARogueHero::GetWeaponProfile(Weapon).IntervalMultiplier;
        TestEqual(TEXT("Early unmodified cadence is preserved"),ARogueHero::ApplyWeaponProfile(Fresh,Weapon).AttackInterval,Original);
        Fresh.ProjectileCount=999;Fresh.AttackInterval=.00001f;
        TestEqual(TEXT("Extreme speed stops only at the shared technical safeguard"),ARogueHero::ApplyWeaponProfile(Fresh,Weapon).AttackInterval,RogueWeaponBalance::TechnicalIntervalSafeguard);
        Fresh.MeleeEchoCount=999;
        const auto Final=ARogueHero::ApplyWeaponProfile(Fresh,Weapon);
        const auto Melee=ARogueHero::GetMeleeProfile(Final);
        TestTrue(TEXT("Every legacy count deduplicates to one delayed Echo without slowing the minimum primary cycle"),
            Melee.TotalStrikes==2&&Final.AttackInterval==RogueWeaponBalance::TechnicalIntervalSafeguard&&RogueWeaponBalance::StaggerEchoes(Final.AttackInterval,999));
    }
    TestTrue(TEXT("Echo damage begins at exactly fifty percent"),FMath::IsNearlyEqual(RogueWeaponBalance::SecondaryDamage(),.5f));
    TestTrue(TEXT("Silver adds two percentage points per scaled value"),FMath::IsNearlyEqual(RogueWeaponBalance::SecondaryDamage(4.f),.58f));
    TestTrue(TEXT("Echo damage can scale beyond one hundred percent without a damage cap"),RogueWeaponBalance::SecondaryDamage(30.f)>1.f);
    for(float Cycle:{RogueWeaponBalance::TechnicalIntervalSafeguard,.72f,1.2f})
    {
        float Previous=0.f;
        for(int Echoes=0;Echoes<=1;++Echoes)
        {
            const float Throughput=(1.f+.5f*Echoes)/RogueWeaponBalance::FinalInterval(Cycle,Echoes);
            TestTrue(TEXT("The one permitted Echo increases throughput at minimum, ordinary and slow cadence"),Throughput>Previous);Previous=Throughput;
        }
    }
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
    Mode->Progression=URogueProgression::CreateTransientProfile(GI);auto* P=Mode->Progression.Get();
    const auto Clear=[&]()
    {
        for(TActorIterator<ARogueProjectile> It(World);It;++It)It->Destroy();
        for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();
    };
    const auto EnemyAt=[&](FVector Position)
    {
        auto* E=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);E->Initialize(0,1.f);
        E->Health=E->MaxHealth=1000000.f;Mode->Enemies.Add(E);return E;
    };
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf")),FName(TEXT("Atalanta")),FName(TEXT("Hecate"))})
    {
        Mode->Phase=ERoguePhase::Preparation;P->SelectCharacter(Character);Mode->StartRun();Clear();
        Hero->SetActorLocation(FVector::ZeroVector);Hero->SetManualAim(true,FVector(1000,0,0));
        Hero->Stats=FRogueStats();Hero->Stats.Damage=100.f;Hero->Stats.CritChance=-.1f;Hero->Stats.AttackInterval=1.2f;
        Hero->Stats.bBasicAttackEcho=true;Hero->Stats.MeleeEchoCount=999;Hero->Stats.ProjectileCount=999;
        Hero->Stats.ChainCount=3;Hero->Stats.ChainDamageRetention=1.f;Hero->AttackCountdown=100.f;
        const FRogueStats Unpaced=ARogueHero::ApplyWeaponProfile(Hero->Stats,Hero->GetActiveWeapon());
        const FRogueStats Paced=Hero->GetCombatStats();
        const float ExpectedScale=Character==TEXT("FallenHoplite")?4.f/3.f:2.f;
        TestTrue(TEXT("Every real character receives its exact weapon interval change once"),
            FMath::IsNearlyEqual(Paced.AttackInterval,Unpaced.AttackInterval*ExpectedScale,.00001f));
        TestEqual(TEXT("Repeated live queries cannot compound the pacing multiplier"),Hero->GetCombatStats().AttackInterval,Paced.AttackInterval);
        TestEqual(TEXT("Weapon pacing leaves the source stat untouched"),Hero->Stats.AttackInterval,1.2f);
        TestTrue(TEXT("Weapon pacing leaves power cooldown, summon rate and movement untouched"),
            Paced.CooldownMultiplier==Unpaced.CooldownMultiplier&&Paced.SummonAttackSpeedMultiplier==Unpaced.SummonAttackSpeedMultiplier&&Paced.MoveSpeed==Unpaced.MoveSpeed);
        TestEqual(TEXT("The character-aware UI resolver matches live weapon timing"),
            ARogueHero::ApplyWeaponProfile(Hero->Stats,Hero->GetActiveWeapon(),P->GetActiveCharacterId()).AttackInterval,Paced.AttackInterval);
        if(Mode->Divinity)
        {
            const float PowerInterval=Mode->Divinity->GetPowerInterval(TEXT("Thunderbolt"),3.f);
            Hero->Stats.AttackInterval*=2.f;
            TestEqual(TEXT("Autonomous power clocks ignore basic weapon interval changes"),Mode->Divinity->GetPowerInterval(TEXT("Thunderbolt"),3.f),PowerInterval);
            Hero->Stats.AttackInterval=1.2f;
        }
        const float Primary=Hero->GetCombatStats().Damage;
        auto* Target=EnemyAt(FVector(100,0,0));const float Before=Target->Health;
        Hero->FireWeapon();
        if(Hero->IsMeleeWeapon())
        {
            TestEqual(TEXT("Melee releases only its full primary immediately"),Before-Target->Health,Primary);
            TestEqual(TEXT("Melee queues exactly one Echo even when several sources request it"),Hero->GetPendingMeleeFollowups(),1);
            Hero->Tick(Hero->GetCurrentMeleeProfile().FollowupInterval);
            TestTrue(TEXT("The delayed Echo deals fifty percent"),FMath::IsNearlyEqual(Before-Target->Health,Primary*1.5f,.1f));
            TestEqual(TEXT("Echo cannot trigger another primary volley"),Hero->GetReleasedPrimaryAttackCount(),1);
            const float Health=Target->Health;Hero->Tick(Hero->GetCurrentMeleeProfile().FollowupInterval);
            TestEqual(TEXT("The originating action cannot produce a second Echo"),Target->Health,Health);
            Hero->TryDodge();TestEqual(TEXT("Dodge cancels remaining echoes"),Hero->GetPendingMeleeFollowups(),0);
            Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=100.f;Hero->Stats.CritChance=-.1f;
            Hero->Stats.AttackInterval=1.2f;Hero->Stats.bBasicAttackEcho=true;Hero->Stats.MeleeEchoCount=999;Hero->SetActorLocation(FVector::ZeroVector);
            Hero->SetManualAim(true,Target->GetActorLocation());Hero->VolleyCount=0;
            const float HitchDamage=Hero->GetCombatStats().Damage,HitchCycle=Hero->GetCombatStats().AttackInterval;
            const float BeforeHitch=Target->Health;Hero->FireWeapon();Hero->AttackCountdown=HitchCycle;
            Hero->Tick(HitchCycle+.1f);
            TestTrue(TEXT("Overdue echoes cannot delay the next primary windup after a long hitch"),Hero->IsPrimaryAttackPending()&&Hero->GetPendingMeleeFollowups()==0);
            TestTrue(TEXT("A hitch resolves only the one earned Echo, not another primary hit"),Hero->GetReleasedPrimaryAttackCount()==1&&FMath::IsNearlyEqual(BeforeHitch-Target->Health,HitchDamage*1.5f,.1f));
            Hero->Tick(Hero->GetPrimaryAttackWindupRemaining()+.001f);
            TestEqual(TEXT("The next primary still releases through its normal windup"),Hero->GetReleasedPrimaryAttackCount(),2);
            float PreviousThroughput=0.f;
            for(int Echoes=0;Echoes<=1;++Echoes)
            {
                Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=100.f;Hero->Stats.CritChance=-.1f;
                Hero->Stats.AttackInterval=.00001f;Hero->Stats.bBasicAttackEcho=Echoes>0;Hero->Stats.MeleeEchoCount=Echoes?999:0;Hero->SetActorLocation(FVector::ZeroVector);
                Hero->SetManualAim(true,Target->GetActorLocation());Hero->VolleyCount=0;
                const float HealthBefore=Target->Health;Hero->FireWeapon();
                TestEqual(TEXT("Fast attacks still queue at most one delayed Echo"),Hero->GetPendingMeleeFollowups(),Echoes);
                Hero->AttackCountdown=10.f;if(Echoes)Hero->Tick(.2f);
                const float Total=HealthBefore-Target->Health;
                TestTrue(TEXT("The fast-cycle Echo retains its fifty-percent damage"),FMath::IsNearlyEqual(Total,Hero->GetCombatStats().Damage*(1.f+.5f*Echoes),.1f));
                TestEqual(TEXT("The delayed Echo resolves without blocking the next primary cycle"),Hero->GetPendingMeleeFollowups(),0);
                const float Throughput=Total/Hero->GetCombatStats().AttackInterval;
                TestTrue(TEXT("The one actual fast Echo improves damage per unchanged cycle"),Throughput>PreviousThroughput);PreviousThroughput=Throughput;
            }
        }
        else
        {
            TArray<ARogueProjectile*> Shots;for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Shots.Add(*It);
            TestEqual(TEXT("Ranged attacks initially release one root projectile with no simultaneous siblings"),Shots.Num(),1);
            Hero->Tick(.199f);Shots.Reset();for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Shots.Add(*It);
            TestEqual(TEXT("The ranged Echo waits for its two-tenths-second delay"),Shots.Num(),1);
            Hero->Tick(.002f);Shots.Reset();for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Shots.Add(*It);
            TestEqual(TEXT("A ranged action produces only one root and one Echo"),Shots.Num(),2);
            int32 Primaries=0,Echoes=0;
            for(auto* Shot:Shots)
            {
                if(Shot->Options.bIsEcho)
                {
                    ++Echoes;
                    TestTrue(TEXT("The ranged Echo is fifty-percent damage-only and cannot chain, split or proc"),
                        FMath::IsNearlyEqual(Shot->Damage,Primary*.5f,.001f)&&Shot->Options.bSecondaryWeaponHit&&!Shot->Options.bAllowProcs&&
                        Shot->Options.ChainCount==0&&Shot->Options.SplitCount==0&&!Shot->Options.WeaponVolley.IsValid());
                }
                else
                {
                    ++Primaries;TestEqual(TEXT("The root projectile keeps its original damage"),Shot->Damage,Primary);
                    TestTrue(TEXT("Only the root owns the finite chain and proc budget"),Shot->Options.WeaponVolley.IsValid()&&Shot->Options.ChainRetention<=.75f);
                }
            }
            TestTrue(TEXT("Every ranged Echo enabler deduplicates to exactly one root and one Echo"),Primaries==1&&Echoes==1);
        }
        Clear();
    }
    // Stable-ID route examples exercise actual progression and runtime tradeoffs.
    Mode->Phase=ERoguePhase::Preparation;P->SelectCharacter(TEXT("Atalanta"));Mode->StartRun();
    P->TalentRanks[P->FindTalentIndex(TEXT("Atalanta.HeavyDraw"))]=1;Hero->RefreshStats();
    Hero->Stats.ProjectileCount=5;TestEqual(TEXT("Heavy Draw suppresses every source of extra arrows"),Hero->GetCombatStats().ProjectileCount,1);
    const auto Before=Hero->Stats;TestTrue(TEXT("Heavy Draw preserves its range and slower cadence tradeoffs"),Before.PrimaryAttackRangeMultiplier>=1.25f&&Before.AttackInterval>.72f);
    Mode->Phase=ERoguePhase::Preparation;P->TalentRanks.Init(0,P->GetTalents().Num());
    // Keep the legal high-speed loadout separate from the fresh-character matrix.
    auto* DrawProfile=URogueProgression::CreateTransientProfile(GI);
    TestTrue(TEXT("Heavy Draw profile selects Atalanta"),DrawProfile->SelectCharacter(TEXT("Atalanta")));
    TestTrue(TEXT("Heavy Draw profile earns its talent points through a run reward"),DrawProfile->AwardRun(FGuid::NewGuid(),0,{},DrawProfile->GetExperienceForCharacterLevel(20)));
    const auto* Equipped=DrawProfile->GetEquippedItem(ERogueSlot::Weapon);
    if(TestNotNull(TEXT("Heavy Draw regression uses its real equipped bow"),Equipped))
    {
        FRogueItem Bow=*Equipped;Bow.Id=FGuid::NewGuid();Bow.Rarity=ERogueRarity::Magic;Bow.ItemLevel=20;
        Bow.Affixes.Reset();FRogueAffixRoll Speed;Speed.Type=ERogueAffix::AttackSpeed;Speed.Value=30.f;Bow.Affixes.Add(Speed);
        TestTrue(TEXT("Maximum legal speed bow equips through the real transaction"),DrawProfile->EquipItem(DrawProfile->Inventory.Add(Bow)));
        FRogueItem Gloves;Gloves.Id=FGuid::NewGuid();Gloves.Name=TEXT("Bronze Gauntlets");Gloves.BaseId=TEXT("BronzeGauntlets");
        Gloves.Slot=ERogueSlot::Gloves;Gloves.WeaponType=ERogueWeapon::Spear;Gloves.Rarity=ERogueRarity::Magic;Gloves.ItemLevel=20;Gloves.Affixes.Add(Speed);
        TestTrue(TEXT("Maximum legal speed gloves equip through the real transaction"),DrawProfile->EquipItem(DrawProfile->Inventory.Add(Gloves)));
        const auto BuyRanks=[&](FName Id,int32 Count)
        {
            for(int32 Rank=0;Rank<Count;++Rank)
                TestTrue(FString::Printf(TEXT("Legal Heavy Draw setup purchases %s rank %d"),*Id.ToString(),Rank+1),DrawProfile->BuyTalent(DrawProfile->FindTalentIndex(Id)));
        };
        BuyRanks(TEXT("Atalanta.BentMoon"),1);BuyRanks(TEXT("Atalanta.LongArc"),3);BuyRanks(TEXT("Atalanta.BoarhideString"),1);
        BuyRanks(TEXT("Atalanta.SteadyDraw"),5);BuyRanks(TEXT("Atalanta.BoarhideString"),2);BuyRanks(TEXT("Atalanta.SilverContinuity"),3);
        BuyRanks(TEXT("Atalanta.SilverMomentum"),1);
        const FRogueStats Fast=DrawProfile->CalculateStats({});
        TestTrue(TEXT("Legal gear and purchased talents can exceed the former permanent speed cap"),Fast.AttackInterval<.72f/1.45f);
        BuyRanks(TEXT("Atalanta.HeavyDraw"),1);
        const FRogueStats Heavy=DrawProfile->CalculateStats({});
        TestTrue(TEXT("Actual Heavy Draw remains a real drawback at uncapped positive speed"),Heavy.AttackInterval>Fast.AttackInterval);
    }
    Mode->Phase=ERoguePhase::Preparation;TestTrue(TEXT("Independent-power regression selects Hecate"),P->SelectCharacter(TEXT("Hecate")));P->TalentRanks.Init(0,P->GetTalents().Num());
    auto Baseline=P->CalculateStats({});P->TalentRanks[P->FindTalentIndex(TEXT("Hecate.CinderCadence"))]=3;auto Spells=P->CalculateStats({});
    TestTrue(TEXT("Focused Hecate talent develops powers without amplifying weapon output"),FMath::IsNearlyEqual(Spells.IndependentPowerDamageBonus,.15f)&&Spells.BasicAttackDamageMultiplier==Baseline.BasicAttackDamageMultiplier);
    FRandomStream RelicRandom(601026);
    for(const auto& Definition:URogueProgression::GetNamedWeapons())
    {
        Mode->Phase=ERoguePhase::Preparation;
        const FRogueItem Item=P->GenerateNamedItem(RelicRandom,12,Definition.Id);
        const FName Character=Item.WeaponType==ERogueWeapon::Spear?FName(TEXT("FallenHoplite")):
            Item.WeaponType==ERogueWeapon::Sword?FName(TEXT("StyxWolf")):Item.WeaponType==ERogueWeapon::Bow?FName(TEXT("Atalanta")):FName(TEXT("Hecate"));
        TestTrue(TEXT("A named-weapon pacing fixture selects its compatible owner"),P->SelectCharacter(Character));
        TestTrue(TEXT("A real named weapon equips without changing its saved identity"),Item.Id.IsValid()&&P->EquipItem(P->Inventory.Add(Item)));
        Mode->StartRun();Clear();
        const FRogueStats BeforePacing=ARogueHero::ApplyWeaponProfile(Hero->Stats,Hero->GetActiveWeapon());
        TestTrue(TEXT("Every named weapon retains its effects and receives the one character multiplier"),
            FMath::IsNearlyEqual(Hero->GetCombatStats().AttackInterval,
                BeforePacing.AttackInterval*(Character==TEXT("FallenHoplite")?4.f/3.f:2.f),.00001f));
    }
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf")),FName(TEXT("Atalanta")),FName(TEXT("Hecate"))})
    {
        Mode->Phase=ERoguePhase::Preparation;P->SelectCharacter(Character);P->TalentRanks.Init(0,P->GetTalents().Num());Mode->StartRun();Clear();
        const auto Base=Hero->Stats;const auto Weapon=Hero->GetActiveWeapon();
        for(int Stage=0;Stage<3;++Stage)
        {
            Hero->Stats=Base;const float RawSpeed=Stage==0?0.f:Stage==1?40.f:150.f;
            const int Extra=Stage==0?0:Stage==1?2:6;const float Weighted=Stage==0?0.f:Stage==1?3.f:12.f;
            const float OldInterval=Base.AttackInterval/(1.f+RawSpeed/100.f)/(1.f+.10f*Weighted)*ARogueHero::GetWeaponProfile(Weapon).IntervalMultiplier/(Hero->IsMeleeWeapon()?1+Extra:1);
            Hero->Stats.AttackInterval/=1.f+RogueWeaponBalance::PermanentAttackSpeed(RawSpeed)/100.f;
            Hero->Stats.AttackInterval/=1.f+.055f*Weighted;Hero->Stats.BasicAttackDamageMultiplier*=1.f+.07f*Weighted;
            Hero->Stats.bBasicAttackEcho=Extra>0;Hero->Stats.MeleeEchoCount=0;Hero->Stats.ProjectileCount=1;
            const auto Now=Hero->GetCombatStats();const int Secondary=Now.bBasicAttackEcho?1:0;
            const float OldDamage=Base.Damage*Base.BasicAttackDamageMultiplier*ARogueHero::GetWeaponProfile(Weapon).DamageMultiplier*(1.f+.12f*Weighted)*(Hero->IsMeleeWeapon()?1.f:1.f+Extra);
            const float NewDamage=Now.Damage*(1.f+Now.GetEchoDamageMultiplier()*Secondary);
            AddInfo(FString::Printf(TEXT("Weapon envelope %s stage%d: old cycle %.4fs, new %.4fs; old direct throughput %.2f/s, new %.2f/s; secondary %d. Excludes crits, target count, conditional talents and on-hit powers."),*Character.ToString(),Stage,OldInterval,Now.AttackInterval,OldDamage/OldInterval,NewDamage/Now.AttackInterval,Secondary));
            TestTrue(TEXT("Fresh weapon throughput has the exact character reduction; middle and late remain below their prior unbounded envelope"),Stage==0?FMath::IsNearlyEqual(NewDamage/Now.AttackInterval,OldDamage/OldInterval/RogueWeaponBalance::CharacterIntervalMultiplier(Character),.001f):NewDamage/Now.AttackInterval<OldDamage/OldInterval);
        }
    }
    return true;
}
#endif
