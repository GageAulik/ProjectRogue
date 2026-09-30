#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "RogueItemArt.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHelmIntegrationTest,"ProjectRogue.Progression.HelmSharedForgeAndMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHelmIntegrationTest::RunTest(const FString&)
{
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);
    const FString Slot=TEXT("ProjectRogue_Helm_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Backup=Slot+TEXT("_v11_backup");
    ON_SCOPE_EXIT{UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(Backup,0);};
    P->SaveSlot=Slot;P->Obols=10000;
    FRogueItem Helm;Helm.Id=FGuid::NewGuid();Helm.BaseId=TEXT("CorinthianHelm");Helm.Name=TEXT("Corinthian Helm");
    Helm.Slot=ERogueSlot::Head;Helm.ItemLevel=10;Helm.Rarity=ERogueRarity::Rare;
    Helm.Affixes={{ERogueAffix::FireDamage,10.f},{ERogueAffix::MaxHealth,40.f}};
    const int32 Index=P->Inventory.Add(Helm);const auto Before=P->CalculateStats({});
    TestEqual(TEXT("Head appends after both saved ring positions"),P->ResolveEquipSlot(Index),8);
    TestTrue(TEXT("Head art has its own atlas region"),RogueItemArt::HasIcon(Helm.BaseId));
    for(const FName Base:{FName(TEXT("CorinthianHelm")),FName(TEXT("OracleHood")),FName(TEXT("LaurelCirclet")),FName(TEXT("WolfguardHelm"))})
    {
        FVector2D UV,Size;
        TestTrue(TEXT("Each head item resolves to its own complete quadrant in the padded replacement sheet"),RogueItemArt::GetUV(Base,UV,Size)&&Size.Equals(FVector2D(.5,.5))&&UV.X+Size.X<=1&&UV.Y+Size.Y<=1&&FString(RogueItemArt::TexturePath(Base)).Contains(TEXT("/Art/Host/T_HelmIcons")));
    }
    TestTrue(TEXT("Head appears in its inventory filter"),P->GetInventoryView(ERogueInventorySort::Newest,int32(ERogueSlot::Head)).Contains(Index));
    TestFalse(TEXT("Helm cannot occupy Ring 2"),P->EquipItem(Index,7));
    const auto Compared=P->CalculateStatsWithItem(Index,{});
    TestTrue(TEXT("Helm equips through the standard transaction"),P->EquipItem(Index));
    const auto After=P->CalculateStats({});
    TestTrue(TEXT("Comparison matches real health and typed damage"),FMath::IsNearlyEqual(Compared.MaxHealth,After.MaxHealth)&&FMath::IsNearlyEqual(After.DamageTypeBonuses.Fire,.1f)&&FMath::IsNearlyEqual(After.DamageTypeBonuses.Physical,.04f)&&After.MaxHealth>Before.MaxHealth);
    TestTrue(TEXT("Every character can equip shared head gear"),P->EquipCharacterItem(TEXT("Atalanta"),Helm.Id,8)&&P->EquipCharacterItem(TEXT("Hecate"),Helm.Id,8)&&P->EquipCharacterItem(TEXT("StyxWolf"),Helm.Id,8));
    TestTrue(TEXT("Helm affixes use the shared signed formatter"),P->DescribeAffix({ERogueAffix::FireDamage,10}).Contains(TEXT("+10%")));
    TestTrue(TEXT("Helm supports the normal forge transaction"),P->BeginReroll(Index,0));
    TestTrue(TEXT("Paid helm forge offer resolves"),P->ResolveReroll(P->GetPendingReroll().TransactionId,true));
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
    TestTrue(TEXT("Shared helm and its forged affix survive reload"),Reload->LoadProfile()&&Reload->GetEquippedItem(ERogueSlot::Head)&&Reload->GetEquippedItem(ERogueSlot::Head)->Id==Helm.Id);
    FRandomStream Random(91526);TSet<FName> Bases;
    for(int32 I=0;I<2000;++I){const auto Item=P->GenerateItem(Random,10);if(Item.Slot==ERogueSlot::Head)Bases.Add(Item.BaseId);}
    TestEqual(TEXT("All four helm families participate in ordinary loot"),Bases.Num(),4);

    // A genuine pre-head fixture cannot contain head items or a ninth worn position.
    auto* Legacy=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Saved fixture exists"),Legacy))return false;
    Legacy->Version=11;Legacy->Account.Inventory.RemoveAll([](const auto& I){return I.Slot==ERogueSlot::Head;});
    for(auto& C:Legacy->Characters)C.Equipped.SetNum(8);
    const auto Expected=Legacy->Characters;const int32 Bank=Legacy->Account.Obols;
    TestTrue(TEXT("Write genuine eight-position fixture"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    TArray<uint8> Original,BackedUp;UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
    auto* Migrated=URogueProgression::CreateTransientProfile(GI);Migrated->SaveSlot=Slot;
    TestTrue(TEXT("Version eleven migrates safely"),Migrated->LoadProfile());
    TestEqual(TEXT("Migration costs nothing"),Migrated->Obols,Bank);
    for(const auto& Old:Expected)
    {
        auto* View=Migrated->CreateCharacterView(Old.CharacterId);
        TestEqual(TEXT("All loadouts receive ninth position"),View->Equipped.Num(),9);
        for(int32 I=0;I<8;++I)TestEqual(TEXT("All original worn GUIDs retain their positions"),View->Equipped[I],Old.Equipped[I]);
        TestFalse(TEXT("Migration leaves head empty"),View->Equipped[8].IsValid());
    }
    TestTrue(TEXT("Migration creates byte-exact backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Original==BackedUp);
    return true;
}
#endif
