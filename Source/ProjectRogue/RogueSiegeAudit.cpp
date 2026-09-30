#include "RogueSiegeAudit.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "RogueSettings.h"
#include "RogueVFX.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
#include "RogueMaps.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

bool URogueSiegeAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueSiegeAudit"));}
void URogueSiegeAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;}
void URogueSiegeAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    auto Percentile=[](TArray<double> Values,double P){Values.Sort();return Values.IsEmpty()?0.:Values[FMath::Clamp(FMath::CeilToInt(Values.Num()*P)-1,0,Values.Num()-1)];};
    double Total=0;for(double Ms:SteadyFrames)Total+=Ms;
    const double Mean=SteadyFrames.IsEmpty()?0:Total/SteadyFrames.Num(),P95=Percentile(SteadyFrames,.95);
    Check(PeakEnemies==PopulationLimit,TEXT("Actual live crowd reaches the selected difficulty's population cap"));
    Check(PeakVisible>=120&&PeakThreats>=60,TEXT("At least 120 actual projected enemies and 60 nearby threats are visible"));
    Check(SteadyFrames.Num()>=300,TEXT("At least 300 steady rendered frames were sampled"));
    Check(SteadyDensitySamples>0&&SteadyDenseFrames>=SteadyDensitySamples*.75,TEXT("At least three quarters of sampled gameplay sustains 85% of the selected population limit"));
    Check(P95>0&&P95<=33.333,TEXT("Steady frame-time p95 stays within the 30-FPS budget"));
    Check(CrowdedTextSamples>0&&PeakCrowdedLabels<=URogueCombatTextSubsystem::CrowdedTotalLabels&&PeakCrowdedNormalLabels<=URogueCombatTextSubsystem::CrowdedNormalLabels,TEXT("Actual crowded frames draw at most 32 normal and 48 total combat labels"));
    for(const auto& Shot:Shots)Check(IFileManager::Get().FileSize(*(Folder/Shot))>1024,TEXT("Rendered capture saved: ")+Shot);
    auto Report=MakeShared<FJsonObject>();Report->SetStringField(TEXT("scenario"),TEXT("Artificially seeded maximum crowd of ordinary-health enemies, then live AI and Final Surge director; six rank-3 powers including Stone Ward and Thornlash; expanded hero health for stress only; no win-rate claim. Seeded and sustained crowd counts are distinct. Steady frames exclude startup and one second after screenshot requests; all-frame percentiles are also retained."));
    Report->SetNumberField(TEXT("host_rank"),HostRank);Report->SetNumberField(TEXT("population_limit"),PopulationLimit);
    Report->SetNumberField(TEXT("passed"),Checks.Num()-Failures);Report->SetNumberField(TEXT("failures"),Failures);
    Report->SetNumberField(TEXT("samples"),SteadyFrames.Num());Report->SetNumberField(TEXT("mean_ms"),Mean);Report->SetNumberField(TEXT("p95_ms"),P95);Report->SetNumberField(TEXT("p99_ms"),Percentile(SteadyFrames,.99));
    Report->SetNumberField(TEXT("all_frames_p95_ms"),Percentile(Frames,.95));Report->SetNumberField(TEXT("all_frames_max_ms"),Percentile(Frames,1));
    Report->SetNumberField(TEXT("peak_enemies"),PeakEnemies);Report->SetNumberField(TEXT("peak_visible"),PeakVisible);Report->SetNumberField(TEXT("peak_visible_threats_650"),PeakThreats);
    Report->SetNumberField(TEXT("seeded_enemies"),SeededEnemies);Report->SetNumberField(TEXT("steady_density_samples"),SteadyDensitySamples);
    Report->SetNumberField(TEXT("steady_mean_enemies"),SteadyEnemyTotal/FMath::Max(1,SteadyDensitySamples));
    Report->SetNumberField(TEXT("steady_mean_visible"),SteadyVisibleTotal/FMath::Max(1,SteadyDensitySamples));
    Report->SetNumberField(TEXT("steady_mean_visible_threats_650"),SteadyThreatTotal/FMath::Max(1,SteadyDensitySamples));
    Report->SetNumberField(TEXT("steady_frames_at_least85percent_capacity"),SteadyDenseFrames);
    Report->SetNumberField(TEXT("peak_labels"),PeakLabels);Report->SetNumberField(TEXT("peak_projectiles"),PeakShots);Report->SetNumberField(TEXT("peak_vfx"),PeakVFX);Report->SetNumberField(TEXT("peak_warnings"),PeakWarnings);
    Report->SetNumberField(TEXT("crowded_text_samples"),CrowdedTextSamples);Report->SetNumberField(TEXT("peak_crowded_drawn_labels"),PeakCrowdedLabels);Report->SetNumberField(TEXT("peak_crowded_normal_labels"),PeakCrowdedNormalLabels);
    if(auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>())
    {
        Report->SetStringField(TEXT("map_id"),G->GetActiveMapId().ToString());
        if(G->RunReport)Report->SetNumberField(TEXT("damage_taken"),G->RunReport->GetSummary().DamageTaken);
        Report->SetNumberField(TEXT("kills"),G->Kills);Report->SetNumberField(TEXT("run_seconds"),G->RunTime);
        const auto Profile=G->GetEnemySeparationProfile();auto Separation=MakeShared<FJsonObject>();
        Separation->SetBoolField(TEXT("enabled"),Profile.bEnabled);Separation->SetBoolField(TEXT("full_scan"),Profile.bFullScan);
        Separation->SetStringField(TEXT("scope"),TEXT("All live audit frames after scene setup, including warmup/capture frames. Query time includes rebuild time; total separation time is query plus move notification time. Frames count engine frames with at least one separation query."));
        Separation->SetNumberField(TEXT("queries"),Profile.Queries);Separation->SetNumberField(TEXT("indexed_queries"),Profile.IndexedQueries);
        Separation->SetNumberField(TEXT("full_scan_queries"),Profile.FullScanQueries);Separation->SetNumberField(TEXT("manual_queries"),Profile.ManualQueries);
        Separation->SetNumberField(TEXT("frames"),Profile.Frames);Separation->SetNumberField(TEXT("builds"),Profile.Builds);
        Separation->SetNumberField(TEXT("max_builds_per_frame"),Profile.MaxBuildsPerFrame);Separation->SetNumberField(TEXT("invalidations"),Profile.Invalidations);
        Separation->SetNumberField(TEXT("move_notifications"),Profile.Moves);Separation->SetNumberField(TEXT("cell_moves"),Profile.CellMoves);
        Separation->SetNumberField(TEXT("untracked_moves"),Profile.UntrackedMoves);Separation->SetNumberField(TEXT("candidates"),Profile.Candidates);
        Separation->SetNumberField(TEXT("full_scan_candidates"),Profile.FullScanCandidates);
        const double QueryCount=double(FMath::Max(uint64(1),Profile.Queries)),FrameCount=double(FMath::Max(uint64(1),Profile.Frames));
        Separation->SetNumberField(TEXT("mean_candidates_per_query"),Profile.Candidates/QueryCount);
        Separation->SetNumberField(TEXT("mean_builds_per_frame"),Profile.Builds/FrameCount);
        Separation->SetNumberField(TEXT("query_total_ms"),Profile.QuerySeconds*1000.);
        Separation->SetNumberField(TEXT("build_total_ms"),Profile.BuildSeconds*1000.);
        Separation->SetNumberField(TEXT("move_total_ms"),Profile.MoveSeconds*1000.);
        Separation->SetNumberField(TEXT("mean_query_ms_per_frame"),Profile.QuerySeconds*1000./FrameCount);
        Separation->SetNumberField(TEXT("mean_move_ms_per_frame"),Profile.MoveSeconds*1000./FrameCount);
        Separation->SetNumberField(TEXT("mean_separation_ms_per_frame"),(Profile.QuerySeconds+Profile.MoveSeconds)*1000./FrameCount);
        Report->SetObjectField(TEXT("separation_profile"),Separation);
    }
    TArray<TSharedPtr<FJsonValue>> Values;for(auto& C:Checks)Values.Add(MakeShared<FJsonValueString>(C));Report->SetArrayField(TEXT("checks"),Values);Values.Reset();for(auto& S:Shots)Values.Add(MakeShared<FJsonValueString>(S));Report->SetArrayField(TEXT("screenshots"),Values);
    FString Json;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
    const bool Saved=FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueSiegeAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)
    {
        Started=Now;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/Siege"));FString Label;
        if(FParse::Value(FCommandLine::Get(),TEXT("RogueSiegeLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
    }
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(Now-Started>75){Check(false,TEXT("Stress audit finishes within its time bound"));Finish();return;}
    if(!G||!PC||!HUD||!G->Hero||!G->Progression||!G->Divinity)return;
    if(Stage==0)
    {
        if(Now-Started<4)return;
        Check(!G->Progression->IsPersistentProfile(),TEXT("Stress audit cannot write the human profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        FString RequestedMap=TEXT("ShoresOfStyx");FParse::Value(FCommandLine::Get(),TEXT("RogueSiegeMap="),RequestedMap);
        const FName MapId(*RequestedMap);
        if(MapId==RogueMaps::Dunes())Check(G->Progression->RecordExpeditionVictory(RogueMaps::Shores()),TEXT("Desert stress fixture unlocks only its isolated account"));
        Check(G->SelectExpedition(MapId),TEXT("Requested expedition selected through the normal sanctuary API"));
        if(Failures){Finish();return;}
        FParse::Value(FCommandLine::Get(),TEXT("RogueHostRank="),HostRank);HostRank=FMath::Clamp(HostRank,0,5);
        G->Progression->Obols=10000;
        for(int32 Rank=0;Rank<HostRank;++Rank)Check(G->Progression->PurchaseDifficultyRank(TEXT("RestlessHost")),TEXT("Stress fixture buys a real Restless Host rank"));
        G->Progression->SelectCharacter(TEXT("Hecate"));G->StartRun();PC->SetActorTickEnabled(false);
        PopulationLimit=G->GetEnemyPopulationLimit();
        // Model the completed encounter schedule for this isolated final-minute
        // stress scene. Reservation behavior is separately covered natively.
        G->bPowerEncounterScheduleActive=false;G->bMinibossEncounterStarted=true;G->NextEliteTime=G->RunDuration;
        G->RunTime=G->RunDuration-50.f;G->Level=35;G->ExperienceForNext=MAX_int32/2;
        const auto Grant=[&](FName Id,int32 Rank){const int32 I=URogueDivinity::FindPower(Id);if(G->BoonRanks.IsValidIndex(I))G->BoonRanks[I]=Rank;};
        for(FName Id:{FName(TEXT("MoonScythe")),FName(TEXT("EmberFan")),FName(TEXT("PestilentBloom")),FName(TEXT("StoneWard")),FName(TEXT("Thornlash")),FName(TEXT("StaticField"))})Grant(Id,3);
        for(FName Id:{FName(TEXT("PowerEvolution.MoonScythe.ReturnFlight")),FName(TEXT("PowerEvolution.MoonScythe.TwinMoons")),FName(TEXT("PowerEvolution.StaticField.Echo"))})Grant(Id,1);
        for(FName Id:{FName(TEXT("WildConcord")),FName(TEXT("PowerEvolution.Thornlash.Branching")),FName(TEXT("PowerEvolution.Thornlash.Barbs")),FName(TEXT("PowerEvolution.StoneWard.ChargedImpact")),FName(TEXT("PowerEvolution.StoneWard.Shards"))})Grant(Id,1);
        Grant(TEXT("LivingStone"),3);
        Grant(TEXT("Staff.RunicFocus"),3);Grant(TEXT("Rend"),3);G->Hero->RefreshStats();G->Hero->Stats.MaxHealth=G->Hero->Health=100000;
        FRandomStream Layout(170218);const FVector Center=G->Hero->GetActorLocation();
        for(int32 Attempt=0;Attempt<16000&&G->Enemies.Num()<PopulationLimit;++Attempt)
        {
            static constexpr int32 Kinds[]={0,1,2,3,6,7,8,9,13,14};const int32 BaseKind=Kinds[Attempt%UE_ARRAY_COUNT(Kinds)];
            const int32 Kind=G->IsAshenDunes()?RogueMaps::OrdinaryKind(BaseKind):BaseKind;
            const FVector Desired=Center+RogueWorldProjection::ScreenMoveToWorld(FVector2D(Layout.FRandRange(-1050,1050),Layout.FRandRange(-650,650)));
            const float Radius=G->EnemyArchetypes[Kind].Radius;
            if(FVector::Dist2D(Desired,Center)<130||!ARogueArena::IsPositionClear(Desired,Radius+2,this,ARogueEnemy::IsFlyingKind(Kind)))continue;
            bool Crowded=false;for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&FVector::DistSquared2D(Desired,E->GetActorLocation())<FMath::Square(Radius+E->CollisionRadius+2)){Crowded=true;break;}
            if(!Crowded)if(auto* E=G->SpawnEnemy(Kind,&Desired))
            {
                // Seed real bleed on some recipients to cover sustained combat-
                // text aggregation at max density. No enemy health inflation.
                if(Attempt%3==0)E->TakeHit(1,true,10,false,TEXT("Power.Rend"));
            }
        }
        for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())++SeededEnemies;
        PeakEnemies=SeededEnemies;
        Check(SeededEnemies==PopulationLimit,TEXT("Setup filled the selected population limit with living ordinary-health enemies on clear ground before live ticks"));
        Check(G->Divinity->GetAcquiredPowerCount()==6,TEXT("Stress powers use exactly six independent slots"));
        G->BeginEnemySeparationProfile(FParse::Param(FCommandLine::Get(),TEXT("RogueSeparationFullScan")));
        SceneStarted=LastFrame=Now;Stage=1;return;
    }
    const double Elapsed=Now-SceneStarted,Ms=(Now-LastFrame)*1000.;LastFrame=Now;Frames.Add(Ms);
    if(Elapsed>4&&Now-LastCapture>1)SteadyFrames.Add(Ms);
    if(G->Phase!=ERoguePhase::Playing){Check(false,TEXT("Stress scene remains live gameplay"));Finish();return;}
    int32 Visible=0,Threats=0,Living=0,W=0,H=0;PC->GetViewportSize(W,H);
    for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())
    {
        ++Living;FVector2D Pixel;if(PC->ProjectWorldLocationToScreen(E->GetActorLocation()+FVector(0,0,35),Pixel,true)&&Pixel.X>=0&&Pixel.X<W&&Pixel.Y>=0&&Pixel.Y<H)
        {++Visible;if(FVector::Dist2D(E->GetActorLocation(),G->Hero->GetActorLocation())<=650)++Threats;}
    }
    int32 ShotsCount=0,Warnings=0;for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())++ShotsCount;
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())++Warnings;
    auto* Text=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>();const int32 Labels=Text?Text->GetEvents().Num():0;
    if(Text&&Text->GetLastDrawStats().bCrowded)
    {
        const auto& Draw=Text->GetLastDrawStats();++CrowdedTextSamples;
        PeakCrowdedLabels=FMath::Max(PeakCrowdedLabels,Draw.DrawnLabels);PeakCrowdedNormalLabels=FMath::Max(PeakCrowdedNormalLabels,Draw.NormalLabels);
        if(Draw.DrawnLabels>URogueCombatTextSubsystem::CrowdedTotalLabels||Draw.NormalLabels>URogueCombatTextSubsystem::CrowdedNormalLabels)
        {Check(false,TEXT("Crowded combat text exceeds its actual rendered budget"));Finish();return;}
    }
    const auto* VFX=ARogueVFXSystem::Get(this,false);const int32 Effects=VFX?VFX->GetSnapshot().ActiveCount:0;
    PeakEnemies=FMath::Max(PeakEnemies,Living);PeakVisible=FMath::Max(PeakVisible,Visible);PeakThreats=FMath::Max(PeakThreats,Threats);
    PeakLabels=FMath::Max(PeakLabels,Labels);PeakShots=FMath::Max(PeakShots,ShotsCount);PeakVFX=FMath::Max(PeakVFX,Effects);PeakWarnings=FMath::Max(PeakWarnings,Warnings);
    if(Elapsed>4&&Now-LastCapture>1)
    {++SteadyDensitySamples;SteadyEnemyTotal+=Living;SteadyVisibleTotal+=Visible;SteadyThreatTotal+=Threats;SteadyDenseFrames+=Living>=PopulationLimit*.85?1:0;}
    if(Living>PopulationLimit||Labels>96||ShotsCount>384||Effects>160){Check(false,TEXT("Live safety budgets must never be exceeded"));Finish();return;}
    // Deliberate small movements retain the crowded scene while exercising
    // moving attacks, foot sorting and dodge effects at the real walking speed.
    G->Hero->SetMoveInput(FVector2D(FMath::Cos(Elapsed*.8),FMath::Sin(Elapsed*.8))*.35f);
    if(FMath::Fmod(Elapsed,6.)<.08)G->Hero->TryDodge();
    if((Stage==1&&Elapsed>6)||(Stage==2&&Elapsed>18))
    {
        const FString Name=Stage==1?TEXT("01-Final-Surge-Host.png"):TEXT("02-Sustained-Crowd-Telegraphs.png");Shots.Add(Name);
        FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);LastCapture=Now;++Stage;
    }
    if(Elapsed>=25){Check(true,TEXT("All sampled enemy, combat-text, projectile and VFX caps held"));Finish();}
}
