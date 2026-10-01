#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RoguePowerScrolls.h"
#include "RogueExpedition.h"
#include "RogueScarcityArt.h"
#include "RoguePowerScrollArt.h"
#include "RogueDivineSparkArt.h"
#include "RogueCausewayArt.h"
#include "RogueMaps.h"
#include "RogueDivinity.h"
#include "RoguePowerScrollMarkerLayout.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

void ARogueHUD::DrawPowerScrollMarkers(ARogueGameMode* Game)
{
    if(!Game||!Game->PowerScrolls||!Canvas||!PlayerOwner||UIScale<=0.f)return;
    UTexture2D* Texture=RoguePowerScrollArt::Texture();if(!Texture)return;
    UIArt.Add(TEXT("PowerScroll"),Texture);
    if(auto* SparkTexture=RogueDivineSparkArt::Texture())UIArt.Add(TEXT("DivineSpark"),SparkTexture);
    const FBox2D View(-UIOrigin/UIScale,(FVector2D(Canvas->SizeX,Canvas->SizeY)-UIOrigin)/UIScale);
    // Reopening a menu starts at the current direction instead of sweeping from
    // an obsolete camera position. Ordinary movement, zoom and rebase keep state.
    if(ScrollMarkerMotion.RunId!=Game->RunId||ScrollMarkerMotion.LastDrawFrame+1<GFrameCounter)
    {
        ScrollMarkerMotion.Reset();
        ScrollOutlineInstances.Reset();
        SpringMarkerOutlineInstance=nullptr;
    }
    ScrollMarkerMotion.RunId=Game->RunId;ScrollMarkerMotion.LastDrawFrame=GFrameCounter;
    TArray<FRoguePowerScrollMarker> Markers;Game->PowerScrolls->GetMarkers(Markers);
    TArray<FRoguePowerScrollMarkerInput> Inputs;
    for(const auto& Marker:Markers)
    {
        FVector2D Screen;if(!PlayerOwner->ProjectWorldLocationToScreen(Marker.Position,Screen))continue;
        const FVector2D Target=(Screen-UIOrigin)/UIScale;
        const float Extent=Marker.bExploration?62.f:46.f;
        Inputs.Add({Marker.Id,Target,Extent});
    }
    FVector SpringPosition;FVector2D SpringScreen;
    if(Game->Expedition&&Game->Expedition->GetScarcityMarker(SpringPosition)&&PlayerOwner->ProjectWorldLocationToScreen(SpringPosition,SpringScreen))
        Inputs.Add({URogueExpedition::ScarcityMarkerId,(SpringScreen-UIOrigin)/UIScale,58.f});
    if(Game->Divinity)for(int32 Index=0;Index<Game->Divinity->GetDivineSparkRewardCount();++Index)
    {
        FVector SparkPosition;FVector2D SparkScreen;
        if(Game->Divinity->GetDivineSparkMarker(SparkPosition,Index)&&PlayerOwner->ProjectWorldLocationToScreen(SparkPosition,SparkScreen))
            Inputs.Add({URogueDivinity::GetDivineSparkMarkerId(Index),(SparkScreen-UIOrigin)/UIScale,58.f});
    }
    ScrollMarkerMotion.Update(Inputs,View,RoguePowerScrollMarkerLayout::HUDReservations(),FMath::Clamp(float(FApp::GetDeltaTime()),0.f,.1f));
    for(const auto& Visual:ScrollMarkerMotion.Visuals)
    {
        const FVector2D Center=Visual.Center;
        const bool bSpring=Visual.Id==URogueExpedition::ScarcityMarkerId;
        const bool bSpark=Game->Divinity&&Visual.Id<=URogueDivinity::DivineSparkMarkerId&&
            Visual.Id>URogueDivinity::DivineSparkMarkerId-Game->Divinity->GetDivineSparkRewardCount();
        const bool bChalice=bSpark&&RogueMaps::IsCauseway(Game->GetActiveMapId());
        const auto ChaliceRegion=RogueCausewayArt::Region(TEXT("Chalice"),0);
        UTexture2D* IconTexture=bChalice?RogueCausewayArt::Texture(TEXT("Chalice")):bSpark?RogueDivineSparkArt::Texture():Texture;
        const FVector2D IconMin=bChalice?ChaliceRegion.UVMin:bSpark?RogueDivineSparkArt::UVMin():RoguePowerScrollArt::UVMin();
        const FVector2D IconSize=bChalice?ChaliceRegion.UVSize:bSpark?RogueDivineSparkArt::UVSize():RoguePowerScrollArt::UVSize();
        const float H=Visual.Extent>50?45.f:31.f,W=H*(bChalice?RogueCausewayArt::Aspect(TEXT("Chalice")):bSpark?RogueDivineSparkArt::Aspect():RoguePowerScrollArt::Aspect());
        if(!bSpring&&!bSpark&&IconTexture&&IconTexture->GetResource()&&ScrollOutlineMaterial&&ScrollOutlineMaterial->IsComplete()&&!ScrollOutlineMaterial->IsCompiling())
        {
            // One instance per reward keeps queued draws from sharing opacity
            // or UV parameters. Only the transparent silhouette gains color.
            UMaterialInstanceDynamic* Outline=ScrollOutlineInstances.FindRef(Visual.Id);
            if(!Outline)
            {
                Outline=UMaterialInstanceDynamic::Create(ScrollOutlineMaterial,this);
                Outline->SetTextureParameterValue(TEXT("ScrollTexture"),IconTexture);
                ScrollOutlineInstances.Add(Visual.Id,Outline);
            }
            const float Stroke=RoguePowerScrollArt::MarkerStroke(UIScale);
            const FVector2D Step=IconSize*FVector2D(Stroke/W,Stroke/H);
            const FVector2D UV=IconMin-Step,Span=IconSize+Step*2;
            Outline->SetVectorParameterValue(TEXT("Region"),FLinearColor(UV.X,UV.Y,Span.X,Span.Y));
            Outline->SetVectorParameterValue(TEXT("Step"),FLinearColor(Step.X,Step.Y,0,0));
            Outline->SetScalarParameterValue(TEXT("Opacity"),Visual.Opacity);
            DrawMaterial(Outline,UIOrigin.X+(Center.X-W*.5f-Stroke)*UIScale,UIOrigin.Y+(Center.Y-H*.5f-Stroke)*UIScale,
                (W+Stroke*2)*UIScale,(H+Stroke*2)*UIScale,0,0,1,1);
        }
        if(bSpark)
        {
            UMaterialInterface* Material=bChalice?RogueCausewayArt::ChaliceMarkerMaterial():RogueDivineSparkArt::MarkerMaterial();
            if(Material&&Material->IsComplete()&&!Material->IsCompiling())
            {
                UMaterialInstanceDynamic* Instance=ScrollOutlineInstances.FindRef(Visual.Id);
                if(!Instance){Instance=UMaterialInstanceDynamic::Create(Material,this);ScrollOutlineInstances.Add(Visual.Id,Instance);}
                Instance->SetScalarParameterValue(TEXT("Opacity"),Visual.Opacity);
                // One coarse sampling pass owns both vessel RGB and its yellow
                // outline. Never fall back to a detailed full source sheet.
                DrawMaterial(Instance,UIOrigin.X+(Center.X-W*.5f)*UIScale,UIOrigin.Y+(Center.Y-H*.5f)*UIScale,W*UIScale,H*UIScale,0,0,1,1);
            }
        }
        else if(bSpring)
        {
            const float SpringH=40.f,SpringW=SpringH*RogueScarcityArt::SpringAspect();
            LoadUIArt();
            UTexture2D* SpringTexture=RogueScarcityArt::SpringTexture();
            bool bSpringReady=SpringTexture&&SpringTexture->GetResource()&&SpringIconMaterial&&
                SpringIconMaterial->IsComplete()&&!SpringIconMaterial->IsCompiling();
#if WITH_EDITOR
            if(SpringTexture&&SpringTexture->IsCompiling())bSpringReady=false;
#endif
            if(bSpringReady&&SpringMarkerOutlineMaterial&&SpringMarkerOutlineMaterial->IsComplete()&&!SpringMarkerOutlineMaterial->IsCompiling())
            {
                if(!SpringMarkerOutlineInstance)SpringMarkerOutlineInstance=UMaterialInstanceDynamic::Create(SpringMarkerOutlineMaterial,this);
                // Dilate the same 64px sampled alpha used by SpringIcon. Its
                // original RGB and aspect-correct fit are drawn separately.
                const float Stroke=RoguePowerScrollArt::MarkerStroke(UIScale);
                SpringMarkerOutlineInstance->SetVectorParameterValue(TEXT("Step"),FLinearColor(Stroke/SpringW,Stroke/SpringH,0,0));
                SpringMarkerOutlineInstance->SetScalarParameterValue(TEXT("Opacity"),Visual.Opacity);
                DrawMaterial(SpringMarkerOutlineInstance,UIOrigin.X+(Center.X-SpringW*.5f-Stroke)*UIScale,
                    UIOrigin.Y+(Center.Y-SpringH*.5f-Stroke)*UIScale,(SpringW+Stroke*2)*UIScale,(SpringH+Stroke*2)*UIScale,0,0,1,1);
                SpringMarkerOutlineDrawFrame=GFrameCounter;
            }
            SpringIcon(Center.X-SpringW*.5f,Center.Y-SpringH*.5f,SpringW,SpringH,FLinearColor(1,1,1,Visual.Opacity));
        }
        else ArtRegion(bSpark?TEXT("DivineSpark"):TEXT("PowerScroll"),IconMin,IconSize,Center.X-W*.5f,Center.Y-H*.5f,W,H,FLinearColor(1,1,1,Visual.Opacity));
        const FVector2D Direction=Visual.Direction,Side(-Direction.Y,Direction.X);
        const FVector2D Tip=Center+Direction*(Visual.Extent*.5f-2.f),Base=Tip-Direction*7.f;
        const FLinearColor Gold(.96f,.75f,.39f,Visual.Opacity);
        Line(Tip.X,Tip.Y,Base.X+Side.X*4.f,Base.Y+Side.Y*4.f,Gold,2.f);
        Line(Tip.X,Tip.Y,Base.X-Side.X*4.f,Base.Y-Side.Y*4.f,Gold,2.f);
    }
}
