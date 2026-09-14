#include "RogueArtPreviewSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArtSpriteComponent.h"
#include "RogueArtPreviewProjection.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/RendererSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
const FVector CourtRight(.70710678,.70710678,0),CourtBack(.70710678,-.70710678,0);
constexpr float HalfWidth=550.f,HalfDepth=430.f,PillarRadius=46.f;
}

void URogueArtPreviewSubsystem::BuildRoom()
{
    Room=GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Room);Room->SetRootComponent(Root);Room->AddInstanceComponent(Root);Root->RegisterComponent();
    UTexture2D* FloorTexture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/ArtPreview/T_ObliqueFloor.T_ObliqueFloor"));
    Floor=NewObject<URogueArtSpriteComponent>(Room);Room->AddInstanceComponent(Floor);Floor->SetupAttachment(Root);Floor->RegisterComponent();
    // Surround the entire bounded court and its diagonal camera frustum with
    // illustrated stone. The square source keeps its proportions, and its
    // world-aligned paving reads diagonally through the oblique camera.
    Floor->SetArt(FloorTexture,FVector2D::ZeroVector,FVector2D(1,1),3400,3400,FLinearColor(.42f,.46f,.44f,1));
    Floor->SetRelativeRotation(FRotator::ZeroRotator);Floor->SetRelativeLocation(FVector(0,0,.1f));Floor->SetTranslucentSortPriority(-100);
    // Keep a consistent slab scale across the larger backdrop. Mirror addressing
    // avoids a hard texture seam without modifying the source painting.
    if(auto* FloorMaterial=Cast<UMaterialInstanceDynamic>(Floor->GetMaterial(0)))
    {FloorMaterial->SetScalarParameterValue(TEXT("UScale"),3.f);FloorMaterial->SetScalarParameterValue(TEXT("VScale"),3.f);}
    UTexture2D* ArchTexture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/ArtPreview/T_ObliqueArch.T_ObliqueArch"));
    Arch=NewObject<URogueArtSpriteComponent>(Room);Room->AddInstanceComponent(Arch);Arch->SetupAttachment(Root);Arch->RegisterComponent();
    Arch->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/ArtPreview/M_ArtPreviewArch.M_ArtPreviewArch")));
    Arch->SetArt(ArchTexture,FVector2D::ZeroVector,FVector2D(1,1),RogueArtPreviewProjection::Width,RogueArtPreviewProjection::Height);
    Arch->SetBoundsScale(2.f); // Includes the material's modest camera-pitch shear.
    Arch->SetTranslucentSortPriority(0);
    Pillars.Reset();
    for(const FVector2D UV:{RogueArtPreviewProjection::LeftFoot(),RogueArtPreviewProjection::RightFoot()})
        Pillars.Add(RogueArtPreviewProjection::GroundFoot(UV));
    UpdateArchitecture();
}

FVector URogueArtPreviewSubsystem::ResolveMovement(const FVector& From,const FVector& To,float Radius) const
{
    Radius=FMath::Max(0.f,Radius);FVector Out(From.X,From.Y,0);
    const FVector Target(To.X,To.Y,0);const int32 Steps=FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(Out,Target)/14.f),1,128);
    const FVector Step=(Target-Out)/Steps;
    for(int32 I=0;I<Steps;++I)
    {
        Out+=Step;
        for(const FVector& Pillar:Pillars)
        {
            FVector Delta=(Out-Pillar).GetSafeNormal2D();const float Minimum=PillarRadius+Radius;
            if(FVector::DistSquared2D(Out,Pillar)<FMath::Square(Minimum))
            {if(Delta.IsNearlyZero())Delta=CourtRight;Out=Pillar+Delta*Minimum;}
        }
        const float X=FMath::Clamp(FVector::DotProduct(Out,CourtRight),-FMath::Max(1.f,HalfWidth-Radius),FMath::Max(1.f,HalfWidth-Radius));
        const float Y=FMath::Clamp(FVector::DotProduct(Out,CourtBack),-FMath::Max(1.f,HalfDepth-Radius),FMath::Max(1.f,HalfDepth-Radius));
        Out=CourtRight*X+CourtBack*Y;
    }
    return Out;
}

void URogueArtPreviewSubsystem::UpdateArchitecture()
{
    if(!Arch)return;
    const auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!Game||!Game->Hero||!PC)return;
    const FRotator Camera=GetCameraRotation();const FRotationMatrix Basis(Camera);
    const FVector Right=Basis.GetUnitAxis(EAxis::Y),Down=-Basis.GetUnitAxis(EAxis::Z);
    const FVector2D AB=RogueArtPreviewProjection::Coefficients(Camera.Pitch);
    Arch->SetRelativeRotation(FRotationMatrix::MakeFromXY(Right,Down).Rotator());
    Arch->SetRelativeLocation(RogueArtPreviewProjection::Center(Camera));
    if(auto* Material=Cast<UMaterialInstanceDynamic>(Arch->GetMaterial(0)))
    {
        Material->SetScalarParameterValue(TEXT("ArchVerticalScale"),AB.X);
        Material->SetScalarParameterValue(TEXT("ArchShear"),AB.Y);
        Material->SetScalarParameterValue(TEXT("ArchWidth"),RogueArtPreviewProjection::Width);
        Material->SetScalarParameterValue(TEXT("ArchHeight"),RogueArtPreviewProjection::Height);
        Material->SetVectorParameterValue(TEXT("ArchWorldDown"),FLinearColor(Down.X,Down.Y,Down.Z,0));
    }
    // Only the presentation changes with pitch. Both foot colliders retain
    // their source-view ground locations, including their different depths.
    const FVector Foot=RogueArtPreviewProjection::GroundAnchor();
    if(PC->PlayerCameraManager)
    {
        const auto* Settings=GetDefault<URendererSettings>();const FVector Center=Arch->Bounds.Origin;
        const FVector View=PC->PlayerCameraManager->GetCameraLocation();float Offset=0;
        if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByDistance)Offset=(Foot-View).Size()-(Center-View).Size();
        else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)Offset=FVector::DotProduct(Foot-Center,Settings->TranslucentSortAxis);
        else Offset=FVector::DotProduct(Foot-Center,PC->PlayerCameraManager->GetCameraRotation().Vector());
        Arch->SetTranslucencySortDistanceOffset(Offset);
    }
    FVector2D Player;FBox2D Screen(ForceInit);
    const bool Projected=PC->ProjectWorldLocationToScreen(Game->Hero->GetActorLocation()+FVector(0,0,55),Player);
    for(int32 Corner=0;Corner<4;++Corner)
    {
        FVector2D Point;
        if(PC->ProjectWorldLocationToScreen(RogueArtPreviewProjection::PaintedPoint(FVector2D(Corner&1?1.:0.,Corner&2?1.:0.),Camera),Point))Screen+=Point;
    }
    bool Obscured=false;
    if(Projected&&FVector::DotProduct(Game->Hero->GetActorLocation()-Foot,CourtBack)>0)
    {
        Obscured=Screen.bIsValid&&Screen.ExpandBy(25).IsInside(Player);
    }
    Arch->SetTint(FLinearColor(1,1,1,Obscured?.42f:1.f));
}
