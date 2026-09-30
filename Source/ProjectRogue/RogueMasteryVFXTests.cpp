#if WITH_DEV_AUTOMATION_TESTS
#include "RogueVFX.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueMasteryVFXTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        // Deliberately uninitialized account: this fixture never reads a human save.
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=NewObject<URogueProgression>(GI);Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();Hero->SetActorLocation(FVector::ZeroVector);
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
bool IsGround(const FRogueVFXSpriteSnapshot& Sprite)
{
    return Sprite.Facing==ERogueVFXFacing::Ground&&FVector::DotProduct(Sprite.Rotation.GetAxisZ(),FVector::UpVector)>.9999f;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMasteryGroundProjectionTest,"ProjectRogue.Refinement.MasteryGroundProjectionAndAnchoredExpansion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMasteryGroundProjectionTest::RunTest(const FString& Parameters)
{
    RogueMasteryVFXTests::FWorld W;auto* V=ARogueVFXSystem::Get(W.World);
    if(!TestNotNull(TEXT("Mastery effects have an imported production texture"),ARogueVFXSystem::MasteryEffectTexture())||!TestNotNull(TEXT("Ground projection fixture has a renderer"),V))return false;
    const FVector Origin(35,-45,0);
    for(int32 Facing=0;Facing<8;++Facing)
    {
        const FVector Direction=FVector::ForwardVector.RotateAngleAxis(Facing*45.f,FVector::UpVector);
        V->Reset();
        ARogueVFXSystem::SetMasteryPersistent(W.World,TEXT("FissureProbe"),TEXT("FaultLine"),Origin,240.f,Direction,true,.5f);V->Tick(0.f);
        auto Sprites=V->GetActiveSprites();
        const auto* Fissure=Sprites.FindByPredicate([](const auto& S){return S.PersistentId==TEXT("FissureProbe");});
        if(TestNotNull(TEXT("Growing fissure creates its actual persistent sprite"),Fissure))
        {
            TestEqual(TEXT("Fissure retains its own effect identity"),Fissure->VisualId,FName(TEXT("FaultLine")));
            TestTrue(TEXT("Fissure lies on the world ground at all eight headings"),RogueMasteryVFXTests::IsGround(*Fissure));
            TestTrue(TEXT("Fissure's long axis follows the actual attack heading"),FVector::DotProduct(Fissure->Rotation.GetAxisX(),Direction)>.9999f);
            const FVector BackEdge=Fissure->Position-Fissure->Rotation.GetAxisX()*Fissure->Size.X*.5f;
            TestTrue(TEXT("Growing fissure begins at its captured cast origin"),FVector::Dist2D(BackEdge,Origin)<.1f);
        }
        V->Reset();
        for(float Radius:{60.f,180.f,360.f})
        {
            ARogueVFXSystem::SetMasteryPersistent(W.World,TEXT("RingProbe"),TEXT("GraniteRing"),Origin,Radius,Direction,true,Radius/360.f);V->Tick(0.f);
            Sprites=V->GetActiveSprites();const auto* Ring=Sprites.FindByPredicate([](const auto& S){return S.PersistentId==TEXT("RingProbe");});
            if(!TestNotNull(TEXT("Expanding ring remains present"),Ring))continue;
            TestTrue(TEXT("Ring is circular in the world plane rather than tilted onto a billboard"),RogueMasteryVFXTests::IsGround(*Ring)&&FMath::IsNearlyEqual(Ring->Size.X,Radius*2.f,.01f)&&FMath::IsNearlyEqual(Ring->Size.Y,Radius*2.f,.01f));
            TestTrue(TEXT("Every expanding ring stage keeps its original center"),FVector::Dist2D(Ring->Position,Origin)<.01f);
            TestEqual(TEXT("Expansion updates one ring instead of emitting overlapping duplicate rings"),Sprites.Num(),1);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMasteryPersistentLifecycleTest,"ProjectRogue.Refinement.MasteryPersistentEffectsPauseRebaseAndRelease",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMasteryPersistentLifecycleTest::RunTest(const FString& Parameters)
{
    RogueMasteryVFXTests::FWorld W;auto* V=ARogueVFXSystem::Get(W.World);
    if(!TestNotNull(TEXT("Persistent lifecycle has a renderer"),V))return false;
    const FName Ids[]={TEXT("CinderTrail"),TEXT("PestilentBloom"),TEXT("GraniteRing"),TEXT("FaultLine"),TEXT("FrozenSpikes")};
    for(int32 Index=0;Index<UE_ARRAY_COUNT(Ids);++Index)
        ARogueVFXSystem::SetMasteryPersistent(W.World,Ids[Index],Ids[Index],FVector(Index*35.f,0,0),80.f,FVector::ForwardVector,true,.5f);
    V->Tick(.01f);auto Initial=V->GetActiveSprites();
    TestEqual(TEXT("Each live spell has one persistent visual"),Initial.Num(),int32(UE_ARRAY_COUNT(Ids)));
    for(FName Id:Ids)
    {
        const auto* Sprite=Initial.FindByPredicate([Id](const auto& S){return S.PersistentId==Id;});
        if(TestNotNull(TEXT("Persistent key selects its exact spell"),Sprite))TestEqual(TEXT("Each persistent spell exposes the correct visual identity"),Sprite->VisualId,Id);
    }
    const int32 PoolSize=V->GetSnapshot().PoolCount;
    for(int32 Step=0;Step<60;++Step)
    {
        ARogueVFXSystem::SetMasteryPersistent(W.World,TEXT("CinderTrail"),TEXT("CinderTrail"),FVector::ZeroVector,54.f,FVector::ForwardVector,true,.2f);
        V->Tick(.01f);
    }
    TestEqual(TEXT("Updating a live patch never allocates another sprite"),V->GetSnapshot().PoolCount,PoolSize);
    TestEqual(TEXT("All sibling spell visuals remain active during patch updates"),V->GetSnapshot().ActiveCount,int32(UE_ARRAY_COUNT(Ids)));
    const auto BeforeMove=V->GetActiveSprites();W.Mode->Hero->AddActorWorldOffset(FVector(160,110,0));V->Tick(.01f);
    const auto AfterMove=V->GetActiveSprites();
    for(const auto& Before:BeforeMove)
    {
        const auto* After=AfterMove.FindByPredicate([&](const auto& S){return S.PersistentId==Before.PersistentId;});
        if(TestNotNull(TEXT("Moving hero preserves each anchored effect"),After))TestTrue(TEXT("Ground spells never follow their owner's movement"),After->Position.Equals(Before.Position,.01f));
    }
    W.Mode->Phase=ERoguePhase::Paused;V->Tick(5.f);const auto Paused=V->GetActiveSprites();
    for(const auto& Before:AfterMove)
    {
        const auto* After=Paused.FindByPredicate([&](const auto& S){return S.PersistentId==Before.PersistentId;});
        if(TestNotNull(TEXT("Pause preserves each live effect"),After)){TestEqual(TEXT("Pause freezes animation age"),After->Age,Before.Age);TestEqual(TEXT("Pause freezes displayed frame"),After->Frame,Before.Frame);}
    }
    W.Mode->Phase=ERoguePhase::Playing;const FVector Shift(32768,-32768,0);W.Mode->Hero->ApplyWorldOffset(Shift,true);V->ApplyWorldOffset(Shift,true);V->Tick(0.f);
    const auto Rebased=V->GetActiveSprites();
    for(const auto& Before:AfterMove)
    {
        const auto* After=Rebased.FindByPredicate([&](const auto& S){return S.PersistentId==Before.PersistentId;});
        if(TestNotNull(TEXT("Rebase preserves each spell"),After))TestTrue(TEXT("Captured positions rebase exactly with the world"),After->Position.Equals(Before.Position+Shift,.01f));
    }
    ARogueVFXSystem::SetMasteryPersistent(W.World,TEXT("CinderTrail"),TEXT("CinderTrail"),Shift,54.f,FVector::ForwardVector,false);V->Tick(0.f);
    TestEqual(TEXT("Expiring one patch releases only its own renderer"),V->GetSnapshot().ActiveCount,int32(UE_ARRAY_COUNT(Ids))-1);
    TestFalse(TEXT("Expired key is absent from active sprites"),V->GetActiveSprites().ContainsByPredicate([](const auto& S){return S.PersistentId==TEXT("CinderTrail");}));
    W.Mode->Divinity->Reset();TestEqual(TEXT("Run reset releases all persistent mastery art"),V->GetSnapshot().ActiveCount,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMasteryBurstIdentityTest,"ProjectRogue.Refinement.MasteryBurstIdentityAndFrostWarning",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMasteryBurstIdentityTest::RunTest(const FString& Parameters)
{
    RogueMasteryVFXTests::FWorld W;auto* V=ARogueVFXSystem::Get(W.World);
    if(!TestNotNull(TEXT("Burst fixture has a renderer"),V))return false;
    const float Health=W.Mode->Hero->Health;
    for(FName Id:{FName(TEXT("EmberFan")),FName(TEXT("MoonScythe")),FName(TEXT("SearingBrand"))})
    {
        V->Reset();ARogueVFXSystem::PlayPower(W.World,Id,FVector::ZeroVector,160.f,FVector(0,1,0));V->Tick(.01f);
        const auto Sprites=V->GetActiveSprites();
        TestTrue(TEXT("Actual cast displays art identified with its own power"),Sprites.ContainsByPredicate([Id](const auto& S){return S.VisualId==Id;}));
        V->Tick(5.f);TestEqual(TEXT("Burst art releases its pooled renderers after playback"),V->GetSnapshot().ActiveCount,0);
    }
    V->Reset();ARogueVFXSystem::PlayPower(W.World,TEXT("FrozenSpikesWarning"),FVector(25,35,0),175.f);V->Tick(.01f);
    const auto Warning=V->GetActiveSprites();const auto* Ring=Warning.FindByPredicate([](const auto& S){return S.VisualId==TEXT("FrozenSpikesWarning");});
    if(TestNotNull(TEXT("Frozen Spikes exposes its separate pre-eruption warning"),Ring))
    {
        TestTrue(TEXT("Frost warning follows the ground plane"),RogueMasteryVFXTests::IsGround(*Ring));
        TestTrue(TEXT("Warning stays at the captured eruption location"),FVector::Dist2D(Ring->Position,FVector(25,35,0))<.01f);
    }
    V->Tick(.46f);TestFalse(TEXT("Frost warning expires after its short warning window"),V->GetActiveSprites().ContainsByPredicate([](const auto& S){return S.VisualId==TEXT("FrozenSpikesWarning");}));
    TestEqual(TEXT("All visual-only APIs leave actual hero health unchanged"),W.Mode->Hero->Health,Health);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEmberFanAnimationTest,"ProjectRogue.Refinement.EmberFanAnimationPlaybackPauseAndPoolReuse",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEmberFanAnimationTest::RunTest(const FString& Parameters)
{
    RogueMasteryVFXTests::FWorld W;auto* V=ARogueVFXSystem::Get(W.World);
    if(!TestNotNull(TEXT("Ember playback fixture has a renderer"),V))return false;
    V->Reset();
    const FVector Origin(40,-30,0),Direction=FVector(1,1,0).GetSafeNormal();
    const float Health=W.Mode->Hero->Health;
    ARogueVFXSystem::PlayPower(W.World,TEXT("EmberFan"),Origin,160.f,Direction);V->Tick(0.f);
    auto Sprites=V->GetActiveSprites();
    if(!TestEqual(TEXT("One Ember cast owns one pooled sprite"),Sprites.Num(),1))return false;
    const auto First=Sprites[0];const int32 InitialPool=V->GetSnapshot().PoolCount;
    TestEqual(TEXT("A new cast starts at ignition frame zero"),First.Frame,0);
    TestTrue(TEXT("The cone uses the actual world ground plane"),RogueMasteryVFXTests::IsGround(First));
    TestTrue(TEXT("The cone points along its captured cast direction"),FVector::DotProduct(First.Rotation.GetAxisX(),Direction)>.9999f);
    TestTrue(TEXT("The narrow end stays at the cast origin"),FVector::Dist2D(First.Position-Direction*First.Size.X*.5f,Origin)<.01f);
    // Sample the middle of each 70 ms authored frame. Changing player position
    // or aim cannot redirect a cone that has already been cast.
    float Age=0.f;
    for(int32 Frame=0;Frame<6;++Frame)
    {
        const float Sample=(Frame+.5f)*(.42f/6.f);V->Tick(Sample-Age);Age=Sample;
        W.Mode->Hero->SetActorLocation(Origin+FVector(Frame*12.f,Frame*9.f,0));
        W.Mode->Hero->SetManualAim(true,Origin-Direction*1000.f);
        Sprites=V->GetActiveSprites();
        if(!TestEqual(TEXT("Playback preserves exactly one live cast"),Sprites.Num(),1))return false;
        TestEqual(FString::Printf(TEXT("Authored frame %d is displayed in order"),Frame),Sprites[0].Frame,Frame);
        TestTrue(TEXT("Playback does not slide its origin or steer with the player"),Sprites[0].Position.Equals(First.Position,.01f)&&Sprites[0].Rotation.Equals(First.Rotation,.0001f));
        if(Frame==2)
        {
            const auto Before=Sprites[0];W.Mode->Phase=ERoguePhase::Paused;V->Tick(5.f);
            Sprites=V->GetActiveSprites();
            if(!TestEqual(TEXT("Pause keeps the live cone"),Sprites.Num(),1))return false;
            TestEqual(TEXT("Pause freezes the authored frame"),Sprites[0].Frame,Before.Frame);
            TestEqual(TEXT("Pause freezes playback age"),Sprites[0].Age,Before.Age);
            W.Mode->Phase=ERoguePhase::Playing;
        }
    }
    V->Tick(.034f);Sprites=V->GetActiveSprites();
    if(TestEqual(TEXT("Last frame remains until the existing .42-second lifetime ends"),Sprites.Num(),1))
        TestEqual(TEXT("Decay clamps to frame five instead of looping to ignition"),Sprites[0].Frame,5);
    V->Tick(.002f);TestEqual(TEXT("The original lifetime releases the completed cone"),V->GetSnapshot().ActiveCount,0);
    const FVector RecastOrigin(-50,60,0),RecastDirection(0,-1,0);
    ARogueVFXSystem::PlayPower(W.World,TEXT("EmberFan"),RecastOrigin,120.f,RecastDirection);V->Tick(0.f);Sprites=V->GetActiveSprites();
    if(TestEqual(TEXT("Recast owns one live sprite"),Sprites.Num(),1))
    {
        TestEqual(TEXT("Pool reuse restarts at ignition"),Sprites[0].Frame,0);
        TestEqual(TEXT("Pool reuse clears animation age"),Sprites[0].Age,0.f);
        TestTrue(TEXT("Recast uses its new origin and direction"),FVector::Dist2D(Sprites[0].Position-RecastDirection*Sprites[0].Size.X*.5f,RecastOrigin)<.01f&&FVector::DotProduct(Sprites[0].Rotation.GetAxisX(),RecastDirection)>.9999f);
    }
    TestEqual(TEXT("A second cast reuses the existing component"),V->GetSnapshot().PoolCount,InitialPool);
    V->Reset();TestEqual(TEXT("Run reset removes the animation immediately"),V->GetSnapshot().ActiveCount,0);
    TestEqual(TEXT("Presentation playback does not change hero health"),W.Mode->Hero->Health,Health);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLivingGroundMaterialTest,"ProjectRogue.Refinement.LivingGroundAnimationClockAndCleanup",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLivingGroundMaterialTest::RunTest(const FString& Parameters)
{
    RogueMasteryVFXTests::FWorld W;auto* V=ARogueVFXSystem::Get(W.World);
    if(!TestNotNull(TEXT("Ground animation has its pooled renderer"),V))return false;
    const float Health=W.Mode->Hero->Health;
    for(FName Id:{FName(TEXT("PestilentBloom")),FName(TEXT("FaultLine"))})
    {
        V->Reset();const FVector Origin(40,-30,0);
        ARogueVFXSystem::SetMasteryPersistent(W.World,Id,Id,Origin,160.f,FVector::ForwardVector,true,.5f);
        V->Tick(0.f);const auto Initial=V->GetActiveSprites();
        if(!TestEqual(TEXT("Each animation uses exactly one persistent sprite"),Initial.Num(),1))return false;
        V->Tick(.25f);auto Animated=V->GetActiveSprites();
        TestTrue(TEXT("The molten/plant material advances its animation phase"),Animated[0].Frame!=Initial[0].Frame);
        TestTrue(TEXT("Local flow never rotates, translates or scales the whole picture"),Animated[0].Position.Equals(Initial[0].Position)&&Animated[0].Rotation.Equals(Initial[0].Rotation)&&Animated[0].Size.Equals(Initial[0].Size));
        W.Mode->Phase=ERoguePhase::Paused;V->Tick(4.f);const auto Paused=V->GetActiveSprites();
        TestTrue(TEXT("A menu freezes both the local animation phase and age"),Paused[0].Frame==Animated[0].Frame&&Paused[0].Age==Animated[0].Age);
        W.Mode->Phase=ERoguePhase::Playing;
        ARogueVFXSystem::SetMasteryPersistent(W.World,Id,Id,Origin,160.f,FVector::ForwardVector,false);
        TestEqual(TEXT("Expiry removes its pooled visual immediately"),V->GetSnapshot().ActiveCount,0);
        ARogueVFXSystem::SetMasteryPersistent(W.World,Id,Id,Origin,160.f,FVector::ForwardVector,true,.5f);
        TestEqual(TEXT("A reused slot restarts the new cast's animation"),V->GetActiveSprites()[0].Frame,0);
        TestEqual(TEXT("Animation and replay do not change gameplay health"),W.Mode->Hero->Health,Health);
    }
    return true;
}
#endif
