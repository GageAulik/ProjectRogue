#pragma once

// Diagnostic capture only. No runtime scenery is replaced by these PNGs.
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueLobbyLayout.h"
#include "RogueWorldProjection.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
#include "RenderingThread.h"
#include "Math/OrthoMatrix.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "PipelineStateCache.h"
#include "ShaderPipelineCache.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

namespace RogueDimensionalNativeBake
{
struct FFamily {const TCHAR* Name;int32 Station,Width,Height;};
inline TConstArrayView<FFamily> Families()
{
    static const FFamily Values[]={{TEXT("Monument"),8,256,312},{TEXT("Library"),6,200,224},
        {TEXT("Equipment"),2,224,200},{TEXT("Merchant"),4,296,272},
        {TEXT("Chest"),1,160,128},{TEXT("Portal"),0,160,264},
        {TEXT("Canopy"),7,336,384}};
    return MakeArrayView(Values);
}
inline FString RequestedFamily()
{
    FString Name;FParse::Value(FCommandLine::Get(),TEXT("RogueDimensionalNativeFamily="),Name);
    Name.TrimStartAndEndInline();return Name;
}
inline TArray<FFamily> SelectedFamilies()
{
    const FString Requested=RequestedFamily();TArray<FFamily> Out;
    for(const FFamily& Family:Families())
        if(Requested.IsEmpty()||Requested.Equals(Family.Name,ESearchCase::IgnoreCase))Out.Add(Family);
    return Out;
}
inline TArray<TSharedPtr<FJsonValue>> Numbers(std::initializer_list<double> Values)
{
    TArray<TSharedPtr<FJsonValue>> Out;
    for(double V:Values)Out.Add(MakeShared<FJsonValueNumber>(V));
    return Out;
}
inline bool SaveJSON(const TSharedRef<FJsonObject>& Object,const FString& Path)
{
    FString Text;
    const auto Writer=TJsonWriterFactory<>::Create(&Text);
    return FJsonSerializer::Serialize(Object,Writer)&&FFileHelper::SaveStringToFile(Text,*Path);
}
inline TArray<UProceduralMeshComponent*> Components(ARogueArena* Arena,const TCHAR* Family)
{
    TArray<UProceduralMeshComponent*> Out;
    const FString Prefix=FString(TEXT("Dimensional"))+Family;
    TInlineComponentArray<UProceduralMeshComponent*> All(Arena);
    for(auto* Body:All)
    {
        if(!Body||!Body->IsRegistered()||!Body->ComponentHasTag(TEXT("LobbyDimensionalGeometry")))continue;
        for(FName Tag:Body->ComponentTags)
            if(Tag.ToString().StartsWith(Prefix)){Out.Add(Body);break;}
    }
    return Out;
}
inline bool ResourcesReady(ARogueArena* Arena)
{
    if(!FApp::CanEverRender()||!Arena->GetWorld()||!Arena->GetWorld()->Scene)return false;
    const auto Selected=SelectedFamilies();if(Selected.IsEmpty())return false;
    for(const FFamily& Family:Selected)
    {
        const auto Bodies=Components(Arena,Family.Name);
        if(Bodies.IsEmpty())return false;
        for(auto* Body:Bodies)
        {
            if(!Body->IsRenderStateCreated())return false;
            auto* MID=Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0));
            auto* Atlas=MID?Cast<UTexture2D>(MID->K2_GetTextureParameterValue(TEXT("AtlasTexture"))):nullptr;
            if(!Atlas||!Atlas->GetResource())return false;
            const auto Imported=Atlas->GetImportedSize();
            if(Imported.X<=0||Imported.Y<=0||Atlas->GetSizeX()!=Imported.X||Atlas->GetSizeY()!=Imported.Y)return false;
        }
    }
    // Avoid the asynchronous compiling placeholder that earlier reported32².
    const TCHAR* Textures[]={
        TEXT("/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMerchantWood64.T_ApprovedMerchantWood64"),
        TEXT("/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMerchantCloth64.T_ApprovedMerchantCloth64"),
        TEXT("/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedStoneFaces64.T_ApprovedStoneFaces64")};
    for(const TCHAR* Path:Textures)
    {
        auto* Texture=LoadObject<UTexture2D>(nullptr,Path);
        if(!Texture||!Texture->GetResource())return false;
        const auto Imported=Texture->GetImportedSize();
        if(Imported.X<=0||Imported.Y<=0||Texture->GetSizeX()!=Imported.X||Texture->GetSizeY()!=Imported.Y)return false;
    }
    return true;
}
inline TSharedRef<FJsonObject> BakeFamily(ARogueArena* Arena,const FFamily& Family,const FString& Folder)
{
    auto Record=MakeShared<FJsonObject>();
    Record->SetStringField(TEXT("family"),Family.Name);
    Record->SetBoolField(TEXT("passed"),false);
    Record->SetArrayField(TEXT("native_dimensions"),Numbers({double(Family.Width),double(Family.Height)}));
    const FString Guide=FPaths::ProjectDir()/TEXT("ArtSource/LobbyRestart/MirroredRed-20261009/Guides")/
        FString::Printf(TEXT("%s-Projection%dx%d.json"),Family.Name,Family.Width,Family.Height);
    Record->SetStringField(TEXT("guide_json"),FPaths::ConvertRelativePathToFull(Guide));
    FString GuideText;TSharedPtr<FJsonObject> GuideObject;
    if(!FFileHelper::LoadFileToString(GuideText,*Guide)||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(GuideText),GuideObject)||!GuideObject.IsValid())
    {Record->SetStringField(TEXT("error"),TEXT("Exact construction guide could not be read"));return Record;}
    const TArray<TSharedPtr<FJsonValue>>* PivotValues=nullptr;
    const TArray<TSharedPtr<FJsonValue>>* CanvasValues=nullptr;
    double Density=0,Pitch=0,Yaw=0;
    if(!GuideObject->TryGetArrayField(TEXT("ground_center_native"),PivotValues)||PivotValues->Num()!=2||
        !GuideObject->TryGetArrayField(TEXT("native_canvas"),CanvasValues)||CanvasValues->Num()!=2||
        !GuideObject->TryGetNumberField(TEXT("shared_world_units_per_native_pixel"),Density)||
        !GuideObject->TryGetNumberField(TEXT("camera_pitch"),Pitch)||!GuideObject->TryGetNumberField(TEXT("camera_yaw"),Yaw)||
        !FMath::IsNearlyEqual(Density,2.34375,1.e-8)||Pitch!=-50.||Yaw!=-45.||
        (*CanvasValues)[0]->AsNumber()!=Family.Width||(*CanvasValues)[1]->AsNumber()!=Family.Height)
    {Record->SetStringField(TEXT("error"),TEXT("Guide camera/canvas/density/pivot contract mismatch"));return Record;}
    const FVector2D Pivot((*PivotValues)[0]->AsNumber(),(*PivotValues)[1]->AsNumber());
    if(!FMath::IsFinite(Pivot.X)||!FMath::IsFinite(Pivot.Y)||Pivot.X<0||Pivot.X>Family.Width||Pivot.Y<0||Pivot.Y>Family.Height)
    {Record->SetStringField(TEXT("error"),TEXT("Invalid guide ground center"));return Record;}
    const auto Bodies=Components(Arena,Family.Name);
    if(Bodies.IsEmpty()){Record->SetStringField(TEXT("error"),TEXT("No registered dimensional family groups"));return Record;}
    const FVector Foot=Arena->GetActorTransform().TransformPosition(RogueLobbyLayout::StationFoot(Family.Station));
    const FVector Right=RogueWorldProjection::Right(),Up=RogueWorldProjection::Up();
    // Foot appears at the actual guide crosshair, rather than assuming a
    // bottom-center pivot or fitting/recentering the silhouette after capture.
    const FVector Center=Foot-Right*((Pivot.X-Family.Width*.5)*Density)+Up*((Pivot.Y-Family.Height*.5)*Density);
    const FVector Camera=Center+RogueWorldProjection::TowardCamera()*1000.f;
    Record->SetArrayField(TEXT("ground_center_native"),Numbers({Pivot.X,Pivot.Y}));
    Record->SetArrayField(TEXT("ground_center_uv"),Numbers({Pivot.X/Family.Width,Pivot.Y/Family.Height}));
    Record->SetArrayField(TEXT("station_foot_world"),Numbers({Foot.X,Foot.Y,Foot.Z}));
    Record->SetArrayField(TEXT("capture_frame_center_world"),Numbers({Center.X,Center.Y,Center.Z}));
    Record->SetArrayField(TEXT("capture_camera_world"),Numbers({Camera.X,Camera.Y,Camera.Z}));
    Record->SetArrayField(TEXT("capture_camera_pitch_yaw_roll"),Numbers({-50,-45,0}));
    Record->SetNumberField(TEXT("orthographic_width"),Family.Width*Density);
    Record->SetNumberField(TEXT("world_units_per_native_pixel"),Density);
    Record->SetStringField(TEXT("sampling"),TEXT("Direct SceneCapture2D raster at exact native canvas; no supersampling, scaling, cropping or downsampling"));
    Record->SetStringField(TEXT("pixel_coordinate_convention"),TEXT("Continuous canvas edges0..width/height; texel samples at X+.5,Y+.5"));
    Record->SetStringField(TEXT("alpha_conversion"),TEXT("SCS_SceneColorHDR inverse opacity, ReadPixels linear RGB to sRGB, A=255-inverseOpacity"));
    auto* Capture=NewObject<USceneCaptureComponent2D>(Arena);
    auto* Target=NewObject<UTextureRenderTarget2D>(Capture);
    Target->ClearColor=FLinearColor(0,0,0,1); // Inverse opacity1 becomes genuine foreground alpha0.
    Target->Filter=TF_Nearest;Target->bAutoGenerateMips=false;
    Target->InitCustomFormat(Family.Width,Family.Height,PF_FloatRGBA,true);
    Target->UpdateResourceImmediate(true);
    Capture->TextureTarget=Target;
    Capture->ProjectionType=ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth=Family.Width*Density;
    Capture->bAutoCalculateOrthoPlanes=false;Capture->bUpdateOrthoPlanes=false;
    Capture->bUseCustomProjectionMatrix=true;
    Capture->CustomProjectionMatrix=FReversedZOrthoMatrix(Family.Width*Density*.5,Family.Height*Density*.5,1./3999.,-1.);
    Capture->CaptureSource=SCS_SceneColorHDR;
    Capture->CompositeMode=SCCM_Overwrite;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;
    Capture->bAlwaysPersistRenderingState=true;Capture->bEnableOrthographicTiling=false;
    Capture->PostProcessBlendWeight=0.f;
    Capture->ShowFlags.SetAntiAliasing(false);Capture->ShowFlags.SetTemporalAA(false);
    Capture->ShowFlags.SetMotionBlur(false);Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetEyeAdaptation(false);Capture->ShowFlags.SetTonemapper(false);
    Capture->ShowFlags.SetPostProcessing(false);Capture->ShowFlags.SetScreenPercentage(false);
    Capture->ShowFlags.SetLighting(false);Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetAtmosphere(false);Capture->ShowFlags.SetVolumetricFog(false);
    Capture->SetWorldLocationAndRotation(Camera,RogueWorldProjection::CameraRotation());
    Arena->AddInstanceComponent(Capture);Capture->RegisterComponent();
    TArray<TSharedPtr<FJsonValue>> GroupRecords;
    TArray<TPair<UMaterialInstanceDynamic*,float>> Visibility;
    FVector2D Lo(DBL_MAX,DBL_MAX),Hi(-DBL_MAX,-DBL_MAX);
    int32 VertexCount=0;
    for(auto* Body:Bodies)
    {
        Capture->ShowOnlyComponent(Body);
        auto G=MakeShared<FJsonObject>();G->SetStringField(TEXT("component"),Body->GetName());
        TArray<TSharedPtr<FJsonValue>> Tags;
        for(FName Tag:Body->ComponentTags)Tags.Add(MakeShared<FJsonValueString>(Tag.ToString()));
        G->SetArrayField(TEXT("tags"),Tags);G->SetStringField(TEXT("material"),GetPathNameSafe(Body->GetMaterial(0)));
        if(auto* MID=Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0)))
        {
            Visibility.Emplace(MID,MID->K2_GetScalarParameterValue(TEXT("ForegroundVisibility")));
            G->SetStringField(TEXT("atlas_texture"),GetPathNameSafe(MID->K2_GetTextureParameterValue(TEXT("AtlasTexture"))));
            const FLinearColor Tint=MID->K2_GetVectorParameterValue(TEXT("Tint"));
            G->SetArrayField(TEXT("tint"),Numbers({Tint.R,Tint.G,Tint.B,Tint.A}));
            G->SetNumberField(TEXT("emissive_scale"),MID->K2_GetScalarParameterValue(TEXT("EmissiveScale")));
            G->SetNumberField(TEXT("foreground_visibility_before_capture"),Visibility.Last().Value);
            MID->SetScalarParameterValue(TEXT("ForegroundVisibility"),1.f);
        }
        for(int32 Section=0;Section<Body->GetNumSections();++Section)
            if(const auto* Mesh=Body->GetProcMeshSection(Section))for(const auto& V:Mesh->ProcVertexBuffer)
            {
                const FVector World=Body->GetComponentTransform().TransformPosition(FVector(V.Position));
                const FVector D=World-Center;
                const FVector2D Pixel(Family.Width*.5+FVector::DotProduct(D,Right)/Density,
                    Family.Height*.5-FVector::DotProduct(D,Up)/Density);
                Lo.X=FMath::Min(Lo.X,Pixel.X);Lo.Y=FMath::Min(Lo.Y,Pixel.Y);
                Hi.X=FMath::Max(Hi.X,Pixel.X);Hi.Y=FMath::Max(Hi.Y,Pixel.Y);++VertexCount;
            }
        GroupRecords.Add(MakeShared<FJsonValueObject>(G));
    }
    Record->SetArrayField(TEXT("groups"),GroupRecords);Record->SetNumberField(TEXT("registered_group_count"),Bodies.Num());
    Record->SetNumberField(TEXT("mesh_vertex_count"),VertexCount);
    Record->SetArrayField(TEXT("projected_mesh_vertex_bounds_native"),Numbers({Lo.X,Lo.Y,Hi.X,Hi.Y}));
    const bool GeometryContained=VertexCount>0&&Lo.X>=-.01&&Lo.Y>=-.01&&Hi.X<=Family.Width+.01&&Hi.Y<=Family.Height+.01;
    Record->SetBoolField(TEXT("capture_frame_contains_all_mesh_vertices"),GeometryContained);
    // Warm the independent capture view; both raster passes are native size.
    FlushRenderingCommands();Capture->CaptureScene();FlushRenderingCommands();
    Capture->CaptureScene();FlushRenderingCommands();
    TArray<FColor> Pixels;FReadSurfaceDataFlags ReadFlags(RCM_UNorm);
    ReadFlags.SetLinearToGamma(true);
    auto* Resource=Target->GameThread_GetRenderTargetResource();
    const bool Read=Resource&&Resource->ReadPixels(Pixels,ReadFlags)&&Pixels.Num()==Family.Width*Family.Height;
    for(const auto& Pair:Visibility)Pair.Key->SetScalarParameterValue(TEXT("ForegroundVisibility"),Pair.Value);
    Capture->DestroyComponent();Arena->RemoveInstanceComponent(Capture);
    Record->SetBoolField(TEXT("readback_succeeded"),Read);
    if(!Read){Record->SetStringField(TEXT("error"),TEXT("Native float render target readback failed"));return Record;}
    int32 Transparent=0,Opaque=0,Partial=0,MinX=Family.Width,MinY=Family.Height,MaxX=-1,MaxY=-1;
    int32 TransparentRGBMax=0;
    for(int32 Y=0;Y<Family.Height;++Y)for(int32 X=0;X<Family.Width;++X)
    {
        FColor& P=Pixels[Y*Family.Width+X];P.A=255-P.A;
        if(P.A==0){++Transparent;TransparentRGBMax=FMath::Max(TransparentRGBMax,int32(FMath::Max3(P.R,P.G,P.B)));}
        else
        {
            if(P.A==255)++Opaque;else ++Partial;
            MinX=FMath::Min(MinX,X);MinY=FMath::Min(MinY,Y);MaxX=FMath::Max(MaxX,X);MaxY=FMath::Max(MaxY,Y);
        }
    }
    const bool CornersTransparent=Pixels[0].A==0&&Pixels[Family.Width-1].A==0&&
        Pixels[(Family.Height-1)*Family.Width].A==0&&Pixels.Last().A==0;
    Record->SetNumberField(TEXT("transparent_pixels"),Transparent);Record->SetNumberField(TEXT("opaque_pixels"),Opaque);
    Record->SetNumberField(TEXT("partial_alpha_pixels"),Partial);Record->SetNumberField(TEXT("transparent_rgb_max"),TransparentRGBMax);
    Record->SetBoolField(TEXT("four_corners_transparent"),CornersTransparent);
    Record->SetArrayField(TEXT("alpha_bounds_exclusive"),Numbers({double(MinX),double(MinY),double(MaxX+1),double(MaxY+1)}));
    Record->SetArrayField(TEXT("transparent_margins_left_top_right_bottom"),Numbers({double(MinX),double(MinY),double(Family.Width-1-MaxX),double(Family.Height-1-MaxY)}));
    const FString PNG=Folder/(FString(Family.Name)+TEXT("-Native.png"));TArray64<uint8> Bytes;
    FImageUtils::PNGCompressImageArray(Family.Width,Family.Height,TArrayView64<const FColor>(Pixels.GetData(),Pixels.Num()),Bytes);
    const bool Saved=!Bytes.IsEmpty()&&FFileHelper::SaveArrayToFile(Bytes,*PNG);
    Record->SetStringField(TEXT("png"),FPaths::ConvertRelativePathToFull(PNG));
    Record->SetBoolField(TEXT("png_saved"),Saved);
    const bool Margins=MinX>0&&MinY>0&&MaxX<Family.Width-1&&MaxY<Family.Height-1;
    Record->SetBoolField(TEXT("genuine_transparent_margin"),Transparent>0&&CornersTransparent&&Margins);
    Record->SetBoolField(TEXT("passed"),Saved&&Opaque>0&&Transparent>0&&CornersTransparent&&Margins&&GeometryContained);
    UE_LOG(LogTemp,Display,TEXT("DimensionalNativeBake family=%s canvas=%dx%d groups=%d vertices=%d opaque=%d transparent=%d margins=%d passed=%d png=%s"),
        Family.Name,Family.Width,Family.Height,Bodies.Num(),VertexCount,Opaque,Transparent,int32(Margins),int32(Record->GetBoolField(TEXT("passed"))),*PNG);
    return Record;
}
inline void Run(ARogueArena* Arena,bool Ready,const TSharedRef<FJsonObject>& Readiness)
{
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Validation/DimensionalPass-20261009/NativeBake");
    IFileManager::Get().MakeDirectory(*Folder,true);
    auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),false);
    Report->SetStringField(TEXT("scope"),TEXT("Diagnostic direct-native captures of approved guide-derived geometry. No runtime sprite replacement or visual-acceptance claim."));
    Report->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    Report->SetNumberField(TEXT("process_id"),FPlatformProcess::GetCurrentProcessId());
    Report->SetBoolField(TEXT("render_resources_ready"),Ready);
    Report->SetObjectField(TEXT("renderer_readiness"),Readiness);
    Report->SetStringField(TEXT("capture_readiness_limit"),TEXT("Startup shader/PSO queues are gated at stable zero. Each independent native capture is warmed twice; its resulting opacity, margins and full projected geometry containment are checked. These checks do not assert human visual acceptance."));
    Report->SetBoolField(TEXT("antialiasing_motionblur_bloom_disabled"),true);
    Report->SetBoolField(TEXT("native_render_no_downsampling"),true);
    const auto Selected=SelectedFamilies();
    Report->SetStringField(TEXT("requested_family_filter"),RequestedFamily());
    Report->SetNumberField(TEXT("eligible_family_count"),Families().Num());
    Report->SetNumberField(TEXT("selected_family_count"),Selected.Num());
    TArray<TSharedPtr<FJsonValue>> SelectedNames;
    for(const auto& Family:Selected)SelectedNames.Add(MakeShared<FJsonValueString>(Family.Name));
    Report->SetArrayField(TEXT("selected_family_names"),SelectedNames);
    Report->SetStringField(TEXT("family_scope"),TEXT("Only selected families are captured and checked; unselected production artwork is not regenerated or certified by this run."));
    TArray<TSharedPtr<FJsonValue>> Records;bool Passed=Ready;
    if(Ready)for(const FFamily& Family:Selected)
    {
        const auto Record=BakeFamily(Arena,Family,Folder);
        Passed&=Record->GetBoolField(TEXT("passed"));Records.Add(MakeShared<FJsonValueObject>(Record));
        const bool MetadataSaved=SaveJSON(Record,Folder/(FString(Family.Name)+TEXT("-Metadata.json")));
        Passed&=MetadataSaved;
    }
    else Report->SetStringField(TEXT("error"),Selected.IsEmpty()?TEXT("Requested native family does not match a registered family"):TEXT("Timed out awaiting selected registered geometry and non-placeholder texture/render resources"));
    Report->SetNumberField(TEXT("captured_family_count"),Records.Num());
    Report->SetArrayField(TEXT("families"),Records);Report->SetBoolField(TEXT("passed"),Passed);
    const bool Saved=SaveJSON(Report,Folder/TEXT("Report.json"));
    UE_LOG(LogTemp,Display,TEXT("DIMENSIONAL NATIVE BAKE COMPLETE: families=%d passed=%d report=%s"),Records.Num(),int32(Passed&&Saved),*(Folder/TEXT("Report.json")));
    FRogueAudio::Shutdown(Arena);FlushRenderingCommands();FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
}
inline void Schedule(ARogueArena* Arena)
{
    if(!Arena||!FParse::Param(FCommandLine::Get(),TEXT("RogueDimensionalNativeBake"))||
        Arena->Tags.Contains(TEXT("DimensionalNativeBakeScheduled")))return;
    Arena->Tags.Add(TEXT("DimensionalNativeBakeScheduled"));
    UGameplayStatics::SetGamePaused(Arena,false);
    UE_LOG(LogTemp,Display,TEXT("DimensionalNativeBakeSchedule world=%s world_seconds=%.3f paused=%d family_filter=%s selected=%d eligible=%d initial_delay=4.0 poll_interval=0.25 maximum_wall_seconds=60"),
        *GetNameSafe(Arena->GetWorld()),Arena->GetWorld()->GetTimeSeconds(),int32(UGameplayStatics::IsGamePaused(Arena)),*RequestedFamily(),SelectedFamilies().Num(),Families().Num());
    struct FPending {FTimerHandle Timer;int32 Attempts=0;double Started=0,ZeroSince=0,LastLog=0;};
    const auto Pending=MakeShared<FPending>();Pending->Started=FPlatformTime::Seconds();
    auto Delegate=FTimerDelegate::CreateWeakLambda(Arena,[Arena,Pending]()
    {
        ++Pending->Attempts;
        const double Now=FPlatformTime::Seconds();
        const int32 Precompile=PipelineStateCache::GetNumActivePipelinePrecompileTasks();
        const uint32 Precache=PipelineStateCache::NumActivePrecacheRequests();
        const uint32 Pipelines=FShaderPipelineCache::NumPrecompilesRemaining();
        int32 ShaderJobs=0;bool ShaderBusy=false;
#if WITH_EDITOR
        if(GShaderCompilingManager)
        {ShaderJobs=GShaderCompilingManager->GetNumRemainingJobs();ShaderBusy=GShaderCompilingManager->IsCompiling();}
#endif
        const bool Resources=ResourcesReady(Arena);
        const bool Clear=Resources&&Precompile==0&&Precache==0&&Pipelines==0&&ShaderJobs==0&&!ShaderBusy;
        if(!Clear)Pending->ZeroSince=0;
        else if(Pending->ZeroSince==0)Pending->ZeroSince=Now;
        const double Stable=Pending->ZeroSince>0?Now-Pending->ZeroSince:0;
        const bool Ready=Clear&&Stable>=2.;
        if(Pending->Attempts==1||Now-Pending->LastLog>=5.||Ready||Now-Pending->Started>=60.)
        {
            Pending->LastLog=Now;
            UE_LOG(LogTemp,Display,TEXT("DimensionalNativeBakePoll poll=%d elapsed_wall=%.3f world_seconds=%.3f paused=%d resources=%d precompile=%d precache=%u pipelines=%u shaders=%d shader_busy=%d stable_zero=%.3f ready=%d"),
                Pending->Attempts,Now-Pending->Started,Arena->GetWorld()->GetTimeSeconds(),int32(UGameplayStatics::IsGamePaused(Arena)),
                int32(Resources),Precompile,Precache,Pipelines,ShaderJobs,int32(ShaderBusy),Stable,int32(Ready));
        }
        if(!Ready&&!SelectedFamilies().IsEmpty()&&Now-Pending->Started<60.)return;
        auto Gate=MakeShared<FJsonObject>();Gate->SetNumberField(TEXT("elapsed_wall_seconds"),Now-Pending->Started);
        Gate->SetNumberField(TEXT("stable_zero_wall_seconds"),Stable);Gate->SetNumberField(TEXT("polls"),Pending->Attempts);
        Gate->SetNumberField(TEXT("active_pipeline_precompile_tasks"),Precompile);
        Gate->SetNumberField(TEXT("active_precache_requests"),Precache);
        Gate->SetNumberField(TEXT("pipeline_jobs_remaining"),Pipelines);
        Gate->SetNumberField(TEXT("shader_jobs_remaining"),ShaderJobs);
        Gate->SetBoolField(TEXT("shader_compiler_busy"),ShaderBusy);
        Gate->SetBoolField(TEXT("all_actual_atlas_textures_non_placeholder"),Resources);
        Gate->SetStringField(TEXT("atlas_resource_scope"),TEXT("Actual MID atlases in selected families plus the shared native surface textures"));
        Gate->SetNumberField(TEXT("maximum_wall_seconds"),60);
        Arena->GetWorldTimerManager().ClearTimer(Pending->Timer);Run(Arena,Ready,Gate);
    });
    Arena->GetWorldTimerManager().SetTimer(Pending->Timer,Delegate,.25f,true,4.f);
}
}
