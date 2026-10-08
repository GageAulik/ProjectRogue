#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"
#include "RogueAudio.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace RogueCharacterMenu
{
constexpr int32 PerPage=4;
int32 Index(const TArray<const URogueCharacterDefinition*>& Characters,FName Id)
{return Characters.IndexOfByPredicate([Id](const auto* Character){return Character&&Character->CharacterId==Id;});}
}

void ARogueHUD::ResetCharacterPreview()
{
    const auto* P=Profile();const auto Characters=URogueProgression::GetAvailableCharacters();
    CharacterPreviewId=P?P->GetActiveCharacterId():NAME_None;
    int32 Index=RogueCharacterMenu::Index(Characters,CharacterPreviewId);
    if(Index==INDEX_NONE&&!Characters.IsEmpty()){Index=0;CharacterPreviewId=Characters[0]->CharacterId;}
    CharacterRosterPage=FMath::Max(0,Index)/RogueCharacterMenu::PerPage;
    bCharacterKeyboardFocus=false;CharacterLastPointer=FVector2D(-1000,-1000);
}

void ARogueHUD::StepCharacterPreview(int32 Direction)
{
    const auto Characters=URogueProgression::GetAvailableCharacters();if(Characters.IsEmpty())return;
    const int32 Index=FMath::Max(0,RogueCharacterMenu::Index(Characters,CharacterPreviewId));
    const int32 Next=(Index+(Direction<0?Characters.Num()-1:1))%Characters.Num();
    CharacterPreviewId=Characters[Next]->CharacterId;CharacterRosterPage=Next/RogueCharacterMenu::PerPage;
    bCharacterKeyboardFocus=true;ClearKeywordInspection();
}

void ARogueHUD::StepCharacterRosterPage(int32 Direction)
{
    const auto Characters=URogueProgression::GetAvailableCharacters();if(Characters.IsEmpty())return;
    const int32 Pages=FMath::DivideAndRoundUp(Characters.Num(),RogueCharacterMenu::PerPage);
    const int32 Next=FMath::Clamp(CharacterRosterPage+(Direction<0?-1:1),0,Pages-1);
    if(Next==CharacterRosterPage)return;
    const int32 Current=FMath::Max(0,RogueCharacterMenu::Index(Characters,CharacterPreviewId));
    const int32 Index=FMath::Min(Characters.Num()-1,Next*RogueCharacterMenu::PerPage+Current%RogueCharacterMenu::PerPage);
    CharacterPreviewId=Characters[Index]->CharacterId;CharacterRosterPage=Next;bCharacterKeyboardFocus=true;
    ClearKeywordInspection();
}

bool ARogueHUD::HandleCharacterMenuClick(const FString& Id,URogueProgression* Progression)
{
    auto* Game=Mode();
    if(!Progression||!Game||Game->Phase!=ERoguePhase::Preparation||!Game->bSanctuaryMenuOpen||PreparationTab!=4||
        IsKeywordInputBlocked()||IsStartupTelemetryInputBlocked())return false;
    if(Id==TEXT("CharacterRosterPrev")||Id==TEXT("CharacterRosterNext"))
    {StepCharacterRosterPage(Id==TEXT("CharacterRosterPrev")?-1:1);return true;}
    if(Id.StartsWith(TEXT("CharacterPreview_"))||Id.StartsWith(TEXT("Character_")))
    {
        const FName Target(*Id.Mid(Id.StartsWith(TEXT("CharacterPreview_"))?17:10));
        const auto Characters=Progression->GetAvailableCharacters();const int32 Index=RogueCharacterMenu::Index(Characters,Target);
        if(Index==INDEX_NONE)return false;
        CharacterPreviewId=Target;CharacterRosterPage=Index/RogueCharacterMenu::PerPage;bCharacterKeyboardFocus=false;
        ClearKeywordInspection();return true;
    }
    if(Id!=TEXT("CharacterSelect"))return false;
    // Previewing never changes the played character or clears a Forge choice.
    // Mouse, keyboard and controller all commit this same guarded action.
    if(Progression->HasAnyPendingReroll()||CharacterPreviewId==Progression->GetActiveCharacterId())return true;
    const auto Characters=Progression->GetAvailableCharacters();
    if(RogueCharacterMenu::Index(Characters,CharacterPreviewId)==INDEX_NONE)return true;
    if(Progression->SelectCharacter(CharacterPreviewId))
    {
        InspectedCharacterId=Progression->GetActiveCharacterId();RefreshEquipmentView();
        SelectInventoryItem(FGuid());InvalidateInventoryView();ItemPage=0;
        bTalentViewInitialized=false;SelectedTalent=INDEX_NONE;
        if(IsValid(Game->Hero))Game->Hero->RefreshStats();
    }
    return true;
}

bool ARogueHUD::HandleCharacterMenuInput()
{
    const auto* Game=Mode();
    if(!PlayerOwner||!Game||Game->Phase!=ERoguePhase::Preparation||!Game->bSanctuaryMenuOpen||PreparationTab!=4||
        IsKeywordInputBlocked()||IsStartupTelemetryInputBlocked())return false;
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Left)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))
    {StepCharacterPreview(-1);FRogueAudio::Play(this,TEXT("UIHover"));return true;}
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Right)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right))
    {StepCharacterPreview(1);FRogueAudio::Play(this,TEXT("UIHover"));return true;}
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::PageUp)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder))
    {StepCharacterRosterPage(-1);FRogueAudio::Play(this,TEXT("UIHover"));return true;}
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::PageDown)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder))
    {StepCharacterRosterPage(1);FRogueAudio::Play(this,TEXT("UIHover"));return true;}
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Enter)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
    {
        const auto* P=Profile();const bool Enabled=P&&!P->HasAnyPendingReroll()&&CharacterPreviewId!=P->GetActiveCharacterId();
        HandleCharacterMenuClick(TEXT("CharacterSelect"),Profile());
        if(Enabled)FRogueAudio::Play(this,TEXT("UIClick"));return true;
    }
    return false;
}
