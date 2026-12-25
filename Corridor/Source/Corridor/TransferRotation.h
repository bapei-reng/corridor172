#pragma once
#include "CoreMinimal.h"

namespace Transfer
{
// Snap only on approach. A fresh press from a right angle always leaves it.
inline double TurnStep(double Angle,int Direction)
{
    const double Next=Angle+5.*Direction;
    const double Target=FMath::RoundToDouble(Next/90.)*90.;
    if(!FMath::IsNearlyZero(FMath::Fmod(Target,360.)) &&
        FMath::Abs(Next-Target)<=5. && FMath::Abs(Next-Target)<FMath::Abs(Angle-Target))
        return Target;
    return Next;
}
}
