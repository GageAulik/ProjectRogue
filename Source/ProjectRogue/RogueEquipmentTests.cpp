#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "RogueInventoryTestHelpers.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEquipmentExpansionTest,"ProjectRogue.Progression.CharacterEquipmentTransactions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEquipmentMigrationTest,"ProjectRogue.Progression.VersionFiveEquipmentMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

namespace RogueEquipmentTests
{
    FRogueItem Ring(FName Base,ERogueAffix A,float X,ERogueAffix B,float Y)
    {
        FRogueItem I; I.Id=FGuid::NewGuid(); I.BaseId=Base; I.Name=Base.ToString(); I.Slot=ERogueSlot::Ring;
        I.ItemLevel=10; I.Rarity=ERogueRarity::Rare;
        FRogueAffixRoll R; R.Type=A; R.Value=X; I.Affixes.Add(R); R.Type=B; R.Value=Y; I.Affixes.Add(R);
        return I;
    }
    bool SameStats(const FRogueStats& A,const FRogueStats& B)
    {
        for(TFieldIterator<FProperty> It(FRogueStats::StaticStruct());It;++It)
            if(!It->Identical_InContainer(&A,&B)) return false;
        return true;
    }
}

bool FRogueEquipmentExpansionTest::RunTest(const FString& Parameters)
{
    using A=ERogueAffix;
    const FString Slot=TEXT("ProjectRogue_Equipment_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI);
    P->SaveSlot=Slot; P->Obols=10000;
    TestEqual(TEXT("Eight equipment positions exist"),P->Equipped.Num(),8);
    TestTrue(TEXT("Legacy category values are unchanged"),int32(ERogueSlot::Weapon)==0&&int32(ERogueSlot::Armor)==1&&int32(ERogueSlot::Boots)==2&&int32(ERogueSlot::Amulet)==3);
    TestEqual(TEXT("Amulets display as necklaces"),P->SlotName(ERogueSlot::Amulet),FString(TEXT("Necklace")));
    const FRogueItem First=RogueEquipmentTests::Ring(TEXT("SignetOfValor"),A::Strength,20,A::Stamina,40);
    const FRogueItem Second=RogueEquipmentTests::Ring(TEXT("MoonstoneRing"),A::CritChance,6,A::ChainRange,20);
    const FRogueItem Third=RogueEquipmentTests::Ring(TEXT("SpiritSeal"),A::SummonDamage,20,A::SummonHealth,20);
    const int32 I=P->Inventory.Add(First),J=P->Inventory.Add(Second),K=P->Inventory.Add(Third);
    TestEqual(TEXT("First ring uses first empty position"),P->ResolveEquipSlot(I),6);
    TestTrue(TEXT("First ring equips"),P->EquipItem(I));
    TestEqual(TEXT("Next ring uses second empty position"),P->ResolveEquipSlot(J),7);
    TestTrue(TEXT("Second ring equips independently"),P->EquipItem(J));
    TestEqual(TEXT("Already worn ring defaults to its current position"),P->ResolveEquipSlot(J),7);
    TestFalse(TEXT("Ring cannot target a belt position"),P->EquipItem(K,4));
    const auto Before=P->Equipped;
    const auto ReplaceFirst=P->CalculateStatsWithItem(K,{},6),ReplaceSecond=P->CalculateStatsWithItem(K,{},7);
    TestTrue(TEXT("Ring comparisons identify the exact replaced position"),!RogueEquipmentTests::SameStats(ReplaceFirst,ReplaceSecond));
    TestTrue(TEXT("Comparison is read-only"),P->Equipped==Before);
    TestTrue(TEXT("Explicit ring replacement equips"),P->EquipItem(K,7));
    TestTrue(TEXT("Comparison matches every final stat after equipping"),RogueEquipmentTests::SameStats(ReplaceSecond,P->CalculateStats({})));
    const auto BeforeSwap=P->CalculateStats({});
    TestTrue(TEXT("Dragging a worn ring swaps identities"),P->EquipItem(I,7)&&P->Equipped[7]==First.Id&&P->Equipped[6]==Third.Id);
    TestTrue(TEXT("Swapping rings cannot duplicate or drop their stats"),RogueEquipmentTests::SameStats(BeforeSwap,P->CalculateStats({})));
    const FGuid OriginalSix=P->Equipped[6]; P->Equipped[6]=P->Equipped[7];
    TestFalse(TEXT("A forged duplicate ring identity cannot save"),P->Save());
    P->Equipped[6]=OriginalSix;
    TestFalse(TEXT("Primary weapon is mandatory"),P->UnequipSlot(0));
    TestTrue(TEXT("Secondary slots can be explicitly emptied"),P->UnequipSlot(6));
    TestTrue(TEXT("Explicit ring target wins over another empty position"),P->EquipItem(J,7)&&!P->Equipped[6].IsValid());

    const FName Active=P->GetActiveCharacterId(); const auto ActiveEquipment=P->Equipped;
    const FRogueStats ActiveStats=P->CalculateStats({}); const int32 OriginalBank=P->Obols;
    auto* View=P->CreateCharacterView(TEXT("Hecate"));
    if(!TestNotNull(TEXT("Inactive character snapshot exists"),View)) return false;
    const FGuid PreviewWeapon=View->Equipped[0];
    TestEqual(TEXT("Repeated browsing retains uncommitted starter identities"),P->CreateCharacterView(TEXT("Hecate"))->Equipped[0],PreviewWeapon);
    TestTrue(TEXT("Browsing never switches active identity, equipment or bank"),P->GetActiveCharacterId()==Active&&P->Equipped==ActiveEquipment&&P->Obols==OriginalBank);
    TestFalse(TEXT("Detached character view is never a persistent profile"),View->IsPersistentProfile());
    View->Inventory.Add(Third); // Fixture ownership is separate; use a fresh GUID below.
    View->Inventory.Last().Id=FGuid::NewGuid(); const FGuid ForeignRing=View->Inventory.Last().Id;
    View->StoreActiveCharacter(); P->StoreActiveCharacter();
    P->Inventory=View->Inventory;
    P->CharacterProfiles.Add(*View->CharacterProfiles.FindByPredicate([](const FRogueCharacterSaveData& C){return C.CharacterId==TEXT("Hecate");}));
    TestTrue(TEXT("Inactive fixture saves through normal validation"),P->Save());
    TestTrue(TEXT("Inactive equipment operation commits by identity"),P->EquipCharacterItem(TEXT("Hecate"),ForeignRing,6));
    TestTrue(TEXT("Inactive equip leaves every active stat unchanged"),RogueEquipmentTests::SameStats(ActiveStats,P->CalculateStats({}))&&P->GetActiveCharacterId()==Active&&P->Equipped==ActiveEquipment);
    TestTrue(TEXT("The shared ring is visible to the active hero too"),P->FindItemIndex(ForeignRing)!=INDEX_NONE);
    TestFalse(TEXT("Gear equipped by an inactive hero cannot be salvaged from the active collection"),P->CanSalvageItem(P->FindItemIndex(ForeignRing)));
    TestTrue(TEXT("Inactive lock is durable"),P->SetCharacterItemLocked(TEXT("Hecate"),ForeignRing,true));
    TestTrue(TEXT("Locked gear may still be equipped"),P->EquipCharacterItem(TEXT("Hecate"),ForeignRing,7));
    TestFalse(TEXT("Locked gear cannot be crafted"),P->BeginCharacterReroll(TEXT("Hecate"),ForeignRing,0));
    TestFalse(TEXT("Equipped locked gear cannot be salvaged"),P->SalvageCharacterItem(TEXT("Hecate"),ForeignRing));
    TestTrue(TEXT("Explicit unlock commits"),P->SetCharacterItemLocked(TEXT("Hecate"),ForeignRing,false));
    View=P->CreateCharacterView(TEXT("Hecate")); const int32 Price=View->GetRerollCost(View->FindItemIndex(ForeignRing));
    const int32 Bank=P->Obols;
    TestTrue(TEXT("Inactive forge payment commits"),P->BeginCharacterReroll(TEXT("Hecate"),ForeignRing,0));
    const FRoguePendingReroll Pending=P->CreateCharacterView(TEXT("Hecate"))->GetPendingReroll();
    TestTrue(TEXT("Inactive pending proposal is discoverable without replacing the active forge"),P->HasAnyPendingReroll()&&!P->HasPendingReroll());
    TestFalse(TEXT("Unresolved inactive forge prevents switching heroes"),P->SelectCharacter(TEXT("Atalanta")));
    TestFalse(TEXT("Repeated inactive payment cannot charge twice"),P->BeginCharacterReroll(TEXT("Hecate"),ForeignRing,0));
    TestEqual(TEXT("Inactive payment subtracts only its quoted price"),P->Obols,Bank-Price);
    auto* Reloaded=URogueProgression::CreateTransientProfile(GI); Reloaded->SaveSlot=Slot;
    if(!TestTrue(TEXT("Inactive pending transaction reloads"),Reloaded->LoadProfile())) return false;
    TestEqual(TEXT("Reload preserves active hero"),Reloaded->GetActiveCharacterId(),Active);
    TestEqual(TEXT("Reload preserves inactive proposal identity"),Reloaded->CreateCharacterView(TEXT("Hecate"))->GetPendingReroll().TransactionId,Pending.TransactionId);
    TestTrue(TEXT("Inactive proposal can be resolved after reload"),Reloaded->ResolveCharacterReroll(TEXT("Hecate"),Pending.TransactionId,true));
    TestFalse(TEXT("Resolution is exactly once"),Reloaded->ResolveCharacterReroll(TEXT("Hecate"),Pending.TransactionId,false));
    TestEqual(TEXT("Resolution never charges again"),Reloaded->Obols,Bank-Price);
    TestTrue(TEXT("Inactive crafting leaves active stats unchanged"),RogueEquipmentTests::SameStats(ActiveStats,Reloaded->CalculateStats({})));
    View=Reloaded->CreateCharacterView(TEXT("Hecate")); const auto& Crafted=View->Inventory[View->FindItemIndex(ForeignRing)];
    TestTrue(TEXT("Accepted candidate is exactly the persisted roll"),Crafted.Affixes[0].Type==Pending.NewRoll.Type&&Crafted.Affixes[0].Value==Pending.NewRoll.Value&&Crafted.RerollCount==1);
    const FString Name=Reloaded->Inventory[0].Name; Reloaded->Inventory[0].Name.Empty(); const int32 BeforeFailure=Reloaded->Obols;
    TestFalse(TEXT("Failed validation rolls back the entire inactive forge transaction"),Reloaded->BeginCharacterReroll(TEXT("Hecate"),ForeignRing,0));
    TestEqual(TEXT("Failed inactive transaction preserves bank"),Reloaded->Obols,BeforeFailure);
    TestFalse(TEXT("Failed inactive transaction exposes no candidate"),Reloaded->CreateCharacterView(TEXT("Hecate"))->HasPendingReroll());
    Reloaded->Inventory[0].Name=Name;
    TestTrue(TEXT("Inactive ring can be unequipped"),Reloaded->UnequipCharacterSlot(TEXT("Hecate"),7));
    TestTrue(TEXT("Inactive favorite protection commits"),Reloaded->SetCharacterItemFavorite(TEXT("Hecate"),ForeignRing,true));
    TestFalse(TEXT("Inactive favorite cannot be salvaged"),Reloaded->SalvageCharacterItem(TEXT("Hecate"),ForeignRing));
    TestTrue(TEXT("Removing favorite protection commits"),Reloaded->SetCharacterItemFavorite(TEXT("Hecate"),ForeignRing,false));
    TestTrue(TEXT("Inactive salvage uses the correct collection"),Reloaded->SalvageCharacterItem(TEXT("Hecate"),ForeignRing));
    TestFalse(TEXT("Stale GUID cannot salvage again after indices shift"),Reloaded->SalvageCharacterItem(TEXT("Hecate"),ForeignRing));
    TestTrue(TEXT("All inactive operations preserve active selection and equipment"),Reloaded->GetActiveCharacterId()==Active&&Reloaded->Equipped==ActiveEquipment);
    return true;
}

bool FRogueEquipmentMigrationTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_MigrateEquipment_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Backup=Slot+TEXT("_v5_backup");
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); UGameplayStatics::DeleteGameInSlot(Backup,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI); P->Obols=10000;
    P->SelectCharacter(TEXT("Hecate")); P->SelectCharacter(TEXT("Atalanta"));
    P->SelectCharacter(TEXT("Hecate")); FRandomStream Random(7109);
    const int32 Item=P->Inventory.Add(P->GenerateNamedItem(Random,8,TEXT("HecatesJudgment")));
    const FGuid ItemId=P->Inventory[Item].Id; P->SetItemFavorite(Item,true); P->BeginReroll(Item,0);
    const FRoguePendingReroll Pending=P->GetPendingReroll(); const int32 Bank=P->Obols;
    P->StoreActiveCharacter();
    auto* Legacy=NewObject<URogueSaveGame>(); Legacy->Version=5; Legacy->ActiveCharacterId=P->GetActiveCharacterId();
    Legacy->Characters=P->CharacterProfiles; Legacy->Account.Obols=Bank; const FGuid Receipt=FGuid::NewGuid(); Legacy->Account.RewardedRuns={Receipt};
    RogueInventoryFixtures::PopulateLegacyInventories(*Legacy,P->Inventory);
    int32 Refund=0;
    for(auto& C:Legacy->Characters)
    {
        C.Equipped.SetNum(4); C.Inventory[0].bLocked=true;
        FRogueTalentPurchase Paid; Paid.TalentId=C.CharacterId==TEXT("FallenHoplite")?FName(TEXT("Hoplite.BronzeDiscipline")):
            C.CharacterId==TEXT("Hecate")?FName(TEXT("Hecate.FirstFlame")):FName(TEXT("Atalanta.BentMoon"));
        Paid.PaidCost=20; C.TalentPurchases={Paid}; Refund+=Paid.PaidCost;
    }
    TestTrue(TEXT("Write isolated genuine four-position v5 fixture"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    TArray<uint8> Original,BackedUp; UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
    auto* Q=URogueProgression::CreateTransientProfile(GI); Q->SaveSlot=Slot;
    if(!TestTrue(TEXT("Valid v5 equipment migrates"),Q->LoadProfile())) return false;
    TestTrue(TEXT("Migration makes an exact original-byte backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&BackedUp==Original);
    TestEqual(TEXT("Migration preserves bank plus exact historical talent refund"),Q->Obols,Bank+Refund);
    TestEqual(TEXT("Migration preserves active identity"),Q->GetActiveCharacterId(),Legacy->ActiveCharacterId);
    TestEqual(TEXT("Migration preserves paid pending identity"),Q->GetPendingReroll().TransactionId,Pending.TransactionId);
    TestEqual(TEXT("Migration preserves paid candidate value"),Q->GetPendingReroll().NewRoll.Value,Pending.NewRoll.Value);
    for(const auto& Old:Legacy->Characters)
    {
        auto* View=Q->CreateCharacterView(Old.CharacterId);
        TestEqual(TEXT("Every inactive and active loadout expands to eight"),View->Equipped.Num(),8);
        for(int32 I=0;I<4;++I) TestEqual(TEXT("Legacy equipment identities stay in place"),View->Equipped[I],Old.Equipped[I]);
        for(int32 I=4;I<8;++I) TestFalse(TEXT("Migration never grants new worn items"),View->Equipped[I].IsValid());
        TestEqual(TEXT("Every migrated character sees the complete shared collection"),View->Inventory.Num(),P->Inventory.Num());
        for(const auto& OldItem:Old.Inventory)
        {
            const int32 Index=View->FindItemIndex(OldItem.Id);
            TestTrue(TEXT("Item identity and protections survive"),Index>=0&&View->Inventory[Index].bLocked==OldItem.bLocked&&View->Inventory[Index].bFavorite==OldItem.bFavorite);
        }
        TestEqual(TEXT("Historical allocations clear after their exact refund"),View->GetSpentTalentPoints(),0);
        TestEqual(TEXT("New permanent progression begins with one earned point"),View->GetAvailableTalentPoints(),1);
    }
    auto* Current=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Migrated current save is readable"),Current)) return false;
    TestEqual(TEXT("Migration writes the current version"),Current->Version,URogueSaveGame::CurrentVersion);
    TestTrue(TEXT("Reward ledger survives migration"),Current->Account.RewardedRuns.Contains(Receipt));
    auto* R=URogueProgression::CreateTransientProfile(GI); R->SaveSlot=Slot;
    TestTrue(TEXT("Second load reads v9 without remigrating"),R->LoadProfile());
    TestEqual(TEXT("Second load cannot refund historical talents twice"),R->Obols,Bank+Refund);
    TestEqual(TEXT("Second load does not duplicate inventory"),R->Inventory.Num(),Q->Inventory.Num());
    TestTrue(TEXT("Second load leaves original backup byte-exact"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&BackedUp==Original);
    TestTrue(TEXT("Migrated pending choice resolves exactly once"),R->ResolveCharacterReroll(TEXT("Hecate"),Pending.TransactionId,true));
    TestFalse(TEXT("Migrated choice cannot be replayed"),R->ResolveCharacterReroll(TEXT("Hecate"),Pending.TransactionId,true));
    TestEqual(TEXT("Migrated forge never charges twice"),R->Obols,Bank+Refund);
    TestEqual(TEXT("Migrated item's attempt history remains one"),R->Inventory[R->FindItemIndex(ItemId)].RerollCount,1);

    auto* Invalid=DuplicateObject<URogueSaveGame>(Current,GetTransientPackage()); Invalid->Characters[0].Equipped.SetNum(4);
    TestTrue(TEXT("Write isolated malformed current profile"),UGameplayStatics::SaveGameToSlot(Invalid,Slot,0));
    TArray<uint8> InvalidBefore,InvalidAfter; UGameplayStatics::LoadDataFromSlot(InvalidBefore,Slot,0);
    auto* Blocked=URogueProgression::CreateTransientProfile(GI); Blocked->SaveSlot=Slot;
    AddExpectedError(TEXT("ProjectRogue profile could not be read or has an unsupported version"),EAutomationExpectedErrorFlags::Contains,1);
    TestFalse(TEXT("A truncated current profile is not guessed to be v5"),Blocked->LoadProfile());
    TestFalse(TEXT("Malformed current profile remains protected from writes"),Blocked->Save());
    TestTrue(TEXT("Rejected current profile is preserved byte-for-byte"),UGameplayStatics::LoadDataFromSlot(InvalidAfter,Slot,0)&&InvalidAfter==InvalidBefore);
    return true;
}
#endif
