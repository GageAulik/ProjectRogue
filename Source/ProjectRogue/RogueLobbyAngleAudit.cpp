#include "RogueLobbyAngleAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePlayerController.h"
#include "RogueLobbyLayout.h"
#include "RogueArtSpriteComponent.h"
#include "RogueLobbyAuthoredAudit.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Dom/JsonObject.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
TArray<TSharedPtr<FJsonValue>> XY(const FVector2D& Value)
{return {MakeShared<FJsonValueNumber>(Value.X),MakeShared<FJsonValueNumber>(Value.Y)};}
TArray<TSharedPtr<FJsonValue>> XYZ(const FVector& Value)
{return {MakeShared<FJsonValueNumber>(Value.X),MakeShared<FJsonValueNumber>(Value.Y),MakeShared<FJsonValueNumber>(Value.Z)};}
constexpr double ExpectedGroundAngle=37.45371956;
constexpr double AngleAuditTolerance=.05;
constexpr double RayLength=200.;

TSharedRef<FJsonObject> MeasureAuthoredRegistration(ARogueGameMode* Game,ARoguePlayerController* PC,bool& Passed)
{
    auto Result=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Layers;
    Result->SetStringField(TEXT("scope"),TEXT("Project saved actors and their actual image-plane centers through the active camera. Compare child pivots and logical scale with current editable actor properties; do not force original placement after a manual edit."));
    Result->SetStringField(TEXT("painted_edge_scope"),TEXT("Source artwork is separately reviewed. Camera and actor registration checks do not certify painted edges as exact world geometry."));
    Result->SetBoolField(TEXT("painted_edges_measured_by_this_check"),false);
    TArray<UStaticMeshComponent*> Meshes;FString Reason;
    Passed=RogueLobbyAuthoredAudit::Collect(Game->GetWorld(),Meshes,Reason);
    if(!Passed){Result->SetStringField(TEXT("error"),Reason);Result->SetBoolField(TEXT("passed"),false);return Result;}
    double MaxError=0.,MaxGridError=0.,MaxSpanError=0.;int32 Count=0;
    for(TActorIterator<ARogueLobbyProp> It(Game->GetWorld());It;++It)
    {
        auto* Prop=*It;if(Prop->LayerId==TEXT("PlayerReference"))continue;
        auto* Piece=Prop->Body.Get();
        const FVector2D Size=Prop->NativeSize*3.;
        const FVector Local=RogueWorldProjection::AnchorOffset(Size.X,Size.Y,Prop->Pivot)+
            (Prop->bBackground?RogueWorldProjection::TowardCamera()*-3000.:FVector::ZeroVector);
        const FVector ExpectedCenter=Prop->GetActorTransform().TransformPosition(Local);
        const FVector At=Piece->GetComponentLocation();
        // Engine Plane spans 100 local units. MakeFromZX(TowardCamera,Right)
        // maps its +X to screen right and +Y to screen DOWN. Negating +Y would
        // measure up against down (a false 2*3*1920/1500 = 7.68 pixel error).
        // Use actual component spans so a wrong mesh scale/rotation cannot pass
        // merely because its normalized direction vectors have the right sign.
        const FTransform& ActualTransform=Piece->GetComponentTransform();
        const FTransform& ActorTransform=Prop->GetActorTransform();
        FVector2D Screen=FVector2D::ZeroVector,ExpectedScreen=FVector2D::ZeroVector;
        FVector2D RightScreen=FVector2D::ZeroVector,DownScreen=FVector2D::ZeroVector;
        FVector2D ExpectedRightScreen=FVector2D::ZeroVector,ExpectedDownScreen=FVector2D::ZeroVector;
        const bool Projected=Prop->NativeSize.X>0.&&Prop->NativeSize.Y>0.&&
            PC->ProjectWorldLocationToScreen(At,Screen,false)&&
            PC->ProjectWorldLocationToScreen(ExpectedCenter,ExpectedScreen,false)&&
            PC->ProjectWorldLocationToScreen(At+ActualTransform.TransformVector(FVector(100,0,0)),RightScreen,false)&&
            PC->ProjectWorldLocationToScreen(At+ActualTransform.TransformVector(FVector(0,100,0)),DownScreen,false)&&
            PC->ProjectWorldLocationToScreen(ExpectedCenter+ActorTransform.TransformVector(RogueWorldProjection::Right()*Size.X),ExpectedRightScreen,false)&&
            PC->ProjectWorldLocationToScreen(ExpectedCenter+ActorTransform.TransformVector(RogueWorldProjection::Down()*Size.Y),ExpectedDownScreen,false);
        const double RegistrationError=(Screen-ExpectedScreen).Size();
        const FVector2D RightSpan=RightScreen-Screen,DownSpan=DownScreen-Screen;
        const FVector2D ExpectedRightSpan=ExpectedRightScreen-ExpectedScreen,ExpectedDownSpan=ExpectedDownScreen-ExpectedScreen;
        const FVector2D RightPixel=RightSpan/FMath::Max(.001,Prop->NativeSize.X),DownPixel=DownSpan/FMath::Max(.001,Prop->NativeSize.Y);
        const FVector2D ExpectedRightPixel=ExpectedRightSpan/FMath::Max(.001,Prop->NativeSize.X),ExpectedDownPixel=ExpectedDownSpan/FMath::Max(.001,Prop->NativeSize.Y);
        const double GridError=FMath::Max((RightPixel-ExpectedRightPixel).Size(),(DownPixel-ExpectedDownPixel).Size());
        const double SpanError=FMath::Max((RightSpan-ExpectedRightSpan).Size(),(DownSpan-ExpectedDownSpan).Size());
        const bool LayerPassed=Projected&&RegistrationError<.1&&GridError<.1&&SpanError<.1;
        Passed&=LayerPassed;MaxError=FMath::Max(MaxError,RegistrationError);
        MaxGridError=FMath::Max(MaxGridError,GridError);MaxSpanError=FMath::Max(MaxSpanError,SpanError);++Count;
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("name"),Prop->LayerId.ToString());
        Row->SetStringField(TEXT("actor"),Prop->GetPathName());Row->SetArrayField(TEXT("foot_world"),XYZ(Prop->GetActorLocation()));
        Row->SetArrayField(TEXT("actor_scale"),XYZ(Prop->GetActorScale3D()));Row->SetArrayField(TEXT("native_size"),XY(Prop->NativeSize));
        Row->SetArrayField(TEXT("pivot"),XY(Prop->Pivot));Row->SetArrayField(TEXT("actual_center_screen"),XY(Screen));
        Row->SetArrayField(TEXT("expected_center_screen"),XY(ExpectedScreen));
        Row->SetNumberField(TEXT("registration_error_screen_pixels"),RegistrationError);
        Row->SetNumberField(TEXT("logical_pixel_basis_error_screen_pixels"),GridError);
        Row->SetStringField(TEXT("plane_axis_convention"),TEXT("Engine Plane +X is image right; +Y is image down; both spans include component and editable actor transforms"));
        Row->SetArrayField(TEXT("actual_logical_right_screen_pixels"),XY(RightPixel));
        Row->SetArrayField(TEXT("actual_logical_down_screen_pixels"),XY(DownPixel));
        Row->SetArrayField(TEXT("expected_logical_right_screen_pixels"),XY(ExpectedRightPixel));
        Row->SetArrayField(TEXT("expected_logical_down_screen_pixels"),XY(ExpectedDownPixel));
        Row->SetNumberField(TEXT("image_plane_span_error_screen_pixels"),SpanError);
        Row->SetStringField(TEXT("sampling"),Prop->bGoldenLight?TEXT("Original analytic material"):Prop->bBackground?TEXT("Unchanged approved background detail"):TEXT("Native grid in per-layer material"));
        Row->SetBoolField(TEXT("passed"),LayerPassed);Layers.Add(MakeShared<FJsonValueObject>(Row));
    }
    Passed&=Count==RogueLobbyAuthoredAudit::ExpectedActors;
    Result->SetArrayField(TEXT("layers"),Layers);Result->SetNumberField(TEXT("actors_measured"),Count);
    Result->SetNumberField(TEXT("maximum_registration_error_screen_pixels"),MaxError);
    Result->SetNumberField(TEXT("maximum_logical_pixel_basis_error_screen_pixels"),MaxGridError);
    Result->SetNumberField(TEXT("maximum_image_plane_span_error_screen_pixels"),MaxSpanError);
    Result->SetBoolField(TEXT("passed"),Passed);return Result;
}

}

TSharedRef<FJsonObject> RogueLobbyAngleAudit::Measure(ARogueGameMode* Game,ARoguePlayerController* Controller,bool& bPassed)
{
    auto Report=MakeShared<FJsonObject>();bPassed=false;
    Report->SetStringField(TEXT("method"),TEXT("Actual active camera ProjectWorldLocationToScreen of fixed world X, Y and Z rays; no camera changes"));
    Report->SetStringField(TEXT("ground_support_method"),TEXT("Analytical authored FloorOutline containment at Z=0; separate engine_ground_trace_observations records actual physical-query hits or misses"));
    Report->SetStringField(TEXT("passed_scope"),TEXT("Actual active camera basis and registered presentation geometry; engine support observations and independently measured painted-edge residuals remain separately scoped"));
    Report->SetNumberField(TEXT("expected_ground_angle_degrees"),ExpectedGroundAngle);
    Report->SetNumberField(TEXT("tolerance_degrees"),AngleAuditTolerance);
    if(!Game||!Game->Hero||!Game->Hero->Camera||!Controller||!Controller->PlayerCameraManager)
    {Report->SetStringField(TEXT("error"),TEXT("Active lobby hero/controller/camera unavailable"));Report->SetBoolField(TEXT("passed"),false);return Report;}
    Controller->PlayerCameraManager->UpdateCamera(0.f);
    const auto* Camera=Game->Hero->Camera.Get();
    const auto& POV=Controller->PlayerCameraManager->GetCameraCacheView();
    int32 Width=0,Height=0;Controller->GetViewportSize(Width,Height);
    Report->SetArrayField(TEXT("viewport_pixels"),{MakeShared<FJsonValueNumber>(Width),MakeShared<FJsonValueNumber>(Height)});
    Report->SetStringField(TEXT("projection_mode"),POV.ProjectionMode==ECameraProjectionMode::Orthographic?TEXT("Orthographic"):TEXT("Perspective"));
    Report->SetNumberField(TEXT("active_camera_fov_degrees"),POV.FOV);
    Report->SetNumberField(TEXT("active_camera_orthographic_width"),POV.OrthoWidth);
    Report->SetNumberField(TEXT("active_camera_aspect_ratio"),POV.AspectRatio);
    Report->SetBoolField(TEXT("active_camera_constrains_aspect_ratio"),POV.bConstrainAspectRatio);
    Report->SetArrayField(TEXT("active_camera_rotation_pitch_yaw_roll"),{MakeShared<FJsonValueNumber>(POV.Rotation.Pitch),MakeShared<FJsonValueNumber>(POV.Rotation.Yaw),MakeShared<FJsonValueNumber>(POV.Rotation.Roll)});
    Report->SetArrayField(TEXT("active_camera_location_world"),XYZ(POV.Location));
    Report->SetArrayField(TEXT("component_camera_rotation_pitch_yaw_roll"),{MakeShared<FJsonValueNumber>(Camera->GetComponentRotation().Pitch),MakeShared<FJsonValueNumber>(Camera->GetComponentRotation().Yaw),MakeShared<FJsonValueNumber>(Camera->GetComponentRotation().Roll)});
    const FVector Origin=Game->Hero->GetActorLocation();
    FVector2D OriginScreen=FVector2D::ZeroVector;
    const bool OriginProjected=Controller->ProjectWorldLocationToScreen(Origin,OriginScreen,false);
    Report->SetArrayField(TEXT("origin_world"),XYZ(Origin));Report->SetArrayField(TEXT("origin_screen_pixels"),XY(OriginScreen));
    Report->SetBoolField(TEXT("origin_on_authored_floor"),RogueLobbyLayout::IsWalkable(Origin));
    Report->SetNumberField(TEXT("world_ray_length"),RayLength);
    TArray<TSharedPtr<FJsonValue>> Rays;
    const FVector Directions[]={FVector::ForwardVector,FVector::RightVector,FVector::UpVector};
    const TCHAR* Names[]={TEXT("WorldX"),TEXT("WorldY"),TEXT("WorldZ")};
    const double Expected[]={-ExpectedGroundAngle,ExpectedGroundAngle,-90.};
    bool Passed=OriginProjected&&Width>0&&Height>0&&POV.ProjectionMode==ECameraProjectionMode::Orthographic&&
        FMath::IsNearlyEqual(POV.OrthoWidth,RogueLobbyLayout::CameraWidth,.01f)&&POV.bConstrainAspectRatio&&
        FMath::IsNearlyEqual(POV.AspectRatio,RogueLobbyLayout::CameraAspect,.0001f);
    for(int32 Index=0;Index<3;++Index)
    {
        const FVector Endpoint=Origin+Directions[Index]*RayLength;FVector2D Screen=FVector2D::ZeroVector;
        const bool Projected=OriginProjected&&Controller->ProjectWorldLocationToScreen(Endpoint,Screen,false);
        const FVector2D Delta=Screen-OriginScreen;
        const double Angle=FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X));
        const double Error=FMath::Abs(FMath::FindDeltaAngleDegrees(Angle,Expected[Index]));
        const bool RayPassed=Projected&&Delta.Size()>1.&&Error<=AngleAuditTolerance;
        auto Ray=MakeShared<FJsonObject>();Ray->SetStringField(TEXT("axis"),Names[Index]);
        Ray->SetArrayField(TEXT("endpoint_world"),XYZ(Endpoint));Ray->SetArrayField(TEXT("endpoint_screen_pixels"),XY(Screen));
        Ray->SetArrayField(TEXT("screen_delta_pixels"),XY(Delta));Ray->SetNumberField(TEXT("angle_degrees_screen_y_down"),Angle);
        Ray->SetNumberField(TEXT("absolute_angle_degrees"),FMath::Abs(Angle));Ray->SetNumberField(TEXT("expected_angle_degrees_screen_y_down"),Expected[Index]);
        Ray->SetNumberField(TEXT("absolute_error_degrees"),Error);Ray->SetBoolField(TEXT("projected"),Projected);
        Ray->SetBoolField(TEXT("passed"),RayPassed);
        if(Index<2)Ray->SetBoolField(TEXT("endpoint_on_authored_floor"),RogueLobbyLayout::IsWalkable(Endpoint));
        Rays.Add(MakeShared<FJsonValueObject>(Ray));Passed&=RayPassed;
    }
    Report->SetArrayField(TEXT("rays"),Rays);
    // Navigation uses the authored polygon and native blocker resolver. These
    // are genuine engine queries, recorded separately from projected world rays;
    // a render-only floor may correctly produce no visibility collision hit.
    auto Support=MakeShared<FJsonObject>();
    Support->SetStringField(TEXT("method"),TEXT("UWorld::LineTraceSingleByChannel, complex ECC_Visibility, vertical +/-500 world units; walking hero ignored"));
    Support->SetStringField(TEXT("scope"),TEXT("Observed physical-query support only; hits do not replace analytic walkability or certify painted asset edges. Misses remain explicit and do not become synthetic floor hits."));
    TArray<TSharedPtr<FJsonValue>> Queries;int32 FloorHits=0;
    const FVector Points[]={Origin,RogueLobbyLayout::RingCenter(),RogueLobbyLayout::StationApproach(0),RogueLobbyLayout::StationApproach(3)};
    const TCHAR* PointNames[]={TEXT("Arrival"),TEXT("Centerpiece center"),TEXT("Departure approach"),TEXT("Campfire approach")};
    for(int32 Index=0;Index<UE_ARRAY_COUNT(Points);++Index)
    {
        const FVector Start=Points[Index]+FVector(0,0,500),End=Points[Index]-FVector(0,0,500);
        FCollisionQueryParams Params(SCENE_QUERY_STAT(RogueLobbySupportAudit),true);Params.AddIgnoredActor(Game->Hero);
        FHitResult Hit;const bool bHit=Game->GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Params);
        const auto* Component=Hit.GetComponent();const bool bFloorHit=bHit&&Component&&Component->ComponentHasTag(TEXT("SanctuaryFloor"));
        auto Query=MakeShared<FJsonObject>();Query->SetStringField(TEXT("name"),PointNames[Index]);
        Query->SetArrayField(TEXT("start_world"),XYZ(Start));Query->SetArrayField(TEXT("end_world"),XYZ(End));
        Query->SetBoolField(TEXT("analytically_walkable"),RogueLobbyLayout::IsWalkable(Points[Index]));
        Query->SetBoolField(TEXT("blocking_hit"),bHit);Query->SetBoolField(TEXT("hit_component_is_tagged_floor"),bFloorHit);
        if(bHit)
        {
            Query->SetArrayField(TEXT("impact_point_world"),XYZ(Hit.ImpactPoint));Query->SetArrayField(TEXT("impact_normal_world"),XYZ(Hit.ImpactNormal));
            Query->SetStringField(TEXT("actor"),GetNameSafe(Hit.GetActor()));Query->SetStringField(TEXT("component"),GetNameSafe(Component));
            Query->SetNumberField(TEXT("distance_world"),Hit.Distance);
            if(Component)
            {
                TArray<TSharedPtr<FJsonValue>> Tags;for(const FName Tag:Component->ComponentTags)Tags.Add(MakeShared<FJsonValueString>(Tag.ToString()));
                Query->SetArrayField(TEXT("component_tags"),Tags);
            }
        }
        else Query->SetStringField(TEXT("observation"),TEXT("No engine visibility hit; analytical containment above remains a separate computed result"));
        FloorHits+=bFloorHit?1:0;Queries.Add(MakeShared<FJsonValueObject>(Query));
    }
    Support->SetArrayField(TEXT("queries"),Queries);Support->SetNumberField(TEXT("query_count"),Queries.Num());
    Support->SetNumberField(TEXT("tagged_floor_hit_count"),FloorHits);
    Support->SetBoolField(TEXT("all_queries_hit_tagged_floor"),FloorHits==Queries.Num());
    Report->SetObjectField(TEXT("engine_ground_trace_observations"),Support);
    bool RegistrationPassed=false;
    Report->SetObjectField(TEXT("authored_actor_registration"),MeasureAuthoredRegistration(Game,Controller,RegistrationPassed));
    Passed&=RegistrationPassed;
    Report->SetBoolField(TEXT("painted_mosaic_is_exact_world_square"),false);
    Report->SetStringField(TEXT("mosaic_scope"),TEXT("The visible mosaic belongs to the unchanged selected background. Actor registration and camera checks do not certify its painted edges as an exact world square."));
    Report->SetBoolField(TEXT("passed"),Passed);bPassed=Passed;return Report;
}

bool RogueLobbyAngleAudit::IsDiagnosticRequested()
{return FParse::Param(FCommandLine::Get(),TEXT("RogueLobbyAngleAudit"));}

bool RogueLobbyAngleAudit::DrawDiagnostic(ARogueGameMode* Game,ARoguePlayerController* Controller)
{
    if(!IsDiagnosticRequested()||!Game||!Game->Hero||!Controller||!Game->GetWorld())return false;
    UWorld* World=Game->GetWorld();FlushPersistentDebugLines(World);
    const FVector Origin=Game->Hero->GetActorLocation()+FVector(0,0,1);
    const auto Segment=[&](FVector From,FVector To,FColor Color,float Thickness)
    {
        if(RogueLobbyLayout::IsWalkable(From)&&RogueLobbyLayout::IsWalkable(To))
            DrawDebugLine(World,From,To,Color,true,-1.f,0,Thickness);
    };
    // Subdivide support checks so no grid segment crosses a non-walkable notch.
    for(int32 Row=-3;Row<=3;++Row)for(int32 Step=-24;Step<24;++Step)
    {
        const double A=Step*25.,B=(Step+1)*25.,Offset=Row*100.;
        Segment(Origin+FVector(A,Offset,0),Origin+FVector(B,Offset,0),FColor(65,100,150),.75f);
        Segment(Origin+FVector(Offset,A,0),Origin+FVector(Offset,B,0),FColor(65,100,150),.75f);
    }
    DrawDebugDirectionalArrow(World,Origin,Origin+FVector(RayLength,0,0),16,FColor::Red,true,-1.f,0,2.f);
    DrawDebugDirectionalArrow(World,Origin,Origin+FVector(0,RayLength,0),16,FColor::Green,true,-1.f,0,2.f);
    DrawDebugDirectionalArrow(World,Origin,Origin+FVector(0,0,RayLength),16,FColor::Blue,true,-1.f,0,2.f);
    return true;
}

void RogueLobbyAngleAudit::ClearDiagnostic(UWorld* World)
{if(World&&IsDiagnosticRequested())FlushPersistentDebugLines(World);}
