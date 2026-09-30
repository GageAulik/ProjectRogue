#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "RogueInventoryTestHelpers.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueSharedInventoryTests
{
FRogueItem Ring()
{
    FRogueItem Item;Item.Id=FGuid::NewGuid();Item.BaseId=TEXT("MoonstoneRing");Item.Name=TEXT("Shared moonstone ring");
    Item.Slot=ERogueSlot::Ring;Item.ItemLevel=10;Item.Rarity=ERogueRarity::Rare;
    FRogueAffixRoll Roll;Roll.Type=ERogueAffix::CritChance;Roll.Value=6;Item.Affixes.Add(Roll);
    Roll.Type=ERogueAffix::ChainRange;Roll.Value=20;Item.Affixes.Add(Roll);return Item;
}
FString ItemText(const FRogueItem& Item)
{FString Out;FRogueItem::StaticStruct()->ExportText(Out,&Item,nullptr,nullptr,PPF_None,nullptr);return Out;}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSharedInventoryTest,"ProjectRogue.Progression.SharedGearAcrossCharactersAndForge",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSharedInventoryTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_SharedGear_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);P->SaveSlot=Slot;P->Obols=10000;
    for(const FName Id:{FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf")),FName(TEXT("FallenHoplite")),FName(TEXT("Hecate"))})
        TestTrue(TEXT("Create the four independent character loadouts"),P->SelectCharacter(Id));
    FRandomStream Random(1976);const FRogueItem Bow=P->GenerateNamedItem(Random,10,TEXT("Moonstring"));
    const FRogueItem Ring=RogueSharedInventoryTests::Ring();const FGuid Run=FGuid::NewGuid();
    const int32 BeforeCount=P->Inventory.Num();
    TestTrue(TEXT("Hecate recovers a bow and ring through ordinary run rewards"),P->AwardRun(Run,29,{Bow,Ring},500,TEXT("Hecate")));
    TestEqual(TEXT("Each recovered item is owned exactly once"),P->Inventory.Num(),BeforeCount+2);
    const auto HecateLoadout=P->Equipped;
    TestFalse(TEXT("Shared ownership does not bypass Hecate's staff restriction"),P->EquipItem(P->FindItemIndex(Bow.Id),0));
    TestTrue(TEXT("Atalanta can equip the same bow recovered by Hecate"),P->EquipCharacterItem(TEXT("Atalanta"),Bow.Id,0));
    TestTrue(TEXT("Editing another loadout preserves the active character"),P->GetActiveCharacterId()==TEXT("Hecate")&&P->Equipped==HecateLoadout);
    for(const FName Id:{FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf")),FName(TEXT("FallenHoplite"))})
    {
        const auto* View=P->CreateCharacterView(Id);if(!TestNotNull(TEXT("Every character can inspect shared gear"),View))return false;
        TestEqual(TEXT("All four views have the same collection count"),View->Inventory.Num(),P->Inventory.Num());
        const int32 Index=View->FindItemIndex(Bow.Id);
        TestTrue(TEXT("Every view resolves the exact recovered bow record"),Index!=INDEX_NONE&&RogueSharedInventoryTests::ItemText(View->Inventory[Index])==RogueSharedInventoryTests::ItemText(Bow));
    }
    TestFalse(TEXT("An inactive character's equipped bow cannot be salvaged"),P->SalvageItem(P->FindItemIndex(Bow.Id)));
    TestTrue(TEXT("One owned accessory can be assigned to two character loadouts"),P->EquipCharacterItem(TEXT("Hecate"),Ring.Id,6)&&P->EquipCharacterItem(TEXT("Atalanta"),Ring.Id,6));
    TestEqual(TEXT("Sharing a loadout reference does not clone the item"),P->Inventory.Num(),BeforeCount+2);
    TestTrue(TEXT("Favorite changes from another character update the shared item"),P->SetCharacterItemFavorite(TEXT("StyxWolf"),Ring.Id,true)&&P->Inventory[P->FindItemIndex(Ring.Id)].bFavorite);
    TestTrue(TEXT("Lock changes propagate to every view"),P->SetCharacterItemLocked(TEXT("FallenHoplite"),Ring.Id,true)&&P->CreateCharacterView(TEXT("Atalanta"))->Inventory[P->FindItemIndex(Ring.Id)].bLocked);
    TestTrue(TEXT("Shared lock can be removed deliberately"),P->SetCharacterItemLocked(TEXT("Atalanta"),Ring.Id,false));
    const int32 Bank=P->Obols;
    TestTrue(TEXT("Shared equipped accessory can be forged once"),P->BeginCharacterReroll(TEXT("Hecate"),Ring.Id,0));
    const FRoguePendingReroll Offer=P->GetPendingReroll();
    TestFalse(TEXT("A second character cannot pay while the shared forge has a pending offer"),P->BeginCharacterReroll(TEXT("Atalanta"),Ring.Id,0));
    TestTrue(TEXT("Accepting the shared modifier commits once"),P->ResolveCharacterReroll(TEXT("Hecate"),Offer.TransactionId,true));
    TestEqual(TEXT("Exactly the quoted forge amount was charged"),P->Obols,Bank-Offer.PaidCost);
    TestFalse(TEXT("A stale forge resolution cannot apply a second time"),P->ResolveCharacterReroll(TEXT("Hecate"),Offer.TransactionId,true));
    for(const FName Id:{FName(TEXT("Hecate")),FName(TEXT("Atalanta"))})
    {
        const auto* Worn=P->CreateCharacterView(Id)->GetEquippedItemAtSlot(6);
        TestTrue(TEXT("Both loadouts use the canonical newly forged item"),Worn&&Worn->Id==Ring.Id&&Worn->Affixes[0].Type==Offer.NewRoll.Type&&Worn->Affixes[0].Value==Offer.NewRoll.Value&&Worn->RerollCount==1);
    }
    TestTrue(TEXT("Removing one character reference succeeds"),P->UnequipCharacterSlot(TEXT("Hecate"),6));
    TestFalse(TEXT("Other character's reference still protects the shared ring"),P->CanSalvageItem(P->FindItemIndex(Ring.Id)));
    TestTrue(TEXT("Shared favorite flag can be removed"),P->SetCharacterItemFavorite(TEXT("Hecate"),Ring.Id,false));
    TestTrue(TEXT("Removing the final reference permits salvage"),P->UnequipCharacterSlot(TEXT("Atalanta"),6)&&P->CanSalvageItem(P->FindItemIndex(Ring.Id)));
    TestTrue(TEXT("Salvage removes exactly one shared item"),P->SalvageCharacterItem(TEXT("StyxWolf"),Ring.Id));
    for(const FName Id:{FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf")),FName(TEXT("FallenHoplite"))})
        TestEqual(TEXT("Salvaged identity disappears from every fresh view"),P->CreateCharacterView(Id)->FindItemIndex(Ring.Id),INDEX_NONE);
    TestFalse(TEXT("Old reward receipt cannot recreate salvaged gear"),P->AwardRun(Run,29,{Bow,Ring},500,TEXT("Hecate")));
    const int64 HecateXP=P->GetCharacterExperience();const FRogueItem Late=P->GenerateNamedItem(Random,8,TEXT("StyxThorn"));
    TestTrue(TEXT("A late run reward shares gear while crediting the character who played"),P->AwardRun(FGuid::NewGuid(),0,{Late},777,TEXT("Atalanta")));
    TestTrue(TEXT("Late reward does not redirect character XP"),P->GetCharacterExperience()==HecateXP&&P->GetCharacterExperience(TEXT("Atalanta"))==777&&P->FindItemIndex(Late.Id)!=INDEX_NONE);
    auto* Saved=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));if(!TestNotNull(TEXT("Shared gear save reloads"),Saved))return false;
    TestEqual(TEXT("Only the account owns serialized equipment"),Saved->Account.Inventory.Num(),P->Inventory.Num());
    for(const auto& C:Saved->Characters)TestTrue(TEXT("New character save records contain no item copies"),C.Inventory.IsEmpty());
    auto* Q=URogueProgression::CreateTransientProfile(GI);Q->SaveSlot=Slot;
    if(!TestTrue(TEXT("Shared collection round-trips native persistence"),Q->LoadProfile()))return false;
    TestEqual(TEXT("Reload retains exact shared item count"),Q->Inventory.Num(),P->Inventory.Num());
    TestEqual(TEXT("Reload preserves Atalanta's recovered bow reference"),Q->CreateCharacterView(TEXT("Atalanta"))->Equipped[0],Bow.Id);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSharedInventoryMigrationTest,"ProjectRogue.Progression.VersionNineSharedInventoryMigration",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSharedInventoryMigrationTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_SharedGearMigration_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Backup=Slot+TEXT("_v9_backup");
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(Backup,0);};
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);P->Obols=10000;
    for(const FName Id:{FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf")),FName(TEXT("Hecate"))})P->SelectCharacter(Id);
    P->AwardRun(FGuid::NewGuid(),0,{},P->GetExperienceForCharacterLevel(12),TEXT("Hecate"));
    P->BuyTalent(P->FindTalentIndex(TEXT("Hecate.FirstFlame")));
    const auto Ring=RogueSharedInventoryTests::Ring();P->Inventory.Add(Ring);P->SetItemFavorite(P->FindItemIndex(Ring.Id),true);
    FRandomStream Random(395);const auto Bow=P->GenerateNamedItem(Random,11,TEXT("Moonstring"));P->Inventory.Add(Bow);P->SetItemLocked(P->FindItemIndex(Bow.Id),true);
    P->BeginReroll(P->FindItemIndex(Ring.Id),0);P->StoreActiveCharacter();
    auto* Legacy=NewObject<URogueSaveGame>();Legacy->Version=9;Legacy->ActiveCharacterId=P->GetActiveCharacterId();
    Legacy->Characters=P->CharacterProfiles;Legacy->Account.Obols=P->Obols;Legacy->Account.RewardedRuns=P->RewardedRuns.Array();
    for(auto& Character:Legacy->Characters)
        if(Character.CharacterId==TEXT("Hecate")) Character.CharacterExperience=2475; // Original level-12 threshold.
    RogueInventoryFixtures::PopulateLegacyInventories(*Legacy,P->Inventory);
    TestTrue(TEXT("Write genuine v9 per-character inventory fixture"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    TArray<uint8> Original,BackedUp;UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
    auto* Q=URogueProgression::CreateTransientProfile(GI);Q->SaveSlot=Slot;
    if(!TestTrue(TEXT("v9 migrates all old collections into account ownership"),Q->LoadProfile()))return false;
    TestTrue(TEXT("Migration preserves exact original v9 bytes in backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&BackedUp==Original);
    TestEqual(TEXT("Migration neither charges nor grants currency"),Q->Obols,P->Obols);
    TestEqual(TEXT("Migration retains every gear record once"),Q->Inventory.Num(),P->Inventory.Num());
    for(const auto& Old:P->Inventory)
    {
        const int32 Index=Q->FindItemIndex(Old.Id);
        TestTrue(TEXT("IDs, affixes, rarity, favorite, lock and forge history survive exactly"),Index!=INDEX_NONE&&RogueSharedInventoryTests::ItemText(Q->Inventory[Index])==RogueSharedInventoryTests::ItemText(Old));
    }
    for(const auto& Old:Legacy->Characters)
    {
        const auto* Actual=Q->CharacterProfiles.FindByPredicate([&](const auto& C){return C.CharacterId==Old.CharacterId;});
        if(!TestNotNull(TEXT("All character loadouts survive"),Actual))return false;
        auto Expected=Old;Expected.Inventory.Reset();Expected.Equipped.SetNum(9);FString A,B;
        if(Expected.CharacterId==TEXT("Hecate")) Expected.CharacterExperience=P->GetExperienceForCharacterLevel(12);
        FRogueCharacterSaveData::StaticStruct()->ExportText(A,&Expected,nullptr,nullptr,PPF_None,nullptr);
        FRogueCharacterSaveData::StaticStruct()->ExportText(B,Actual,nullptr,nullptr,PPF_None,nullptr);
        TestEqual(TEXT("Level progress, talents, equipped IDs, blessings and paid choices survive migration"),B,A);
    }
    TestTrue(TEXT("Migrated shared bow is already visible to Atalanta"),Q->CreateCharacterView(TEXT("Atalanta"))->FindItemIndex(Bow.Id)!=INDEX_NONE);
    const auto Offer=Q->GetPendingReroll();
    TestTrue(TEXT("Old paid forge offer resolves after migration"),Q->ResolveReroll(Offer.TransactionId,true));
    TestFalse(TEXT("Migrated forge offer cannot resolve twice"),Q->ResolveReroll(Offer.TransactionId,true));
    TestTrue(TEXT("Atalanta equips Hecate's migrated locked bow without copying it"),Q->EquipCharacterItem(TEXT("Atalanta"),Bow.Id,0));
    auto* Again=URogueProgression::CreateTransientProfile(GI);Again->SaveSlot=Slot;
    TestTrue(TEXT("Second load keeps the same canonical collection and rank allocations"),Again->LoadProfile()&&Again->Inventory.Num()==Q->Inventory.Num()&&Again->GetCharacterExperience()==Q->GetCharacterExperience()&&Again->GetSpentTalentPoints()==Q->GetSpentTalentPoints());
    TestTrue(TEXT("Second load cannot replace the original backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&BackedUp==Original);
    return true;
}
#endif
