#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProjectile.h"
#include "RogueEnemy.h"
#include "RogueCasterProjectileArt.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCasterProjectileArtTest,"ProjectRogue.Art.CasterProjectileAnimationPreservesCombat",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCasterProjectileArtTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Mode=World->SpawnActor<ARogueGameMode>();auto* Shot=World->SpawnActor<ARogueProjectile>();
    Mode->Phase=ERoguePhase::Playing;Shot->Mode=Mode;
    for(int32 Heading=0;Heading<8;++Heading)
    {
        const FVector Direction=FVector::ForwardVector.RotateAngleAxis(Heading*45.f,FVector::UpVector),Origin(1000,1000,0);
        Shot->SetActorLocation(Origin);Shot->Initialize(Direction,19,0,true,330);Shot->SetDamageSource(TEXT("Enemy.Caster.Volley"));
        const FVector Velocity=Shot->Velocity;const float Life=Shot->RemainingLife,Range=Shot->MaximumTravelDistance;
        Shot->SetCasterProjectileVisual();
        TestTrue(TEXT("Caster art imported and enabled"),Shot->HasCasterProjectileVisual()&&Shot->SpellSprite->GetArtTexture()&&Shot->SpellSprite->IsVisible()&&!Shot->Sprite->IsVisible());
        TestTrue(TEXT("Art does not alter projectile damage, velocity, lifetime, range or radius"),Shot->Damage==19&&Shot->Velocity==Velocity&&Shot->RemainingLife==Life&&Shot->MaximumTravelDistance==Range&&Shot->Radius==16);
        if(auto* Texture=Shot->SpellSprite->GetArtTexture())TestTrue(TEXT("Nearest-sampled original caster texture"),Texture->Filter==TF_Nearest&&Texture->GetPathName().Contains(TEXT("CasterProjectile/T_EmberBolt")));
        for(int32 Frame=0;Frame<4;++Frame)
        {
            Shot->SpellAge=Frame/10.f+.001f;Shot->UpdateCasterProjectileVisual(0);
            TestEqual(TEXT("Each authored flicker frame is selected"),Shot->GetSpellFrameIndex(),Frame);
            TestTrue(TEXT("Visible core remains on collision center in every heading and frame"),RogueWorldProjection::ScreenDirection(Shot->GetCasterVisualCoreLocation()-Origin).IsNearlyZero(.01));
            const FVector2D Facing=RogueWorldProjection::ScreenDirection(Shot->SpellSprite->GetComponentQuat().GetAxisX()).GetSafeNormal();
            TestTrue(TEXT("Short tail follows projected travel"),FVector2D::DotProduct(Facing,RogueWorldProjection::ScreenDirection(Direction).GetSafeNormal())>.999);
        }
        Shot->UpdateCasterProjectileVisual(.1f);TestEqual(TEXT("Flicker loops without replacing the sprite"),Shot->GetSpellFrameIndex(),0);
        Shot->Tick(.01f);TestTrue(TEXT("Actual projectile tick preserves velocity"),Shot->GetActorLocation().Equals(Origin+Velocity*.01f,.001));
        Shot->ApplyWorldOffset(FVector(15360,-30720,0),true);
        TestTrue(TEXT("Core stays aligned after world rebase"),RogueWorldProjection::ScreenDirection(Shot->GetCasterVisualCoreLocation()-Shot->GetActorLocation()).IsNearlyZero(.01));
    }
    Shot->Initialize(FVector::ForwardVector,10,0,true,330);Shot->SetDamageSource(TEXT("Enemy.Warden.Volley"));Shot->SetCasterProjectileVisual();
    TestTrue(TEXT("Warden retains its distinct soul bolt"),Shot->HasWardenSoulVisual()&&!Shot->HasCasterProjectileVisual());
    Shot->InitializeWeapon(FVector::ForwardVector,10,0,ERogueWeapon::Staff,1,700);Shot->SetCasterProjectileVisual();
    TestTrue(TEXT("Friendly staff bolt retains purple weapon art"),!Shot->HasCasterProjectileVisual()&&!Shot->IsHostileProjectile()&&Shot->SpellSprite->GetArtTexture()&&Shot->SpellSprite->GetArtTexture()->GetPathName().Contains(TEXT("Host/T_BasicProjectiles")));
    Shot->Initialize(FVector::ForwardVector,10,0,true,330);Shot->SetAppearance(TEXT("Arrow"),76,30,true);
    TestTrue(TEXT("Reinitialization clears caster animation for arrows"),!Shot->HasCasterProjectileVisual()&&Shot->Sprite->IsVisible()&&Shot->Sprite->SpriteName==TEXT("Arrow"));
    Shot->Destroy();
    // Exercise the real producer, including extra-projectile fans and both casters.
    Mode->RunDifficulty.ExtraProjectiles=2;
    for(int32 Kind:{2,11,7})
    {
        auto* Enemy=World->SpawnActor<ARogueEnemy>();Enemy->Mode=Mode;Enemy->Kind=Kind;Enemy->ContactDamage=12;
        Enemy->FireOrb(FVector::ForwardVector,330,Kind==7?FName(TEXT("Arrow")):FName(TEXT("Orb")));
        int32 Count=0;
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())
        {
            ++Count;TestEqual(TEXT("Production caster routing excludes the archer"),It->HasCasterProjectileVisual(),Kind!=7);
            // 12.f * 1.2f is one float ULP above the 14.4f literal. Preserve
            // the authored 20% volley bonus with an explicit numerical tolerance.
            TestTrue(FString::Printf(TEXT("Producer retains 14.4 damage (actual %.9f)"),It->Damage),FMath::IsNearlyEqual(It->Damage,14.4f,.00001f));
            TestEqual(TEXT("Producer retains the exact 16-unit hit radius"),It->Radius,16.f);
            It->Destroy();
        }
        TestEqual(TEXT("Difficulty fan count is unchanged"),Count,3);Enemy->Destroy();
    }
    return true;
}
#endif
