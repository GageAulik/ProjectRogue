#include "RogueHUD.h"
#include "RogueDestinationLayout.h"
#include "RogueSelectionStyle.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueAudio.h"
#include "RogueSettings.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "HAL/PlatformTime.h"

void ARogueHUD::StepDestination(int32 Direction)
{
    auto* Game=Mode();auto* Progression=Profile();
    if(!Game||!Progression||Game->Phase!=ERoguePhase::Preparation||!Game->bSanctuaryMenuOpen||PreparationTab!=0)return;
    const FName Current=DestinationPreviewMap.IsNone()?Game->SelectedMapId:DestinationPreviewMap;
    DestinationPreviousArt=RogueDestinationLayout::Catalog()[RogueDestinationLayout::Index(Current)].Art;
    DestinationChangedAt=FPlatformTime::Seconds();
    const auto& Next=RogueDestinationLayout::Catalog()[RogueDestinationLayout::Step(RogueDestinationLayout::Index(Current),Direction)];
    DestinationPreviewMap=Next.Id;
    // Viewing a locked destination never changes the expedition to be played.
    if(Progression->IsExpeditionUnlocked(Next.Id))Game->SelectExpedition(Next.Id);
}

bool ARogueHUD::HandleDestinationInput()
{
    auto* Game=Mode();
    if(!PlayerOwner||!Game||Game->Phase!=ERoguePhase::Preparation||!Game->bSanctuaryMenuOpen||PreparationTab!=0||IsKeywordInputBlocked())return false;
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Left)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder))
    {StepDestination(-1);return true;}
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Right)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder))
    {StepDestination(1);return true;}
    return false;
}

void ARogueHUD::DrawEmbark(ARogueGameMode* Game,URogueProgression* Progression)
{
    using namespace RogueSelectionStyle;
    if(!Game||!Progression)return;
    const FName Preview=DestinationPreviewMap.IsNone()?Game->SelectedMapId:DestinationPreviewMap;
    const auto& Catalog=RogueDestinationLayout::Catalog();
    const int32 SelectedIndex=RogueDestinationLayout::Index(Preview);
    const auto& Destination=Catalog[SelectedIndex];
    const bool Unlocked=Progression->IsExpeditionUnlocked(Destination.Id);
    const bool Pending=Progression->HasAnyPendingReroll();
    DrawMenuBackdrop(3);
    Button(TEXT("CloseSanctuary"),TEXT("BACK"),62,40,160,40);
    Button(TEXT("Tab6"),TEXT("DIFFICULTY"),1168,40,210,40);
    constexpr float X=190,Y=174,W=1060,H=518;
    // Each portal is a distinct destination and a real selectable hit region.
    // Additional chapters occupy subsequent pages of three, without duplicates.
    const int32 First=(SelectedIndex/3)*3,VisibleCount=FMath::Min(3,Catalog.Num()-First);
    constexpr float Gap=18.f,Opening=(W-Gap*2.f)/3.f,Inset=7.f,PhotoHeight=H-76.f;
    const float FirstX=X+(W-(VisibleCount*Opening+(VisibleCount-1)*Gap))*.5f;
    const float PhotoWidth=Opening-Inset*2.f;
    const float UVWidth=(PhotoWidth/PhotoHeight)/(16.f/9.f);
    for(int32 I=0;I<VisibleCount;++I)
    {
        const int32 Index=First+I;const auto& Entry=Catalog[Index];
        const float Left=FirstX+I*(Opening+Gap);
        const bool Selected=Index==SelectedIndex,Available=Progression->IsExpeditionUnlocked(Entry.Id);
        const FBox2D Bounds(FVector2D(Left,Y),FVector2D(Left+Opening,Y+H));
        const bool Hover=Bounds.IsInsideOrOn(Pointer);
        SelectionFrame(Left,Y,Opening,H,Hover,Selected,true,Bronze,5);
        // Preserve each source's projection with a portrait crop. These centers
        // retain its defining river, desert arch or Causeway foundations.
        const float Center=Entry.Id==TEXT("ShoresOfStyx")?.60f:Entry.Id==TEXT("AshenDunes")?.49f:.54f;
        const float Brightness=!Available?.56f:Selected?1.08f:Hover?1.f:.82f;
        ArtRegion(Entry.Art,FVector2D(Center-UVWidth*.5f,0),FVector2D(UVWidth,1),
            Left+Inset,Y+Inset,PhotoWidth,PhotoHeight,FLinearColor(Brightness,Brightness,Brightness,1));
        Label(Entry.Name,Left+Opening*.5f,Y+H-55.f,18,Selected?Gold:Available?Ivory:Muted,Opening-30.f,true,43,true);
        SelectionFrame(Left,Y,Opening,H,Hover,Selected,true,Bronze,5,false);
        AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,
            FName(*(TEXT("Expedition_")+Entry.Id.ToString())),true,5);
    }
    Button(TEXT("DestinationPrev"),TEXT("<"),190,731,60,48);
    Button(TEXT("DestinationNext"),TEXT(">"),1190,731,60,48);
    Label(Destination.Name,720,733,28,Ivory,880,true,45,true);
    if(!Unlocked)Label(Destination.Requirement,720,790,14,Muted,950,true,29);
    else if(Pending)Label(TEXT("Resolve your pending Forge choice before entering."),720,790,14,Gold,950,true,29);
    Button(Pending?TEXT("ResumeForge"):TEXT("Start"),Pending?TEXT("REVIEW FORGE CHOICE"):TEXT("ENTER"),500,830,440,45,Pending||Unlocked,true);
}
