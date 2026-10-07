#if WITH_DEV_AUTOMATION_TESTS
#include "RogueVFX.h"
#include "RogueArtSpriteComponent.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueSpriteComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueVFXTests
{
    struct FWorld
    {
        UWorld* World=nullptr; ARogueGameMode* Mode=nullptr;
        FWorld()
        {
            const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
            FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
            // No game-instance initialization: this fixture cannot load or write a human profile.
            UGameInstance* GI=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=GI; World->SetGameInstance(GI);
            World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
            World->SetGameMode(FURL()); Mode=World->GetAuthGameMode<ARogueGameMode>();
            ARogueHero* Hero=World->SpawnActor<ARogueHero>();
            World->InitializeActorsForPlay(FURL()); World->BeginPlay(); Mode->Hero=Hero;
            Mode->Progression=NewObject<URogueProgression>(GI); Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));
            Mode->StartRun(); Mode->Hero->SetActorLocation(FVector::ZeroVector); Mode->RunRandom.Initialize(4391);
        }
        ~FWorld() { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
    };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueVFXCatalogTest,"ProjectRogue.Refinement.All61PowersHaveSchoolAnimationMappings",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueVFXCatalogTest::RunTest(const FString& Parameters)
{
    const auto& Catalog=URogueDivinity::GetDefinitions(); const auto& Mapping=ARogueVFXSystem::PowerMappings();
    TestTrue(TEXT("Visual catalog retains legacy effects and new combat powers"),Mapping.Num()>=69);
    TSet<FName> Seen; TSet<int32> Styles;
    for(int32 Index=0;Index<Catalog.Num();++Index)
    {
        const auto& Power=Catalog[Index];
        if(Index>=61 && URogueDivinity::GetCategory(Power.Id)!=ERoguePowerCategory::Power) continue;
        const auto* Art=ARogueVFXSystem::FindPower(Power.Id);
        if(!TestNotNull(*FString::Printf(TEXT("Mapping for %s"),*Power.Id.ToString()),Art)) continue;
        if(Index<61)TestEqual(TEXT("Legacy art uses its established school palette"),int32(Art->School),Power.SchoolIndex);
        TestFalse(TEXT("Every power documents an actual runtime trigger"),Art->Trigger.IsEmpty());
        TestFalse(TEXT("Every power documents its visual identity"),Art->Presentation.IsEmpty());
        Seen.Add(Art->PowerId); Styles.Add(int32(Art->Style));
    }
    TestEqual(TEXT("All69 legacy and new combat effect IDs have mappings"),Seen.Num(),69);
    TestTrue(TEXT("Effects use varied geometry and motion, not one recolored ring"),Styles.Num()>=12);
    for(int32 School=0;School<9;++School) for(int32 Row=0;Row<4;++Row)
    {
        FVector2D PreviousSize;
        for(int32 Frame=0;Frame<8;++Frame)
        {
            FVector2D UV,Size; ARogueVFXSystem::GetFrameRegion(static_cast<ERogueVFXSchool>(School),Row,Frame,UV,Size);
            TestTrue(TEXT("Frame sampling stays inside its own atlas cell"),UV.X>Frame*.125 && UV.Y>Row*.25 && UV.X+Size.X<(Frame+1)*.125 && UV.Y+Size.Y<(Row+1)*.25);
            if(Frame>0) TestTrue(TEXT("Row margins preserve stable pivot and dimensions"),Size.Equals(PreviousSize,1.e-7));
            PreviousSize=Size;
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueVFXTest,"ProjectRogue.Refinement.PooledFramesPauseRebaseAndCleanup",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueVFXTest::RunTest(const FString& Parameters)
{
    RogueVFXTests::FWorld W; auto* V=ARogueVFXSystem::Get(W.World);
    if(!TestNotNull(TEXT("World has a visual renderer"),V)) return false;
    TestTrue(TEXT("Nine school sheets are imported"),V->HasAllSchoolArt());
    TestTrue(TEXT("Only one renderer is created per world"),V==ARogueVFXSystem::Get(W.Mode));
    const float Health=W.Mode->Hero->Health;
    for(const bool bGround:{false,true})for(const bool bWorldHeading:{false,true})for(const float Spin:{-30.f,30.f})
    {
        V->Reset();
        const int32 Index=V->Emit(ERogueVFXSchool::Zeus,bGround?2:0,FVector::ZeroVector,FVector2D(80),1.f,bWorldHeading,25.f,1.f,1.f,Spin);
        if(!TestTrue(TEXT("Directional spin creates its actual pooled renderer"),Index!=INDEX_NONE))return false;
        const FVector BeforeAxis=V->Sprites[Index]->GetComponentQuat().GetAxisX();V->Tick(.1f);
        const FVector AfterAxis=V->Sprites[Index]->GetComponentQuat().GetAxisX();
        const auto* Camera=W.Mode->Hero->Camera.Get();
        const FVector2D Before(FVector::DotProduct(BeforeAxis,Camera->GetRightVector()),-FVector::DotProduct(BeforeAxis,Camera->GetUpVector()));
        const FVector2D After(FVector::DotProduct(AfterAxis,Camera->GetRightVector()),-FVector::DotProduct(AfterAxis,Camera->GetUpVector()));
        TestTrue(TEXT("Both old spin signs produce counterclockwise ground, travel and screen-facing animation"),Before.X*After.Y-Before.Y*After.X<0.f);
    }
    V->Reset();
    ARogueVFXSystem::PlayPower(W.World,TEXT("StaticField"),FVector::ZeroVector,150.f);
    V->Tick(.03f); const auto First=V->GetSnapshot();
    TestTrue(TEXT("Field consists of multiple active authored pieces"),First.ActiveCount>1);
    const int32 AnimatedAtlas=V->Effects.IndexOfByPredicate([](const auto& E){return E.bActive&&!E.bPowerContour&&!E.bPowerThread;});
    if(!TestTrue(TEXT("The native boundary retains an authored animated field layer"),AnimatedAtlas!=INDEX_NONE))return false;
    const FVector2D UV=V->Sprites[AnimatedAtlas]->GetUVMin();
    V->Tick(.16f);
    TestTrue(TEXT("The actual authored field atlas advances over time"),V->Sprites[AnimatedAtlas]->GetUVMin()!=UV);
    TestEqual(TEXT("Purely visual playback cannot damage the hero"),W.Mode->Hero->Health,Health);
    W.Mode->Phase=ERoguePhase::Paused;
    const auto Paused=V->GetSnapshot(); const float FrozenAge=V->Effects[0].Age;
    V->Tick(4.f);
    TestEqual(TEXT("Paused effect age is frozen"),V->Effects[0].Age,FrozenAge);
    TestEqual(TEXT("Paused effects do not expire"),V->GetSnapshot().ActiveCount,Paused.ActiveCount);
    W.Mode->Phase=ERoguePhase::Playing;
    const FVector Before=V->Sprites[0]->GetComponentLocation(), Shift(-32768,32768,0);
    W.Mode->Hero->ApplyWorldOffset(Shift,true); V->ApplyWorldOffset(Shift,true); V->Tick(0.f);
    TestTrue(TEXT("Cached world positions survive rebasing"),V->Sprites[0]->GetComponentLocation().Equals(Before+Shift,.01f));
    V->Reset(); const int32 PoolSize=V->GetSnapshot().PoolCount;
    TestEqual(TEXT("Reset releases all active renderers"),V->GetSnapshot().ActiveCount,0);
    ARogueVFXSystem::Impact(W.World,ERogueVFXSchool::Athena,W.Mode->Hero->GetActorLocation(),45.f);
    TestEqual(TEXT("Reused effect does not allocate a new component"),V->GetSnapshot().PoolCount,PoolSize);
    V->Reset();
    for(int32 I=0;I<700;++I) ARogueVFXSystem::Impact(W.World,ERogueVFXSchool::Artemis,W.Mode->Hero->GetActorLocation(),40.f);
    TestEqual(TEXT("Heavy burst remains capped"),V->GetSnapshot().PoolCount,ARogueVFXSystem::MaximumSprites);
    TestEqual(TEXT("Only the bounded pool is active"),V->GetSnapshot().ActiveCount,ARogueVFXSystem::MaximumSprites);
    TestTrue(TEXT("Excess visual events are safely dropped"),V->GetSnapshot().CapacityDrops>0);
    V->Tick(2.f); TestEqual(TEXT("Burst effects expire"),V->GetSnapshot().ActiveCount,0);
    const int32 Accepted=V->GetSnapshot().Accepted;
    ARogueVFXSystem::Impact(W.World,ERogueVFXSchool::Zeus,W.Mode->Hero->GetActorLocation()+FVector(100000,0,0),40.f);
    TestEqual(TEXT("Offscreen effects do not consume pool slots"),V->GetSnapshot().Accepted,Accepted);
    TestTrue(TEXT("Offscreen culling is observable"),V->GetSnapshot().Culled>0);
    ARogueVFXSystem::Impact(W.World,ERogueVFXSchool::Hades,W.Mode->Hero->GetActorLocation(),40.f);
    W.Mode->Divinity->Reset(); TestEqual(TEXT("Run reset clears all lingering magic"),V->GetSnapshot().ActiveCount,0);
    // Hostile coverage remains on the pre-existing renderer, independent of friendly VFX pooling.
    auto* Warning=W.World->SpawnActor<ARogueCombatEffect>(W.Mode->Hero->GetActorLocation(),FRotator::ZeroRotator);
    Warning->Initialize(FLinearColor::Red,320.f,.5f,false,true);
    TestEqual(TEXT("Hostile warning retains its requested damage diameter"),Warning->Sprite->GetSpriteWidth(),320.f);
    V->Reset(); TestFalse(TEXT("Clearing friendly effects cannot remove hostile warnings"),Warning->IsActorBeingDestroyed());
    const FVector P=W.Mode->Hero->GetActorLocation();
    ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestBirds"),2,P,FVector2D(310),true);
    ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestStone"),3,P+FVector(110,0,0),FVector2D(48),true,0);
    V->Tick(.03f);const int32 PersistentPool=V->GetSnapshot().PoolCount;
    const int32 BirdIndex=V->Effects.IndexOfByPredicate([](const auto& E){return E.bActive&&E.PersistentId==TEXT("TestBirds");});
    const int32 StoneIndex=V->Effects.IndexOfByPredicate([](const auto& E){return E.bActive&&E.PersistentId==TEXT("TestStone");});
    if(!TestTrue(TEXT("Persistent effects expose their actual pooled render components"),BirdIndex!=INDEX_NONE&&StoneIndex!=INDEX_NONE)) return false;
    auto* BirdSprite=V->Sprites[BirdIndex].Get();auto* StoneSprite=V->Sprites[StoneIndex].Get();
    const FVector BirdInitialScale=BirdSprite->GetComponentScale();
    const FVector2D BirdInitialUV=BirdSprite->GetUVMin(),StoneIntactUV=StoneSprite->GetUVMin();
    const float StoneIntactOpacity=StoneSprite->GetArtTint().A,BirdInitialAge=V->Effects[BirdIndex].Age;
    TestTrue(TEXT("Initial flock and intact stone are visible Pan art"),BirdSprite->IsVisible()&&StoneSprite->IsVisible()&&
        BirdSprite->GetArtTexture()==ARogueVFXSystem::SchoolTexture(ERogueVFXSchool::Pan)&&StoneSprite->GetArtTexture()==BirdSprite->GetArtTexture());
    // Drive the real update order: gameplay changes the persistent state, then
    // the renderer applies it. A paused screenshot must happen after this Tick.
    ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestBirds"),2,P,FVector2D(450),true);
    const FVector SpentPosition=P+FVector(-110,0,0);
    ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestStone"),3,SpentPosition,FVector2D(32),true,5,.3f);
    V->Tick(0.f);
    TestTrue(TEXT("Higher aura rank visibly enlarges both actual plane dimensions"),
        FMath::IsNearlyEqual(BirdSprite->GetComponentScale().X/BirdInitialScale.X,450./310.,1.e-5)&&
        FMath::IsNearlyEqual(BirdSprite->GetComponentScale().Y/BirdInitialScale.Y,450./310.,1.e-5));
    TestTrue(TEXT("Aura resize preserves the displayed frame and animation age"),BirdSprite->GetUVMin()==BirdInitialUV&&V->Effects[BirdIndex].Age==BirdInitialAge);
    FVector2D SpentUV,SpentUVSize;ARogueVFXSystem::GetFrameRegion(ERogueVFXSchool::Pan,3,5,SpentUV,SpentUVSize);
    TestTrue(TEXT("Spent stone displays its recovery frame at its new orbit position"),StoneSprite->IsVisible()&&
        StoneSprite->GetUVMin().Equals(SpentUV,1.e-7)&&StoneSprite->GetUVSize().Equals(SpentUVSize,1.e-7)&&
        StoneSprite->GetComponentLocation().Equals(SpentPosition+URogueArtSpriteComponent::FootOffset(StoneSprite->GetComponentScale().Y*100.f)+FVector(0,0,4),.01));
    TestTrue(TEXT("Recovery fragments are visibly dimmer than the intact stone"),StoneSprite->GetArtTint().A>0&&StoneSprite->GetArtTint().A<StoneIntactOpacity);
    ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestStone"),3,SpentPosition,FVector2D(48),true,0,.95f);
    V->Tick(0.f);
    TestTrue(TEXT("Regenerated stone restores its intact art and opacity without replacing the flock"),
        StoneSprite->GetUVMin()==StoneIntactUV&&StoneSprite->GetArtTint().A>StoneIntactOpacity&&
        BirdSprite->GetUVMin()==BirdInitialUV&&V->GetSnapshot().PoolCount==PersistentPool);
    const FVector BirdBeforeMove=BirdSprite->GetComponentLocation(),StoneBeforeMove=StoneSprite->GetComponentLocation(),HeroMove(40,-20,0);
    W.Mode->Hero->AddActorWorldOffset(HeroMove);V->Tick(1.f/60.f);
    TestTrue(TEXT("Live persistent sprites follow ordinary hero movement on the next render tick"),
        BirdSprite->GetComponentLocation().Equals(BirdBeforeMove+HeroMove,.01)&&StoneSprite->GetComponentLocation().Equals(StoneBeforeMove+HeroMove,.01));
    W.Mode->Hero->AddActorWorldOffset(-HeroMove);
    for(int32 I=0;I<300;++I)
    {
        ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestBirds"),2,P,FVector2D(310+I%3),true);
        ARogueVFXSystem::SetPanPersistent(W.World,TEXT("TestStone"),3,P+FVector(110,0,0),FVector2D(48),true,I%2?0:5);
        V->Tick(.02f);
    }
    TestTrue(TEXT("Persistent flock and recovery sprites reuse exactly two pool entries"),V->GetSnapshot().ActiveCount==2&&V->GetSnapshot().PoolCount==PersistentPool);
    const auto PanBefore=V->GetActiveSprites();W.Mode->Phase=ERoguePhase::Paused;V->Tick(8);
    const auto PanPaused=V->GetActiveSprites();
    TestTrue(TEXT("Persistent Pan animations freeze with menus"),PanBefore.Num()==2&&PanPaused.Num()==2&&PanBefore[0].Age==PanPaused[0].Age);
    W.Mode->Phase=ERoguePhase::Playing;V->Reset();TestEqual(TEXT("Persistent fields obey world cleanup"),V->GetSnapshot().ActiveCount,0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueVFXGameplayTest,"ProjectRogue.Refinement.VisualEventsPreservePowerDamageAndCooldown",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueVFXGameplayTest::RunTest(const FString& Parameters)
{
    RogueVFXTests::FWorld W; auto* D=W.Mode->Divinity.Get();
    W.Mode->Hero->Stats.Damage=18.f;
    const int32 Index=URogueDivinity::FindPower(TEXT("Thunderbolt")); W.Mode->BoonRanks[Index]=1; W.Mode->BoonRarities[Index]=ERogueRarity::Common;
    const FVector Position(100,0,0); auto* Enemy=W.Mode->SpawnEnemy(0,&Position); Enemy->Health=Enemy->MaxHealth=500.f;
    D->Tick(.01f);
    TestEqual(TEXT("Rank-one bolt retains 300 base damage times the independent-Power multiplier"),Enemy->Health,50.f);
    auto* V=ARogueVFXSystem::Get(W.World,false);
    TestTrue(TEXT("Real damage event also emits authored visuals"),V && V->GetSnapshot().Accepted>0);
    const float Cooldown=D->GetCooldownRemaining(TEXT("Thunderbolt"));
    ARogueVFXSystem::PlayPower(W.World,TEXT("OlympianTempest"),Position,90.f);
    if(V) V->Tick(.1f);
    TestEqual(TEXT("Visual gallery cannot apply extra damage"),Enemy->Health,50.f);
    TestEqual(TEXT("Visual playback cannot change power cooldowns"),D->GetCooldownRemaining(TEXT("Thunderbolt")),Cooldown);
    D->Tick(.02f); TestEqual(TEXT("Existing cooldown still blocks a duplicate bolt"),Enemy->Health,50.f);
    // Place this visibility probe on the actual screen-left axis. World -X
    // projects diagonally in the approved view and stays inside the padded
    // small viewport, so it is no longer a valid offscreen probe.
    const FVector ScreenRight=W.Mode->Hero->Camera->GetRightVector();
    auto* Shot=ARogueProjectile::SpawnBounded(W.World,W.Mode->Hero->GetActorLocation()-ScreenRight*500.f);
    Shot->InitializeWeapon(ScreenRight,20.f,0,ERogueWeapon::Staff,1.f,700.f,0.f,false,true);
    TestEqual(TEXT("Magical projectile has Hecate's authored school visual"),Shot->GetSpellVisualId(),FName(TEXT("HexPulse")));
    const FVector FlightStart=Shot->GetActorLocation(); Shot->Tick(.06f);
    TestTrue(TEXT("The new authored staff bolt travels with its actual collision body"),
        !Shot->GetActorLocation().Equals(FlightStart)&&Shot->SpellSprite->GetArtTexture()&&
        Shot->SpellSprite->GetArtTexture()->GetPathName().Contains(TEXT("Host/T_BasicProjectiles")));
    TestTrue(TEXT("The probe begins visible in the normal viewport"),Shot->SpellSprite->IsVisible());
    W.Mode->Phase=ERoguePhase::ChoosingBoon;
    const int32 PausedFrame=Shot->GetSpellFrameIndex(); const FVector PausedPosition=Shot->GetActorLocation();
    // A paused camera/settings change must refresh visibility without advancing the shot.
    W.Mode->Hero->Camera->SetOrthoWidth(650.f); Shot->Tick(1.f);
    TestFalse(TEXT("Paused projectile presentation responds to changed camera settings"),Shot->SpellSprite->IsVisible());
    TestFalse(TEXT("Offscreen culling does not substitute the old projectile placeholder"),Shot->Sprite->IsVisible());
    TestEqual(TEXT("Projectile frames freeze with boon choice"),Shot->GetSpellFrameIndex(),PausedFrame);
    TestTrue(TEXT("Projectile collision motion freezes with boon choice"),Shot->GetActorLocation().Equals(PausedPosition));
    W.Mode->Hero->Camera->SetOrthoWidth(1500.f);Shot->Tick(1.f);
    TestTrue(TEXT("Widening the paused viewport restores the authored spell"),Shot->SpellSprite->IsVisible()&&!Shot->Sprite->IsVisible());
    TestTrue(TEXT("Visibility restoration preserves paused animation and trajectory"),
        Shot->GetSpellFrameIndex()==PausedFrame&&Shot->GetActorLocation().Equals(PausedPosition));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueVFXOrientationTest,"ProjectRogue.Refinement.AuthoredFacingDodgeAndProjectileDirections",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueVFXOrientationTest::RunTest(const FString& Parameters)
{
    RogueVFXTests::FWorld W; auto* V=ARogueVFXSystem::Get(W.World); auto* Hero=W.Mode->Hero.Get();
    if(!TestNotNull(TEXT("Orientation fixture has a renderer"),V)) return false;
    TestFalse(TEXT("Orientation tests cannot save the human profile"),W.Mode->Progression->IsPersistentProfile());
    // Use the actual camera axes as the oracle, rather than comparing the renderer
    // against its own rotation helper. The texture's local -Y is image-up.
    const FVector CameraNormal=-Hero->Camera->GetForwardVector();
    const FVector CameraUp=Hero->Camera->GetUpVector();
    const FVector CameraRight=Hero->Camera->GetRightVector();
    auto Upright=[&](FQuat Rotation)
    {
        return FVector::DotProduct(Rotation.GetAxisZ(),CameraNormal)>.9999 &&
            FVector::DotProduct(-Rotation.GetAxisY(),CameraUp)>.9999;
    };
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta")};
    for(const FName Character:Characters)
    {
        W.Mode->Phase=ERoguePhase::Preparation;
        if(!TestTrue(TEXT("Choose a real class in the isolated profile"),W.Mode->Progression->SelectCharacter(Character))) continue;
        W.Mode->Phase=ERoguePhase::Playing;
        for(int32 DirectionIndex=0;DirectionIndex<8;++DirectionIndex)
        {
            const FVector Direction=FVector::ForwardVector.RotateAngleAxis(DirectionIndex*45.f,FVector::UpVector);
            Hero->SetActorLocation(FVector::ZeroVector); Hero->ResetForRun(); V->Reset();
            Hero->SetMoveInput(FVector2D(Direction.X,Direction.Y));
            const float Stamina=Hero->Stamina;
            Hero->TryDodge();
            TestTrue(TEXT("Actual dodge retains its normal stamina cost"),Hero->Stamina<Stamina);
            TestTrue(TEXT("Actual dodge emits an authored effect"),V->GetSnapshot().ActiveCount>0);
            for(const auto& S:V->GetActiveSprites()) TestTrue(TEXT("Every initial dodge layer is upright in all eight directions"),S.Facing==ERogueVFXFacing::Upright && Upright(S.Rotation));
            Hero->Tick(.06f); V->Tick(.15f);
            const FVector Displacement=Hero->GetActorLocation();
            TestTrue(TEXT("Fixing visual facing preserves directional dodge movement"),FVector::DotProduct(Displacement.GetSafeNormal2D(),Direction)>.99f);
            bool bAdvanced=false;
            for(const auto& S:V->GetActiveSprites())
            {
                TestTrue(TEXT("Animated dodge and movement trails never inherit travel rotation"),S.Facing==ERogueVFXFacing::Upright && Upright(S.Rotation));
                bAdvanced|=S.Frame>0;
            }
            TestTrue(TEXT("Fixed-facing dodge still advances its authored frames"),bAdvanced);
        }
    }
    Hero->SetActorLocation(FVector::ZeroVector); Hero->ResetForRun(); V->Reset();
    const FName UprightPowers[]={TEXT("HexPulse"),TEXT("RimeWard"),TEXT("Bulwark"),TEXT("Breakwater"),TEXT("StolenTime"),TEXT("GlacialTrail")};
    for(const FName Power:UprightPowers)
    {
        V->Reset(); ARogueVFXSystem::PlayPower(W.World,Power,FVector::ZeroVector,85.f,FVector(0,-1,0));
        V->Tick(.18f); int32 UprightCount=0;
        for(const auto& S:V->GetActiveSprites()) if(S.Facing==ERogueVFXFacing::Upright)
        {
            ++UprightCount;
            TestTrue(TEXT("Upright shield, soul, ice and hourglass layers do not spin or invert"),Upright(S.Rotation));
            if(S.Row==2) TestTrue(TEXT("Standing fields retain their lower edge above opaque terrain"),(S.Position+S.Rotation.GetAxisY()*S.Size.Y*.5).Z>=1.f);
        }
        TestTrue(TEXT("Standing spell retains an upright layer"),UprightCount>0);
    }
    V->Reset(); ARogueVFXSystem::PlayPower(W.World,TEXT("StaticField"),FVector::ZeroVector,85.f);
    V->Tick(.2f); bool bFloor=false;
    for(const auto& S:V->GetActiveSprites()) if(S.Row==2)
    { bFloor=true; TestTrue(TEXT("Actual floor rings remain on the world ground plane"),FVector::DotProduct(S.Rotation.GetAxisZ(),FVector::UpVector)>.9999); }
    TestTrue(TEXT("Floor-ring regression has a visible field layer"),bFloor);
    V->Reset(); ARogueVFXSystem::PlayPower(W.World,TEXT("Thunderbolt"),FVector::ZeroVector,55.f);
    V->Tick(.05f); bool bSkyBolt=false;
    for(const auto& S:V->GetActiveSprites()) if(S.Row==0)
    { bSkyBolt=true; TestTrue(TEXT("Sky lightning points down the screen while facing the camera"),S.Facing==ERogueVFXFacing::ScreenDirection && FVector::DotProduct(S.Rotation.GetAxisX(),-CameraUp)>.9999); }
    TestTrue(TEXT("Sky-bolt regression has a descending lance"),bSkyBolt);

    const FName Schools[]={TEXT("Thunderbolt"),TEXT("Rend"),TEXT("Winterbite"),TEXT("TidalWave"),TEXT("Aegis"),TEXT("Ricochet"),TEXT("HexPulse"),TEXT("Slipstream"),TEXT("Thornlash")};
    for(int32 School=0;School<int32(UE_ARRAY_COUNT(Schools));++School) for(int32 DirectionIndex=0;DirectionIndex<8;++DirectionIndex)
    {
        V->Reset();
        const FVector Direction=FVector::ForwardVector.RotateAngleAxis(DirectionIndex*45.f,FVector::UpVector);
        auto* Shot=ARogueProjectile::SpawnBounded(W.World,FVector::ZeroVector);
        if(!TestNotNull(TEXT("Bounded projectile spawns for direction check"),Shot)) continue;
        Shot->InitializeWeapon(Direction,10.f,0,ERogueWeapon::Bow,1.f,700.f);
        Shot->SetSpellVisual(Schools[School],true); Shot->Tick(.02f);
        const FQuat Rotation=Shot->SpellSprite->GetComponentQuat();
        TestTrue(TEXT("Spell flight planes face the actual camera"),FVector::DotProduct(Rotation.GetAxisZ(),CameraNormal)>.9999);
        if(School==3) TestTrue(TEXT("Side-view water crests retain a vertical top in every travel direction"),Upright(Rotation));
        else
        {
            const FVector2D TravelOnScreen(FVector::DotProduct(Direction,CameraRight),-FVector::DotProduct(Direction,CameraUp));
            const FVector ArrowAxis=Rotation.GetAxisX();
            const FVector2D ArtOnScreen(FVector::DotProduct(ArrowAxis,CameraRight),-FVector::DotProduct(ArrowAxis,CameraUp));
            TestTrue(TEXT("Directional sprite tip follows projected flight without flattening"),FVector2D::DotProduct(TravelOnScreen.GetSafeNormal(),ArtOnScreen.GetSafeNormal())>.9999);
        }
        const FVector Expected=Direction*ARogueHero::GetWeaponProfile(ERogueWeapon::Bow).ProjectileSpeed*.02f;
        TestTrue(TEXT("Orientation correction does not change projectile trajectory or speed"),Shot->GetActorLocation().Equals(Expected,.01f));
        Shot->Destroy();
    }
    // The collision tick changes direction at impact, and subsequent homing can
    // turn again. Both must update the visible tip in the same tick as movement.
    const FVector FirstPosition(100,0,0), SecondPosition(100,180,0);
    auto* FirstTarget=W.Mode->SpawnEnemy(0,&FirstPosition);
    auto* SecondTarget=W.Mode->SpawnEnemy(0,&SecondPosition);
    if(TestNotNull(TEXT("First chain target exists"),FirstTarget) && TestNotNull(TEXT("Second chain target exists"),SecondTarget))
    {
        FirstTarget->Health=FirstTarget->MaxHealth=500.f; SecondTarget->Health=SecondTarget->MaxHealth=500.f;
        auto* Shot=ARogueProjectile::SpawnBounded(W.World,FVector::ZeroVector);
        if(TestNotNull(TEXT("Chaining visual projectile exists"),Shot))
        {
            Shot->InitializeWeapon(FVector::ForwardVector,10.f,0,ERogueWeapon::Bow,1.f,700.f);
            FRogueProjectileOptions Options; Options.ChainCount=1; Options.ChainRange=360.f;
            Shot->ConfigureOptions(Options); Shot->SetSpellVisual(TEXT("Ricochet"),true); Shot->Tick(.1f);
            TestEqual(TEXT("Real collision initiates one chain"),Shot->GetCompletedChainCount(),1);
            auto PointsToTarget=[&]()
            {
                const FVector ToTarget=SecondTarget->GetActorLocation()-Shot->GetActorLocation();
                const FVector Tip=Shot->SpellSprite->GetComponentQuat().GetAxisX();
                const FVector2D Expected(FVector::DotProduct(ToTarget,CameraRight),-FVector::DotProduct(ToTarget,CameraUp));
                const FVector2D Actual(FVector::DotProduct(Tip,CameraRight),-FVector::DotProduct(Tip,CameraUp));
                return FVector2D::DotProduct(Expected.GetSafeNormal(),Actual.GetSafeNormal())>.9999;
            };
            TestTrue(TEXT("Sprite turns immediately on the collision frame"),PointsToTarget());
            SecondTarget->SetActorLocation(FVector(210,160,0)); Shot->Tick(.001f);
            TestTrue(TEXT("Homing art uses the new target heading without a stale frame"),PointsToTarget());
            Shot->Destroy();
        }
    }
    V->Reset();
    const FVector LinkStart(-70,-80,0), LinkEnd(90,100,35);
    ARogueVFXSystem::Link(W.World,TEXT("Stormchain"),LinkStart,LinkEnd);
    const auto Links=V->GetActiveSprites();
    if(TestEqual(TEXT("A chain link creates one authored streak"),Links.Num(),1))
    {
        const FVector Delta=LinkEnd-LinkStart;
        const FVector2D Expected(FVector::DotProduct(Delta,CameraRight),-FVector::DotProduct(Delta,CameraUp));
        const FVector Axis=Links[0].Rotation.GetAxisX();
        const FVector2D Actual(FVector::DotProduct(Axis,CameraRight),-FVector::DotProduct(Axis,CameraUp));
        TestTrue(TEXT("Links use the full projected direction, including height"),FVector2D::DotProduct(Expected.GetSafeNormal(),Actual.GetSafeNormal())>.9999);
        TestTrue(TEXT("Billboard links retain the projected endpoint distance"),Links[0].Size.X<=Expected.Size()+.01 && Links[0].Size.X>Expected.Size()*.95);
    }
    V->Reset(); ARogueVFXSystem::PlayPower(W.World,TEXT("Blink"),FVector::ZeroVector,60.f,FVector(1,1,0)); V->Tick(.15f);
    const auto Before=V->GetActiveSprites(); W.Mode->Phase=ERoguePhase::Paused; V->Tick(2.f);
    const auto Paused=V->GetActiveSprites();
    TestEqual(TEXT("Orientation regression preserves paused layers"),Paused.Num(),Before.Num());
    for(int32 I=0;I<FMath::Min(Before.Num(),Paused.Num());++I)
    { TestTrue(TEXT("Paused orientations stay frozen"),Paused[I].Rotation.Equals(Before[I].Rotation,1.e-5)); TestEqual(TEXT("Paused animation frames stay frozen"),Paused[I].Frame,Before[I].Frame); }
    W.Mode->Phase=ERoguePhase::Playing; const FVector Shift(-32768,32768,0);
    Hero->ApplyWorldOffset(Shift,true); V->ApplyWorldOffset(Shift,true); V->Tick(0.f);
    const auto Rebased=V->GetActiveSprites();
    TestEqual(TEXT("Rebasing retains fixed-facing dodge layers"),Rebased.Num(),Before.Num());
    for(int32 I=0;I<FMath::Min(Before.Num(),Rebased.Num());++I)
    { TestTrue(TEXT("Rebased orientation stays upright"),Upright(Rebased[I].Rotation)); TestTrue(TEXT("Rebased art retains its relative location"),Rebased[I].Position.Equals(Before[I].Position+Shift,.01f)); }
    return true;
}
#endif
