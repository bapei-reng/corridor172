#pragma once
#include "CoreMinimal.h"

namespace Spectrum
{
constexpr int RasterSize=128, SpectrumPixelCount=RasterSize*RasterSize;
using V=FVector2D;
using FSpectrumImage=TArray<FColor>;
using FMask=TArray<uint8>;
inline int Bay(int Step){return Step<=2?Step:Step-1;}
inline int Lesson(int Step){return Step==0?0:Step<=3?1:Step-2;}
inline bool Door(int Step){return Step==0 || Step==1 || Step==6;}
inline bool Light(int Step){return Step==2 || Step==4 || Step==5;}
inline int GateX(int Step){return 900*(Bay(Step)+1);}
inline int SourceX(int Step){return Step==2 || Step==3?1818:GateX(Step)-18;}
inline constexpr double NearX=5232., FarX=5382., Cell=220./RasterSize;
inline const FVector Focus(4670,-100,162), Board(FarX,-229,155);
inline const double Ratio=(NearX-Focus.X)/(FarX-Focus.X);
inline const FVector NearCenter=Focus+(Board-Focus)*Ratio;

// Integer numerators make a wheel step exact and undo lossless.
struct FMatrix3
{
    int W[9]{};
    bool operator==(const FMatrix3&) const = default;
};
constexpr int MixDivisor=4, KernelDivisor=16;
enum class EMix : uint8 { Identity, Yellow, Cyan, Magenta, Difference, Count };
enum class EKernel : uint8 { Identity, Smooth, Sharpen, Edges, Count };
const TCHAR* Name(EMix Value);
const TCHAR* Name(EKernel Value);
FMatrix3 Preset(EMix Value);
FMatrix3 Preset(EKernel Value);

struct FEdit
{
    // 0..2 inspect raw channels. 3 displays the actual transform.
    int Channel=3, Threshold=127;
    EMix MixId=EMix::Identity;
    EKernel FilterId=EKernel::Identity;
    FMatrix3 Mix=Preset(EMix::Identity), Kernel=Preset(EKernel::Identity);
    // The entire board is always available. Only a drop on the receiver can be submitted.
    bool bPlaced=false, Flip=false;
    double Scale=1., Angle=0.;
    V Offset=V::ZeroVector; // pixel displacement from receiver centre
    bool operator==(const FEdit&) const = default;
    void CopySpectrum(const FEdit& From)
    {
        Channel=From.Channel;
        MixId=From.MixId; FilterId=From.FilterId;
        Mix=From.Mix; Kernel=From.Kernel;
        Threshold=From.Threshold;
    }
    void Use(EMix Id){MixId=Id; Mix=Preset(Id); Channel=3;}
    void Use(EKernel Id){FilterId=Id; Kernel=Preset(Id); Channel=3;}
    void Adjust(int Index,int Delta)
    {
        check(Index>=0 && Index<18);
        const int Limit=Index<9?32:96;
        int& Coeff=Index<9?Mix.W[Index]:Kernel.W[Index-9];
        Coeff=FMath::Clamp(Coeff+Delta,-Limit,Limit);
        Channel=3;
    }
    static FEdit Default(int Step);
};
struct FResult
{
    FMask Pixels;
    double IoU=0.;
    int Extra=0, Missing=0;
    bool Pass=false, Fits=false, Lit=true, Clean=true;
};
struct FSensor { int X,Y; bool Forbidden; };
TArray<FSensor> Sensors(int Step);
void Sample(int Step,const FVector& Eye,FSpectrumImage& Source,FMask& Goal);
bool SensorOn(const FSensor& Sensor,const FMask& Pixels);
void Transform(const FSpectrumImage& Source,const FEdit& Edit,FSpectrumImage& Output);
void Inspect(const FSpectrumImage& Source,int Channel,FSpectrumImage& View);
void Extract(const FSpectrumImage& Source,const FEdit& Edit,FMask& Mask,FSpectrumImage* View=nullptr);
FResult Evaluate(int Step,const FMask& Goal,const FMask& Mask,const FEdit& Edit,double Radius,double HalfHeight);
bool Wing(int X,int Y);
}
