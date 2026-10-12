#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueCharacterDefinition.h"
#include "RogueEnvironmentArt.h"
#include "RogueLightingSubsystem.h"
#include "RogueLobbyLayout.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/RendererSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

void ARogueArena::UpdateLobbyAmbient(float DeltaSeconds)
{
    LobbyClock=FMath::Fmod(LobbyClock+FMath::Max(0.f,DeltaSeconds),4096.f);
    const int32 Frame=FMath::FloorToInt(LobbyClock*8.f)%8;
    if(auto* Fire=LobbyFire.Get();Fire&&Frame!=LobbyFireFrame)
    {Fire->SetUV({double(Frame%4)/4,double(Frame/4)/2},{.25,.5});LobbyFireFrame=Frame;}
    const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(auto* Water=LobbyWater.Get())
    {
        Water->SetScalarParameterValue(TEXT("Clock"),LobbyClock);
        const float Activity=Mode?Mode->IsDescentPoolDeparturePending()?Mode->GetDescentPoolDepartureProgress():Mode->IsInsideDescentPool()?.28f:0.f:0.f;
        Water->SetScalarParameterValue(TEXT("WaterActivity"),Activity);
    }
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(PC&&Mode&&Mode->Hero)
    {
        FVector2D HeroScreen;
        const FVector HeroFoot=Mode->Hero->GetActorLocation();
        if(PC->ProjectWorldLocationToScreen(HeroFoot,HeroScreen,true))
        {
            const FVector2D Test=HeroScreen-FVector2D(0,35),UpperTest=HeroScreen-FVector2D(0,80);
            const FVector ViewForward=RogueWorldProjection::Forward();
            TInlineComponentArray<UMeshComponent*> Meshes(this);
            for(auto* Body:Meshes)if(Body->ComponentHasTag(TEXT("LobbyStructureForeground")))
            {
                FBox2D Screen(ForceInit);const FBox Box=Body->Bounds.GetBox();double NearestDepth=MAX_dbl;
                for(int32 I=0;I<8;++I)
                {
                    FVector2D Point;
                    const FVector Corner={I&1?Box.Max.X:Box.Min.X,I&2?Box.Max.Y:Box.Min.Y,I&4?Box.Max.Z:Box.Min.Z};
                    NearestDepth=FMath::Min(NearestDepth,FVector::DotProduct(Corner,ViewForward));
                    if(PC->ProjectWorldLocationToScreen(Corner,Point,true))Screen+=Point;
                }
                const bool InFront=NearestDepth<FVector::DotProduct(HeroFoot,ViewForward)-1.;
                if(auto* MID=Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0)))
                    MID->SetScalarParameterValue(TEXT("ForegroundVisibility"),InFront&&Screen.bIsValid&&(Screen.IsInside(Test)||Screen.IsInside(UpperTest))?.20f:1.f);
            }
        }
    }
    const FVector View=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():RogueWorldProjection::CameraLocation();
    const auto* Settings=GetDefault<URendererSettings>();
    const auto Sort=[&](UStaticMeshComponent* Mesh,const FVector& Foot)
    {
        float Offset=(Foot-View).Size()-(Mesh->Bounds.Origin-View).Size();
        if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)Offset=FVector::DotProduct(Foot-Mesh->Bounds.Origin,Settings->TranslucentSortAxis);
        else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByProjectedZ)Offset=FVector::DotProduct(Foot-Mesh->Bounds.Origin,RogueWorldProjection::Forward());
        Mesh->SetTranslucencySortDistanceOffset(Offset);
    };
    for(const auto& Idle:LobbyIdleHeroes)if(auto* Sprite=Idle.Sprite.Get())
    {
        const bool Visible=!Mode||!Mode->Progression||Mode->Progression->GetActiveCharacterId()!=Idle.Character;
        Sprite->SetVisibility(Visible);if(auto* Shadow=Idle.Shadow.Get())Shadow->SetVisibility(Visible);
        if(Visible){Sprite->AdvanceAnimation(DeltaSeconds);Sort(Sprite,Idle.Foot);}
    }
    for(auto& S:SanctuaryScenery)if(auto* Glow=S.Motion.Get();Glow&&Glow->ComponentHasTag(TEXT("LobbyEmission")))
    {
        const float Pulse=.91f+.09f*FMath::Sin(FMath::FloorToFloat(LobbyClock*8.f)/8.f*3.7f+S.Foot.X*.009f);
        Glow->SetTint(FLinearColor(Pulse,Pulse,Pulse,S.Opacity));
    }
    for(const auto& P:LobbyParticles)if(auto* Mesh=P.Mesh.Get())
    {
        const float Cycle=P.bSmoke?3.5f:2.3f;
        const float T=FMath::Fmod(LobbyClock+P.Phase,Cycle)/Cycle;
        const float X=FMath::RoundToFloat((FMath::Sin(P.Phase*17.f)*28.f+FMath::Sin(T*4.f+P.Phase)*T*24.f)/4.f)*4.f;
        const float Y=FMath::RoundToFloat((50.f+T*(P.bSmoke?180.f:130.f))/4.f)*4.f;
        Mesh->SetRelativeLocation(P.Foot+RogueWorldProjection::Right()*X+RogueWorldProjection::Up()*Y+RogueWorldProjection::TowardCamera()*4);
        if(auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
        {
            MID->SetVectorParameterValue(TEXT("Tint"),P.bSmoke?FLinearColor(.24f,.23f,.27f,.16f*(1.f-T)):
                FLinearColor(1.f,.48f+.3f*(1.f-T),.12f,(1.f-T)*.8f));
            MID->SetScalarParameterValue(TEXT("Clock"),LobbyClock+P.Phase);
        }
        Sort(Mesh,P.Foot);
    }
}
