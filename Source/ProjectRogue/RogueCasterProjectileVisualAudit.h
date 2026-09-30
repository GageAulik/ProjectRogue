#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueCasterProjectileVisualAudit.generated.h"
class ARogueGameMode;
UCLASS()
class PROJECTROGUE_API URogueCasterProjectileVisualAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueCasterProjectileVisualAudit,STATGROUP_Tickables);}
private:
    double Started=0,PreparedAt=0;
    int32 Scene=0,Failures=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    FString Folder;
    FVector Origin=FVector::ZeroVector;
    TArray<FString> Checks,Shots;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* G);
    void Finish();
};
