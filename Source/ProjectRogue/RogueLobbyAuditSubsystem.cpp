#include "RogueLobbyAuditSubsystem.h"
#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyAuthoredAudit.h"
#include "RogueLobbyAngleAudit.h"
#include "RogueLobbyPixelComponent.h"
#include "RoguePlayerController.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShared.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RenderingThread.h"
#include "PipelineStateCache.h"
#include "ProceduralMeshComponent.h"
#include "ShaderPipelineCache.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"
#include "UObject/Package.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "MaterialShaderPrecompileMode.h"
#include "ShaderCompiler.h"
#endif

namespace
{
constexpr float CaptureStep=1.f/15.f;
constexpr int32 RestartViewCount=9;
ERogueLobbyPixelTreatment TreatmentAt(int32 Index)
{ return Index==1?ERogueLobbyPixelTreatment::Subtle:Index==2?ERogueLobbyPixelTreatment::Coarse:ERogueLobbyPixelTreatment::Untreated; }
const TCHAR* ComparisonName(int32 View)
{ const TCHAR* Names[]={TEXT("Court"),TEXT("Campfire"),TEXT("Mirror"),TEXT("Keystone")};return Names[FMath::Clamp(View,0,3)]; }
FVector ComparisonPosition(int32 View)
{ return View==1?RogueLobbyLayout::StationApproach(3):View==2?RogueLobbyLayout::StationApproach(8):View==3?RogueLobbyLayout::StationApproach(0):RogueLobbyLayout::Arrival(); }
const TCHAR* RestartViewName(int32 View)
{const TCHAR* Names[]={TEXT("Arrival"),TEXT("AchievementMirror"),TEXT("DealerBooth"),TEXT("EquipmentStash"),TEXT("Campfire"),TEXT("Entrance"),TEXT("ShopForge"),TEXT("TalentShrine"),TEXT("Library")};return Names[FMath::Clamp(View,0,RestartViewCount-1)];}
FVector RestartViewPosition(int32 View)
{
    switch(View)
    {
        case 1:return RogueLobbyLayout::StationApproach(8);
        case 2:return RogueLobbyLayout::StationApproach(7);
        case 3:return RogueLobbyLayout::StationApproach(1);
        case 4:return RogueLobbyLayout::StationApproach(3);
        case 5:return RogueLobbyLayout::EntranceApproach();
        case 6:return RogueLobbyLayout::StationApproach(4);
        case 7:return RogueLobbyLayout::StationApproach(2);
        case 8:return RogueLobbyLayout::StationApproach(6);
        default:return RogueLobbyLayout::Arrival();
    }
}
struct FRestartTourPoint { FString Name;FVector Position; };
TConstArrayView<FRestartTourPoint> RestartTour()
{
    using namespace RogueLobbyLayout;
    static const TArray<FRestartTourPoint> Points=[]
    {
        TArray<FRestartTourPoint> Result;
        // All nine real approaches, including departure and difficulty. Each
        // route starts at Arrival and returns through its shared breadcrumbs;
        // no historical reference coordinate or teleport is used in the tour.
        for(int32 Index:{8,7,6,2,4,1,5,0,3})
        {
            const auto Route=ServiceRoute(Index);
            for(int32 Point=0;Point<Route.Num();++Point)
                Result.Add({FString::Printf(TEXT("%s outbound %d"),Stations()[Index].Id,Point),Route[Point]});
            for(int32 Point=Route.Num()-2;Point>=0;--Point)
                Result.Add({FString::Printf(TEXT("%s return %d"),Stations()[Index].Id,Point),Route[Point]});
        }
        int32 Point=0;for(const FVector& Position:MosaicCirculation())
            Result.Add({FString::Printf(TEXT("Square mosaic perimeter %d"),Point++),Position});
        Result.Add({TEXT("Square mosaic center crossing"),RingCenter()});
        Result.Add({TEXT("Square mosaic far-side crossing"),RingCenter()+ToWorld(CourtRadius*.4f,-CourtRadius*.25f)});
        Result.Add({TEXT("Square mosaic center return"),RingCenter()});
        Result.Add({TEXT("Arrival after square mosaic crossing"),Arrival()});
        // Walk from the court along the same-level apron, then around all fire
        // sides through the shared compact-foot loop and back into the court.
        const auto FireRoute=FireApproachRoute();
        for(int32 Index=0;Index<FireRoute.Num();++Index)
            Result.Add({FString::Printf(TEXT("Open fire apron outbound %d"),Index),FireRoute[Index]});
        Point=0;for(const FVector& Position:FireCirculation())
            Result.Add({FString::Printf(TEXT("Behind/left/front/right fire circulation %d"),Point++),Position});
        Result.Add({TEXT("Campfire approach after circulation"),StationApproach(3)});
        for(int32 Index=FireRoute.Num()-1;Index>=0;--Index)
            Result.Add({FString::Printf(TEXT("Open fire apron return %d"),Index),FireRoute[Index]});
        Point=0;for(const FVector& Position:EntranceRoute())
            Result.Add({FString::Printf(TEXT("Southeast entrance passage %d"),Point++),Position});
        return Result;
    }();
    return MakeArrayView(Points);
}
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
bool NativeAuditSprites(UWorld* World,TArray<UStaticMeshComponent*>& Sprites,FString& Reason)
{
    return RogueLobbyAuthoredAudit::Collect(World,Sprites,Reason);
}
bool NativeAuditShaderMaps(const TArray<UStaticMeshComponent*>& Sprites,FString& Reason,bool& Failed)
{
    Failed=false;
    for(auto* Sprite:Sprites)
    {
        auto* MID=CastChecked<UMaterialInstanceDynamic>(Sprite->GetMaterial(0));
        const FMaterialResource* Resource=MID->GetMaterialResource(GMaxRHIShaderPlatform);
#if WITH_EDITOR
        if(Resource&&!Resource->GetCompileErrors().IsEmpty())
        {Failed=true;Reason=TEXT("Native sprite material failed compilation: ")+Resource->GetCompileErrors()[0];return false;}
#endif
        if(!Resource||!Resource->GetGameThreadShaderMap()||!Resource->IsGameThreadShaderMapComplete()||
            !MID->GetMaterial()->IsComplete()||MID->GetMaterial()->IsCompiling())
        {Reason=TEXT("Native sprite material does not have a complete shader map");return false;}
    }
    Reason.Reset();return true;
}
}

bool URogueLobbyAuditSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    // Native bake owns its live-world timer and exit. Keep RogueLobbyAudit on
    // the command line for transient lobby/profile setup, without this driver
    // pausing the world or exiting before the separate diagnostic completes.
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueDimensionalNativeBake")))return false;
    return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyAudit"));
}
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

void URogueLobbyAuditSubsystem::SetTourKeys(ARoguePlayerController* Controller,const FVector2D& Error)
{
    if(!Controller||!Controller->PlayerInput)return;
    const FKey Keys[]={EKeys::D,EKeys::S,EKeys::A,EKeys::W};
    const bool Held[]={Error.X>8.f,Error.Y>8.f,Error.X<-8.f,Error.Y<-8.f};
    for(int32 Index=0;Index<4;++Index)
        Controller->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[Index],Held[Index]?IE_Pressed:IE_Released,Held[Index]?1.f:0.f));
    // The real controller normalizes diagonal input and the real hero resolves
    // every move against the authored floor and registered physical blockers.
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
    if(bRestart&&ReturnStage==0)
    {RestartWarmStarted=FPlatformTime::Seconds();RestartPSOZeroSince=0;bRestartNativeResourcesSettled=false;}
}

bool URogueLobbyAuditSubsystem::PrepareOverview(ARoguePlayerController* PC,ARogueHUD* HUD)
{
    if(!PC||!HUD)return false;
    const FVector Right=RogueWorldProjection::Right(),Up=RogueWorldProjection::Up(),Forward=RogueWorldProjection::Forward();
    FBox2D Projected(ForceInit),WorldAABBProjected(ForceInit);double Near=MAX_dbl,Far=-MAX_dbl;
    int32 Count=0,BackgroundsExcluded=0,ProceduralComponents=0,StaticComponents=0,UnsupportedComponents=0,ProjectedPoints=0;
    const auto IncludeDepth=[&](const FVector& Point)
    {
        const double Depth=FVector::DotProduct(Point,Forward);Near=FMath::Min(Near,Depth);Far=FMath::Max(Far,Depth);
    };
    const auto Add=[&](const FVector& Point)
    {
        Projected+=FVector2D(FVector::DotProduct(Point,Right),FVector::DotProduct(Point,Up));
        IncludeDepth(Point);
    };
    // Fit native procedural vertices and transformed local static-mesh corners.
    // A world-axis AABB of a tilted sprite invents off-plane corners that inflate
    // its projected height/width; those bounds remain comparison evidence only.
    for(const auto& Point:RogueLobbyLayout::FloorOutline())
    {
        const FVector World=RogueLobbyLayout::ToWorld(Point);Add(World);
        WorldAABBProjected+=FVector2D(FVector::DotProduct(World,Right),FVector::DotProduct(World,Up));
    }
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(!It->IsA<ARogueArena>()&&!It->IsA<ARogueLobbyProp>())continue;
        if(It->IsHidden())continue;
        TInlineComponentArray<UPrimitiveComponent*> Components;It->GetComponents(Components);
        for(auto* Component:Components)
        {
            if(!Component->IsRegistered()||!Component->IsVisible()||Component->bHiddenInGame||
                Component->ComponentHasTag(TEXT("SanctuaryFloor")))continue;
            if(!Component->ComponentHasTag(TEXT("LobbyArchitecture"))&&!Component->ComponentHasTag(TEXT("LobbyArt"))&&
                !Component->ComponentHasTag(TEXT("LobbyDial"))&&!Component->ComponentHasTag(TEXT("LobbyMosaic"))&&
                !Component->ComponentHasTag(TEXT("LobbyCampfire")))continue;
            const bool Background=Component->ComponentHasTag(TEXT("LobbyCavernWall"));
            TArray<FVector> Points;
            if(auto* Procedural=Cast<UProceduralMeshComponent>(Component))
            {
                for(int32 SectionIndex=0;SectionIndex<Procedural->GetNumSections();++SectionIndex)
                    if(const auto* Section=Procedural->GetProcMeshSection(SectionIndex))
                        for(const auto& Vertex:Section->ProcVertexBuffer)
                            Points.Add(Component->GetComponentTransform().TransformPosition(FVector(Vertex.Position)));
                if(!Background&&!Points.IsEmpty())++ProceduralComponents;
            }
            else if(auto* Static=Cast<UStaticMeshComponent>(Component);Static&&Static->GetStaticMesh())
            {
                const FBox Local=Static->GetStaticMesh()->GetBounds().GetBox();
                if(Local.IsValid)for(int32 Corner=0;Corner<8;++Corner)
                {
                    const FVector LocalPoint={Corner&1?Local.Max.X:Local.Min.X,Corner&2?Local.Max.Y:Local.Min.Y,Corner&4?Local.Max.Z:Local.Min.Z};
                    Points.Add(Component->GetComponentTransform().TransformPosition(LocalPoint));
                }
                if(!Background&&!Points.IsEmpty())++StaticComponents;
            }
            if(Points.IsEmpty()){++UnsupportedComponents;continue;}
            for(const FVector& Point:Points)
            {
                // The chosen reference intentionally crops the enclosing cave.
                // Keep its depth in the clip span without expanding the frame
                // to the full background sprite's transparent/ceiling bounds.
                if(Background)IncludeDepth(Point);else Add(Point);
            }
            if(Background){++BackgroundsExcluded;continue;}
            ++Count;ProjectedPoints+=Points.Num();
            const FBox Legacy=Component->Bounds.GetBox();
            if(Legacy.IsValid)for(int32 Corner=0;Corner<8;++Corner)
            {
                const FVector Point={Corner&1?Legacy.Max.X:Legacy.Min.X,Corner&2?Legacy.Max.Y:Legacy.Min.Y,Corner&4?Legacy.Max.Z:Legacy.Min.Z};
                WorldAABBProjected+=FVector2D(FVector::DotProduct(Point,Right),FVector::DotProduct(Point,Up));
            }
        }
    }
    if(!Projected.bIsValid||Projected.GetSize().GetMin()<=1.f||Count==0)return false;
    // Match the approved 896x504 image framing exactly. The two-unit lift is
    // the shared art-plane anchor offset, not a change to the logical center.
    const FVector2D NativeCenter(448,252);
    const FVector FixedCenter=RogueLobbyLayout::NativeToWorld(NativeCenter)+FVector(0,0,2);
    const FVector2D Middle(FVector::DotProduct(FixedCenter,Right),FVector::DotProduct(FixedCenter,Up));
    const FVector2D Half(FMath::Max(FMath::Abs(Projected.Min.X-Middle.X),FMath::Abs(Projected.Max.X-Middle.X)),
        FMath::Max(FMath::Abs(Projected.Min.Y-Middle.Y),FMath::Abs(Projected.Max.Y-Middle.Y)));
    const double WidthRequired=FMath::Max(Half.X*2.,Half.Y*2.*RogueLobbyLayout::CameraAspect);
    const double CaptureWidth=RogueLobbyLayout::OverviewCameraWidth;
    const FVector2D LegacyHalf(FMath::Max(FMath::Abs(WorldAABBProjected.Min.X-Middle.X),FMath::Abs(WorldAABBProjected.Max.X-Middle.X)),
        FMath::Max(FMath::Abs(WorldAABBProjected.Min.Y-Middle.Y),FMath::Abs(WorldAABBProjected.Max.Y-Middle.Y)));
    const double WorldAABBWidth=FMath::Max(LegacyHalf.X*2.,LegacyHalf.Y*2.*RogueLobbyLayout::CameraAspect);
    const FVector Center=Right*Middle.X+Up*Middle.Y+Forward*((Near+Far)*.5);
    auto* Camera=GetWorld()->SpawnActor<ACameraActor>();if(!Camera)return false;
    const double Distance=FMath::Max(2000.,Far-Near+1000.);
    Camera->SetActorLocationAndRotation(Center-Forward*Distance,RogueWorldProjection::CameraRotation());
    Camera->GetCameraComponent()->SetProjectionMode(ECameraProjectionMode::Orthographic);
    Camera->GetCameraComponent()->SetOrthoWidth(float(CaptureWidth));Camera->GetCameraComponent()->SetAspectRatio(RogueLobbyLayout::CameraAspect);
    Camera->GetCameraComponent()->SetAutoCalculateOrthoPlanes(false);Camera->GetCameraComponent()->SetUpdateOrthoPlanes(false);
    Camera->GetCameraComponent()->SetOrthoNearClipPlane(1.f);Camera->GetCameraComponent()->SetOrthoFarClipPlane(float(Distance+Far-Near+1000.));
    Camera->GetCameraComponent()->bConstrainAspectRatio=true;
    OverviewOriginalViewTarget=PC->GetViewTarget();OverviewCamera=Camera;
    bOverviewHUDVisible=HUD->bShowHUD;HUD->bShowHUD=false;PC->SetViewTarget(Camera);
    PC->PlayerCameraManager->UpdateCamera(0.f);
    OverviewEvidence=MakeShared<FJsonObject>();
    OverviewEvidence->SetStringField(TEXT("scope"),TEXT("Audit-only overview with the approved 896x504 canvas framing: exact 2688-unit orthographic width, native center (448,252), and no gutter. Actor geometry determines depth clipping and diagnostic bounds only; gameplay camera and actor transforms are not edited"));
    OverviewEvidence->SetStringField(TEXT("capture"),TEXT("Overview/00-Full-Room.png"));
    OverviewEvidence->SetNumberField(TEXT("audit_orthographic_width"),CaptureWidth);
    OverviewEvidence->SetNumberField(TEXT("geometry_required_width_diagnostic_only"),WidthRequired);
    OverviewEvidence->SetNumberField(TEXT("gameplay_orthographic_width"),RogueLobbyLayout::CameraWidth);
    OverviewEvidence->SetNumberField(TEXT("aspect_ratio"),RogueLobbyLayout::CameraAspect);
    OverviewEvidence->SetNumberField(TEXT("scenery_components_fitted"),Count);
    OverviewEvidence->SetStringField(TEXT("frame_fit_method"),TEXT("Fixed approved canvas dimensions. Actual procedural vertices and transformed local mesh corners are measured for depth clipping and bounds diagnostics; they do not resize or recenter the capture."));
    OverviewEvidence->SetNumberField(TEXT("procedural_components_fitted_from_vertices"),ProceduralComponents);
    OverviewEvidence->SetNumberField(TEXT("static_components_fitted_from_local_corners"),StaticComponents);
    OverviewEvidence->SetNumberField(TEXT("unsupported_components_skipped"),UnsupportedComponents);
    OverviewEvidence->SetNumberField(TEXT("actual_geometry_points_projected"),ProjectedPoints);
    OverviewEvidence->SetNumberField(TEXT("legacy_world_aabb_required_width_comparison_only"),WorldAABBWidth);
    OverviewEvidence->SetNumberField(TEXT("background_components_excluded_from_frame_fit"),BackgroundsExcluded);
    OverviewEvidence->SetStringField(TEXT("center_method"),TEXT("Fixed native (448,252) plus the existing two-unit art-plane anchor lift; no bounds-based recentering"));
    OverviewEvidence->SetArrayField(TEXT("reference_center_native"),{MakeShared<FJsonValueNumber>(NativeCenter.X),MakeShared<FJsonValueNumber>(NativeCenter.Y)});
    OverviewEvidence->SetArrayField(TEXT("reference_center_world"),{MakeShared<FJsonValueNumber>(FixedCenter.X),MakeShared<FJsonValueNumber>(FixedCenter.Y),MakeShared<FJsonValueNumber>(FixedCenter.Z)});
    OverviewEvidence->SetArrayField(TEXT("reference_center_projected"),{MakeShared<FJsonValueNumber>(Middle.X),MakeShared<FJsonValueNumber>(Middle.Y)});
    OverviewEvidence->SetNumberField(TEXT("gutter_fraction"),0);
    OverviewEvidence->SetNumberField(TEXT("near_clip_world"),1);
    OverviewEvidence->SetNumberField(TEXT("far_clip_world"),Distance+Far-Near+1000.);
    OverviewEvidence->SetArrayField(TEXT("rotation_pitch_yaw_roll"),{MakeShared<FJsonValueNumber>(-50),MakeShared<FJsonValueNumber>(-45),MakeShared<FJsonValueNumber>(0)});
    OverviewEvidence->SetArrayField(TEXT("projected_bounds_min"),{MakeShared<FJsonValueNumber>(Projected.Min.X),MakeShared<FJsonValueNumber>(Projected.Min.Y)});
    OverviewEvidence->SetArrayField(TEXT("projected_bounds_max"),{MakeShared<FJsonValueNumber>(Projected.Max.X),MakeShared<FJsonValueNumber>(Projected.Max.Y)});
    return true;
}

void URogueLobbyAuditSubsystem::RestoreOverview(ARoguePlayerController* PC,ARogueHUD* HUD)
{
    if(OverviewCamera.IsValid())
    {
        if(PC&&OverviewOriginalViewTarget.IsValid())PC->SetViewTarget(OverviewOriginalViewTarget.Get());
        if(HUD)HUD->bShowHUD=bOverviewHUDVisible;
        OverviewCamera->Destroy();OverviewCamera.Reset();
        if(PC&&PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0.f);
        const bool Restored=PC&&PC->GetViewTarget()==OverviewOriginalViewTarget.Get();
        if(OverviewEvidence.IsValid())OverviewEvidence->SetBoolField(TEXT("original_view_target_restored"),Restored);
        Check(Restored,TEXT("The audit overview restores the original gameplay view target"));
    }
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
    if(Now-Started>((bRestart&&bMotion)?7200.:1800.)||(bMissing&&Now-ShotAt>120.))
    { Check(false,TEXT("Lobby integration audit exceeded its bounded renderer wait"));Finish(G,PC,Pixel);return; }
    if(!G||!G->Hero||!G->Progression||!PC||!PC->PlayerInput||!H||!Pixel||!Settings||!H->HasImportedFonts())return;
    if(!bReady)
    {
        PC->GetViewportSize(Width,Height);if(Width<=0||Height<=0)return;
        bRestart=FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyRestartReview"));
        bViewsOnly=bRestart&&FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyRestartViewsOnly"));
        bOverview=bRestart&&FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyOverview"));
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/(bRestart?TEXT("Validation/LobbyRestart"):TEXT("Validation/Lobby")));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueLobbyLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FString User;const bool bIsolated=FParse::Value(FCommandLine::Get(),TEXT("UserDir="),User)&&!User.IsEmpty()
            &&FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),FPaths::ConvertRelativePathToFull(User));
        Check(bIsolated&&!G->Progression->IsPersistentProfile(),TEXT("Explicit isolated user directory and transient player profile"));
        if(!bIsolated||G->Progression->IsPersistentProfile()){Finish(G,PC,Pixel);return;}
        if(!bRestart)
        {
            Check(Pixel->HasMaterial(),TEXT("Original one-pass lobby comparison material loaded"));
            if(!Pixel->HasMaterial()){Finish(G,PC,Pixel);return;}
        }
#if WITH_EDITOR
        // Fixed simulation steps can outpace cold shader/texture compilation.
        // Complete the already-authored assets before freezing the first view;
        // this submits only missing permutations, never forces a graph recompile.
        UMaterialInterface::SubmitRemainingJobsForWorld(GetWorld(),EMaterialShaderPrecompileMode::Default);
        if(Pixel->GetBaseMaterial())const_cast<UMaterialInterface*>(Pixel->GetBaseMaterial())->CacheShaders(EMaterialShaderPrecompileMode::Default);
        FAssetCompilingManager::Get().FinishAllCompilation();
        if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
        TArray<UMaterialInterface*> ReviewMaterials;
        if(!bRestart)for(const TCHAR* Name:{TEXT("M_LobbySprite"),TEXT("M_LobbyEmission"),TEXT("M_LobbyStone"),TEXT("M_LobbyCourt"),TEXT("M_LobbyWater"),TEXT("M_LobbyParticles"),TEXT("M_LobbyPixels")})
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
        if(!bRestart)
        {
            const auto* Material=Pixel->GetBaseMaterial()->GetMaterial();
            Check(Material&&Material->MaterialDomain==MD_PostProcess&&Material->BlendableLocation==BL_SceneColorAfterTonemapping,
                TEXT("Comparison effect is post-tonemap world presentation, ahead of Canvas UI"));
        }
        Check(G->bInSanctuary&&G->Phase==ERoguePhase::Preparation&&!H->IsLaunchInputBlocked(),TEXT("Completed opening reaches the actual lobby"));
        if(bRestart)
        {
            Check(GetWorld()->GetOutermost()->GetName().Contains(TEXT("LobbyRestart")),TEXT("The fresh dedicated LobbyRestart level is actually loaded"));
            Check(G->Hero->Camera->bConstrainAspectRatio&&FMath::IsNearlyEqual(G->Hero->Camera->AspectRatio,RogueLobbyLayout::CameraAspect,.001f)
                &&FMath::IsNearlyEqual(G->Hero->Camera->OrthoWidth,RogueLobbyLayout::CameraWidth,.01f),TEXT("The lobby uses the reference 16:9 frame and fixed authored width"));
        }
        OriginalCharacter=G->Progression->GetActiveCharacterId();OriginalExperience=G->Progression->GetCharacterExperience();OriginalObols=G->Progression->Obols;
        for(const auto& Item:G->Progression->Inventory)OriginalInventory.Add(Item.Id);
        OriginalEquipment=G->Progression->Equipped;OriginalTalents=G->Progression->TalentRanks;OriginalMap=G->SelectedMapId;
        CameraWidth=G->Hero->Camera->OrthoWidth;CameraRotation=G->Hero->Camera->GetRelativeRotation();CameraPosition=G->Hero->Camera->GetRelativeLocation();HeroOrigin=G->Hero->GetActorLocation();
        FParse::Value(FCommandLine::Get(),TEXT("RogueLobbyScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);Settings->SetInterfaceScale(ReadingScale);
        bMotion=FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyMotion"));bProfile=FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyGPUProfile"));
        FParse::Value(FCommandLine::Get(),TEXT("RogueLobbyFrames="),FramesPerTreatment);FramesPerTreatment=FMath::Clamp(FramesPerTreatment,12,bRestart?2400:120);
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
        ++WarmFrames;
        if(bRestart&&WarmReturnStage==0)
        {
            // Native sprites can be installed by a resource retry after the
            // initial world shader flush. Settle their actual late-bound MIDs
            // before counting the shader/PSO quiet interval for the first shot.
            TArray<UStaticMeshComponent*> NativeSprites;
            bRestartNativeReady=NativeAuditSprites(GetWorld(),NativeSprites,RestartNativeReason);
            RestartNativeCount=NativeSprites.Num();
            if(bRestartNativeReady&&!bRestartNativeResourcesSettled)
            {
#if WITH_EDITOR
                UMaterialInterface::SubmitRemainingJobsForWorld(GetWorld(),EMaterialShaderPrecompileMode::Default);
                FAssetCompilingManager::Get().FinishAllCompilation();
                for(auto* Sprite:NativeSprites)CastChecked<UMaterialInstanceDynamic>(Sprite->GetMaterial(0))->GetMaterial()->EnsureIsComplete();
                if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
#endif
                FlushRenderingCommands();
                bRestartNativeResourcesSettled=true;RestartPSOZeroSince=0;
                UE_LOG(LogTemp,Display,TEXT("LobbyNativeInitialWarmup late-installed sprites=%d completion flushed; validating native shader maps before quiet interval"),RestartNativeCount);
            }
            bool NativeCompileFailed=false;
            if(bRestartNativeReady)bRestartNativeReady=NativeAuditShaderMaps(NativeSprites,RestartNativeReason,NativeCompileFailed);
            if(NativeCompileFailed)
            {Check(false,RestartNativeReason);Finish(G,PC,Pixel);return;}
            RestartWarmFrames=WarmFrames;RestartWarmElapsed=Now-RestartWarmStarted;
            RestartPrecompileTasks=PipelineStateCache::GetNumActivePipelinePrecompileTasks();
            RestartPrecacheRequests=PipelineStateCache::NumActivePrecacheRequests();
            RestartPipelineJobs=FShaderPipelineCache::NumPrecompilesRemaining();
            RestartShaderJobs=0;RestartAssetJobs=0;bRestartShaderBusy=false;
#if WITH_EDITOR
            if(GShaderCompilingManager)
            {RestartShaderJobs=GShaderCompilingManager->GetNumRemainingJobs();bRestartShaderBusy=GShaderCompilingManager->IsCompiling();}
            RestartAssetJobs=FAssetCompilingManager::Get().GetNumRemainingAssets();
#endif
            const bool bNoPendingPSO=bRestartNativeReady&&bRestartNativeResourcesSettled&&RestartPrecompileTasks==0&&RestartPrecacheRequests==0&&
                RestartPipelineJobs==0&&RestartShaderJobs==0&&!bRestartShaderBusy&&RestartAssetJobs==0;
            if(!bNoPendingPSO)RestartPSOZeroSince=0;
            else if(RestartPSOZeroSince==0)RestartPSOZeroSince=Now;
            RestartPSOZeroSeconds=RestartPSOZeroSince>0?Now-RestartPSOZeroSince:0;
            if(RestartWarmElapsed>30.)
            {
                Check(false,FString::Printf(TEXT("Initial renderer readiness exceeded 30 seconds: native=%d count=%d reason=%s shader=%d busy=%d assets=%d precompile=%d precache=%u pipeline=%u stable-zero=%.3f"),
                    int32(bRestartNativeReady),RestartNativeCount,*RestartNativeReason,RestartShaderJobs,int32(bRestartShaderBusy),RestartAssetJobs,
                    RestartPrecompileTasks,RestartPrecacheRequests,RestartPipelineJobs,RestartPSOZeroSeconds));
                Finish(G,PC,Pixel);return;
            }
            if(WarmFrames<WarmRequiredFrames||!bNoPendingPSO||RestartPSOZeroSeconds<2.)return;
            bRestartRenderReady=true;
            Check(true,TEXT("Initial capture has the complete saved authored actor image set, complete shader maps, and two wall-clock seconds with no shader/asset/PSO/precache/pipeline jobs"));
        }
        else if(WarmFrames<WarmRequiredFrames)return;
        Check(UGameplayStatics::SetGamePaused(this,true),TEXT("Ordinary world warmup completes before the unchanged paused capture/profile state"));
        ComparisonTime=GetWorld()->GetTimeSeconds();
        if(WarmReturnStage==100){FApp::SetUseFixedTimeStep(bOriginalFixed);FApp::SetFixedDeltaTime(OriginalFixedDelta);}
        Stage=WarmReturnStage;return;
    }
    if(Stage==100){ProfileTick(PC,Pixel);return;}
    if(Stage==99){Finish(G,PC,Pixel);return;}
    if(Stage==0)
    {
        if(bRestart&&!AngleEvidence.IsValid())
        {
            bool AnglePassed=false;AngleEvidence=RogueLobbyAngleAudit::Measure(G,PC,AnglePassed);
            Check(AnglePassed,TEXT("Actual lobby camera projects world axes at +/-37.45372 degrees and vertical 90 within 0.05 degrees"));
        }
        if(!Capture(H,TEXT("00-Lobby-Arrival.png")))return;
        Check(!Pixel->IsEffectApplied(),TEXT("Untreated comparison installs no identity full-screen pass"));
        Stage=bRestart&&RogueLobbyAngleAudit::IsDiagnosticRequested()?90:bOverview?91:1;return;
    }
    if(Stage==90)
    {
        if(!bAngleDiagnosticDrawn)
        {
            Check(RogueLobbyAngleAudit::DrawDiagnostic(G,PC),TEXT("Requested camera-axis diagnostics use the actual authored ground and world rays"));
            bAngleDiagnosticDrawn=true;
        }
        if(!Capture(H,TEXT("Diagnostics/Camera-Ground-Axes.png")))return;
        RogueLobbyAngleAudit::ClearDiagnostic(GetWorld());Stage=bOverview?91:1;return;
    }
    if(Stage==91)
    {
        if(!bOverviewPrepared)
        {
            bOverviewPrepared=true;const bool Prepared=PrepareOverview(PC,H);
            Check(Prepared,TEXT("Separate audit overview camera fits the authored room without editing the gameplay camera"));
            if(!Prepared){Stage=99;return;}
            BeginWorldWarmup(PC,91,8);return;
        }
        if(!Capture(H,TEXT("Overview/00-Full-Room.png")))return;
        const auto& POV=PC->PlayerCameraManager->GetCameraCacheView();
        OverviewEvidence->SetNumberField(TEXT("actual_camera_orthographic_width"),POV.OrthoWidth);
        OverviewEvidence->SetArrayField(TEXT("actual_camera_rotation_pitch_yaw_roll"),{MakeShared<FJsonValueNumber>(POV.Rotation.Pitch),MakeShared<FJsonValueNumber>(POV.Rotation.Yaw),MakeShared<FJsonValueNumber>(POV.Rotation.Roll)});
        Check(POV.ProjectionMode==ECameraProjectionMode::Orthographic&&FMath::IsNearlyEqual(POV.Rotation.Pitch,-50.,.001)&&
            FMath::IsNearlyEqual(POV.Rotation.Yaw,-45.,.001)&&FMath::IsNearlyZero(POV.Rotation.Roll,.001)&&
            FMath::IsNearlyEqual(double(POV.OrthoWidth),OverviewEvidence->GetNumberField(TEXT("audit_orthographic_width")),.1),
            TEXT("Full-room overview retains the actual original camera basis; its wider width is separately recorded"));
        RestoreOverview(PC,H);BeginWorldWarmup(PC,1,8);return;
    }
    if(Stage==1)
    {
        if(View>=(bRestart?RestartViewCount:4)){Stage=bViewsOnly?99:2;Station=1;return;}
        if(PreparedView!=View)
        {
            PreparedView=View;Treatment=0;Pixel->SetTreatment(ERogueLobbyPixelTreatment::Untreated);
            G->Hero->SetActorLocation(bRestart?RestartViewPosition(View):ComparisonPosition(View));G->RefreshInteractionFocus();
            BeginWorldWarmup(PC,1);return;
        }
        if(bRestart&&bOverview&&View==0&&!bPending&&Settle==0)
            Check(FMath::IsNearlyEqual(PC->PlayerCameraManager->GetCameraCacheView().OrthoWidth,RogueLobbyLayout::CameraWidth,.01f),
                TEXT("After the separate overview, actual gameplay captures resume at the unchanged 1500 width"));
        G->Hero->SetActorLocation(bRestart?RestartViewPosition(View):ComparisonPosition(View));G->RefreshInteractionFocus();Pixel->SetTreatment(TreatmentAt(Treatment));
        const FString Name=bRestart?FString::Printf(TEXT("Views/%02d-%s.png"),View,RestartViewName(View)):
            FString::Printf(TEXT("Comparisons/%s-%s.png"),ComparisonName(View),RogueLobbyPixel::Name(Pixel->GetTreatment()));
        if(!Capture(H,Name))return;
        Check(FMath::IsNearlyEqual(GetWorld()->GetTimeSeconds(),ComparisonTime,.00001f),TEXT("Identical paused world clock: ")+Name);
        Check(Pixel->IsEffectApplied()==(Treatment!=0),TEXT("Real camera blendable follows comparison selection: ")+Name);
        if(!bRestart){const auto Grid=Pixel->GetGrid();Check(Grid.Viewport==FIntPoint(Width,Height)&&Grid.CellPixels>=1&&Grid.CellWorldUnits.X==Grid.CellWorldUnits.Y,TEXT("Square grid follows the actual viewport: ")+Name);}
        ++Treatment;if(Treatment>=(bRestart?1:3)){Treatment=0;++View;}return;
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
        if(!Capture(H,TEXT("Departure/01-Keystone.png")))return;
        FRogueInteractionPrompt Prompt;
        Check(!G->bSanctuaryMenuOpen&&G->GetFocusedInteraction(Prompt)&&Prompt.TargetId==FName(TEXT("DescentGate")),TEXT("Approaching the visible keystone exposes E without opening Destinations"));
        G->InteractSanctuary();
        Check(G->IsPoolDestinationSession()&&G->bSanctuaryMenuOpen&&H->GetPreparationTab()==0&&G->Phase==ERoguePhase::Preparation&&G->RunTime==0,
            TEXT("Deliberate keystone interaction opens Destinations without starting or spending"));
        Check(!G->BeginDescentFromPool(),TEXT("The opening activation cannot also confirm departure"));
        Stage=5;return;
    }
    if(Stage==5)
    {
        if(!Capture(H,TEXT("Departure/02-Destinations.png")))return;
        Check(H->GetHitBoxWithName(TEXT("Start"))!=nullptr,TEXT("Destinations presents the existing deliberate Enter action"));
        Check(!G->SelectExpedition(TEXT("AshenDunes")),TEXT("The live destination selector rejects a locked chapter"));
        G->CloseSanctuaryMenu();G->Tick(CaptureStep);
        Check(!G->bSanctuaryMenuOpen&&G->SelectedMapId==OriginalMap,TEXT("Cancel restores committed destination and cannot automatically reopen beside the keystone"));
        Stage=6;return;
    }
    if(Stage==6)
    {
        if(!Capture(H,TEXT("Departure/03-Cancelled-Beside-Keystone.png")))return;
        G->InteractSanctuary();
        Check(G->bSanctuaryMenuOpen&&G->IsPoolDestinationSession(),TEXT("A fresh deliberate interaction can reopen Destinations without leaving the court"));
        Check(!G->BeginDescentFromPool(),TEXT("The new destination session independently rejects inherited confirmation"));
        Stage=7;return;
    }
    if(Stage==7)
    {
        if(!Capture(H,TEXT("Departure/04-Reopened-Destinations.png")))return;
        G->CloseSanctuaryMenu();G->Hero->SetActorLocation(RogueLobbyLayout::Arrival());G->Tick(CaptureStep);
        Treatment=0;Frame=0;MotionOrigin=G->Hero->GetActorLocation();BeginWorldWarmup(PC,bMotion?8:10);return;
    }
    if(Stage==8)
    {
        if(bRestart)
        {
            const auto Tour=RestartTour();
            if(!bStepRunning)
            {
                while(TourWaypoint<Tour.Num()&&FVector::Dist2D(G->Hero->GetActorLocation(),Tour[TourWaypoint].Position)<=18.f)
                {
                    Check(true,TEXT("Production keyboard room tour reaches ")+FString(Tour[TourWaypoint].Name));
                    ++TourWaypoint;TourNoProgressFrames=0;TourBestDistance=MAX_flt;
                }
                if(TourWaypoint>=Tour.Num())
                {SetKeys(PC,-1);Check(true,TEXT("The complete room tour reaches the ruined entrance without teleporting"));Stage=10;return;}
                if(Frame>=FramesPerTreatment)
                {
                    SetKeys(PC,-1);Check(false,TEXT("The bounded room tour exhausted its frame limit before ")+Tour[TourWaypoint].Name);Stage=99;return;
                }
                const FVector2D Error=RogueLobbyLayout::ToPlan(Tour[TourWaypoint].Position-G->Hero->GetActorLocation());
                SetTourKeys(PC,Error);UGameplayStatics::SetGamePaused(this,false);bStepRunning=true;return;
            }
            UGameplayStatics::SetGamePaused(this,true);
            const FString Name=FString::Printf(TEXT("Motion/Untreated/frame-%04d.png"),Frame);
            if(!Capture(H,Name,true))return;
            const FVector Position=G->Hero->GetActorLocation();
            const float Distance=FVector::Dist2D(Position,Tour[TourWaypoint].Position);
            const bool Clear=ARogueArena::IsPositionClear(Position,24.f,G->Hero);
            FrameRecords.Add(FString::Printf(TEXT("%s|%.6f|%.6f|%.6f|1"),*Name,GetWorld()->GetTimeSeconds(),Position.X,Position.Y));
            TourRecords.Add(FString::Printf(TEXT("%d|%s|%.6f|%.6f|%.6f|%d"),TourWaypoint,*Tour[TourWaypoint].Name,GetWorld()->GetTimeSeconds(),Position.X,Position.Y,Clear?1:0));
            if(Distance+1.f<TourBestDistance){TourBestDistance=Distance;TourNoProgressFrames=0;}else ++TourNoProgressFrames;
            bStepRunning=false;++Frame;
            if(!Clear||TourNoProgressFrames>=90)
            {
                SetKeys(PC,-1);Check(false,FString::Printf(TEXT("Production room tour %s before %s at world(%.3f,%.3f), remaining %.3f"),
                    Clear?TEXT("stalled"):TEXT("left clear floor"),*Tour[TourWaypoint].Name,Position.X,Position.Y,Distance));Stage=99;
            }
            return;
        }
        if(Treatment>=(bRestart?1:3)){SetKeys(PC,-1);Stage=10;return;}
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
        SetKeys(PC,-1);Pixel->SetTreatment(bRestart?ERogueLobbyPixelTreatment::Untreated:ERogueLobbyPixelTreatment::Subtle);
        G->Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));G->Tick(CaptureStep);
        G->InteractSanctuary();G->Tick(CaptureStep);G->Tick(CaptureStep);
        Check(G->SelectExpedition(TEXT("ShoresOfStyx")),TEXT("Keystone confirmation selects the real initially available expedition"));
        Stage=11;return;
    }
    if(Stage==11)
    {
        if(!Capture(H,TEXT("Departure/05-Ready-To-Enter.png")))return;
        if(!Click(H,TEXT("Start"))){Finish(G,PC,Pixel);return;}
        Check(G->IsDescentPoolDeparturePending()&&G->Phase==ERoguePhase::Preparation&&!G->bSanctuaryMenuOpen,TEXT("Rendered Enter starts the keystone response and controlled departure fade"));
        Check(!G->BeginDescentFromPool(),TEXT("Repeated Enter cannot queue another departure"));
        StepGame(G,.225f);Stage=12;return;
    }
    if(Stage==12)
    {
        if(!Capture(H,TEXT("Departure/06-Departure-Fade.png")))return;
        Check(G->GetDescentPoolDepartureProgress()>.4f&&G->GetDescentPoolDepartureProgress()<.6f,TEXT("The actual keystone departure exposes a controlled halfway fade"));
        StepGame(G,.3f);Pixel->RefreshPresentation();
        Check(G->Phase==ERoguePhase::Playing&&!G->bInSanctuary&&!Pixel->IsEffectApplied(),TEXT("One confirmed expedition starts with the lobby shader removed"));
        StepGame(G,.31f);Stage=13;return;
    }
    if(Stage==13)
    {
        if(!Capture(H,TEXT("Departure/07-Existing-Expedition.png")))return;
        if(bRestart)Check(!G->Hero->Camera->bConstrainAspectRatio,TEXT("Departure restores the expedition's independent aspect policy"));
        Check(G->CalculateRunCharacterExperience(false)==0&&G->RunObols==0&&G->RunLoot.IsEmpty(),TEXT("Departure review finishes a zero-reward transient expedition"));
        G->EndRun(false);G->ReturnToPreparation();Pixel->RefreshPresentation();
        Check(G->Phase==ERoguePhase::Preparation&&G->bInSanctuary&&!G->bSanctuaryMenuOpen&&Pixel->IsEffectApplied()==!bRestart,TEXT("Normal return restores the lobby with its selected world presentation"));
        BeginWorldWarmup(PC,14);return;
    }
    if(Stage==14)
    {
        if(!Capture(H,TEXT("Departure/08-Returned-Lobby.png")))return;Stage=99;return;
    }
}

void URogueLobbyAuditSubsystem::Finish(ARogueGameMode* G,ARoguePlayerController* PC,URogueLobbyPixelComponent* Pixel)
{
    if(bFinished)return;bFinished=true;
    RestoreOverview(PC,Cast<ARogueHUD>(PC?PC->GetHUD():nullptr));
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
    Report->SetBoolField(TEXT("lobby_restart_review"),bRestart);Report->SetBoolField(TEXT("views_only"),bViewsOnly);
    Report->SetStringField(TEXT("review_scope"),bViewsOnly?TEXT("Nine unretouched playable lobby views; interaction and departure integration are not exercised"):
        bRestart?TEXT("Nine lobby views, all service menus, deliberate keystone transaction, optional production room tour, departure and normal return"):
        TEXT("Legacy pixel comparisons with current keystone interaction flow"));
    Report->SetNumberField(TEXT("width"),Width);Report->SetNumberField(TEXT("height"),Height);Report->SetNumberField(TEXT("reading_scale"),ReadingScale);
    if(AngleEvidence.IsValid())Report->SetObjectField(TEXT("camera_angle_evidence"),AngleEvidence.ToSharedRef());
    Report->SetBoolField(TEXT("overview_requested"),bOverview);
    if(OverviewEvidence.IsValid())Report->SetObjectField(TEXT("overview_camera_evidence"),OverviewEvidence.ToSharedRef());
    Report->SetStringField(TEXT("gpu_adapter"),GRHIAdapterName);Report->SetNumberField(TEXT("gpu_vendor_id"),GRHIVendorId);
    Report->SetBoolField(TEXT("hardware_adapter"),bHardware);Report->SetBoolField(TEXT("gpu_profile_requested"),bProfile);
    if(bRestart)
    {
        auto Warmup=MakeShared<FJsonObject>();Warmup->SetBoolField(TEXT("passed"),bRestartRenderReady);
        Warmup->SetNumberField(TEXT("wall_seconds"),RestartWarmElapsed);Warmup->SetNumberField(TEXT("ordinary_world_frames"),RestartWarmFrames);
        Warmup->SetNumberField(TEXT("stable_zero_wall_seconds"),RestartPSOZeroSeconds);Warmup->SetNumberField(TEXT("maximum_wall_seconds"),30);
        Warmup->SetNumberField(TEXT("active_pipeline_precompile_tasks"),RestartPrecompileTasks);
        Warmup->SetNumberField(TEXT("active_precache_requests"),RestartPrecacheRequests);Warmup->SetNumberField(TEXT("pipeline_precompiles_remaining"),RestartPipelineJobs);
        Warmup->SetBoolField(TEXT("native_full_set_required"),!FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyBlockout")));
        Warmup->SetNumberField(TEXT("native_full_set_expected_sprites"),RogueLobbyAuthoredAudit::ExpectedMeshes);
        Warmup->SetStringField(TEXT("presentation"),TEXT("Saved asymmetric v6 background and independently editable prop actors"));
        Warmup->SetStringField(TEXT("pixel_density_scope"),TEXT("Prop native-grid sampling is independent of source storage; background retains its approved source detail; Golden Light retains original analytic material sampling. Actor transforms remain editor-authored."));
        Warmup->SetBoolField(TEXT("native_full_set_ready"),bRestartNativeReady);Warmup->SetNumberField(TEXT("native_visible_registered_sprites"),RestartNativeCount);
        Warmup->SetBoolField(TEXT("late_installed_native_resources_settled"),bRestartNativeResourcesSettled);
        Warmup->SetNumberField(TEXT("shader_jobs_remaining"),RestartShaderJobs);Warmup->SetBoolField(TEXT("shader_compilation_busy"),bRestartShaderBusy);
        Warmup->SetNumberField(TEXT("asset_jobs_remaining"),RestartAssetJobs);Warmup->SetStringField(TEXT("native_pending_reason"),RestartNativeReason);
        Warmup->SetStringField(TEXT("scope"),TEXT("Visible native set and its actual shader maps plus observed startup work queues; not certification of every scene pixel"));
        Report->SetObjectField(TEXT("initial_renderer_warmup"),Warmup);
    }
    Report->SetArrayField(TEXT("checks"),Strings(Checks));Report->SetArrayField(TEXT("screenshots"),Strings(Shots));
    Report->SetArrayField(TEXT("motion_frame_records"),Strings(FrameRecords));Report->SetNumberField(TEXT("frame_count"),FrameRecords.Num());Report->SetNumberField(TEXT("capture_fps"),15);
    Report->SetArrayField(TEXT("motion_tour_records"),Strings(TourRecords));
    TArray<TSharedPtr<FJsonValue>> Targets;
    if(bRestart)
    {
        int32 Index=0;for(const auto& Target:RestartTour())
        {
            auto Entry=MakeShared<FJsonObject>();Entry->SetNumberField(TEXT("index"),Index++);
            Entry->SetStringField(TEXT("name"),Target.Name);
            Entry->SetArrayField(TEXT("target_world"),{MakeShared<FJsonValueNumber>(Target.Position.X),MakeShared<FJsonValueNumber>(Target.Position.Y),MakeShared<FJsonValueNumber>(Target.Position.Z)});
            const auto Plan=RogueLobbyLayout::ToPlan(Target.Position);
            Entry->SetArrayField(TEXT("target_plan"),{MakeShared<FJsonValueNumber>(Plan.X),MakeShared<FJsonValueNumber>(Plan.Y)});
            Entry->SetBoolField(TEXT("clear_for_radius24_in_final_world_state"),ARogueArena::IsPositionClear(Target.Position,24.f,this));
            Targets.Add(MakeShared<FJsonValueObject>(Entry));
        }
    }
    Report->SetArrayField(TEXT("motion_tour_targets"),Targets);
    Report->SetBoolField(TEXT("motion_target_clearance_measured_in_lobby"),G&&G->bInSanctuary);
    Report->SetNumberField(TEXT("motion_tour_waypoints_reached"),TourWaypoint);
    Report->SetNumberField(TEXT("motion_tour_waypoints_total"),bRestart?RestartTour().Num():0);
    Report->SetNumberField(TEXT("maximum_motion_frames"),FramesPerTreatment);
    Report->SetBoolField(TEXT("motion_tour_complete"),bRestart&&bMotion&&TourWaypoint==RestartTour().Num());
    Report->SetStringField(TEXT("static_comparison_clock"),bRestart?TEXT("Each authored view settles through normal world ticks before an unretouched paused capture"):
        TEXT("same paused world state for all treatments"));
    Report->SetStringField(TEXT("motion_clock"),bRestart?TEXT("One normal 1/15-second world tick per readback; production keyboard movement and collision"):
        TEXT("one normal 1/15-second world tick per readback; same keyboard route, later absolute animation phase for each treatment"));
    Report->SetStringField(TEXT("performance_scope"),TEXT("hardware GPU frame timings only in dedicated profile mode; fixed-time captures and software rendering are not benchmarks"));
    Report->SetStringField(TEXT("material"),bRestart?TEXT("No finishing pixel pass; authored lobby world rendering"):TEXT("/Game/Art/Lobby/M_LobbyPixels"));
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
