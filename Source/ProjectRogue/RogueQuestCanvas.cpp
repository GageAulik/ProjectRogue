#include "RogueHUD.h"
#include "RogueAudio.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueQuestLayout.h"
#include "RogueSelectionStyle.h"
#include "RogueQuests.h"
#include "RogueSpriteComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "CanvasItem.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace RogueQuestUI
{
const FLinearColor Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,
    Gold=RogueSelectionStyle::Gold,Green=RogueSelectionStyle::Success;
FName Suggestion(const FRogueQuestSaveData& State,const TArray<FName>& IDs)
{
    FName Best;double Fraction=-1;
    for(FName Id:IDs)
    {
        const auto View=RogueQuests::Present(State,Id);
        if(!View.bRevealed||View.bCompleted)continue;
        const double Value=double(View.Progress)/FMath::Max<int64>(1,View.Target);
        if(Value>Fraction){Fraction=Value;Best=Id;}
    }
    return Best;
}

FName DirectionalQuest(const FRogueQuestSaveData& State,const FRogueQuestBoardDefinition& Board,FName From,FIntPoint Direction)
{
    const FIntPoint Origin=RogueQuests::BoardGrid(State,From);
    FName Best=From;int32 BestScore=MAX_int32;
    for(FName Id:Board.QuestIds)
    {
        if(Id==From)continue;
        const FIntPoint Delta=RogueQuests::BoardGrid(State,Id)-Origin;
        const int32 Forward=Delta.X*Direction.X+Delta.Y*Direction.Y;
        if(Forward<=0)continue;
        const int32 Across=FMath::Abs(Delta.X*Direction.Y-Delta.Y*Direction.X);
        // Prefer the same row/column, but allow travel across holes in a branch.
        const int32 Score=Across*100+Forward;
        if(Score<BestScore){BestScore=Score;Best=Id;}
    }
    return Best;
}
}

const TArray<FRogueQuestCategoryDefinition>& ARogueHUD::QuestCategories() const
{
    return QuestAuditCategories.IsEmpty()?RogueQuestNavigation::Categories():QuestAuditCategories;
}

bool ARogueHUD::StepQuestCategory(int32 Direction,URogueProgression* Progression)
{
    return HandleQuestClick(RogueQuestNavigation::Action(RogueQuestNavigation::Step(QuestCategories(),QuestCategory,Direction)).ToString(),Progression);
}

void ARogueHUD::RefreshQuestBoard(URogueProgression* Progression)
{
    if(!Progression)return;
    if(!RogueQuestNavigation::Find(QuestCategories(),QuestCategory))QuestCategory=RogueQuestNavigation::Step(QuestCategories(),INDEX_NONE,1);
    QuestChapterFirst=RogueQuestNavigation::Layout(QuestCategories(),QuestCategory,QuestChapterFirst,ReadingScale).ChapterFirst;
    QuestPage=RogueQuestNavigation::AllowsBoardPaging(QuestCategories(),QuestCategory)?
        FMath::Clamp(QuestPage,0,FMath::Max(0,RogueQuests::BoardCount(QuestCategory)-1)):0;
    const auto* Board=RogueQuests::Board(QuestCategory,QuestPage);
    if(!Board){SelectedQuest=FocusedQuest=HoveredQuest=NAME_None;return;}
    if(!Board->QuestIds.Contains(SelectedQuest))
    {
        SelectedQuest=RogueQuests::BoardStarter(Progression->GetQuestState(),Board->Id);
        if(!Board->QuestIds.Contains(SelectedQuest))SelectedQuest=Board->QuestIds.IsEmpty()?NAME_None:Board->QuestIds[0];
    }
    if(!Board->QuestIds.Contains(FocusedQuest))FocusedQuest=SelectedQuest;
}

void ARogueHUD::DrawQuestJournal(URogueProgression* Progression)
{
    using namespace RogueQuestUI;
    if(!Progression)return;
    RefreshQuestBoard(Progression);
    if(!Pointer.Equals(QuestLastPointer,.5f))bQuestKeyboardFocus=false;
    QuestLastPointer=Pointer;HoveredQuest=NAME_None;
    const auto Navigation=RogueQuestNavigation::Layout(QuestCategories(),QuestCategory,QuestChapterFirst,ReadingScale);
    Line(925,197,925,233,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.65f),1);
    for(const auto& Tab:Navigation.Tabs)
    {
        const auto* Category=RogueQuestNavigation::Find(QuestCategories(),Tab.CategoryIndex);
        const auto At=Tab.Bounds.Min,Size=Tab.Bounds.GetSize();
        Button(RogueQuestNavigation::Action(Tab.CategoryIndex),Category->Label,At.X,At.Y,Size.X,Size.Y,true,QuestCategory==Tab.CategoryIndex);
    }
    const auto ChapterButton=[&](FName Id,const TCHAR* Text,const FBox2D& Bounds,bool Enabled)
    {const auto At=Bounds.Min,Size=Bounds.GetSize();Button(Id,Text,At.X,At.Y,Size.X,Size.Y,Enabled);};
    if(Navigation.ChapterCount>Navigation.ChapterCapacity)
    {
        ChapterButton(TEXT("QuestPreviousChapters"),TEXT("<"),Navigation.PreviousBounds,Navigation.bPrevious);
        ChapterButton(TEXT("QuestNextChapters"),TEXT(">"),Navigation.NextBounds,Navigation.bNext);
    }
    Panel(72,249,1296,599);
    Line(642,275,642,801,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.65f),1);
    const auto DrawFooter=[&]()
    {
        const auto& State=Progression->GetQuestState();
        const FString Count=FString::Printf(TEXT("Completed Quests: %d of %d"),RogueQuests::CompletedCount(State),RogueQuests::Catalog().Num());
        const FString Bonus=TEXT("(")+RogueQuests::GetExperienceBonusText(State)+TEXT(")");
        float TextSize=15.f;
        while(TextSize>11.f&&(MeasureLabel(Count,TextSize,true)+MeasureLabel(Bonus,TextSize,true)>720.f||MeasureLineHeight(TextSize,true)>28.f))TextSize-=.5f;
        const float CountWidth=MeasureLabel(Count,TextSize,true)+4.f,BonusWidth=MeasureLabel(Bonus,TextSize,true)+4.f;
        const float Width=48.f+CountWidth+16.f+BonusWidth,Left=(1440.f-Width)*.5f;
        Line(108,813,1332,813,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.45f),1);
        Ornament(15,Left,818,25,25,Gold);
        Label(Count,Left+40,817,TextSize,Ivory,CountWidth,false,29,true);
        Label(Bonus,Left+40+CountWidth+16,817,TextSize,Green,BonusWidth,false,29,true);
    };
    const auto* Board=RogueQuests::Board(QuestCategory,QuestPage);
    if(!Board)
    {
        const auto* Category=RogueQuestNavigation::Find(QuestCategories(),QuestCategory);
        Label(Category?Category->Title:TEXT("Quests"),720,355,26,Ivory,900,true,64,true);
        Label(TEXT("No quests are available in this chapter."),720,455,20,Muted,900,true,64);
        DrawFooter();return;
    }
    const auto& IDs=Board->QuestIds;const auto& State=Progression->GetQuestState();
    const int32 Pages=RogueQuests::BoardCount(QuestCategory);

    if(RogueQuestNavigation::AllowsBoardPaging(QuestCategories(),QuestCategory))
    {
        Button(TEXT("QuestPreviousPage"),TEXT("<"),108,276,36,31,QuestPage>0);
        Button(TEXT("QuestNextPage"),TEXT(">"),591,276,36,31,QuestPage+1<Pages);
    }
    Label(Board->Title,365,274,16,Ivory,421,true,31,true);
    int32 BoardCompleted=0;for(FName Id:IDs)BoardCompleted+=RogueQuests::IsCompleted(State,Id)?1:0;
    Label(Pages>1?FString::Printf(TEXT("Board %d of %d  /  %d of %d complete"),QuestPage+1,Pages,BoardCompleted,IDs.Num()):
        FString::Printf(TEXT("%d of %d complete"),BoardCompleted,IDs.Num()),364,300,11,Muted,470,true,27);
    if(RogueQuestNavigation::AllowsBoardPaging(QuestCategories(),QuestCategory))
    {
        const float DotStart=364-(Pages*13-5)*.5f;
        for(int32 Page=0;Page<Pages;++Page)Rect(DotStart+Page*13,324,8,3,Page==QuestPage?Gold:FLinearColor(.29f,.30f,.27f,1));
    }

    const auto DrawQuestIcon=[&](const FRogueQuestPresentation& View,float X,float Y,float Size)
    {
        if(!View.bRevealed)return;
        if(View.bCompleted)
        {if(View.PowerIconIndex!=INDEX_NONE)PowerIcon(View.PowerIconIndex,X,Y,Size);else Icon(View.Icon,X,Y,Size);return;}
        UTexture2D* Texture=nullptr;FVector2D UV,Span;float W=Size,H=Size;FName Atlas;
        if(View.PowerIconIndex!=INDEX_NONE)
        {
            const int32 Index=View.PowerIconIndex==60?88:View.PowerIconIndex;
            const bool New=Index>=90&&Index<=101,Pan=!New&&Index>=80&&Index<90;
            if(New&&SampledMasteryIcon(Index-90,X,Y,Size,FLinearColor(.78f,.80f,.79f,1),false,true))return;
            Atlas=New?FName(TEXT("MasteryIcons")):Pan?FName(TEXT("PanIcons")):FName(TEXT("PowerIcons"));
            const int32 Local=New?Index-90:Pan?Index-80:Index,Count=New||Pan?4:8;
            Texture=UIArt.FindRef(Atlas);UV=FVector2D(Local%Count,Local/Count)/Count;Span=FVector2D(1.f/Count,1.f/Count);
        }
        else
        {
            FVector2D Max;Texture=IconAtlas;Atlas=TEXT("QuestExpansion");
            if(!Texture||!URogueSpriteComponent::GetAtlasUV(View.Icon,UV,Max))return;
            Span=Max-UV;const float PixelW=Texture->GetSizeX()*Span.X,PixelH=Texture->GetSizeY()*Span.Y;
            if(PixelW<=0||PixelH<=0)return;const float Fit=(Size-6)/FMath::Max(PixelW,PixelH);W=PixelW*Fit;H=PixelH*Fit;
        }
        if(!Texture)return;
        const FName Key(*(TEXT("QuestMuted.")+Atlas.ToString()));UMaterialInterface* Material=QuestIconMutedMaterials.FindRef(Key);
        if(!Material)
            if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Mastery/M_QuestIconMuted.M_QuestIconMuted")))
            {auto* Instance=UMaterialInstanceDynamic::Create(Base,this);Instance->SetTextureParameterValue(TEXT("IconTexture"),Texture);QuestIconMutedMaterials.Add(Key,Instance);Material=Instance;}
        if(Material)
        {
            FCanvasTileItem Item(UIOrigin+FVector2D(X+(Size-W)*.5f,Y+(Size-H)*.5f)*UIScale,Material->GetRenderProxy(),FVector2D(W,H)*UIScale,UV,UV+Span);
            Item.SetColor(FLinearColor(.78f,.80f,.79f,1));Canvas->DrawItem(Item);
        }
        else if(View.PowerIconIndex!=INDEX_NONE)PowerIcon(View.PowerIconIndex,X,Y,Size,FLinearColor(.6f,.62f,.6f,1));
        else Icon(View.Icon,X,Y,Size,FLinearColor(.6f,.62f,.6f,1));
    };
    // Discovery connections use the same live topology as revelation. They
    // convey neighboring slots without revealing a hidden objective's data.
    for(int32 Index=0;Index<IDs.Num();++Index)
        for(FName Neighbor:RogueQuests::BoardNeighbors(State,IDs[Index]))
        {
            if(IDs.IndexOfByKey(Neighbor)<=Index)continue;
            const FVector2D A=RogueQuestLayout::TileCenter(RogueQuests::BoardGrid(State,IDs[Index]));
            const FVector2D B=RogueQuestLayout::TileCenter(RogueQuests::BoardGrid(State,Neighbor));
            const bool bRevealing=RogueQuests::IsCompleted(State,IDs[Index])||RogueQuests::IsCompleted(State,Neighbor);
            Line(A.X,A.Y,B.X,B.Y,(bRevealing?Gold:RogueSelectionStyle::Bronze).CopyWithNewOpacity(bRevealing?.65f:.3f),2);
        }
    // Only occupied slots receive a frame; the branching silhouette stays clear.
    for(FName Id:IDs)
    {
        const auto View=RogueQuests::Present(State,Id);
        const FBox2D Bounds=RogueQuestLayout::TileBounds(View.Grid);const FVector2D At=Bounds.Min;
        const bool Selected=View.Id==SelectedQuest;
        const bool Hovered=Bounds.IsInsideOrOn(Pointer);
        const bool Focused=bQuestKeyboardFocus&&View.Id==FocusedQuest;
        if(Hovered)HoveredQuest=View.Id;
        if(!View.bRevealed&&!Hovered&&!Selected&&!Focused)
        {
            Rect(At.X,At.Y,RogueQuestLayout::TileSize,RogueQuestLayout::TileSize,FLinearColor::Black);
            TalentFrame(false,true,false,At.X,At.Y,RogueQuestLayout::TileSize,FLinearColor(.27f,.19f,.085f,1));
        }
        else SelectionFrame(At.X,At.Y,RogueQuestLayout::TileSize,RogueQuestLayout::TileSize,
            Hovered,Selected||Focused,true,View.bCompleted?Gold:RogueSelectionStyle::Bronze);
        DrawQuestIcon(View,At.X+6,At.Y+6,49);
        if(View.bCompleted)
        {
            Ornament(15,At.X+42,At.Y+42,18,18,Gold);
            Line(At.X+46,At.Y+49,At.X+49,At.Y+52,Ivory,2);Line(At.X+49,At.Y+52,At.X+54,At.Y+46,Ivory,2);
        }
        else if(View.bRevealed&&View.Progress>0)
            Rect(At.X+7,At.Y+54,47*FMath::Clamp(float(View.Progress)/FMath::Max<int64>(1,View.Target),0.f,1.f),2,Muted);
        if(Focused)
        {
            // Keyboard focus remains distinct from the selected quest's painted
            // frame, including when the pointer still rests on another node.
            for(int32 Corner=0;Corner<4;++Corner)
            {
                const float X=At.X+(Corner%2?62.f:-1.f),Y=At.Y+(Corner/2?62.f:-1.f);
                Line(X,Y,X+(Corner%2?-10.f:10.f),Y,Ivory,2);
                Line(X,Y,X,Y+(Corner/2?-10.f:10.f),Ivory,2);
            }
        }
        AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,FName(*(TEXT("QuestNode_")+View.Id.ToString())),true,2);
    }
    const FName Suggested=Suggestion(State,IDs);
    if(!Suggested.IsNone())
    {
        const auto View=RogueQuests::Present(State,Suggested);
        Label(TEXT("Suggested: ")+View.Title,116,787,11,Muted,501,false,24);
        const FBox2D Bounds=RogueQuestLayout::SuggestionBounds();
        AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,TEXT("QuestSuggested"),true,2);
    }
    else Label(BoardCompleted==IDs.Num()?TEXT("Every quest on this board is complete."):TEXT("Complete nearby quests to discover more."),116,787,11,BoardCompleted==IDs.Num()?Green:Muted,501,false,24);

    const auto Selected=RogueQuests::Present(State,SelectedQuest);
    SelectionFrame(690,283,76,76,false,false,true,Selected.bCompleted?Gold:RogueSelectionStyle::Bronze);
    DrawQuestIcon(Selected,698,291,60);
    Label(Selected.Title,790,286,24,Ivory,524,false,96,true);
    Line(690,389,1314,389,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.55f),1);
    if(!Selected.bRevealed)
    {
        Label(TEXT("?"),728,303,24,Muted,45,true,38,true);
        Label(TEXT("A story waiting to be found."),690,424,21,Ivory,624,false,65);
        Label(TEXT("Complete a connected quest to reveal this objective."),690,532,18,Muted,624,false,83);
        Label(TEXT("Hidden quests still track progress and can be completed at any time."),690,665,15,Ivory,624,false,93);
    }
    else
    {
        Label(Selected.Story,690,408,14,Muted,624,false,74);
        Label(TEXT("OBJECTIVE"),690,495,12,Gold,624,false,27,true);
        Label(Selected.Description,690,530,18,Ivory,624,false,112);
        Bar(690,659,624,8,float(Selected.Progress)/FMath::Max<int64>(1,Selected.Target),Selected.bCompleted?Green:Gold);
        Label(Selected.bCompleted?TEXT("Completed"):FString::Printf(TEXT("%lld / %lld"),Selected.Progress,Selected.Target),690,679,15,Selected.bCompleted?Green:Ivory,292,false,33);
        Label(FString::Printf(TEXT("+%d obols%s"),Selected.ObolReward,Selected.bCompleted?TEXT(" received"):TEXT("")),1162,681,13,Green,300,true,30);
        Line(690,719,1314,719,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.45f),1);
        Label(TEXT("+0.25% XP earned during runs for all characters"),690,732,14,Green,624,false,37);
        if(!Selected.UnlockDescription.IsEmpty())Label(Selected.UnlockDescription,690,773,12,Gold,624,false,35);
    }
    DrawFooter();
}

bool ARogueHUD::HandleQuestClick(const FString& Name,URogueProgression* Progression)
{
    if(!Progression)return false;
    using namespace RogueQuestUI;
    RefreshQuestBoard(Progression);
    if(Name.StartsWith(TEXT("QuestCategory_")))
    {
        int32 Category=INDEX_NONE;if(!RogueQuestNavigation::ParseAction(Name,QuestCategories(),Category))return false;
        QuestCategory=Category;QuestPage=0;SelectedQuest=FocusedQuest=HoveredQuest=NAME_None;
        bQuestKeyboardFocus=false;RefreshQuestBoard(Progression);return true;
    }
    if(Name==TEXT("QuestPreviousChapters")||Name==TEXT("QuestNextChapters"))
    {
        const auto Navigation=RogueQuestNavigation::Layout(QuestCategories(),QuestCategory,QuestChapterFirst,ReadingScale);
        const bool Next=Name==TEXT("QuestNextChapters");if(Next?!Navigation.bNext:!Navigation.bPrevious)return false;
        const auto Chapters=RogueQuestNavigation::Ordered(QuestCategories(),true);
        const int32 First=Navigation.ChapterFirst+(Next?1:-1)*Navigation.ChapterCapacity;
        return Chapters.IsValidIndex(First)&&HandleQuestClick(RogueQuestNavigation::Action(Chapters[First]).ToString(),Progression);
    }
    const auto* Board=RogueQuests::Board(QuestCategory,QuestPage);if(!Board)return false;
    const auto& IDs=Board->QuestIds;
    if(Name==TEXT("QuestPreviousPage")||Name==TEXT("QuestNextPage"))
    {
        if(!RogueQuestNavigation::AllowsBoardPaging(QuestCategories(),QuestCategory))return false;
        const int32 Next=QuestPage+(Name==TEXT("QuestNextPage")?1:-1);
        if(Next<0||Next>=RogueQuests::BoardCount(QuestCategory))return false;
        QuestPage=Next;SelectedQuest=FocusedQuest=HoveredQuest=NAME_None;
        bQuestKeyboardFocus=false;RefreshQuestBoard(Progression);return true;
    }
    if(Name==TEXT("QuestSuggested"))
    {
        const FName Id=Suggestion(Progression->GetQuestState(),IDs);
        if(Id.IsNone())return false;SelectedQuest=FocusedQuest=Id;bQuestKeyboardFocus=false;return true;
    }
    if(Name.StartsWith(TEXT("QuestNode_")))
    {
        const FName Id(*Name.Mid(10));
        if(!IDs.Contains(Id))return false;SelectedQuest=FocusedQuest=Id;bQuestKeyboardFocus=false;return true;
    }
    return false;
}

bool ARogueHUD::HandleQuestInput(float DeltaTime)
{
    auto* Game=Mode();auto* PC=GetOwningPlayerController();auto* Progression=Profile();
    if(!Game||Game->Phase!=ERoguePhase::Preparation||!Game->bSanctuaryMenuOpen||PreparationTab!=9||!PC||!Progression)
    {QuestHeldDirection=FIntPoint::ZeroValue;QuestRepeatDelay=0.f;return false;}
    if(IsKeywordInputBlocked())return true;
    if(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::Tab))return false;
    if(PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))
    {Game->CloseSanctuaryMenu();FRogueAudio::Play(this,TEXT("Menu"));return true;}
    RefreshQuestBoard(Progression);
    float MouseX=0,MouseY=0;
    if(PC->GetMousePosition(MouseX,MouseY)&&UIScale>0.f)Pointer=(FVector2D(MouseX,MouseY)-UIOrigin)/UIScale;

    const int32 CategoryStep=PC->WasInputKeyJustPressed(EKeys::Q)||PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder)?-1:
        PC->WasInputKeyJustPressed(EKeys::E)||PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder)?1:0;
    const int32 BoardStep=PC->WasInputKeyJustPressed(EKeys::PageUp)||PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftTrigger)?-1:
        PC->WasInputKeyJustPressed(EKeys::PageDown)||PC->WasInputKeyJustPressed(EKeys::Gamepad_RightTrigger)?1:0;
    if(CategoryStep)
    {
        StepQuestCategory(CategoryStep,Progression);
        bQuestKeyboardFocus=true;QuestLastPointer=Pointer;FRogueAudio::Play(this,TEXT("Menu"));return true;
    }
    if(BoardStep&&RogueQuestNavigation::AllowsBoardPaging(QuestCategories(),QuestCategory))
    {
        if(HandleQuestClick(BoardStep>0?TEXT("QuestNextPage"):TEXT("QuestPreviousPage"),Progression))FRogueAudio::Play(this,TEXT("Menu"));
        bQuestKeyboardFocus=true;QuestLastPointer=Pointer;return true;
    }
    if(PC->WasInputKeyJustPressed(EKeys::Home)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))
    {
        if(HandleQuestClick(TEXT("QuestSuggested"),Progression))FRogueAudio::Play(this,TEXT("Menu"));
        bQuestKeyboardFocus=true;QuestLastPointer=Pointer;return true;
    }

    const auto Down=[PC](FKey Key){return PC->IsInputKeyDown(Key);};
    FIntPoint Direction(
        (Down(EKeys::Right)||Down(EKeys::D)||Down(EKeys::Gamepad_DPad_Right)?1:0)-(Down(EKeys::Left)||Down(EKeys::A)||Down(EKeys::Gamepad_DPad_Left)?1:0),
        (Down(EKeys::Down)||Down(EKeys::S)||Down(EKeys::Gamepad_DPad_Down)?1:0)-(Down(EKeys::Up)||Down(EKeys::W)||Down(EKeys::Gamepad_DPad_Up)?1:0));
    if(Direction==FIntPoint::ZeroValue)
    {
        const float X=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),Y=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
        if(FMath::Max(FMath::Abs(X),FMath::Abs(Y))>.55f)
        {
            if(FMath::Abs(X)>FMath::Abs(Y))Direction.X=X>0?1:-1;
            else Direction.Y=Y>0?-1:1;
        }
    }
    if(Direction.X&&Direction.Y)Direction.Y=0;
    QuestRepeatDelay=FMath::Max(0.f,QuestRepeatDelay-DeltaTime);
    if(Direction!=FIntPoint::ZeroValue&&(Direction!=QuestHeldDirection||QuestRepeatDelay<=0.f))
    {
        const auto* Board=RogueQuests::Board(QuestCategory,QuestPage);
        const FName From=bQuestKeyboardFocus?FocusedQuest:SelectedQuest;
        const FName Next=Board?RogueQuestUI::DirectionalQuest(Progression->GetQuestState(),*Board,From,Direction):From;
        if(Next!=FocusedQuest)FRogueAudio::Play(this,TEXT("Menu"));
        FocusedQuest=Next;bQuestKeyboardFocus=true;QuestLastPointer=Pointer;
        QuestRepeatDelay=Direction==QuestHeldDirection?.12f:.32f;
    }
    QuestHeldDirection=Direction;
    if(PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::SpaceBar)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
    {
        if(!FocusedQuest.IsNone())SelectedQuest=FocusedQuest;
        bQuestKeyboardFocus=true;QuestLastPointer=Pointer;FRogueAudio::Play(this,TEXT("Menu"));
    }
    return true;
}
