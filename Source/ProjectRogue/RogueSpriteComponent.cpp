#include "RogueSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueActorShadowSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/RendererSettings.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/Actor.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSummon.h"
#include "Engine/World.h"
#include "RogueItemArt.h"
#include "Kismet/GameplayStatics.h"

URogueSpriteComponent::URogueSpriteComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (Plane.Succeeded()) SetStaticMesh(Plane.Object);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCastShadow(false);
    bReceivesDecals = false;
    SetRelativeRotation(RogueWorldProjection::BillboardRotation());
    SetRelativeLocation(RogueWorldProjection::FootOffset(SpriteHeight));
}

void URogueSpriteComponent::OnRegister()
{
    Super::OnRegister();
    ApplyVisual();
    SetComponentTickEnabled(IsCharacterSprite());
    if(GetOwner()) PreviousOwnerPosition=GetOwner()->GetActorLocation();
    if(GetWorld())if(auto* Shadows=GetWorld()->GetSubsystem<URogueActorShadowSubsystem>())Shadows->RegisterSprite(this);
}

void URogueSpriteComponent::OnUnregister()
{
    if(GetWorld())if(auto* Shadows=GetWorld()->GetSubsystem<URogueActorShadowSubsystem>())Shadows->UnregisterSprite(this);
    Super::OnUnregister();
}

bool URogueSpriteComponent::IsActorBodySprite() const
{
    if(const auto* Hero=Cast<ARogueHero>(GetOwner()))return Hero->Sprite==this;
    if(const auto* Enemy=Cast<ARogueEnemy>(GetOwner()))return Enemy->Sprite==this;
    if(const auto* Ally=Cast<ARogueSummon>(GetOwner()))return Ally->Sprite==this;
    return false;
}

float URogueSpriteComponent::GetVisualElevation() const
{
    if(!IsActorBodySprite()||!URogueActorShadowSubsystem::LightingEnabled())return 0.f;
    float Height=0.f;
    if(const auto* Enemy=Cast<ARogueEnemy>(GetOwner());Enemy&&ARogueEnemy::IsFlyingKind(Enemy->Kind))
    {
        Height=Enemy->Kind==ARogueEnemy::WhirlBatKind?24.f:30.f;
        // The last approach visually lowers the creature, without changing contact geometry.
        if(const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;Mode&&Mode->Hero)
        {
            const float Distance=FVector::Dist2D(Enemy->GetActorLocation(),Mode->Hero->GetActorLocation());
            Height*=FMath::GetMappedRangeValueClamped(FVector2D(30,170),FVector2D(.2f,1.f),Distance);
        }
    }
    else if(const auto* Ally=Cast<ARogueSummon>(GetOwner());Ally&&Ally->GetKind()==ERogueSummonKind::Ghost)Height=16.f;
    if(Height<=0.f)return 0.f;
    // Separate from animation frame pivots; pausing freezes the hover and its ground footprint.
    const float Phase=GetOwner()->GetUniqueID()*.731f;
    Height=FMath::Max(0.f,Height+FMath::Sin(HoverTime*3.4f+Phase)*3.f);
    if(AnimationState==ERogueAnimationState::Death)
        Height*=1.f-FMath::Clamp(AnimationTime/FMath::Max(.1f,GetAnimationDuration(ERogueAnimationState::Death)),0.f,1.f);
    return Height;
}

float URogueSpriteComponent::GetContactShadowOpacity() const
{
    float Opacity=FMath::Clamp(SpriteTint.A,0.f,1.f);
    if(AnimationState==ERogueAnimationState::Death)
    {
        const float Progress=AnimationTime/FMath::Max(.1f,GetAnimationDuration(ERogueAnimationState::Death));
        Opacity*=1.f-FMath::SmoothStep(.30f,1.f,Progress);
    }
    return Opacity;
}

bool URogueSpriteComponent::IsCharacterSprite() const
{
    return AnimationProfile != nullptr || SpriteName==TEXT("Hero") || SpriteName==TEXT("Shade") || SpriteName==TEXT("Shield") ||
        SpriteName==TEXT("Spirit") || SpriteName==TEXT("Beast") || SpriteName==TEXT("Elite") || SpriteName==TEXT("Boss") ||
        SpriteName==TEXT("Harpy") || SpriteName==TEXT("Archer") || SpriteName==TEXT("Gorgon") || SpriteName==TEXT("Hound") ||
        SpriteName==TEXT("Minotaur") || SpriteName==TEXT("Oracle");
}

void URogueSpriteComponent::ApplyWorldOffset(const FVector& InOffset,bool bWorldShift)
{
    Super::ApplyWorldOffset(InOffset,bWorldShift);
    PreviousOwnerPosition+=InOffset;
}

void URogueSpriteComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if(!GetOwner() || !IsCharacterSprite()) return;
    const FVector Position=GetOwner()->GetActorLocation();
    const FVector Delta=Position-PreviousOwnerPosition;
    PreviousOwnerPosition=Position;
    if(!FMath::IsNearlyEqual(GetVisualElevation(),AppliedVisualElevation))ApplyFrameTransform();
    UpdateGroundSorting();
    if (const ARogueGameMode* Mode = Cast<ARogueGameMode>(UGameplayStatics::GetGameMode(this)))
    {
        const bool bWalk = Mode->Phase == ERoguePhase::Preparation && !Mode->bSanctuaryMenuOpen;
        const bool bDeath = AnimationState == ERogueAnimationState::Death &&
            (Mode->Phase == ERoguePhase::Defeat || Mode->Phase == ERoguePhase::Victory);
        if (Mode->Phase != ERoguePhase::Playing && !bWalk && !bDeath) return;
    }
    if (AnimationState == ERogueAnimationState::Idle || AnimationState == ERogueAnimationState::Move ||
        (IsAnimationFinished() && AnimationState != ERogueAnimationState::Death))
    {
        UpdateLocomotion(Delta,DeltaTime);
    }
    HoverTime+=FMath::Max(0.f,DeltaTime);
    AdvanceAnimation(DeltaTime);
    if(!FMath::IsNearlyEqual(GetVisualElevation(),AppliedVisualElevation))ApplyFrameTransform();
}

void URogueSpriteComponent::UpdateLocomotion(const FVector& Movement,float DeltaTime)
{
    if(DeltaTime<=0.f) return;
    const float Speed=Movement.Size2D()/DeltaTime;
    // Separation and navigation corrections are not intentional walking. Enter
    // and leave at different speeds, with a short stop grace at path corners.
    if(Speed>=12.f) { bLocomotionMoving=true; LocomotionStopTime=0.f; }
    else if(Speed<6.f)
    {
        LocomotionStopTime+=DeltaTime;
        if(LocomotionStopTime>=.12f) bLocomotionMoving=false;
    }
    else LocomotionStopTime=0.f;
    PlayAnimation(bLocomotionMoving?ERogueAnimationState::Move:ERogueAnimationState::Idle);
    const float Horizontal=RogueWorldProjection::ScreenDirection(Movement).X/DeltaTime;
    if(bLocomotionMoving&&FMath::Abs(Horizontal)>=FMath::Max(18.f,Speed*.25f))
    {
        if(Horizontal*Facing<0.f)
        {
            OppositeFacingTime+=DeltaTime;
            if(OppositeFacingTime>=.06f) { SetFacing(Horizontal); OppositeFacingTime=0.f; }
        }
        else OppositeFacingTime=0.f;
    }
    else OppositeFacingTime=0.f;
}

void URogueSpriteComponent::SetSprite(FName Name, float Width, float Height)
{
    const bool bChanged = SpriteName != Name;
    SpriteName = Name;
    SpriteWidth=Width; SpriteHeight=Height;
    SetComponentTickEnabled(IsCharacterSprite());
    SetRelativeScale3D(FVector(Facing * Width / 100.f, Height / 100.f, 1));
    SetRelativeRotation(RogueWorldProjection::BillboardRotation());
    SetRelativeLocation(RogueWorldProjection::FootOffset(Height));
    if (bChanged) { AnimationProfile = nullptr; AnimationProfileId = NAME_None; }
    else if (AnimationProfile) ApplyFrameTransform();
    if (IsRegistered() && (bChanged || !SpriteMaterial)) ApplyVisual();
    if(IsRegistered()&&GetWorld())if(auto* Shadows=GetWorld()->GetSubsystem<URogueActorShadowSubsystem>())Shadows->RegisterSprite(this);
}

void URogueSpriteComponent::SetTint(FLinearColor Color)
{
    SpriteTint = Color;
    if (SpriteMaterial) SpriteMaterial->SetVectorParameterValue(TEXT("Tint"), Color);
}

bool URogueSpriteComponent::SetAnimationProfile(FName Id)
{
    if (AnimationProfileId == Id && AnimationProfile) return true;
    AnimationProfile = URogueAnimationProfile::Resolve(Id);
    AnimationProfileId = AnimationProfile ? Id : NAME_None;
    AnimationState = ERogueAnimationState::Idle;
    AnimationTime = AnimationDurationOverride = 0.f;
    bLocomotionMoving=false; LocomotionStopTime=OppositeFacingTime=0.f;
    LastFrame = INDEX_NONE;
    ApplyVisual();
    SetComponentTickEnabled(IsCharacterSprite() || AnimationProfile != nullptr);
    return AnimationProfile != nullptr;
}

void URogueSpriteComponent::SetFacing(float DirectionX)
{
    if (FMath::Abs(DirectionX) <= .05f) return;
    const float Desired=DirectionX<0.f?-1.f:1.f;
    if(Desired==Facing) return;
    Facing = Desired;
    ApplyFrameTransform();
}

void URogueSpriteComponent::PlayAnimation(ERogueAnimationState State, bool bRestart, float DurationOverride)
{
    if (!AnimationProfile || !AnimationProfile->FindClip(State)) return;
    if (State == AnimationState && !bRestart) return;
    if (AnimationState == ERogueAnimationState::Death && State != ERogueAnimationState::Death && !bRestart) return;
    // A hit flash cannot obscure a committed attack warning or the player's dodge pose.
    if (State == ERogueAnimationState::Hit && !IsAnimationFinished() &&
        (AnimationState == ERogueAnimationState::Attack || AnimationState == ERogueAnimationState::Dodge)) return;
    AnimationState = State;
    AnimationTime = 0.f;
    AnimationDurationOverride = DurationOverride;
    LastFrame = INDEX_NONE;
    ApplyAnimationFrame();
}

void URogueSpriteComponent::AdvanceAnimation(float DeltaTime)
{
    AnimationTime += FMath::Max(0.f, DeltaTime);
    ApplyAnimationFrame();
}

bool URogueSpriteComponent::IsAnimationFinished() const
{
    if (!AnimationProfile) return true;
    const FRogueAnimationClip* Clip = AnimationProfile->FindClip(AnimationState);
    return !Clip || (!Clip->bLoop && AnimationTime >= (AnimationDurationOverride > 0.f ? AnimationDurationOverride : Clip->Duration()));
}

float URogueSpriteComponent::GetAnimationDuration(ERogueAnimationState State) const
{
    const FRogueAnimationClip* Clip = AnimationProfile ? AnimationProfile->FindClip(State) : nullptr;
    return Clip ? Clip->Duration() : .4f;
}

float URogueSpriteComponent::GetAttackReleaseTime(float DurationOverride) const
{
    const FRogueAnimationClip* Clip = AnimationProfile ? AnimationProfile->FindClip(ERogueAnimationState::Attack) : nullptr;
    return Clip ? (DurationOverride > 0.f ? DurationOverride : Clip->Duration()) * Clip->ReleaseFrame / FMath::Max(1, Clip->FrameCount) : DurationOverride * .5f;
}

int32 URogueSpriteComponent::GetFrameIndex() const
{
    const FRogueAnimationClip* Clip = AnimationProfile ? AnimationProfile->FindClip(AnimationState) : nullptr;
    return Clip ? Clip->FrameAt(AnimationTime, AnimationDurationOverride) : 0;
}

void URogueSpriteComponent::ApplyAnimationFrame()
{
    if (!AnimationProfile) return;
    const int32 Frame = GetFrameIndex();
    if (Frame == LastFrame) return;
    LastFrame = Frame;
    const FRogueAnimationFrame Layout = AnimationProfile->GetFrameLayout(Frame);
    if (SpriteMaterial)
    {
        SpriteMaterial->SetScalarParameterValue(TEXT("UScale"), Layout.UVMax.X - Layout.UVMin.X);
        SpriteMaterial->SetScalarParameterValue(TEXT("VScale"), Layout.UVMax.Y - Layout.UVMin.Y);
        SpriteMaterial->SetScalarParameterValue(TEXT("UOffset"), Layout.UVMin.X);
        SpriteMaterial->SetScalarParameterValue(TEXT("VOffset"), Layout.UVMin.Y);
        for (int32 Index = 0; Index < 16; ++Index)
        {
            const FVector4 Plane = Layout.ClipPlanes.IsValidIndex(Index) ? Layout.ClipPlanes[Index] : FVector4(0,0,1,0);
            SpriteMaterial->SetVectorParameterValue(FName(*FString::Printf(TEXT("FrameClip%d"), Index)), FLinearColor(Plane.X,Plane.Y,Plane.Z,Plane.W));
        }
    }
    ApplyFrameTransform();
}

void URogueSpriteComponent::SetWorldFacing(const FVector& WorldDirection)
{
    SetFacing(RogueWorldProjection::ScreenDirection(WorldDirection).X);
}

void URogueSpriteComponent::ApplyFrameTransform()
{
    AppliedVisualElevation=GetVisualElevation();
    if (!AnimationProfile)
    {
        SetRelativeScale3D(FVector(Facing * SpriteWidth / 100.f, SpriteHeight / 100.f, 1.f));
        if(IsActorBodySprite())SetRelativeLocation(RogueWorldProjection::FootOffset(SpriteHeight)+FVector(0,0,AppliedVisualElevation));
        return;
    }
    const FRogueAnimationFrame Layout = AnimationProfile->GetFrameLayout(GetFrameIndex());
    const FVector2D Extent = Layout.UVMax - Layout.UVMin;
    const FVector2D Center = (Layout.UVMin + Layout.UVMax) * .5;
    // A larger attack frame gets a larger plane at the same pixel density. The feet remain
    // anchored to the actor, so neither flipping nor changing poses can crop or stretch it.
    const FVector2D AtlasWorldSize = AnimationProfile->GetAtlasWorldSize(SpriteWidth, SpriteHeight);
    const float W = AtlasWorldSize.X;
    const float H = AtlasWorldSize.Y;
    SetRelativeScale3D(FVector(Facing * W * Extent.X / 100.f, H * Extent.Y / 100.f, 1.f));
    SetRelativeLocation(RogueWorldProjection::FrameCenterOffset(Center,Layout.Anchor,W,H,Facing)+FVector(0,0,AppliedVisualElevation));
    UpdateGroundSorting();
}

void URogueSpriteComponent::UpdateGroundSorting()
{
    if(!GetOwner()||!IsCharacterSprite()||!IsRegistered())return;
    const FVector Foot=GetOwner()->GetActorLocation()+FVector(0,0,2),Center=Bounds.Origin;
    const auto* Settings=GetDefault<URendererSettings>();
    float Offset=0.f;
    if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)
        Offset=FVector::DotProduct(Foot-Center,Settings->TranslucentSortAxis);
    else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByProjectedZ)
        Offset=FVector::DotProduct(Foot-Center,RogueWorldProjection::Forward());
    else
    {
        const auto* PC=UGameplayStatics::GetPlayerController(this,0);
        const FVector View=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():
            Foot+RogueWorldProjection::CameraLocation();
        Offset=(Foot-View).Size()-(Center-View).Size();
    }
    SetTranslucencySortDistanceOffset(Offset);
}

void URogueSpriteComponent::ApplyVisual()
{
    UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr,
        RogueScarcityItems::ArtIndex(SpriteName)!=INDEX_NONE?
        TEXT("/Game/Art/Scarcity/M_ItemPixel32.M_ItemPixel32"):
        TEXT("/Game/Art/Animations/M_RogueAnimated.M_RogueAnimated"));
    if (!Parent) return;
    if (!SpriteMaterial || SpriteMaterial->Parent != Parent)
    {
        SpriteMaterial = UMaterialInstanceDynamic::Create(Parent, this);
        SetMaterial(0, SpriteMaterial);
    }
    const ARogueEnemy* Enemy=Cast<ARogueEnemy>(GetOwner());
    SpriteMaterial->SetScalarParameterValue(TEXT("LightingReceive"),IsActorBodySprite()||(Enemy&&Enemy->ShieldSprite==this)?1.f:0.f);
    if (AnimationProfile)
    {
        VisualTexture = AnimationProfile->Texture.LoadSynchronous();
        if (VisualTexture) SpriteMaterial->SetTextureParameterValue(TEXT("AtlasTexture"), VisualTexture);
        SpriteMaterial->SetVectorParameterValue(TEXT("Tint"), SpriteTint);
        LastFrame = INDEX_NONE;
        ApplyAnimationFrame();
        return;
    }
    static const TArray<FName> Names = { TEXT("Hero"), TEXT("Shade"), TEXT("Shield"), TEXT("Spirit"),
        TEXT("Beast"), TEXT("Elite"), TEXT("Boss"), TEXT("Column"), TEXT("BrokenColumn"), TEXT("Tomb"),
        TEXT("Brazier"), TEXT("Shrub"), TEXT("Arch"), TEXT("Rock"), TEXT("XP"), TEXT("Loot") };
    static const TArray<FName> Expansion = { TEXT("Harpy"),TEXT("Archer"),TEXT("Gorgon"),TEXT("Hound"),
        TEXT("Minotaur"),TEXT("Oracle"),TEXT("Gate"),TEXT("Shrine"),TEXT("Armory"),TEXT("SpearIcon"),
        TEXT("BowIcon"),TEXT("StaffIcon"),TEXT("ArmorIcon"),TEXT("BootsIcon"),TEXT("AmuletIcon"),TEXT("Laurel") };
    const bool bExpansion=Expansion.Contains(SpriteName);
    const int32 Cell = bExpansion?Expansion.IndexOfByKey(SpriteName):Names.IndexOfByKey(SpriteName);
    FVector2D UVMin(0, 0), UVMax(1, 1), RelicSize;
    if (RogueItemArt::GetUV(SpriteName, UVMin, RelicSize))
    {
        UVMax = UVMin + RelicSize;
        VisualTexture = LoadObject<UTexture2D>(nullptr, RogueItemArt::TexturePath(SpriteName));
    }
    else if (SpriteName==TEXT("Minotaur") || SpriteName==TEXT("Oracle"))
    {
        // Dedicated frames keep elite weapons and effects clear of neighboring atlas cells.
        VisualTexture = LoadObject<UTexture2D>(nullptr, SpriteName==TEXT("Minotaur") ?
            TEXT("/Game/Art/T_RogueMinotaur.T_RogueMinotaur") : TEXT("/Game/Art/T_RogueOracle.T_RogueOracle"));
        SpriteMaterial->SetScalarParameterValue(TEXT("UVScale"), 1.f);
        SpriteMaterial->SetScalarParameterValue(TEXT("UOffset"), 0.f);
        SpriteMaterial->SetScalarParameterValue(TEXT("VOffset"), 0.f);
    }
    else if (Cell != INDEX_NONE)
    {
        VisualTexture = LoadObject<UTexture2D>(nullptr,bExpansion?TEXT("/Game/Art/T_RogueExpansion.T_RogueExpansion"):TEXT("/Game/Art/T_RogueAtlas.T_RogueAtlas"));
        SpriteMaterial->SetScalarParameterValue(TEXT("UVScale"), .25f);
        SpriteMaterial->SetScalarParameterValue(TEXT("UOffset"), (Cell % 4) * .25f);
        SpriteMaterial->SetScalarParameterValue(TEXT("VOffset"), (Cell / 4) * .25f);
        GetAtlasUV(SpriteName, UVMin, UVMax);
    }
    else
    {
        VisualTexture = MakeGlyph(SpriteName);
        SpriteMaterial->SetScalarParameterValue(TEXT("UVScale"), 1.f);
        SpriteMaterial->SetScalarParameterValue(TEXT("UOffset"), 0.f);
        SpriteMaterial->SetScalarParameterValue(TEXT("VOffset"), 0.f);
    }
    if (VisualTexture) SpriteMaterial->SetTextureParameterValue(TEXT("AtlasTexture"), VisualTexture);
    SpriteMaterial->SetScalarParameterValue(TEXT("UScale"), UVMax.X - UVMin.X);
    SpriteMaterial->SetScalarParameterValue(TEXT("VScale"), UVMax.Y - UVMin.Y);
    SpriteMaterial->SetScalarParameterValue(TEXT("UOffset"), UVMin.X);
    SpriteMaterial->SetScalarParameterValue(TEXT("VOffset"), UVMin.Y);
    for (int32 Index = 0; Index < 16; ++Index)
        SpriteMaterial->SetVectorParameterValue(FName(*FString::Printf(TEXT("FrameClip%d"), Index)), FLinearColor(0,0,1,0));
    SpriteMaterial->SetVectorParameterValue(TEXT("Tint"), SpriteTint);
}

bool URogueSpriteComponent::GetAtlasUV(FName Name, FVector2D& UVMin, FVector2D& UVMax)
{
    struct FRegion { FName Name; FIntRect Bounds; };
    static const FRegion Regions[] = {
        {TEXT("Harpy"),{12,18,303,318}}, {TEXT("Archer"),{358,6,620,315}},
        {TEXT("Gorgon"),{649,8,928,315}}, {TEXT("Hound"),{960,6,1246,317}},
        {TEXT("Minotaur"),{12,326,352,644}}, {TEXT("Oracle"),{359,318,602,645}},
        {TEXT("Gate"),{630,319,937,644}}, {TEXT("Shrine"),{955,318,1234,643}},
        {TEXT("Armory"),{25,650,290,935}}, {TEXT("SpearIcon"),{328,644,610,942}},
        {TEXT("BowIcon"),{636,644,920,923}}, {TEXT("StaffIcon"),{975,642,1228,946}},
        {TEXT("ArmorIcon"),{14,946,297,1238}}, {TEXT("BootsIcon"),{341,943,606,1218}},
        {TEXT("AmuletIcon"),{677,940,884,1224}}, {TEXT("Laurel"),{944,958,1243,1219}} };
    for (const FRegion& Region : Regions) if (Region.Name == Name)
    {
        UVMin = FVector2D(Region.Bounds.Min) / 1254.f;
        UVMax = FVector2D(Region.Bounds.Max) / 1254.f;
        return true;
    }
    static const TArray<FName> Names = { TEXT("Hero"), TEXT("Shade"), TEXT("Shield"), TEXT("Spirit"),
        TEXT("Beast"), TEXT("Elite"), TEXT("Boss"), TEXT("Column"), TEXT("BrokenColumn"), TEXT("Tomb"),
        TEXT("Brazier"), TEXT("Shrub"), TEXT("Arch"), TEXT("Rock"), TEXT("XP"), TEXT("Loot") };
    const int32 Index = Names.IndexOfByKey(Name);
    if (Index == INDEX_NONE) return false;
    UVMin = FVector2D((Index % 4) * .25, (Index / 4) * .25);
    UVMax = UVMin + FVector2D(.25, .25);
    return true;
}

UTexture2D* URogueSpriteComponent::MakeGlyph(FName Name)
{
    static TMap<FName,TWeakObjectPtr<UTexture2D>> GlyphCache;
    if (const auto* Cached=GlyphCache.Find(Name); Cached && Cached->IsValid()) return Cached->Get();
    constexpr int32 Size = 32;
    UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
    if (!Texture || !Texture->GetPlatformData()) return nullptr;
    Texture->Filter = TF_Nearest;
    Texture->AddressX = TA_Clamp;
    Texture->AddressY = TA_Clamp;
    Texture->SRGB = true;
    TArray<FColor> Pixels;
    Pixels.Init(FColor::Transparent, Size * Size);
    for (int32 Y=0; Y<Size; ++Y) for (int32 X=0; X<Size; ++X)
    {
        const float DX = X - 15.5f, DY = Y - 15.5f;
        const float R = FMath::Sqrt(DX*DX + DY*DY);
        bool bPixelOn = false;
        FColor Color(210, 248, 238);
        if (Name == TEXT("Rune"))
        {
            bPixelOn = (R > 12.5f && R < 15.f) || (R > 9.5f && R < 10.5f && ((X+Y)%4<2));
            if (FMath::Abs(DX)<1.f && FMath::Abs(DY)>11.f) bPixelOn=true;
            if (FMath::Abs(DY)<1.f && FMath::Abs(DX)>11.f) bPixelOn=true;
        }
        else if (Name == TEXT("Spear") || Name==TEXT("Arrow"))
        {
            bPixelOn = (Y>=14 && Y<=17 && X>=3 && X<=25) || (X>=22 && X<=30 && FMath::Abs(DY)<(31-X)*.7f);
            if (X<22) Color=FColor(91,163,164);
            if(Name==TEXT("Arrow")) Color=FColor(240,207,126);
        }
        else if(Name==TEXT("Stone"))
        {
            bPixelOn=R<8.f;
            Color=(X+Y)%5<2?FColor(117,183,217):FColor(203,237,241);
        }
        else if (Name == TEXT("Heart"))
        {
            const float AX = FMath::Abs(DX);
            bPixelOn = (FMath::Square(AX - 6.f) + FMath::Square(DY + 5.f) < 49.f) ||
                (DY >= -3.f && DY <= 12.f && AX < (13.f - DY) * .92f);
            Color = (DX < -3.f && DY < -5.f) ? FColor(255, 205, 171) :
                (DX + DY < 5.f ? FColor(239, 73, 93) : FColor(159, 26, 54));
        }
        else if (Name == TEXT("Magnet"))
        {
            const float AX = FMath::Abs(DX);
            bPixelOn = (AX >= 6.f && AX <= 12.f && DY >= -11.f && DY <= 3.f) ||
                (DY >= 0.f && R <= 12.f && R >= 6.f);
            Color = DY < -5.f ? FColor(240, 236, 192) : FColor(106, 196, 247);
            if ((FMath::Abs(DX) < 1.6f && DY < -6.f && DY > -13.f) ||
                (FMath::Abs(DY + 9.f) < 1.6f && AX < 4.f)) { bPixelOn = true; Color = FColor(255, 244, 159); }
        }
        else if (Name == TEXT("Shadow"))
        {
            bPixelOn = DX*DX/180.f+DY*DY/80.f < 1.f;
            Color=FColor(12,19,22);
        }
        else if (Name == TEXT("UniqueMark"))
        {
            const float Edge = FMath::Abs(DX) + FMath::Abs(DY);
            bPixelOn = (Edge > 9.f && Edge < 14.f) || Edge < 4.f;
            Color = FColor(255, 159, 50);
        }
        else if (Name == TEXT("LegendaryMark"))
        {
            bPixelOn = (FMath::Abs(DX) < 2.f && DY > -4.f && DY < 14.f) ||
                (FMath::Abs(DY - 5.f) < 2.f && FMath::Abs(DX) < 10.f) ||
                (DY > -10.f && DY < -3.f && FMath::Abs(DX) < 11.f &&
                    (DY > -5.f || FMath::Abs(DX) > 7.f || FMath::Abs(DX) < 3.f));
            Color = FColor(255, 75, 65);
        }
        else
        {
            bPixelOn=FMath::Abs(DX)+FMath::Abs(DY)<9.f;
            Color=R<4.f?FColor(255,250,219):FColor(123,209,199);
        }
        if (bPixelOn) Pixels[Y*Size+X]=Color;
    }
    void* Data = Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num()*sizeof(FColor));
    Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
    Texture->UpdateResource();
    GlyphCache.Add(Name,Texture);
    return Texture;
}
