#if WITH_DEV_AUTOMATION_TESTS

#include "RogueEnvironmentLayout.h"
#include "RogueExpedition.h"
#include "RogueWorldInteraction.h"
#include "RogueArena.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnvironmentGenerationTest,"ProjectRogue.Environment.SeededCompositionAndConnectedLanes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEnvironmentGenerationTest::RunTest(const FString& Parameters)
{
    using namespace RogueEnvironmentLayout;
    TSet<uint32> SeedSignatures;int32 PropCount=0,BlockerCount=0;
    for(int32 Seed=0;Seed<32;++Seed)
    {
        SeedSignatures.Add(Generate({2,-3},Seed,{}).Signature);
        for(int32 Y=-6;Y<=6;++Y)for(int32 X=-6;X<=6;++X)
        {
            const FIntPoint Key(X,Y);TArray<FReservation> Reserved;
            for(int32 NY=-1;NY<=1;++NY)for(int32 NX=-1;NX<=1;++NX)
            {
                ERogueWorldSite Kind;FVector P;
                if(URogueExpedition::DescribeSite(Key+FIntPoint(NX,NY),Kind,P))
                    Reserved.Add({{P.X+NX*1536,P.Y+NY*1536},URogueExpedition::IsTrial(Kind)?640.f:245.f});
            }
            ERogueWorldSite SiteKind;FVector SitePosition;
            const bool HasSite=URogueExpedition::DescribeSite(Key,SiteKind,SitePosition);
            const int32 SiteCost=SiteComponentReservation(HasSite,HasSite&&URogueExpedition::IsTrial(SiteKind));
            const FLayout A=Generate(Key,Seed,Reserved,SiteCost),B=Generate(Key,Seed,Reserved,SiteCost);
            if(A.Signature!=B.Signature){AddError(TEXT("Same logical coordinate and run seed generated different layouts"));return false;}
            if(RenderedPieceEstimate(A,SiteCost)>MaximumRenderedPieces){AddError(TEXT("Generated chunk exceeds its deterministic rendered-component budget"));return false;}
            const auto Neighbor=Generate(Key+FIntPoint(0,1),Seed,{});
            if(A.bRiver!=Neighbor.bRiver||A.RiverX!=Neighbor.RiverX){AddError(TEXT("River ends do not match north/south chunk seams"));return false;}
            TArray<FProp> Earlier;
            for(const FProp& P:A.Props)
            {
                const float Radius=FMath::Max(P.BlockerRadius,P.Size.X*.22f);
                if(!CanPlace(P.Position,Radius,Reserved,Earlier))
                {AddError(FString::Printf(TEXT("Seed %d chunk %d,%d has overlapping, blocked-lane, or reserved-site decoration"),Seed,X,Y));return false;}
                if(A.bRiver&&FMath::Abs(P.Position.X-A.RiverX)<175.f+Radius)
                {AddError(TEXT("Blocking scenery intersects the fordable river"));return false;}
                Earlier.Add(P);++PropCount;if(P.BlockerRadius>0)++BlockerCount;
            }
        }
    }
    TestTrue(TEXT("Different run seeds yield visibly different modular layouts"),SeedSignatures.Num()>28);
    TestTrue(TEXT("Broad seed sample populates actual scenery and physical footprints"),PropCount>20000&&BlockerCount>5000);
    const FLayout Fallback=Generate({0,0},17,{{FVector2D::ZeroVector,10000}});
    TestEqual(TEXT("Impossible decoration falls back to an open connected chunk"),Fallback.Props.Num(),0);
    TestTrue(TEXT("Fallback has no forced landmark in reserved space"),Fallback.Clearing.IsNearlyZero());
    AddInfo(FString::Printf(TEXT("Validated 5408 seeded chunks, %d props and %d blockers"),PropCount,BlockerCount));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnvironmentDensityRegressionTest,"ProjectRogue.Environment.Seed988079982RenderedBudgetRegression",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEnvironmentDensityRegressionTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    // This exact run seed previously reached 1203 live meshes on the normal
    // hundred-jump streaming route. Inspect real components, including shadows
    // and flipbooks, rather than only the generator's predicted prop count.
    ARogueArena* Arena=World->SpawnActor<ARogueArena>();if(!Arena)return false;
    Arena->DecorationSeed=988079982;Arena->SetSanctuary(false);
    int32 Maximum=0;
    for(int32 Jump=0;Jump<100;++Jump)
    {
        const float Sign=Jump%2==0?1.f:-1.f;
        const FVector Position(Sign*(Jump+10)*ARogueArena::ChunkSize+321.f,((Jump%7)-3)*5.f*ARogueArena::ChunkSize+123.f,0);
        Arena->RefreshStreaming(Position,true);Maximum=FMath::Max(Maximum,Arena->GetActivePieceCount());
        TArray<FIntPoint> Keys;Arena->GetActiveChunkKeys(Keys);
        if(Keys.Num()!=25){AddError(TEXT("The full 25-chunk streaming window was not retained"));return false;}
        for(const FIntPoint Key:Keys)
            if(Arena->GetChunkRenderedPieceCount(Key)>RogueEnvironmentLayout::MaximumRenderedPieces)
            {AddError(FString::Printf(TEXT("Seed 988079982 chunk %d,%d exceeds the actual rendered component budget"),Key.X,Key.Y));return false;}
        TInlineComponentArray<UStaticMeshComponent*> Components(Arena);
        int32 Registered=0;for(const auto* C:Components)if(IsValid(C)&&C->IsRegistered())++Registered;
        if(Registered>=1200||Arena->GetActivePieceCount()>=1200)
        {AddError(TEXT("Seed 988079982 regressed beyond the existing live/registered mesh ceiling"));return false;}
    }
    TestTrue(TEXT("Optional decoration keeps the exact regression seed below the original 1200-piece ceiling"),Maximum<1200);
    AddInfo(FString::Printf(TEXT("Seed 988079982 over 100 streamed jumps: maximum %d real rendered pieces"),Maximum));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnvironmentParallaxTest,"ProjectRogue.Environment.ForegroundBoundsAndSmoothReveal",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEnvironmentParallaxTest::RunTest(const FString& Parameters)
{
    using namespace RogueEnvironmentLayout;
    const FVector2D Focus(800,450),Radii(200,150);
    TestTrue(TEXT("A wide canopy fades even when its center sits outside the reveal region"),RevealOpacity(FBox2D({50,300},{850,580}),Focus,Radii)<.15f);
    TestEqual(TEXT("A distant foreground element stays opaque"),RevealOpacity(FBox2D({10,10},{100,100}),Focus,Radii),1.f);
    const float Edge=RevealOpacity(FBox2D({900,350},{1050,550}),Focus,Radii);
    TestTrue(TEXT("The reveal edge has a gradual opacity transition"),Edge>.12f&&Edge<1.f);
    TestEqual(TEXT("Unprojected bounds stay visible"),RevealOpacity(FBox2D(ForceInit),Focus,Radii),1.f);
    float At30=1,At120=1;
    for(int32 I=0;I<30;++I)At30=EaseOpacity(At30,.12f,1.f/30.f);
    for(int32 I=0;I<120;++I)At120=EaseOpacity(At120,.12f,1.f/120.f);
    TestTrue(TEXT("Fade timing remains frame-rate independent"),FMath::IsNearlyEqual(At30,At120,.0001f));
    TestTrue(TEXT("One frame fades without popping directly to the target"),EaseOpacity(1,.12f,1.f/60.f)>.8f);
    TestTrue(TEXT("Leaving the center gradually restores opacity"),EaseOpacity(.12f,1.f,.1f)>.12f&&EaseOpacity(.12f,1.f,.1f)<1);
    return true;
}

#endif
