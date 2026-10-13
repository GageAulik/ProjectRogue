#include "RogueHUD.h"
#include "RogueNumberFormatting.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueHero.h"
#include "RogueSelectionStyle.h"
#include "RogueDealerLayout.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"

void ARogueHUD::DrawGearTooltip(URogueProgression* View,const FRogueGearRegion& Region,const FString& Context)
{
    GearTooltipBounds=FBox2D(ForceInit); TooltipMaxScroll=0.f;
    if(!View || !Canvas || !Canvas->Canvas || UIScale<=0.f) return;
    const int32 Index=View->FindItemIndex(Region.ItemId);
    if(!View->Inventory.IsValidIndex(Index)) return;
    const FRogueItem& Item=View->Inventory[Index];
    if(TooltipItemId!=Item.Id) { TooltipItemId=Item.Id; TooltipScroll=0.f; }
    const auto Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold;
    const FLinearColor Gain=RogueSelectionStyle::Success,Loss(.98f,.43f,.39f,1),Rule=RogueSelectionStyle::Bronze.CopyWithNewOpacity(.55f);
    const FLinearColor Rarity=URogueProgression::RarityColor(Item.Rarity);
    const FBox2D DealerBounds=RogueDealerLayout::Comparison();
    const float Width=Context.IsEmpty()?468.f:DealerBounds.GetSize().X;
    constexpr float Padding=20.f;
    const float BodyWidth=Width-Padding*2.f-10.f;
    const auto Wrap=[&](const FString& Text,float Size,bool bDisplay,float AvailableWidth)
    {
        TArray<FString> Result,Paragraphs; Text.ParseIntoArray(Paragraphs,TEXT("\n"),false);
        for(const FString& Paragraph:Paragraphs)
        {
            TArray<FString> Words; Paragraph.ParseIntoArray(Words,TEXT(" "),true);
            FString LineText;
            for(const FString& Word:Words)
            {
                const FString Candidate=LineText.IsEmpty()?Word:LineText+TEXT(" ")+Word;
                if(MeasureLabel(Candidate,Size,bDisplay)<=AvailableWidth-4.f) { LineText=Candidate; continue; }
                if(!LineText.IsEmpty()) { Result.Add(LineText); LineText.Reset(); }
                // Long names/roll text are retained, including an unbroken word.
                for(const TCHAR Character:Word)
                {
                    const FString Extended=LineText+FString::Chr(Character);
                    if(!LineText.IsEmpty() && MeasureLabel(Extended,Size,bDisplay)>AvailableWidth-4.f)
                    { Result.Add(LineText); LineText.Reset(); }
                    LineText.AppendChar(Character);
                }
            }
            if(!LineText.IsEmpty() || Words.IsEmpty()) Result.Add(LineText);
        }
        return Result;
    };
    struct FTextRow { FString Text; float Size; FLinearColor Color; bool bDisplay; float Height; TArray<FRogueKeywordMatch> Keywords; };
    TArray<FTextRow> Rows;
    const auto Add=[&](const FString& Text,float Size,FLinearColor Color,bool bDisplay=false,float Gap=5.f)
    {
        const auto Lines=Wrap(Text,Size,bDisplay,BodyWidth);
        const float LineHeight=MeasureLineHeight(Size,bDisplay);
        const auto Matches=RogueKeywords::Match(FString::Join(Lines,TEXT(" ")));
        int32 Offset=0;
        for(const FString& LineText:Lines)
        {
            auto& Row=Rows.Add_GetRef({LineText,Size,Color,bDisplay,LineHeight+1.f,{}});
            for(const auto& Match:Matches)
            {
                const int32 Start=FMath::Max(0,Match.Start-Offset);
                const int32 End=FMath::Min(LineText.Len(),Match.Start+Match.Length-Offset);
                if(End>Start)Row.Keywords.Add({Match.Id,Start,End-Start});
            }
            Offset+=LineText.Len()+1;
        }
        if(!Rows.IsEmpty()) Rows.Last().Height+=Gap;
    };
    const URogueCharacterDefinition* Character=View->GetCharacterDefinition();
    const FString OwnerName=Character?Character->DisplayName.ToString():View->GetActiveCharacterId().ToString();
    const int32 WornSlot=View->Equipped.Find(Item.Id);
    Add(OwnerName+(!Context.IsEmpty()?TEXT(" · ")+Context:WornSlot!=INDEX_NONE?
        TEXT(" · Already equipped (")+URogueProgression::EquipmentSlotName(WornSlot)+TEXT(")"):TEXT(" · Collection")),13.f,WornSlot!=INDEX_NONE?Gold:Ivory);
    FString Protection;
    if(Item.bLocked) Protection=TEXT("Locked: salvage / forge protected");
    if(Item.bFavorite) Protection+=(Protection.IsEmpty()?TEXT(""):TEXT(" · "))+FString(TEXT("Favorite: salvage protected"));
    if(!Protection.IsEmpty()) Add(Protection,12.f,Gold);
    const FString Compatibility=View->GetItemCompatibilityReason(Index);
    const bool bCompatible=Compatibility.IsEmpty();
    if(!bCompatible) Add(Compatibility,13.f,Loss);

    // The authoritative description owns implicit base values, every ordinary
    // modifier, immutable named powers and paid-forge history. Skip only the
    // name and rarity/category/level lines rendered in the fixed header.
    TArray<FString> Properties; URogueProgression::DescribeItem(Item,View->GetPrimaryWeapon()).ParseIntoArrayLines(Properties,false);
    for(int32 I=2;I<Properties.Num();++I)
    {
        const FString& Property=Properties[I];
        if(Property.IsEmpty()) continue;
        const bool bPower=Property.StartsWith(TEXT("Power:"));
        Add(Property,bPower?15.f:14.f,bPower?Rarity:Property.StartsWith(TEXT("Forge:"))?Muted:Ivory,false,bPower?10.f:6.f);
    }
    if(Item.Affixes.IsEmpty()) Add(TEXT("No random modifiers."),13.f,Muted);

    if(bCompatible && WornSlot==INDEX_NONE)
    {
        if(!Rows.IsEmpty())Rows.Last().Height+=10.f;
        Add(TEXT("IF EQUIPPED"),13.f,Gold,true,8.f);
        int32 TargetSlot=!Context.IsEmpty()&&Region.Slot!=INDEX_NONE?Region.Slot:GearReplacementSlot(Item);
        if(TargetSlot==INDEX_NONE) TargetSlot=View->ResolveEquipSlot(Index);
        const FRogueItem* Replaced=View->GetEquippedItemAtSlot(TargetSlot);
        Add(URogueProgression::EquipmentSlotName(TargetSlot)+TEXT(": ")+(Replaced?Replaced->Name:TEXT("empty")),12.f,Muted);
        Add(TEXT("Gear and talents; run powers excluded."),11.f,Muted,false,12.f);
        const FRogueItem* Weapon=View->GetEquippedItem(ERogueSlot::Weapon);
        const ERogueWeapon BeforeWeapon=Weapon?Weapon->WeaponType:Character?Character->PrimaryWeapon:ERogueWeapon::Spear;
        const FRogueStats Before=ARogueHero::ApplyWeaponProfile(View->CalculateStats({}),BeforeWeapon,View->GetActiveCharacterId());
        const ERogueWeapon AfterWeapon=Item.Slot==ERogueSlot::Weapon?Item.WeaponType:BeforeWeapon;
        const FRogueStats After=ARogueHero::ApplyWeaponProfile(View->CalculateStatsWithItem(Index,{},TargetSlot),AfterWeapon,View->GetActiveCharacterId());
        const bool bMelee=BeforeWeapon==ERogueWeapon::Spear||BeforeWeapon==ERogueWeapon::Sword;
        const FRogueMeleeProfile MeleeBefore=ARogueHero::GetMeleeProfile(Before,1.f,BeforeWeapon), MeleeAfter=ARogueHero::GetMeleeProfile(After,1.f,AfterWeapon);
        struct FStat { const TCHAR* Name; float Before; float After; bool bLower=false; bool bPercent=false; bool bSeconds=false; bool bInteger=false; };
        const FStat Stats[]={
            {TEXT("Basic attack damage"),Before.Damage*Before.BasicAttackDamageMultiplier,After.Damage*After.BasicAttackDamageMultiplier,false,false,false,true},
            {TEXT("Health"),Before.MaxHealth,After.MaxHealth},
            {TEXT("Dodge recharge"),ARogueHero::CalculateDodgeRechargeDuration(Before),ARogueHero::CalculateDodgeRechargeDuration(After),true,false,true},
            {TEXT("Time between attacks"),Before.AttackInterval,After.AttackInterval,true,false,true},
            {TEXT("Movement speed"),Before.MoveSpeed*ARogueHero::MovementPacingMultiplier,After.MoveSpeed*ARogueHero::MovementPacingMultiplier},
            {TEXT("Critical hit chance"),Before.CritChance*100,After.CritChance*100,false,true},
            {TEXT("Critical hit damage"),Before.CritMultiplier*100,After.CritMultiplier*100,false,true},
            {TEXT("Basic attack Echo"),Before.bBasicAttackEcho?1.f:0.f,After.bBasicAttackEcho?1.f:0.f,false,false,false,true},
            {TEXT("Power Echo"),Before.bPowerEcho?1.f:0.f,After.bPowerEcho?1.f:0.f,false,false,false,true},
            {TEXT("Echo damage"),Before.GetEchoDamageMultiplier()*100.f,After.GetEchoDamageMultiplier()*100.f,false,true},
            {TEXT("Pierce"),float(bMelee?0:Before.Pierce),float(bMelee?0:After.Pierce),false,false,false,true},
            {TEXT("Attack / spell radius"),Before.AreaMultiplier*100,After.AreaMultiplier*100,false,true},
            {TEXT("Basic attack range"),ARogueHero::GetPrimaryRangeMultiplier(Before)*100,ARogueHero::GetPrimaryRangeMultiplier(After)*100,false,true},
            {TEXT("Power cooldown"),Before.CooldownMultiplier*100,After.CooldownMultiplier*100,true,true},
            {TEXT("Chain jumps"),float(bMelee?0:Before.ChainCount),float(bMelee?0:After.ChainCount),false,false,false,true},
            {bMelee?TEXT("Melee reach"):TEXT("Chain jump distance"),bMelee?MeleeBefore.Reach:Before.ChainRange,bMelee?MeleeAfter.Reach:After.ChainRange},
            {TEXT("Damage kept per chain"),bMelee?0.f:Before.ChainDamageRetention*100,bMelee?0.f:After.ChainDamageRetention*100,false,true},
            {TEXT("Summon damage"),Before.SummonDamageMultiplier*100,After.SummonDamageMultiplier*100,false,true},
            {TEXT("Summon attack speed"),Before.SummonAttackSpeedMultiplier*100,After.SummonAttackSpeedMultiplier*100,false,true},
            {TEXT("Passive Bound Shades"),float(Before.SummonCapacityBonus),float(After.SummonCapacityBonus),false,false,false,true},
            {TEXT("Summon lifetime"),Before.SummonDurationMultiplier*100,After.SummonDurationMultiplier*100,false,true},
            {TEXT("Summon health"),Before.SummonHealthMultiplier*100,After.SummonHealthMultiplier*100,false,true},
            {TEXT("Bonded wolf damage"),Before.WolfDamageMultiplier*100,After.WolfDamageMultiplier*100,false,true},
            {TEXT("Bonded wolf health"),Before.WolfHealthMultiplier*100,After.WolfHealthMultiplier*100,false,true}
        };
        const auto CompactNumber=[](float Value,int32 Decimals)
        {
            FString Text=FString::Printf(TEXT("%.*f"),Decimals,Value);
            if(Text.Contains(TEXT(".")))
            {
                while(Text.EndsWith(TEXT("0"))) Text.LeftChopInline(1);
                if(Text.EndsWith(TEXT("."))) Text.LeftChopInline(1);
            }
            return Text==TEXT("-0")?FString(TEXT("0")):Text;
        };
        int32 ChangedCount=0;
        for(const FStat& Stat:Stats)
        {
            const float Difference=Stat.After-Stat.Before;
            if(FMath::Abs(Difference)<=.0001f) continue;
            ++ChangedCount;
            const FLinearColor Color=(Stat.bLower?Difference<0:Difference>0)?Gain:Loss;
            const int32 Decimals=Stat.bSeconds || FMath::Abs(Difference)<.01f?3:2;
            const TCHAR* Unit=Stat.bSeconds?TEXT("s"):Stat.bPercent?TEXT("%"):TEXT("");
            const TCHAR* DeltaUnit=Unit;
            const FString Delta=(Difference>0.f?TEXT("+"):TEXT(""))+CompactNumber(Difference,Decimals);
            const FString Values=Stat.bInteger||Stat.bPercent?
                RogueNumberFormatting::WholeComparison(Stat.Before,Stat.After,Unit):
                FString::Printf(TEXT("%s%s  (%s%s → %s%s)"),*Delta,DeltaUnit,*CompactNumber(Stat.Before,Decimals),Unit,*CompactNumber(Stat.After,Decimals),Unit);
            Add(Stat.Name,12.f,Ivory,false,1.f);
            Add(Values,14.f,Color,false,10.f);
        }
        if(ChangedCount==0) Add(TEXT("No stat changes."),13.f,Muted);
        if(Before.WolfLimitOverride!=After.WolfLimitOverride)
        {
            const int32 OldBonded=Before.WolfLimitOverride==2?2:0;
            const int32 NewBonded=After.WolfLimitOverride==2?2:0;
            Add(FString::Printf(TEXT("Maintained bonded Alpha wolves: %d → %d"),OldBonded,NewBonded),13.f,Gold);
        }
        if(bMelee)Add(TEXT("Basic attacks hit all enemies within reach. Terrain blocks attacks."),12.f,Muted);
    }

    const FString Category=Item.Slot==ERogueSlot::Weapon?URogueProgression::WeaponName(Item.WeaponType):URogueProgression::SlotName(Item.Slot);
    const FString Metadata=FString::Printf(TEXT("%s %s  /  Level %d"),*URogueProgression::RarityName(Item.Rarity),*Category,Item.ItemLevel);
    const float TitleWidth=Width-Padding*2.f-80.f;
    const auto TitleLines=Wrap(Item.Name,19.f,true,TitleWidth),MetaLines=Wrap(Metadata,12.f,false,TitleWidth);
    const float TitleLineHeight=MeasureLineHeight(19.f,true),MetaLineHeight=MeasureLineHeight(12.f);
    const float HeaderHeight=FMath::Max(74.f,TitleLines.Num()*(TitleLineHeight+1.f)+MetaLines.Num()*(MetaLineHeight+1.f)+7.f)+Padding*2.f;
    float ContentHeight=0.f; for(const FTextRow& Row:Rows) ContentHeight+=Row.Height;
    const float FooterHeight=MeasureLineHeight(11.f)+16.f;
    const float Height=FMath::Min(Context.IsEmpty()?744.f:float(DealerBounds.GetSize().Y),HeaderHeight+ContentHeight+FooterHeight+16.f);
    const float ContentViewport=FMath::Max(40.f,Height-HeaderHeight-FooterHeight-10.f);
    TooltipMaxScroll=FMath::Max(0.f,ContentHeight-ContentViewport);
    TooltipScroll=FMath::Clamp(TooltipScroll,0.f,TooltipMaxScroll);
    float X=Region.Bounds.Max.X+12.f;
    if(X+Width>1422.f) X=Region.Bounds.Min.X-Width-12.f;
    X=FMath::Clamp(X,18.f,1422.f-Width);
    if(!Context.IsEmpty())X=DealerBounds.Min.X;
    const float Y=Context.IsEmpty()?FMath::Clamp(float(Region.Bounds.Min.Y)-10.f,18.f,882.f-Height):float(DealerBounds.Min.Y);
    GearTooltipBounds=FBox2D(FVector2D(X,Y),FVector2D(X+Width,Y+Height));
    FString InspectText=Metadata;
    for(const FTextRow& Row:Rows)InspectText+=TEXT("\n")+Row.Text;
    BeginKeywordSource(TEXT("GearTooltip"),Item.Name,GearTooltipBounds,InspectText);
    Rect(X,Y,Width,Height,FLinearColor::Black);
    ArtFrame(TEXT("StonePanel"),96.f,9.f,X,Y,Width,Height);
    ThemeFrame(ERogueUIFrameRole::Slot,X+Padding,Y+Padding+3.f,64.f,64.f);
    Icon(URogueProgression::GetItemIconName(Item),X+Padding+4.f,Y+Padding+7.f,56.f);
    ThemeSlotRim(X+Padding,Y+Padding+3.f,64.f,Rarity);
    float HeaderY=Y+Padding;
    for(const FString& Text:TitleLines)
    { Label(Text,X+Padding+80.f,HeaderY,19.f,Rarity,TitleWidth,false,TitleLineHeight+1.f,true); HeaderY+=TitleLineHeight+1.f; }
    HeaderY+=5.f;
    for(const FString& Text:MetaLines)
    { Label(Text,X+Padding+80.f,HeaderY,12.f,Muted,TitleWidth,false,MetaLineHeight+1.f); HeaderY+=MetaLineHeight+1.f; }
    const float BodyTop=Y+HeaderHeight,BodyBottom=BodyTop+ContentViewport;
    Line(X+Padding,BodyTop-7.f,X+Width-Padding,BodyTop-7.f,Rule,1.f);
    const FVector2D ClipA=CanvasToScreen(UIOrigin+FVector2D(X+Padding-1.f,BodyTop)*UIScale);
    const FVector2D ClipB=CanvasToScreen(UIOrigin+FVector2D(X+Width-Padding,BodyBottom)*UIScale);
    Canvas->Canvas->Flush_GameThread(true);
    Canvas->Canvas->SetRenderTargetScissorRect(FIntRect(FMath::CeilToInt(ClipA.X),FMath::CeilToInt(ClipA.Y),FMath::FloorToInt(ClipB.X),FMath::FloorToInt(ClipB.Y)));
    KeywordSourceClip=FBox2D(FVector2D(X+Padding,BodyTop),FVector2D(X+Width-Padding,BodyBottom));
    float CursorY=BodyTop-TooltipScroll;
    for(const FTextRow& Row:Rows)
    {
        // Keep complete baselines visible at the scrolling edge; a partly cut
        // numerical value is harder to read than the small remaining gutter.
        if(CursorY>=BodyTop-.1f && CursorY+MeasureLineHeight(Row.Size,Row.bDisplay)<=BodyBottom+.1f)
        {
            if(Row.bDisplay)
            {
                Rect(X+Padding-4.f,CursorY-3.f,BodyWidth+4.f,Row.Height,Gold.CopyWithNewOpacity(.085f));
                Line(X+Padding-4.f,CursorY-5.f,X+Width-Padding-10.f,CursorY-5.f,Rule,1.f);
            }
            const bool WasSuppressed=bKeywordCaptureSuppressed;bKeywordCaptureSuppressed=true;
            Label(Row.Text,X+Padding,CursorY,Row.Size,Row.Color,BodyWidth,false,Row.Height+1.f,Row.bDisplay);
            bKeywordCaptureSuppressed=WasSuppressed;
            // Match before prewrapping so a term crossing two visual rows
            // retains one definition and a clipped hit region on each row.
            for(const auto& Match:Row.Keywords)
                KeywordSpan(Match.Id,FBox2D(
                    FVector2D(X+Padding+MeasureLabel(Row.Text.Left(Match.Start),Row.Size,Row.bDisplay),CursorY),
                    FVector2D(X+Padding+MeasureLabel(Row.Text.Left(Match.Start+Match.Length),Row.Size,Row.bDisplay),CursorY+MeasureLineHeight(Row.Size,Row.bDisplay))));
        }
        CursorY+=Row.Height;
    }
    Canvas->Canvas->Flush_GameThread(true);
    Canvas->Canvas->SetRenderTargetScissorRect(FIntRect(0,0,0,0));
    KeywordSourceClip=GearTooltipBounds;
    if(TooltipMaxScroll>0.f)
    {
        const float RailX=X+Width-13.f,RailHeight=ContentViewport;
        const float ThumbHeight=FMath::Max(28.f,RailHeight*ContentViewport/FMath::Max(1.f,ContentHeight));
        Rect(RailX,BodyTop,3.f,RailHeight,FLinearColor(.13f,.14f,.12f,1));
        Rect(RailX,BodyTop+(RailHeight-ThumbHeight)*TooltipScroll/TooltipMaxScroll,3.f,ThumbHeight,Gold);
    }
    FString Footer=TEXT("ALT: inspect terms");
    if(Context.IsEmpty()&&!bGearReadOnly)Footer=(Item.bLocked?TEXT("L: unlock"):TEXT("L: lock"))+FString(TEXT(" / F: favorite / "))+Footer;
    if(TooltipMaxScroll>0.f) Footer+=TEXT(" / Wheel: scroll");
    Line(X+Padding,Y+Height-FooterHeight-4.f,X+Width-Padding,Y+Height-FooterHeight-4.f,Rule,1.f);
    Label(Footer,X+Width*.5f,Y+Height-FooterHeight+3.f,10.f,Gold,Width-Padding*2.f,true,FooterHeight-6.f);
    EndKeywordSource();
}
