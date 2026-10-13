#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueSettings.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

void ARogueHUD::DrawGroundItemLabels()
{
    const auto* Game=Mode();const auto* Preferences=Settings();
    if (!Game || !Game->Hero || !Preferences || !Canvas || !PlayerOwner || UIScale<=0.f
        || Game->bInSanctuary || Game->bRunOverviewOpen
        || (Game->Phase!=ERoguePhase::Playing && Game->Phase!=ERoguePhase::Paused)) return;

    struct FNearbyLabel { ARoguePickup* Pickup;float DistanceSquared; };
    TArray<FNearbyLabel> Nearby;
    const FVector HeroLocation=Game->Hero->GetActorLocation();
    for (TActorIterator<ARoguePickup> It(GetWorld());It;++It)
    {
        ARoguePickup* Pickup=*It;
        if (!IsValid(Pickup) || Pickup->Kind!=ERoguePickupKind::Equipment || Pickup->IsConsumed()
            || Pickup->IsHidden() || !Preferences->ShouldShowGroundItemLabel(Pickup->Item.Rarity)) continue;
        const float DistanceSquared=FVector::DistSquared2D(HeroLocation,Pickup->GetActorLocation());
        if (DistanceSquared<=FMath::Square(850.f)) Nearby.Add({Pickup,DistanceSquared});
    }
    Nearby.Sort([](const FNearbyLabel& A,const FNearbyLabel& B){ return A.DistanceSquared<B.DistanceSquared; });
    TArray<FBox2D> Painted;
    const float SafeLeft=(16.f-UIOrigin.X)/UIScale,SafeRight=(Canvas->SizeX-16.f-UIOrigin.X)/UIScale;
    for (const FNearbyLabel& Entry : Nearby)
    {
        if (Painted.Num()>=8) break;
        FVector2D Screen;
        if (!PlayerOwner->ProjectWorldLocationToScreen(Entry.Pickup->GetActorLocation(),Screen,true)) continue;
        const FVector2D Point=(Screen-UIOrigin)/UIScale;
        // Labels never replace pickups or the minimap. Leave the HUD's top and
        // bottom bands clear and skip crowded labels instead of moving loot.
        if (Point.X<SafeLeft || Point.X>SafeRight || Point.Y<190.f || Point.Y>735.f) continue;
        const FString& Name=Entry.Pickup->Item.Name;
        float Size=12.f;
        while (Size>9.f && MeasureLabel(Name,Size)>270.f) Size-=.5f;
        const float Width=FMath::Min(270.f,MeasureLabel(Name,Size)+4.f),Height=MeasureLineHeight(Size)+2.f;
        const float X=FMath::Clamp(float(Point.X),SafeLeft+Width*.5f+5.f,SafeRight-Width*.5f-5.f);
        const float Y=Point.Y+15.f;
        const FBox2D Bounds(FVector2D(X-Width*.5f-5.f,Y-2.f),FVector2D(X+Width*.5f+5.f,Y+Height+3.f));
        bool bCrowded=false;
        for (const FBox2D& Other : Painted) if (Bounds.Intersect(Other)) { bCrowded=true;break; }
        if (bCrowded) continue;
        Painted.Add(Bounds);
        Rect(Bounds.Min.X,Bounds.Min.Y,Bounds.GetSize().X,Bounds.GetSize().Y,RogueSelectionStyle::PanelFill.CopyWithNewOpacity(.72f));
        Label(Name,X,Y,Size,URogueProgression::RarityColor(Entry.Pickup->Item.Rarity),Width,true,Height);
    }
}
