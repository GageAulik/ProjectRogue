#if WITH_DEV_AUTOMATION_TESTS
#include "RogueMovementBalance.h"
#include "RogueHero.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMovementBudgetTest,"ProjectRogue.Combat.MovementBudgetAndRecoveryLimits",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMovementBudgetTest::RunTest(const FString& Parameters)
{
    FRogueStats A,B;
    RogueMovementBalance::AddSustained(A,.5f);RogueMovementBalance::AddSustained(A,.3f);
    RogueMovementBalance::AddTemporary(A,.15f);RogueMovementBalance::AddTemporary(A,.18f);
    RogueMovementBalance::AddSustained(A,-.12f);
    RogueMovementBalance::AddTemporary(B,.18f);RogueMovementBalance::AddSustained(B,-.12f);
    RogueMovementBalance::AddSustained(B,.3f);RogueMovementBalance::AddTemporary(B,.15f);
    RogueMovementBalance::AddSustained(B,.5f);
    TestTrue(TEXT("Source order cannot change movement and reductions are applied once"),FMath::IsNearlyEqual(A.MoveSpeed,B.MoveSpeed,.001f));
    TestTrue(TEXT("Eighty raw points yield forty-five sustained points; temporary caps at twenty; drawback remains twelve"),FMath::IsNearlyEqual(A.MoveSpeed,420.f*1.53f,.001f));
    for(float Raw=0.f;Raw<=4.f;Raw+=.025f)
    {
        FRogueStats S;RogueMovementBalance::AddSustained(S,Raw);RogueMovementBalance::AddTemporary(S,Raw);
        TestTrue(TEXT("Every tested investment stays below sustained plus temporary limits"),S.MoveSpeed<=420.f*1.7f+.001f);
    }
    FRogueStats Recovery;
    TestEqual(TEXT("Unmodified recharge takes six seconds"),ARogueHero::CalculateDodgeRechargeDuration(Recovery),6.f);
    Recovery.CooldownMultiplier=.25f;
    TestEqual(TEXT("Power cooldown cannot silently accelerate dodge recovery"),ARogueHero::CalculateDodgeRechargeDuration(Recovery),6.f);
    Recovery.MaxStamina=125;Recovery.DodgeCostMultiplier=.8f;
    TestTrue(TEXT("Stamina and recharge investment improve recovery without multiplication"),FMath::IsNearlyEqual(ARogueHero::CalculateDodgeRechargeDuration(Recovery),6.f/1.4f,.001f));
    Recovery.MaxStamina=500;Recovery.DodgeCostMultiplier=-1.f;
    TestEqual(TEXT("Extreme stacked bonuses preserve the vulnerable recovery floor"),ARogueHero::CalculateDodgeRechargeDuration(Recovery),3.5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMovementBuildMatrixTest,"ProjectRogue.Combat.MovementBuildMatrixAndBuffExpiry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueMovementBuildMatrixTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;Mode->MaximumEnemies=0;
    const auto& Talents=URogueProgression::GetTalents();
    AddInfo(TEXT("MOVEMENT MATRIX: direct diagnostic mobility allocations, not claims of earned progression. Fresh = starter weapon; intermediate = rank 1 mobility talents, rank 2 Common movement passives, valid level 5 boots/amulet; heavy = max-rank mobility talents, rank 3 Legendary movement passives, valid level 20 boots/amulet. Other talents omitted. Old values reconstruct the previous formulas using the same inputs."));
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    for(int32 Tier=0;Tier<3;++Tier)
    {
        Mode->Phase=ERoguePhase::Preparation;Mode->bVictoryPending=false;
        auto* P=URogueProgression::CreateTransientProfile(Instance);Mode->Progression=P;P->SelectCharacter(Character);
        P->TalentRanks.Init(0,Talents.Num());
        float NewTalentMove=0.f,OldDodgeMultiplier=1.f;
        if(Tier>0)
        {
            for(int32 I:P->GetActiveTalentIndices())
            {
                const auto& T=Talents[I];
                const bool Mobility=T.Modifiers.ContainsByPredicate([](const FRogueTalentModifier& M){return M.Effect==ERogueTalentEffect::DodgeCost||(M.Effect==ERogueTalentEffect::Stat&&(M.Stat==ERogueAffix::MoveSpeed||M.Stat==ERogueAffix::Stamina));});
                if(!Mobility)continue;
                const int32 Rank=Tier==1?1:T.MaxRank;P->TalentRanks[I]=Rank;
                for(const auto& M:T.Modifiers)
                {
                    if(M.Effect==ERogueTalentEffect::Stat&&M.Stat==ERogueAffix::MoveSpeed&&M.Value>0.f)NewTalentMove+=M.Value*Rank/100.f;
                    if(M.Effect==ERogueTalentEffect::DodgeCost)OldDodgeMultiplier*=FMath::Max(0.f,1.f-(1.f-M.Value)*Rank);
                }
            }
            for(ERogueSlot Slot:{ERogueSlot::Boots,ERogueSlot::Amulet})
            {
                FRogueItem Item;Item.Id=FGuid::NewGuid();Item.Slot=Slot;Item.Rarity=ERogueRarity::Rare;Item.ItemLevel=Tier==1?5:20;
                Item.BaseId=Slot==ERogueSlot::Boots?FName(TEXT("StygianSandals")):FName(TEXT("LaurelAmulet"));
                Item.Name=TEXT("Mobility diagnostic equipment");
                if(Slot==ERogueSlot::Boots)Item.Affixes.Add({ERogueAffix::MoveSpeed,Tier==1?6.f:16.f});
                else Item.Affixes.Add({ERogueAffix::Stamina,Tier==1?30.f:80.f});
                Item.Affixes.Add({ERogueAffix::Cooldown,Tier==1?4.f:11.f});
                const int32 Index=P->Inventory.Add(Item);
                TestTrue(TEXT("Diagnostic gear passes normal compatibility and roll validation: ")+P->GetItemEquipLockReason(Index),P->CanEquipItem(Index));
                TestTrue(TEXT("Diagnostic gear uses real equip path"),P->EquipItem(Index));
            }
            if(Tier==2&&Character==TEXT("Atalanta"))P->TalentRanks[P->FindTalentIndex(TEXT("Atalanta.Windrunner"))]=1;
        }
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());Mode->Divinity->Reset();
        if(Tier>0)for(FName Power:{FName(TEXT("FleetFoot")),FName(TEXT("Slipstream")),FName(TEXT("SecondWind"))})
        {
            const int32 I=URogueDivinity::FindPower(Power);Mode->BoonRanks[I]=Tier==1?2:3;Mode->BoonRarities[I]=Tier==1?ERogueRarity::Common:ERogueRarity::Legendary;
        }
        Hero->ResetForRun();Mode->Phase=ERoguePhase::Playing;Hero->SetActorLocation(FVector::ZeroVector);Hero->SetMoveInput(FVector2D::ZeroVector);
        const FRogueStats Permanent=P->CalculateStats({});
        const float Base=P->GetCharacterDefinition()->BaseStats.MoveSpeed*ARogueHero::MovementPacingMultiplier;
        const float PreviousBase=P->GetCharacterDefinition()->BaseStats.MoveSpeed*.9f;
        const float V=Mode->Divinity->GetValue(TEXT("FleetFoot"));
        const float OldMove=PreviousBase*(1.f+FMath::Clamp(Permanent.MovementBonus+NewTalentMove-Permanent.MovementPenalty,-.35f,.6f))*(1.f+.07f*V);
        const float OldRecharge=FMath::Clamp(5.f*Permanent.CooldownMultiplier*FMath::Clamp(OldDodgeMultiplier,.35f,2.f)*FMath::Max(.4f,1.f-.05f*V)*100.f/Permanent.MaxStamina,1.f,10.f);
        const float Walk=Hero->GetEffectiveMoveSpeed();const float Recovery=Hero->GetDodgeRechargeDuration();
        TestTrue(TEXT("Sustained live movement remains within fifty percent of character baseline"),Walk<=Base*1.5f+.01f);
        if(Tier==0)
        {
            const float Expected=Character==TEXT("Atalanta")?310.5f:Character==TEXT("StyxWolf")?297.f:283.5f;
            TestTrue(TEXT("Every fresh character uses the shared twenty-five percent walking reduction"),FMath::IsNearlyEqual(Walk,Expected,.01f)&&FMath::IsNearlyEqual(Walk,PreviousBase*.75f,.01f));
            TestEqual(TEXT("Walking pacing does not alter the dodge burst speed"),Hero->DodgeSpeed,1250.f);
        }
        TestTrue(TEXT("Each live build respects the recovery floor"),Recovery>=3.5f);
        Hero->TryDodge();const float Burst=Hero->GetEffectiveMoveSpeed();
        TestEqual(TEXT("Every build starts with only one spendable dodge"),Hero->GetDodgeCharges(),0);
        Hero->TryDodge();TestEqual(TEXT("Repeated input cannot gain an additional charge"),Hero->GetDodgeCharges(),0);
        TestTrue(TEXT("Combined live post-dodge movement adds at most twenty points"),Burst-Walk<=Base*.2f+.01f);
        TestTrue(TEXT("Running remains below the unmodified dodge burst"),Burst<Hero->DodgeSpeed);
        if(Tier>0)
        {
            TestTrue(TEXT("Slipstream lasts exactly 1.5 seconds"),FMath::IsNearlyEqual(Mode->Divinity->GetSlipstreamRemaining(),1.5f));
            Mode->Divinity->OnHeroDodge(Hero->GetActorLocation(),Hero->GetActorLocation());
            TestTrue(TEXT("Repeated activation refreshes, never adds buff duration"),FMath::IsNearlyEqual(Mode->Divinity->GetSlipstreamRemaining(),1.5f));
        }
        const float OldBurst=OldMove*(1.f+.10f*V)*(Tier==2&&Character==TEXT("Atalanta")?1.25f:1.f);
        AddInfo(FString::Printf(TEXT("MOVEMENT %s %s: walk %.2f -> %.2f; burst %.2f -> %.2f; stored dodges 2 -> 1; recharge %.3fs -> %.3fs; full reserve %.3fs -> %.3fs"),*Character.ToString(),Tier==0?TEXT("fresh"):Tier==1?TEXT("intermediate"):TEXT("heavy"),OldMove,Walk,OldBurst,Burst,OldRecharge,Recovery,2*OldRecharge,Recovery));
        Mode->Divinity->Tick(1.51f);Hero->Tick(1.51f);
        TestTrue(TEXT("Movement buff expires before another dodge can recharge"),FMath::IsNearlyEqual(Hero->GetEffectiveMoveSpeed(),Walk,.01f)&&Hero->GetDodgeCharges()==0);
        const float Progress=Hero->GetDodgeRechargeProgress();Hero->RefreshStats();
        TestTrue(TEXT("Stat refresh never refunds a charge or resets earned recovery"),Hero->GetDodgeCharges()==0&&FMath::IsNearlyEqual(Hero->GetDodgeRechargeProgress(),Progress));
        Mode->Phase=ERoguePhase::Paused;Hero->Tick(20.f);
        TestTrue(TEXT("Menu time cannot recover a charge"),Hero->GetDodgeCharges()==0&&FMath::IsNearlyEqual(Hero->GetDodgeRechargeProgress(),Progress));
        Mode->Phase=ERoguePhase::Playing;Hero->Tick(Hero->GetDodgeRechargeRemaining()+.01f);
        TestEqual(TEXT("A full recovery grants exactly one charge"),Hero->GetDodgeCharges(),1);
        Hero->ResetForRun();TestEqual(TEXT("Run reset restores only the configured capacity"),Hero->GetDodgeCharges(),1);
        TestFalse(TEXT("Diagnostic profile never writes a player save"),P->IsPersistentProfile());
    }
    return true;
}
#endif
