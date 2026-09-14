#include "RogueVFX.h"
#include "RogueLightingSubsystem.h"
#include "RogueHero.h"
#include "RogueAudio.h"
#include "RogueArtSpriteComponent.h"
#include "Engine/Texture2D.h"

UTexture2D* ARogueVFXSystem::EarthsplitterTexture()
{
    static TWeakObjectPtr<UTexture2D> Texture;
    if(!Texture.IsValid())Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Unbound/T_EarthsplitterCracks.T_EarthsplitterCracks"));
    return Texture.Get();
}
void ARogueVFXSystem::GetEarthsplitterFrameRegion(int32 Frame,FVector2D& UV,FVector2D& Size)
{
    const int32 F=FMath::Clamp(Frame,0,3);
    // Measured dense-alpha bounds with two source pixels of breathing room.
    // The original whole1774x887 RGBA image remains unchanged.
    static const int32 Rects[4][4]={{212,227,492,352},{997,203,1637,364},{103,590,813,758},{992,591,1696,757}};
    const int32* R=Rects[F];UV=FVector2D(R[0]/1774.,R[1]/887.);
    Size=FVector2D((R[2]-R[0])/1774.,(R[3]-R[1])/887.);
}
FVector2D ARogueVFXSystem::GetEarthsplitterFrameScale(int32 Frame)
{
    static const FVector2D Sizes[4]={{280,125},{640,161},{710,168},{704,166}};
    return Sizes[FMath::Clamp(Frame,0,3)]/FVector2D(710,168);
}
void ARogueVFXSystem::EarthsplitterStrike(const UObject* Context,FVector Start,FVector Direction,float Reach,float HalfAngleDegrees,bool bCritical)
{
    if(Reach<=0.f||Direction.IsNearlyZero())return;
    URogueLightingSubsystem::Pulse(Context,Start+Direction.GetSafeNormal2D()*Reach*.45f,FLinearColor(1.f,.42f,.10f),FMath::Min(Reach,320.f),.36f,.28f);
    FRogueAudio::Play(Context,TEXT("EarthsplitterImpact"));
    ARogueVFXSystem* V=Get(Context);if(!V)return;
    const FVector Aim=Direction.GetSafeNormal2D();
    const float Heading=FMath::RadiansToDegrees(FMath::Atan2(Aim.Y,Aim.X));
    const float ArcHeight=Reach*2.f*FMath::Clamp(FMath::Sin(FMath::DegreesToRadians(HalfAngleDegrees)),.45f,1.f);
    // A thin blade trace gives immediate coverage feedback. The five sparse
    // fractures linger briefly; no filled disc, repeated per-victim nova or smoke wall.
    const int32 Blade=V->Emit(ERogueVFXSchool::Athena,0,Start,FVector2D(Reach*2.f,ArcHeight),.18f,true,Heading,1,1,0,FVector::ZeroVector,0,nullptr,.38f,false,4);
    if(Blade!=INDEX_NONE)V->Effects[Blade].VisualId=TEXT("EarthsplitterBlade");
    for(int32 Ray=-2;Ray<=2;++Ray)
    {
        const float Angle=HalfAngleDegrees*.35f*Ray;
        const FVector Out=Aim.RotateAngleAxis(Angle,FVector::UpVector);
        const float Width=Reach*(168.f/710.f);
        const float Length=ARogueHero::GetClearMeleeReach(Context,Start,Out,Reach,Width*.5f);
        if(Length<20.f)continue;
        const float FittedWidth=Length*(168.f/710.f);
        const int32 Index=V->Emit(ERogueVFXSchool::Ares,0,Start+Out*(Length*.5f),FVector2D(Length,FittedWidth),.46f,true,Heading+Angle,1,1,0,FVector::ZeroVector,0,nullptr,bCritical?.82f:.68f);
        if(Index==INDEX_NONE)continue;
        FEffect& Effect=V->Effects[Index];Effect.VisualId=TEXT("Earthsplitter");
        Effect.Facing=ERogueVFXFacing::Ground;Effect.bGround=true;
        Effect.TintMultiplier=FLinearColor(1.05f,.92f,.74f,1.f);
        URogueArtSpriteComponent* Art=V->Sprites[Index];Art->TranslucencySortPriority=0;
        if(UTexture2D* Texture=EarthsplitterTexture())
        {
            V->Textures.AddUnique(Texture);FVector2D UV,Size;GetEarthsplitterFrameRegion(0,UV,Size);
            Art->SetArt(Texture,UV,Size,Length,FittedWidth,FLinearColor::White);
        }
    }
    // Apply ground transforms and user-strength tint before the release frame renders.
    V->Tick(0.f);
}
void ARogueVFXSystem::WolfBite(const UObject* Context,FVector Position,FVector Direction,bool bBonded)
{
    auto* V=Get(Context);if(!V)return;
    const float Heading=FMath::RadiansToDegrees(FMath::Atan2(Direction.Y,Direction.X));
    const int32 Index=V->Emit(ERogueVFXSchool::Athena,1,Position,FVector2D(bBonded?40.f:27.f),.16f,false,Heading,.65f,1.f,0,FVector::ZeroVector,0,nullptr,bBonded?.75f:.55f,false,2);
    if(Index!=INDEX_NONE)
    {
        V->Effects[Index].VisualId=bBonded?TEXT("PackwardenBite"):TEXT("WolfBite");
        V->Effects[Index].TintMultiplier=bBonded?FLinearColor(.68f,1.05f,1.15f,1.f):FLinearColor(.88f,1.f,.85f,1.f);
    }
    V->Tick(0.f);
}
void ARogueVFXSystem::PackwardenArrival(const UObject* Context,FVector Position)
{
    FRogueAudio::Play(Context,TEXT("Packwarden"));
    if(auto* V=Get(Context))
    {
        const int32 Index=V->Emit(ERogueVFXSchool::Athena,1,Position,FVector2D(58),.32f,false,0,.6f,1.f,0,FVector::ZeroVector,0,nullptr,.55f,false,2);
        if(Index!=INDEX_NONE)V->Effects[Index].VisualId=TEXT("PackwardenArrival");
    }
}
