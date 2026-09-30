#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueUndertowRingVisualAudit.generated.h"

class ARogueGameMode;
class ARogueEnemy;
UCLASS()
class PROJECTROGUE_API URogueUndertowRingVisualAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueUndertowRingVisualAudit,STATGROUP_Tickables);}
private:
    double Started=0,PreparedAt=0;
    int32 Scene=0,Failures=0;
    bool bPrepared=false,bShot=false,bFinished=false,bMovingReview=false;
    float WalkedDistance=0.f;
    FString Folder;
    FVector Origin=FVector::ZeroVector,ReviewStart=FVector::ZeroVector;
    TArray<FString> Checks,Shots,Diagnostics;
    TArray<TWeakObjectPtr<ARogueEnemy>> Ring;
    TArray<float> InitialRingDistances;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* G);
    void Freeze();
    void SimulateRing(ARogueGameMode* G,float Seconds,bool MovePlayer=false);
    void Finish();
};
