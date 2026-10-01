#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCausewayCorpses.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

namespace
{
    struct FCorpseWorld
    {
        UWorld* World=nullptr;
        ARogueGameMode* Mode=nullptr;

        bool Initialize()
        {
            if(!GEngine)return false;
            const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
                .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
            if(!World)return false;
            auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
            // The ledger needs only world identity and the run clock. Avoid
            // starting gameplay or generating a procedural arena in these tests.
            Mode=World->SpawnActor<ARogueGameMode>();
            if(!Mode)return false;
            Mode->ActiveMapId=TEXT("MourningCauseway");
            Mode->RunId=FGuid::NewGuid();
            Mode->RunTime=100.f;
            Mode->Phase=ERoguePhase::Playing;
            return true;
        }

        ~FCorpseWorld()
        {
            if(!World)return;
            RogueCausewayCorpses::Reset(World);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayCorpseClaimTest,"ProjectRogue.Causeway.Corpses.ExistingDeathsRangeAndSingleClaim",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayCorpseClaimTest::RunTest(const FString&)
{
    FCorpseWorld W;if(!TestTrue(TEXT("Isolated corpse ledger world"),W.Initialize()))return false;
    using namespace RogueCausewayCorpses;
    FReceipt Receipt;Receipt.Id=999;Receipt.Kind=ARogueEnemy::OathboundHopliteKind;
    TestFalse(TEXT("An empty ledger cannot invent a resurrection"),ClaimNearest(W.Mode,FVector::ZeroVector,1000.f,Receipt));
    TestEqual(TEXT("Failed claims clear any previous receipt"),Receipt.Id,uint64(0));
    Record(W.Mode,ARogueEnemy::OathboundHopliteKind,FVector(100,0,0));
    Record(W.Mode,ARogueEnemy::WingedKeresKind,FVector(50,0,0));
    TestFalse(TEXT("Out-of-range deaths cannot be claimed"),ClaimNearest(W.Mode,FVector::ZeroVector,49.f,Receipt));
    TestFalse(TEXT("A negative range cannot consume a death"),ClaimNearest(W.Mode,FVector::ZeroVector,-100.f,Receipt));
    TestTrue(TEXT("Nearest death on the range boundary can be claimed"),ClaimNearest(W.Mode,FVector::ZeroVector,50.f,Receipt));
    TestEqual(TEXT("Claim preserves the actual dead enemy kind"),Receipt.Kind,ARogueEnemy::WingedKeresKind);
    TestTrue(TEXT("Claim preserves the recorded local death location"),Receipt.Position.Equals(FVector(50,0,0)));
    const uint64 FirstId=Receipt.Id;
    TestFalse(TEXT("A second cantor cannot claim the consumed nearby corpse"),ClaimNearest(W.Mode,FVector::ZeroVector,50.f,Receipt));
    TestTrue(TEXT("The independent farther corpse remains available"),ClaimNearest(W.Mode,FVector(0,0,500),100.f,Receipt));
    TestEqual(TEXT("The second claim preserves its own enemy kind"),Receipt.Kind,ARogueEnemy::OathboundHopliteKind);
    TestTrue(TEXT("Separate deaths have separate receipt identities"),FirstId!=0&&Receipt.Id!=0&&FirstId!=Receipt.Id);
    TestFalse(TEXT("Consumed receipts are never retried or cloned"),ClaimNearest(W.Mode,FVector::ZeroVector,1000.f,Receipt));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayCorpseClockTest,"ProjectRogue.Causeway.Corpses.RunClockLifetimeAndPause",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayCorpseClockTest::RunTest(const FString&)
{
    FCorpseWorld W;if(!TestTrue(TEXT("Isolated corpse clock world"),W.Initialize()))return false;
    using namespace RogueCausewayCorpses;
    FReceipt Receipt;
    Record(W.Mode,ARogueEnemy::OathboundHopliteKind,FVector::ZeroVector);
    Record(W.Mode,ARogueEnemy::WingedKeresKind,FVector(100,0,0));
    W.Mode->RunTime=119.99f;
    TestTrue(TEXT("A receipt remains available immediately before twenty run seconds"),ClaimNearest(W.Mode,FVector::ZeroVector,0.f,Receipt));
    W.Mode->RunTime=120.f;
    TestFalse(TEXT("A receipt expires exactly at twenty run seconds"),ClaimNearest(W.Mode,FVector(100,0,0),0.f,Receipt));
    Record(W.Mode,ARogueEnemy::OathboundHopliteKind,FVector::ZeroVector);
    W.Mode->Phase=ERoguePhase::Paused;
    const double BeforeWorldTime=W.World->GetTimeSeconds();
    // Move the unrelated world clocks without ticking actors or relying on the
    // engine's frame-delta clamp; only the expedition clock controls expiry.
    W.World->TimeSeconds+=45.;W.World->RealTimeSeconds+=45.;
    TestTrue(TEXT("The fixture advances world time independently of the run clock"),W.World->GetTimeSeconds()>BeforeWorldTime+20.);
    TestEqual(TEXT("Paused run time stays fixed"),W.Mode->RunTime,120.f);
    for(int32 Attempt=0;Attempt<30;++Attempt)
        TestFalse(TEXT("Repeated misses during pause do not consume the receipt"),ClaimNearest(W.Mode,FVector(100,0,0),0.f,Receipt));
    TestTrue(TEXT("Paused wall or world time does not age a corpse receipt"),ClaimNearest(W.Mode,FVector::ZeroVector,0.f,Receipt));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayCorpseIsolationTest,"ProjectRogue.Causeway.Corpses.WorldAndRunIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayCorpseIsolationTest::RunTest(const FString&)
{
    FCorpseWorld A,B;
    if(!TestTrue(TEXT("First corpse world"),A.Initialize())||!TestTrue(TEXT("Second corpse world"),B.Initialize()))return false;
    using namespace RogueCausewayCorpses;
    FReceipt Receipt;
    Record(A.Mode,ARogueEnemy::OathboundHopliteKind,FVector::ZeroVector);
    TestFalse(TEXT("Another world cannot claim an identical local position"),ClaimNearest(B.Mode,FVector::ZeroVector,1000.f,Receipt));
    Record(B.Mode,ARogueEnemy::WingedKeresKind,FVector::ZeroVector);
    Reset(A.World);
    TestFalse(TEXT("Reset clears that world's receipts"),ClaimNearest(A.Mode,FVector::ZeroVector,1000.f,Receipt));
    TestTrue(TEXT("Resetting one world preserves the other world's receipts"),ClaimNearest(B.Mode,FVector::ZeroVector,1000.f,Receipt));
    TestEqual(TEXT("The other world retains its own corpse kind"),Receipt.Kind,ARogueEnemy::WingedKeresKind);
    Record(A.Mode,ARogueEnemy::OathboundHopliteKind,FVector::ZeroVector);
    A.Mode->RunId=FGuid::NewGuid();
    TestFalse(TEXT("A new run identity clears receipts even at the same clock value"),ClaimNearest(A.Mode,FVector::ZeroVector,1000.f,Receipt));
    Record(A.Mode,ARogueEnemy::OathboundHopliteKind,FVector::ZeroVector);
    A.Mode->RunTime=99.f;
    TestFalse(TEXT("A backwards run clock cannot expose an old-run receipt"),ClaimNearest(A.Mode,FVector::ZeroVector,1000.f,Receipt));
    Record(A.Mode,ARogueEnemy::WingedKeresKind,FVector::ZeroVector);
    TestTrue(TEXT("The restarted run can record a fresh death normally"),ClaimNearest(A.Mode,FVector::ZeroVector,1000.f,Receipt));
    Record(A.Mode,ARogueEnemy::OathboundHopliteKind,FVector::ZeroVector);
    auto* Replacement=A.World->SpawnActor<ARogueGameMode>();
    if(!TestNotNull(TEXT("Replacement game mode in the same world"),Replacement))return false;
    Replacement->RunId=A.Mode->RunId;Replacement->RunTime=A.Mode->RunTime;
    TestFalse(TEXT("Replacing the owner cannot inherit the previous mode's corpses"),ClaimNearest(Replacement,FVector::ZeroVector,1000.f,Receipt));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayCorpseBoundTest,"ProjectRogue.Causeway.Corpses.BoundedOldestEviction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayCorpseBoundTest::RunTest(const FString&)
{
    FCorpseWorld W;if(!TestTrue(TEXT("Isolated bounded corpse world"),W.Initialize()))return false;
    using namespace RogueCausewayCorpses;
    FReceipt Receipt;
    for(int32 Index=0;Index<65;++Index)Record(W.Mode,ARogueEnemy::OathboundHopliteKind,FVector(Index,0,0));
    TestFalse(TEXT("Overflow evicts the oldest death even when timestamps tie"),ClaimNearest(W.Mode,FVector::ZeroVector,0.f,Receipt));
    TSet<uint64> Claimed;
    for(int32 Index=1;Index<65;++Index)
    {
        TestTrue(TEXT("Every one of the newest sixty-four deaths remains available"),ClaimNearest(W.Mode,FVector(Index,0,0),0.f,Receipt));
        TestFalse(TEXT("Bounded receipts retain distinct identities"),Claimed.Contains(Receipt.Id));
        Claimed.Add(Receipt.Id);
    }
    TestEqual(TEXT("Exactly sixty-four receipts survive overflow"),Claimed.Num(),64);
    TestFalse(TEXT("Draining the bound leaves no hidden extra receipt"),ClaimNearest(W.Mode,FVector::ZeroVector,1000.f,Receipt));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayCorpseRebaseTest,"ProjectRogue.Causeway.Corpses.LogicalCoordinatesSurviveRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayCorpseRebaseTest::RunTest(const FString&)
{
    FCorpseWorld W;if(!TestTrue(TEXT("Isolated rebased corpse world"),W.Initialize()))return false;
    auto* Arena=W.World->SpawnActor<ARogueArena>();
    if(!TestNotNull(TEXT("Arena coordinate provider"),Arena))return false;
    using namespace RogueCausewayCorpses;
    FReceipt Receipt;
    Arena->LogicalOrigin=FIntPoint(5,-3);
    const FVector InitialLocal(175,80,2),Logical=Arena->ToLogicalPosition(InitialLocal);
    Record(W.Mode,ARogueEnemy::OathboundHopliteKind,InitialLocal);
    // A rebase updates this existing arena origin; receipts need no separate
    // ApplyWorldOffset hook and must not receive the translation twice.
    Arena->LogicalOrigin=FIntPoint(205,-103);
    const FVector RebasedLocal=Arena->ToLocalPosition(Logical);
    TestFalse(TEXT("The old local coordinate no longer contains the corpse"),ClaimNearest(W.Mode,InitialLocal,1.f,Receipt));
    TestTrue(TEXT("The same logical corpse is claimable at its rebased local coordinate"),ClaimNearest(W.Mode,RebasedLocal,0.f,Receipt));
    TestTrue(TEXT("Returned position is translated exactly once into current local coordinates"),Receipt.Position.Equals(RebasedLocal,.001));
    TestTrue(TEXT("Claim preserves the original logical death location"),Arena->ToLogicalPosition(Receipt.Position).Equals(Logical,.001));
    TestFalse(TEXT("Rebasing cannot duplicate the consumed receipt"),ClaimNearest(W.Mode,RebasedLocal,1000.f,Receipt));
    return true;
}
#endif
