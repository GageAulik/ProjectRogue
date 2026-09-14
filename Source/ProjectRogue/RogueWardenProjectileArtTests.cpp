#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWardenProjectileArtTest,"ProjectRogue.Lighting.WardenProjectileArtPreservesCombat",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueWardenProjectileArtTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Shot=World->SpawnActor<ARogueProjectile>();auto* Mode=World->SpawnActor<ARogueGameMode>();
    if(!TestNotNull(TEXT("Production projectile"),Shot)||!TestNotNull(TEXT("Transient combat mode"),Mode))return false;
    Mode->Phase=ERoguePhase::Playing;Shot->Mode=Mode;
    const FName Sources[]={TEXT("Enemy.Warden.SoulTithe"),TEXT("Enemy.Warden.RiverOfSouls"),TEXT("Enemy.Warden.Oarbreaker"),TEXT("Enemy.Warden.Volley")};
    for(int32 I=0;I<8;++I)
    {
        const FVector Direction=FVector::ForwardVector.RotateAngleAxis(I*45.f,FVector::UpVector);
        const FVector Origin(200,300,0);Shot->SetActorLocation(Origin);Shot->Initialize(Direction,17,0,true,225);
        const FVector Velocity=Shot->Velocity;const float Lifetime=Shot->RemainingLife,Range=Shot->MaximumTravelDistance;
        Shot->SetDamageSource(Sources[I%4]);
        TestTrue(TEXT("Only a Warden source activates its original soul-bolt art"),Shot->HasWardenSoulVisual());
        TestEqual(TEXT("Source assignment does not change hostile hit radius"),Shot->GetHitRadius(),16.f);
        TestTrue(TEXT("Art selection preserves damage, speed, lifetime and range"),Shot->Damage==17&&Shot->Velocity==Velocity&&Shot->RemainingLife==Lifetime&&Shot->MaximumTravelDistance==Range);
        TestEqual(TEXT("Stable damage attribution is preserved"),Shot->GetDamageSource(),Sources[I%4]);
        auto* Texture=Shot->SpellSprite->GetArtTexture();
        if(TestNotNull(TEXT("Original soul-bolt texture is imported"),Texture))
        {
            TestTrue(TEXT("The correct production art is loaded"),Texture->GetPathName().Contains(TEXT("/WardenProjectile/T_WardenSoulBolt")));
            TestTrue(TEXT("Nearest sampling preserves coarse pixel edges"),Texture->Filter==TF_Nearest);
            TestTrue(TEXT("New hostile art replaces the tiny generic glyph"),Shot->SpellSprite->IsVisible()&&!Shot->Sprite->IsVisible());
        }
        const FVector2D CoreError=RogueWorldProjection::ScreenDirection(Shot->GetWardenVisualCoreLocation()-Origin);
        TestTrue(TEXT("Visible circular core stays at the projected swept collision center in every direction"),CoreError.IsNearlyZero(.01));
        const FVector2D VisualDirection=RogueWorldProjection::ScreenDirection(Shot->SpellSprite->GetComponentQuat().GetAxisX()).GetSafeNormal();
        TestTrue(TEXT("The short tail follows behind the actual travel heading"),FVector2D::DotProduct(VisualDirection,RogueWorldProjection::ScreenDirection(Direction).GetSafeNormal())>.999);
        const FVector Scale=Shot->SpellSprite->GetComponentScale();
        TestTrue(TEXT("Measured dangerous core has the same32-unit diameter as the hit circle"),FMath::IsNearlyEqual(float(Scale.Y*100*608/634),32.f,.01f));
        Shot->Tick(.02f);
        TestTrue(TEXT("Production movement still advances by the unchanged velocity"),Shot->GetActorLocation().Equals(Origin+Velocity*.02f,.001));
        TestTrue(TEXT("Presentation survives the actual movement tick"),Shot->HasWardenSoulVisual()&&Shot->SpellSprite->IsVisible());
        const FVector Shift(15360,-30720,0);Shot->ApplyWorldOffset(Shift,true);
        TestTrue(TEXT("Rebasing preserves the visible core's alignment"),RogueWorldProjection::ScreenDirection(Shot->GetWardenVisualCoreLocation()-Shot->GetActorLocation()).IsNearlyZero(.01));
    }
    Shot->Initialize(FVector::ForwardVector,17,0,true,225);Shot->SetDamageSource(TEXT("Enemy.Archer.Volley"));Shot->SetAppearance(TEXT("Arrow"),76,30,true);
    TestTrue(TEXT("Ordinary hostile archers retain their existing arrow"),!Shot->HasWardenSoulVisual()&&Shot->Sprite->IsVisible()&&!Shot->SpellSprite->IsVisible()&&Shot->Sprite->SpriteName==TEXT("Arrow"));
    Shot->InitializeWeapon(FVector::ForwardVector,17,0,ERogueWeapon::Bow,1,700);Shot->SetDamageSource(TEXT("Enemy.Warden.SoulTithe"));
    TestTrue(TEXT("A friendly projectile cannot acquire hostile art from source text"),!Shot->HasWardenSoulVisual()&&!Shot->IsHostileProjectile()&&Shot->Sprite->SpriteName==TEXT("Arrow"));
    return true;
}
#endif
