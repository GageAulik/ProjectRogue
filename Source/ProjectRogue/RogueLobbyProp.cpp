#include "RogueLobbyProp.h"
#include "RogueLobbyLayout.h"
#include "RogueCampfireArt.h"
#include "RogueWorldProjection.h"
#include "RogueLightingSubsystem.h"
#include "RogueGameMode.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/RendererSettings.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/PlatformTime.h"

namespace
{
FName PromptTag(FName Service)
{
    if(Service==TEXT("DescentGate"))return TEXT("Gate");
    if(Service==TEXT("TalentShrine"))return TEXT("Shrine");
    if(Service==TEXT("Memorial"))return TEXT("Archive");
    if(Service==TEXT("Forge"))return TEXT("Anvil");
    return Service;
}
FVector2D NearestBoundary(const FVector2D& Position,TConstArrayView<FVector2D> Polygon,double& DistanceSquared,FVector2D* NearestEdge=nullptr)
{
    FVector2D Nearest=Position;DistanceSquared=MAX_dbl;
    for(int32 I=0;I<Polygon.Num();++I)
    {
        const FVector2D A=Polygon[I],Edge=Polygon[(I+1)%Polygon.Num()]-A;
        const double T=Edge.SizeSquared()>UE_DOUBLE_SMALL_NUMBER?FMath::Clamp(FVector2D::DotProduct(Position-A,Edge)/Edge.SizeSquared(),0.,1.):0.;
        const FVector2D Point=A+Edge*T;const double D=FVector2D::DistSquared(Point,Position);
        if(D<DistanceSquared){Nearest=Point;DistanceSquared=D;if(NearestEdge)*NearestEdge=Edge;}
    }
    return Nearest;
}
}

ARogueLobbyProp::ARogueLobbyProp()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Foot"));
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));Body->SetupAttachment(RootComponent);
    GoldenGround=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GoldenGround"));GoldenGround->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    for(auto* Mesh:{Body.Get(),GoldenGround.Get()})
    {
        if(Plane.Succeeded())Mesh->SetStaticMesh(Plane.Object);
        Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);Mesh->SetCastShadow(false);Mesh->bReceivesDecals=false;Mesh->SetCullDistance(0);
    }
    GoldenGround->SetVisibility(false);Tags.Add(TEXT("LobbyAuthoredProp"));
}

void ARogueLobbyProp::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);RefreshArt();
}

void ARogueLobbyProp::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    // Native placed actors can load without rerunning construction. Restore
    // fresh instance materials from saved asset properties in editor and PIE.
    if(Body&&GoldenGround&&!HasAnyFlags(RF_ClassDefaultObject))RefreshArt();
}

FVector2D ARogueLobbyProp::GetEffectiveNativeSize() const
{
    if(LayerId==TEXT("Flame"))return RogueCampfireArt::Flame(0).NativeSize;
    if(LayerId==TEXT("Hearth"))return RogueCampfireArt::Hearth().NativeSize;
    return NativeSize;
}

FVector2D ARogueLobbyProp::GetEffectivePivot() const
{
    if(LayerId==TEXT("Flame"))return RogueCampfireArt::Flame(0).Pivot;
    if(LayerId==TEXT("Hearth"))return RogueCampfireArt::Hearth().Pivot;
    return Pivot;
}

void ARogueLobbyProp::RefreshArt()
{
    Tags.AddUnique(TEXT("LobbyAuthoredProp"));
    const FVector2D ArtSize=GetEffectiveNativeSize(),ArtPivot=GetEffectivePivot();
    const FVector2D Size=ArtSize*WorldUnitsPerPixel;
    Body->SetRelativeRotation(RogueWorldProjection::BillboardRotation());
    Body->SetRelativeScale3D(FVector(FMath::Max(.1,Size.X)/100.,FMath::Max(.1,Size.Y)/100.,1));
    Body->SetRelativeLocation(RogueWorldProjection::AnchorOffset(Size.X,Size.Y,ArtPivot)+
        (bBackground?RogueWorldProjection::TowardCamera()*-3000.f:FVector::ZeroVector));
    Body->ComponentTags.Reset();Body->ComponentTags.Append({TEXT("LobbyArt"),TEXT("LobbyAuthoredBody")});
    if(!LayerId.IsNone())Body->ComponentTags.Add(LayerId);
    if(!ServiceId.IsNone()){Body->ComponentTags.AddUnique(ServiceId);Body->ComponentTags.AddUnique(PromptTag(ServiceId));}
    Body->ComponentTags.Add(bBackground?TEXT("LobbyAuthoredBackground"):TEXT("LobbyAuthoredCutout"));
    UMaterialInterface* Parent=Material;
    if(bGoldenLight)Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SanctuaryUpgrades/M_GoldenDescent.M_GoldenDescent"));
    BodyMaterial=Parent?UMaterialInstanceDynamic::Create(Parent,this):nullptr;
    if(BodyMaterial)BodyMaterial->SetFlags(RF_Transient);
    if(BodyMaterial&&(LayerId==TEXT("Flame")||LayerId==TEXT("Hearth")))
    {
        BodyMaterial->SetVectorParameterValue(TEXT("NativeGrid"),FLinearColor(
            FMath::RoundToInt(ArtSize.X),FMath::RoundToInt(ArtSize.Y),0,0));
        BodyMaterial->SetScalarParameterValue(TEXT("Quantize"),1.f);
        if(LayerId==TEXT("Hearth"))
        {
            const auto& Image=RogueCampfireArt::Hearth();
            if(auto* Texture=LoadObject<UTexture2D>(nullptr,Image.Texture))
            {
                BodyMaterial->SetTextureParameterValue(TEXT("AtlasTexture"),Texture);
                BodyMaterial->SetVectorParameterValue(TEXT("Crop"),Image.Crop());
            }
        }
    }
    Body->SetMaterial(0,BodyMaterial);Body->SetVisibility(bVisibleInLobby&&Parent!=nullptr);
    // The wall mirror sits behind the central light shaft. Keep the beam below
    // ordinary props and the player, while letting it blend over the mirror.
    Body->SetTranslucentSortPriority(bBackground?-150:LayerId==TEXT("Quest")?-20:bGoldenLight?-10:0);
    if(bGoldenLight)
    {
        // The original ground ring is projected exactly once, by the game camera.
        GoldenGround->SetRelativeLocation(FVector(0,0,1));GoldenGround->SetRelativeRotation(FRotator::ZeroRotator);
        GoldenGround->SetRelativeScale3D(FVector(2.6,2.6,1));GoldenGround->SetTranslucentSortPriority(-60);
        GoldenGround->ComponentTags={TEXT("LobbyArt"),TEXT("DifficultyGround"),TEXT("LobbyAuthoredGround")};
        auto* GroundParent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SanctuaryUpgrades/M_GoldenGround.M_GoldenGround"));
        GroundMaterial=GroundParent?UMaterialInstanceDynamic::Create(GroundParent,this):nullptr;
        if(GroundMaterial)GroundMaterial->SetFlags(RF_Transient);
        GoldenGround->SetMaterial(0,GroundMaterial);
        const FLinearColor Tint(1.f,.64f,.13f,.9f);
        if(BodyMaterial)BodyMaterial->SetVectorParameterValue(TEXT("Tint"),Tint);
        if(GroundMaterial)GroundMaterial->SetVectorParameterValue(TEXT("Tint"),Tint);
    }
    else{GroundMaterial=nullptr;GoldenGround->SetMaterial(0,nullptr);}
    GoldenGround->SetVisibility(bVisibleInLobby&&bGoldenLight&&GroundMaterial!=nullptr);
    CampfireFrame=INDEX_NONE;UpdateCampfireAnimation();
    UpdateFootSorting();
}

void ARogueLobbyProp::BeginPlay()
{
    Super::BeginPlay();RefreshArt();
    if(LayerId==TEXT("PlayerReference")){SetActorHiddenInGame(true);SetActorTickEnabled(false);return;}
    if(bGoldenLight)URogueLightingSubsystem::AddLight(RootComponent,{0,0,45},{1.f,.69f,.24f},380,.68f,.04f);
    else if(ServiceId==TEXT("Forge"))URogueLightingSubsystem::AddLight(RootComponent,{0,0,65},{.85f,.29f,.055f},180,.32f,.075f);
    else if(ServiceId==TEXT("DescentGate"))URogueLightingSubsystem::AddLight(RootComponent,{0,0,65},{.10f,.62f,.38f},250,.38f,.025f);
    else if(LayerId==TEXT("Flame"))URogueLightingSubsystem::AddLight(RootComponent,{0,0,35},{1.f,.42f,.12f},220,.65f,.1f);
}

void ARogueLobbyProp::SetLobbyActive(bool bActive)
{
    const bool bEditorReferenceInGame=LayerId==TEXT("PlayerReference")&&GetWorld()&&GetWorld()->IsGameWorld();
    SetActorHiddenInGame(!bActive||!bVisibleInLobby||bEditorReferenceInGame);
    SetActorTickEnabled(bActive&&bVisibleInLobby&&!bEditorReferenceInGame);
}

void ARogueLobbyProp::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);UpdateFootSorting();UpdateCampfireAnimation();
    if(BodyMaterial&&ServiceId==TEXT("DescentGate"))
    {
        const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
        const float Activity=Mode?Mode->IsDescentPoolDeparturePending()?Mode->GetDescentPoolDepartureProgress():Mode->IsInsideDescentPool()?.28f:0.f:0.f;
        BodyMaterial->SetScalarParameterValue(TEXT("WaterActivity"),Activity);
    }
}

bool ARogueLobbyProp::ShouldTickIfViewportsOnly() const
{
    return LayerId==TEXT("Flame")&&bVisibleInLobby;
}

void ARogueLobbyProp::UpdateCampfireAnimation()
{
    if(LayerId!=TEXT("Flame")||!BodyMaterial)return;
    int32 Frame=RogueCampfireArt::FrameAt(FPlatformTime::Seconds());
    if(Frame==CampfireFrame)return;
    auto* Texture=LoadObject<UTexture2D>(nullptr,RogueCampfireArt::Flame(Frame).Texture);
    if(!Texture)
    {
        Frame=0;Texture=LoadObject<UTexture2D>(nullptr,RogueCampfireArt::Flame(0).Texture);
    }
    if(!Texture)return;
    // Only transient sampling changes per pose. The effective canvas is fixed
    // across the loop; saved material, prop fields, foot and attachment stay intact.
    BodyMaterial->SetTextureParameterValue(TEXT("AtlasTexture"),Texture);
    BodyMaterial->SetVectorParameterValue(TEXT("Crop"),RogueCampfireArt::Flame(Frame).Crop());
    CampfireFrame=Frame;
}

void ARogueLobbyProp::UpdateFootSorting()
{
    if(!Body||bBackground)return;
    const auto* Settings=GetDefault<URendererSettings>();
    FVector Axis=RogueWorldProjection::Forward();
    if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)Axis=Settings->TranslucentSortAxis;
    FVector SortFoot=GetActorLocation();
    // Hearth and flame are one depth group, even though their art feet differ.
    // A tiny local bias draws the flame above its own stones without a global
    // priority that would also draw it over characters standing in front.
    if(LayerId==TEXT("Flame"))
        if(const auto* Hearth=Cast<ARogueLobbyProp>(GetAttachParentActor());Hearth&&Hearth->LayerId==TEXT("Hearth"))
            SortFoot=Hearth->GetActorLocation()+RogueWorldProjection::TowardCamera()*.1f;
    float Offset=FVector::DotProduct(SortFoot-Body->Bounds.Origin,Axis);
    if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByDistance)
    {
        const auto* PC=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr;
        const FVector View=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():RogueWorldProjection::CameraLocation();
        Offset=(SortFoot-View).Size()-(Body->Bounds.Origin-View).Size();
    }
    Body->SetTranslucencySortDistanceOffset(Offset);
}

FVector ARogueLobbyProp::GetInteractionPosition() const
{return GetActorTransform().TransformPosition(InteractionOffset);}
FVector ARogueLobbyProp::GetPromptAnchor() const
{
    const double Height=PromptHeight>0?PromptHeight:bGoldenLight?220.:NativeSize.Y*WorldUnitsPerPixel*Pivot.Y;
    return GetActorLocation()+RogueWorldProjection::Up()*Height*FMath::Abs(GetActorScale3D().Y)+FVector(0,0,2);
}
TArray<FVector2D> ARogueLobbyProp::WorldPolygon(const FRogueLobbyContactPolygon& Polygon) const
{
    TArray<FVector2D> Out;Out.Reserve(Polygon.Points.Num());
    for(const auto& P:Polygon.Points)Out.Add(FVector2D(GetActorTransform().TransformPosition(FVector(P,0))));
    return Out;
}
bool ARogueLobbyProp::IsContactClear(const FVector& Position,float Radius) const
{
    if(bBackground||!bVisibleInLobby)return true;
    const FVector2D P(Position);const double Limit=FMath::Max(0.,double(Radius)-.01);
    for(const auto& Local:ContactPolygons)
    {
        if(Local.Points.Num()<3)continue;const auto Polygon=WorldPolygon(Local);double Distance;
        NearestBoundary(P,Polygon,Distance);
        if(RogueLobbyLayout::ContainsPolygonPoint(P,Polygon)||Distance<Limit*Limit)return false;
    }
    if(ContactPolygons.IsEmpty()&&BlockerRadius>0)
    {
        const FVector Scale=GetActorScale3D();const double R=BlockerRadius*FMath::Max(FMath::Abs(Scale.X),FMath::Abs(Scale.Y))+Limit;
        return FVector2D::DistSquared(P,FVector2D(GetActorTransform().TransformPosition(BlockerOffset)))>=R*R;
    }
    return true;
}
FVector ARogueLobbyProp::ResolveContact(const FVector& Position,float Radius) const
{
    if(bBackground||!bVisibleInLobby)return Position;
    FVector2D P(Position);
    for(const auto& Local:ContactPolygons)
    {
        if(Local.Points.Num()<3)continue;const auto Polygon=WorldPolygon(Local);double Distance;
        FVector2D Edge;
        const FVector2D Nearest=NearestBoundary(P,Polygon,Distance,&Edge);
        const bool Inside=RogueLobbyLayout::ContainsPolygonPoint(P,Polygon);
        if(!Inside&&Distance>=FMath::Square(double(Radius)))continue;
        FVector2D Direction=Inside?Nearest-P:P-Nearest;
        if(Direction.IsNearlyZero())
        {
            Direction=FVector2D(-Edge.Y,Edge.X).GetSafeNormal();
            if(RogueLobbyLayout::ContainsPolygonPoint(Nearest+Direction*.1,Polygon))Direction=-Direction;
        }
        P=Nearest+Direction.GetSafeNormal()*(Radius+.02);
    }
    if(ContactPolygons.IsEmpty()&&BlockerRadius>0)
    {
        const FVector2D Center(GetActorTransform().TransformPosition(BlockerOffset));const FVector Scale=GetActorScale3D();
        const double R=BlockerRadius*FMath::Max(FMath::Abs(Scale.X),FMath::Abs(Scale.Y))+Radius;
        FVector2D D=P-Center;if(D.SizeSquared()<R*R)
        {if(D.IsNearlyZero())D=FVector2D(RogueWorldProjection::Down().GetSafeNormal2D());P=Center+D.GetSafeNormal()*(R+.02);}
    }
    return FVector(P,Position.Z);
}

ARogueLobbyProp* ARogueLobbyProp::FindForService(const UWorld* World,FName Id)
{
    if(World)for(TActorIterator<ARogueLobbyProp> It(World);It;++It)
        if(It->ServiceId==Id&&It->bInteractionOwner&&It->bVisibleInLobby)return *It;
    return nullptr;
}
FVector ARogueLobbyProp::ServiceFoot(const UObject* Context,int32 Index)
{
    if(auto* Prop=FindForService(Context?Context->GetWorld():nullptr,RogueLobbyLayout::Stations()[FMath::Clamp(Index,0,8)].Id))return Prop->GetActorLocation();
    return RogueLobbyLayout::StationFoot(Index);
}
FVector ARogueLobbyProp::ServiceApproach(const UObject* Context,int32 Index)
{
    if(auto* Prop=FindForService(Context?Context->GetWorld():nullptr,RogueLobbyLayout::Stations()[FMath::Clamp(Index,0,8)].Id))return Prop->GetInteractionPosition();
    return RogueLobbyLayout::StationApproach(Index);
}
bool ARogueLobbyProp::IsPositionClear(const UWorld* World,const FVector& Position,float Radius)
{
    if(World)for(TActorIterator<ARogueLobbyProp> It(World);It;++It)if(!It->IsContactClear(Position,Radius))return false;
    return true;
}
FVector ARogueLobbyProp::ResolveContacts(const UWorld* World,const FVector& Position,float Radius)
{
    FVector Out=Position;
    if(World)for(TActorIterator<ARogueLobbyProp> It(World);It;++It)Out=It->ResolveContact(Out,Radius);
    return Out;
}
