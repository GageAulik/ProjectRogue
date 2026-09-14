#include "RogueSpiritFlock.h"
#include "RogueHero.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueArtSpriteComponent.h"
#include "RogueRotation.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
struct FSpiritFrame {float X,Y,W,H,BodyX,BodyY;};
#include "RogueSpiritFrames.inl"
const FSpiritFrame& SpiritFrame(int32 Variant,int32 Frame)
{return SpiritFrames[FMath::Clamp(Variant,0,1)][FMath::Clamp(Frame,0,7)];}
constexpr float SpiritSourceWidth=2172.f,SpiritSourceHeight=724.f,SpiritReferenceWidth=272.f;
}

ARogueSpiritFlock::ARogueSpiritFlock()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("FlockRoot"));
    SetCanBeDamaged(false);
    for(int32 Index=0;Index<MaximumBirds;++Index)
    {
        URogueArtSpriteComponent* Sprite=CreateDefaultSubobject<URogueArtSpriteComponent>(
            *FString::Printf(TEXT("SpiritBird%d"),Index));
        Sprite->SetupAttachment(RootComponent);Sprite->SetVisibility(false);
        Sprite->SetComponentTickEnabled(false);Sprite->TranslucencySortPriority=0;
        Sprites.Add(Sprite);
    }
}
void ARogueSpiritFlock::Initialize(ARogueHero* InHero)
{
    Reset();Hero=InHero;
    Sheet=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/ArtPreview/T_SpiritWings.T_SpiritWings"));
    Birds.SetNum(MaximumBirds);
    for(int32 Index=0;Index<MaximumBirds;++Index)
    {
        FVector2D UV,Size;FrameUV(Index%2,0,UV,Size);
        // Individual scale is independent of power rank and orbit radius.
        const float Wingspan=38.f+(Index%3)*2.f;
        const FSpiritFrame& Frame=SpiritFrame(Index%2,0);
        Sprites[Index]->SetArt(Sheet,UV,Size,Frame.W*Wingspan/SpiritReferenceWidth,
            Frame.H*Wingspan/SpiritReferenceWidth,FLinearColor::White);
        Sprites[Index]->SetComponentTickEnabled(false);
    }
    Tick(0.f);
}
void ARogueSpiritFlock::HideBirds()
{
    for(int32 Index=0;Index<Sprites.Num();++Index)
    {Sprites[Index]->SetVisibility(false);if(Birds.IsValidIndex(Index))Birds[Index].bVisible=false;}
}
void ARogueSpiritFlock::Reset()
{
    HideBirds();Hero.Reset();Birds.Reset();Radius=Elapsed=0.f;
}
void ARogueSpiritFlock::EndPlay(const EEndPlayReason::Type Reason)
{Reset();Super::EndPlay(Reason);}
int32 ARogueSpiritFlock::GetVisibleBirdCount() const
{
    int32 Count=0;for(const auto& Bird:Birds)if(Bird.bVisible)++Count;return Count;
}
void ARogueSpiritFlock::FrameUV(int32 Variant,int32 Frame,FVector2D& UV,FVector2D& Size) const
{
    const FSpiritFrame& Pose=SpiritFrame(Variant,Frame);
    UV=FVector2D(Pose.X/SpiritSourceWidth,Pose.Y/SpiritSourceHeight);
    Size=FVector2D(Pose.W/SpiritSourceWidth,Pose.H/SpiritSourceHeight);
}
void ARogueSpiritFlock::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ARogueHero* Follow=Hero.Get();
    ARogueGameMode* Game=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(!IsValid(Follow)||!Follow->Camera||!Game||!Game->Divinity||!Sheet||Birds.Num()!=MaximumBirds)
    {HideBirds();return;}
    if(Game->Phase==ERoguePhase::Preparation||Game->Phase==ERoguePhase::Victory||Game->Phase==ERoguePhase::Defeat||Follow->Health<=0.f)
    {Radius=Elapsed=0.f;HideBirds();return;}
    Radius=Game->Divinity->GetBirdSwarmRadius();
    if(Radius<=0.f){HideBirds();return;}
    if(Game->Phase==ERoguePhase::Playing)Elapsed+=FMath::Max(0.f,DeltaSeconds);
    const float Strength=FMath::Clamp(ARogueHero::EffectsStrength(this),0.f,1.f);
    // Keep the approved pale bodies readable at the default .45 setting, while
    // retaining a gradual reduction toward zero and honoring a fully disabled setting.
    const float Opacity=Strength>0.f?FMath::Min(.95f,.8f*FMath::Sqrt(Strength/.45f)):0.f;
    const UCameraComponent* Camera=Follow->Camera;
    const FVector Right=Camera->GetRightVector(),Up=Camera->GetUpVector(),Back=-Camera->GetForwardVector();
    const FQuat Billboard=FRotationMatrix::MakeFromZX(Back,Right).ToQuat();
    float Aspect=FMath::Max(.5f,Camera->AspectRatio);
    if(const APlayerController* PC=Cast<APlayerController>(Follow->GetController()))
    {int32 W=0,H=0;PC->GetViewportSize(W,H);if(W>0&&H>0)Aspect=float(W)/H;}
    const float HalfWidth=Camera->OrthoWidth*.5f,HalfHeight=HalfWidth/Aspect;
    const FVector Center=Follow->GetActorLocation();
    const float UntilPulse=Game->Divinity->GetPanSnapshot().BirdTickRemaining;
    const float Pulse=FMath::Pow(FMath::Max(0.f,FMath::Cos(UntilPulse*2.f*PI)),10.f);
    for(int32 Index=0;Index<MaximumBirds;++Index)
    {
        FRogueSpiritBirdSnapshot& Bird=Birds[Index];
        const float Phase=Index*(2.f*PI/MaximumBirds),Speed=.58f+(Index%3)*.045f;
        const float Angle=Phase+RogueRotation::CounterClockwise(Elapsed*Speed);
        const float Wingspan=38.f+(Index%3)*2.f;
        // The fixed reference envelope covers every pose about its measured
        // torso anchor; cropped quads preserve a constant pixel/world scale.
        const float SpriteHeight=Wingspan*1.5f;
        const float Lane=Index%3==0?.66f+.05f*FMath::Sin(Angle*1.4f+Phase):.97f+.03f*FMath::Sin(Angle*1.2f+Phase);
        // Reserve the whole plane's half-diagonal: even banked/mirrored wing
        // corners remain inside the world-space aura footprint.
        const float FootprintRadius=FVector2D(Wingspan,SpriteHeight).Size()*.5f;
        const float FlightRadius=FMath::Max(0.f,Radius-FootprintRadius)*Lane;
        const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
        Bird.GroundPosition=Center+Radial*FlightRadius;
        Bird.FlightDirection=RogueRotation::CounterClockwiseTangent(Radial);
        Bird.Position=Bird.GroundPosition+FVector(0,0,38.f+(Index%3)*5.f+4.f*FMath::Sin(Angle*2.f+Phase)-8.f*Pulse);
        const FVector2D ScreenDirection(FVector::DotProduct(Bird.FlightDirection,Right),-FVector::DotProduct(Bird.FlightDirection,Up));
        // Follow the projected tangent continuously. Switching a side mirror
        // at a vertical heading would snap the wing plane by 180 degrees.
        Bird.FacingSign=1.f;
        const float Heading=FMath::Atan2(ScreenDirection.Y,ScreenDirection.X);
        const float Bank=FMath::DegreesToRadians(7.f*FMath::Sin(Angle+Phase));
        Bird.Rotation=Billboard*FQuat(FVector::UpVector,Heading)*FQuat(FVector::RightVector,Bank);
        Bird.Size=FVector2D(Wingspan,SpriteHeight);
        Bird.Variant=Index%2;
        Bird.Frame=FMath::FloorToInt(Elapsed*(10.f+(Index%3)*.4f)+Index*.73f)%8;
        const FSpiritFrame& Pose=SpiritFrame(Bird.Variant,Bird.Frame);
        const float PixelScale=Wingspan/SpiritReferenceWidth;
        Bird.RenderSize=FVector2D(Pose.W,Pose.H)*PixelScale;
        Bird.BodyPivotUV=FVector2D((Pose.BodyX-Pose.X)/Pose.W,(Pose.BodyY-Pose.Y)/Pose.H);
        const FVector LocalOffset((Pose.X+Pose.W*.5f-Pose.BodyX)*PixelScale*Bird.FacingSign,
            (Pose.Y+Pose.H*.5f-Pose.BodyY)*PixelScale,0.f);
        Bird.RenderPosition=Bird.Position+Bird.Rotation.RotateVector(LocalOffset);
        Bird.Opacity=Opacity;
        const FVector ToBird=Bird.Position-Camera->GetComponentLocation();
        Bird.bVisible=Strength>0.f&&FMath::Abs(FVector::DotProduct(ToBird,Right))<=HalfWidth+FootprintRadius&&
            FMath::Abs(FVector::DotProduct(ToBird,Up))<=HalfHeight+FootprintRadius;
        URogueArtSpriteComponent* Sprite=Sprites[Index];
        FVector2D UV,Size;FrameUV(Bird.Variant,Bird.Frame,UV,Size);Sprite->SetUV(UV,Size);
        Sprite->SetWorldLocation(Bird.RenderPosition);Sprite->SetWorldRotation(Bird.Rotation);
        Sprite->SetWorldScale3D(FVector(Bird.FacingSign*Bird.RenderSize.X/100.f,Bird.RenderSize.Y/100.f,1));
        Sprite->SetTint(FLinearColor(1.f,1.f,1.f,Opacity));Sprite->SetVisibility(Bird.bVisible);
    }
}
void ARogueSpiritFlock::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    Super::ApplyWorldOffset(Offset,bWorldShift);
    for(auto& Bird:Birds){Bird.Position+=Offset;Bird.GroundPosition+=Offset;Bird.RenderPosition+=Offset;}
}
