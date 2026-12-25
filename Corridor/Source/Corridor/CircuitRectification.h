#pragma once

#include "CoreMinimal.h"

namespace Circuit
{
// Four ordered corners A (top left), B, C and D, in image coordinates (y down).
using FQuad = TStaticArray<FVector2D, 4>;

struct FHomography
{
    FVector3d Rows[3];
    bool Project(FVector2D Point, FVector2D& Result) const;
};

// All coordinates use the same convention on each side. Works in pixels or UVs.
// On invalid, crossed or nearly collinear input, leave both outputs unchanged.
bool Solve(const FQuad& Source, const FQuad& Target, FHomography& Forward, FHomography& Inverse);
}
