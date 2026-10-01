#include "RogueQuests.h"
#include "RogueQuestLegacy.h"
#include "RogueQuestNavigation.h"
#include "RogueDivinity.h"

namespace RogueQuests { void ExpandCatalog(TArray<FRogueQuestDefinition>& Entries); void ExpandAshenCatalog(TArray<FRogueQuestDefinition>& Entries); void ExpandCausewayCatalog(TArray<FRogueQuestDefinition>& Entries); }

int64 FRogueQuestRunSnapshot::Get(ERogueQuestMetric Metric) const
{const int32 Index=static_cast<int32>(Metric);return Values.IsValidIndex(Index)?FMath::Max<int64>(0,Values[Index]):0;}
void FRogueQuestRunSnapshot::Set(ERogueQuestMetric Metric,int64 Value)
{const int32 Index=static_cast<int32>(Metric);if(Index>=static_cast<int32>(ERogueQuestMetric::Count))return;Values.SetNum(static_cast<int32>(ERogueQuestMetric::Count));Values[Index]=FMath::Clamp<int64>(Value,0,1000000000000LL);}
int64 FRogueQuestRunSnapshot::GetSourceDamage(FName SourceId) const
{const auto* Found=SourceDamage.FindByPredicate([SourceId](const auto& Entry){return Entry.SourceId==SourceId;});return Found?Found->Damage:0;}

namespace RogueQuests
{
    bool IsKnownExpedition(FName MapId)
    {return MapId==TEXT("ShoresOfStyx")||MapId==TEXT("AshenDunes")||MapId==TEXT("MourningCauseway");}
    FName CategoryCharacter(int32 Index)
    {
        const auto* Category=RogueQuestNavigation::Find(RogueQuestNavigation::Categories(),Index);
        return Category?Category->CharacterId:NAME_None;
    }
    FString CategoryTitle(int32 Index)
    {
        const auto* Category=RogueQuestNavigation::Find(RogueQuestNavigation::Categories(),Index);
        return Category?Category->Title:TEXT("Quests");
    }
    const TArray<FRogueQuestDefinition>& Catalog()
    {
        static const TArray<FRogueQuestDefinition> Entries=[]
        {
            using M=ERogueQuestMetric;using S=ERogueQuestScope;TArray<FRogueQuestDefinition> Out;
            const auto Add=[&](const TCHAR* Id,const TCHAR* Title,const TCHAR* Objective,const TCHAR* Story,M Metric,int64 Target,S Scope,int32 Reward,const TCHAR* Icon,int32 Category,bool Root=false)
            {
                FRogueQuestDefinition D;D.Id=Id;D.Title=Title;D.Description=Objective;D.Story=Story;D.Metric=Metric;D.Target=Target;D.Scope=Scope;D.ObolReward=Reward;
                D.MapId=TEXT("ShoresOfStyx");D.CharacterId=CategoryCharacter(Category);D.CategoryIndex=Category;D.Icon=Icon;D.bInitiallyRevealed=Root;
                D.AchievementId=FName(*(TEXT("STYX_")+FString(Id).Replace(TEXT("."),TEXT("_")).ToUpper()));
                int32 Local=0;for(const auto& Previous:Out)Local+=Previous.CharacterId==D.CharacterId?1:0;
                const int32 Columns=Category==0?5:4;D.Grid=FVector2D(Local%Columns,Local/Columns);Out.Add(MoveTemp(D));
            };
            Add(TEXT("Shores.FirstDescent"),TEXT("Across the Threshold"),TEXT("Begin a descent on the Shores of Styx."),TEXT("The sanctuary's gate opens onto a shore that remembers every footstep."),M::Descents,1,S::Cumulative,5,TEXT("Gate"),0,true);
            Add(TEXT("Shores.FirstFifty"),TEXT("Dust and Defiance"),TEXT("Defeat 500 enemies on the Shores of Styx across descents."),TEXT("The dead are legion. Your first answer is written in their dust."),M::Kills,500,S::Cumulative,8,TEXT("SpearIcon"),0);
            Add(TEXT("Shores.FirstCoins"),TEXT("The Ferryman's Share"),TEXT("Collect 250 obols from the ground on the Shores of Styx across descents."),TEXT("Lost coins still carry a price. Gather what the river has not swallowed."),M::CollectedObols,250,S::Cumulative,8,TEXT("Loot"),0,true);
            Add(TEXT("Shores.TwoMinutes"),TEXT("Borrowed Time"),TEXT("Survive for 5 minutes in one descent on the Shores of Styx."),TEXT("For a little longer, the shore must wait to claim you."),M::SurvivalSeconds,300,S::BestRun,10,TEXT("Laurel"),0);
            Add(TEXT("Shores.RunLevelFive"),TEXT("Echoes Awaken"),TEXT("Reach run level 20 in one descent on the Shores of Styx."),TEXT("A divine whisper becomes a voice you can answer."),M::RunLevel,20,S::BestRun,10,TEXT("Shrine"),0);
            Add(TEXT("Shores.ThreeGear"),TEXT("Arms of the Fallen"),TEXT("Collect 20 pieces of equipment on the Shores of Styx across descents."),TEXT("What the fallen leave behind may carry another soul home."),M::GearCollected,20,S::Cumulative,10,TEXT("ArmorIcon"),0);
            Add(TEXT("Shores.ThreeGods"),TEXT("A Chorus Above"),TEXT("Learn gifts from 5 different gods in one descent on the Shores of Styx."),TEXT("Even here, Olympus cannot keep silent."),M::DivineSchools,5,S::BestRun,12,TEXT("Laurel"),0);
            Add(TEXT("Shores.ShieldRank"),TEXT("Broken Ranks"),TEXT("Break 100 Shield Skeleton shields on the Shores of Styx across descents."),TEXT("A wall is only as strong as the hands that hold it."),M::ShieldBreaks,100,S::Cumulative,12,TEXT("Shield"),0);
            Add(TEXT("Shores.ThirtyBats"),TEXT("Wings in the Dark"),TEXT("Defeat 300 Whirl Bats on the Shores of Styx across descents."),TEXT("The circling dark learns that you can strike back."),M::WhirlBats,300,S::Cumulative,12,TEXT("Harpy"),0);
            Add(TEXT("Shores.ArcherSilence"),TEXT("Quiet Bowstrings"),TEXT("Defeat 200 skeletal archers on the Shores of Styx across descents."),TEXT("Silence travels farther than the last arrow."),M::Archers,200,S::Cumulative,12,TEXT("BowIcon"),0);
            Add(TEXT("Shores.ThreeLandmarks"),TEXT("Wayside Secrets"),TEXT("Use 20 landmarks on the Shores of Styx across descents."),TEXT("The road offers more than enemies to those who leave its center."),M::SitesUsed,20,S::Cumulative,12,TEXT("Shrine"),0);
            Add(TEXT("Shores.FirstTrial"),TEXT("An Answer in Stone"),TEXT("Complete 10 trials on the Shores of Styx across descents."),TEXT("An old challenge finally hears an answer."),M::TrialsCompleted,10,S::Cumulative,15,TEXT("Arch"),0);
            Add(TEXT("Shores.FiveElites"),TEXT("Pride of the Dead"),TEXT("Defeat 50 elite enemies on the Shores of Styx across descents."),TEXT("The strongest dead have had centuries to forget defeat."),M::Elites,50,S::Cumulative,15,TEXT("Elite"),0);
            Add(TEXT("Shores.Asterion"),TEXT("The Labyrinth Ends"),TEXT("Defeat Asterion 5 times on the Shores of Styx."),TEXT("Every labyrinth ends where someone chooses to stand."),M::Minibosses,5,S::Cumulative,20,TEXT("Minotaur"),0);
            Add(TEXT("Shores.FiveHundred"),TEXT("A Shore of Ash"),TEXT("Defeat 2,500 enemies in one descent on the Shores of Styx."),TEXT("For one night, the endless host gives ground."),M::Kills,2500,S::BestRun,20,TEXT("SpearIcon"),0);
            Add(TEXT("Shores.FourAllies"),TEXT("Company of Souls"),TEXT("Have 10 active summons at once on the Shores of Styx."),TEXT("No oath says you must walk through death alone."),M::ActiveSummons,10,S::BestRun,15,TEXT("Spirit"),0);
            Add(TEXT("Shores.RareFind"),TEXT("Something Worth Keeping"),TEXT("Collect 20 Rare or better pieces of equipment on the Shores of Styx across descents."),TEXT("A glimmer in the dust promises another chance."),M::RareGear,20,S::Cumulative,15,TEXT("AmuletIcon"),0);
            Add(TEXT("Shores.TenMinutes"),TEXT("The Long Watch"),TEXT("Survive for 10 minutes in one descent on the Shores of Styx."),TEXT("You have outlasted the shore's first fury. Something greater is listening."),M::SurvivalSeconds,600,S::BestRun,20,TEXT("Laurel"),0);
            Add(TEXT("Shores.Warden"),TEXT("The River Relents"),TEXT("Defeat the Stygian Warden 5 times on the Shores of Styx."),TEXT("For the first time, the river's keeper steps aside."),M::WardenVictories,5,S::Cumulative,30,TEXT("Boss"),0);
            Add(TEXT("Shores.ThreeReturns"),TEXT("Still Returning"),TEXT("Finish 10 descents lasting at least 10 minutes on the Shores of Styx."),TEXT("Each return leaves a little more of your fear behind."),M::FinishedRuns,10,S::Cumulative,15,TEXT("Gate"),0);
            Add(TEXT("Shores.FruitTaken"),TEXT("A Taste of the Underworld"),TEXT("Take the offered fruit 8 times on the Shores of Styx across descents."),TEXT("The sweetness carries a memory that is not your own."),M::FruitPicked,8,S::Cumulative,8,TEXT("Shrub"),0);
            Add(TEXT("Shores.FruitRefused"),TEXT("An Unanswered Hunger"),TEXT("Resist the offered fruit 8 times on the Shores of Styx across descents."),TEXT("Not every gift is a promise you must accept."),M::FruitResisted,8,S::Cumulative,8,TEXT("Laurel"),0);

            Add(TEXT("Hoplite.Oath"),TEXT("An Oath Unbroken"),TEXT("Begin a descent as the Fallen Hoplite on the Shores of Styx."),TEXT("The spear remembers its soldier, even when the world remembers only his fall."),M::Descents,1,S::Cumulative,5,TEXT("SpearIcon"),1,true);
            Add(TEXT("Hoplite.Spear"),TEXT("The Familiar Weight"),TEXT("Deal 50,000 basic attack damage as the Fallen Hoplite in one descent."),TEXT("Your hand finds the old balance. Your enemies find the point."),M::WeaponDamage,50000,S::BestRun,10,TEXT("SpearIcon"),1);
            Add(TEXT("Hoplite.Hold"),TEXT("Hold the Shore"),TEXT("Defeat 1,500 enemies as the Fallen Hoplite in one descent."),TEXT("There is no phalanx behind you, but the line still holds."),M::Kills,1500,S::BestRun,12,TEXT("Shield"),1);
            Add(TEXT("Hoplite.Break"),TEXT("No Wall Endures"),TEXT("Defeat 300 Shield Skeletons as the Fallen Hoplite across descents."),TEXT("These shields belong to an army with no living cause."),M::ShieldSkeletons,300,S::Cumulative,12,TEXT("Shield"),1);
            Add(TEXT("Hoplite.Trial"),TEXT("A Soldier's Answer"),TEXT("Complete 15 trials as the Fallen Hoplite across descents."),TEXT("You answer the temple with deeds, not prayers."),M::TrialsCompleted,15,S::Cumulative,15,TEXT("Arch"),1);
            Add(TEXT("Hoplite.HundredBlows"),TEXT("Bronze Remembers"),TEXT("Deal 300,000 basic attack damage as the Fallen Hoplite in one descent."),TEXT("The old discipline survives where flesh once failed."),M::WeaponDamage,300000,S::BestRun,20,TEXT("SpearIcon"),1);
            Add(TEXT("Hoplite.Asterion"),TEXT("Stand Before the Horns"),TEXT("Defeat Asterion 5 times as the Fallen Hoplite."),TEXT("One step forward is enough to end a lifetime of retreat."),M::Minibosses,5,S::Cumulative,20,TEXT("Minotaur"),1);
            Add(TEXT("Hoplite.Homeward"),TEXT("The Homeward Oath"),TEXT("Defeat the Stygian Warden 3 times as the Fallen Hoplite."),TEXT("The oath was never to die bravely. It was to return."),M::WardenVictories,3,S::Cumulative,25,TEXT("Gate"),1);

            Add(TEXT("Hecate.Crossroads"),TEXT("The First Crossroad"),TEXT("Begin a descent as Hecate on the Shores of Styx."),TEXT("Every road through the dark knows her name."),M::Descents,1,S::Cumulative,5,TEXT("Shrine"),2,true);
            Add(TEXT("Hecate.Whispers"),TEXT("Whispers Become Flame"),TEXT("Deal 50,000 power damage as Hecate in one descent."),TEXT("The smallest invocation can wake the oldest fire."),M::PowerDamage,50000,S::BestRun,10,TEXT("StaffIcon"),2);
            Add(TEXT("Hecate.ThreeVoices"),TEXT("Three Voices at Dusk"),TEXT("Learn gifts from 6 gods as Hecate in one descent."),TEXT("At the crossroads, even the gods must share a path."),M::DivineSchools,6,S::BestRun,12,TEXT("Laurel"),2);
            Add(TEXT("Hecate.DeadCompany"),TEXT("Those Who Answer"),TEXT("Have 12 active summons at once as Hecate."),TEXT("She calls into the dark. This time, the dark answers kindly."),M::ActiveSummons,12,S::BestRun,12,TEXT("Spirit"),2);
            Add(TEXT("Hecate.Landmarks"),TEXT("Keeper of Ways"),TEXT("Use 35 landmarks as Hecate across descents."),TEXT("No forgotten altar is entirely beyond her reach."),M::SitesUsed,35,S::Cumulative,15,TEXT("Shrine"),2);
            Add(TEXT("Hecate.Judgment"),TEXT("A Witch's Judgment"),TEXT("Deal 300,000 power damage as Hecate in one descent."),TEXT("She weighs no soul lightly, but her answer is final."),M::PowerDamage,300000,S::BestRun,20,TEXT("StaffIcon"),2);
            Add(TEXT("Hecate.ThreeTrials"),TEXT("Paths Through Stone"),TEXT("Complete 20 trials as Hecate across descents."),TEXT("Every sealed road hides another opening."),M::TrialsCompleted,20,S::Cumulative,20,TEXT("Arch"),2);
            Add(TEXT("Hecate.LastDoor"),TEXT("The Last Door"),TEXT("Defeat the Stygian Warden 3 times as Hecate."),TEXT("Even the keeper of the river cannot close every door."),M::WardenVictories,3,S::Cumulative,25,TEXT("Gate"),2);

            Add(TEXT("Atalanta.Trail"),TEXT("An Unfamiliar Trail"),TEXT("Begin a descent as Atalanta on the Shores of Styx."),TEXT("The hunter studies a land where nothing should still be moving."),M::Descents,1,S::Cumulative,5,TEXT("BowIcon"),3,true);
            Add(TEXT("Atalanta.Aim"),TEXT("A Steady Hand"),TEXT("Deal 50,000 basic attack damage as Atalanta in one descent."),TEXT("The bow's answer is the same above the earth and beneath it."),M::WeaponDamage,50000,S::BestRun,10,TEXT("BowIcon"),3);
            Add(TEXT("Atalanta.Bats"),TEXT("The Turning Hunt"),TEXT("Defeat 500 Whirl Bats as Atalanta across descents."),TEXT("Let them circle. A patient hunter needs only the opening."),M::WhirlBats,500,S::Cumulative,12,TEXT("Harpy"),3);
            Add(TEXT("Atalanta.Archers"),TEXT("The Better Bow"),TEXT("Defeat 400 skeletal archers as Atalanta across descents."),TEXT("Their fingers remember the string. Hers remember the wind."),M::Archers,400,S::Cumulative,12,TEXT("BowIcon"),3);
            Add(TEXT("Atalanta.Quarry"),TEXT("Worthy Quarry"),TEXT("Defeat 50 elite enemies as Atalanta across descents."),TEXT("The strongest tracks lead to the most dangerous ground."),M::Elites,50,S::Cumulative,15,TEXT("Elite"),3);
            Add(TEXT("Atalanta.FarShore"),TEXT("Beyond the Far Shore"),TEXT("Reach run level 40 as Atalanta in one descent."),TEXT("Each new gift reveals another horizon."),M::RunLevel,40,S::BestRun,20,TEXT("Laurel"),3);
            Add(TEXT("Atalanta.TrueArrow"),TEXT("The True Arrow"),TEXT("Deal 300,000 basic attack damage as Atalanta in one descent."),TEXT("She does not count arrows. She counts the paths they open."),M::WeaponDamage,300000,S::BestRun,20,TEXT("BowIcon"),3);
            Add(TEXT("Atalanta.Return"),TEXT("The Hunter Returns"),TEXT("Defeat the Stygian Warden 3 times as Atalanta."),TEXT("The river is only another crossing on the way home."),M::WardenVictories,3,S::Cumulative,25,TEXT("Gate"),3);

            Add(TEXT("Keiana.Scent"),TEXT("A Scent Beyond Death"),TEXT("Begin a descent as Keiana on the Shores of Styx."),TEXT("The wolf finds a trail where the dead believe no trail remains."),M::Descents,1,S::Cumulative,5,TEXT("Hound"),4,true);
            Add(TEXT("Keiana.Fang"),TEXT("Steel in the Fang"),TEXT("Deal 50,000 basic attack damage as Keiana in one descent."),TEXT("The blade has no hand to guide it, yet its purpose is certain."),M::WeaponDamage,50000,S::BestRun,10,TEXT("SpearIcon"),4);
            Add(TEXT("Keiana.Pursuit"),TEXT("Never Cornered"),TEXT("Defeat 1,500 enemies as Keiana in one descent."),TEXT("Every closing circle has a weak point."),M::Kills,1500,S::BestRun,12,TEXT("Hound"),4);
            Add(TEXT("Keiana.Pack"),TEXT("A Pack Remembered"),TEXT("Have 10 active summons at once as Keiana."),TEXT("A familiar warmth returns to the spaces at her side."),M::ActiveSummons,10,S::BestRun,12,TEXT("Spirit"),4);
            Add(TEXT("Keiana.Wall"),TEXT("Through Their Shields"),TEXT("Defeat 300 Shield Skeletons as Keiana across descents."),TEXT("Iron walls were built for warriors. She finds another way."),M::ShieldSkeletons,300,S::Cumulative,15,TEXT("Shield"),4);
            Add(TEXT("Keiana.Companions"),TEXT("Teeth Beside Steel"),TEXT("Deal 250,000 summon damage as Keiana in one descent."),TEXT("The hunt belongs to every soul that runs beside her."),M::SummonDamage,250000,S::BestRun,20,TEXT("Hound"),4);
            Add(TEXT("Keiana.Asterion"),TEXT("The Larger Beast"),TEXT("Defeat Asterion 5 times as Keiana."),TEXT("Size has never settled a hunt."),M::Minibosses,5,S::Cumulative,20,TEXT("Minotaur"),4);
            Add(TEXT("Keiana.Home"),TEXT("The Trail Leads Home"),TEXT("Defeat the Stygian Warden 3 times as Keiana."),TEXT("Beyond the river, somewhere, a familiar voice is waiting."),M::WardenVictories,3,S::Cumulative,25,TEXT("Gate"),4);

            ExpandCatalog(Out);
            ExpandAshenCatalog(Out);
            ExpandCausewayCatalog(Out);
            // Frozen revision-one topology, retained ONLY to migrate previously
            // visible objectives. Live boards use their persisted cardinal cells.
            for(int32 CategoryIndex=0;CategoryIndex<LegacyCategoryCount;++CategoryIndex)
            {
                TArray<int32> Indices;for(int32 Index=0;Index<Out.Num();++Index)if(Out[Index].CategoryIndex==CategoryIndex)Indices.Add(Index);
                const int32 Columns=7;
                for(int32 Local=0;Local<Indices.Num();++Local)
                {
                    Out[Indices[Local]].Grid=FVector2D(Local%Columns,Local/Columns);
                    // Preserve the old row/page turns exactly for migration.
                    if(Local+1<Indices.Num())Out[Indices[Local]].DiscoveryLinks.AddUnique(Out[Indices[Local+1]].Id);
                    if(Local+Columns<Indices.Num()&&(Local%Columns==0||Local%Columns==Columns-1))Out[Indices[Local]].DiscoveryLinks.AddUnique(Out[Indices[Local+Columns]].Id);
                }
            }
            return Out;
        }();
        return Entries;
    }
    const FRogueQuestDefinition* Find(FName Id)
    {
        // The larger board looks up definitions many times per frame.
        static const TMap<FName,const FRogueQuestDefinition*> ById=[]
        {TMap<FName,const FRogueQuestDefinition*> Result;for(const auto& D:Catalog())Result.Add(D.Id,&D);return Result;}();
        const auto* Found=ById.Find(Id);return Found?*Found:nullptr;
    }
    TArray<FName> Category(int32 Index)
    {
        TArray<FName> Result;if(!RogueQuestNavigation::Find(RogueQuestNavigation::Categories(),Index))return Result;
        for(const auto& D:Catalog())if(D.CategoryIndex==Index)Result.Add(D.Id);return Result;
    }
    bool IsValidState(const FRogueQuestSaveData& State)
    {
        if(!ValidateBoards(State))return false;
        if(State.CatalogRevision<0||State.CatalogRevision>CurrentCatalogRevision)return false;
        TSet<FName> Maps;for(FName Id:State.CompletedExpeditions)
        {if(!IsKnownExpedition(Id)||Maps.Contains(Id))return false;Maps.Add(Id);}
        const bool Legacy=State.CatalogRevision==0;
        if(State.Progress.Num()>Catalog().Num()||State.RecordedRuns.Num()>100000||State.DeliveredAchievements.Num()>Catalog().Num())return false;
        TSet<FName> Ids;for(const auto& P:State.Progress)
        {
            const auto* D=Find(P.Id);const int64 Target=Legacy?RogueQuestLegacy::Target(P.Id):(D?D->Target:0);
            if(!D||Target<=0||Ids.Contains(P.Id)||P.Progress<0||P.Progress>Target||P.bRewarded!=P.bCompleted||(P.bCompleted!=(P.Progress==Target)))return false;
            Ids.Add(P.Id);
        }
        TSet<FGuid> Runs;for(FGuid Id:State.RecordedRuns){if(!Id.IsValid()||Runs.Contains(Id))return false;Runs.Add(Id);}
        for(int64 Value:State.ActiveRun.Values)if(Value<0||Value>1000000000000LL)return false;
        if(State.ActiveRun.Values.Num()>(Legacy?RogueQuestLegacy::MetricCount:static_cast<int32>(ERogueQuestMetric::Count)))return false;
        if(Legacy&&(!State.ActiveRun.SourceDamage.IsEmpty()||State.ActiveRun.bHasMasteryTelemetry))return false;
        if(State.ActiveRun.SourceDamage.Num()>256)return false;
        TSet<FName> Sources;for(const auto& Entry:State.ActiveRun.SourceDamage)
        {if(Entry.SourceId.IsNone()||Sources.Contains(Entry.SourceId)||Entry.Damage<0||Entry.Damage>1000000000000LL)return false;Sources.Add(Entry.SourceId);}
        if(State.ActiveRun.RunId.IsValid())
        {
            bool Known=false;for(int32 Index=1;Index<5;++Index)Known|=State.ActiveRun.CharacterId==CategoryCharacter(Index);
            if(!IsKnownExpedition(State.ActiveRun.MapId)||!Known||(State.ActiveRun.bFinished&&!Runs.Contains(State.ActiveRun.RunId)))return false;
        }
        else if(!State.ActiveRun.Values.IsEmpty()||!State.ActiveRun.MapId.IsNone()||!State.ActiveRun.CharacterId.IsNone()||State.ActiveRun.bFinished||!State.ActiveRun.SourceDamage.IsEmpty()||State.ActiveRun.bHasMasteryTelemetry)return false;
        TSet<FName> Delivered;for(FName Id:State.DeliveredAchievements)
        {
            const auto* D=Catalog().FindByPredicate([Id](const auto& Q){return Q.AchievementId==Id;});
            if(!D||Delivered.Contains(Id)||!State.Progress.ContainsByPredicate([D](const auto& P){return P.Id==D->Id&&P.bCompleted;}))return false;Delivered.Add(Id);
        }
        return true;
    }
    bool MigrateState(FRogueQuestSaveData& State)
    {
        if(!IsValidState(State))return false;
        if(State.CatalogRevision==CurrentCatalogRevision&&State.BoardRevision==CurrentBoardRevision)return true;
        FRogueQuestSaveData Next=State;
        TArray<FName> PreviouslyVisible;
        if(Next.BoardRevision==0)
            for(const auto& Definition:Catalog())if(IsRevealed(State,Definition.Id))PreviouslyVisible.Add(Definition.Id);
        if(Next.CatalogRevision==0)
        {
            for(auto& Progress:Next.Progress)
            {
                const auto* Definition=Find(Progress.Id);
                // An earned achievement stays earned. No new completion or currency is awarded here.
                Progress.Progress=Progress.bCompleted?Definition->Target:FMath::Min(Progress.Progress,Definition->Target-1);
            }
            if(Next.ActiveRun.RunId.IsValid())Next.RecordedRuns.AddUnique(Next.ActiveRun.RunId);
            Next.ActiveRun=FRogueQuestRunSnapshot();Next.CatalogRevision=CurrentCatalogRevision;
        }
        // Layout migration does not consume an in-flight revision-one snapshot.
        if(!InitializeBoards(Next))return false;
        for(FName Id:PreviouslyVisible)Next.LegacyRevealedQuests.AddUnique(Id);
        if(!IsValidState(Next))return false;
        State=MoveTemp(Next);return true;
    }
    bool IsCompleted(const FRogueQuestSaveData& State,FName Id)
    {return Find(Id)&&State.Progress.ContainsByPredicate([Id](const auto& Entry){return Entry.Id==Id&&Entry.bCompleted;});}
    bool HasExpeditionVictory(const FRogueQuestSaveData& State,FName MapId)
    {
        if(!IsKnownExpedition(MapId))return false;
        if(State.CompletedExpeditions.Contains(MapId))return true;
        const auto Metric=MapId==TEXT("ShoresOfStyx")?ERogueQuestMetric::WardenVictories:MapId==TEXT("AshenDunes")?ERogueQuestMetric::TalosVictories:ERogueQuestMetric::AeacusVictories;
        if(State.ActiveRun.MapId==MapId&&State.ActiveRun.bFinished&&State.ActiveRun.Get(Metric)>0&&State.RecordedRuns.Contains(State.ActiveRun.RunId))return true;
        for(const auto& P:State.Progress)
        {
            const auto* D=Find(P.Id);if(!D||D->MapId!=MapId||P.Progress<=0)continue;
            if(D->Metric==Metric)return true;
            if(P.bCompleted&&D->Requirements.ContainsByPredicate([Metric](const auto& R){return R.Metric==Metric&&R.Minimum>0;}))return true;
        }
        return false;
    }
    int32 CompletedCount(const FRogueQuestSaveData& State)
    {TSet<FName> Completed;for(const auto& Entry:State.Progress)if(Entry.bCompleted&&Find(Entry.Id))Completed.Add(Entry.Id);return Completed.Num();}
    double GetExperienceBonus(const FRogueQuestSaveData& State) {return CompletedCount(State)*.0025;}
    FString GetExperienceBonusText(const FRogueQuestSaveData& State)
    {
        const int32 Count=CompletedCount(State);
        const TCHAR* Fractions[]={TEXT(""),TEXT(".25"),TEXT(".5"),TEXT(".75")};
        return FString::Printf(TEXT("+%d%s%% XP"),Count/4,Fractions[Count%4]);
    }
    FName MasteryQuestId(FName PowerId,int32 Tier)
    {const TCHAR* Suffix=Tier==1?TEXT("I"):Tier==2?TEXT("II"):TEXT("III");return FName(*(TEXT("Mastery.")+PowerId.ToString()+TEXT(".")+Suffix));}
    bool IsRevealed(const FRogueQuestSaveData& State,FName Id)
    {
        const auto* D=Find(Id);if(!D)return false;
        if(State.BoardRevision>0&&State.BoardRevision<=CurrentBoardRevision)
        {
            const auto* B=BoardForQuest(Id);if(!B)return false;
            if(BoardStarter(State,B->Id)==Id||State.LegacyRevealedQuests.Contains(Id)||IsCompleted(State,Id))return true;
            for(FName Neighbor:BoardNeighbors(State,Id))if(IsCompleted(State,Neighbor))return true;
            return false;
        }
        if(State.BoardRevision!=0)return false;
        // Revision zero predates the expanded seven-column catalog. Reconstruct
        // its original four/five-column edges so migration never hides a goal.
        if(State.CatalogRevision==0)
        {
            if(RogueQuestLegacy::Target(Id)<=0)return false;
            if(D->bInitiallyRevealed||IsCompleted(State,Id))return true;
            TArray<FName> OldIds;for(const auto& Q:Catalog())
                if(Q.CategoryIndex==D->CategoryIndex&&RogueQuestLegacy::Target(Q.Id)>0)OldIds.Add(Q.Id);
            const int32 Index=OldIds.IndexOfByKey(Id),Columns=D->CategoryIndex==0?5:4;
            for(int32 Other=0;Other<OldIds.Num();++Other)if(IsCompleted(State,OldIds[Other]))
            {
                const bool Horizontal=Index/Columns==Other/Columns&&FMath::Abs(Index-Other)==1;
                const bool Vertical=Index%Columns==Other%Columns&&(Index%Columns==0||Index%Columns==Columns-1)&&FMath::Abs(Index-Other)==Columns;
                if(Horizontal||Vertical)return true;
            }
            return false;
        }
        if(D->bInitiallyRevealed)return true;
        for(const auto& P:State.Progress)if(P.bCompleted)
        {const auto* Done=Find(P.Id);if(P.Id==Id||(Done&&Done->DiscoveryLinks.Contains(Id))||D->DiscoveryLinks.Contains(P.Id))return true;}
        return false;
    }
    FRogueQuestPresentation Present(const FRogueQuestSaveData& State,FName Id)
    {
        FRogueQuestPresentation View;const auto* D=Find(Id);if(!D)return View;View.Id=Id;View.Grid=FVector2D(BoardGrid(State,Id));
        View.bRevealed=IsRevealed(State,Id);if(!View.bRevealed){View.Title=TEXT("Undiscovered");return View;}
        View.Title=D->Title;View.Description=D->Description;View.Story=D->Story;View.Icon=D->Icon;View.Target=D->Target;View.ObolReward=D->ObolReward;View.bCumulative=D->Scope==ERogueQuestScope::Cumulative;
        if(!D->MasteryPowerId.IsNone())
        {
            const int32 Power=URogueDivinity::FindPower(D->MasteryPowerId);
            if(URogueDivinity::GetDefinitions().IsValidIndex(Power))View.PowerIconIndex=URogueDivinity::GetDefinitions()[Power].IconIndex;
            if(D->MasteryPowerId==TEXT("Weapon.Bow"))View.PowerIconIndex=98;
            if(D->MasteryPowerId==TEXT("Weapon.Spear"))View.PowerIconIndex=99;
            if(D->MasteryPowerId==TEXT("Weapon.Staff"))View.PowerIconIndex=100;
            if(D->MasteryPowerId==TEXT("Weapon.Sword"))View.PowerIconIndex=101;
            static const TMap<FName,FString> Unlocks=[]
            {
                TMap<FName,FString> Result;
                for(const auto& Upgrade:URogueDivinity::GetDefinitions())
                {
                    const FName Requirement=URogueDivinity::GetMasteryRequirement(Upgrade.Id);if(Requirement.IsNone())continue;
                    FString& Description=Result.FindOrAdd(Requirement);if(!Description.IsEmpty())Description+=TEXT("\n");Description+=TEXT("Unlocks ")+Upgrade.Name+TEXT(".");
                }
                return Result;
            }();
            View.UnlockDescription=Unlocks.FindRef(D->Id);
        }
        if(const auto* P=State.Progress.FindByPredicate([Id](const auto& Entry){return Entry.Id==Id;})){View.Progress=P->Progress;View.bCompleted=P->bCompleted;}
        return View;
    }
    bool ApplySnapshot(FRogueQuestSaveData& State,const FRogueQuestRunSnapshot& Snapshot,TArray<FName>& Completed,int32& Reward)
    {
        Completed.Reset();Reward=0;if(!Snapshot.RunId.IsValid()||!IsKnownExpedition(Snapshot.MapId)||Snapshot.CharacterId.IsNone()||!IsValidState(State))return false;
        if(Snapshot.Values.Num()>static_cast<int32>(ERogueQuestMetric::Count))return false;
        for(int64 Value:Snapshot.Values)if(Value<0||Value>1000000000000LL)return false;
        if(Snapshot.SourceDamage.Num()>256)return false;
        TSet<FName> Sources;for(const auto& Entry:Snapshot.SourceDamage)
        {if(Entry.SourceId.IsNone()||Sources.Contains(Entry.SourceId)||Entry.Damage<0||Entry.Damage>1000000000000LL)return false;Sources.Add(Entry.SourceId);}
        bool KnownCharacter=false;for(int32 Index=1;Index<5;++Index)KnownCharacter|=Snapshot.CharacterId==CategoryCharacter(Index);if(!KnownCharacter)return false;
        if(!MigrateState(State))return false;
        if(State.RecordedRuns.Contains(Snapshot.RunId))return false;
        bool Changed=State.ActiveRun.RunId!=Snapshot.RunId;
        if(State.ActiveRun.RunId!=Snapshot.RunId)
        {
            if(State.ActiveRun.RunId.IsValid())State.RecordedRuns.AddUnique(State.ActiveRun.RunId);
            State.ActiveRun=FRogueQuestRunSnapshot();State.ActiveRun.RunId=Snapshot.RunId;State.ActiveRun.MapId=Snapshot.MapId;State.ActiveRun.CharacterId=Snapshot.CharacterId;
        }
        // A run cannot change map or owner halfway through its recorded history.
        if(State.ActiveRun.MapId!=Snapshot.MapId||State.ActiveRun.CharacterId!=Snapshot.CharacterId)return false;
        for(const auto& D:Catalog())
        {
            if(D.MapId!=Snapshot.MapId||(!D.CharacterId.IsNone()&&D.CharacterId!=Snapshot.CharacterId))continue;
            auto* P=State.Progress.FindByPredicate([&D](const auto& Entry){return Entry.Id==D.Id;});
            const int64 Previous=P?P->Progress:0;if(P&&P->bCompleted)continue;
            if(D.bRequireFinished&&!Snapshot.bFinished)continue;
            if((!D.Requirements.IsEmpty()||!D.DamageSource.IsNone())&&!Snapshot.bHasMasteryTelemetry)continue;
            bool Qualified=true;for(const auto& Requirement:D.Requirements)
            {const int64 Value=Snapshot.Get(Requirement.Metric);Qualified&=Value>=Requirement.Minimum&&Value<=Requirement.Maximum;}
            if(!Qualified)continue;
            const int64 Value=D.DamageSource.IsNone()?Snapshot.Get(D.Metric):Snapshot.GetSourceDamage(D.DamageSource);
            if(D.MinimumSourceSharePercent>0&&(Snapshot.Get(ERogueQuestMetric::Damage)<=0||double(Value)*100.0<double(Snapshot.Get(ERogueQuestMetric::Damage))*D.MinimumSourceSharePercent))continue;
            const int64 Before=D.DamageSource.IsNone()?State.ActiveRun.Get(D.Metric):State.ActiveRun.GetSourceDamage(D.DamageSource);
            const int64 Delta=D.bRequireFinished?Value:FMath::Max<int64>(0,Value-Before);
            const int64 Next=FMath::Min(D.Target,D.Scope==ERogueQuestScope::Cumulative?Previous+Delta:FMath::Max(Previous,Value));
            if(Next<=Previous)continue;
            if(!P){P=&State.Progress.AddDefaulted_GetRef();P->Id=D.Id;}
            P->Progress=Next;Changed=true;
            if(Next>=D.Target){P->bCompleted=P->bRewarded=true;Completed.Add(D.Id);Reward+=D.ObolReward;}
        }
        State.ActiveRun.bHasMasteryTelemetry=Snapshot.bHasMasteryTelemetry;
        for(const auto& Entry:Snapshot.SourceDamage)
        {
            auto* Existing=State.ActiveRun.SourceDamage.FindByPredicate([&Entry](const auto& Previous){return Previous.SourceId==Entry.SourceId;});
            if(Existing){Changed|=Entry.Damage>Existing->Damage;Existing->Damage=FMath::Max(Entry.Damage,Existing->Damage);}
            else {State.ActiveRun.SourceDamage.Add(Entry);Changed=true;}
        }
        for(int32 Index=0;Index<static_cast<int32>(ERogueQuestMetric::Count);++Index)
        {
            const auto Metric=static_cast<ERogueQuestMetric>(Index);const int64 Value=FMath::Max(Snapshot.Get(Metric),State.ActiveRun.Get(Metric));
            Changed|=Value!=State.ActiveRun.Get(Metric);State.ActiveRun.Set(Metric,Value);
        }
        if(Snapshot.bFinished)
        {
            State.ActiveRun.bFinished=true;State.RecordedRuns.AddUnique(Snapshot.RunId);Changed=true;
            const auto VictoryMetric=Snapshot.MapId==TEXT("ShoresOfStyx")?ERogueQuestMetric::WardenVictories:Snapshot.MapId==TEXT("AshenDunes")?ERogueQuestMetric::TalosVictories:ERogueQuestMetric::AeacusVictories;
            if(Snapshot.Get(VictoryMetric)>0)State.CompletedExpeditions.AddUnique(Snapshot.MapId);
        }
        return Changed;
    }
    TArray<FName> PendingAchievements(const FRogueQuestSaveData& State)
    {
        TArray<FName> Result;for(const auto& P:State.Progress)if(P.bCompleted)
            if(const auto* D=Find(P.Id);D&&!State.DeliveredAchievements.Contains(D->AchievementId))Result.Add(D->AchievementId);
        return Result;
    }
}
