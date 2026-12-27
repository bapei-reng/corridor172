#include "Spectrum.h"

namespace Spectrum
{
FEdit FEdit::Default(int Step)
{
    FEdit E;
    if(Step>=4) E.Threshold=Step==4?70:20;
    return E;
}
const TCHAR* Name(EMix Value)
{
    static const TCHAR* Names[]={TEXT("原色"),TEXT("分离黄"),TEXT("分离青"),TEXT("分离品红"),TEXT("红绿差")};
    static_assert(UE_ARRAY_COUNT(Names)==int(EMix::Count));
    return Names[int(Value)];
}
const TCHAR* Name(EKernel Value)
{
    static const TCHAR* Names[]={TEXT("直通"),TEXT("平滑"),TEXT("锐化"),TEXT("边缘")};
    static_assert(UE_ARRAY_COUNT(Names)==int(EKernel::Count));
    return Names[int(Value)];
}
FMatrix3 Preset(EMix Value)
{
    // Each row multiplies [R G B] in that order. Difference keeps both signs
    // in separate outputs, so max(R',G',B') gives the absolute difference.
    static constexpr FMatrix3 Values[]={
        {{4,0,0, 0,4,0, 0,0,4}},
        {{4,4,-4, 4,0,-4, 0,4,-4}},
        {{0,4,-4, -4,4,4, -4,0,4}},
        {{4,-4,0, 0,-4,4, 4,-4,4}},
        {{4,-4,0, -4,4,0, 0,0,0}}
    };
    static_assert(UE_ARRAY_COUNT(Values)==int(EMix::Count));
    return Values[int(Value)];
}
FMatrix3 Preset(EKernel Value)
{
    static constexpr FMatrix3 Values[]={
        {{0,0,0, 0,16,0, 0,0,0}},
        {{1,2,1, 2,4,2, 1,2,1}},
        {{0,-16,0, -16,80,-16, 0,-16,0}},
        {{0,-16,0, -16,64,-16, 0,-16,0}}
    };
    static_assert(UE_ARRAY_COUNT(Values)==int(EKernel::Count));
    return Values[int(Value)];
}
TArray<FSensor> Sensors(int Step)
{
    if(Step==2) return {{64,65,false},{64,36,false},{43,84,true},{88,74,true}};
    if(Step==4) return {{36,42,false},{91,83,false},{92,39,true},{37,87,true}};
    return {{32,77,false},{93,48,false},{44,31,true},{98,98,true}};
}
static bool Disc(int X,int Y,int R){return X*X+Y*Y<=R*R;}
static bool Arch(int X,int Y)
{
    return FMath::Abs(X-64)<=32 && (Y>=46 || Disc(X-64,Y-46,32));
}
bool Wing(int X,int Y)
{
    const int U=FMath::Abs(X-64);
    return (U>=39 && U<=58 && Y>=44 && Y<91) ||
        (U>=33 && U<=58 && FMath::Abs(Y-67)<6);
}
static int Edge(int X,int Y)
{
    // A graded rim makes a small parallax error removable by thresholding.
    const int U=FMath::Abs(X-64);
    const int A=FMath::Min(FMath::Min(U-38,59-U),FMath::Min(Y-43,91-Y));
    const int B=FMath::Min(FMath::Min(U-32,59-U),6-FMath::Abs(Y-67));
    return FMath::Clamp(FMath::Max(A,B)*30,0,210);
}
void Sample(int Step,const FVector& Eye,FSpectrumImage& Source,FMask& Goal)
{
    Source.SetNumUninitialized(SpectrumPixelCount); Goal.SetNumUninitialized(SpectrumPixelCount);
    const double Z=FMath::Max(1.,FarX-Eye.X);
    const double T=(NearX-Eye.X)/Z;
    for(int Y=0;Y<RasterSize;++Y) for(int X=0;X<RasterSize;++X)
    {
        const int I=Y*RasterSize+X;
        bool Want=false;
        FColor P(12,17,23);
        if(Step==0)
        {
            Want=Arch(X,Y);
            if(Want) P=FColor(160,160,20);
            else if(Wing(X,Y)) P=X<64?FColor(160,20,160):FColor(20,160,160);
        }
        else if(Step<=3)
        {
            const bool R=Arch(X,Y);
            const bool G=FMath::Abs(X-64)<=6 && Y>=23 && Y<106;
            const int D=FMath::Abs(X-64)+FMath::Abs(Y-64);
            const bool B=(D>=39 && D<=60 && (Y>60 || X<59)) ||
                         (X>=24 && X<=48 && FMath::Abs(Y-64)<6);
            Want=Step==1?R:Step==2?G:B;
            // Encode three overlapping shapes in pairs, with two lighting
            // levels that overlap in every individual source channel.
            const int Base=((X/8+Y/8)%2)?110:20;
            P=FColor(Base+70*(R+B),Base+70*(R+G),Base+70*(G+B));
        }
        else if(Step==4)
        {
            const bool A=Disc(X-36,Y-42,16), B=Disc(X-91,Y-83,12);
            const bool Noise=Disc(X-92,Y-39,12)||Disc(X-37,Y-87,10);
            Want=A||B;
            const int Level=A?240:B?170:Noise?((X+Y)%2?200:0):20;
            P=FColor(Level,Level,Level);
        }
        else if(Step==5)
        {
            const int U=X-64,V0=Y-64;
            const bool A=Disc(X-32,Y-77,14)||(X>=32 && X<=64 && FMath::Abs(Y-77)<6);
            const bool B=Disc(X-93,Y-48,10)||(X>=64 && X<=93 && FMath::Abs(Y-48)<5)||
                (FMath::Abs(U)<5 && Y>=48 && Y<=77);
            const bool Noise=(FMath::Abs(X-44)<5 && Y>=16 && Y<=60)||
                (FMath::Abs(Y-31)<5 && X>=21 && X<110);
            const bool Weak=(FMath::Abs(X-98)<5 && Y>=61 && Y<111)||
                (FMath::Abs(V0-34)<5 && X>64 && X<103);
            Want=A||B;
            P=A?FColor(210,50,50):B?FColor(145,65,65):Noise?FColor(235,235,235):
                Weak?FColor(105,65,65):FColor(20,20,20);
        }
        else
        {
            // Ray through each texel of the far panel intersects the fixed near plane.
            const double Yw=Eye.Y+T*(Board.Y+(X-63.5)*Cell-Eye.Y);
            const double Zw=Eye.Z+T*(Board.Z-(Y-63.5)*Cell-Eye.Z);
            const int U=FMath::RoundToInt(63.5+(Yw-NearCenter.Y)/(Ratio*Cell));
            const int Row=FMath::RoundToInt(63.5-(Zw-NearCenter.Z)/(Ratio*Cell));
            const bool Green=T>0 && Wing(U,Row);
            const bool Trace=FMath::Abs(X-64)>39 && Y>=98 && Y<=112;
            Want=Arch(X,Y);
            P=FColor(Want?210:Trace?((X+Y)%2?210:0):Edge(X,Y),Green?Edge(U,Row):0,0);
        }
        Source[I]=P;Goal[I]=Want;
    }
}
static uint8 Saturate(int Value,int Divisor)
{
    return uint8(FMath::Clamp((Value+Divisor/2)/Divisor,0,255));
}

void Transform(const FSpectrumImage& Source,const FEdit& E,FSpectrumImage& Output)
{
    check(Source.Num()==SpectrumPixelCount && &Source!=&Output);
    Output.SetNumUninitialized(SpectrumPixelCount);
    const bool Spatial=E.Kernel!=Preset(EKernel::Identity);
    FSpectrumImage Intermediate;
    FSpectrumImage& Colors=Spatial?Intermediate:Output;
    if(E.Mix==Preset(EMix::Identity)) Colors=Source;
    else
    {
        Colors.SetNumUninitialized(SpectrumPixelCount);
        const int* M=E.Mix.W;
        for(int I=0;I<SpectrumPixelCount;++I)
        {
            const FColor P=Source[I];
            auto Row=[&](int J){return Saturate(M[J]*P.R+M[J+1]*P.G+M[J+2]*P.B,MixDivisor);};
            Colors[I]=FColor(Row(0),Row(3),Row(6));
        }
    }
    if(!Spatial) return;

    // Apply the displayed kernel in screen order, replicating border pixels.
    // Always read from a separate buffer; never sample a filtered neighbour.
    for(int Y=0;Y<RasterSize;++Y) for(int X=0;X<RasterSize;++X)
    {
        int R=0,G=0,B=0;
        for(int V0=-1;V0<=1;++V0)
        {
            const int Row=FMath::Clamp(Y+V0,0,RasterSize-1)*RasterSize;
            for(int U=-1;U<=1;++U)
            {
                const int W=E.Kernel.W[(V0+1)*3+U+1];
                const FColor P=Colors[Row+FMath::Clamp(X+U,0,RasterSize-1)];
                R+=W*P.R; G+=W*P.G; B+=W*P.B;
            }
        }
        Output[Y*RasterSize+X]=FColor(Saturate(R,KernelDivisor),Saturate(G,KernelDivisor),Saturate(B,KernelDivisor));
    }
}
void Inspect(const FSpectrumImage& Source,int Channel,FSpectrumImage& View)
{
    if(Channel==3) return;
    View.SetNumUninitialized(SpectrumPixelCount);
    for(int I=0;I<SpectrumPixelCount;++I)
    {
        const FColor P=Source[I];
        const uint8 Value=Channel==0?P.R:Channel==1?P.G:P.B;
        View[I]=FColor(Value,Value,Value);
    }
}
void Extract(const FSpectrumImage& Source,const FEdit& E,FMask& Out,FSpectrumImage* View)
{
    FSpectrumImage Scratch;
    FSpectrumImage& Pixels=View?*View:Scratch;
    Transform(Source,E,Pixels);
    Out.SetNumUninitialized(SpectrumPixelCount);
    for(int I=0;I<SpectrumPixelCount;++I)
    {
        const FColor P=Pixels[I];
        Out[I]=FMath::Max3(P.R,P.G,P.B)>E.Threshold;
    }
}
bool SensorOn(const FSensor& Sensor,const FMask& Pixels)
{
    // Forbidden: even a glancing ray is a leak. Circular: light the entire core.
    for(int Y=-3;Y<=3;++Y) for(int X=-3;X<=3;++X)
        if(Disc(X,Y,3) && bool(Pixels[(Sensor.Y+Y)*RasterSize+Sensor.X+X])==Sensor.Forbidden)
            return Sensor.Forbidden;
    return !Sensor.Forbidden;
}
FResult Evaluate(int Step,const FMask& Goal,const FMask& Mask,const FEdit& E,double Radius,double HalfHeight)
{
    FResult R;
    R.Pixels.SetNumZeroed(SpectrumPixelCount);
    const double Rad=FMath::DegreesToRadians(E.Angle);
    const double C=FMath::Cos(Rad)/E.Scale,S=FMath::Sin(Rad)/E.Scale;
    int Both=0,Either=0,Ink=0;
    R.Fits=true;
    for(int Y=0;Y<RasterSize;++Y) for(int X=0;X<RasterSize;++X)
    {
        const int I=Y*RasterSize+X;
        Ink+=Mask[I];
        const double U=X-63.5-E.Offset.X,W=Y-63.5-E.Offset.Y;
        const int A=FMath::RoundToInt(63.5+(E.Flip?-1:1)*(C*U+S*W));
        const int B=FMath::RoundToInt(63.5+C*W-S*U);
        const bool On=E.Selected && A>=0 && B>=0 && A<RasterSize && B<RasterSize && Mask[B*RasterSize+A];
        R.Pixels[I]=On;
        Either+=On||Goal[I]; Both+=On && Goal[I];
        R.Missing+=!On && Goal[I]; R.Extra+=On && !Goal[I];
        if(Step==6 && On && FMath::Abs(X-64)>34) R.Clean=false;
        // The opening is 256 cm square. Require room for the walking capsule and floor clearance.
        const double Height=(127.5-Y)*2;
        if(!On && FMath::Abs((X-63.5)*2)<=Radius+2 && Height<2*HalfHeight+5) R.Fits=false;
    }
    R.IoU=Either?double(Both)/Either:0.;
    if(Light(Step))
    {
        for(auto Sensor:Sensors(Step))
            if(SensorOn(Sensor,R.Pixels)==Sensor.Forbidden) R.Lit=false;
    }
    R.Pass=Ink>0 && Ink<SpectrumPixelCount && R.IoU>=.9 && R.Lit && R.Clean && (!Door(Step)||R.Fits);
    return R;
}
}
