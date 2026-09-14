#if WITH_DEV_AUTOMATION_TESTS
#include "RogueLightingSubsystem.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Materials/MaterialParameterCollectionInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLightingLifecycleTest,"ProjectRogue.Lighting.BoundedSourcesImpactsAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLightingLifecycleTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Enabled=IConsoleManager::Get().FindConsoleVariable(TEXT("rogue.Lighting.Enabled"));
    const int32 Before=Enabled?Enabled->GetInt():1;
    ON_SCOPE_EXIT {if(Enabled)Enabled->Set(Before,ECVF_SetByCode);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    if(Enabled)Enabled->Set(1,ECVF_SetByCode);
    auto* Lighting=World->GetSubsystem<URogueLightingSubsystem>();
    if(!TestNotNull(TEXT("Production world lighting subsystem"),Lighting))return false;
    auto* Owner=World->SpawnActor<AActor>();if(!Owner)return false;
    auto* Root=NewObject<USceneComponent>(Owner);Owner->SetRootComponent(Root);Owner->AddInstanceComponent(Root);Root->RegisterComponent();
    TArray<USceneComponent*> Sources;
    for(int32 Index=0;Index<20;++Index)
    {
        auto* Source=NewObject<USceneComponent>(Owner);Source->SetupAttachment(Root);Owner->AddInstanceComponent(Source);
        Source->RegisterComponent();Source->SetRelativeLocation(FVector(Index*35.f,0,40));
        Source->SetRelativeScale3D(FVector(4,2,1));Source->SetRelativeRotation(FRotator(25,45,0));
        const FVector Emitter=Source->GetComponentLocation()+FVector(30,20,15);
        URogueLightingSubsystem::AddLight(Source,Source->GetComponentTransform().InverseTransformPosition(Emitter),FLinearColor(1.f,.5f,.2f),300.f,.6f);
        Sources.Add(Source);
    }
    TestEqual(TEXT("All candidate sources register once"),Lighting->GetSourceCount(),20);
    URogueLightingSubsystem::AddLight(Sources[0],FVector(0,0,3),FLinearColor(.2f,.6f,1.f),350.f,.4f);
    TestEqual(TEXT("Updating one live source does not duplicate it"),Lighting->GetSourceCount(),20);
    Lighting->Tick(.016f);
    TestTrue(TEXT("The production lighting material exists"),Lighting->HasLightingMaterial());
    TestEqual(TEXT("A crowded scene selects only eight persistent lights"),Lighting->GetActiveLightCount(),URogueLightingSubsystem::MaximumPersistentLights);
    // A substantial torch is a little farther away than a cluster of weak
    // candles. Inspect the actual parameters sent to the material: it must
    // receive a slot even though eight nearer emitters exist.
    for(int32 Index=1;Index<19;++Index)
    {
        Sources[Index]->SetRelativeLocation(FVector(150+Index*8,0,40));
        URogueLightingSubsystem::AddLight(Sources[Index],FVector::ZeroVector,FLinearColor(.25f,.18f,.1f),300.f,.1f);
    }
    Sources[19]->SetRelativeLocation(FVector(235,0,40));
    URogueLightingSubsystem::AddLight(Sources[19],FVector::ZeroVector,FLinearColor(1.f,.48f,.13f),300.f,1.f);
    Lighting->Tick(.016f);
    bool bTorchSelected=false;
    for(int32 Slot=0;Slot<URogueLightingSubsystem::MaximumPersistentLights;++Slot)
    {
        FLinearColor Selected=FLinearColor::Transparent;
        const bool bRead=Lighting->Parameters&&Lighting->Parameters->GetVectorParameterValue(
            FName(*FString::Printf(TEXT("LightPosition%d"),Slot)),Selected);
        if(!bRead){AddError(TEXT("Selected-light position could not be read from the material parameters"));return false;}
        bTorchSelected|=FMath::IsNearlyEqual(Selected.R,235.f,.001f)&&FMath::IsNearlyZero(Selected.G,.001f);
    }
    TestTrue(TEXT("A bright torch retains visible illumination ahead of weaker nearby candles"),bTorchSelected);
    TestEqual(TEXT("Importance selection preserves the eight-light budget"),Lighting->GetActiveLightCount(),URogueLightingSubsystem::MaximumPersistentLights);
    const FVector SourceWorld=Sources[0]->GetComponentTransform().TransformPosition(Lighting->Sources[0].Offset);
    const FVector Shift(15360,-30720,0);Owner->ApplyWorldOffset(Shift,false);
    TestTrue(TEXT("Scaled and rotated source offsets follow world rebasing once"),Sources[0]->GetComponentTransform().TransformPosition(Lighting->Sources[0].Offset).Equals(SourceWorld+Shift,.001));
    Sources.Last()->DestroyComponent();Lighting->Tick(.016f);
    TestEqual(TEXT("Destroyed streamed sources are removed from the weak registry"),Lighting->GetSourceCount(),19);

    URogueLightingSubsystem::Pulse(World,FVector(200,100,0),FLinearColor::Red,240.f,.5f,.4f);
    for(int32 Hit=0;Hit<100;++Hit)URogueLightingSubsystem::Pulse(World,FVector(201,101,0),FLinearColor::Red,240.f,.5f,.4f);
    TestEqual(TEXT("Many victims of one impact produce one flash"),Lighting->GetPulseCount(),1);
    const FVector ImpactBefore=Lighting->Pulses[0].Position;
    Lighting->ShiftTransientLights(Shift);
    TestTrue(TEXT("The arena's manual local rebase moves transient impacts once"),Lighting->Pulses[0].Position.Equals(ImpactBefore+Shift,.001));
    Lighting->OnRebase(World,{100,200,0},{400,500,0});
    TestTrue(TEXT("A global world-origin shift also preserves the transient impact"),Lighting->Pulses[0].Position.Equals(ImpactBefore+Shift+FVector(-300,-300,0),.001));
    Lighting->ClearPulses();
    for(int32 Hit=0;Hit<30;++Hit)URogueLightingSubsystem::Pulse(World,FVector(Hit*220.f,0,0),FLinearColor::Red,240.f,.5f,.4f);
    TestEqual(TEXT("Unrelated simultaneous impacts cannot exceed four lights"),Lighting->GetPulseCount(),URogueLightingSubsystem::MaximumPulses);
    Lighting->Tick(.05f);
    TestTrue(TEXT("Combined active lighting obeys the twelve-slot ceiling"),Lighting->GetActiveLightCount()<=URogueLightingSubsystem::MaximumLights);
    Lighting->Tick(.5f);TestEqual(TEXT("Expired impacts release every pulse slot"),Lighting->GetPulseCount(),0);
    URogueLightingSubsystem::Pulse(World,FVector::ZeroVector,FLinearColor::Blue,180.f,.5f,.3f,.2f);
    Lighting->Tick(.1f);TestTrue(TEXT("Delayed effects retain their intended release time"),Lighting->Pulses.Num()==1&&Lighting->Pulses[0].Age<0.f);
    Lighting->Tick(.5f);TestEqual(TEXT("Delayed effects expire after their actual release"),Lighting->GetPulseCount(),0);
    if(Enabled)
    {
        Enabled->Set(0,ECVF_SetByCode);
        URogueLightingSubsystem::Pulse(World,FVector::ZeroVector,FLinearColor::White,180.f,.5f);
        TestEqual(TEXT("Disabled lighting refuses new combat flashes"),Lighting->GetPulseCount(),0);
        Lighting->Tick(.016f);TestEqual(TEXT("Baseline reports no active lights"),Lighting->GetActiveLightCount(),0);
    }
    return true;
}
#endif
