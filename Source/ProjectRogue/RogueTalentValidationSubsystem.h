#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueTalentValidationSubsystem.generated.h"
class ARogueGameMode;
class ARogueHUD;
class URogueProgression;

/** Opt-in rendered rank allocation audit. Uses an isolated in-memory profile. */
UCLASS()
class PROJECTROGUE_API URogueTalentValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueTalentValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    int32 Stage=0, Character=0, Pass=0, Cursor=0, Substage=0, Failures=0, CenterCases=0;
    int32 Target=INDEX_NONE, GuardRank=0, GuardPoints=0, ArrowSource=INDEX_NONE, ArrowCases=0;
    float Elapsed=0, InterfaceScale=1.f, ShotHoldUntil=0;
    double WallStart=0;
    uint64 PreparedFrame=0;
    bool bFinished=false;
    FVector2D ExpectedCenter=FVector2D::ZeroVector;
    FString OutputFolder;
    FDateTime StartedUtc;
    TArray<int32> Nodes;
    TArray<FString> Checks,Shots;
    TSet<int32> CoveredNodes;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Name);
    bool Shot(const FString& Name);
    void ProtectPlayerFiles();
    bool BuyPath(int32 Index);
    void SetupCharacter(ARogueGameMode* Game,ARogueHUD* HUD);
    void PrepareNode(ARogueHUD* HUD,int32 Index,bool Fit);
    bool Dispatch(ARogueHUD* HUD,int32 Index,bool Release=true);
    void ScanNodes(ARogueHUD* HUD);
    void GuardChecks(ARogueGameMode* Game,ARogueHUD* HUD);
    void ArrowChecks(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
