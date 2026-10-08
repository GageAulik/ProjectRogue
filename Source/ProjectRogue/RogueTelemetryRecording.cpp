#include "RogueTelemetryRecording.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
FString DeliveryId(ERogueDamageDelivery Tag)
{
    switch (Tag)
    {
    case ERogueDamageDelivery::Melee: return TEXT("melee");
    case ERogueDamageDelivery::Projectile: return TEXT("projectile");
    case ERogueDamageDelivery::Area: return TEXT("area");
    case ERogueDamageDelivery::Summon: return TEXT("summon");
    case ERogueDamageDelivery::Weapon: return TEXT("weapon");
    default: return TEXT("damage_over_time");
    }
}
}

void FRogueTelemetryRecording::Reset() { *this = FRogueTelemetryRecording(); }

void FRogueTelemetryRecording::Event(float Time, FName Kind, const TSharedRef<FJsonObject>& Data)
{
    if (!FMath::IsFinite(Time) || Time < 0.f || Kind.IsNone()) return;
    const int32 Sequence = NextEvent++;
    const bool bSample = Kind == TEXT("incoming_damage") || Kind == TEXT("stats_snapshot");
    if (Events.Num() >= (bSample ? MaxEvents - 128 : MaxEvents)) { ++DroppedEvents; return; }
    FString Encoded;
    const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Encoded);
    if (!FJsonSerializer::Serialize(Data, Writer) || Encoded.Len() > 4096 ||
        EventCharacters + Encoded.Len() > (bSample ? MaxEventDataCharacters - 32 * 1024 : MaxEventDataCharacters))
    { ++DroppedEvents; return; }
    EventCharacters += Encoded.Len();
    FEvent& Added = Events.AddDefaulted_GetRef();
    Added.Sequence = Sequence; Added.Time = Time; Added.Kind = Kind; Added.Data = MoveTemp(Encoded);
}

void FRogueTelemetryRecording::StoreWindow(FWindow&& Window)
{
    if (Windows.Num() >= MaxWindows) { ++DroppedWindows; return; }
    Window.Sequence = NextWindow++;
    Windows.Add(MoveTemp(Window));
}

void FRogueTelemetryRecording::CloseWindows(float Time, bool bBuildChanged)
{
    if (!FMath::IsFinite(Time) || Time < 0.f) return;
    TArray<FName> Keys; Active.GetKeys(Keys);
    Keys.Sort(FNameLexicalLess());
    for (FName Key : Keys)
    {
        FWindow Window = MoveTemp(Active.FindChecked(Key));
        Window.End = FMath::Max(Window.Start, FMath::Min(Time, Window.End));
        StoreWindow(MoveTemp(Window));
    }
    Active.Reset();
    if (bBuildChanged) { ++Revision; SegmentStart = Time; }
}

void FRogueTelemetryRecording::Damage(float Time, FName SourceId, double Life, ERogueDamageType Type,
    ERogueDamageDelivery Delivery, FName TargetCategory, float Shield, float Overkill, int32 Critical)
{
    if (!FMath::IsFinite(Time) || Time < 0.f || !FMath::IsFinite(Life) || Life < 0.f ||
        !FMath::IsFinite(Shield) || !FMath::IsFinite(Overkill) || (Life <= 0.f && Shield <= 0.f && Overkill <= 0.f)) return;
    if (SourceId.IsNone()) SourceId = TEXT("Effect.Unattributed");
    const float BucketStart = FMath::FloorToFloat(Time / WindowSeconds) * WindowSeconds;
    FWindow* Window = Active.Find(SourceId);
    if (Window && Time >= Window->End)
    {
        StoreWindow(MoveTemp(*Window)); Active.Remove(SourceId); Window = nullptr;
    }
    if (!Window)
    {
        if (Active.Num() >= MaxActiveSources) { ++DroppedImpacts; return; }
        Window = &Active.Add(SourceId);
        Window->SourceId = SourceId; Window->Revision = Revision;
        Window->Start = FMath::Max(BucketStart, SegmentStart); Window->End = BucketStart + WindowSeconds;
    }
    Window->Life += Life; ++Window->Hits;
    Window->bShieldKnown &= Shield >= 0.f; Window->bOverkillKnown &= Overkill >= 0.f; Window->bCriticalKnown &= Critical >= 0;
    Window->Shield += FMath::Max(0.f, Shield); Window->Overkill += FMath::Max(0.f, Overkill);
    Window->CriticalHits += Critical > 0 ? 1 : 0;
    Window->ByType.FindOrAdd(Type) += Life;
    Window->ByTarget.FindOrAdd(TargetCategory.IsNone() ? FName(TEXT("unknown")) : TargetCategory) += Life;
    for (auto Tag : {ERogueDamageDelivery::Melee, ERogueDamageDelivery::Projectile, ERogueDamageDelivery::Area,
        ERogueDamageDelivery::Summon, ERogueDamageDelivery::Weapon, ERogueDamageDelivery::DamageOverTime})
        if (EnumHasAnyFlags(Delivery, Tag)) Window->ByDelivery.FindOrAdd(Tag) += Life;
}

void FRogueTelemetryRecording::WriteJson(FJsonObject& Root) const
{
    TArray<TSharedPtr<FJsonValue>> EventValues;
    for (const FEvent& Entry : Events)
    {
        const auto Row = MakeShared<FJsonObject>(); TSharedPtr<FJsonObject> Data;
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Entry.Data), Data);
        Row->SetNumberField(TEXT("seq"), Entry.Sequence); Row->SetNumberField(TEXT("time_seconds"), Entry.Time);
        Row->SetStringField(TEXT("kind"), Entry.Kind.ToString());
        Row->SetObjectField(TEXT("data"), Data.IsValid() ? Data : MakeShared<FJsonObject>());
        EventValues.Add(MakeShared<FJsonValueObject>(Row));
    }
    Root.SetArrayField(TEXT("events"), EventValues);
    TArray<TSharedPtr<FJsonValue>> WindowValues;
    for (const FWindow& Entry : Windows)
    {
        const auto Row = MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("seq"), Entry.Sequence); Row->SetNumberField(TEXT("build_revision"), Entry.Revision);
        Row->SetNumberField(TEXT("start_seconds"), Entry.Start); Row->SetNumberField(TEXT("end_seconds"), Entry.End);
        Row->SetStringField(TEXT("source_id"), Entry.SourceId.ToString());
        Row->SetNumberField(TEXT("damage"), Entry.Life); Row->SetNumberField(TEXT("hits"), Entry.Hits);
        if (Entry.bShieldKnown) Row->SetNumberField(TEXT("shield_damage"), Entry.Shield); else Row->SetField(TEXT("shield_damage"), MakeShared<FJsonValueNull>());
        if (Entry.bOverkillKnown) Row->SetNumberField(TEXT("overkill"), Entry.Overkill); else Row->SetField(TEXT("overkill"), MakeShared<FJsonValueNull>());
        if (Entry.bCriticalKnown) Row->SetNumberField(TEXT("critical_hits"), Entry.CriticalHits); else Row->SetField(TEXT("critical_hits"), MakeShared<FJsonValueNull>());
        Row->SetField(TEXT("casts"), MakeShared<FJsonValueNull>()); Row->SetField(TEXT("active_seconds"), MakeShared<FJsonValueNull>());
        const auto Types = MakeShared<FJsonObject>();
        for (const auto& Pair : Entry.ByType) Types->SetNumberField(RogueDamage::TypeName(Pair.Key).ToLower(), Pair.Value);
        Row->SetObjectField(TEXT("damage_by_type"), Types);
        const auto Deliveries = MakeShared<FJsonObject>();
        for (const auto& Pair : Entry.ByDelivery) Deliveries->SetNumberField(DeliveryId(Pair.Key), Pair.Value);
        Row->SetObjectField(TEXT("damage_by_delivery"), Deliveries);
        const auto Targets = MakeShared<FJsonObject>();
        for (const auto& Pair : Entry.ByTarget) Targets->SetNumberField(Pair.Key.ToString(), Pair.Value);
        Row->SetObjectField(TEXT("damage_by_target"), Targets);
        WindowValues.Add(MakeShared<FJsonValueObject>(Row));
    }
    Root.SetArrayField(TEXT("combat_windows"), WindowValues);
    const auto Capture = MakeShared<FJsonObject>();
    Capture->SetNumberField(TEXT("window_seconds"), WindowSeconds);
    Capture->SetNumberField(TEXT("event_limit"), MaxEvents); Capture->SetNumberField(TEXT("window_limit"), MaxWindows);
    Capture->SetNumberField(TEXT("dropped_events"), DroppedEvents); Capture->SetNumberField(TEXT("dropped_windows"), DroppedWindows);
    Capture->SetNumberField(TEXT("dropped_impacts"), DroppedImpacts);
    Capture->SetBoolField(TEXT("truncated"), DroppedEvents > 0 || DroppedWindows > 0 || DroppedImpacts > 0);
    TArray<TSharedPtr<FJsonValue>> Missing;
    for (const TCHAR* Name : {TEXT("casts"), TEXT("active_seconds"), TEXT("target_uptime"), TEXT("positions"), TEXT("status_uptime")})
        Missing.Add(MakeShared<FJsonValueString>(Name));
    Capture->SetArrayField(TEXT("missing_measurements"), Missing);
    Capture->SetStringField(TEXT("hit_semantics"), TEXT("Resolved damage contributions; split attribution may count one contact for two sources. Hits are not casts."));
    Capture->SetStringField(TEXT("stat_sample_semantics"), TEXT("Effective combat stats at the first damage contribution in each 15-second bucket and after committed build changes; samples do not measure buff uptime."));
    Root.SetObjectField(TEXT("capture"), Capture);
}
