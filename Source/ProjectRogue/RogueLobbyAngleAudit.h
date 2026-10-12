#pragma once

#include "CoreMinimal.h"

class ARogueGameMode;
class ARoguePlayerController;
class FJsonObject;
class UWorld;

/** Explicit audit evidence; these helpers never alter the production camera. */
namespace RogueLobbyAngleAudit
{
TSharedRef<FJsonObject> Measure(ARogueGameMode* Game,ARoguePlayerController* Controller,bool& bPassed);
bool IsDiagnosticRequested();
bool DrawDiagnostic(ARogueGameMode* Game,ARoguePlayerController* Controller);
void ClearDiagnostic(UWorld* World);
}
