#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueTypes.h"
#include "RogueSanctuaryAuditSubsystem.generated.h"

class ARogueEnemy;
class ARogueWarningSigil;

UCLASS()
class PROJECTROGUE_API URogueSanctuaryAuditSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueSanctuaryAudit,STATGROUP_Tickables); }
private:
    bool Ready=false,Finished=false,Shot=false;
    int32 Stage=0,Failures=0,LockedPower=INDEX_NONE,LockedRank=0;
    int32 DifficultyStep=0,DifficultyAuditObols=0;
    int32 TelegraphCase=0,TelegraphSample=0;
    float TelegraphDuration=0.f;
    TWeakObjectPtr<ARogueEnemy> TelegraphCaster;
    TArray<TWeakObjectPtr<ARogueWarningSigil>> TelegraphWarnings;
    ERogueRarity LockedRarity=ERogueRarity::Common;
    FName ActiveCharacter,OtherCharacter,BanishedPower;
    float Elapsed=0,StageTime=0;
    double WallStarted=0;
    FString OutputFolder;
    TArray<FString> Checks,Shots,ProtectedRoots;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Name);
    void Next(int32 NewStage);
    void Screenshot(const FString& Name);
    void ProtectPlayerFiles();
    bool BeginTelegraphCapture();
    void AdvanceTelegraphCapture();
    void ClearTelegraphCapture();
    void Finish();
};
