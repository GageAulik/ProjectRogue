#include "RogueDunesLateAudit.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueProjectile.h"
#include "RogueDunesBolt.h"
#include "RogueWarningSigil.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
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
#include "UnrealClient.h"

namespace RogueLateReview
{
constexpr float Start=840.f,End=1210.f,Dt=.05f;
constexpr int32 Steps=7400;
constexpr int32 Seeds[]={714,170218};
const TCHAR* SceneNames[]={TEXT("01-Ordinary-And-Veteran-Silhouettes"),TEXT("02-Vanguard-Warning"),
    TEXT("03-Vanguard-Lunge"),TEXT("04-Veteran-Spellcaster-Warning"),TEXT("05-Veteran-Spellcaster-Release"),
    TEXT("06-Crowded-Late-Casts"),TEXT("07-Crowded-Late-Casts-Reduced-Effects")};
double Percentile(TArray<double> Values,double P)
{Values.Sort();return Values.IsEmpty()?0.:Values[FMath::Clamp(FMath::CeilToInt(Values.Num()*P)-1,0,Values.Num()-1)];}
}

bool URogueDunesLateAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueDunesLateAudit"));}
void URogueDunesLateAudit::Check(bool Passed,const FString& Message)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Message);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("DUNES LATE AUDIT %s"),*Checks.Last());}
void URogueDunesLateAudit::Freeze()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        It->SetActorTickEnabled(false);
        TArray<URogueSpriteComponent*> Sprites;It->GetComponents(Sprites);for(auto* S:Sprites)S->SetComponentTickEnabled(false);
        TArray<URogueArtSpriteComponent*> Art;It->GetComponents(Art);for(auto* S:Art)S->SetComponentTickEnabled(false);
    }
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(0);
}
bool URogueDunesLateAudit::Ordinary(const ARogueGameMode* G,const ARogueEnemy* E) const
{
    const TWeakObjectPtr<ARogueEnemy> Key(const_cast<ARogueEnemy*>(E));
    if(G->MajorEncounterActors.Contains(Key)||G->TimedFormationActors.Contains(Key)||G->PincerActors.Contains(Key))return false;
    const auto F=E->GetFormationSnapshot();return F.Role!=ERogueEnemyFormationRole::ShieldRing||!F.TerrainPath.IsValid();
}
void URogueDunesLateAudit::Prepare(ARogueGameMode* G)
{
    const int32 Pair=Case/2,Seed=RogueLateReview::Seeds[Pair/2],Rank=Pair%2?5:0;
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
    Profile->RecordExpeditionVictory(TEXT("ShoresOfStyx"));Profile->Obols=10000;
    for(int32 I=0;I<Rank;++I)Check(Profile->PurchaseDifficultyRank(TEXT("RestlessHost")),TEXT("Fixture purchases a real Restless Host rank"));
    G->Phase=ERoguePhase::Preparation;G->bInSanctuary=true;G->SelectExpedition(TEXT("AshenDunes"));
    const FString Prior=FCommandLine::Get();FCommandLine::Set(*FString::Printf(TEXT("-RogueRunSeed=%d %s"),Seed,*Prior));
    G->StartRun();FCommandLine::Set(*Prior);G->bDunesLatePressureEnabled=Case%2==1;
    Check(G->RunSeed==Seed&&G->RunDuration==1200.f,TEXT("Scenario uses its repeatable seed and the real twenty-minute expedition"));
    G->RunTime=RogueLateReview::Start;G->Hero->Stats.MaxHealth=G->Hero->Health=1000000.f;
    G->Hero->SetMoveInput(FVector2D::ZeroVector);G->Hero->Camera->SetOrthoWidth(CameraWidth);
    Origin=G->Hero->GetActorLocation();
    for(TActorIterator<ARogueArena> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;It->RefreshStreaming(Origin,true);break;}
    // Enter at fourteen minutes with earlier authored events completed. Do not
    // manufacture a backlog of two rings and an early pincer at the warmup boundary.
    G->ShieldRingDelivered[0]=G->ShieldRingDelivered[1]=true;G->ShieldPincerDelivered[0]=true;
    G->NextEliteTime=840.f;G->SpawnCountdown=0.f;
    for(int32 I=0;I<3;++I)G->PowerScrolls->AwardEncounterReward(I,Origin+RogueWorldProjection::Right()*(500.f+80.f*I));
    G->ExperienceForNext=MAX_int32/2;G->AnnouncementRemaining=0;G->bRunOverviewOpen=false;
    Births.Reset();Entered.Reset();Timings.Reset();Samples.Reset();Step=0;
    PeakTotal=PeakOrdinary=PeakVisible=PeakNear=PeakVariants=Spawned=EnteredCount=GroundFailures=OnscreenBirths=0;
    LastArrival=900.f;MaxArrivalGap=0;ChampionAt=PincerAt=BossAt=-1;
    Current=MakeShared<FJsonObject>();Current->SetNumberField(TEXT("seed"),Seed);Current->SetNumberField(TEXT("restless_host_rank"),Rank);
    Current->SetBoolField(TEXT("revised"),G->bDunesLatePressureEnabled);Current->SetNumberField(TEXT("difficulty_spawn_multiplier"),G->RunDifficulty.OrdinarySpawnRateMultiplier);
    Check(G->PowerScrolls->GetRecordCount()==6&&G->PowerScrolls->GetDefeatedEncounterCount()==3,TEXT("Fixture retains exactly six rewards and models only the three earlier champion defeats"));
    CaseStarted=FPlatformTime::Seconds();bReady=true;Freeze();
}
void URogueDunesLateAudit::Advance(ARogueGameMode* G)
{
    const double Began=FPlatformTime::Seconds();const float Dt=RogueLateReview::Dt;
    G->RunTime=RogueLateReview::Start+(++Step)*Dt;
    G->Hero->Health=G->Hero->Stats.MaxHealth;G->Hero->InvulnerabilityRemaining=FMath::Max(0.f,G->Hero->InvulnerabilityRemaining-Dt);
    if(G->Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& E){return !IsValid(E)||E->bDead||E->IsActorBeingDestroyed();}))G->InvalidateEnemySeparation();
    G->Pursuit.Tick(G,Dt);if(Step%20==0)G->CullDistantActors();G->TickEncounterDirector(Dt);
    const auto Enemies=G->Enemies;
    for(ARogueEnemy* E:Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())
    {
        if(!Births.Contains(E))
        {
            Births.Add(E,G->RunTime);
            if(Ordinary(G,E))
            {
                ++Spawned;GroundFailures+=!ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,E,ARogueEnemy::IsFlyingKind(E->Kind));
                OnscreenBirths+=G->Hero->IsPointInCombatView(E->GetActorLocation(),0.f)?1:0;
            }
        }
        E->SetActorTickEnabled(false);E->Tick(Dt);
        // Pose animation is intentionally omitted in the headless comparison;
        // the separate rendered fixture advances actual authored frames.
        if(Ordinary(G,E)&&!Entered.Contains(E)&&G->Hero->IsPointInCombatView(E->GetActorLocation(),0.f))
        {
            Entered.Add(E);++EnteredCount;
            if(G->RunTime>=900.f&&G->RunTime<1200.f){MaxArrivalGap=FMath::Max(MaxArrivalGap,G->RunTime-LastArrival);LastArrival=G->RunTime;}
        }
    }
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    if(Step%20==0)
    {
        // Health-based, deterministic control input. It is not a character build
        // or a win-rate model: the same 8 nearest nonboss enemies receive 160
        // magical damage once per second, only within 650 units and clear terrain.
        TArray<ARogueEnemy*> Targets;
        for(ARogueEnemy* E:Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed()&&E!=G->Boss&&
            FVector::Dist2D(E->GetActorLocation(),Origin)<=650.f&&ARogueHero::HasClearMeleePath(this,Origin,E->GetActorLocation(),2.f))Targets.Add(E);
        Targets.Sort([&](const ARogueEnemy& A,const ARogueEnemy& B){return FVector::DistSquared2D(A.GetActorLocation(),Origin)<FVector::DistSquared2D(B.GetActorLocation(),Origin);});
        for(int32 I=0;I<FMath::Min(8,Targets.Num());++I)
        {
            auto* E=Targets[I];const bool SuppressOrdinaryRewards=Ordinary(G,E);TGuardValue<bool> Hold(G->bArtPreview,SuppressOrdinaryRewards);
            E->TakeHit(160.f,false,0.f,false,TEXT("Audit.FixedDamage"));
        }
        Sample(G);
    }
    if(ChampionAt<0.f&&G->GetPowerEncounterEnemy(3))ChampionAt=G->RunTime;
    if(PincerAt<0.f&&G->ShieldPincerDelivered[1])PincerAt=G->RunTime;
    if(BossAt<0.f&&IsValid(G->Boss))BossAt=G->RunTime;
    Timings.Add((FPlatformTime::Seconds()-Began)*1000.);
    // Dead bodies need a real death tick or explicit removal because automatic
    // actor ticks are held. Destruction here occurs only after a real lethal hit.
    for(ARogueEnemy* E:Enemies)if(IsValid(E)&&E->bDead&&!E->IsActorBeingDestroyed())E->Destroy();
}
void URogueDunesLateAudit::Sample(ARogueGameMode* G)
{
    int32 Total=0,Ord=0,Visible=0,Near=0,AllVisible=0,Variants=0;
    for(ARogueEnemy* E:G->Enemies)if(IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())
    {
        ++Total;const bool Onscreen=G->Hero->IsPointInCombatView(E->GetActorLocation(),0.f);AllVisible+=Onscreen?1:0;
        if(!Ordinary(G,E))continue;++Ord;Visible+=Onscreen?1:0;Near+=FVector::Dist2D(E->GetActorLocation(),Origin)<=650.f?1:0;
        Variants+=E->GetDunesLateVariant()!=ERogueDunesLateVariant::None?1:0;
    }
    if(G->RunTime>=900.f&&G->RunTime<1200.f)
    {
        PeakTotal=FMath::Max(PeakTotal,Total);PeakOrdinary=FMath::Max(PeakOrdinary,Ord);PeakVisible=FMath::Max(PeakVisible,Visible);PeakNear=FMath::Max(PeakNear,Near);PeakVariants=FMath::Max(PeakVariants,Variants);
        MaxArrivalGap=FMath::Max(MaxArrivalGap,G->RunTime-LastArrival);
    }
    auto S=MakeShared<FJsonObject>();S->SetNumberField(TEXT("time"),G->RunTime);S->SetNumberField(TEXT("total"),Total);
    S->SetNumberField(TEXT("ordinary"),Ord);S->SetNumberField(TEXT("ordinary_visible"),Visible);S->SetNumberField(TEXT("ordinary_near_650"),Near);
    S->SetNumberField(TEXT("total_visible"),AllVisible);S->SetNumberField(TEXT("variants"),Variants);S->SetNumberField(TEXT("ordinary_cap"),G->GetEnemyPopulationLimit());
    Samples.Add(MakeShared<FJsonValueObject>(S));
}
void URogueDunesLateAudit::CompleteCase(ARogueGameMode* G)
{
    Current->SetArrayField(TEXT("samples"),Samples);Current->SetNumberField(TEXT("peak_total"),PeakTotal);Current->SetNumberField(TEXT("peak_ordinary"),PeakOrdinary);
    Current->SetNumberField(TEXT("peak_ordinary_visible"),PeakVisible);Current->SetNumberField(TEXT("peak_ordinary_near_650"),PeakNear);
    Current->SetNumberField(TEXT("peak_variants"),PeakVariants);Current->SetNumberField(TEXT("ordinary_spawned"),Spawned);Current->SetNumberField(TEXT("ordinary_entered_view"),EnteredCount);
    Current->SetNumberField(TEXT("longest_arrival_gap_seconds"),MaxArrivalGap);Current->SetNumberField(TEXT("ground_failures"),GroundFailures);Current->SetNumberField(TEXT("onscreen_births"),OnscreenBirths);
    Current->SetNumberField(TEXT("champion_arrival"),ChampionAt);Current->SetNumberField(TEXT("pincer_arrival"),PincerAt);Current->SetNumberField(TEXT("talos_arrival"),BossAt);
    Current->SetNumberField(TEXT("power_scroll_records"),G->PowerScrolls->GetRecordCount());Current->SetStringField(TEXT("pincer_report"),G->GetShieldPincerDeliveryReport());
    Current->SetNumberField(TEXT("wall_seconds"),FPlatformTime::Seconds()-CaseStarted);Current->SetNumberField(TEXT("tick_cpu_p95_ms"),RogueLateReview::Percentile(Timings,.95));
    Current->SetNumberField(TEXT("tick_cpu_max_ms"),RogueLateReview::Percentile(Timings,1));
    TArray<TSharedPtr<FJsonValue>> Windows;
    const float Ends[]={1020.f,1140.f,1200.f};float Begin=900.f;
    for(float End:Ends)
    {
        double Ord=0,Visible=0,Near=0,Total=0;int32 N=0;
        for(const auto& V:Samples){const auto O=V->AsObject();const float T=O->GetNumberField(TEXT("time"));if(T>=Begin&&T<End)
            {++N;Ord+=O->GetNumberField(TEXT("ordinary"));Visible+=O->GetNumberField(TEXT("ordinary_visible"));Near+=O->GetNumberField(TEXT("ordinary_near_650"));Total+=O->GetNumberField(TEXT("total"));}}
        auto W=MakeShared<FJsonObject>();W->SetNumberField(TEXT("from"),Begin);W->SetNumberField(TEXT("to"),End);W->SetNumberField(TEXT("count"),N);
        W->SetNumberField(TEXT("mean_ordinary"),Ord/FMath::Max(1,N));W->SetNumberField(TEXT("mean_ordinary_visible"),Visible/FMath::Max(1,N));
        W->SetNumberField(TEXT("mean_ordinary_near_650"),Near/FMath::Max(1,N));W->SetNumberField(TEXT("mean_total"),Total/FMath::Max(1,N));Windows.Add(MakeShared<FJsonValueObject>(W));Begin=End;
    }
    Current->SetArrayField(TEXT("windows"),Windows);Results.Add(Current);
    Check(ChampionAt>=840.f&&ChampionAt<850.f,TEXT("Fourteen-minute champion delivers during the real warmup"));
    Check(PincerAt>=990.f&&PincerAt<=1050.f,TEXT("Sixteen-thirty pincer delivers before its independent deadline"));
    Check(BossAt>=1200.f&&BossAt<=1210.f,TEXT("Talos arrives at his independent twenty-minute deadline"));
    Check(G->PowerScrolls->GetRecordCount()==6,TEXT("Late variants and formations create no additional Power Scroll records"));
    Check(GroundFailures==0,TEXT("Every sampled ordinary spawn starts on clear terrain"));
    if(G->bDunesLatePressureEnabled)Check(OnscreenBirths==0&&PeakVariants>0,TEXT("Revised scenario introduces veterans entirely offscreen"));
    UE_LOG(LogTemp,Display,TEXT("DUNES LATE CASE %d complete: ordinary peak %d visible %d near %d variants %d wall %.2fs"),Case,PeakOrdinary,PeakVisible,PeakNear,PeakVariants,FPlatformTime::Seconds()-CaseStarted);
    if(!WriteReport(false))Check(false,TEXT("Completed scenario checkpoint is saved"));
    ++Case;bReady=false;G->Phase=ERoguePhase::Preparation;Freeze();
}

void URogueDunesLateAudit::PrepareVisual(ARogueGameMode* G)
{
    if(!Profile){Case=1;Prepare(G);G->RunTime=1140.f;}
    for(ARogueEnemy* E:G->Enemies)if(IsValid(E))E->Destroy();G->Enemies.Reset();G->InvalidateEnemySeparation();
    for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It)It->Destroy();
    G->Phase=ERoguePhase::Playing;G->RunTime=1140.f;G->NextMajorAttackTime=G->NextMinorAttackTime=0.f;G->PendingMajorAttacks.Reset();
    G->Hero->SetActorLocation(Origin);G->Hero->Health=G->Hero->Stats.MaxHealth;G->Hero->Camera->SetOrthoWidth(CameraWidth);
    G->AnnouncementRemaining=0;G->bRunOverviewOpen=false;VisualActors.Reset();
    if(auto* S=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())S->SetCombatEffectsScale(Scene==6?0.f:1.f);
    const auto Spawn=[&](int32 Kind,FVector2D Screen,ERogueDunesLateVariant Variant)
    {
        FVector P=Origin+RogueWorldProjection::ScreenMoveToWorld(Screen);P=ARogueArena::ResolveMovement(P,P,36.f,this);
        auto* E=G->SpawnEnemy(Kind,&P);if(!E)return E;if(Variant!=ERogueDunesLateVariant::None)E->ConfigureDunesLateVariant(Variant);
        E->AttackCountdown=100.f;E->MoveSpeed=0.f;VisualActors.Add(E);return E;
    };
    if(Scene==0)
    {
        Spawn(15,{-380,-40},ERogueDunesLateVariant::None);Spawn(15,{-190,-40},ERogueDunesLateVariant::ArmoredVanguard);
        Spawn(17,{190,-40},ERogueDunesLateVariant::None);Spawn(17,{380,-40},ERogueDunesLateVariant::VeteranSpellcaster);
        AdvanceVisual(G,.25f);
    }
    else if(Scene<5)
    {
        auto* E=Spawn(Scene<3?15:17,{-240,-50},Scene<3?ERogueDunesLateVariant::ArmoredVanguard:ERogueDunesLateVariant::VeteranSpellcaster);
        if(E){E->AttackCountdown=0.f;AdvanceVisual(G,Scene==1?.45f:Scene==2?.95f:Scene==3?.55f:1.12f);}
    }
    else
    {
        // Authored overlap scene, independent of the density comparison. Actors
        // use real movement and attack timing at the unchanged gameplay camera.
        FRandomStream Layout(170218);int32 Added=0;
        for(int32 Attempt=0;Attempt<1200&&Added<90;++Attempt)
        {
            const FVector2D S(Layout.FRandRange(-650,650),Layout.FRandRange(-330,330));
            if(S.Size()<135.f)continue;const FVector P=Origin+RogueWorldProjection::ScreenMoveToWorld(S);
            if(!ARogueArena::IsPositionClear(P,36.f,this))continue;
            bool Crowded=false;for(const auto& W:VisualActors)if(auto* E=W.Get();E&&FVector::Dist2D(P,E->GetActorLocation())<65.f){Crowded=true;break;}
            if(Crowded)continue;if(auto* E=Spawn(15+Added%5,S,ERogueDunesLateVariant::None)){E->MoveSpeed=25.f;++Added;}
        }
        auto* Vanguard=Spawn(15,{-240,-45},ERogueDunesLateVariant::ArmoredVanguard);
        auto* Veteran=Spawn(17,{240,-90},ERogueDunesLateVariant::VeteranSpellcaster);
        if(Vanguard)Vanguard->BeginDunesWarning();if(Veteran)Veteran->BeginDunesWarning();
        AdvanceVisual(G,.4f);Check(Added>=50,TEXT("Crowded normal-zoom review contains at least fifty ordinary actors"));
    }
    bool Art=true,Grid=true;
    for(const auto& W:VisualActors)if(auto* E=W.Get())
    {
        Art&=E->DunesArt&&E->DunesArt->IsVisible()&&E->DunesArt->GetArtTexture();
        if(E->GetDunesLateVariant()!=ERogueDunesLateVariant::None)
        {
            auto* M=Cast<UMaterialInstanceDynamic>(E->DunesArt->GetMaterial(0));float X=0,Y=0;
            Grid&=M&&M->GetScalarParameterValue(TEXT("GridX"),X)&&M->GetScalarParameterValue(TEXT("GridY"),Y)&&FMath::Max(X,Y)==48.f;
        }
    }
    Check(Art&&Grid,TEXT("Rendered variants use visible production art at the ordinary 48-pixel budget"));
    auto Record=MakeShared<FJsonObject>();Record->SetStringField(TEXT("scene"),RogueLateReview::SceneNames[Scene]);
    Record->SetNumberField(TEXT("camera_width"),G->Hero->Camera->OrthoWidth);Record->SetBoolField(TEXT("reduced_effects"),Scene==6);
    TArray<TSharedPtr<FJsonValue>> Actors;int32 WarningActors=0,Bolts=0;
    for(auto& W:VisualActors)if(auto* E=W.Get())
    {
        auto A=MakeShared<FJsonObject>();A->SetNumberField(TEXT("kind"),E->Kind);A->SetNumberField(TEXT("variant"),static_cast<int32>(E->GetDunesLateVariant()));
        A->SetNumberField(TEXT("pose"),E->GetDunesVisualPose());A->SetNumberField(TEXT("attack"),E->GetDunesAttackId());
        A->SetNumberField(TEXT("warning_remaining"),E->TelegraphRemaining);A->SetNumberField(TEXT("active_remaining"),E->GetWarningActiveRemaining());
        A->SetStringField(TEXT("art_sheet"),E->DunesArtName.ToString());A->SetStringField(TEXT("position"),E->GetActorLocation().ToString());
        A->SetBoolField(TEXT("inside_combat_view"),G->Hero->IsPointInCombatView(E->GetActorLocation(),0.f));Actors.Add(MakeShared<FJsonValueObject>(A));
    }
    for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())++WarningActors;
    for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())++Bolts;
    Record->SetArrayField(TEXT("actors"),Actors);Record->SetNumberField(TEXT("warnings"),WarningActors);Record->SetNumberField(TEXT("released_bolts"),Bolts);RenderRecords.Add(MakeShared<FJsonValueObject>(Record));
    if(Scene>0&&Scene<5)
    {
        const auto* E=VisualActors.IsEmpty()?nullptr:VisualActors[0].Get();
        Check(E&&G->Hero->IsPointInCombatView(E->GetActorLocation(),0.f),TEXT("The reviewed variant remains inside the normal combat view"));
        if(Scene==1||Scene==3)Check(E&&E->TelegraphRemaining>0.f&&WarningActors>0,TEXT("Warning capture contains an actual ongoing production cast"));
        if(Scene==2)Check(E&&E->GetWarningActiveRemaining()>0.f&&E->GetDunesAttackId()==1,TEXT("Lunge capture contains the real warned movement attack"));
        if(Scene==4)Check(E&&E->TelegraphRemaining<=0.f&&Bolts>0,TEXT("Volley release capture contains live independent projectiles"));
    }
    if(Scene>=5)Check(WarningActors>=2,TEXT("Crowded review contains both intentionally overlapping variant warnings"));
    Freeze();
    ShotAt=FPlatformTime::Seconds();bReady=true;bShot=false;
}
void URogueDunesLateAudit::AdvanceVisual(ARogueGameMode* G,float Seconds)
{
    for(int32 I=0;I<FMath::CeilToInt(Seconds*30.f);++I)
    {
        const float Dt=FMath::Min(1.f/30.f,Seconds-I/30.f);G->RunTime+=Dt;
        for(auto& W:VisualActors)if(auto* E=W.Get()){E->Tick(Dt);E->Sprite->TickComponent(Dt,LEVELTICK_All,nullptr);E->UpdateDunesArt(0.f);}
        for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
        for(TActorIterator<ARogueDunesBolt> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed())It->Tick(Dt);
    }
}
void URogueDunesLateAudit::TickVisual(ARogueGameMode* G,double Now)
{
    if(Scene>=UE_ARRAY_COUNT(RogueLateReview::SceneNames)){Finish();return;}
    if(!bReady){PrepareVisual(G);return;}
    if(!bShot&&Now-ShotAt>.6)
    {const FString Name=FString(RogueLateReview::SceneNames[Scene])+TEXT(".png");Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);bShot=true;return;}
    if(bShot&&Now-ShotAt>1.){++Scene;bReady=false;}
}
bool URogueDunesLateAudit::WriteReport(bool bComplete)
{
    auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("passed"),Checks.Num()-Failures);R->SetNumberField(TEXT("failures"),Failures);
    R->SetBoolField(TEXT("finished"),bComplete);R->SetNumberField(TEXT("first_case"),FirstCase);R->SetNumberField(TEXT("requested_case_count"),CaseEnd-FirstCase);
    R->SetNumberField(TEXT("completed_case_count"),Results.Num());
    R->SetNumberField(TEXT("camera_width"),CameraWidth);R->SetNumberField(TEXT("wall_seconds"),FPlatformTime::Seconds()-Started);
    R->SetStringField(TEXT("fixture"),bRender?TEXT("Normal-zoom production art review: authored frames advanced at 30Hz, ordinary/variant silhouettes, actual lunge and volley timing, staged crowd overlap and reduced-effects comparison. Staged overlap intentionally starts two warnings; this is presentation evidence, not scheduled concurrency."):
        TEXT("Paired production director, terrain, enemy movement, abilities and projectile updates at 20Hz from 14:00 through 20:10. Stationary protected player, normal gameplay camera, prior rings/pincer completed, first three champion rewards available; fourth champion, late pincer and Talos delivered normally. Identical synthetic damage: 160 magical damage to at most eight nearest nonboss targets within 650 units and clear terrain each second. Health/resistance/shields remain real. Ordinary kill rewards suppressed, hero attacks and acquisition held; no forced lifetime retirements. Timings cover scripted CPU updates only, excluding renderer and full engine scheduling. This is density/delivery evidence, not human difficulty, survival, build-balance or FPS evidence."));
    TArray<TSharedPtr<FJsonValue>> A;for(const auto& O:Results)A.Add(MakeShared<FJsonValueObject>(O));R->SetArrayField(TEXT("scenarios"),A);
    R->SetArrayField(TEXT("render_scenes"),RenderRecords);
    A.Reset();for(const auto& C:Checks)A.Add(MakeShared<FJsonValueString>(C));R->SetArrayField(TEXT("checks"),A);
    A.Reset();for(const auto& S:Shots)A.Add(MakeShared<FJsonValueString>(S));R->SetArrayField(TEXT("screenshots"),A);
    FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));return FFileHelper::SaveStringToFile(Json,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
void URogueDunesLateAudit::Finish()
{
    if(bFinished)return;bFinished=true;for(const auto& S:Shots)Check(IFileManager::Get().FileSize(*(Folder/S))>1024,TEXT("Rendered image saved: ")+S);
    const bool Saved=WriteReport(true);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueDunesLateAudit::Tick(float)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();
    if(!Started)
    {
        Started=Now;bRender=FParse::Param(FCommandLine::Get(),TEXT("RogueDunesLateRender"));FParse::Value(FCommandLine::Get(),TEXT("RogueDunesLateSeeds="),SeedCount);SeedCount=FMath::Clamp(SeedCount,1,2);
        FParse::Value(FCommandLine::Get(),TEXT("RogueDunesLateFirstCase="),FirstCase);FirstCase=FMath::Clamp(FirstCase,0,SeedCount*4-1);
        int32 Requested=SeedCount*4-FirstCase;FParse::Value(FCommandLine::Get(),TEXT("RogueDunesLateCaseCount="),Requested);
        Case=FirstCase;CaseEnd=FirstCase+FMath::Clamp(Requested,1,SeedCount*4-FirstCase);
        FString Label;FParse::Value(FCommandLine::Get(),TEXT("RogueDunesLateLabel="),Label);Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/DunesLate")/FPaths::MakeValidFileName(Label));
        IFileManager::Get().MakeDirectory(*Folder,true);CameraWidth=RogueWorldProjection::CameraWidthFromPreference(GetDefault<URogueSettings>()->CameraWidth);
    }
    if(Now-Started>(bRender?120.:480.)){Check(false,TEXT("Audit completed inside its fixed wall-time bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!G||!G->Hero||!G->Progression||!G->PowerScrolls||Now-Started<4)return;
    if(!Profile&&G->Progression->IsPersistentProfile()){Check(false,TEXT("Audit requires an isolated profile"));Finish();return;}
    if(bRender){TickVisual(G,Now);return;}
    if(Case>=CaseEnd){Finish();return;}
    if(!bReady){Prepare(G);return;}
    // Yield to the engine regularly for actor removal and resource housekeeping.
    const double Batch=FPlatformTime::Seconds();
    for(int32 I=0;I<20&&Step<RogueLateReview::Steps&&FPlatformTime::Seconds()-Batch<.05;++I)Advance(G);
    Freeze();if(Step>=RogueLateReview::Steps)CompleteCase(G);
}
