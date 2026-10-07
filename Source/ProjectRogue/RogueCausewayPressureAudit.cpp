#include "RogueCausewayPressureAudit.h"
#include "RogueCausewayWorld.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RoguePursuit.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RogueWarningSigil.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace RogueCausewayPressureReview
{
constexpr float Dt=1.f/15.f;
constexpr int32 Steps=900,WarmupSteps=450;
constexpr int32 Seeds[]={731,170218};
constexpr float Times[]={600,600,1260,1260,1650,1650,1130};
double Percentile(TArray<double> Values,double P)
{Values.Sort();return Values.IsEmpty()?0.:Values[FMath::Clamp(FMath::CeilToInt(Values.Num()*P)-1,0,Values.Num()-1)];}
}

bool URogueCausewayPressureAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueCausewayPressureAudit"));}
void URogueCausewayPressureAudit::Check(bool Passed,const FString& Message)
{
    Checks.Add(MakeShared<FJsonValueString>(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Message));Failures+=Passed?0:1;
    UE_LOG(LogTemp,Display,TEXT("CAUSEWAY PRESSURE %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Message);
}
void URogueCausewayPressureAudit::Freeze()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
}
bool URogueCausewayPressureAudit::Ordinary(const ARogueGameMode* G,const ARogueEnemy* E) const
{
    const TWeakObjectPtr<ARogueEnemy> Key(const_cast<ARogueEnemy*>(E));
    return !E->bDivineSparkGuard&&E->HasCausewayRewards()&&!G->MajorEncounterActors.Contains(Key)&&
        !G->TimedFormationActors.Contains(Key)&&!G->PincerActors.Contains(Key);
}
void URogueCausewayPressureAudit::Prepare(ARogueGameMode* G)
{
    const int32 SeedIndex=Case/7,Scenario=Case%7,Seed=RogueCausewayPressureReview::Seeds[SeedIndex];
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
    Profile->RecordExpeditionVictory(TEXT("ShoresOfStyx"));Profile->RecordExpeditionVictory(TEXT("AshenDunes"));
    G->Phase=ERoguePhase::Preparation;G->bInSanctuary=true;
    G->SelectExpedition(Scenario==6?TEXT("AshenDunes"):TEXT("MourningCauseway"));
    const FString Prior=FCommandLine::Get();FCommandLine::Set(*FString::Printf(TEXT("-RogueRunSeed=%d %s"),Seed,*Prior));
    G->StartRun();FCommandLine::Set(*Prior);G->bCausewayPressureEnabled=Scenario%2==1;
    StartTime=RogueCausewayPressureReview::Times[Scenario];G->RunTime=StartTime;G->SpawnCountdown=0.f;
    G->Hero->Stats.MaxHealth=G->Hero->Health=1000000.f;G->Hero->SetMoveInput(FVector2D::ZeroVector);
    G->Hero->Camera->SetOrthoWidth(1500.f);G->ExperienceForNext=MAX_int32/2;
    Arena.Reset();for(TActorIterator<ARogueArena> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;break;}
    Check(Arena.IsValid()&&G->RunSeed==Seed,TEXT("Scenario uses the real terrain and fixed run seed"));
    if(!Arena.IsValid()){Finish();return;}
    LogicalOrigin=G->IsMourningCauseway()?(SeedIndex==0?FVector(6000,0,0):FVector(104448,1320,0)):FVector::ZeroVector;
    G->Hero->SetActorLocation(Arena->ToLocalPosition(LogicalOrigin));Arena->RebaseIfNeeded();Arena->RefreshStreaming(G->Hero->GetActorLocation(),true);
    // Isolate ordinary pressure. Existing independent-event tests cover the
    // unchanged champion/procession/company/boss deadlines and reservations.
    for(int32 I=0;I<4;++I)G->PowerScrolls->AwardEncounterReward(I,G->Hero->GetActorLocation());
    for(auto& Side:G->CausewayProcessionSlots)for(bool& Slot:Side)Slot=true;
    for(auto& Company:G->CausewayCompanySlots)for(bool& Slot:Company)Slot=true;
    for(bool& Delivered:G->CausewayExtraDelivered)Delivered=true;
    G->ShieldRingDelivered[0]=G->ShieldRingDelivered[1]=true;
    G->ShieldPincerDelivered[0]=G->ShieldPincerDelivered[1]=true;G->NextEliteTime=BIG_NUMBER;
    G->bMinibossEncounterStarted=true;G->EncounterGraceUntil=0.f;
    Births.Reset();Timings.Reset();NearSum=VisibleSum=OrdinarySum=0;
    Samples=Step=Spawned=OnscreenBirths=GroundFailures=RailBirths=0;
    G->BeginEnemySeparationProfile(false);bReady=true;Freeze();
}
void URogueCausewayPressureAudit::Advance(ARogueGameMode* G)
{
    const double Began=FPlatformTime::Seconds();const float Dt=RogueCausewayPressureReview::Dt;
    G->RunTime=StartTime+(++Step)*Dt;G->Hero->Health=G->Hero->Stats.MaxHealth;
    if(Case/7==1&&Arena.IsValid())
    {
        const FVector Goal=Arena->ToLocalPosition(LogicalOrigin+FVector(FMath::Sin(Step*Dt*.08f)*350.f,0,0));
        G->Hero->SetActorLocation(ARogueArena::ResolveMovement(G->Hero->GetActorLocation(),Goal,24.f,G));
    }
    if(G->Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& E){return !IsValid(E)||E->bDead||E->IsActorBeingDestroyed();}))G->InvalidateEnemySeparation();
    G->Pursuit.Tick(G,Dt);if(Step%15==0)G->CullDistantActors();G->TickEncounterDirector(Dt);
    const auto Actors=G->Enemies;
    for(ARogueEnemy* E:Actors)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())
    {
        if(!Births.Contains(E))
        {
            Births.Add(E);
            if(Ordinary(G,E))
            {
                ++Spawned;
                const float Padding=G->IsMourningCauseway()&&!G->bCausewayPressureEnabled?180.f:
                    FMath::Max(G->IsMourningCauseway()?180.f:140.f,G->EnemyArchetypes.IsValidIndex(E->Kind)?G->EnemyArchetypes[E->Kind].SpriteWidth*1.25f:140.f);
                OnscreenBirths+=!FRoguePursuit::IsOutsideView(G->Hero,E->GetActorLocation(),Padding)?1:0;
                GroundFailures+=!ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,E)?1:0;
                if(G->IsMourningCauseway()&&Arena.IsValid())
                {const FVector P=Arena->ToLogicalPosition(E->GetActorLocation());RailBirths+=RogueCausewayWorld::HalfWidthAt(P.X)-FMath::Abs(P.Y)-E->CollisionRadius<=140.f?1:0;}
            }
        }
        E->SetActorTickEnabled(false);E->Tick(Dt);
    }
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    if(Step%15==0)
    {
        const FVector HeroPosition=G->Hero->GetActorLocation();TArray<ARogueEnemy*> Targets;
        for(ARogueEnemy* E:Actors)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed()&&Ordinary(G,E)&&
            FVector::DistSquared2D(E->GetActorLocation(),HeroPosition)<=FMath::Square(650.f)&&
            ARogueHero::HasClearMeleePath(this,HeroPosition,E->GetActorLocation(),2.f))Targets.Add(E);
        Targets.Sort([&](const ARogueEnemy& A,const ARogueEnemy& B){return FVector::DistSquared2D(A.GetActorLocation(),HeroPosition)<FVector::DistSquared2D(B.GetActorLocation(),HeroPosition);});
        TGuardValue<bool> SuppressRewards(G->bArtPreview,true);
        for(int32 I=0;I<FMath::Min(8,Targets.Num());++I)Targets[I]->TakeHit(160.f,false,0.f,false,TEXT("Audit.FixedDamage"));
        if(Step>RogueCausewayPressureReview::WarmupSteps)
        {
            ++Samples;
            for(ARogueEnemy* E:Actors)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed()&&Ordinary(G,E))
            {
                ++OrdinarySum;NearSum+=FVector::DistSquared2D(E->GetActorLocation(),HeroPosition)<=FMath::Square(650.f)?1:0;
                VisibleSum+=G->Hero->IsPointInCombatView(E->GetActorLocation(),0.f)?1:0;
            }
        }
    }
    for(ARogueEnemy* E:Actors)if(IsValid(E)&&E->bDead&&!E->IsActorBeingDestroyed())E->Destroy();
    Timings.Add((FPlatformTime::Seconds()-Began)*1000.);
}
void URogueCausewayPressureAudit::CompleteCase(ARogueGameMode* G)
{
    const int32 Scenario=Case%7;auto R=MakeShared<FJsonObject>();
    R->SetNumberField(TEXT("seed"),RogueCausewayPressureReview::Seeds[Case/7]);R->SetStringField(TEXT("map"),G->GetActiveMapId().ToString());
    R->SetStringField(TEXT("position"),LogicalOrigin.ToString());R->SetBoolField(TEXT("moving"),Case/7==1);
    R->SetNumberField(TEXT("from"),StartTime);R->SetNumberField(TEXT("to"),G->RunTime);
    R->SetBoolField(TEXT("revised"),Scenario%2==1);R->SetNumberField(TEXT("ordinary_cap"),G->GetEnemyPopulationLimit());
    const double Near=NearSum/FMath::Max(1,Samples),Visible=VisibleSum/FMath::Max(1,Samples);
    R->SetNumberField(TEXT("mean_near_650"),Near);R->SetNumberField(TEXT("mean_visible"),Visible);
    R->SetNumberField(TEXT("mean_ordinary"),OrdinarySum/FMath::Max(1,Samples));R->SetNumberField(TEXT("ordinary_spawned"),Spawned);
    R->SetNumberField(TEXT("offscreen_failures"),OnscreenBirths);R->SetNumberField(TEXT("terrain_failures"),GroundFailures);R->SetNumberField(TEXT("rail_band_births"),RailBirths);
    R->SetNumberField(TEXT("script_cpu_p95_ms"),RogueCausewayPressureReview::Percentile(Timings,.95));
    R->SetNumberField(TEXT("script_cpu_max_ms"),RogueCausewayPressureReview::Percentile(Timings,1));
    const auto Separation=G->GetEnemySeparationProfile();R->SetNumberField(TEXT("separation_queries"),double(Separation.Queries));
    R->SetNumberField(TEXT("separation_manual_queries"),double(Separation.ManualQueries));
    R->SetNumberField(TEXT("separation_builds"),double(Separation.Builds));
    R->SetNumberField(TEXT("separation_build_ms"),Separation.BuildSeconds*1000.);
    R->SetNumberField(TEXT("separation_query_ms"),Separation.QuerySeconds*1000.);
    R->SetNumberField(TEXT("simulation_hz"),15);
    R->SetNumberField(TEXT("separation_candidates_per_query"),double(Separation.Candidates)/FMath::Max(1.,double(Separation.Queries)));
    Check(GroundFailures==0&&OnscreenBirths==0,TEXT("All sampled ordinary arrivals use clear offscreen ground"));
    if(Scenario<6&&Scenario%2==1)
    {
        const auto Old=Results.Last()->AsObject();const double Ratio=Near/FMath::Max(1.,Old->GetNumberField(TEXT("mean_near_650")));
        R->SetNumberField(TEXT("near_ratio_to_previous"),Ratio);
        R->SetNumberField(TEXT("visible_ratio_to_previous"),Visible/FMath::Max(1.,Old->GetNumberField(TEXT("mean_visible"))));
        Check(Ratio>=(Scenario==1?1.6:2.4),FString::Printf(TEXT("Measured nearby pressure reaches the %s target (%.2fx)"),Scenario==1?TEXT("middle passage"):TEXT("late passage"),Ratio));
        Check(RailBirths>0,TEXT("Revised arrivals occupy legal rail bands"));
    }
    if(Scenario==6)
    {
        const auto Causeway=Results.Last()->AsObject();
        R->SetNumberField(TEXT("causeway_final_near_ratio_to_dunes"),Causeway->GetNumberField(TEXT("mean_near_650"))/FMath::Max(1.,Near));
        Check(Causeway->GetNumberField(TEXT("mean_near_650"))>Near,TEXT("Final Causeway nearby pressure exceeds the late Dunes comparison"));
    }
    UE_LOG(LogTemp,Display,TEXT("CAUSEWAY PRESSURE CASE %d near %.2f visible %.2f CPU p95 %.3fms"),Case,Near,Visible,RogueCausewayPressureReview::Percentile(Timings,.95));
    Results.Add(MakeShared<FJsonValueObject>(R));WriteReport(false);++Case;bReady=false;G->Phase=ERoguePhase::Preparation;Freeze();
}
bool URogueCausewayPressureAudit::WriteReport(bool Complete)
{
    auto R=MakeShared<FJsonObject>();R->SetBoolField(TEXT("finished"),Complete);R->SetNumberField(TEXT("failures"),Failures);
    R->SetNumberField(TEXT("wall_seconds"),FPlatformTime::Seconds()-Started);R->SetArrayField(TEXT("scenarios"),Results);R->SetArrayField(TEXT("checks"),Checks);
    R->SetStringField(TEXT("fixture"),TEXT("Seeded 60-second production ambient-director, terrain, enemy movement, attacks, projectiles and pursuit comparison at 15Hz on both sides. Means cover the final 30 seconds after warmup. Normal 1500-wide camera; first seed stationary on core deck, second seed moving along a court rail. Earlier scheduled events are marked complete to isolate ambient pressure. Identical synthetic control deals 160 magical damage to up to eight nearest ordinary targets within 650 units and clear terrain each second; actual health/resistance applies. Hero is protected, build attacks and ordinary rewards are held. Previous Causeway policy restores density, cadence and placement only; both sides retain current health. Script CPU timings are per 15Hz fixture step, exclude rendering/full engine scheduling, and are not FPS. This is measured density evidence, not human build balance or survival evidence."));
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
    return FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
void URogueCausewayPressureAudit::Finish()
{
    if(bFinished)return;bFinished=true;const bool Saved=WriteReport(true);FRogueAudio::Shutdown(this);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueCausewayPressureAudit::Tick(float)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;FParse::Value(FCommandLine::Get(),TEXT("RogueCausewayPressureSeeds="),SeedCount);SeedCount=FMath::Clamp(SeedCount,1,2);
        FString Label;FParse::Value(FCommandLine::Get(),TEXT("RogueCausewayPressureLabel="),Label);
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/CausewayPressure")/FPaths::MakeValidFileName(Label));
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    if(Now-Started>720.){Check(false,TEXT("Audit completed within its bounded wall time"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!G||!G->Hero||!G->Progression||!G->PowerScrolls||Now-Started<3.)return;
    if(!Profile&&G->Progression->IsPersistentProfile()){Check(false,TEXT("Audit requires an isolated profile"));Finish();return;}
    if(Case>=SeedCount*7){Finish();return;}
    if(!bReady){Prepare(G);return;}
    const double Batch=FPlatformTime::Seconds();
    for(int32 I=0;I<10&&Step<RogueCausewayPressureReview::Steps&&FPlatformTime::Seconds()-Batch<.04;++I)Advance(G);
    Freeze();if(Step>=RogueCausewayPressureReview::Steps)CompleteCase(G);
}
