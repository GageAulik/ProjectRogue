#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueAudioValidationSubsystem.generated.h"
class URogueProgression;

/** Opt-in real-device cue audit. Never creates a persistent player profile. */
UCLASS()
class PROJECTROGUE_API URogueAudioValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueAudioValidation,STATGROUP_Tickables);}
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    TArray<FName> Playlist;
    TArray<FString> Checks,Shots;
    TMap<FString,FDateTime> ShotRequestedUtc;
    TArray<TWeakObjectPtr<UObject>> RetiredAudioObjects;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    FString Folder;
    FDateTime StartedUtc;
    double Began=0,StageAt=0;
    int32 Stage=0,NextCue=0,Failures=0;
    uint64 StressStarts=0,StressFallbacks=0;
    bool bFinished=false;
    void Check(bool Result,const FString& Description);
    void ProtectFiles();
    void Shot(const FString& Name);
    void Finish();
};
