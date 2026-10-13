#include "RogueHUD.h"
#include "RogueScarcityItems.h"
#include "RogueProgression.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"

void ARogueHUD::DrawScarcityArtAudit()
{
    const FLinearColor Ivory(.93f,.88f,.77f,1),Muted(.62f,.66f,.65f,1);
    Rect(0,0,1440,900,RogueSelectionStyle::PanelFill);
    Label(TEXT("SCARCITY ART REVIEW"),720,24,26,Ivory,1300,true,45);
    Label(TEXT("Existing helm reference"),155,78,15,Muted,250,true,30);
    Label(TEXT("New items: 32 / 64 / 48-unit display sizes; matching 32px detail budget"),875,78,15,Muted,1050,true,30);
    const FName Helms[]={TEXT("CorinthianHelm"),TEXT("OracleHood"),TEXT("LaurelCirclet"),TEXT("WolfguardHelm")};
    const TCHAR* Heroes[]={TEXT("Hoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("Keiana")};
    const auto& Items=RogueScarcityItems::Catalog();
    for(int32 Row=0;Row<4;++Row)
    {
        const float Y=127.f+Row*172.f;
        Label(Heroes[Row],155,Y,18,Ivory,260,true,30);
        ThemeFrame(ERogueUIFrameRole::Slot,119,Y+40,72,72);Icon(Helms[Row],123,Y+44,64);
        ThemeSlotRim(119,Y+40,72,URogueProgression::RarityColor(ERogueRarity::Common));
        Line(286,Y+8,286,Y+141,FLinearColor(.28f,.25f,.16f,1),1.f);
        for(int32 Col=0;Col<4;++Col)
        {
            const int32 Index=Row*4+Col;if(!Items.IsValidIndex(Index))continue;
            const auto& Item=Items[Index];const float X=424.f+Col*254.f;
            const FLinearColor Rarity=URogueProgression::RarityColor(Item.Rarity);
            Label(Item.Rarity==ERogueRarity::Legendary?TEXT("LEGENDARY"):TEXT("UNIQUE"),X,Y,12,Rarity,235,true,25);
            ThemeFrame(ERogueUIFrameRole::Slot,X-36,Y+40,72,72);Icon(Item.Id,X-32,Y+44,64);
            ThemeSlotRim(X-36,Y+40,72,Rarity);
            Icon(Item.Id,X-108,Y+60,32);Icon(Item.Id,X+55,Y+52,48);
            Label(Item.Name,X,Y+121,15,Ivory,238,true,39);
        }
    }
    if(!Items.IsEmpty())
    {
        Label(TEXT("Small-size review: 32 / 48"),515,818,13,Muted,320,true,29);
        Icon(Items[0].Id,695,815,32);Icon(Items[0].Id,770,807,48);
    }
    Label(TEXT("Original generated artwork / isolated review profile"),720,867,12,Muted,1320,true,26);
}
