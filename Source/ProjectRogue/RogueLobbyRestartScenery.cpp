#include "RogueArena.h"
#include "RogueLobbyProp.h"
#include "RogueLobbyLayout.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace AuthoredLobby
{
double Cross(const FVector2D& A,const FVector2D& B,const FVector2D& C)
{return (B.X-A.X)*(C.Y-A.Y)-(B.Y-A.Y)*(C.X-A.X);}
TArray<int32> Triangulate(TConstArrayView<FVector2D> Points)
{
    TArray<int32> Remaining,Out;double Area=0;
    for(int32 I=0;I<Points.Num();++I){Remaining.Add(I);Area+=Cross(FVector2D::ZeroVector,Points[I],Points[(I+1)%Points.Num()]);}
    const double Sign=Area>=0?1.:-1.;
    int32 Guard=Points.Num()*Points.Num();
    while(Remaining.Num()>3&&Guard-->0)
    {
        bool Found=false;
        for(int32 I=0;I<Remaining.Num();++I)
        {
            const int32 A=Remaining[(I+Remaining.Num()-1)%Remaining.Num()],B=Remaining[I],C=Remaining[(I+1)%Remaining.Num()];
            if(Sign*Cross(Points[A],Points[B],Points[C])<=.0001)continue;
            bool Occupied=false;
            for(int32 P:Remaining)
            {
                if(P==A||P==B||P==C)continue;
                if(Sign*Cross(Points[A],Points[B],Points[P])>=-.0001&&
                   Sign*Cross(Points[B],Points[C],Points[P])>=-.0001&&
                   Sign*Cross(Points[C],Points[A],Points[P])>=-.0001){Occupied=true;break;}
            }
            if(Occupied)continue;
            if(Sign>0)Out.Append({A,B,C});else Out.Append({C,B,A});
            Remaining.RemoveAt(I);Found=true;break;
        }
        if(!Found){UE_LOG(LogTemp,Error,TEXT("Authored lobby floor triangulation failed"));return {};}
    }
    if(Remaining.Num()==3)
    {if(Sign>0)Out.Append(Remaining);else Out.Append({Remaining[2],Remaining[1],Remaining[0]});}
    return Out;
}
}

void ARogueArena::BuildLobbyFloor()
{
    using namespace RogueLobbyLayout;
    // Walking/click queries use a real horizontal floor. The registered painting
    // is a separate camera-facing plane; it must never be projected twice.
    auto* Floor=NewObject<UProceduralMeshComponent>(this);
    Floor->SetupAttachment(RootComponent);
    Floor->bUseComplexAsSimpleCollision=true;Floor->bUseAsyncCooking=false;
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Floor->SetCollisionResponseToAllChannels(ECR_Ignore);
    Floor->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Floor->SetCastShadow(false);Floor->bReceivesDecals=false;
    Floor->ComponentTags.Append({TEXT("LobbyArchitecture"),TEXT("SanctuaryFloor"),TEXT("LobbyAuthoredCollisionFloor")});
    Floor->SetTranslucentSortPriority(-100);
    AddInstanceComponent(Floor);Floor->RegisterComponent();
    TArray<FVector> Vertices,Normals;TArray<FVector2D> UVs;TArray<FLinearColor> Colors;
    const auto Outline=FloorOutline();
    for(const auto& P:Outline)
    {
        Vertices.Add(ToWorld(P,-.6f));Normals.Add(FVector::UpVector);
        UVs.Add(FVector2D::ZeroVector);Colors.Add(FLinearColor::White);
    }
    const TArray<FProcMeshTangent> Tangents;
    Floor->CreateMeshSection_LinearColor(0,Vertices,AuthoredLobby::Triangulate(Outline),Normals,UVs,Colors,Tangents,true,false);
    Floor->SetVisibility(false);Floor->SetHiddenInGame(true);
}

void ARogueArena::BuildSanctuaryUpgrades()
{
    int32 Count=0;
    for(TActorIterator<ARogueLobbyProp> It(GetWorld());It;++It)
    {
        It->SetLobbyActive(true);
        ++Count;
    }
    if(Count>0)Tags.AddUnique(TEXT("LobbyAuthoredActive"));
    else UE_LOG(LogTemp,Warning,TEXT("LobbyRestart has no saved authored prop actors. Prepare the approved lobby map before reviewing its art."));
    UE_LOG(LogTemp,Display,TEXT("AuthoredLobby active_props=%d saved_actor_transforms_preserved=true"),Count);
}
