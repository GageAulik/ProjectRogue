#include "RogueRunUpgradeAudit.h"
#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueAudio.h"
#include "RogueProjectile.h"
#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/HUDHitBox.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

bool URogueRunUpgradeAudit::ShouldCreateSubsystem(UObject* Outer) const
{return Super::ShouldCreateSubsystem(Outer)&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueRunUpgradeAudit"));}
void URogueRunUpgradeAudit::Check(bool Passed,const FString& Text)
{Checks.Add(FString(Passed?TEXT("PASS "):TEXT("FAIL "))+Text);Failures+=Passed?0:1;UE_LOG(LogTemp,Display,TEXT("RUN UPGRADE AUDIT %s"),*Checks.Last());}
void URogueRunUpgradeAudit::Advance()
{++Stage;bPrepared=bShot=false;StageStarted=FPlatformTime::Seconds();}
void URogueRunUpgradeAudit::PointAt(ARogueHUD* HUD,FVector2D Position)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);const auto Pixel=HUD->UIOrigin+Position*HUD->UIScale;
    HUD->Pointer=Position;if(PC)PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
}
bool URogueRunUpgradeAudit::Click(ARogueHUD* HUD,FName Id)
{
    const auto* Box=HUD->GetHitBoxWithName(Id);FBox2D Bounds(ForceInit);
    if(Box)for(float Y=0;Y<900;Y+=8)for(float X=0;X<1440;X+=8)
        if(Box->Contains(HUD->UIOrigin+FVector2D(X,Y)*HUD->UIScale))Bounds+=FVector2D(X,Y);
    if(!Bounds.bIsValid){Check(false,TEXT("Rendered control exists: ")+Id.ToString());return false;}
    PointAt(HUD,Bounds.GetCenter());const auto Pixel=HUD->UIOrigin+HUD->Pointer*HUD->UIScale;
    const auto* Hit=HUD->GetHitBoxAtCoordinates(Pixel,true);
    const bool Sent=Hit&&Hit->GetName()==Id&&HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Pressed);
    HUD->UpdateAndDispatchHitBoxClickEvents(Pixel,IE_Released);
    Check(Sent,TEXT("Real rendered click: ")+Id.ToString());return Sent;
}
bool URogueRunUpgradeAudit::Press(FKey Key)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC||!PC->PlayerInput)return false;
    // PlayerTick calls the engine's TickPlayerInput itself. Processing the stack
    // here first would consume the edge before our controller can observe it.
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.f));
    PC->PlayerTick(.016f);const bool Pressed=PC->WasInputKeyJustPressed(Key);
    PC->PlayerInput->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));
    PC->PlayerTick(.016f);
    Check(Pressed,TEXT("Real controller input: ")+Key.ToString());return Pressed;
}
bool URogueRunUpgradeAudit::Capture(ARogueHUD* HUD,const FString& Name)
{
    if(FPlatformTime::Seconds()-StageStarted<.7)return false;
    if(!bShot)
    {
        Check(HUD->GetTextOverflowCount()==0,TEXT("No text overflow: ")+Name);
        Check(!IFileManager::Get().FileExists(*(Folder/Name)),TEXT("Fresh screenshot: ")+Name);
        Shots.Add(Name);FScreenshotRequest::RequestScreenshot(Folder/Name,false,false,false,FIntRect(),true);
        bShot=true;StageStarted=FPlatformTime::Seconds();return false;
    }
    return true;
}
void URogueRunUpgradeAudit::Finish()
{
    if(bFinished)return;bFinished=true;
    for(const auto& Name:Shots)Check(IFileManager::Get().FileSize(*(Folder/Name))>1024,TEXT("Rendered screenshot saved: ")+Name);
    auto Report=MakeShared<FJsonObject>();Report->SetNumberField(TEXT("passed"),Checks.Num()-Failures);Report->SetNumberField(TEXT("failures"),Failures);
    Report->SetNumberField(TEXT("reading_scale"),ReadingScale);
    TArray<TSharedPtr<FJsonValue>> Items;for(const auto& C:Checks)Items.Add(MakeShared<FJsonValueString>(C));Report->SetArrayField(TEXT("checks"),Items);
    Items.Reset();for(const auto& S:Shots)Items.Add(MakeShared<FJsonValueString>(S));Report->SetArrayField(TEXT("screenshots"),Items);
    FString Text;const auto Writer=TJsonWriterFactory<>::Create(&Text);FJsonSerializer::Serialize(Report,Writer);
    const bool Saved=FFileHelper::SaveStringToFile(Text,*(Folder/TEXT("Report.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FRogueAudio::Shutdown(this);FPlatformMisc::RequestExitWithStatus(false,Failures||!Saved?1:0);
}
void URogueRunUpgradeAudit::Tick(float DeltaTime)
{
    if(bFinished)return;const double Now=FPlatformTime::Seconds();if(!Started)Started=Now;
    if(Now-Started>75){Check(false,TEXT("Audit completed within its time bound"));Finish();return;}
    auto* G=GetWorld()->GetAuthGameMode<ARogueGameMode>();auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<ARogueHUD>(PC->GetHUD()):nullptr;auto* S=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>();
    if(!G||!PC||!H||!S||!G->Hero||!G->Divinity||!G->Progression)return;
    if(Stage==0)
    {
        if(Now-Started<4)return;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/RunUpgrade"));
        FString Label;if(FParse::Value(FCommandLine::Get(),TEXT("RogueRunUpgradeLabel="),Label))Folder/=FPaths::MakeValidFileName(Label);
        IFileManager::Get().MakeDirectory(*Folder,true);
        FParse::Value(FCommandLine::Get(),TEXT("RogueRunUpgradeScale="),ReadingScale);ReadingScale=FMath::Clamp(ReadingScale,1.f,1.35f);
        Check(!G->Progression->IsPersistentProfile(),TEXT("Audit cannot touch the human saved profile"));
        if(G->Progression->IsPersistentProfile()){Finish();return;}
        S->SetInterfaceScale(ReadingScale);G->Progression->SelectCharacter(TEXT("Hecate"));G->StartRun();
        G->SetActorTickEnabled(false);G->Hero->SetActorTickEnabled(false);PC->SetActorTickEnabled(false);G->Level=20;
        for(FName Id:{FName(TEXT("Thunderbolt")),FName(TEXT("StaticField")),FName(TEXT("CinderTrail"))})G->BoonRanks[URogueDivinity::FindPower(Id)]=3;
        G->Hero->RefreshStats();Advance();return;
    }
    if(Now-StageStarted<.15)return;
    switch(Stage)
    {
    case 1:
        if(!bPrepared){Press(EKeys::Tab);Check(G->bRunOverviewOpen&&H->GetRunOverviewTab()==0,TEXT("Tab opens the default Powers overview"));bPrepared=true;}
        if(Capture(H,TEXT("01-Overview.png")))Advance();break;
    case 2:
        if(!bPrepared){Click(H,TEXT("OverviewTab2"));bPrepared=true;}
        if(Capture(H,TEXT("02-Talents-Back-And-Return.png"))){Check(H->GetHitBoxWithName(TEXT("OverviewBack"))&&H->GetHitBoxWithName(TEXT("CloseOverview")),TEXT("Talents exposes separate Back and Return to Run controls"));Advance();}break;
    case 3:
        if(!bPrepared){const int32 Charges=G->Hero->GetDodgeCharges();Press(EKeys::SpaceBar);Check(G->Hero->GetDodgeCharges()==Charges,TEXT("Space cannot spend dodge charges while inspecting talents"));Click(H,TEXT("OverviewBack"));Check(G->bRunOverviewOpen&&H->GetRunOverviewTab()==0,TEXT("Back returns to the Powers parent and stays paused"));bPrepared=true;}
        if(Capture(H,TEXT("03-Back-To-Powers.png")))Advance();break;
    case 4:
        if(!bPrepared){Click(H,TEXT("OverviewTab1"));Click(H,TEXT("OverviewTab2"));bPrepared=true;}
        if(Capture(H,TEXT("04-Talents-From-Equipment.png")))Advance();break;
    case 5:
        if(!bPrepared){Press(EKeys::Escape);Check(G->bRunOverviewOpen&&H->GetRunOverviewTab()==1,TEXT("Escape returns to the actual Equipment parent"));bPrepared=true;}
        if(Capture(H,TEXT("05-Escape-To-Equipment.png")))Advance();break;
    case 6:
        if(!bPrepared){Press(EKeys::Tab);Check(!G->bRunOverviewOpen&&G->Phase==ERoguePhase::Playing,TEXT("Tab closes the overview"));Press(EKeys::Tab);Check(H->GetRunOverviewTab()==0,TEXT("Reopening defaults to Powers after Equipment"));bPrepared=true;}
        if(Capture(H,TEXT("06-Fresh-Open-Powers.png")))Advance();break;
    case 7:
        if(!bPrepared){Click(H,TEXT("OverviewTab2"));Press(EKeys::Tab);Check(!G->bRunOverviewOpen,TEXT("Tab directly closes nested talents"));Press(EKeys::Tab);Check(H->GetRunOverviewTab()==0,TEXT("Fresh open also resets nested talents"));Press(EKeys::Escape);Check(!G->bRunOverviewOpen,TEXT("Escape on the root overview resumes the run"));
            G->BoonChoices={URogueDivinity::FindPower(TEXT("PowerEvolution.Thunderbolt.Conduction")),URogueDivinity::FindPower(TEXT("PowerEvolution.StaticField.Echo")),URogueDivinity::FindPower(TEXT("PowerEvolution.CinderTrail.BankedHeat"))};
            G->BoonChoiceRarities.Init(ERogueRarity::Common,3);G->Phase=ERoguePhase::ChoosingBoon;
            for(int32 I:G->BoonChoices)Check(G->Divinity->IsEligibleForChoice(I,ERogueChoiceSource::LevelUp),TEXT("Rendered evolution is eligible for its owned parent"));bPrepared=true;}
        if(Capture(H,TEXT("07-Power-Evolution-Choices.png")))Advance();break;
    case 8:
        if(!bPrepared){Click(H,TEXT("Boon0"));Check(G->Divinity->HasEvolution(TEXT("Thunderbolt"),TEXT("Conduction")),TEXT("The rendered evolution card learns its real effect"));Press(EKeys::Tab);H->OverviewPowerPage=H->ReadingScale>1.15f||H->UIScale<1.f?3:1;bPrepared=true;}
        if(Capture(H,TEXT("08-Owned-Evolution.png")))Advance();break;
    case 9:
        if(!bPrepared){const auto* Bounds=H->BuildHoverRegions.Find(TEXT("Card:PowerEvolution.Thunderbolt.Conduction"));Check(Bounds!=nullptr,TEXT("Owned evolution exposes a tooltip hover region"));if(Bounds)PointAt(H,Bounds->GetCenter());bPrepared=true;}
        if(Capture(H,TEXT("09-Evolution-Tooltip.png"))){Check(H->BuildHoverId==TEXT("Card:PowerEvolution.Thunderbolt.Conduction")&&H->BuildTooltipText.Contains(TEXT("40%")),TEXT("Hovered evolution tooltip shows the real conditional effect"));Advance();}break;
    case 10:
        if(!FParse::Param(FCommandLine::Get(),TEXT("RogueMobilityAudit"))){Finish();break;}
        if(!bPrepared)
        {
            Press(EKeys::Tab);G->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());G->Divinity->Reset();
            G->BoonRanks[URogueDivinity::FindPower(TEXT("MoonScythe"))]=1;G->Hero->RefreshStats();
            G->BoonChoices={URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight")),URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.TwinMoons")),URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.Moonwake"))};
            G->BoonChoiceRarities.Init(ERogueRarity::Common,3);G->Phase=ERoguePhase::ChoosingBoon;
            for(int32 I:G->BoonChoices)Check(G->Divinity->IsEligibleForChoice(I,ERogueChoiceSource::LevelUp),TEXT("Moon upgrade is eligible for its owned parent"));
            Check(G->Hero->GetMaxDodgeCharges()==1,TEXT("Current hero exposes one stored dodge charge"));bPrepared=true;
        }
        if(Capture(H,TEXT("10-Moon-Upgrade-Choices.png")))Advance();break;
    case 11:
        if(!bPrepared)
        {
            Click(H,TEXT("Boon1"));Check(G->Divinity->HasEvolution(TEXT("MoonScythe"),TEXT("TwinMoons")),TEXT("Real card selection learns Twin Moons"));
            Check(G->Divinity->GetAcquiredPowerCount()==1,TEXT("Twin Moons preserves the parent's single power slot"));
            G->BoonChoices={URogueDivinity::FindPower(TEXT("PowerEvolution.MoonScythe.ReturnFlight"))};G->BoonChoiceRarities={ERogueRarity::Common};G->Phase=ERoguePhase::ChoosingBoon;bPrepared=true;
        }
        if(Capture(H,TEXT("11-Return-Flight-Choice.png")))Advance();break;
    case 12:
        if(!bPrepared)
        {
            Click(H,TEXT("Boon0"));Check(G->Divinity->HasEvolution(TEXT("MoonScythe"),TEXT("ReturnFlight")),TEXT("Real card selection combines Return Flight with Twin Moons"));
            for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)It->Destroy();
            const auto Profile=G->Divinity->GetMoonScytheProfile();FVector Direction(0,1,0);bool bClear=false;
            const FVector SearchOrigin=G->Hero->GetActorLocation();
            // Find two complete, real terrain-clear lanes in the run map. The
            // sanctuary courtyard is too narrow for Hecate's area-scaled volley.
            for(int32 Cell=0;Cell<25&&!bClear;++Cell)
            {
                MobilityOrigin=SearchOrigin+FVector((Cell%5-2)*350,(Cell/5-2)*350,0);
                for(int32 Heading=0;Heading<16&&!bClear;++Heading)
                {
                    Direction=FVector(0,1,0).RotateAngleAxis(Heading*22.5f,FVector::UpVector);bClear=true;
                    for(float Angle:{-8.f,8.f})bClear&=ARogueHero::HasClearMeleePath(G,MobilityOrigin,MobilityOrigin+Direction.RotateAngleAxis(Angle,FVector::UpVector)*Profile.TravelRange,Profile.Radius);
                }
            }
            Check(bClear,TEXT("Both visual fixture lanes are clear of terrain"));
            G->Hero->SetActorLocation(MobilityOrigin);G->Hero->SetManualAim(true,MobilityOrigin+Direction*1000);G->Divinity->Tick(0.f);
            for(TActorIterator<ARogueProjectile> It(GetWorld());It;++It)if(!It->IsActorBeingDestroyed()&&It->GetDamageSource()==TEXT("Power.MoonScythe"))
            {It->SetActorTickEnabled(false);MobilityBlades.Add(*It);It->Tick(.60f);}
            Check(MobilityBlades.Num()==2,TEXT("An actual cast launches two simultaneous crescents"));
            for(const auto& Blade:MobilityBlades)if(Blade.IsValid())Check(Blade->SpellSprite->GetComponentQuat().Equals(RogueWorldProjection::BillboardRotation().Quaternion(),.001),TEXT("Drawn-frame blade preserves its approved fixed plane"));
            bPrepared=true;
        }
        if(Capture(H,TEXT("12-Twin-Moons-Outbound.png")))Advance();break;
    case 13:
        if(!bPrepared)
        {
            G->Hero->SetActorLocation(MobilityOrigin+FVector(-160,-90,0));
            const auto Profile=G->Divinity->GetMoonScytheProfile();
            const float OutboundRemainder=FMath::Max(.01f,Profile.TravelRange/Profile.Speed-.60f+.001f);
            for(const auto& Blade:MobilityBlades)if(Blade.IsValid()){Blade->Tick(OutboundRemainder);Blade->Tick(.08f);}
            int32 Live=0;for(const auto& Blade:MobilityBlades)if(Blade.IsValid()&&!Blade->IsActorBeingDestroyed()&&Blade->IsMoonReturning())++Live;
            Check(Live==2,TEXT("Both blades survive outbound expiry and begin their return"));bPrepared=true;
        }
        if(Capture(H,TEXT("13-Twin-Moons-Returning.png")))Advance();break;
    case 14:
        if(!bPrepared)
        {
            for(int32 Frame=0;Frame<180;++Frame)
            {
                G->Hero->SetActorLocation(G->Hero->GetActorLocation()+FVector(-4,0,0));
                for(const auto& Blade:MobilityBlades)if(Blade.IsValid()&&!Blade->IsActorBeingDestroyed())Blade->Tick(1.f/60.f);
            }
            int32 Live=0;for(const auto& Blade:MobilityBlades)if(Blade.IsValid()&&!Blade->IsActorBeingDestroyed())++Live;
            Check(Live==0,TEXT("Both returning blades are caught while the player keeps moving"));
            Check(G->Divinity->GetAcquiredPowerCount()==1,TEXT("The volley and return keep one acquired power"));bPrepared=true;
        }
        if(Capture(H,TEXT("14-Return-Caught.png")))Advance();break;
    default:Finish();break;
    }
}
