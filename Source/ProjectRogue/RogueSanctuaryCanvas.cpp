#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "RogueAnimationProfile.h"
#include "RogueNumberFormatting.h"
#include "RogueSelectionStyle.h"
#include "RogueCampfireArt.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "RenderUtils.h"
#include "HAL/PlatformTime.h"

namespace RogueCampfireUI
{
constexpr int32 PerPage=4;
const FLinearColor Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold;
FString AbilityLabel(FName Id,const TCHAR* Fallback)
{
    if(Id.IsNone())return Fallback;
    const FString Source=Id.ToString();FString Result;
    for(int32 Index=0;Index<Source.Len();++Index)
    {
        const TCHAR Character=Source[Index];
        if(Character==TEXT('_')||Character==TEXT('.')){Result+=TEXT(" ");continue;}
        if(Index>0&&FChar::IsUpper(Character)&&(FChar::IsLower(Source[Index-1])||FChar::IsDigit(Source[Index-1])))Result+=TEXT(" ");
        Result.AppendChar(Character);
    }
    return Result;
}
FString DodgeName(FName Id)
{
    if(Id==TEXT("Blink"))return TEXT("Blink");
    if(Id==TEXT("SwiftStep"))return TEXT("Swift Step");
    if(Id==TEXT("WolfLunge"))return TEXT("Wolf Lunge");
    if(Id==TEXT("Roll"))return TEXT("Roll");
    return AbilityLabel(Id,TEXT("Dodge"));
}
FString SignatureName(const URogueCharacterDefinition* Character)
{
    if(Character->SignatureAbilityId==TEXT("HexPulse"))return TEXT("Hex burst");
    if(Character->SignatureAbilityId==TEXT("Windborne"))return TEXT("Windborne");
    if(Character->SignatureAbilityId==TEXT("ExilesFang"))return TEXT("Exile's Fang");
    if(Character->CharacterId==TEXT("FallenHoplite"))return TEXT("Regeneration");
    return AbilityLabel(Character->SignatureAbilityId,TEXT("Basic attack"));
}
int32 PowerArt(FName Id,int32 Fallback)
{
    const int32 Index=URogueDivinity::FindPower(Id);const auto& Definitions=URogueDivinity::GetDefinitions();
    return Definitions.IsValidIndex(Index)?Definitions[Index].IconIndex:Fallback;
}
TArray<FVector2D> PosePolygon(const FRogueAnimationFrame& Frame,FVector2D Minimum,FVector2D Maximum)
{
    TArray<FVector2D> Polygon={Minimum,FVector2D(Maximum.X,Minimum.Y),Maximum,FVector2D(Minimum.X,Maximum.Y)};
    // Match the live animation's measured alpha envelope; a frame rectangle
    // alone can include a weapon belonging to a neighboring pose.
    for(const FVector4& Plane:Frame.ClipPlanes)
    {
        if(Plane.W<.5f||Polygon.IsEmpty())continue;
        TArray<FVector2D> Clipped;FVector2D Previous=Polygon.Last();
        double PreviousDistance=Plane.Z-Plane.X*Previous.X-Plane.Y*Previous.Y;
        for(const FVector2D& Current:Polygon)
        {
            const double Distance=Plane.Z-Plane.X*Current.X-Plane.Y*Current.Y;
            if((PreviousDistance>=0)!=(Distance>=0))
            {
                const double Span=PreviousDistance-Distance;
                if(FMath::Abs(Span)>UE_DOUBLE_SMALL_NUMBER)Clipped.Add(FMath::Lerp(Previous,Current,PreviousDistance/Span));
            }
            if(Distance>=0)Clipped.Add(Current);
            Previous=Current;PreviousDistance=Distance;
        }
        Polygon=MoveTemp(Clipped);
    }
    return Polygon;
}
}

void ARogueHUD::DrawCharacterIdle(const URogueCharacterDefinition* Character,float FootX,float FootY,float MaxWidth,float MaxHeight,float Time,FLinearColor Tint)
{
    if(!Character||!Canvas)return;
    const FName ProfileId=Character->AnimationProfileId;
    URogueAnimationProfile* Animation=PortraitProfiles.FindRef(ProfileId);
    if(!Animation){Animation=URogueAnimationProfile::Resolve(ProfileId);if(Animation)PortraitProfiles.Add(ProfileId,Animation);}
    if(!Animation)return;
    UTexture2D* Texture=Animation->Texture.LoadSynchronous();const auto* Clip=Animation->FindClip(ERogueAnimationState::Idle);
    if(!Texture||!Texture->GetResource()||!Clip)return;
    double Left=0,Right=0,Top=0,Bottom=0;
    for(int32 Index=0;Index<Clip->FrameCount;++Index)
    {
        const auto Frame=Animation->GetFrameLayout(Clip->FirstFrame+Index);
        Left=FMath::Max(Left,(Frame.Anchor.X-Frame.UVMin.X)*Texture->GetSizeX());
        Right=FMath::Max(Right,(Frame.UVMax.X-Frame.Anchor.X)*Texture->GetSizeX());
        Top=FMath::Max(Top,(Frame.Anchor.Y-Frame.UVMin.Y)*Texture->GetSizeY());
        Bottom=FMath::Max(Bottom,(Frame.UVMax.Y-Frame.Anchor.Y)*Texture->GetSizeY());
    }
    // The approved cast shares a native pixel grid. A long blade occupies more
    // space; it must not make its owner smaller than the other gathered heroes.
    const double Scale=Animation->HasAuthoredPixelScale()?2.:
        FMath::Min(double(MaxWidth)/FMath::Max(1.,Left+Right),double(MaxHeight)/FMath::Max(1.,Top+Bottom));
    const auto Frame=Animation->GetFrameLayout(Clip->FrameAt(Time));
    const double Facing=FootX>720.f?-1.:1.;
    const auto Pixel=[&](FVector2D UV)
    {
        const FVector2D Offset((UV.X-Frame.Anchor.X)*Texture->GetSizeX()*Scale,(UV.Y-Frame.Anchor.Y)*Texture->GetSizeY()*Scale);
        return UIOrigin+(FVector2D(FootX,FootY)+FVector2D(Offset.X*Facing,Offset.Y))*UIScale;
    };
    // Only the upper, fire-facing sprite catches the flickering amber light.
    // Texture alpha and measured pose clipping keep the surrounding face clean.
    const FVector2D Span=Frame.UVMax-Frame.UVMin;
    const FVector2D Head(Character->CharacterId==TEXT("StyxWolf")?.76:.53,Character->CharacterId==TEXT("StyxWolf")?.39:.30);
    const double LightClock=FMath::Fmod(FPlatformTime::Seconds(),3600.);
    const double Flicker=.92+.06*FMath::Sin(LightClock*11.)+.02*FMath::Sin(LightClock*17.);
    const FVector2D HeadPixel=Pixel(Frame.UVMin+Span*Head);
    const FVector2D FirePixel=UIOrigin+FVector2D(720,375)*UIScale;
    const double Reach=FMath::Clamp(1.-(HeadPixel-FirePixel).Size()/(520.*UIScale),0.,1.);
    const auto LitColor=[&](FVector2D UV)
    {
        const FVector2D P=(UV-Frame.UVMin)/Span;
        const double Weight=FMath::Exp(-FMath::Square((P.X-Head.X)/.29)-FMath::Square((P.Y-Head.Y)/.20));
        const double Light=Weight*Reach*Flicker;
        return FLinearColor(Tint.R+Light*.34,Tint.G+Light*.12,FMath::Max(0.,Tint.B-Light*.16),Tint.A);
    };
    TArray<FCanvasUVTri> Triangles;
    for(int32 Row=0;Row<8;++Row)for(int32 Column=0;Column<8;++Column)
    {
        const auto Polygon=RogueCampfireUI::PosePolygon(Frame,Frame.UVMin+Span*FVector2D(Column/8.,Row/8.),Frame.UVMin+Span*FVector2D((Column+1)/8.,(Row+1)/8.));
        for(int32 Index=1;Index<Polygon.Num()-1;++Index)
        {
            FCanvasUVTri Tri;Tri.V0_Pos=Pixel(Polygon[0]);Tri.V1_Pos=Pixel(Polygon[Index]);Tri.V2_Pos=Pixel(Polygon[Index+1]);
            Tri.V0_UV=Polygon[0];Tri.V1_UV=Polygon[Index];Tri.V2_UV=Polygon[Index+1];
            Tri.V0_Color=LitColor(Polygon[0]);Tri.V1_Color=LitColor(Polygon[Index]);Tri.V2_Color=LitColor(Polygon[Index+1]);Triangles.Add(Tri);
        }
    }
    if(Triangles.IsEmpty())return;
    FCanvasTriangleItem Item(Triangles,Texture->GetResource());Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
}

void ARogueHUD::DrawCharacters(URogueProgression* Progression)
{
    using namespace RogueCampfireUI;if(!Progression||!Canvas)return;
    const auto Characters=Progression->GetAvailableCharacters();if(Characters.IsEmpty())return;
    const auto Find=[&](FName Id){return Characters.IndexOfByPredicate([Id](const auto* Character){return Character&&Character->CharacterId==Id;});};
    if(Find(CharacterPreviewId)==INDEX_NONE)ResetCharacterPreview();
    const int32 PreviewIndex=FMath::Max(0,Find(CharacterPreviewId));const auto* Preview=Characters[PreviewIndex];
    const int32 Pages=FMath::DivideAndRoundUp(Characters.Num(),PerPage);
    CharacterRosterPage=FMath::Clamp(PreviewIndex/PerPage,0,Pages-1);
    const int32 First=CharacterRosterPage*PerPage,Count=FMath::Min(PerPage,Characters.Num()-First);
    const bool Pending=Progression->HasAnyPendingReroll(),Active=CharacterPreviewId==Progression->GetActiveCharacterId();
    // The interface clock keeps real idle clips and fire moving without combat.
    const float Clock=float(FMath::Fmod(FPlatformTime::Seconds(),3600.));
    DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Canvas->SizeY);
    // Preserve the complete approved silhouette instead of stretching its
    // lanterns, cloth and side ornaments around the old narrow panel.
    ThemeFrame(ERogueUIFrameRole::Menu,105,116,1230,729);
    MenuHeading(TEXT("Campfire"),FString(),720,22,880);
    if(Pages>1)
    {
        Button(TEXT("CharacterRosterPrev"),TEXT("<"),225,275,43,36,CharacterRosterPage>0);
        Button(TEXT("CharacterRosterNext"),TEXT(">"),1172,275,43,36,CharacterRosterPage+1<Pages);
        Label(FString::Printf(TEXT("%d / %d"),CharacterRosterPage+1,Pages),720,185,12,Muted,150,true,24);
    }
    const float Flicker=.92f+.06f*FMath::Sin(Clock*11.f)+.02f*FMath::Sin(Clock*17.f);
    const auto Glow=[&](FVector2D Center,FVector2D Radius,float Strength)
    {
        TArray<FCanvasUVTri> Triangles;
        for(int32 I=0;I<40;++I)
        {
            const float A=I*2.f*PI/40.f,B=(I+1)*2.f*PI/40.f;
            FCanvasUVTri Tri;Tri.V0_Pos=UIOrigin+Center*UIScale;
            Tri.V1_Pos=UIOrigin+(Center+FVector2D(FMath::Cos(A)*Radius.X,FMath::Sin(A)*Radius.Y))*UIScale;
            Tri.V2_Pos=UIOrigin+(Center+FVector2D(FMath::Cos(B)*Radius.X,FMath::Sin(B)*Radius.Y))*UIScale;
            Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=FVector2D(.5,.5);
            Tri.V0_Color=FLinearColor(.48f,.18f,.025f,Strength*Flicker);
            Tri.V1_Color=Tri.V2_Color=FLinearColor(.48f,.18f,.025f,0);Triangles.Add(Tri);
        }
        FCanvasTriangleItem Item(Triangles,GWhiteTexture);Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
    };
    Glow(FVector2D(720,382),FVector2D(230,51),.25f);
    Glow(FVector2D(720,340),FVector2D(235,105),.09f);
    if(!Pointer.Equals(CharacterLastPointer,.5f))bCharacterKeyboardFocus=false;
    CharacterLastPointer=Pointer;
    // Shallow semicircle spacing supports future roster pages without new
    // hardcoded slots, character identities or save records.
    for(int32 Slot=0;Slot<Count;++Slot)
    {
        const auto* Character=Characters[First+Slot];if(!Character)continue;
        const double Fraction=Count==1?.5:double(Slot)/(Count-1);
        const double Angle=FMath::Lerp(-PI*.38,PI*.38,Fraction);
        const FVector2D Foot(720+FMath::Sin(Angle)*280,344-FMath::Cos(Angle)*78);
        const FBox2D Bounds(Foot-FVector2D(59,119),Foot+FVector2D(59,35));
        const bool Focus=CharacterPreviewId==Character->CharacterId,Hover=Bounds.IsInsideOrOn(Pointer);
        const bool Played=Progression->GetActiveCharacterId()==Character->CharacterId;
        if(Focus||Hover)
        {
            Line(Foot.X-28,Foot.Y+8,Foot.X,Foot.Y+14,Focus?Gold:Muted,2.f);
            Line(Foot.X,Foot.Y+14,Foot.X+28,Foot.Y+8,Focus?Gold:Muted,2.f);
        }
        DrawCharacterIdle(Character,Foot.X,Foot.Y,96,106,Clock+Slot*.19f,
            Focus?FLinearColor(1.12f,1.06f,.93f,1):Hover?FLinearColor::White:FLinearColor(.72f,.74f,.76f,1));
        if(Played)Label(TEXT("SELECTED"),Foot.X,Foot.Y+21,9,Gold,112,true,MeasureLineHeight(9.f,true)+2.f,true);
        AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,FName(*(TEXT("CharacterPreview_")+Character->CharacterId.ToString())),true,5);
    }
    const auto LoadCampfire=[&](FName Key,const TCHAR* Path)
    {
        if(!UIArt.FindRef(Key))if(auto* Texture=LoadObject<UTexture2D>(nullptr,Path))UIArt.Add(Key,Texture);
        return UIArt.FindRef(Key).Get();
    };
    auto* HearthTexture=LoadCampfire(TEXT("CampfireHearth"),RogueCampfireArt::HearthTexture);
    auto* FlameTexture=LoadCampfire(TEXT("CampfireFlameSource"),RogueCampfireArt::FlameTexture);
    auto* LoopTexture=LoadCampfire(TEXT("CampfireFlameLoop"),RogueCampfireArt::LoopTexture);
    const int32 FireFrame=LoopTexture?RogueCampfireArt::FrameAt(FPlatformTime::Seconds()):0;
    constexpr double FireScale=112./59.;
    const FVector2D HearthFoot(720,399);
    const auto DrawCampfireImage=[&](UTexture2D* Texture,const RogueCampfireArt::FImage& Image,FVector2D Foot)
    {
        if(!Texture||!Texture->GetResource())return;
        const int32 Width=FMath::RoundToInt(Image.NativeSize.X),Height=FMath::RoundToInt(Image.NativeSize.Y);
        const FVector2D TopLeft=Foot-Image.NativeSize*Image.Pivot*FireScale;
        const FLinearColor Crop=Image.Crop();TArray<FCanvasUVTri> Triangles;Triangles.Reserve(Width*Height*2);
        // Sample one constant texel per logical pixel, exactly like the world
        // material. The menu cannot expose finer source pixels than the lobby.
        for(int32 Y=0;Y<Height;++Y)for(int32 X=0;X<Width;++X)
        {
            const FVector2D A=UIOrigin+(TopLeft+FVector2D(X,Y)*FireScale)*UIScale;
            const FVector2D B=A+FVector2D(FireScale,FireScale)*UIScale;
            const FVector2D UV(Crop.R+(X+.5)/Width*Crop.B,Crop.G+(Y+.5)/Height*Crop.A);
            FCanvasUVTri First,Second;
            First.V0_Pos=A;First.V1_Pos=FVector2D(B.X,A.Y);First.V2_Pos=B;
            Second.V0_Pos=A;Second.V1_Pos=B;Second.V2_Pos=FVector2D(A.X,B.Y);
            First.V0_UV=First.V1_UV=First.V2_UV=Second.V0_UV=Second.V1_UV=Second.V2_UV=UV;
            First.V0_Color=First.V1_Color=First.V2_Color=Second.V0_Color=Second.V1_Color=Second.V2_Color=FLinearColor::White;
            Triangles.Add(First);Triangles.Add(Second);
        }
        FCanvasTriangleItem Item(Triangles,Texture->GetResource());Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
    };
    DrawCampfireImage(HearthTexture,RogueCampfireArt::Hearth(),HearthFoot);
    DrawCampfireImage(FireFrame==0?FlameTexture:LoopTexture,RogueCampfireArt::Flame(FireFrame),
        HearthFoot+RogueCampfireArt::FlameOffsetFromHearth()*FireScale);
    Line(242,436,1198,436,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.65f),1.f);
    // The live selected hero above supplies the portrait; keep the identity
    // and description centered in the quieter reading area below the hearth.
    constexpr float IdentityWidth=680.f;
    float NameSize=27.f;
    while(NameSize>16.f&&(MeasureLabel(Preview->DisplayName.ToString(),NameSize,true)>IdentityWidth||MeasureLineHeight(NameSize,true)>42.f))NameSize-=.5f;
    Label(Preview->DisplayName.ToString(),720,477-MeasureLineHeight(NameSize,true)*.5f,NameSize,Ivory,IdentityWidth,true,42,true);
    const FString Subtitle=FString::Printf(TEXT("%s  /  Level %d"),*URogueProgression::WeaponName(Preview->PrimaryWeapon),Progression->GetCharacterLevel(Preview->CharacterId));
    float SubtitleSize=14.f;
    while(SubtitleSize>10.f&&(MeasureLabel(Subtitle,SubtitleSize)>IdentityWidth||MeasureLineHeight(SubtitleSize)>26.f))SubtitleSize-=.5f;
    Label(Subtitle,720,516-MeasureLineHeight(SubtitleSize)*.5f,SubtitleSize,Muted,IdentityWidth,true,26);
    BeginKeywordSource(TEXT("CharacterDescription"),Preview->DisplayName.ToString(),FBox2D(FVector2D(330,547),FVector2D(1110,629)),Preview->Description.ToString());
    float DescriptionSize=16.f;
    while(DescriptionSize>11.f&&MeasureKeywordTextHeight(Preview->Description.ToString(),780,DescriptionSize,false)>78.f)DescriptionSize-=.5f;
    Label(Preview->Description.ToString(),720,548,DescriptionSize,Ivory,780,true,80,false,true);EndKeywordSource();
    Line(300,637,1140,637,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.5f),1.f);
    const int32 WeaponIcon=Preview->PrimaryWeapon==ERogueWeapon::Spear?99:Preview->PrimaryWeapon==ERogueWeapon::Bow?98:Preview->PrimaryWeapon==ERogueWeapon::Staff?100:101;
    struct FTrait{FString Label,Value,Detail;int32 Icon;};
    const FTrait Traits[]={
        {TEXT("Life"),RogueNumberFormatting::Whole(Preview->BaseStats.MaxHealth),TEXT("Base maximum Life before equipment and talents."),PowerArt(TEXT("Bulwark"),26)},
        {TEXT("Stamina"),RogueNumberFormatting::Whole(Preview->BaseStats.MaxStamina),TEXT("Base Stamina before equipment and talents; improves dodge recharge."),PowerArt(TEXT("QuickHands"),45)},
        {TEXT("Dodge"),DodgeName(Preview->DodgeAbilityId),Preview->Description.ToString(),PowerArt(TEXT("Breakwater"),21)},
        {TEXT("Innate"),SignatureName(Preview),Preview->Description.ToString(),WeaponIcon}
    };
    for(int32 Index=0;Index<4;++Index)
    {
        const float X=396+Index*216.f;
        const FBox2D Bounds(FVector2D(X-88,648),FVector2D(X+88,789));
        BeginKeywordSource(FName(*FString::Printf(TEXT("CharacterTrait%d"),Index)),Traits[Index].Label,Bounds,Traits[Index].Value+TEXT("\n")+Traits[Index].Detail);
        // Neutral trait diamonds have their own fit: the icon remains upright
        // and its full silhouette stays clear of the narrower inner opening.
        TraitDiamondFrame(X-42,650,84);
        DiamondPowerIcon(Traits[Index].Icon,X-27,665,54);
        float TraitLabelSize=11.f,TraitValueSize=12.f;
        while(TraitLabelSize>9.f&&(MeasureLabel(Traits[Index].Label,TraitLabelSize,true)>134.f||MeasureLineHeight(TraitLabelSize,true)>22.f))TraitLabelSize-=.5f;
        while(TraitValueSize>9.f&&(MeasureLabel(Traits[Index].Value,TraitValueSize)>144.f||MeasureLineHeight(TraitValueSize)>26.f))TraitValueSize-=.5f;
        Label(Traits[Index].Label,X,747-MeasureLineHeight(TraitLabelSize,true)*.5f,TraitLabelSize,Muted,134,true,22,true);
        Label(Traits[Index].Value,X,776-MeasureLineHeight(TraitValueSize)*.5f,TraitValueSize,Ivory,144,true,26);EndKeywordSource();
    }
    Button(TEXT("CloseSanctuary"),TEXT("BACK  [TAB]"),214,804,188,44);
    Button(TEXT("CharacterSelect"),Active?TEXT("SELECTED"):TEXT("SELECT"),506,804,428,51,!Active&&!Pending,true);
    const FString Navigation=Pending?TEXT("Resolve your pending Forge choice to change characters."):TEXT("Click a character to preview  /  Arrows or D-pad  /  Enter or A to select");
    float NavigationSize=Pending?12.f:11.f;
    while(NavigationSize>9.f&&(MeasureLabel(Navigation,NavigationSize)>1110.f||MeasureLineHeight(NavigationSize)>25.f))NavigationSize-=.5f;
    Label(Navigation,720,879-MeasureLineHeight(NavigationSize)*.5f,NavigationSize,Pending?Gold:Muted,1110,true,25);
}
