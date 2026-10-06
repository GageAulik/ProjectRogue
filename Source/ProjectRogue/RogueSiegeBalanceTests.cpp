#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueDivinity.h"
#include "RogueEncounterDirector.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerEvolution.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace RogueSiegeBalance
{
constexpr float Step=.05f;
constexpr int32 Seed=170218;
struct FBuild
{
    FName Character,DamageUpgrade,TempoUpgrade;
    TArray<FName> Powers;
};
struct FResult
{
    double Weapon=0,Power=0,Summon=0,Effect=0,Incoming=0;
    float Duration=0,Walk=0,BossHealth=0;
    int32 InWeaponRangeFrames=0,DodgingFrames=0;
    double EnemySamples=0,VisibleSamples=0,ThreatSamples=0;
    int32 SampleCount=0,SpentLevelChoices=0,AcquiredPowers=0,RunLevel=1;
    bool ValidRanks=true,ValidParents=true,ValidChoices=true;
    TMap<FName,int32> Ranks;
    int32 PeakEnemies=0,PeakVisible=0,PeakThreats=0,PeakLabels=0,PeakShots=0,PeakVFX=0;
    bool Survived=true,BossKilled=false;
};
struct FFixture
{
    UWorld* World=nullptr;ARogueGameMode* G=nullptr;ARogueHero* H=nullptr;
    int32 SpentLevelChoices=0;
    bool ValidChoices=true;
    FFixture()
    {
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        G=World->GetAuthGameMode<ARogueGameMode>();H=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();G->Hero=H;
        // A clear reference floor makes seeds comparable. Terrain, scroll travel
        // and actual screen projection are tested by the separate rendered audit.
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        G->bArtPreview=true;
    }
    ~FFixture(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Grant(FName Id,int32 Rank)
    {
        const int32 I=URogueDivinity::FindPower(Id);const auto& Definitions=URogueDivinity::GetDefinitions();
        if(!Definitions.IsValidIndex(I)||!G->BoonRanks.IsValidIndex(I)){ValidChoices=false;return;}
        const int32 DesiredRank=FMath::Clamp(Rank,0,Definitions[I].MaxRank);
        while(G->BoonRanks[I]<DesiredRank)
        {
            const bool Acquisition=G->BoonRanks[I]==0&&G->Divinity->GetCategory(Id)==ERoguePowerCategory::Power;
            if(!G->Divinity->IsEligibleForChoice(I,Acquisition?ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp))
            {ValidChoices=false;return;}
            ++G->BoonRanks[I];if(!Acquisition)++SpentLevelChoices;
        }
    }
    void Prepare(const FBuild& Build,int32 Tier,bool Boss)
    {
        G->Phase=ERoguePhase::Preparation;G->ReturnToPreparation();
        G->Progression=URogueProgression::CreateTransientProfile(World->GetGameInstance());
        auto* P=G->Progression.Get();P->SelectCharacter(Build.Character);
        if(Tier>0)
        {
            P->AwardRun(FGuid::NewGuid(),0,{},P->GetExperienceForCharacterLevel(Tier==1?12:30),Build.Character);
            // Legal point spending and ordinary, seeded valid equipment. No
            // impossible all-keystone or maximum-affix fixture is used here.
            bool Bought=true;while(Bought){Bought=false;for(int32 I:P->GetActiveTalentIndices())if(P->CanBuyTalent(I)&&P->BuyTalent(I)){Bought=true;break;}}
            FRandomStream Gear(Seed+Tier);TSet<ERogueSlot> Equipped;
            for(int32 I=0;I<140;++I)
            {
                auto Item=P->GenerateItem(Gear,Tier==1?8:20,ERogueRarity::Rare);
                if(Equipped.Contains(Item.Slot))continue;
                const int32 Index=P->Inventory.Add(Item);
                if(P->CanEquipItem(Index)&&P->EquipItem(Index))Equipped.Add(Item.Slot);
            }
        }
        G->StartRun();SpentLevelChoices=0;ValidChoices=true;G->LootChance=G->EliteLootChance=G->HeartDropChance=G->MagnetDropChance=0;
        if(auto* Text=World->GetSubsystem<URogueCombatTextSubsystem>())Text->Clear();
        ARogueVFXSystem::ResetWorld(World);
        G->RunSeed=Seed;G->RunRandom.Initialize(Seed);G->Level=Tier==0?5:Tier==1?18:35;
        G->RunTime=Boss?900.f:Tier==0?30.f:Tier==1?420.f:840.f;
        Grant(Build.DamageUpgrade,Tier==0?1:Tier==1?3:5);Grant(Build.TempoUpgrade,Tier==0?0:Tier==1?2:4);
        const int32 Count=Tier==0?1:Tier==1?4:6;
        for(int32 I=0;I<Count;++I)Grant(Build.Powers[I],Tier+1);
        if(Tier>0){Grant(TEXT("Aegis"),Tier);Grant(TEXT("TitansReach"),Tier);}
        if(Tier==2)
        {
            // Two behavior choices per owned power, with the actual capability
            // check. This is an explicit earned-build snapshot, not a claim that
            // a random run always offers this exact sequence.
            TMap<FName,int32> Counts;
            for(const auto& E:RoguePowerEvolution::GetDefinitions())
                if(Build.Powers.Contains(E.ParentId)&&Counts.FindRef(E.ParentId)<2&&G->Divinity->IsEligibleForChoice(URogueDivinity::FindPower(E.Id),ERogueChoiceSource::LevelUp))
                {Grant(E.Id,1);++Counts.FindOrAdd(E.ParentId);}
        }
        H->SetActorLocation(FVector::ZeroVector);H->ResetForRun();H->SetManualAim(false,FVector::ZeroVector);G->Phase=ERoguePhase::Playing;
        if(Boss)
        {
            const FVector Position(230,0,0);G->Boss=G->SpawnEnemy(5,&Position);
            // TTK is isolated from bot survival by a larger HP pool. Incoming
            // damage is still fully applied and reported; wave survival below
            // uses the actual build health without this diagnostic allowance.
            H->Health=H->Stats.MaxHealth=100000.f;
        }
        G->RunReport->BeginRun(G);
    }
    void Steer()
    {
        const FVector Origin=H->GetActorLocation();auto* Target=IsValid(G->Boss)&&!G->Boss->bDead?G->Boss.Get():G->FindNearestEnemy(Origin,1800);
        if(!Target){H->SetMoveInput(FVector2D::ZeroVector);return;}
        const FVector Away=(Origin-Target->GetActorLocation()).GetSafeNormal2D();
        const float Reach=H->IsMeleeWeapon()?H->GetCurrentMeleeProfile().Reach*.67f+Target->CollisionRadius:260.f;
        const FVector Goal=Target->GetActorLocation()+Away.RotateAngleAxis(12.f,FVector::UpVector)*Reach;
        FVector Best=FVector::ZeroVector;float Score=-BIG_NUMBER;bool Warning=false;float Nearest=BIG_NUMBER;
        TArray<ARogueWarningSigil*> Warnings;for(TActorIterator<ARogueWarningSigil> It(World);It;++It)if(!It->IsActorBeingDestroyed())Warnings.Add(*It);
        for(int32 I=0;I<17;++I)
        {
            const FVector Dir=I==16?FVector::ZeroVector:FVector(FMath::Cos(I*PI/8),FMath::Sin(I*PI/8),0);
            const FVector Candidate=Origin+Dir*H->GetEffectiveMoveSpeed()*.25f;
            float Value=-FVector::Dist2D(Candidate,Goal)*.08f;
            for(const auto& E:G->Enemies)if(IsValid(E)&&!E->bDead)
            {
                const float Distance=FVector::Dist2D(Candidate,E->GetActorLocation())-E->CollisionRadius-24;
                Nearest=FMath::Min(Nearest,float(FVector::Dist2D(Origin,E->GetActorLocation()))-E->CollisionRadius-24);
                if(Distance<55)Value-=FMath::Square(55-Distance)*.08f;
            }
            for(auto* W:Warnings)if(W->GetPresentation()==ERogueWarningPresentation::Cast)
            {if(W->ContainsPoint(Candidate))Value-=1000;if(W->ContainsPoint(Origin))Warning=true;}
            if(Value>Score){Score=Value;Best=Dir;}
        }
        H->SetMoveInput(FVector2D(Best.X,Best.Y));if(Warning||Nearest<20)H->TryDodge();
    }
    FResult Run(bool Boss)
    {
        FResult R;R.Walk=H->GetEffectiveMoveSpeed();R.BossHealth=Boss?G->Boss->Health:0;
        R.SpentLevelChoices=SpentLevelChoices;R.ValidChoices=ValidChoices;R.AcquiredPowers=G->Divinity->GetAcquiredPowerCount();R.RunLevel=G->Level;
        for(const auto& Definition:URogueDivinity::GetDefinitions())
        {
            const int32 Rank=G->Divinity->GetRank(Definition.Id);R.ValidRanks&=Rank>=0&&Rank<=Definition.MaxRank;
            if(Rank<=0)continue;
            R.Ranks.Add(Definition.Id,Rank);
            const auto Category=G->Divinity->GetCategory(Definition.Id);const FName Parent=G->Divinity->GetPowerParent(Definition.Id);
            if(Category==ERoguePowerCategory::PowerUpgrade)R.ValidParents&=!Parent.IsNone()&&G->Divinity->GetRank(Parent)>0;
            if(Category==ERoguePowerCategory::WeaponUpgrade)R.ValidParents&=Parent==G->Divinity->GetWeaponPowerId(H->GetActiveWeapon());
            if(Definition.Prerequisite>=0)R.ValidParents&=G->BoonRank(Definition.Prerequisite)>0;
        }
        const float Start=G->RunTime,Limit=Boss?180.f:30.f;float SpawnAt=0;
        FRandomStream Spawns(Seed);auto* Text=World->GetSubsystem<URogueCombatTextSubsystem>();
        for(int32 Frame=0;Frame<FMath::RoundToInt(Limit/Step);++Frame)
        {
            const float Elapsed=Frame*Step;G->RunTime=Start+Elapsed;
            G->Enemies.RemoveAll([](const auto& E){return !IsValid(E)||E->bDead||E->IsActorBeingDestroyed();});
            if(!Boss&&Elapsed>=SpawnAt)
            {
                const auto Beat=RogueEncounterDirector::Evaluate(G->RunTime,900,Seed);SpawnAt+=Beat.SpawnInterval;
                for(int32 I=0;I<Beat.GroupSize&&G->Enemies.Num()<180;++I)
                {
                    const float Angle=Spawns.FRandRange(-PI,PI);
                    const FVector Position=H->GetActorLocation()+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Spawns.FRandRange(550,850);
                    G->SpawnEnemy(RogueEncounterDirector::ChooseAmbientKind(Beat,Spawns),&Position);
                }
            }
            Steer();
            if(H->IsDodging())++R.DodgingFrames;
            if(Boss&&IsValid(G->Boss))
            {
                const float Reach=H->IsMeleeWeapon()?H->GetCurrentMeleeProfile().Reach+G->Boss->CollisionRadius:
                    ARogueHero::GetPrimaryProjectileRange(H->GetCombatStats())+G->Boss->CollisionRadius;
                if(H->IsPointInCombatView(G->Boss->GetActorLocation())&&
                    FVector::DistSquared2D(H->GetActorLocation(),G->Boss->GetActorLocation())<=FMath::Square(Reach))++R.InWeaponRangeFrames;
            }
            H->Tick(Step);G->Divinity->Tick(Step);G->Summons->TickComponent(Step,LEVELTICK_All,nullptr);
            const auto Allies=G->Summons->GetPool();
            for(ARogueSummon* A:Allies)if(IsValid(A)&&!A->IsActorBeingDestroyed()&&A->IsActive())A->Tick(Step);
            TArray<ARogueProjectile*> Shots;for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Shots.Add(*It);
            R.PeakShots=FMath::Max(R.PeakShots,Shots.Num());for(auto* P:Shots)if(IsValid(P)&&!P->IsActorBeingDestroyed())P->Tick(Step);
            // Retire cosmetic expanding/cone actors on their ordinary lifetimes;
            // gameplay fields resolve their damage inside Divinity::Tick above.
            TArray<ARogueCombatEffect*> Effects;for(TActorIterator<ARogueCombatEffect> It(World);It;++It)if(!It->IsActorBeingDestroyed())Effects.Add(*It);
            for(auto* E:Effects)if(IsValid(E)&&!E->IsActorBeingDestroyed())E->Tick(Step);
            TArray<ARogueEnemy*> Enemies;for(TActorIterator<ARogueEnemy> It(World);It;++It)if(!It->IsActorBeingDestroyed())Enemies.Add(*It);
            int32 Living=0,Visible=0,Threats=0;
            for(auto* E:Enemies)
            {
                if(!IsValid(E)||E->IsActorBeingDestroyed())continue;
                E->Tick(Step); // Also retire dead actors after their ordinary death animation.
                if(E->bDead||E->IsActorBeingDestroyed())continue;
                ++Living;
                const FVector2D Screen=RogueWorldProjection::ScreenDirection(E->GetActorLocation()-H->GetActorLocation());
                if(FMath::Abs(Screen.X)<750&&FMath::Abs(Screen.Y)<422){++Visible;if(FVector::Dist2D(E->GetActorLocation(),H->GetActorLocation())<550)++Threats;}
            }
            R.PeakEnemies=FMath::Max(R.PeakEnemies,Living);R.PeakVisible=FMath::Max(R.PeakVisible,Visible);R.PeakThreats=FMath::Max(R.PeakThreats,Threats);
            ++R.SampleCount;R.EnemySamples+=Living;R.VisibleSamples+=Visible;R.ThreatSamples+=Threats;
            if(Text){R.PeakLabels=FMath::Max(R.PeakLabels,Text->GetEvents().Num());Text->Tick(Step);}
            if(auto* V=ARogueVFXSystem::Get(World,false)){V->Tick(Step);R.PeakVFX=FMath::Max(R.PeakVFX,V->GetSnapshot().ActiveCount);}
            for(TActorIterator<ARogueWarningSigil> It(World);It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Step);
            R.Duration=(Frame+1)*Step;
            if(Boss&&(!IsValid(G->Boss)||G->Boss->bDead)){R.BossKilled=true;break;}
            if(H->Health<=0||G->Phase==ERoguePhase::Defeat){R.Survived=false;break;}
        }
        const auto& Summary=G->RunReport->GetSummary();R.Incoming=Summary.DamageTaken;
        for(const auto& D:Summary.Damage)switch(D.Category){case ERogueDamageCategory::Weapon:R.Weapon+=D.Damage;break;case ERogueDamageCategory::Power:R.Power+=D.Damage;break;case ERogueDamageCategory::Summon:R.Summon+=D.Damage;break;default:R.Effect+=D.Damage;}
        return R;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSiegeBalanceMatrixTest,"ProjectRogue.Balance.SiegeEarlyMiddleLateAllCharacters",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSiegeBalanceMatrixTest::RunTest(const FString& Parameters)
{
    using namespace RogueSiegeBalance;FFixture F;
    const TArray<FBuild> Builds={
        {TEXT("FallenHoplite"),TEXT("Spear.TemperedPoint"),TEXT("Spear.Flurry"),{TEXT("FaultLine"),TEXT("EmberFan"),TEXT("GraniteRing"),TEXT("StoneWard"),TEXT("Thunderbolt"),TEXT("BloodNova")}},
        {TEXT("Atalanta"),TEXT("Bow.DrawStrength"),TEXT("Bow.Broadheads"),{TEXT("MoonScythe"),TEXT("CinderTrail"),TEXT("FrozenSpikes"),TEXT("Thunderbolt"),TEXT("PestilentBloom"),TEXT("StaticField")}},
        {TEXT("Hecate"),TEXT("Staff.RunicFocus"),TEXT("Staff.SwiftIncantation"),{TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("PestilentBloom"),TEXT("FrozenSpikes"),TEXT("MoonScythe")}},
        {TEXT("StyxWolf"),TEXT("Sword.HonedEdge"),TEXT("Sword.MeasuredCuts"),{TEXT("EmberFan"),TEXT("MoonScythe"),TEXT("GraniteRing"),TEXT("Thornlash"),TEXT("AlphaPack"),TEXT("BirdSwarm")}}
    };
    auto Report=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Rows;
    const FString Scenario=TEXT("Seed170218, fixed50ms steps; 30s real-HP wave segments at30/420/840s, chapter pool/cadence manually spawned on clear reference floor (not the live encounter scheduler); legal permanent talent spending and seeded Rare gear. Owned-power snapshots 1/4/6. Grants obey actual catalog rank caps and acquisition/upgrade prerequisites; purchased upgrade cost cannot exceed run level minus one. These are specific legal snapshots, not random-offer or optimal-build simulations. Isolated boss uses actual phase patterns and expanded hero HP; this suppresses low-health behavior and bot deaths, not incoming damage. Dodge and weapon-range time expose escape-bot downtime, so TTK is a positioning-dependent diagnostic rather than pure DPS. Native visible counts approximate a1500x844 view. No full-run win-rate, terrain-travel or rendered performance claim.");
    AddInfo(TEXT("SIEGE MATRIX: ")+Scenario);Report->SetStringField(TEXT("scenario"),Scenario);
    for(const auto& B:Builds)for(int32 Tier=0;Tier<3;++Tier)
    {
        F.Prepare(B,Tier,false);const FResult Wave=F.Run(false);
        F.Prepare(B,Tier,true);const FResult Boss=F.Run(true);
        const FString Label=B.Character.ToString()+TEXT(" / ")+(Tier==0?TEXT("early"):Tier==1?TEXT("middle"):TEXT("late"));
        const double Total=Wave.Weapon+Wave.Power+Wave.Summon+Wave.Effect;
        TestFalse(Label+TEXT(" never writes human progress"),F.G->Progression->IsPersistentProfile());
        TestTrue(Label+TEXT(" all grants satisfy real source eligibility and rank caps"),Wave.ValidChoices&&Boss.ValidChoices&&Wave.ValidRanks&&Boss.ValidRanks);
        TestTrue(Label+TEXT(" every upgrade has its actual owned parent and weapon"),Wave.ValidParents&&Boss.ValidParents);
        const int32 ExpectedPowers=Tier==0?1:Tier==1?4:6;
        TestTrue(Label+TEXT(" acquisition count matches its snapshot and never exceeds six"),Wave.AcquiredPowers==ExpectedPowers&&Boss.AcquiredPowers==ExpectedPowers&&ExpectedPowers<=6);
        TestTrue(Label+TEXT(" all paid ranks and evolutions fit the available level-up budget"),Wave.SpentLevelChoices<=Wave.RunLevel-1&&Boss.SpentLevelChoices<=Boss.RunLevel-1);
        TestTrue(Label+TEXT(" real damage is finite and nonzero"),FMath::IsFinite(Total)&&Total>0);
        TestTrue(Label+TEXT(" actor and feedback caps remain intact"),Wave.PeakEnemies<=180&&Wave.PeakLabels<=96&&Wave.PeakShots<=384&&Wave.PeakVFX<=160&&Boss.PeakLabels<=96&&Boss.PeakShots<=384&&Boss.PeakVFX<=160);
        TestTrue(Label+TEXT(" boss starts with the exact requested health curve"),FMath::IsNearlyEqual(Boss.BossHealth,27000.f*(1.f+900.f/650.f)*3.f*1.6f,1.f));
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("character"),B.Character.ToString());Row->SetNumberField(TEXT("tier"),Tier);
        Row->SetNumberField(TEXT("run_level"),Wave.RunLevel);Row->SetNumberField(TEXT("acquired_powers"),Wave.AcquiredPowers);
        Row->SetNumberField(TEXT("spent_level_choices"),Wave.SpentLevelChoices);Row->SetNumberField(TEXT("available_level_choices"),Wave.RunLevel-1);
        auto ActualRanks=MakeShared<FJsonObject>();for(const auto& Rank:Wave.Ranks)ActualRanks->SetNumberField(Rank.Key.ToString(),Rank.Value);Row->SetObjectField(TEXT("actual_common_ranks"),ActualRanks);
        auto BossRanks=MakeShared<FJsonObject>();for(const auto& Rank:Boss.Ranks)BossRanks->SetNumberField(Rank.Key.ToString(),Rank.Value);Row->SetObjectField(TEXT("boss_actual_common_ranks"),BossRanks);Row->SetNumberField(TEXT("boss_spent_level_choices"),Boss.SpentLevelChoices);
        Row->SetNumberField(TEXT("wave_seconds"),Wave.Duration);Row->SetBoolField(TEXT("wave_survived"),Wave.Survived);Row->SetNumberField(TEXT("damage_taken"),Wave.Incoming);
        Row->SetNumberField(TEXT("weapon_dps"),Wave.Weapon/Wave.Duration);Row->SetNumberField(TEXT("power_dps"),Wave.Power/Wave.Duration);Row->SetNumberField(TEXT("summon_dps"),Wave.Summon/Wave.Duration);Row->SetNumberField(TEXT("effect_dps"),Wave.Effect/Wave.Duration);Row->SetNumberField(TEXT("weapon_share"),Total>0?Wave.Weapon/Total:0);
        Row->SetNumberField(TEXT("peak_enemies"),Wave.PeakEnemies);Row->SetNumberField(TEXT("peak_visible"),Wave.PeakVisible);Row->SetNumberField(TEXT("peak_threats_550"),Wave.PeakThreats);Row->SetNumberField(TEXT("peak_labels"),Wave.PeakLabels);Row->SetNumberField(TEXT("effective_walk"),Wave.Walk);
        Row->SetNumberField(TEXT("mean_enemies"),Wave.EnemySamples/FMath::Max(1,Wave.SampleCount));Row->SetNumberField(TEXT("mean_visible"),Wave.VisibleSamples/FMath::Max(1,Wave.SampleCount));Row->SetNumberField(TEXT("mean_threats_550"),Wave.ThreatSamples/FMath::Max(1,Wave.SampleCount));
        Row->SetNumberField(TEXT("boss_seconds"),Boss.Duration);Row->SetBoolField(TEXT("boss_killed"),Boss.BossKilled);Row->SetNumberField(TEXT("boss_damage_taken"),Boss.Incoming);Row->SetNumberField(TEXT("boss_damage"),Boss.Weapon+Boss.Power+Boss.Summon+Boss.Effect);
        Row->SetNumberField(TEXT("boss_weapon_damage"),Boss.Weapon);Row->SetNumberField(TEXT("boss_power_damage"),Boss.Power);Row->SetNumberField(TEXT("boss_summon_damage"),Boss.Summon);Row->SetNumberField(TEXT("boss_effect_damage"),Boss.Effect);
        Row->SetNumberField(TEXT("boss_weapon_range_fraction"),double(Boss.InWeaponRangeFrames)/FMath::Max(1,Boss.SampleCount));Row->SetNumberField(TEXT("boss_dodge_fraction"),double(Boss.DodgingFrames)/FMath::Max(1,Boss.SampleCount));
        Rows.Add(MakeShared<FJsonValueObject>(Row));
        AddInfo(FString::Printf(TEXT("SIEGE %s: walk%.1f wave%.2fs alive%d W/P/S DPS%.1f/%.1f/%.1f share%.1f%% incoming%.1f enemies%d visible%d threat%d; boss%s %.2fs incoming%.1f"),*Label,Wave.Walk,Wave.Duration,Wave.Survived,Wave.Weapon/Wave.Duration,Wave.Power/Wave.Duration,Wave.Summon/Wave.Duration,Total>0?100*Wave.Weapon/Total:0,Wave.Incoming,Wave.PeakEnemies,Wave.PeakVisible,Wave.PeakThreats,Boss.BossKilled?TEXT(" killed"):TEXT(" censored"),Boss.Duration,Boss.Incoming));
    }
    Report->SetArrayField(TEXT("cases"),Rows);Report->SetNumberField(TEXT("seed"),Seed);
    FString Json;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Validation/Siege");IFileManager::Get().MakeDirectory(*Folder,true);
    TestTrue(TEXT("Balance matrix evidence written"),FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("BalanceMatrix.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    return true;
}
#endif
