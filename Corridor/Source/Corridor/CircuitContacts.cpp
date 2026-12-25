#include "CircuitContacts.h"

namespace Circuit
{
// Match the preview material's bilinear filtering in linear light. Only evaluate
// the three socket neighborhoods and never read back the GPU or HUD overlays.
static bool OrangeAt(TConstArrayView<FColor> Pixels, FIntPoint Size, FVector2D UV)
{
    if (UV.X<0 || UV.Y<0 || UV.X>1 || UV.Y>1) return false;
    const double X = FMath::Clamp(UV.X*Size.X-.5, 0., double(Size.X-1));
    const double Y = FMath::Clamp(UV.Y*Size.Y-.5, 0., double(Size.Y-1));
    const int X0 = int(X), Y0 = int(Y);
    const int X1 = FMath::Min(X0+1,Size.X-1), Y1 = FMath::Min(Y0+1,Size.Y-1);
    auto Row = [&](int J)
    {
        const auto A = FLinearColor::FromSRGBColor(Pixels[J*Size.X+X0]);
        const auto B = FLinearColor::FromSRGBColor(Pixels[J*Size.X+X1]);
        return FMath::Lerp(A,B,float(X-X0));
    };
    const FLinearColor C = FMath::Lerp(Row(Y0),Row(Y1),float(Y-Y0));
    return C.R>.40f && C.G>.045f && C.R>2.1f*C.G && C.G>1.8f*C.B;
}

FContactResult MeasureContacts(TConstArrayView<FColor> Photo, FIntPoint Size, const FHomography& Inverse)
{
    FContactResult Result;
    if (Size.X<=0 || Size.Y<=0 || int64(Size.X)*Size.Y!=Photo.Num()) return Result;
    // The visible ring is outside the copper pad for readability. The actual
    // target disk has the same radius as the pad in the 600 x 400 template.
    constexpr int HalfWindow = 48;
    for (int I=0; I<ContactCount; ++I)
    {
        int Intersection=0, Union=0;
        for (int Y=-HalfWindow; Y<=HalfWindow; ++Y)
        for (int X=-HalfWindow; X<=HalfWindow; ++X)
        {
            const bool Inside = X*X + Y*Y < ContactRadius*ContactRadius;
            const FVector2D UV = (Sockets[I]+FVector2D(X,Y))/FlatExtent;
            FVector2D SourceUV;
            const bool Pad = Inverse.Project(UV,SourceUV) && OrangeAt(Photo,Size,SourceUV);
            Intersection += int(Inside && Pad);
            Union += int(Inside || Pad);
        }
        Result.IoU[I] = double(Intersection)/Union;
    }
    return Result;
}
}
