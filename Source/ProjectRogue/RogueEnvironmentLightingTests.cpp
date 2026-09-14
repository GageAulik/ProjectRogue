#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueEnvironmentLighting.h"
#include "RogueEnvironmentLayout.h"
#include "RogueLightingSubsystem.h"
#include "RogueWorldInteraction.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnvironmentLightingTest,"ProjectRogue.Lighting.EnvironmentGroundingAndBaseline",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueEnvironmentLightingTest::RunTest(const FString& Parameters)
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
    if(!TestNotNull(TEXT("Production lighting switch"),Enabled))return false;
    Enabled->Set(1,ECVF_SetByCode);
    auto* Arena=World->SpawnActor<ARogueArena>();if(!Arena)return false;
    Arena->BuildArena();
    const int32 OriginalPieces=Arena->GetActivePieceCount();
    int32 Checked=0;
    for(auto& Scenery:Arena->SanctuaryScenery)
    {
        auto* Shadow=Scenery.Shadow.Get();if(!Shadow)continue;
        auto* Material=Cast<UMaterialInstanceDynamic>(Shadow->GetMaterial(0));
        if(!TestNotNull(TEXT("A real scenery shadow has its material"),Material))return false;
        TestTrue(TEXT("Imported silhouettes replace the previous circular blobs"),Scenery.bDirectionalShadow);
        // Recover atlas coordinates from the actual mesh transform and shader
        // parameters. Its measured paint anchor must map to the logical foot.
        const FVector Local=Shadow->GetRelativeTransform().InverseTransformPosition(Scenery.Foot+FVector(0,0,.25f));
        const double U=Local.X/100.+.5,V=1.-(Local.Y/100.+.5);
        const float WidthScale=Material->K2_GetScalarParameterValue(TEXT("ShadowWidthScale"));
        const float Shear=Material->K2_GetScalarParameterValue(TEXT("ShadowShear"));
        const double AtlasU=(U-.5)*WidthScale+.5+(V-.5)*Shear;
        TestTrue(TEXT("The atlas foot is pinned to the gameplay anchor"),FVector2D(AtlasU,V).Equals(Scenery.ShadowAnchor,.0001));
        const double TopU=.5+(Scenery.ShadowAnchor.X-.5+.5*Shear)/WidthScale;
        const FVector Tip=Shadow->GetRelativeTransform().TransformPosition(FVector((TopU-.5)*100.,50.,0));
        const FVector2D ScreenDelta=RogueWorldProjection::ScreenDirection(Tip-Scenery.Foot);
        TestTrue(TEXT("Upper-left light projects the tall silhouette down and right"),ScreenDelta.X>0&&ScreenDelta.Y>0);
        TestTrue(TEXT("Projected shadows stay horizontal and non-colliding"),FMath::IsNearlyEqual(Tip.Z,.25,.0001)&&Shadow->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        if(auto* Extra=Scenery.SecondFootShadow.Get())TestFalse(TEXT("The arch does not add its old blobs over the silhouette"),Extra->IsVisible());
        const float FullOpacity=Material->K2_GetVectorParameterValue(TEXT("Tint")).A;
        RogueEnvironmentLighting::SetOpacity(Shadow,.28f,true);
        TestTrue(TEXT("Foreground reveal also fades the projected shadow"),FMath::IsNearlyEqual(Material->K2_GetVectorParameterValue(TEXT("Tint")).A,FullOpacity*.28f,.0001f));
        ++Checked;
    }
    TestTrue(TEXT("The test covers varied real sanctuary props and the blessing altar"),Checked>12);
    if(auto* Lighting=World->GetSubsystem<URogueLightingSubsystem>())
        TestTrue(TEXT("Sanctuary portals, torches, candles and the golden ray register local illumination"),Lighting->GetSourceCount()>=8);

    Enabled->Set(0,ECVF_SetByCode);
    for(auto& Scenery:Arena->SanctuaryScenery)
    {
        if(!Scenery.Shadow.IsValid())continue;
        FRogueArtRegion Region;Region.UVMin=Scenery.ShadowUVMin;Region.UVSize=Scenery.ShadowUVSize;Region.Anchor=Scenery.ShadowAnchor;
        Arena->ConfigureSceneryShadow(Scenery,Region);
        TestFalse(TEXT("Live before-comparison returns to the original contact shadows"),Scenery.bDirectionalShadow);
        TestTrue(TEXT("Original contact location is restored without moving the prop"),Scenery.Shadow->GetRelativeLocation().Equals(Scenery.Foot+Scenery.ShadowFootOffset+FVector(0,0,.25f),.001));
        if(auto* Extra=Scenery.SecondFootShadow.Get())TestTrue(TEXT("Original two-pier arch contacts return for baseline"),Extra->IsVisible());
    }
    TestEqual(TEXT("Toggling lighting never creates additional scenery meshes"),Arena->GetActivePieceCount(),OriginalPieces);
    Arena->DecorationSeed=988079982;Arena->SetSanctuary(false);
    const int32 BaselinePieces=Arena->GetActivePieceCount();
    TArray<FIntPoint> Keys;Arena->GetActiveChunkKeys(Keys);
    TMap<FIntPoint,uint32> Signatures;
    for(FIntPoint Key:Keys)Signatures.Add(Key,Arena->GetChunkLayoutSignature(Key));
    Enabled->Set(1,ECVF_SetByCode);
    Arena->SetSanctuary(true);Arena->SetSanctuary(false);
    TestEqual(TEXT("Lighting adds no meshes to streamed scenery"),Arena->GetActivePieceCount(),BaselinePieces);
    for(FIntPoint Key:Keys)
    {
        TestEqual(TEXT("Lighting preserves deterministic chunk composition"),Arena->GetChunkLayoutSignature(Key),Signatures[Key]);
        TestTrue(TEXT("Actual chunk components retain the 47-piece budget"),Arena->GetChunkRenderedPieceCount(Key)<=RogueEnvironmentLayout::MaximumRenderedPieces);
    }
    auto* Site=World->SpawnActor<ARogueWorldInteractable>();
    if(TestNotNull(TEXT("Streamed shrine fixture"),Site))
    {
        Site->Initialize({0,0},ERogueWorldSite::Shrine,false);
        TestTrue(TEXT("A streamed shrine has a grounded shadow"),Site->GroundShadow->IsVisible());
        const FVector SourceBefore=Site->Flame->GetComponentLocation(),ShadowBefore=Site->GroundShadow->GetComponentLocation();
        const FVector Shift(15360,-30720,0);Site->ApplyWorldOffset(Shift,false);
        TestTrue(TEXT("Streamed light attachment rebases exactly with its owner"),Site->Flame->GetComponentLocation().Equals(SourceBefore+Shift,.001));
        TestTrue(TEXT("Streamed shrine shadow rebases exactly with its owner"),Site->GroundShadow->GetComponentLocation().Equals(ShadowBefore+Shift,.001));
        const auto* Lighting=World->GetSubsystem<URogueLightingSubsystem>();const int32 Sources=Lighting?Lighting->GetSourceCount():0;
        Site->SetConsumed();Site->SetOutcome(true);
        if(Lighting)TestEqual(TEXT("Consumed/revisited site light updates do not duplicate sources"),Lighting->GetSourceCount(),Sources);
        Enabled->Set(0,ECVF_SetByCode);Site->Tick(.1f);
        TestFalse(TEXT("Baseline hides the newly added site shadow"),Site->GroundShadow->IsVisible());
    }
    return true;
}
#endif
