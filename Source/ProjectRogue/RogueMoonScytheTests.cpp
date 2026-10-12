#if WITH_DEV_AUTOMATION_TESTS

#include "RogueDivinity.h"
#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyTestFixture.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMoonScytheProjectileTest,
    "ProjectRogue.Divinity.MoonScytheFlightPiercingTerrainAndSpin",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueMoonScytheProjectileTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    TArray<RogueLobbyTestFixture::FPlacedProp> SavedProps;FString PropError;
    if(!TestTrue(TEXT("The flight fixture loads the saved lobby props"),RogueLobbyTestFixture::CloneSavedProps(World,SavedProps,PropError)))
    {AddError(PropError);return false;}
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Mode||!Hero||!Arena)return false;
    auto* Profile=NewObject<URogueProgression>(Instance);Mode->Progression=Profile;
    Profile->SelectCharacter(TEXT("FallenHoplite"));Mode->Hero=Hero;Mode->StartRun();Mode->LootChance=0;Arena->SetSanctuary(true);
    TestFalse(TEXT("The flight fixture cannot write the human profile"),Profile->IsPersistentProfile());
    auto* Divinity=Mode->Divinity.Get();
    const int32 Moon=URogueDivinity::FindPower(TEXT("MoonScythe"));
    // Translate the unchanged world-Y flight through the clear central mosaic
    // lane; the cover case below uses a separate actual service footprint.
    const FVector FlightOrigin(0,-170,0);
    auto Shots=[&]()
    {
        TArray<ARogueProjectile*> Result;
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Result.Add(*It);
        return Result;
    };
    auto Reset=[&]()
    {
        for(auto* Shot:Shots())Shot->Destroy();
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();Mode->Enemies.Reset();
        Mode->Phase=ERoguePhase::Playing;Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());Divinity->Reset();
        Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=18;Hero->Stats.CritChance=1;
        Hero->SetActorLocation(FlightOrigin);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,FlightOrigin+FVector(0,1000,0));
        Mode->RunReport->BeginRun(Mode);Mode->BoonRanks[Moon]=1;
    };
    auto EnemyAt=[&](FVector Position)
    {
        auto* Enemy=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        Enemy->Initialize(0,1);Enemy->CollisionRadius=20;Enemy->Health=Enemy->MaxHealth=10000;
        Mode->Enemies.Add(Enemy);return Enemy;
    };

    Reset();auto* Near=EnemyAt(FlightOrigin+FVector(0,100,0));auto* Far=EnemyAt(FlightOrigin+FVector(0,480,0));
    auto* Side=EnemyAt(FlightOrigin+FVector(650,120,0));Mode->Enemies.Add(Near);
    Hero->Stats.DamageTypeBonuses.Magic=.25f;
    Divinity->Tick(0.f);
    if(!TestEqual(TEXT("An actual power cast creates exactly one blade"),Shots().Num(),1))return false;
    auto* Blade=Shots()[0];const auto Base=Divinity->GetMoonScytheProfile();
    if(!TestTrue(TEXT("The movement fixture has a full clear blade-width lane"),
        ARogueHero::HasClearMeleePath(Mode,FlightOrigin,FlightOrigin+FVector(0,Base.TravelRange,0),Base.Radius)))return false;
    TestTrue(TEXT("Casting has no instant cone damage"),Near->Health==10000&&Far->Health==10000&&Side->Health==10000);
    TestTrue(TEXT("Damage belongs to the magic power, without weapon critical or proc hooks"),
        Blade->GetDamageSource()==TEXT("Power.MoonScythe")&&Blade->GetDamageType()==ERogueDamageType::Magic&&
        !Blade->IsPrimaryProjectile()&&!Blade->Options.bAllowProcs&&!Blade->bCriticalHit&&Blade->Options.SplitCount==0&&Blade->ChainsRemaining==0);
    TestTrue(TEXT("The authored crescent animation is selected as the projectile body"),
        Blade->SpellSprite->GetArtTexture()&&Blade->SpellSprite->GetArtTexture()->GetName()==TEXT("T_MoonScytheAnimation"));
    const FQuat FixedQuad=Blade->SpellSprite->GetComponentQuat();
    const FVector FixedSize=Blade->SpellSprite->GetRelativeScale3D();
    const FVector FixedOffset=Blade->SpellSprite->GetComponentLocation()-Blade->GetActorLocation();
    const FVector2D InitialUV=Blade->SpellSprite->GetUVMin();
    TestTrue(TEXT("The baked perspective starts on one fixed camera-facing quad at frame zero"),
        FixedQuad.Equals(RogueWorldProjection::BillboardRotation().Quaternion(),.001)&&Blade->GetSpellFrameIndex()==0);
    TestTrue(TEXT("Current tooltip reports the traveling power rather than the removed sweep"),
        Divinity->DescribePower(Moon).Contains(TEXT("travels 520"))&&!Divinity->DescribePower(Moon).Contains(TEXT("170-degree")));
    TestTrue(TEXT("The unchanged cooldown uses the shared profile"),FMath::IsNearlyEqual(Divinity->GetCooldownRemaining(TEXT("MoonScythe")),Base.Cooldown));
    Blade->Tick(.12f);
    TestTrue(TEXT("The blade genuinely travels while the authored animation advances"),
        Blade->GetActorLocation().Equals(FlightOrigin+FVector(0,50.4,0),.001)&&Blade->GetSpellFrameIndex()==1&&Blade->SpellSprite->GetUVMin()!=InitialUV);
    TestTrue(TEXT("Changing frames never rotates, rescales or shifts the drawing's fixed pivot"),
        Blade->SpellSprite->GetComponentQuat().Equals(FixedQuad,.001)&&Blade->SpellSprite->GetRelativeScale3D().Equals(FixedSize,.001)&&
        (Blade->SpellSprite->GetComponentLocation()-Blade->GetActorLocation()).Equals(FixedOffset,.001));
    // A Shade resists 10% magic. Exercise that real mitigation as well as the
    // hero's bonus instead of silently turning the fixture into a neutral target.
    const float ExpectedLoss=Base.Damage*1.25f*(1.f-Near->GetResistance(ERogueDamageType::Magic));
    AddInfo(FString::Printf(TEXT("Moon cast raw damage %.3f, magic resistance %.3f, expected health loss %.3f, actual loss %.3f; range %.1f, position %s"),Base.Damage,Near->GetResistance(ERogueDamageType::Magic),ExpectedLoss,10000.f-Near->Health,Blade->GetMaximumTravelDistance(),*Blade->GetActorLocation().ToString()));
    TestTrue(TEXT("Swept contact applies the magic bonus and target resistance exactly once"),FMath::IsNearlyEqual(Near->Health,10000.f-ExpectedLoss,.002f));
    TestEqual(TEXT("Distant targets wait for the actual flight"),Far->Health,10000.f);
    Blade->Tick(.12f);
    TestTrue(TEXT("Overlapping frames and duplicate registry entries cannot hit again"),FMath::IsNearlyEqual(Near->Health,10000.f-ExpectedLoss,.002f));
    const FVector PausedPosition=Blade->GetActorLocation();const float PausedAge=Blade->SpellAge,PausedLife=Blade->RemainingLife;
    const int32 PausedFrame=Blade->GetSpellFrameIndex();const FVector2D PausedUV=Blade->SpellSprite->GetUVMin();
    Mode->Phase=ERoguePhase::Paused;Blade->Tick(5.f);
    TestTrue(TEXT("Menus freeze travel, animation and remaining lifetime"),Blade->GetActorLocation()==PausedPosition&&Blade->SpellAge==PausedAge&&Blade->RemainingLife==PausedLife&&
        Blade->GetSpellFrameIndex()==PausedFrame&&Blade->SpellSprite->GetUVMin()==PausedUV&&!Blade->IsActorBeingDestroyed());
    Mode->Phase=ERoguePhase::Playing;Hero->SetActorLocation(FlightOrigin+FVector(-300,0,0));Hero->SetManualAim(true,FlightOrigin+FVector(-1150,0,0));
    Blade->Tick(.85f);
    TestTrue(TEXT("Changing player aim does not replace the reserved flight target"),FMath::IsNearlyEqual(Blade->GetActorLocation().X,FlightOrigin.X,.001)&&Blade->GetActorLocation().Y>FlightOrigin.Y+450);
    TestTrue(TEXT("The same cast reaches and pierces the distant victim"),Far->Health<10000&&!Blade->IsActorBeingDestroyed());
    TestEqual(TEXT("An enemy outside the traveled lane is unaffected"),Side->Health,10000.f);
    const auto* Report=Mode->RunReport->GetSummary().Damage.FindByPredicate([](const FRogueDamageEntry& E){return E.SourceId==TEXT("Power.MoonScythe");});
    TestTrue(TEXT("Quest telemetry attributes two hits and exact damage to the power"),Report&&Report->Hits==2&&FMath::IsNearlyEqual(Report->Damage,double(ExpectedLoss*2.f),.01)&&Report->Category==ERogueDamageCategory::Power);
    Blade->Tick(1.f);TestTrue(TEXT("The projectile expires at its finite travel limit"),Blade->IsActorBeingDestroyed()&&FMath::IsNearlyEqual(Blade->GetActorLocation().Y,FlightOrigin.Y+Base.TravelRange,.01));

    Reset();Divinity->Tick(0.f);Blade=Shots()[0];TArray<FVector2D> SampledFrames;SampledFrames.Add(Blade->SpellSprite->GetUVMin());
    const FVector2D FirstLoopUV=Blade->SpellSprite->GetUVMin();const FVector FirstLoopSize=Blade->SpellSprite->GetRelativeScale3D();
    const FQuat FirstLoopRotation=Blade->SpellSprite->GetComponentQuat();
    const FVector FirstLoopOffset=Blade->SpellSprite->GetComponentLocation()-Blade->GetActorLocation();
    for(int32 I=1;I<=8;++I)
    {
        Blade->Tick(1.f/16.f);SampledFrames.AddUnique(Blade->SpellSprite->GetUVMin());
        TestEqual(TEXT("The authored loop visits its eight poses at sixteen frames per second"),Blade->GetSpellFrameIndex(),I%8);
        TestTrue(TEXT("A complete saw-blade loop keeps its apparent plane, size and pivot fixed"),
            Blade->SpellSprite->GetComponentQuat().Equals(FirstLoopRotation,.001)&&Blade->SpellSprite->GetRelativeScale3D().Equals(FirstLoopSize,.001)&&
            (Blade->SpellSprite->GetComponentLocation()-Blade->GetActorLocation()).Equals(FirstLoopOffset,.001));
    }
    TestEqual(TEXT("The animation uses eight distinct artwork regions"),SampledFrames.Num(),8);
    TestTrue(TEXT("The half-second loop returns to frame zero without resetting projectile travel"),
        Blade->SpellSprite->GetUVMin()==FirstLoopUV&&FMath::IsNearlyEqual(Blade->DistanceTraveled,210.f,.001f));

    Reset();TArray<ARogueEnemy*> Crowd;
    for(int32 I=0;I<18;++I)Crowd.Add(EnemyAt(FlightOrigin+FVector(0,95+I*20,0)));
    Mode->Enemies.Add(Crowd[7]);Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(2.f);
    for(auto* Enemy:Crowd)TestTrue(TEXT("One long frame sweeps all pierced enemies once, beyond the ordinary weapon cap"),FMath::IsNearlyEqual(Enemy->Health,10000.f-Divinity->GetMoonScytheProfile().Damage*(1.f-Enemy->GetResistance(ERogueDamageType::Magic)),.002f));
    TestTrue(TEXT("A long frame still stops exactly at range"),Blade->IsActorBeingDestroyed()&&FMath::IsNearlyEqual(Blade->GetActorLocation().Y,FlightOrigin.Y+520.f,.01));

    // Use a real contact from the saved forge actor. Each separate furnace,
    // bench or anvil polygon follows the actor's saved transform; a static
    // compatibility AABB cannot establish this collision coverage.
    const auto* CoverProp=ARogueLobbyProp::FindForService(World,TEXT("Forge"));
    if(!TestNotNull(TEXT("The terrain fixture has the saved forge actor"),CoverProp))return false;
    FVector Cover=FVector::ZeroVector,CoverDirection=FVector::ZeroVector,CoverStart=FVector::ZeroVector,
        CoverNear=FVector::ZeroVector,CoverEnd=FVector::ZeroVector,AdjacentStart=FVector::ZeroVector;
    bool CoverFixtureFound=false;
    for(const auto& Contact:CoverProp->ContactPolygons)
    {
        if(Contact.Points.Num()<3)continue;
        FVector CandidateCover=FVector::ZeroVector;
        for(const auto& Point:Contact.Points)CandidateCover+=CoverProp->GetActorTransform().TransformPosition(FVector(Point,0));
        CandidateCover/=Contact.Points.Num();CandidateCover.Z=0;
        if(CoverProp->IsContactClear(CandidateCover,0.f))continue;
        const auto ClearDistance=[&](const FVector& Direction,float Radius)
        {
            for(float Distance=1.f;Distance<=350.f;Distance+=1.f)
                if(ARogueArena::IsPositionClear(CandidateCover+Direction*Distance,Radius,Mode))return Distance;
            return -1.f;
        };
        for(int32 DirectionIndex=0;DirectionIndex<16&&!CoverFixtureFound;++DirectionIndex)
        {
            const double Angle=DirectionIndex*UE_PI/8.;const FVector Direction(FMath::Cos(Angle),FMath::Sin(Angle),0);
            const float NearBlade=ClearDistance(-Direction,Base.Radius),NearHero=ClearDistance(-Direction,24.f),FarHero=ClearDistance(Direction,24.f);
            if(NearBlade<0||NearHero<0||FarHero<0)continue;
            const FVector Start=CandidateCover-Direction*(NearBlade+100.f),NearPoint=CandidateCover-Direction*(NearBlade+10.f),
                End=CandidateCover+Direction*(FarHero+7.f),Adjacent=CandidateCover-Direction*(NearHero+7.f);
            if(!ARogueArena::IsPositionClear(Start,24.f,Mode)||!ARogueArena::IsPositionClear(End,24.f,Mode)||
                !ARogueArena::IsPositionClear(NearPoint,20.f,Mode)||!ARogueArena::IsPositionClear(Adjacent,24.f,Mode)||
                !ARogueArena::IsPositionClear(Adjacent-Direction*90.f,Base.Radius,Mode)||
                !ARogueHero::HasClearMeleePath(Mode,Start,NearPoint,Base.Radius)||
                ARogueHero::HasClearMeleePath(Mode,Start,End,Base.Radius)||FVector::Dist2D(Start,End)>=Base.TravelRange)continue;
            Cover=CandidateCover;CoverDirection=Direction;CoverStart=Start;CoverNear=NearPoint;CoverEnd=End;
            AdjacentStart=Adjacent;CoverFixtureFound=true;
        }
        if(CoverFixtureFound)break;
    }
    if(!TestTrue(TEXT("A saved forge contact supplies legal cast, victim and return positions within blade range"),CoverFixtureFound))return false;
    TestFalse(TEXT("The chosen cover lies inside the saved forge's own contact"),CoverProp->IsContactClear(Cover,0.f));
    TestFalse(TEXT("The cast crosses the actual solid forge interior"),ARogueArena::IsPositionClear(Cover,Base.Radius,Mode));
    Reset();Hero->SetActorLocation(CoverStart);Hero->SetManualAim(true,CoverStart+CoverDirection*1000.f);
    Near=EnemyAt(CoverNear);Far=EnemyAt(CoverEnd);
    Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(1.3f);
    TestTrue(TEXT("A long frame hits a victim before the solid forge then stops"),Near->Health<10000&&Blade->IsActorBeingDestroyed()&&
        FVector::DotProduct(Blade->GetActorLocation()-Cover,CoverDirection)<0.f);
    TestEqual(TEXT("Terrain stops damage to enemies behind the forge"),Far->Health,10000.f);

    TestTrue(TEXT("The adjacent cast begins from a legal full hero footprint"),ARogueArena::IsPositionClear(AdjacentStart,24.f,Mode));
    Reset();Hero->SetActorLocation(AdjacentStart);Hero->SetManualAim(true,AdjacentStart-CoverDirection*1000.f);
    Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(.2f);
    TestTrue(TEXT("A legal caster next to the forge can fire away while the blade emerges"),!Blade->IsActorBeingDestroyed()&&FVector::DotProduct(Blade->GetActorLocation()-AdjacentStart,CoverDirection)<-70.f);
    Reset();Hero->SetActorLocation(AdjacentStart);Hero->SetManualAim(true,AdjacentStart+CoverDirection*1000.f);
    Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(.2f);
    TestTrue(TEXT("Launch clearance cannot let a blade fired into the adjacent forge pass through"),Blade->IsActorBeingDestroyed()&&FVector::DotProduct(Blade->GetActorLocation()-AdjacentStart,CoverDirection)<5.f);

    Reset();Hero->Stats.AreaMultiplier=1.5f;Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerReach.MoonScythe"))]=1;
    Mode->BoonRanks[Moon]=3;Mode->BoonRarities[Moon]=ERogueRarity::Rare;
    const auto Upgraded=Divinity->GetMoonScytheProfile();Divinity->Tick(0.f);Blade=Shots()[0];
    TestTrue(TEXT("Breadth and area grow art, collision and travel by the same single factor"),
        Upgraded.Radius>Base.Radius&&FMath::IsNearlyEqual(Blade->GetHitRadius(),Upgraded.Radius)&&
        FMath::IsNearlyEqual(Blade->GetMaximumTravelDistance(),Upgraded.TravelRange)&&
        FMath::IsNearlyEqual(float(Blade->SpellSprite->GetRelativeScale3D().X),float(FixedSize.X)*Upgraded.Radius/Base.Radius));
    TestTrue(TEXT("Rank, rarity and specialization preserve current magic damage and cooldown calculations"),
        FMath::IsNearlyEqual(Blade->Damage,Upgraded.Damage)&&FMath::IsNearlyEqual(Divinity->GetCooldownRemaining(TEXT("MoonScythe")),Upgraded.Cooldown));
    const FVector Offset(8192,-4096,0);const FVector Old=Blade->GetActorLocation(),OldArt=Blade->SpellSprite->GetComponentLocation();Blade->ApplyWorldOffset(Offset,false);
    TestTrue(TEXT("World rebasing moves the actor and artwork together without changing trajectory or range"),
        Blade->GetActorLocation().Equals(Old+Offset,.001)&&Blade->SpellSprite->GetComponentLocation().Equals(OldArt+Offset,.001)&&Blade->Velocity.Equals(FVector(0,420,0),.001)&&Blade->DistanceTraveled==0.f);
    Mode->Phase=ERoguePhase::Defeat;Mode->ReturnToPreparation();
    TestTrue(TEXT("Returning to the sanctuary clears all traveling blades"),Shots().IsEmpty());

    Reset();
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.Moonwake"))]=1;
    Near=EnemyAt(FlightOrigin+FVector(0,200,0));Mode->Enemies.Add(Near);
    Far=EnemyAt(FlightOrigin+FVector(0,420,0));Far->Kind=4;
    Side=EnemyAt(FlightOrigin+FVector(0,340,0));Side->Kind=5;
    const auto ReturningProfile=Divinity->GetMoonScytheProfile();Divinity->Tick(0.f);Blade=Shots()[0];
    TestTrue(TEXT("Return Flight reaches the production projectile profile"),ReturningProfile.bReturnToPlayer&&Blade->bMoonReturnEnabled);
    const float ReturnDamage=Blade->Damage;
    Blade->Tick(ReturningProfile.TravelRange/ReturningProfile.Speed);
    TestTrue(TEXT("At full range the blade turns toward its owner at half damage"),
        !Blade->IsActorBeingDestroyed()&&Blade->bMoonReturning&&Blade->Velocity.Y<0&&FMath::IsNearlyEqual(Blade->Damage,ReturnDamage*.5f));
    TestTrue(TEXT("Moonwake applies a bounded slow to normal enemies"),FMath::IsNearlyEqual(Near->GetMovementSlow(),.25f)&&FMath::IsNearlyEqual(Near->GetSlowRemaining(),2.f));
    TestTrue(TEXT("Moonwake respects elite and boss resistance"),FMath::IsNearlyEqual(Far->GetMovementSlow(),.15f)&&FMath::IsNearlyEqual(Side->GetMovementSlow(),.0875f));
    const FVector ReturnVector=Hero->GetActorLocation()-Blade->GetActorLocation();
    Hero->ApplyWorldOffset(Offset,false);Blade->ApplyWorldOffset(Offset,false);
    Blade->Tick(0.f);
    TestTrue(TEXT("A shared rebase preserves the moving owner's return direction"),
        (Hero->GetActorLocation()-Blade->GetActorLocation()).Equals(ReturnVector,.001)&&Blade->Velocity.GetSafeNormal2D().Equals(ReturnVector.GetSafeNormal2D(),.001));
    Hero->ApplyWorldOffset(-Offset,false);Blade->ApplyWorldOffset(-Offset,false);
    const FVector BeforePause=Blade->GetActorLocation();const float BeforePauseAge=Blade->SpellAge;
    Mode->Phase=ERoguePhase::Paused;Blade->Tick(30.f);
    TestTrue(TEXT("Pausing preserves the blade without advancing travel, animation or recovery"),
        !Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation()==BeforePause&&Blade->SpellAge==BeforePauseAge);
    Mode->Phase=ERoguePhase::Playing;
    Hero->SetActorLocation(FlightOrigin+FVector(40,0,0));
    Blade->RemainingLife=.0001f;
    Blade->Tick(2.f);
    TestTrue(TEXT("Return catches the moved player rather than expiring at the cast point"),Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(Hero->GetActorLocation(),.01));
    TestTrue(TEXT("Duplicate enemy entries cannot exceed one full and one half damage hit"),
        FMath::IsNearlyEqual(Near->Health,10000.f-ReturnDamage*1.5f*1.15f*(1.f-Near->GetResistance(ERogueDamageType::Magic)),.002f));

    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    Near=EnemyAt(FlightOrigin+FVector(0,200,0));Divinity->Tick(0.f);Blade=Shots()[0];const float LongFrameDamage=Blade->Damage;
    Blade->Tick(4.f);
    TestTrue(TEXT("A long frame integrates both passes without losing return collisions"),Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(FlightOrigin,.01)&&
        FMath::IsNearlyEqual(Near->Health,10000.f-LongFrameDamage*1.5f*(1.f-Near->GetResistance(ERogueDamageType::Magic)),.002f));

    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(Base.TravelRange/Base.Speed);
    Hero->SetMoveInput(FVector2D(1,0));Hero->TryDodge();
    TestTrue(TEXT("Moving return fixture begins a real player dodge"),Hero->IsDodging());
    for(int32 Step=0;Step<3&&!Blade->IsActorBeingDestroyed();++Step)
    {
        Hero->Tick(.04f);Blade->Tick(.04f);
        TestTrue(TEXT("Recovery remains faster than the maximum ordinary dodge"),Blade->Velocity.Size2D()>Hero->DodgeSpeed*1.2f);
    }
    Hero->SetMoveInput(FVector2D::ZeroVector);Blade->Tick(2.f);
    TestTrue(TEXT("A blade follows a real dodge and is caught at the player's new position"),
        Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(Hero->GetActorLocation(),.01));

    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    TestFalse(TEXT("The terrain recovery fixture uses a real blocking forge"),ARogueArena::IsPositionClear(Cover,Base.Radius,Mode));
    Hero->SetActorLocation(CoverStart);Hero->SetManualAim(true,CoverStart+CoverDirection*1000.f);
    Divinity->Tick(0.f);Blade=Shots()[0];
    for(int32 Step=0;Step<100&&!Blade->IsActorBeingDestroyed()&&!Blade->IsMoonReturning();++Step)Blade->Tick(.01f);
    TestTrue(TEXT("A terrain impact initiates recovery instead of deleting the blade"),!Blade->IsActorBeingDestroyed()&&Blade->IsMoonReturning());
    Hero->SetActorLocation(CoverEnd);
    Near=EnemyAt(Cover);
    Blade->Tick(2.f);
    TestTrue(TEXT("The returning blade crosses blocking terrain and reaches a player beyond it"),
        Blade->IsActorBeingDestroyed()&&Blade->GetActorLocation().Equals(Hero->GetActorLocation(),.01));
    TestEqual(TEXT("A long swept return crossing cannot damage a target inside the blocking forge"),Near->Health,10000.f);

    Reset();const int32 TwinMoons=URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
    if(!TestTrue(TEXT("Twin Moons exists as a real owned-power upgrade"),TwinMoons!=INDEX_NONE))return false;
    Mode->BoonRanks[Moon]=0;
    TestFalse(TEXT("Twin Moons cannot be offered without Moon Scythe"),Divinity->IsEligibleForChoice(TwinMoons,ERogueChoiceSource::LevelUp));
    Mode->BoonRanks[Moon]=1;
    TestTrue(TEXT("An owned Moon Scythe makes Twin Moons available at ordinary levels"),Divinity->IsEligibleForChoice(TwinMoons,ERogueChoiceSource::LevelUp));
    TestFalse(TEXT("Power Scrolls cannot offer Twin Moons"),Divinity->IsEligibleForChoice(TwinMoons,ERogueChoiceSource::PowerScroll));
    Mode->BoonRanks[TwinMoons]=1;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.Moonwake"))]=1;
    Near=EnemyAt(FlightOrigin+FVector(0,200,0));Mode->Enemies.Add(Near);
    const auto TwinProfile=Divinity->GetMoonScytheProfile();Divinity->Tick(0.f);auto Twins=Shots();
    if(!TestEqual(TEXT("Twin Moons creates two simultaneous projectiles"),Twins.Num(),2))return false;
    TestEqual(TEXT("Moon upgrades do not acquire additional powers"),Divinity->GetAcquiredPowerCount(),1);
    TestTrue(TEXT("Both blades have explicit 70 percent damage with a symmetric narrow spread"),
        FMath::IsNearlyEqual(TwinProfile.Damage,Base.Damage*.7f)&&
        FMath::IsNearlyEqual(Twins[0]->Damage,TwinProfile.Damage)&&FMath::IsNearlyEqual(Twins[1]->Damage,TwinProfile.Damage)&&
        FMath::IsNearlyEqual(Twins[0]->Velocity.X,-Twins[1]->Velocity.X)&&FMath::IsNearlyEqual(Twins[0]->Velocity.Y,Twins[1]->Velocity.Y)&&
        FMath::IsNearlyEqual(float(FVector::DotProduct(Twins[0]->Velocity.GetSafeNormal2D(),Twins[1]->Velocity.GetSafeNormal2D())),FMath::Cos(FMath::DegreesToRadians(16.f)),.001f));
    const FQuat TwinPlane=Twins[0]->SpellSprite->GetComponentQuat();
    for(auto* Twin:Twins)Twin->Tick(4.f);
    TestTrue(TEXT("Each blade independently hits once per pass and both are recovered"),
        Twins[0]->IsActorBeingDestroyed()&&Twins[1]->IsActorBeingDestroyed()&&
        Twins[0]->GetActorLocation().Equals(Hero->GetActorLocation(),.01)&&Twins[1]->GetActorLocation().Equals(Hero->GetActorLocation(),.01)&&
        FMath::IsNearlyEqual(Near->Health,10000.f-TwinProfile.Damage*3.f*1.15f*(1.f-Near->GetResistance(ERogueDamageType::Magic)),.003f));
    TestTrue(TEXT("Twin blades retain Moonwake and their fixed flat art plane"),FMath::IsNearlyEqual(Near->GetMovementSlow(),.25f)&&
        Twins[0]->SpellSprite->GetComponentQuat().Equals(TwinPlane,.001)&&Twins[1]->SpellSprite->GetComponentQuat().Equals(TwinPlane,.001));

    Reset();Mode->BoonRanks[TwinMoons]=1;
    for(int32 I=0;I<383;++I)World->SpawnActor<ARogueProjectile>();
    Divinity->Tick(0.f);
    TestEqual(TEXT("Both blades spawn independently of the almost-full ordinary projectile pool"),Shots().Num(),385);
    Divinity->Tick(.2f);
    TestEqual(TEXT("The complete volley waits for its normal cooldown"),Shots().Num(),385);
    TestNotNull(TEXT("The two Moon Scythes leave the last ordinary projectile slot available"),ARogueProjectile::SpawnBounded(World,FlightOrigin));
    TestNull(TEXT("The ordinary projectile pool still stops at its existing safety budget"),ARogueProjectile::SpawnBounded(World,FlightOrigin));
    int32 ActualMoons=0;for(auto* Shot:Shots())ActualMoons+=Shot->GetSpellVisualId()==TEXT("MoonScythe")?1:0;
    TestEqual(TEXT("Only the complete pair is initialized as Moon Scythes"),ActualMoons,2);
    TestTrue(TEXT("A complete volley consumes its ordinary cooldown once"),FMath::IsNearlyEqual(Divinity->GetCooldownRemaining(TEXT("MoonScythe")),TwinProfile.Cooldown-.2f));

    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(Base.TravelRange/Base.Speed);Hero->Health=0;Blade->Tick(.1f);
    TestTrue(TEXT("Losing the owner ends recovery safely"),Blade->IsActorBeingDestroyed());

    Reset();Mode->BoonRanks[URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))]=1;
    Divinity->Tick(0.f);Blade=Shots()[0];Blade->Tick(Base.TravelRange/Base.Speed);Mode->Phase=ERoguePhase::Victory;Blade->Tick(.1f);
    TestTrue(TEXT("A completed run clears an uncaught blade instead of freezing it forever"),Blade->IsActorBeingDestroyed());

    Reset();for(int32 I=0;I<384;++I)World->SpawnActor<ARogueProjectile>();
    Divinity->Tick(0.f);TestEqual(TEXT("The base Moon Scythe also has its independent projectile allocation"),Shots().Num(),385);
    TestTrue(TEXT("The successful cast consumes its normal cooldown with the ordinary budget full"),FMath::IsNearlyEqual(Divinity->GetCooldownRemaining(TEXT("MoonScythe")),Base.Cooldown));
    return true;
}
#endif
