#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueAudio.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"
#include "RogueTalentLinks.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace RogueTalentUI
{
    const FLinearColor Ivory(.93f, .86f, .69f, 1.f);
    const FLinearColor Muted(.50f, .54f, .46f, 1.f);
    const FLinearColor Gold(.83f, .58f, .25f, 1.f);
    const FLinearColor Teal(.16f, .65f, .51f, 1.f);
    const FVector2D HalfNode(30.f, 30.f);
    const FBox2D View(FVector2D(480.f, 218.f), FVector2D(960.f, 829.f));

    // Presentation spacing is independent of the saved, authored topology.
    // Square icons need half the spacing of the former text cards.
    FVector2D Position(const FRogueTalentDefinition& Talent)
    {
        return Talent.GraphPosition * .5;
    }

    bool Contains(FVector2D Position)
    {
        return Position.X >= View.Min.X && Position.X <= View.Max.X && Position.Y >= View.Min.Y && Position.Y <= View.Max.Y;
    }

}

bool ARogueHUD::IsTalentTreeOpen() const
{
    const ARogueGameMode* Game = Mode();
    return Game && ((Game->Phase == ERoguePhase::Preparation && Game->bSanctuaryMenuOpen && PreparationTab == 2) || (Game->bRunOverviewOpen && RunOverviewTab == 2));
}

TArray<int32> ARogueHUD::TalentBranchNodes() const
{
    const URogueProgression* Progression=Profile();
    TArray<int32> Nodes=Progression?Progression->GetActiveTalentIndices():TArray<int32>();
    const TArray<FRogueTalentDefinition>& Talents=URogueProgression::GetTalents();
    Nodes.Sort([&](int32 A,int32 B)
    {
        if(!FMath::IsNearlyEqual(Talents[A].GraphPosition.Y,Talents[B].GraphPosition.Y)) return Talents[A].GraphPosition.Y<Talents[B].GraphPosition.Y;
        return Talents[A].GraphPosition.X<Talents[B].GraphPosition.X;
    });
    return Nodes;
}
void ARogueHUD::ClampTalentPan()
{
    const TArray<FRogueTalentDefinition>& Talents = URogueProgression::GetTalents();
    const TArray<int32> Nodes = TalentBranchNodes();
    if (Nodes.IsEmpty()) return;
    FBox2D Bounds(ForceInit);
    for (int32 Index : Nodes)
    {
        Bounds += RogueTalentUI::Position(Talents[Index]) - RogueTalentUI::HalfNode;
        Bounds += RogueTalentUI::Position(Talents[Index]) + RogueTalentUI::HalfNode;
    }
    TalentPan.X = FMath::Clamp(TalentPan.X, RogueTalentUI::View.Min.X + 80.0 - Bounds.Max.X * TalentZoom, RogueTalentUI::View.Max.X - 80.0 - Bounds.Min.X * TalentZoom);
    TalentPan.Y = FMath::Clamp(TalentPan.Y, RogueTalentUI::View.Min.Y + 65.0 - Bounds.Max.Y * TalentZoom, RogueTalentUI::View.Max.Y - 65.0 - Bounds.Min.Y * TalentZoom);
}

void ARogueHUD::FocusTalent(bool bResetZoom)
{
    const TArray<FRogueTalentDefinition>& Talents = URogueProgression::GetTalents();
    const TArray<int32> Nodes = TalentBranchNodes();
    if (Nodes.IsEmpty()) return;
    if (!Nodes.Contains(SelectedTalent)) SelectedTalent = Nodes[0];
    if (bResetZoom) TalentZoom = .95f;
    const double FocusY=RogueTalentUI::View.GetCenter().Y;
    const double FocusX=RogueTalentUI::View.GetCenter().X;
    TalentPan = FVector2D(FocusX,FocusY) - RogueTalentUI::Position(Talents[SelectedTalent]) * TalentZoom;
    bTalentViewInitialized = true;
    ClampTalentPan();
}

void ARogueHUD::FitTalentBranch()
{
    const TArray<FRogueTalentDefinition>& Talents = URogueProgression::GetTalents();
    const TArray<int32> Nodes = TalentBranchNodes();
    if (Nodes.IsEmpty()) return;
    if (!Nodes.Contains(SelectedTalent)) SelectedTalent=Nodes[0];
    FBox2D Bounds(ForceInit);
    for (int32 Index : Nodes)
    {
        Bounds += RogueTalentUI::Position(Talents[Index]) - RogueTalentUI::HalfNode;
        Bounds += RogueTalentUI::Position(Talents[Index]) + RogueTalentUI::HalfNode;
    }
    const FVector2D Available = RogueTalentUI::View.GetSize() - FVector2D(28, 34);
    TalentZoom = FMath::Clamp(float(FMath::Min(Available.X / FMath::Max(1.0, Bounds.GetSize().X), Available.Y / FMath::Max(1.0, Bounds.GetSize().Y))), .8f, 1.5f);
    TalentPan = RogueTalentUI::View.GetCenter() - Bounds.GetCenter() * TalentZoom;
    bTalentViewInitialized = true;
}

void ARogueHUD::ZoomTalents(float Factor, FVector2D Anchor)
{
    const float NewZoom = FMath::Clamp(TalentZoom * Factor, .8f, 1.5f);
    TalentPan = Anchor - (Anchor - TalentPan) * (NewZoom / TalentZoom);
    TalentZoom = NewZoom;
    ClampTalentPan();
}

void ARogueHUD::StepTalent(int32 Direction)
{
    const TArray<int32> Nodes = TalentBranchNodes();
    if (Nodes.IsEmpty()) return;
    const int32 Current = FMath::Max(0, Nodes.Find(SelectedTalent));
    SelectedTalent = Nodes[(Current + Direction + Nodes.Num()) % Nodes.Num()];
    bTalentKeyboardFocus=true;
    bConfirmRespec = false;
    FocusTalent(true);
}

void ARogueHUD::HandleTalentClick(const FString& Id,URogueProgression* Progression,bool bReadOnly)
{
    if(IsKeywordInputBlocked())return;
    if(!Progression) return;
    if(Id==TEXT("TalentsPrevHero")||Id==TEXT("TalentsNextHero"))
    {
        if(bReadOnly||Progression->HasAnyPendingReroll()) return;
        const auto Characters=URogueProgression::GetAvailableCharacters();
        const int32 Current=Characters.IndexOfByPredicate([&](const auto* D){return D->CharacterId==Progression->GetActiveCharacterId();});
        if(Current==INDEX_NONE||Characters.IsEmpty())return;
        const int32 Next=(Current+(Id==TEXT("TalentsNextHero")?1:Characters.Num()-1))%Characters.Num();
        if(Progression->SelectCharacter(Characters[Next]->CharacterId))
        {
            InspectedCharacterId=Progression->GetActiveCharacterId();RefreshEquipmentView();
            SelectInventoryItem(FGuid());InvalidateInventoryView();ItemPage=0;
            SelectedTalent=PendingTalentPurchase=INDEX_NONE;bTalentViewInitialized=false;bConfirmRespec=false;bTalentKeyboardFocus=false;
            if(Mode()&&IsValid(Mode()->Hero)) Mode()->Hero->RefreshStats();
            FRogueAudio::Play(this,TEXT("Menu"));
        }
        return;
    }
    if(Id.StartsWith(TEXT("LinkTalent")))
    {
        const int32 Index=FCString::Atoi(*Id.Mid(10));
        if(Progression->GetActiveTalentIndices().Contains(Index)) { SelectedTalent=Index; bConfirmRespec=false; FocusTalent(true); }
    }
    else if(Id.StartsWith(TEXT("Talent")))
    {
        if(!Id.Mid(6).IsNumeric()) return;
        const int32 Index=FCString::Atoi(*Id.Mid(6));
        if(Progression->GetActiveTalentIndices().Contains(Index))
        {
            SelectedTalent=Index;bConfirmRespec=false;bTalentKeyboardFocus=false;
            PendingTalentPurchase=bReadOnly?INDEX_NONE:Index;
            TalentPressPointer=Pointer;
            if(PlayerOwner)
            {
                float X=0,Y=0;
                if(PlayerOwner->GetMousePosition(X,Y)) TalentPressPointer=(FVector2D(X,Y)-UIOrigin)/FMath::Max(.01f,UIScale);
            }
        }
    }
    else if(Id==TEXT("TreeFit")) FitTalentBranch();
    else if(Id==TEXT("TreeFocus")) FocusTalent(true);
    else if(Id==TEXT("TreeIn")) ZoomTalents(1.15f,RogueTalentUI::View.GetCenter());
    else if(Id==TEXT("TreeOut")) ZoomTalents(1.f/1.15f,RogueTalentUI::View.GetCenter());
    else if(Id==TEXT("TreePrev")) StepTalent(-1);
    else if(Id==TEXT("TreeNext")) StepTalent(1);
    else if(!bReadOnly)
    {
        if(Id==TEXT("ReviewRespec")) bConfirmRespec=true;
        else if(Id==TEXT("CancelRespec")) bConfirmRespec=false;
        else if(Id==TEXT("ConfirmRespec")&&bConfirmRespec&&Progression->RespecTalents()) bConfirmRespec=false;
    }
    FRogueAudio::Play(this,TEXT("Menu"));
}

void ARogueHUD::NotifyHitBoxRelease(FName BoxName)
{
    if (IsStartupTelemetryInputBlocked()) { PendingTalentPurchase=INDEX_NONE; return; }
    Super::NotifyHitBoxRelease(BoxName);
    const int32 Requested=PendingTalentPurchase;
    PendingTalentPurchase=INDEX_NONE;
    if(Requested==INDEX_NONE||!IsTalentTreeOpen()||IsKeywordInputBlocked()||bTalentDragging||bConfirmRespec) return;
    const auto* Game=Mode();
    if(!Game||Game->Phase!=ERoguePhase::Preparation||Game->bRunOverviewOpen||!Game->bInSanctuary) return;
    if(BoxName!=FName(*FString::Printf(TEXT("Talent%d"),Requested))) return;
    FVector2D Release=Pointer;
    if(PlayerOwner)
    {
        float X=0,Y=0;
        if(PlayerOwner->GetMousePosition(X,Y)) Release=(FVector2D(X,Y)-UIOrigin)/FMath::Max(.01f,UIScale);
    }
    if(FVector2D::Distance(Release,TalentPressPointer)*UIScale>=6.f) return;
    if(auto* Progression=Profile())
        if(Progression->BuyTalent(Requested)) FRogueAudio::Play(this,TEXT("Menu"));
}

void ARogueHUD::HandleTalentInput(float DeltaTime)
{
    if(IsKeywordInputBlocked()){bTalentDragging=bTalentPanPending=false;PendingTalentPurchase=INDEX_NONE;return;}
    if (!IsTalentTreeOpen() || !PlayerOwner) { bTalentDragging = false; bTalentPanPending=false;PendingTalentPurchase=INDEX_NONE; return; }
    if (!bTalentViewInitialized) FitTalentBranch();
    float MouseX = 0.f, MouseY = 0.f;
    const bool bHasPointer = PlayerOwner->GetMousePosition(MouseX, MouseY);
    const FVector2D CurrentPointer = (FVector2D(MouseX, MouseY) - UIOrigin) / FMath::Max(.01f, UIScale);
    const bool bOverGraph = bHasPointer && RogueTalentUI::Contains(CurrentPointer);
    if (bOverGraph && (PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton) || PlayerOwner->WasInputKeyJustPressed(EKeys::MiddleMouseButton)))
    {
        bTalentPanPending = true;
        bTalentDragging = PlayerOwner->IsInputKeyDown(EKeys::MiddleMouseButton);
        TalentPressPointer = TalentLastPointer = CurrentPointer;
    }
    if (!bHasPointer || (!PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton) && !PlayerOwner->IsInputKeyDown(EKeys::MiddleMouseButton)))
    { bTalentDragging = false; bTalentPanPending=false; }
    // Small hand movement during a click must not move the talent out from
    // under its hit target. Begin panning only after a deliberate six-pixel drag.
    if(bTalentPanPending&&!bTalentDragging&&FVector2D::Distance(CurrentPointer,TalentPressPointer)*UIScale>=6.f)
        {bTalentDragging=true;PendingTalentPurchase=INDEX_NONE;}
    if (bTalentDragging)
    {
        TalentPan += CurrentPointer - TalentLastPointer;
        TalentLastPointer = CurrentPointer;
        ClampTalentPan();
    }
    if (bOverGraph && PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollUp)) ZoomTalents(1.15f, CurrentPointer);
    if (bOverGraph && PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollDown)) ZoomTalents(1.f / 1.15f, CurrentPointer);
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Add) || PlayerOwner->WasInputKeyJustPressed(EKeys::Equals)) ZoomTalents(1.15f, RogueTalentUI::View.GetCenter());
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Subtract) || PlayerOwner->WasInputKeyJustPressed(EKeys::Hyphen)) ZoomTalents(1.f / 1.15f, RogueTalentUI::View.GetCenter());
    FVector2D PanInput = FVector2D::ZeroVector;
    PanInput.X = (PlayerOwner->IsInputKeyDown(EKeys::Left) || PlayerOwner->IsInputKeyDown(EKeys::A) ? 1.f : 0.f)
               - (PlayerOwner->IsInputKeyDown(EKeys::Right) || PlayerOwner->IsInputKeyDown(EKeys::D) ? 1.f : 0.f);
    PanInput.Y = (PlayerOwner->IsInputKeyDown(EKeys::Up) || PlayerOwner->IsInputKeyDown(EKeys::W) ? 1.f : 0.f)
               - (PlayerOwner->IsInputKeyDown(EKeys::Down) || PlayerOwner->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
    if (!PanInput.IsNearlyZero()) { TalentPan += PanInput.GetSafeNormal() * (460.f * FMath::Min(DeltaTime, .1f)); ClampTalentPan(); }
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Home)) FitTalentBranch();
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::F)) FocusTalent(true);
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Q)) StepTalent(-1);
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::R)) StepTalent(1);
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Enter) && bTalentKeyboardFocus && !bConfirmRespec && Mode() && !Mode()->bRunOverviewOpen)
    {
        if (URogueProgression* Progression = Profile())
            if (Progression->CanBuyTalent(SelectedTalent) && Progression->BuyTalent(SelectedTalent)) FRogueAudio::Play(this, TEXT("Menu"));
    }
}

void ARogueHUD::DrawTalents(URogueProgression* Progression)
{
    using namespace RogueTalentUI;
    if(!Progression) return;
    const auto& Talents=URogueProgression::GetTalents();
    const TArray<int32> Nodes=TalentBranchNodes();
    if(Nodes.IsEmpty()) return;
    const bool ReadOnly=Mode()&&Mode()->bRunOverviewOpen;
    if(ReadOnly) bConfirmRespec=false;
    if(!Nodes.Contains(SelectedTalent)) {SelectedTalent=Nodes[0];bTalentViewInitialized=false;}
    if(!bTalentViewInitialized) FitTalentBranch();
    const FName Character=Talents[Nodes[0]].CharacterId;
    DrawRect(FLinearColor(.004f,.008f,.014f,1),0,0,Canvas->SizeX,Canvas->SizeY);
    const float FullW=Canvas->SizeX/UIScale,FullH=Canvas->SizeY/UIScale;
    const float BackScale=FMath::Max(FullW/1440.f,FullH/900.f);
    Art(TEXT("AscensionTreeScene"),720.f-720.f*BackScale,450.f-450.f*BackScale,1440.f*BackScale,900.f*BackScale);
    Label(TEXT("TALENTS"),720,35,31,Ivory,490,true,53,true);
    const auto* Definition=Progression->GetCharacterDefinition();
    Label(Definition?Definition->DisplayName.ToString():TEXT("Your character"),720,99,20,Ivory,396,true,39,true);
    if(!ReadOnly)
    {
        Button(TEXT("TalentsPrevHero"),TEXT("<"),455,98,42,37,!Progression->HasAnyPendingReroll());
        Button(TEXT("TalentsNextHero"),TEXT(">"),943,98,42,37,!Progression->HasAnyPendingReroll());
    }
    Label(FString::Printf(TEXT("Talent points: %d/%d"),Progression->GetAvailableTalentPoints(),Progression->GetEarnedTalentPoints()),720,148,17,Gold,490,true,32,true);
    Label(ReadOnly?TEXT("Inspect your path"):TEXT("Click a talent to spend 1 point"),720,187,11,Muted,450,true,24);
    Button(ReadOnly?TEXT("OverviewBack"):TEXT("CloseSanctuary"),ReadOnly?TEXT("BACK  [ESC]"):TEXT("BACK  [TAB]"),62,833,215,40);
    if(ReadOnly) Button(TEXT("CloseOverview"),TEXT("RETURN TO RUN  [TAB]"),1094,833,284,40);
    Button(TEXT("TreeFit"),TEXT("FIT TREE"),62,782,158,35);
    const int32 ResetCost=Progression->GetRespecCost();
    if(!ReadOnly) Button(TEXT("ReviewRespec"),FString::Printf(TEXT("RESET / %d OBOLS"),ResetCost),1134,833,244,40,Progression->GetSpentTalentPoints()>0);
    if(!Progression->LastSaveSucceeded)
        Label(TEXT("Your latest save failed. Progress is held this session."),720,857,12,Gold,770,true,27);
    else if(!ReadOnly&&Progression->HasAnyPendingReroll())
        Button(TEXT("ResumeForge"),TEXT("FORGE CHOICE WAITING / REVIEW"),445,850,550,35,true,true);
    else Label(TEXT("Hold ALT to inspect keywords"),720,858,11,Muted,450,true,24);
    if(Canvas&&Canvas->Canvas)
    {
        Canvas->Canvas->Flush_GameThread(true);
        const FVector2D A=UIOrigin+View.Min*UIScale,B=UIOrigin+View.Max*UIScale;
        Canvas->Canvas->SetRenderTargetScissorRect(FIntRect(FMath::CeilToInt(A.X),FMath::CeilToInt(A.Y),FMath::FloorToInt(B.X),FMath::FloorToInt(B.Y)));
    }
    const FLinearColor Locked(.25f,.28f,.27f,1),Learned(.69f,.49f,.24f,1),Available(.57f,.62f,.58f,1);
    // Snap the carved frame and arrow pieces to physical pixels at every zoom.
    // The scissor above clips all pieces without introducing connector rails.
    const auto PixelRect=[&](float X,float Y,float W,float H,FLinearColor Color)
    {
        const FVector2D A=UIOrigin+FVector2D(X,Y)*UIScale,B=UIOrigin+FVector2D(X+W,Y+H)*UIScale;
        const float PX=FMath::RoundToFloat(A.X),PY=FMath::RoundToFloat(A.Y);
        const float PW=FMath::RoundToFloat(B.X)-PX,PH=FMath::RoundToFloat(B.Y)-PY;
        if(PW>0&&PH>0) DrawRect(Color,PX,PY,PW,PH);
    };
    for(const auto& Link:RogueTalentLinks::ForCharacter(Character))
    {
        if(Link.Points.Num()!=2) continue;
        const auto& Parent=Talents[Link.Parent];
        const bool Ready=Progression->GetTalentRank(Parent.Id)>=Parent.MaxRank;
        const FLinearColor Face=Ready?FLinearColor(.76f,.53f,.23f,1):FLinearColor(.36f,.39f,.36f,1);
        const FLinearColor Light=Ready?FLinearColor(.97f,.77f,.40f,1):FLinearColor(.60f,.63f,.56f,1);
        const FLinearColor Shade(.045f,.052f,.047f,1);
        const FVector2D Top=TalentPan+(Link.Points[0]+FVector2D(0,RogueTalentLinks::ArrowTopInset))*TalentZoom;
        const FVector2D Bottom=TalentPan+(Link.Points[1]-FVector2D(0,RogueTalentLinks::ArrowBottomInset))*TalentZoom;
        const float Z=TalentZoom,HeadY=Bottom.Y-24*Z,StemH=HeadY-Top.Y;
        PixelRect(Top.X-7*Z,Top.Y,14*Z,StemH,Shade);
        PixelRect(Top.X-5*Z,Top.Y+2*Z,10*Z,StemH,Face);
        PixelRect(Top.X-5*Z,Top.Y+2*Z,2*Z,StemH,Light);
        // A broad, filled six-step tip occupies the deliberate empty cell.
        for(int32 Step=0;Step<6;++Step)
        {
            const float Half=RogueTalentLinks::ArrowHalfWidth-Step*3.f;
            const float Y=HeadY+Step*4*Z;
            PixelRect(Top.X-Half*Z,Y,Half*2*Z,4*Z,Shade);
            if(Half>2) PixelRect(Top.X-(Half-2)*Z,Y,(Half-2)*2*Z,4*Z,Face);
            else PixelRect(Top.X-Half*Z,Y,Half*2*Z,4*Z,Face);
        }
        PixelRect(Top.X-14*Z,HeadY,28*Z,2*Z,Light);
    }
    int32 Hovered=INDEX_NONE;
    for(int32 Index:Nodes)
    {
        const auto& Talent=Talents[Index];
        const FVector2D Center=TalentPan+Position(Talent)*TalentZoom;
        const FVector2D A=Center-HalfNode*TalentZoom,B=Center+HalfNode*TalentZoom;
        const FVector2D ClipA(FMath::Max(A.X,View.Min.X),FMath::Max(A.Y,View.Min.Y));
        const FVector2D ClipB(FMath::Min(B.X,View.Max.X),FMath::Min(B.Y+6*TalentZoom,View.Max.Y));
        if(ClipB.X<=ClipA.X||ClipB.Y<=ClipA.Y) continue;
        const int32 Rank=Progression->GetTalentRank(Talent.Id);
        const bool Maxed=Rank==Talent.MaxRank,CanBuy=Progression->CanBuyTalent(Index);
        const bool Hover=Pointer.X>=ClipA.X&&Pointer.X<=ClipB.X&&Pointer.Y>=ClipA.Y&&Pointer.Y<=ClipB.Y;
        if(Hover&&!bTalentDragging&&!bConfirmRespec&&!IsKeywordInputBlocked()) Hovered=Index;
        const bool Focus=SelectedTalent==Index&&(Hover||bTalentKeyboardFocus);
        const FLinearColor Edge=Maxed?Learned:Rank>0?Gold:CanBuy?Available:Locked;
        const float Size=B.X-A.X;
        const float Z=TalentZoom;
        const FLinearColor Stone=FMath::Lerp(Edge,FLinearColor(.30f,.29f,.25f,1),.38f);
        const FLinearColor Highlight=FMath::Lerp(Edge,Focus?Ivory:FLinearColor(.76f,.72f,.59f,1),Focus?.72f:.40f);
        const FLinearColor Shadow=FMath::Lerp(Stone,FLinearColor(.025f,.030f,.029f,1),.70f);
        const FLinearColor Recess(.006f,.012f,.017f,1);
        // One substantial stone setting with clipped corners and lit bevels.
        // These filled facets replace the thin concentric rectangular outlines.
        PixelRect(A.X+3*Z,A.Y,Size-6*Z,Size,Shadow);
        PixelRect(A.X,A.Y+3*Z,Size,Size-6*Z,Shadow);
        PixelRect(A.X+3*Z,A.Y+Z,Size-6*Z,Size-3*Z,Stone);
        PixelRect(A.X+Z,A.Y+3*Z,Size-3*Z,Size-6*Z,Stone);
        PixelRect(A.X+4*Z,A.Y+Z,Size-8*Z,3*Z,Highlight);
        PixelRect(A.X+Z,A.Y+4*Z,3*Z,Size-8*Z,Highlight);
        PixelRect(B.X-4*Z,A.Y+4*Z,3*Z,Size-7*Z,Shadow);
        PixelRect(A.X+4*Z,B.Y-4*Z,Size-7*Z,3*Z,Shadow);
        PixelRect(A.X+5*Z,A.Y+5*Z,Size-10*Z,Size-10*Z,Recess);
        // Keep every locked icon visible, including atlas rows unsupported by
        // older muted-material variants. Borders and rank badges carry state.
        TalentIcon(Index,A.X+6*Z,A.Y+6*Z,Size-12*Z,Rank>0||CanBuy?FLinearColor::White:FLinearColor(.53f,.57f,.58f,1),0.f);
        if(Talent.bKeystone)
        {
            const FLinearColor Bronze=Rank>0?FLinearColor(.92f,.67f,.30f,1):FLinearColor(.48f,.37f,.23f,1);
            PixelRect(A.X+3*Z,A.Y+2*Z,7*Z,3*Z,Bronze);
            PixelRect(A.X+2*Z,A.Y+3*Z,3*Z,7*Z,Bronze);
            PixelRect(B.X-10*Z,B.Y-5*Z,7*Z,3*Z,Bronze);
            PixelRect(B.X-5*Z,B.Y-10*Z,3*Z,7*Z,Bronze);
        }
        const FString RankText=FString::Printf(TEXT("%d/%d"),Rank,Talent.MaxRank);
        const float BadgeW=FMath::Max(30.f,MeasureLabel(RankText,11,true)+8.f),BadgeH=MeasureLineHeight(11,true)+4.f;
        const float BadgeX=B.X-BadgeW-2*Z,BadgeY=B.Y-BadgeH+6*Z;
        PixelRect(BadgeX+2,BadgeY,BadgeW-4,BadgeH,Shadow);
        PixelRect(BadgeX,BadgeY+2,BadgeW,BadgeH-4,Shadow);
        PixelRect(BadgeX+2,BadgeY+2,BadgeW-4,BadgeH-4,Recess);
        PixelRect(BadgeX+3,BadgeY,BadgeW-6,2,Edge);
        Label(RankText,BadgeX+BadgeW*.5f,BadgeY+2,11,Rank>0?Ivory:FLinearColor(.68f,.70f,.64f,1),BadgeW-4,true,BadgeH-3,true);
        AddHitBox(UIOrigin+ClipA*UIScale,(ClipB-ClipA)*UIScale,FName(*FString::Printf(TEXT("Talent%d"),Index)),true);
        FString Source=FString::Printf(TEXT("Rank %d/%d\n"),Rank,Talent.MaxRank);
        if(Rank>0) Source+=TEXT("Now\n")+URogueProgression::DescribeTalentRank(Index,Rank)+TEXT("\n");
        if(Rank<Talent.MaxRank) Source+=TEXT("Next\n")+URogueProgression::DescribeTalentRank(Index,Rank+1)+TEXT("\n");
        Source+=Progression->GetTalentLockReason(Index);
        BeginKeywordSource(TEXT("Talent"),Talent.Name,FBox2D(ClipA,ClipB),Source);EndKeywordSource();
    }
    if(Canvas&&Canvas->Canvas)
    {Canvas->Canvas->Flush_GameThread(true);Canvas->Canvas->SetRenderTargetScissorRect(FIntRect(0,0,0,0));}
    if(Hovered!=INDEX_NONE) {SelectedTalent=Hovered;bTalentKeyboardFocus=false;}

    if(bConfirmRespec)
    {
        Rect(0,0,1440,900,FLinearColor(.002f,.004f,.009f,.82f));
        Panel(465,346,510,351,true);
        Label(TEXT("Reset this character's talents?"),720,374,23,Ivory,450,true,69,true);
        Label(TEXT("Recover every spent talent point. Your character level and XP stay the same."),496,456,17,Muted,448,false,89);
        Label(FString::Printf(TEXT("Cost: %d obols"),ResetCost),720,558,18,Gold,450,true,35);
        Button(TEXT("ConfirmRespec"),TEXT("RESET TALENTS"),496,615,215,43,Progression->GetSpentTalentPoints()>0&&Progression->Obols>=ResetCost,true);
        Button(TEXT("CancelRespec"),TEXT("CANCEL"),730,615,215,43);
        return;
    }
    if((Hovered==INDEX_NONE&&!bTalentKeyboardFocus)||IsKeywordInputBlocked()||!Talents.IsValidIndex(SelectedTalent)) return;
    const auto& Selected=Talents[SelectedTalent];
    const int32 Rank=Progression->GetTalentRank(Selected.Id);
    const FVector2D Center=TalentPan+Position(Selected)*TalentZoom;
    const float X=Center.X<720?990.f:96.f,W=354.f,Y=270.f;
    struct FTextBlock {FString Text;float Size;FLinearColor Color;bool Title;};
    TArray<FTextBlock> Blocks;
    Blocks.Add({Selected.Name,21,Ivory,true});
    Blocks.Add({FString::Printf(TEXT("%s / %d/%d"),Selected.bKeystone?TEXT("Keystone"):TEXT("Talent"),Rank,Selected.MaxRank),12,Gold,false});
    if(Rank>0) {Blocks.Add({TEXT("Now"),12,Muted,true});Blocks.Add({URogueProgression::DescribeTalentRank(SelectedTalent,Rank),16,Ivory,false});}
    if(Rank<Selected.MaxRank) {Blocks.Add({TEXT("Next"),12,Gold,true});Blocks.Add({URogueProgression::DescribeTalentRank(SelectedTalent,Rank+1),16,Ivory,false});}
    bool RequirementsMet=true;
    if(Selected.RequiredPointsSpent>0)
    {
        const int32 Spent=Progression->GetEarlierTierSpentPoints(Selected.Tier);
        RequirementsMet=Spent>=Selected.RequiredPointsSpent;
        Blocks.Add({FString::Printf(TEXT("Requires %d points in earlier tiers (%d spent)."),Selected.RequiredPointsSpent,Spent),13,Spent>=Selected.RequiredPointsSpent?Teal:Muted,false});
    }
    for(FName Parent:Selected.PrerequisiteIds)
    {
        const int32 P=URogueProgression::FindTalentIndex(Parent);
        if(Talents.IsValidIndex(P))
        {
            const int32 SourceRank=Progression->GetTalentRank(Parent),SourceMax=Talents[P].MaxRank;
            RequirementsMet&=SourceRank>=SourceMax;
            Blocks.Add({FString::Printf(TEXT("Requires %s at max rank (%d/%d)."),*Talents[P].Name,SourceRank,SourceMax),13,SourceRank>=SourceMax?Teal:Muted,false});
        }
    }
    FString Status;
    if(ReadOnly) Status=TEXT("Change talents in the sanctuary.");
    else if(Progression->CanBuyTalent(SelectedTalent)) Status=TEXT("Click the talent to spend 1 point.");
    else if(Rank>=Selected.MaxRank) Status=TEXT("Max rank");
    else if(Progression->GetAvailableTalentPoints()==0) Status=TEXT("No talent points available.");
    else if(RequirementsMet) Status=Progression->GetTalentLockReason(SelectedTalent);
    if(!Status.IsEmpty()) Blocks.Add({Status,13,Gold,false});
    const auto TextHeight=[&](const FTextBlock& Block)
    {
        int32 Lines=0;TArray<FString> HardLines;Block.Text.ParseIntoArrayLines(HardLines,false);
        for(const auto& Hard:HardLines)
        {
            TArray<FString> Words;Hard.ParseIntoArrayWS(Words);FString LineText;
            for(const auto& Word:Words)
            {
                const FString Trial=LineText.IsEmpty()?Word:LineText+TEXT(" ")+Word;
                if(!LineText.IsEmpty()&&MeasureLabel(Trial,Block.Size,Block.Title)>W-38){++Lines;LineText=Word;}else LineText=Trial;
            }
            ++Lines;
        }
        return FMath::Max(1,Lines)*MeasureLineHeight(Block.Size,Block.Title)+5.f;
    };
    float Height=28;for(const auto& Block:Blocks) Height+=TextHeight(Block)+8;
    // Text-size accessibility uses the available vertical room, not clipped labels.
    if(Height>523.f)
    {
        for(auto& Block:Blocks) Block.Size=FMath::Max(Block.Title?12.f:11.f,Block.Size-2.f);
        Height=28;for(const auto& Block:Blocks) Height+=TextHeight(Block)+8;
    }
    const float Top=FMath::Min(Y,860.f-Height);
    Panel(X,Top,W,Height,true);
    AddHitBox(UIOrigin+FVector2D(X,Top)*UIScale,FVector2D(W,Height)*UIScale,TEXT("TalentDetails"),true,40);
    BeginKeywordSource(TEXT("Talent"),Selected.Name,FBox2D(FVector2D(X,Top),FVector2D(X+W,Top+Height)));
    float TextY=Top+16;
    for(const auto& Block:Blocks)
    {
        const float H=TextHeight(Block);
        Label(Block.Text,X+19,TextY,Block.Size,Block.Color,W-38,false,H,Block.Title);
        TextY+=H+8;
    }
    EndKeywordSource();
}
