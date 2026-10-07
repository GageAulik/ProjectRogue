#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueRunReport.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueAudio.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformApplicationMisc.h"

namespace RogueResults
{
    const FLinearColor Ivory(.93f,.86f,.73f,1),Muted(.55f,.58f,.55f,1),Gold(.83f,.58f,.25f,1),Teal(.23f,.69f,.61f,1),Red(.86f,.34f,.30f,1);
    FString Clock(float Time) { const int32 S=FMath::Max(0,FMath::FloorToInt(Time)); return FString::Printf(TEXT("%02d:%02d"),S/60,S%60); }
    FString Number(double Value) { return FText::AsNumber(FMath::RoundToInt64(Value)).ToString(); }
    struct FRow { FString Title,Detail; FLinearColor Color=Ivory; };
}

void ARogueHUD::HandleResultsClick(const FString& Id)
{
    ARogueGameMode* Game=Mode(); if(!Game) return;
    if(Id.StartsWith(TEXT("ResultsTab"))) { ResultsTab=FMath::Clamp(FCString::Atoi(*Id.Mid(10)),0,2);ResultsPage=0; }
    else if(Id==TEXT("ResultsPrev")) ResultsPage=FMath::Max(0,ResultsPage-1);
    else if(Id==TEXT("ResultsNext")) ++ResultsPage;
    else if(Id==TEXT("CopyRunReport") && Game->RunReport && Game->RunReport->IsFinished())
    {
        FPlatformApplicationMisc::ClipboardCopy(*Game->RunReport->BuildReportText()); bReportCopied=true;
    }
    else if(Id==TEXT("Return")) { bPauseSettings=false;Game->ReturnToPreparation(); }
    else return;
    FRogueAudio::Play(this,TEXT("Menu"));
}

void ARogueHUD::DrawResults(ARogueGameMode* Game)
{
    using namespace RogueResults;
    DrawRect(FLinearColor(.005f,.012f,.018f,.94f),0,0,Canvas->SizeX,Canvas->SizeY);
    Panel(142,34,1156,832,true);
    if(!Game->RunReport || !Game->RunReport->IsFinished())
    {
        Label(TEXT("Your chronicle is being recorded"),720,180,28,Ivory,1000,true,60,true);
        Button(TEXT("Return"),TEXT("RETURN TO SANCTUARY [ENTER]"),452,760,536,54,true,true); return;
    }
    const FRogueRunSummary& Run=Game->RunReport->GetSummary();
    if(ResultsRunId!=Run.RunId) { ResultsRunId=Run.RunId;ResultsTab=ResultsPage=0;bReportCopied=false; }
    CharacterPortrait(Run.CharacterId,171,64,63,80);
    Label(Run.bVictory?TEXT("THE GUARDIAN HAS FALLEN"):Run.bAbandoned?TEXT("THE DESCENT ENDS"):TEXT("YOUR CHRONICLE CONTINUES"),254,64,12,Gold,970,false,25,true);
    Label(Run.CharacterName+TEXT("  /  ")+Run.Outcome,254,99,27,Ivory,970,false,51,true);
    const FString Values[]={Clock(Run.Duration),FString::FromInt(Run.Level),Number(Run.Kills),Number(Run.Obols),Number(Run.Loot.Num())};
    const TCHAR* Names[]={TEXT("SURVIVED"),TEXT("RUN LEVEL"),TEXT("ENEMIES SLAIN"),TEXT("OBOLS EARNED"),TEXT("GEAR FOUND")};
    for(int32 I=0;I<5;++I)
    {
        const float X=278+I*220.f;
        Label(Values[I],X,161,23,I==3?Gold:Ivory,190,true,38,true);
        Label(Names[I],X,207,11,Muted,190,true,25,true);
    }
    const TCHAR* Tabs[]={TEXT("OVERVIEW"),TEXT("DAMAGE"),TEXT("FINAL BUILD")};
    for(int32 I=0;I<3;++I) Button(FName(*FString::Printf(TEXT("ResultsTab%d"),I)),Tabs[I],178+I*355.f,247,338,43,true,ResultsTab==I);
    const float X=183,W=1074;
    int32 PageCount=1;
    if(ResultsTab==0)
    {
        const FString Cause=Run.bVictory?TEXT("You defeated the Stygian Warden."):Run.bAbandoned?TEXT("You chose to return with your rewards."):TEXT("Final blow: ")+Run.CauseOfDeath;
        Label(Cause,X,305,17,Run.bVictory?Teal:Run.bAbandoned?Ivory:Red,W,false,31);
        Label(TEXT("Character XP earned: ")+Number(Run.CharacterExperienceEarned),X,343,12,Gold,W,false,22);
        Label(TEXT("RECENT DAMAGE RECEIVED"),X,369,12,Gold,493,false,28,true);
        Label(TEXT("COLLECTED EQUIPMENT"),749,369,12,Gold,508,false,28,true);
        const int32 PerPage=4;
        PageCount=FMath::Max(1,FMath::DivideAndRoundUp(Run.Loot.Num(),PerPage));
        ResultsPage=FMath::Clamp(ResultsPage,0,PageCount-1);
        if(Run.RecentHits.IsEmpty()) Label(Run.DamageTaken>0?TEXT("No damage received in the last 10 seconds."):TEXT("No damage received this descent."),X,414,17,Muted,495,false,66);
        for(int32 I=0;I<FMath::Min(4,Run.RecentHits.Num());++I)
        {
            const auto& Hit=Run.RecentHits[Run.RecentHits.Num()-1-I];const float Y=416+I*65.f;
            Label(Hit.Name,X,Y,16,Hit.bFatal?Red:Ivory,490,false,28);
            Label(Clock(Hit.Time)+TEXT("  /  ")+Number(Hit.Damage)+TEXT(" health")+(Hit.bFatal?TEXT("  /  fatal"):TEXT("")),X,Y+31,13,Muted,490,false,26);
        }
        if(Run.Loot.IsEmpty()) Label(TEXT("No equipment collected this descent."),749,414,17,Muted,508,false,66);
        for(int32 I=ResultsPage*PerPage;I<FMath::Min((ResultsPage+1)*PerPage,Run.Loot.Num());++I)
        {
            const FRogueItem& Item=Run.Loot[I];const float Y=416+(I%PerPage)*65.f;
            Label(Item.Name,749,Y,16,URogueProgression::RarityColor(Item.Rarity),508,false,30);
            Label(URogueProgression::RarityName(Item.Rarity)+TEXT("  /  ")+URogueProgression::SlotName(Item.Slot),749,Y+32,13,Muted,508,false,26);
        }
    }
    else if(ResultsTab==1)
    {
        Label(TEXT("DAMAGE DEALT  ")+Number(Run.TotalDamage),X,311,19,Ivory,660,false,38,true);
        Label(TEXT("Damage taken: ")+Number(Run.DamageTaken),1100,316,15,Muted,310,true,30);
        Label(TEXT("Actual enemy health removed, after resistance. Summons and damage over time retain their source."),X,359,15,Muted,W,false,48);
        constexpr int32 PerPage=5;PageCount=FMath::Max(1,FMath::DivideAndRoundUp(Run.Damage.Num(),PerPage));
        ResultsPage=FMath::Clamp(ResultsPage,0,PageCount-1);
        if(Run.Damage.IsEmpty()) Label(TEXT("No damage dealt this descent."),X,428,20,Muted,W,false,45);
        for(int32 I=ResultsPage*PerPage;I<FMath::Min((ResultsPage+1)*PerPage,Run.Damage.Num());++I)
        {
            const auto& Entry=Run.Damage[I];const float Y=420+(I%PerPage)*51.f;
            const float Share=Run.TotalDamage>0?Entry.Damage/Run.TotalDamage:0;
            const FLinearColor Color=Entry.Category==ERogueDamageCategory::Summon?FLinearColor(.65f,.48f,.86f):Entry.Category==ERogueDamageCategory::Power?Teal:Gold;
            Label(Entry.Name,X,Y,16,Ivory,451,false,28);
            Label(URogueRunReport::CategoryName(Entry.Category),650,Y,13,Muted,200,false,27);
            Label(Number(Entry.Damage)+FString::Printf(TEXT("  /  %.0f%%"),Share*100),1116,Y,15,Color,277,true,28);
            Bar(X,Y+33,W,5,Share,Color);
        }
    }
    else
    {
        TArray<FRow> Rows;
        int32 PowerCount=0,PassiveCount=0,UpgradeCount=0;
        for(const auto& Power:Run.Powers)
        {
            const auto Category=URogueDivinity::GetCategory(Power.Id);
            if(Category==ERoguePowerCategory::Power)++PowerCount;
            else if(Category==ERoguePowerCategory::Passive)++PassiveCount;
            else ++UpgradeCount;
        }
        for(const auto& Gear:Run.Equipment) Rows.Add({Gear.SlotName+TEXT("  /  ")+Gear.Item.Name,Gear.Description,URogueProgression::RarityColor(Gear.Item.Rarity)});
        for(const auto& Power:Run.Powers) Rows.Add({URogueDivinity::GetCategoryName(Power.Id)+TEXT("  /  ")+Power.Name,
            URogueProgression::RarityName(Power.Rarity)+FString::Printf(TEXT("  /  Rank %d of %d\n"),Power.Rank,Power.MaxRank)+Power.Description,URogueProgression::RarityColor(Power.Rarity)});
        for(const auto& Talent:Run.Talents) Rows.Add({FString(Talent.bKeystone?TEXT("KEYSTONE  /  "):TEXT("TALENT  /  "))+Talent.Name,
            FString::Printf(TEXT("Rank %d of %d\n"),Talent.Rank,Talent.MaxRank)+Talent.Description,Talent.bKeystone?Gold:Ivory});
        TArray<TArray<FRow>> Pages;Pages.AddDefaulted();float Used=0;
        const float BodyLine=MeasureLineHeight(15),TitleHeight=MeasureLineHeight(17,true);
        auto BodyLines=[&](const FString& Text)
        {
            TArray<FString> Paragraphs;Text.ParseIntoArray(Paragraphs,TEXT("\n"),false);int32 Count=0;
            for(const FString& Paragraph:Paragraphs)
            {
                TArray<FString> Words;Paragraph.ParseIntoArrayWS(Words);FString Current;++Count;
                for(const FString& Word:Words) { const FString Trial=Current.IsEmpty()?Word:Current+TEXT(" ")+Word;
                    if(!Current.IsEmpty()&&MeasureLabel(Trial,15)>W-6) { ++Count;Current=Word; } else Current=Trial; }
            }
            return FMath::Max(1,Count);
        };
        for(const FRow& Row:Rows)
        {
            const float H=TitleHeight+10+BodyLines(Row.Detail)*BodyLine+22;
            if(Used+H>344&&!Pages.Last().IsEmpty()) { Pages.AddDefaulted();Used=0; }
            Pages.Last().Add(Row);Used+=H;
        }
        PageCount=Pages.Num();ResultsPage=FMath::Clamp(ResultsPage,0,PageCount-1);
        Label(FString::Printf(TEXT("%d equipped  /  %d powers  /  %d passives  /  %d upgrades  /  %d talents"),Run.Equipment.Num(),PowerCount,PassiveCount,UpgradeCount,Run.Talents.Num()),X,311,16,Muted,W,false,33);
        if(Rows.IsEmpty()) Label(TEXT("No build recorded for this descent."),X,388,20,Muted,W,false,45);
        float Y=364;
        for(const FRow& Row:Pages[ResultsPage])
        {
            const float BodyHeight=FMath::Min(BodyLines(Row.Detail)*BodyLine+2,706-Y-TitleHeight-10);
            Label(Row.Title,X,Y,17,Row.Color,W,false,TitleHeight+2,true);Y+=TitleHeight+10;
            Y+=Label(Row.Detail,X,Y,15,Ivory,W,false,BodyHeight)+22;
        }
    }
    ResultsPage=FMath::Clamp(ResultsPage,0,PageCount-1);
    Button(TEXT("ResultsPrev"),TEXT("PREVIOUS"),183,712,183,39,ResultsPage>0);
    Label(FString::Printf(TEXT("%d / %d"),ResultsPage+1,PageCount),720,717,15,Muted,350,true,29);
    Button(TEXT("ResultsNext"),TEXT("NEXT"),1074,712,183,39,ResultsPage+1<PageCount);
    const auto* Instance=GetGameInstance();
    const auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    if(Telemetry) Label(Telemetry->GetStatusText(),720,751,11,Muted,1065,true,22);
    Button(TEXT("CopyRunReport"),bReportCopied?TEXT("REPORT COPIED"):TEXT("COPY PLAYTEST REPORT"),183,773,446,47,true,false);
    Button(TEXT("Return"),TEXT("RETURN TO SANCTUARY [ENTER]"),651,773,606,47,true,true);
    const bool bSaveFailed=Profile()&&!Profile()->LastSaveSucceeded;
    Label(bSaveFailed?TEXT("Rewards retained this session. The latest disk save failed."):Run.Version+FString::Printf(TEXT("  /  Seed %d  /  Rewards retained"),Run.Seed),720,833,11,bSaveFailed?Red:Muted,1065,true,23);
}
