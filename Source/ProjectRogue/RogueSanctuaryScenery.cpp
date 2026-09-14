#include "RogueArena.h"
#include "RogueCrossroadsArt.h"
#include "RogueArtSpriteComponent.h"
#include "RogueLightingSubsystem.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "RogueBlessingAltarRegion.inl"

void ARogueArena::BuildSanctuaryUpgrades()
{
    UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SanctuaryUpgrades/T_BlessingAltar.T_BlessingAltar"));
    const FVector LightFoot=FVector::ZeroVector;
    const auto AddArt=[&](FName Tag,const TCHAR* Material,float Width,float Height,const FVector& Position,bool bGround)
    {
        auto* Art=NewObject<URogueArtSpriteComponent>(this);
        Art->SetupAttachment(RootComponent);
        Art->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,Material));
        Art->SetArt(Texture,{0,0},{1,1},Width,Height,FLinearColor(1.f,.64f,.13f,.9f));
        Art->SetRelativeRotation(bGround?FRotator::ZeroRotator:URogueArtSpriteComponent::BillboardRotation());
        Art->SetRelativeLocation(Position);Art->SetTranslucentSortPriority(bGround?-60:-10);
        Art->ComponentTags.Add(Tag);AddInstanceComponent(Art);Art->RegisterComponent();Track(Art);
        return Art;
    };
    auto* GoldenGround=AddArt(TEXT("DifficultyGround"),TEXT("/Game/Art/SanctuaryUpgrades/M_GoldenGround.M_GoldenGround"),260,260,LightFoot+FVector(0,0,1),true);
    URogueLightingSubsystem::AddLight(GoldenGround,GoldenGround->GetComponentTransform().InverseTransformPosition(
        GetActorTransform().TransformPosition(LightFoot+FVector(0,0,45))),FLinearColor(1.f,.69f,.24f),380.f,.68f,.04f);
    const FVector2D LightAnchor(.5,.98);
    const FVector LightCenter=LightFoot+URogueArtSpriteComponent::AnchorOffset(275,620,LightAnchor)+
        RogueWorldProjection::GroundClearanceOffset(620,LightAnchor);
    AddArt(TEXT("DifficultyLight"),TEXT("/Game/Art/SanctuaryUpgrades/M_GoldenDescent.M_GoldenDescent"),275,620,LightCenter,false);

    const FVector AltarFoot(-40,490,0);
    const FVector2D Anchor(BlessingAltarRegion[4],BlessingAltarRegion[5]);
    const float Height=180.f,Width=Height*float(BlessingAltarRegion[2]/BlessingAltarRegion[3]);
    auto* Altar=NewObject<URogueArtSpriteComponent>(this);Altar->SetupAttachment(RootComponent);
    Altar->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_EnvironmentSprite.M_EnvironmentSprite")));
    Altar->SetArt(Texture,{BlessingAltarRegion[0],BlessingAltarRegion[1]},{BlessingAltarRegion[2],BlessingAltarRegion[3]},Width,Height);
    const FVector Clearance=RogueWorldProjection::GroundClearanceOffset(Height,Anchor);
    Altar->SetRelativeLocation(AltarFoot+URogueArtSpriteComponent::AnchorOffset(Width,Height,Anchor)+Clearance);
    Altar->ComponentTags.Add(TEXT("BlessingAltar"));AddInstanceComponent(Altar);Altar->RegisterComponent();Track(Altar);
    auto* Shadow=AddContactShadow(AltarFoot,Width*.64f,Width*.32f);
    const FVector FlameFoot=AltarFoot+Clearance+RogueWorldProjection::Up()*(Height*.66f)+RogueWorldProjection::TowardCamera();
    auto* Flame=AmbientMotion(0,FlameFoot,Width*.24f,Height*.22f,AnimationPhase(AltarFoot),FLinearColor(1.f,.85f,.42f));
    URogueLightingSubsystem::AddLight(Flame,Flame->GetComponentTransform().InverseTransformPosition(
        GetActorTransform().TransformPosition(AltarFoot+FVector(0,0,65))),FLinearColor(1.f,.52f,.16f),300.f,.62f,.12f);
    FScenery Scenery;Scenery.Component=Altar;Scenery.Motion=Flame;Scenery.Foot=AltarFoot;
    Scenery.BasePosition=Altar->GetRelativeLocation();Scenery.Size={Width,Height};Scenery.Shadow=Shadow;
    Scenery.ShadowBaseSize={Width*.64f,Width*.32f};
    FRogueArtRegion Region;Region.UVMin={BlessingAltarRegion[0],BlessingAltarRegion[1]};
    Region.UVSize={BlessingAltarRegion[2],BlessingAltarRegion[3]};Region.Anchor=Anchor;
    ConfigureSceneryShadow(Scenery,Region);SanctuaryScenery.Add(Scenery);
    SanctuaryBlockers.Add({FVector2D(AltarFoot),32.f});
    for(int32 Cell:{0,2})
    {
        const FVector Foot(Cell==0?390.f:-390.f,-420,0);
        const float Size=Cell==0?185.f:210.f;
        auto* Body=NewObject<URogueArtSpriteComponent>(this);Body->SetupAttachment(RootComponent);
        const auto R=RogueCrossroadsArt::Configure(Body,Cell,Size,Foot);
        Body->ComponentTags.Add(Cell==0?TEXT("Quests"):TEXT("Dealer"));
        AddInstanceComponent(Body);Body->RegisterComponent();Track(Body);
        auto* Contact=AddContactShadow(Foot,Size*.65f,Size*.3f);
        FScenery S;S.Component=Body;S.Foot=Foot;S.BasePosition=Body->GetRelativeLocation();S.Size=RogueCrossroadsArt::Dimensions(Cell,Size);
        S.Shadow=Contact;S.ShadowBaseSize={Size*.65f,Size*.3f};ConfigureSceneryShadow(S,R);
        // The painting already owns its candles/lantern. A second center flame
        // floated over the chronicle; keep only their bounded light contribution.
        SanctuaryScenery.Add(S);SanctuaryBlockers.Add({FVector2D(Foot),34.f});
        URogueLightingSubsystem::AddLight(Body,Body->GetComponentTransform().InverseTransformPosition(GetActorTransform().TransformPosition(Foot+FVector(0,0,60))),
            Cell==0?FLinearColor(.52f,.22f,.85f):FLinearColor(1.f,.53f,.12f),260.f,.45f,.08f);
    }
}
