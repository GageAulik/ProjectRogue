#pragma once

#include "RogueArena.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyProp.h"
#include "RogueCampfireArt.h"
#include "RogueWorldProjection.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

/** Renderer evidence for the saved v6 scene. Authored transforms are read only. */
namespace RogueLobbyAuthoredAudit
{
inline constexpr int32 ExpectedActors=11; // The editor-only player reference is excluded.
inline constexpr int32 ExpectedMeshes=12; // Golden Light owns a ray and a ground ring.

inline bool Collect(UWorld* World,TArray<UStaticMeshComponent*>& Meshes,FString& Reason)
{
    Meshes.Reset();
    bool Active=false;
    for(TActorIterator<ARogueArena> It(World);It;++It)
        Active|=It->bSanctuary&&It->Tags.Contains(TEXT("LobbyAuthoredActive"));
    if(!Active){Reason=TEXT("Waiting for the saved authored lobby scene");return false;}
    const TCHAR* Required[]={TEXT("Background"),TEXT("Portal"),TEXT("Quest"),TEXT("Canopy"),TEXT("Library"),
        TEXT("Rack"),TEXT("Forge"),TEXT("Chest"),TEXT("Hearth"),TEXT("Flame"),TEXT("GoldenLight")};
    TSet<FName> Seen;TMap<FName,int32> Services;
    const auto Ready=[&](UStaticMeshComponent* Mesh)
    {
        return Mesh&&Mesh->IsRegistered()&&Mesh->IsRenderStateCreated()&&Mesh->IsVisible()&&!Mesh->bHiddenInGame&&
            Mesh->GetStaticMesh()&&Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&
            Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
    };
    for(TActorIterator<ARogueLobbyProp> It(World);It;++It)
    {
        auto* Prop=*It;
        if(Prop->LayerId==TEXT("PlayerReference"))
        {
            if(!Prop->IsHidden()){Reason=TEXT("The editor-only scale reference leaked into gameplay");return false;}
            continue;
        }
        if(Seen.Contains(Prop->LayerId)||Prop->LayerId.IsNone())
        {Reason=TEXT("Duplicate or unnamed authored prop");return false;}
        Seen.Add(Prop->LayerId);
        if(Prop->IsHidden()||!Prop->bVisibleInLobby||!Ready(Prop->Body))
        {Reason=TEXT("Authored prop is hidden, unregistered or missing its material: ")+Prop->LayerId.ToString();return false;}
        if(Prop->bInteractionOwner&&!Prop->ServiceId.IsNone())++Services.FindOrAdd(Prop->ServiceId);
        const bool Flame=Prop->LayerId==TEXT("Flame"),Hearth=Prop->LayerId==TEXT("Hearth");
        const auto* CampfireImage=Flame?&RogueCampfireArt::Flame(Prop->GetCampfireFrame()):
            Hearth?&RogueCampfireArt::Hearth():nullptr;
        const FVector2D ExpectedSize=CampfireImage?CampfireImage->NativeSize:Prop->NativeSize;
        const FVector2D ExpectedPivot=CampfireImage?CampfireImage->Pivot:Prop->Pivot;
        const FVector Scale=Prop->Body->GetRelativeScale3D();
        const FVector ExpectedOffset=RogueWorldProjection::AnchorOffset(ExpectedSize.X*ARogueLobbyProp::WorldUnitsPerPixel,
            ExpectedSize.Y*ARogueLobbyProp::WorldUnitsPerPixel,ExpectedPivot)+
            (Prop->bBackground?RogueWorldProjection::TowardCamera()*-3000.f:FVector::ZeroVector);
        if(ExpectedSize.GetMin()<=0||!Prop->GetEffectiveNativeSize().Equals(ExpectedSize,.001)||
            !Prop->GetEffectivePivot().Equals(ExpectedPivot,.001)||
            !FMath::IsNearlyEqual(Scale.X*100.,ExpectedSize.X*ARogueLobbyProp::WorldUnitsPerPixel,.01)||
            !FMath::IsNearlyEqual(Scale.Y*100.,ExpectedSize.Y*ARogueLobbyProp::WorldUnitsPerPixel,.01)||
            !Prop->Body->GetRelativeLocation().Equals(ExpectedOffset,.01)||
            FVector::DotProduct(Prop->Body->GetUpVector(),RogueWorldProjection::TowardCamera())<.99999)
        {Reason=TEXT("Authored body size, foot pivot or fixed camera orientation is incorrect: ")+Prop->LayerId.ToString();return false;}
        auto* MID=CastChecked<UMaterialInstanceDynamic>(Prop->Body->GetMaterial(0));
        if(Prop->bGoldenLight)
        {
            if(Prop->LayerId!=TEXT("GoldenLight")||!Ready(Prop->GoldenGround)||
                MID->GetBaseMaterial()->GetPathName()!=TEXT("/Game/Art/SanctuaryUpgrades/M_GoldenDescent.M_GoldenDescent")||
                Prop->GoldenGround->GetMaterial(0)->GetBaseMaterial()->GetPathName()!=TEXT("/Game/Art/SanctuaryUpgrades/M_GoldenGround.M_GoldenGround")||
                !Prop->GoldenGround->GetRelativeScale3D().Equals(FVector(2.6,2.6,1),.001)||
                !Prop->GoldenGround->GetRelativeRotation().IsNearlyZero(.001))
            {Reason=TEXT("Golden Light does not retain its original ray and world-ground material");return false;}
            Meshes.Add(Prop->GoldenGround);
        }
        else
        {
            const FString ExpectedBase=Prop->bBackground?TEXT("/Game/Art/LobbyRestart/AsymmetricV6/M_AsymmetricBackground.M_AsymmetricBackground"):
                TEXT("/Game/Art/LobbyRestart/AsymmetricV6/M_AsymmetricProp.M_AsymmetricProp");
            auto* Texture=Cast<UTexture2D>(MID->K2_GetTextureParameterValue(TEXT("AtlasTexture")));
            const FString ExpectedTexture=CampfireImage?FString(CampfireImage->Texture):
                FString::Printf(TEXT("/Game/Art/LobbyRestart/AsymmetricV6/T_%s.T_%s"),*Prop->LayerId.ToString(),*Prop->LayerId.ToString());
            if(MID->GetBaseMaterial()->GetPathName()!=ExpectedBase||!Texture||Texture->GetPathName()!=ExpectedTexture||
                Texture->Filter!=TF_Nearest||!Texture->SRGB||Texture->AddressX!=TA_Clamp||Texture->AddressY!=TA_Clamp||
                MID->GetBlendMode()!=(Prop->bBackground?BLEND_Opaque:BLEND_Translucent))
            {Reason=TEXT("Authored image source, alpha material or nearest sampling is incorrect: ")+Prop->LayerId.ToString();return false;}
            const FLinearColor Grid=MID->K2_GetVectorParameterValue(TEXT("NativeGrid"));
            const FLinearColor Crop=MID->K2_GetVectorParameterValue(TEXT("Crop"));
            const double Quantize=MID->K2_GetScalarParameterValue(TEXT("Quantize"));
            if(Flame&&(Prop->GetCampfireFrame()<0||Prop->GetCampfireFrame()>=RogueCampfireArt::FrameCount||
                !Crop.Equals(RogueCampfireArt::Flame(Prop->GetCampfireFrame()).Crop(),.00001f)))
            {Reason=TEXT("The flame does not use its registered shared animation pose");return false;}
            if(Hearth&&!Crop.Equals(RogueCampfireArt::Hearth().Crop(),.00001f))
            {Reason=TEXT("The hearth does not use its registered stationary log base");return false;}
            if(!FMath::IsNearlyEqual(Grid.R,float(FMath::RoundToInt(ExpectedSize.X)),.001f)||
                !FMath::IsNearlyEqual(Grid.G,float(FMath::RoundToInt(ExpectedSize.Y)),.001f)||
                !FMath::IsNearlyEqual(Quantize,1.,.001)||
                Crop.R<0||Crop.G<0||Crop.B<=0||Crop.A<=0||Crop.R+Crop.B>1.00001||Crop.G+Crop.A>1.00001)
            {Reason=TEXT("Authored crop or native sampling grid is incorrect: ")+Prop->LayerId.ToString();return false;}
            if(Prop->bBackground&&(Prop->LayerId!=TEXT("Background")||!Prop->NativeSize.Equals(FVector2D(896,504),.001)))
            {Reason=TEXT("The selected background canvas is incorrect");return false;}
        }
        Meshes.Add(Prop->Body);
    }
    for(const TCHAR* Id:Required)if(!Seen.Contains(FName(Id)))
    {Reason=TEXT("Missing authored layer: ")+FString(Id);return false;}
    for(int32 Index=0;Index<RogueLobbyLayout::StationCount;++Index)
        if(Services.FindRef(FName(RogueLobbyLayout::Stations()[Index].Id))!=1)
        {Reason=TEXT("A stable lobby service has no unique interaction owner");return false;}
    if(Seen.Num()!=ExpectedActors||Meshes.Num()!=ExpectedMeshes)
    {Reason=TEXT("The authored scene contains an unexpected actor or visual component count");return false;}
    Reason.Reset();return true;
}
}
