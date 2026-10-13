#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueRunReport.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueAudio.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"

namespace RogueResults
{
    const FLinearColor Ivory(.93f,.86f,.73f,1),Muted(.55f,.58f,.55f,1),Gold(.83f,.58f,.25f,1),Teal(.23f,.69f,.61f,1),Red(.86f,.34f,.30f,1);
    constexpr int32 GallerySize=12,DamagePageSize=7;
    FString Clock(float Time) { const int32 S=FMath::Max(0,FMath::FloorToInt(Time)); return FString::Printf(TEXT("%02d:%02d"),S/60,S%60); }
    FString Number(double Value) { return FText::AsNumber(FMath::RoundToInt64(Value)).ToString(); }
    FString Healing(double Value)
    {
        FNumberFormattingOptions Format;Format.MinimumFractionalDigits=1;Format.MaximumFractionalDigits=1;
        return FText::AsNumber(Value,&Format).ToString();
    }
    FString Chapter(FName Id)
    {
        if(Id==TEXT("MourningCauseway"))return TEXT("The Mourning Causeway");
        if(Id==TEXT("AshenDunes"))return TEXT("The Ashen Dunes");
        if(Id==TEXT("ShoresOfStyx"))return TEXT("The Shores of Styx");
        return TEXT("Expedition");
    }
    FString Conclusion(const FRogueRunSummary& Run)
    {
        if(Run.bVictory)
        {
            if(Run.MapId==TEXT("MourningCauseway"))return TEXT("You defeated Aeacus.");
            if(Run.MapId==TEXT("AshenDunes"))return TEXT("You defeated Talos.");
            if(Run.MapId==TEXT("ShoresOfStyx"))return TEXT("You defeated the Stygian Warden.");
            return TEXT("You defeated the guardian.");
        }
        return Run.bAbandoned?TEXT("You chose to return with your rewards."):
            Run.CauseOfDeath.IsEmpty()?TEXT("Your descent has ended."):TEXT("Final blow: ")+Run.CauseOfDeath;
    }
    ERogueWeapon Weapon(const FRogueRunSummary& Run)
    {
        for(const auto& Gear:Run.Equipment)if(Gear.Item.Slot==ERogueSlot::Weapon)return Gear.Item.WeaponType;
        return Run.CharacterId==TEXT("StyxWolf")?ERogueWeapon::Sword:Run.CharacterId==TEXT("Hecate")?ERogueWeapon::Staff:
            Run.CharacterId==TEXT("Atalanta")?ERogueWeapon::Bow:ERogueWeapon::Spear;
    }
    int32 WeaponIcon(ERogueWeapon Value) { return Value==ERogueWeapon::Bow?98:Value==ERogueWeapon::Spear?99:Value==ERogueWeapon::Staff?100:101; }
    FString WithoutTitle(FString Description,const FString& Title)
    {
        Description.RemoveFromStart(Title+TEXT("\n"));return Description;
    }
    enum class EKind : uint8 { Summary,Weapon,Power,Gear,Talent,Loot,Damage };
    struct FEntry
    {
        EKind Kind=EKind::Summary;
        int32 SourceIndex=INDEX_NONE,IconIndex=INDEX_NONE,Rank=0;
        FName Id,ItemIcon;
        FString Title,Subtitle,Detail;
        FLinearColor Color=Ivory;
    };
    FEntry PowerEntry(const FRogueRunSummary& Run,int32 Index)
    {
        const auto& Power=Run.Powers[Index];FEntry Row;
        Row.Kind=EKind::Power;Row.SourceIndex=Index;Row.Id=Power.Id;Row.Title=Power.Name;Row.Rank=Power.Rank;
        Row.Color=URogueProgression::RarityColor(Power.Rarity);
        const int32 Catalog=URogueDivinity::FindPower(Power.Id);
        if(URogueDivinity::GetDefinitions().IsValidIndex(Catalog))Row.IconIndex=URogueDivinity::GetDefinitions()[Catalog].IconIndex;
        Row.Subtitle=URogueDivinity::GetCategoryName(Power.Id)+TEXT(" / ")+Power.Deity;
        Row.Detail=URogueProgression::RarityName(Power.Rarity)+(Power.bRepeatable?FString::Printf(TEXT(" / Rank %d\n"),Power.Rank):
            FString::Printf(TEXT(" / Rank %d of %d\n"),Power.Rank,Power.MaxRank))+WithoutTitle(Power.Description,Power.Name);
        if(Power.Id==Power.ParentId&&!Power.EvolutionId.IsNone())
            if(const auto* History=Run.PowerHistory.FindByPredicate([&](const auto& H){return H.ParentId==Power.Id&&!H.EvolutionName.IsEmpty();}))
                Row.Detail+=TEXT("\n\nEvolution: ")+History->EvolutionName;
        return Row;
    }
    FEntry DamageEntry(const FRogueRunSummary& Run,int32 Index)
    {
        const auto& Damage=Run.Damage[Index];FEntry Row;Row.Kind=EKind::Damage;Row.SourceIndex=Index;
        Row.Id=Damage.SourceId;Row.Title=Damage.Name;Row.Subtitle=URogueRunReport::CategoryName(Damage.Category);
        Row.Color=Damage.Category==ERogueDamageCategory::Summon?FLinearColor(.65f,.48f,.86f):Damage.Category==ERogueDamageCategory::Power?Teal:Gold;
        Row.Detail=TEXT("Damage dealt: ")+Number(Damage.Damage)+TEXT("\nHits: ")+Number(Damage.Hits);
        Row.Detail+=TEXT("\nShare of damage: ")+FString::Printf(TEXT("%.0f%%"),Run.TotalDamage>0?100.*Damage.Damage/Run.TotalDamage:0.);
        Row.Detail+=TEXT("\nRun-average DPS: ")+(Run.Duration>0?Number(Damage.Damage/Run.Duration):TEXT("—"));
        Row.Detail+=TEXT("\n\nActual enemy health removed after resistance. Run-average DPS divides this damage by the full descent time.");
        for(ERogueDamageType Type:{ERogueDamageType::Physical,ERogueDamageType::Magic,ERogueDamageType::Fire,ERogueDamageType::Lightning,ERogueDamageType::Ice,ERogueDamageType::Earth})
            if(const double* Amount=Damage.DamageByType.Find(Type);Amount&&*Amount>0)Row.Detail+=TEXT("\n")+RogueDamage::TypeName(Type)+TEXT(": ")+Number(*Amount);
        if(Damage.Category==ERogueDamageCategory::Weapon)Row.IconIndex=WeaponIcon(Weapon(Run));
        else
        {
            FString Id=Damage.SourceId.ToString();int32 Dot=INDEX_NONE;if(Id.FindChar(TEXT('.'),Dot))Id.RightChopInline(Dot+1);
            int32 Catalog=URogueDivinity::FindPower(FName(*Id));
            // Secondary packets keep their source; their root's art is only a visual fallback.
            if(Catalog==INDEX_NONE&&Id.FindChar(TEXT('.'),Dot))Catalog=URogueDivinity::FindPower(FName(*Id.Left(Dot)));
            if(URogueDivinity::GetDefinitions().IsValidIndex(Catalog))Row.IconIndex=URogueDivinity::GetDefinitions()[Catalog].IconIndex;
            else if(const auto* Gear=Run.Equipment.FindByPredicate([&](const auto& G){return G.Item.NamedId==FName(*Id);}))Row.ItemIcon=URogueProgression::GetItemIconName(Gear->Item);
        }
        return Row;
    }
    TArray<FEntry> Entries(const FRogueRunSummary& Run,int32 Tab)
    {
        TArray<FEntry> Rows;
        if(Tab==1)
        {
            for(int32 I=0;I<Run.Damage.Num();++I)Rows.Add(DamageEntry(Run,I));return Rows;
        }
        if(Tab==3)
        {
            for(int32 I=0;I<Run.Loot.Num();++I)
            {
                const auto& Item=Run.Loot[I];FEntry& Row=Rows.AddDefaulted_GetRef();Row.Kind=EKind::Loot;Row.SourceIndex=I;
                Row.Title=Item.Name;Row.Subtitle=TEXT("Collected / ")+URogueProgression::SlotName(Item.Slot);
                Row.Detail=WithoutTitle(URogueProgression::DescribeItem(Item,Weapon(Run)),Item.Name);
                Row.ItemIcon=URogueProgression::GetItemIconName(Item);Row.Color=URogueProgression::RarityColor(Item.Rarity);
            }
            return Rows;
        }
        if(Tab==0)
        {
            FEntry& Row=Rows.AddDefaulted_GetRef();Row.Title=Run.Outcome;Row.Subtitle=Run.CharacterName;Row.Color=Run.bVictory?Teal:Run.bAbandoned?Ivory:Red;
            Row.Detail=Conclusion(Run)+TEXT("\n\nCharacter XP earned: ")+Number(Run.CharacterExperienceEarned)+
                FString::Printf(TEXT("\nCharacter level: %d → %d"),Run.CharacterLevelBefore,Run.CharacterLevelAfter)+
                TEXT("\nDamage taken: ")+Number(Run.DamageTaken)+TEXT("\nHealth restored: ")+Healing(Run.TotalHealing)+TEXT("\n\nRecent damage received");
            if(Run.RecentHits.IsEmpty())Row.Detail+=Run.DamageTaken>0?TEXT("\nNo damage in the last 10 seconds."):TEXT("\nNo damage received this descent.");
            for(int32 I=Run.RecentHits.Num()-1;I>=0;--I)
            {
                const auto& Hit=Run.RecentHits[I];Row.Detail+=TEXT("\n")+Clock(Hit.Time)+TEXT("  ")+Hit.Name+TEXT(" / ")+Number(Hit.Damage)+TEXT(" health")+(Hit.bFatal?TEXT(" / fatal"):TEXT(""));
            }
        }
        FEntry& Primary=Rows.AddDefaulted_GetRef();Primary.Kind=EKind::Weapon;Primary.Title=URogueDivinity::GetWeaponPowerName(Weapon(Run));
        Primary.Id=URogueDivinity::GetWeaponPowerId(Weapon(Run));Primary.Subtitle=TEXT("Weapon power");Primary.Detail=Run.PrimaryAttackDescription;Primary.IconIndex=WeaponIcon(Weapon(Run));Primary.Color=Gold;
        for(int32 I=0;I<Run.Powers.Num();++I)if(URogueDivinity::GetCategory(Run.Powers[I].Id)==ERoguePowerCategory::Power)Rows.Add(PowerEntry(Run,I));
        for(int32 I=0;I<Run.Equipment.Num();++I)
        {
            const auto& Gear=Run.Equipment[I];FEntry& Row=Rows.AddDefaulted_GetRef();Row.Kind=EKind::Gear;Row.SourceIndex=I;
            Row.Title=Gear.Item.Name;Row.Subtitle=TEXT("Equipped / ")+Gear.SlotName;Row.Detail=WithoutTitle(Gear.Description,Gear.Item.Name);
            Row.ItemIcon=URogueProgression::GetItemIconName(Gear.Item);Row.Color=URogueProgression::RarityColor(Gear.Item.Rarity);
        }
        if(Tab==2)
        {
            for(int32 I=0;I<Run.Powers.Num();++I)if(URogueDivinity::GetCategory(Run.Powers[I].Id)!=ERoguePowerCategory::Power)Rows.Add(PowerEntry(Run,I));
            for(int32 I=0;I<Run.Talents.Num();++I)
            {
                const auto& Talent=Run.Talents[I];FEntry& Row=Rows.AddDefaulted_GetRef();Row.Kind=EKind::Talent;Row.SourceIndex=I;
                Row.Id=Talent.Id;Row.Title=Talent.Name;Row.Subtitle=Talent.bKeystone?TEXT("Keystone"):TEXT("Talent");Row.Rank=Talent.Rank;
                Row.Detail=FString::Printf(TEXT("Rank %d of %d\n"),Talent.Rank,Talent.MaxRank)+WithoutTitle(Talent.Description,Talent.Name);
                Row.Color=Talent.bKeystone?Gold:Ivory;
            }
        }
        return Rows;
    }
    int32 PageSize(int32 Tab) { return Tab==1?DamagePageSize:GallerySize; }
    int32 PageCount(int32 Count,int32 Tab) { return FMath::Max(1,FMath::DivideAndRoundUp(Count,PageSize(Tab))); }
}

void ARogueHUD::HandleResultsClick(const FString& Id)
{
    using namespace RogueResults;
    ARogueGameMode* Game=Mode();if(!Game||(Game->Phase!=ERoguePhase::Victory&&Game->Phase!=ERoguePhase::Defeat))return;
    if(Id==TEXT("Return")){bPauseSettings=false;Game->ReturnToPreparation();}
    else if(!Game->RunReport||!Game->RunReport->IsFinished())return;
    else if(Id.StartsWith(TEXT("ResultsTab"))&&Id.Mid(10).IsNumeric())
    {ResultsTab=FMath::Clamp(FCString::Atoi(*Id.Mid(10)),0,3);ResultsPage=ResultsSelection=ResultsDetailPage=0;}
    else if(Id.StartsWith(TEXT("ResultsRail."))&&Id.Mid(12).IsNumeric())
    {
        const auto Rows=Entries(Game->RunReport->GetSummary(),2);const int32 Selection=FCString::Atoi(*Id.Mid(12));
        if(!Rows.IsValidIndex(Selection))return;ResultsTab=2;ResultsSelection=Selection;ResultsPage=Selection/GallerySize;ResultsDetailPage=0;
    }
    else if(Id.StartsWith(TEXT("ResultsDamage."))&&Id.Mid(14).IsNumeric())
    {
        const int32 Selection=FCString::Atoi(*Id.Mid(14));if(!Game->RunReport->GetSummary().Damage.IsValidIndex(Selection))return;
        ResultsTab=1;ResultsSelection=Selection;ResultsPage=Selection/DamagePageSize;ResultsDetailPage=0;
    }
    else if(Id.StartsWith(TEXT("ResultsSelect."))&&Id.Mid(14).IsNumeric())
    {
        const int32 Selection=FCString::Atoi(*Id.Mid(14));const auto Rows=Entries(Game->RunReport->GetSummary(),ResultsTab);
        if(!Rows.IsValidIndex(Selection))return;ResultsSelection=Selection;ResultsDetailPage=0;
    }
    else if(Id==TEXT("ResultsPrev")||Id==TEXT("ResultsNext"))
    {
        const auto Rows=Entries(Game->RunReport->GetSummary(),ResultsTab);
        ResultsPage=FMath::Clamp(ResultsPage+(Id==TEXT("ResultsNext")?1:-1),0,PageCount(Rows.Num(),ResultsTab)-1);
        ResultsSelection=ResultsPage*PageSize(ResultsTab);ResultsDetailPage=0;
    }
    else if(Id==TEXT("ResultsDetailPrev"))ResultsDetailPage=FMath::Max(0,ResultsDetailPage-1);
    else if(Id==TEXT("ResultsDetailNext"))++ResultsDetailPage;
    else if(Id==TEXT("CopyRunReport"))
    {FPlatformApplicationMisc::ClipboardCopy(*Game->RunReport->BuildReportText());bReportCopied=true;}
    else return;
    FRogueAudio::Play(this,TEXT("Menu"));
}

bool ARogueHUD::HandleResultsInput()
{
    using namespace RogueResults;
    auto* Game=Mode();auto* PC=GetOwningPlayerController();
    if(!Game||!PC||(Game->Phase!=ERoguePhase::Victory&&Game->Phase!=ERoguePhase::Defeat)||!Game->RunReport||!Game->RunReport->IsFinished())return false;
    // Enter/A keeps its established Continue action in the controller.
    if(PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))return false;
    const auto Pressed=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
    const int32 TabStep=Pressed(EKeys::Q)||Pressed(EKeys::Gamepad_LeftShoulder)?-1:Pressed(EKeys::E)||Pressed(EKeys::Gamepad_RightShoulder)?1:0;
    const int32 PageStep=Pressed(EKeys::PageUp)?-1:Pressed(EKeys::PageDown)?1:0;
    const int32 DetailStep=Pressed(EKeys::Gamepad_LeftTrigger)||Pressed(EKeys::LeftBracket)?-1:Pressed(EKeys::Gamepad_RightTrigger)||Pressed(EKeys::RightBracket)?1:0;
    const int32 SelectionStep=Pressed(EKeys::Left)||Pressed(EKeys::Up)||Pressed(EKeys::Gamepad_DPad_Left)||Pressed(EKeys::Gamepad_DPad_Up)?-1:
        Pressed(EKeys::Right)||Pressed(EKeys::Down)||Pressed(EKeys::Gamepad_DPad_Right)||Pressed(EKeys::Gamepad_DPad_Down)?1:0;
    if(!TabStep&&!PageStep&&!DetailStep&&!SelectionStep&&!Pressed(EKeys::C))return false;
    bResultsKeyboardFocus=true;ResultsLastPointer=Pointer;
    if(TabStep)HandleResultsClick(FString::Printf(TEXT("ResultsTab%d"),(ResultsTab+TabStep+4)%4));
    else if(PageStep)HandleResultsClick(PageStep>0?TEXT("ResultsNext"):TEXT("ResultsPrev"));
    else if(DetailStep)HandleResultsClick(DetailStep>0?TEXT("ResultsDetailNext"):TEXT("ResultsDetailPrev"));
    else if(SelectionStep)
    {
        const auto Rows=Entries(Game->RunReport->GetSummary(),ResultsTab);
        if(Rows.IsEmpty())return true;
        ResultsSelection=FMath::Clamp(ResultsSelection+SelectionStep,0,Rows.Num()-1);
        ResultsPage=ResultsSelection/PageSize(ResultsTab);ResultsDetailPage=0;FRogueAudio::Play(this,TEXT("Menu"));
    }
    else HandleResultsClick(TEXT("CopyRunReport"));
    return true;
}

void ARogueHUD::DrawResults(ARogueGameMode* Game)
{
    using namespace RogueResults;
    DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Canvas->SizeY);
    Panel(56,75,1328,750,true);
    if(!Game->RunReport||!Game->RunReport->IsFinished())
    {
        MenuHeading(TEXT("RESULTS"),TEXT("Your chronicle is being recorded"),720,8,650);
        Button(TEXT("Return"),TEXT("CONTINUE [ENTER]"),526,797,388,61,true,true);return;
    }
    // The completed report owns every displayed value. Never ask a live hero or
    // the current loadout to reconstruct an earlier descent's damage or build.
    const FRogueRunSummary& Run=Game->RunReport->GetSummary();
    if(ResultsRunId!=Run.RunId)
    {
        ResultsRunId=Run.RunId;ResultsTab=ResultsPage=ResultsSelection=ResultsDetailPage=0;bReportCopied=false;
        bResultsKeyboardFocus=false;ResultsLastPointer=Pointer;
    }
    if(!Pointer.Equals(ResultsLastPointer,.5f))bResultsKeyboardFocus=false;
    ResultsLastPointer=Pointer;
    ResultsTab=FMath::Clamp(ResultsTab,0,3);
    const auto Rows=Entries(Run,ResultsTab);const auto Build=Entries(Run,2);
    const int32 PerPage=PageSize(ResultsTab),Pages=PageCount(Rows.Num(),ResultsTab);
    ResultsPage=FMath::Clamp(ResultsPage,0,Pages-1);
    ResultsSelection=FMath::Clamp(ResultsSelection,0,FMath::Max(0,Rows.Num()-1));
    MenuHeading(TEXT("RESULTS"),Clock(Run.Duration),720,8,650);
    Label(Run.CharacterName+TEXT(" / ")+Chapter(Run.MapId)+TEXT(" / ")+Run.Outcome,720,140,13,Run.bVictory?Teal:Ivory,1150,true,29);
    const TCHAR* Tabs[]={TEXT("OVERVIEW"),TEXT("DAMAGE"),TEXT("FINAL BUILD"),TEXT("LOOT")};
    for(int32 I=0;I<4;++I)Button(FName(*FString::Printf(TEXT("ResultsTab%d"),I)),Tabs[I],188+I*178.f,180,166,40,true,ResultsTab==I);
    Line(169,232,169,716,FLinearColor(.28f,.24f,.17f),1);
    Line(927,232,927,779,FLinearColor(.28f,.24f,.17f),1);

    const auto FitLine=[&](const FString& Text,float X,float Y,float Size,FLinearColor Color,float Width,bool Center=false,bool Display=false)
    {
        while(Size>10.f&&MeasureLabel(Text,Size,Display)>Width-3)Size-=.5f;
        FString Visible=Text;
        if(MeasureLabel(Visible,Size,Display)>Width-3)
        {
            while(Visible.Len()>1&&MeasureLabel(Visible+TEXT("…"),Size,Display)>Width-3)Visible.LeftChopInline(1);
            Visible+=TEXT("…");
        }
        Label(Visible,X,Y,Size,Color,Width,Center,MeasureLineHeight(Size,Display)+3,Display);
    };
    const auto Hit=[&](const FString& Id,float X,float Y,float W,float H)
    {AddHitBox(UIOrigin+FVector2D(X,Y)*UIScale,FVector2D(W,H)*UIScale,FName(*Id),true,2);};
    const auto Inside=[&](float X,float Y,float W,float H)
    {return Pointer.X>=X&&Pointer.X<=X+W&&Pointer.Y>=Y&&Pointer.Y<=Y+H;};
    const auto DrawEntryIcon=[&](const FEntry& Row,float X,float Y,float Size,bool Diamond,bool Focus)
    {
        if((Row.Kind==EKind::Gear||Row.Kind==EKind::Loot)&&!Row.ItemIcon.IsNone())
        {
            // A square gear shell fits within the staggered gallery's existing
            // diamond footprint, leaving its neighbors and hit targets intact.
            const float Shell=Diamond?Size*.62f:Size,Offset=(Size-Shell)*.5f;
            ThemeFrame(ERogueUIFrameRole::Slot,X+Offset,Y+Offset,Shell,Shell);
            Icon(Row.ItemIcon,X+Offset+Shell*.06f,Y+Offset+Shell*.06f,Shell*.88f);
            ThemeSlotRim(X+Offset,Y+Offset,Shell,Row.Color,Focus);
            return;
        }
        if(Diamond)SelectionDiamondFrame(X,Y,Size,Focus);else PixelIconFrame(X,Y,Size,Focus);
        const float Pad=Diamond?Size*.13f:5.f,Inner=Size-2*Pad;
        if(Row.IconIndex!=INDEX_NONE)
        {if(Diamond)DiamondPowerIcon(Row.IconIndex,X+Pad,Y+Pad,Inner);else PowerIcon(Row.IconIndex,X+Pad,Y+Pad,Inner);}
        else if(!Row.ItemIcon.IsNone())
        {const float Content=Diamond?Size*.55f:Inner;Icon(Row.ItemIcon,X+(Size-Content)*.5f,Y+(Size-Content)*.5f,Content);}
        else if(Row.Kind==EKind::Talent)
        {
            const int32 Catalog=URogueProgression::FindTalentIndex(Row.Id);
            if(!Diamond){TalentIcon(Catalog,X+Pad,Y+Pad,Inner);return;}
            FName TextureName;FVector2D UV,Span;
            if(!TalentIconRegion(Catalog,TextureName,UV,Span))return;
            UTexture2D* Texture=UIArt.FindRef(TextureName);if(!Texture||!Texture->GetResource())return;
            const FVector2D Inset(.5f/FMath::Max(1,Texture->GetSizeX()),.5f/FMath::Max(1,Texture->GetSizeY()));
            UV+=Inset;Span-=Inset*2;
            // Match the Power socket's diamond clipping without changing the
            // talent illustration, its alpha, or its original color palette.
            const FVector2D Corners[]={FVector2D(.5,0),FVector2D(1,.5),FVector2D(.5,1),FVector2D(0,.5)};
            TArray<FCanvasUVTri> Triangles;
            for(int32 I=0;I<4;++I)
            {
                FCanvasUVTri Tri;
                Tri.V0_Pos=UIOrigin+(FVector2D(X+Pad,Y+Pad)+FVector2D(.5,.5)*Inner)*UIScale;
                Tri.V1_Pos=UIOrigin+(FVector2D(X+Pad,Y+Pad)+Corners[I]*Inner)*UIScale;
                Tri.V2_Pos=UIOrigin+(FVector2D(X+Pad,Y+Pad)+Corners[(I+1)%4]*Inner)*UIScale;
                Tri.V0_UV=UV+FVector2D(.5,.5)*Span;Tri.V1_UV=UV+Corners[I]*Span;Tri.V2_UV=UV+Corners[(I+1)%4]*Span;
                Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=FLinearColor::White;Triangles.Add(Tri);
            }
            FCanvasTriangleItem Item(Triangles,Texture->GetResource());Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
        }
        else if(Row.Kind==EKind::Summary)CharacterPortrait(Run.CharacterId,X+Size*.32f,Y+Size*.23f,Size*.36f,Size*.55f);
        else Label(TEXT("•"),X+Size*.5f,Y+Size*.29f,20,Row.Color,Size*.5f,true,Size*.45f);
    };
    // The rail always identifies the actual weapon and acquired powers. Every
    // socket links to the frozen build entry, including its full description.
    int32 Rail=0,HoverRail=INDEX_NONE;
    for(int32 I=0;I<Build.Num()&&Rail<7;++I)
    {
        const auto& Entry=Build[I];if(Entry.Kind!=EKind::Weapon&&(Entry.Kind!=EKind::Power||URogueDivinity::GetCategory(Entry.Id)!=ERoguePowerCategory::Power))continue;
        const float Y=240+Rail++*67.f;const bool Hover=Inside(93,Y,58,58);
        if(Hover&&!bResultsKeyboardFocus)HoverRail=I;
        DrawEntryIcon(Entry,93,Y,58,false,Hover||(ResultsTab==2&&ResultsSelection==I));
        if(Entry.Rank>0){Rect(130,Y+42,23,20,FLinearColor::Black);Label(FString::FromInt(Entry.Rank),142,Y+42,11,Entry.Color,22,true,22);}
        Hit(FString::Printf(TEXT("ResultsRail.%d"),I),93,Y,58,58);
    }
    FitLine(TEXT("Enemies slain"),190,238,14,Muted,305);FitLine(Number(Run.Kills),640,237,17,Ivory,93,true);
    FitLine(TEXT("Run level"),190,270,14,Muted,305);FitLine(Number(Run.Level),640,269,17,Ivory,93,true);
    FitLine(TEXT("Obols earned"),190,302,14,Muted,305);FitLine(Number(Run.Obols),640,301,17,Gold,93,true);
    FitLine(TEXT("Character XP earned"),190,334,14,Muted,305);FitLine(Number(Run.CharacterExperienceEarned),640,333,17,Ivory,93,true);
    Line(190,370,686,370,FLinearColor(.36f,.29f,.16f),1);
    Label(TEXT("DAMAGE DEALT"),190,382,14,Gold,258,false,30,true);
    FitLine(Number(Run.TotalDamage),624,380,17,Ivory,165,true);
    Label(TEXT("SOURCE"),190,418,10,Muted,250,false,24,true);
    Label(TEXT("DAMAGE"),518,418,10,Muted,96,true,24,true);
    Label(TEXT("RUN DPS"),643,418,10,Muted,87,true,24,true);
    const int32 DamageStart=ResultsTab==1?ResultsPage*DamagePageSize:0;
    for(int32 I=DamageStart;I<FMath::Min(DamageStart+DamagePageSize,Run.Damage.Num());++I)
    {
        const auto& Entry=Run.Damage[I];const FEntry Damage=DamageEntry(Run,I);const float Y=450+(I-DamageStart)*35.f;
        const bool Hover=Inside(188,Y-2,505,33),Selected=ResultsTab==1&&ResultsSelection==I;
        if(Hover||Selected)
        {
            Rect(188,Y-2,505,33,FLinearColor::Black);
            Rect(182,Y,3,25,Selected?Gold:Muted);
        }
        FitLine(Entry.Name,190,Y,13,Selected?Gold:Ivory,272);
        FitLine(Number(Entry.Damage),518,Y,13,Damage.Color,103,true);
        FitLine(Run.Duration>0?Number(Entry.Damage/Run.Duration):TEXT("—"),643,Y,13,Muted,88,true);
        const float Share=Run.TotalDamage>0?float(Entry.Damage/Run.TotalDamage):0;
        Rect(190,Y+28,496,1,FLinearColor(.12f,.13f,.12f));Rect(190,Y+28,496*Share,1,Damage.Color);
        Hit(FString::Printf(TEXT("ResultsDamage.%d"),I),188,Y-2,505,33);
    }
    if(Run.Damage.IsEmpty())Label(TEXT("No damage dealt this descent."),190,456,15,Muted,470,false,66);
    Button(TEXT("CopyRunReport"),bReportCopied?TEXT("REPORT COPIED"):TEXT("COPY REPORT [C]"),190,710,264,39);

    const TCHAR* GalleryNames[]={TEXT("RUN BUILD"),TEXT("DAMAGE SOURCES"),TEXT("FINAL BUILD"),TEXT("COLLECTED GEAR")};
    FitLine(GalleryNames[ResultsTab],800,232,11,Gold,219,true,true);
    int32 HoverSelection=INDEX_NONE;
    for(int32 I=ResultsPage*PerPage;I<FMath::Min((ResultsPage+1)*PerPage,Rows.Num());++I)
    {
        const int32 Local=I%PerPage,Group=Local/3,Part=Local%3;
        const float CX=Part<2?748+Part*100.f:798.f,CY=Part<2?298+Group*112.f:354+Group*112.f,Size=86.f;
        const bool Hover=Inside(CX-Size*.28f,CY-Size*.28f,Size*.56f,Size*.56f);
        if(Hover&&!bResultsKeyboardFocus)HoverSelection=I;
        DrawEntryIcon(Rows[I],CX-Size*.5f,CY-Size*.5f,Size,true,Hover||ResultsSelection==I);
        if(Rows[I].Rank>0)
        {Rect(CX-13,CY+28,26,19,FLinearColor::Black);Label(FString::FromInt(Rows[I].Rank),CX,CY+27,11,Rows[I].Color,24,true,22);}
        // Axis-aligned central regions stay within the painted diamonds and do
        // not overlap the staggered neighbors' mouse targets.
        Hit(FString::Printf(TEXT("ResultsSelect.%d"),I),CX-Size*.28f,CY-Size*.28f,Size*.56f,Size*.56f);
    }
    if(Rows.IsEmpty())Label(ResultsTab==3?TEXT("No equipment collected."):TEXT("No entries recorded."),800,353,15,Muted,210,true,90);
    Button(TEXT("ResultsPrev"),TEXT("<"),704,739,57,36,ResultsPage>0);
    Label(FString::Printf(TEXT("%d / %d"),ResultsPage+1,Pages),800,745,12,Muted,82,true,26);
    Button(TEXT("ResultsNext"),TEXT(">"),839,739,57,36,ResultsPage+1<Pages);
    int32 DetailSelection=HoverSelection!=INDEX_NONE?HoverSelection:ResultsSelection;
    // Hovering the compact table previews that source without losing a pinned
    // build selection. Moving into the detail panel restores the pinned item.
    FEntry HoverDamage;bool bHoverDamage=false;
    if(!bResultsKeyboardFocus&&Inside(188,448,505,DamagePageSize*35.f))
    {
        const int32 Index=DamageStart+FMath::FloorToInt((Pointer.Y-448)/35.f);
        if(Run.Damage.IsValidIndex(Index)){HoverDamage=DamageEntry(Run,Index);bHoverDamage=true;}
    }
    const FEntry* Detail=bHoverDamage?&HoverDamage:Build.IsValidIndex(HoverRail)?&Build[HoverRail]:Rows.IsValidIndex(DetailSelection)?&Rows[DetailSelection]:nullptr;
    if(Detail)
    {
        const bool Preview=(bHoverDamage&&(ResultsTab!=1||HoverDamage.SourceIndex!=ResultsSelection))||
            (HoverRail!=INDEX_NONE&&(ResultsTab!=2||HoverRail!=ResultsSelection))||(HoverSelection!=INDEX_NONE&&HoverSelection!=ResultsSelection);
        FitLine(Detail->Subtitle,1146,199,12,Muted,380,true);
        DrawEntryIcon(*Detail,1089,241,114,true,true);
        // Measure and paginate actual wrapped lines. Long descriptions and
        // reading-scale changes cannot silently truncate an item's final lines.
        const auto Wrap=[&](const FString& Text,float Size,float Width,bool Display=false)
        {
            TArray<FString> Lines,Paragraphs;Text.ParseIntoArray(Paragraphs,TEXT("\n"),false);
            for(const FString& Paragraph:Paragraphs)
            {
                TArray<FString> Words;Paragraph.ParseIntoArrayWS(Words);FString Current;
                for(FString Word:Words)
                {
                    const FString Trial=Current.IsEmpty()?Word:Current+TEXT(" ")+Word;
                    if(!Current.IsEmpty()&&MeasureLabel(Trial,Size,Display)>Width){Lines.Add(Current);Current.Reset();}
                    while(MeasureLabel(Word,Size,Display)>Width&&Word.Len()>1)
                    {
                        int32 Count=Word.Len()-1;while(Count>1&&MeasureLabel(Word.Left(Count),Size,Display)>Width)--Count;
                        if(!Current.IsEmpty()){Lines.Add(Current);Current.Reset();}Lines.Add(Word.Left(Count));Word.RightChopInline(Count);
                    }
                    Current=Current.IsEmpty()?Word:Current+TEXT(" ")+Word;
                }
                Lines.Add(Current);
            }
            if(Lines.IsEmpty())Lines.Add(TEXT("No further details recorded."));return Lines;
        };
        const auto Titles=Wrap(Detail->Title,18,372,true);const float TitleLine=MeasureLineHeight(18,true);
        float Y=368;
        for(const auto& Title:Titles){Label(Title,1146,Y,18,Detail->Color,376,true,TitleLine+2,true);Y+=TitleLine;}
        Y+=17;Line(956,Y,1335,Y,FLinearColor(.36f,.29f,.16f));Y+=18;
        const auto Lines=Wrap(Detail->Detail,14,374);const float BodyLine=MeasureLineHeight(14)+3;
        const int32 LinesPerPage=FMath::Max(1,FMath::FloorToInt((717-Y)/BodyLine));
        const int32 DetailPages=FMath::Max(1,FMath::DivideAndRoundUp(Lines.Num(),LinesPerPage));
        if(!Preview)ResultsDetailPage=FMath::Clamp(ResultsDetailPage,0,DetailPages-1);
        const int32 Page=Preview?0:ResultsDetailPage;
        for(int32 I=Page*LinesPerPage;I<FMath::Min((Page+1)*LinesPerPage,Lines.Num());++I)
            Label(Lines[I],956,Y+(I-Page*LinesPerPage)*BodyLine,14,Ivory,378,false,BodyLine+2);
        if(DetailPages>1)
        {
            Button(TEXT("ResultsDetailPrev"),TEXT("<"),956,731,54,34,!Preview&&Page>0);
            Label(FString::Printf(TEXT("DETAIL %d / %d"),Page+1,DetailPages),1146,736,11,Muted,233,true,27);
            Button(TEXT("ResultsDetailNext"),TEXT(">"),1281,731,54,34,!Preview&&Page+1<DetailPages);
        }
    }
    const float HintLine=MeasureLineHeight(10)+2;
    Label(TEXT("Q / E: tabs   Arrows: select"),190,755,10,Muted,320,false,HintLine);
    Label(TEXT("PgUp / PgDn: page   [ / ]: details"),190,758+HintLine,10,Muted,320,false,HintLine);
    const auto* Instance=GetGameInstance();const auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    const bool SaveFailed=Profile()&&!Profile()->LastSaveSucceeded;
    // Reserve the real font height from the bottom upward. The old fixed
    // 17-pixel slot discarded the save warning at the larger reading scale.
    constexpr float FooterSize=12.f,FooterBottom=894.f;
    const float FooterLine=MeasureLineHeight(FooterSize)+2;
    const float SaveY=FooterBottom-FooterLine,TelemetryY=SaveY-FooterLine-4.f;
    const float FooterTop=Telemetry?TelemetryY:SaveY;
    Button(TEXT("Return"),TEXT("CONTINUE [ENTER]"),526,FooterTop-58.f,388,50,true,true);
    if(Telemetry)Label(Telemetry->GetStatusText(),720,TelemetryY,FooterSize,Muted,1300,true,FooterLine);
    const FString SaveStatus=Run.Version+(SaveFailed?TEXT(" / The latest disk save failed. Rewards remain this session."):TEXT(" / Rewards retained"));
    Label(SaveStatus,720,SaveY,FooterSize,SaveFailed?Red:Muted,1300,true,FooterLine);
}
