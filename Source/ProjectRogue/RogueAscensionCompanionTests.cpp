#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerAscension.h"
#include "RoguePowerTooltip.h"
#include "RogueDivinity.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSoulHarvest.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "RogueRunReport.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueAscensionCompanionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    FWorld()
    {
        auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false)
            .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& C=GEngine->CreateNewWorldContext(EWorldType::Game);C.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);C.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();Arena->SetSanctuary(true);Reset();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();
        for(TActorIterator<ARogueProjectile> It(World);It;++It)It->Destroy();
        for(TActorIterator<ARogueSummon> It(World);It;++It)It->Destroy();
        Mode->Phase=ERoguePhase::Preparation;Mode->Divinity->Reset();Mode->Summons->Reset();Mode->bRunOverviewOpen=false;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Hero->Stats=FRogueStats();Hero->Health=Hero->Stats.MaxHealth=1000;Hero->SetActorLocation(FVector(150,0,0));
        Hero->SetMoveInput(FVector2D::ZeroVector);Mode->bInSanctuary=false;Mode->bVictoryPending=false;Mode->Phase=ERoguePhase::Playing;
        Mode->RunReport->BeginRun(Mode);
    }
    ARogueEnemy* Enemy(FVector P)
    {auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Initialize(0,1);E->Health=E->MaxHealth=100000;Mode->Enemies.Add(E);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAscensionCompanionTest,"ProjectRogue.Evolutions.MoonAndCompanionFormsRuntime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAscensionCompanionTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;RogueAscensionCompanionTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    TSet<FName> Ids,Parents;
    for(const auto& Def:RoguePowerAscension::GetDefinitions())
    {
        TestFalse(TEXT("Unique appended Evolution identity"),Ids.Contains(Def.Id));Ids.Add(Def.Id);Parents.Add(Def.ParentId);
        const int32 Index=D->FindPower(Def.ParentId);
        TestTrue(TEXT("Evolution attaches to an ordinary independent power"),Index!=INDEX_NONE&&D->GetCategory(Def.ParentId)==ERoguePowerCategory::Power&&
            !D->GetDefinitions()[Index].bLegendaryOnly);
    }
    TestEqual(TEXT("All 29 parents have two branches"),Parents.Num(),29);TestEqual(TEXT("Complete first Evolution catalog"),Ids.Num(),58);
    const auto Evolve=[&](FName Parent,int32 Branch)
    {
        W.Mode->BoonRanks[D->FindPower(Parent)]=1;D->EvolutionImprovements.Add(Parent,3);D->DivineSparkCount=1;
        W.Mode->Phase=ERoguePhase::Paused;W.Mode->bRunOverviewOpen=true;
        const auto Choices=RoguePowerAscension::ForParent(Parent);TestEqual(TEXT("Exactly two alternatives"),Choices.Num(),2);
        const bool Ok=Choices.IsValidIndex(Branch-1)&&D->TryAscend(Choices[Branch-1]->Id);
        TestTrue(TEXT("Runtime fixture commits a real eligible Evolution"),Ok);
        W.Mode->Phase=ERoguePhase::Playing;W.Mode->bRunOverviewOpen=false;return Ok;
    };
    const FName SummonParents[]={TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),TEXT("SoulHarvest"),TEXT("AlphaPack")};
    const ERogueSummonKind Kinds[]={ERogueSummonKind::SkeletonWarrior,ERogueSummonKind::Ghost,ERogueSummonKind::SkeletonArcher,
        ERogueSummonKind::GraveCaptain,ERogueSummonKind::Ghost,ERogueSummonKind::AlphaWolf};
    for(int32 P=0;P<6;++P)for(int32 Branch=1;Branch<=2;++Branch)
    {
        W.Reset();if(!Evolve(SummonParents[P],Branch))return false;
        auto* E=W.Enemy(FVector(150,120,0));auto* E2=W.Enemy(FVector(185,195,0));
        FRogueSummonRequest Request;Request.SourceId=SummonParents[P];Request.Kind=Kinds[P];Request.Damage=100;Request.Duration=60;
        Request.AttackRange=P==2?420:95;Request.AttackInterval=1;Request.bMagical=Kinds[P]==ERogueSummonKind::Ghost;
        auto* S=W.World->SpawnActor<ARogueSummon>(FVector(150,0,0),FRotator::ZeroRotator);S->Activate(Request,W.Mode,0);
        S->Target=E;S->AttackAim=FVector(0,1,0);if(P==5&&Branch==2){S->EvolutionAttackCount=2;S->AscensionPrey=E;}
        TestTrue(TEXT("Actual summon attack enters transformed delivery"),S->ReleaseAscensionAttack());
        TestTrue(TEXT("Committed attack has duration rather than instant cosmetic effect"),S->AscensionDuration>0&&E->Health==E->MaxHealth);
        W.Mode->Phase=ERoguePhase::Paused;const float Age=S->AscensionAge;S->Tick(.5f);
        TestEqual(TEXT("Summon Evolution pauses with gameplay"),S->AscensionAge,Age);W.Mode->Phase=ERoguePhase::Playing;
        for(int32 Frame=0;Frame<75;++Frame)S->TickAscension(1.f/60.f);
        TestTrue(FString::Printf(TEXT("%s branch %d causes source-owned combat damage"),*SummonParents[P].ToString(),Branch),E->Health<E->MaxHealth||E2->Health<E2->MaxHealth);
        TestEqual(TEXT("Committed transformed action completes"),S->AscensionPhase,0);
        const auto Summary=W.Mode->RunReport->GetSummary();const FName Source=URogueRunReport::SummonSource(SummonParents[P]);
        TestTrue(TEXT("Transformed damage remains attributed to the parent summon"),Summary.Damage.ContainsByPredicate([Source](const auto& Entry){return Entry.SourceId==Source&&Entry.Damage>0;}));
        const auto* DamageEntry=Summary.Damage.FindByPredicate([Source](const auto& Entry){return Entry.SourceId==Source;});
        const auto Type=RogueDamage::TypeForSource(Source,!Request.bMagical);
        const float PerHit=RogueDamage::ResolveAmount(Request.Damage*.1f,W.Hero->Stats.DamageTypeBonuses.Get(Type),E->GetResistance(Type))*(Request.Kind==ERogueSummonKind::Ghost?1.1f:1.f);
        TestTrue(FString::Printf(TEXT("%s branch %d: every delivered piece uses one tenth of one ordinary strike"),*SummonParents[P].ToString(),Branch),
            DamageEntry&&DamageEntry->Hits>0&&FMath::Abs(DamageEntry->Damage-PerHit*DamageEntry->Hits)<.02*DamageEntry->Hits);
        // A matching kind from equipment must not inherit an unrelated power's form.
        Request.SourceId=TEXT("PackwardensBond");auto* Other=W.World->SpawnActor<ARogueSummon>();Other->Activate(Request,W.Mode,1);
        TestEqual(TEXT("Same-kind summons from other sources are unchanged"),Other->GetAscensionBranch(),0);
        const FVector Old=S->AscensionOrigin,Offset(1200,-450,0);S->ApplyWorldOffset(Offset,true);
        TestTrue(TEXT("Summon captured positions rebase"),S->AscensionOrigin.Equals(Old+Offset,.01f));
        S->Deactivate();TestTrue(TEXT("Pooled summon clears transformation events"),S->AscensionEchoes.IsEmpty()&&S->AscensionTargets.IsEmpty()&&S->AscensionPhase==0);
    }
    // Status payloads are independent parent components; damage-derived bleed
    // and delayed echoes must inherit the conversion exactly once in real hits.
    for(int32 Branch=1;Branch<=2;++Branch)
    {
        W.Reset();if(!Evolve(TEXT("OssuaryArchers"),Branch))return false;
        W.Mode->BoonRanks[D->FindPower(TEXT("PowerEvolution.OssuaryArchers.BarbedArrow"))]=1;
        W.Hero->Stats.SummonDamageMultiplier=1.5f;W.Hero->Stats.bSummonAttackEcho=true;
        auto* E=W.Enemy(FVector(150,120,0));E->CollisionRadius=55.f;
        FRogueSummonRequest R;R.SourceId=TEXT("OssuaryArchers");R.Kind=ERogueSummonKind::SkeletonArcher;
        R.Damage=100.f;R.Duration=60.f;R.AttackRange=520.f;R.AttackInterval=1.f;
        R.StatusPayload.Effect=ERogueStatusEffect::Burning;R.StatusPayload.DPS=20.f;R.StatusPayload.Duration=3.f;
        auto* S=W.World->SpawnActor<ARogueSummon>(FVector(150,0,0),FRotator::ZeroRotator);S->Activate(R,W.Mode,0);
        S->Target=E;S->AttackAim=FVector(0,1,0);S->ReleaseAscensionAttack();
        TestTrue(TEXT("Owner summon scaling precedes the fractional conversion once"),FMath::IsNearlyEqual(S->AscensionCapturedDamage,15.f));
        auto Improved=R;Improved.Damage=200.f;Improved.StatusPayload.DPS=40.f;S->RefreshStats(Improved);
        for(int32 Frame=0;Frame<180;++Frame)S->TickAscension(1.f/120.f);
        const auto Summary=W.Mode->RunReport->GetSummary();
        const auto* Entry=Summary.Damage.FindByPredicate([](const auto& Damage){return Damage.SourceId==TEXT("Summon.OssuaryArchers");});
        const float PerPrimary=RogueDamage::ResolveAmount(15.f,0.f,E->GetResistance(ERogueDamageType::Physical));
        TestTrue(TEXT("Every captured Echo deals half the fractional strike without another conversion"),Entry&&Entry->Hits>0&&Entry->Hits%2==0&&
            FMath::Abs(Entry->Damage-PerPrimary*1.5*Entry->Hits/2)<.02*Entry->Hits);
        TestTrue(TEXT("Transformed archer contacts retain their independent Burning and derived Bleed"),E->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f&&E->IsBleeding());
        const float Before=E->Health;E->Tick(.25f);
        const float ExpectedDOT=.25f*(2.f*(1.f-E->GetResistance(ERogueDamageType::Fire))+15.f*.25f);
        TestTrue(TEXT("Actual status damage uses captured 10% parent DPS and already-converted bleed, not refreshed or full payloads"),FMath::IsNearlyEqual(Before-E->Health,ExpectedDOT,.02f));
        S->SetActorLocation(FVector(150,0,0));S->Target=E;S->ReleaseAscensionAttack();
        TestTrue(TEXT("The next attack picks up both improved parent components"),FMath::IsNearlyEqual(S->AscensionCapturedDamage,30.f)&&FMath::IsNearlyEqual(S->AscensionCapturedStatus.DPS,4.f));
    }
    W.Reset();if(!Evolve(TEXT("GraveCaptain"),1))return false;
    W.Mode->BoonRanks[D->FindPower(TEXT("PowerEvolution.GraveCaptain.CommandingBlow"))]=1;
    {
        auto* E=W.Enemy(FVector(150,80,0));FRogueSummonRequest R;R.SourceId=TEXT("GraveCaptain");R.Kind=ERogueSummonKind::GraveCaptain;
        R.Damage=100.f;R.Duration=60.f;R.AttackRange=135.f;R.AttackInterval=1.f;
        auto* S=W.World->SpawnActor<ARogueSummon>(FVector(150,0,0),FRotator::ZeroRotator);S->Activate(R,W.Mode,0);
        S->EvolutionAttackCount=2;S->Target=E;S->AttackAim=FVector(0,1,0);S->ReleaseAscensionAttack();
        TestTrue(TEXT("Ordinary third-strike Commanding Blow remains upstream of the conversion"),FMath::IsNearlyEqual(S->AscensionCapturedDamage,20.f));
        for(int32 Frame=0;Frame<120;++Frame)S->TickAscension(1.f/120.f);
        const auto Summary=W.Mode->RunReport->GetSummary();
        const auto* Entry=Summary.Damage.FindByPredicate([](const auto& Damage){return Damage.SourceId==TEXT("Summon.GraveCaptain");});
        const float PerHit=RogueDamage::ResolveAmount(20.f,0.f,E->GetResistance(ERogueDamageType::Physical));
        TestTrue(TEXT("All captain phases deliver the conditional parent fraction without old phase factors"),Entry&&Entry->Hits>0&&FMath::Abs(Entry->Damage-PerHit*Entry->Hits)<.02*Entry->Hits);
    }
    W.Reset();if(!Evolve(TEXT("AlphaPack"),2))return false;
    {
        auto* E=W.Enemy(FVector(150,70,0));FRogueSummonRequest R;R.SourceId=TEXT("AlphaPack");R.Kind=ERogueSummonKind::AlphaWolf;
        R.Damage=100.f;R.Duration=60.f;R.AttackRange=95.f;R.AttackInterval=1.f;
        auto* S=W.World->SpawnActor<ARogueSummon>(FVector(150,0,0),FRotator::ZeroRotator);S->Activate(R,W.Mode,0);
        S->Target=E;S->AttackAim=FVector(0,1,0);const float Before=E->Health;
        S->ReleaseAttack();S->ReleaseAttack();
        const float PerBite=RogueDamage::ResolveAmount(100.f,0.f,E->GetResistance(ERogueDamageType::Physical));
        TestTrue(TEXT("Moon Hunt retains its two ordinary full parent bites"),FMath::IsNearlyEqual(Before-E->Health,2.f*PerBite,.02f)&&S->AscensionPhase==0);
        S->ReleaseAttack();TestTrue(TEXT("Its third attack transforms into a fractional rush"),S->AscensionPhase>0&&FMath::IsNearlyEqual(S->AscensionCapturedDamage,10.f));
    }
    for(int32 Branch=1;Branch<=2;++Branch)
    {
        W.Reset();if(!Evolve(TEXT("MoonScythe"),Branch))return false;
        W.Mode->BoonRanks[D->FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
        W.Mode->BoonRanks[D->FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"))]=5;
        auto Profile=D->GetMoonScytheProfile();TestEqual(TEXT("Evolution retains repeatable Lunar Volley count"),Profile.ProjectileCount,6);
        auto* E=W.Enemy(FVector(150,130,0));auto* Blade=ARogueProjectile::SpawnMoonScythe(W.World,W.Hero->GetActorLocation());
        Blade->InitializeMoonScythe(FVector(0,1,0),Profile);
        TestEqual(TEXT("Projectile snapshots the selected branch"),Blade->GetMoonAscensionBranch(),Branch);
        W.Mode->Phase=ERoguePhase::Paused;const FVector Paused=Blade->GetActorLocation();Blade->Tick(.5f);
        TestTrue(TEXT("Moon Evolution pauses"),Blade->GetActorLocation().Equals(Paused));W.Mode->Phase=ERoguePhase::Playing;
        bool ObservedNewPhase=false,Returned=false;float PreReturnDamage=0.f;
        for(int32 Frame=0;Frame<900&&!Blade->IsActorBeingDestroyed();++Frame)
        {
            if(Frame>90)W.Hero->SetActorLocation(W.Hero->GetActorLocation()+FVector(.2f,0,0));
            Blade->Tick(1.f/60.f);ObservedNewPhase|=Blade->GetMoonAscensionPhase()>0;Returned|=Blade->IsMoonReturning();
            if(!Blade->IsMoonReturning())PreReturnDamage=FMath::Max(PreReturnDamage,E->MaxHealth-E->Health);
        }
        TestTrue(TEXT("The new Moon attack phase actually runs"),ObservedNewPhase);
        TestTrue(TEXT("Evolved crescent strikes along its real flight"),E->Health<E->MaxHealth);
        const float FractionalHit=RogueDamage::ResolveAmount(Profile.Damage*.1f,W.Hero->Stats.DamageTypeBonuses.Magic,E->GetResistance(ERogueDamageType::Magic));
        // Selene lands and begins its return in the same tick, which the sample
        // above excludes. Its strictly pre-return observation is just descent.
        // The complete landing/return ledger is checked independently below.
        if(Branch==2)TestTrue(TEXT("Selene's pre-return descent delivers exactly one fractional parent hit"),FMath::IsNearlyEqual(PreReturnDamage,FractionalHit,.1f));
        else TestTrue(TEXT("Harvest Orbit delivers additional fractional contacts before returning"),PreReturnDamage>FractionalHit*1.5f);
        TestTrue(TEXT("Learned Return Flight completes at the moving player"),Returned&&Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(W.Hero->GetActorLocation(),1.f));
    }
    // The owned tooltip and both upgrade previews must identify the selected
    // behavior without advertising an unevolved component as evolved hit damage.
    for(const auto& Definition:RoguePowerAscension::GetDefinitions())
    {
        W.Reset();if(!Evolve(Definition.ParentId,Definition.Branch))return false;
        const int32 Index=D->FindPower(Definition.ParentId);
        const FString Description=D->DescribePower(Index);
        TestTrue(TEXT("Every evolved power describes the selected branch before labeled parent values"),
            Description.StartsWith(Definition.Description)&&Description.Contains(TEXT("Base power reference (before Evolution):")));
        const auto Hover=RoguePowerTooltip::Describe(W.Mode,Definition.ParentId);
        TestTrue(TEXT("The actual hover retains the selected form and clearly labeled reference values"),Hover.SearchableText().Contains(Definition.Name)&&Hover.SearchableText().Contains(Description));
        W.Mode->BoonChoices={Index};W.Mode->BoonChoiceRarities={ERogueRarity::Rare};
        const FString Choice=D->DescribeChoiceEffect(0);
        TestTrue(TEXT("Current and next rank previews both identify base reference values"),
            Choice.Contains(TEXT("Now: Base power reference (before Evolution):"))&&Choice.Contains(TEXT("Next: Base power reference (before Evolution):")));
        TestFalse(TEXT("Evolved descriptions no longer promise old amplified cast budgets or pulse decay"),
            Definition.Description.Contains(TEXT("shares increased cast damage"))||Definition.Description.Contains(TEXT("35% less damage during"))||Definition.Description.Contains(TEXT("full charge damage")));
    }
    W.Reset();TestEqual(TEXT("Evolution state does not survive a new run"),D->GetAscensionBranch(TEXT("MoonScythe")),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOverdriveCompanionTest,"ProjectRogue.Evolutions.SeekingMoonAndCompanionInheritance",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueOverdriveCompanionTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;RogueAscensionCompanionTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    const auto Give=[&](FName Id,int32 Rank=1){const int32 Index=D->FindPower(Id);if(Index!=INDEX_NONE)W.Mode->BoonRanks[Index]=Rank;};
    const auto Evolve=[&](FName Parent,int32 Branch)
    {
        Give(Parent);if(!Branch)return true;
        D->EvolutionImprovements.Add(Parent,3);D->DivineSparkCount=1;W.Mode->Phase=ERoguePhase::Paused;W.Mode->bRunOverviewOpen=true;
        const auto Choices=RoguePowerAscension::ForParent(Parent);const bool Ok=D->TryAscend(Choices[Branch-1]->Id);
        W.Mode->Phase=ERoguePhase::Playing;W.Mode->bRunOverviewOpen=false;return Ok;
    };
    for(int32 Branch=0;Branch<=2;++Branch)
    {
        W.Reset();TestTrue(TEXT("Seeking fixture evolves through the actual route"),Evolve(TEXT("MoonScythe"),Branch));
        auto Profile=D->GetMoonScytheProfile();Profile.bReturnToPlayer=true;Profile.TravelRange=600.f;Profile.Radius=34.f;
        TArray<ARogueEnemy*> Enemies;
        for(int32 I=0;I<3;++I)Enemies.Add(W.Enemy(W.Hero->GetActorLocation()+FVector((I-1)*65.f,300.f,0)));
        TArray<ARogueProjectile*> Volley;
        for(int32 I=0;I<3;++I){auto* B=ARogueProjectile::SpawnMoonScythe(W.World,W.Hero->GetActorLocation());B->InitializeMoonScythe(FVector(0,1,0),Profile,I,3);Volley.Add(B);}
        ARogueProjectile::AssignMoonVolleyTargets(MakeArrayView(Volley),FVector(0,1,0));
        TSet<ARogueEnemy*> Assigned;for(auto* B:Volley)Assigned.Add(B->MoonTarget.Get());
        TestEqual(TEXT("Three living targets receive three independent reservations"),Assigned.Num(),3);
        auto* Lost=Volley[0]->MoonTarget.Get();Lost->bDead=true;
        auto* Replacement=W.Enemy(Lost->GetActorLocation()+FVector(20,35,0));
        Volley[0]->Tick(1.f/60.f);
        TestTrue(TEXT("Dead target immediately reacquires a living unreserved enemy"),Volley[0]->MoonTarget.IsValid()&&Volley[0]->MoonTarget.Get()!=Lost&&!Volley[0]->MoonTarget->bDead);
        bool Returned=false;
        for(int32 Frame=0;Frame<600;++Frame)
        {
            // Moving targets and a moving owner exercise both independent paths.
            if(Frame<35)for(auto* Enemy:Enemies)if(!Enemy->bDead)Enemy->SetActorLocation(Enemy->GetActorLocation()+FVector(.6f,0,0));
            W.Hero->SetActorLocation(W.Hero->GetActorLocation()+FVector(.12f,0,0));
            for(auto* B:Volley)if(!B->IsActorBeingDestroyed())
            {B->Tick(1.f/60.f);Returned|=B->bMoonReturning;}
        }
        for(auto* B:Volley)TestTrue(TEXT("Homing cannot strand a crescent or prolong its finite return"),B->IsActorBeingDestroyed());
        TestTrue(TEXT("All branches preserve learned Return Flight"),Returned);
        TestTrue(TEXT("The moving-target volley deals real damage"),Replacement->Health<Replacement->MaxHealth||Enemies[0]->Health<Enemies[0]->MaxHealth||Enemies[2]->Health<Enemies[2]->MaxHealth);
    }
    for(int32 Branch=0;Branch<=2;++Branch)
    {
        W.Reset();Evolve(TEXT("MoonScythe"),Branch);auto* Enemy=W.Enemy(W.Hero->GetActorLocation()+FVector(0,320,0));
        auto Profile=D->GetMoonScytheProfile();TArray<ARogueProjectile*> Volley;
        for(int32 I=0;I<6;++I){auto* B=ARogueProjectile::SpawnMoonScythe(W.World,W.Hero->GetActorLocation());B->InitializeMoonScythe(FVector(0,1,0),Profile,I,6);Volley.Add(B);}
        ARogueProjectile::AssignMoonVolleyTargets(MakeArrayView(Volley),FVector(0,1,0));TSet<int32> Lanes;TSet<int32> Locations;
        for(auto* B:Volley){TestTrue(TEXT("Scarce targets keep every learned blade"),B->MoonTarget.Get()==Enemy);Lanes.Add(FMath::RoundToInt(B->MoonApproachLane*2));B->Tick(.15f);Locations.Add(FMath::RoundToInt(B->GetActorLocation().X*10));}
        TestEqual(TEXT("Shared target receives six distinct approach lanes"),Lanes.Num(),6);
        TestTrue(TEXT("Approach lanes produce visibly different actual trajectories"),Locations.Num()>=4);
    }
    const auto SeleneProfile=[&]()
    {
        auto Profile=D->GetMoonScytheProfile();Profile.Damage=100.f;Profile.Radius=34.f;
        Profile.TravelRange=600.f;Profile.Speed=420.f;Profile.bReturnToPlayer=true;return Profile;
    };
    const auto SeleneVolley=[&](const FRogueMoonScytheProfile& Profile,int32 Count)
    {
        TArray<ARogueProjectile*> Volley;
        for(int32 I=0;I<Count;++I)
        {
            auto* Blade=ARogueProjectile::SpawnMoonScythe(W.World,W.Hero->GetActorLocation());
            Blade->InitializeMoonScythe(FVector(0,1,0),Profile,I,Count);Volley.Add(Blade);
        }
        ARogueProjectile::AssignMoonVolleyTargets(MakeArrayView(Volley),FVector(0,1,0));return Volley;
    };

    // Distinct enemy identities can still waste all the landing areas on one
    // pack. The farther packs are reachable and deserve independent landings.
    W.Reset();if(!Evolve(TEXT("MoonScythe"),2))return false;
    const FVector SeleneOrigin=W.Hero->GetActorLocation();
    auto* Close=W.Enemy(SeleneOrigin+FVector(0,220,0));W.Enemy(SeleneOrigin+FVector(12,230,0));
    auto* LeftPack=W.Enemy(SeleneOrigin+FVector(-180,330,0));auto* RightPack=W.Enemy(SeleneOrigin+FVector(180,330,0));
    auto Distributed=SeleneVolley(SeleneProfile(),3);TSet<ARogueEnemy*> LandingTargets;
    for(auto* Blade:Distributed)LandingTargets.Add(Blade->MoonTarget.Get());
    TestEqual(TEXT("Landing distribution retains every acquired crescent"),Distributed.Num(),3);
    TestTrue(TEXT("Selene covers both separated packs instead of reserving adjacent enemies in one landing"),
        LandingTargets.Contains(Close)&&LandingTargets.Contains(LeftPack)&&LandingTargets.Contains(RightPack));
    for(int32 I=0;I<Distributed.Num();++I)for(int32 J=I+1;J<Distributed.Num();++J)
        TestTrue(TEXT("Available separated packs receive nonoverlapping landing footprints"),
            FVector::Dist2D(Distributed[I]->MoonAscensionDestination,Distributed[J]->MoonAscensionDestination)>=
            (Distributed[I]->Radius+Distributed[J]->Radius)*2.f);
    for(int32 Frame=0;Frame<240;++Frame)for(auto* Blade:Distributed)if(!Blade->IsActorBeingDestroyed())Blade->Tick(1.f/60.f);
    TestTrue(TEXT("Separated reservations deliver real damage to all three packs"),
        Close->Health<Close->MaxHealth&&LeftPack->Health<LeftPack->MaxHealth&&RightPack->Health<RightPack->MaxHealth);
    for(auto* Blade:Distributed)TestTrue(TEXT("Distributed landing and recovery remain finite"),Blade->IsActorBeingDestroyed());

    W.Reset();if(!Evolve(TEXT("MoonScythe"),2))return false;
    auto* LostLanding=W.Enemy(W.Hero->GetActorLocation()+FVector(0,260,0));
    auto* ReplacementLanding=W.Enemy(W.Hero->GetActorLocation()+FVector(120,370,0));
    auto* Committing=SeleneVolley(SeleneProfile(),1)[0];
    const float CommitTime=.65f*420.f/Committing->MoonOutboundSpeed*Committing->MoonPhaseTempo;
    Committing->Tick(CommitTime-.001f);
    TestTrue(TEXT("Late target death fixture stops in the final hold step"),Committing->MoonAscensionPhase==3&&Committing->MoonTarget.Get()==LostLanding);
    LostLanding->bDead=true;Committing->Tick(.002f);
    TestTrue(TEXT("A target lost at the hold boundary is replaced before descent commits"),
        Committing->MoonAscensionPhase==4&&Committing->MoonTarget.Get()==ReplacementLanding&&
        Committing->MoonAscensionDestination.Equals(ReplacementLanding->GetActorLocation(),.01f));
    const FVector CommittedLanding=Committing->MoonAscensionDestination;
    ReplacementLanding->SetActorLocation(ReplacementLanding->GetActorLocation()+FVector(100,0,0));Committing->Tick(.03f);
    TestTrue(TEXT("A committed landing does not chase a moving target"),Committing->MoonAscensionDestination.Equals(CommittedLanding,.01f));
    ReplacementLanding->bDead=true;W.Enemy(W.Hero->GetActorLocation()+FVector(-100,350,0));Committing->Tick(.03f);
    TestTrue(TEXT("A committed landing stays fixed even if its victim dies"),Committing->MoonAscensionDestination.Equals(CommittedLanding,.01f));
    Committing->Tick(4.f);TestTrue(TEXT("Losing the committed target cannot prolong Selene's return"),Committing->IsActorBeingDestroyed());

    W.Reset();if(!Evolve(TEXT("MoonScythe"),2))return false;
    auto* PhaseVictim=W.Enemy(W.Hero->GetActorLocation()+FVector(0,300,0));W.Mode->Enemies.Add(PhaseVictim);
    auto* Returning=SeleneVolley(SeleneProfile(),1)[0];
    for(int32 Frame=0;Frame<120&&!Returning->IsMoonReturning()&&!Returning->IsActorBeingDestroyed();++Frame)Returning->Tick(1.f/60.f);
    TestTrue(TEXT("Selene enters the learned return after one descent and one landing"),Returning->IsMoonReturning());
    TestTrue(TEXT("Selene's return keeps half the fractional root damage"),FMath::IsNearlyEqual(Returning->Damage,5.f));
    W.Hero->SetActorLocation(W.Hero->GetActorLocation()+FVector(-80,0,0));Returning->Tick(3.f);
    TestTrue(TEXT("Selene's finite return catches the owner's changed position"),
        Returning->IsActorBeingDestroyed()&&Returning->GetActorLocation().Equals(W.Hero->GetActorLocation(),.01f));
    const float ExpectedPhaseDamage=RogueDamage::ResolveAmount(100.f*.25f,W.Hero->Stats.DamageTypeBonuses.Magic,PhaseVictim->GetResistance(ERogueDamageType::Magic),0.f);
    TestTrue(TEXT("Descent and landing each deal one tenth; learned return deals half of one tenth"),
        FMath::IsNearlyEqual(PhaseVictim->MaxHealth-PhaseVictim->Health,ExpectedPhaseDamage,.1f));
    const auto PhaseSummary=W.Mode->RunReport->GetSummary();
    const auto* PhaseSource=PhaseSummary.Damage.FindByPredicate([](const FRogueDamageEntry& Entry){return Entry.SourceId==TEXT("Power.MoonScythe");});
    TestTrue(TEXT("Duplicate registry entries and repeated sweeps cannot add a fourth Selene hit"),PhaseSource&&PhaseSource->Hits==3);

    double PartitionDamage=-1.;int64 PartitionHits=-1;
    for(int32 Partition=0;Partition<2;++Partition)
    {
        W.Reset();if(!Evolve(TEXT("MoonScythe"),2))return false;
        W.Enemy(W.Hero->GetActorLocation()+FVector(0,300,0));W.Enemy(W.Hero->GetActorLocation()+FVector(45,315,0));
        auto* Blade=SeleneVolley(SeleneProfile(),1)[0];
        if(!Partition)Blade->Tick(4.f);
        else for(int32 Frame=0;Frame<480&&!Blade->IsActorBeingDestroyed();++Frame)Blade->Tick(1.f/120.f);
        const auto Summary=W.Mode->RunReport->GetSummary();
        const auto* Source=Summary.Damage.FindByPredicate([](const FRogueDamageEntry& Entry){return Entry.SourceId==TEXT("Power.MoonScythe");});
        if(!TestTrue(TEXT("Frame partition fixture produces source-owned damage and finishes"),Source&&Blade->IsActorBeingDestroyed()))return false;
        if(!Partition){PartitionDamage=Source->Damage;PartitionHits=Source->Hits;}
        else
        {
            TestTrue(TEXT("Long and short frames conserve Selene damage"),FMath::IsNearlyEqual(Source->Damage,PartitionDamage,.1));
            TestEqual(TEXT("Long and short frames preserve Selene's finite contact count"),int64(Source->Hits),PartitionHits);
        }
    }
    const FName Parents[]={TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),TEXT("SoulHarvest"),TEXT("AlphaPack")};
    const ERogueSummonKind Kinds[]={ERogueSummonKind::SkeletonWarrior,ERogueSummonKind::Ghost,ERogueSummonKind::SkeletonArcher,ERogueSummonKind::GraveCaptain,ERogueSummonKind::Ghost,ERogueSummonKind::AlphaWolf};
    for(int32 P=0;P<6;++P)for(int32 Branch=1;Branch<=2;++Branch)
    {
        W.Reset();Evolve(Parents[P],Branch);auto* Enemy=W.Enemy(FVector(150,100,0));Enemy->CollisionRadius=55.f;
        FRogueSummonRequest Request;Request.SourceId=Parents[P];Request.Kind=Kinds[P];Request.Damage=100;Request.Duration=60;
        Request.AttackRange=P==2?520:P==3?135:P==5?95:P==1?100:85;Request.AttackInterval=1.f;Request.bMagical=Kinds[P]==ERogueSummonKind::Ghost;
        auto* S=W.World->SpawnActor<ARogueSummon>(FVector(150,0,0),FRotator::ZeroRotator);S->Activate(Request,W.Mode,0);
        const auto Attack=[&]()
        {
            S->SetActorLocation(FVector(150,0,0));S->Target=Enemy;S->AttackAim=FVector(0,1,0);if(P==5&&Branch==2){S->EvolutionAttackCount=2;S->AscensionPrey=Enemy;}
            S->ReleaseAscensionAttack();
        };
        Attack();const float OldDuration=S->AscensionDuration;S->TickAscension(OldDuration*.25f);
        const float Fraction=S->AscensionAge/S->AscensionDuration,OldDamage=S->AscensionCapturedDamage,OldCoverage=S->AscensionCoverage();
        auto Improved=Request;Improved.Damage*=2;Improved.AttackInterval*=.4f;Improved.AttackRange*=1.4f;Improved.Duration*=1.5f;
        S->WindupRemaining=.2f;
        S->RefreshStats(Improved);
        TestTrue(TEXT("A pending authored release keeps its phase fraction when cadence improves"),FMath::IsNearlyEqual(S->WindupRemaining,.2f*Improved.AttackInterval/Request.AttackInterval,.00001f));
        TestTrue(TEXT("A live upgrade preserves phase progress while accelerating the action"),FMath::IsNearlyEqual(S->AscensionAge/S->AscensionDuration,Fraction)&&S->AscensionDuration<OldDuration*.5f);
        TestTrue(TEXT("Committed attack damage stays captured while live reach improves"),FMath::IsNearlyEqual(S->AscensionCapturedDamage,OldDamage)&&S->AscensionCoverage()>OldCoverage*1.3f);
        TestTrue(TEXT("Duration improvements retain the summon for longer"),S->Remaining>Request.Duration*1.4f);
        for(int32 Frame=0;Frame<120&&S->AscensionPhase;++Frame)S->TickAscension(1.f/120.f);
        const float ActualDamage=Enemy->MaxHealth-Enemy->Health;
        TestTrue(FString::Printf(TEXT("%s branch %d delivers multiple fractional evolved attacks (%.1f)"),*Parents[P].ToString(),Branch,ActualDamage),ActualDamage>Request.Damage*.16f);
        Attack();TestTrue(TEXT("The next committed attack inherits the upgraded parent exactly once"),FMath::IsNearlyEqual(S->AscensionCapturedDamage,Improved.Damage*.1f));
        S->Deactivate();TestTrue(TEXT("Pool reset clears all individual piece hit ledgers"),S->AscensionPieceHits.IsEmpty()&&S->AscensionTargetActors.IsEmpty()&&S->AscensionPiecePositions.IsEmpty());
        // The same stats supplied before activation produce the same final profile.
        S->Activate(Improved,W.Mode,0);TestTrue(TEXT("Upgrades acquired before Evolution have the same final attack stats"),FMath::IsNearlyEqual(S->Spec.Damage,Improved.Damage)&&FMath::IsNearlyEqual(S->Spec.AttackInterval,Improved.AttackInterval)&&FMath::IsNearlyEqual(S->Spec.AttackRange,Improved.AttackRange));
    }
    // Production burst inheritance: create a spirit through the actual soul
    // clock/spend path, buy upgrades, then let the director refresh that same
    // actor. No manually improved request can conceal a broken source refresh.
    // Breadth is a mastery specialization, so earn its real prior-run receipt
    // instead of bypassing the ownership, run-level or mastery purchase gates.
    FRogueQuestRunSnapshot MasteryRun;MasteryRun.RunId=FGuid::NewGuid();
    MasteryRun.MapId=TEXT("ShoresOfStyx");MasteryRun.CharacterId=RogueQuests::CategoryCharacter(1);
    MasteryRun.bFinished=true;MasteryRun.bHasMasteryTelemetry=true;
    MasteryRun.Set(ERogueQuestMetric::SurvivalSeconds,300);MasteryRun.Set(ERogueQuestMetric::DifficultyRanks,5);
    MasteryRun.Set(ERogueQuestMetric::Damage,250000);
    MasteryRun.SourceDamage.Add({URogueRunReport::SummonSource(TEXT("SoulHarvest")),250000});
    TestTrue(TEXT("A qualified prior run earns the Soul Harvest mastery prerequisite"),W.Mode->Progression->RecordQuestProgress(MasteryRun));
    TestTrue(TEXT("Soul Harvest Mastery II is actually completed"),RogueQuests::IsCompleted(W.Mode->Progression->GetQuestState(),RogueQuests::MasteryQuestId(TEXT("SoulHarvest"),2)));
    for(int32 Branch=0;Branch<=2;++Branch)
    {
        W.Reset();Evolve(TEXT("SoulHarvest"),Branch);Give(TEXT("SoulHarvest"),2);W.Mode->Level=8;D->Souls=4;D->Tick(0.f);
        ARogueSummon* Spirit=nullptr;
        for(ARogueSummon* Ally:W.Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==TEXT("SoulHarvest")){Spirit=Ally;break;}
        if(!TestNotNull(TEXT("Actual soul expenditure creates the temporary spirit"),Spirit))return false;
        const float OldDamage=Spirit->Spec.Damage,OldInterval=Spirit->Spec.AttackInterval;
        const float OldDuration=Spirit->Spec.Duration,OldRange=Spirit->Spec.AttackRange;
        FRogueSummonRequest Passive;Passive.SourceId=TEXT("PassiveBoundShades");Passive.Kind=ERogueSummonKind::Ghost;Passive.Damage=11.f;Passive.Duration=60.f;
        W.Mode->Summons->SummonBurst(Passive,1);
        const auto Buy=[&](FName Id)
        {
            D->GenerateChoices(ERogueChoiceSource::LevelUp);W.Mode->Phase=ERoguePhase::ChoosingBoon;
            W.Mode->BoonChoices={D->FindPower(Id)};W.Mode->BoonChoiceRarities={ERogueRarity::Common};
            const bool Acquired=D->AcquireChoice(0);W.Mode->Phase=ERoguePhase::Playing;return Acquired;
        };
        TestTrue(TEXT("Purchase Soul Harvest Strength through the real choice path"),Buy(TEXT("PowerUpgrade.SoulHarvest.Strength")));
        TestTrue(TEXT("Purchase Soul Harvest Breadth through the real choice path"),Buy(TEXT("PowerReach.SoulHarvest")));
        W.Mode->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
        const auto Current=RogueSoulHarvest::Request(D,W.Mode);
        TestTrue(TEXT("The same pre-purchase spirit inherits new power damage"),Spirit->IsActive()&&Spirit->Spec.Damage>OldDamage&&FMath::IsNearlyEqual(Spirit->Spec.Damage,Current.Damage*W.Hero->Stats.SummonDamageMultiplier,.001f));
        TestTrue(TEXT("The same pre-purchase spirit inherits faster cadence"),Spirit->Spec.AttackInterval<OldInterval&&FMath::IsNearlyEqual(Spirit->Spec.AttackInterval,Current.AttackInterval/W.Hero->Stats.SummonAttackSpeedMultiplier,.0001f));
        TestTrue(TEXT("The same spirit inherits breadth lifetime and reach"),Spirit->Spec.Duration>OldDuration&&Spirit->Spec.AttackRange>OldRange);
        const float Once=Spirit->Spec.Damage,OnceRate=Spirit->Spec.AttackInterval;
        W.Mode->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
        TestTrue(TEXT("Repeated source refresh never applies power scaling twice"),FMath::IsNearlyEqual(Spirit->Spec.Damage,Once,.001f)&&FMath::IsNearlyEqual(Spirit->Spec.AttackInterval,OnceRate,.0001f));
        for(ARogueSummon* Ally:W.Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==TEXT("PassiveBoundShades"))
        {TestTrue(TEXT("Unrelated burst retains its own unscaled source request"),FMath::IsNearlyEqual(Ally->GetBaseRequest().Damage,Passive.Damage)&&FMath::IsNearlyEqual(Ally->GetBaseRequest().AttackInterval,Passive.AttackInterval));TestEqual(TEXT("Same-kind passive spirit never receives Soul Harvest Evolution"),Ally->GetAscensionBranch(),0);}
    }
    W.Reset();Give(TEXT("MoonScythe"));D->StartRunChoices();
    const auto Before=D->GetMoonScytheProfile();D->GenerateChoices(ERogueChoiceSource::LevelUp);
    W.Mode->Phase=ERoguePhase::ChoosingBoon;W.Mode->BoonChoices={D->FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"))};W.Mode->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("Actual Lunar Volley purchase succeeds"),D->AcquireChoice(0));const auto After=D->GetMoonScytheProfile();
    TestTrue(TEXT("A repeatable count purchase also accelerates the actual interval"),After.ProjectileCount==Before.ProjectileCount+1&&After.Cooldown<Before.Cooldown);
    TestTrue(TEXT("Lunar Volley keeps its explicit per-blade damage tradeoff"),FMath::IsNearlyEqual(After.Damage,Before.Damage*.7f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHoundAscensionRecoveryTest,"ProjectRogue.Evolutions.HoundTransitionPauseAndPursuitRecovery",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHoundAscensionRecoveryTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;RogueAscensionCompanionTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    for(int32 Branch=1;Branch<=2;++Branch)
    {
        W.Reset();
        W.Mode->BoonRanks[D->FindPower(TEXT("AlphaPack"))]=1;
        FRogueSummonRequest R;R.SourceId=TEXT("AlphaPack");R.Kind=ERogueSummonKind::AlphaWolf;
        R.Damage=100.f;R.Duration=60.f;R.AttackRange=95.f;R.AttackInterval=1.f;R.MoveSpeed=470.f;
        auto* S=W.World->SpawnActor<ARogueSummon>(FVector(150,0,0),FRotator::ZeroRotator);S->Activate(R,W.Mode,0);
        auto* Lost=W.Enemy(FVector(150,250,0));Lost->bDead=true;
        auto* Next=W.Enemy(FVector(150,280,0));S->Target=Lost;
        S->Route={S->GetActorLocation()};S->RouteRemaining=S->TargetRemaining=S->RejectRemaining=99.f;
        S->UnreachableTarget=Next;S->AttackRemaining=.7f;
        D->EvolutionImprovements.Add(TEXT("AlphaPack"),3);D->DivineSparkCount=1;
        W.Mode->bRunOverviewOpen=true;W.Mode->Phase=ERoguePhase::Paused;
        TestTrue(TEXT("Existing hound evolves through the selection transaction"),D->TryAscend(RoguePowerAscension::ForParent(TEXT("AlphaPack"))[Branch-1]->Id));
        W.Mode->ToggleRunOverview();
        // Legacy manual setup above does not set OverviewReturnPhase.
        W.Mode->Phase=ERoguePhase::Playing;
        W.Mode->Summons->TickComponent(0.f,LEVELTICK_All,nullptr);
        const FVector Before=S->GetActorLocation();S->Tick(1.f/30.f);
        TestTrue(TEXT("First resumed frame discards stale dead/rejected prey and approaches while recharging"),
            S->Target.Get()==Next&&FVector::Dist2D(Before,S->GetActorLocation())>1.f&&S->KnownAscensionBranch==Branch);
        TestTrue(TEXT("Transition preserves attack cooldown instead of granting a free attack"),S->AttackRemaining>.6f&&S->AscensionPhase==0);
        if(Branch==2)
        {
            S->SetActorLocation(FVector(150,0,0));S->Target=Next;S->AttackRemaining=0.f;S->EvolutionAttackCount=0;
            S->Tick(1.f/30.f);
            TestTrue(TEXT("Ordinary Moon Hunt bite approaches rather than missing at distant rush range"),S->WindupRemaining<=0.f&&S->GetActorLocation().Y>0.f);
            S->EvolutionAttackCount=2;
        }
        S->Target=Next;S->AttackAim=FVector(0,1,0);S->WindupRemaining=0.f;
        TestTrue(TEXT("Ready pounce starts its real committed motion"),S->ReleaseAscensionAttack());
        S->Tick(.08f);const float Age=S->AscensionAge;const FVector Paused=S->GetActorLocation();
        for(int32 Repeat=0;Repeat<4;++Repeat)
        {
            W.Mode->Phase=ERoguePhase::Paused;S->Tick(.8f);
            TestTrue(TEXT("Repeated menu pauses preserve pounce state and position"),S->AscensionAge==Age&&S->GetActorLocation().Equals(Paused));
            W.Mode->Phase=ERoguePhase::Playing;
        }
        Next->bDead=true;auto* Replacement=W.Enemy(FVector(220,280,0));
        for(int32 Frame=0;Frame<40&&S->AscensionPhase;++Frame)S->Tick(1.f/60.f);
        TestEqual(TEXT("Lost-target pounce finishes without requiring target movement"),S->AscensionPhase,0);
        S->Tick(1.f/60.f);
        TestTrue(TEXT("Landing reacquires living prey without waiting on old target timers"),S->Target.Get()==Replacement);
        TestTrue(TEXT("Hound retains its expected fractional damage"),FMath::IsNearlyEqual(S->AscensionCapturedDamage,10.f));
    }
    return true;
}
#endif
