#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueSalvageTests
{
FRogueItem Item(URogueProgression* Profile,FRandomStream& Random,ERogueRarity Rarity,ERogueSlot Slot)
{
    for(int32 Attempt=0;Attempt<10000;++Attempt)
    {
        auto Candidate=Profile->GenerateItem(Random,10,Rarity);
        if(Candidate.Rarity==Rarity&&Candidate.Slot==Slot)return Candidate;
    }
    return FRogueItem();
}
FRogueItem Named(URogueProgression* Profile,FRandomStream& Random,ERogueRarity Rarity)
{
    for(const auto& Definition:Profile->GetNamedEquipment())if(Definition.Rarity==Rarity)
        return Profile->GenerateNamedItem(Random,10,Definition.Id);
    return FRogueItem();
}
FString InventoryText(const TArray<FRogueItem>& Items)
{
    FString Result;
    for(const auto& Item:Items){FString Text;FRogueItem::StaticStruct()->ExportText(Text,&Item,nullptr,nullptr,PPF_None,nullptr);Result+=Text+TEXT("\n");}
    return Result;
}
FString ProfilesText(const TArray<FRogueCharacterSaveData>& Profiles)
{
    FString Result;
    for(const auto& Profile:Profiles){FString Text;FRogueCharacterSaveData::StaticStruct()->ExportText(Text,&Profile,nullptr,nullptr,PPF_None,nullptr);Result+=Text+TEXT("\n");}
    return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSalvageTransactionsTest,"ProjectRogue.Progression.FilteredSalvageAtomicityAndSharedProtections",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSalvageTransactionsTest::RunTest(const FString& Parameters)
{
    using namespace RogueSalvageTests;
    auto* Instance=NewObject<UGameInstance>();auto* Profile=URogueProgression::CreateTransientProfile(Instance);
    Profile->Obols=10000;FRandomStream Random(987314);
    const FName ActiveHero=Profile->GetActiveCharacterId();
    TestTrue(TEXT("An inactive character is initialized for shared protections"),Profile->SelectCharacter(TEXT("Hecate"))&&Profile->SelectCharacter(ActiveHero));
    for(auto& Gear:Profile->Inventory)Gear.bLocked=true;
    TArray<FGuid> Boots;
    for(int32 Index=0;Index<45;++Index)
    {
        const auto Gear=Item(Profile,Random,ERogueRarity::Common,ERogueSlot::Boots);
        if(!TestTrue(TEXT("Fixture generates valid Common boots"),Gear.Id.IsValid()))return false;
        Profile->Inventory.Add(Gear);Boots.Add(Gear.Id);
    }
    Profile->Inventory[Profile->FindItemIndex(Boots[0])].bLocked=true;
    Profile->Inventory[Profile->FindItemIndex(Boots[1])].bFavorite=true;
    TestTrue(TEXT("An inactive character equips one of the shared boots"),Profile->EquipCharacterItem(TEXT("Hecate"),Boots[2],2));
    const auto CommonArmor=Item(Profile,Random,ERogueRarity::Common,ERogueSlot::Armor);
    const auto MagicArmor=Item(Profile,Random,ERogueRarity::Magic,ERogueSlot::Armor);
    const auto RareArmor=Item(Profile,Random,ERogueRarity::Rare,ERogueSlot::Armor);
    const auto RareHead=Item(Profile,Random,ERogueRarity::Rare,ERogueSlot::Head);
    const auto Unique=Named(Profile,Random,ERogueRarity::Unique),Legendary=Named(Profile,Random,ERogueRarity::Legendary);
    Profile->Inventory.Append({CommonArmor,MagicArmor,RareArmor,RareHead,Unique,Legendary});
    TestTrue(TEXT("Inactive character starts a paid reforge on shared armor"),Profile->BeginCharacterReroll(TEXT("Hecate"),RareArmor.Id,0));
    const auto Pending=Profile->CreateCharacterView(TEXT("Hecate"))->GetPendingReroll();
    const auto ActiveEquipment=Profile->Equipped;
    FRogueSalvageFilter BootsFilter;BootsFilter.SlotFilter=int32(ERogueSlot::Boots);
    const auto BootsQuote=Profile->GetSalvageQuote(BootsFilter,ERogueSalvageBatch::Common);
    TestEqual(TEXT("Bulk selection spans more than one full collection page"),BootsQuote.ItemIds.Num(),42);
    TestTrue(TEXT("The quote excludes locked, favorite and inactive-equipped items"),BootsQuote.CanSalvage()&&!BootsQuote.ItemIds.Contains(Boots[0])&&!BootsQuote.ItemIds.Contains(Boots[1])&&!BootsQuote.ItemIds.Contains(Boots[2]));
    TestFalse(TEXT("Slot filter excludes Common armor from a boots batch"),BootsQuote.ItemIds.Contains(CommonArmor.Id));
    FRogueSalvageFilter CrossedFilter=BootsFilter;CrossedFilter.RarityFilter=int32(ERogueRarity::Magic);
    TestFalse(TEXT("Rarity and category filters intersect the selected bulk rarity"),Profile->GetSalvageQuote(CrossedFilter,ERogueSalvageBatch::Common).CanSalvage());
    FRogueSalvageFilter Favorites;Favorites.bFavoritesOnly=true;
    TestFalse(TEXT("Favorites-only view has no destructible favorites"),Profile->GetSalvageQuote(Favorites,ERogueSalvageBatch::All).CanSalvage());
    FRogueSalvageFilter HighOnly;HighOnly.RarityFilter=int32(ERogueRarity::Unique);
    TestFalse(TEXT("Even All with a Unique filter never includes high-rarity items"),Profile->GetSalvageQuote(HighOnly,ERogueSalvageBatch::All).CanSalvage());
    FRogueSalvageFilter InvalidFilter;InvalidFilter.SlotFilter=99;
    TestFalse(TEXT("Malformed filters cannot broaden salvage scope"),Profile->GetSalvageQuote(InvalidFilter,ERogueSalvageBatch::All).CanSalvage());
    const auto AllQuote=Profile->GetSalvageQuote({},ERogueSalvageBatch::All);
    TestTrue(TEXT("All excludes both high rarities and an inactive pending reforge"),AllQuote.CanSalvage()&&!AllQuote.ItemIds.Contains(Unique.Id)&&!AllQuote.ItemIds.Contains(Legendary.Id)&&!AllQuote.ItemIds.Contains(RareArmor.Id));
    FString Reason;
    for(const FGuid Id:{Boots[0],Boots[1],Boots[2],RareArmor.Id})
        TestTrue(TEXT("Every protected individual item rejects even a confirmed hammer action"),!Profile->SalvageItemById(Id,true,&Reason)&&!Reason.IsEmpty());
    auto Invalid=Item(Profile,Random,ERogueRarity::Common,ERogueSlot::Boots);Invalid.Name.Empty();Profile->Inventory.Add(Invalid);
    TestTrue(TEXT("Invalid items are excluded from batch and hammer paths"),!Profile->GetSalvageQuote({},ERogueSalvageBatch::All).ItemIds.Contains(Invalid.Id)&&!Profile->SalvageItemById(Invalid.Id,true));
    Profile->Inventory.RemoveAt(Profile->FindItemIndex(Invalid.Id));

    const int32 BankBeforeStale=Profile->Obols,CountBeforeStale=Profile->Inventory.Num();
    Profile->Inventory[Profile->FindItemIndex(Boots[3])].bLocked=true;
    TestFalse(TEXT("Protection applied after quoting invalidates the entire batch"),Profile->SalvageQuotedItems(BootsQuote,&Reason));
    TestTrue(TEXT("A rejected stale quote changes neither currency nor inventory"),Profile->Obols==BankBeforeStale&&Profile->Inventory.Num()==CountBeforeStale);
    Profile->Inventory[Profile->FindItemIndex(Boots[3])].bLocked=false;
    auto Tampered=BootsQuote;Tampered.ItemIds.Add(BootsQuote.ItemIds[0]);
    TestFalse(TEXT("Duplicate GUIDs cannot be paid twice"),Profile->SalvageQuotedItems(Tampered));
    Tampered=BootsQuote;Tampered.ItemIds.Add(Unique.Id);Tampered.Obols+=Profile->GetSalvageValue(Profile->FindItemIndex(Unique.Id));
    TestFalse(TEXT("A tampered batch cannot add a Unique item"),Profile->SalvageQuotedItems(Tampered));
    Profile->Inventory.Swap(0,Profile->Inventory.Num()-1);
    const int32 BeforeCount=Profile->Inventory.Num(),BeforeObols=Profile->Obols;
    TestTrue(TEXT("GUID snapshot survives changed inventory indices"),Profile->SalvageQuotedItems(BootsQuote,&Reason));
    TestEqual(TEXT("Bulk removes precisely the quoted items"),Profile->Inventory.Num(),BeforeCount-BootsQuote.ItemIds.Num());
    TestEqual(TEXT("Bulk credits precisely the aggregate quoted amount"),int64(Profile->Obols),int64(BeforeObols)+BootsQuote.Obols);
    TestFalse(TEXT("Replaying the same quote cannot credit or destroy twice"),Profile->SalvageQuotedItems(BootsQuote));
    TestTrue(TEXT("Bulk preserves active hero, loadout and another hero's pending result"),Profile->GetActiveCharacterId()==ActiveHero&&Profile->Equipped==ActiveEquipment&&Profile->CreateCharacterView(TEXT("Hecate"))->GetPendingReroll().TransactionId==Pending.TransactionId);
    TestTrue(TEXT("Common hammer action requires no confirmation"),Profile->SalvageItemById(CommonArmor.Id));
    for(const FGuid Id:{Unique.Id,Legendary.Id})
    {
        const int32 Bank=Profile->Obols;
        TestFalse(TEXT("Unique and Legendary require individual confirmation"),Profile->SalvageItemById(Id,false,&Reason));
        TestTrue(TEXT("Unconfirmed high rarity retains both item and bank"),Profile->FindItemIndex(Id)!=INDEX_NONE&&Profile->Obols==Bank);
        TestTrue(TEXT("Confirmation destroys only the exact named GUID"),Profile->SalvageItemById(Id,true));
        TestFalse(TEXT("Repeated confirmation cannot hit a replacement array index"),Profile->SalvageItemById(Id,true));
    }
    const auto* Preview=Profile->CreateCharacterView(TEXT("Atalanta"));
    TestTrue(TEXT("Preview-only starter identity is not salvageable on the account"),Preview&&!Profile->SalvageItemById(Preview->Equipped[0],true));

    const FString SaveSlot=TEXT("ProjectRogue_Salvage_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(SaveSlot,0);};
    auto* Atomic=URogueProgression::CreateTransientProfile(Instance);Atomic->Obols=1000;
    for(auto& Gear:Atomic->Inventory)Gear.bLocked=true;
    const auto First=Item(Atomic,Random,ERogueRarity::Rare,ERogueSlot::Boots),Second=Item(Atomic,Random,ERogueRarity::Rare,ERogueSlot::Boots);
    Atomic->Inventory.Append({First,Second});Atomic->SaveSlot=SaveSlot;
    if(!TestTrue(TEXT("Atomic salvage fixture has a real saved baseline"),Atomic->Save()))return false;
    const auto AtomicQuote=Atomic->GetSalvageQuote({},ERogueSalvageBatch::All);
    const auto SavedInventory=InventoryText(Atomic->Inventory),SavedProfiles=ProfilesText(Atomic->CharacterProfiles);
    const int32 SavedObols=Atomic->Obols;
    Atomic->SaveSlot=TEXT("Invalid:SalvageFixture");
    TestFalse(TEXT("A failed native save rejects the whole bulk transaction"),Atomic->SalvageQuotedItems(AtomicQuote,&Reason));
    TestTrue(TEXT("Failed bulk restores item data, order, obols and character records"),InventoryText(Atomic->Inventory)==SavedInventory&&ProfilesText(Atomic->CharacterProfiles)==SavedProfiles&&Atomic->Obols==SavedObols&&!Atomic->LastSaveSucceeded);
    Atomic->SaveSlot=SaveSlot;
    auto* Reloaded=URogueProgression::CreateTransientProfile(Instance);Reloaded->SaveSlot=SaveSlot;
    TestTrue(TEXT("Failed commit leaves the saved baseline intact"),Reloaded->LoadProfile()&&InventoryText(Reloaded->Inventory)==SavedInventory&&Reloaded->Obols==SavedObols);
    TestTrue(TEXT("The unchanged quote can commit after saving recovers"),Atomic->SalvageQuotedItems(AtomicQuote));
    TestTrue(TEXT("Successful batch persists exact removal and credit"),Reloaded->LoadProfile()&&Reloaded->FindItemIndex(First.Id)==INDEX_NONE&&Reloaded->FindItemIndex(Second.Id)==INDEX_NONE&&int64(Reloaded->Obols)==int64(SavedObols)+AtomicQuote.Obols);

    auto* Capped=URogueProgression::CreateTransientProfile(Instance);
    for(auto& Gear:Capped->Inventory)Gear.bLocked=true;
    Capped->Inventory.Append({First,Second});Capped->Obols=1000000000-int32(AtomicQuote.Obols)+1;
    const auto CapQuote=Capped->GetSalvageQuote({},ERogueSalvageBatch::All);
    TestTrue(TEXT("Aggregate overflow disables an otherwise eligible batch"),CapQuote.ItemIds.Num()==2&&!CapQuote.CanSalvage()&&!Capped->SalvageQuotedItems(CapQuote));
    TestTrue(TEXT("An overflowed batch never clips currency or destroys a subset"),Capped->FindItemIndex(First.Id)!=INDEX_NONE&&Capped->FindItemIndex(Second.Id)!=INDEX_NONE);
    Capped->Obols=1000000000-int32(AtomicQuote.Obols);Capped->bSaveBlocked=true;
    TestTrue(TEXT("Protected profile blocks quotes and individual salvage"),!Capped->GetSalvageQuote({},ERogueSalvageBatch::All).CanSalvage()&&!Capped->SalvageItemById(First.Id));
    Capped->bSaveBlocked=false;
    TestTrue(TEXT("A batch may fill the currency cap exactly"),Capped->SalvageQuotedItems(Capped->GetSalvageQuote({},ERogueSalvageBatch::All))&&Capped->Obols==1000000000);
    return true;
}
#endif
