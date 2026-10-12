#pragma once

#if WITH_DEV_AUTOMATION_TESTS
#include "RogueLobbyProp.h"
#include "RogueLobbyLayout.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"

namespace RogueLobbyTestFixture
{
struct FPlacedProp
{
    TWeakObjectPtr<ARogueLobbyProp> Actor;
    FTransform SavedTransform;
};

/** Instantiate saved actor settings in an isolated authority world. Never play or save the source map. */
inline bool CloneSavedProps(UWorld* Target,TArray<FPlacedProp>& Out,FString& Error)
{
    Out.Reset();
    auto* Source=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/LobbyRestart.LobbyRestart"));
    if(!Target||!Source||!Source->PersistentLevel)
    {Error=TEXT("The saved LobbyRestart level is unavailable");return false;}
    TMap<const ARogueLobbyProp*,ARogueLobbyProp*> Copies;
    TSet<FName> Layers;TMap<FName,int32> Services;
    for(AActor* Actor:Source->PersistentLevel->Actors)
    {
        auto* Template=Cast<ARogueLobbyProp>(Actor);
        if(!Template||Template->LayerId==TEXT("PlayerReference"))continue;
        if(Template->LayerId.IsNone()||Layers.Contains(Template->LayerId))
        {Error=TEXT("The saved lobby contains duplicate or unnamed prop layers");return false;}
        Layers.Add(Template->LayerId);
        FActorSpawnParameters Parameters;
        Parameters.ObjectFlags|=RF_Transient;
        Parameters.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FTransform Saved=Template->GetActorTransform();
        auto* Copy=Target->SpawnActor<ARogueLobbyProp>(Template->GetClass(),Saved,Parameters);
        if(!Copy){Error=TEXT("Could not instantiate a saved authored prop");return false;}
        // Copy authored values, not component references or live MIDs from the
        // source editor world. The real class constructs its own components.
        Copy->LayerId=Template->LayerId;Copy->ServiceId=Template->ServiceId;
        Copy->Material=Template->Material;Copy->NativeSize=Template->NativeSize;Copy->Pivot=Template->Pivot;
        Copy->bBackground=Template->bBackground;Copy->bGoldenLight=Template->bGoldenLight;
        Copy->bVisibleInLobby=Template->bVisibleInLobby;Copy->bInteractionOwner=Template->bInteractionOwner;
        Copy->InteractionOffset=Template->InteractionOffset;Copy->PromptHeight=Template->PromptHeight;
        Copy->BlockerRadius=Template->BlockerRadius;Copy->BlockerOffset=Template->BlockerOffset;
        Copy->ContactPolygons=Template->ContactPolygons;
        Copy->RefreshArt();
        if(!Copy->Body||!Copy->Body->IsRegistered()||!Copy->Body->GetStaticMesh()||!Copy->Body->GetMaterial(0)||
            !Copy->GetActorTransform().Equals(Saved,.001))
        {Error=TEXT("Saved authored prop failed registration or changed its transform: ")+Template->LayerId.ToString();return false;}
        if(Copy->bInteractionOwner&&!Copy->ServiceId.IsNone())++Services.FindOrAdd(Copy->ServiceId);
        Copies.Add(Template,Copy);Out.Add({Copy,Saved});
    }
    for(const auto& Pair:Copies)
        if(const auto* Parent=Cast<ARogueLobbyProp>(Pair.Key->GetAttachParentActor()))
            if(auto* const* ParentCopy=Copies.Find(Parent))
                Pair.Value->AttachToActor(*ParentCopy,FAttachmentTransformRules::KeepWorldTransform);
    if(Out.Num()!=11)
    {Error=FString::Printf(TEXT("Saved lobby has %d runtime props instead of 11"),Out.Num());return false;}
    for(int32 Index=0;Index<RogueLobbyLayout::StationCount;++Index)
        if(Services.FindRef(FName(RogueLobbyLayout::Stations()[Index].Id))!=1)
        {Error=TEXT("Saved lobby does not have a unique actor for each stable service");return false;}
    Error.Reset();return true;
}
}
#endif
