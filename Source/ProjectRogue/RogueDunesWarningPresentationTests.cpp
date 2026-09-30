#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWarningSigil.h"
#include "RogueArtSpriteComponent.h"
#include "RogueGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesWarningPresentationTest,
    "ProjectRogue.AshenDunes.WarningRibbonPresentationAndLifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesWarningPresentationTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Ribbon fixture world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();Mode->Phase=ERoguePhase::Playing;
    TArray<TWeakObjectPtr<AActor>> Warnings;TArray<ARogueWarningSigil*> Native;
    // Two separate three-segment swept-circle ribbons include an angled join
    // and the player's 24-unit collision allowance around the 14-unit bolt.
    const FVector Points[]={FVector(0,0,0),FVector(110,30,0),FVector(220,50,0),FVector(330,30,0)};
    for(int32 Ribbon=0;Ribbon<2;++Ribbon)for(int32 I=0;I<3;++I)
    {
        const FVector Offset(0,Ribbon*140,0);
        auto* Sigil=ARogueWarningSigil::SpawnLane(World,Points[I]+Offset,Points[I+1]+Offset,38.f,2.f,FLinearColor::Red,true);
        if(Sigil){Warnings.Add(Sigil);Native.Add(Sigil);}
    }
    TArray<bool> Before;
    for(int32 Y=-50;Y<=250;Y+=11)for(int32 X=-50;X<=380;X+=11)
    {bool Inside=false;for(auto* Sigil:Native)Inside|=Sigil->ContainsPoint(FVector(X,Y,0));Before.Add(Inside);}
    ARogueWarningSigil::StyleDunesCast(Warnings,ERogueDunesWarningStyle::Volley,3);
    int32 Visible=0;
    for(int32 I=0;I<Native.Num();++I)
    {
        auto* Sigil=Native[I];Visible+=Sigil->Art->IsVisible()?1:0;
        TestEqual(TEXT("Every original footprint keeps its projectile release identity"),int32(Sigil->GetDunesStyle()),int32(ERogueDunesWarningStyle::Volley));
        TestEqual(TEXT("Only each ribbon's leader draws its combined quad"),Sigil->IsDunesVisualLeader(),I%3==0);
        if(I%3==0)
        {
            TestEqual(TEXT("Leader captures exactly its three swept segments"),Sigil->GetDunesVisualSegmentCount(),3);
            TestEqual(TEXT("Tailored ground warnings draw above terrain but below bodies"),Sigil->Art->TranslucencySortPriority,-10);
            auto* Material=Cast<UMaterialInstanceDynamic>(Sigil->Art->GetMaterial(0));
            float Value=-1.f;
            for(const TCHAR* Parameter:{TEXT("Progress"),TEXT("Presentation"),TEXT("ActiveStyle"),TEXT("WaveInner"),TEXT("WaveOuter"),TEXT("ImpactStrength")})
                TestTrue(FString(TEXT("Clean Dunes material retains native clock/hazard input "))+Parameter,
                    Material&&Material->GetScalarParameterValue(FMaterialParameterInfo(Parameter),Value));
        }
        TestEqual(TEXT("Grouping preserves the actual rounded projectile collision envelope"),int32(Sigil->GetShape()),int32(ERogueWarningShape::Capsule));
        TestEqual(TEXT("Grouping does not alter warning duration"),Sigil->GetInitialDuration(),2.f);
    }
    TestEqual(TEXT("Two ribbons draw twice, without six overlapping end caps"),Visible,2);
    int32 Sample=0;bool GeometryUnchanged=true;
    for(int32 Y=-50;Y<=250;Y+=11)for(int32 X=-50;X<=380;X+=11)
    {bool Inside=false;for(auto* Sigil:Native)Inside|=Sigil->ContainsDunesPresentationPoint(FVector(X,Y,0));GeometryUnchanged&=Before[Sample++]==Inside;}
    TestTrue(TEXT("Grouping preserves every sampled original hit/safe location"),GeometryUnchanged);
    const FVector Shift(32768,-16384,0);
    for(auto* Sigil:Native)Sigil->ApplyWorldOffset(Shift,true);
    Sample=0;bool Rebased=true;
    for(int32 Y=-50;Y<=250;Y+=11)for(int32 X=-50;X<=380;X+=11)
    {bool Inside=false;for(auto* Sigil:Native)Inside|=Sigil->ContainsDunesPresentationPoint(FVector(X,Y,0)+Shift);Rebased&=Before[Sample++]==Inside;}
    TestTrue(TEXT("Grouped quads and their native footprints survive world rebasing"),Rebased);
    for(auto* Sigil:Native)
    {
        Sigil->CompleteCast(false);Sigil->ShowActiveImpact();
        TestEqual(TEXT("A volley route releases without advertising active ground damage"),int32(Sigil->GetPresentation()),int32(ERogueWarningPresentation::Released));
        TestEqual(TEXT("Release-only cues cannot produce a false impact flash"),Sigil->GetActiveImpactStrength(),0.f);
        if(Sigil->IsDunesVisualLeader())
        {
            auto* Material=Cast<UMaterialInstanceDynamic>(Sigil->Art->GetMaterial(0));float State=-1.f;
            TestTrue(TEXT("A projectile ribbon material actually receives the release-only state"),Material&&
                Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Presentation")),State)&&State==int32(ERogueWarningPresentation::Released));
        }
        Mode->Phase=ERoguePhase::Paused;Sigil->Tick(3.f);
        TestFalse(TEXT("Pause retains the release cue until gameplay resumes"),Sigil->IsActorBeingDestroyed());
        Mode->Phase=ERoguePhase::Playing;Sigil->Tick(.01f);Sigil->Tick(.1f);
        TestTrue(TEXT("Both leader and hidden geometry followers expire"),Sigil->IsActorBeingDestroyed());
    }
    TArray<TWeakObjectPtr<AActor>> Chords;
    auto* ChordA=ARogueWarningSigil::SpawnLane(World,FVector(0,0,0),FVector(100,0,0),23,2,FLinearColor::Red);
    auto* ChordB=ARogueWarningSigil::SpawnLane(World,FVector(100,0,0),FVector(180,50,0),23,2,FLinearColor::Red);
    Chords.Add(ChordA);Chords.Add(ChordB);ARogueWarningSigil::StyleDunesCast(Chords,ERogueDunesWarningStyle::Rings);
    TestTrue(TEXT("Ring union retains the whole rectangular end corner"),ChordA->ContainsDunesPresentationPoint(FVector(.1f,22.9f,0)));
    TestFalse(TEXT("Ring union never adds a rounded cap across a safe break"),ChordA->ContainsDunesPresentationPoint(FVector(-1,0,0)));
    TestTrue(TEXT("Ring leader includes the later angled chord"),ChordA->ContainsDunesPresentationPoint(FVector(140,25,0)));
    TestFalse(TEXT("Hidden ring followers add no duplicate presentation"),ChordB->ContainsDunesPresentationPoint(FVector(140,25,0)));
    auto* Shores=ARogueWarningSigil::Spawn(World,FVector::ZeroVector,100.f,2.f,FLinearColor::Red);
    TestEqual(TEXT("Other expedition warnings retain the existing presentation"),int32(Shores->GetDunesStyle()),int32(ERogueDunesWarningStyle::None));
    TestTrue(TEXT("Other expedition warnings remain independently visible"),Shores->Art->IsVisible());
    TestEqual(TEXT("Shores ground warnings also remain below bodies"),Shores->Art->TranslucencySortPriority,-10);
    World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    return true;
}
#endif
