#if WITH_DEV_AUTOMATION_TESTS

#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldInteraction.h"
#include "RogueWorldProjection.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyProp.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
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
    auto* Prop=World->SpawnActor<ARogueLobbyProp>();
    if(!TestNotNull(TEXT("Independently placed prop fixture"),Prop))return false;
    Prop->LayerId=TEXT("EditableFixture");Prop->ServiceId=TEXT("Forge");
    Prop->Material=UMaterial::GetDefaultMaterial(MD_Surface);
    Prop->NativeSize=FVector2D(116,114);Prop->Pivot=FVector2D(.5,.9);
    Prop->InteractionOffset=FVector(35,60,0);
    const FTransform Authored(FRotator(0,31,0),FVector(137,-94,0),FVector(1.25,.8,1));
    Prop->SetActorTransform(Authored);Prop->RefreshArt();
    auto* SavedBody=Prop->Body.Get();
    Arena->SetSanctuary(true);
    const auto CheckPresentation=[&,this](const TCHAR* Stage)
    {
        const FString Prefix=FString(Stage)+TEXT(": ");
        TestTrue(Prefix+TEXT("authored scene activation is registered"),Arena->Tags.Contains(TEXT("LobbyAuthoredActive")));
        TestTrue(Prefix+TEXT("manual actor location, rotation and scale remain authoritative"),Prop->GetActorTransform().Equals(Authored,.001));
        TestTrue(Prefix+TEXT("the independent prop remains visible in the lobby"),!Prop->IsHidden()&&Prop->Body->IsVisible());
        TestTrue(Prefix+TEXT("the body remains the same independently owned component"),Prop->Body==SavedBody&&SavedBody->GetOwner()==Prop&&SavedBody->IsRegistered());
        TestTrue(Prefix+TEXT("render art does not block movement"),SavedBody->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        TestTrue(Prefix+TEXT("child canvas dimensions retain the three-unit native scale"),
            SavedBody->GetRelativeScale3D().Equals(FVector(3.48,3.42,1),.001));
        const FVector Expected=Authored.TransformPosition(RogueWorldProjection::AnchorOffset(348,342,Prop->Pivot));
        TestTrue(Prefix+TEXT("the art center follows the edited actor and its foot pivot"),SavedBody->GetComponentLocation().Equals(Expected,.01));
        TestTrue(Prefix+TEXT("interaction offsets follow edited actor rotation and scale"),
            Prop->GetInteractionPosition().Equals(Authored.TransformPosition(Prop->InteractionOffset),.001));
        int32 Floors=0;
        TInlineComponentArray<UProceduralMeshComponent*> Geometry(Arena);
        for(auto* Piece:Geometry)
        {
            if(!Piece->ComponentHasTag(TEXT("SanctuaryFloor")))continue;
            ++Floors;
            TestTrue(Prefix+TEXT("independent support floor is hidden registered query geometry"),
                Piece->IsRegistered()&&(!Piece->IsVisible()||Piece->bHiddenInGame)&&
                Piece->GetCollisionEnabled()==ECollisionEnabled::QueryOnly&&Piece->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block&&
                Piece->ContainsPhysicsTriMeshData(true));
            int32 Triangles=0;
            for(int32 Index=0;Index<Piece->GetNumSections();++Index)
                if(const auto* Section=Piece->GetProcMeshSection(Index))
                {
                    Triangles+=Section->ProcIndexBuffer.Num()/3;
                    TestTrue(Prefix+TEXT("support floor retains collision"),Section->bEnableCollision);
                }
            TestTrue(Prefix+TEXT("support floor has actual triangles"),Triangles>0);
        }
        TestEqual(Prefix+TEXT("one independent physical floor"),Floors,1);
    };
    CheckPresentation(TEXT("Initial authored lobby"));
    const TWeakObjectPtr<UMaterialInterface> SavedMaterial=SavedBody->GetMaterial(0);
    CollectGarbage(RF_NoFlags,true);
    TestTrue(TEXT("Independent material survives garbage collection"),SavedMaterial.IsValid()&&SavedBody->GetMaterial(0)==SavedMaterial.Get());
    CheckPresentation(TEXT("After garbage collection"));
    Prop->OnConstruction(Prop->GetActorTransform());Prop->RefreshArt();
    CheckPresentation(TEXT("After repeated construction and refresh"));
    Arena->BuildArena();
    CheckPresentation(TEXT("After terrain manager rebuild"));
    Arena->SetSanctuary(false);
    TestTrue(TEXT("Leaving hides independent lobby artwork without destroying it"),Prop->IsHidden()&&Prop->Body==SavedBody&&SavedBody->IsRegistered());
    TestTrue(TEXT("Leaving preserves manual actor transforms"),Prop->GetActorTransform().Equals(Authored,.001));
    Arena->SetSanctuary(true);
    CheckPresentation(TEXT("After expedition return"));
    AddInfo(TEXT("Construction, GC, terrain rebuild and lobby transitions preserve authored actor transforms; a separate fresh commandlet verifies serialized save/reopen persistence."));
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
