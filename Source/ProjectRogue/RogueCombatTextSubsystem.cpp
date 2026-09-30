#include "RogueCombatTextSubsystem.h"
#include "RogueNumberFormatting.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueSettings.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

namespace RogueCombatText
{
    const URogueSettings* Preferences(const UWorld* World)
    {return World&&World->GetGameInstance()?World->GetGameInstance()->GetSubsystem<URogueSettings>():nullptr;}

    // Original 5x7 numerals and punctuation. One filled cell is one screen pixel
    // cluster; no font rasterization, filtered atlas, or antialiased scaling.
    uint8 GlyphRow(TCHAR C,int32 Row)
    {
        static constexpr uint8 Digits[10][7]={
            {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
            {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
            {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
            {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
            {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
        if(C>='0'&&C<='9')return Digits[C-'0'][Row];
        if(C=='.')return Row==6?4:0;
        if(C=='<'){static constexpr uint8 Less[7]={0,2,4,8,4,2,0};return Less[Row];}
        return 0;
    }
    void AppendGlyph(TArray<FIntPoint,TInlineAllocator<256>>& Cells,TCHAR C,int32 X)
    {
        for(int32 Y=0;Y<7;++Y)for(int32 Col=0;Col<5;++Col)
            if(GlyphRow(C,Y)&(1<<(4-Col)))Cells.Add(FIntPoint(X+Col,Y));
    }
    void AppendMarker(TArray<FIntPoint,TInlineAllocator<256>>& Cells,const uint8* Rows,int32 Width,int32 X)
    {for(int32 Y=0;Y<7;++Y)for(int32 Col=0;Col<Width;++Col)if(Rows[Y]&(1<<(Width-1-Col)))Cells.Add(FIntPoint(X+Col,Y));}
    float LabelWidth(const FRogueCombatTextEvent& Event)
    {
        int32 Cells=Event.Kind!=ERogueCombatTextKind::NormalDamage?9:0;
        for(TCHAR C:Event.DisplayText)Cells+=C=='.'?4:6;
        return Cells*2.f+4.f; // Two-pixel cells plus the dark stroke and a gap.
    }
}

bool URogueCombatTextSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{return Type==EWorldType::Game||Type==EWorldType::PIE;}
TStatId URogueCombatTextSubsystem::GetStatId() const
{RETURN_QUICK_DECLARE_CYCLE_STAT(URogueCombatTextSubsystem,STATGROUP_Tickables);}

void URogueCombatTextSubsystem::AddDamage(const UObject* Context,FVector Location,float Amount,bool bCritical,bool bShield,bool bPeriodic)
{
    UWorld* World=GEngine?GEngine->GetWorldFromContextObject(Context,EGetWorldErrorMode::ReturnNull):nullptr;
    if(auto* Text=World?World->GetSubsystem<URogueCombatTextSubsystem>():nullptr)
        Text->Add(Location,Amount,bCritical?ERogueCombatTextKind::CriticalDamage:ERogueCombatTextKind::NormalDamage,bShield,Context,bPeriodic);
}
void URogueCombatTextSubsystem::AddHealing(const UObject* Context,FVector Location,float Amount)
{
    UWorld* World=GEngine?GEngine->GetWorldFromContextObject(Context,EGetWorldErrorMode::ReturnNull):nullptr;
    if(auto* Text=World?World->GetSubsystem<URogueCombatTextSubsystem>():nullptr)
        Text->Add(Location,Amount,ERogueCombatTextKind::Healing,false,Context);
}
bool URogueCombatTextSubsystem::IsVisible(ERogueCombatTextKind Kind,const URogueSettings* Settings)
{
    if(!Settings)return true;
    switch(Kind)
    {
        case ERogueCombatTextKind::CriticalDamage:return Settings->bShowCriticalNumbers;
        case ERogueCombatTextKind::Healing:return Settings->bShowHealingNumbers;
        default:return Settings->bShowDamageNumbers;
    }
}
FString URogueCombatTextSubsystem::FormatAmount(float Amount,ERogueCombatTextKind Kind)
{
    if(!FMath::IsFinite(Amount)||Amount<=0.f)return FString();
    if(Kind!=ERogueCombatTextKind::Healing)return RogueNumberFormatting::Whole(Amount);
    // Keep even very small positive amounts numeric; exact deltas stay in Amount.
    if(Amount<.01f)return TEXT("0.01");
    FString Text=Amount<1.f?FString::Printf(TEXT("%.2f"),Amount):
        Amount<10.f?FString::Printf(TEXT("%.1f"),Amount):FString::Printf(TEXT("%.0f"),Amount);
    if(Text.Contains(TEXT(".")))
    {
        while(Text.EndsWith(TEXT("0")))Text.LeftChopInline(1);
        if(Text.EndsWith(TEXT(".")))Text.LeftChopInline(1);
    }
    return Text;
}
void URogueCombatTextSubsystem::Add(FVector Location,float Amount,ERogueCombatTextKind Kind,bool bShield,const UObject* Source,bool bPeriodic)
{
    // Shield absorption has its own world presentation and never creates a
    // combat-number event. Damage resolution still occurs before this call.
    if(bShield)return;
    if(!FMath::IsFinite(Amount)||Amount<=0.f||Location.ContainsNaN()||!IsVisible(Kind,RogueCombatText::Preferences(GetWorld())))return;
    // Presentation only: status/bleed damage has already resolved and been
    // attributed. One recipient shares a fixed .35s window; incoming ticks
    // never restart its lifetime. Large direct hits, crits and healing stay distinct.
    const bool bAggregate=Kind==ERogueCombatTextKind::NormalDamage&&(bPeriodic||Amount<SmallHitThreshold);
    if(Source&&bAggregate)
        for(auto& Event:Events)if(Event.Source.Get()==Source&&Event.Kind==Kind&&Event.bSmallTick&&Event.Age<AggregationWindow)
        {
            Event.Amount+=Amount;Event.DisplayText=FormatAmount(Event.Amount,Kind);return;
        }
    // Prefer fresh feedback without allowing a mob hit to allocate unbounded UI.
    if(Events.Num()>=MaxEvents)
    {
        int32 OldestNormal=INDEX_NONE;
        for(int32 I=0;I<Events.Num();++I)if(Events[I].Kind==ERogueCombatTextKind::NormalDamage){OldestNormal=I;break;}
        if(OldestNormal==INDEX_NONE&&Kind==ERogueCombatTextKind::NormalDamage)return;
        Events.RemoveAt(OldestNormal==INDEX_NONE?0:OldestNormal,1,EAllowShrinking::No);
    }
    FRogueCombatTextEvent Event;
    Event.Id=++Sequence;
    Event.WorldLocation=Location;Event.Amount=Amount;Event.Kind=Kind;
    Event.bSmallTick=bAggregate;
    Event.Source=Source;
    Event.Lifetime=Kind==ERogueCombatTextKind::CriticalDamage?1.2f:1.05f;
    Event.DisplayText=FormatAmount(Amount,Kind);
    // Prefer the center, then left/right columns. Measure whole labels so a
    // critical hit can skip a crowded cell instead of covering digits.
    float RiseScale=1.f;
    if(const auto* Player=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr)
    {
        int32 W=0,H=0;Player->GetViewportSize(W,H);
        if(W>0&&H>0)
        {
            const float ViewScale=FMath::Min(W/1600.f,H/900.f);
            const int32 Pixel=FMath::Clamp(FMath::RoundToInt(2.f*ViewScale),1,4);
            RiseScale=ViewScale/(Pixel*.5f);
        }
    }
    const float LabelHalfWidth=RogueCombatText::LabelWidth(Event)*.5f;
    static constexpr float Columns[]={0.f,-60.f,60.f};
    for(int32 Slot=0;Slot<MaxEvents*3;++Slot)
    {
        const FVector2D Candidate(Columns[Slot%3],-(Slot/3)*24.f);
        bool bOccupied=false;
        for(const auto& Other:Events)
        {
            if(FVector::DistSquared2D(Other.WorldLocation,Location)>=FMath::Square(90.f))continue;
            const float OtherY=Other.StackOffset.Y-42.f*(Other.Age/Other.Lifetime)*RiseScale;
            if(FMath::Abs(Candidate.Y-OtherY)<20.f&&FMath::Abs(Candidate.X-Other.StackOffset.X)<LabelHalfWidth+RogueCombatText::LabelWidth(Other)*.5f)
            {bOccupied=true;break;}
        }
        if(!bOccupied){Event.StackOffset=Candidate;break;}
    }
    Events.Add(MoveTemp(Event));
}
void URogueCombatTextSubsystem::ApplyWorldOffset(const FVector& Offset)
{if(!Offset.ContainsNaN())for(auto& Event:Events)Event.WorldLocation+=Offset;}
void URogueCombatTextSubsystem::Advance(float DeltaTime,bool bPlaying,const URogueSettings* Settings)
{
    Events.RemoveAll([&](const auto& E){return !IsVisible(E.Kind,Settings);});
    if(!bPlaying||!FMath::IsFinite(DeltaTime)||DeltaTime<=0.f)return;
    for(auto& Event:Events)Event.Age+=DeltaTime;
    Events.RemoveAll([](const auto& E){return E.Age>=E.Lifetime;});
}
void URogueCombatTextSubsystem::Tick(float DeltaTime)
{
    UWorld* World=GetWorld();
    const auto* Game=World?World->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(Game&&(Game->Phase==ERoguePhase::Preparation||Game->Phase==ERoguePhase::Victory||Game->Phase==ERoguePhase::Defeat)){Clear();return;}
    Advance(DeltaTime,!bAuditHold&&Game&&Game->Phase==ERoguePhase::Playing&&!Game->bRunOverviewOpen,RogueCombatText::Preferences(World));
}
TArray<int32> URogueCombatTextSubsystem::SelectDrawCandidates(const TArray<FDrawCandidate>& Candidates,bool bCrowded,float RetentionDistance) const
{
    TArray<int32> Order;Order.Reserve(Candidates.Num());
    for(int32 I=0;I<Candidates.Num();++I)Order.Add(I);
    if(bCrowded)
    {
        const auto Priority=[](ERogueCombatTextKind Kind){return Kind==ERogueCombatTextKind::Healing?0:Kind==ERogueCombatTextKind::CriticalDamage?1:2;};
        Order.Sort([&](int32 A,int32 B)
        {
            const auto& First=Events[Candidates[A].EventIndex];const auto& Second=Events[Candidates[B].EventIndex];
            const int32 AP=Priority(First.Kind),BP=Priority(Second.Kind);
            if(AP!=BP)return AP<BP;
            // Keep an already displayed event unless another is materially
            // closer. Stable IDs survive removals, batching and world rebases.
            const float AD=FMath::Max(0.f,Candidates[A].Distance-(LastDrawIds.Contains(First.Id)?RetentionDistance:0.f));
            const float BD=FMath::Max(0.f,Candidates[B].Distance-(LastDrawIds.Contains(Second.Id)?RetentionDistance:0.f));
            return AD==BD?First.Id<Second.Id:AD<BD;
        });
    }
    TArray<int32> Selected;Selected.Reserve(bCrowded?CrowdedTotalLabels:Candidates.Num());int32 Normal=0;
    for(int32 Index:Order)
    {
        const auto& Event=Events[Candidates[Index].EventIndex];
        if(bCrowded&&Event.Kind==ERogueCombatTextKind::NormalDamage&&Normal>=CrowdedNormalLabels)continue;
        Selected.Add(Index);Normal+=Event.Kind==ERogueCombatTextKind::NormalDamage?1:0;
        if(bCrowded&&Selected.Num()>=CrowdedTotalLabels)break;
    }
    LastDrawIds.Reset();for(int32 Index:Selected)LastDrawIds.Add(Events[Candidates[Index].EventIndex].Id);
    if(bCrowded)Selected.Sort([&](int32 A,int32 B)
    {
        const auto& First=Events[Candidates[A].EventIndex];const auto& Second=Events[Candidates[B].EventIndex];
        return First.Kind==Second.Kind?First.Id<Second.Id:int32(First.Kind)<int32(Second.Kind);
    }); // Selected critical/healing glyphs draw over ordinary feedback.
    return Selected;
}
void URogueCombatTextSubsystem::Draw(UCanvas* Canvas,APlayerController* Player) const
{
    LastDrawStats={};
    if(!Canvas||!Player||Canvas->SizeX<=0||Canvas->SizeY<=0)return;
    const double AuditStarted=bAuditHold?FPlatformTime::Seconds():0;
    const auto* Settings=RogueCombatText::Preferences(GetWorld());
    const float ViewScale=FMath::Min(Canvas->SizeX/1600.f,Canvas->SizeY/900.f);
    const int32 Pixel=FMath::Clamp(FMath::RoundToInt(2.f*ViewScale),1,4);
    const auto* Game=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    FVector2D Focus(Canvas->SizeX*.5f,Canvas->SizeY*.5f);
    FVector2D HeroScreen;if(Game&&Game->Hero&&Player->ProjectWorldLocationToScreen(Game->Hero->GetActorLocation(),HeroScreen,true))Focus=HeroScreen;
    if(Game)
    {
        TSet<const ARogueEnemy*> Seen;
        for(const ARogueEnemy* Enemy:Game->Enemies)
        {
            if(!IsValid(Enemy)||Enemy->bDead||Enemy->IsActorBeingDestroyed()||Enemy->Health<=0.f||Seen.Contains(Enemy))continue;
            Seen.Add(Enemy);FVector2D Screen;
            if(Player->ProjectWorldLocationToScreen(Enemy->GetActorLocation()+FVector(0,0,40),Screen,true)&&
                Screen.X>=0&&Screen.X<=Canvas->SizeX&&Screen.Y>=0&&Screen.Y<=Canvas->SizeY)++LastDrawStats.VisibleEnemies;
        }
    }
    // A packed group of large enemies can obscure the view well below 100.
    // Separate enter/exit thresholds prevent labels popping at a single cutoff.
    bCrowdedView=LastDrawStats.VisibleEnemies>(bCrowdedView?CrowdedExitThreshold:CrowdedEnemyThreshold);
    LastDrawStats.bCrowded=bCrowdedView;
    TArray<FDrawCandidate> Candidates;Candidates.Reserve(Events.Num());
    for(int32 I=0;I<Events.Num();++I)
    {
        const auto& Event=Events[I];if(!IsVisible(Event.Kind,Settings))continue;
        FVector2D Screen;
        if(!Player->ProjectWorldLocationToScreen(Event.WorldLocation+FVector(0,0,48),Screen,true))continue;
        const float Distance=FVector2D::Distance(Screen,Focus);
        const float T=FMath::Clamp(Event.Age/Event.Lifetime,0.f,1.f);
        Screen+=Event.StackOffset*(Pixel*.5f)-FVector2D(0,(10.f+42.f*T)*ViewScale);
        const float Width=(RogueCombatText::LabelWidth(Event)-4.f)*Pixel*.5f;
        const int32 X=FMath::RoundToInt(Screen.X-Width*.5f),Y=FMath::RoundToInt(Screen.Y);
        if(X+Width<0||X>Canvas->SizeX||Y+8*Pixel<0||Y>Canvas->SizeY)continue;
        Candidates.Add({I,Screen,Distance});
    }
    LastDrawStats.OnScreenEvents=Candidates.Num();
    const auto Selected=SelectDrawCandidates(Candidates,LastDrawStats.bCrowded,96.f*ViewScale);
    static constexpr uint8 Heart[7]={0,54,127,127,62,28,8};
    static constexpr uint8 Burst[7]={8,42,28,127,28,42,8};
    for(int32 CandidateIndex:Selected)
    {
        const auto& Candidate=Candidates[CandidateIndex];const auto& Event=Events[Candidate.EventIndex];
        const FVector2D Screen=Candidate.Screen;
        const float T=FMath::Clamp(Event.Age/Event.Lifetime,0.f,1.f);
        const float Alpha=1.f-FMath::Clamp((T-.62f)/.38f,0.f,1.f);
        FLinearColor Color=Event.Kind==ERogueCombatTextKind::Healing?FLinearColor(.25f,1.f,.34f,Alpha):
            Event.Kind==ERogueCombatTextKind::CriticalDamage?FLinearColor(1.f,.045f,.03f,Alpha):FLinearColor(.97f,.98f,.94f,Alpha);
        TArray<FIntPoint,TInlineAllocator<256>> Cells;
        int32 Cursor=0;
        if(Event.Kind==ERogueCombatTextKind::Healing){RogueCombatText::AppendMarker(Cells,Heart,7,Cursor);Cursor+=9;}
        else if(Event.Kind==ERogueCombatTextKind::CriticalDamage){RogueCombatText::AppendMarker(Cells,Burst,7,Cursor);Cursor+=9;}
        for(TCHAR C:Event.DisplayText){RogueCombatText::AppendGlyph(Cells,C,Cursor);Cursor+=C=='.'?4:6;}
        const int32 X=FMath::RoundToInt(Screen.X-Cursor*Pixel*.5f),Y=FMath::RoundToInt(Screen.Y);
        if(X+Cursor*Pixel<0||X>Canvas->SizeX||Y+8*Pixel<0||Y>Canvas->SizeY)continue;
        ++LastDrawStats.DrawnLabels;
        if(Event.Kind==ERogueCombatTextKind::NormalDamage)++LastDrawStats.NormalLabels;
        else if(Event.Kind==ERogueCombatTextKind::CriticalDamage)++LastDrawStats.CriticalLabels;
        else ++LastDrawStats.HealingLabels;
        const FLinearColor Stroke(.012f,.018f,.022f,Alpha);
        // Draw the silhouette first, so neighboring strokes cannot cover glyphs.
        for(const auto& Cell:Cells)
        {
            FCanvasTileItem Tile(FVector2D(X+Cell.X*Pixel-1,Y+Cell.Y*Pixel-1),FVector2D(Pixel+2,Pixel+2),Stroke);
            Tile.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Tile);
        }
        for(const auto& Cell:Cells)
        {
            FCanvasTileItem Tile(FVector2D(X+Cell.X*Pixel,Y+Cell.Y*Pixel),FVector2D(Pixel,Pixel),Color);
            Tile.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Tile);
        }
    }
    if(bAuditHold){AuditDrawMilliseconds+=(FPlatformTime::Seconds()-AuditStarted)*1000.;++AuditDrawSamples;}
}
