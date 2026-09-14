#include "RogueRimeWardVisual.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueRotation.h"
#include "RogueAudio.h"
#include "RogueLightingSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float FormationSeconds=.32f;
    constexpr float ShatterSeconds=.48f;
    constexpr int32 FragmentCount=12;
}

ARogueRimeWardVisual::ARogueRimeWardVisual()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("WardRoot"));
    SetCanBeDamaged(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto Setup=[&](UStaticMeshComponent* Part)
    {
        Part->SetupAttachment(RootComponent);
        Part->SetStaticMesh(Plane.Object);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);Part->SetCastShadow(false);Part->bReceivesDecals=false;
        Part->SetVisibility(false);Part->SetTranslucentSortPriority(45);
        Part->SetMobility(EComponentMobility::Movable);
    };
    Bubble=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IceBubble"));Setup(Bubble);
    for(int32 I=0;I<FragmentCount;++I)
    {
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("IceFragment%d"),I));
        Setup(Part);Fragments.Add(Part);
    }
}

void ARogueRimeWardVisual::Initialize(ARogueGameMode* InMode,URogueDivinity* InDivinity,ARogueHero* InHero)
{
    Mode=InMode;Divinity=InDivinity;Hero=InHero;SetOwner(InHero);
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/RimeWard/M_RimeWardBubble.M_RimeWardBubble")))
    {
        BubbleMaterial=UMaterialInstanceDynamic::Create(Material,this);Bubble->SetMaterial(0,BubbleMaterial);
    }
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/RimeWard/M_RimeWardShard.M_RimeWardShard")))
    {
        FragmentMaterial=UMaterialInstanceDynamic::Create(Material,this);
        for(auto Part:Fragments)Part->SetMaterial(0,FragmentMaterial);
    }
    Synchronize();
}

bool ARogueRimeWardVisual::HasLiveOwner() const
{
    if(!Mode.IsValid()||!Hero.IsValid()||!Divinity.IsValid()||Mode->Hero!=Hero.Get()||Mode->Divinity!=Divinity.Get()||
        Hero->IsActorBeingDestroyed()||Hero->Health<=0.f||Mode->bVictoryPending)return false;
    const auto Phase=Mode->Phase;
    return Phase==ERoguePhase::Playing||Phase==ERoguePhase::Paused||Phase==ERoguePhase::ChoosingBoon||Phase==ERoguePhase::Interacting;
}

FVector ARogueRimeWardVisual::BubbleCenter() const
{
    if(!Hero.IsValid())return GetActorLocation();
    // A view-plane shell encloses the body, with its lower edge near the feet.
    // Depth clearance moves only toward the camera, never off the visible center.
    return Hero->GetActorLocation()+RogueWorldProjection::Up()*(Height*.43f)+RogueWorldProjection::TowardCamera()*90.f;
}

void ARogueRimeWardVisual::Synchronize()
{
    if(!HasLiveOwner()||Divinity->GetRank(TEXT("RimeWard"))<=0)
    {
        Clear();return;
    }
    SetActorLocation(Hero->GetActorLocation());
    DetailStrength=FMath::Clamp(ARogueHero::EffectsStrength(Mode.Get()),0.f,1.f);
    if(Hero->Sprite)
    {
        Width=FMath::Clamp(Hero->Sprite->GetSpriteWidth()*1.08f,96.f,160.f);
        Height=FMath::Clamp(Hero->Sprite->GetSpriteHeight()*1.10f,112.f,168.f);
    }
    const bool bActualReady=Divinity->IsRimeWardReady();
    if(bActualReady&&!bReady)
    {
        ReadyAge=0.f;IdleAge=0.f;++Formations;
        FRogueAudio::Play(Mode.Get(),TEXT("RimeWardReady"));
    }
    bReady=bActualReady;
    UpdateVisuals();
}

void ARogueRimeWardVisual::NotifyAbsorbed()
{
    if(!HasLiveOwner())return;
    ShatterOrigin=BubbleCenter();ShatterAge=0.f;bReady=false;++Shatters;
    DetailStrength=FMath::Clamp(ARogueHero::EffectsStrength(Mode.Get()),0.f,1.f);
    FRogueAudio::Play(Mode.Get(),TEXT("RimeWardShatter"));
    if(DetailStrength>0.f)
        URogueLightingSubsystem::Pulse(Mode.Get(),Hero->GetActorLocation(),FLinearColor(.32f,.72f,1.f),120.f,.32f*DetailStrength,.18f);
    UpdateVisuals();
}

void ARogueRimeWardVisual::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!Mode.IsValid()||!Hero.IsValid()||!Divinity.IsValid()||Mode->Hero!=Hero.Get()||Mode->Divinity!=Divinity.Get()) {Destroy();return;}
    if(HasLiveOwner()&&Mode->Phase==ERoguePhase::Playing)
    {
        const float Dt=FMath::Max(0.f,DeltaSeconds);
        ReadyAge+=Dt;IdleAge+=Dt;ShatterAge+=Dt;
    }
    Synchronize();
}

void ARogueRimeWardVisual::Clear()
{
    bReady=false;ReadyAge=IdleAge=0.f;ShatterAge=ShatterSeconds;
    Bubble->SetVisibility(false);
    for(auto Part:Fragments)Part->SetVisibility(false);
}

void ARogueRimeWardVisual::UpdateVisuals()
{
    const bool bVisible=bReady&&BubbleMaterial&&!Hero->IsHidden();
    Bubble->SetVisibility(bVisible);
    if(bVisible)
    {
        Bubble->SetWorldLocation(BubbleCenter());
        Bubble->SetWorldRotation(RogueWorldProjection::BillboardRotation());
        Bubble->SetWorldScale3D(FVector(Width/100.f,Height/100.f,1.f));
        BubbleMaterial->SetScalarParameterValue(TEXT("Formation"),FMath::Clamp(ReadyAge/FormationSeconds,0.f,1.f));
        BubbleMaterial->SetScalarParameterValue(TEXT("DetailStrength"),DetailStrength);
        BubbleMaterial->SetScalarParameterValue(TEXT("Phase"),RogueRotation::CounterClockwise(IdleAge*.48f));
    }
    const bool bBurst=ShatterAge<ShatterSeconds&&FragmentMaterial&&DetailStrength>0.f&&!Hero->IsHidden();
    const int32 Count=bBurst?FMath::Clamp(FMath::CeilToInt(FragmentCount*DetailStrength),4,FragmentCount):0;
    const float T=FMath::Clamp(ShatterAge/ShatterSeconds,0.f,1.f);
    if(FragmentMaterial)FragmentMaterial->SetScalarParameterValue(TEXT("Opacity"),(1.f-T)*(.5f+.4f*DetailStrength));
    for(int32 I=0;I<Fragments.Num();++I)
    {
        auto* Part=Fragments[I].Get();Part->SetVisibility(I<Count);
        if(I>=Count)continue;
        // Deterministic positions do not consume the gameplay random stream.
        const float Angle=I*2.f*PI/Count;
        const FVector Radial=RogueWorldProjection::Right()*FMath::Cos(Angle)+RogueWorldProjection::Down()*FMath::Sin(Angle);
        const float Radius=Width*(.31f+T*.40f);
        Part->SetWorldLocation(ShatterOrigin+Radial*Radius+RogueWorldProjection::Down()*(T*T*26.f));
        Part->SetWorldRotation(RogueWorldProjection::BillboardRotation().Quaternion()*
            FQuat(FVector::UpVector,Angle+RogueRotation::CounterClockwise(T*(1.9f+I*.10f))));
        const float Size=(7.f+float(I%3)*2.f)*(1.f-T*.40f);
        Part->SetWorldScale3D(FVector(Size/100.f,Size*1.7f/100.f,1.f));
    }
}

void ARogueRimeWardVisual::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    Super::ApplyWorldOffset(Offset,bWorldShift);ShatterOrigin+=Offset;
}

FRogueRimeWardPresentation ARogueRimeWardVisual::GetPresentation() const
{
    FRogueRimeWardPresentation Result;
    Result.bBubbleVisible=Bubble->IsVisible();Result.bForming=bReady&&ReadyAge<FormationSeconds;
    Result.Formations=Formations;Result.Shatters=Shatters;Result.DetailStrength=DetailStrength;
    Result.RotationRadians=RogueRotation::CounterClockwise(IdleAge*.48f);Result.Center=Bubble->GetComponentLocation();
    for(const auto Part:Fragments)if(Part->IsVisible())++Result.VisibleFragments;
    return Result;
}
