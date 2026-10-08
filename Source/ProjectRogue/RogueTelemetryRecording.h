#pragma once

#include "CoreMinimal.h"
#include "RogueDamage.h"

class FJsonObject;

/** Bounded, run-local values. No clocks, random streams, disk or network access. */
struct PROJECTROGUE_API FRogueTelemetryRecording
{
    static constexpr int32 MaxEvents = 1024;
    static constexpr int32 MaxWindows = 2048;
    static constexpr int32 MaxActiveSources = 128;
    static constexpr int32 MaxEventDataCharacters = 128 * 1024;
    static constexpr float WindowSeconds = 15.f;

    void Reset();
    void Event(float Time, FName Kind, const TSharedRef<FJsonObject>& Data);
    void Damage(float Time, FName SourceId, double Life, ERogueDamageType Type,
        ERogueDamageDelivery Delivery, FName TargetCategory = NAME_None,
        float Shield = -1.f, float Overkill = -1.f, int32 Critical = -1);
    void CloseWindows(float Time, bool bBuildChanged = false);
    void WriteJson(FJsonObject& Root) const;

private:
    struct FEvent
    {
        int32 Sequence = 0;
        float Time = 0.f;
        FName Kind;
        FString Data;
    };
    struct FWindow
    {
        int32 Sequence = 0, Revision = 0, Hits = 0, CriticalHits = 0;
        float Start = 0.f, End = 0.f;
        FName SourceId;
        double Life = 0., Shield = 0., Overkill = 0.;
        bool bShieldKnown = true, bOverkillKnown = true, bCriticalKnown = true;
        TMap<ERogueDamageType, double> ByType;
        TMap<ERogueDamageDelivery, double> ByDelivery;
        TMap<FName, double> ByTarget;
    };
    TArray<FEvent> Events;
    TArray<FWindow> Windows;
    TMap<FName, FWindow> Active;
    int32 NextEvent = 1, NextWindow = 1, Revision = 0, EventCharacters = 0;
    int64 DroppedEvents = 0, DroppedWindows = 0, DroppedImpacts = 0;
    float SegmentStart = 0.f;
    void StoreWindow(FWindow&& Window);
};
