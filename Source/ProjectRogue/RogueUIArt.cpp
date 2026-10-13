#include "RogueHUD.h"
#include "RogueSelectionStyle.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueAnimationProfile.h"
#include "RogueScarcityItemArt.h"
#include "RogueBackdropLayout.h"
#include "RogueDestinationLayout.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShaderPrecompileMode.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ARogueHUD::LoadUIArt()
{
    if(bTriedUIArt) return;
    bTriedUIArt=true;
    PixelIconMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Mastery/M_UIIconPixel32.M_UIIconPixel32"));
    // IsComplete only observes readiness. Submit the current quality/feature
    // level's missing shaders once, without waiting in the drawing path.
    if(PixelIconMaterial)PixelIconMaterial->CacheShaders(EMaterialShaderPrecompileMode::Background);
    ScrollOutlineMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/PowerScroll/M_ScrollMarkerOutline.M_ScrollMarkerOutline"));
    if(ScrollOutlineMaterial)ScrollOutlineMaterial->CacheShaders(EMaterialShaderPrecompileMode::Background);
    SpringIconMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Scarcity/M_UISpringPixel64.M_UISpringPixel64"));
    if(SpringIconMaterial)SpringIconMaterial->CacheShaders(EMaterialShaderPrecompileMode::Background);
    SpringMarkerOutlineMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Scarcity/M_SpringMarkerOutline.M_SpringMarkerOutline"));
    if(SpringMarkerOutlineMaterial)SpringMarkerOutlineMaterial->CacheShaders(EMaterialShaderPrecompileMode::Background);
    if(auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Host/T_HelmIcons.T_HelmIcons")))UIArt.Add(TEXT("HelmIcons"),Texture);
    if(auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Scarcity/T_EquipmentIcons.T_EquipmentIcons")))UIArt.Add(TEXT("ScarcityIcons"),Texture);
    for(FName Name:{FName(TEXT("MasteryIcons")),FName(TEXT("QuestBoardBackground"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/Mastery/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(auto* Texture=LoadObject<UTexture2D>(nullptr,*Path))UIArt.Add(Name,Texture);
    }
    for(FName Name:{FName(TEXT("MenuAtlas")),FName(TEXT("WorldAtlas"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/Crossroads/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(auto* Texture=LoadObject<UTexture2D>(nullptr,*Path))UIArt.Add(Name,Texture);
    }
    if(const auto* Coin=URogueAnimationProfile::Resolve(TEXT("ObolCoin")))
        if(UTexture2D* Texture=Coin->Texture.LoadSynchronous())UIArt.Add(TEXT("RunObolCoin"),Texture);
    for(FName Name:{FName(TEXT("AscensionGoddessLeft")),FName(TEXT("AscensionGoddessRight")),
        FName(TEXT("MenuShrine")),FName(TEXT("MenuOptions")),FName(TEXT("MenuReroll")),
        FName(TEXT("MenuBanish")),FName(TEXT("MenuLock")),FName(TEXT("MenuCrest")),FName(TEXT("AscensionTreeScene"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/AscensionMenus/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        UTexture2D* Texture=Name==TEXT("AscensionTreeScene")?
            LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/AscensionMenus/T_AscensionTreeSceneAdultDrapery.T_AscensionTreeSceneAdultDrapery")):nullptr;
        if(!Texture)Texture=LoadObject<UTexture2D>(nullptr,*Path);
        if(Texture) UIArt.Add(Name,Texture);
    }
    for(const auto& Destination:RogueDestinationLayout::Catalog())
    {
        const FName Name=Destination.Art;
        const FString Path=FString::Printf(TEXT("/Game/Art/DestinationUI/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(auto* Texture=LoadObject<UTexture2D>(nullptr,*Path))UIArt.Add(Name,Texture);
    }
    for(FName Name:{FName(TEXT("PanIcons")),FName(TEXT("CombatPortraits"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/Pan/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path)) UIArt.Add(Name,Texture);
    }
    if(UMaterialInterface* Muted=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Pan/M_PanIconsMuted.M_PanIconsMuted"))) TalentLockedMaterials.Add(TEXT("PanIcons"),Muted);
    for(FName Name:{FName(TEXT("WayfarerSymbols")),FName(TEXT("WolfRelics")),FName(TEXT("TalentWolf")),FName(TEXT("TreeWolf"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/Wayfarer/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path)) UIArt.Add(Name,Texture);
    }
    if(UMaterialInterface* Muted=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Wayfarer/M_TalentWolfMuted.M_TalentWolfMuted"))) TalentLockedMaterials.Add(TEXT("TalentWolf"),Muted);
    ChronicleMeters=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/ChronicleUI/T_ChronicleMeters.T_ChronicleMeters"));
    for(FName Name:{FName(TEXT("EquipmentExpansion")),FName(TEXT("EquipmentInterface"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/GearUI/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path)) UIArt.Add(Name,Texture);
    }
    static const FName Names[]={TEXT("StonePanel"),TEXT("BlessingCard"),TEXT("Button"),TEXT("Ornaments"),TEXT("PowerIcons"),TEXT("CharacterPortraits"),
        TEXT("TalentHoplite"),TEXT("TalentHecate"),TEXT("TalentAtalanta"),TEXT("TreeHoplite"),TEXT("TreeHecate"),TEXT("TreeAtalanta")};
    for(FName Name:Names)
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/UI/T_UI%s.T_UI%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path)) UIArt.Add(Name,Texture);
    }
    for(FName Name:{FName(TEXT("RefinementUI")),FName(TEXT("GodCards")),FName(TEXT("EquipmentVariants"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/Refinement/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path)) UIArt.Add(Name,Texture);
    }
    for(FName Name:{FName(TEXT("BlessingNeutral")),FName(TEXT("BlessingHover")),FName(TEXT("BlessingHeader"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/ClassicUI/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path)) UIArt.Add(Name,Texture);
    }
    if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/UIPolish/T_MenuBanner.T_MenuBanner")))
        UIArt.Add(TEXT("MenuBanner"),Texture);
    // New role-specific art lives beside, rather than replacing, the protected
    // full power paintings and existing icon atlases.
    for(FName Name:{FName(TEXT("PanelFrame")),FName(TEXT("MenuBanner")),FName(TEXT("ButtonFrame")),
        FName(TEXT("TraitDiamond")),FName(TEXT("EquipmentSlot"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/UIOverhaul20261013/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
        if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path))UIArt.Add(FName(*(TEXT("Theme")+Name.ToString())),Texture);
    }
    if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/TalentUI/T_TalentConnections.T_TalentConnections")))
        UIArt.Add(TEXT("TalentConnections"),Texture);
    for(FName Name:{FName(TEXT("TalentHoplite")),FName(TEXT("TalentHecate")),FName(TEXT("TalentAtalanta"))})
    {
        const FString Path=FString::Printf(TEXT("/Game/Art/UI/M_UI%sMuted.M_UI%sMuted"),*Name.ToString(),*Name.ToString());
        if(UMaterialInterface* Material=LoadObject<UMaterialInterface>(nullptr,*Path)) TalentLockedMaterials.Add(Name,Material);
    }
}

void ARogueHUD::ArtRegion(FName TextureName,FVector2D UV,FVector2D UVSize,float X,float Y,float W,float H,FLinearColor Tint)
{
    UTexture2D* Texture=UIArt.FindRef(TextureName);
    if(!Texture || W<=0 || H<=0) return;
    DrawTexture(Texture,UIOrigin.X+X*UIScale,UIOrigin.Y+Y*UIScale,W*UIScale,H*UIScale,
        UV.X,UV.Y,UVSize.X,UVSize.Y,Tint,BLEND_Translucent);
}

void ARogueHUD::PixelIconFrame(float X,float Y,float Size,bool bEmphasized)
{
    ThemeFrame(ERogueUIFrameRole::Slot,X,Y,Size,Size,false,bEmphasized);
}

void ARogueHUD::Art(FName Name,float X,float Y,float W,float H,FLinearColor Tint)
{
    if(Name==TEXT("BlessingCard"))
    {
        // Preserve the crest and the full original illustration. Matching
        // columns on every row keep the slimmer carved rails continuous.
        const float Edge=FMath::Min(32.f,W*.12f);
        const float PX[]={X,X+Edge,X+W-Edge,X+W};
        const float PY[]={Y,Y+H*.15f,Y+H*.89f,Y+H};
        const float U[]={0,.14f,.86f,1},V[]={0,.15f,.855f,1};
        for(int32 Row=0;Row<3;++Row) for(int32 Col=0;Col<3;++Col)
            ArtRegion(Name,FVector2D(U[Col],V[Row]),FVector2D(U[Col+1]-U[Col],V[Row+1]-V[Row]),
                PX[Col],PY[Row],PX[Col+1]-PX[Col],PY[Row+1]-PY[Row],Tint);
        return;
    }
    ArtRegion(Name,FVector2D::ZeroVector,FVector2D(1,1),X,Y,W,H,Tint);
}

void ARogueHUD::ArtFrame(FName TextureName,float SourceInset,float BorderSize,float X,float Y,float W,float H,FLinearColor Tint)
{
    if(TextureName==TEXT("StonePanel")||TextureName==TEXT("Button"))
    {ThemeFrame(TextureName==TEXT("Button")?ERogueUIFrameRole::Button:ERogueUIFrameRole::Panel,X,Y,W,H,false,false,true,RogueSelectionStyle::Bronze,true,Tint);return;}
    UTexture2D* Texture=UIArt.FindRef(TextureName); if(!Texture) return;
    const bool bButton=TextureName==TEXT("Button"),bStone=TextureName==TEXT("StonePanel");
    // Keep the engraved source corners, but give them a slimmer display rail.
    const float Rail=BorderSize*(bButton?.55f:bStone?.64f:.7f);
    const float BX=FMath::Min(Rail,W*.22f),BY=FMath::Min(Rail,H*.22f);
    const float U=bButton?.10f:bStone?.20f:SourceInset/FMath::Max(1,Texture->GetSizeX());
    const float V=bButton?.24f:bStone?.20f:SourceInset/FMath::Max(1,Texture->GetSizeY());
    // Preserve originals. Only omit the measured transparent padding of the button.
    const FVector2D UVOrigin=bButton?FVector2D(.009f,.17f):FVector2D::ZeroVector;
    const FVector2D UVSpan=bButton?FVector2D(.982f,.61f):FVector2D(1,1);
    const float PX[]={X,X+BX,X+W-BX,X+W},PY[]={Y,Y+BY,Y+H-BY,Y+H};
    const float TX[]={0,U,1-U,1},TY[]={0,V,1-V,1};
    for(int32 Row=0;Row<3;++Row) for(int32 Col=0;Col<3;++Col)
    {
        if(bStone&&MenuTheme>=0&&Col==1&&Row==1)
        {
            Rect(PX[Col],PY[Row],PX[Col+1]-PX[Col],PY[Row+1]-PY[Row],RogueSelectionStyle::PanelFill.CopyWithNewOpacity(.64f));
            continue;
        }
        FVector2D Start(TX[Col],TY[Row]),Span(TX[Col+1]-TX[Col],TY[Row+1]-TY[Row]);
        // Straight engraved edge samples keep the central trident from stretching.
        if(bStone&&Col==1&&Row!=1) { Start.X=.225; Span.X=.12; }
        ArtRegion(TextureName,UVOrigin+Start*UVSpan,Span*UVSpan,PX[Col],PY[Row],PX[Col+1]-PX[Col],PY[Row+1]-PY[Row],Tint);
    }
}

void ARogueHUD::Ornament(int32 Index,float X,float Y,float W,float H,FLinearColor Tint)
{
    if(Index<0||Index>=16) return;
    // Original atlas is 1254 square. The horizontal wreath has large transparent
    // vertical padding; source-region selection preserves its illustrated shape.
    const FVector2D CellOrigin((Index%4)*.25f,(Index/4)*.25f);
    const FVector2D LocalMin=Index==1?FVector2D(.008f,.30f):FVector2D::ZeroVector;
    const FVector2D LocalSize=Index==1?FVector2D(.984f,.45f):FVector2D(1,1);
    const float Fit=FMath::Min(W/LocalSize.X,H/LocalSize.Y);
    const float DrawW=LocalSize.X*Fit,DrawH=LocalSize.Y*Fit;
    ArtRegion(TEXT("Ornaments"),CellOrigin+LocalMin*.25f,LocalSize*.25f,X+(W-DrawW)*.5f,Y+(H-DrawH)*.5f,DrawW,DrawH,Tint);
}

bool ARogueHUD::SampledMasteryIcon(int32 Cell,float X,float Y,float Size,FLinearColor Tint,bool bDiamond,bool bMuted)
{
    if(Cell<0||Cell>=32||Size<=0)return false;
    const bool bScarcity=Cell>=16;
    const uint32 CellBit=bScarcity?0u:1u<<Cell;
    auto RecordPath=[&](bool bSampled,const TCHAR* Reason)
    {
        if(bScarcity)
        {
            const uint32 Bit=1u<<(Cell-16);
            if(bSampled){SampledScarcityIconCells|=Bit;FallbackScarcityIconCells&=~Bit;}
            else {FallbackScarcityIconCells|=Bit;SampledScarcityIconCells&=~Bit;}
            return;
        }
        const bool bChanged=((bSampled?SampledIconCells:FallbackIconCells)&CellBit)==0;
        if(bSampled){SampledIconCells|=CellBit;FallbackIconCells&=~CellBit;}
        else {FallbackIconCells|=CellBit;SampledIconCells&=~CellBit;}
        if(bChanged&&FApp::IsUnattended()&&FParse::Param(FCommandLine::Get(),TEXT("RogueHostVisualAudit")))
            UE_LOG(LogTemp,Display,TEXT("Host icon cell %d: %s (%s)"),Cell,bSampled?TEXT("32px sampled"):TEXT("texture fallback"),Reason);
    };
    if(!PixelIconMaterial){RecordPath(false,TEXT("missing material"));return false;}
    UTexture2D* Atlas=UIArt.FindRef(bScarcity?TEXT("ScarcityIcons"):Cell>=12?TEXT("HelmIcons"):TEXT("MasteryIcons"));
    // Editor imports finish textures/shaders asynchronously. Do not cache a
    // tile against their temporary resources or report a successful blank
    // draw; the caller's original texture path is safe until they are ready.
    if(!Atlas||!Atlas->GetResource()){RecordPath(false,TEXT("atlas resource pending"));return false;}
    if(!PixelIconMaterial->IsComplete()||PixelIconMaterial->IsCompiling()){RecordPath(false,TEXT("shader pending"));return false;}
#if WITH_EDITOR
    if(Atlas->IsCompiling()){RecordPath(false,TEXT("atlas compiling"));return false;}
#endif
    // Immutable instances avoid changing the UV/tint of an earlier queued tile.
    const FString Key=FString::Printf(TEXT("%d/%d/%d/%s"),Cell,bDiamond?1:0,bMuted?1:0,*Tint.ToString());
    UMaterialInstanceDynamic* Instance=PixelIconInstances.FindRef(Key);
    if(!Instance)
    {
        Instance=UMaterialInstanceDynamic::Create(PixelIconMaterial,this);
        Instance->SetTextureParameterValue(TEXT("AtlasTexture"),Atlas);
        Instance->SetScalarParameterValue(TEXT("CellU"),(Cell%4)*.25f);
        Instance->SetScalarParameterValue(TEXT("CellV"),(Cell/4)*.25f);
        if(bScarcity)
        {
            FVector2D Origin,Span;
            if(!RogueScarcityItemArt::GetUV(Cell-16,Origin,Span))return false;
            Instance->SetScalarParameterValue(TEXT("CellU"),Origin.X);
            Instance->SetScalarParameterValue(TEXT("CellV"),Origin.Y);
            Instance->SetScalarParameterValue(TEXT("CellSpan"),Span.X);
            Instance->SetScalarParameterValue(TEXT("SquareFit"),RogueScarcityItemArt::SquareFit);
            Instance->SetScalarParameterValue(TEXT("AlphaThreshold"),.08f);
        }
        else if(Cell>=12)
        {
            // Dedicated padded helms share the coarse 32px sampler used by powers.
            Instance->SetScalarParameterValue(TEXT("CellU"),((Cell-12)%2)*.5f);
            Instance->SetScalarParameterValue(TEXT("CellV"),((Cell-12)/2)*.5f);
            Instance->SetScalarParameterValue(TEXT("CellSpan"),.5f);
            Instance->SetScalarParameterValue(TEXT("SquareFit"),.82f);
        }
        Instance->SetScalarParameterValue(TEXT("Diamond"),bDiamond?1.f:0.f);
        Instance->SetScalarParameterValue(TEXT("Grayscale"),bMuted?1.f:0.f);
        Instance->SetVectorParameterValue(TEXT("Tint"),Tint);
        PixelIconInstances.Add(Key,Instance);
    }
    DrawMaterial(Instance,UIOrigin.X+X*UIScale,UIOrigin.Y+Y*UIScale,Size*UIScale,Size*UIScale,0,0,1,1);
    RecordPath(true,TEXT("atlas and shaders ready"));
    return true;
}

void ARogueHUD::DrawBackdropArtCover(FName Name,FVector2D UV,FVector2D UVSize)
{
    if(!Canvas||UIScale<=0)return;
    const auto* Texture=UIArt.FindRef(Name).Get();if(!Texture)return;
    const FBox2D Cover=RogueBackdropLayout::Cover(FVector2D(Canvas->SizeX,Canvas->SizeY),FVector2D(Texture->GetSizeX()*UVSize.X,Texture->GetSizeY()*UVSize.Y));
    const FVector2D At=(Cover.Min-UIOrigin)/UIScale,Size=Cover.GetSize()/UIScale;
    ArtRegion(Name,UV,UVSize,At.X,At.Y,Size.X,Size.Y);
}

void ARogueHUD::SampledPowerAtlasIcon(FName AtlasName,int32 Cell,int32 Columns,float X,float Y,float Size,FLinearColor Tint,bool bDiamond)
{
    UTexture2D* Texture=UIArt.FindRef(AtlasName);
    if(!Canvas||!Texture||!Texture->GetResource()||Columns<=0||Cell<0||Cell>=Columns*Columns||Size<=0)return;
    // Legacy power/Pan sheets have painted square backgrounds. Preserve the
    // existing diamond crop, but enforce the same 32 texel-center budget as
    // Mastery. One triangle batch avoids both a new shader dependency and a
    // high-detail loading fallback. Constant UVs make each tile one sample.
    constexpr int32 Grid=32;
    const float DrawSize=Size*.76f,AtX=X+(Size-DrawSize)*.5f,AtY=Y+(Size-DrawSize)*.5f;
    const FVector2D CellUV(double(Cell%Columns)/Columns,double(Cell/Columns)/Columns);
    TArray<FCanvasUVTri> Triangles;
    Triangles.Reserve(Grid*Grid*2);
    for(int32 Row=0;Row<Grid;++Row)for(int32 Col=0;Col<Grid;++Col)
    {
        const FVector2D Center((Col+.5)/Grid,(Row+.5)/Grid);
        if(bDiamond&&FMath::Abs(Center.X-.5)+FMath::Abs(Center.Y-.5)>.48)continue;
        const float L=FMath::RoundToFloat(UIOrigin.X+(AtX+DrawSize*Col/Grid)*UIScale);
        const float R=FMath::RoundToFloat(UIOrigin.X+(AtX+DrawSize*(Col+1)/Grid)*UIScale);
        const float T=FMath::RoundToFloat(UIOrigin.Y+(AtY+DrawSize*Row/Grid)*UIScale);
        const float B=FMath::RoundToFloat(UIOrigin.Y+(AtY+DrawSize*(Row+1)/Grid)*UIScale);
        if(R<=L||B<=T)continue;
        const FVector2D UV=CellUV+Center/Columns;
        FCanvasUVTri First;
        First.V0_Pos=FVector2D(L,T);First.V1_Pos=FVector2D(R,T);First.V2_Pos=FVector2D(R,B);
        First.V0_UV=First.V1_UV=First.V2_UV=UV;
        First.V0_Color=First.V1_Color=First.V2_Color=Tint;
        Triangles.Add(First);
        FCanvasUVTri Second=First;
        Second.V1_Pos=FVector2D(R,B);Second.V2_Pos=FVector2D(L,B);
        Triangles.Add(Second);
    }
    if(!Triangles.Num())return;
    FCanvasTriangleItem Item(Triangles,Texture->GetResource());
    Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
}

void ARogueHUD::PowerIcon(int32 Index,float X,float Y,float Size,FLinearColor Tint)
{
    if(Index>=90&&Index<=101)
    {
        const int32 Cell=Index-90;
        SampledMasteryIcon(Cell,X,Y,Size,Tint);
        return;
    }
    if(Index==60) Index=88; // Ninth school emblem; old school/art IDs remain stable.
    if(Index>=80&&Index<96)
    {
        SampledPowerAtlasIcon(TEXT("PanIcons"),Index-80,4,X,Y,Size,Tint,false);
        return;
    }
    if(Index<0||Index>=64) return;
    SampledPowerAtlasIcon(TEXT("PowerIcons"),Index,8,X,Y,Size,Tint,false);
}

void ARogueHUD::DiamondPowerIcon(int32 Index,float X,float Y,float Size,FLinearColor Tint)
{
    const bool bMastery=Index>=90&&Index<=101;
    if(bMastery){SampledMasteryIcon(Index-90,X,Y,Size,Tint,true);return;}
    if(Index==60) Index=88;
    const bool bPan=!bMastery&&Index>=80&&Index<96;
    if(Index<0||(!bPan&&Index>=64))return;
    SampledPowerAtlasIcon(bPan?TEXT("PanIcons"):TEXT("PowerIcons"),bPan?Index-80:Index,bPan?4:8,X,Y,Size,Tint,true);
}

bool ARogueHUD::TalentIconRegion(int32 CatalogIndex,FName& TextureName,FVector2D& UV,FVector2D& UVSize)
{
    const auto& Talents=URogueProgression::GetTalents();
    if(!Talents.IsValidIndex(CatalogIndex)) return false;
    const FName Character=Talents[CatalogIndex].CharacterId;
    const int32 CharacterIndex=Character==TEXT("FallenHoplite")?0:Character==TEXT("Hecate")?1:Character==TEXT("Atalanta")?2:Character==TEXT("StyxWolf")?3:INDEX_NONE;
    if(CharacterIndex==INDEX_NONE) return false;
    const int32 Local=Talents[CatalogIndex].IconIndex;
    if(Local<0||Local>=60) return false;
    static const FName Names[]={TEXT("TalentHoplite"),TEXT("TalentHecate"),TEXT("TalentAtalanta"),TEXT("TalentWolf")};
    TextureName=Names[CharacterIndex];
    // Cell positions correspond to the stable IDs in TalentArtPlan.json.
    // A half-texel inset prevents a neighboring tile bleeding into its frame.
    UV=FVector2D(Local%8,Local/8)*.125f;
    UVSize=FVector2D(.125f,.125f);
    if(CharacterIndex==3)
    {
        const int32 Cell=Local==5?10:Local==14?11:Local==37?12:Local==18?13:INDEX_NONE;
        if(Cell!=INDEX_NONE) { TextureName=TEXT("PanIcons"); UV=FVector2D(Cell%4,Cell/4)*.25f; UVSize=FVector2D(.25f,.25f); }
    }
    return true;
}

void ARogueHUD::TalentIcon(int32 CatalogIndex,float X,float Y,float Size,FLinearColor Tint,float Desaturation)
{
    FName Name; FVector2D UV,Span;
    if(!TalentIconRegion(CatalogIndex,Name,UV,Span)||Size<=0) return;
    UTexture2D* Texture=UIArt.FindRef(Name); if(!Texture) return;
    const FVector2D Inset(.5/FMath::Max(1,Texture->GetSizeX()),.5/FMath::Max(1,Texture->GetSizeY()));
    UV+=Inset; Span-=Inset*2;
    if(Desaturation>.5f)
    {
        if(UMaterialInterface* Material=TalentLockedMaterials.FindRef(Name))
        {
            FCanvasTileItem Item(UIOrigin+FVector2D(X,Y)*UIScale,Material->GetRenderProxy(),FVector2D(Size,Size)*UIScale,UV,UV+Span);
            Item.SetColor(Tint);
            Canvas->DrawItem(Item);
            return;
        }
    }
    ArtRegion(Name,UV,Span,X,Y,Size,Size,Tint);
}

void ARogueHUD::TalentBackdrop(int32 CharacterIndex,float X,float Y,float W,float H)
{
    if(CharacterIndex<0||CharacterIndex>=4||W<=0||H<=0) return;
    static const FName Names[]={TEXT("TreeHoplite"),TEXT("TreeHecate"),TEXT("TreeAtalanta"),TEXT("TreeWolf")};
    UTexture2D* Texture=UIArt.FindRef(Names[CharacterIndex]); if(!Texture) return;
    const float SourceAspect=float(Texture->GetSizeX())/FMath::Max(1,Texture->GetSizeY());
    const float TargetAspect=W/H;
    const FVector2D Span=SourceAspect>TargetAspect?FVector2D(TargetAspect/SourceAspect,1):FVector2D(1,SourceAspect/TargetAspect);
    ArtRegion(Names[CharacterIndex],(FVector2D(1,1)-Span)*.5,Span,X,Y,W,H,FLinearColor(.60f,.60f,.60f,1));
}

void ARogueHUD::TalentFrame(bool bKeystone,bool bOwned,bool bSelected,float X,float Y,float Size,FLinearColor Tint)
{
    const int32 Index=bKeystone?3:bSelected?2:bOwned?1:0;
    // Measured original rectangles: the illustrator's first row exceeds a quarter
    // of the sheet. Sampling the actual frame avoids clipping its lower ornament.
    const float Left[]={16,329,632,943},Right[]={308,619,923,1242};
    const FVector2D UV(Left[Index]/1254.f,44.f/1254.f),Span((Right[Index]-Left[Index])/1254.f,317.f/1254.f);
    const float Edge=FMath::Clamp(Size*.062f,2.5f,7.f);
    const float P[]={0,Edge,Size-Edge,Size},U[]={0,.24f,.77f,1},V[]={0,.31f,.78f,1};
    for(int32 Row=0;Row<3;++Row) for(int32 Col=0;Col<3;++Col)
    {
        if(Row==1&&Col==1) continue;
        ArtRegion(TEXT("RefinementUI"),UV+FVector2D(U[Col],V[Row])*Span,
            FVector2D(U[Col+1]-U[Col],V[Row+1]-V[Row])*Span,X+P[Col],Y+P[Row],P[Col+1]-P[Col],P[Row+1]-P[Row],Tint);
    }
}

void ARogueHUD::DeityName(int32 School,float X,float Y,float W,float H,FLinearColor Tint)
{
    // School names stay live text when the surrounding art changes resolution.
    const TArray<FString>& Names=URogueDivinity::GetSchoolNames();
    if(!Names.IsValidIndex(School)) return;
    Label(Names[School].ToUpper(),X+W*.5f,Y,28,Tint,W,true,H,true);
}

void ARogueHUD::CharacterPortrait(FName CharacterId,float X,float Y,float W,float H)
{
    URogueAnimationProfile* Animation=PortraitProfiles.FindRef(CharacterId);
    if(!Animation)
    {
        Animation=URogueAnimationProfile::Resolve(CharacterId);
        if(Animation)PortraitProfiles.Add(CharacterId,Animation);
    }
    if(Animation&&Animation->HasAuthoredPixelScale())
    {
        UTexture2D* Texture=Animation->Texture.LoadSynchronous();
        const auto* Clip=Animation->FindClip(ERogueAnimationState::Idle);
        if(Texture&&Clip&&Texture->GetSizeX()>0&&Texture->GetSizeY()>0)
        {
            const auto Frame=Animation->GetFrameLayout(Clip->FirstFrame);
            FVector2D UVMax=Frame.UVMax;
            // The small portrait retains Keiana's whole body, head and sword
            // hilt. The distant blade tip must not shrink her face in the icon.
            if(CharacterId==TEXT("StyxWolf"))UVMax.X=FMath::Min(UVMax.X,Frame.Anchor.X+24./Texture->GetSizeX());
            const FVector2D Span=UVMax-Frame.UVMin;
            const double Width=Span.X*Texture->GetSizeX(),Height=Span.Y*Texture->GetSizeY();
            if(Width>0&&Height>0)
            {
                const double Scale=FMath::Min(double(W)/Width,double(H)/Height);
                DrawTexture(Texture,UIOrigin.X+(X+(W-Width*Scale)*.5)*UIScale,UIOrigin.Y+(Y+(H-Height*Scale)*.5)*UIScale,
                    Width*Scale*UIScale,Height*Scale*UIScale,Frame.UVMin.X,Frame.UVMin.Y,Span.X,Span.Y,FLinearColor::White,BLEND_Translucent);
                return;
            }
        }
    }
    if(UIArt.FindRef(TEXT("CombatPortraits")))
    {
        const int32 Index=CharacterId==TEXT("Hecate")?1:CharacterId==TEXT("Atalanta")?2:CharacterId==TEXT("StyxWolf")?3:0;
        // Measured alpha bounds preserve every weapon tip and natural silhouette.
        const FIntRect Regions[]={{51,10,577,631},{663,97,1250,632},{39,656,599,1237},{609,660,1230,1227}};
        const FIntRect& R=Regions[Index];const float Scale=FMath::Min(W/R.Width(),H/R.Height());
        const float Width=R.Width()*Scale,Height=R.Height()*Scale;
        ArtRegion(TEXT("CombatPortraits"),FVector2D(R.Min.X/1254.,R.Min.Y/1254.),FVector2D(R.Width()/1254.,R.Height()/1254.),
            X+(W-Width)*.5f,Y+(H-Height)*.5f,Width,Height);
        return;
    }
    if(CharacterId==TEXT("StyxWolf"))
    {
        const float Size=FMath::Min(W,H);
        ArtRegion(TEXT("WolfRelics"),FVector2D(20./1254.,0),FVector2D(609./1254.,609./1254.),X+(W-Size)*.5f,Y+(H-Size)*.5f,Size,Size);
        return;
    }
    const int32 Index=CharacterId==TEXT("Hecate")?1:CharacterId==TEXT("Atalanta")?2:0;
    // The illustrator's square portraits remain whole and are fitted, never cropped.
    const float Size=FMath::Min(W,H);
    ArtRegion(TEXT("CharacterPortraits"),FVector2D(Index/3.f,0),FVector2D(1.f/3.f,1),X+(W-Size)*.5f,Y+(H-Size)*.5f,Size,Size);
}
