#if WITH_DEV_AUTOMATION_TESTS

#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldInteraction.h"
#include "RogueWorldProjection.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/GarbageCollection.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSanctuarySceneryTest,"ProjectRogue.Refinement.SanctuaryFloorLayerAndSceneryLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSanctuarySceneryTest::RunTest(const FString& Parameters)
{
    if(!TestNotNull(TEXT("Engine for isolated scenery world"),GEngine)) return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated scenery world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    // No game instance or progression subsystem is initialized: player saves are never accessed.
    ARogueArena* Arena=World->SpawnActor<ARogueArena>();
    if(!TestNotNull(TEXT("Sanctuary arena"),Arena)) return false;
    Arena->SetSanctuary(true);
    const int32 OriginalCount=Arena->GetActivePieceCount();
    TInlineComponentArray<URogueArtSpriteComponent*> Art(Arena);
    UStaticMeshComponent* Floor=nullptr;
    URogueArtSpriteComponent* Armory=nullptr;
    TArray<TWeakObjectPtr<URogueArtSpriteComponent>> SavedArt;
    TArray<TWeakObjectPtr<UTexture2D>> SavedTextures;
    TArray<TWeakObjectPtr<UMaterialInterface>> SavedMaterials;
    for(URogueArtSpriteComponent* Piece:Art)
    {
        if(Piece->ComponentHasTag(TEXT("Armory"))) Armory=Piece;
        SavedArt.Add(Piece); SavedTextures.Add(Piece->GetArtTexture()); SavedMaterials.Add(Piece->GetMaterial(0));
    }
    TInlineComponentArray<UStaticMeshComponent*> Geometry(Arena);
    for(auto* Piece:Geometry)if(Piece->ComponentHasTag(TEXT("SanctuaryFloor")))Floor=Piece;
    if(!TestNotNull(TEXT("Analytic ritual overlay above the constructed courtyard"),Floor)||!TestNotNull(TEXT("Armory scenery"),Armory)) return false;
    TestTrue(TEXT("The courtyard overlay uses the original lobby material"),Floor->GetMaterial(0)&&
        Floor->GetMaterial(0)->GetBaseMaterial()->GetName()==TEXT("M_LobbyCourt"));
    TestTrue(TEXT("Courtyard paving remains in the gameplay ground plane"),
        Floor->GetComponentRotation().Equals(FRotator::ZeroRotator,.01f));
    TestTrue(TEXT("Upright armory faces the approved production camera"),
        FVector::DotProduct(Armory->GetUpVector(),RogueWorldProjection::TowardCamera())>.999f);
    for(URogueArtSpriteComponent* Piece:Art)
    {
        TestTrue(TEXT("The courtyard draws behind every upright prop and ambient effect regardless of distance"),
            Floor->TranslucencySortPriority<Piece->TranslucencySortPriority);
    }

    CollectGarbage(RF_NoFlags,true);
    TestEqual(TEXT("Garbage collection retains every sanctuary component"),Arena->GetActivePieceCount(),OriginalCount);
    TestTrue(TEXT("The constructed courtyard overlay stays registered after collection"),IsValid(Floor)&&Floor->IsRegistered()&&Floor->GetMaterial(0));
    for(int32 Index=0;Index<SavedArt.Num();++Index)
    {
        URogueArtSpriteComponent* Piece=SavedArt[Index].Get();
        if(!TestNotNull(TEXT("Scenery component survives collection"),Piece)) continue;
        TestTrue(TEXT("Scenery stays registered and visible"),Piece->IsRegistered()&&Piece->IsVisible());
        TestTrue(TEXT("Texture ownership survives collection"),SavedTextures[Index].IsValid()&&Piece->GetArtTexture()==SavedTextures[Index].Get());
        TestTrue(TEXT("Material ownership survives collection"),SavedMaterials[Index].IsValid()&&Piece->GetMaterial(0)==SavedMaterials[Index].Get());
        TestNotNull(TEXT("Scenery has a live dynamic material"),Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)));
    }
    Arena->SetSanctuary(false);
    Arena->SetSanctuary(true);
    TestEqual(TEXT("Returning from streamed terrain reconstructs the same complete courtyard"),Arena->GetActivePieceCount(),OriginalCount);
    TInlineComponentArray<UStaticMeshComponent*> Rebuilt(Arena);
    int32 Backgrounds=0;
    for(UStaticMeshComponent* Piece:Rebuilt)
        if(Piece->ComponentHasTag(TEXT("SanctuaryFloor")))
        {
            ++Backgrounds;
            TestTrue(TEXT("The rebuilt floor retains its background layer"),Piece->TranslucencySortPriority<0);
        }
    TestEqual(TEXT("Exactly one authored courtyard floor is rebuilt"),Backgrounds,1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWorldSiteVisualLifecycleTest,"ProjectRogue.Refinement.WorldSiteBodyVisibilityAndFallback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWorldSiteVisualLifecycleTest::RunTest(const FString& Parameters)
{
    if(!GEngine) return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!World) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    TArray<TWeakObjectPtr<ARogueWorldInteractable>> Sites;
    for(int32 Kind=0;Kind<=static_cast<int32>(ERogueWorldSite::RelicGuardian);++Kind)
    {
        auto* Site=World->SpawnActor<ARogueWorldInteractable>(FVector(Kind*250,0,0),FRotator::ZeroRotator);
        if(!TestNotNull(TEXT("World site visual fixture"),Site)) return false;
        Site->Initialize(FIntPoint(Kind,10),static_cast<ERogueWorldSite>(Kind),false);
        TestTrue(TEXT("Every fresh site has a visible body"),Site->HasVisibleBody());
        if(Kind!=0) TestTrue(TEXT("Authored non-treasure sites load their body texture and dynamic material"),Site->IsUsingImportedBody());
        Site->SetConsumed();
        TestTrue(TEXT("Consumed sites stay visible but cannot retain interaction focus"),Site->HasVisibleBody()&&Site->bConsumed&&!Site->IsInteractionFocused());
        TestEqual(TEXT("Consumed body remains fully opaque"),Site->Art->GetArtTint().A,1.f);
        TestTrue(TEXT("Consumed body retains readable contrast against dark terrain"),Site->Art->GetArtTint().R>=.5f);
        Site->SetOutcome(false);
        TestTrue(TEXT("Failed trial body remains visible"),Site->HasVisibleBody());
        Site->SetOutcome(true);
        TestTrue(TEXT("Completed trial body remains visible"),Site->HasVisibleBody());
        Site->Initialize(Site->SiteId,Site->Kind,true);
        TestTrue(TEXT("Reconstruction of a consumed site preserves its body and used state"),Site->HasVisibleBody()&&Site->bConsumed);
        Sites.Add(Site);AddInfo(Site->GetVisualDiagnostic());
    }
    CollectGarbage(RF_NoFlags,true);
    for(const auto& Weak:Sites)
    {
        TestTrue(TEXT("Site bodies and their retained assets survive garbage collection"),Weak.IsValid()&&Weak->HasVisibleBody());
    }
    ARogueWorldInteractable* Shrine=Sites[static_cast<int32>(ERogueWorldSite::Shrine)].Get();
    if(!Shrine) return false;
    Shrine->Art->SetArt(nullptr,FVector2D::ZeroVector,FVector2D(1,1),180,195);
    Shrine->RefreshPresentationVisibility();
    TestTrue(TEXT("A missing imported shrine texture leaves a real legacy body instead of only a halo"),Shrine->HasVisibleBody()&&Shrine->Sprite->IsVisible()&&!Shrine->Art->IsVisible());
    Shrine->Initialize(Shrine->SiteId,ERogueWorldSite::Shrine,false);
    TestTrue(TEXT("A restored texture returns to the original imported shrine body"),Shrine->IsUsingImportedBody()&&!Shrine->Sprite->IsVisible());
    UMaterialInterface* Material=Shrine->Art->GetMaterial(0);
    Shrine->Art->SetMaterial(0,nullptr);Shrine->RefreshPresentationVisibility();
    TestTrue(TEXT("An unavailable authored material also selects the legacy body"),Shrine->HasVisibleBody()&&Shrine->Sprite->IsVisible());
    Shrine->Art->SetMaterial(0,Material);Shrine->RefreshPresentationVisibility();
    const FVector BodyBefore=Shrine->Art->GetComponentLocation();
    Shrine->ApplyWorldOffset(FVector(-15360,7680,0),true);
    TestTrue(TEXT("The shrine body follows one world-origin shift and remains visible"),Shrine->IsUsingImportedBody()&&Shrine->Art->GetComponentLocation().Equals(BodyBefore+FVector(-15360,7680,0),.01));
    return true;
}

#endif
