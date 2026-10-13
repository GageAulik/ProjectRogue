#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDealer.h"
#include "RogueDealerLayout.h"
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace RogueDealerTests
{
FString Item(const FRogueItem& Value)
{FString Text;FRogueItem::StaticStruct()->ExportText(Text,&Value,nullptr,nullptr,PPF_None,nullptr);return Text;}
FString Stock(const FRogueDealerStock& Value)
{FString Text;FRogueDealerStock::StaticStruct()->ExportText(Text,&Value,nullptr,nullptr,PPF_None,nullptr);return Text;}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDealerDistributionTest,"ProjectRogue.Dealer.WeightedRevealedStock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDealerDistributionTest::RunTest(const FString& Parameters)
{
    FRandomStream Random(408232);RogueDealer::FConfig Settings;int32 Counts[5]={0,0,0,0,0};
    for(int32 I=0;I<200000;++I)++Counts[int32(RogueDealer::PickRarity(Random,Settings))];
    TestTrue(TEXT("Common and Magic dominate dealer stock"),Counts[0]+Counts[1]>180000);
    TestTrue(TEXT("Rare equipment remains uncommon"),Counts[2]>11000&&Counts[2]<15000);
    TestTrue(TEXT("Unique and Legendary each have a small genuine chance"),Counts[3]>600&&Counts[3]<1300&&Counts[4]>40&&Counts[4]<170);
    auto* Profile=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    bool bOrdinaryOnly=false;
    for(int32 Rotation=0;Rotation<24;++Rotation)
    {
        const auto Stock=RogueDealer::GenerateStock(*Profile,Random,18,Settings);
        if(!TestTrue(TEXT("Real production stock has six distinct fully specified offers"),RogueDealer::IsValidStock(Stock)&&Stock.Offers.Num()==6))return false;
        bool bNamed=false;
        for(const auto& Offer:Stock.Offers)
        {
            TestTrue(TEXT("Quoted gear uses established rarity, base, level and actual description"),Offer.Item.Id.IsValid()&&!Offer.Item.BaseId.IsNone()&&
                Offer.Item.ItemLevel>=Settings.MinimumItemLevel&&Offer.Item.ItemLevel<=Settings.MaximumItemLevel&&!Profile->DescribeItem(Offer.Item).IsEmpty()&&Offer.Price>0&&!Offer.bSold);
            bNamed|=Offer.Item.Rarity>=ERogueRarity::Unique;
        }
        bOrdinaryOnly|=!bNamed;
    }
    TestTrue(TEXT("Every rotation does not guarantee a top-rarity item"),bOrdinaryOnly);
    for(int32 Rarity=3;Rarity<=4;++Rarity)
    {
        auto Forced=Settings;for(int32& Weight:Forced.RarityWeights)Weight=0;Forced.RarityWeights[Rarity]=1;
        const auto Stock=RogueDealer::GenerateStock(*Profile,Random,20,Forced);
        for(const auto& Offer:Stock.Offers)
            TestTrue(TEXT("Top rarities use existing exact named equipment and effects"),int32(Offer.Item.Rarity)==Rarity&&
                !Offer.Item.NamedId.IsNone()&&!Offer.Item.SpecialEffectId.IsNone());
    }
    TestFalse(TEXT("A quick abandon cannot rotate stock"),RogueDealer::Qualifies(35.f,300,false,Settings));
    TestFalse(TEXT("Waiting without progress cannot rotate stock"),RogueDealer::Qualifies(300.f,0,false,Settings));
    TestTrue(TEXT("Meaningful survival and combat qualifies"),RogueDealer::Qualifies(180.f,100,false,Settings));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDealerTransactionTest,"ProjectRogue.Dealer.AtomicSharedPurchaseAndRollback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDealerTransactionTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_DealerTransaction_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* GI=NewObject<UGameInstance>();auto* Profile=URogueProgression::CreateTransientProfile(GI);Profile->SaveSlot=Slot;Profile->Obols=10000;
    TestTrue(TEXT("Caster active before visiting dealer"),Profile->SelectCharacter(TEXT("Hecate")));
    FRandomStream Random(47123);FRogueDealerOffer Bow;Bow.Item=Profile->GenerateNamedItem(Random,7,TEXT("Moonstring"));Bow.Price=237;
    Profile->DealerStock.RotationId=FGuid::NewGuid();Profile->DealerStock.Offers={Bow};
    if(!TestTrue(TEXT("Exact advertised stock is committed before purchase"),Profile->Save()))return false;
    const int32 BeforeCount=Profile->Inventory.Num(),BeforeObols=Profile->Obols;const auto Equipped=Profile->Equipped;
    TestFalse(TEXT("Stale rotation identity cannot buy from replacement stock"),Profile->PurchaseDealerOffer(0,FGuid::NewGuid()));
    TestTrue(TEXT("A caster may purchase a bow for another character"),Profile->PurchaseDealerOffer(0,Profile->DealerStock.RotationId));
    const int32 Bought=Profile->FindItemIndex(Bow.Item.Id);
    TestTrue(TEXT("The purchased item exactly matches the revealed identity and rolls"),Bought!=INDEX_NONE&&RogueDealerTests::Item(Profile->Inventory[Bought])==RogueDealerTests::Item(Bow.Item));
    TestTrue(TEXT("One transaction debits exact price, adds one shared item and sells offer"),Profile->Obols==BeforeObols-Bow.Price&&Profile->Inventory.Num()==BeforeCount+1&&Profile->DealerStock.Offers[0].bSold);
    TestTrue(TEXT("Purchase never auto-equips or changes the played character"),Profile->Equipped==Equipped&&Profile->GetActiveCharacterId()==TEXT("Hecate"));
    TestFalse(TEXT("Repeated buy click cannot duplicate item or debit"),Profile->PurchaseDealerOffer(0,Profile->DealerStock.RotationId));
    TestTrue(TEXT("Atalanta sees and can equip the exact shared purchase"),Profile->CreateCharacterView(TEXT("Atalanta"))->FindItemIndex(Bow.Item.Id)!=INDEX_NONE&&
        Profile->EquipCharacterItem(TEXT("Atalanta"),Bow.Item.Id,0));
    const FRogueItem Second=Profile->GenerateNamedItem(Random,5,TEXT("StyxThorn"));
    FRogueDealerOffer Offer;Offer.Item=Second;Offer.Price=311;Profile->DealerStock.Offers.Add(Offer);Profile->Save();
    const int32 Bank=Profile->Obols,Count=Profile->Inventory.Num();const FString BeforeStock=RogueDealerTests::Stock(Profile->DealerStock);
    TArray<uint8> SavedBefore,SavedAfter;UGameplayStatics::LoadDataFromSlot(SavedBefore,Slot,0);
    const int32 ValidLevel=Profile->Inventory[0].ItemLevel;Profile->Inventory[0].ItemLevel=0;
    TestFalse(TEXT("Invalid profile rejects a purchase during save validation"),Profile->PurchaseDealerOffer(1,Profile->DealerStock.RotationId));
    TestTrue(TEXT("Failed validation rolls back bank, inventory and exact unsold stock"),Profile->Obols==Bank&&Profile->Inventory.Num()==Count&&RogueDealerTests::Stock(Profile->DealerStock)==BeforeStock);
    TestTrue(TEXT("Failed purchase preserves exact disk bytes"),UGameplayStatics::LoadDataFromSlot(SavedAfter,Slot,0)&&SavedBefore==SavedAfter);
    Profile->Inventory[0].ItemLevel=ValidLevel;
#if PLATFORM_WINDOWS
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Slot+TEXT(".sav")));
    HANDLE Lock=CreateFileW(*Path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(!TestTrue(TEXT("Lock destination against atomic replacement"),Lock!=INVALID_HANDLE_VALUE))return false;
    ON_SCOPE_EXIT {if(Lock!=INVALID_HANDLE_VALUE)CloseHandle(Lock);};
    TestFalse(TEXT("Real disk commit failure rejects purchase"),Profile->PurchaseDealerOffer(1,Profile->DealerStock.RotationId));
    TestTrue(TEXT("Real disk failure rolls back every transaction field"),Profile->Obols==Bank&&Profile->Inventory.Num()==Count&&RogueDealerTests::Stock(Profile->DealerStock)==BeforeStock);
    TestTrue(TEXT("Real disk failure preserves previous save bytes"),UGameplayStatics::LoadDataFromSlot(SavedAfter,Slot,0)&&SavedBefore==SavedAfter);
    CloseHandle(Lock);Lock=INVALID_HANDLE_VALUE;
#endif
    Profile->Obols=0;
    TestFalse(TEXT("Insufficient banked obols rejects purchase"),Profile->PurchaseDealerOffer(1,Profile->DealerStock.RotationId));
    TestFalse(TEXT("Invalid offer index rejects purchase"),Profile->PurchaseDealerOffer(99,Profile->DealerStock.RotationId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDealerPersistenceTest,"ProjectRogue.Dealer.PersistentStockAndRunReceipts",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDealerPersistenceTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_DealerPersistence_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* GI=NewObject<UGameInstance>();auto* Profile=URogueProgression::CreateTransientProfile(GI);Profile->SaveSlot=Slot;Profile->Obols=100000;
    if(!TestTrue(TEXT("First visit commits initial stock"),Profile->EnsureDealerStock()))return false;
    const auto Initial=Profile->DealerStock;const FString InitialText=RogueDealerTests::Stock(Initial);
    for(int32 Visit=0;Visit<6;++Visit)TestTrue(TEXT("Reopening retains exact offers"),Profile->EnsureDealerStock()&&RogueDealerTests::Stock(Profile->DealerStock)==InitialText);
    TestTrue(TEXT("Character selection preserves shared stock"),Profile->SelectCharacter(TEXT("Hecate"))&&RogueDealerTests::Stock(Profile->DealerStock)==InitialText);
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
    TestTrue(TEXT("Reload restores the same rotation, prices and item rolls"),Reload->LoadProfile()&&RogueDealerTests::Stock(Reload->DealerStock)==InitialText);
    TestTrue(TEXT("Initial offer purchase succeeds"),Reload->PurchaseDealerOffer(0,Reload->DealerStock.RotationId));
    auto* Purchased=URogueProgression::CreateTransientProfile(GI);Purchased->SaveSlot=Slot;Purchased->LoadProfile();
    TestTrue(TEXT("Reload retains sold state and canonical purchased item"),Purchased->DealerStock.Offers[0].bSold&&Purchased->FindItemIndex(Initial.Offers[0].Item.Id)!=INDEX_NONE);
    const FString SoldText=RogueDealerTests::Stock(Purchased->DealerStock);
    TestTrue(TEXT("Quick abandon records ordinary results without dealer rotation"),Purchased->AwardRun(FGuid::NewGuid(),0,{},0,NAME_None,20.f,200,false)&&RogueDealerTests::Stock(Purchased->DealerStock)==SoldText);
    const FGuid RunId=FGuid::NewGuid();
    TestTrue(TEXT("Qualifying recorded descent refreshes stock once"),Purchased->AwardRun(RunId,31,{},10,NAME_None,180.f,100,false));
    TestTrue(TEXT("Rotation and receipt change together"),Purchased->DealerStock.RotationId!=Initial.RotationId&&Purchased->DealerStock.LastRefreshRunId==RunId);
    const FString Refreshed=RogueDealerTests::Stock(Purchased->DealerStock);const int32 Balance=Purchased->Obols;
    TestFalse(TEXT("Duplicate run receipt never refreshes again"),Purchased->AwardRun(RunId,31,{},10,NAME_None,180.f,100,false));
    TestTrue(TEXT("Duplicate results preserve quoted stock and balance"),RogueDealerTests::Stock(Purchased->DealerStock)==Refreshed&&Purchased->Obols==Balance);
    auto* Final=URogueProgression::CreateTransientProfile(GI);Final->SaveSlot=Slot;
    TestTrue(TEXT("Refreshed stock and receipt survive process reload"),Final->LoadProfile()&&RogueDealerTests::Stock(Final->DealerStock)==Refreshed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDealerRefreshTest,"ProjectRogue.Dealer.PaidRefreshAtomicityAndPersistence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDealerRefreshTest::RunTest(const FString&)
{
    const FString Slot=TEXT("ProjectRogue_DealerRefresh_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* GI=NewObject<UGameInstance>();auto* Profile=URogueProgression::CreateTransientProfile(GI);
    Profile->SaveSlot=Slot;Profile->Obols=1000000;
    const auto Settings=RogueDealer::Config();
    const int32 Cost=Profile->GetDealerRefreshCost();
    if(!TestTrue(TEXT("Paid refresh quotes its positive configured cost"),Cost>0&&Cost==Settings.RefreshCostObols))return false;
    if(!TestTrue(TEXT("Stock is saved before a paid refresh"),Profile->EnsureDealerStock()))return false;
    const FGuid RunId=FGuid::NewGuid();
    if(!TestTrue(TEXT("A qualifying run establishes the free-refresh receipt"),Profile->AwardRun(RunId,0,{},0,NAME_None,Settings.MinimumSurvivalSeconds,Settings.MinimumKills,true)))return false;
    if(!TestTrue(TEXT("A sold offer exists before replacing stock"),Profile->PurchaseDealerOffer(0,Profile->DealerStock.RotationId)))return false;
    const FGuid PurchasedItem=Profile->DealerStock.Offers[0].Item.Id,Quote=Profile->DealerStock.RotationId;
    const FString Before=RogueDealerTests::Stock(Profile->DealerStock);
    const int32 Bank=Profile->Obols,InventoryCount=Profile->Inventory.Num();
    const auto Equipped=Profile->Equipped;const FName Character=Profile->GetActiveCharacterId();
    TArray<uint8> SavedBefore,SavedAfter;
    if(!TestTrue(TEXT("Original stock and balance have disk evidence"),UGameplayStatics::LoadDataFromSlot(SavedBefore,Slot,0)))return false;

    TestFalse(TEXT("A stale rendered quote cannot spend obols"),Profile->RefreshDealerStock(FGuid::NewGuid()));
    TestFalse(TEXT("A missing rendered quote cannot spend obols"),Profile->RefreshDealerStock(FGuid()));
    Profile->Obols=Cost-1;
    TestTrue(TEXT("Unaffordable refresh explains the missing obols"),!Profile->GetDealerRefreshReason().IsEmpty());
    TestFalse(TEXT("An unaffordable refresh cannot replace stock"),Profile->RefreshDealerStock(Quote));
    TestTrue(TEXT("Unaffordable refresh preserves exact stock and balance"),Profile->Obols==Cost-1&&RogueDealerTests::Stock(Profile->DealerStock)==Before);
    Profile->Obols=Bank;Profile->bSaveBlocked=true;
    TestFalse(TEXT("A blocked profile cannot refresh"),Profile->RefreshDealerStock(Quote));
    Profile->bSaveBlocked=false;
    const int32 ValidLevel=Profile->Inventory[0].ItemLevel;Profile->Inventory[0].ItemLevel=0;
    TestFalse(TEXT("Save validation failure rejects the refresh"),Profile->RefreshDealerStock(Quote));
    TestTrue(TEXT("Validation failure restores exact offers, sold flags, run receipt and obols"),Profile->Obols==Bank&&RogueDealerTests::Stock(Profile->DealerStock)==Before);
    TestTrue(TEXT("Validation failure preserves original disk bytes"),UGameplayStatics::LoadDataFromSlot(SavedAfter,Slot,0)&&SavedAfter==SavedBefore);
    Profile->Inventory[0].ItemLevel=ValidLevel;
#if PLATFORM_WINDOWS
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Slot+TEXT(".sav")));
    HANDLE Lock=CreateFileW(*Path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(!TestTrue(TEXT("Lock the existing save against atomic replacement"),Lock!=INVALID_HANDLE_VALUE))return false;
    ON_SCOPE_EXIT {if(Lock!=INVALID_HANDLE_VALUE)CloseHandle(Lock);};
    TestFalse(TEXT("Real disk commit failure rejects the refresh"),Profile->RefreshDealerStock(Quote));
    TestTrue(TEXT("Disk failure restores exact stock and balance"),Profile->Obols==Bank&&RogueDealerTests::Stock(Profile->DealerStock)==Before);
    TestTrue(TEXT("Disk failure preserves original save bytes"),UGameplayStatics::LoadDataFromSlot(SavedAfter,Slot,0)&&SavedAfter==SavedBefore);
    CloseHandle(Lock);Lock=INVALID_HANDLE_VALUE;
#endif
    if(!TestTrue(TEXT("One valid quote commits one paid refresh"),Profile->RefreshDealerStock(Quote)))return false;
    const FString Refreshed=RogueDealerTests::Stock(Profile->DealerStock);
    TestTrue(TEXT("Exactly the quoted price is debited"),Profile->Obols==Bank-Cost);
    TestTrue(TEXT("Replacement stock uses a new valid rotation and the same free-run receipt"),
        RogueDealer::IsValidStock(Profile->DealerStock)&&Profile->DealerStock.RotationId!=Quote&&Profile->DealerStock.LastRefreshRunId==RunId);
    TestTrue(TEXT("Sold slots are replaced with unsold offers"),Profile->DealerStock.Offers.Num()==Settings.StockCount&&
        !Profile->DealerStock.Offers.ContainsByPredicate([](const FRogueDealerOffer& Offer){return Offer.bSold;}));
    TestTrue(TEXT("Purchased items, active character and equipped gear remain unchanged"),Profile->Inventory.Num()==InventoryCount&&
        Profile->FindItemIndex(PurchasedItem)!=INDEX_NONE&&Profile->Equipped==Equipped&&Profile->GetActiveCharacterId()==Character);
    TestFalse(TEXT("A duplicate activation of the rendered quote cannot refresh twice"),Profile->RefreshDealerStock(Quote));
    TestFalse(TEXT("The old purchase quote cannot buy replacement stock"),Profile->PurchaseDealerOffer(0,Quote));
    TestTrue(TEXT("Duplicate actions preserve the new stock and exact charge"),Profile->Obols==Bank-Cost&&RogueDealerTests::Stock(Profile->DealerStock)==Refreshed);
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
    TestTrue(TEXT("New offers, receipt, sold state and debit survive reload"),Reload->LoadProfile()&&Reload->Obols==Bank-Cost&&RogueDealerTests::Stock(Reload->DealerStock)==Refreshed);
    TestFalse(TEXT("Manual refresh never erases the completed-run duplicate guard"),Reload->AwardRun(RunId,0,{},0,NAME_None,Settings.MinimumSurvivalSeconds,Settings.MinimumKills,true));
    const FGuid PaidRotation=Reload->DealerStock.RotationId;
    TestTrue(TEXT("A later qualifying run still refreshes without a fee"),Reload->AwardRun(FGuid::NewGuid(),0,{},0,NAME_None,Settings.MinimumSurvivalSeconds,Settings.MinimumKills,true)&&
        Reload->DealerStock.RotationId!=PaidRotation&&Reload->Obols==Bank-Cost);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDealerLayoutTest,"ProjectRogue.UI.DealerReadingScaleAndActionSeparation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDealerLayoutTest::RunTest(const FString&)
{
    const auto Inside=[](const FBox2D& Outer,const FBox2D& Inner)
    {return Inner.Min.X>=Outer.Min.X&&Inner.Min.Y>=Outer.Min.Y&&Inner.Max.X<=Outer.Max.X&&Inner.Max.Y<=Outer.Max.Y;};
    const auto Overlap=[](const FBox2D& A,const FBox2D& B)
    {return A.Min.X<B.Max.X&&A.Max.X>B.Min.X&&A.Min.Y<B.Max.Y&&A.Max.Y>B.Min.Y;};
    for(float Scale:{1.f,1.35f})
    {
        for(int32 I=0;I<6;++I)
        {
            const auto Card=RogueDealerLayout::Card(I,Scale),Buy=RogueDealerLayout::Purchase(I,Scale);
            TestTrue(TEXT("Every offer and purchase stay inside their panel"),Inside(RogueDealerLayout::OffersPanel(),Card)&&Inside(Card,Buy));
            TestTrue(TEXT("Purchase targets remain at least36 logical pixels tall"),Buy.GetSize().Y>=36.f);
            TestTrue(TEXT("Card names retain two enlarged text rows above their purchase action"),Buy.Min.Y-(Card.Min.Y+96.f)-8.f>=52.f);
            TestFalse(TEXT("Offers cannot overlap the refresh footer"),Overlap(Card,RogueDealerLayout::StockMessage())||Overlap(Card,RogueDealerLayout::Refresh()));
            for(int32 J=I+1;J<6;++J)TestFalse(TEXT("Offer hit regions remain separate"),Overlap(Card,RogueDealerLayout::Card(J,Scale)));
        }
    }
    TestTrue(TEXT("Status and refresh action share the same footer row"),RogueDealerLayout::StockMessage().Min.Y==RogueDealerLayout::Refresh().Min.Y);
    TestFalse(TEXT("Status text never covers the refresh target"),Overlap(RogueDealerLayout::StockMessage(),RogueDealerLayout::Refresh()));
    for(int32 I=0;I<2;++I)TestFalse(TEXT("Scrollable comparison cannot cover ring controls"),Overlap(RogueDealerLayout::Comparison(),RogueDealerLayout::Ring(I)));
    TestTrue(TEXT("Dealer content leaves the global save and pending-Forge footer clear"),RogueDealerLayout::OffersPanel().Max.Y<840&&RogueDealerLayout::Ring(1).Max.Y<840);
    return true;
}
#endif
