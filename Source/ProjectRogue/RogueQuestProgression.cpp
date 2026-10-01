#include "RogueProgression.h"

bool URogueProgression::IsExpeditionUnlocked(FName MapId) const
{
    return MapId==TEXT("ShoresOfStyx")||(MapId==TEXT("AshenDunes")&&RogueQuests::HasExpeditionVictory(QuestState,TEXT("ShoresOfStyx")))||
        (MapId==TEXT("MourningCauseway")&&RogueQuests::HasExpeditionVictory(QuestState,TEXT("AshenDunes")));
}

bool URogueProgression::RecordExpeditionVictory(FName MapId)
{
    if(bSaveBlocked||!RogueQuests::IsKnownExpedition(MapId))return false;
    if(QuestState.CompletedExpeditions.Contains(MapId))return true;
    QuestState.CompletedExpeditions.Add(MapId);
    if(Save())return true;
    QuestState.CompletedExpeditions.Remove(MapId);return false;
}

bool URogueProgression::RecordQuestProgress(const FRogueQuestRunSnapshot& Snapshot,bool bFlush)
{
    if(bSaveBlocked)return false;
    const FRogueQuestSaveData Before=QuestState;const int32 PreviousObols=Obols;
    TArray<FName> Completed;int32 Reward=0;
    const bool Changed=RogueQuests::ApplySnapshot(QuestState,Snapshot,Completed,Reward);
    if(!Changed)return bFlush?Save():true;
    // Same cap as account rewards. The reward and completion receipt share one
    // atomic Save; a failed write rolls both back, so a later snapshot can retry.
    Obols=static_cast<int32>(FMath::Min<int64>(1000000000LL,int64(Obols)+Reward));
    if(Reward==0&&!bFlush&&!Snapshot.bFinished)return true;
    if(Save())return true;
    QuestState=Before;Obols=PreviousObols;return false;
}

bool URogueProgression::IsLocalAchievementUnlocked(FName AchievementId) const
{
    for(const auto& P:QuestState.Progress)if(P.bCompleted)
        if(const auto* D=RogueQuests::Find(P.Id);D&&D->AchievementId==AchievementId)return true;
    return false;
}

int32 URogueProgression::DeliverQuestAchievements(IRogueAchievementSink& Sink)
{
    if(bSaveBlocked)return 0;
    const auto Before=QuestState.DeliveredAchievements;int32 Accepted=0;
    for(FName Id:RogueQuests::PendingAchievements(QuestState))
        if(Sink.Unlock(Id)){QuestState.DeliveredAchievements.AddUnique(Id);++Accepted;}
    if(Accepted>0&&!Save()){QuestState.DeliveredAchievements=Before;return 0;}
    return Accepted;
}
