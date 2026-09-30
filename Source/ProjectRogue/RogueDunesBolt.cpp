#include "RogueDunesBolt.h"
#include "RogueEnemy.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueArena.h"
#include "RogueCasterProjectileArt.h"
#include "RogueVFX.h"
#include "RogueWorldProjection.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

ARogueDunesBolt::ARogueDunesBolt()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Art=CreateDefaultSubobject<URogueArtSpriteComponent>(TEXT("EmberArt"));Art->SetupAttachment(RootComponent);
    Art->SetTranslucentSortPriority(80);SetCanBeDamaged(false);
}
FVector ARogueDunesBolt::CurvePoint(FVector Origin,FVector Aim,float Bend,float Time)
{
    // Piecewise linear by design: every preview segment is the actual path.
    const float Position=FMath::Clamp(Time/Duration,0.f,1.f)*Segments;
    const int32 Index=FMath::Min(Segments-1,FMath::FloorToInt(Position));
    const FVector Side(-Aim.Y,Aim.X,0);
    const auto At=[&](int32 I){const float T=float(I)/Segments;return Origin+Aim*(Speed*Duration*T)+Side*(Bend*FMath::Sin(T*PI));};
    return FMath::Lerp(At(Index),At(Index+1),Position-Index);
}
ARogueDunesBolt* ARogueDunesBolt::Spawn(ARogueEnemy* Owner,FVector Origin,FVector Aim,float Bend,float InDamage,FName Source)
{
    if(!IsValid(Owner)||Owner->bDead||Owner->IsActorBeingDestroyed())return nullptr;
    int32 Count=0;for(TActorIterator<ARogueDunesBolt> It(Owner->GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&++Count>=72)return nullptr;
    auto* Bolt=Owner->GetWorld()->SpawnActor<ARogueDunesBolt>(Origin,FRotator::ZeroRotator);if(!Bolt)return nullptr;
    // Released shots own their captured flight and damage, independent of the
    // caster's next attack, death, or actor destruction.
    Bolt->Start=Origin;Bolt->Direction=Aim.GetSafeNormal2D();Bolt->Curvature=Bend;Bolt->Damage=InDamage;Bolt->SourceId=Source;
    if(Owner->Kind==ARogueEnemy::SpearCommanderKind)
    {
        Bolt->SpearArt=NewObject<URogueSpriteComponent>(Bolt);Bolt->SpearArt->SetupAttachment(Bolt->RootComponent);Bolt->SpearArt->RegisterComponent();
        Bolt->SpearArt->SetSprite(TEXT("Arrow"),76.f,30.f);Bolt->SpearArt->SetTint(FLinearColor(1.f,.84f,.48f));
        Bolt->Art->SetVisibility(false);Bolt->UpdateVisual(Aim);return Bolt;
    }
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/CasterProjectile/M_EmberBolt.M_EmberBolt"));
    auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/CasterProjectile/T_EmberBolt.T_EmberBolt"));
    Bolt->Art->SetMaterialParent(Material);
    Bolt->Art->SetArt(Texture,RogueCasterProjectileArt::UVMin(0),RogueCasterProjectileArt::UVSize(),RogueCasterProjectileArt::Width,RogueCasterProjectileArt::Height);
    Bolt->UpdateVisual(Aim);return Bolt;
}
void ARogueDunesBolt::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{Super::ApplyWorldOffset(Offset,bWorldShift);Start+=Offset;}
void ARogueDunesBolt::UpdateVisual(FVector Travel)
{
    if(SpearArt)
    {
        SpearArt->SetWorldRotation(FRotator(0,Travel.Rotation().Yaw,0));
        SpearArt->SetWorldLocation(GetActorLocation()+FVector(0,0,10));return;
    }
    Art->SetUV(RogueCasterProjectileArt::UVMin(FMath::FloorToInt(Age*RogueCasterProjectileArt::FramesPerSecond)%RogueCasterProjectileArt::FrameCount),RogueCasterProjectileArt::UVSize());
    const FQuat Rotation=ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing::Travel,FMath::RadiansToDegrees(FMath::Atan2(Travel.Y,Travel.X)));
    Art->SetWorldRotation(Rotation);
    const FVector CoreOffset=Rotation.RotateVector(FVector((RogueCasterProjectileArt::CoreX-RogueCasterProjectileArt::CropX-RogueCasterProjectileArt::CropWidth*.5f)*RogueCasterProjectileArt::WorldPerPixel,0,0));
    Art->SetWorldLocation(GetActorLocation()+RogueWorldProjection::TowardCamera()*45.f-CoreOffset);
}
void ARogueDunesBolt::Tick(float Dt)
{
    Super::Tick(Dt);
    const auto* Mode=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Mode||Mode->bVictoryPending){Destroy();return;}
    if(Mode->Phase!=ERoguePhase::Playing)
    {if(Mode->Phase==ERoguePhase::Victory||Mode->Phase==ERoguePhase::Defeat||Mode->Phase==ERoguePhase::Preparation)Destroy();return;}
    const float Next=FMath::Min(Duration,Age+FMath::Max(0.f,Dt));
    // Stop at every curve vertex even on a long frame, rather than shortcutting a bend.
    while(Age<Next&&!IsActorBeingDestroyed())
    {
        const float Boundary=(FMath::FloorToInt((Age+.0001f)/(Duration/Segments))+1)*(Duration/Segments);
        const float EndAge=FMath::Min(Next,Boundary);
        const FVector From=CurvePoint(Start,Direction,Curvature,Age),To=CurvePoint(Start,Direction,Curvature,EndAge);
        if(!ARogueHero::HasClearMeleePath(this,From,To,Radius)){Destroy();return;}
        float Fraction=0;
        if(Mode->Hero&&!Mode->Hero->HasDodgeInvulnerability()&&!Mode->Hero->IsInvulnerable()&&
            ARogueProjectile::SegmentHitsCircle(From,To,Mode->Hero->GetActorLocation(),Radius+24.f,Fraction))
        {Mode->Hero->ReceiveDamage(Damage,SourceId);Destroy();return;}
        if(Mode->Summons)for(ARogueSummon* Ally:Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&
            ARogueProjectile::SegmentHitsCircle(From,To,Ally->GetActorLocation(),Radius+20.f,Fraction))
        {Ally->ReceiveDamage(Damage);Destroy();return;}
        Age=EndAge;SetActorLocation(To);UpdateVisual(To-From);
    }
    if(Age>=Duration)Destroy();
}
