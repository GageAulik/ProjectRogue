#include "RogueQuests.h"
#include "RogueDivinity.h"
#include "Misc/Crc.h"

namespace
{
bool Adjacent(FIntPoint A,FIntPoint B)
{return FMath::Abs(A.X-B.X)+FMath::Abs(A.Y-B.Y)==1;}

const FRogueQuestBoardState* SavedBoard(const FRogueQuestSaveData& State,FName BoardId)
{return State.Boards.FindByPredicate([BoardId](const auto& B){return B.BoardId==BoardId;});}

bool Connected(const TArray<FIntPoint>& Cells)
{
    if(Cells.IsEmpty()||!Cells.Contains(FIntPoint(3,3)))return false;
    TSet<FIntPoint> Visited;Visited.Add(Cells[0]);
    bool Changed=true;
    while(Changed)
    {
        Changed=false;
        for(FIntPoint Cell:Cells)if(!Visited.Contains(Cell))
            for(FIntPoint Other:Cells)if(Visited.Contains(Other)&&Adjacent(Cell,Other))
            {Visited.Add(Cell);Changed=true;break;}
    }
    return Visited.Num()==Cells.Num();
}
}

namespace RogueQuests
{
const TArray<FRogueQuestBoardDefinition>& Boards()
{
    static const TArray<FRogueQuestBoardDefinition> Definitions=[]
    {
        // Explicit masks make each logical board a deliberate shape. A '#' is
        // one occupied tile; adjacent occupied tiles are its discovery edges.
        // School membership keeps every power's three mastery tiers together.
        struct FShape {const TCHAR* Id;const TCHAR* Title;int32 Category,School;const TCHAR* Rows[7];};
        static const FShape Shapes[]={
            {TEXT("Board.ChapterI"),TEXT("Shores of Styx"),0,-1,
                {TEXT(".#####."),TEXT("#######"),TEXT("#######"),TEXT("#######"),TEXT("#######"),TEXT("#######"),TEXT(".#####.")}},
            {TEXT("Board.Hoplite"),TEXT("Fallen Hoplite — Story"),1,-1,
                {TEXT("...#..."),TEXT("...#..."),TEXT("..###.."),TEXT(".#####."),TEXT("...#..."),TEXT("...#..."),TEXT(".......")}},
            {TEXT("Board.Hecate"),TEXT("Hecate — Story"),2,-1,
                {TEXT(".#...#."),TEXT(".##.##."),TEXT("..###.."),TEXT("...#..."),TEXT("...#..."),TEXT("...#..."),TEXT(".......")}},
            {TEXT("Board.Atalanta"),TEXT("Atalanta — Story"),3,-1,
                {TEXT("...#..."),TEXT("..##..."),TEXT(".#.#..."),TEXT(".###..."),TEXT(".#.#..."),TEXT("..##..."),TEXT(".......")}},
            {TEXT("Board.Keiana"),TEXT("Keiana — Story"),4,-1,
                {TEXT("......."),TEXT("..#.#.."),TEXT("..###.."),TEXT(".####.."),TEXT("..###.."),TEXT("......."),TEXT(".......")}},
            {TEXT("Board.Mastery.Weapons"),TEXT("Arms and the Hunt"),5,-1,
                {TEXT("...#..."),TEXT(".#####."),TEXT("...#..."),TEXT(".#####."),TEXT("...#..."),TEXT("..##..."),TEXT(".......")}},
            {TEXT("Board.Mastery.Zeus"),TEXT("Zeus"),5,0,
                {TEXT("....#.."),TEXT("...##.."),TEXT("..##..."),TEXT(".####.."),TEXT("...#..."),TEXT("..##..."),TEXT(".......")}},
            {TEXT("Board.Mastery.Ares"),TEXT("Ares"),5,1,
                {TEXT("......."),TEXT("..###.."),TEXT("..#.#.."),TEXT("..####."),TEXT("...##.."),TEXT("...#..."),TEXT(".......")}},
            {TEXT("Board.Mastery.Demeter"),TEXT("Demeter"),5,2,
                {TEXT("...#..."),TEXT(".#####."),TEXT("..###.."),TEXT("...#..."),TEXT("..###.."),TEXT("...#..."),TEXT("...#...")}},
            {TEXT("Board.Mastery.Poseidon"),TEXT("Poseidon"),5,3,
                {TEXT(".#.#.#."),TEXT(".#.#.#."),TEXT(".#####."),TEXT("...#..."),TEXT("...#..."),TEXT("...#..."),TEXT("...#...")}},
            {TEXT("Board.Mastery.Athena"),TEXT("Athena"),5,4,
                {TEXT("......."),TEXT("..####."),TEXT("..#..#."),TEXT("..####."),TEXT("...##.."),TEXT("......."),TEXT(".......")}},
            {TEXT("Board.Mastery.Hades"),TEXT("Hades"),5,6,
                {TEXT("..###.."),TEXT(".#####."),TEXT(".#.#.#."),TEXT(".#####."),TEXT("..###.."),TEXT(".#####."),TEXT("..###..")}},
            {TEXT("Board.Mastery.Hermes"),TEXT("Hermes"),5,7,
                {TEXT("......."),TEXT("......."),TEXT("...##.."),TEXT("..##..."),TEXT(".##...."),TEXT("......."),TEXT(".......")}},
            {TEXT("Board.Mastery.Pan"),TEXT("Pan"),5,8,
                {TEXT("..###.."),TEXT(".#####."),TEXT("..###.."),TEXT("...#..."),TEXT("...#..."),TEXT("..##..."),TEXT(".......")}},
            {TEXT("Board.ChapterII"),TEXT("Ashen Dunes"),6,-1,
                {TEXT("......."),TEXT(".###..."),TEXT("...#..."),TEXT("..####."),TEXT("..#..#."),TEXT("..###.."),TEXT(".......")}},
            {TEXT("Board.ChapterIII"),TEXT("Mourning Causeway"),7,-1,
                {TEXT("......."),TEXT("..###.."),TEXT("..#.#.."),TEXT(".#####."),TEXT("..#.#.."),TEXT("..###.."),TEXT("...#...")}}
        };
        TArray<FRogueQuestBoardDefinition> Result;
        for(const auto& Shape:Shapes)
        {
            auto& B=Result.AddDefaulted_GetRef();B.Id=Shape.Id;B.Title=Shape.Title;B.CategoryIndex=Shape.Category;
            for(const auto& Q:Catalog())
            {
                if(Q.CategoryIndex!=Shape.Category)continue;
                if(Shape.Category==5)
                {
                    const int32 Power=URogueDivinity::FindPower(Q.MasteryPowerId);
                    const auto& Powers=URogueDivinity::GetDefinitions();
                    const int32 School=Powers.IsValidIndex(Power)?Powers[Power].SchoolIndex:-1;
                    // Wild Hunt is the lone Artemis mastery art. Keep it with
                    // weapon arts so this martial board has several gentle roots.
                    if(School!=Shape.School&&!(Shape.School==-1&&School==5))continue;
                }
                B.QuestIds.Add(Q.Id);
                if(Shape.Category==5&&Q.MasteryTier==1)B.StarterQuestIds.Add(Q.Id);
            }
            if(Shape.Category>=1&&Shape.Category<=4)
                for(int32 Index=0;Index<FMath::Min(4,B.QuestIds.Num());++Index)B.StarterQuestIds.Add(B.QuestIds[Index]);
            if(Shape.Category==0)B.StarterQuestIds={TEXT("Shores.FirstDescent"),TEXT("Shores.FirstFifty"),TEXT("Shores.FirstCoins"),TEXT("Shores.TwoMinutes"),TEXT("Shores.RunLevelFive"),TEXT("Shores.ThreeGear")};
            if(Shape.Category==6)B.StarterQuestIds={TEXT("Ashen.BuriedTreasury"),TEXT("Ashen.ThreeObelisks"),TEXT("Ashen.Oracle"),TEXT("Ashen.FourChampions")};
            if(Shape.Category==7)B.StarterQuestIds={TEXT("Causeway.FirstBrazier"),TEXT("Causeway.SilentWatch"),TEXT("Causeway.TwentyMinutes")};
            for(int32 Y=0;Y<BoardRows;++Y)for(int32 X=0;X<BoardColumns;++X)
                if(Shape.Rows[Y][X]==TEXT('#'))B.Cells.Add(FIntPoint(X,Y));
            checkf(B.QuestIds.Num()==B.Cells.Num()&&!B.StarterQuestIds.IsEmpty()&&Connected(B.Cells),TEXT("Quest board %s must have one connected cell per objective and an attainable starter."),*B.Id.ToString());
        }
        return Result;
    }();
    return Definitions;
}

const FRogueQuestBoardDefinition* Board(int32 CategoryIndex,int32 BoardIndex)
{
    if(BoardIndex<0)return nullptr;
    for(const auto& B:Boards())if(B.CategoryIndex==CategoryIndex&&BoardIndex--==0)return &B;
    return nullptr;
}

const FRogueQuestBoardDefinition* BoardForQuest(FName QuestId)
{
    static const TMap<FName,const FRogueQuestBoardDefinition*> ByQuest=[]
    {TMap<FName,const FRogueQuestBoardDefinition*> Result;for(const auto& B:Boards())for(FName Id:B.QuestIds)Result.Add(Id,&B);return Result;}();
    const auto* Found=ByQuest.Find(QuestId);return Found?*Found:nullptr;
}

int32 BoardCount(int32 CategoryIndex)
{int32 Count=0;for(const auto& B:Boards())Count+=B.CategoryIndex==CategoryIndex?1:0;return Count;}

FIntPoint BoardGrid(const FRogueQuestSaveData& State,FName QuestId)
{
    if(const auto* Definition=BoardForQuest(QuestId))
        if(const auto* B=SavedBoard(State,Definition->Id))
            if(const auto* Tile=B->Tiles.FindByPredicate([QuestId](const auto& T){return T.QuestId==QuestId;}))return Tile->Cell;
    return FIntPoint(INDEX_NONE,INDEX_NONE);
}

FName BoardStarter(const FRogueQuestSaveData& State,FName BoardId)
{const auto* B=SavedBoard(State,BoardId);return B?B->StarterQuestId:NAME_None;}

TArray<FName> BoardNeighbors(const FRogueQuestSaveData& State,FName QuestId)
{
    TArray<FName> Result;const auto* Definition=BoardForQuest(QuestId);if(!Definition)return Result;
    const auto* B=SavedBoard(State,Definition->Id);if(!B)return Result;
    const FIntPoint Cell=BoardGrid(State,QuestId);if(Cell.X<0)return Result;
    for(const auto& Tile:B->Tiles)if(Adjacent(Cell,Tile.Cell))Result.Add(Tile.QuestId);
    return Result;
}

bool ValidateBoards(const FRogueQuestSaveData& State)
{
    if(State.BoardRevision==0)return State.Boards.IsEmpty()&&State.LegacyRevealedQuests.IsEmpty();
    if(State.BoardRevision<1||State.BoardRevision>CurrentBoardRevision)return false;
    const bool OldSet=State.BoardRevision==1;
    int32 ExpectedBoards=0,ExpectedQuests=0;
    for(const auto& D:Boards())if(!OldSet||D.CategoryIndex<LegacyCategoryCount){++ExpectedBoards;ExpectedQuests+=D.QuestIds.Num();}
    if(State.Boards.Num()!=ExpectedBoards)return false;
    TSet<FName> BoardIds,QuestIds,Legacy;
    for(const auto& B:State.Boards)
    {
        const auto* Definition=Boards().FindByPredicate([&B](const auto& D){return D.Id==B.BoardId;});
        if(!Definition||(OldSet&&Definition->CategoryIndex>=LegacyCategoryCount)||BoardIds.Contains(B.BoardId)||B.LayoutRevision!=CurrentLayoutRevision||B.Seed==0||B.Tiles.Num()!=Definition->QuestIds.Num()||!Definition->StarterQuestIds.Contains(B.StarterQuestId))return false;
        BoardIds.Add(B.BoardId);TSet<FIntPoint> Cells;bool CenteredStarter=false;
        for(const auto& Tile:B.Tiles)
        {
            if(!Definition->QuestIds.Contains(Tile.QuestId)||QuestIds.Contains(Tile.QuestId)||Cells.Contains(Tile.Cell)||!Definition->Cells.Contains(Tile.Cell))return false;
            QuestIds.Add(Tile.QuestId);Cells.Add(Tile.Cell);
            if(Tile.QuestId==B.StarterQuestId)CenteredStarter=Tile.Cell==FIntPoint(3,3);
        }
        if(!CenteredStarter)return false;
    }
    if(QuestIds.Num()!=ExpectedQuests)return false;
    for(FName Id:State.LegacyRevealedQuests)
    {if(!Find(Id)||Legacy.Contains(Id))return false;Legacy.Add(Id);}
    return true;
}

bool InitializeBoards(FRogueQuestSaveData& State,int32 Seed)
{
    if(State.BoardRevision==CurrentBoardRevision)return ValidateBoards(State);
    if(!ValidateBoards(State))return false;
    FRogueQuestSaveData Next=State;
    if(Seed==0){Seed=static_cast<int32>(FGuid::NewGuid().A);if(Seed==0)Seed=1;}
    for(const auto& Definition:Boards())
    {
        // An additive chapter never rerolls any existing seed, starter or tile assignment.
        if(SavedBoard(Next,Definition.Id))continue;
        auto& B=Next.Boards.AddDefaulted_GetRef();B.BoardId=Definition.Id;B.LayoutRevision=CurrentLayoutRevision;
        B.Seed=static_cast<int32>(uint32(Seed)^FCrc::StrCrc32(*Definition.Id.ToString()));if(B.Seed==0)B.Seed=1;
        FRandomStream Random(B.Seed);TArray<FName> Assigned=Definition.QuestIds;
        const int32 Center=Definition.Cells.IndexOfByKey(FIntPoint(3,3));
        const FName Starter=Definition.StarterQuestIds[Random.RandRange(0,Definition.StarterQuestIds.Num()-1)];
        Assigned.Swap(Center,Assigned.IndexOfByKey(Starter));
        // Randomize the starting objective, not the rest of the chronicle. The
        // selected mastery art's three tiers form a consecutive cardinal path.
        if(Definition.CategoryIndex==5)
        {
            int32 Second=INDEX_NONE,Third=INDEX_NONE;
            for(int32 A=0;A<Definition.Cells.Num()&&Third==INDEX_NONE;++A)if(Adjacent(Definition.Cells[Center],Definition.Cells[A]))
                for(int32 C=0;C<Definition.Cells.Num();++C)if(C!=Center&&Adjacent(Definition.Cells[A],Definition.Cells[C]))
                {Second=A;Third=C;break;}
            const auto* StarterDefinition=Find(Starter);
            if(StarterDefinition&&Third!=INDEX_NONE)
            {
                Assigned.Swap(Second,Assigned.IndexOfByKey(MasteryQuestId(StarterDefinition->MasteryPowerId,2)));
                Assigned.Swap(Third,Assigned.IndexOfByKey(MasteryQuestId(StarterDefinition->MasteryPowerId,3)));
            }
        }
        for(int32 Index=0;Index<Definition.Cells.Num();++Index)
        {
            auto& Tile=B.Tiles.AddDefaulted_GetRef();Tile.QuestId=Assigned[Index];Tile.Cell=Definition.Cells[Index];
            if(Tile.Cell==FIntPoint(3,3))B.StarterQuestId=Tile.QuestId;
        }
    }
    Next.BoardRevision=CurrentBoardRevision;
    if(!ValidateBoards(Next))return false;
    State=MoveTemp(Next);return true;
}
}
