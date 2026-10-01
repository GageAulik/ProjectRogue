#include "RogueQuestTracker.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueExpedition.h"
#include "RogueSummonDirector.h"
#include "RogueDivinity.h"
#include "RoguePowerScrolls.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

bool URogueQuestTracker::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&(!FApp::IsUnattended()||FParse::Param(FCommandLine::Get(),TEXT("RogueQuestAudit")));}
bool URogueQuestTracker::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game||Type==EWorldType::PIE;}
TStatId URogueQuestTracker::GetStatId() const {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueQuestTracker,STATGROUP_Tickables);}
FName URogueQuestTracker::ResolveMapId(const ARogueGameMode* Game)
{
    if(!Game||Game->bInSanctuary||!Game->GetWorld())return NAME_None;
    // Expeditions share the streaming world; its package name is not the run identity.
    const FName Map=Game->GetActiveMapId();
    return RogueQuests::IsKnownExpedition(Map)?Map:NAME_None;
}
void URogueQuestTracker::StartTracking(const ARogueGameMode* Game)
{
    if(!Game||CurrentRun==Game->RunId)return;
    CurrentRun=Game->RunId;EnemyCounts.Init(0,static_cast<int32>(ERogueQuestMetric::Count));CountedEnemies.Reset();
    bFinishing=false;bWon=false;ObserveCountdown=FlushCountdown=0.f;MaxActiveSummons=MaxAcquiredPowers=0;
}
void URogueQuestTracker::ObserveActiveSummons(const ARogueGameMode* Game)
{
    StartTracking(Game);
    if(Game&&Game->Summons)MaxActiveSummons=FMath::Max(MaxActiveSummons,Game->Summons->GetSnapshot().ActiveCount);
    if(Game&&Game->Divinity)MaxAcquiredPowers=FMath::Max(MaxAcquiredPowers,Game->Divinity->GetAcquiredPowerCount());
}
void URogueQuestTracker::RecordEnemyDefeat(const UObject* Context,const ARogueEnemy* Enemy)
{
    if(!Context||!Context->GetWorld()||!Enemy)return;
    auto* Tracker=Context->GetWorld()->GetSubsystem<URogueQuestTracker>();auto* Game=Context->GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Tracker||!Game||!Game->RunId.IsValid()||ResolveMapId(Game).IsNone())return;
    Tracker->StartTracking(Game);if(Tracker->CountedEnemies.Contains(Enemy))return;Tracker->CountedEnemies.Add(Enemy);
    using M=ERogueQuestMetric;
    const auto Add=[Tracker](M Metric){++Tracker->EnemyCounts[static_cast<int32>(Metric)];};
    if(Enemy->Kind==ARogueEnemy::ShieldSkeletonKind)Add(M::ShieldSkeletons);
    if(Enemy->Kind==ARogueEnemy::WhirlBatKind)Add(M::WhirlBats);
    if(Enemy->Kind==7)Add(M::Archers);
    if(ARogueEnemy::IsEliteKind(Enemy->Kind))Add(M::Elites);
    if(Enemy->Kind==12)Add(M::Minibosses);
}
void URogueQuestTracker::RecordShieldBreak(const UObject* Context)
{
    if(!Context||!Context->GetWorld())return;
    auto* Tracker=Context->GetWorld()->GetSubsystem<URogueQuestTracker>();auto* Game=Context->GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Tracker||!Game||!Game->RunId.IsValid()||ResolveMapId(Game).IsNone())return;
    Tracker->StartTracking(Game);++Tracker->EnemyCounts[static_cast<int32>(ERogueQuestMetric::ShieldBreaks)];
}
void URogueQuestTracker::RecordDesertDiscovery(const UObject* Context,FName DiscoveryId)
{
    if(!Context||!Context->GetWorld())return;
    auto* Game=Context->GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* Tracker=Context->GetWorld()->GetSubsystem<URogueQuestTracker>();
    if(!Tracker||!Game||!Game->RunId.IsValid()||ResolveMapId(Game)!=TEXT("AshenDunes"))return;
    using M=ERogueQuestMetric;
    M Metric=M::Count;
    if(DiscoveryId==TEXT("Treasury"))Metric=M::DesertTreasuries;
    else if(DiscoveryId==TEXT("Obelisk"))Metric=M::DesertObelisks;
    else if(DiscoveryId==TEXT("Vault"))Metric=M::DesertVaults;
    else if(DiscoveryId==TEXT("Oracle"))Metric=M::DesertOracles;
    if(Metric==M::Count)return;
    Tracker->StartTracking(Game);++Tracker->EnemyCounts[static_cast<int32>(Metric)];
}
void URogueQuestTracker::RecordTalosHit(const UObject* Context)
{
    if(!Context||!Context->GetWorld())return;
    auto* Game=Context->GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* Tracker=Context->GetWorld()->GetSubsystem<URogueQuestTracker>();
    if(!Tracker||!Game||!Game->RunId.IsValid()||ResolveMapId(Game)!=TEXT("AshenDunes"))return;
    Tracker->StartTracking(Game);++Tracker->EnemyCounts[static_cast<int32>(ERogueQuestMetric::TalosHitsTaken)];
}
FRogueQuestRunSnapshot URogueQuestTracker::Snapshot(const ARogueGameMode* Game) const
{
    FRogueQuestRunSnapshot Out;if(!Game||!Game->Progression)return Out;
    Out.RunId=Game->RunId;Out.MapId=ResolveMapId(Game);Out.CharacterId=Game->RunCharacterId;Out.bFinished=bFinishing;
    using M=ERogueQuestMetric;for(int32 Index=0;Index<EnemyCounts.Num();++Index)Out.Set(static_cast<M>(Index),EnemyCounts[Index]);
    Out.Set(M::Descents,1);Out.Set(M::Kills,Game->Kills);Out.Set(M::CollectedObols,Game->RunObols);
    Out.Set(M::SurvivalSeconds,FMath::FloorToInt64(Game->RunTime));Out.Set(M::RunLevel,Game->Level);
    Out.Set(M::CharacterLevel,Game->Progression->GetCharacterLevel(Game->RunCharacterId));
    Out.Set(M::FinishedRuns,bFinishing&&Game->RunTime>=600.f?1:0);
    Out.Set(M::WardenVictories,bFinishing&&bWon&&Out.MapId==TEXT("ShoresOfStyx")?1:0);
    Out.Set(M::TalosVictories,bFinishing&&bWon&&Out.MapId==TEXT("AshenDunes")?1:0);
    Out.Set(M::AeacusVictories,bFinishing&&bWon&&Out.MapId==TEXT("MourningCauseway")?1:0);
    // Use durable scheduled-reward receipts, not arbitrary elite-kind kills.
    if(Out.MapId==TEXT("AshenDunes")&&Game->PowerScrolls)Out.Set(M::DesertChampions,Game->PowerScrolls->GetDefeatedEncounterCount());
    if(Out.MapId==TEXT("MourningCauseway"))
    {
        if(Game->PowerScrolls)
        {Out.Set(M::CausewayChampions,Game->PowerScrolls->GetDefeatedEncounterCount());Out.Set(M::CausewayScrolls,Game->PowerScrolls->GetCollectedCount());}
        if(Game->Divinity)Out.Set(M::CausewaySparks,Game->Divinity->GetCollectedDivineSparkCount());
        if(Game->Expedition)
        {
            Out.Set(M::CausewayBraziers,Game->Expedition->GetCausewayBrazierCount());
            Out.Set(M::CausewayAlcoves,Game->Expedition->GetCausewayAlcoveCount());
            Out.Set(M::CausewayGuardian,Game->Expedition->IsCausewayGuardianComplete()?1:0);
        }
    }
    Out.Set(M::DifficultyRanks,Game->RunDifficultyRanks);
    Out.Set(M::AcquiredPowers,FMath::Max(MaxAcquiredPowers,Game->Divinity?Game->Divinity->GetAcquiredPowerCount():0));
    Out.bHasMasteryTelemetry=Game->RunReport&&Game->Divinity;
    Out.Set(M::GearCollected,Game->RunLoot.Num());int32 Rare=0,Named=0;
    for(const auto& Item:Game->RunLoot){Rare+=Item.Rarity>=ERogueRarity::Rare?1:0;Named+=!Item.NamedId.IsNone()?1:0;}
    Out.Set(M::RareGear,Rare);Out.Set(M::NamedGear,Named);
    if(Game->RunReport)
    {
        const auto& Report=Game->RunReport->GetSummary();Out.Set(M::Damage,FMath::FloorToInt64(Report.TotalDamage));
        Out.Set(M::DamageTaken,FMath::CeilToInt64(Report.DamageTaken));Out.Set(M::WardenHitsTaken,Report.WardenHitsTaken);Out.Set(M::AsterionHitsTaken,Report.AsterionHitsTaken);
        double Weapon=0,Power=0,Summon=0;for(const auto& Entry:Report.Damage)
        {
            FRogueQuestSourceDamage Source;Source.SourceId=Entry.SourceId;Source.Damage=FMath::FloorToInt64(Entry.Damage);Out.SourceDamage.Add(Source);
            if(Entry.Category==ERogueDamageCategory::Weapon)Weapon+=Entry.Damage;
            if(Entry.Category==ERogueDamageCategory::Power)Power+=Entry.Damage;
            if(Entry.Category==ERogueDamageCategory::Summon)Summon+=Entry.Damage;
        }
        Out.Set(M::WeaponDamage,FMath::FloorToInt64(Weapon));Out.Set(M::PowerDamage,FMath::FloorToInt64(Power));Out.Set(M::SummonDamage,FMath::FloorToInt64(Summon));
    }
    if(Game->Expedition)
    {
        Out.Set(M::SitesUsed,Game->Expedition->GetUsedSiteCount());Out.Set(M::TrialsCompleted,Game->Expedition->GetCompletedEncounterCount());
        Out.Set(M::FruitPicked,Game->Expedition->GetFruitPickedCount());Out.Set(M::FruitResisted,Game->Expedition->GetFruitResistedCount());
    }
    const int32 Active=Game->Summons?Game->Summons->GetSnapshot().ActiveCount:0;
    Out.Set(M::ActiveSummons,FMath::Max(Active,CurrentRun==Game->RunId?MaxActiveSummons:0));
    TSet<FString> Gods;const auto& Boons=URogueProgression::GetBoons();for(int32 Index=0;Index<Game->BoonRanks.Num();++Index)
        if(Game->BoonRanks[Index]>0&&Boons.IsValidIndex(Index)&&!Boons[Index].Deity.IsEmpty())Gods.Add(Boons[Index].Deity);
    Out.Set(M::DivineSchools,Gods.Num());return Out;
}
bool URogueQuestTracker::Submit(ARogueGameMode* Game,bool bFlush,const FRogueQuestRunSnapshot* Recorded)
{
    if(!Game||!Game->Progression)return false;
    const auto Before=Game->Progression->GetQuestState().Progress;const int32 Bank=Game->Progression->Obols;
    if(!Game->Progression->RecordQuestProgress(Recorded?*Recorded:Snapshot(Game),bFlush))return false;
    int32 Completed=0;FString Title;
    for(const auto& P:Game->Progression->GetQuestState().Progress)
        if(P.bCompleted&&!Before.ContainsByPredicate([&P](const auto& Old){return Old.Id==P.Id&&Old.bCompleted;}))
        {++Completed;Title=RogueQuests::Present(Game->Progression->GetQuestState(),P.Id).Title;}
    if(Completed>0)Game->Announce(FString::Printf(TEXT("%s · +%d obols · %s total"),Completed==1?*Title:*FString::Printf(TEXT("%d quests completed"),Completed),Game->Progression->Obols-Bank,*RogueQuests::GetExperienceBonusText(Game->Progression->GetQuestState())),5.f);
    return true;
}
void URogueQuestTracker::QueueFinal(const FRogueQuestRunSnapshot& Recorded)
{
    if(!Recorded.RunId.IsValid()||!Recorded.bFinished)return;
    // Retrying the same result must preserve its first captured map, owner and
    // counters. A later completed run queues behind it instead of replacing it.
    if(!PendingFinals.ContainsByPredicate([&Recorded](const auto& Old){return Old.RunId==Recorded.RunId;}))PendingFinals.Add(Recorded);
}
bool URogueQuestTracker::FlushFinals(ARogueGameMode* Game)
{
    while(!PendingFinals.IsEmpty())
    {
        if(!Submit(Game,true,&PendingFinals[0]))return false;
        PendingFinals.RemoveAt(0);
    }
    return true;
}
void URogueQuestTracker::FinishRun(const UObject* Context,bool bVictory)
{
    if(!Context||!Context->GetWorld())return;
    auto* Tracker=Context->GetWorld()->GetSubsystem<URogueQuestTracker>();auto* Game=Context->GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Tracker||!Game||!Game->RunId.IsValid()||ResolveMapId(Game).IsNone())return;
    if(Game->Progression&&Game->Progression->GetQuestState().RecordedRuns.Contains(Game->RunId))return;
    Tracker->StartTracking(Game);Tracker->bFinishing=true;Tracker->bWon=bVictory;Tracker->QueueFinal(Tracker->Snapshot(Game));
    Tracker->bFinishing=false;Tracker->FlushFinals(Game);
}
void URogueQuestTracker::Tick(float DeltaTime)
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Game||!Game->Progression)return;
    // Observe this short-lived state every playing tick, before failed older
    // results can postpone persistence. The peak belongs only to CurrentRun.
    if(Game->Phase==ERoguePhase::Playing&&Game->RunId.IsValid()&&!ResolveMapId(Game).IsNone())ObserveActiveSummons(Game);
    // Preserve the final actual counters while a failed disk commit is retried,
    // even after the result screen has returned to the sanctuary.
    if(!PendingFinals.IsEmpty())
    {
        ObserveCountdown-=DeltaTime;if(ObserveCountdown>0.f)return;ObserveCountdown=1.f;
        if(!FlushFinals(Game))return;
    }
    if(!Game->RunId.IsValid()||ResolveMapId(Game).IsNone())return;
    StartTracking(Game);ObserveCountdown-=DeltaTime;FlushCountdown-=DeltaTime;
    if(ObserveCountdown>0.f)return;ObserveCountdown=1.f;
    if(Game->Phase!=ERoguePhase::Playing&&!bFinishing)return;
    const bool Flush=bFinishing||FlushCountdown<=0.f;
    if(Submit(Game,Flush)&&Flush)FlushCountdown=10.f;
}
