#pragma once
#include "CoreMinimal.h"

namespace SkyRun
{
using V = FVector2D;
constexpr double Window = 5.;
constexpr double Slow = .1;
constexpr double GhostTime = 10.;
inline const FVector Ring(-1680,-1250,646);
inline const FVector Checkpoints[] = {
    {-2200,-2120,0},{620,-1400,-380},{600,360,-380},{200,2110,-860},{-1710,-150,380}
};
inline const FVector Sight[] = {
    {-1830,-1400,162},{755,-1400,-218},{600,338,-218},{200,2110,-698},{-1710,-150,542}
};
inline const FVector NearArc(-640,2410,-608), FarArc(-736.66666667,2510,-608);
inline constexpr double Layers[] = {-710,-895,-1080};

struct FPlate
{
    FVector Center,Right;
    double Size;
    FVector At(V UV) const { return Center+(Right*UV.X-FVector::UpVector*UV.Y)*(Size/128.); }
    bool Hit(FVector Eye,FVector Ray,V& Out) const;
};

// Gameplay uses only occupancy and probe coordinates. Textures are a view of this data.
using FMask=TArray<uint8>;
constexpr int PixelCount=128*128;

struct FEdit
{
    bool Selected=false,Placed=false,Flip=false;
    double Scale=1.,Angle=0.;
    V Offset=V::ZeroVector;
    V Transform(V Point) const
    {
        if(Flip) Point.X=-Point.X;
        return Offset+Point.GetRotated(Angle)*Scale;
    }
};
struct FResult
{
    FMask Pixels;
    int Missing=0,Extra=0,Matches=0;
    double IoU=0.;
};
inline V Socket(int Stage){return Stage==4?V(28,-24):V::ZeroVector;}

struct FPuzzle
{
    FMask Source,Goal,Fixed;
    FResult Result;
    V Gap=V::ZeroVector;
    bool Aligned=false,Safe=false;
    double Shift=0;
    void Evaluate(int Stage,FVector Eye,const FEdit& Edit);
};
bool Connected(const FMask& Mask);
bool CompleteDeck(const FMask& Mask);
bool Closed(const FMask& Mask);
bool Crossed(FVector From,FVector To,double Radius,double HalfHeight);
bool PredictCatch(FVector Feet,FVector Velocity,double Gravity,double Shift,FVector& Landing);
}
