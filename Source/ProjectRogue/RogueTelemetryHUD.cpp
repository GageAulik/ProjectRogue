#include "RogueHUD.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/GameInstance.h"

void ARogueHUD::DrawTelemetrySettings()
{
    const FLinearColor Ivory(.93f,.88f,.77f,1),Muted(.67f,.69f,.65f,1);
    auto* Instance=GetGameInstance();
    auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    const bool Enabled=Telemetry&&Telemetry->IsSharingEnabled();
    Panel(150,190,1140,628,true);
    Art(TEXT("MenuOptions"),175,208,82,82);
    Label(TEXT("Playtest data"),278,219,24,Ivory,904,false,45,true);
    Label(TEXT("Help us balance Chronicles of Styx."),280,262,14,Muted,887,false,38);
    Button(TEXT("TogglePlaytestData"),Enabled?TEXT("SHARE REPORTS: ON"):TEXT("SHARE REPORTS: OFF"),185,325,440,48,Telemetry!=nullptr,Enabled);
    Label(Telemetry?Telemetry->GetStatusText():TEXT("Reporting is unavailable."),185,394,15,Ivory,1040,false,58);
    Label(TEXT("When enabled before a run, a report is sent after defeat or victory."),185,475,15,Ivory,1040,false,58);
    Label(TEXT("Reports include your build, upgrades, combat results and their timing."),185,543,14,Muted,1040,false,54);
    Label(TEXT("A random installation ID, operating system, CPU, graphics card and memory identify the computer used."),185,604,14,Muted,1040,false,70);
    Label(TEXT("Reports go to the developer's Supabase database and Google balance spreadsheet. Offline reports retry later. Turning sharing off removes unsent uploads."),185,682,13,Muted,1040,false,72);
    Button(TEXT("BackPlaytestData"),TEXT("BACK TO OPTIONS"),185,773,330,36);
}
