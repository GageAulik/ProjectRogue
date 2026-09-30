#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueScarcityVisualAudit.generated.h"
class ARogueGameMode;
class ARogueHUD;
class ARogueArena;

UCLASS()
class PROJECTROGUE_API URogueScarcityVisualAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueScarcityVisualAudit,STATGROUP_Tickables);}
    bool WantsArtComparison() const {return Scene==0&&bPrepared&&!bFinished;}
private:
    double Started=0,PreparedAt=0;
    int32 Scene=0,Failures=0,Width=0,Height=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    bool bPointerSet=false;
    FGuid CollectionItem,EquippedItem,ForgeItem;
    FString Folder;
    TWeakObjectPtr<ARogueArena> Arena;
    TArray<FString> Checks,Shots;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
