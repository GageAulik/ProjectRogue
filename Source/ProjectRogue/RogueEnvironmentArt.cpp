#include "RogueEnvironmentArt.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "RogueEnvironmentRegions.inl"

namespace RogueEnvironmentArt
{
    const TCHAR* TexturePath(ESet Set)
    {
        switch(Set)
        {
        case ESet::Nature:return TEXT("/Game/Art/Environment/T_Nature.T_Nature");
        case ESet::Stations:return TEXT("/Game/Art/Environment/T_Stations.T_Stations");
        default:return TEXT("/Game/Art/Environment/T_Architecture.T_Architecture");
        }
    }
    int32 CellCount(ESet Set){return Set==ESet::Stations?8:16;}
    FRogueArtRegion Region(ESet Set,int32 Cell)
    {
        const double* R=Set==ESet::Nature?NatureRegions[FMath::Clamp(Cell,0,15)]:
            Set==ESet::Stations?StationsRegions[FMath::Clamp(Cell,0,7)]:ArchitectureRegions[FMath::Clamp(Cell,0,15)];
        FRogueArtRegion Result;Result.UVMin={R[0],R[1]};Result.UVSize={R[2],R[3]};Result.Anchor={R[4],R[5]};return Result;
    }
    FVector2D ArtSize(ESet Set,int32 Cell,float MaxWidth,float MaxHeight)
    {
        const FRogueArtRegion R=Region(Set,Cell);
        const double Aspect=R.UVSize.X/R.UVSize.Y*(Set==ESet::Stations?2.:1.);
        const double Height=FMath::Min(double(MaxHeight),double(MaxWidth)/Aspect);
        return {Height*Aspect,Height};
    }
    FVector2D Configure(URogueArtSpriteComponent* Component,ESet Set,int32 Cell,float MaxWidth,float MaxHeight,FLinearColor Tint)
    {
        if(!Component)return FVector2D::ZeroVector;
        UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TexturePath(Set));
        UMaterialInterface* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_EnvironmentSprite.M_EnvironmentSprite"));
        if(!Texture||!Material)return FVector2D::ZeroVector;
        const FRogueArtRegion R=Region(Set,Cell);const FVector2D Size=ArtSize(Set,Cell,MaxWidth,MaxHeight);
        Component->SetMaterialParent(Material);Component->SetArt(Texture,R.UVMin,R.UVSize,Size.X,Size.Y,Tint);
        Component->ComponentTags.AddUnique(TEXT("EnvironmentArt"));
        return Size;
    }
}
