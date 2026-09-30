#include "RogueActorShadowSubsystem.h"
#include "RogueLightingSubsystem.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueEnemy.h"
#include "RogueWorldProjection.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

bool URogueActorShadowSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{return Type==EWorldType::Game||Type==EWorldType::PIE;}

TStatId URogueActorShadowSubsystem::GetStatId() const
{RETURN_QUICK_DECLARE_CYCLE_STAT(URogueActorShadowSubsystem,STATGROUP_Tickables);}

bool URogueActorShadowSubsystem::LightingEnabled()
{return URogueLightingSubsystem::IsEnabled();}

void URogueActorShadowSubsystem::RegisterSprite(URogueSpriteComponent* Sprite)
{if(Sprite&&Sprite->IsActorBodySprite())Registered.AddUnique(Sprite);}

void URogueActorShadowSubsystem::UnregisterSprite(URogueSpriteComponent* Sprite)
{Registered.RemoveAllSwap([Sprite](const auto& Entry){return !Entry.IsValid()||Entry.Get()==Sprite;});}

bool URogueActorShadowSubsystem::Describe(const URogueSpriteComponent* Sprite,FRogueActorShadow& Out)
{
    Out=FRogueActorShadow();
    if(!Sprite||!Sprite->IsRegistered()||!Sprite->IsActorBodySprite())return false;
    const AActor* Owner=Sprite->GetOwner();
    if(!Owner||Owner->IsHidden()||Owner->IsActorBeingDestroyed())return false;
    const auto* Enemy=Cast<ARogueEnemy>(Owner);
    const auto* Replacement=Enemy?Enemy->DunesArt.Get():nullptr;
    const bool DunesVisible=Replacement&&Replacement->IsRegistered()&&Replacement->IsVisible()&&!Replacement->bHiddenInGame;
    if(!DunesVisible&&(!Sprite->IsVisible()||Sprite->bHiddenInGame))return false;
    const float Opacity=Sprite->GetContactShadowOpacity();
    if(Opacity<=.005f)return false;
    // Shadow width follows the standing design, never a large attack frame or wing spread.
    const float StandingWidth=DunesVisible?Enemy->GetDunesStandingWidth():Sprite->GetSpriteWidth();
    const float Width=FMath::Clamp(StandingWidth*.51f,30.f,126.f);
    const float Height=FMath::Max(0.f,Sprite->GetVisualElevation());
    const float Scale=FMath::Clamp(1.f-Height*.0065f,.48f,1.f);
    Out.Ground=Owner->GetActorLocation()+FVector(0,0,.65f);
    Out.Size=FVector2D(Width,Width*.72f)*Scale;
    Out.Opacity=Opacity*FMath::Clamp(1.f-Height*.013f,.18f,1.f);
    return !Out.Ground.ContainsNaN();
}

bool URogueActorShadowSubsystem::EnsureRenderer()
{
    if(Instances)return true;
    if(!GetWorld()||!FApp::CanEverRender())return false;
    UMaterialInterface* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Lighting/M_ActorShadow.M_ActorShadow"));
    UStaticMesh* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if(!Material||!Plane)return false;
    FActorSpawnParameters Spawn;Spawn.ObjectFlags|=RF_Transient;
    RenderOwner=GetWorld()->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    if(!RenderOwner)return false;
    RenderOwner->SetActorEnableCollision(false);
    Instances=NewObject<UInstancedStaticMeshComponent>(RenderOwner,TEXT("ActorGroundShadows"));
    RenderOwner->SetRootComponent(Instances);RenderOwner->AddInstanceComponent(Instances);
    Instances->SetMobility(EComponentMobility::Movable);
    Instances->SetStaticMesh(Plane);Instances->SetMaterial(0,Material);
    Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);Instances->SetGenerateOverlapEvents(false);
    Instances->SetCanEverAffectNavigation(false);Instances->SetCastShadow(false);Instances->bReceivesDecals=false;
    // Ground overlays sort at -80, scenery contacts at -20, bodies at zero and warnings at 90.
    Instances->SetTranslucentSortPriority(-18);Instances->NumCustomDataFloats=1;
    Instances->RegisterComponent();Instances->SetComponentTickEnabled(false);
    return true;
}

void URogueActorShadowSubsystem::Tick(float DeltaTime)
{
    VisibleCount=0;
    Registered.RemoveAllSwap([](const auto& Entry){return !Entry.IsValid();});
    if(!LightingEnabled()||Registered.IsEmpty())
    {if(Instances)Instances->SetVisibility(false);return;}
    if(!EnsureRenderer())return;

    const ARogueGameMode* Mode=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    const ARogueHero* Hero=Mode?Mode->Hero.Get():nullptr;
    const FVector Center=Hero?Hero->GetActorLocation():FVector::ZeroVector;
    const float HalfWidth=Hero&&Hero->Camera?Hero->Camera->OrthoWidth*.5f:1100.f;
    float Aspect=16.f/9.f;
    if(const APlayerController* PC=GetWorld()->GetFirstPlayerController())
    {int32 W=0,H=0;PC->GetViewportSize(W,H);if(W>0&&H>0)Aspect=float(W)/H;}
    const float HalfHeight=HalfWidth/Aspect;
    TArray<FRogueActorShadow,TInlineAllocator<256>> Shadows;
    for(const auto& Entry:Registered)
    {
        FRogueActorShadow Shadow;
        if(!Describe(Entry.Get(),Shadow))continue;
        const FVector2D Screen=RogueWorldProjection::ScreenDirection(Shadow.Ground-Center);
        const float Margin=Shadow.Size.X*.5f+40.f;
        if(FMath::Abs(Screen.X)>HalfWidth+Margin||FMath::Abs(Screen.Y)>HalfHeight+Margin)continue;
        Shadows.Add(Shadow);
        if(Shadows.Num()>=MaximumVisibleShadows)break;
    }
    VisibleCount=Shadows.Num();
    Instances->SetVisibility(VisibleCount>0);
    if(!VisibleCount)return;

    // Nearby feet share a limited darkness budget. The spatial hash bounds density
    // work while avoiding a solid black stain underneath packed enemies and allies.
    constexpr float CellSize=128.f;
    TMap<FIntPoint,TArray<int32,TInlineAllocator<8>>> Cells;
    const auto Cell=[](const FVector& P){return FIntPoint(FMath::FloorToInt(P.X/CellSize),FMath::FloorToInt(P.Y/CellSize));};
    for(int32 I=0;I<VisibleCount;++I)Cells.FindOrAdd(Cell(Shadows[I].Ground)).Add(I);
    TArray<FTransform> Transforms;Transforms.Reserve(FMath::Max(VisibleCount,Instances->GetInstanceCount()));
    const FQuat Rotation=FRotator(0,RogueWorldProjection::CameraRotation().Yaw+90.f,0).Quaternion();
    for(int32 I=0;I<VisibleCount;++I)
    {
        auto& Shadow=Shadows[I];const FIntPoint At=Cell(Shadow.Ground);float Overlap=0.f;
        for(int32 Y=-1;Y<=1;++Y)for(int32 X=-1;X<=1;++X)
            if(const auto* Neighbors=Cells.Find(At+FIntPoint(X,Y)))for(int32 J:*Neighbors)
            {
                if(I==J)continue;
                const float Reach=(Shadow.Size.X+Shadows[J].Size.X)*.43f;
                const float Distance=FVector::DistSquared2D(Shadow.Ground,Shadows[J].Ground);
                if(Distance<Reach*Reach)Overlap+=1.f-FMath::Sqrt(Distance)/FMath::Max(1.f,Reach);
            }
        Shadow.Opacity/=1.f+Overlap*.8f;
        Transforms.Add(FTransform(Rotation,Shadow.Ground,FVector(Shadow.Size.X/100.f,Shadow.Size.Y/100.f,1)));
    }
    const int32 PreviousCount=Instances->GetInstanceCount();
    for(int32 I=PreviousCount;I<VisibleCount;++I)Instances->AddInstance(Transforms[I],true);
    // Keep the small instance pool at its high water mark; remove no indices during a fight.
    for(int32 I=VisibleCount;I<PreviousCount;++I)Transforms.Add(FTransform(Rotation,Center,FVector::ZeroVector));
    for(int32 I=0;I<Transforms.Num();++I)Instances->SetCustomDataValue(I,0,I<VisibleCount?Shadows[I].Opacity:0.f,false);
    Instances->BatchUpdateInstancesTransforms(0,Transforms,true,true,true);
}

void URogueActorShadowSubsystem::Deinitialize()
{
    Registered.Reset();VisibleCount=0;
    if(IsValid(RenderOwner))RenderOwner->Destroy();
    Instances=nullptr;RenderOwner=nullptr;
    Super::Deinitialize();
}
