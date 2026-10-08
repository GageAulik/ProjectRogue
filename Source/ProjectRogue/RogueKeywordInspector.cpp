#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueCanvasClip.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

FString ARogueHUD::KeywordScreenIdentity() const
{
    const auto* G=Mode(); if(!G)return FString();
    const auto* P=Profile();
    return FString::Printf(TEXT("%d:%d:%d:%d:%d:%s:%s:%s"),int32(G->Phase),G->bSanctuaryMenuOpen,PreparationTab,G->bRunOverviewOpen,RunOverviewTab,
        P?*P->GetActiveCharacterId().ToString():TEXT(""),*InspectedCharacterId.ToString(),PreparationTab==7?*UpgradeCharacterId.ToString():PreparationTab==4?*CharacterPreviewId.ToString():TEXT(""));
}

void ARogueHUD::BeginKeywordFrame()
{
    KeywordSources.Reset();KeywordSourceIndex=INDEX_NONE;KeywordHitIds.Reset();KeywordHitBounds.Reset();
    if(bKeywordInspect&&KeywordScreen!=KeywordScreenIdentity()) {ClearKeywordInspection();bKeywordDismissed=bKeywordAltDown;}
}
void ARogueHUD::EndKeywordFrame()
{if(!bKeywordInspect||bKeywordAwaitingSource){LastKeywordSources=MoveTemp(KeywordSources);LastKeywordScreen=KeywordScreenIdentity();}KeywordSourceIndex=INDEX_NONE;}

void ARogueHUD::BeginKeywordSource(FName Id,const FString& Title,FBox2D Bounds,const FString& Text)
{
    KeywordSourceIndex=INDEX_NONE;
    if(bDrawingKeywordInspector||KeywordSources.Num()>=64)return;
    FRogueKeywordSource Source;Source.Id=Id;Source.Title=Title;Source.Bounds=Bounds;Source.Text=Text;Source.bExplicitText=!Text.IsEmpty();
    KeywordSourceIndex=KeywordSources.Add(MoveTemp(Source));
    KeywordSourceClip=Bounds;
}
void ARogueHUD::CaptureKeywordText(const FString& Text)
{
    if(bKeywordCaptureSuppressed||bDrawingKeywordInspector||!KeywordSources.IsValidIndex(KeywordSourceIndex))return;
    auto& Source=KeywordSources[KeywordSourceIndex];
    if(!Source.bExplicitText&&Source.Text.Len()<16000) {if(!Source.Text.IsEmpty())Source.Text+=TEXT("\n");Source.Text+=Text;}
}

void ARogueHUD::KeywordSpan(FName Id,FBox2D Bounds)
{
    if(bKeywordCaptureSuppressed)return;
    const bool bSource=KeywordSources.IsValidIndex(KeywordSourceIndex);
    if(!bDrawingKeywordInspector&&!bSource)return;
    const FBox2D Clip=bDrawingKeywordInspector?KeywordTextClip:KeywordSourceClip;
    Bounds.Min.X=FMath::Max(Bounds.Min.X,Clip.Min.X);Bounds.Min.Y=FMath::Max(Bounds.Min.Y,Clip.Min.Y);
    Bounds.Max.X=FMath::Min(Bounds.Max.X,Clip.Max.X);Bounds.Max.Y=FMath::Min(Bounds.Max.Y,Clip.Max.Y);
    if(Bounds.GetSize().X<1.f||Bounds.GetSize().Y<2.f)return;
    const bool Hover=bKeywordInspect&&Bounds.IsInside(Pointer);
    const FLinearColor Color=Hover?FLinearColor(1.f,.86f,.5f,1):FLinearColor(.87f,.69f,.38f,1);
    const float Y=Bounds.Max.Y-1.7f;
    // Small filled dots remain visible at scaled resolutions where subpixel
    // line segments can disappear under line rasterization.
    for(float X=Bounds.Min.X;X<Bounds.Max.X;X+=4.6f)Rect(X,Y,FMath::Min(2.1f,float(Bounds.Max.X)-X),1.3f,Color);
    if(bKeywordInspect&&(bDrawingKeywordInspector||(bSource&&KeywordSources[KeywordSourceIndex].Id==FrozenKeywordSource.Id)))
    {
        const FName Hit(*FString::Printf(TEXT("Keyword_%s_%d"),*Id.ToString(),KeywordHitIds.Num()));
        KeywordHitIds.Add(Hit,Id);
        KeywordHitBounds.Add(Hit,Bounds);
        AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,Hit,true,bDrawingKeywordInspector?150:120);
    }
}

bool ARogueHUD::IsKeywordInputBlocked() const
{
    const auto* PC=GetOwningPlayerController();
    return bKeywordInspect||bKeywordAltDown||bKeywordDrainInput||(PC&&(PC->IsInputKeyDown(EKeys::LeftAlt)||PC->IsInputKeyDown(EKeys::RightAlt)));
}

void ARogueHUD::ClearKeywordInspection()
{
    if(bKeywordInspect)bKeywordDrainInput=true;
    bKeywordInspect=false;bKeywordAwaitingSource=false;KeywordHistory.Reset();FrozenKeywordSource=FRogueKeywordSource();
    FrozenKeywordGearRegion=FRogueGearRegion();KeywordContext.Reset();KeywordCharacter=NAME_None;
    KeywordRootBounds=KeywordChildBounds=FBox2D(ForceInit);
    KeywordSourceScroll=KeywordChildScroll=KeywordSourceMaxScroll=KeywordChildMaxScroll=0.f;
}

bool ARogueHUD::UpdateKeywordInspection(bool bAltDown,bool bFocused)
{
    auto* PC=GetOwningPlayerController();if(!PC)return false;
    const bool WasAlt=bKeywordAltDown;bKeywordAltDown=bAltDown;
    float MX,MY;if(PC->GetMousePosition(MX,MY))Pointer=(FVector2D(MX,MY)-UIOrigin)/FMath::Max(.01f,UIScale);
    if(!bFocused)
    {ClearKeywordInspection();bKeywordDismissed=true;bKeywordDrainInput=true;return true;}
    if(!bAltDown)
    {
        if(WasAlt||bKeywordInspect){ClearKeywordInspection();bKeywordDrainInput=true;bKeywordDismissed=false;return true;}
        bKeywordDismissed=false;
        if(bKeywordDrainInput)
        {
            if(!PC->IsInputKeyDown(EKeys::LeftMouseButton)&&!PC->IsInputKeyDown(EKeys::RightMouseButton)&&!PC->IsInputKeyDown(EKeys::MiddleMouseButton))bKeywordDrainInput=false;
            return true;
        }
        return false;
    }
    if(!WasAlt&&!bKeywordDismissed)
    {
        CancelGearDrag();bTalentDragging=bTalentPanPending=false;
        FrozenKeywordSource=FRogueKeywordSource();
        FrozenKeywordGearRegion=FRogueGearRegion();
        KeywordScreen=KeywordScreenIdentity();KeywordHistory.Reset();KeywordSourceScroll=KeywordChildScroll=0.f;
        bKeywordInspect=true;bKeywordAwaitingSource=true;
    }
    if(bKeywordInspect&&KeywordScreen!=KeywordScreenIdentity()){ClearKeywordInspection();bKeywordDismissed=true;}
    if(bKeywordInspect&&bKeywordAwaitingSource)
    {
        // Last-painted, smallest containing source wins; the item tooltip can
        // also be held from its inventory cell once that tooltip is visible.
        // Keep observing hover frames when ALT was pressed over empty space.
        const FRogueKeywordSource* Chosen=nullptr;
        if(LastKeywordScreen!=KeywordScreenIdentity())LastKeywordSources.Reset();
        for(const auto& Source:LastKeywordSources)
            if(!Source.Text.IsEmpty()&&Source.Bounds.IsInside(Pointer)&&(!Chosen||Source.Bounds.GetArea()<=Chosen->Bounds.GetArea()))Chosen=&Source;
        const FRogueGearRegion* HoveredRegion=IsGearOpen()?GearRegionAt(Pointer):nullptr;
        const auto* ItemSource=LastKeywordSources.FindByPredicate([](const auto& S){return S.Id==TEXT("GearTooltip");});
        if(ItemSource&&TooltipItemId.IsValid()&&
            (ItemSource->Bounds.IsInside(Pointer)||(HoveredRegion&&HoveredRegion->ItemId==TooltipItemId)))
        {
            if(const auto* Region=GearRegions.FindByPredicate([&](const auto& R){return R.ItemId==TooltipItemId;}))
            {FrozenKeywordGearRegion=*Region;Chosen=ItemSource;}
        }
        else if(HoveredRegion&&HoveredRegion->ItemId.IsValid())Chosen=nullptr;
        if(Chosen)
        {
            FrozenKeywordSource=*Chosen;
            const URogueProgression* P=IsGearOpen()?EquipmentView():Profile();
            const bool Altar=Mode()&&Mode()->Phase==ERoguePhase::Preparation&&PreparationTab==7;
            const bool Campfire=Mode()&&Mode()->Phase==ERoguePhase::Preparation&&PreparationTab==4;
            const FName Viewed=Altar?UpgradeCharacterId:Campfire?CharacterPreviewId:P?P->GetActiveCharacterId():NAME_None;
            const auto* Character=(Altar||Campfire)?URogueCharacterConfiguration::FindDefinition(Viewed):P?P->GetCharacterDefinition():nullptr;
            KeywordCharacter=Viewed;
            KeywordWeapon=(Altar||Campfire)&&Character?Character->PrimaryWeapon:P?P->GetPrimaryWeapon():ERogueWeapon::Spear;
            KeywordContext=Character?Character->DisplayName.ToString():TEXT("Current view");
            bKeywordAwaitingSource=false;
        }
    }
    if(bKeywordInspect&&PC->WasInputKeyJustPressed(EKeys::Escape))
    {
        if(!KeywordHistory.Back()){ClearKeywordInspection();bKeywordDismissed=true;}
        KeywordChildScroll=0.f;return true;
    }
    if(bKeywordInspect)
    {
        const float Wheel=PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)?-64.f:PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)?64.f:0.f;
        if(Wheel!=0.f)
        {
            if(!KeywordHistory.Entries.IsEmpty()&&KeywordChildBounds.IsInside(Pointer))KeywordChildScroll=FMath::Clamp(KeywordChildScroll+Wheel,0.f,KeywordChildMaxScroll);
            else if(FrozenKeywordSource.Id==TEXT("GearTooltip")&&FrozenKeywordSource.Bounds.IsInside(Pointer))
                TooltipScroll=FMath::Clamp(TooltipScroll+Wheel,0.f,TooltipMaxScroll);
            else KeywordSourceScroll=FMath::Clamp(KeywordSourceScroll+Wheel,0.f,KeywordSourceMaxScroll);
        }
    }
    return true;
}

bool ARogueHUD::HandleKeywordClick(FName Id)
{
    if(!IsKeywordInputBlocked())return false;
    if(!bKeywordInspect)return true;
    if(const FName* Keyword=KeywordHitIds.Find(Id))
    {if(KeywordHistory.Open(*Keyword))KeywordChildScroll=0.f;}
    else if(Id==TEXT("KeywordBack")){KeywordHistory.Back();KeywordChildScroll=0.f;}
    return true;
}

bool ARogueHUD::FindKeywordHit(FName KeywordId,FName& HitId,FVector2D& ScreenPosition) const
{
    for(const auto& Pair:KeywordHitIds)
    {
        if(Pair.Value!=KeywordId)continue;
        const FHUDHitBox* Box=GetHitBoxWithName(Pair.Key);const FBox2D* Bounds=KeywordHitBounds.Find(Pair.Key);if(!Box||!Bounds)continue;
        const FVector2D Center=UIOrigin+Bounds->GetCenter()*UIScale;
        const FHUDHitBox* Top=GetHitBoxAtCoordinates(Center,true);
        if(Top&&Top->GetName()==Pair.Key){HitId=Pair.Key;ScreenPosition=Center;return true;}
    }
    HitId=NAME_None;return false;
}

float ARogueHUD::MeasureKeywordTextHeight(const FString& Text,float Width,float Size,bool bDisplay) const
{
    TArray<FString> Paragraphs;Text.ParseIntoArray(Paragraphs,TEXT("\n"),false);int32 Lines=0;
    const float SafeWidth=FMath::Max(1.f,Width-2.f);
    for(const auto& Paragraph:Paragraphs)
    {
        if(MeasureLabel(Paragraph,Size,bDisplay)<=SafeWidth){++Lines;continue;}
        TArray<FString> Words;Paragraph.ParseIntoArrayWS(Words);FString Current;
        for(const auto& Word:Words)
        {
            FString Trial=Current.IsEmpty()?Word:Current+TEXT(" ")+Word;
            if(!Current.IsEmpty()&&MeasureLabel(Trial,Size,bDisplay)>SafeWidth){++Lines;Current.Reset();}
            if(MeasureLabel(Word,Size,bDisplay)>SafeWidth)
            {
                for(TCHAR C:Word)
                {if(!Current.IsEmpty()&&MeasureLabel(Current+FString::Chr(C),Size,bDisplay)>SafeWidth){++Lines;Current.Reset();}Current.AppendChar(C);}
            }
            else Current+=(Current.IsEmpty()?TEXT(""):TEXT(" "))+Word;
        }
        ++Lines;
    }
    return Lines*MeasureLineHeight(Size,bDisplay);
}

void ARogueHUD::DrawKeywordScrollText(const FString& Text,FBox2D Bounds,float& Scroll,float& MaxScroll)
{
    constexpr float Size=16.f;
    const float Width=Bounds.GetSize().X-10.f;
    MaxScroll=FMath::Max(0.f,MeasureKeywordTextHeight(Text,Width,Size)-Bounds.GetSize().Y);Scroll=FMath::Clamp(Scroll,0.f,MaxScroll);
    KeywordTextClip=Bounds;
    {
        FRogueCanvasClip Clip(Canvas,UIOrigin,UIScale,Bounds);
        // Label owns wrapping, underline fragments and exact text advances.
        Label(Text,Bounds.Min.X,Bounds.Min.Y-Scroll,Size,FLinearColor(.94f,.89f,.78f,1),Width);
    }
    if(MaxScroll>0.f)
    {
        const float Height=Bounds.GetSize().Y,Thumb=FMath::Max(24.f,Height*Height/(Height+MaxScroll));
        Rect(Bounds.Max.X-3.f,Bounds.Min.Y,3.f,Height,FLinearColor(.15f,.14f,.11f,1));
        Rect(Bounds.Max.X-3.f,Bounds.Min.Y+(Height-Thumb)*Scroll/MaxScroll,3.f,Thumb,FLinearColor(.77f,.55f,.24f,1));
    }
}

void ARogueHUD::DrawKeywordInspector()
{
    if(!bKeywordInspect||!Canvas)return;
    bDrawingKeywordInspector=true;
    AddHitBox(FVector2D::ZeroVector,FVector2D(Canvas->SizeX,Canvas->SizeY),TEXT("KeywordShield"),true,100);
    const FLinearColor Gold(.91f,.71f,.35f,1),Muted(.67f,.68f,.63f,1);
    if(bKeywordAwaitingSource){bDrawingKeywordInspector=false;return;}
    KeywordRootBounds=FrozenKeywordSource.Bounds;
    // Keep the source exactly where it was painted. Prefer the wider adjacent
    // side; this fits gear, selected talents and all three blessing positions.
    const float LeftSpace=KeywordRootBounds.Min.X-30.f,RightSpace=1410.f-KeywordRootBounds.Max.X;
    const bool bRight=RightSpace>=LeftSpace;
    const float Width=FMath::Clamp(bRight?RightSpace:LeftSpace,280.f,520.f);
    const auto* Entry=RogueKeywords::Find(KeywordHistory.Current());
    const FString Title=Entry?Entry->Name:TEXT("EXPLORE A TERM");
    const FString Body=Entry?RogueKeywords::Describe(Entry->Id,KeywordWeapon):
        TEXT("Click a dotted-underlined term in the held tooltip or panel. Related terms open here, and Escape returns to the previous definition.");
    const FString Help=TEXT("Click terms · ESC: back\nRelease ALT to return");
    const float InnerWidth=Width-44.f,TitleSize=Entry?23.f:19.f;
    const bool StackHeader=Entry&&MeasureLabel(KeywordContext,13.f)>Width-230.f;
    const float TitleOffset=StackHeader?102.f:62.f;
    const float TitleHeight=FMath::Min(105.f,MeasureKeywordTextHeight(Title,InnerWidth,TitleSize,true));
    const float BodyOffset=TitleOffset+TitleHeight+12.f;
    const float HelpHeight=MeasureKeywordTextHeight(Help,InnerWidth,11.f),FooterSpace=HelpHeight+44.f;
    const float Height=FMath::Clamp(BodyOffset+MeasureKeywordTextHeight(Body,InnerWidth-10.f,16.f)+FooterSpace,360.f,620.f);
    const float X=FMath::Clamp(bRight?float(KeywordRootBounds.Max.X)+12.f:float(KeywordRootBounds.Min.X)-Width-12.f,18.f,1422.f-Width);
    // Reserve the maximum possible height when choosing the top anchor. A
    // different definition can resize downward without moving the held panels.
    const float Y=FMath::Clamp(float(KeywordRootBounds.Min.Y),24.f,882.f-620.f);
    KeywordChildBounds=FBox2D(FVector2D(X,Y),FVector2D(X+Width,Y+Height));
    AddHitBox(UIOrigin+KeywordChildBounds.Min*UIScale,KeywordChildBounds.GetSize()*UIScale,TEXT("KeywordChildShield"),true,140);
    Rect(X,Y,Width,Height,FLinearColor(.008f,.011f,.015f,.995f));Panel(X,Y,Width,Height,true);
    KeywordTextClip=FBox2D(ForceInit);
    Label(KeywordContext,X+22,Y+20,13,Muted,StackHeader||!Entry?InnerWidth:Width-230.f,false,28);
    if(Entry)Button(TEXT("KeywordBack"),TEXT("BACK [ESC]"),StackHeader?X+22:X+Width-186.f,StackHeader?Y+54:Y+15,164,32);
    Label(Title,X+22,Y+TitleOffset,TitleSize,Gold,InnerWidth,false,TitleHeight+.5f,true);
    const float BodyBottom=Y+Height-FooterSpace;
    DrawKeywordScrollText(Body,FBox2D(FVector2D(X+22,Y+BodyOffset),FVector2D(X+Width-22,BodyBottom)),KeywordChildScroll,KeywordChildMaxScroll);
    KeywordTextClip=FBox2D(ForceInit);
    Line(X+22,BodyBottom+10.f,X+Width-22,BodyBottom+10.f,FLinearColor(.34f,.25f,.14f,1),1.f);
    Label(Help,X+22,BodyBottom+21.f,11,Muted,InnerWidth,false,HelpHeight+.5f);
    bDrawingKeywordInspector=false;
}
