#include "RogueVFX.h"
#include "RogueArtSpriteComponent.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    int32 CellFor(FName Id)
    {
        if(Id==TEXT("EmberFront")||Id==TEXT("SearingStrike"))return 0;
        if(Id==TEXT("SearingReady"))return 1;
        if(Id==TEXT("BloomSeed"))return 5;
        if(Id==TEXT("BloomOutline"))return 8;
        static const FName Ids[]={TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"),TEXT("GraniteRing"),
            TEXT("MoonScythe"),TEXT("PestilentBloom"),TEXT("FrozenSpikes"),TEXT("SearingBrand"),TEXT("FrozenSpikesWarning")};
        for(int32 I=0;I<9;++I)if(Ids[I]==Id)return I;
        return INDEX_NONE;
    }
    // Dense-alpha bounds measured from the untouched 1774x887 generated atlas.
    // Rectangles discard diffuse cell-edge noise and isolate neighboring effects.
    void Region(int32 Cell,FVector2D& UV,FVector2D& Size)
    {
        static const int32 R[8][4]={{40,90,440,406},{495,117,834,389},{894,120,1325,389},{1342,65,1755,403},
            {82,486,432,836},{471,498,868,836},{908,471,1309,837},{1360,483,1728,831}};
        const int32* P=R[FMath::Clamp(Cell,0,7)];
        UV=FVector2D(P[0]/1774.,P[1]/887.);
        Size=FVector2D((P[2]-P[0])/1774.,(P[3]-P[1])/887.);
    }
    UMaterialInterface* Material()
    {
        static TWeakObjectPtr<UMaterialInterface> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/SpellEffects/M_SpellEffects.M_SpellEffects"));
        return Cached.Get();
    }
    UTexture2D* FaultTexture()
    {
        static TWeakObjectPtr<UTexture2D> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_FaultLine.T_FaultLine"));
        return Cached.Get();
    }
    UTexture2D* EmberTexture()
    {
        static TWeakObjectPtr<UTexture2D> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_EmberFan.T_EmberFan"));
        return Cached.Get();
    }
    void EmberRegion(int32 Frame,FVector2D& UV,FVector2D& Size)
    {
        // Align the measured casting tips of both rows without altering the PNG.
        // The first row's crop ends in the empty gutter before the next row.
        const int32 Row=Frame/3;
        UV=FVector2D(((Frame%3)*512.+24.)/1536.,(Row*512.+(Row==0?120.:73.))/1024.);
        Size=FVector2D(480./1536.,420./1024.);
    }
    UTexture2D* CinderTexture()
    {
        static TWeakObjectPtr<UTexture2D> Cached;
        if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_CinderTrail.T_CinderTrail"));
        return Cached.Get();
    }
    void CinderRegion(int32 Frame,FVector2D& UV,FVector2D& Size)
    {
        UV=FVector2D((Frame*543.+56.)/2172.,290./724.);
        Size=FVector2D(442./2172.,156./724.);
    }
}
UTexture2D* ARogueVFXSystem::MasteryEffectTexture()
{
    static TWeakObjectPtr<UTexture2D> Cached;
    if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/SpellEffects/T_SpellEffects.T_SpellEffects"));
    return Cached.Get();
}
int32 ARogueVFXSystem::EmitMastery(FName Id,FVector Position,float Radius,FVector Direction,float Duration,AActor* Follow)
{
    const int32 Cell=CellFor(Id);
    if(Cell==INDEX_NONE)return INDEX_NONE;
    const float R=FMath::Max(.5f,Radius);
    const FName Parent=Id==TEXT("EmberFront")?FName(TEXT("EmberFan")):
        Id==TEXT("SearingStrike")||Id==TEXT("SearingReady")?FName(TEXT("SearingBrand")):
        Id==TEXT("BloomSeed")||Id==TEXT("BloomOutline")?FName(TEXT("PestilentBloom")):Id;
    const int32 Index=Emit(SchoolForPower(Parent),2,Position,FVector2D(R*2),Duration,true,0,1,1,0,FVector::ZeroVector,0,Follow,1.f,false,INDEX_NONE,Material());
    if(Index==INDEX_NONE)return Index;
    FEffect& E=Effects[Index];E.MasteryCell=Cell;E.VisualId=Id;E.Frame=0;
    E.Rotation=FMath::RadiansToDegrees(FMath::Atan2(Direction.Y,Direction.X));
    E.Facing=Cell==1||Cell==5||Cell==6||Cell==7?ERogueVFXFacing::Upright:ERogueVFXFacing::Ground;
    E.bGround=E.Facing==ERogueVFXFacing::Ground;
    if(Cell==0) E.Size=FVector2D(R,R*2.f*FMath::Sin(FMath::DegreesToRadians(40.f)));
    if(Cell==2)
    {
        const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
        const float Area=Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f;
        E.Size=FVector2D(R,90.f*Area);
    }
    if(Cell==1)E.Size=FVector2D(2.f*R,.72f*R);
    if(Cell==5)E.Size=FVector2D(2.f*R,1.7f*R);
    if(Cell==6)E.Size=FVector2D(2.f*R,2.1f*R);
    if(Cell==7)E.Size=FVector2D(FMath::Clamp(R*1.5f,32.f,100.f),FMath::Clamp(R*1.7f,38.f,114.f));
    if(Cell==3||Cell==8)E.Rotation=0.f;
    UTexture2D* Texture=Cell==0?EmberTexture():Cell==2?FaultTexture():Cell==1?CinderTexture():MasteryEffectTexture();if(Texture)Textures.AddUnique(Texture);
    FVector2D UV,UVSize;Region(Cell,UV,UVSize);
    if(Cell==2){UV=FVector2D(24./1536.,288./1024.);UVSize=FVector2D(1488./1536.,456./1024.);}
    if(Cell==1)CinderRegion(0,UV,UVSize);
    if(Cell==0)EmberRegion(0,UV,UVSize);
    URogueArtSpriteComponent* Sprite=Sprites[Index];Sprite->SetMaterialParent(Material());Sprite->TranslucencySortPriority=Cell==7?2:0;
    Sprite->SetArt(Texture,UV,UVSize,E.Size.X,E.Size.Y,FLinearColor::White);
    UpdateMastery(Index,FMath::Clamp(ARogueHero::EffectsStrength(this),0.f,1.f));
    return Index;
}
void ARogueVFXSystem::SetMasteryPersistent(const UObject* Context,FName Key,FName Id,FVector Position,float Radius,FVector Direction,bool bVisible,float Progress)
{
    if(Key.IsNone())return;
    auto* V=Get(Context,bVisible);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    if(!bVisible||ARogueHero::EffectsStrength(Context)<=0.f||!V->Visible(Position,FVector2D(Radius*2)))
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    if(Index!=INDEX_NONE&&V->Effects[Index].VisualId!=Id){V->Release(Index);Index=INDEX_NONE;}
    if(Index==INDEX_NONE)Index=V->EmitMastery(Id,Position,Radius,Direction,100000.f);
    if(Index==INDEX_NONE)return;
    FEffect& E=V->Effects[Index];E.PersistentId=Key;E.Origin=Position;E.Follow.Reset();
    E.MasteryProgress=FMath::Clamp(Progress,0.f,1.f);
    const float R=FMath::Max(.5f,Radius);
    E.Size=FVector2D(2.f*R);
    E.Rotation=FMath::RadiansToDegrees(FMath::Atan2(Direction.Y,Direction.X));
    if(E.MasteryCell==2)
    {
        // Keep the source's cross-section fixed while revealing its length.
        // Branch cracks extend decoratively beyond the narrow damaging cleft.
        E.Size=FVector2D(R,(R/FMath::Max(.001f,E.MasteryProgress))*(456.f/1488.f));
    }
    if(E.MasteryCell==1)E.Size=FVector2D(2.f*R,.72f*R);
    if(E.MasteryCell==5)E.Size=FVector2D(2.f*R,1.7f*R);
    if(E.MasteryCell==6)E.Size=FVector2D(2.f*R,2.1f*R);
    if(E.MasteryCell==3||E.MasteryCell==8)E.Rotation=0.f;
    if(Id==TEXT("EmberFront"))
    {
        // The authored six-frame fan travels as a short front. Its width grows
        // with the real cone while its body leaves the already-hit ground.
        const float Length=FMath::Min(45.f,R);
        E.Size=FVector2D(Length,FMath::Max(1.f,2.f*R*FMath::Sin(FMath::DegreesToRadians(40.f))));
        E.Origin=Position+Direction.GetSafeNormal2D()*(R-Length);
    }
    if(Id==TEXT("SearingStrike"))
    {
        E.Size=FVector2D(2.f*R,1.3f*R);
        E.Origin=Position-Direction.GetSafeNormal2D()*R;
    }
    V->UpdateMastery(Index,FMath::Clamp(ARogueHero::EffectsStrength(Context),0.f,1.f));
}
void ARogueVFXSystem::UpdateMastery(int32 Index,float Strength)
{
    FEffect& E=Effects[Index];URogueArtSpriteComponent* Sprite=Sprites[Index];
    const bool Persistent=!E.PersistentId.IsNone();
    const float Progress=Persistent?E.MasteryProgress:FMath::Clamp(E.Age/E.Duration,0.f,1.f);
    if(E.MasteryCell==0)
    {
        const int32 Frame=FMath::Clamp(FMath::FloorToInt(Progress*6.f),0,5);
        if(Frame!=E.Frame){FVector2D UV,Size;EmberRegion(Frame,UV,Size);Sprite->SetUV(UV,Size);E.Frame=Frame;++Counters.FrameChanges;}
    }
    if(E.MasteryCell==1)
    {
        const int32 Frame=Progress>.70f?3:Progress>.40f?2:FMath::FloorToInt(E.Age*6.f)%2;
        if(Frame!=E.Frame){FVector2D UV,Size;CinderRegion(Frame,UV,Size);Sprite->SetUV(UV,Size);E.Frame=Frame;++Counters.FrameChanges;}
    }
    if(E.MasteryCell==2||E.MasteryCell==5)
    {
        // The material animates molten flow and individual plant fronds/spores.
        // Use the gameplay-owned clock, so menus freeze every visual phase.
        const int32 Frame=FMath::FloorToInt(E.Age*12.f)%12;
        if(Frame!=E.Frame){E.Frame=Frame;++Counters.FrameChanges;}
    }
    FVector Position=E.Follow.IsValid()?E.Follow->GetActorLocation()+E.FollowOffset:E.Origin;
    if(E.MasteryCell==0||E.MasteryCell==2)
        Position+=GetFacingRotation(ERogueVFXFacing::Ground,E.Rotation).GetAxisX()*E.Size.X*.5f;
    float Opacity=Strength;
    if(E.MasteryCell==1)Opacity*=.78f;
    if(E.MasteryCell==5)Opacity*=FMath::Clamp(E.Age*4.f,0.f,1.f);
    // The mature plant occupies a whole damage footprint. Keep enemies and
    // their attack warnings visible through its fronds; the seed stays solid.
    if(E.VisualId==TEXT("PestilentBloom"))Opacity*=.45f;
    if(E.MasteryCell==1||E.MasteryCell==5)Opacity*=FMath::Clamp((1.f-Progress)*5.f,0.f,1.f);
    else if(!Persistent&&E.MasteryCell!=8)Opacity*=FMath::Clamp((1.f-Progress)*3.f,0.f,1.f);
    // A ground plane is projected once. Upright plants/ice are already painted
    // with depth, so their pivot sits in the footprint rather than at the image center.
    if(E.Facing==ERogueVFXFacing::Ground)Position.Z+=7.f;
    else if(E.MasteryCell==7)Position.Z+=50.f;
    else
    {
        const FVector2D Anchor(.5,E.MasteryCell==6?.78:E.MasteryCell==1?.83:.70);
        Position+=URogueArtSpriteComponent::AnchorOffset(E.Size.X,E.Size.Y,Anchor)+
            RogueWorldProjection::GroundClearanceOffset(E.Size.Y,Anchor)+FVector(0,0,8);
    }
    Sprite->SetWorldScale3D(FVector(E.Size.X/100.f,E.Size.Y/100.f,1));
    Sprite->SetWorldRotation(GetFacingRotation(E.Facing,E.Rotation));
    Sprite->SetWorldLocation(Position);
    Sprite->SetTint(E.VisualId==TEXT("BloomOutline")?FLinearColor(.45f,1.f,.45f,Opacity*.65f):FLinearColor(1,1,1,Opacity));
    if(auto* MID=Cast<UMaterialInstanceDynamic>(Sprite->GetMaterial(0)))
    {
        MID->SetScalarParameterValue(TEXT("Style"),E.MasteryCell);
        MID->SetScalarParameterValue(TEXT("Phase"),E.Age);
        MID->SetScalarParameterValue(TEXT("Progress"),Progress);
        MID->SetScalarParameterValue(TEXT("Reveal"),E.MasteryCell==2&&Persistent?FMath::Max(.001f,Progress):1.f);
    }
    Sprite->SetVisibility(Sprite->GetArtTexture()!=nullptr&&Strength>0.f);
}
