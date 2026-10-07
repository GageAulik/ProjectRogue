#include "RogueVFX.h"
#include "RogueArtSpriteComponent.h"
#include "RogueHero.h"
#include "RogueWorldProjection.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
UMaterialInterface* GeometryMaterial(bool Contour)
{
    static TWeakObjectPtr<UMaterialInterface> Cached[2];const int32 I=Contour?1:0;
    if(!Cached[I].IsValid())Cached[I]=LoadObject<UMaterialInterface>(nullptr,Contour?
        TEXT("/Game/Art/SpellEffects/M_PowerContour.M_PowerContour"):
        TEXT("/Game/Art/SpellEffects/M_PowerThread.M_PowerThread"));
    return Cached[I].Get();
}
FLinearColor GeometryColor(ERogueVFXSchool School)
{
    static const FLinearColor Colors[]={ {.30f,.62f,1.f},{.88f,.12f,.03f},{.32f,.78f,1.f},
        {.08f,.54f,.85f},{1.f,.68f,.23f},{.65f,.88f,.70f},{.50f,.25f,.72f},{.70f,.86f,.72f},{.46f,.58f,.18f} };
    return Colors[FMath::Clamp(int32(School),0,8)];
}
FName SegmentParameter(int32 I,bool Data)
{
    static TArray<FName> Names=[]
    {
        TArray<FName> Out;Out.Reserve(128);
        for(int32 N=0;N<64;++N)
        {Out.Add(FName(*FString::Printf(TEXT("Segment%d"),N)));Out.Add(FName(*FString::Printf(TEXT("SegmentData%d"),N)));}
        return Out;
    }();
    return Names[I*2+(Data?1:0)];
}
}

void ARogueVFXSystem::SetMoltenRiver(const UObject* Context,const TArray<FRogueMoltenRiverNode>& Nodes)
{
    auto* V=Get(Context,!Nodes.IsEmpty());if(!V)return;
    V->MoltenRiverNodes.Reset(FMath::Min(64,Nodes.Num()));
    for(const auto& N:Nodes)if(N.Radius>0.f&&N.Lifetime>N.Age&&!N.From.ContainsNaN()&&!N.To.ContainsNaN())
    {V->MoltenRiverNodes.Add(N);if(V->MoltenRiverNodes.Num()==64)break;}
    if(V->MoltenRiverNodes.IsEmpty())
    {if(V->MoltenRiver)V->MoltenRiver->SetVisibility(false);return;}
    FVector Min(MAX_dbl,MAX_dbl,0),Max(-MAX_dbl,-MAX_dbl,0);
    for(const auto& N:V->MoltenRiverNodes)
    {
        const double R=N.Radius+12.;
        Min.X=FMath::Min(Min.X,FMath::Min(N.From.X,N.To.X)-R);Min.Y=FMath::Min(Min.Y,FMath::Min(N.From.Y,N.To.Y)-R);
        Max.X=FMath::Max(Max.X,FMath::Max(N.From.X,N.To.X)+R);Max.Y=FMath::Max(Max.Y,FMath::Max(N.From.Y,N.To.Y)+R);
    }
    V->MoltenCenter=(Min+Max)*.5;V->MoltenCenter.Z=7.f;
    V->MoltenExtent=FVector2D(Max.X-Min.X,Max.Y-Min.Y);
    if(!V->MoltenRiverMaterial)
    {
        auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SpellEffects/M_MoltenRiver.M_MoltenRiver"));
        if(!Parent)return; // Renderer absence never changes a contact or clock.
        V->MoltenRiverMaterial=UMaterialInstanceDynamic::Create(Parent,V);
    }
    if(!V->MoltenRiver)
    {
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));if(!Mesh)return;
        V->MoltenRiver=NewObject<UStaticMeshComponent>(V,TEXT("MoltenRiverUnion"));
        V->MoltenRiver->SetupAttachment(V->RootComponent);V->AddInstanceComponent(V->MoltenRiver);
        V->MoltenRiver->SetStaticMesh(Mesh);V->MoltenRiver->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        V->MoltenRiver->SetCastShadow(false);V->MoltenRiver->bReceivesDecals=false;
        V->MoltenRiver->SetComponentTickEnabled(false);V->MoltenRiver->TranslucencySortPriority=0;
        V->MoltenRiver->SetMaterial(0,V->MoltenRiverMaterial);V->MoltenRiver->RegisterComponent();
    }
    V->MoltenRiver->SetWorldLocation(V->MoltenCenter);V->MoltenRiver->SetWorldRotation(FRotator::ZeroRotator);
    V->MoltenRiver->SetWorldScale3D(FVector(V->MoltenExtent.X/100.f,V->MoltenExtent.Y/100.f,1.f));
    V->UpdateMoltenRiver(ARogueHero::EffectsStrength(Context));
}
void ARogueVFXSystem::UpdateMoltenRiver(float Strength)
{
    if(!MoltenRiver||!MoltenRiverMaterial||MoltenRiverNodes.IsEmpty())return;
    MoltenRiver->SetVisibility(Strength>0.f&&Visible(MoltenCenter,MoltenExtent));
    MoltenRiverMaterial->SetScalarParameterValue(TEXT("Count"),MoltenRiverNodes.Num());
    // A 9 Hz visual clock and fixed 130-unit/s currents never inherit attack tempo.
    MoltenRiverMaterial->SetScalarParameterValue(TEXT("Phase"),FMath::FloorToFloat(MoltenVisualAge*9.f)/9.f);
    MoltenRiverMaterial->SetScalarParameterValue(TEXT("Strength"),FMath::Clamp(Strength,0.f,1.f));
    MoltenRiverMaterial->SetVectorParameterValue(TEXT("Origin"),FLinearColor(MoltenCenter.X,MoltenCenter.Y,0,0));
    MoltenRiverMaterial->SetVectorParameterValue(TEXT("LogicalOffset"),FLinearColor(MoltenLogicalOffset.X,MoltenLogicalOffset.Y,0,0));
    for(int32 I=0;I<MoltenRiverNodes.Num();++I)
    {
        const auto& N=MoltenRiverNodes[I];
        MoltenRiverMaterial->SetVectorParameterValue(SegmentParameter(I,false),FLinearColor(N.From.X-MoltenCenter.X,N.From.Y-MoltenCenter.Y,N.To.X-MoltenCenter.X,N.To.Y-MoltenCenter.Y));
        const float Fade=FMath::Clamp((N.Lifetime-N.Age)/.65f,0.f,1.f);
        MoltenRiverMaterial->SetVectorParameterValue(SegmentParameter(I,true),FLinearColor(N.Radius,Fade,N.DistanceAlong,0));
    }
}
FRogueMoltenRiverSnapshot ARogueVFXSystem::GetMoltenRiverSnapshot() const
{
    FRogueMoltenRiverSnapshot S;S.Nodes=MoltenRiverNodes.Num();S.VisualAge=MoltenVisualAge;
    S.bVisible=MoltenRiver&&MoltenRiver->IsVisible();S.Center=MoltenCenter;S.Extent=MoltenExtent;return S;
}

void ARogueVFXSystem::SetPowerLinkPersistent(const UObject* Context,FName Key,FName Id,FVector Start,FVector End,float Width,bool Active,float Opacity)
{
    if(Key.IsNone())return;auto* V=Get(Context,Active);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    const FVector2D Direction=ProjectDirection(End-Start);const FVector Center=(Start+End)*.5f;
    const FVector2D Size(FMath::Max(2.f,float(Direction.Size())),FMath::Clamp(Width,8.f,54.f));
    if(!Active||Direction.IsNearlyZero()||ARogueHero::EffectsStrength(Context)<=0.f||!V->Visible(Center,Size))
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    if(Id==TEXT("Thunderbolt")||Id==TEXT("IonSparks"))
    {
        int32 Links=0;bool Duplicate=false;
        for(int32 I=0;I<V->Effects.Num();++I)
        {
            const auto& Other=V->Effects[I];if(I==Index||!Other.bActive||!Other.bPowerThread||Other.VisualId!=Id)continue;
            ++Links;
            Duplicate|=(Other.VineVisibleStart.Equals(Start,24.f)&&Other.VineVisibleEnd.Equals(End,24.f))||
                (Other.VineVisibleStart.Equals(End,24.f)&&Other.VineVisibleEnd.Equals(Start,24.f));
        }
        // Repeated storm waves still deliver every earned contact. Their
        // coincident render paths share a representative, with a bounded set
        // of unique electrical edges rather than filling the whole sprite pool.
        if(Duplicate||(Index==INDEX_NONE&&Links>=36)){if(Index!=INDEX_NONE)V->Release(Index);++V->Counters.Culled;return;}
    }
    if(Index!=INDEX_NONE&&!V->Effects[Index].bPowerThread){V->Release(Index);Index=INDEX_NONE;}
    auto* Parent=GeometryMaterial(false);if(!Parent)return;
    if(Index==INDEX_NONE)Index=V->Emit(SchoolForPower(Id),0,Center,Size,100000.f,false,0,1,1,0,FVector::ZeroVector,0,nullptr,Opacity,true,INDEX_NONE,Parent);
    if(Index==INDEX_NONE)return;
    auto& E=V->Effects[Index];E.PersistentId=Key;E.VisualId=Id;E.bPowerThread=true;E.Facing=ERogueVFXFacing::ScreenDirection;
    E.Origin=Center;E.Size=Size;E.VineVisibleStart=Start;E.VineVisibleEnd=End;E.Opacity=FMath::Clamp(Opacity,0.f,1.f);
    E.Rotation=FMath::RadiansToDegrees(FMath::Atan2(Direction.Y,Direction.X));V->UpdatePowerGeometry(Index,ARogueHero::EffectsStrength(Context));
}
void ARogueVFXSystem::SetPowerContourPersistent(const UObject* Context,FName Key,FName Id,FVector Center,float Radius,float Width,bool Active,float Progress,float Opacity)
{
    if(Key.IsNone())return;auto* V=Get(Context,Active);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    const FVector2D Size(FMath::Max(4.f,Radius*2.f));
    if(!Active||ARogueHero::EffectsStrength(Context)<=0.f||!V->Visible(Center,Size))
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    if(Id==TEXT("StoneWard"))
    {
        int32 Rings=0;bool Duplicate=false;
        for(int32 I=0;I<V->Effects.Num();++I)
        {
            const auto& Other=V->Effects[I];if(I==Index||!Other.bActive||!Other.bPowerContour||Other.VisualId!=Id)continue;
            ++Rings;Duplicate|=Other.Origin.Equals(Center,28.f)&&FMath::IsNearlyEqual(Other.Size.X,Size.X,32.f);
        }
        if(Duplicate||(Index==INDEX_NONE&&Rings>=16)){if(Index!=INDEX_NONE)V->Release(Index);++V->Counters.Culled;return;}
    }
    if(Index!=INDEX_NONE&&!V->Effects[Index].bPowerContour){V->Release(Index);Index=INDEX_NONE;}
    auto* Parent=GeometryMaterial(true);if(!Parent)return;
    if(Index==INDEX_NONE)Index=V->Emit(SchoolForPower(Id),2,Center,Size,100000.f,true,0,1,1,0,FVector::ZeroVector,0,nullptr,Opacity,true,INDEX_NONE,Parent);
    if(Index==INDEX_NONE)return;
    auto& E=V->Effects[Index];E.PersistentId=Key;E.VisualId=Id;E.bPowerContour=true;E.Facing=ERogueVFXFacing::Ground;
    E.Origin=Center;E.Size=Size;E.ContourWidth=FMath::Clamp(Width,4.f,22.f);E.MasteryProgress=Progress;E.Opacity=FMath::Clamp(Opacity,0.f,1.f);
    V->UpdatePowerGeometry(Index,ARogueHero::EffectsStrength(Context));
}
void ARogueVFXSystem::UpdatePowerGeometry(int32 Index,float Strength)
{
    auto& E=Effects[Index];auto* Sprite=Sprites[Index].Get();
    const float Fade=E.PersistentId.IsNone()?FMath::Clamp((1.f-(E.Age-E.Delay)/E.Duration)*4.f,0.f,1.f):1.f;
    const float Scale=E.PersistentId.IsNone()?FMath::Lerp(E.StartScale,E.EndScale,FMath::Clamp((E.Age-E.Delay)/E.Duration,0.f,1.f)):1.f;
    Sprite->SetWorldScale3D(FVector(E.Size.X*Scale/100.f,E.Size.Y*Scale/100.f,1.f));
    Sprite->SetWorldRotation(GetFacingRotation(E.Facing,E.Rotation));
    Sprite->SetWorldLocation(E.Origin+FVector(0,0,E.bPowerContour?9.f:28.f));
    const auto Color=GeometryColor(E.School);Sprite->SetTint(FLinearColor(Color.R,Color.G,Color.B,E.Opacity*Strength*Fade));
    if(auto* M=Cast<UMaterialInstanceDynamic>(Sprite->GetMaterial(0)))
    {
        M->SetScalarParameterValue(TEXT("Phase"),FMath::FloorToFloat(E.Age*9.f)/9.f);
        M->SetScalarParameterValue(TEXT("School"),int32(E.School));
        M->SetScalarParameterValue(TEXT("Width"),E.bPowerContour?E.ContourWidth/FMath::Max(1.f,E.Size.X):.5f);
        M->SetScalarParameterValue(TEXT("Progress"),E.MasteryProgress);
    }
    Sprite->SetVisibility(Strength>0.f);
    const int32 Frame=FMath::FloorToInt(E.Age*9.f);if(Frame!=E.Frame){E.Frame=Frame;++Counters.FrameChanges;}
}
int32 ARogueVFXSystem::EmitContour(FName Id,FVector Center,float Radius,float Duration,float Opacity,float Start,float End)
{
    auto* Parent=GeometryMaterial(true);if(!Parent)return INDEX_NONE;
    const int32 Index=Emit(SchoolForPower(Id),2,Center,FVector2D(Radius*2.f),Duration,true,0,Start,End,0,FVector::ZeroVector,0,nullptr,Opacity,false,INDEX_NONE,Parent);
    if(Index==INDEX_NONE)return Index;
    auto& E=Effects[Index];E.bPowerContour=true;E.VisualId=Id;E.Facing=ERogueVFXFacing::Ground;
    E.ContourWidth=FMath::Clamp(Radius*.055f,5.f,16.f);UpdatePowerGeometry(Index,ARogueHero::EffectsStrength(this));return Index;
}
