#if WITH_DEV_AUTOMATION_TESTS
#include "RogueVFX.h"
#include "RogueArtSpriteComponent.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueDivinity.h"
#include "RogueSpriteComponent.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueBuildIdentityVisualTest,"ProjectRogue.Refinement.NamedBuildVisualsPreserveCombatAndWarnings",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueBuildIdentityVisualTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Game=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();Game->Hero=Hero;
    auto* Profile=URogueProgression::CreateTransientProfile(GI);Game->Progression=Profile;
    Profile->SelectCharacter(TEXT("StyxWolf"));FRandomStream Random(7433);
    const int32 Sword=Profile->Inventory.Add(Profile->GenerateNamedItem(Random,1,TEXT("Earthsplitter")));
    TestTrue(TEXT("Fixture equips the real Earthsplitter"),Profile->EquipItem(Sword,0));Game->StartRun();
    for(TActorIterator<ARogueArena> It(World);It;++It)It->SetSanctuary(true);
    Hero->SetActorLocation(FVector::ZeroVector);Hero->SetManualAim(true,FVector(1000,0,0));Hero->Stats.CritChance=0.f;
    const FVector TargetPosition(100,0,0);auto* Target=Game->SpawnEnemy(0,&TargetPosition);Target->Health=Target->MaxHealth=1000.f;
    const float Damage=Hero->GetCombatStats().Damage,Reach=Hero->GetCurrentMeleeProfile().Reach;
    auto* V=ARogueVFXSystem::Get(Game);V->Reset();
    TestNotNull(TEXT("Original Earthsplitter fracture sheet is imported"),ARogueVFXSystem::EarthsplitterTexture());
    for(int32 Step=0;Step<120&&Hero->GetReleasedMeleeStrikeCount()==0;++Step)Hero->Tick(1.f/60.f);
    V->Tick(.01f);int32 Cracks=0;
    for(const auto& S:V->GetActiveSprites())if(S.VisualId==TEXT("Earthsplitter"))
    {
        ++Cracks;TestTrue(TEXT("Fractures are grounded with a committed heading"),S.Facing==ERogueVFXFacing::Ground&&S.Rotation.GetAxisZ().Equals(FVector::UpVector,.001));
        const FVector Root=S.Position-S.Rotation.GetAxisX()*S.Size.X*.5;
        TestTrue(TEXT("Growing fracture frames stay anchored at the real sword origin"),FVector::DistSquared2D(Root,Hero->GetActorLocation())<.01);
        TestTrue(TEXT("Early fracture does not extend beyond the actual reach"),S.Size.X>0.f&&S.Size.X<=Reach+.01f);
    }
    TestEqual(TEXT("One real melee release emits five fissures, independent of victim count"),Cracks,5);
    TestTrue(TEXT("Named feedback keeps the same full attack damage"),FMath::IsNearlyEqual(Target->Health,1000.f-Damage,.01f));
    const float HealthAfter=Target->Health;V->Tick(.24f);
    for(const auto& S:V->GetActiveSprites())if(S.VisualId==TEXT("Earthsplitter"))
    {
        TestEqual(TEXT("Measured fracture atlas advances to its full-length frame"),S.Frame,2);
        TestTrue(TEXT("Full crack reaches the measured attack length"),FMath::IsNearlyEqual(float(S.Size.X),Reach,.1f));
    }
    TestEqual(TEXT("Ground crack animation never adds damage or repeated hits"),Target->Health,HealthAfter);
    auto* Warning=ARogueWarningSigil::Spawn(World,TargetPosition,150.f,3.f,FLinearColor::Red);
    TestNotNull(TEXT("A real hostile warning shares the scene"),Warning);
    for(int32 Index=0;Index<V->Effects.Num();++Index)if(V->Effects[Index].bActive)
        TestTrue(TEXT("Friendly build art stays translucent and below hostile warning priority"),V->Effects[Index].Opacity<=.82f&&V->Sprites[Index]->GetArtTint().A<1.f&&V->Sprites[Index]->TranslucencySortPriority<90);
    const auto BeforePause=V->GetActiveSprites();Game->Phase=ERoguePhase::Paused;V->Tick(2.f);
    const auto AfterPause=V->GetActiveSprites();TestEqual(TEXT("Pause retains fracture layers"),AfterPause.Num(),BeforePause.Num());
    for(int32 Index=0;Index<FMath::Min(BeforePause.Num(),AfterPause.Num());++Index)TestEqual(TEXT("Pause freezes fracture frames"),AfterPause[Index].Frame,BeforePause[Index].Frame);
    Game->Phase=ERoguePhase::Playing;const FVector Offset(-32768,32768,0);Hero->ApplyWorldOffset(Offset,true);V->ApplyWorldOffset(Offset,true);V->Tick(0.f);
    const auto Shifted=V->GetActiveSprites();for(int32 Index=0;Index<FMath::Min(Shifted.Num(),BeforePause.Num());++Index)
        TestTrue(TEXT("Fractures retain their ground positions across rebasing"),Shifted[Index].Position.Equals(BeforePause[Index].Position+Offset,.01));
    V->Reset();TestTrue(TEXT("Clearing named effects does not remove hostile warnings"),IsValid(Warning)&&!Warning->IsActorBeingDestroyed());
    // A real streamed column must shorten the centre fracture, without turning
    // the visual into an extra damage source or letting it cross the column.
    ARogueArena* Terrain=nullptr;
    for(TActorIterator<ARogueArena> It(World);It;++It){Terrain=*It;Terrain->SetSanctuary(false);Terrain->RefreshStreaming(FVector::ZeroVector,true);}
    FVector Blocked=FVector::ZeroVector;bool FoundBlocker=false;
    for(int32 Y=60;Terrain&&Y<1476&&!FoundBlocker;Y+=18)for(int32 X=60;X<1476;X+=18)
    {
        const FVector Point(X,Y,0);
        if(!ARogueArena::ResolveMovement(Point,Point,1.f,Hero).Equals(Point,.1f)){Blocked=Point;FoundBlocker=true;break;}
    }
    if(TestTrue(TEXT("Named visual fixture locates a real streamed terrain column"),FoundBlocker))
    {
        const FVector Start=Blocked-FVector(105,0,0);Hero->SetActorLocation(Start);
        ARogueVFXSystem::EarthsplitterStrike(Hero,Start,FVector::ForwardVector,230.f,65.f,false);V->Tick(.25f);
        bool FoundCentre=false;
        for(const auto& S:V->GetActiveSprites())if(S.VisualId==TEXT("Earthsplitter")&&S.Rotation.GetAxisX().Equals(FVector::ForwardVector,.001))
        {
            FoundCentre=true;
            TestTrue(TEXT("The visible centre fracture ends before the real column"),S.Size.X>20.f&&S.Size.X<140.f);
            TestTrue(TEXT("Terrain-trimmed animation keeps its original attack anchor"),(S.Position-S.Rotation.GetAxisX()*S.Size.X*.5).Equals(Start+FVector(0,0,6),.01));
        }
        TestTrue(TEXT("An unobscured leading fracture remains visible before the obstruction"),FoundCentre);
        TestEqual(TEXT("Terrain feedback cannot add combat damage"),Target->Health,HealthAfter);
    }
    Game->EndRun(false);Game->ReturnToPreparation();Game->StartRun();
    for(TActorIterator<ARogueArena> It(World);It;++It)It->SetSanctuary(true);
    const auto Give=[&](FName Id,int32 Rank){const int32 Index=URogueDivinity::FindPower(Id);Game->BoonRanks[Index]=Rank;Game->BoonRarities[Index]=ERogueRarity::Common;};
    Give(TEXT("AlphaPack"),3);Give(TEXT("AsphodelLegion"),1);Hero->RefreshStats();
    Game->Divinity->Tick(.01f);Game->Summons->TickComponent(.8f,LEVELTICK_All,nullptr);
    auto Snapshot=Game->Summons->GetSnapshot();TestTrue(TEXT("Ordinary mixed army keeps four wolves and two warriors"),Snapshot.Wolves==4&&Snapshot.Warriors==2);
    ARogueSummon* Leader=nullptr;
    for(ARogueSummon* Ally:Game->Summons->GetPool())if(Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf)
    {
        TestFalse(TEXT("Ordinary wolves have no bonded item markings"),Ally->IsPackwardenBound()||Ally->BondMark->IsVisible());
        if(Ally->IsPackLeader())Leader=Ally;
    }
    if(!TestNotNull(TEXT("The actual original Alpha leader exists"),Leader))return false;
    Leader->ReceiveDamage(10.f);const float Fraction=Leader->Health/Leader->MaxHealth;
    Game->Phase=ERoguePhase::Preparation;const int32 Necklace=Profile->Inventory.Add(Profile->GenerateNamedItem(Random,1,TEXT("PackwardensBond")));
    TestTrue(TEXT("Actual necklace equips in the amulet slot"),Profile->EquipItem(Necklace,3));Hero->RefreshStats();Game->Phase=ERoguePhase::Playing;
    Game->Divinity->Tick(.81f);Game->Summons->TickComponent(.8f,LEVELTICK_All,nullptr);
    Snapshot=Game->Summons->GetSnapshot();TestTrue(TEXT("The bonded pair adds to the ordinary wolf pack and mixed army"),Snapshot.Wolves==6&&Snapshot.Warriors==2&&Snapshot.AlphaLeaders==1);
    TSet<FName> Marks;TArray<float> Sizes;int32 BondedCount=0,OrdinaryCount=0;
    for(ARogueSummon* Ally:Game->Summons->GetPool())if(Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf)
    {
        const bool Bonded=Ally->GetSourceId()==TEXT("PackwardensBond");BondedCount+=Bonded?1:0;OrdinaryCount+=Bonded?0:1;
        if(Bonded)
        {
            TestTrue(TEXT("Both bonded wolves retain the original animation profile and visible identity mark"),Ally->IsPackwardenBound()&&Ally->Sprite->GetAnimationProfile()&&Ally->BondMark->IsVisible());
            Marks.Add(Ally->BondMark->SpriteName);Sizes.Add(Ally->Sprite->GetSpriteHeight());
        }
        else TestFalse(TEXT("Additional wolves remain visually distinct from the bonded pair"),Ally->IsPackwardenBound()||Ally->BondMark->IsVisible());
        const auto& Base=Ally->GetBaseRequest();
        TestTrue(TEXT("Visual identity does not add another health or damage multiplier"),
            FMath::IsNearlyEqual(Ally->MaxHealth,Base.MaxHealth*Hero->Stats.SummonHealthMultiplier*(Bonded?2.5f:1.f),.01f)&&
            FMath::IsNearlyEqual(Ally->GetAttackDamage(),Base.Damage*Hero->Stats.SummonDamageMultiplier*(Bonded?2.f:1.f),.01f));
    }
    TestTrue(TEXT("Exactly two wolves are bonded while four ordinary wolves remain"),BondedCount==2&&OrdinaryCount==4);
    TestTrue(TEXT("The bonded pair is distinguishable by shape and size as well as tint"),Marks.Num()==2&&Sizes.Num()==2&&!FMath::IsNearlyEqual(Sizes[0],Sizes[1]));
    TestTrue(TEXT("Refreshing presentation preserves an injured leader's health fraction"),FMath::IsNearlyEqual(Leader->Health/Leader->MaxHealth,Fraction,.001f));
    Game->Phase=ERoguePhase::Preparation;Profile->UnequipSlot(3);Hero->RefreshStats();Game->Phase=ERoguePhase::Playing;
    Game->Divinity->Tick(.81f);Game->Summons->TickComponent(.8f,LEVELTICK_All,nullptr);
    Snapshot=Game->Summons->GetSnapshot();TestTrue(TEXT("Removing the necklace removes only its pair"),Snapshot.Wolves==4&&Snapshot.Warriors==2);
    for(ARogueSummon* Ally:Game->Summons->GetPool())if(Ally->IsActive())TestFalse(TEXT("Removing the necklace removes bonded presentation without replacing ally identities"),Ally->IsPackwardenBound()||Ally->BondMark->IsVisible());
    Game->Summons->Reset();for(const ARogueSummon* Ally:Game->Summons->GetPool())TestFalse(TEXT("Returning allies to the pool hides every identity mark"),Ally->BondMark->IsVisible());
    TestFalse(TEXT("Visual fixture cannot persist a player profile"),Profile->IsPersistentProfile());
    return true;
}
#endif
