#pragma once
#include "CoreMinimal.h"

// One appendable presentation catalog; gameplay unlocks remain in Progression.
namespace RogueDestinationLayout
{
struct FDestination { FName Id; FName Art; const TCHAR* Name; const TCHAR* Requirement; };
inline const TArray<FDestination>& Catalog()
{
    static const TArray<FDestination> Entries={
        {TEXT("ShoresOfStyx"),TEXT("DestinationShores"),TEXT("Shores of Styx"),TEXT("")},
        {TEXT("AshenDunes"),TEXT("DestinationDunes"),TEXT("Ashen Dunes"),TEXT("Defeat the Stygian Warden to enter.")},
        {TEXT("MourningCauseway"),TEXT("DestinationCauseway"),TEXT("The Mourning Causeway"),TEXT("Defeat Talos to enter.")}
    };
    return Entries;
}
inline int32 Index(FName Id)
{return FMath::Max(0,Catalog().IndexOfByPredicate([Id](const FDestination& D){return D.Id==Id;}));}
inline int32 Step(int32 Current,int32 Direction)
{const int32 Count=Catalog().Num();return Count>0?((Current+(Direction<0?-1:1))%Count+Count)%Count:0;}
}
