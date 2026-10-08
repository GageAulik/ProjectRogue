#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

URogueArtSpriteComponent::URogueArtSpriteComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
    PrimaryComponentTick.TickInterval=1.f/15.f;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    if(Plane.Succeeded()) SetStaticMesh(Plane.Object);
    SetMobility(EComponentMobility::Movable);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false); SetCastShadow(false); bReceivesDecals=false;
    SetRelativeRotation(BillboardRotation());
    SetCullDistance(4800.f);
}

FRotator URogueArtSpriteComponent::BillboardRotation()
{
    return RogueWorldProjection::BillboardRotation();
}
FVector URogueArtSpriteComponent::FootOffset(float Height)
{
    // The image's lower edge rests at the supplied foot point in the fixed camera basis.
    return RogueWorldProjection::FootOffset(Height);
}
FVector URogueArtSpriteComponent::AnchorOffset(float Width,float Height,FVector2D Anchor)
{
    return RogueWorldProjection::AnchorOffset(Width,Height,Anchor);
}
FRogueArtRegion URogueArtSpriteComponent::SanctuaryPropRegion(int32 Cell)
{
    // Measured on the unchanged 1254x1254 exec-31398994 atlas. Last field is the visible foot line.
    // In particular, first-row bases cross y313.5 and the tall-column base crosses y627.
    static const int32 Rects[16][5]={
        {37,4,287,321,319},{341,10,616,321,319},{648,4,918,322,320},{1003,48,1193,319,317},
        {87,324,235,636,634},{377,413,539,637,635},{674,328,878,642,640},{949,470,1243,632,630},
        {44,643,269,921,919},{323,713,602,913,911},{634,755,933,904,902},{966,704,1232,911,909},
        {43,962,279,1227,1225},{317,1007,625,1244,1242},{645,917,920,1252,1250},{946,972,1237,1246,1244}};
    const int32* R=Rects[FMath::Clamp(Cell,0,15)];
    FRogueArtRegion Region;
    Region.UVMin=FVector2D(R[0]/1254.,R[1]/1254.);
    Region.UVSize=FVector2D((R[2]-R[0])/1254.,(R[3]-R[1])/1254.);
    Region.Anchor=FVector2D(.5,double(R[4]-R[1])/(R[3]-R[1]));
    return Region;
}
FRogueArtRegion URogueArtSpriteComponent::EnvironmentFrameRegion(int32 Row,int32 Frame)
{
    // Measured on the unchanged 1774x887 exec-45d7cc0a sheet. Violet ends before the
    // neighboring portal's faint cyan fringe; every frame in a row shares a fixed anchor/extent.
    static const int32 Rects[4][5]={{46,11,176,212,204},{46,224,177,436,425},
        {46,448,176,649,646},{24,657,199,876,869}};
    const int32* R=Rects[FMath::Clamp(Row,0,3)];
    const int32 X=FMath::RoundToInt(FMath::Clamp(Frame,0,7)*1774./8.);
    FRogueArtRegion Region;
    Region.UVMin=FVector2D((X+R[0])/1774.,R[1]/887.);
    Region.UVSize=FVector2D((R[2]-R[0])/1774.,(R[3]-R[1])/887.);
    Region.Anchor=FVector2D(double(1774./16.-R[0])/(R[2]-R[0]),double(R[4]-R[1])/(R[3]-R[1]));
    return Region;
}
void URogueArtSpriteComponent::OnRegister()
{
    Super::OnRegister();
    ApplyMaterial();
    SetComponentTickEnabled(bFlipbook);
}
void URogueArtSpriteComponent::SetArt(UTexture2D* Texture,FVector2D UVMin,FVector2D UVSize,float Width,float Height,FLinearColor Tint)
{
    ArtTexture=Texture; ArtTint=Tint;
    SetRelativeScale3D(FVector(FMath::Max(.1f,Width)/100.f,FMath::Max(.1f,Height)/100.f,1));
    SetUV(UVMin,UVSize);
    if(IsRegistered()) ApplyMaterial();
    SetVisibility(Texture!=nullptr);
}
void URogueArtSpriteComponent::SetUV(FVector2D UVMin,FVector2D UVSize)
{
    AtlasUV=FVector2D(FMath::Clamp(UVMin.X,0.,.99999),FMath::Clamp(UVMin.Y,0.,.99999));
    AtlasSize=FVector2D(FMath::Clamp(UVSize.X,.00001,1.-AtlasUV.X),FMath::Clamp(UVSize.Y,.00001,1.-AtlasUV.Y));
    if(ArtMaterial)
    {
        ArtMaterial->SetScalarParameterValue(TEXT("UOffset"),AtlasUV.X); ArtMaterial->SetScalarParameterValue(TEXT("VOffset"),AtlasUV.Y);
        ArtMaterial->SetScalarParameterValue(TEXT("UScale"),AtlasSize.X); ArtMaterial->SetScalarParameterValue(TEXT("VScale"),AtlasSize.Y);
    }
}
void URogueArtSpriteComponent::SetTint(FLinearColor Tint)
{
    ArtTint=Tint;
    if(ArtMaterial) ArtMaterial->SetVectorParameterValue(TEXT("Tint"),Tint);
}
void URogueArtSpriteComponent::SetMaterialParent(UMaterialInterface* Parent)
{
    if(MaterialParent==Parent) return;
    MaterialParent=Parent;
    ArtMaterial=nullptr;
    if(IsRegistered()) ApplyMaterial();
}
void URogueArtSpriteComponent::ApplyMaterial()
{
    if(!ArtMaterial)
    {
        UMaterialInterface* Parent=MaterialParent?MaterialParent.Get():LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Refinement/M_RogueRefinement.M_RogueRefinement"));
        if(Parent) { ArtMaterial=UMaterialInstanceDynamic::Create(Parent,this); SetMaterial(0,ArtMaterial); }
    }
    if(ArtMaterial)
    {
        ArtMaterial->SetTextureParameterValue(TEXT("AtlasTexture"),ArtTexture);
        SetUV(AtlasUV,AtlasSize); SetTint(ArtTint);
    }
}
void URogueArtSpriteComponent::SetFlipbook(int32 Columns,int32 Rows,int32 Row,float FramesPerSecond,float PhaseSeconds)
{
    bMeasuredEnvironment=false;
    AnimationColumns=FMath::Clamp(Columns,1,64); AnimationRows=FMath::Clamp(Rows,1,64);
    AnimationRow=FMath::Clamp(Row,0,AnimationRows-1); AnimationFPS=FMath::Clamp(FramesPerSecond,1.f,30.f);
    const float Duration=AnimationColumns/AnimationFPS;
    AnimationTime=FMath::Fmod(FMath::Max(0.f,PhaseSeconds),Duration); LastFrame=INDEX_NONE;
    bFlipbook=true; SetComponentTickEnabled(true); AdvanceFlipbook(0.f);
}
void URogueArtSpriteComponent::SetEnvironmentFlipbook(int32 Row,float FramesPerSecond,float PhaseSeconds)
{
    SetFlipbook(8,4,Row,FramesPerSecond,PhaseSeconds);
    bMeasuredEnvironment=true; LastFrame=INDEX_NONE; AdvanceFlipbook(0.f);
}
void URogueArtSpriteComponent::StopFlipbook()
{
    bFlipbook=false; SetComponentTickEnabled(false);
}
void URogueArtSpriteComponent::AdvanceFlipbook(float DeltaTime)
{
    if(!bFlipbook) return;
    AnimationTime=FMath::Fmod(AnimationTime+FMath::Max(0.f,DeltaTime),AnimationColumns/AnimationFPS);
    const int32 Frame=FMath::Clamp(FMath::FloorToInt(AnimationTime*AnimationFPS),0,AnimationColumns-1);
    if(Frame!=LastFrame)
    {
        LastFrame=Frame;
        if(bMeasuredEnvironment)
        {
            const FRogueArtRegion Region=EnvironmentFrameRegion(AnimationRow,Frame);
            SetUV(Region.UVMin,Region.UVSize);
        }
        else SetUV(FVector2D(double(Frame)/AnimationColumns,double(AnimationRow)/AnimationRows),FVector2D(1./AnimationColumns,1./AnimationRows));
    }
}
void URogueArtSpriteComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if(!bFlipbook||!IsVisible()||(GetOwner()&&GetOwner()->IsHidden())) return;
    if(const ARogueGameMode* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr)
    {
        if(Mode->Phase!=ERoguePhase::Playing&&Mode->Phase!=ERoguePhase::Preparation) return;
        // A visible flame/portal keeps animating at wide zoom or tall aspect
        // ratios. Distance is only a CPU fallback for genuinely offscreen art.
        if(AnimationCullDistance>0&&IsValid(Mode->Hero)&&!WasRecentlyRendered(.2f)&&
            FVector::DistSquared2D(GetComponentLocation(),Mode->Hero->GetActorLocation())>FMath::Square(AnimationCullDistance)) return;
    }
    AdvanceFlipbook(DeltaTime);
}
