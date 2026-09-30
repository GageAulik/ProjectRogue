#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueShieldPincerVisualAudit.generated.h"
class ARogueGameMode;
class ARogueEnemy;
class ARogueArena;
class URogueProgression;

/** Explicit unattended captures, with a disposable profile and bounded simulation. */
UCLASS()
class PROJECTROGUE_API URogueShieldPincerVisualAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueShieldPincerVisualAudit,STATGROUP_Tickables);}
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    TWeakObjectPtr<ARogueArena> Arena;
    TArray<TWeakObjectPtr<ARogueEnemy>> Members;
    TArray<FString> Checks,Shots,Diagnostics;
    TArray<double> TickMilliseconds;
    FVector Origin=FVector::ZeroVector;
    FString Folder;
    int32 Scene=0,Failures=0;
    double Started=0,PreparedAt=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    float GameplayWidth=1500.f,Age=0.f;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* Game);
    void Freeze();
    void Advance(ARogueGameMode* Game,float Seconds);
    void Finish();
};
