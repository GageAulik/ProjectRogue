#if WITH_DEV_AUTOMATION_TESTS

#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSpearProjectileCleanupTest,"ProjectRogue.Combat.ThirdSpearReleaseAndProjectileArtScaling",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSpearProjectileCleanupTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Mode||!Hero||!Arena)return false;
    auto* Profile=NewObject<URogueProgression>(Instance);Mode->Progression=Profile;
    Profile->SelectCharacter(TEXT("FallenHoplite"));Mode->Hero=Hero;Mode->StartRun();Mode->LootChance=0;Arena->SetSanctuary(true);
    TestFalse(TEXT("The combat fixture cannot save the human profile"),Profile->IsPersistentProfile());
    auto Shots=[&]()
    {
        TArray<ARogueProjectile*> Result;
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Result.Add(*It);
        return Result;
    };
    auto Clear=[&]()
    {
        for(auto* Shot:Shots())Shot->Destroy();
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();
        Mode->Enemies.Reset();Mode->Phase=ERoguePhase::Playing;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->Divinity->Reset();
        Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());
        Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=100;Hero->Stats.CritChance=0;Hero->Stats.Pierce=3;
        Hero->SetActorLocation(FVector::ZeroVector);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,FVector(1000,0,0));
        Mode->RunReport->BeginRun(Mode);
    };
    auto EnemyAt=[&](FVector Position)
    {
        auto* Enemy=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        Enemy->Initialize(0,1);Enemy->Health=Enemy->MaxHealth=1000;Mode->Enemies.Add(Enemy);return Enemy;
    };

    Clear();auto* Near=EnemyAt(FVector(100,0,0));auto* Far=EnemyAt(FVector(480,0,0));Mode->Enemies.Add(Near);
    Hero->Stats.ProjectileCount=4;
    Hero->FireWeapon();Hero->FireWeapon();
    TestEqual(TEXT("The first two attacks remain melee thrusts"),Near->Health,800.f);
    TestEqual(TEXT("First two attacks create no projectile"),Shots().Num(),0);
    Hero->FireWeapon();
    TestEqual(TEXT("Ranged projectile count cannot add spears to the third melee release"),Shots().Num(),1);
    TestEqual(TEXT("Throwing does not also apply the replaced melee hit"),Near->Health,800.f);
    TestEqual(TEXT("Actual melee diagnostics count only the two thrusts"),Hero->GetReleasedMeleeStrikeCount(),2);
    TestEqual(TEXT("Successful release cadence includes the thrown attack"),Hero->GetReleasedPrimaryAttackCount(),3);
    if(Shots().Num()!=1)return false;
    auto* Spear=Shots()[0];
    TestTrue(TEXT("Thrown spear keeps primary attribution and can dispatch weapon on-hit effects"),Spear->IsPrimaryProjectile()&&Spear->Options.bAllowProcs&&Spear->GetDamageSource()==TEXT("Weapon.Spear"));
    Spear->Tick(.65f);
    TestEqual(TEXT("The spear hits a duplicate registered close victim only once"),Near->Health,700.f);
    TestEqual(TEXT("The spear reaches the distant second victim with seventy-five percent pierce retention"),Far->Health,925.f);
    const auto* Entry=Mode->RunReport->GetSummary().Damage.FindByPredicate([](const FRogueDamageEntry& E){return E.SourceId==TEXT("Weapon.Spear");});
    TestTrue(TEXT("Two full thrusts, the full first projectile impact and the reduced pierce are attributed exactly once"),Entry&&Entry->Hits==4&&FMath::IsNearlyEqual(Entry->Damage,375.0,.001));

    // Acquire the real passive and launch the real third release. Off-axis victims
    // distinguish ricochets from an ordinary straight shot or another melee hit.
    for(int32 Rank:{0,1,3})
    {
        Clear();Hero->Stats.Pierce=0;
        const int32 Ricochet=URogueDivinity::FindPower(TEXT("Ricochet"));
        Mode->BoonRanks[Ricochet]=Rank;Mode->BoonRarities[Ricochet]=ERogueRarity::Common;
        Mode->Divinity->ApplyStats(Hero->Stats);
        TArray<ARogueEnemy*> Victims={EnemyAt(FVector(100,0,0)),EnemyAt(FVector(220,140,0)),
            EnemyAt(FVector(340,230,0)),EnemyAt(FVector(460,320,0)),EnemyAt(FVector(580,410,0))};
        Mode->Enemies.Add(Victims[0]);
        Hero->FireWeapon();Hero->FireWeapon();
        TestTrue(TEXT("Ricochet does not turn the first two thrusts into projectiles or additional hits"),Shots().IsEmpty()&&Victims[0]->Health==800.f&&Victims[1]->Health==1000.f);
        Hero->FireWeapon();
        if(!TestEqual(TEXT("Ricochet leaves the third attack as one thrown primary"),Shots().Num(),1))return false;
        Spear=Shots()[0];
        for(int32 Step=0;Step<100&&!Spear->IsActorBeingDestroyed();++Step)Spear->Tick(.02f);
        TestEqual(TEXT("The thrown spear hits the initial victim once without revisiting a duplicate registration"),Victims[0]->Health,700.f);
        TestEqual(TEXT("The real thrown projectile consumes exactly the earned Ricochet jumps"),Spear->GetCompletedChainCount(),Rank);
        for(int32 Index=1;Index<Victims.Num();++Index)
        {
            const float Expected=Index<=Rank?1000.f-100.f*FMath::Pow(.75f,float(Index)):1000.f;
            TestTrue(FString::Printf(TEXT("Ricochet rank %d victim %d respects distinct targets and per-jump damage retention"),Rank,Index),FMath::IsNearlyEqual(Victims[Index]->Health,Expected,.001f));
        }
        TestTrue(TEXT("Exhausting Ricochet destroys the spear without repeated impacts"),Spear->IsActorBeingDestroyed());
    }

    Clear();Hero->Stats.Pierce=0;Hero->Stats.bBasicAttackEcho=true;Hero->Stats.MeleeEchoCount=2;Hero->Stats.ProjectileCount=4;Hero->VolleyCount=2;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("Ricochet"))]=1;
    Mode->Divinity->ApplyStats(Hero->Stats);
    Near=EnemyAt(FVector(100,0,0));auto* ChainVictim=EnemyAt(FVector(100,160,0));
    Hero->AttackCountdown=10.f;Hero->FireWeapon();
    TestEqual(TEXT("The third spear attack initially releases only its one root projectile"),Shots().Num(),1);
    Hero->Tick(.199f);TestEqual(TEXT("The delayed Echo is not released early"),Shots().Num(),1);
    Hero->Tick(.002f);
    const auto EchoSpears=Shots();
    if(!TestEqual(TEXT("Every enabled source deduplicates to one root projectile and one Echo"),EchoSpears.Num(),2))return false;
    ARogueProjectile* Primary=nullptr;ARogueProjectile* Echo=nullptr;
    for(auto* Shot:EchoSpears)if(Shot->Options.bIsEcho)Echo=Shot;else Primary=Shot;
    if(!TestNotNull(TEXT("One primary owns the thrown-spear volley"),Primary))return false;
    if(!TestNotNull(TEXT("One delayed projectile is marked as the Echo"),Echo))return false;
    const auto Budget=Primary->Options.WeaponVolley;
    TestTrue(TEXT("The root projectile retains its finite Ricochet budget"),Budget.IsValid()&&Budget->RemainingChains==1);
    TestTrue(TEXT("The Echo is fifty-percent, damage-only and owns no recursive chain budget"),
        FMath::IsNearlyEqual(Echo->Damage,50.f,.001f)&&Echo->Options.bSecondaryWeaponHit&&!Echo->Options.bAllowProcs&&
        Echo->Options.ChainCount==0&&Echo->Options.SplitCount==0&&!Echo->Options.WeaponVolley.IsValid());
    for(int32 Step=0;Step<50&&!Primary->IsActorBeingDestroyed();++Step)Primary->Tick(.02f);
    TestTrue(TEXT("The primary spends the one available ricochet on the off-axis victim"),Budget.IsValid()&&Budget->RemainingChains==0&&FMath::IsNearlyEqual(ChainVictim->Health,925.f,.001f));
    for(int32 Step=0;Step<50&&!Echo->IsActorBeingDestroyed();++Step)Echo->Tick(.02f);
    TestEqual(TEXT("The Echo cannot duplicate the root projectile's Ricochet"),ChainVictim->Health,925.f);
    TestEqual(TEXT("The root and its one Echo retain their intended direct damage"),Near->Health,850.f);
    TestTrue(TEXT("Only primary impacts consume the shared on-hit target ledger"),Budget.IsValid()&&Budget->ProcTargets.Num()==2);
    TestEqual(TEXT("The damage-only Echo completes no jumps"),Echo->GetCompletedChainCount(),0);

    Clear();Far=EnemyAt(FVector(400,0,0));Hero->SetManualAim(false,FVector::ZeroVector);Hero->VolleyCount=2;
    Hero->BeginWeaponAttack();
    TestTrue(TEXT("A ready third attack can acquire an enemy beyond melee reach"),Hero->bAttackPending);
    Hero->TryDodge();
    TestTrue(TEXT("Canceling the third anticipation preserves its release counter"),!Hero->bAttackPending&&Hero->VolleyCount==2&&Shots().IsEmpty());
    Hero->ResetForRun();TestEqual(TEXT("A new run resets the thrown-spear sequence"),Hero->GetReleasedPrimaryAttackCount(),0);

    Clear();Hero->VolleyCount=2;Hero->bCounterReady=true;
    for(int32 I=0;I<384;++I)World->SpawnActor<ARogueProjectile>();
    Hero->FireWeapon();
    TestTrue(TEXT("A failed bounded spawn does not consume the third attack or armed weapon buff"),Hero->VolleyCount==2&&Hero->bCounterReady&&Shots().Num()==384);
    for(auto* Shot:Shots())Shot->Destroy();
    Hero->FireWeapon();
    TestTrue(TEXT("The next successful release retries the third attack once"),Hero->VolleyCount==3&&!Hero->bCounterReady&&Shots().Num()==1);

    Clear();Near=EnemyAt(FVector(100,0,0));Hero->VolleyCount=14;
    Profile->TalentRanks[URogueProgression::FindTalentIndex(TEXT("Hoplite.PiercingJudgment"))]=1;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("Rend"))]=1;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("Winterbite"))]=1;
    Hero->FireWeapon();
    if(!TestEqual(TEXT("The fifteenth attack is one spear, with third and fifth cadence aligned"),Shots().Num(),1))return false;
    Spear=Shots()[0];
    TestTrue(TEXT("Piercing Judgment's damage and reach apply to the real projectile"),FMath::IsNearlyEqual(Spear->Damage,150.f)&&FMath::IsNearlyEqual(Spear->GetMaximumTravelDistance(),1125.f));
    TestTrue(TEXT("Rend and Winterbite remain attached to the traveling primary"),Spear->Options.SlowFraction>0&&Spear->BleedDamage>0&&Spear->SecondaryBleedSourceId==TEXT("Power.Rend"));
    Spear->Tick(.2f);TestEqual(TEXT("The fifteenth primary deals one amplified hit"),Near->Health,850.f);

    Clear();Hero->VolleyCount=2;Hero->Stats.CritChance=1.f;Hero->Stats.CritMultiplier=2.25f;Mode->RunRandom.Initialize(17);
    Hero->FireWeapon();Spear=Shots()[0];
    const FRogueDamageHit Packet=Spear->MakeDamageHit();
    TestTrue(TEXT("Crit state and damage survive unchanged into the projectile damage packet"),Packet.bCritical==Spear->bCriticalHit&&FMath::IsNearlyEqual(Packet.Amount,100.f*(Packet.bCritical?2.25f:1.f)));
    TestTrue(TEXT("Thrown spear reports weapon and projectile delivery together"),EnumHasAnyFlags(Packet.Delivery,ERogueDamageDelivery::Weapon)&&EnumHasAnyFlags(Packet.Delivery,ERogueDamageDelivery::Projectile));

    Clear();
    for(const auto Weapon:{ERogueWeapon::Spear,ERogueWeapon::Bow,ERogueWeapon::Staff})
    {
        auto* Base=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
        auto* Large=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
        Base->InitializeWeapon(FVector::ForwardVector,100,0,Weapon,1,900,0,false,true,NAME_None,1);
        Large->InitializeWeapon(FVector::ForwardVector,100,0,Weapon,1,1800,0,false,true,NAME_None,4);
        TestTrue(TEXT("Range coverage doubles collision once at a fourfold range multiplier"),FMath::IsNearlyEqual(Large->GetHitRadius(),Base->GetHitRadius()*2,.001f));
        const FVector SmallArt=Base->SpellSprite->GetRelativeScale3D(),LargeArt=Large->SpellSprite->GetRelativeScale3D();
        TestTrue(TEXT("Replacement spell artwork grows with the same single coverage factor"),FMath::IsNearlyEqual(LargeArt.X,SmallArt.X*2,.001)&&FMath::IsNearlyEqual(LargeArt.Y,SmallArt.Y*2,.001));
        Large->SetSpellVisual(TEXT("Rend"),false);
        TestTrue(TEXT("A passive accent preserves basic-art dimensions without compounding range scaling"),Large->SpellSprite->GetRelativeScale3D().Equals(LargeArt,.001)&&Large->bBasicWeaponVisual);
        TestEqual(TEXT("Visual coverage does not also multiply projectile damage"),Large->Damage,Base->Damage);
        TestTrue(TEXT("All three basic weapon families use the dedicated coarse projectile atlas"),Base->SpellSprite->GetArtTexture()&&Base->SpellSprite->GetArtTexture()->GetPathName().Contains(TEXT("/Art/Host/T_BasicProjectiles"))&&Base->bReplacePhysicalSprite&&!Base->Sprite->IsVisible());
        for(int32 Heading=0;Heading<8;++Heading)
        {
            Base->Velocity=FVector::ForwardVector.RotateAngleAxis(Heading*45.f,FVector::UpVector)*500;
            Base->UpdateSpellVisual(0.f);
            const FVector Axis=Base->SpellSprite->GetComponentQuat().RotateVector(FVector::ForwardVector);
            TestTrue(TEXT("Actual artwork long axis follows projected travel in every direction"),FVector2D::DotProduct(RogueWorldProjection::ScreenDirection(Axis).GetSafeNormal(),RogueWorldProjection::ScreenDirection(Base->Velocity).GetSafeNormal())>.999);
            const FVector Size=Base->SpellSprite->GetComponentScale()*100;
            for(float X:{-.5f,.5f})for(float Y:{-.5f,.5f})
                TestTrue(TEXT("No projectile quad corner clips below the ground when facing down"),(Base->SpellSprite->GetComponentLocation()+Base->SpellSprite->GetComponentQuat().RotateVector(FVector(Size.X*X,Size.Y*Y,0))).Z>0);
        }
        Base->SetSpellVisual(TEXT("HexPulse"),true);Large->SetSpellVisual(TEXT("HexPulse"),true);
        const FVector SmallSpell=Base->SpellSprite->GetRelativeScale3D(),LargeSpell=Large->SpellSprite->GetRelativeScale3D();
        TestTrue(TEXT("An explicit independent spell keeps its own art and the same twofold range coverage"),!Base->bBasicWeaponVisual&&!Large->bBasicWeaponVisual&&
            FMath::IsNearlyEqual(LargeSpell.X,SmallSpell.X*2,.001)&&FMath::IsNearlyEqual(LargeSpell.Y,SmallSpell.Y*2,.001));
        Large->SetSpellVisual(TEXT("HexPulse"),true);
        TestTrue(TEXT("Repeated explicit spell replacement cannot compound range scaling"),Large->SpellSprite->GetRelativeScale3D().Equals(LargeSpell,.001));
        Base->Destroy();Large->Destroy();
    }
    for(const auto Weapon:{ERogueWeapon::Spear,ERogueWeapon::Bow,ERogueWeapon::Staff})
    {
        Clear();auto* Parent=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
        Parent->InitializeWeapon(FVector::ForwardVector,80,0,Weapon,1,900,0,false,false,NAME_None,4);
        Parent->SetSpellVisual(Weapon==ERogueWeapon::Bow?FName(TEXT("Winterbite")):FName(TEXT("Rend")),false);
        FRogueProjectileOptions Options;Options.SplitCount=2;Options.SplitDamageMultiplier=.4f;Options.bPrimary=true;Options.bAllowProcs=true;
        Parent->ConfigureOptions(Options);auto* AlreadyHit=EnemyAt(FVector(70,0,0));Parent->LineageHits->Add(AlreadyHit);
        Parent->SplitAt(FVector::ZeroVector);const auto SplitShots=Shots();
        TestEqual(TEXT("One real split creates exactly two children"),SplitShots.Num(),3);
        for(auto* Child:SplitShots)if(Child!=Parent)
        {
            TestTrue(TEXT("Split children preserve the parent's basic art family, passive accent, and coverage"),Child->bBasicWeaponVisual&&Child->WeaponKind==Weapon&&
                Child->SpellSprite->GetArtTexture()==Parent->SpellSprite->GetArtTexture()&&Child->SpellSprite->GetUVMin().Equals(Parent->SpellSprite->GetUVMin(),.0001)&&
                Child->SpellSprite->GetRelativeScale3D().Equals(Parent->SpellSprite->GetRelativeScale3D(),.001));
            TestEqual(TEXT("A split does not double-apply range coverage to collision"),Child->GetHitRadius(),Parent->GetHitRadius());
            TestTrue(TEXT("Reduced split damage retains weapon attribution without extra primary procs or recursive splits"),FMath::IsNearlyEqual(Child->Damage,32.f)&&
                Child->GetDamageSource()==Parent->GetDamageSource()&&!Child->Options.bPrimary&&!Child->Options.bAllowProcs&&Child->Options.SplitCount==0);
            Child->Tick(.12f);
        }
        TestEqual(TEXT("Split children cannot hit a victim already consumed by the shared lineage"),AlreadyHit->Health,1000.f);
        Parent->SplitAt(FVector::ZeroVector);TestEqual(TEXT("The same impact cannot split a second time"),Shots().Num(),3);
    }
    Clear();auto* Independent=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
    Independent->InitializeWeapon(FVector::ForwardVector,100,0,ERogueWeapon::Bow,1,900,0,false,false,NAME_None,4);
    Independent->SetSpellVisual(TEXT("WildHunt"),true);Independent->SetDamageSource(TEXT("Power.WildHunt"));
    FRogueProjectileOptions IndependentOptions;IndependentOptions.SplitCount=2;IndependentOptions.SplitDamageMultiplier=.35f;
    IndependentOptions.bPrimary=false;IndependentOptions.bAllowProcs=false;Independent->ConfigureOptions(IndependentOptions);Independent->SplitAt(FVector::ZeroVector);
    for(auto* Child:Shots())if(Child!=Independent)
        TestTrue(TEXT("Independent Wild Hunt splits retain their spell art, scaled coverage, and power source"),!Child->bBasicWeaponVisual&&
            Child->SpellSprite->GetArtTexture()==Independent->SpellSprite->GetArtTexture()&&
            Child->SpellSprite->GetRelativeScale3D().Equals(Independent->SpellSprite->GetRelativeScale3D(),.001)&&
            Child->GetDamageSource()==TEXT("Power.WildHunt")&&FMath::IsNearlyEqual(Child->Damage,35.f));
    Clear();
    auto* Staff=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
    Staff->InitializeWeapon(FVector::ForwardVector,100,0,ERogueWeapon::Staff,1,900);
    TestTrue(TEXT("All ordinary staff bolts use authored spell bodies instead of the golden pellet"),Staff->GetSpellVisualId()==TEXT("HexPulse")&&Staff->bReplacePhysicalSprite&&Staff->SpellSprite->GetArtTexture()!=nullptr&&!Staff->Sprite->IsVisible());
    Staff->SetSpellVisual(TEXT("Winterbite"),false);
    TestTrue(TEXT("A later passive overlay cannot restore the staff's old pellet"),Staff->bReplacePhysicalSprite&&!Staff->Sprite->IsVisible());
    return true;
}

#endif
