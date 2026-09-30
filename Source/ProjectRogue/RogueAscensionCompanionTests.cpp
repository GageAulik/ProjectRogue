#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerAscension.h"
#include "RogueDivinity.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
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
        // A matching kind from equipment must not inherit an unrelated power's form.
        Request.SourceId=TEXT("PackwardensBond");auto* Other=W.World->SpawnActor<ARogueSummon>();Other->Activate(Request,W.Mode,1);
        TestEqual(TEXT("Same-kind summons from other sources are unchanged"),Other->GetAscensionBranch(),0);
        const FVector Old=S->AscensionOrigin,Offset(1200,-450,0);S->ApplyWorldOffset(Offset,true);
        TestTrue(TEXT("Summon captured positions rebase"),S->AscensionOrigin.Equals(Old+Offset,.01f));
        S->Deactivate();TestTrue(TEXT("Pooled summon clears transformation events"),S->AscensionEchoes.IsEmpty()&&S->AscensionTargets.IsEmpty()&&S->AscensionPhase==0);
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
        // The orbit can hit during leftover time in the outbound-to-orbit tick.
        // Compare accumulated pre-return damage, not the phase before that tick.
        // This target's 10% Magic resistance still leaves 1.44D from either new form.
        TestTrue(FString::Printf(TEXT("Moon branch %d delivers its new phase before returning (%.3f damage from %.3f base)"),Branch,PreReturnDamage,Profile.Damage),PreReturnDamage>Profile.Damage*1.3f);
        TestTrue(TEXT("Learned Return Flight completes at the moving player"),Returned&&Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(W.Hero->GetActorLocation(),1.f));
    }
    W.Reset();TestEqual(TEXT("Evolution state does not survive a new run"),D->GetAscensionBranch(TEXT("MoonScythe")),0);
    return true;
}
#endif
