#if WITH_DEV_AUTOMATION_TESTS
#include "RogueAnimationProfile.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueCharacterAnimationTests
{
struct FCharacter
{
    const TCHAR* Art;
    TArray<FName> Aliases;
};
const TArray<FCharacter> Characters = {
    { TEXT("Atalanta"), { TEXT("Atalanta"), TEXT("AtalantaBow") } },
    { TEXT("Hecate"), { TEXT("Hecate"), TEXT("HecateSpear"), TEXT("HecateBow"), TEXT("HecateStaff") } },
    { TEXT("Hoplite"), { TEXT("FallenHoplite"), TEXT("Hoplite"), TEXT("HopliteSpear"), TEXT("HopliteBow"), TEXT("HopliteStaff") } },
    { TEXT("Keiana"), { TEXT("StyxWolf"), TEXT("StyxWolfSword") } }
};
const ERogueAnimationState States[] = { ERogueAnimationState::Idle, ERogueAnimationState::Move,
    ERogueAnimationState::Attack, ERogueAnimationState::Dodge, ERogueAnimationState::Hit, ERogueAnimationState::Death };

FIntPoint SourceSize(const UTexture2D* Texture)
{
    // Null-RHI automation has imported source data without a GPU texture resource.
#if WITH_EDITORONLY_DATA
    return FIntPoint(Texture->Source.GetSizeX(), Texture->Source.GetSizeY());
#else
    return FIntPoint(Texture->GetSizeX(), Texture->GetSizeY());
#endif
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCharacterClipTest,
    "ProjectRogue.Animation.ApprovedCharacterAliasesClipsAndReleaseTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCharacterPoseGeometryTest,
    "ProjectRogue.Animation.ApprovedCharacterPixelScaleAndFootAnchors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueCharacterClipTest::RunTest(const FString& Parameters)
{
    using namespace RogueCharacterAnimationTests;
    for (const FCharacter& Character : Characters)
    {
        const FString Label = FString(Character.Art) + TEXT(": ");
        const FString ProfilePath = FString::Printf(TEXT("/Game/Art/Characters20261012/DA_%s.DA_%s"), Character.Art, Character.Art);
        URogueAnimationProfile* Profile = LoadObject<URogueAnimationProfile>(nullptr, *ProfilePath);
        if (!TestNotNull(*(Label + TEXT("approved production profile loads")), Profile)) continue;
        TestTrue(*(Label + TEXT("all measured clips fit the atlas")), Profile->IsValidProfile());
        TestTrue(*(Label + TEXT("pixel scale is explicitly authored")), Profile->HasAuthoredPixelScale());
        TestEqual(*(Label + TEXT("every pose has measured metadata")), Profile->FrameLayouts.Num(), 24);
        const FString TexturePath = FString::Printf(TEXT("/Game/Art/Characters20261012/T_%s.T_%s"), Character.Art, Character.Art);
        TestEqual(*(Label + TEXT("uses the approved character atlas")), Profile->Texture.ToString(), TexturePath);
        for (FName Alias : Character.Aliases)
            TestTrue(*(Label + Alias.ToString() + TEXT(" preserves its identity while selecting the approved art")),
                URogueAnimationProfile::Resolve(Alias) == Profile);

        for (int32 StateIndex = 0; StateIndex < UE_ARRAY_COUNT(States); ++StateIndex)
        {
            const FString StateLabel = Label + FString::Printf(TEXT("state %d: "), StateIndex);
            const FRogueAnimationClip* Clip = Profile->FindClip(States[StateIndex]);
            if (!TestNotNull(*(StateLabel + TEXT("has an authored clip")), Clip)) continue;
            TestEqual(*(StateLabel + TEXT("uses its own source row")), Clip->FirstFrame, StateIndex * 4);
            TestEqual(*(StateLabel + TEXT("contains all four authored poses")), Clip->FrameCount, 4);
            TestTrue(*(StateLabel + TEXT("only idle and movement loop")), Clip->bLoop == (StateIndex < 2));
            TSet<int32> Poses;
            for (int32 Pose = 0; Pose < 4; ++Pose)
            {
                const int32 Frame = Clip->FrameAt(Clip->Duration() * (Pose + .125f) / 4.f);
                Poses.Add(Frame);
                TestTrue(*(StateLabel + TEXT("selected pose has measured bounds")), Profile->FrameLayouts.Contains(Frame));
            }
            TestEqual(*(StateLabel + TEXT("time advances through four distinct poses")), Poses.Num(), 4);
            if (Clip->bLoop)
                TestEqual(*(StateLabel + TEXT("restarts at its own first pose")), Clip->FrameAt(Clip->Duration() * 1.01f), Clip->FirstFrame);
            else
                TestEqual(*(StateLabel + TEXT("holds the final pose after completion")), Clip->FrameAt(100.f), Clip->FirstFrame + Clip->FrameCount - 1);
        }
        const auto* Hit = Profile->FindClip(ERogueAnimationState::Hit);
        const auto* Death = Profile->FindClip(ERogueAnimationState::Death);
        const auto* Dodge = Profile->FindClip(ERogueAnimationState::Dodge);
        if (Hit) TestTrue(*(Label + TEXT("hit duration retains the original recovery")), FMath::IsNearlyEqual(Hit->Duration(), 1.f / 7.f));
        if (Death) TestTrue(*(Label + TEXT("death duration retains the original collapse timing")), FMath::IsNearlyEqual(Death->Duration(), 4.f / 7.f));
        if (Dodge) TestTrue(*(Label + TEXT("dodge clip retains the original duration")), FMath::IsNearlyEqual(Dodge->Duration(), .2f));

        auto* Sprite = NewObject<URogueSpriteComponent>();
        if (!TestTrue(*(Label + TEXT("runtime sprite selects the approved profile")), Sprite->SetAnimationProfile(Character.Aliases[0]))) continue;
        for (float Duration : { .30f, .52f, .24f, .28f, .085f })
        {
            // The first four are the established weapon durations; the last is
            // a fast attack capped by AttackInterval * .85. Art must not retime damage.
            const float Release = Sprite->GetAttackReleaseTime(Duration);
            TestTrue(*(Label + TEXT("release remains halfway through every weapon duration")), FMath::IsNearlyEqual(Release, Duration * .5f));
            Sprite->PlayAnimation(ERogueAnimationState::Attack, true, Duration);
            Sprite->AdvanceAnimation(Release - .0001f);
            const auto* Attack = Profile->FindClip(ERogueAnimationState::Attack);
            if (Attack)
            {
                TestTrue(*(Label + TEXT("anticipation remains visible before release")), Sprite->GetFrameIndex() < Attack->FirstFrame + Attack->ReleaseFrame);
                Sprite->AdvanceAnimation(.0002f);
                TestEqual(*(Label + TEXT("the release instant selects the release pose")), Sprite->GetFrameIndex(), Attack->FirstFrame + Attack->ReleaseFrame);
                Sprite->AdvanceAnimation(Duration);
                TestTrue(*(Label + TEXT("duration override completes the attack")), Sprite->IsAnimationFinished());
                TestEqual(*(Label + TEXT("completed attack holds its recovery pose")), Sprite->GetFrameIndex(), Attack->FirstFrame + Attack->FrameCount - 1);
            }
        }
    }
    return true;
}

bool FRogueCharacterPoseGeometryTest::RunTest(const FString& Parameters)
{
    using namespace RogueCharacterAnimationTests;
    if (!GEngine) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!World) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Character pose fixture owns a separate gameplay root"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner); Owner->SetRootComponent(Root); Root->RegisterComponent();
    const FVector Ground(739, -281, 0); Owner->SetActorLocation(Ground);
    auto* Sprite = NewObject<URogueSpriteComponent>(Owner); Sprite->SetupAttachment(Root); Sprite->RegisterComponent();
    for (const FCharacter& Character : Characters)
    {
        const FString Label = FString(Character.Art) + TEXT(": ");
        if (!TestTrue(*(Label + TEXT("production profile resolves")), Sprite->SetAnimationProfile(Character.Aliases[0]))) continue;
        auto* Profile = Sprite->GetAnimationProfile();
        if (!TestTrue(*(Label + TEXT("geometry uses authored pixel dimensions")), Profile->HasAuthoredPixelScale())) continue;
        auto* Texture = Profile->Texture.LoadSynchronous();
        if (!TestNotNull(*(Label + TEXT("production atlas loads")), Texture)) continue;
        const FIntPoint Pixels = SourceSize(Texture);
        if (!TestTrue(*(Label + TEXT("source dimensions are positive")), Pixels.X > 0 && Pixels.Y > 0)) continue;
        TestTrue(*(Label + TEXT("each atlas pixel occupies three world units on both axes")),
            FMath::IsNearlyEqual(Profile->AtlasWorldSize.X / Pixels.X, 3., .0001) &&
            FMath::IsNearlyEqual(Profile->AtlasWorldSize.Y / Pixels.Y, 3., .0001));
        for (const FVector2D LegacySize : { FVector2D(84, 110), FVector2D(171, 53) })
        {
            // Different old character cell dimensions must not stretch or resize the new art.
            Sprite->SetSprite(Sprite->SpriteName, LegacySize.X, LegacySize.Y);
            for (ERogueAnimationState State : States) for (int32 Pose = 0; Pose < 4; ++Pose) for (float Facing : { -1.f, 1.f })
            {
                Sprite->PlayAnimation(ERogueAnimationState::Idle, true);
                Sprite->PlayAnimation(State, true, 1.f);
                Sprite->AdvanceAnimation((Pose + .125f) / 4.f);
                Sprite->SetFacing(Facing);
                const FString PoseLabel = Label + FString::Printf(TEXT("state %d pose %d facing %.0f: "), int32(State), Pose, Facing);
                TestTrue(*(PoseLabel + TEXT("selected state remains authored")), Sprite->GetAnimationState() == State);
                const FRogueAnimationFrame Frame = Profile->GetFrameLayout(Sprite->GetFrameIndex());
                const FVector2D Extent = Frame.UVMax - Frame.UVMin, Center = (Frame.UVMax + Frame.UVMin) * .5;
                if (!TestTrue(*(PoseLabel + TEXT("frame has positive dimensions and a finite anchor")),
                    Extent.X > 0 && Extent.Y > 0 && FMath::IsFinite(Frame.Anchor.X) && FMath::IsFinite(Frame.Anchor.Y))) continue;
                const FTransform Transform = Sprite->GetComponentTransform();
                const FVector LocalAnchor((Frame.Anchor.X - Center.X) / Extent.X * 100.,
                    (Frame.Anchor.Y - Center.Y) / Extent.Y * 100., 0);
                TestTrue(*(PoseLabel + TEXT("foot anchor stays at the gameplay ground contact")),
                    Transform.TransformPosition(LocalAnchor).Equals(Ground + FVector(0, 0, 2), .001));
                TestTrue(*(PoseLabel + TEXT("pose and mirror never move the gameplay owner")), Owner->GetActorLocation().Equals(Ground, .001));
                const FVector Scale = Transform.GetScale3D();
                TestTrue(*(PoseLabel + TEXT("source pixels remain square at three world units")),
                    FMath::IsNearlyEqual(FMath::Abs(Scale.X) * 100. / (Extent.X * Pixels.X), 3., .0001) &&
                    FMath::IsNearlyEqual(Scale.Y * 100. / (Extent.Y * Pixels.Y), 3., .0001));
                TestTrue(*(PoseLabel + TEXT("only horizontal scale mirrors the complete pose")), Scale.X * Facing > 0 && Scale.Y > 0);
                TestTrue(*(PoseLabel + TEXT("authored poses retain the fixed billboard rotation")),
                    Sprite->GetRelativeRotation().Equals(RogueWorldProjection::BillboardRotation(), .001));
            }
        }
    }
    return true;
}
#endif
