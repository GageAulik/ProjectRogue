#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSpiritFlock.h"
#include "RogueWorldProjection.h"
#include "RogueArtSpriteComponent.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueDivinity.h"
#include "RogueVFX.h"
#include "RogueProgression.h"
#include "RogueWarningSigil.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSpiritFlockTest,"ProjectRogue.ArtPreview.SpiritFlockRadiusFacingAndLifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSpiritFlockTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
    ARogueGameMode* Game=World->GetAuthGameMode<ARogueGameMode>();ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Game||!Hero)return false;
    Game->Hero=Hero;Game->Progression=URogueProgression::CreateTransientProfile(GI);Game->StartRun();Hero->SetActorLocation(FVector::ZeroVector);
    const int32 Power=URogueDivinity::FindPower(TEXT("BirdSwarm"));
    const auto Grant=[&]()
    {
        const int32 Before=Game->BoonRank(Power);Game->Phase=ERoguePhase::ChoosingBoon;
        Game->BoonChoices={Power};Game->BoonChoiceRarities={ERogueRarity::Common};Game->ChooseBoon(0);
        return Game->Phase==ERoguePhase::Playing&&Game->BoonRank(Power)==Before+1;
    };
    if(!TestTrue(TEXT("Preview uses a real rank-one Bird Swarm acquisition"),Grant()))return false;
    Game->Divinity->Tick(0.f);
    ARogueSpiritFlock* Flock=Game->Divinity->GetSpiritFlock();
    if(!TestNotNull(TEXT("Normal production power creates its approved flock"),Flock))return false;
    for(int32 I=0;I<20;++I)Game->Divinity->Tick(0.f);
    TestTrue(TEXT("Repeated power updates reuse one run-owned flock"),Game->Divinity->GetSpiritFlock()==Flock);
    if(auto* FX=ARogueVFXSystem::Get(Game,false))
        TestFalse(TEXT("The old ground-plane flock is absent in production"),FX->GetActiveSprites().ContainsByPredicate([](const auto& Sprite){return Sprite.PersistentId==TEXT("PanBirdSwarm");}));
    if(!TestTrue(TEXT("The original two-row Spirit Wings sheet is imported"),Flock->HasImportedArt()))return false;
    TestEqual(TEXT("The actor owns a bounded ten-bird visual flock"),Flock->GetBirdCount(),10);
    TestEqual(TEXT("Every initial bird has a visible renderer"),Flock->GetVisibleBirdCount(),10);
    TestEqual(TEXT("There is one non-ticking plane per bird"),Flock->GetRenderComponentCount(),10);
    TestEqual(TEXT("Preview consumes the exact current gameplay radius"),Flock->GetRadius(),Game->Divinity->GetBirdSwarmRadius());
    const float RankOneRadius=Flock->GetRadius();const auto RankOne=Flock->GetBirds();
    TSet<int32> InitialFrames;for(const auto& Bird:RankOne)InitialFrames.Add(Bird.Frame);
    TestTrue(TEXT("Wing phases are staggered instead of flapping in lockstep"),InitialFrames.Num()>=5);
    for(int32 Rank=2;Rank<=3;++Rank)
    {
        const float Before=Flock->GetRadius();TestTrue(TEXT("Additional radius uses an actual power choice"),Grant());Flock->Tick(0.f);
        TestTrue(TEXT("Every rank expands the outer flight paths"),Flock->GetRadius()>Before);
    }
    const auto RankThree=Flock->GetBirds();float OuterDistance=0.f;
    for(int32 Index=0;Index<RankThree.Num();++Index)
    {
        const auto& Bird=RankThree[Index];
        TestTrue(TEXT("Higher rank never enlarges an individual bird"),Bird.Size.Equals(RankOne[Index].Size,.001));
        TestEqual(TEXT("Rank changes cannot restart the wing animation phase"),Bird.Frame,RankOne[Index].Frame);
        TestTrue(TEXT("Individual visible wingspans stay small"),Bird.Size.X>=38.f&&Bird.Size.X<=42.f);
        const float Distance=FVector::Dist2D(Bird.GroundPosition,Hero->GetActorLocation());OuterDistance=FMath::Max(OuterDistance,Distance);
        TestTrue(TEXT("Ground flight footprint plus all sprite corners stays inside the real aura"),Distance+Bird.Size.Size()*.5<=Flock->GetRadius()+.01f);
    }
    TestTrue(TEXT("Outer birds clearly expose the enlarged damage footprint"),OuterDistance>Flock->GetRadius()*.80f&&OuterDistance>RankOneRadius);
    Flock->Tick(.1f);const auto Moving=Flock->GetBirds();bool FrameChanged=false;
    for(int32 Index=0;Index<Moving.Num();++Index)
    {
        FrameChanged|=Moving[Index].Frame!=RankThree[Index].Frame;
        const float Travel=FVector::Dist2D(Moving[Index].GroundPosition,RankThree[Index].GroundPosition);
        TestTrue(TEXT("Separate flight paths move smoothly instead of jumping between baked ring poses"),Travel>0.f&&Travel<25.f);
        const FVector2D Before=RogueWorldProjection::ScreenDirection(RankThree[Index].GroundPosition-Hero->GetActorLocation());
        const FVector2D After=RogueWorldProjection::ScreenDirection(Moving[Index].GroundPosition-Hero->GetActorLocation());
        TestTrue(TEXT("Every spirit bird advances counterclockwise in the approved view"),Before.X*After.Y-Before.Y*After.X<0.f);
    }
    TestTrue(TEXT("Live flight advances authored wing frames"),FrameChanged);

    for(const FRotator View:{FRotator(-60,-90,0),FRotator(-50,-45,0)})
    {
        Hero->Camera->SetRelativeRotation(View);Hero->Camera->SetRelativeLocation(-Hero->Camera->GetForwardVector()*2000.f);Flock->Tick(0.f);
        for(const auto& Bird:Flock->GetBirds())
        {
            TestTrue(TEXT("Bird planes follow the actual camera at both preview viewpoints"),FVector::DotProduct(Bird.Rotation.GetAxisZ(),-Hero->Camera->GetForwardVector())>.99f);
            const FVector Heading=Bird.Rotation.GetAxisX()*Bird.FacingSign;
            const FVector Right=Hero->Camera->GetRightVector(),Up=Hero->Camera->GetUpVector();
            const FVector2D ArtDirection(FVector::DotProduct(Heading,Right),FVector::DotProduct(Heading,Up));
            const FVector2D MotionDirection(FVector::DotProduct(Bird.FlightDirection,Right),FVector::DotProduct(Bird.FlightDirection,Up));
            TestTrue(TEXT("Mirrored bird heads follow their projected flight tangent"),FVector2D::DotProduct(ArtDirection.GetSafeNormal(),MotionDirection.GetSafeNormal())>.99f);
        }
    }
    auto* Warning=ARogueWarningSigil::Spawn(World,Hero->GetActorLocation()+FVector(120,0,0),90.f,3.f,FLinearColor::Red);
    TestNotNull(TEXT("A real hostile warning can coexist with the flock"),Warning);
    TArray<URogueArtSpriteComponent*> Renderers;Flock->GetComponents(Renderers);
    for(const auto* Sprite:Renderers)
        TestTrue(TEXT("Small transparent bird art cannot override essential warning priority"),Sprite->TranslucencySortPriority<90&&Sprite->GetArtTint().A<1.f&&!Sprite->IsComponentTickEnabled());
    TArray<FQuat> LastRotations;for(const auto& Bird:Flock->GetBirds())LastRotations.Add(Bird.Rotation);
    TSet<int32> MeasuredPoses;
    for(int32 Step=0;Step<120;++Step)
    {
        Flock->Tick(.1f);
        for(int32 Index=0;Index<Flock->GetBirds().Num();++Index)
        {
            const auto& Bird=Flock->GetBirds()[Index];MeasuredPoses.Add(Bird.Variant*8+Bird.Frame);
            const FVector PivotLocal((Bird.BodyPivotUV.X-.5)*Bird.RenderSize.X*Bird.FacingSign,
                (Bird.BodyPivotUV.Y-.5)*Bird.RenderSize.Y,0);
            TestTrue(TEXT("Measured full-pose quads keep the torso on its continuous flight path"),
                (Bird.RenderPosition+Bird.Rotation.RotateVector(PivotLocal)).Equals(Bird.Position,.001));
            TestTrue(TEXT("Tangent turns cannot flip the bird abruptly at screen-vertical headings"),
                FMath::Abs(Bird.Rotation|LastRotations[Index])>.99f);
            LastRotations[Index]=Bird.Rotation;
            for(float X:{-.5f,.5f})for(float Y:{-.5f,.5f})
            {
                const FVector Corner=Bird.RenderPosition+Bird.Rotation.RotateVector(
                    FVector(Bird.RenderSize.X*X*Bird.FacingSign,Bird.RenderSize.Y*Y,0));
                TestTrue(TEXT("Every measured feather quad remains inside the actual damage radius"),
                    FVector::Dist2D(Corner,Hero->GetActorLocation())<=Flock->GetRadius()+.01f);
            }
        }
    }
    TestEqual(TEXT("The anchored motion check exercises all sixteen imported poses"),MeasuredPoses.Num(),16);
    Game->Phase=ERoguePhase::Paused;const auto Paused=Flock->GetBirds();const float Time=Flock->GetElapsedTime();Flock->Tick(3.f);
    TestEqual(TEXT("Pause freezes the flock's simulation time"),Flock->GetElapsedTime(),Time);
    for(int32 Index=0;Index<Paused.Num();++Index)
        TestTrue(TEXT("Pause preserves each world position and wing frame"),Flock->GetBirds()[Index].Position.Equals(Paused[Index].Position,.001)&&Flock->GetBirds()[Index].Frame==Paused[Index].Frame);
    Game->Phase=ERoguePhase::Playing;
    const FVector Offset(-32768,16384,0);Hero->ApplyWorldOffset(Offset,true);Flock->ApplyWorldOffset(Offset,true);Flock->Tick(0.f);
    for(int32 Index=0;Index<Paused.Num();++Index)
        TestTrue(TEXT("Rebasing preserves the exact hero-relative flock"),Flock->GetBirds()[Index].Position.Equals(Paused[Index].Position+Offset,.01));
    Hero->Camera->AddWorldOffset(FVector(10000,0,0));Flock->Tick(0.f);
    TestEqual(TEXT("Offscreen birds stop rendering individually"),Flock->GetVisibleBirdCount(),0);
    Hero->Camera->AddWorldOffset(FVector(-10000,0,0));Flock->Tick(0.f);
    TestEqual(TEXT("Returning to view restores the same bounded flock"),Flock->GetVisibleBirdCount(),10);
    // Only the hero and flock moved for the rebase check; restore them to the arena's dry origin.
    Hero->ApplyWorldOffset(-Offset,true);Flock->ApplyWorldOffset(-Offset,true);Flock->Tick(0.f);
    const FVector EnemyPosition=Hero->GetActorLocation()+FVector(40,0,0);ARogueEnemy* Enemy=Game->SpawnEnemy(0,&EnemyPosition);
    if(!TestNotNull(TEXT("The visual-only damage check has a nearby ground enemy"),Enemy))return false;
    Enemy->Health=Enemy->MaxHealth=1000.f;const int32 Kills=Game->Kills;
    Flock->Tick(2.f);
    TestTrue(TEXT("The preview actor never deals aura damage or awards kills"),Enemy->Health==1000.f&&Game->Kills==Kills);
    Game->Phase=ERoguePhase::Preparation;Flock->Tick(0.f);
    TestTrue(TEXT("Leaving a run hides all birds and clears presentation time"),Flock->GetVisibleBirdCount()==0&&Flock->GetRadius()==0.f&&Flock->GetElapsedTime()==0.f);
    Flock->Reset();TestEqual(TEXT("Explicit reset clears all snapshot state"),Flock->GetBirdCount(),0);
    TestEqual(TEXT("Reset preserves the bounded reusable component allocation"),Flock->GetRenderComponentCount(),10);
    TestTrue(TEXT("Flock cleanup does not destroy hostile warning actors"),IsValid(Warning)&&!Warning->IsActorBeingDestroyed());
    TestFalse(TEXT("Preview regression cannot save player progression"),Game->Progression->IsPersistentProfile());
    Game->Divinity->Reset();
    TestTrue(TEXT("Run reset destroys its flock and clears the owned reference"),Flock->IsActorBeingDestroyed()&&Game->Divinity->GetSpiritFlock()==nullptr);
    return true;
}
#endif
