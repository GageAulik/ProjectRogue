#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"

namespace RogueSanctuaryUI
{
    const FLinearColor Ivory(.93f,.86f,.69f,1), Muted(.50f,.54f,.46f,1), Gold(.83f,.58f,.25f,1);
    const FLinearColor Teal(.16f,.65f,.51f,1), Rule(.16f,.20f,.15f,1), Bronze(.43f,.27f,.105f,1);
}

void ARogueHUD::DrawCharacters(URogueProgression* Progression)
{
    using namespace RogueSanctuaryUI;
    if(!Progression) return;
    const TArray<const URogueCharacterDefinition*> Characters=Progression->GetAvailableCharacters();
    const int32 Count=FMath::Min(4,Characters.Num());
    const int32 DodgeCapacity=GetDefault<ARogueHero>()->GetMaxDodgeCharges();
    constexpr float CardWidth=636.f,CardHeight=306.f,TextInset=184.f,TextWidth=428.f;
    for(int32 I=0;I<Count;++I)
    {
        const URogueCharacterDefinition* Character=Characters[I]; if(!Character) continue;
        const float X=72+(I%2)*660.f,Y=182+(I/2)*330.f;
        const bool bActive=Progression->GetActiveCharacterId()==Character->CharacterId;
        const FLinearColor Accent=Character->CharacterId==TEXT("Hecate")?FLinearColor(.66f,.48f,.86f,1):
            Character->CharacterId==TEXT("Atalanta")?FLinearColor(.31f,.72f,.53f,1):
            Character->CharacterId==TEXT("StyxWolf")?FLinearColor(.48f,.70f,.81f,1):Gold;
        // Compact landscape panels leave real reading width at 135% text scale.
        // The imported frame keeps fixed, thin corners instead of stretching a tall crest.
        Rect(X+3,Y+3,CardWidth-6,CardHeight-6,FLinearColor(.014f,.020f,.020f,.96f));
        ArtFrame(TEXT("StonePanel"),96.f,10.f,X,Y,CardWidth,CardHeight,
            bActive?FLinearColor(1.18f,1.09f,.88f,1):FLinearColor(.82f,.88f,.86f,1));
        Line(X+TextInset,Y+91,X+CardWidth-24,Y+91,Accent,.9f);
        Label(FString::Printf(TEXT("%s · Level %d"),*Character->DisplayName.ToString(),Progression->GetCharacterLevel(Character->CharacterId)),X+TextInset,Y+21,21,Ivory,TextWidth,false,43,true);
        Label(URogueProgression::WeaponName(Character->PrimaryWeapon).ToUpper()+TEXT(" SPECIALIST"),X+TextInset,Y+64,12,Accent,TextWidth,false,26,true);
        CharacterPortrait(Character->CharacterId,X+24,Y+72,144,170);
        const FRogueStats& Base=Character->BaseStats;
        Label(FString::Printf(TEXT("%.0f HEALTH"),Base.MaxHealth),X+96,Y+250,12,Gold,148,true,25);
        Label(FString::Printf(TEXT("%d DODGE CHARGE%s"),DodgeCapacity,DodgeCapacity==1?TEXT(""):TEXT("S")),X+96,Y+276,11,Muted,156,true,24);
        Label(Character->Description.ToString(),X+TextInset,Y+103,15,Ivory,TextWidth,false,137);
        Button(FName(*(TEXT("Character_")+Character->CharacterId.ToString())),bActive?TEXT("SELECTED"):TEXT("CHOOSE CHARACTER"),
            X+TextInset,Y+253,TextWidth,40,!bActive&&!Progression->HasAnyPendingReroll(),true);
    }
}
