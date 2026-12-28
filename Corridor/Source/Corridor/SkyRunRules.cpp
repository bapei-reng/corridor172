#include "SkyRunRules.h"

namespace SkyRun
{
bool FPlate::Hit(FVector Eye,FVector Ray,V& Out) const
{
    const FVector N=FVector::CrossProduct(Right,FVector::UpVector);
    const double Den=Ray|N;
    if(Den<.001) return false;
    const double T=((Center-Eye)|N)/Den;
    if(T<=0) return false;
    const FVector D=Eye+T*Ray-Center;
    Out=V(D|Right,-D.Z)*(128./Size);
    return true;
}

// Four-connected foreground for support, eight-connected background for leaks.
static bool Reaches(const FMask& A,int Start,bool Background)
{
    if(A.Num()!=PixelCount || bool(A[Start])==Background) return false;
    TBitArray<> Seen(false,PixelCount);
    TArray<int32> Q;
    Q.Reserve(PixelCount);
    Q.Add(Start);Seen[Start]=true;
    for(int I=0;I<Q.Num();++I)
    {
        int X=Q[I]%128,Y=Q[I]/128;
        if(Background?(X==0 || X==127 || Y==0 || Y==127):X==127) return true;
        for(int DY=-1;DY<=1;++DY) for(int DX=-1;DX<=1;++DX)
        {
            if(!Background && DX && DY) continue;
            if(X+DX<0 || X+DX>=128 || Y+DY<0 || Y+DY>=128) continue;
            int J=Q[I]+DY*128+DX;
            if(!Seen[J] && bool(A[J])!=Background){Seen[J]=true;Q.Add(J);}
        }
    }
    return false;
}
bool Connected(const FMask& A)
{
    return Reaches(A,64*128,false);
}

bool CompleteDeck(const FMask& A)
{
    if(!Connected(A)) return false;
    // The two combs can remain connected with an entire tooth missing.
    // Require every load-bearing pixel before turning on full plate colliders.
    for(int I=40*128;I<88*128;++I) if(!A[I]) return false;
    return true;
}

bool Closed(const FMask& A)
{
    if(A.Num()!=PixelCount || Reaches(A,64*128+64,true)) return false;
    for(int Y=-23;Y<=23;++Y) for(int X=-23;X<=23;++X)
        if(X*X+Y*Y<23*23 && A[(Y+64)*128+X+64]) return false;
    return true;
}

// The three landmarks from L1 Reflection: circle, triangle and a short branch.
// Their handedness disambiguates the two diagonal poses.
static constexpr double Joint=36.;
static const V Contacts[]={{-Joint,Joint},{Joint,-Joint},{Joint,0}};
static bool Track(double X,double Y)
{
    const double D=FMath::Square(X+Joint)+FMath::Square(Y-Joint);
    const double H=Y+Joint+16;
    return (D<=14*14 && D>=7*7) ||
        (H>=0 && H<26 && FMath::Abs(X-Joint)<=.60*H) ||
        (FMath::Abs(X+Y)<=6 && X>-28 && X<Joint) ||
        (X>=0 && X<46 && FMath::Abs(Y)<5) ||
        (FMath::Abs(X-Joint)<6 && FMath::Abs(Y)<11);
}
static bool Grate(double X,double Y)
{
    // Each 16-column cell corresponds to one of the eight physical slabs.
    // The fixed and moving combs must tile the full 128 x 48 support exactly.
    return X>=-64 && X<64 && Y>=-24 && Y<24 &&
        (Y>=12 || (Y>=-12 && (int((X+64)/16)&1)));
}
static bool Band(double X,double Y)
{
    const double R=X*X+Y*Y;
    return 31*31<=R && R<=47*47;
}
static bool Patch(double X,double Y)
{
    const bool Tooth=X>32 && X<56 && Y<-8 && Y>-20;
    const bool Notch=X>8 && X<20 && Y<-38;
    return (Band(X,Y) && X>0 && Y<0 && !Notch) || Tooth;
}

void FPuzzle::Evaluate(int Stage,FVector Eye,const FEdit& Edit)
{
    Gap=V::ZeroVector;
    Aligned=true;Shift=0;
    V LayerOffset[3]{};
    double Zoom[3]={1.,1.,1.};
    if(Stage==0)
    {
        const FVector Near(-1430,-1335,162), Far(-1030,-1270,162);
        const FVector Q=Eye+(Far-Eye)*((Near.X-Eye.X)/FMath::Max(1.,Far.X-Eye.X));
        Gap=V(Q.Y-Near.Y,Near.Z-Q.Z)*(128./112.);
        Aligned=Eye.X<Near.X && Gap.GetAbsMax()<=8;
    }
    if(Stage==3)
    {
        const FVector Q=Eye+(FarArc-Eye)*((NearArc.Y-Eye.Y)/FMath::Max(1.,FarArc.Y-Eye.Y));
        Gap=V(Q.X-NearArc.X,NearArc.Z-Q.Z)/4.;
        Aligned=Eye.Y<NearArc.Y && Gap.GetAbsMax()<=5;
        Shift=FMath::Clamp(Gap.X*4.,-20.,20.);
    }
    if(Stage==4)
    {
        // Each quarter has its own depth. Compare both ends of every arc, so
        // walking along the centre ray cannot bypass the change of apparent size.
        Aligned=Eye.Y>Layers[0];
        for(int I=0;I<3;++I)
        {
            const double K=(Layers[I]-Sight[4].Y)/(Ring.Y-Sight[4].Y);
            const double T=(Eye.Y-Ring.Y)/FMath::Max(1.,Eye.Y-Layers[I]);
            const FVector C=Sight[4]+(Ring-Sight[4])*K;
            const FVector Q=Eye+(C-Eye)*T;
            LayerOffset[I]=V(Q.X-Ring.X,Ring.Z-Q.Z)/4.;
            Zoom[I]=FMath::Max(.01,K*T);
            for(int J:{I+1,I+2})
            {
                const V D=LayerOffset[I]+V(47,0).GetRotated(-90.*J)*(Zoom[I]-1);
                if(D.GetAbsMax()>Gap.GetAbsMax()) Gap=D;
                if(D.GetAbsMax()>12) Aligned=false;
            }
        }
    }

    Source.SetNumUninitialized(PixelCount);
    Goal.SetNumUninitialized(PixelCount);
    Fixed.SetNumUninitialized(PixelCount);
    const V Drift=Aligned?V::ZeroVector:Gap;
    for(int Y=0;Y<128;++Y) for(int X=0;X<128;++X)
    {
        const int I=128*Y+X;
        const double U=X-63.5,W=Y-63.5;
        bool Piece=false,Want=false,Base=false;
        switch(Stage)
        {
            case 0:
                Want=Y>=40 && Y<88;
                Piece=(X<64 && Want) || (X-Drift.X>=64 && X-Drift.X<128 &&
                    Y-Drift.Y>=40 && Y-Drift.Y<88);
                break;
            case 1:
                Piece=Track(U,W);
                Want=Track(-U,W);
                break;
            case 2:
                Piece=Grate(-2*W,2*U);
                Want=Grate(U,W);
                Base=FMath::Abs(W)<24 && !Want;
                break;
            case 3:
                Piece=Want=Band(U,W) && W<0;
                Base=Band(U-Drift.X,W-Drift.Y) && W>=Drift.Y;
                break;
            case 4:
            {
                const V Origin=Socket(Stage);
                // Duplicate each socket pixel into a 2x2 block. Shrinking the
                // quarter restores the exact contour, even along curved edges.
                Piece=Patch(Origin.X+FMath::FloorToDouble(W*.5)+.5,
                            Origin.Y+FMath::FloorToDouble(U*.5)+.5);
                Want=Patch(U,W);
                if(Aligned) Base=Band(U,W) && (U<0 || W>0);
                else for(int L=0;L<3;++L)
                {
                    const V P=(V(U,W)-LayerOffset[L])/Zoom[L];
                    const bool InArc=L==0?(P.X<=0 && P.Y<0):L==1?(P.X<0 && P.Y>=0):(P.X>=0 && P.Y>=0);
                    if(InArc && Band(P.X,P.Y)){Base=true;break;}
                }
                break;
            }
        }
        Source[I]=Piece;Goal[I]=Want;Fixed[I]=Base;
    }

    // Inverse-map receiver pixels to the source. Only silhouette occupancy,
    // never an input sequence or a rendered texture, determines the match.
    const double R=FMath::DegreesToRadians(Edit.Angle);
    const double C=FMath::Cos(R)/Edit.Scale,S=FMath::Sin(R)/Edit.Scale;
    const bool Placed=Edit.Selected && Edit.Placed;
    const bool Held=Edit.Selected && !Edit.Placed;
    FMask Preview;
    if(Held) Preview.SetNumUninitialized(PixelCount);
    Result.Pixels.SetNumUninitialized(PixelCount);
    Result.Extra=Result.Missing=Result.Matches=0;
    int Both=0,Either=0;
    for(int I=0;I<PixelCount;++I)
    {
        const double U=I%128-63.5-Edit.Offset.X,W=I/128-63.5-Edit.Offset.Y;
        const int X=FMath::RoundToInt(63.5+(Edit.Flip?-1.:1.)*(C*U+S*W));
        const int Y=FMath::RoundToInt(63.5+C*W-S*U);
        const bool Inside=Edit.Selected && X>=0 && X<128 && Y>=0 && Y<128 && Source[Y*128+X];
        if(Held) Preview[I]=Inside;
        const bool On=Placed && Inside;
        Result.Pixels[I]=On;
        Both+=On && Goal[I];Either+=On || Goal[I];
        Result.Missing+=!On && Goal[I];Result.Extra+=On && !Goal[I];
    }
    if(Held) Source=MoveTemp(Preview);
    if(Stage==1 && Placed)
    {
        for(V Point:Contacts)
            Result.Matches+=(Edit.Transform(Point)-V(-Point.X,Point.Y)).SizeSquared()<=16.;
    }
    Result.IoU=Either?double(Both)/Either:0;
    Safe=Aligned && Placed && Result.IoU>=.90;
    if(!Safe) return;
    if(Stage==1){Safe=Result.Matches==3;return;}

    FMask Whole=Result.Pixels;
    for(int I=0;I<PixelCount;++I) Whole[I]|=Fixed[I];
    if(Stage==0 || Stage==2)
        Safe=Result.Extra==0 && CompleteDeck(Whole);
    else
        Safe=Closed(Whole) && (Stage==3 || (Whole[49*128+114] && !Whole[20*128+78]));
}

bool PredictCatch(FVector Feet,FVector Velocity,double Gravity,double Shift,FVector& Landing)
{
    // Plane z = -930 - .2(x+490), solved on the descending leg.
    const double B=Velocity.Z+.2*Velocity.X;
    const double C=Feet.Z+930+.2*(Feet.X+490);
    const double Disc=B*B-2*Gravity*C;
    if(Gravity>=0 || Disc<0) return false;
    const double T=(-B-FMath::Sqrt(Disc))/Gravity;
    if(T<=0 || T>2.) return false;
    Landing=Feet+Velocity*T+FVector(0,0,.5*Gravity*T*T);
    return Landing.X<=-530 && Landing.X>=-1000 && FMath::Abs(Landing.Y-2110-Shift)<=100;
}
bool Crossed(FVector From,FVector To,double Radius,double HalfHeight)
{
    if(From.Y<=Ring.Y || To.Y>Ring.Y) return false;
    const FVector At=FMath::Lerp(From,To,(From.Y-Ring.Y)/(From.Y-To.Y))-Ring;
    const double Axis=FMath::Max(0.,HalfHeight-Radius);
    return V(At.X,FMath::Abs(At.Z)+Axis).Size()+Radius+4<=190;
}
}
