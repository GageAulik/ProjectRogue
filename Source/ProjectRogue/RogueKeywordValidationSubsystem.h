#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueKeywordValidationSubsystem.generated.h"

class ARogueHUD;
class URogueProgression;

/** Explicit opt-in rendered keyword audit. All progression is in memory. */
UCLASS()
class PROJECTROGUE_API URogueKeywordValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueKeywordValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    int32 Stage=0,Failures=0;
    uint64 StageFrame=0;
    double WallStart=0;
    float Elapsed=0,StageTime=0,ShotHold=0,InterfaceScale=1.f;
    bool bFinished=false;
    FString Folder,BeforeState;
    FDateTime StartedUtc;
    FGuid Sword,Bond;
    FBox2D HeldBounds=FBox2D(ForceInit);
    TArray<FString> Checks,Shots;
    TMap<FString,int32> CheckIndices;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Name);
    void Advance();
    void ProtectFiles();
    bool Point(ARogueHUD* HUD,FVector2D Logical);
    bool Hover(ARogueHUD* HUD,FGuid ItemId);
    bool ClickTerm(ARogueHUD* HUD,FName KeywordId);
    void Release(ARogueHUD* HUD);
    bool Shot(ARogueHUD* HUD,const FString& Name);
    void CheckHeld(ARogueHUD* HUD,const FString& Label);
    FString Fingerprint() const;
    void Finish();
};
