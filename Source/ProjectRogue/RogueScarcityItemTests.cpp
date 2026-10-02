#if WITH_DEV_AUTOMATION_TESTS
#include "RogueScarcityItems.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueSaveGame.h"
#include "RogueDivinity.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueScarcityItemTests
{
    struct FWorld
    {
        UWorld* World=nullptr;
        ARogueGameMode* Mode=nullptr;
        TMap<int32,TSharedPtr<FRogueWeaponVolleyBudget>> VolleyBudgets;
        FWorld(FName Character,std::initializer_list<FName> Items)
        {
            const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
            auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
            auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
            World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
            auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
            Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Phase=ERoguePhase::Preparation;
            Mode->Progression->SelectCharacter(Character);FRandomStream Random(713061);
            for(FName Id:Items)Mode->Progression->EquipItem(Mode->Progression->Inventory.Add(Mode->Progression->GenerateNamedItem(Random,1,Id)));
            Mode->StartRun();Mode->MaximumEnemies=0;Mode->RunTime=10.f;Hero->SetActorLocation(FVector::ZeroVector);
            Hero->Stats=FRogueStats();Hero->Stats.Damage=100.f;Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();
            Hero->Stats.ExecuteDamageMultiplier=1.f;Hero->Health=Hero->Stats.MaxHealth;
            if(Mode->EnemyArchetypes.IsValidIndex(0))
            {Mode->EnemyArchetypes[0].PhysicalResistance=0.f;Mode->EnemyArchetypes[0].TypeResistances=FRogueDamageTypeValues();}
        }
        ARogueEnemy* Enemy(FVector Position)
        {
            auto* Result=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);Result->Initialize(0,1.f);
            Result->Health=Result->MaxHealth=10000.f;Result->Shield=Result->MaxShield=0.f;Mode->Enemies.AddUnique(Result);return Result;
        }
        FRogueDamageHit Hit(ERogueWeapon Weapon,int32 Volley=1,bool bCritical=false)
        {
            auto Result=RogueDamage::LegacyHit(100.f,Weapon!=ERogueWeapon::Staff,URogueRunReport::WeaponSource(Weapon));
            Result.WeaponVolley=Volley;Result.bCritical=bCritical;
            auto& Budget=VolleyBudgets.FindOrAdd(Volley);if(!Budget)Budget=MakeShared<FRogueWeaponVolleyBudget>();
            Budget->VolleyNumber=Volley;Result.EquipmentVolley=Budget;return Result;
        }
        float Base()const{return Mode->Hero->GetCombatStats().Damage;}
        ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityItemCatalogTest,"ProjectRogue.Scarcity.NamedItemCatalogAndPersistence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityItemCatalogTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_ScarcityItems_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* Profile=NewObject<URogueProgression>(NewObject<UGameInstance>());Profile->ResetProfile();Profile->SaveSlot=Slot;
    Profile->Obols=100000;FRandomStream Random(713062);TSet<FName> Ids;TMap<FName,int32> Unique,Legendary,Weapons;TArray<FGuid> Saved;
    TestEqual(TEXT("Sixteen new definitions"),RogueScarcityItems::Catalog().Num(),16);
    for(int32 I=0;I<RogueScarcityItems::Catalog().Num();++I)
    {
        const auto& Definition=RogueScarcityItems::Catalog()[I];const auto Item=Profile->GenerateNamedItem(Random,4,Definition.Id);
        TestTrue(TEXT("Every definition generates a valid distinct named identity"),Item.Id.IsValid()&&!Ids.Contains(Item.NamedId));Ids.Add(Item.NamedId);Saved.Add(Item.Id);
        TestEqual(TEXT("The art index follows stable four-by-four row order"),RogueScarcityItems::ArtIndex(Item.NamedId),I);
        (Item.Rarity==ERogueRarity::Unique?Unique:Legendary).FindOrAdd(Definition.CharacterId)++;
        if(Item.Slot==ERogueSlot::Weapon)Weapons.FindOrAdd(Definition.CharacterId)++;
        TestEqual(TEXT("Descriptions use the actual named catalog"),URogueProgression::GetNamedEquipment().FindByPredicate([&](const auto& D){return D.Id==Item.NamedId;})->EffectDescription,FString(Definition.Description));
        Profile->SelectCharacter(Definition.CharacterId);const int32 Index=Profile->Inventory.Add(Item);
        TestTrue(TEXT("Theme hero can equip the actual generated item"),Profile->EquipItem(Index));
        TestTrue(TEXT("Named effect is discoverable from any equipment slot"),Profile->HasEquippedEffect(Item.SpecialEffectId));
        TestFalse(TEXT("Equipped Unique/Legendary gear is protected against salvage"),Profile->CanSalvageItem(Index));
        TestTrue(TEXT("Ordinary affixes are craftable"),Profile->BeginReroll(Index,0));
        TestTrue(TEXT("Canceling the proposed affix retains the immutable named effect"),Profile->ResolveReroll(Profile->GetPendingReroll().TransactionId,false)&&Profile->Inventory[Index].SpecialEffectId==Definition.Id);
    }
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {TestEqual(TEXT("Each hero gains two Unique items"),Unique.FindRef(Character),2);TestEqual(TEXT("Each hero gains two Legendary items"),Legendary.FindRef(Character),2);TestEqual(TEXT("Each hero gains one signature weapon"),Weapons.FindRef(Character),1);}
    TestTrue(TEXT("New and original item identities pass actual profile persistence validation"),Profile->Save());
    auto* Reloaded=NewObject<URogueProgression>(NewObject<UGameInstance>());Reloaded->ResetProfile();Reloaded->SaveSlot=Slot;
    TestTrue(TEXT("All named items reload through normal validation"),Reloaded->LoadProfile());
    for(int32 I=0;I<Saved.Num();++I)
    {
        const int32 Index=Reloaded->FindItemIndex(Saved[I]);TestTrue(TEXT("Stable item GUID survives reload"),Index!=INDEX_NONE);
        if(Index!=INDEX_NONE)TestEqual(TEXT("Stable effect identity survives reload"),Reloaded->Inventory[Index].SpecialEffectId,RogueScarcityItems::Catalog()[I].Id);
    }
    // Rarity is drawn before choosing a member of that rarity's catalog.
    // This sample catches accidental additive rolls for every new named definition.
    int32 UniqueRolls=0,LegendaryRolls=0;FRandomStream LootRandom(713063);
    for(int32 I=0;I<20000;++I)
    {const auto Item=Profile->GenerateItem(LootRandom,4);UniqueRolls+=Item.Rarity==ERogueRarity::Unique;LegendaryRolls+=Item.Rarity==ERogueRarity::Legendary;}
    TestTrue(TEXT("Catalog growth preserves approximately 0.9 percent Unique odds"),UniqueRolls>=110&&UniqueRolls<=260);
    TestTrue(TEXT("Catalog growth preserves approximately 0.1 percent Legendary odds"),LegendaryRolls>=6&&LegendaryRolls<=40);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityHopliteItemTest,"ProjectRogue.Scarcity.HopliteItemEffects",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityHopliteItemTest::RunTest(const FString& Parameters)
{
    using namespace RogueScarcityItemTests;
    FWorld W(TEXT("FallenHoplite"),{TEXT("Gatebreaker"),TEXT("AshenHeel"),TEXT("LastRank"),TEXT("Oathplate")});
    auto* E=W.Enemy(FVector(200,0,0));E->Shield=E->MaxShield=200.f;auto Hit=W.Hit(ERogueWeapon::Spear);
    E->TakeTypedHit(Hit);TestTrue(TEXT("Gatebreaker increases actual shield loss by forty percent"),FMath::IsNearlyEqual(E->Shield,60.f,.001f));
    E->TakeTypedHit(Hit);TestEqual(TEXT("Breaking the shield never spills into Life"),E->Health,10000.f);
    E->Health=4000.f;E->TakeTypedHit(Hit);TestTrue(TEXT("Ashen Heel controls an already wounded enemy"),FMath::IsNearlyEqual(E->GetSlowFraction(),.2f)&&E->GetSlowRemaining()>1.f);
    auto Bleed=W.Hit(ERogueWeapon::Spear);Bleed.BleedDPS=1.f;Bleed.bAllowEquipmentProcs=false;E->TakeTypedHit(Bleed);
    const float Before=E->Health;E->TakeTypedHit(Hit);
    TestTrue(TEXT("Last Rank rewards maintaining reach against bleeding targets"),FMath::IsNearlyEqual(Before-E->Health,125.f,.01f));
    E->SetActorLocation(FVector(50,0,0));const float Near=E->Health;E->TakeTypedHit(Hit);
    TestTrue(TEXT("Last Rank does not apply inside the close range"),FMath::IsNearlyEqual(Near-E->Health,100.f,.01f));
    W.Mode->Hero->NamedItemState.OnHurt(W.Mode->RunTime);E->TakeTypedHit(Hit);TestTrue(TEXT("Oathplate converts a recent wound into a single curse"),E->IsHexed());
    auto* Other=W.Enemy(FVector(90,0,0));Other->TakeTypedHit(Hit);TestFalse(TEXT("One wound cannot curse several spear targets"),Other->IsHexed());
    W.Mode->Hero->NamedItemState.OnHurt(W.Mode->RunTime+.1f);Other->TakeTypedHit(Hit);TestFalse(TEXT("A new wound cannot bypass the six-second cooldown"),Other->IsHexed());
    W.Mode->RunTime+=7.f;W.Mode->Hero->NamedItemState.OnHurt(W.Mode->RunTime);Other->TakeTypedHit(Hit);TestTrue(TEXT("Oathplate recovers only after its actual cooldown"),Other->IsHexed());
    W.Mode->Hero->ResetForRun();auto* ResetTarget=W.Enemy(FVector(100,0,0));ResetTarget->TakeTypedHit(Hit);TestFalse(TEXT("A new run clears the armed retaliation"),ResetTarget->IsHexed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityHecateItemTest,"ProjectRogue.Scarcity.HecateItemEffects",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityHecateItemTest::RunTest(const FString& Parameters)
{
    using namespace RogueScarcityItemTests;
    FWorld W(TEXT("Hecate"),{TEXT("ThreefoldWick"),TEXT("MourningThread"),TEXT("VeilOfEchoes"),TEXT("ChoirmastersSeal")});
    auto* E=W.Enemy(FVector(200,0,0));auto* A=W.Enemy(FVector(220,25,0));auto* B=W.Enemy(FVector(220,-25,0));auto* C=W.Enemy(FVector(320,0,0));
    E->TakeTypedHit(W.Hit(ERogueWeapon::Staff,2));TestEqual(TEXT("The second staff attack does not burn"),E->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);
    E->TakeTypedHit(W.Hit(ERogueWeapon::Staff,3));TestTrue(TEXT("The third staff attack ignites its direct target"),E->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f);
    A->TakeTypedHit(W.Hit(ERogueWeapon::Staff,3));TestEqual(TEXT("Additional direct targets in that volley do not get another ignition"),A->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);
    E->TakeTypedHit(W.Hit(ERogueWeapon::Staff,6));
    C->TakeTypedHit(W.Hit(ERogueWeapon::Staff,3));TestEqual(TEXT("An older flight cannot ignite again after a newer third volley arrives"),C->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);
    E->ApplyHex(5.f,.1f);E->TakeTypedHit(W.Hit(ERogueWeapon::Staff,4));
    TestTrue(TEXT("Mourning Thread adds actual decay to cursed targets"),E->GetStatusRemaining(ERogueStatusEffect::Decay)>0.f);
    TestTrue(TEXT("Veil spreads real burn to the two nearest reachable neighbors"),A->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f&&B->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f);
    TestEqual(TEXT("The third neighbor is outside the two-target branch budget"),C->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);
    const float Before=E->Health;auto Summon=RogueDamage::LegacyHit(100.f,false,TEXT("Summon.OssuaryArchers"),true);E->TakeTypedHit(Summon);
    TestTrue(TEXT("The choir adds one 50-percent magical Echo and both packets retain the ten-percent curse"),FMath::IsNearlyEqual(Before-E->Health,165.f,.02f));
    const float Second=E->Health;E->TakeTypedHit(Summon);TestTrue(TEXT("Dense summons share one two-second cooldown"),FMath::IsNearlyEqual(Second-E->Health,110.f,.02f));
    const auto& Report=W.Mode->RunReport->GetSummary();TestTrue(TEXT("Choir damage is attributed to the actual named item"),Report.Damage.ContainsByPredicate([](const auto& Entry){return Entry.SourceId==TEXT("Effect.ChoirmastersSeal")&&Entry.Damage>0;}));
    W.Mode->RunTime+=3.f;auto Disabled=W.Hit(ERogueWeapon::Staff,6);Disabled.bAllowEquipmentProcs=false;C->TakeTypedHit(Disabled);
    TestEqual(TEXT("Secondary and synthetic hits cannot invoke equipment procs"),C->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityAtalantaItemTest,"ProjectRogue.Scarcity.AtalantaItemEffects",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityAtalantaItemTest::RunTest(const FString& Parameters)
{
    using namespace RogueScarcityItemTests;
    FWorld W(TEXT("Atalanta"),{TEXT("FarshoreString"),TEXT("BriarKnuckles"),TEXT("PursuersKnot"),TEXT("DuskquiverBelt")});
    auto* E=W.Enemy(FVector(500,0,0));auto* A=W.Enemy(FVector(525,20,0));auto* B=W.Enemy(FVector(525,-20,0));auto* C=W.Enemy(FVector(600,0,0));
    for(FName Power:{FName(TEXT("Thunderbolt")),FName(TEXT("Stormchain")),FName(TEXT("GlacialTrail")),FName(TEXT("PowerMight.GlacialTrail")),FName(TEXT("Rend"))})
        W.Mode->BoonRanks[URogueDivinity::FindPower(Power)]=1;
    const auto PowersBefore=W.Mode->BoonRanks;
    E->TakeTypedHit(W.Hit(ERogueWeapon::Bow,1,true));
    TestTrue(TEXT("Farshore slows a distant target"),FMath::IsNearlyEqual(E->GetSlowFraction(),.35f));
    const float Branch=W.Base()*.25f;
    TestTrue(TEXT("Critical Briar Knuckles strike the two closest controlled-target neighbors"),FMath::IsNearlyEqual(10000.f-A->Health,Branch,.02f)&&FMath::IsNearlyEqual(10000.f-B->Health,Branch,.02f));
    TestEqual(TEXT("Third target is not hit by the branch"),C->Health,10000.f);
    auto Power=RogueDamage::LegacyHit(100.f,false,TEXT("Power.Thunderbolt"));const float Marked=E->Health;E->TakeTypedHit(Power);
    TestTrue(TEXT("Pursuer's Knot boosts actual acquired-power hit packets on the quarry"),FMath::IsNearlyEqual(Marked-E->Health,115.f,.02f));
    auto Upgrade=RogueDamage::LegacyHit(100.f,false,TEXT("Power.Stormchain"));const float Upgraded=E->Health;E->TakeTypedHit(Upgrade);
    TestTrue(TEXT("Owned upgrades of an acquired power retain the quarry benefit"),FMath::IsNearlyEqual(Upgraded-E->Health,115.f,.02f));
    for(FName Passive:{FName(TEXT("Power.GlacialTrail")),FName(TEXT("Power.PowerMight.GlacialTrail")),FName(TEXT("Power.Rend")),FName(TEXT("Power.StaticField"))})
    {
        auto Excluded=RogueDamage::LegacyHit(100.f,false,Passive);const float Prior=E->Health;E->TakeTypedHit(Excluded);
        TestTrue(TEXT("Dash passives, their upgrades, ordinary passives and unowned powers are excluded"),FMath::IsNearlyEqual(Prior-E->Health,100.f,.02f));
    }
    Power.Delivery|=ERogueDamageDelivery::DamageOverTime;const float Dot=E->Health;E->TakeTypedHit(Power);TestTrue(TEXT("The quarry does not amplify damage over time"),FMath::IsNearlyEqual(Dot-E->Health,100.f,.02f));
    W.Mode->Hero->NamedItemState.OnDodge(W.Mode->RunTime);const float AB=A->Health,BB=B->Health;E->TakeTypedHit(W.Hit(ERogueWeapon::Bow));
    TestTrue(TEXT("Duskquiver's armed arrow ricochets once into two targets"),FMath::IsNearlyEqual(AB-A->Health,Branch,.02f)&&FMath::IsNearlyEqual(BB-B->Health,Branch,.02f));
    const float Repeat=A->Health;E->TakeTypedHit(W.Hit(ERogueWeapon::Bow));TestEqual(TEXT("One dodge cannot repeat its ricochets"),A->Health,Repeat);
    W.Mode->RunTime+=7.f;W.Mode->Hero->NamedItemState.OnDodge(W.Mode->RunTime);W.Mode->RunTime+=3.1f;
    const float Expired=A->Health;E->TakeTypedHit(W.Hit(ERogueWeapon::Bow));TestEqual(TEXT("The three-second dodge opening expires"),A->Health,Expired);
    TestTrue(TEXT("Named effects never grant an independent power"),W.Mode->BoonRanks==PowersBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityKeianaItemTest,"ProjectRogue.Scarcity.KeianaItemEffects",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityKeianaItemTest::RunTest(const FString& Parameters)
{
    using namespace RogueScarcityItemTests;
    FWorld W(TEXT("StyxWolf"),{TEXT("GravetideFang"),TEXT("Huntscar"),TEXT("MoonpackLoop"),TEXT("RedWake")});
    auto* Hero=W.Mode->Hero.Get();auto* E=W.Enemy(FVector(100,0,0));
    Hero->Stats.CritChance=0.f;Hero->SetManualAim(true,E->GetActorLocation());
    float ThirdRootDamage=0.f;
    for(int32 Step=0;Step<600&&Hero->GetReleasedPrimaryAttackCount()<3;++Step)
    {
        const float Prior=E->Health;W.Mode->RunTime+=.01f;Hero->Tick(.01f);
        if(Hero->GetReleasedPrimaryAttackCount()==3)ThirdRootDamage=Prior-E->Health;
        else TestEqual(TEXT("The first two sword roots do not schedule Gravetide Echoes"),Hero->GetPendingMeleeFollowups(),0);
    }
    if(!TestEqual(TEXT("The real sword path releases three roots"),Hero->GetReleasedPrimaryAttackCount(),3))return false;
    TestTrue(TEXT("The third root actually damages its target"),ThirdRootDamage>0.f);
    TestEqual(TEXT("Third sword attack schedules one melee Echo"),Hero->GetPendingMeleeFollowups(),1);
    TestEqual(TEXT("Gravetide uses the shared melee path rather than a second item attack"),Hero->NamedItemState.PendingCount(),0);
    const float Before=E->Health;W.Mode->Phase=ERoguePhase::ChoosingBoon;Hero->Tick(1.f);
    TestEqual(TEXT("An open menu cannot release pending item attacks"),E->Health,Before);
    TestEqual(TEXT("The menu preserves the pending melee Echo"),Hero->GetPendingMeleeFollowups(),1);
    W.Mode->Phase=ERoguePhase::Playing;W.Mode->RunTime+=.21f;Hero->Tick(.21f);
    TestTrue(TEXT("Gravetide Echoes the captured root at the current Echo damage"),FMath::IsNearlyEqual(Before-E->Health,ThirdRootDamage*Hero->GetCombatStats().GetEchoDamageMultiplier(),.02f));
    TestEqual(TEXT("The shared melee Echo resolves exactly once"),Hero->GetPendingMeleeFollowups(),0);
    TestEqual(TEXT("The Echo cannot count as a new sword root"),Hero->GetReleasedPrimaryAttackCount(),3);
    auto* A=W.Enemy(FVector(110,25,0));auto* B=W.Enemy(FVector(110,-25,0));auto* C=W.Enemy(FVector(140,0,0));
    auto Bleed=W.Hit(ERogueWeapon::Sword);Bleed.BleedDPS=1.f;Bleed.bAllowEquipmentProcs=false;E->TakeTypedHit(Bleed);
    auto Wolf=RogueDamage::LegacyHit(1.f,true,TEXT("Summon.AlphaPack"),true);E->TakeTypedHit(Wolf);
    auto Secondary=W.Hit(ERogueWeapon::Sword);Secondary.bAllowEquipmentProcs=false;const float BeforeEcho=E->Health;E->TakeTypedHit(Secondary);
    TestTrue(TEXT("A subordinate melee echo cannot gain or consume the pack mark"),FMath::IsNearlyEqual(BeforeEcho-E->Health,100.f,.02f));
    const float Marked=E->Health;E->TakeTypedHit(W.Hit(ERogueWeapon::Sword));TestTrue(TEXT("A wolf's bleeding mark strengthens the next sword hit"),FMath::IsNearlyEqual(Marked-E->Health,120.f,.02f));
    const float Consumed=E->Health;E->TakeTypedHit(W.Hit(ERogueWeapon::Sword));TestTrue(TEXT("That pack mark is consumed once"),FMath::IsNearlyEqual(Consumed-E->Health,100.f,.02f));
    W.Mode->Hero->NamedItemState.OnHurt(W.Mode->RunTime);const float BeforeScar=A->Health;W.Mode->Hero->NamedItemState.Tick(W.Mode);
    TestTrue(TEXT("Huntscar retaliates with actual bounded damage"),FMath::IsNearlyEqual(BeforeScar-A->Health,W.Base()*.2f,.02f));
    TestEqual(TEXT("The fourth neighbor is outside the retaliation budget"),C->Health,10000.f);
    E->Health=10.f;const float BeforeWake=A->Health;E->TakeTypedHit(W.Hit(ERogueWeapon::Sword,4));
    TestEqual(TEXT("A bleeding sword kill schedules two Red Wake strikes"),W.Mode->Hero->NamedItemState.PendingCount(),2);
    W.Mode->RunTime+=.3f;W.Mode->Hero->NamedItemState.Tick(W.Mode);
    TestTrue(TEXT("Red Wake delivers its limited nonrecursive follow-ups"),FMath::IsNearlyEqual(BeforeWake-A->Health,W.Base()*.25f,.02f));
    for(int32 Step=0;Step<600&&Hero->GetReleasedPrimaryAttackCount()<6;++Step)
    {W.Mode->RunTime+=.01f;Hero->Tick(.01f);}
    TestEqual(TEXT("A later third sword root prepares a fresh Echo"),Hero->GetPendingMeleeFollowups(),1);
    Hero->ResetForRun();TestEqual(TEXT("Restarting clears delayed item attacks and marks"),Hero->NamedItemState.PendingCount(),0);
    TestEqual(TEXT("Restarting clears the pending shared melee Echo"),Hero->GetPendingMeleeFollowups(),0);
    return true;
}
#endif
