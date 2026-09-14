#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueTypes.h"
#include "InputCoreTypes.h"
#include "RogueGearValidationSubsystem.generated.h"

class ARogueGameMode;
class ARogueHUD;
class URogueProgression;

/** Opt-in native rendered equipment audit; never loads or writes ordinary profiles. */
UCLASS()
class PROJECTROGUE_API URogueGearValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueGearValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    int32 Stage=0,Failures=0,Character=0,SlotCursor=0,TooltipPass=0,SalvageStep=0;
    int32 BeforeObols=0,BeforeCount=0,ExpectedCost=0;
    uint64 PreparedFrame=0;
    float Elapsed=0,StageTime=0,InterfaceScale=1.f,ShotHoldUntil=0;
    double WallStart=0;
    bool bFinished=false,bStageInputReady=false;
    FDateTime StartedUtc;
    FString OutputFolder,BeforeState,ActiveStats;
    FGuid FocusItem,SecondRing,ThirdRing,Transaction;
    FRogueAffixRoll ExpectedRoll;
    TArray<FString> Checks,Shots;
    TMap<FString,int32> CheckIndices;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Name);
    void Advance();
    bool Settled() const;
    bool Shot(const FString& Name);
    void ProtectPlayerFiles();
    void SeedProfile(ARogueGameMode* Game,ARogueHUD* HUD);
    FString Fingerprint() const;
    FGuid Item(ARogueHUD* HUD,FName BaseOrNamed) const;
    bool PointAt(ARogueHUD* HUD,FVector2D Logical);
    bool Click(ARogueHUD* HUD,FName HitName);
    bool ClickItem(ARogueHUD* HUD,FGuid ItemId,int32 Slot=INDEX_NONE);
    bool Drag(ARogueHUD* HUD,FGuid ItemId,int32 FromSlot,FVector2D Destination);
    bool Press(ARogueHUD* HUD,FKey Key);
    bool HoverItem(ARogueHUD* HUD,FGuid ItemId,int32 Slot=INDEX_NONE);
    void CheckTooltip(ARogueHUD* HUD,const FString& Name);
    void Finish();
};
