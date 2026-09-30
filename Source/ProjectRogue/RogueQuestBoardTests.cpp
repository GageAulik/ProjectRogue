#if WITH_DEV_AUTOMATION_TESTS
#include "RogueQuests.h"
#include "RogueSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

namespace RogueQuestBoardTests
{
FRogueQuestSaveData Fresh(int32 Seed)
{
    FRogueQuestSaveData State;State.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    RogueQuests::InitializeBoards(State,Seed);return State;
}
FString StateText(const FRogueQuestSaveData& State)
{
    FString Text;FRogueQuestSaveData::StaticStruct()->ExportText(Text,&State,nullptr,nullptr,PPF_None,nullptr);return Text;
}
FString RunText(const FRogueQuestRunSnapshot& Snapshot)
{
    FString Text;FRogueQuestRunSnapshot::StaticStruct()->ExportText(Text,&Snapshot,nullptr,nullptr,PPF_None,nullptr);return Text;
}
bool BoardTestAdjacent(FIntPoint A,FIntPoint B)
{
    return FMath::Abs(A.X-B.X)+FMath::Abs(A.Y-B.Y)==1;
}
FString ShapeKey(const TArray<FIntPoint>& Cells)
{
    TArray<int32> Positions;for(FIntPoint Cell:Cells)Positions.Add(Cell.Y*RogueQuests::BoardColumns+Cell.X);
    Positions.Sort();FString Result;for(int32 Position:Positions)Result+=FString::Printf(TEXT("%d,"),Position);return Result;
}
TSet<FName> Visible(const FRogueQuestSaveData& State)
{
    TSet<FName> Result;for(const auto& Definition:RogueQuests::Catalog())if(RogueQuests::IsRevealed(State,Definition.Id))Result.Add(Definition.Id);return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestBoardTopologyTest,"ProjectRogue.Quests.Boards.CenteredStartersAndConnectedCoverage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestBoardTopologyTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestBoardTests;
    const auto State=Fresh(61517);
    if(!TestTrue(TEXT("Fresh board initialization produces a valid account state"),RogueQuests::IsValidState(State)&&RogueQuests::ValidateBoards(State)))return false;
    TestEqual(TEXT("Every logical board has a saved instance"),State.Boards.Num(),RogueQuests::Boards().Num());
    TestTrue(TEXT("Fresh accounts have no legacy reveal receipts"),State.LegacyRevealedQuests.IsEmpty());
    TSet<FName> AllQuestIds,AllBoardIds;TSet<FString> Shapes;
    for(const auto& Board:RogueQuests::Boards())
    {
        TestFalse(TEXT("Logical board identities are unique"),AllBoardIds.Contains(Board.Id));AllBoardIds.Add(Board.Id);
        TestTrue(TEXT("Each board fits a populated seven-by-seven view"),Board.QuestIds.Num()>0&&Board.QuestIds.Num()<=49&&Board.Cells.Num()==Board.QuestIds.Num());
        const FString Shape=ShapeKey(Board.Cells);
        TestFalse(TEXT("Each board has a distinct occupied-cell shape"),Shapes.Contains(Shape));Shapes.Add(Shape);
        TSet<FIntPoint> Cells;for(FIntPoint Cell:Board.Cells)
        {
            TestTrue(TEXT("Authored cells are unique and within the board"),Cell.X>=0&&Cell.X<7&&Cell.Y>=0&&Cell.Y<7&&!Cells.Contains(Cell));Cells.Add(Cell);
        }
        TestTrue(TEXT("Every board includes the middle cell"),Cells.Contains(FIntPoint(3,3)));
        const FName Starter=RogueQuests::BoardStarter(State,Board.Id);int32 Revealed=0;
        TestTrue(TEXT("The saved starter belongs to its own board"),Board.QuestIds.Contains(Starter));
        TestTrue(TEXT("Every selected starter belongs to the explicit attainable starter pool"),Board.StarterQuestIds.Contains(Starter));
        TestTrue(TEXT("Every logical board offers a real random choice of starter"),Board.StarterQuestIds.Num()>1);
        TSet<FName> Candidates;
        for(FName Candidate:Board.StarterQuestIds)
        {
            TestTrue(TEXT("Starter candidates are distinct objectives on their own board"),Board.QuestIds.Contains(Candidate)&&!Candidates.Contains(Candidate));Candidates.Add(Candidate);
            if(Board.CategoryIndex==5)TestTrue(TEXT("Mastery boards always begin with an attainable first-tier objective"),RogueQuests::Find(Candidate)&&RogueQuests::Find(Candidate)->MasteryTier==1);
        }
        TestTrue(TEXT("The one starter is in the exact center"),RogueQuests::BoardGrid(State,Starter)==FIntPoint(3,3));
        for(FName QuestId:Board.QuestIds)
        {
            TestFalse(TEXT("No quest is duplicated on another board"),AllQuestIds.Contains(QuestId));AllQuestIds.Add(QuestId);
            const auto* Definition=RogueQuests::Find(QuestId);
            TestTrue(TEXT("Board assignments preserve the catalog category"),Definition&&Definition->CategoryIndex==Board.CategoryIndex);
            TestTrue(TEXT("Every saved quest position belongs to the authored shape"),Cells.Contains(RogueQuests::BoardGrid(State,QuestId)));
            Revealed+=RogueQuests::IsRevealed(State,QuestId)?1:0;
            const auto Neighbors=RogueQuests::BoardNeighbors(State,QuestId);TSet<FName> UniqueNeighbors;
            for(FName Neighbor:Neighbors)
            {
                TestTrue(TEXT("Discovery edges stay within the board and are unique"),Board.QuestIds.Contains(Neighbor)&&!UniqueNeighbors.Contains(Neighbor));UniqueNeighbors.Add(Neighbor);
                TestTrue(TEXT("Discovery edges join only orthogonally adjacent occupied cells"),BoardTestAdjacent(RogueQuests::BoardGrid(State,QuestId),RogueQuests::BoardGrid(State,Neighbor)));
                TestTrue(TEXT("Discovery adjacency is reciprocal"),RogueQuests::BoardNeighbors(State,Neighbor).Contains(QuestId));
            }
            for(FName Other:Board.QuestIds)
                TestEqual(TEXT("Every cardinal neighbor participates in discovery"),Neighbors.Contains(Other),BoardTestAdjacent(RogueQuests::BoardGrid(State,QuestId),RogueQuests::BoardGrid(State,Other)));
        }
        TestEqual(TEXT("Exactly one objective begins revealed on each fresh board"),Revealed,1);
        TSet<FName> Reached;TArray<FName> Pending;Pending.Add(Starter);
        while(!Pending.IsEmpty())
        {
            const FName Id=Pending.Pop();if(Reached.Contains(Id))continue;Reached.Add(Id);
            Pending.Append(RogueQuests::BoardNeighbors(State,Id));
        }
        TestEqual(TEXT("Every objective is reachable from the centered starter"),Reached.Num(),Board.QuestIds.Num());
    }
    TestEqual(TEXT("The complete catalog appears on the boards exactly once"),AllQuestIds.Num(),RogueQuests::Catalog().Num());
    int32 ListedBoards=0;for(int32 Category=0;Category<RogueQuests::CategoryCount;++Category)
    {
        ListedBoards+=RogueQuests::BoardCount(Category);
        for(int32 Index=0;Index<RogueQuests::BoardCount(Category);++Index)
        {
            const auto* Board=RogueQuests::Board(Category,Index);
            TestTrue(TEXT("Category navigation addresses its own logical boards"),Board&&Board->CategoryIndex==Category&&AllBoardIds.Contains(Board->Id));
        }
    }
    TestEqual(TEXT("Category navigation exposes every logical board"),ListedBoards,State.Boards.Num());
    TMap<FName,TSet<FName>> Starters;TMap<FString,FString> LayoutsByStarter;
    for(int32 Seed=1;Seed<=24;++Seed)
    {
        const auto Sample=Fresh(Seed);
        for(const auto& Board:Sample.Boards)
        {
            Starters.FindOrAdd(Board.BoardId).Add(Board.StarterQuestId);
            const auto* Definition=RogueQuests::BoardForQuest(Board.StarterQuestId);
            TestTrue(TEXT("Every sampled random starter stays in its explicit pool"),Definition&&Definition->StarterQuestIds.Contains(Board.StarterQuestId));
            const FString Key=Board.BoardId.ToString()+TEXT("/")+Board.StarterQuestId.ToString();FString Layout;
            for(const auto& Tile:Board.Tiles)Layout+=FString::Printf(TEXT("%d,%d:%s;"),Tile.Cell.X,Tile.Cell.Y,*Tile.QuestId.ToString());
            if(const auto* Existing=LayoutsByStarter.Find(Key))TestEqual(TEXT("Selecting the same starter preserves the authored assignment of every other objective"),Layout,*Existing);
            else LayoutsByStarter.Add(Key,Layout);
        }
    }
    for(const auto& Board:RogueQuests::Boards())
        if(Board.QuestIds.Num()>1)TestTrue(TEXT("A board does not use a fixed first catalog entry as its starter"),Starters.FindChecked(Board.Id).Num()>1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestBoardPersistenceTest,"ProjectRogue.Quests.Boards.PersistentAssignmentsAndCorruptRejection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestBoardPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestBoardTests;
    auto State=Fresh(7373);const FString Original=StateText(State);
    TestEqual(TEXT("The same explicit seed creates reproducible fixture assignments"),StateText(Fresh(7373)),Original);
    TestTrue(TEXT("Repeated initialization succeeds without rerolling"),RogueQuests::InitializeBoards(State,98989)&&StateText(State)==Original);
    TestTrue(TEXT("Current-state migration never rerolls a board"),RogueQuests::MigrateState(State)&&StateText(State)==Original);
    auto* Save=NewObject<URogueSaveGame>();Save->Quests=State;TArray<uint8> Bytes;
    if(!TestTrue(TEXT("SaveGame serialization accepts persisted board assignments"),UGameplayStatics::SaveGameToMemory(Save,Bytes)))return false;
    const auto* Reload=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if(!TestNotNull(TEXT("The saved board payload reloads"),Reload))return false;
    auto Loaded=Reload->Quests;
    TestTrue(TEXT("SaveGame round-trip preserves roots, seeds, shapes and quest placement exactly"),RogueQuests::IsValidState(Loaded)&&StateText(Loaded)==Original);
    TestTrue(TEXT("Reload followed by initialization and migration remains unchanged"),RogueQuests::InitializeBoards(Loaded,1122)&&RogueQuests::MigrateState(Loaded)&&StateText(Loaded)==Original);
    if(State.Boards.IsEmpty()||State.Boards[0].Tiles.Num()<2)return false;
    const auto Reject=[&](const TCHAR* Message,FRogueQuestSaveData Broken)
    {
        const FString Before=StateText(Broken);
        TestFalse(Message,RogueQuests::IsValidState(Broken));
        TestFalse(TEXT("Corrupt board state cannot pass migration"),RogueQuests::MigrateState(Broken));
        TestEqual(TEXT("Rejected migration preserves the supplied payload"),StateText(Broken),Before);
    };
    auto Broken=State;const auto DuplicateBoard=Broken.Boards[0];Broken.Boards.Add(DuplicateBoard);Reject(TEXT("Duplicate board receipts are rejected"),Broken);
    Broken=State;Broken.Boards.RemoveAt(0);Reject(TEXT("A current revision cannot silently lose a board"),Broken);
    Broken=State;Broken.Boards[0].Tiles[1].QuestId=Broken.Boards[0].Tiles[0].QuestId;Reject(TEXT("Duplicate quest placement is rejected"),Broken);
    Broken=State;Broken.Boards[0].Tiles[0].QuestId=TEXT("Unknown.Quest");Reject(TEXT("Unknown quest placements are rejected"),Broken);
    Broken=State;Broken.Boards[0].Tiles.RemoveAt(0);Reject(TEXT("Missing quest placements are rejected"),Broken);
    Broken=State;Broken.Boards[0].Tiles[1].Cell=Broken.Boards[0].Tiles[0].Cell;Reject(TEXT("Two quests cannot occupy one cell"),Broken);
    Broken=State;Broken.Boards[0].Tiles[0].Cell=FIntPoint(7,3);Reject(TEXT("Out-of-bounds cell coordinates are rejected"),Broken);
    Broken=State;Broken.Boards[0].StarterQuestId=TEXT("Unknown.Quest");Reject(TEXT("Unknown starter identities are rejected"),Broken);
    Broken=State;for(const auto& Tile:Broken.Boards[0].Tiles)if(Tile.Cell!=FIntPoint(3,3)){Broken.Boards[0].StarterQuestId=Tile.QuestId;break;}
    Reject(TEXT("A known starter placed outside the center is rejected"),Broken);
    Broken=State;const auto* Definition=RogueQuests::BoardForQuest(Broken.Boards[0].StarterQuestId);int32 Center=INDEX_NONE,NotCandidate=INDEX_NONE;
    for(int32 Index=0;Index<Broken.Boards[0].Tiles.Num();++Index)
    {
        const auto& Tile=Broken.Boards[0].Tiles[Index];if(Tile.Cell==FIntPoint(3,3))Center=Index;
        if(Definition&&!Definition->StarterQuestIds.Contains(Tile.QuestId))NotCandidate=Index;
    }
    if(Center!=INDEX_NONE&&NotCandidate!=INDEX_NONE)
    {
        Swap(Broken.Boards[0].Tiles[Center].Cell,Broken.Boards[0].Tiles[NotCandidate].Cell);
        Broken.Boards[0].StarterQuestId=Broken.Boards[0].Tiles[NotCandidate].QuestId;
        Reject(TEXT("A centered quest outside the starter pool is rejected"),Broken);
    }
    Broken=State;Broken.Boards[0].LayoutRevision=RogueQuests::CurrentBoardRevision+1;Reject(TEXT("Unknown future layout revisions are protected"),Broken);
    Broken=State;Broken.BoardRevision=RogueQuests::CurrentBoardRevision+1;Reject(TEXT("Unknown future board revisions are protected"),Broken);
    Broken=State;Broken.LegacyRevealedQuests.Add(TEXT("Unknown.Quest"));Reject(TEXT("Unknown legacy reveal receipts are rejected"),Broken);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestBoardCompletionTest,"ProjectRogue.Quests.Boards.HiddenCompletionAndImmediateReveal",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestBoardCompletionTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestBoardTests;using M=ERogueQuestMetric;
    auto State=Fresh(91291);const auto InitialState=State;const auto Before=Visible(State);
    const auto CheckHidden=[&](const FRogueQuestSaveData& Current)
    {
        for(const auto& Definition:RogueQuests::Catalog())if(!RogueQuests::IsRevealed(Current,Definition.Id))
        {
            const auto View=RogueQuests::Present(Current,Definition.Id);
            TestTrue(TEXT("Hidden presentation contains no identifying or reward metadata"),!View.bRevealed&&!View.bCompleted&&View.Title==TEXT("Undiscovered")&&View.Description.IsEmpty()&&View.Story.IsEmpty()&&View.Icon.IsNone()&&View.PowerIconIndex==INDEX_NONE&&View.UnlockDescription.IsEmpty()&&View.Progress==0&&View.Target==0&&View.ObolReward==0&&!View.bCumulative);
        }
    };
    CheckHidden(State);
    const FName Whispers=TEXT("Hecate.Whispers"),Judgment=TEXT("Hecate.Judgment"),LastDoor=TEXT("Hecate.LastDoor");
    int32 InitiallyHidden=0;for(FName Id:{Whispers,Judgment,LastDoor})InitiallyHidden+=Before.Contains(Id)?0:1;
    TestTrue(TEXT("At least two earned objectives begin undiscovered"),InitiallyHidden>=2);
    FRogueQuestRunSnapshot Snapshot;Snapshot.RunId=FGuid::NewGuid();Snapshot.MapId=TEXT("ShoresOfStyx");Snapshot.CharacterId=TEXT("Hecate");
    TArray<FName> Completed;int32 Reward=0;
    Snapshot.Set(M::PowerDamage,42000);RogueQuests::ApplySnapshot(State,Snapshot,Completed,Reward);
    const FName HiddenProgressId=Before.Contains(Whispers)?Judgment:Whispers;
    const auto* HiddenProgress=State.Progress.FindByPredicate([HiddenProgressId](const auto& Progress){return Progress.Id==HiddenProgressId;});
    TestTrue(TEXT("Undiscovered objectives retain partial gameplay progress without becoming revealed"),HiddenProgress&&HiddenProgress->Progress==42000&&!RogueQuests::IsRevealed(State,HiddenProgressId)&&Completed.IsEmpty()&&Reward==0);
    CheckHidden(State);
    Snapshot.Set(M::PowerDamage,300000);Snapshot.Set(M::WardenVictories,3);
    TestTrue(TEXT("An out-of-order snapshot can complete multiple hidden objectives"),RogueQuests::ApplySnapshot(State,Snapshot,Completed,Reward));
    TestTrue(TEXT("Hidden and revealed goals use the same completion eligibility"),Completed.Contains(Whispers)&&Completed.Contains(Judgment)&&Completed.Contains(LastDoor));
    int32 ExpectedReward=0;for(FName Id:Completed)ExpectedReward+=RogueQuests::Find(Id)->ObolReward;
    TestEqual(TEXT("Every newly earned quest pays its unchanged obol reward once"),Reward,ExpectedReward);
    TSet<FName> Expected=Before;
    // Compute reveal independently from occupied cells, rather than calling the reveal helper.
    for(const auto& Board:State.Boards)for(const auto& Tile:Board.Tiles)if(Completed.Contains(Tile.QuestId))
    {
        Expected.Add(Tile.QuestId);
        for(const auto& Other:Board.Tiles)if(BoardTestAdjacent(Tile.Cell,Other.Cell))Expected.Add(Other.QuestId);
    }
    for(const auto& Definition:RogueQuests::Catalog())
        TestEqual(TEXT("Simultaneous completion reveals self and direct neighbors without a cascade"),RogueQuests::IsRevealed(State,Definition.Id),Expected.Contains(Definition.Id));
    TestTrue(TEXT("Completing an outer hidden goal does not complete the central goal or its neighbors"),RogueQuests::CompletedCount(State)==Completed.Num());
    TestTrue(TEXT("Each unique completion retains exactly one quarter-percent account XP bonus"),FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(State),Completed.Num()*.0025,1.e-9));
    CheckHidden(State);
    const FString Earned=StateText(State);const double Bonus=RogueQuests::GetExperienceBonus(State);
    RogueQuests::ApplySnapshot(State,Snapshot,Completed,Reward);
    TestTrue(TEXT("Repeated snapshots cannot repeat currency, XP, or reveal changes"),Reward==0&&Completed.IsEmpty()&&RogueQuests::GetExperienceBonus(State)==Bonus&&StateText(State)==Earned);
    Snapshot.RunId=FGuid::NewGuid();Snapshot.Set(M::PowerDamage,0);Snapshot.Set(M::WardenVictories,0);
    RogueQuests::ApplySnapshot(State,Snapshot,Completed,Reward);
    for(const auto& Board:State.Boards)
    {
        // Roots are explicitly persisted; beginning another run cannot select a replacement.
        TestTrue(TEXT("A new run retains the same centered starter"),Board.StarterQuestId==RogueQuests::BoardStarter(InitialState,Board.BoardId)&&RogueQuests::BoardGrid(State,Board.StarterQuestId)==FIntPoint(3,3));
        for(const auto& Tile:Board.Tiles)TestTrue(TEXT("A new run never rearranges saved quest positions"),Tile.Cell==RogueQuests::BoardGrid(InitialState,Tile.QuestId));
    }
    TestTrue(TEXT("Completion and discovery leave account state valid"),RogueQuests::IsValidState(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestBoardMigrationTest,"ProjectRogue.Quests.Boards.LegacyVisibilityAndReceiptsSurvive",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestBoardMigrationTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestBoardTests;
    FRogueQuestSaveData Legacy;Legacy.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    FRogueQuestProgress Done;Done.Id=TEXT("Hecate.LastDoor");Done.Progress=RogueQuests::Find(Done.Id)->Target;Done.bCompleted=Done.bRewarded=true;Legacy.Progress.Add(Done);
    FRogueQuestProgress Partial;Partial.Id=TEXT("Hecate.Judgment");Partial.Progress=42000;Legacy.Progress.Add(Partial);
    const FName Achievement=RogueQuests::Find(Done.Id)->AchievementId;Legacy.DeliveredAchievements.Add(Achievement);
    Legacy.RecordedRuns.Add(FGuid::NewGuid());Legacy.CompletedExpeditions.Add(TEXT("ShoresOfStyx"));
    Legacy.ActiveRun.RunId=FGuid::NewGuid();Legacy.ActiveRun.MapId=TEXT("ShoresOfStyx");Legacy.ActiveRun.CharacterId=TEXT("Hecate");
    Legacy.ActiveRun.Set(ERogueQuestMetric::Kills,37);Legacy.ActiveRun.bHasMasteryTelemetry=true;
    const FString Active=RunText(Legacy.ActiveRun);const auto Recorded=Legacy.RecordedRuns;
    if(!TestTrue(TEXT("A pre-board current-catalog profile remains a valid migration input"),RogueQuests::IsValidState(Legacy)))return false;
    TestTrue(TEXT("Migration installs saved boards without re-earning account progress"),RogueQuests::MigrateState(Legacy));
    TestTrue(TEXT("Completed and partial quest receipts remain exact"),Legacy.Progress.Num()==2&&Legacy.Progress[0].Id==Done.Id&&Legacy.Progress[0].Progress==Done.Progress&&Legacy.Progress[0].bCompleted&&Legacy.Progress[0].bRewarded&&Legacy.Progress[1].Id==Partial.Id&&Legacy.Progress[1].Progress==Partial.Progress&&!Legacy.Progress[1].bCompleted);
    TestTrue(TEXT("Board migration preserves active-run telemetry and terminal receipts"),RunText(Legacy.ActiveRun)==Active&&Legacy.RecordedRuns==Recorded);
    TestTrue(TEXT("Platform and expedition unlock receipts survive"),Legacy.DeliveredAchievements.Num()==1&&Legacy.DeliveredAchievements.Contains(Achievement)&&Legacy.CompletedExpeditions.Num()==1&&Legacy.CompletedExpeditions.Contains(TEXT("ShoresOfStyx")));
    const FName PreviouslyRevealed[]={TEXT("Shores.FirstDescent"),TEXT("Shores.FirstCoins"),TEXT("Hecate.Crossroads"),TEXT("Hecate.ThreeTrials"),TEXT("Hecate.LastDoor"),TEXT("Hecate.HardPassage"),TEXT("Mastery.Weapon.Bow.I"),TEXT("Ashen.Talos"),TEXT("Ashen.BuriedTreasury"),TEXT("Ashen.ThreeObelisks"),TEXT("Ashen.FourChampions")};
    for(FName Id:PreviouslyRevealed)
        TestTrue(TEXT("Legacy roots and old immediate neighbors remain visibly discovered"),Legacy.LegacyRevealedQuests.Contains(Id)&&RogueQuests::IsRevealed(Legacy,Id));
    TestTrue(TEXT("Migration awards no additional completion or account XP"),RogueQuests::CompletedCount(Legacy)==1&&FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(Legacy),.0025,1.e-9));
    TestTrue(TEXT("Already delivered achievements stay delivered"),RogueQuests::PendingAchievements(Legacy).IsEmpty());
    const FString Migrated=StateText(Legacy);
    TestTrue(TEXT("Further migrations and initialization cannot reroll migrated boards"),RogueQuests::MigrateState(Legacy)&&RogueQuests::InitializeBoards(Legacy,21212)&&StateText(Legacy)==Migrated);
    TestTrue(TEXT("Migrated board and quest data validate together"),RogueQuests::IsValidState(Legacy));
    FRogueQuestSaveData Original;Done.Progress=1;Original.Progress.Add(Done);
    TestTrue(TEXT("The original four-column story profile also migrates"),RogueQuests::MigrateState(Original));
    const FName OriginalNeighbors[]={TEXT("Hecate.Crossroads"),TEXT("Hecate.DeadCompany"),TEXT("Hecate.ThreeTrials"),TEXT("Hecate.LastDoor")};
    for(FName Id:OriginalNeighbors)
        TestTrue(TEXT("Original-layout discovery neighbors survive later catalog expansion"),Original.LegacyRevealedQuests.Contains(Id)&&RogueQuests::IsRevealed(Original,Id));
    TestTrue(TEXT("Original profiles do not invent legacy discovery of later expansion objectives"),!Original.LegacyRevealedQuests.Contains(TEXT("Hecate.HardPassage"))&&!Original.LegacyRevealedQuests.Contains(TEXT("Mastery.Weapon.Bow.I")));
    TestTrue(TEXT("Original completion stays rewarded at its migrated threshold"),Original.Progress[0].bCompleted&&Original.Progress[0].bRewarded&&Original.Progress[0].Progress==RogueQuests::Find(Done.Id)->Target&&RogueQuests::CompletedCount(Original)==1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestBoardXPTextTest,"ProjectRogue.Quests.Boards.ExactQuarterPercentBonusText",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestBoardXPTextTest::RunTest(const FString& Parameters)
{
    auto State=RogueQuestBoardTests::Fresh(27471);
    const TCHAR* Expected[]={TEXT("+0% XP"),TEXT("+0.25% XP"),TEXT("+0.5% XP"),TEXT("+0.75% XP"),TEXT("+1% XP"),TEXT("+1.25% XP")};
    for(int32 Count=0;Count<UE_ARRAY_COUNT(Expected);++Count)
    {
        if(Count>0)
        {
            const auto& Definition=RogueQuests::Catalog()[Count-1];auto& Receipt=State.Progress.AddDefaulted_GetRef();
            Receipt.Id=Definition.Id;Receipt.Progress=Definition.Target;Receipt.bCompleted=Receipt.bRewarded=true;
        }
        TestEqual(TEXT("The visible XP bonus retains quarter-percent rewards without rounding them away"),RogueQuests::GetExperienceBonusText(State),FString(Expected[Count]));
        TestTrue(TEXT("The displayed bonus leaves the precise gameplay calculation unchanged"),FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(State),Count*.0025,1.e-9));
    }
    return true;
}
#endif
