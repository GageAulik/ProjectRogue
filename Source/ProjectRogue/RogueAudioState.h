#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RogueAudioState.generated.h"
class USoundBase;
class USoundWaveProcedural;
class UAudioComponent;

/** Strong per-game-instance ownership; no static strong UObject cache. */
UCLASS()
class PROJECTROGUE_API URogueAudioState : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Samples;
    UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Voices;
    UPROPERTY() TArray<TObjectPtr<USoundWaveProcedural>> ProceduralWaves;
};
