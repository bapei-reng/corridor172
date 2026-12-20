#pragma once
#include "CoreMinimal.h"

namespace VentPattern
{
using V=FVector2D;
using Poly=TArray<V>;

inline FColor MeshColor(FColor Color)
{
    return FLinearColor::FromSRGBColor(Color).ToFColor(false);
}

// Layering and palette are identical for the source and the moving door.
inline double Depth(int32 Triangle){return .265+.001*Triangle;}
// Use the same local pattern on the wall and in the selected image. Keep the
// full quadrilateral even when a louvre is clipped at a wall edge.
template<class Fn> inline void PaintVent(const Poly& P,Fn Draw)
{
    if(P.Num()!=4) return;
    auto Pt=[&](double X,double Y)
    {
        const double U=X/149.,Vt=Y/67.;
        return FMath::Lerp(FMath::Lerp(P[0],P[1],U),FMath::Lerp(P[3],P[2],U),Vt);
    };
    auto Rect=[&](double X,double Y,double W,double H,FColor Tint)
    {
        const V A=Pt(X,Y),B=Pt(X+W,Y),C=Pt(X+W,Y+H),D=Pt(X,Y+H);
        Draw(A,B,C,Tint); Draw(A,C,D,Tint);
    };
    Rect(0,0,149,67,FColor(13,17,18));
    Rect(.9,.9,147.2,65.2,FColor(76,81,80));
    Rect(1,65,147,1,FColor(138,147,142));
    Rect(1,1,147,1,FColor(44,49,48));
    Rect(5,4.8,139,57.4,FColor(36,40,39));
    Rect(6,5.8,137,55.4,FColor(9,13,15));
    for(int I=0;I<9;++I)
    {
        const double Y=6.7+6.*I;
        Rect(7,Y,135,3.55,FColor(58,66,67));
        Rect(7,Y,135,.84,FColor(104,112,111));
        Rect(7,Y+3.55,135,.8,FColor(29,33,33));
    }
    for(double X:{50.,99.})
    {
        Rect(X-1.7,5.8,3.4,55.4,FColor(28,34,36));
        Rect(X-.9,5.8,1.8,55.4,FColor(96,103,102));
    }
    for(double X:{3.,74.5,146.}) for(double Y:{2.85,64.15})
    {
        Rect(X-1,Y-1,2,2,FColor(24,27,25));
        Rect(X-.54,Y-.52,1.08,1.04,FColor(161,161,150));
    }
}

}
