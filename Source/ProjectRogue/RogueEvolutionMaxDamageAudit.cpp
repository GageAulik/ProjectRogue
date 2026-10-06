#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEvolutionMaxBuildAudit.h"
#include "RogueReportedBuildAudit.h"
#include "RogueEvolutionDamageAudit.h"
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueSettings.h"
#include "RoguePowerScrolls.h"
#include "RogueMaps.h"
#include "RogueEncounterDirector.h"
#include "RoguePassageBalance.h"
#include "RogueCausewaySchedule.h"
#include "RogueVFX.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "UObject/ObjectKey.h"
#include "UObject/GarbageCollection.h"

namespace RogueEvolutionMaxDamage
{
constexpr float Dt=1.f/60.f;
constexpr float DurableLife=1000000.f,ReferenceRunTime=1080.f;
const FVector Origin(150,0,0),Aim(0,1,0),Side(1,0,0);

struct FWorld
{
    UWorld* World=nullptr;
    UGameInstance* Instance=nullptr;
    bool InstanceInitialized=false;
    ARogueGameMode* Mode=nullptr;
    ARogueHero* Hero=nullptr;
    ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        // Same isolated settings setup as the existing effects/gameplay-parity
        // test. Unattended automation settings and progression do not persist.
        Instance->Init();InstanceInitialized=true;
        auto* ViewingSettings=Instance->GetSubsystem<URogueSettings>();if(!ViewingSettings)return false;
        ViewingSettings->CombatEffectsScale=0.f;ViewingSettings->bShowDamageNumbers=false;
        ViewingSettings->bShowCriticalNumbers=false;ViewingSettings->bShowHealingNumbers=false;
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->Progression->Inventory.Reset();Mode->Progression->Equipped.Reset();Mode->Progression->TalentRanks.Reset();
        Mode->bArtPreview=true;Mode->StartRun();
        // No registered arena means the production terrain queries use their
        // explicit clear-world fallback, including the real distant Spark route.
        TArray<ARogueArena*> Arenas;for(TActorIterator<ARogueArena> It(World);It;++It)Arenas.Add(*It);
        for(auto* Existing:Arenas)Existing->Destroy();Arena=nullptr;
        Mode->MaximumEnemies=0;
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0.f;
        return Mode->Divinity&&!Mode->Progression->IsPersistentProfile()&&ARogueHero::EffectsStrength(Mode)==0.f;
    }
    ~FWorld()
    {
        if(World){World->EndPlay(EEndPlayReason::Quit);if(InstanceInitialized)Instance->Shutdown();World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}
    }
};

struct FOptions
{
    FString Output,Parents,Scenario,Spec,Branch,Case,ReportedBuild,Budget=TEXT("max");
    int32 Seed=933271,Limit=6;
    float Seconds=30.f,Warmup=5.f,Timeout=120.f;
    bool Full=false;
    FOptions()
    {
        const TCHAR* Args=FCommandLine::Get();
        Full=FParse::Param(Args,TEXT("RogueMaxAuditFull"));if(Full)Limit=MAX_int32;
        FParse::Value(Args,TEXT("RogueMaxAuditOutput="),Output,false);
        FParse::Value(Args,TEXT("RogueMaxAuditParent="),Parents,false);
        FParse::Value(Args,TEXT("RogueMaxAuditScenario="),Scenario,false);
        FParse::Value(Args,TEXT("RogueMaxAuditSpec="),Spec,false);
        FParse::Value(Args,TEXT("RogueMaxAuditBranch="),Branch,false);
        FParse::Value(Args,TEXT("RogueMaxAuditCase="),Case,false);
        FParse::Value(Args,TEXT("RogueMaxAuditBudget="),Budget,false);Budget.ToLowerInline();
        FParse::Value(Args,TEXT("RogueReportedBuild="),ReportedBuild,false);
        FParse::Value(Args,TEXT("RogueMaxAuditSeed="),Seed);
        FParse::Value(Args,TEXT("RogueMaxAuditLimit="),Limit);
        FParse::Value(Args,TEXT("RogueMaxAuditSeconds="),Seconds);
        FParse::Value(Args,TEXT("RogueMaxAuditWarmup="),Warmup);
        FParse::Value(Args,TEXT("RogueMaxAuditTimeout="),Timeout);
        if(Output.IsEmpty())Output=FPaths::ProjectSavedDir()/TEXT("Validation/EvolutionMaxDamage")/FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        Output=FPaths::ConvertRelativePathToFull(Output);
    }
    bool Valid() const
    {return (Budget==TEXT("max")||Budget==TEXT("early")||Budget==TEXT("mid")||Budget==TEXT("late"))&&Limit>0&&FMath::IsFinite(Seconds)&&Seconds>0.f&&Seconds<=120.f&&FMath::IsFinite(Warmup)&&Warmup>=0.f&&Warmup<=60.f&&FMath::IsFinite(Timeout)&&Timeout>0.f;}
};
bool Selected(const FString& Filter,const FString& Value)
{
    if(Filter.IsEmpty()||Filter.Equals(TEXT("all"),ESearchCase::IgnoreCase))return true;
    TArray<FString> Parts;Filter.ParseIntoArray(Parts,TEXT(","),true);
    return Parts.ContainsByPredicate([&](const FString& Part){return Part.TrimStartAndEnd().Equals(Value,ESearchCase::IgnoreCase);});
}
FString Serialize(const TSharedPtr<FJsonObject>& Object)
{
    FString Text;const auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(Object.ToSharedRef(),Writer);return Text;
}
bool Save(const FString& Path,const TSharedPtr<FJsonObject>& Object)
{return FFileHelper::SaveStringToFile(Serialize(Object)+TEXT("\n"),*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);}
FString Cell(FString Value){Value.ReplaceInline(TEXT("\""),TEXT("\"\""));return TEXT("\"")+Value+TEXT("\"");}
TSharedPtr<FJsonObject> NumberMap(const TMap<FString,double>& Values)
{
    auto Result=MakeShared<FJsonObject>();TArray<FString> Keys;Values.GetKeys(Keys);Keys.Sort();
    for(const auto& Key:Keys)Result->SetNumberField(Key,Values[Key]);return Result;
}
void Delivery(TMap<FString,double>& Values,ERogueDamageDelivery Tags,double Damage)
{
    const ERogueDamageDelivery Kinds[]={ERogueDamageDelivery::Melee,ERogueDamageDelivery::Projectile,ERogueDamageDelivery::Area,
        ERogueDamageDelivery::Summon,ERogueDamageDelivery::Weapon,ERogueDamageDelivery::DamageOverTime};
    const TCHAR* Names[]={TEXT("melee"),TEXT("projectile"),TEXT("area"),TEXT("summon"),TEXT("weapon"),TEXT("damage_over_time")};
    for(int32 I=0;I<6;++I)if(EnumHasAnyFlags(Tags,Kinds[I]))Values.FindOrAdd(Names[I])+=Damage;
    if(Tags==ERogueDamageDelivery::None)Values.FindOrAdd(TEXT("none"))+=Damage;
}
bool IsFocal(FName Source,FName Parent)
{
    const FString S=Source.ToString(),P=Parent.ToString();
    return S==P||S==TEXT("Power.")+P||S==TEXT("Summon.")+P||S.StartsWith(TEXT("Power.")+P+TEXT("."))||S.StartsWith(TEXT("Summon.")+P+TEXT("."));
}
struct FSource
{
    double Damage=0,Resolved=0,Overkill=0,Shield=0;
    int64 Hits=0,Kills=0,CriticalHits=0;
    TSet<FObjectKey> Victims;
    TMap<FString,double> ByDelivery,ByType;
};
struct FStats
{
    struct FVictim
    {
        int32 SpawnId=0;double Damage=0,Resolved=0,Overkill=0,SupportDamage=0,FirstHit=-1,LastHit=-1,DeathTime=-1,LifeSeconds=-1;
        int64 Hits=0;FName Killer;
    };
    TMap<FName,FSource> Sources;
    TMap<FObjectKey,FVictim> PerVictim;
    TSet<FObjectKey> Victims;
    TMap<FString,double> ByDelivery,ByType;
    double Damage=0,Resolved=0,Overkill=0,DotDamage=0,DriverDamage=0,AuxiliaryDamage=0,Rounding=0,AbsoluteRounding=0;
    int64 Kills=0,Hits=0,DriverKills=0,AuxiliaryKills=0,CriticalWeaponHits=0;
    bool NonFinite=false,RecordVictims=false;
    double ControlledTargetSeconds=0,SlowWeightedTargetSeconds=0,LiveTargetSeconds=0;
    void Observe(const RogueEvolutionDamageAudit::FEvent& E,FName Parent,bool Auxiliary,double Time=0,double LifeSeconds=0,int32 SpawnId=0)
    {
        if(!E.Enemy)return;
        if(!FMath::IsFinite(E.ActualHpLost)||!FMath::IsFinite(E.ResolvedDamage)||!FMath::IsFinite(E.Overkill))
        {NonFinite=true;return;}
        FVictim* V=RecordVictims&&!Auxiliary?&PerVictim.FindOrAdd(FObjectKey(E.Enemy)):nullptr;
        if(V)
        {
            V->SpawnId=SpawnId;if(V->FirstHit<0)V->FirstHit=Time;V->LastHit=Time;
            if(E.bKilled){V->DeathTime=Time;V->LifeSeconds=LifeSeconds;V->Killer=E.SourceId;}
        }
        const auto Add=[&](FName Id,double Fraction,bool OwnsKill)
        {
            if(Fraction<=0.)return;
            auto& S=Sources.FindOrAdd(Id);
            const double Actual=E.ActualHpLost*Fraction,ResolvedPart=E.ResolvedDamage*Fraction,OverkillPart=E.Overkill*Fraction;
            S.Damage+=Actual;S.Resolved+=ResolvedPart;S.Overkill+=OverkillPart;S.Shield+=E.ShieldLost*Fraction;
            ++S.Hits;if(OwnsKill&&E.bKilled)++S.Kills;if(E.bCritical)++S.CriticalHits;
            if(Actual>0.)S.Victims.Add(FObjectKey(E.Enemy));
            Delivery(S.ByDelivery,E.Delivery,Actual);S.ByType.FindOrAdd(RogueDamage::TypeName(E.Type))+=Actual;
            if(Auxiliary){AuxiliaryDamage+=Actual;if(OwnsKill&&E.bKilled)++AuxiliaryKills;return;}
            if(!IsFocal(Id,Parent))
            {
                if(V)V->SupportDamage+=Actual;
                DriverDamage+=Actual;if(OwnsKill&&E.bKilled)++DriverKills;
                if(E.bCritical&&EnumHasAnyFlags(E.Delivery,ERogueDamageDelivery::Weapon))++CriticalWeaponHits;
                return;
            }
            Damage+=Actual;Resolved+=ResolvedPart;Overkill+=OverkillPart;++Hits;
            if(V){V->Damage+=Actual;V->Resolved+=ResolvedPart;V->Overkill+=OverkillPart;++V->Hits;}
            if(OwnsKill&&E.bKilled)++Kills;if(Actual>0.)Victims.Add(FObjectKey(E.Enemy));
            if(EnumHasAnyFlags(E.Delivery,ERogueDamageDelivery::DamageOverTime))DotDamage+=Actual;
            const double Difference=(E.ResolvedDamage-E.ActualHpLost-E.ShieldLost-E.Overkill)*Fraction;
            Rounding+=Difference;AbsoluteRounding+=FMath::Abs(Difference);
            Delivery(ByDelivery,E.Delivery,Actual);ByType.FindOrAdd(RogueDamage::TypeName(E.Type))+=Actual;
        };
        const double Secondary=E.SecondarySource.IsNone()?0.:FMath::Clamp(double(E.SecondaryFraction),0.,1.);
        Add(E.SourceId,1.-Secondary,Secondary<1.);Add(E.SecondarySource,Secondary,Secondary>=1.);
    }
    TArray<TSharedPtr<FJsonValue>> VictimJson() const
    {
        TArray<FVictim> Sorted;for(const auto& Entry:PerVictim)Sorted.Add(Entry.Value);
        Sorted.Sort([](const FVictim& A,const FVictim& B){return A.SpawnId<B.SpawnId;});
        TArray<TSharedPtr<FJsonValue>> Result;
        for(const FVictim& V:Sorted)
        {
            auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("spawn_id"),V.SpawnId);J->SetNumberField(TEXT("damage"),V.Damage);
            J->SetNumberField(TEXT("resolved_damage"),V.Resolved);J->SetNumberField(TEXT("overkill"),V.Overkill);J->SetNumberField(TEXT("support_damage"),V.SupportDamage);
            J->SetNumberField(TEXT("hits"),double(V.Hits));J->SetNumberField(TEXT("first_hit_seconds"),V.FirstHit);J->SetNumberField(TEXT("last_hit_seconds"),V.LastHit);
            J->SetNumberField(TEXT("death_seconds"),V.DeathTime);J->SetNumberField(TEXT("life_seconds_at_death"),V.LifeSeconds);J->SetStringField(TEXT("killer"),V.Killer.ToString());
            Result.Add(MakeShared<FJsonValueObject>(J));
        }
        return Result;
    }
    TArray<TSharedPtr<FJsonValue>> SourceJson(FName Parent) const
    {
        TArray<TSharedPtr<FJsonValue>> Result;TArray<FName> Keys;Sources.GetKeys(Keys);Keys.Sort(FNameLexicalLess());
        for(FName Id:Keys)
        {
            const auto& S=Sources[Id];auto J=MakeShared<FJsonObject>();
            J->SetStringField(TEXT("source"),Id.ToString());J->SetBoolField(TEXT("focal"),IsFocal(Id,Parent));
            J->SetNumberField(TEXT("damage"),S.Damage);J->SetNumberField(TEXT("resolved_damage"),S.Resolved);
            J->SetNumberField(TEXT("overkill"),S.Overkill);J->SetNumberField(TEXT("shield_damage"),S.Shield);
            J->SetNumberField(TEXT("hits"),double(S.Hits));J->SetNumberField(TEXT("kills"),double(S.Kills));
            J->SetNumberField(TEXT("critical_hits"),double(S.CriticalHits));J->SetNumberField(TEXT("victims"),S.Victims.Num());
            J->SetObjectField(TEXT("delivery_damage"),NumberMap(S.ByDelivery));J->SetObjectField(TEXT("damage_by_type"),NumberMap(S.ByType));
            Result.Add(MakeShared<FJsonValueObject>(J));
        }
        return Result;
    }
};
struct FObserverScope
{~FObserverScope(){RogueEvolutionDamageAudit::Observer=nullptr;}};
struct FManualFrame
{
    UWorld* World;bool WasInTick;
    explicit FManualFrame(UWorld* InWorld):World(InWorld),WasInTick(InWorld->bInTick){World->bInTick=true;}
    ~FManualFrame(){World->bInTick=WasInTick;}
};
struct FCase
{
    FName Parent,Evolution;int32 Branch=0,Count=0,Kind=ARogueEnemy::DuneHopliteKind;bool Breadth=false,Mortal=false,Focused=false;FString Id,Scenario;
};
TArray<FVector> CrowdPositions(int32 Count)
{
    // A hex lattice provides actual 60-unit center spacing, greater than the
    // ordinary Shade's diameter. Larger populations occupy larger footprints.
    TArray<FVector> Candidates;
    for(int32 Row=-20;Row<=20;++Row)for(int32 Col=-20;Col<=20;++Col)
    {
        FVector P(60.f*(Col+.5f*(Row&1)),51.961524f*Row,0.f);
        if(P.SizeSquared2D()>=FMath::Square(75.f))Candidates.Add(P);
    }
    Candidates.Sort([](const FVector& A,const FVector& B)
    {const double DA=A.SizeSquared2D(),DB=B.SizeSquared2D();return DA==DB?(A.X==B.X?A.Y<B.Y:A.X<B.X):DA<DB;});
    Candidates.SetNum(Count);for(auto& P:Candidates)P+=Origin;return Candidates;
}
TArray<FVector> FixturePositions(const FCase& C)
{
    if(!C.Focused)return CrowdPositions(C.Count);
    TArray<FVector> Result;
    for(int32 I=0;I<C.Count;++I)
    {
        if(C.Count==1)Result.Add(Origin+Aim*220.f);
        else if(C.Scenario==TEXT("approach64"))Result.Add(Origin+Aim*(650.f+(I/8)*60.f)+Side*((I%8)-3.5f)*60.f);
        else Result.Add(Origin+Aim*(175.f+(I/4)*80.f)+Side*((I%4)-1.5f)*80.f);
    }
    return Result;
}
const TArray<FString>& CsvFields()
{
    static const TArray<FString> Fields={TEXT("case_id"),TEXT("parent"),TEXT("evolution"),TEXT("branch"),TEXT("specialization"),TEXT("scenario"),TEXT("seed"),TEXT("status"),TEXT("error"),
        TEXT("warmup_seconds"),TEXT("measured_seconds"),TEXT("target_count"),TEXT("target_hp"),TEXT("damage"),TEXT("damage_per_second"),TEXT("overkill"),TEXT("resolved_damage"),
        TEXT("rounding_difference"),TEXT("rounding_absolute_difference"),TEXT("kills"),TEXT("unique_victims"),TEXT("hits"),TEXT("dot_damage"),TEXT("driver_damage"),TEXT("driver_kills"),
        TEXT("auxiliary_damage"),TEXT("primary_volleys"),TEXT("hero_damage_events"),TEXT("runtime_casts"),TEXT("runtime_hits"),TEXT("evolved_summon_attacks"),TEXT("peak_projectiles"),
        TEXT("peak_summons"),TEXT("peak_live_enemies"),TEXT("peak_actors"),TEXT("spawned_enemies"),TEXT("min_live_enemies"),TEXT("wall_seconds"),TEXT("simulation_cpu_ms"),
        TEXT("resolved_damage_per_second"),TEXT("rounding_relative_difference"),TEXT("rounding_absolute_relative_difference"),TEXT("quantization_warning"),TEXT("budget"),
        TEXT("mean_damage_per_focal_contact"),TEXT("mean_resolved_per_focal_contact"),TEXT("damage_per_committed_evolution_cast"),TEXT("controlled_target_seconds"),TEXT("live_target_seconds"),TEXT("build_json")};
    return Fields;
}
bool AppendCase(const FString& Folder,const TSharedPtr<FJsonObject>& Row)
{
    TArray<FString> Values;
    for(const auto& Key:CsvFields())
    {
        if(Key==TEXT("build_json")){Values.Add(Cell(Serialize(Row->GetObjectField(TEXT("build")))));continue;}
        const auto V=Row->TryGetField(Key);Values.Add(Cell(V.IsValid()?(V->Type==EJson::String?V->AsString():V->Type==EJson::Number?FString::Printf(TEXT("%.12g"),V->AsNumber()):V->Type==EJson::Boolean?(V->AsBool()?TEXT("true"):TEXT("false")):TEXT("")):TEXT("")));
    }
    return Save(Folder/TEXT("Cases")/(Row->GetStringField(TEXT("case_id"))+TEXT(".json")),Row)&&
        FFileHelper::SaveStringToFile(Serialize(Row)+TEXT("\n"),*(Folder/TEXT("Results.jsonl")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append)&&
        FFileHelper::SaveStringToFile(FString::Join(Values,TEXT(","))+TEXT("\n"),*(Folder/TEXT("Results.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEvolutionMaxDamageAuditTest,"ProjectRogue.Evolutions.MaxDamageAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEvolutionMaxDamageAuditTest::RunTest(const FString& Parameters)
{
    using namespace RogueEvolutionMaxDamage;
    const FOptions Options;
    if(!TestTrue(TEXT("Valid bounded audit options"),Options.Valid()))return false;
    FString CatalogError;TSharedPtr<FJsonObject> Catalog;
    if(!TestTrue(TEXT("Evolution and upgrade catalog preflight"),RogueEvolutionMaxAudit::ValidateCatalog(CatalogError,&Catalog)))
    {AddError(CatalogError);return false;}
    IFileManager::Get().MakeDirectory(*(Options.Output/TEXT("Cases")),true);
    if(IFileManager::Get().FileExists(*(Options.Output/TEXT("Results.jsonl"))))
    {AddError(TEXT("Refusing to overwrite an existing audit output. Choose a new RogueMaxAuditOutput."));return false;}
    if(Catalog.IsValid())Save(Options.Output/TEXT("Catalog.json"),Catalog);
    const int32 WarmupSteps=FMath::RoundToInt(Options.Warmup*60.f),MeasureSteps=FMath::RoundToInt(Options.Seconds*60.f);
    if(!TestTrue(TEXT("Measured window contains at least one full simulation frame"),MeasureSteps>0))return false;
    TArray<FName> Parents;for(const auto& E:RoguePowerAscension::GetDefinitions())Parents.AddUnique(E.ParentId);
    TArray<FCase> Cases;
    for(FName Parent:Parents)for(bool Breadth:{false,true})for(const FString Scenario:{TEXT("durable100"),TEXT("durable250"),TEXT("durable500"),TEXT("mortal250"),
        TEXT("single"),TEXT("small8"),TEXT("movingelite"),TEXT("movingboss"),TEXT("approach64")})for(int32 Branch=0;Branch<3;++Branch)
    {
        FCase C;C.Parent=Parent;C.Breadth=Breadth;C.Branch=Branch;C.Scenario=Scenario;
        C.Focused=Scenario==TEXT("single")||Scenario==TEXT("small8")||Scenario==TEXT("movingelite")||Scenario==TEXT("movingboss")||Scenario==TEXT("approach64");
        if(C.Focused&&Options.Scenario.IsEmpty())continue; // The historical default remains exactly 696 cases.
        C.Mortal=Scenario==TEXT("mortal250")||(C.Focused&&Scenario!=TEXT("single"));
        C.Count=Scenario==TEXT("durable100")?100:Scenario==TEXT("durable500")?500:Scenario==TEXT("single")||Scenario==TEXT("movingelite")||Scenario==TEXT("movingboss")?1:Scenario==TEXT("small8")?8:Scenario==TEXT("approach64")?64:250;
        C.Kind=Scenario==TEXT("movingelite")?ARogueEnemy::SpearCommanderKind:Scenario==TEXT("movingboss")?ARogueEnemy::TalosKind:ARogueEnemy::DuneHopliteKind;
        if(!Options.ReportedBuild.IsEmpty())C.Kind=Scenario==TEXT("movingelite")?ARogueEnemy::OathbreakerCaptainKind:
            Scenario==TEXT("movingboss")?ARogueEnemy::AeacusKind:ARogueEnemy::OathboundHopliteKind;
        if(Branch)C.Evolution=RoguePowerAscension::ForParent(Parent)[Branch-1]->Id;
        const FString BranchName=Branch?C.Evolution.ToString().RightChop(C.Evolution.ToString().Find(TEXT("."),ESearchCase::CaseSensitive,ESearchDir::FromEnd)+1):TEXT("Base");
        C.Id=Parent.ToString()+TEXT(".")+BranchName+TEXT(".")+(Breadth?TEXT("Breadth"):TEXT("Potency"))+TEXT(".")+Scenario;
        if(Options.Budget!=TEXT("max"))C.Id+=TEXT(".")+Options.Budget;
        if(!Selected(Options.Parents,Parent.ToString())||!Selected(Options.Scenario,Scenario)||!Selected(Options.Spec,Breadth?TEXT("Breadth"):TEXT("Potency"))||
            !Selected(Options.Branch,FString::FromInt(Branch))||(!Options.Case.IsEmpty()&&!C.Id.Contains(Options.Case)))continue;
        Cases.Add(C);
    }
    const int32 EligibleCases=Cases.Num();if(Cases.Num()>Options.Limit)Cases.SetNum(Options.Limit);
    if(!TestTrue(TEXT("Audit filter selects at least one case"),!Cases.IsEmpty()))return false;
    auto Method=MakeShared<FJsonObject>();
    Method->SetStringField(TEXT("test"),TEXT("ProjectRogue.Evolutions.MaxDamageAudit"));
    Method->SetBoolField(TEXT("legacy_power_balance"),RoguePassageBalance::LegacyPowers());
    Method->SetBoolField(TEXT("legacy_enemy_health"),RoguePassageBalance::LegacyHealth());
    Method->SetStringField(TEXT("reported_build_fixture"),Options.ReportedBuild);
    Method->SetStringField(TEXT("zero_focal_policy"),TEXT("Focused and reported-loadout fixtures retain zero focal damage as coverage/competition evidence, with zero_focal_damage=true. Surrounding neutral crowd fixtures still require focal damage. A zero does not establish that an ability is broken, or support a percentage reduction with zero baseline."));
    Method->SetNumberField(TEXT("full_matrix_cases"),696);Method->SetNumberField(TEXT("eligible_cases"),EligibleCases);Method->SetNumberField(TEXT("selected_cases"),Cases.Num());
    Method->SetNumberField(TEXT("seed"),Options.Seed);Method->SetNumberField(TEXT("simulation_hz"),60);
    Method->SetNumberField(TEXT("warmup_seconds"),WarmupSteps/60.);Method->SetNumberField(TEXT("measured_seconds"),MeasureSteps/60.);
    Method->SetNumberField(TEXT("case_timeout_seconds"),Options.Timeout);Method->SetBoolField(TEXT("full_mode"),Options.Full);
    Method->SetNumberField(TEXT("combat_effects_scale"),0.);Method->SetBoolField(TEXT("damage_numbers"),false);
    auto Filters=MakeShared<FJsonObject>();Filters->SetStringField(TEXT("parents"),Options.Parents);Filters->SetStringField(TEXT("scenarios"),Options.Scenario);
    Filters->SetStringField(TEXT("specializations"),Options.Spec);Filters->SetStringField(TEXT("branches"),Options.Branch);Filters->SetStringField(TEXT("case_substring"),Options.Case);
    Filters->SetStringField(TEXT("budget"),Options.Budget);
    Method->SetObjectField(TEXT("filters"),Filters);
    Method->SetStringField(TEXT("geometry"),TEXT("Stationary ordinary Dune Hoplites on a nearest-first hex lattice with 60-unit spacing and a 75-unit central opening. Larger crowds occupy larger radii. No shields; authored resistances retained, including 18% physical resistance. Arena actors are destroyed/unregistered before real Spark collection, and every anchor plus its radial/diametric path must pass production terrain-clear checks. No terrain or enemy attacks. Hero follows the same 170-unit forward sine path in every build; normal basic attack aiming rotates once per 10 seconds."));
    Method->SetStringField(TEXT("durable"),TEXT("1,000,000 HP restored after each 60 Hz frame, without resetting statuses or attacks. Any lethal hit fails the case. Actual floating-point HP loss is the primary measurement; resolved damage and signed/absolute quantization difference are also recorded. No execute/low-Life realism claim."));
    Method->SetStringField(TEXT("mortal"),TEXT("250 ordinary Dune Hoplites with production Ashen Dunes health at 18 minutes of a 20-minute run, default difficulty. Initialize receives the production scale 1+(1080/1200*900)/650; authored base HP, stage durability and map ordinary-health multiplier remain live. Per-row enemy_profile records and checks every factor. Spawn health stays fixed at this reference time for paired comparisons. Dead slots are replenished every 0.5 simulated seconds after real death callbacks; no resurrection, target-identity reuse or synchronous spawning inside hit callbacks. Replenishment can constrain kill throughput; minimum live population is reported."));
    Method->SetStringField(TEXT("driver"),TEXT("Actual Hero::Tick, unequipped spear windup/release, projectiles, primary-hit/critical and volley callbacks. Neutral-character stats plus actual legal purchased upgrades remain intact across RefreshStats, including War Cry and Quick Hands. Per-row driver snapshot records resulting damage, critical chance and interval; observed volleys and critical contacts record actual opportunities. Hero receives a real 1-damage event every second, starting at full ordinary Life; no damage, maximum-Life, critical or cadence override. Basic/prerequisite damage is separate from focal source damage."));
    Method->SetStringField(TEXT("kill_driver"),TEXT("For Funeral Rites and Soul Harvest, once per second a separate short-lived ordinary warrior, Audit.KillDriver, attacks one auxiliary 1-HP prey via real summon combat. Prey and driver damage are excluded from focal crowd damage. Production Die callbacks may start Funeral Rites or grant kill-count souls. No direct Souls grant and no synthetic OnEnemyKilled callback. Real crowd deaths, timed soul income and owned prerequisite summons remain active."));
    Method->SetStringField(TEXT("isolation"),TEXT("Fresh transient profile/world for every case; no gear or talents. Art-preview flag disables loot/XP/quest progression and cosmetic Bird Swarm flock, while real enemy damage/death/proc paths continue. Manual 60 Hz simulation; simulation_cpu_ms is elapsed wall time spent in the serial simulation loop, not a hardware CPU counter or renderer-performance measurement. No combat attack/event cap; timeout checked between frames, external process watchdog required for a non-returning frame."));
    Method->SetStringField(TEXT("accounting"),TEXT("Observer records resolved hits before death/destruction. Source fields include all targets; headline focal damage excludes auxiliary driver prey and unrelated sources. Delivery tags overlap and must not be summed. Secondary bleed shares split damage; last-hit kill belongs to primary source unless its share is zero. Warmup damage is excluded; live attacks/statuses survive into the measured window."));
    Method->SetStringField(TEXT("build_scope"),TEXT("Maximum-investment eligibility fixtures at fixed run level 20 for equal level-scaled damage. Purchases use legal prerequisites/rarity/ownership transactions; purchase receipts are not earned XP, and these complete investment sets are not claimed to be attainable by level 20 in a normal run."));
    Method->SetStringField(TEXT("bounded_builds"),TEXT("Opt-in early/mid/late tiers spend exactly 3/8/16 LevelUp purchases at Common/Rare/Unique ceilings and run levels 8/12/20. Independent prerequisite and focal scroll acquisitions are listed separately. Their unused level-up allowance is not filled with free support. Selected mastery specialization costs one purchase after parent rank 2; remaining tracks are round-robin with focal tracks first. No draft-probability or guaranteed-run-attainability claim."));
    Method->SetStringField(TEXT("focused_fixtures"),TEXT("Opt-in single: durable ordinary target 220 units ahead. small8: two rows of four mortal ordinary targets at 80-unit spacing. movingelite/movingboss: production Spear Commander/Talos, authored health/resistances/status rules with deterministic 70/45 deg/s orbit at 220 units and actual slow applied. Talos explicitly starts in phase 3 with its required phase pattern marked completed, to permit measurable death with attacks suppressed; no exposed-core bonus is supplied. approach64: 8x8 mortal ordinary cluster starts 650 units ahead, translates toward a 150-unit-front lattice at 120 units/s and responds to actual slow. Hero is stationary and aims at closest live fixture target. Enemy attacks are suppressed, no actual boss pattern or survival claim. Natural deaths replace each 0.5 seconds. Focused ordinary reference progress is 3/9/15/18 minutes for early/mid/late/max; Talos is always its final-encounter 20-minute profile. Per-victim rows retain damage, overkill, support, contacts and real life duration at death; warmup-born victims include their warmup age."));
    Method->SetStringField(TEXT("cast_metrics"),TEXT("Evolution runtime committed-cast counters exist only for runtime-routed powers. Damage divided by their measured commits is a steady-window throughput ratio, not individually attributed cast damage; warmup attacks can overlap. Base/formation cast counts are not fabricated. All powers report mean damage per recorded focal contact; continuous DOT contacts can occur each frame. Controlled target-seconds count an actual slow or root; slow-weighted target-seconds integrate movement reduction."));
    if(!Options.ReportedBuild.IsEmpty())
    {
        Method->SetStringField(TEXT("build_scope"),TEXT("Reported Keiana final-state reconstruction: run level151, character50, reported gear/talents/58 owned entries and seven Lunar Volley purchases. Real legal purchases at reported final rarity; historical purchase order, hidden gear fractions and chosen Evolutions are unknown. Each focal base/branch is measured separately, other reported powers stay active and their damage is supporting damage."));
        Method->SetStringField(TEXT("isolation"),TEXT("Detached transient profile and fresh world per case; gear and talents reconstructed from the provided 0.25.1 report. No saved player profile changes. No branch-choice or exact-run replay claim. Same 60Hz real damage paths and timing as neutral fixtures."));
        Method->SetStringField(TEXT("focused_fixtures"),TEXT("Same spatial fixtures as neutral audit, using ChapterIII Oathbound Hoplites and Oathbreaker Captain at27:30 or Aeacus at30:00. Moving boss phase3 pattern gate is precompleted solely to allow measurable death; enemy attacks suppressed. Mortality is production Life, durable targets fixed at1million. These are damage/coverage measurements, not boss survival or live pacing tests."));
    }
    Save(Options.Output/TEXT("Method.json"),Method);
    FFileHelper::SaveStringToFile(FString::Join(CsvFields(),TEXT(","))+TEXT("\n"),*(Options.Output/TEXT("Results.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    TArray<TSharedPtr<FJsonValue>> Rows;int32 Completed=0,Failures=0;
    const auto Progress=[&](const FString& Status,const FString& Current)
    {
        auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("status"),Status);J->SetStringField(TEXT("current_case"),Current);
        J->SetNumberField(TEXT("completed"),Completed);J->SetNumberField(TEXT("failed"),Failures);J->SetNumberField(TEXT("expected"),Cases.Num());
        J->SetStringField(TEXT("updated_utc"),FDateTime::UtcNow().ToIso8601());return Save(Options.Output/TEXT("Progress.json"),J);
    };
    for(const FCase& C:Cases)
    {
        Progress(TEXT("running"),C.Id);AddInfo(TEXT("Max damage audit starting: ")+C.Id);
        const double CaseStarted=FPlatformTime::Seconds();
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("case_id"),C.Id);Row->SetStringField(TEXT("parent"),C.Parent.ToString());
        Row->SetStringField(TEXT("evolution"),C.Branch?C.Evolution.ToString():TEXT("Base"));Row->SetNumberField(TEXT("branch"),C.Branch);
        Row->SetStringField(TEXT("specialization"),C.Breadth?TEXT("Breadth"):TEXT("Potency"));Row->SetStringField(TEXT("scenario"),C.Scenario);
        Row->SetStringField(TEXT("budget"),Options.Budget);Row->SetBoolField(TEXT("focused_fixture"),C.Focused);
        Row->SetNumberField(TEXT("seed"),Options.Seed);Row->SetNumberField(TEXT("target_count"),C.Count);Row->SetNumberField(TEXT("target_hp"),C.Mortal?0.f:DurableLife);
        Row->SetObjectField(TEXT("build"),MakeShared<FJsonObject>());
        FString Status=TEXT("passed"),Error;FStats Stats;
        int32 MeasuredSteps=0,FinishedWarmup=0,Spawned=0,PeakProjectiles=0,PeakSummons=0,PeakEnemies=0,PeakActors=0,MinEnemies=C.Count;
        int32 InitialVolleys=0,FinalVolleys=0,InitialCasts=0,FinalCasts=0,InitialHits=0,FinalHits=0,HeroDamageEvents=0;
        int64 SummonAttacks=0;double SimulationCpu=0,RunReportDamage=0;int32 MeasuredKills=0;
        {
            FWorld W;
            if(!W.Initialize()){Status=TEXT("setup_failed");Error=TEXT("Unable to initialize isolated world/profile.");}
            else
            {
                auto* M=W.Mode;auto* D=M->Divinity.Get();auto* Hero=W.Hero;
                D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
                M->BoonChoices.Reset();M->BoonChoiceRarities.Reset();M->Level=Options.Budget==TEXT("early")?8:Options.Budget==TEXT("mid")?12:20;M->RunTime=480.f;M->RunRandom.Initialize(Options.Seed);
                M->RunSeed=Options.Seed;
                M->Phase=ERoguePhase::Playing;M->bInSanctuary=false;M->bRunOverviewOpen=false;M->bVictoryPending=false;
                Hero->ResetForRun();Hero->SetActorLocation(Origin);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,Origin+Aim*1000.f);
                if(M->PowerScrolls)M->PowerScrolls->StartRun();
                RogueEvolutionMaxAudit::FBuildResult Build;
                if(!(Options.ReportedBuild.IsEmpty()?RogueEvolutionMaxAudit::Build(M,C.Parent,C.Breadth,Build,Options.Budget):
                    RogueReportedBuildAudit::Build(M,C.Parent,Build,Options.ReportedBuild)))
                {Status=TEXT("build_failed");Error=Build.Error;}
                if(Build.Manifest.IsValid())Row->SetObjectField(TEXT("build"),Build.Manifest);
                if(Status==TEXT("passed")&&C.Branch&&!RogueEvolutionMaxAudit::Ascend(M,C.Evolution,Error))Status=TEXT("evolution_failed");
                if(Status==TEXT("passed"))
                {
                    TArray<ARogueArena*> Arenas;for(TActorIterator<ARogueArena> It(W.World);It;++It)Arenas.Add(*It);
                    for(auto* Arena:Arenas)Arena->Destroy();W.Arena=nullptr;
                    Hero->SetActorLocation(Origin);Hero->RefreshStats();
                    Hero->Health=Hero->Stats.MaxHealth;
                    const FRogueStats DriverStats=Hero->GetCombatStats();auto Driver=MakeShared<FJsonObject>();
                    Driver->SetStringField(TEXT("weapon_source"),URogueRunReport::WeaponSource(Hero->GetActiveWeapon()).ToString());
                    Driver->SetNumberField(TEXT("attack_damage_before_critical"),DriverStats.Damage);Driver->SetNumberField(TEXT("critical_chance"),DriverStats.CritChance);
                    Driver->SetNumberField(TEXT("critical_multiplier"),DriverStats.CritMultiplier);Driver->SetNumberField(TEXT("attack_interval"),DriverStats.AttackInterval);
                    Driver->SetNumberField(TEXT("hero_max_health"),Hero->Stats.MaxHealth);Row->SetObjectField(TEXT("driver"),Driver);
                    M->RunRandom.Initialize(Options.Seed);M->Kills=0;
                    M->ActiveMapId=Options.ReportedBuild.IsEmpty()?TEXT("AshenDunes"):TEXT("MourningCauseway");M->RunDuration=RogueMaps::Duration(M->ActiveMapId);M->RunDifficulty=FRogueDifficultyEffects();M->EnemyHealthMultiplier=1.f;
                    const float FixtureRunTime=C.Kind==ARogueEnemy::TalosKind||C.Kind==ARogueEnemy::AeacusKind?M->RunDuration:!Options.ReportedBuild.IsEmpty()?1650.f:!C.Focused?ReferenceRunTime:Options.Budget==TEXT("early")?180.f:Options.Budget==TEXT("mid")?540.f:Options.Budget==TEXT("late")?900.f:ReferenceRunTime;
                    const float ReferenceProgress=FixtureRunTime/M->RunDuration,EnemyScale=(1.f+ReferenceProgress*900.f/650.f)*(M->IsMourningCauseway()?RogueCausewaySchedule::Health(FixtureRunTime):1.f);
                    const auto& EnemySpec=M->EnemyArchetypes[C.Kind];
                    const float StageDurability=RogueEncounterDirector::DurabilityForStage(C.Kind,ReferenceProgress);
                    const float MapHealth=C.Kind==ARogueEnemy::DuneHopliteKind?RogueMaps::OrdinaryHealth(ReferenceProgress):1.f;
                    const float PassageHealth=RoguePassageBalance::HealthGrowth(M->ActiveMapId,ReferenceProgress);
                    // Match Initialize's float grouping: health growth modifies
                    // difficulty first, with the ordinary-map factor applied last.
                    // At boss-sized Life, reassociation alone exceeds the .01 check.
                    const float MortalLife=FMath::Max(1.f,EnemySpec.BaseHealth*(EnemyScale*PassageHealth)*StageDurability)*MapHealth;
                    Row->SetNumberField(TEXT("target_hp"),C.Mortal?MortalLife:DurableLife);
                    auto EnemyProfile=MakeShared<FJsonObject>();EnemyProfile->SetStringField(TEXT("map"),M->ActiveMapId.ToString());
                    EnemyProfile->SetStringField(TEXT("kind"),C.Kind==ARogueEnemy::AeacusKind?TEXT("Aeacus"):C.Kind==ARogueEnemy::OathbreakerCaptainKind?TEXT("OathbreakerCaptain"):C.Kind==ARogueEnemy::OathboundHopliteKind?TEXT("OathboundHoplite"):C.Kind==ARogueEnemy::TalosKind?TEXT("Talos"):C.Kind==ARogueEnemy::SpearCommanderKind?TEXT("SpearCommander"):TEXT("DuneHoplite"));EnemyProfile->SetNumberField(TEXT("reference_run_seconds"),FixtureRunTime);
                    EnemyProfile->SetNumberField(TEXT("run_duration"),M->RunDuration);EnemyProfile->SetNumberField(TEXT("base_hp"),EnemySpec.BaseHealth);
                    EnemyProfile->SetNumberField(TEXT("difficulty_scale"),EnemyScale);EnemyProfile->SetNumberField(TEXT("stage_durability"),StageDurability);
                    EnemyProfile->SetNumberField(TEXT("map_health_multiplier"),MapHealth);EnemyProfile->SetNumberField(TEXT("production_hp"),MortalLife);
                    EnemyProfile->SetNumberField(TEXT("passage_health_multiplier"),PassageHealth);
                    EnemyProfile->SetNumberField(TEXT("physical_resistance"),EnemySpec.PhysicalResistance);Row->SetObjectField(TEXT("enemy_profile"),EnemyProfile);
                    if(M->RunReport)M->RunReport->BeginRun(M);
                    const auto Anchors=FixturePositions(C);TArray<TWeakObjectPtr<ARogueEnemy>> Targets;Targets.SetNum(C.Count);
                    TMap<FObjectKey,double> SpawnTimes;TMap<FObjectKey,int32> SpawnIds;double CurrentTime=0.;
                    TArray<float> MotionAges;MotionAges.Init(0.f,C.Count);
                    double CrowdRadius=0.;for(const FVector& Anchor:Anchors)CrowdRadius=FMath::Max(CrowdRadius,FVector::Dist2D(Origin,Anchor));
                    Row->SetNumberField(TEXT("crowd_radius"),CrowdRadius);Row->SetNumberField(TEXT("minimum_spawn_spacing"),C.Count==1?0.:C.Scenario==TEXT("small8")?80.:60.);
                    bool GeometryClear=true;
                    for(const FVector& Anchor:Anchors)
                        GeometryClear&=ARogueArena::IsPositionClear(Anchor,28.f,M)&&ARogueArena::ResolveMovement(Origin,Anchor,28.f,M).Equals(Anchor,.01f)&&
                            ARogueArena::ResolveMovement(Origin*2.-Anchor,Anchor,28.f,M).Equals(Anchor,.01f)&&ARogueArena::IsWaterPathClear(Origin,Anchor,28.f,M);
                    Row->SetBoolField(TEXT("geometry_clear"),GeometryClear);
                    if(!GeometryClear){Status=TEXT("geometry_failed");Error=TEXT("One or more crowd anchors or radial/diametric paths are terrain-blocked.");}
                    TSet<FObjectKey> Auxiliary;
                    TArray<TWeakObjectPtr<ARogueSummon>> DriverSummons;
                    TMap<FObjectKey,int32> LastSummonAttacks;
                    const auto Spawn=[&](const FVector& P,float Life,bool Aux)
                    {
                        auto* E=W.World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);if(!E)return E;
                        const float PreviousTime=M->RunTime;M->RunTime=FixtureRunTime;
                        E->Initialize(Aux?0:C.Kind,Aux?1.f:EnemyScale);M->RunTime=PreviousTime;
                        if(!Aux&&!FMath::IsNearlyEqual(E->MaxHealth,MortalLife,.01f))
                        {Status=TEXT("enemy_profile_failed");Error=FString::Printf(TEXT("Production Initialize Life %.9f differs from documented Life %.9f."),E->MaxHealth,MortalLife);}
                        E->Health=E->MaxHealth=Life;E->Shield=E->MaxShield=0.f;
                        if(!Aux&&C.Kind==ARogueEnemy::TalosKind){E->DunesPhase=3;E->bDunesPhasePatternComplete=true;E->DunesRecoveryRemaining=0.f;E->DunesPattern=0;}
                        if(!Aux&&C.Kind==ARogueEnemy::AeacusKind){E->CausewayPhase=3;E->bCausewayPhaseComplete=true;E->CausewayRecoveryRemaining=0.f;E->CausewayPattern=0;}
                        E->MoveSpeed=E->ContactDamage=0.f;E->AttackCountdown=E->ContactCountdown=E->CloseMeleeCooldownRemaining=100000.f;E->SetActorTickEnabled(false);
                        M->Enemies.AddUnique(E);++Spawned;SpawnTimes.Add(FObjectKey(E),CurrentTime);SpawnIds.Add(FObjectKey(E),Spawned);
                        if(Aux)Auxiliary.Add(FObjectKey(E));return E;
                    };
                    for(int32 I=0;I<C.Count;++I)Targets[I]=Spawn(Anchors[I],C.Mortal?MortalLife:DurableLife,false);
                    bool Measuring=false;int32 InitialKills=0;PeakEnemies=C.Count;
                    FObserverScope ObserverScope;
                    RogueEvolutionDamageAudit::Observer=[&](const RogueEvolutionDamageAudit::FEvent& E)
                    {if(Measuring)Stats.Observe(E,C.Parent,Auxiliary.Contains(FObjectKey(E.Enemy)),CurrentTime-WarmupSteps/60.,CurrentTime-SpawnTimes.FindRef(FObjectKey(E.Enemy)),SpawnIds.FindRef(FObjectKey(E.Enemy)));};
                    const double SimulationStarted=FPlatformTime::Seconds();
                    for(int32 Step=0;Step<WarmupSteps+MeasureSteps;++Step)
                    {
                        if(Status!=TEXT("passed"))break;
                        if(FPlatformTime::Seconds()-CaseStarted>Options.Timeout){Status=TEXT("timeout");Error=TEXT("Per-case wall limit reached between simulation frames.");break;}
                        // bInTick is a bitfield, so an ordinary TGuardValue cannot bind it.
                        // Production separation reuses its index within this manual frame.
                        FManualFrame Frame(W.World);M->InvalidateEnemySeparation();
                        if(Step==WarmupSteps)
                        {
                            Measuring=true;InitialVolleys=Hero->GetReleasedPrimaryAttackCount();
                            InitialCasts=D->GetAscensionRuntime().GetCommittedCastCount();InitialHits=D->GetAscensionRuntime().GetDeliveredHitCount();
                            Stats=FStats();Stats.RecordVictims=C.Focused;HeroDamageEvents=0;SummonAttacks=0;MinEnemies=C.Count;
                            InitialKills=M->Kills;if(M->RunReport)M->RunReport->BeginRun(M);
                        }
                        const float Time=(Step+1)*Dt;CurrentTime=Time;M->RunTime=FixtureRunTime+Time;
                        Hero->SetActorLocation(C.Focused?Origin:ARogueArena::ResolveMovement(Hero->GetActorLocation(),Origin+Aim*(FMath::Sin(Time)*170.f),24.f,M));
                        FVector AimPoint=Hero->GetActorLocation()+Aim.RotateAngleAxis(Time*36.f,FVector::UpVector)*1000.f;
                        if(C.Focused)
                        {
                            double Nearest=MAX_dbl;AimPoint=Origin+Aim*1000.f;
                            for(int32 I=0;I<Targets.Num();++I)if(auto* E=Targets[I].Get())if(!E->bDead&&!E->IsActorBeingDestroyed())
                            {
                                const float Slow=FMath::Clamp(E->GetMovementSlow(),0.f,1.f);MotionAges[I]+=Dt*(1.f-Slow);
                                if(C.Scenario==TEXT("movingelite")||C.Scenario==TEXT("movingboss"))
                                    E->SetActorLocation(Origin+Aim.RotateAngleAxis(MotionAges[I]*(C.Scenario==TEXT("movingboss")?45.f:70.f),FVector::UpVector)*220.f);
                                else if(C.Scenario==TEXT("approach64"))
                                {
                                    const FVector Destination=Anchors[I]-Aim*500.f;
                                    const FVector Delta=Destination-E->GetActorLocation();
                                    E->SetActorLocation(E->GetActorLocation()+Delta.GetClampedToMaxSize(120.f*Dt*(1.f-Slow)));
                                }
                                if(Measuring){Stats.LiveTargetSeconds+=Dt;Stats.SlowWeightedTargetSeconds+=Dt*Slow;if(Slow>0.f)Stats.ControlledTargetSeconds+=Dt;}
                                const double Distance=FVector::DistSquared2D(Hero->GetActorLocation(),E->GetActorLocation());
                                if(Distance<Nearest){Nearest=Distance;AimPoint=E->GetActorLocation();}
                            }
                        }
                        Hero->SetManualAim(true,AimPoint);
                        if(Step%60==0)
                        {
                            const float Before=Hero->Health;Hero->ReceiveDamage(1.f,TEXT("Audit.IncomingDriver"));
                            if(Measuring&&Hero->Health<Before)++HeroDamageEvents;
                            if(C.Parent==TEXT("FuneralRites")||C.Parent==TEXT("SoulHarvest"))
                            {
                                const FVector DriverPosition=Hero->GetActorLocation()+Aim*110.f;
                                Spawn(DriverPosition+Aim*5.f,1.f,true);
                                auto* Ally=W.World->SpawnActor<ARogueSummon>(DriverPosition,FRotator::ZeroRotator);
                                if(Ally)
                                {
                                    FRogueSummonRequest Request;Request.SourceId=TEXT("Audit.KillDriver");Request.Kind=ERogueSummonKind::SkeletonWarrior;
                                    Request.Damage=25.f;Request.MaxHealth=100.f;Request.Duration=1.5f;Request.AttackInterval=.5f;Request.AttackRange=100.f;
                                    Ally->Activate(Request,M,0);DriverSummons.Add(Ally);
                                }
                            }
                        }
                        Hero->Tick(Dt);D->Tick(Dt);
                        if(M->Summons)M->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
                        TArray<TWeakObjectPtr<ARogueSummon>> Allies;
                        for(TActorIterator<ARogueSummon> It(W.World);It;++It)if(!It->IsActorBeingDestroyed())Allies.Add(*It);
                        int32 ActiveAllies=0;
                        for(auto Weak:Allies)if(auto* Ally=Weak.Get())
                        {
                            Ally->Tick(Dt);if(Ally->IsActive())++ActiveAllies;
                            const FObjectKey Key(Ally);const int32 Count=Ally->GetAscensionAttackCount();int32& Previous=LastSummonAttacks.FindOrAdd(Key);
                            if(Measuring)SummonAttacks+=FMath::Max(0,Count-Previous);Previous=Count;
                        }
                        PeakSummons=FMath::Max(PeakSummons,ActiveAllies);
                        TArray<TWeakObjectPtr<ARogueProjectile>> Shots;
                        for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(!It->IsActorBeingDestroyed()&&!It->IsHostileProjectile())Shots.Add(*It);
                        PeakProjectiles=FMath::Max(PeakProjectiles,Shots.Num());
                        for(auto Shot:Shots)if(Shot.IsValid()&&!Shot->IsActorBeingDestroyed())Shot->Tick(Dt);
                        TArray<TWeakObjectPtr<ARogueEnemy>> TickEnemies;
                        for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&!E->IsActorBeingDestroyed())TickEnemies.Add(E);
                        for(auto Weak:TickEnemies)if(auto* E=Weak.Get())
                        {
                            E->AttackCountdown=E->ContactCountdown=E->CloseMeleeCooldownRemaining=100000.f;E->Tick(Dt);
                        }
                        int32 Live=0;
                        for(int32 I=0;I<Targets.Num();++I)
                        {
                            auto* E=Targets[I].Get();
                            if(E&&!E->bDead&&!E->IsActorBeingDestroyed())
                            {
                                ++Live;if(!C.Focused||C.Scenario==TEXT("single")||C.Scenario==TEXT("small8"))E->SetActorLocation(Anchors[I]);if(!C.Mortal)E->Health=E->MaxHealth;
                            }
                            else if(!C.Mortal){Status=TEXT("durable_lethal");Error=TEXT("Durable target died; no hidden immortality or damage cap was applied.");}
                        }
                        MinEnemies=FMath::Min(MinEnemies,Live);PeakEnemies=FMath::Max(PeakEnemies,Live);
                        if(C.Mortal&&(Step+1)%30==0)
                            for(int32 I=0;I<Targets.Num();++I)
                                if(!Targets[I].IsValid()||Targets[I]->bDead||Targets[I]->IsActorBeingDestroyed())
                                {Targets[I]=Spawn(Anchors[I],MortalLife,false);MotionAges[I]=0.f;}
                        M->Enemies.RemoveAll([](const TObjectPtr<ARogueEnemy>& E){return !IsValid(E)||E->IsActorBeingDestroyed();});
                        // Dead bodies remain in the registry until their normal death tick destroys
                        // them; observer totals retain their damage after the actors disappear.
                        DriverSummons.RemoveAll([](const TWeakObjectPtr<ARogueSummon>& S)
                        {if(!S.IsValid())return true;if(S->IsAvailable()){S->Destroy();return true;}return false;});
                        if(auto* V=ARogueVFXSystem::Get(M,false))V->Tick(Dt);
                        if(Step%60==0)
                        {
                            int32 Actors=0;for(TActorIterator<AActor> It(W.World);It;++It)if(!It->IsActorBeingDestroyed())++Actors;
                            PeakActors=FMath::Max(PeakActors,Actors);
                        }
                        if(Measuring)++MeasuredSteps;else ++FinishedWarmup;
                        if(Stats.NonFinite){Status=TEXT("nonfinite");Error=TEXT("Non-finite damage event.");}
                        if(M->Phase!=ERoguePhase::Playing||Hero->Health<=0.f){Status=TEXT("phase_changed");Error=TEXT("Combat unexpectedly left Playing or the driver hero died.");}
                        if(Status!=TEXT("passed"))break;
                    }
                    SimulationCpu=(FPlatformTime::Seconds()-SimulationStarted)*1000.;
                    FinalVolleys=Hero->GetReleasedPrimaryAttackCount();FinalCasts=D->GetAscensionRuntime().GetCommittedCastCount();FinalHits=D->GetAscensionRuntime().GetDeliveredHitCount();
                    if(Measuring)
                    {
                        MeasuredKills=M->Kills-InitialKills;
                        RunReportDamage=M->RunReport?M->RunReport->GetSummary().TotalDamage:0.;
                        double SourceDamage=0;int64 SourceKills=0;
                        for(const auto& Pair:Stats.Sources){SourceDamage+=Pair.Value.Damage;SourceKills+=Pair.Value.Kills;}
                        const double Partition=Stats.Damage+Stats.DriverDamage+Stats.AuxiliaryDamage;
                        const double Tolerance=FMath::Max(.01,RunReportDamage*1.e-7);
                        if(Status==TEXT("passed")&&(FMath::Abs(Partition-SourceDamage)>Tolerance||FMath::Abs(SourceDamage-RunReportDamage)>Tolerance||SourceKills!=MeasuredKills))
                        {Status=TEXT("ledger_mismatch");Error=FString::Printf(TEXT("Observer/source/report disagreement: partitions %.9f sources %.9f report %.9f, source kills %lld real kills %d."),Partition,SourceDamage,RunReportDamage,SourceKills,MeasuredKills);}
                    }
                    // Focused targets can fall outside an orbit's contact band, and a
                    // reported loadout can kill them with another power first. A zero
                    // is useful coverage/competition evidence in those fixtures. The
                    // original surrounding-crowd fixtures still require focal damage.
                    if(Status==TEXT("passed")&&Stats.Damage<=0.&&Options.ReportedBuild.IsEmpty()&&!C.Focused)
                    {Status=TEXT("zero_damage");Error=TEXT("No focal damage reached the main crowd during the measured window.");}
                }
            }
        }
        Row->SetStringField(TEXT("status"),Status);Row->SetStringField(TEXT("error"),Error);
        Row->SetBoolField(TEXT("zero_focal_damage"),Stats.Damage<=0.);
        Row->SetNumberField(TEXT("warmup_seconds"),FinishedWarmup/60.);Row->SetNumberField(TEXT("measured_seconds"),MeasuredSteps/60.);
        Row->SetNumberField(TEXT("damage"),Stats.Damage);Row->SetNumberField(TEXT("damage_per_second"),MeasuredSteps?Stats.Damage/(MeasuredSteps/60.):0.);
        Row->SetNumberField(TEXT("resolved_damage"),Stats.Resolved);Row->SetNumberField(TEXT("overkill"),Stats.Overkill);
        Row->SetNumberField(TEXT("resolved_damage_per_second"),MeasuredSteps?Stats.Resolved/(MeasuredSteps/60.):0.);
        Row->SetNumberField(TEXT("rounding_difference"),Stats.Rounding);Row->SetNumberField(TEXT("rounding_absolute_difference"),Stats.AbsoluteRounding);
        const double RoundingDenominator=FMath::Max(1.e-9,Stats.Resolved);
        Row->SetNumberField(TEXT("rounding_relative_difference"),Stats.Rounding/RoundingDenominator);
        Row->SetNumberField(TEXT("rounding_absolute_relative_difference"),Stats.AbsoluteRounding/RoundingDenominator);
        Row->SetBoolField(TEXT("quantization_warning"),Stats.AbsoluteRounding/RoundingDenominator>.01);
        Row->SetNumberField(TEXT("kills"),double(Stats.Kills));Row->SetNumberField(TEXT("unique_victims"),Stats.Victims.Num());Row->SetNumberField(TEXT("hits"),double(Stats.Hits));
        Row->SetNumberField(TEXT("dot_damage"),Stats.DotDamage);Row->SetNumberField(TEXT("driver_damage"),Stats.DriverDamage);Row->SetNumberField(TEXT("driver_kills"),double(Stats.DriverKills));
        Row->SetNumberField(TEXT("auxiliary_damage"),Stats.AuxiliaryDamage);Row->SetNumberField(TEXT("auxiliary_kills"),double(Stats.AuxiliaryKills));
        Row->SetNumberField(TEXT("run_report_damage"),RunReportDamage);Row->SetNumberField(TEXT("real_kills"),MeasuredKills);
        Row->SetNumberField(TEXT("critical_weapon_contacts"),double(Stats.CriticalWeaponHits));
        Row->SetNumberField(TEXT("primary_volleys"),FMath::Max(0,FinalVolleys-InitialVolleys));Row->SetNumberField(TEXT("hero_damage_events"),HeroDamageEvents);
        Row->SetNumberField(TEXT("runtime_casts"),FMath::Max(0,FinalCasts-InitialCasts));Row->SetNumberField(TEXT("runtime_hits"),FMath::Max(0,FinalHits-InitialHits));
        Row->SetNumberField(TEXT("mean_damage_per_focal_contact"),Stats.Hits?Stats.Damage/Stats.Hits:0.);
        Row->SetNumberField(TEXT("mean_resolved_per_focal_contact"),Stats.Hits?Stats.Resolved/Stats.Hits:0.);
        if(FinalCasts>InitialCasts)Row->SetNumberField(TEXT("damage_per_committed_evolution_cast"),Stats.Damage/(FinalCasts-InitialCasts));
        else Row->SetField(TEXT("damage_per_committed_evolution_cast"),MakeShared<FJsonValueNull>());
        Row->SetNumberField(TEXT("controlled_target_seconds"),Stats.ControlledTargetSeconds);Row->SetNumberField(TEXT("slow_weighted_target_seconds"),Stats.SlowWeightedTargetSeconds);
        Row->SetNumberField(TEXT("live_target_seconds"),Stats.LiveTargetSeconds);Row->SetArrayField(TEXT("victim_damage"),Stats.VictimJson());
        Row->SetNumberField(TEXT("evolved_summon_attacks"),double(SummonAttacks));Row->SetNumberField(TEXT("peak_projectiles"),PeakProjectiles);Row->SetNumberField(TEXT("peak_summons"),PeakSummons);
        Row->SetNumberField(TEXT("peak_live_enemies"),PeakEnemies);Row->SetNumberField(TEXT("peak_actors"),PeakActors);Row->SetNumberField(TEXT("spawned_enemies"),Spawned);
        Row->SetNumberField(TEXT("min_live_enemies"),MinEnemies);Row->SetNumberField(TEXT("wall_seconds"),FPlatformTime::Seconds()-CaseStarted);Row->SetNumberField(TEXT("simulation_cpu_ms"),SimulationCpu);
        Row->SetArrayField(TEXT("sources"),Stats.SourceJson(C.Parent));Row->SetObjectField(TEXT("delivery_damage"),NumberMap(Stats.ByDelivery));Row->SetObjectField(TEXT("damage_by_type"),NumberMap(Stats.ByType));
        if(!AppendCase(Options.Output,Row)){AddError(TEXT("Unable to flush completed case to disk: ")+C.Id);return false;}
        Rows.Add(MakeShared<FJsonValueObject>(Row));++Completed;
        if(Status!=TEXT("passed")){++Failures;AddError(C.Id+TEXT(": ")+Status+TEXT(" - ")+Error);}
        else AddInfo(FString::Printf(TEXT("Max damage audit completed: %s %.2f damage/s"),*C.Id,MeasuredSteps?Stats.Damage/(MeasuredSteps/60.):0.));
        Progress(TEXT("running"),TEXT(""));
        CollectGarbage(RF_NoFlags);
    }
    auto Report=MakeShared<FJsonObject>();Report->SetObjectField(TEXT("method"),Method);Report->SetArrayField(TEXT("cases"),Rows);
    Report->SetNumberField(TEXT("completed"),Completed);Report->SetNumberField(TEXT("failed"),Failures);Report->SetNumberField(TEXT("expected"),Cases.Num());
    Report->SetBoolField(TEXT("complete"),Completed==Cases.Num());Report->SetBoolField(TEXT("full_matrix_complete"),Options.Budget==TEXT("max")&&Completed==696&&Failures==0&&!Cases.ContainsByPredicate([](const FCase& C){return C.Focused;}));
    Save(Options.Output/TEXT("Report.json"),Report);Progress(Failures?TEXT("complete_with_failures"):TEXT("complete"),TEXT(""));
    AddInfo(TEXT("Max-investment audit outputs: ")+Options.Output);return Failures==0&&Completed==Cases.Num();
}
#endif
