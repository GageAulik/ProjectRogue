#pragma once

#include "CoreMinimal.h"
#include "RogueTypes.h"
#include "RogueDamage.h"

class ARogueEnemy;
class ARogueGameMode;

/** Stable row-major atlas/catalog metadata. Character is a theme, not a new equip restriction. */
namespace RogueScarcityItems
{
    struct FDefinition
    {
        FName Id, CharacterId, BaseId;
        const TCHAR* Name;
        ERogueRarity Rarity;
        const TCHAR* Description;
    };
    PROJECTROGUE_API const TArray<FDefinition>& Catalog();
    PROJECTROGUE_API int32 ArtIndex(FName Id);
}

/** Run-local equipment triggers. Effect packets cannot trigger another item or weapon proc. */
struct PROJECTROGUE_API FRogueScarcityItemState
{
    void Reset();
    void Refresh(const ARogueGameMode* Mode);
    void OnHurt(float Time) { LastHurt=Time; ++HurtSerial; }
    void OnDodge(float Time) { LastDodge=Time; ++DodgeSerial; }
    void Tick(ARogueGameMode* Mode);
    void ModifyHit(ARogueGameMode* Mode, ARogueEnemy* Enemy, FRogueDamageHit& Hit);
    void AfterHit(ARogueGameMode* Mode, ARogueEnemy* Enemy, const FRogueDamageHit& Hit,
        double LifeBefore, float ShieldBefore, bool bWasBleeding, bool bWasBurning);
    int32 PendingCount() const { return Pending.Num(); }
    bool Has(FName Id) const;
private:
    struct FPending
    {
        TWeakObjectPtr<ARogueEnemy> Target;
        FName Id;
        float Due=0.f, Damage=0.f;
        ERogueDamageType Type=ERogueDamageType::Physical;
    };
    uint32 Mask=0;
    float LastHurt=-100.f,LastDodge=-100.f;
    int32 HurtSerial=0,DodgeSerial=0,HandledHurt=0,ConsumedOathHurt=0,ConsumedDodge=0;
    float Cooldowns[16]={};
    TWeakObjectPtr<ARogueEnemy> Quarry,PackTarget;
    float QuarryUntil=0.f,PackUntil=0.f;
    TArray<FPending> Pending;
    bool Ready(int32 Index,float Time,float Cooldown);
    void Echo(ARogueGameMode* Mode,ARogueEnemy* Enemy,FName Id,float Damage,ERogueDamageType Type,float Delay=0.f);
};
