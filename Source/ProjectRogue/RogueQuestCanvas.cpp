#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueQuests.h"

namespace RogueQuestUI
{
const FLinearColor Ivory(.94f,.89f,.78f,1),Muted(.62f,.65f,.67f,1),Gold(.94f,.73f,.34f,1),Green(.48f,.84f,.65f,1);
FVector2D Position(const FRogueQuestPresentation& View,int32 Category)
{
    return Category==0?FVector2D(128+View.Grid.X*155,332+View.Grid.Y*91):FVector2D(170+View.Grid.X*174,388+View.Grid.Y*184);
}
}

void ARogueHUD::DrawQuestJournal(URogueProgression* Progression)
{
    using namespace RogueQuestUI;
    if(!Progression)return;
    QuestCategory=FMath::Clamp(QuestCategory,0,4);
    const auto IDs=RogueQuests::Category(QuestCategory);const auto& State=Progression->GetQuestState();
    if(!IDs.Contains(SelectedQuest))SelectedQuest=IDs.IsEmpty()?NAME_None:IDs[0];
    const TCHAR* Tabs[]={TEXT("Chapter I"),TEXT("Fallen Hoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("Keiana")};
    for(int32 Index=0;Index<5;++Index)
        Button(FName(*FString::Printf(TEXT("QuestCategory_%d"),Index)),Tabs[Index],76+Index*263,203,252,42,true,QuestCategory==Index);
    Panel(72,267,859,553);Panel(955,267,413,553);
    Label(RogueQuests::CategoryTitle(QuestCategory),108,287,24,Ivory,630,false,38,true);
    // Connections communicate discovery only. Node metadata always comes from
    // the filtered projection, including for hover and selection.
    for(FName Id:IDs)
    {
        const auto View=RogueQuests::Present(State,Id);const auto* Definition=RogueQuests::Find(Id);
        if(!Definition)continue;const FVector2D From=Position(View,QuestCategory)+FVector2D(36,36);
        for(FName Next:Definition->DiscoveryLinks)
        {
            if(!IDs.Contains(Next))continue;const auto Other=RogueQuests::Present(State,Next);
            const FVector2D To=Position(Other,QuestCategory)+FVector2D(36,36);
            Line(From.X,From.Y,To.X,To.Y,View.bCompleted||Other.bCompleted?FLinearColor(.52f,.42f,.23f,.9f):FLinearColor(.22f,.29f,.34f,.75f),2);
        }
    }
    int32 Completed=0;
    for(FName Id:IDs)
    {
        const auto View=RogueQuests::Present(State,Id);const FVector2D At=Position(View,QuestCategory);
        const bool Selected=Id==SelectedQuest;Completed+=View.bCompleted?1:0;
        Rect(At.X+4,At.Y+4,64,64,FLinearColor(.025f,.042f,.053f,1));PixelIconFrame(At.X,At.Y,72,Selected||View.bCompleted);
        if(View.bRevealed)Icon(View.Icon,At.X+8,At.Y+8,56,View.bCompleted?FLinearColor::White:FLinearColor(.68f,.73f,.76f,1));
        else Label(TEXT("?"),At.X+36,At.Y+15,29,Muted,50,true,40,true);
        if(View.bCompleted)
        {
            Rect(At.X+8,At.Y+50,56,20,FLinearColor(.03f,.11f,.09f,1));
            Label(TEXT("DONE"),At.X+36,At.Y+51,10,Green,55,true,20);
        }
        else if(View.bRevealed)
        {
            Rect(At.X+8,At.Y+50,56,20,FLinearColor(.025f,.04f,.055f,1));
            const FString ProgressLabel=View.Target>=1000?FString::Printf(TEXT("%d%%"),FMath::FloorToInt(100.0*View.Progress/View.Target)):FString::Printf(TEXT("%lld/%lld"),View.Progress,View.Target);
            Label(ProgressLabel,At.X+36,At.Y+51,10,Ivory,56,true,20);
        }
        AddHitBox(UIOrigin+At*UIScale,FVector2D(72,72)*UIScale,FName(*(TEXT("QuestNode_")+Id.ToString())),true,2);
    }
    Label(FString::Printf(TEXT("%d / %d completed"),Completed,IDs.Num()),830,293,12,Gold,160,true,23);
    Label(TEXT("Progress is automatic. Complete a quest to reveal nearby stories."),500,789,12,Muted,785,true,24);
    const auto Selected=RogueQuests::Present(State,SelectedQuest);
    PixelIconFrame(1122,295,80,Selected.bCompleted);
    if(Selected.bRevealed)Icon(Selected.Icon,1130,303,64,FLinearColor::White);
    else Label(TEXT("?"),1162,313,30,Muted,55,true,43,true);
    Label(Selected.Title,1162,394,25,Ivory,350,true,80,true);
    if(!Selected.bRevealed)
    {
        Label(TEXT("A story waiting to be found."),1162,490,18,Ivory,340,true,56);
        Label(TEXT("Complete nearby quests to reveal this story. Hidden objectives still track your progress and can be completed at any time."),998,573,16,Muted,329,false,153);
        return;
    }
    Label(Selected.Story,996,481,16,Muted,331,false,85);
    Label(Selected.Description,996,580,17,Ivory,331,false,105);
    Bar(998,712,328,10,float(Selected.Progress)/FMath::Max<int64>(1,Selected.Target),Selected.bCompleted?Green:Gold);
    Label(Selected.bCompleted?TEXT("Completed"):FString::Printf(TEXT("%lld / %lld"),Selected.Progress,Selected.Target),998,730,15,Selected.bCompleted?Green:Ivory,320,false,26);
    Label(Selected.bCompleted?FString::Printf(TEXT("%d obols received"),Selected.ObolReward):FString::Printf(TEXT("Reward: %d obols"),Selected.ObolReward),998,770,17,Gold,327,false,32);
}

bool ARogueHUD::HandleQuestClick(const FString& Name,URogueProgression* Progression)
{
    if(!Progression)return false;
    if(Name.StartsWith(TEXT("QuestCategory_")))
    {
        const FString Value=Name.Mid(14);if(Value.Len()!=1||Value[0]<'0'||Value[0]>'4')return false;
        QuestCategory=Value[0]-'0';SelectedQuest=NAME_None;return true;
    }
    if(Name.StartsWith(TEXT("QuestNode_")))
    {
        const FName Id(*Name.Mid(10));if(!RogueQuests::Category(QuestCategory).Contains(Id))return false;
        SelectedQuest=Id;return true;
    }
    return false;
}
