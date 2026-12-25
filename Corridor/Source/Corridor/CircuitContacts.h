#pragma once

#include "CircuitRectification.h"

namespace Circuit
{
inline constexpr int ContactCount = 3;
inline constexpr double ContactRadius = 21.;
inline constexpr double RequiredIoU = .70;
inline const FVector2D FlatExtent(599,399);
inline const FVector2D Sockets[ContactCount] = {{116,114},{286,296},{474,194}};

struct FContactResult
{
    double IoU[ContactCount]{};
    bool Pass(int I) const { return IoU[I] >= RequiredIoU; }
    int Matches() const { return int(Pass(0)) + int(Pass(1)) + int(Pass(2)); }
    bool Connected() const { return Matches() == ContactCount; }
};

// Inverse maps rectified UV to the unannotated photo UV. The source is sRGB.
FContactResult MeasureContacts(TConstArrayView<FColor> Photo, FIntPoint Size, const FHomography& Inverse);
}
