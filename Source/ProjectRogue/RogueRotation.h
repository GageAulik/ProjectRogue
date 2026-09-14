#pragma once

#include "CoreMinimal.h"

/** Intentional spins and orbits turn counterclockwise as seen in the approved view.
 * The world XY projection and billboard-local XY both use screen-down +Y, so
 * decreasing angles turn counterclockwise. This does not change static headings,
 * aimed attacks, shortest-path steering, wingbeats, or other oscillation.
 */
namespace RogueRotation
{
inline constexpr float CounterClockwiseSign=-1.f;
inline float CounterClockwise(float Magnitude) { return CounterClockwiseSign*FMath::Abs(Magnitude); }
inline FVector CounterClockwiseTangent(const FVector& Radial) { return FVector(Radial.Y,-Radial.X,0.f); }
}
