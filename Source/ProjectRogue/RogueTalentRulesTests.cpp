#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueTalentTestHelpers.h"
#include "RogueSaveGame.h"
#include "RogueInventoryTestHelpers.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMandatoryTalentArrowsTest,"ProjectRogue.Progression.MandatoryArrowsAndGlobalTierGates",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHistoricalTalentRanksTest,"ProjectRogue.Progression.VersionNineTalentLayoutCompatibility",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

namespace RogueArrowTests
{
    URogueProgression* Funded(FName Character)
    {
        auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
        P->SelectCharacter(Character);P->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(50));return P;
    }
    bool HasPositiveStat(const FRogueTalentDefinition& D,ERogueAffix Stat)
    {return D.Modifiers.ContainsByPredicate([&](const auto& M){return M.Effect==ERogueTalentEffect::Stat&&M.Stat==Stat&&M.Value>0;});}
}

bool FRogueMandatoryTalentArrowsTest::RunTest(const FString& Parameters)
{
    const auto& T=URogueProgression::GetTalents();int32 Tested=0;
    for(int32 Index=0;Index<T.Num();++Index)
    {
        const auto& Target=T[Index];if(Target.PrerequisiteIds.IsEmpty())continue;
        if(!TestEqual(TEXT("Sparse arrow target has exactly one explicit source"),Target.PrerequisiteIds.Num(),1))continue;
        const int32 Source=URogueProgression::FindTalentIndex(Target.PrerequisiteIds[0]);
        if(!TestTrue(TEXT("Mandatory source resolves"),T.IsValidIndex(Source)))continue;
        ++Tested;const auto& Parent=T[Source];
        auto* P=RogueArrowTests::Funded(Target.CharacterId);
        if(!TestTrue(TEXT("Other talents can fund the global target gate without buying its mandatory source"),RogueTalentFixtures::FundEarlierTiers(P,Index,Parent.Id)))continue;
        TestEqual(TEXT("Funding fixture leaves the source unlearned"),P->GetTalentRank(Parent.Id),0);
        const int32 Spent=P->GetSpentTalentPoints(),Bank=P->Obols;
        TestFalse(TEXT("Global tier points alone cannot bypass an unlearned arrow source"),P->BuyTalent(Index));
        TestTrue(TEXT("Rejected arrow purchase preserves points and obols"),P->GetSpentTalentPoints()==Spent&&P->Obols==Bank);
        if(Parent.MaxRank>1)
        {
            TestTrue(TEXT("Source can be learned below its final rank"),RogueTalentFixtures::BuyThroughRank(P,Source,Parent.MaxRank-1));
            TestFalse(TEXT("An almost-complete source still blocks the arrow target"),P->BuyTalent(Index));
        }
        if(TestTrue(TEXT("Source reaches its actual maximum through legal purchases"),RogueTalentFixtures::BuyThroughRank(P,Source,Parent.MaxRank)))
            TestTrue(TEXT("Full source and global tier points together unlock the target"),P->BuyTalent(Index));

        auto* SourceOnly=RogueArrowTests::Funded(Target.CharacterId);
        if(!TestTrue(TEXT("Source can be fully ranked before funding the lower target tier"),RogueTalentFixtures::BuyThroughRank(SourceOnly,Source,Parent.MaxRank)))continue;
        TestTrue(TEXT("Source-only fixture remains below the target's separate point breakpoint"),SourceOnly->GetEarlierTierSpentPoints(Target.Tier)<Target.RequiredPointsSpent);
        TestFalse(TEXT("A complete arrow source cannot bypass the global tier breakpoint"),SourceOnly->BuyTalent(Index));
        TestTrue(TEXT("Adding the missing earlier-tier points makes the target purchasable"),RogueTalentFixtures::FundEarlierTiers(SourceOnly,Index)&&SourceOnly->BuyTalent(Index));
    }
    TestEqual(TEXT("Every mandatory arrow has independent source and point-gate coverage"),Tested,16);
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {
        const int32 Index=T.IndexOfByPredicate([&](const auto& D){return D.CharacterId==Character&&D.Tier>=2&&D.PrerequisiteIds.IsEmpty();});
        if(!TestTrue(TEXT("Character retains unlinked later-tier choices"),Index!=INDEX_NONE))continue;
        auto* P=RogueArrowTests::Funded(Character);
        TestFalse(TEXT("Unlinked target still needs earlier-tier investment"),P->BuyTalent(Index));
        TestTrue(TEXT("Unlinked target needs only the global point gate"),RogueTalentFixtures::FundEarlierTiers(P,Index)&&P->BuyTalent(Index));
        TSet<int32> Columns;for(int32 N:P->GetActiveTalentIndices())if(T[N].Tier<T[Index].Tier&&P->HasTalent(T[N].Id))Columns.Add(FMath::RoundToInt(T[N].GraphPosition.X/168));
        TestTrue(TEXT("Tier investment can combine ranks from multiple columns"),Columns.Num()>1);
    }
    // Representative mechanical relationships protect intent without snapshotting
    // all 144 nodes, exact numbers, display copy or every authored layout cell.
    struct FSynergy{const TCHAR* Source;const TCHAR* Target;ERogueAffix From;ERogueAffix To;ERogueTalentEffect TargetEffect=ERogueTalentEffect::Stat;};
    const FSynergy Examples[]={
        {TEXT("Hoplite.ShieldBearing"),TEXT("Hoplite.AnchorOfBronze"),ERogueAffix::MaxHealth,ERogueAffix::MaxHealth},
        {TEXT("Hecate.FirstPact"),TEXT("Hecate.ArmyCommander"),ERogueAffix::SummonDamage,ERogueAffix::SummonCapacity},
        {TEXT("Atalanta.SteadyDraw"),TEXT("Atalanta.HeavyDraw"),ERogueAffix::CritChance,ERogueAffix::PrimaryAttackRange},
        {TEXT("StyxWolf.DeepHowl"),TEXT("StyxWolf.HuntersRush"),ERogueAffix::Stamina,ERogueAffix::Stamina,ERogueTalentEffect::DodgeAttackDamage}
    };
    for(const auto& Pair:Examples)
    {
        const int32 Source=URogueProgression::FindTalentIndex(Pair.Source),Target=URogueProgression::FindTalentIndex(Pair.Target);
        if(!TestTrue(TEXT("Representative themed pair preserves stable identities"),T.IsValidIndex(Source)&&T.IsValidIndex(Target)))continue;
        const bool TargetBenefit=Pair.TargetEffect==ERogueTalentEffect::Stat?RogueArrowTests::HasPositiveStat(T[Target],Pair.To):
            T[Target].Modifiers.ContainsByPredicate([&](const FRogueTalentModifier& M){return M.Effect==Pair.TargetEffect&&M.Value>0.f;});
        TestTrue(TEXT("Mandatory relationship retains its complementary stat or conditional mechanic"),T[Target].PrerequisiteIds.Contains(T[Source].Id)&&RogueArrowTests::HasPositiveStat(T[Source],Pair.From)&&TargetBenefit);
    }
    return true;
}

bool FRogueHistoricalTalentRanksTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_TalentArrowV9_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* Seed=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());Seed->SaveSlot=Slot;Seed->Obols=987;
    if(!TestTrue(TEXT("Create isolated equipment/profile shell"),Seed->Save()))return false;
    auto* V9=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));if(!TestNotNull(TEXT("Read profile shell"),V9))return false;
    // Point First was an independent tier-zero entry in the shipped v9 layout.
    // Its new tier-four position must not invalidate that earlier legal purchase.
    V9->Version=9;auto& Hero=V9->Characters[0];Hero.CharacterExperience=2475; // Original level-12 threshold.
    const auto SharedInventory=V9->Account.Inventory;RogueInventoryFixtures::PopulateLegacyInventories(*V9,SharedInventory);
    FRogueTalentPurchase Old;Old.TalentId=TEXT("Hoplite.PointFirst");Old.Rank=1;
    TestEqual(TEXT("Missing historical receipt marker defaults to legacy rules"),Old.RulesRevision,0);
    Hero.TalentPurchases.Add(Old);
    if(!TestTrue(TEXT("Write the frozen legacy entry allocation"),UGameplayStatics::SaveGameToSlot(V9,Slot,0)))return false;
    auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());P->SaveSlot=Slot;
    if(!TestTrue(TEXT("Changed layout accepts the existing v9 allocation"),P->LoadProfile()))return false;
    const int32 Entry=URogueProgression::FindTalentIndex(Old.TalentId);
    TestTrue(TEXT("Legacy load preserves rank, earned/spent/available points and currency"),P->GetTalentRank(Old.TalentId)==1&&P->GetEarnedTalentPoints()==12&&P->GetSpentTalentPoints()==1&&P->GetAvailableTalentPoints()==11&&P->Obols==987);
    TestEqual(TEXT("Legacy load preserves progress at the level-twelve boundary"),P->GetCharacterExperience(),URogueProgression::GetExperienceForCharacterLevel(12));
    TestFalse(TEXT("A further rank on the preserved node must meet its new point gate"),P->BuyTalent(Entry));
    const float AttackInterval=P->CalculateStats({}).AttackInterval;
    TestTrue(TEXT("Legacy allocation can save under the current graph"),P->Save());
    auto* Reload=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());Reload->SaveSlot=Slot;
    TestTrue(TEXT("Legacy receipt survives an ordinary save/reload without a reset"),Reload->LoadProfile()&&Reload->GetTalentRank(Old.TalentId)==1&&Reload->GetSpentTalentPoints()==1&&Reload->Obols==987&&FMath::IsNearlyEqual(Reload->CalculateStats({}).AttackInterval,AttackInterval));
    P->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(30)-P->GetCharacterExperience());
    if(!TestTrue(TEXT("Existing character can fund current requirements and buy a new rank"),RogueTalentFixtures::PrepareNextRank(P,Entry)&&P->BuyTalent(Entry)))return false;
    const int32 Spent=P->GetSpentTalentPoints(),Earned=P->GetEarnedTalentPoints();const int64 XP=P->GetCharacterExperience();
    auto* Updated=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    const auto* Receipt=Updated?Updated->Characters[0].TalentPurchases.FindByPredicate([&](const auto& R){return R.TalentId==Old.TalentId;}):nullptr;
    TestTrue(TEXT("New rank records current prerequisite rules"),Receipt&&Receipt->Rank==2&&Receipt->RulesRevision==URogueProgression::CurrentTalentRulesRevision);
    auto* Final=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());Final->SaveSlot=Slot;
    TestTrue(TEXT("New-rule purchase reloads with the same XP and earned/spent point totals"),Final->LoadProfile()&&Final->GetTalentRank(Old.TalentId)==2&&Final->GetEarnedTalentPoints()==Earned&&Final->GetSpentTalentPoints()==Spent&&Final->GetCharacterExperience()==XP&&Final->Obols==987);
    return true;
}
#endif
