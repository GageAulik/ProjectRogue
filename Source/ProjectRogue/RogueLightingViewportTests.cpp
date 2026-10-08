#if WITH_DEV_AUTOMATION_TESTS
#include "RogueLightingSubsystem.h"
#include "RogueWorldProjection.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLightingViewportTest,"ProjectRogue.Lighting.ViewportEntryAndStableOverload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLightingViewportTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Lighting=World->GetSubsystem<URogueLightingSubsystem>();auto* Owner=World->SpawnActor<AActor>();
    if(!Lighting||!Owner)return false;
    auto* Root=NewObject<USceneComponent>(Owner);Owner->SetRootComponent(Root);Owner->AddInstanceComponent(Root);Root->RegisterComponent();
    TArray<USceneComponent*> Sources;
    for(int32 I=0;I<48;++I)
    {
        auto* Source=NewObject<USceneComponent>(Owner);Source->SetupAttachment(Root);Owner->AddInstanceComponent(Source);Source->RegisterComponent();Sources.Add(Source);
        URogueLightingSubsystem::AddLight(Source,FVector::ZeroVector,FLinearColor(1.f,.5f,.1f),145.f,.28f);
    }
    FRogueLightingView View;View.Right=RogueWorldProjection::Right();View.Up=RogueWorldProjection::Up();
    const FVector GroundUp=View.Up.GetSafeNormal2D();
    const auto Place=[&](int32 I,double X,double Y){Sources[I]->SetRelativeLocation(View.Right*X+GroundUp*(Y/View.Up.Size2D()));};
    const auto Settle=[&](){for(int32 I=0;I<8;++I)Lighting->SelectPersistentLights(View,.05f);};
    for(float Width:{RogueWorldProjection::CameraWidthFromPreference(760),1500.f,RogueWorldProjection::CameraWidthFromPreference(1500)})
        for(float Aspect:{4.f/3.f,16.f/9.f,21.f/9.f})
        {
            View.HalfSize={Width*.5,Width*.5/Aspect};
            for(int32 I=0;I<48;++I)
            {
                Sources[I]->SetVisibility(I<20);
                if(I<12)
                {
                    const float Angle=I*UE_TWO_PI/12.f;
                    Place(I,FMath::Cos(Angle)*(View.HalfSize.X-8),FMath::Sin(Angle)*(View.HalfSize.Y-8));
                }
                else Place(I,20*(I-12),0);
            }
            Settle();
            for(int32 I=0;I<20;++I)TestTrue(TEXT("Every visible perimeter candle and nearer source is lit at each supported zoom/aspect"),Lighting->HasPersistentLight(Sources[I]));
            TestEqual(TEXT("Viewport candidates include the entire twelve-candle encounter ring"),Lighting->GetVisibleCandidateCount(),20);
            // An offscreen powerful emitter used to compete merely because it
            // was closer to the hero than an on-screen source near the top.
            Sources[20]->SetVisibility(true);Place(20,View.HalfSize.X+850,0);
            URogueLightingSubsystem::AddLight(Sources[20],FVector::ZeroVector,FLinearColor::White,700,1.2f);
            Settle();TestFalse(TEXT("An entirely offscreen influence cannot steal a visible-light slot"),Lighting->HasPersistentLight(Sources[20]));
            // A flame is warmed before its influence enters, including the
            // full projected footprint rather than just its source center.
            Sources[21]->SetVisibility(true);Place(21,View.HalfSize.X+145+60,0);
            Settle();TestTrue(TEXT("Preload margin prepares edge lighting before viewport entry"),Lighting->HasPersistentLight(Sources[21]));
            Place(21,View.HalfSize.X-1,0);Lighting->SelectPersistentLights(View,.016f);
            bool Full=false;for(const auto& Slot:Lighting->PersistentSlots)if(Slot.Component==Sources[21])Full=Slot.Blend>.99f;
            TestTrue(TEXT("Entering from the preload margin is already fully illuminated"),Full);
        }
    // Over-cap scenes fade competing slots and keep ties stable. There are
    // never extra hardware lights or an unbounded shader loop.
    for(int32 I=0;I<48;++I)
    {Sources[I]->SetVisibility(true);Place(I,(I%8-4)*40,(I/8-3)*40);URogueLightingSubsystem::AddLight(Sources[I],FVector::ZeroVector,FLinearColor::White,145,.28f);}
    Settle();TSet<USceneComponent*> Before;
    for(const auto& Slot:Lighting->PersistentSlots)if(Slot.Component.IsValid())Before.Add(Slot.Component.Get());
    TestEqual(TEXT("Overload never exceeds 32 persistent slots"),Before.Num(),URogueLightingSubsystem::MaximumPersistentLights);
    View.Center+=View.Right*.5;Settle();
    for(const auto& Slot:Lighting->PersistentSlots)TestTrue(TEXT("Small camera motion preserves equally important selections"),Before.Contains(Slot.Component.Get()));
    USceneComponent* Challenger=nullptr;for(auto* Source:Sources)if(!Before.Contains(Source)){Challenger=Source;break;}
    if(!TestNotNull(TEXT("Fixture has a real over-budget challenger"),Challenger))return false;
    URogueLightingSubsystem::AddLight(Challenger,FVector::ZeroVector,FLinearColor::White,700,1.2f);
    Lighting->SelectPersistentLights(View,.016f);
    TestFalse(TEXT("A replacement never teleports into a fully bright occupied slot"),Lighting->HasPersistentLight(Challenger));
    bool Fading=false;for(const auto& Slot:Lighting->PersistentSlots)Fading|=Slot.Blend>0.f&&Slot.Blend<.99f;
    TestTrue(TEXT("Overload releases the previous emitter with a visible fade"),Fading);
    Settle();TestTrue(TEXT("The stronger replacement settles into the same bounded pool"),Lighting->HasPersistentLight(Challenger));
    Challenger->SetHiddenInGame(true);Lighting->SelectPersistentLights(View,.016f);
    TestFalse(TEXT("Hidden or inactive sources cannot leave orphan illumination"),Lighting->HasPersistentLight(Challenger));
    Sources[0]->DestroyComponent();Lighting->SelectPersistentLights(View,.016f);
    TestFalse(TEXT("Destroyed streamed sources release their slots"),Lighting->HasPersistentLight(Sources[0]));
    const FVector Shift(15360,-30720,0);Owner->ApplyWorldOffset(Shift,false);View.Center+=Shift;Settle();
    TestTrue(TEXT("Viewport selection survives a shared world rebase"),Lighting->GetVisibleCandidateCount()>=40);
    return true;
}
#endif
