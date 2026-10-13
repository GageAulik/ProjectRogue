#include "RogueAnimationProfile.h"
#include "Engine/Texture2D.h"
#include "RogueAnimationFrames.inl"
#include "RogueWolfFrames.inl"

namespace
{
FName ApprovedCharacterArt(FName Id)
{
    if (Id == TEXT("Atalanta") || Id == TEXT("AtalantaBow")) return TEXT("Atalanta");
    if (Id == TEXT("Hecate") || Id == TEXT("HecateSpear") || Id == TEXT("HecateBow") || Id == TEXT("HecateStaff")) return TEXT("Hecate");
    if (Id == TEXT("StyxWolf") || Id == TEXT("StyxWolfSword")) return TEXT("Keiana");
    if (Id == TEXT("FallenHoplite") || Id == TEXT("Hoplite") || Id == TEXT("HopliteSpear") || Id == TEXT("HopliteBow") || Id == TEXT("HopliteStaff")) return TEXT("Hoplite");
    return NAME_None;
}
}

FVector2D URogueAnimationProfile::GetAtlasWorldSize(float LegacyCellWidth, float LegacyCellHeight) const
{
    return HasAuthoredPixelScale() ? AtlasWorldSize : FVector2D(LegacyCellWidth * Columns, LegacyCellHeight * Rows);
}

FRogueAnimationFrame URogueAnimationProfile::GetFrameLayout(int32 Frame) const
{
    if (const FRogueAnimationFrame* Layout = FrameLayouts.Find(Frame)) return *Layout;
    FRogueAnimationFrame Layout;
    const int32 C = FMath::Max(1, Columns), R = FMath::Max(1, Rows);
    Layout.UVMin = FVector2D(float(Frame % C) / C, float(Frame / C) / R);
    Layout.UVMax = Layout.UVMin + FVector2D(1.f / C, 1.f / R);
    Layout.Anchor = Layout.UVMin + FVector2D(.5f / C, .98f / R);
    return Layout;
}

int32 FRogueAnimationClip::FrameAt(float Time, float DurationOverride) const
{
    const int32 Count = FMath::Max(1, FrameCount);
    const float Duration = DurationOverride > 0.f ? DurationOverride : this->Duration();
    const int32 Step = FMath::FloorToInt(FMath::Max(0.f, Time) * Count / FMath::Max(.001f, Duration));
    return FirstFrame + (bLoop ? Step % Count : FMath::Min(Step, Count - 1));
}

bool URogueAnimationProfile::IsValidProfile() const
{
    if (Columns < 1 || Rows < 1 || Texture.IsNull()) return false;
    if (AtlasWorldSize.ContainsNaN() || (!AtlasWorldSize.IsZero() && !HasAuthoredPixelScale())) return false;
    for (const auto& Entry : FrameLayouts)
    {
        const FRogueAnimationFrame& F = Entry.Value;
        if (Entry.Key < 0 || Entry.Key >= Columns * Rows || F.UVMin.X < 0 || F.UVMin.Y < 0 ||
            F.UVMax.X > 1 || F.UVMax.Y > 1 || F.UVMin.X >= F.UVMax.X || F.UVMin.Y >= F.UVMax.Y) return false;
    }
    for (const auto State : { ERogueAnimationState::Idle, ERogueAnimationState::Move, ERogueAnimationState::Attack,
                             ERogueAnimationState::Hit, ERogueAnimationState::Death })
    {
        const FRogueAnimationClip* Clip = FindClip(State);
        if (!Clip || Clip->FirstFrame < 0 || Clip->FrameCount < 1 || Clip->FramesPerSecond <= 0.f ||
            Clip->FirstFrame + Clip->FrameCount > Columns * Rows) return false;
    }
    const FRogueAnimationClip* Attack = FindClip(ERogueAnimationState::Attack);
    return Attack->ReleaseFrame >= 0 && Attack->ReleaseFrame < Attack->FrameCount;
}

URogueAnimationProfile* URogueAnimationProfile::Resolve(FName Id)
{
    static TMap<FName, TWeakObjectPtr<URogueAnimationProfile>> Cache;
    if (const auto* Cached = Cache.Find(Id); Cached && Cached->IsValid()) return Cached->Get();
    if (const auto* Override = GetDefault<URogueAnimationConfiguration>()->Profiles.Find(Id))
        if (URogueAnimationProfile* Asset = Override->LoadSynchronous(); Asset && Asset->IsValidProfile())
        { Cache.Add(Id, Asset); return Asset; }
    const FName ApprovedArt = ApprovedCharacterArt(Id);
    if (!ApprovedArt.IsNone())
    {
        const FString ApprovedPath = FString::Printf(TEXT("/Game/Art/Characters20261012/DA_%s.DA_%s"), *ApprovedArt.ToString(), *ApprovedArt.ToString());
        if (URogueAnimationProfile* Asset = LoadObject<URogueAnimationProfile>(nullptr, *ApprovedPath, nullptr, LOAD_NoWarn);
            Asset && Asset->HasAuthoredPixelScale() && Asset->IsValidProfile())
        { Cache.Add(Id, Asset); return Asset; }
    }
    const FString AssetPath = FString::Printf(TEXT("/Game/Art/Animations/DA_%s.DA_%s"), *Id.ToString(), *Id.ToString());
    if (URogueAnimationProfile* Asset = LoadObject<URogueAnimationProfile>(nullptr, *AssetPath, nullptr, LOAD_NoWarn); Asset && Asset->IsValidProfile())
    { Cache.Add(Id, Asset); return Asset; }

    static const TArray<FName> Names = { TEXT("Shade"), TEXT("Shield"), TEXT("Spirit"), TEXT("Beast"), TEXT("Elite"), TEXT("Boss"),
        TEXT("Harpy"), TEXT("Archer"), TEXT("Gorgon"), TEXT("Hound"), TEXT("Minotaur"), TEXT("Oracle"), TEXT("SkeletonWarrior"), TEXT("SkeletonArcher"), TEXT("Ghost"), TEXT("GraveCaptain") };
    static const TCHAR* Sheets[] = { TEXT("ShadeShield"), TEXT("SpiritBeast"), TEXT("EliteBoss"), TEXT("HarpyArcher"),
        TEXT("GorgonHound"), TEXT("MinotaurOracle"), TEXT("SkeletonWarriorArcher"), TEXT("GhostGraveCaptain") };
    const int32 Index = Names.IndexOfByKey(Id);
    const bool bHecate = Id == TEXT("Hecate") || Id == TEXT("HecateSpear") || Id == TEXT("HecateBow") || Id == TEXT("HecateStaff");
    const bool bAtalanta = Id == TEXT("Atalanta") || Id == TEXT("AtalantaBow");
    const bool bWolf = Id == TEXT("StyxWolf") || Id == TEXT("StyxWolfSword");
    const bool bHero = bWolf || bAtalanta || bHecate || Id == TEXT("Hoplite") || Id == TEXT("HopliteSpear") || Id == TEXT("HopliteBow") || Id == TEXT("HopliteStaff");
    if (!bHero && Index == INDEX_NONE) return nullptr;
    URogueAnimationProfile* Profile = NewObject<URogueAnimationProfile>(GetTransientPackage());
    const FString Sheet = bWolf ? TEXT("WolfMotion") : bAtalanta ? TEXT("AtalantaBow") : bHecate ? (Id == TEXT("HecateBow") ? TEXT("HecateBow") : Id == TEXT("HecateSpear") ? TEXT("HecateSpear") : TEXT("HecateStaff")) :
        bHero ? (Id == TEXT("HopliteBow") ? TEXT("HeroBow") : Id == TEXT("HopliteStaff") ? TEXT("HeroStaff") : TEXT("HeroSpear")) : Sheets[Index / 2];
    const FString Path = bWolf ? TEXT("/Game/Art/Wayfarer/T_WolfMotion.T_WolfMotion") : FString::Printf(TEXT("/Game/Art/Animations/T_%s.T_%s"), *Sheet, *Sheet);
    Profile->Texture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Path));
    Profile->Rows = bHero ? 5 : 8;
    if (bWolf) ApplyWolfMeasuredFrames(Profile);
    else ApplyMeasuredFrames(Profile, Sheet);
    const int32 Offset = bHero ? 0 : (Index % 2) * 16;
    auto Add = [Profile, Offset](ERogueAnimationState State, int32 First, int32 Count, float FPS, bool Loop)
    {
        FRogueAnimationClip Clip; Clip.FirstFrame = Offset + First; Clip.FrameCount = Count;
        Clip.FramesPerSecond = FPS; Clip.bLoop = Loop; Profile->Clips.Add(State, Clip);
    };
    Add(ERogueAnimationState::Idle, 0, 2, 3.f, true);
    Add(ERogueAnimationState::Hit, 2, 2, 14.f, false);
    Add(ERogueAnimationState::Move, 4, 4, 10.f, true);
    Add(ERogueAnimationState::Attack, 8, 4, bHero ? 10.f : 7.f, false);
    Add(ERogueAnimationState::Death, 12, 4, 7.f, false);
    if (bHero) Add(ERogueAnimationState::Dodge, 16, 4, 20.f, false);
    Cache.Add(Id, Profile);
    return Profile;
}
