#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueMasteryMotion.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerUpgrades.h"
#include "RoguePowerEvolution.h"
#include "RogueRunReport.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueMasteryMotionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();Arena->SetSanctuary(true);
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;Reset();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->Divinity->Reset();Mode->Phase=ERoguePhase::Playing;Mode->Level=1;Mode->bVictoryPending=false;
        Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=18.f;Hero->SetActorLocation(FVector::ZeroVector);
        Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,FVector(1000,0,0));Mode->RunReport->BeginRun(Mode);
    }
    void Give(FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {const int32 I=URogueDivinity::FindPower(Id);check(I!=INDEX_NONE);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Rarity;}
    ARogueEnemy* Enemy(FVector P)
    {auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Initialize(0,1);E->Health=E->MaxHealth=10000.f;E->CollisionRadius=10.f;E->SetActorTickEnabled(false);Mode->Enemies.Add(E);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMasteryMotionTest,"ProjectRogue.Divinity.MasteryCapturedMotionAndBankedFire",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMasteryMotionTest::RunTest(const FString& Parameters)
{
    using namespace RogueMasteryMotion;
    RogueMasteryMotionTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    TestFalse(TEXT("Runtime fixtures never write the human profile"),W.Mode->Progression->IsPersistentProfile());
    TestEqual(TEXT("No living footprint exists during seed travel"),BloomRadiusScale(-.1f,4.f,1.f),0.f);
    TestTrue(TEXT("Growth changes actual coverage and withering removes it"),BloomRadiusScale(0.f,4.f,1.f)<BloomRadiusScale(1.f,4.f,1.f)&&BloomRadiusScale(3.8f,4.f,1.f)<1.f&&BloomRadiusScale(4.f,4.f,1.f)==0.f);
    TestEqual(TEXT("Heat accumulated for an arbitrarily long idle remains bounded"),AdvanceHeat(0.f,100000.f,10.f),1.f);
    TestEqual(TEXT("The charge damage ceiling is explicitly fifty percent"),HeatDamageMultiplier(100.f),1.5f);

    // Every parent rarity and rank uses the normalized Common curve once.
    for(int32 Rarity=0;Rarity<5;++Rarity)for(int32 Rank=1;Rank<=3;++Rank)
    {
        W.Reset();W.Give(TEXT("MoonScythe"),Rank,ERogueRarity(Rarity));
        TestTrue(TEXT("Moon's actual profile uses the 150 damage baseline and one parent quality factor"),FMath::IsNearlyEqual(D->GetMoonScytheProfile().Damage,150.f*(22.f+17.f*Rank)/39.f*D->QualityMultiplier(ERogueRarity(Rarity)),.001f));
    }
    W.Reset();W.Give(TEXT("MoonScythe"));W.Give(RoguePowerUpgrades::MakeId(TEXT("MoonScythe"),TEXT("Big")),3,ERogueRarity::Rare);
    TestTrue(TEXT("Ordinary Full Moon applies its own rarity to damage and size once"),FMath::IsNearlyEqual(D->GetMoonScytheProfile().Damage,150.f*(1.f+.25f*3.f*1.45f),.001f)&&FMath::IsNearlyEqual(D->GetMoonScytheProfile().Radius,55.f*(1.f+.15f*3.f*1.45f),.001f));
    W.Give(RoguePowerUpgrades::MakeId(TEXT("MoonScythe"),TEXT("Speed")),3,ERogueRarity::Legendary);
    TestTrue(TEXT("Purchased speed affects actual blade flight"),FMath::IsNearlyEqual(D->GetMoonScytheProfile().Speed,420.f*(1.f+.25f*3.f*2.1f),.001f));
    for(int32 Rarity=0;Rarity<5;++Rarity)for(int32 Rank=1;Rank<=2;++Rank)
    {
        W.Reset();W.Give(TEXT("EmberFan"));W.Give(RoguePowerUpgrades::MakeId(TEXT("EmberFan"),TEXT("Agony")),Rank,ERogueRarity(Rarity));D->TickMasteryPowers(0.f);
        TestTrue(TEXT("Signed wave tradeoff remains positive without hidden clamping"),D->GroundPowers.Num()==1&&FMath::IsNearlyEqual(D->GroundPowers[0].Damage,100.f-20.f*Rank*D->QualityMultiplier(ERogueRarity(Rarity)),.001f));
    }
    for(int32 Rarity=0;Rarity<5;++Rarity)for(int32 Rank:{1,3})
    {
        const float Value=Rank*D->QualityMultiplier(ERogueRarity(Rarity));
        for(FName Parent:{FName(TEXT("EmberFan")),FName(TEXT("FaultLine")),FName(TEXT("GraniteRing"))})
        {
            W.Reset();W.Give(Parent);W.Give(RoguePowerUpgrades::MakeId(Parent,TEXT("Speed")),Rank,ERogueRarity(Rarity));D->TickMasteryPowers(0.f);
            const auto& G=D->GroundPowers[0];const float BaseTime=Parent==TEXT("EmberFan")?G.Radius/520.f:Parent==TEXT("FaultLine")?.65f:1.f;
            TestTrue(TEXT("First and maximum delivery upgrades shorten the real propagation time at every rarity"),FMath::IsNearlyEqual(G.Duration,BaseTime/(1.f+.25f*Value),.001f));
        }
        W.Reset();W.Give(TEXT("CinderTrail"));W.Give(RoguePowerUpgrades::MakeId(TEXT("CinderTrail"),TEXT("Duration")),Rank,ERogueRarity(Rarity));
        TestTrue(TEXT("Cinder lifetime uses the upgrade rank and quality"),FMath::IsNearlyEqual(D->GetCinderTrailProfile().Lifetime,3.5f*(1.f+.2f*Value),.001f));
        W.Reset();W.Give(TEXT("PestilentBloom"));W.Give(RoguePowerUpgrades::MakeId(TEXT("PestilentBloom"),TEXT("GrowthSpeed")),Rank,ERogueRarity(Rarity));D->TickMasteryPowers(0.f);
        TestTrue(TEXT("Bloom growth upgrade changes its real lifetime geometry at first and max ranks"),FMath::IsNearlyEqual(D->GroundPowers[0].GrowthDuration,1.f/(1.f+.35f*Value),.001f));
        W.Reset();W.Give(TEXT("SearingBrand"));W.Give(RoguePowerUpgrades::MakeId(TEXT("SearingBrand"),TEXT("HeatGrowth")),Rank,ERogueRarity(Rarity));D->TickBankedFire(1.f);
        TestTrue(TEXT("Heat growth upgrade changes the actual ready clock without raising its cap"),FMath::IsNearlyEqual(D->SearingReadyHeat,FMath::Min(1.f,.25f*(1.f+.3f*Value)),.001f));
    }

    W.Reset();W.Give(TEXT("EmberFan"));auto* Near=W.Enemy(FVector(120,0,0));auto* Far=W.Enemy(FVector(235,0,0));auto* Side=W.Enemy(FVector(120,180,0));
    W.Mode->Enemies.Add(Near);D->TickMasteryPowers(0.f);
    TestEqual(TEXT("Fire release does not retain the old instant cone hit"),Near->Health,10000.f);
    D->TickMasteryPowers(.25f);const float NearAfter=Near->Health;
    TestTrue(TEXT("The traveling fan reaches near enemies before far enemies"),NearAfter<10000.f&&Far->Health==10000.f);
    auto* Behind=W.Enemy(FVector(35,0,0));W.Hero->SetActorLocation(FVector(-200,0,0));W.Hero->SetManualAim(true,FVector(-200,1000,0));D->TickMasteryPowers(.3f);
    TestTrue(TEXT("Captured fan direction stays fixed and visual frames cannot repeat hits"),Far->Health<10000.f&&Near->Health==NearAfter&&Side->Health==10000.f&&Behind->Health==10000.f);

    W.Reset();W.Give(TEXT("FrozenSpikes"));Near=W.Enemy(FVector(110,0,0));Far=W.Enemy(FVector(325,0,0));auto* Overlap=W.Enemy(FVector(170,0,0));
    D->TickMasteryPowers(.44f);TestTrue(TEXT("Ice has a real warning window"),Near->Health==10000.f&&Far->Health==10000.f);
    W.Hero->SetManualAim(true,FVector(0,1000,0));D->TickMasteryPowers(.02f);const float OverlapAfter=Overlap->Health;
    TestTrue(TEXT("Ice eruptions advance from the captured lane start"),Near->Health<10000.f&&Far->Health==10000.f);
    D->TickMasteryPowers(.34f);
    TestTrue(TEXT("Three clusters share one eligible hit per enemy"),Far->Health<10000.f&&Overlap->Health==OverlapAfter);

    W.Reset();W.Give(TEXT("PestilentBloom"));Near=W.Enemy(FVector(80,0,0));Far=W.Enemy(FVector(320,0,0));W.Enemy(FVector(320,20,0));W.Enemy(FVector(320,-20,0));
    D->TickMasteryPowers(0.f);const FVector Planted=D->GroundPowers[0].Origin;
    TestTrue(TEXT("The seed chooses the denser reachable nearby cluster"),FVector::Dist2D(Planted,FVector(320,0,0))<25.f);
    Near->SetActorLocation(FVector(180,0,0));
    D->TickMasteryPowers(.3f);TestTrue(TEXT("Airborne seeds have no active damage footprint"),Near->Health==10000.f&&Far->Health==10000.f);
    D->TickMasteryPowers(.06f);TestTrue(TEXT("Rooting starts damage only in the small living footprint"),Far->Health<10000.f&&Near->Health==10000.f);
    W.Hero->SetActorLocation(FVector(-300,0,0));D->TickMasteryPowers(1.f);
    TestTrue(TEXT("Growth reaches a previously untouched enemy without following the hero"),Near->Health<10000.f&&D->GroundPowers[0].Origin==Planted);
    D->TickMasteryPowers(3.f);TestTrue(TEXT("Withered blooms leave no active ground entry"),D->GroundPowers.IsEmpty());
    W.Reset();W.Give(TEXT("PestilentBloom"));W.Give(RoguePowerUpgrades::MakeId(TEXT("PestilentBloom"),TEXT("GrowthSpeed")),3,ERogueRarity::Legendary);D->TickMasteryPowers(0.f);
    TestTrue(TEXT("Early Blossom shortens real growth while preserving seed travel before the first pulse"),FMath::IsNearlyEqual(D->GroundPowers[0].GrowthDuration,1.f/(1.f+.35f*3.f*2.1f),.001f)&&D->GroundPowers[0].NextTick==BloomSeedTime);

    W.Reset();W.Give(TEXT("SearingBrand"));Near=W.Enemy(FVector(150,0,0));D->OnWeaponUpgradeHit(Near,false);
    TestTrue(TEXT("Noncritical weapon hits cannot release banked fire"),D->BankedFireStrikes.IsEmpty());
    D->TickBankedFire(100.f);D->OnWeaponUpgradeHit(Near,true);
    TestTrue(TEXT("Critical hit releases one capped traveling strike without instant damage"),D->BankedFireStrikes.Num()==1&&Near->Health==10000.f&&FMath::IsNearlyEqual(D->BankedFireStrikes[0].Damage,450.f)&&D->SearingReadyHeat==0.f);
    D->OnWeaponUpgradeHit(Near,true);TestEqual(TEXT("Independent recovery blocks another release"),D->BankedFireStrikes.Num(),1);
    D->TickBankedFire(.3f);TestTrue(TEXT("Fire and its attributed Burn arrive together"),Near->Health<10000.f&&Near->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f&&D->BankedFireStrikes.IsEmpty());
    W.Reset();W.Give(TEXT("SearingBrand"));Near=W.Enemy(FVector(150,0,0));D->OnWeaponUpgradeHit(Near,true);Near->Destroy();Far=W.Enemy(FVector(150,0,0));D->TickBankedFire(1.f);
    TestTrue(TEXT("Deleted targets cannot transfer the strike to a replacement"),Far->Health==10000.f&&D->BankedFireStrikes.IsEmpty());
    W.Reset();W.Give(TEXT("SearingBrand"));Near=W.Enemy(FVector(150,0,0));D->OnWeaponUpgradeHit(Near,true);Near->SetActorLocation(FVector(150,150,0));D->TickBankedFire(1.f);
    TestEqual(TEXT("The released fire does not swivel after a moving target"),Near->Health,10000.f);
    W.Reset();W.Give(TEXT("SearingBrand"));W.Hero->SetActorLocation(FVector(0,-35,0));Near=W.Enemy(FVector(450,-35,0));
    TestFalse(TEXT("Terrain fixture places a column across the released fire lane"),ARogueHero::HasClearMeleePath(W.Mode,W.Hero->GetActorLocation(),Near->GetActorLocation(),8.f));
    D->OnWeaponUpgradeHit(Near,true);D->TickBankedFire(2.f);
    TestTrue(TEXT("A long frame cannot send banked fire through a solid column"),Near->Health==10000.f&&D->BankedFireStrikes.IsEmpty());

    W.Reset();W.Give(TEXT("SearingBrand"));W.Give(RoguePowerEvolution::MakeId(TEXT("SearingBrand"),TEXT("Flashover")));W.Give(RoguePowerEvolution::MakeId(TEXT("SearingBrand"),TEXT("LingeringBrand")));
    Near=W.Enemy(FVector(150,0,0));Far=W.Enemy(FVector(190,0,0));FRogueStatusPayload Burn;Burn.Effect=ERogueStatusEffect::Burning;Burn.DPS=1.f;Burn.Duration=3.f;Near->ApplyStatus(Burn,TEXT("Power.SearingBrand"));
    D->OnWeaponUpgradeHit(Near,true);D->TickBankedFire(.3f);
    TestTrue(TEXT("Kindled Burst preserves the captured thirty-five-percent hit and Lingering Brand's duration"),FMath::IsNearlyEqual(10000.f-Far->Health,105.f*(1.f-Far->GetResistance(ERogueDamageType::Fire)),.02f)&&Near->GetStatusRemaining(ERogueStatusEffect::Burning)==5.f);

    W.Reset();W.Give(TEXT("SearingBrand"));W.Give(TEXT("PestilentBloom"));Near=W.Enemy(FVector(150,0,0));D->OnWeaponUpgradeHit(Near,true);D->TickMasteryPowers(0.f);
    const float Age=D->BankedFireStrikes[0].Age;W.Mode->Phase=ERoguePhase::Paused;D->TickMasteryPowers(1.f);
    TestEqual(TEXT("Pause freezes pending mastery delivery"),D->BankedFireStrikes[0].Age,Age);W.Mode->Phase=ERoguePhase::Playing;
    const FVector OldOrigin=D->BankedFireStrikes[0].Origin,OldTarget=D->BankedFireStrikes[0].TargetPosition,OldSeed=D->GroundPowers[0].ReleaseOrigin,Offset(4096,-8192,0);D->ApplyWorldOffset(Offset);
    TestTrue(TEXT("World rebasing shifts every captured fire and seed coordinate"),D->BankedFireStrikes[0].Origin==OldOrigin+Offset&&D->BankedFireStrikes[0].TargetPosition==OldTarget+Offset&&D->GroundPowers[0].ReleaseOrigin==OldSeed+Offset);
    D->Reset();TestTrue(TEXT("Run reset clears charge and all released mastery deliveries"),D->BankedFireStrikes.IsEmpty()&&D->GroundPowers.IsEmpty()&&D->SearingReadyHeat==0.f);
    return true;
}
#endif
