#include "RogueQuests.h"

int64 FRogueQuestRunSnapshot::Get(ERogueQuestMetric Metric) const
{const int32 Index=static_cast<int32>(Metric);return Values.IsValidIndex(Index)?FMath::Max<int64>(0,Values[Index]):0;}
void FRogueQuestRunSnapshot::Set(ERogueQuestMetric Metric,int64 Value)
{const int32 Index=static_cast<int32>(Metric);if(Index>=static_cast<int32>(ERogueQuestMetric::Count))return;Values.SetNum(static_cast<int32>(ERogueQuestMetric::Count));Values[Index]=FMath::Clamp<int64>(Value,0,1000000000000LL);}

namespace RogueQuests
{
    FName CategoryCharacter(int32 Index)
    {
        static const FName Characters[]={NAME_None,TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
        return Index>=0&&Index<5?Characters[Index]:NAME_None;
    }
    FString CategoryTitle(int32 Index)
    {
        static const TCHAR* Names[]={TEXT("Chapter I · The Shores of Styx"),TEXT("The Fallen Hoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("Keiana")};
        return Index>=0&&Index<5?Names[Index]:TEXT("Chronicles");
    }
    const TArray<FRogueQuestDefinition>& Catalog()
    {
        static const TArray<FRogueQuestDefinition> Entries=[]
        {
            using M=ERogueQuestMetric;using S=ERogueQuestScope;TArray<FRogueQuestDefinition> Out;
            const auto Add=[&](const TCHAR* Id,const TCHAR* Title,const TCHAR* Objective,const TCHAR* Story,M Metric,int64 Target,S Scope,int32 Reward,const TCHAR* Icon,int32 Category,bool Root=false)
            {
                FRogueQuestDefinition D;D.Id=Id;D.Title=Title;D.Description=Objective;D.Story=Story;D.Metric=Metric;D.Target=Target;D.Scope=Scope;D.ObolReward=Reward;
                D.MapId=TEXT("ShoresOfStyx");D.CharacterId=CategoryCharacter(Category);D.Icon=Icon;D.bInitiallyRevealed=Root;
                D.AchievementId=FName(*(TEXT("STYX_")+FString(Id).Replace(TEXT("."),TEXT("_")).ToUpper()));
                int32 Local=0;for(const auto& Previous:Out)Local+=Previous.CharacterId==D.CharacterId?1:0;
                const int32 Columns=Category==0?5:4;D.Grid=FVector2D(Local%Columns,Local/Columns);Out.Add(MoveTemp(D));
            };
            Add(TEXT("Shores.FirstDescent"),TEXT("Across the Threshold"),TEXT("Begin a descent on the Shores of Styx."),TEXT("The sanctuary's gate opens onto a shore that remembers every footstep."),M::Descents,1,S::Cumulative,5,TEXT("Gate"),0,true);
            Add(TEXT("Shores.FirstFifty"),TEXT("Dust and Defiance"),TEXT("Defeat 50 enemies on the Shores of Styx across any number of descents."),TEXT("The dead are legion. Your first answer is written in their dust."),M::Kills,50,S::Cumulative,8,TEXT("SpearIcon"),0);
            Add(TEXT("Shores.FirstCoins"),TEXT("The Ferryman's Share"),TEXT("Collect 25 obols from the ground on the Shores of Styx across any number of descents."),TEXT("Lost coins still carry a price. Gather what the river has not swallowed."),M::CollectedObols,25,S::Cumulative,8,TEXT("Loot"),0,true);
            Add(TEXT("Shores.TwoMinutes"),TEXT("Borrowed Time"),TEXT("Survive for 2 minutes in one descent on the Shores of Styx."),TEXT("For a little longer, the shore must wait to claim you."),M::SurvivalSeconds,120,S::BestRun,10,TEXT("Laurel"),0);
            Add(TEXT("Shores.RunLevelFive"),TEXT("Echoes Awaken"),TEXT("Reach run level 5 in one descent on the Shores of Styx."),TEXT("A divine whisper becomes a voice you can answer."),M::RunLevel,5,S::BestRun,10,TEXT("Shrine"),0);
            Add(TEXT("Shores.ThreeGear"),TEXT("Arms of the Fallen"),TEXT("Collect 3 pieces of equipment on the Shores of Styx across any number of descents."),TEXT("What the fallen leave behind may carry another soul home."),M::GearCollected,3,S::Cumulative,10,TEXT("ArmorIcon"),0);
            Add(TEXT("Shores.ThreeGods"),TEXT("A Chorus Above"),TEXT("Learn gifts from 3 different gods in one descent on the Shores of Styx."),TEXT("Even here, Olympus cannot keep silent."),M::DivineSchools,3,S::BestRun,12,TEXT("Laurel"),0);
            Add(TEXT("Shores.ShieldRank"),TEXT("Broken Ranks"),TEXT("Break 10 Shield Skeleton shields on the Shores of Styx across any number of descents."),TEXT("A wall is only as strong as the hands that hold it."),M::ShieldBreaks,10,S::Cumulative,12,TEXT("Shield"),0);
            Add(TEXT("Shores.ThirtyBats"),TEXT("Wings in the Dark"),TEXT("Defeat 30 Whirl Bats on the Shores of Styx across any number of descents."),TEXT("The circling dark learns that you can strike back."),M::WhirlBats,30,S::Cumulative,12,TEXT("Harpy"),0);
            Add(TEXT("Shores.ArcherSilence"),TEXT("Quiet Bowstrings"),TEXT("Defeat 20 skeletal archers on the Shores of Styx across any number of descents."),TEXT("Silence travels farther than the last arrow."),M::Archers,20,S::Cumulative,12,TEXT("BowIcon"),0);
            Add(TEXT("Shores.ThreeLandmarks"),TEXT("Wayside Secrets"),TEXT("Use 3 landmarks on the Shores of Styx across any number of descents."),TEXT("The road offers more than enemies to those who leave its center."),M::SitesUsed,3,S::Cumulative,12,TEXT("Shrine"),0);
            Add(TEXT("Shores.FirstTrial"),TEXT("An Answer in Stone"),TEXT("Complete a trial on the Shores of Styx."),TEXT("An old challenge finally hears an answer."),M::TrialsCompleted,1,S::Cumulative,15,TEXT("Arch"),0);
            Add(TEXT("Shores.FiveElites"),TEXT("Pride of the Dead"),TEXT("Defeat 5 elite enemies on the Shores of Styx across any number of descents."),TEXT("The strongest dead have had centuries to forget defeat."),M::Elites,5,S::Cumulative,15,TEXT("Elite"),0);
            Add(TEXT("Shores.Asterion"),TEXT("The Labyrinth Ends"),TEXT("Defeat Asterion on the Shores of Styx."),TEXT("Every labyrinth ends where someone chooses to stand."),M::Minibosses,1,S::Cumulative,20,TEXT("Minotaur"),0);
            Add(TEXT("Shores.FiveHundred"),TEXT("A Shore of Ash"),TEXT("Defeat 500 enemies in one descent on the Shores of Styx."),TEXT("For one night, the endless host gives ground."),M::Kills,500,S::BestRun,20,TEXT("SpearIcon"),0);
            Add(TEXT("Shores.FourAllies"),TEXT("Company of Souls"),TEXT("Have 4 active summons at once on the Shores of Styx."),TEXT("No oath says you must walk through death alone."),M::ActiveSummons,4,S::BestRun,15,TEXT("Spirit"),0);
            Add(TEXT("Shores.RareFind"),TEXT("Something Worth Keeping"),TEXT("Collect a Rare or better piece of equipment on the Shores of Styx."),TEXT("A glimmer in the dust promises another chance."),M::RareGear,1,S::Cumulative,15,TEXT("AmuletIcon"),0);
            Add(TEXT("Shores.TenMinutes"),TEXT("The Long Watch"),TEXT("Survive for 10 minutes in one descent on the Shores of Styx."),TEXT("You have outlasted the shore's first fury. Something greater is listening."),M::SurvivalSeconds,600,S::BestRun,20,TEXT("Laurel"),0);
            Add(TEXT("Shores.Warden"),TEXT("The River Relents"),TEXT("Defeat the Stygian Warden on the Shores of Styx."),TEXT("For the first time, the river's keeper steps aside."),M::WardenVictories,1,S::Cumulative,30,TEXT("Boss"),0);
            Add(TEXT("Shores.ThreeReturns"),TEXT("Still Returning"),TEXT("Finish 3 descents lasting at least 1 minute on the Shores of Styx."),TEXT("Each return leaves a little more of your fear behind."),M::FinishedRuns,3,S::Cumulative,15,TEXT("Gate"),0);
            Add(TEXT("Shores.FruitTaken"),TEXT("A Taste of the Underworld"),TEXT("Take the offered fruit on the Shores of Styx."),TEXT("The sweetness carries a memory that is not your own."),M::FruitPicked,1,S::Cumulative,8,TEXT("Shrub"),0);
            Add(TEXT("Shores.FruitRefused"),TEXT("An Unanswered Hunger"),TEXT("Resist the offered fruit on the Shores of Styx."),TEXT("Not every gift is a promise you must accept."),M::FruitResisted,1,S::Cumulative,8,TEXT("Laurel"),0);

            Add(TEXT("Hoplite.Oath"),TEXT("An Oath Unbroken"),TEXT("Begin a descent as the Fallen Hoplite on the Shores of Styx."),TEXT("The spear remembers its soldier, even when the world remembers only his fall."),M::Descents,1,S::Cumulative,5,TEXT("SpearIcon"),1,true);
            Add(TEXT("Hoplite.Spear"),TEXT("The Familiar Weight"),TEXT("Deal 3,000 basic attack damage as the Fallen Hoplite in one descent on the Shores of Styx."),TEXT("Your hand finds the old balance. Your enemies find the point."),M::WeaponDamage,3000,S::BestRun,10,TEXT("SpearIcon"),1);
            Add(TEXT("Hoplite.Hold"),TEXT("Hold the Shore"),TEXT("Defeat 150 enemies as the Fallen Hoplite in one descent on the Shores of Styx."),TEXT("There is no phalanx behind you, but the line still holds."),M::Kills,150,S::BestRun,12,TEXT("Shield"),1);
            Add(TEXT("Hoplite.Break"),TEXT("No Wall Endures"),TEXT("Defeat 20 Shield Skeletons as the Fallen Hoplite across descents on the Shores of Styx."),TEXT("These shields belong to an army with no living cause."),M::ShieldSkeletons,20,S::Cumulative,12,TEXT("Shield"),1);
            Add(TEXT("Hoplite.Trial"),TEXT("A Soldier's Answer"),TEXT("Complete 2 trials as the Fallen Hoplite across descents on the Shores of Styx."),TEXT("You answer the temple with deeds, not prayers."),M::TrialsCompleted,2,S::Cumulative,15,TEXT("Arch"),1);
            Add(TEXT("Hoplite.HundredBlows"),TEXT("Bronze Remembers"),TEXT("Deal 15,000 basic attack damage as the Fallen Hoplite in one descent on the Shores of Styx."),TEXT("The old discipline survives where flesh once failed."),M::WeaponDamage,15000,S::BestRun,20,TEXT("SpearIcon"),1);
            Add(TEXT("Hoplite.Asterion"),TEXT("Stand Before the Horns"),TEXT("Defeat Asterion as the Fallen Hoplite on the Shores of Styx."),TEXT("One step forward is enough to end a lifetime of retreat."),M::Minibosses,1,S::Cumulative,20,TEXT("Minotaur"),1);
            Add(TEXT("Hoplite.Homeward"),TEXT("The Homeward Oath"),TEXT("Defeat the Stygian Warden as the Fallen Hoplite on the Shores of Styx."),TEXT("The oath was never to die bravely. It was to return."),M::WardenVictories,1,S::Cumulative,25,TEXT("Gate"),1);

            Add(TEXT("Hecate.Crossroads"),TEXT("The First Crossroad"),TEXT("Begin a descent as Hecate on the Shores of Styx."),TEXT("Every road through the dark knows her name."),M::Descents,1,S::Cumulative,5,TEXT("Shrine"),2,true);
            Add(TEXT("Hecate.Whispers"),TEXT("Whispers Become Flame"),TEXT("Deal 3,000 divine power damage as Hecate in one descent on the Shores of Styx."),TEXT("The smallest invocation can wake the oldest fire."),M::PowerDamage,3000,S::BestRun,10,TEXT("StaffIcon"),2);
            Add(TEXT("Hecate.ThreeVoices"),TEXT("Three Voices at Dusk"),TEXT("Learn gifts from 3 gods as Hecate in one descent on the Shores of Styx."),TEXT("At the crossroads, even the gods must share a path."),M::DivineSchools,3,S::BestRun,12,TEXT("Laurel"),2);
            Add(TEXT("Hecate.DeadCompany"),TEXT("Those Who Answer"),TEXT("Have 4 active summons at once as Hecate on the Shores of Styx."),TEXT("She calls into the dark. This time, the dark answers kindly."),M::ActiveSummons,4,S::BestRun,12,TEXT("Spirit"),2);
            Add(TEXT("Hecate.Landmarks"),TEXT("Keeper of Ways"),TEXT("Use 5 landmarks as Hecate across descents on the Shores of Styx."),TEXT("No forgotten altar is entirely beyond her reach."),M::SitesUsed,5,S::Cumulative,15,TEXT("Shrine"),2);
            Add(TEXT("Hecate.Judgment"),TEXT("A Witch's Judgment"),TEXT("Deal 15,000 divine power damage as Hecate in one descent on the Shores of Styx."),TEXT("She weighs no soul lightly, but her answer is final."),M::PowerDamage,15000,S::BestRun,20,TEXT("StaffIcon"),2);
            Add(TEXT("Hecate.ThreeTrials"),TEXT("Paths Through Stone"),TEXT("Complete 3 trials as Hecate across descents on the Shores of Styx."),TEXT("Every sealed road hides another opening."),M::TrialsCompleted,3,S::Cumulative,20,TEXT("Arch"),2);
            Add(TEXT("Hecate.LastDoor"),TEXT("The Last Door"),TEXT("Defeat the Stygian Warden as Hecate on the Shores of Styx."),TEXT("Even the keeper of the river cannot close every door."),M::WardenVictories,1,S::Cumulative,25,TEXT("Gate"),2);

            Add(TEXT("Atalanta.Trail"),TEXT("An Unfamiliar Trail"),TEXT("Begin a descent as Atalanta on the Shores of Styx."),TEXT("The hunter studies a land where nothing should still be moving."),M::Descents,1,S::Cumulative,5,TEXT("BowIcon"),3,true);
            Add(TEXT("Atalanta.Aim"),TEXT("A Steady Hand"),TEXT("Deal 3,000 basic attack damage as Atalanta in one descent on the Shores of Styx."),TEXT("The bow's answer is the same above the earth and beneath it."),M::WeaponDamage,3000,S::BestRun,10,TEXT("BowIcon"),3);
            Add(TEXT("Atalanta.Bats"),TEXT("The Turning Hunt"),TEXT("Defeat 40 Whirl Bats as Atalanta across descents on the Shores of Styx."),TEXT("Let them circle. A patient hunter needs only the opening."),M::WhirlBats,40,S::Cumulative,12,TEXT("Harpy"),3);
            Add(TEXT("Atalanta.Archers"),TEXT("The Better Bow"),TEXT("Defeat 25 skeletal archers as Atalanta across descents on the Shores of Styx."),TEXT("Their fingers remember the string. Hers remember the wind."),M::Archers,25,S::Cumulative,12,TEXT("BowIcon"),3);
            Add(TEXT("Atalanta.Quarry"),TEXT("Worthy Quarry"),TEXT("Defeat 5 elite enemies as Atalanta across descents on the Shores of Styx."),TEXT("The strongest tracks lead to the most dangerous ground."),M::Elites,5,S::Cumulative,15,TEXT("Elite"),3);
            Add(TEXT("Atalanta.FarShore"),TEXT("Beyond the Far Shore"),TEXT("Reach run level 15 as Atalanta in one descent on the Shores of Styx."),TEXT("Each new gift reveals another horizon."),M::RunLevel,15,S::BestRun,20,TEXT("Laurel"),3);
            Add(TEXT("Atalanta.TrueArrow"),TEXT("The True Arrow"),TEXT("Deal 15,000 basic attack damage as Atalanta in one descent on the Shores of Styx."),TEXT("She does not count arrows. She counts the paths they open."),M::WeaponDamage,15000,S::BestRun,20,TEXT("BowIcon"),3);
            Add(TEXT("Atalanta.Return"),TEXT("The Hunter Returns"),TEXT("Defeat the Stygian Warden as Atalanta on the Shores of Styx."),TEXT("The river is only another crossing on the way home."),M::WardenVictories,1,S::Cumulative,25,TEXT("Gate"),3);

            Add(TEXT("Keiana.Scent"),TEXT("A Scent Beyond Death"),TEXT("Begin a descent as Keiana on the Shores of Styx."),TEXT("The wolf finds a trail where the dead believe no trail remains."),M::Descents,1,S::Cumulative,5,TEXT("Hound"),4,true);
            Add(TEXT("Keiana.Fang"),TEXT("Steel in the Fang"),TEXT("Deal 3,000 basic attack damage as Keiana in one descent on the Shores of Styx."),TEXT("The blade has no hand to guide it, yet its purpose is certain."),M::WeaponDamage,3000,S::BestRun,10,TEXT("SpearIcon"),4);
            Add(TEXT("Keiana.Pursuit"),TEXT("Never Cornered"),TEXT("Defeat 150 enemies as Keiana in one descent on the Shores of Styx."),TEXT("Every closing circle has a weak point."),M::Kills,150,S::BestRun,12,TEXT("Hound"),4);
            Add(TEXT("Keiana.Pack"),TEXT("A Pack Remembered"),TEXT("Have 3 active summons at once as Keiana on the Shores of Styx."),TEXT("A familiar warmth returns to the spaces at her side."),M::ActiveSummons,3,S::BestRun,12,TEXT("Spirit"),4);
            Add(TEXT("Keiana.Wall"),TEXT("Through Their Shields"),TEXT("Defeat 20 Shield Skeletons as Keiana across descents on the Shores of Styx."),TEXT("Iron walls were built for warriors. She finds another way."),M::ShieldSkeletons,20,S::Cumulative,15,TEXT("Shield"),4);
            Add(TEXT("Keiana.Companions"),TEXT("Teeth Beside Steel"),TEXT("Deal 8,000 summon damage as Keiana in one descent on the Shores of Styx."),TEXT("The hunt belongs to every soul that runs beside her."),M::SummonDamage,8000,S::BestRun,20,TEXT("Hound"),4);
            Add(TEXT("Keiana.Asterion"),TEXT("The Larger Beast"),TEXT("Defeat Asterion as Keiana on the Shores of Styx."),TEXT("Size has never settled a hunt."),M::Minibosses,1,S::Cumulative,20,TEXT("Minotaur"),4);
            Add(TEXT("Keiana.Home"),TEXT("The Trail Leads Home"),TEXT("Defeat the Stygian Warden as Keiana on the Shores of Styx."),TEXT("Beyond the river, somewhere, a familiar voice is waiting."),M::WardenVictories,1,S::Cumulative,25,TEXT("Gate"),4);

            // Discovery paths reveal neighboring stories; they are not mechanical prerequisites.
            for(int32 CategoryIndex=0;CategoryIndex<5;++CategoryIndex)
            {
                TArray<int32> Indices;for(int32 Index=0;Index<Out.Num();++Index)if(Out[Index].CharacterId==CategoryCharacter(CategoryIndex))Indices.Add(Index);
                const int32 Columns=CategoryIndex==0?5:4;
                for(int32 Local=0;Local<Indices.Num();++Local)
                {
                    if(Local%Columns<Columns-1&&Local+1<Indices.Num())Out[Indices[Local]].DiscoveryLinks.Add(Out[Indices[Local+1]].Id);
                    if(Local+Columns<Indices.Num()&&(Local%Columns==0||Local%Columns==Columns-1))Out[Indices[Local]].DiscoveryLinks.Add(Out[Indices[Local+Columns]].Id);
                }
            }
            return Out;
        }();
        return Entries;
    }
    const FRogueQuestDefinition* Find(FName Id)
    {return Catalog().FindByPredicate([Id](const auto& D){return D.Id==Id;});}
    TArray<FName> Category(int32 Index)
    {
        TArray<FName> Result;if(Index<0||Index>4)return Result;
        for(const auto& D:Catalog())if(D.CharacterId==CategoryCharacter(Index))Result.Add(D.Id);return Result;
    }
    bool IsValidState(const FRogueQuestSaveData& State)
    {
        if(State.Progress.Num()>Catalog().Num()||State.RecordedRuns.Num()>100000||State.DeliveredAchievements.Num()>Catalog().Num())return false;
        TSet<FName> Ids;for(const auto& P:State.Progress)
        {
            const auto* D=Find(P.Id);if(!D||Ids.Contains(P.Id)||P.Progress<0||P.Progress>D->Target||P.bRewarded!=P.bCompleted||(P.bCompleted!=(P.Progress==D->Target)))return false;
            Ids.Add(P.Id);
        }
        TSet<FGuid> Runs;for(FGuid Id:State.RecordedRuns){if(!Id.IsValid()||Runs.Contains(Id))return false;Runs.Add(Id);}
        for(int64 Value:State.ActiveRun.Values)if(Value<0||Value>1000000000000LL)return false;
        if(State.ActiveRun.Values.Num()>static_cast<int32>(ERogueQuestMetric::Count))return false;
        if(State.ActiveRun.RunId.IsValid())
        {
            bool Known=false;for(int32 Index=1;Index<5;++Index)Known|=State.ActiveRun.CharacterId==CategoryCharacter(Index);
            if(State.ActiveRun.MapId!=TEXT("ShoresOfStyx")||!Known||(State.ActiveRun.bFinished&&!Runs.Contains(State.ActiveRun.RunId)))return false;
        }
        else if(!State.ActiveRun.Values.IsEmpty()||!State.ActiveRun.MapId.IsNone()||!State.ActiveRun.CharacterId.IsNone()||State.ActiveRun.bFinished)return false;
        TSet<FName> Delivered;for(FName Id:State.DeliveredAchievements)
        {
            const auto* D=Catalog().FindByPredicate([Id](const auto& Q){return Q.AchievementId==Id;});
            if(!D||Delivered.Contains(Id)||!State.Progress.ContainsByPredicate([D](const auto& P){return P.Id==D->Id&&P.bCompleted;}))return false;Delivered.Add(Id);
        }
        return true;
    }
    bool IsRevealed(const FRogueQuestSaveData& State,FName Id)
    {
        const auto* D=Find(Id);if(!D)return false;if(D->bInitiallyRevealed)return true;
        for(const auto& P:State.Progress)if(P.bCompleted)
        {
            const auto* Done=Find(P.Id);if(P.Id==Id||(Done&&Done->DiscoveryLinks.Contains(Id))||D->DiscoveryLinks.Contains(P.Id))return true;
        }
        return false;
    }
    FRogueQuestPresentation Present(const FRogueQuestSaveData& State,FName Id)
    {
        FRogueQuestPresentation View;const auto* D=Find(Id);if(!D)return View;View.Id=Id;View.Grid=D->Grid;
        View.bRevealed=IsRevealed(State,Id);if(!View.bRevealed){View.Title=TEXT("Undiscovered");return View;}
        View.Title=D->Title;View.Description=D->Description;View.Story=D->Story;View.Icon=D->Icon;View.Target=D->Target;View.ObolReward=D->ObolReward;View.bCumulative=D->Scope==ERogueQuestScope::Cumulative;
        if(const auto* P=State.Progress.FindByPredicate([Id](const auto& Entry){return Entry.Id==Id;})){View.Progress=P->Progress;View.bCompleted=P->bCompleted;}
        return View;
    }
    bool ApplySnapshot(FRogueQuestSaveData& State,const FRogueQuestRunSnapshot& Snapshot,TArray<FName>& Completed,int32& Reward)
    {
        Completed.Reset();Reward=0;if(!Snapshot.RunId.IsValid()||Snapshot.MapId!=TEXT("ShoresOfStyx")||Snapshot.CharacterId.IsNone()||!IsValidState(State))return false;
        if(Snapshot.Values.Num()>static_cast<int32>(ERogueQuestMetric::Count))return false;
        for(int64 Value:Snapshot.Values)if(Value<0||Value>1000000000000LL)return false;
        bool KnownCharacter=false;for(int32 Index=1;Index<5;++Index)KnownCharacter|=Snapshot.CharacterId==CategoryCharacter(Index);if(!KnownCharacter)return false;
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
            const int64 Value=Snapshot.Get(D.Metric),Before=State.ActiveRun.Get(D.Metric);
            const int64 Next=FMath::Min(D.Target,D.Scope==ERogueQuestScope::Cumulative?Previous+FMath::Max<int64>(0,Value-Before):FMath::Max(Previous,Value));
            if(Next<=Previous)continue;
            if(!P){P=&State.Progress.AddDefaulted_GetRef();P->Id=D.Id;}
            P->Progress=Next;Changed=true;
            if(Next>=D.Target){P->bCompleted=P->bRewarded=true;Completed.Add(D.Id);Reward+=D.ObolReward;}
        }
        for(int32 Index=0;Index<static_cast<int32>(ERogueQuestMetric::Count);++Index)
        {
            const auto Metric=static_cast<ERogueQuestMetric>(Index);const int64 Value=FMath::Max(Snapshot.Get(Metric),State.ActiveRun.Get(Metric));
            Changed|=Value!=State.ActiveRun.Get(Metric);State.ActiveRun.Set(Metric,Value);
        }
        if(Snapshot.bFinished){State.ActiveRun.bFinished=true;State.RecordedRuns.AddUnique(Snapshot.RunId);Changed=true;}
        return Changed;
    }
    TArray<FName> PendingAchievements(const FRogueQuestSaveData& State)
    {
        TArray<FName> Result;for(const auto& P:State.Progress)if(P.bCompleted)
            if(const auto* D=Find(P.Id);D&&!State.DeliveredAchievements.Contains(D->AchievementId))Result.Add(D->AchievementId);
        return Result;
    }
}
