#pragma once
#include "CoreMinimal.h"
namespace RogueLobbyRestartArt {
struct FAsset { const TCHAR* Name; FVector2D Size, Anchor, AlphaSize; };
inline const FAsset* Find(FName Name) {
static const FAsset Assets[] = {
 {TEXT("Pillar"),{112.f,320.f},{0.500000000f,0.946875000f},{72.f,289.f}},
 {TEXT("Mirror"),{224.f,317.f},{0.500000000f,0.946372240f},{111.f,294.f}},
 {TEXT("Shop"),{155.f,160.f},{0.500000000f,0.931250000f},{135.f,140.f}},
 {TEXT("Tent"),{144.f,178.f},{0.500000000f,0.932584270f},{121.f,156.f}},
 {TEXT("Stash"),{55.f,64.f},{0.500000000f,0.890625000f},{43.f,52.f}},
 {TEXT("DrapedWall"),{256.f,256.f},{0.500000000f,0.980468750f},{211.f,247.f}},
 {TEXT("Grotto"),{125.f,184.f},{0.500000000f,0.967391304f},{68.f,174.f}},
 {TEXT("Library"),{124.f,144.f},{0.500000000f,0.909722222f},{106.f,124.f}},
 {TEXT("Dial"),{512.f,512.f},{0.500000000f,0.972656250f},{490.f,490.f}},
 {TEXT("Paving"),{128.f,128.f},{0.500000000f,0.500000000f},{128.f,128.f}},
 {TEXT("Campfire"),{48.f,48.f},{0.500000000f,0.916666667f},{31.f,42.f}},
};
for(const auto& Asset:Assets) if(Name==Asset.Name) return &Asset;
return nullptr;
}
}
