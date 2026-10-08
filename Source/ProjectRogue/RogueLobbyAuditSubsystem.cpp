#include "RogueLobbyAuditSubsystem.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyPixelComponent.h"
#include "RoguePlayerController.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "MaterialShaderPrecompileMode.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#endif

namespace
{
constexpr float CaptureStep=1.f/15.f;
ERogueLobbyPixelTreatment TreatmentAt(int32 Index)
{ return Index==1?ERogueLobbyPixelTreatment::Subtle:Index==2?ERogueLobbyPixelTreatment::Coarse:ERogueLobbyPixelTreatment::Untreated; }
const TCHAR* ComparisonName(int32 View)
{ const TCHAR* Names[]={TEXT("Court"),TEXT("Campfire"),TEXT("Mirror"),TEXT("Pool")};return Names[FMath::Clamp(View,0,3)]; }
FVector ComparisonPosition(int32 View)
{ return View==1?RogueLobbyLayout::StationApproach(3):View==2?RogueLobbyLayout::StationApproach(8):View==3?RogueLobbyLayout::StationApproach(0):RogueLobbyLayout::Arrival(); }
void StepGame(ARogueGameMode* Game,float Seconds)
{
    // Production transitions deliberately clamp hitches to 0.1 seconds. Use
    // ordinary short steps rather than bypassing that safeguard in the audit.
    while(Seconds>0.f){const float Step=FMath::Min(Seconds,1.f/60.f);Game->Tick(Step);Seconds-=Step;}
}
TArray<TSharedPtr<FJsonValue>> Strings(const TArray<FString>& Values)
{ TArray<TSharedPtr<FJsonValue>> Out;for(const auto& Value:Values)Out.Add(MakeShared<FJsonValueString>(Value));return Out; }
TSharedRef<FJsonObject> Statistics(TArray<double> Values)
{
    auto Out=MakeShared<FJsonObject>();Out->SetNumberField(TEXT("samples"),Values.Num());
    if(Values.IsEmpty())return Out;
    Values.Sort();double Sum=0.;for(double Value:Values)Sum+=Value;
    Out->SetNumberField(TEXT("mean_ms"),Sum/Values.Num());
    Out->SetNumberField(TEXT("median_ms"),Values[Values.Num()/2]);
    Out->SetNumberField(TEXT("p95_ms"),Values[FMath::Min(Values.Num()-1,FMath::FloorToInt(Values.Num()*.95))]);
    return Out;
}
FIntPoint PngSize(const FString& Path)
{
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<24)return FIntPoint::ZeroValue;
    const uint8 Signature[]={137,80,78,71,13,10,26,10};for(int32 I=0;I<8;++I)if(Bytes[I]!=Signature[I])return FIntPoint::ZeroValue;
    const auto Read=[&](int32 I){return int32((uint32(Bytes[I])<<24)|(uint32(Bytes[I+1])<<16)|(uint32(Bytes[I+2])<<8)|uint32(Bytes[I+3]));};
    return {Read(16),Read(20)};
}
}

bool URogueLobbyAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{ return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyAudit")); }
bool URogueLobbyAuditSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
void URogueLobbyAuditSubsystem::Check(bool bPassed,const FString& Description)
{
    Checks.Add(FString(bPassed?TEXT("PASS "):TEXT("FAIL "))+Description);Failures+=bPassed?0:1;
    UE_LOG(LogTemp,Display,TEXT("ROGUE LOBBY AUDIT %s: %s"),bPassed?TEXT("PASS"):TEXT("FAIL"),*Description);
}

bool URogueLobbyAuditSubsystem::Capture(ARogueHUD* H,const FString& Relative,bool bMovie)
{
    // Pausing deliberately stops PlayerController's normal camera update. Keep
    // the cached POV and its post-process blendables current after audit-only
    // hero placement or treatment changes, without advancing camera motion.
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0);PC&&PC->PlayerCameraManager)
        PC->PlayerCameraManager->UpdateCamera(0.f);
    const FString Path=Folder/Relative;
    if(bPending)
    {
        if(IFileManager::Get().FileSize(*PendingPath)<=1024)return false;
        Check(PngSize(PendingPath)==FIntPoint(Width,Height),TEXT("Native viewport-size unretouched capture: ")+Relative);
        bPending=false;PendingPath.Reset();return true;
    }
    if(Settle++<3)return false;
    Settle=0;
    if(!bMovie)Check(H->GetTextOverflowCount()==0,TEXT("No interface text overflow: ")+Relative);
    Check(!IFileManager::Get().FileExists(*Path),TEXT("Fresh renderer evidence: ")+Relative);
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    if(!bMovie)Shots.Add(Relative);
    FScreenshotRequest::RequestScreenshot(Path,false,false,false,FIntRect(),true);
    PendingPath=Path;ShotAt=FPlatformTime::Seconds();bPending=true;return false;
}

bool URogueLobbyAuditSubsystem::Click(ARogueHUD* H,FName Id)
{
    const auto* Hit=H->GetHitBoxWithName(Id);
    if(!Hit){Check(false,TEXT("Rendered menu action exists: ")+Id.ToString());return false;}
    FVector2D Min(Width,Height),Max(-1,-1);
    for(int32 Y=4;Y<Height;Y+=8)for(int32 X=4;X<Width;X+=8)if(Hit->Contains({double(X),double(Y)}))
    { Min.X=FMath::Min(Min.X,double(X));Min.Y=FMath::Min(Min.Y,double(Y));Max.X=FMath::Max(Max.X,double(X));Max.Y=FMath::Max(Max.Y,double(Y)); }
    const FVector2D Center=(Min+Max)*.5;
    const auto* Actual=H->GetHitBoxAtCoordinates(Center,true);
    const bool bCorrect=Max.X>=0&&Actual&&Actual->GetName()==Id;
    const bool bSent=bCorrect&&H->UpdateAndDispatchHitBoxClickEvents(Center,IE_Pressed);
    H->UpdateAndDispatchHitBoxClickEvents(Center,IE_Released);
    Check(bCorrect&&bSent,TEXT("Real screen-coordinate menu activation: ")+Id.ToString());return bCorrect&&bSent;
}

void URogueLobbyAuditSubsystem::SetKeys(ARoguePlayerController* Controller,int32 Direction)
{
    if(!Controller||!Controller->PlayerInput)return;
    const FKey Keys[]={EKeys::D,EKeys::S,EKeys::A,EKeys::W};
    for(int32 I=0;I<4;++I)
    {
        const bool bHeld=I==Direction;
        Controller->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[I],bHeld?IE_Pressed:IE_Released,bHeld?1.f:0.f));
    }
    const TArray<UInputComponent*> Empty;Controller->PlayerInput->ProcessInputStack(Empty,CaptureStep,false);
}

void URogueLobbyAuditSubsystem::BeginWorldWarmup(ARoguePlayerController* Controller,int32 ReturnStage,int32 RequiredFrames)
{
    // Run real world/actor/lighting ticks at the prepared location. Lighting
    // selects sources from the real view and blends slots over 0.18 seconds.
    // Freeze only after those ordinary ticks, then leave the triplet unchanged.
    SetKeys(Controller,-1);
    if(Controller&&Controller->PlayerCameraManager)Controller->PlayerCameraManager->UpdateCamera(0.f);
    UGameplayStatics::SetGamePaused(this,false);
    WarmFrames=0;WarmRequiredFrames=RequiredFrames;WarmReturnStage=ReturnStage;Stage=-1;
}

void URogueLobbyAuditSubsystem::ProfileTick(ARoguePlayerController* Controller,URogueLobbyPixelComponent* Pixel)
{
    if(!bHardware)
    {
        Check(true,TEXT("Software or unidentified GPU is excluded from hardware performance claims"));
        Stage=99;return;
    }
    Pixel->SetTreatment(TreatmentAt(ProfileRound==3?0:ProfileRound));
    if(Controller->PlayerCameraManager)Controller->PlayerCameraManager->UpdateCamera(0.f);
    if(ProfileWarmFrames==0)
    {
        Controller->ConsoleCommand(TEXT("r.ProfileGPU.ShowUI 0"),true);
        Controller->ConsoleCommand(TEXT("profilegpu"),true);
        UE_LOG(LogTemp,Display,TEXT("ROGUE LOBBY GPU PROFILE ROUND %d %s; identical paused world and camera"),ProfileRound,RogueLobbyPixel::Name(Pixel->GetTreatment()));
    }
    ++ProfileWarmFrames;++ProfileFrames;
    uint64 Cycles=0;
    for(;;)
    {
        const auto Result=GPUHistory.PopFrameCycles(Cycles);
        if(Result==FRHIGPUFrameTimeHistory::EResult::Empty)break;
        if(Result==FRHIGPUFrameTimeHistory::EResult::Disjoint){++DisjointTimings;continue;}
        const double Milliseconds=FPlatformTime::ToMilliseconds64(Cycles);
        if(ProfileWarmFrames>120&&Milliseconds>0.&&Milliseconds<1000.)GPU[ProfileRound].Add(Milliseconds);
    }
    if(GPU[ProfileRound].Num()>=300||ProfileFrames>=1800)
    {
        Check(GPU[ProfileRound].Num()>=300,FString::Printf(TEXT("Unique hardware GPU timings after 120 warmup frames: round %d"),ProfileRound));
        ++ProfileRound;ProfileWarmFrames=0;ProfileFrames=0;
        if(ProfileRound>=4)Stage=99;
    }
}

void URogueLobbyAuditSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;
    const double Now=FPlatformTime::Seconds();if(Started==0.)Started=Now;
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    auto* PC=Cast<ARoguePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    auto* Pixel=G&&G->Hero?G->Hero->LobbyPixelPresentation.Get():nullptr;
    auto* Settings=GetWorld()->GetGameInstance()?GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;
    const bool bMissing=bPending&&IFileManager::Get().FileSize(*PendingPath)<=1024;
    if(Now-Started>1800.||(bMissing&&Now-ShotAt>120.))
    { Check(false,TEXT("Lobby integration audit exceeded its bounded renderer wait"));Finish(G,PC,Pixel);return; }
    if(!G||!G->Hero||!G->Progression||!PC||!PC->PlayerInput||!H||!Pixel||!Settings||!H->HasImportedFonts())return;
    if(!bReady)
    {
        PC->GetViewportSize(Width,Height);if(Width<=0||Height<=0)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Lobby"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueLobbyLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FString User;const bool bIsolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),User)&&!User.IsEmpty()
            &&FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(User));
        Check(bIsolated&&!G->Progression->IsPersistentProfile(),TEXT("Explicit isolated user directory and transient player profile"));
        if(!bIsolated||G->Progression->IsPersistentProfile()){Finish(G,PC,Pixel);return;}
        Check(Pixel->HasMaterial(),TEXT("Original one-pass lobby comparison material loaded"));
        if(!Pixel->HasMaterial()){Finish(G,PC,Pixel);return;}
#if WITH_EDITOR
        // Fixed simulation steps can outpace cold shader/texture compilation.
        // Complete the already-authored assets before freezing the first view;
        // this submits only missing permutations, never forces a graph recompile.
        UMaterialInterface::SubmitRemainingJobsForWorld(GetWorld(),EMaterialShaderPrecompileMode::Default);
        const_cast<UMaterialInterface*>(Pixel->GetBaseMaterial())->CacheShaders(EMaterialShaderPrecompileMode::Default);
        FAssetCompilingManager::Get().FinishAllCompilation();
        if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
        TArray<UMaterialInterface*> ReviewMaterials;
        for(const TCHAR* Name:{TEXT("M_LobbySprite"),TEXT("M_LobbyEmission"),TEXT("M_LobbyStone"),TEXT("M_LobbyCourt"),TEXT("M_LobbyWater"),TEXT("M_LobbyParticles"),TEXT("M_LobbyPixels")})
        {
            auto* ReviewMaterial=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Art/Lobby/%s.%s"),Name,Name));
            Check(ReviewMaterial!=nullptr,TEXT("Authored lobby render material exists: ")+FString(Name));
            if(ReviewMaterial){ReviewMaterial->EnsureIsComplete();ReviewMaterials.Add(ReviewMaterial);}
        }
        if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
        FlushRenderingCommands();
        for(const auto* ReviewMaterial:ReviewMaterials)
            Check(ReviewMaterial->IsComplete()&&!ReviewMaterial->IsCompiling(),TEXT("Initial shader maps and renderer resources complete: ")+ReviewMaterial->GetName());
        Check(!GShaderCompilingManager||!GShaderCompilingManager->IsCompiling(),TEXT("Cold shader compilation has completed before any comparison or GPU sample"));
#endif
        const auto* Material=Pixel->GetBaseMaterial()->GetMaterial();
        Check(Material&&Material->MaterialDomain==MD_PostProcess&&Material->BlendableLocation==BL_SceneColorAfterTonemapping,
            TEXT("Comparison effect is post-tonemap world presentation, ahead of Canvas UI"));
        Check(G->bInSanctuary&&G->Phase==ERoguePhase::Preparation&&!H->IsLaunchInputBlocked(),TEXT("Completed opening reaches the actual lobby"));
        OriginalCharacter=G->Progression->GetActiveCharacterId();OriginalExperience=G->Progression->GetCharacterExperience();OriginalObols=G->Progression->Obols;
        for(const auto& Item:G->Progression->Inventory)OriginalInventory.Add(Item.Id);
        OriginalEquipment=G->Progression->Equipped;OriginalTalents=G->Progression->TalentRanks;OriginalMap=G->SelectedMapId;
        CameraWidth=G->Hero->Camera->OrthoWidth;CameraRotation=G->Hero->Camera->GetRelativeRotation();CameraPosition=G->Hero->Camera->GetRelativeLocation();HeroOrigin=G->Hero->GetActorLocation();
        FParse::Value(FCommandLine::Get(),TEXT("RogueLobbyScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);Settings->SetInterfaceScale(ReadingScale);
        bMotion=FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyMotion"));bProfile=FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyGPUProfile"));
        FParse::Value(FCommandLine::Get(),TEXT("RogueLobbyFrames="),FramesPerTreatment);FramesPerTreatment=FMath::Clamp(FramesPerTreatment,12,120);
        bHardware=GRHIVendorId!=0&&GRHIVendorId!=0x1414&&!GRHIAdapterName.Contains(TEXT("Microsoft"))&&!GRHIAdapterName.Contains(TEXT("Basic"))&&!GRHIAdapterName.Contains(TEXT("WARP"));
        bOriginalFixed=FApp::UseFixedTimeStep();OriginalFixedDelta=FApp::GetFixedDeltaTime();
        // The eight preparatory ticks settle actors and light selection even
        // on very fast hardware. GPU measurement restores the original clock
        // after this warmup and discards another 120 rendering frames.
        FApp::SetUseFixedTimeStep(true);FApp::SetFixedDeltaTime(CaptureStep);
        Pixel->SetTreatment(ERogueLobbyPixelTreatment::Untreated);
        G->Hero->SetActorLocation(RogueLobbyLayout::Arrival());G->RefreshInteractionFocus();
        bReady=true;BeginWorldWarmup(PC,bProfile?100:0,8);return;
    }
    if(Stage==-1)
    {
        if(++WarmFrames<WarmRequiredFrames)return;
        Check(UGameplayStatics::SetGamePaused(this,true),TEXT("Ordinary world warmup completes before the unchanged paused capture/profile state"));
        ComparisonTime=GetWorld()->GetTimeSeconds();
        if(WarmReturnStage==100){FApp::SetUseFixedTimeStep(bOriginalFixed);FApp::SetFixedDeltaTime(OriginalFixedDelta);}
        Stage=WarmReturnStage;return;
    }
    if(Stage==100){ProfileTick(PC,Pixel);return;}
    if(Stage==99){Finish(G,PC,Pixel);return;}
    if(Stage==0)
    {
        if(!Capture(H,TEXT("00-Lobby-Arrival.png")))return;
        Check(!Pixel->IsEffectApplied(),TEXT("Untreated comparison installs no identity full-screen pass"));
        Stage=1;return;
    }
    if(Stage==1)
    {
        if(View>=4){Stage=2;Station=1;return;}
        if(PreparedView!=View)
        {
            PreparedView=View;Treatment=0;Pixel->SetTreatment(ERogueLobbyPixelTreatment::Untreated);
            G->Hero->SetActorLocation(ComparisonPosition(View));G->RefreshInteractionFocus();
            BeginWorldWarmup(PC,1);return;
        }
        G->Hero->SetActorLocation(ComparisonPosition(View));G->RefreshInteractionFocus();Pixel->SetTreatment(TreatmentAt(Treatment));
        const FString Name=FString::Printf(TEXT("Comparisons/%s-%s.png"),ComparisonName(View),RogueLobbyPixel::Name(Pixel->GetTreatment()));
        if(!Capture(H,Name))return;
        Check(FMath::IsNearlyEqual(GetWorld()->GetTimeSeconds(),ComparisonTime,.00001f),TEXT("Identical paused world clock: ")+Name);
        Check(Pixel->IsEffectApplied()==(Treatment!=0),TEXT("Real camera blendable follows comparison selection: ")+Name);
        const auto Grid=Pixel->GetGrid();Check(Grid.Viewport==FIntPoint(Width,Height)&&Grid.CellPixels>=1&&Grid.CellWorldUnits.X==Grid.CellWorldUnits.Y,TEXT("Square grid follows the actual viewport: ")+Name);
        ++Treatment;if(Treatment>=3){Treatment=0;++View;}return;
    }
    if(Stage==2)
    {
        if(Station>=RogueLobbyLayout::StationCount){Stage=4;return;}
        if(PreparedStation!=Station)
        {
            PreparedStation=Station;Pixel->SetTreatment(ERogueLobbyPixelTreatment::Untreated);
            G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(Station));G->RefreshInteractionFocus();
            BeginWorldWarmup(PC,2);return;
        }
        Pixel->SetTreatment(ERogueLobbyPixelTreatment::Untreated);
        G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(Station));G->RefreshInteractionFocus();
        FRogueInteractionPrompt Prompt;
        if(!Capture(H,FString::Printf(TEXT("Stations/%02d-%s.png"),Station,RogueLobbyLayout::Stations()[Station].Id)))return;
        Check(G->GetFocusedInteraction(Prompt)&&Prompt.TargetId==FName(RogueLobbyLayout::Stations()[Station].Id),TEXT("Layout-based production station focus: ")+FString(RogueLobbyLayout::Stations()[Station].Id));
        G->InteractSanctuary();Check(G->bSanctuaryMenuOpen&&H->GetPreparationTab()==(Station>=3?Station+1:Station),TEXT("Existing service opens its real menu: ")+FString(RogueLobbyLayout::Stations()[Station].Id));
        Stage=3;return;
    }
    if(Stage==3)
    {
        if(!Capture(H,FString::Printf(TEXT("Menus/%02d-%s.png"),Station,RogueLobbyLayout::Stations()[Station].Id)))return;
        FRogueInteractionPrompt Prompt;Check(!G->GetFocusedInteraction(Prompt),TEXT("World prompt is suppressed during a service modal"));
        G->CloseSanctuaryMenu();Check(!G->bSanctuaryMenuOpen,TEXT("Closing the service restores usable lobby control"));
        ++Station;Stage=2;return;
    }
    if(Stage==4)
    {
        if(!bPoolPrepared)
        {
            bPoolPrepared=true;G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));G->Tick(CaptureStep);
            BeginWorldWarmup(PC,4);return;
        }
        G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));G->Tick(CaptureStep);
        if(!Capture(H,TEXT("Pool/01-Shoreline.png")))return;
        Check(!G->IsInsideDescentPool()&&!G->bSanctuaryMenuOpen&&G->IsDescentPoolEntryArmed(),TEXT("Walking beside the visible pool does not open Destinations"));
        G->Hero->SetActorLocation(RogueLobbyLayout::ToWorld(170,930));G->Tick(CaptureStep);
        Check(G->IsInsideDescentPool()&&G->IsPoolDestinationSession()&&G->bSanctuaryMenuOpen&&H->GetPreparationTab()==0&&G->Phase==ERoguePhase::Preparation&&G->RunTime==0,
            TEXT("Stepping inside the pool opens Destinations once without starting or spending"));
        Stage=5;return;
    }
    if(Stage==5)
    {
        if(!Capture(H,TEXT("Pool/02-Destinations.png")))return;
        Check(H->GetHitBoxWithName(TEXT("Start"))!=nullptr,TEXT("Pool screen presents the existing deliberate Enter action"));
        G->CloseSanctuaryMenu();G->Tick(CaptureStep);
        Check(!G->bSanctuaryMenuOpen&&!G->IsDescentPoolEntryArmed()&&G->SelectedMapId==OriginalMap,TEXT("Cancel restores committed destination and suppresses immediate pool reopening"));
        Stage=6;return;
    }
    if(Stage==6)
    {
        if(!Capture(H,TEXT("Pool/03-Cancelled-In-Water.png")))return;
        G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));G->Tick(CaptureStep);
        Check(G->IsDescentPoolEntryArmed(),TEXT("Leaving the pool rearms its next deliberate entry"));
        G->Hero->SetActorLocation(RogueLobbyLayout::ToWorld(170,930));G->Tick(CaptureStep);
        Check(G->bSanctuaryMenuOpen&&G->IsPoolDestinationSession(),TEXT("Re-entering after exit opens Destinations again"));
        Stage=7;return;
    }
    if(Stage==7)
    {
        if(!Capture(H,TEXT("Pool/04-Reentered-Destinations.png")))return;
        G->CloseSanctuaryMenu();G->Hero->SetActorLocation(RogueLobbyLayout::Arrival());G->Tick(CaptureStep);
        Treatment=0;Frame=0;MotionOrigin=G->Hero->GetActorLocation();BeginWorldWarmup(PC,bMotion?8:10);return;
    }
    if(Stage==8)
    {
        if(Treatment>=3){SetKeys(PC,-1);Stage=10;return;}
        if(Frame==0&&!bStepRunning&&!bPending){G->Hero->SetActorLocation(MotionOrigin);Pixel->SetTreatment(TreatmentAt(Treatment));}
        if(!bStepRunning)
        {
            SetKeys(PC,FMath::Min(3,Frame*4/FramesPerTreatment));
            UGameplayStatics::SetGamePaused(this,false);bStepRunning=true;return;
        }
        // One normal fixed-time world tick has integrated keyboard motion and
        // all actor/material animation. Hold it while GPU readback completes.
        UGameplayStatics::SetGamePaused(this,true);
        const FString Name=FString::Printf(TEXT("Motion/%s/frame-%04d.png"),RogueLobbyPixel::Name(Pixel->GetTreatment()),Frame);
        if(!Capture(H,Name,true))return;
        FrameRecords.Add(FString::Printf(TEXT("%s|%.6f|%.6f|%.6f|%d"),*Name,GetWorld()->GetTimeSeconds(),G->Hero->GetActorLocation().X,G->Hero->GetActorLocation().Y,Pixel->GetGrid().CellPixels));
        MotionMaximumDistance[Treatment]=FMath::Max(MotionMaximumDistance[Treatment],float(FVector::Dist2D(G->Hero->GetActorLocation(),MotionOrigin)));
        bStepRunning=false;++Frame;
        if(Frame>=FramesPerTreatment){Check(MotionMaximumDistance[Treatment]>20.f,TEXT("Production keyboard walking moved through the actual lobby and collision"));Frame=0;++Treatment;}
        return;
    }
    if(Stage==10)
    {
        if(!bDeparturePrepared)
        {
            bDeparturePrepared=true;SetKeys(PC,-1);G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));G->Tick(CaptureStep);
            BeginWorldWarmup(PC,10);return;
        }
        SetKeys(PC,-1);Pixel->SetTreatment(ERogueLobbyPixelTreatment::Subtle);
        G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));G->Tick(CaptureStep);
        G->Hero->SetActorLocation(RogueLobbyLayout::ToWorld(170,930));G->Tick(CaptureStep);G->Tick(CaptureStep);
        Check(G->SelectExpedition(TEXT("ShoresOfStyx")),TEXT("Pool confirmation selects the real initially available expedition"));
        Stage=11;return;
    }
    if(Stage==11)
    {
        if(!Capture(H,TEXT("Pool/05-Ready-To-Enter.png")))return;
        if(!Click(H,TEXT("Start"))){Finish(G,PC,Pixel);return;}
        Check(G->IsDescentPoolDeparturePending()&&G->Phase==ERoguePhase::Preparation&&!G->bSanctuaryMenuOpen,TEXT("Rendered Enter starts the pool response and controlled departure fade"));
        StepGame(G,.225f);Stage=12;return;
    }
    if(Stage==12)
    {
        if(!Capture(H,TEXT("Pool/06-Departure-Fade.png")))return;
        Check(G->GetDescentPoolDepartureProgress()>.4f&&G->GetDescentPoolDepartureProgress()<.6f,TEXT("The actual pool departure exposes a controlled halfway fade"));
        StepGame(G,.3f);Pixel->RefreshPresentation();
        Check(G->Phase==ERoguePhase::Playing&&!G->bInSanctuary&&!Pixel->IsEffectApplied(),TEXT("One confirmed expedition starts with the lobby shader removed"));
        StepGame(G,.31f);Stage=13;return;
    }
    if(Stage==13)
    {
        if(!Capture(H,TEXT("Pool/07-Existing-Expedition.png")))return;
        Check(G->CalculateRunCharacterExperience(false)==0&&G->RunObols==0&&G->RunLoot.IsEmpty(),TEXT("Departure review finishes a zero-reward transient expedition"));
        G->EndRun(false);G->ReturnToPreparation();Pixel->RefreshPresentation();
        Check(G->Phase==ERoguePhase::Preparation&&G->bInSanctuary&&!G->bSanctuaryMenuOpen&&Pixel->IsEffectApplied(),TEXT("Normal return restores the lobby and eligible world treatment"));
        BeginWorldWarmup(PC,14);return;
    }
    if(Stage==14)
    {
        if(!Capture(H,TEXT("Pool/08-Returned-Lobby.png")))return;Stage=99;return;
    }
}

void URogueLobbyAuditSubsystem::Finish(ARogueGameMode* G,ARoguePlayerController* PC,URogueLobbyPixelComponent* Pixel)
{
    if(bFinished)return;bFinished=true;
    if(bReady&&G&&G->Hero&&G->Progression)
    {
        SetKeys(PC,-1);
        Check(FMath::IsNearlyEqual(G->Hero->Camera->OrthoWidth,CameraWidth,.01f)&&G->Hero->Camera->GetRelativeRotation().Equals(CameraRotation,.001f),TEXT("Lobby overhaul and comparisons preserve camera width and angle"));
        Check(G->Hero->Camera->GetRelativeLocation().Equals(CameraPosition,.1f),TEXT("Pixel treatment does not move the camera"));
        TArray<FGuid> Inventory;for(const auto& Item:G->Progression->Inventory)Inventory.Add(Item.Id);
        Check(G->Progression->GetActiveCharacterId()==OriginalCharacter&&G->Progression->GetCharacterExperience()==OriginalExperience&&G->Progression->Obols==OriginalObols
            &&Inventory==OriginalInventory&&G->Progression->Equipped==OriginalEquipment&&G->Progression->TalentRanks==OriginalTalents,
            TEXT("Review preserves active character, XP, obols, inventory, equipment and talent ranks"));
        if(Pixel)Pixel->ClearTreatmentOverride();
        UGameplayStatics::SetGamePaused(this,false);FApp::SetUseFixedTimeStep(bOriginalFixed);FApp::SetFixedDeltaTime(OriginalFixedDelta);
    }
    if(Folder.IsEmpty())
    { UE_LOG(LogTemp,Error,TEXT("ROGUE LOBBY AUDIT failed before isolated output initialization"));FPlatformMisc::RequestExitWithStatus(false,1);return; }
    auto Report=MakeShared<FJsonObject>();
    Report->SetBoolField(TEXT("passed"),Failures==0);Report->SetNumberField(TEXT("failures"),Failures);
    Report->SetNumberField(TEXT("width"),Width);Report->SetNumberField(TEXT("height"),Height);Report->SetNumberField(TEXT("reading_scale"),ReadingScale);
    Report->SetStringField(TEXT("gpu_adapter"),GRHIAdapterName);Report->SetNumberField(TEXT("gpu_vendor_id"),GRHIVendorId);
    Report->SetBoolField(TEXT("hardware_adapter"),bHardware);Report->SetBoolField(TEXT("gpu_profile_requested"),bProfile);
    Report->SetArrayField(TEXT("checks"),Strings(Checks));Report->SetArrayField(TEXT("screenshots"),Strings(Shots));
    Report->SetArrayField(TEXT("motion_frame_records"),Strings(FrameRecords));Report->SetNumberField(TEXT("frame_count"),FrameRecords.Num());Report->SetNumberField(TEXT("capture_fps"),15);
    Report->SetStringField(TEXT("static_comparison_clock"),TEXT("same paused world state for all treatments"));
    Report->SetStringField(TEXT("motion_clock"),TEXT("one normal 1/15-second world tick per readback; same keyboard route, later absolute animation phase for each treatment"));
    Report->SetStringField(TEXT("performance_scope"),TEXT("hardware GPU frame timings only in dedicated profile mode; fixed-time captures and software rendering are not benchmarks"));
    Report->SetStringField(TEXT("material"),TEXT("/Game/Art/Lobby/M_LobbyPixels"));
    Report->SetStringField(TEXT("default_treatment"),RogueLobbyPixel::Name(Pixel?Pixel->GetTreatment():ERogueLobbyPixelTreatment::Untreated));
    auto Profile=MakeShared<FJsonObject>();
    const bool bMeasured=bProfile&&bHardware&&GPU[0].Num()>=300&&GPU[1].Num()>=300&&GPU[2].Num()>=300&&GPU[3].Num()>=300;
    Profile->SetBoolField(TEXT("hardware_timings_available"),bMeasured);Profile->SetNumberField(TEXT("disjoint_timings_discarded"),DisjointTimings);
    Profile->SetStringField(TEXT("scope"),TEXT("whole GPU frame with identical paused world/camera; differences are not isolated material-pass timestamps"));
    Profile->SetObjectField(TEXT("untreated_before"),Statistics(GPU[0]));Profile->SetObjectField(TEXT("subtle"),Statistics(GPU[1]));
    Profile->SetObjectField(TEXT("coarse"),Statistics(GPU[2]));Profile->SetObjectField(TEXT("untreated_after"),Statistics(GPU[3]));
    if(bMeasured)
    {
        const double Baseline=(Statistics(GPU[0])->GetNumberField(TEXT("median_ms"))+Statistics(GPU[3])->GetNumberField(TEXT("median_ms")))*.5;
        Profile->SetNumberField(TEXT("bracketed_baseline_median_ms"),Baseline);
        Profile->SetNumberField(TEXT("subtle_incremental_total_frame_median_ms"),Statistics(GPU[1])->GetNumberField(TEXT("median_ms"))-Baseline);
        Profile->SetNumberField(TEXT("coarse_incremental_total_frame_median_ms"),Statistics(GPU[2])->GetNumberField(TEXT("median_ms"))-Baseline);
    }
    Report->SetObjectField(TEXT("gpu_profile"),Profile);
    FString Json;FJsonSerializer::Serialize(Report,TJsonWriterFactory<TCHAR,TPrettyJsonPrintPolicy<TCHAR>>::Create(&Json));
    if(!FFileHelper::SaveStringToFile(Json,* (Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))++Failures;
    UE_LOG(LogTemp,Display,TEXT("ROGUE LOBBY AUDIT COMPLETE failures=%d report=%s"),Failures,*(Folder/TEXT("Report.json")));
    FPlatformMisc::RequestExitWithStatus(false,Failures==0?0:1);
}
