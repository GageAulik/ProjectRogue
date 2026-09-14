#include "RogueArtPreviewCharacterComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Texture2D.h"
#include "Engine/RendererSettings.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

URogueArtPreviewCharacterComponent::URogueArtPreviewCharacterComponent()
{
    PrimaryComponentTick.TickInterval=0;PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    SetCullDistance(0.f);SetTranslucentSortPriority(0);
}
URogueArtPreviewCharacterComponent* URogueArtPreviewCharacterComponent::Attach(AActor* Owner,URogueSpriteComponent* Timing,FName Id)
{
    const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("RogueArtPreview"))||FParse::Param(FCommandLine::Get(),TEXT("RogueArtPreviewAudit"));
    if(!Owner||!Timing||Timing->GetOwner()!=Owner||!Requested)return nullptr;
    if(Id!=TEXT("Keiana")&&Id!=TEXT("Hoplite"))return nullptr;
    if(auto* Existing=Owner->FindComponentByClass<URogueArtPreviewCharacterComponent>())return Existing;
    const FString Path=FString::Printf(TEXT("/Game/Art/ArtPreview/DA_%sStudy.DA_%sStudy"),*Id.ToString(),*Id.ToString());
    auto* Profile=LoadObject<URogueAnimationProfile>(nullptr,*Path);
    UTexture2D* Texture=Profile?Profile->Texture.LoadSynchronous():nullptr;
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Animations/M_RogueAnimated.M_RogueAnimated"));
    if(!Profile||!Texture||!Material||Profile->FrameLayouts.Num()!=16)return nullptr;
    auto* Visual=NewObject<URogueArtPreviewCharacterComponent>(Owner);
    Owner->AddInstanceComponent(Visual);Visual->SetupAttachment(Owner->GetRootComponent());
    Visual->StudyProfile=Profile;Visual->TimingSprite=Timing;Visual->StudyId=Id;
    Visual->PreviousPosition=Owner->GetActorLocation();Visual->bOriginalVisible=Timing->IsVisible();
    // Preserve a single pixel density across poses. Idle silhouette establishes
    // the scale, so extended swords and falling bodies are never squeezed.
    const auto Reference=Profile->GetFrameLayout(0);const FVector2D RefSize=Reference.UVMax-Reference.UVMin;
    const float DesiredWidth=Id==TEXT("Keiana")?148.f:115.f;
    Visual->AtlasWidth=DesiredWidth/FMath::Max(.01,RefSize.X);
    Visual->AtlasHeight=Visual->AtlasWidth*float(Texture->GetSizeY())/FMath::Max(1,Texture->GetSizeX());
    Visual->SetMaterialParent(Material);Visual->RegisterComponent();
    Visual->SetArt(Texture,FVector2D::ZeroVector,FVector2D(1,1),100,100);
    Visual->AddTickPrerequisiteComponent(Timing);Visual->AddTickPrerequisiteActor(Owner);Visual->SetComponentTickEnabled(true);
    auto* ShadowMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/ArtPreview/M_ArtPreviewShadow.M_ArtPreviewShadow"));
    if(ShadowMaterial)
    {
        auto* Shadow=NewObject<URogueArtSpriteComponent>(Owner);Owner->AddInstanceComponent(Shadow);Shadow->SetupAttachment(Owner->GetRootComponent());
        Shadow->SetMaterialParent(ShadowMaterial);Shadow->SetTint(FLinearColor(.012f,.018f,.018f,.30f));
        Shadow->SetRelativeScale3D(FVector(Id==TEXT("Keiana")?1.12f:.78f,Id==TEXT("Keiana")?.72f:.56f,1));
        Shadow->SetTranslucentSortPriority(0);Shadow->RegisterComponent();Shadow->SetComponentTickEnabled(false);Visual->ContactShadow=Shadow;
    }
    Timing->SetVisibility(false);Visual->UpdatePresentation(0);return Visual;
}
int32 URogueArtPreviewCharacterComponent::MapStudyFrame(ERogueAnimationState State,int32 Local,int32 Count)
{
    const int32 Frame=FMath::Clamp(FMath::FloorToInt(float(FMath::Max(0,Local))*4.f/FMath::Max(1,Count)),0,3);
    if(State==ERogueAnimationState::Attack)return 8+Frame;
    if(State==ERogueAnimationState::Death)return 12+Frame;
    if(State==ERogueAnimationState::Move||State==ERogueAnimationState::Dodge)return 4+Frame;
    return State==ERogueAnimationState::Hit?0:Frame;
}
FTransform URogueArtPreviewCharacterComponent::FrameTransform(const FRogueAnimationFrame& Frame,const FVector& Foot,const FRotator& CameraRotation,
    float Facing,float W,float H)
{
    const FRotationMatrix CameraBasis(CameraRotation);const FVector Right=CameraBasis.GetUnitAxis(EAxis::Y),Down=-CameraBasis.GetUnitAxis(EAxis::Z);
    const FQuat Rotation=FRotationMatrix::MakeFromXY(Right,Down).ToQuat();const FVector2D Center=(Frame.UVMin+Frame.UVMax)*.5;
    const FVector2D Size=Frame.UVMax-Frame.UVMin;const float Sign=Facing<0?-1.f:1.f;
    const FVector CenterPosition=Foot+Right*((Center.X-Frame.Anchor.X)*W*Sign)+Down*((Center.Y-Frame.Anchor.Y)*H);
    return FTransform(Rotation,CenterPosition,FVector(Sign*W*Size.X/100.,H*Size.Y/100.,1));
}
void URogueArtPreviewCharacterComponent::TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Function)
{Super::TickComponent(Dt,TickType,Function);UpdatePresentation(Dt);}
void URogueArtPreviewCharacterComponent::UpdatePresentation(float Dt)
{
    auto* Timing=TimingSprite.Get();if(!Timing||!GetOwner()||!StudyProfile)return;
    const FVector Position=GetOwner()->GetActorLocation(),Movement=Position-PreviousPosition;PreviousPosition=Position;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);const FRotator CameraRotation=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraRotation():FRotator(-50,-45,0);
    const FVector Right=FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::Y);
    const auto State=Timing->GetAnimationState();const auto* Original=Timing->GetAnimationProfile();const auto* Clip=Original?Original->FindClip(State):nullptr;
    const int32 Local=Clip?FMath::Clamp(Timing->GetFrameIndex()-Clip->FirstFrame,0,FMath::Max(0,Clip->FrameCount-1)):0;
    const bool NewAttack=State==ERogueAnimationState::Attack&&(PreviousState!=State||Local<PreviousLocalFrame);
    if(NewAttack)
    {
        FVector Aim=WorldFacing;
        if(const auto* Hero=Cast<ARogueHero>(GetOwner()))Aim=Hero->GetAimDirection();
        else if(const auto* Enemy=Cast<ARogueEnemy>(GetOwner()))
        {
            if(Enemy->HasCommittedAttack())Aim=Enemy->GetEliteFacing();
            else if(const auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();Game&&Game->Hero)Aim=Game->Hero->GetActorLocation()-Position;
        }
        Aim.Z=0;if(!Aim.IsNearlyZero())WorldFacing=Aim.GetSafeNormal();OppositeTime=0;
    }
    else if((State==ERogueAnimationState::Move||State==ERogueAnimationState::Dodge)&&Dt>0&&Movement.Size2D()/Dt>=12.f)
    {
        const float Horizontal=FVector::DotProduct(Movement,Right);
        if(FMath::Abs(Horizontal)>Movement.Size2D()*.22f)
        {
            if(Horizontal*ScreenFacing<0){OppositeTime+=Dt;if(OppositeTime>=.06f){WorldFacing=Movement.GetSafeNormal2D();OppositeTime=0;}}
            else {WorldFacing=Movement.GetSafeNormal2D();OppositeTime=0;}
        }
        else OppositeTime=0;
    }
    const float Horizontal=FVector::DotProduct(WorldFacing,Right);if(FMath::Abs(Horizontal)>.12f)ScreenFacing=Horizontal<0?-1.f:1.f;
    StudyFrame=MapStudyFrame(State,Local,Clip?Clip->FrameCount:4);
    if(State==ERogueAnimationState::Death&&Timing->IsAnimationFinished())StudyFrame=15;
    const auto Layout=StudyProfile->GetFrameLayout(StudyFrame);SetUV(Layout.UVMin,Layout.UVMax-Layout.UVMin);
    if(auto* Material=Cast<UMaterialInstanceDynamic>(GetMaterial(0)))for(int32 I=0;I<16;++I)
    {
        const FVector4 Plane=Layout.ClipPlanes.IsValidIndex(I)?Layout.ClipPlanes[I]:FVector4(0,0,1,0);
        Material->SetVectorParameterValue(FName(*FString::Printf(TEXT("FrameClip%d"),I)),FLinearColor(Plane.X,Plane.Y,Plane.Z,Plane.W));
    }
    const FVector Foot=Position+FVector(0,0,2);
    SetTint(Timing->SpriteTint);SetWorldTransform(FrameTransform(Layout,Foot,CameraRotation,ScreenFacing,AtlasWidth,AtlasHeight));
    if(PC&&PC->PlayerCameraManager)
    {
        const auto* Settings=GetDefault<URendererSettings>();const FVector Center=Bounds.Origin;
        const FVector View=PC->PlayerCameraManager->GetCameraLocation();float Offset=0;
        if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByDistance)Offset=(Foot-View).Size()-(Center-View).Size();
        else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)Offset=FVector::DotProduct(Foot-Center,Settings->TranslucentSortAxis);
        else Offset=FVector::DotProduct(Foot-Center,CameraRotation.Vector());
        SetTranslucencySortDistanceOffset(Offset);
    }
    if(ContactShadow){ContactShadow->SetWorldLocation(Position+FVector(0,0,.8f));ContactShadow->SetWorldRotation(FRotator(0,CameraRotation.Yaw+90,0));}
    Timing->SetVisibility(false);PreviousState=State;PreviousLocalFrame=Local;
}
void URogueArtPreviewCharacterComponent::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{Super::ApplyWorldOffset(Offset,bWorldShift);PreviousPosition+=Offset;}
void URogueArtPreviewCharacterComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    if(auto* Timing=TimingSprite.Get())Timing->SetVisibility(bOriginalVisible);
    if(ContactShadow){ContactShadow->DestroyComponent();ContactShadow=nullptr;}
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}
