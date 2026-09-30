#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueExpedition.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RogueWarningSigil.h"
#include "RogueAudio.h"
#include "RogueVFX.h"
#include "EngineUtils.h"

int32 ARogueGameMode::InvokeOdynLightning()
{
    if (Phase!=ERoguePhase::Playing || bInSanctuary || bVictoryPending || bResolvingOdynLightning) return 0;
    // Snapshot actual actors, including offscreen/trial hostiles that are not in
    // the targeting registry. A new spawn after this instant is not a target.
    TArray<TWeakObjectPtr<ARogueEnemy>> Targets;
    for (TActorIterator<ARogueEnemy> It(GetWorld());It;++It)
        if (!It->bDead && !It->IsActorBeingDestroyed()) Targets.Add(*It);
    Targets.StableSort([](const TWeakObjectPtr<ARogueEnemy>& A,const TWeakObjectPtr<ARogueEnemy>& B)
    { return A.IsValid() && B.IsValid() && (A->Kind!=5 && B->Kind==5); });
    bResolvingOdynLightning=true; DeferredVictoryExperienceIds.Reset();
    int32 VisibleBolts=0;
    for(const auto& Target:Targets)
        if(Target.IsValid()&&Hero&&Hero->IsPointInCombatView(Target->GetActorLocation(),0.f)&&VisibleBolts<16)
        { ARogueVFXSystem::OdynStrike(this,Target->GetActorLocation(),(VisibleBolts++%4)*.025f); }
    if(!VisibleBolts&&Hero) ARogueVFXSystem::OdynStrike(this,Hero->GetActorLocation());
    for (const auto& Target:Targets) if (Target.IsValid()) Target->CancelSpecialAttack();
    // All damaging ground hazards are committed enemy attacks. Their warning
    // actors are hostile-only; decorative and allied VFX are deliberately retained.
    for (TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It) It->Destroy();
    for (TActorIterator<ARogueProjectile> It(GetWorld());It;++It) if (It->IsHostileProjectile()) It->Destroy();
    for (TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It) It->Destroy();
    for (const auto& Target:Targets) if (Target.IsValid() && !Target->bDead) Target->DefeatByOdynLightning();
    int32 Defeated=0;
    for (const auto& Target:Targets) if (!Target.IsValid() || Target->bDead) ++Defeated;
    bResolvingOdynLightning=false;
    ++OdynLightningActivations; LastOdynDefeated=Defeated; OdynLightningFlashRemaining=.5f;
    FRogueAudio::Play(this,TEXT("Magnet"));
    Announce(FString::Printf(TEXT("ODYN'S LIGHTNING BOLT / %d foes struck down"),Defeated),3.f);
    // No boss can freeze rewards halfway through this snapshot, even if an
    // ordinary on-kill proc defeats it reentrantly before its own turn.
    if (!DeferredVictoryExperienceIds.IsEmpty())
    {
        const TArray<int64> Rewards=MoveTemp(DeferredVictoryExperienceIds);
        BeginVictoryCollection(Rewards[0]);
        for (int32 Index=1;Index<Rewards.Num();++Index)
        {
            VictoryExtraExperienceIds.Add(Rewards[Index]);
            if (Expedition) Expedition->AttractExperience(Rewards[Index]);
        }
    }
    return Defeated;
}
