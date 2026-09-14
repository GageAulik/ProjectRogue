#include "RogueCombatTextSubsystem.h"
#include "RogueGameMode.h"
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

void URogueCombatTextSubsystem::AddDamage(const UObject* Context,FVector Location,float Amount,bool bCritical,bool bShield)
{
    UWorld* World=GEngine?GEngine->GetWorldFromContextObject(Context,EGetWorldErrorMode::ReturnNull):nullptr;
    if(auto* Text=World?World->GetSubsystem<URogueCombatTextSubsystem>():nullptr)
        Text->Add(Location,Amount,bCritical?ERogueCombatTextKind::CriticalDamage:ERogueCombatTextKind::NormalDamage,bShield,Context);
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
FString URogueCombatTextSubsystem::FormatAmount(float Amount)
{
    if(!FMath::IsFinite(Amount)||Amount<=0.f)return FString();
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
void URogueCombatTextSubsystem::Add(FVector Location,float Amount,ERogueCombatTextKind Kind,bool bShield,const UObject* Source)
{
    // Shield absorption has its own world presentation and never creates a
    // combat-number event. Damage resolution still occurs before this call.
    if(bShield)return;
    if(!FMath::IsFinite(Amount)||Amount<=0.f||Location.ContainsNaN()||!IsVisible(Kind,RogueCombatText::Preferences(GetWorld())))return;
    // Tiny per-frame health-damage ticks from one recipient share a short
    // label. The exact deltas add up; critical hits and healing remain distinct.
    if(Source&&Kind==ERogueCombatTextKind::NormalDamage&&Amount<1.f)
        for(auto& Event:Events)if(Event.Source.Get()==Source&&Event.Kind==Kind&&Event.bSmallTick&&Event.Age<.12f)
        {
            Event.Amount+=Amount;Event.DisplayText=FormatAmount(Event.Amount);return;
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
    Event.WorldLocation=Location;Event.Amount=Amount;Event.Kind=Kind;
    Event.bSmallTick=Kind==ERogueCombatTextKind::NormalDamage&&Amount<1.f;
    Event.Source=Source;
    Event.Lifetime=Kind==ERogueCombatTextKind::CriticalDamage?1.2f:1.05f;
    Event.DisplayText=FormatAmount(Amount);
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
    const float HalfWidth=RogueCombatText::LabelWidth(Event)*.5f;
    static constexpr float Columns[]={0.f,-60.f,60.f};
    for(int32 Slot=0;Slot<MaxEvents*3;++Slot)
    {
        const FVector2D Candidate(Columns[Slot%3],-(Slot/3)*24.f);
        bool bOccupied=false;
        for(const auto& Other:Events)
        {
            if(FVector::DistSquared2D(Other.WorldLocation,Location)>=FMath::Square(90.f))continue;
            const float OtherY=Other.StackOffset.Y-42.f*(Other.Age/Other.Lifetime)*RiseScale;
            if(FMath::Abs(Candidate.Y-OtherY)<20.f&&FMath::Abs(Candidate.X-Other.StackOffset.X)<HalfWidth+RogueCombatText::LabelWidth(Other)*.5f)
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
void URogueCombatTextSubsystem::Draw(UCanvas* Canvas,APlayerController* Player) const
{
    if(!Canvas||!Player||Canvas->SizeX<=0||Canvas->SizeY<=0)return;
    const double AuditStarted=bAuditHold?FPlatformTime::Seconds():0;
    const auto* Settings=RogueCombatText::Preferences(GetWorld());
    const float ViewScale=FMath::Min(Canvas->SizeX/1600.f,Canvas->SizeY/900.f);
    const int32 Pixel=FMath::Clamp(FMath::RoundToInt(2.f*ViewScale),1,4);
    static constexpr uint8 Heart[7]={0,54,127,127,62,28,8};
    static constexpr uint8 Burst[7]={8,42,28,127,28,42,8};
    for(const auto& Event:Events)
    {
        if(!IsVisible(Event.Kind,Settings))continue;
        FVector2D Screen;
        if(!Player->ProjectWorldLocationToScreen(Event.WorldLocation+FVector(0,0,48),Screen,true))continue;
        const float T=FMath::Clamp(Event.Age/Event.Lifetime,0.f,1.f);
        Screen+=Event.StackOffset*(Pixel*.5f)-FVector2D(0,(10.f+42.f*T)*ViewScale);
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
