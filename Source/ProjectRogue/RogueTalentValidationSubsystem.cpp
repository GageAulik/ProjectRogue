#include "RogueTalentValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHUD.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueTalentTestHelpers.h"
#include "RogueTalentLinks.h"
#include "RogueSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "CoreGlobals.h"
#include "UnrealClient.h"

namespace RogueTalentValidation
{
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
    FName Box(int32 Index){return FName(*FString::Printf(TEXT("Talent%d"),Index));}
    FString Json(FString S){S.ReplaceInline(TEXT("\\"),TEXT("\\\\"));S.ReplaceInline(TEXT("\""),TEXT("\\\""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));return TEXT("\"")+S+TEXT("\"");}
}
bool URogueTalentValidationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FParse::Param(FCommandLine::Get(),TEXT("RogueTalentAudit"))&&FParse::Param(FCommandLine::Get(),TEXT("unattended"));}
bool URogueTalentValidationSubsystem::DoesSupportWorldType(EWorldType::Type T) const{return T==EWorldType::Game;}
void URogueTalentValidationSubsystem::Check(bool Passed,const FString& Name)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Name);if(!Passed)++Failures;UE_LOG(LogTemp,Display,TEXT("ROGUE TALENT AUDIT %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Name);}
bool URogueTalentValidationSubsystem::Shot(const FString& Name)
{
    if(Shots.Contains(Name))return Elapsed>=ShotHoldUntil;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))if(auto* H=Cast<ARogueHUD>(PC->GetHUD())) Check(H->GetTextOverflowCount()==0,TEXT("Bounded readable text: ")+Name);
    Shots.Add(Name);ShotHoldUntil=Elapsed+.2f;
    FScreenshotRequest::RequestScreenshot(OutputFolder/Name,false,false,false,FIntRect(),true);return false;
}
void URogueTalentValidationSubsystem::ProtectPlayerFiles()
{
    for(const TCHAR* Relative:{TEXT("SaveGames/ProjectRogue_Profile_01.sav"),TEXT("SaveGames/ProjectRogue_Profile_02.sav"),TEXT("Config/Windows/GameUserSettings.ini"),TEXT("Config/WindowsEditor/GameUserSettings.ini")})
    {
        const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Relative);
        if(!IFileManager::Get().FileExists(*Path)){AbsentFiles.Add(Path);continue;}
        TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("Read-only profile snapshot"));ProtectedFiles.Add(Path,MoveTemp(Bytes));
    }
}
bool URogueTalentValidationSubsystem::BuyPath(int32 Index)
{
    return RogueTalentFixtures::BuyThroughRank(Profile,Index);
}

void URogueTalentValidationSubsystem::SetupCharacter(ARogueGameMode* G,ARogueHUD* H)
{
    Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
    Profile->Obols=100000;Profile->SelectCharacter(RogueTalentValidation::Characters[Character]);
    Check(Profile->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(50)),TEXT("Run rewards grant character levels"));
    Nodes=Profile->GetActiveTalentIndices();Check(Nodes.Num()==36,TEXT("Unified 36-node character tree"));
    const auto& T=URogueProgression::GetTalents();int32 Bought=0;
    for(int32 I:Nodes)if(T[I].bKeystone&&Bought<4){Check(BuyPath(I),TEXT("Reachable keystone: ")+T[I].Name);++Bought;}
    Check(Profile->GetKeystoneAllocationCount()==4,TEXT("Four keystones coexist within the level point budget"));
    Check(Profile->GetSpentTalentPoints()<=50,TEXT("Build stays within earned points"));
    G->Hero->RefreshStats();G->OpenSanctuaryMenu(2);H->bTalentViewInitialized=false;H->bTalentKeyboardFocus=false;H->PendingTalentPurchase=INDEX_NONE;
    H->SelectedTalent=Nodes[0];H->FitTalentBranch();
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(40,40);
    Pass=Cursor=Substage=0;PreparedFrame=GFrameCounter;
}
void URogueTalentValidationSubsystem::PrepareNode(ARogueHUD* H,int32 Index,bool Fit)
{
    Target=Index;H->bConfirmRespec=false;H->bTalentDragging=false;H->bTalentKeyboardFocus=false;
    if(Fit)H->FitTalentBranch();else{H->SelectedTalent=Index;H->FocusTalent(true);H->TalentZoom=1.35f;H->FocusTalent(false);}
    ExpectedCenter=H->TalentPan+URogueProgression::GetTalents()[Index].GraphPosition*.5*H->TalentZoom;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {const auto Pixel=H->UIOrigin+ExpectedCenter*H->UIScale;PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));}
    PreparedFrame=GFrameCounter;
}
bool URogueTalentValidationSubsystem::Dispatch(ARogueHUD* H,int32 Index,bool Release)
{
    const auto Pixel=H->UIOrigin+ExpectedCenter*H->UIScale;
    const auto* Hit=H->GetHitBoxAtCoordinates(Pixel,true);
    if(!Hit||Hit->GetName()!=RogueTalentValidation::Box(Index))return false;
    const bool Press=H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    if(Release)H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    return Press&&H->SelectedTalent==Index;
}
void URogueTalentValidationSubsystem::ScanNodes(ARogueHUD* H)
{
    if(Cursor>=Nodes.Num())
    {
        Cursor=0;++Pass;Substage=0;
        if(Pass==2){Stage=3;Substage=0;}return;
    }
    const int32 Index=Nodes[Cursor];const auto& D=URogueProgression::GetTalents()[Index];
    if(Substage==0){PrepareNode(H,Index,Pass==0);Substage=1;return;}
    if(GFrameCounter<=PreparedFrame+1)return;
    const bool CanBuy=Profile->CanBuyTalent(Index);
    const int32 BeforeRank=Profile->GetTalentRank(D.Id),BeforePoints=Profile->GetAvailableTalentPoints(),Bank=Profile->Obols;
    const bool Hit=Dispatch(H,Index);
    Check(Hit&&Profile->GetTalentRank(D.Id)==BeforeRank+(CanBuy?1:0)&&Profile->GetAvailableTalentPoints()==BeforePoints-(CanBuy?1:0)&&Bank==Profile->Obols,
        FString::Printf(TEXT("Native click %s / zoom %.2f adds exactly one legal rank without obol cost"),*D.Id.ToString(),H->TalentZoom));
    Check(!H->GetHitBoxWithName(TEXT("LearnTalent")),TEXT("No separate Learn button"));
    Check(H->GetTextOverflowCount()==0,TEXT("Hover description and rank badge fit: ")+D.Name);
    ++CenterCases;CoveredNodes.Add(Index);++Cursor;Substage=0;
}
void URogueTalentValidationSubsystem::GuardChecks(ARogueGameMode* G,ARogueHUD* H)
{
    const FString Prefix=RogueTalentValidation::Characters[Character].ToString();
    const auto& T=URogueProgression::GetTalents();
    switch(Substage)
    {
    case 0:
    {
        const int32 Cost=Profile->GetRespecCost(),Bank=Profile->Obols;const int64 XP=Profile->GetCharacterExperience();
        H->HandleTalentClick(TEXT("ReviewRespec"),Profile,false);H->HandleTalentClick(TEXT("ConfirmRespec"),Profile,false);
        Check(Profile->GetSpentTalentPoints()==0&&Profile->Obols==Bank-Cost&&Profile->GetCharacterExperience()==XP,Prefix+TEXT(" paid reset returns all points and preserves level"));
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
        Profile->Obols=100000;Profile->SelectCharacter(RogueTalentValidation::Characters[Character]);
        Profile->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(12));
        for(int32 N=0;N<6;++N)for(int32 I:Nodes)if(Profile->CanBuyTalent(I)){Profile->BuyTalent(I);break;}
        Check(Profile->GetAvailableTalentPoints()==6&&Profile->GetEarnedTalentPoints()==12,Prefix+TEXT(" 6 available of 12 earned"));
        H->FitTalentBranch();H->bTalentKeyboardFocus=false;
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(40,40);
        PreparedFrame=GFrameCounter;++Substage;break;
    }
    case 1:
        if(GFrameCounter<=PreparedFrame+1||!Shot(Prefix+TEXT("-SixOfTwelve.png")))return;
        Target=Nodes.FindByPredicate([&](int32 I){return Profile->CanBuyTalent(I);})?*Nodes.FindByPredicate([&](int32 I){return Profile->CanBuyTalent(I);}):INDEX_NONE;
        if(Target==INDEX_NONE){Check(false,TEXT("Available guard fixture exists"));Substage=9;break;}
        PrepareNode(H,Target,true);++Substage;break;
    case 2:
    {
        if(GFrameCounter<=PreparedFrame+1)return;
        GuardRank=Profile->GetTalentRank(T[Target].Id);GuardPoints=Profile->GetAvailableTalentPoints();
        Check(Dispatch(H,Target,false)&&Profile->GetTalentRank(T[Target].Id)==GuardRank,Prefix+TEXT(" mouse press alone cannot buy a rank"));
        H->bTalentDragging=true;H->NotifyHitBoxRelease(RogueTalentValidation::Box(Target));H->bTalentDragging=false;
        Check(Profile->GetTalentRank(T[Target].Id)==GuardRank,Prefix+TEXT(" dragged click cannot buy a rank"));
        Dispatch(H,Target,false);H->NotifyHitBoxRelease(TEXT("NoTarget"));
        Check(Profile->GetTalentRank(T[Target].Id)==GuardRank,Prefix+TEXT(" release away from node cannot buy a rank"));
        Dispatch(H,Target,false);H->bKeywordAltDown=true;H->NotifyHitBoxRelease(RogueTalentValidation::Box(Target));H->bKeywordAltDown=false;
        Check(Profile->GetTalentRank(T[Target].Id)==GuardRank,Prefix+TEXT(" Alt inspection cannot allocate points"));
        Check(Dispatch(H,Target)&&Profile->GetTalentRank(T[Target].Id)==GuardRank+1&&Profile->GetAvailableTalentPoints()==GuardPoints-1,Prefix+TEXT(" ordinary release spends one point"));
        H->NotifyHitBoxRelease(RogueTalentValidation::Box(Target));
        Check(Profile->GetTalentRank(T[Target].Id)==GuardRank+1,Prefix+TEXT(" duplicate release cannot spend twice"));
        PreparedFrame=GFrameCounter;++Substage;break;
    }
    case 3:
        if(GFrameCounter<=PreparedFrame+1||!Shot(Prefix+TEXT("-RankTooltip.png")))return;
        G->StartRun();G->ToggleRunOverview();H->RunOverviewTab=2;PrepareNode(H,Target,true);
        GuardRank=Profile->GetTalentRank(T[Target].Id);GuardPoints=Profile->GetAvailableTalentPoints();++Substage;break;
    case 4:
        if(GFrameCounter<=PreparedFrame+1)return;
        Check(Dispatch(H,Target)&&Profile->GetTalentRank(T[Target].Id)==GuardRank&&Profile->GetAvailableTalentPoints()==GuardPoints,Prefix+TEXT(" run inspection cannot allocate points"));
        PreparedFrame=GFrameCounter;++Substage;break;
    case 5:
        if(GFrameCounter<=PreparedFrame+1||!Shot(Prefix+TEXT("-RunInspection.png")))return;
        G->ToggleRunOverview();G->EndRun(false);G->ReturnToPreparation();G->OpenSanctuaryMenu(2);
        PreparedFrame=GFrameCounter;++Substage;break;
    case 6:
    {
        if(GFrameCounter<=PreparedFrame+1)return;
        const FName Previous=Profile->GetActiveCharacterId();
        const auto ClickArrow=[&](FName Name,FVector2D Logical)
        {
            const FVector2D Pixel=H->UIOrigin+Logical*H->UIScale;
            const auto* Hit=H->GetHitBoxAtCoordinates(Pixel,true);
            const bool Correct=Hit&&Hit->GetName()==Name;
            if(Correct){H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);H->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);}
            return Correct;
        };
        Check(ClickArrow(TEXT("TalentsNextHero"),FVector2D(964,116))&&Profile->GetActiveCharacterId()!=Previous,Prefix+TEXT(" compact character arrow selects next character"));
        Check(ClickArrow(TEXT("TalentsPrevHero"),FVector2D(476,116))&&Profile->GetActiveCharacterId()==Previous,Prefix+TEXT(" previous arrow restores character and saved talents"));
        Stage=5;Substage=0;break;
    }
    default:++Character;Stage=Character<4?1:4;Substage=0;break;
    }
}
void URogueTalentValidationSubsystem::ArrowChecks(ARogueGameMode* G,ARogueHUD* H)
{
    const auto& T=URogueProgression::GetTalents();
    const FString Prefix=RogueTalentValidation::Characters[Character].ToString();
    if(Substage==0)
    {
        Profile=URogueProgression::CreateTransientProfile(GetWorld()->GetGameInstance());G->Progression=Profile;
        Profile->SelectCharacter(RogueTalentValidation::Characters[Character]);
        Profile->AwardRun(FGuid::NewGuid(),0,{},URogueProgression::GetExperienceForCharacterLevel(50));
        const auto& Links=RogueTalentLinks::ForCharacter(Profile->GetActiveCharacterId());
        if(Links.IsEmpty()){Check(false,Prefix+TEXT(" has a mandatory arrow to inspect"));++Character;Stage=Character<4?1:4;return;}
        Target=Links[0].Child;ArrowSource=Links[0].Parent;
        Check(RogueTalentFixtures::FundEarlierTiers(Profile,Target,T[ArrowSource].Id),Prefix+TEXT(" arrow fixture funds the tier without its source"));
        Check(Profile->GetTalentRank(T[ArrowSource].Id)==0&&!Profile->CanBuyTalent(Target),Prefix+TEXT(" funded tier still has a blocked mandatory arrow"));
        G->Hero->RefreshStats();G->OpenSanctuaryMenu(2);PrepareNode(H,Target,true);++Substage;return;
    }
    if(GFrameCounter<=PreparedFrame+1)return;
    if(Substage==1)
    {
        if(!Shot(Prefix+TEXT("-ArrowSourceRequired.png")))return;
        GuardPoints=Profile->GetAvailableTalentPoints();
        Check(Dispatch(H,Target)&&Profile->GetTalentRank(T[Target].Id)==0&&Profile->GetAvailableTalentPoints()==GuardPoints,Prefix+TEXT(" rendered blocked-arrow target cannot spend a point"));
        Check(RogueTalentFixtures::BuyThroughRank(Profile,ArrowSource,T[ArrowSource].MaxRank)&&Profile->CanBuyTalent(Target),Prefix+TEXT(" maxing the source changes the arrow target to available"));
        ++ArrowCases;PrepareNode(H,Target,true);++Substage;return;
    }
    if(Substage==2)
    {
        if(!Shot(Prefix+TEXT("-ArrowReady.png")))return;
        GuardPoints=Profile->GetAvailableTalentPoints();
        Check(Dispatch(H,Target)&&Profile->GetTalentRank(T[Target].Id)==1&&Profile->GetAvailableTalentPoints()==GuardPoints-1,Prefix+TEXT(" rendered available-arrow target buys exactly one rank"));
        ++ArrowCases;H->FitTalentBranch();H->TalentZoom=.8f;H->bTalentKeyboardFocus=false;
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->SetMouseLocation(40,40);
        PreparedFrame=GFrameCounter;++Substage;return;
    }
    bool Clear=true,Plaques=true;
    for(int32 I:Nodes)
    {
        const FVector2D Center=H->TalentPan+T[I].GraphPosition*.5*H->TalentZoom;
        const auto* Hit=H->GetHitBoxWithName(RogueTalentValidation::Box(I));
        Plaques&=Hit&&Hit->Contains(H->UIOrigin+(Center+FVector2D(0,35)*H->TalentZoom)*H->UIScale);
        for(int32 J:Nodes)if(T[J].Tier==T[I].Tier+1&&FMath::IsNearlyEqual(T[J].GraphPosition.X,T[I].GraphPosition.X))
        {
            const FVector2D NextTop=H->TalentPan+(T[J].GraphPosition*.5-FVector2D(0,30))*H->TalentZoom+FVector2D(0,.5f);
            Clear&=Hit&&!Hit->Contains(H->UIOrigin+NextTop*H->UIScale);
        }
    }
    Check(Clear,Prefix+TEXT(" minimum-zoom hit regions never intrude into the next row's icons"));
    Check(Plaques,Prefix+TEXT(" minimum-zoom rank plaques remain part of their own clickable nodes"));
    ++Character;Stage=Character<4?1:4;Substage=0;
}
void URogueTalentValidationSubsystem::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& P:ProtectedFiles){TArray<uint8>B;Check(FFileHelper::LoadFileToArray(B,*P.Key)&&B==P.Value,TEXT("Player file preserved: ")+P.Key);}
    for(const auto& P:AbsentFiles)Check(!IFileManager::Get().FileExists(*P),TEXT("No player file created: ")+P);
    Check(CenterCases==288&&CoveredNodes.Num()==144,TEXT("All four trees and 144 nodes covered at two zooms"));
    Check(ArrowCases==8,TEXT("All four layouts have rendered blocked and available mandatory-arrow checks"));
    Check(Profile&&!Profile->IsPersistentProfile(),TEXT("Audit remained in memory"));
    for(const auto& S:Shots)Check(IFileManager::Get().FileSize(*(OutputFolder/S))>1024&&IFileManager::Get().GetTimeStamp(*(OutputFolder/S))>=StartedUtc,TEXT("Fresh screenshot: ")+S);
    FString R=FString::Printf(TEXT("{\"passed\":%d,\"failures\":%d,\"interface_scale\":%.2f,\"center_cases\":%d,\"unique_nodes\":%d,\"method\":\"Rendered native AHUD press/release coordinates. Drag and Alt guards exercised through explicit HUD state; no claim of OS gesture coverage. Transient level fixtures.\",\"checks\":["),Checks.Num()-Failures,Failures,InterfaceScale,CenterCases,CoveredNodes.Num());
    for(int32 I=0;I<Checks.Num();++I){if(I)R+=TEXT(",");R+=RogueTalentValidation::Json(Checks[I]);}R+=TEXT("],\"screenshots\":[");
    for(int32 I=0;I<Shots.Num();++I){if(I)R+=TEXT(",");R+=RogueTalentValidation::Json(Shots[I]);}R+=TEXT("]}");
    const bool Saved=FFileHelper::SaveStringToFile(R,*(OutputFolder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("ROGUE TALENT AUDIT COMPLETE checks=%d failures=%d"),Checks.Num(),Failures);
    FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueTalentValidationSubsystem::Tick(float Dt)
{
    if(bFinished)return;if(WallStart==0)WallStart=FPlatformTime::Seconds();Elapsed+=Dt;
    if(Elapsed>160||FPlatformTime::Seconds()-WallStart>190){Check(false,TEXT("Bounded audit timeout"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;
    if(!G||!G->Hero||!G->Progression||!H)return;
    switch(Stage)
    {
    case 0:
        if(Elapsed<2)return;
        StartedUtc=FDateTime::FromUnixTimestamp(FDateTime::UtcNow().ToUnixTimestamp());OutputFolder=FPaths::ProjectSavedDir()/TEXT("Validation/TalentAudit");
        {FString L;if(FParse::Value(FCommandLine::Get(),TEXT("RogueTalentLabel="),L))OutputFolder/=FPaths::MakeValidFileName(L);}
        IFileManager::Get().MakeDirectory(*OutputFolder,true);ProtectPlayerFiles();
        Check(FApp::IsUnattended()&&!G->Progression->IsPersistentProfile(),TEXT("Isolated unattended boot"));
        PC->SetActorTickEnabled(false);G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);
        FParse::Value(FCommandLine::Get(),TEXT("RogueTalentScale="),InterfaceScale);InterfaceScale=FMath::Clamp(InterfaceScale,1.f,1.35f);
        if(auto* S=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())S->SetInterfaceScale(InterfaceScale);
        Stage=1;break;
    case 1:SetupCharacter(G,H);Stage=2;Substage=-1;break;
    case 2:
        if(Substage==-1)
        {
            if(GFrameCounter<=PreparedFrame+1||!Shot(RogueTalentValidation::Characters[Character].ToString()+TEXT("-FourKeystones.png")))return;
            Check(H->HasImportedFonts()&&FMath::IsNearlyEqual(H->ReadingScale,InterfaceScale),TEXT("Imported fonts at requested text scale"));Substage=0;
        }
        ScanNodes(H);break;
    case 3:GuardChecks(G,H);break;
    case 4:Finish();break;
    case 5:ArrowChecks(G,H);break;
    }
}
