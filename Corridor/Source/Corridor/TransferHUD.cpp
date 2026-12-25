#include "TransferHUD.h"
#include "TransferRotation.h"
#include "GameFramework/GameModeBase.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "LabGlassDoor.h"
#include "VentSlider.h"
#include "VentPattern.h"
#include "ReflectionPattern.h"
#include "IntroPortal.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace Transfer
{
using V = FVector2D;
using Poly = TArray<V>;
struct FEdit
{
    V Source=V::ZeroVector, Half=V::ZeroVector, Dest=V::ZeroVector;
    double Scale=1, Angle=0;
    bool Mirror=false;
    uint8 Actions=0; // Circuit: translation, quarter turn, reflection.
    // A distant or clipped contour may be narrower than six pixels.
    // Retain a drag with nonzero pixel extent, but never a plain click.
    bool Valid() const { return Half.X>=.5 && Half.Y>=.5; }
    V Apply(V P) const
    {
        V A=P-Source;
        if(Mirror) A.X=-A.X;
        return Dest+A.GetRotated(Angle)*Scale;
    }
    V Undo(V P) const
    {
        V A=(P-Dest).GetRotated(-Angle)/Scale;
        if(Mirror) A.X=-A.X;
        return Source+A;
    }
    bool Contains(V P) const
    {
        V A=P-Source;
        return FMath::Abs(A.X)<=Half.X && FMath::Abs(A.Y)<=Half.Y;
    }
};
struct FView
{
    FVector Eye,Forward,Right,Up;
    V Size;
    double Focal;
    double Depth(FVector P) const {return (P-Eye)|Forward;}
    V Project(FVector P) const
    {
        FVector D=P-Eye;
        return Size*.5+V(D|Right,-(D|Up))*(Focal/FMath::Max(0.01,D|Forward));
    }
    FVector Ray(V P) const
    {
        V A=(P-Size*.5)/Focal;
        return Forward+Right*A.X-Up*A.Y;
    }
};
struct FSurface
{
    FVector Origin,Along,Normal;
    double W,H;
    FVector World(V P,double Offset=0) const {return Origin+Along*P.X+FVector::UpVector*P.Y+Normal*Offset;}
    V Local(FVector P) const {return V((P-Origin)|Along,P.Z-Origin.Z);}
    double Distance(const FView& Cam,V P) const
    {
        const double D=Cam.Ray(P)|Normal;
        return D<-.0001 ? ((Origin-Cam.Eye)|Normal)/D : -1;
    }
    V Intersect(const FView& Cam,V P) const {return Local(Cam.Eye+Cam.Ray(P)*Distance(Cam,P));}
    bool Inside(V P) const {return P.X>=0 && P.X<=W && P.Y>=0 && P.Y<=H;}
};
constexpr double MaxZoom=5.;
constexpr float Lifetime=10.f;
struct FClock
{
    double Scale=1.;
    float Seconds=0;
};
struct FMark
{
    int32 Face;
    V Centre;
    Poly Rim;
    int32 PrintId=0;
    int32 Origin=INDEX_NONE;
    bool Black=false;
    bool Slot=false;
};
struct FStamp
{
    int32 Id,Face;
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    Poly Outline;
    FClock Clock;
    bool Attached=false;
};
struct FTriangles
{
    TArray<FVector> Vertices;
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    void Tri(FVector A,FVector B,FVector C,FColor Tint,V U=V::ZeroVector,V T=V::ZeroVector,V S=V::ZeroVector)
    {
        int32 J=Vertices.Num();
        Vertices.Append({A,B,C}); Indices.Append({J,J+1,J+2});
        Colors.Append({Tint,Tint,Tint}); UV.Append({U,T,S});
    }
    void Upload(UProceduralMeshComponent* Mesh) const
    {
        Mesh->CreateMeshSection(0,Vertices,Indices,{},UV,Colors,{},false);
    }
};
static UProceduralMeshComponent* Layer(AActor* Owner, UMaterialInterface* Material)
{
    auto* M=NewObject<UProceduralMeshComponent>(Owner);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetGenerateOverlapEvents(false);
    M->SetCastShadow(false);
    M->SetMaterial(0,Material);
    M->RegisterComponent();
    return M;
}
// Sutherland-Hodgman with signed distances. Keep the visible part of each plane.
template<class T,class Fn> static TArray<T> Clip(const TArray<T>& P,Fn Side)
{
    TArray<T> Result;
    if(P.IsEmpty()) return Result;
    T A=P.Last();
    double Da=Side(A);
    for(T B:P)
    {
        double Db=Side(B);
        if((Da<0)!=(Db<0)) Result.Add(A+(B-A)*(Da/(Da-Db)));
        if(Db>=0) Result.Add(B);
        A=B; Da=Db;
    }
    return Result;
}
static Poly Box(V Min,V Max)
{
    return {Min,V(Max.X,Min.Y),Max,V(Min.X,Max.Y)};
}
static Poly Crop(Poly P,V Min,V Max)
{
    P=Clip(P,[&](V A){return A.X-Min.X;});
    P=Clip(P,[&](V A){return Max.X-A.X;});
    P=Clip(P,[&](V A){return A.Y-Min.Y;});
    return Clip(P,[&](V A){return Max.Y-A.Y;});
}
static Poly Projected(const FView& Cam,const FSurface& S,Poly Points)
{
    Points=Clip(Points,[&](V P){return Cam.Depth(S.World(P))-5.;});
    for(V& P:Points) P=Cam.Project(S.World(P));
    return Points;
}
// Clip in image space before backprojection, including at grazing angles.
static Poly ClipConvex(Poly P,const Poly& Face)
{
    if(Face.Num()<3) return {};
    V Mid=V::ZeroVector;
    for(V Q:Face) Mid+=Q;
    Mid/=Face.Num();
    V A=Face.Last();
    for(V B:Face)
    {
        const double Sign=((B-A)^(Mid-A))>=0 ? 1. : -1.;
        P=Clip(P,[&](V Q){return Sign*((B-A)^(Q-A));});
        A=B;
    }
    return P;
}
static Poly OnFace(Poly P,const FView& Cam,const FSurface& S)
{
    return ClipConvex(MoveTemp(P),Projected(Cam,S,Box(V::ZeroVector,V(S.W,S.H))));
}
static double Area(const Poly& P)
{
    double Sum=0;
    for(int32 I=2;I<P.Num();++I) Sum+=(P[I-1]-P[0])^(P[I]-P[0]);
    return .5*FMath::Abs(Sum);
}
constexpr int32 RequiredPercent=30;
struct FDoorCheck
{
    bool Touch=false;
    bool CenterInside=false;
    double Fraction=0;
    bool Passes() const
    {
        return Touch && CenterInside && Fraction+1.e-10>=RequiredPercent/100.;
    }
};
struct FProjectedHole
{
    int32 Source;
    V Centre;
    Poly Rim;
};
// The frozen image only contains the clipped silhouette. Keep the original
// corners separately for re-projection, never require invisible pixels.
static Poly ScreenRim(const FMark& M,const FSurface& Wall,const FView& Cam)
{
    Poly Rim=Crop(M.Rim,V::ZeroVector,V(Wall.W,Wall.H));
    return Crop(Projected(Cam,Wall,MoveTemp(Rim)),V::ZeroVector,Cam.Size);
}
static bool Enclosed(const FMark& M,const FSurface& Wall,const FView& Cam,const FEdit& E)
{
    if(!E.Valid()) return false;
    const Poly P=ScreenRim(M,Wall,Cam);
    if(P.Num()<3 || Area(P)<.01) return false;
    // The rightmost mouse sample is W-1, whereas the clipped edge is W.
    for(V Q:P)
    {
        const V D=(Q-E.Source).GetAbs()-E.Half;
        if(D.X>1.01 || D.Y>1.01) return false;
    }
    return true;
}
// Between each pair of vertex/crossing heights the union width is linear.
// Integrating at the midpoint avoids resolution-dependent results at exactly 30%.
static double UnionArea(const TArray<Poly>& Shapes)
{
    if(Shapes.Num()==1) return Area(Shapes[0]);
    struct FEdge { V A,B; int32 Shape; };
    TArray<FEdge> Edges;
    TArray<double> Levels;
    for(int32 I=0;I<Shapes.Num();++I)
    {
        const auto& P=Shapes[I];
        if(P.Num()<3) continue;
        V A=P.Last();
        for(V B:P)
        {
            Levels.Add(B.Y);
            if(A.Y!=B.Y)
            {
                for(const FEdge& Other:Edges)
                {
                    if(Other.Shape==I) continue;
                    V D=B-A, E=Other.B-Other.A, Delta=Other.A-A;
                    double Den=D^E;
                    if(FMath::Abs(Den)<1.e-12) continue;
                    double T=(Delta^E)/Den, U=(Delta^D)/Den;
                    if(T>0 && T<1 && U>0 && U<1) Levels.Add(A.Y+D.Y*T);
                }
                Edges.Add({A,B,I});
            }
            A=B;
        }
    }
    Levels.Sort();
    double Total=0;
    TArray<V> Spans;
    TArray<double> X;
    for(int I=1;I<Levels.Num();++I)
    {
        double Step=Levels[I]-Levels[I-1];
        if(Step<=1.e-10) continue;
        double Y=Levels[I-1]+Step*.5;
        Spans.Reset();
        for(const auto& P:Shapes)
        {
            if(P.Num()<3) continue;
            X.Reset();
            V A=P.Last();
            for(V B:P)
            {
                if((A.Y>Y)!=(B.Y>Y)) X.Add(A.X+(B.X-A.X)*(Y-A.Y)/(B.Y-A.Y));
                A=B;
            }
            X.Sort();
            for(int J=1;J<X.Num();J+=2) Spans.Add(V(X[J-1],X[J]));
        }
        Spans.Sort([](V A,V B){return A.X<B.X;});
        double End=-1.e12;
        for(V Span:Spans)
        {
            Total+=Step*FMath::Max(0.,Span.Y-FMath::Max(End,Span.X));
            End=FMath::Max(End,Span.Y);
        }
    }
    return Total;
}
}
using namespace Transfer;
#include "HallRelief.inl"
#include "HallStage.inl"
#include "PhasePuzzle.inl"
#include "DualProjection.inl"

// Keep service details behind the transfer plane at |Y| = 149.35.
static void FitLabWallTrim(AActor* Owner,UMaterialInterface* Ink)
{
    FTriangles Trim;
    for(int Side:{-1,1}) for(int Bay=0;Bay<16;++Bay)
    {
        const double X=25+250*Bay;
        const FColor Rail(47,57,59),Steel(116,125,123),Amber(208,146,67),Ice(137,207,214);
        const FColor Recess(25,32,34),Lip(165,170,159),Paint(195,194,173);
        auto Strip=[&](double L,double Z,double W,double H,FColor Color,int Level=0,double Lean=0.)
        {
            double Y=Side*(149.55-.045*Level);
            FVector A(X+L,Y,Z),B=A+FVector(W,0,0),D=A+FVector(Lean,0,H),C=B+D-A;
            FColor K=VentPattern::MeshColor(Color);
            Trim.Tri(A,B,C,K); Trim.Tri(C,D,A,K);
        };
        // Service hatches stay outside the central puzzle band. Recessed
        // shutters alternate with stencilled route stations on opposite walls.
        const int Phase=(Bay+2*(Side>0))%4;
        if(Phase==3 || Phase==2)
        {
            const bool Station=Phase==3;
            const double L=Station?-95.:-54., Z=Station?201.:213.;
            const double W=Station?80.:108., H=Station?52.:40.;
            Strip(L,Z,W,H,Recess);
            Strip(L+1,Z+2,W-2,H-3,Steel,1);
            Strip(L+1,Z+H-2,W-2,1,Lip,2);
            Strip(L+3,Z+4,W-6,H-8,Rail,2);
            for(double U:{L+4,L+W-7}) for(double T:{Z+5,Z+H-8})
            {
                Strip(U,T,3,3,Recess,3);
                Strip(U+.5,T+1,2,1,Lip,4);
            }
            if(Station)
            {
                // Seven-segment bay IDs, numbered along the walking direction.
                constexpr int Masks[]={63,6,91,79,102,109,125,7,127,111};
                for(int Digit=0;Digit<2;++Digit)
                {
                    int Bits=Masks[Digit?(Bay+1)%10:(Bay+1)/10];
                    double U=L+(Side<0?12:51)-Digit*20*Side;
                    for(int J=0;J<7;++J)
                    {
                        if(!(Bits&(1<<J))) continue;
                        if(J==0 || J==3 || J==6)
                            Strip(U+3,Z+(J==0?37:J==3?11:24),10,3,Paint,3);
                        else
                            Strip(U+(((J<=2)==(Side<0))?13:0),Z+((J==1||J==5)?27:14),3,10,Paint,3);
                    }
                }
                double U=L+(Side<0?54:10);
                Strip(U,Z+11,16,29,Recess,3);
                Strip(U+2,Z+34,12,4,Ice,4);
                for(int J=0;J<3;++J) Strip(U+2,Z+13+J*6,12,2,Steel,4);
                Strip(L+12,Z+44,56,2,Amber,3);
            }
            else
            {
                Strip(L+10,Z+7,69,26,Recess,3);
                for(int J=0;J<5;++J) Strip(L+12,Z+10+J*5,65,2,Steel,4);
                Strip(L+84,Z+9,12,21,Steel,3);
                Strip(L+86,Z+12,8,3,Amber,4);
                Strip(L+86,Z+23,8,4,Recess,4);
            }
        }
        Strip(-124,12,248,23,Rail);
        Strip(-124,34,248,1.6,Steel,1);
        Strip(-124,15,248,1,Steel,1);
        Strip(-121,30,242,1.8,Phase==3?Amber:Steel,1);
        Strip(-104,18,208,9,Recess,1);
        Strip(-103,24,206,2,Steel,2);
        Strip(-103,19,206,1,Steel,2);
        Strip(-124,264,248,3,Rail);
        Strip(-124,267,248,1,Steel);
        for(double End:{-117.,110.})
        {
            Strip(End,17,7,12,Steel,1);
            Strip(End+2,21,3,3,Rail,2);
        }
        if(Phase==0)
        {
            Strip(-78,238,148,23,Rail,0,8);
            Strip(-72,258,140,1.2,Steel,1);
            for(int J=0;J<18;++J) Strip(-67+J*6,242,2.4,12,Steel,1,4);
            Strip(49,246,15,3,Ice,1);
            for(int J=0;J<4;++J) Strip(-50+J*11,18,5,10,Amber,3,5);
        }
        else if(Phase==1)
        {
            Strip(-119,250,37,10,Rail,0,4);
            for(int J=0;J<=Bay/4;++J) Strip(-114+J*7,252,4,6,Ice,1,2);
        }
    }
    Trim.Upload(Layer(Owner,Ink));
}

struct FTransferScene
{
    TUniquePtr<FHallStage> Hall;
    TUniquePtr<FPhasePuzzle> Phase;
    TUniquePtr<FDualProjection> Dual;
    FView Cam;
    FEdit Edit;
    TArray<FEdit> History;
    TArray<FSurface> Faces;
    TArray<FMark> Marks,Original;
    TArray<FClock> Timers;
    FClock Entry;
    TUniquePtr<FReflectionPattern> Reflection;
    bool Travelling=false;
    float WhiteTime=0.f;
    static constexpr float FadeIn=.25f,Recovery=1.5f;
    float WhiteAmount() const
    {
        const float Length=Reflection?Recovery:FadeIn;
        const float T=FMath::SmoothStep(0.f,Length,WhiteTime);
        return Reflection?1.f-T:T;
    }
    TWeakObjectPtr<UPointLightComponent> Spill;
    FEdit LastPreview;
    bool ProjectReflection(Poly& Result) const
    {
        if(!Reflection || Reflection->Solved || !Edit.Valid() || Entry.Scale*Edit.Scale>MaxZoom+1.e-6) return false;
        const FSurface Wall{{FReflectionPattern::WallX,0,0},FVector::RightVector,-FVector::ForwardVector,600,300};
        const auto& P=Reflection->Pose;
        for(int I=0;I<4;++I)
        {
            FVector Q=Wall.World(P[I]);
            if(Cam.Depth(Q)<5 || !Edit.Contains(Cam.Project(Q))) return false;
        }
        Result.Reserve(P.Num());
        for(V Q:P)
        {
            V Pixel=Edit.Apply(Cam.Project(Wall.World(Q)));
            if(Wall.Distance(Cam,Pixel)<5) return false;
            const V R=Wall.Intersect(Cam,Pixel);
            if(FMath::Abs(R.X)>300 || R.Y<0 || R.Y>300) return false;
            Result.Add(R);
        }
        return true;
    }
    TWeakObjectPtr<AActor> Plug,Facing;
    TWeakObjectPtr<AVentSlider> Slider;
    double VentAngle=0;
    bool VentMirrored=false;
    // Four fine wheel detents match the authored grille size.
    static constexpr double WheelStep=1.0770329614269008; // sqrt(1.16)
    static constexpr double VentScale=WheelStep*WheelStep*WheelStep*WheelStep;
    bool ExitOpen=false;
    int32 ZoomMisses=0;
    float SnapHold=0,TransformPulse=0;
#if WITH_DEV_AUTOMATION_TESTS
    double PauseStamp=0.;
#endif
    Poly SlotCorners;
    static constexpr int32 ExitFace=4;
    static constexpr int32 ExtensionStart=11;
    static constexpr double CentreY=149.35;
    double NewAngle() const
    {
        return FRotator::NormalizeAxis(Edit.Angle+(Edit.Mirror?-VentAngle:VentAngle));
    }
    struct FFit
    {
        double Y=0;
        V Size=V::ZeroVector;
    };
    V ExitMin=V::ZeroVector,ExitMax=V::ZeroVector;
    bool CanInstall(const FMark& M,FFit* Out=nullptr) const
    {
        if(!M.Slot || Timers[M.Origin].Scale*Edit.Scale>MaxZoom+1.e-6 ||
            !FMath::IsNearlyEqual(FMath::Abs(NewAngle()),90.,.001)) return false;
        const V Pixel=Edit.Apply(Cam.Project(Faces[M.Face].World(M.Centre)));
        const auto& Wall=Faces[ExitFace];
        if(Wall.Distance(Cam,Pixel)<=5.) return false;
        const V Centre=Wall.Intersect(Cam,Pixel);
        if(Centre.X<0 || Centre.X>Wall.W) return false;
        const int Face=Target(Pixel,true);
        if(Face!=ExitFace && (Face>=0 || Wall.Inside(Centre))) return false;
        // Measure the uncut louvers in wall space, even above the ceiling.
        const Poly P=TransformedSlot(M,ExitFace);
        if(P.Num()!=4) return false;
        auto Edge=[&](int I){return (P[I]-P[(I+1)%4]).Size();};
        const V Size((Edge(1)+Edge(3))*.5,(Edge(0)+Edge(2))*.5);
        if(Size.X<85. || Size.Y<195. || Area(Crop(P,V::ZeroVector,V(Wall.W,Wall.H)))<.01) return false;
        const double Clear=FMath::Min(Wall.W,Centre.X+.5*Size.X)-FMath::Max(0.,Centre.X-.5*Size.X);
        if(Clear<70.) return false;
        if(Out) *Out={Centre.X-CentreY,Size};
        return true;
    }
    void FitWall(const FFit& Fit)
    {
        const double L=FMath::Max(-150.,Fit.Y-Fit.Size.X*.5);
        const double R=FMath::Min(150.,Fit.Y+Fit.Size.X*.5);
        const double H=FMath::Min(300.,Fit.Size.Y);
        ExitMin=V(FMath::Max(0.,L+CentreY),0);
        ExitMax=V(FMath::Min(CentreY*2,R+CentreY),H);
        // Back faces share the same jambs as the front projection and collision.
        auto& Left=Faces[ExtensionStart+3];
        auto& Right=Faces[ExtensionStart+4];
        auto& Top=Faces[ExtensionStart+5];
        Left.W=ExitMin.X;
        Right.Origin.Y=R; Right.W=CentreY*2-ExitMax.X;
        Top.Origin.Y=L; Top.Origin.Z=H; Top.W=R-L; Top.H=300.-H;
        for(TActorIterator<AActor> It(Plug->GetWorld());It;++It)
        {
            auto Resize=[&](double A,double B,double Z,double Height){
                if(B-A<.01 || Height<.01)
                {
                    It->SetActorHiddenInGame(true);
                    It->SetActorEnableCollision(false);
                    return;
                }
                It->SetActorScale3D(FVector(It->GetActorScale3D().X,(B-A)/100.,Height/100.));
                It->SetActorLocation(FVector(It->GetActorLocation().X,(A+B)*.5,Z));
            };
            if(It->ActorHasTag(TEXT("VentLPier"))) Resize(-150.,L,150,300);
            else if(It->ActorHasTag(TEXT("VentRPier"))) Resize(R,150.,150,300);
            else if(It->ActorHasTag(TEXT("VentHeader"))) Resize(L,R,(H+300.)*.5,300.-H);
            else if(It->ActorHasTag(TEXT("VentLSkirt"))) Resize(-149.,L,5,10);
            else if(It->ActorHasTag(TEXT("VentRSkirt"))) Resize(R,149.,5,10);
        }
    }
    Poly TransformedSlot(const FMark& M,int32 Face) const
    {
        Poly Points;
        const auto& From=Faces[M.Face];
        const auto& To=Faces[Face];
        for(V P:SlotCorners)
        {
            if(Cam.Depth(From.World(P))<=5) return {};
            V Pixel=Edit.Apply(Cam.Project(From.World(P)));
            if(To.Distance(Cam,Pixel)<=5) return {};
            Points.Add(To.Intersect(Cam,Pixel));
        }
        return Points;
    }
    bool AtExit(V P) const
    {
        return P.X>ExitMin.X && P.X<ExitMax.X && P.Y<ExitMax.Y;
    }
    bool PartialHole(bool Broken) const
    {
        if(!Editing || !Edit.Valid()) return false;
        for(const auto& M:Marks)
        {
            if(M.Slot || !Visible(M,Broken)) continue;
            const auto& Wall=Faces[M.Face];
            if(!Enclosed(M,Wall,Cam,Edit) &&
                Area(Crop(Projected(Cam,Wall,M.Rim),Edit.Source-Edit.Half,Edit.Source+Edit.Half))>.01)
                return true;
        }
        return false;
    }
    bool SlotSelected(const FMark& M) const
    {
        return M.Slot && Editing && Selected(M,true);
    }
    double PrintScale=1.;
    bool BindPrint=false;
    TArray<int32> Replaced;
    TArray<FStamp> Stamps;
    TWeakObjectPtr<UProceduralMeshComponent> Holes,Debris,Warmup;
    int32 Serial=0;
    static constexpr int32 Pane=0;
    bool Editing=false,Drawing=false,Moving=false,Ctrl=false;
    V Anchor=V::ZeroVector,Cursor=V::ZeroVector;
    float BrokenTime=-1,MessageTime=0;
    FString Message;
    void Note(FString Text){Message=MoveTemp(Text);MessageTime=3.f;}
    // Front lip of the fixed frame obscures part of the glass at oblique angles.
    FSurface Aperture() const
    {
        return {{1890,-61.5,0},FVector::RightVector,-FVector::ForwardVector,123,241};
    }
    int32 Target(V Pixel,bool Broken) const
    {
        if(Pixel.X<0 || Pixel.Y<0 || Pixel.X>Cam.Size.X || Pixel.Y>Cam.Size.Y) return -1;
        double Best=1.e9;
        int32 Id=-1;
        for(int32 I=0;I<Faces.Num();++I)
        {
            const auto& F=Faces[I];
            if(I==Pane && Broken) continue;
            if(I>=ExtensionStart) continue; // The white passage has no editable surfaces.
            double D=F.Distance(Cam,Pixel);
            if(D>5 && D<Best && F.Inside(F.Intersect(Cam,Pixel)))
            {
                if(ExitOpen && I==ExitFace && AtExit(F.Intersect(Cam,Pixel))) continue;
                Best=D;Id=I;
            }
        }
        if(Cam.Eye.X<1889 && Best>0 && Id<5)
        {
            const FSurface Opening=Aperture();
            const double D=Opening.Distance(Cam,Pixel);
            if(D>0 && D<Best && !Opening.Inside(Opening.Intersect(Cam,Pixel))) return -1;
            if(!Broken && D>0 && D<Best && Id!=Pane) return -1;
        }
        return Id;
    }
    bool Visible(const FMark& M,bool Broken) const
    {
        const FSurface& Wall=Faces[M.Face];
        if(((Cam.Eye-Wall.Origin)|Wall.Normal)<=0) return false;
        const Poly Part=ScreenRim(M,Wall,Cam);
        if(Part.Num()<3 || Area(Part)<.01) return false;
        V Mean=V::ZeroVector;
        for(V Q:Part) Mean+=Q;
        Mean/=Part.Num();
        if(Target(Mean,Broken)==M.Face) return true;
        // The original pivot may lie in a doorway after a clipped transfer.
        for(V Q:Part) if(Target(FMath::Lerp(Q,Mean,.035),Broken)==M.Face) return true;
        return false;
    }
    bool Selected(const FMark& M,bool Broken) const
    {
        return (!M.Slot || Broken) && Enclosed(M,Faces[M.Face],Cam,Edit) && Visible(M,Broken);
    }
    FDoorCheck CheckGlass(const Poly& Selection,const TArray<FProjectedHole>& Candidates) const
    {
        FDoorCheck Result;
        const FSurface& G=Faces[Pane];
        if(Cam.Eye.X>=G.Origin.X) return Result;
        Poly Glass=Crop(Projected(Cam,G,Box(V::ZeroVector,V(G.W,G.H))),V::ZeroVector,Cam.Size);
        if(Cam.Eye.X<1885) Glass=OnFace(MoveTemp(Glass),Cam,Aperture());
        const double VisibleArea=Area(Glass);
        if(VisibleArea<1.e-8) return Result;
        Result.Touch=!ClipConvex(Selection,Glass).IsEmpty();
        V Interior(0,0);
        for(V Q:Glass) Interior+=Q;
        Interior/=Glass.Num();
        TArray<Poly> Shapes;
        for(const auto& Hole:Candidates)
        {
            if(Hole.Rim.Num()<3) continue;
            // PaintHole fills the fan from the pivot through the chipped outer
            // rim. After a wall clip, the fan may fold over a concavity. Signed
            // polygon area subtracts those painted lobes instead of counting them.
            const int Before=Shapes.Num();
            V A=Hole.Rim.Last();
            bool Positive=false,Negative=false;
            for(V B:Hole.Rim)
            {
                const double Turn=(A-Hole.Centre)^(B-Hole.Centre);
                Positive|=Turn>1.e-8;
                Negative|=Turn< -1.e-8;
                A=B;
            }
            // Ordinary star-shaped holes have disjoint triangles. Clip once.
            if(!(Positive && Negative))
            {
                Poly Piece=ClipConvex(Hole.Rim,Glass);
                if(Area(Piece)>1.e-9) Shapes.Add(MoveTemp(Piece));
            }
            else for(V B:Hole.Rim)
            {
                Poly Piece=ClipConvex({Hole.Centre,A,B},Glass);
                if(Area(Piece)>1.e-9) Shapes.Add(MoveTemp(Piece));
                A=B;
            }
            if(Shapes.Num()==Before) continue;
            Result.Touch=true;
            bool Inside=true;
            V Last=Glass.Last();
            for(V Next:Glass)
            {
                if(((Next-Last)^(Hole.Centre-Last))*((Next-Last)^(Interior-Last))<0) Inside=false;
                Last=Next;
            }
            Result.CenterInside|=Inside && Target(Hole.Centre,false)==Pane;
        }
        Result.Fraction=FMath::Clamp(UnionArea(Shapes)/VisibleArea,0.,1.);
        return Result;
    }
    // Clip the side walls at the divider so no part of a rejected print
    // can be projected through the glass into the following room.
    FSurface WallSurface(int32 Face,bool Touch) const
    {
        FSurface F=Faces[Face];
        if(Touch && (Face==1 || Face==2)) F.W=Faces[5].Origin.X-F.Origin.X;
        return F;
    }
};

ATransferHUD::ATransferHUD()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bTickEvenWhenPaused=true;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> A(TEXT("/Game/Lab/M_TutorialColor.M_TutorialColor"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> B(TEXT("/Game/Lab/M_TutorialImage.M_TutorialImage"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> White(TEXT("/Game/Lab/M_LabDiffuser.M_LabDiffuser"));
    WhiteLight=White.Object;
    Ink=A.Object;
    Print=B.Object;
}
void ATransferHUD::BeginPlay()
{
    Super::BeginPlay();
    // Canvas text items require a UFont even for runtime Slate faces.
    GuideTypeface=NewObject<UFont>(this);
    GuideTypeface->FontCacheType=EFontCacheType::Runtime;
    auto& Faces=GuideTypeface->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
    for(const TCHAR* Weight:{TEXT("Medium"),TEXT("Bold")})
    {
        const FString Path=FPaths::ProjectContentDir()/FString::Printf(TEXT("GuideFonts/NotoSC-%s.ttf"),Weight);
        Faces.Emplace(FName(Weight),Path,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    }
    Faces.Emplace(FName(TEXT("Vector")),FPaths::ProjectContentDir()/TEXT("GuideFonts/CorridorVector.ttf"),
        EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    const auto Map=GetWorld()->GetMapName();
    const int PhaseId=Map.EndsWith(TEXT("L_NegativeSpace"))?1:Map.EndsWith(TEXT("L_Sequence"))?2:
        Map.EndsWith(TEXT("L_ImpossibleBridge"))?3:0;
    if(Map.EndsWith(TEXT("L_DualProjection")))
    {
        Scene=MakeShared<FTransferScene>();
        Scene->Hall=MakeUnique<FHallStage>();
        Scene->Hall->Init(PlayerOwner.Get(),Ink,true);
        Scene->Dual=MakeUnique<FDualProjection>();
        Scene->Dual->Init(PlayerOwner.Get(),Ink,Scene->Hall.Get());
        return;
    }
    if(PhaseId)
    {
        Scene=MakeShared<FTransferScene>();
        Scene->Hall=MakeUnique<FHallStage>();
        Scene->Hall->Init(PlayerOwner.Get(),Ink,true);
        Scene->Phase=MakeUnique<FPhasePuzzle>();
        Scene->Phase->Init(PlayerOwner.Get(),Ink,PhaseId);
        return;
    }
    if(Map.EndsWith(TEXT("L_Hall")) || Map.EndsWith(TEXT("L_Guard")))
    {
        Scene=MakeShared<FTransferScene>();
        Scene->Hall=MakeUnique<FHallStage>();
        Scene->Hall->Init(PlayerOwner.Get(),Ink,Map.EndsWith(TEXT("L_Guard")));
        return;
    }
    if(GetWorld()->GetMapName().EndsWith(TEXT("L_Reflection")))
    {
        for(TActorIterator<AActor> It(GetWorld());It;++It)
        {
            if(!It->ActorHasTag(TEXT("ReflectionLift"))) continue;
            Scene=MakeShared<FTransferScene>();
            Scene->Reflection=MakeUnique<FReflectionPattern>();
#if WITH_EDITOR
            // Keep editor shader fallback surfaces out of the recovery frames.
            TSet<UMaterialInterface*> Pending;
            Pending.Add(Ink);
            for(TActorIterator<AActor> Actor(GetWorld());Actor;++Actor)
                if(auto* Component=Actor->FindComponentByClass<UStaticMeshComponent>())
                    Pending.Add(Component->GetMaterial(0));
            for(auto* Material:Pending) if(Material) Material->EnsureIsComplete();
#endif
            Scene->Reflection->Init(*It,Layer(*It,Ink));
            if(GetWorld()->URL.HasOption(TEXT("WhiteArrival")))
            {
                Scene->Travelling=true;
                PlayerOwner->SetIgnoreLookInput(true);
                PlayerOwner->SetIgnoreMoveInput(true);
            }
            return;
        }
        UE_LOG(LogTemp,Error,TEXT("ReflectionLift missing"));
        return;
    }
    for(TActorIterator<AIntroPortal> It(GetWorld());It;++It)
    {
        Portal=*It;
        Scene=MakeShared<FTransferScene>();
        return;
    }
    for(TActorIterator<ALabGlassDoor> It(GetWorld());It;++It){Door=*It;break;}
    if(!Door) return;
#if WITH_EDITOR
    // The first transfer capture must not bake the editor checkerboard.
    TSet<UMaterialInterface*> WallMaterials;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* Panel=It->GetStaticMeshComponent();
        if(Panel && FMath::Abs(FMath::Abs(Panel->GetComponentLocation().Y)-149.8)<1.)
            WallMaterials.Add(Panel->GetMaterial(0));
    }
    for(auto* Finish:WallMaterials) if(Finish) Finish->EnsureIsComplete();
#endif
    FitLabWallTrim(Door,Ink);
    Scene=MakeShared<FTransferScene>();
    auto& S=*Scene;
    const FVector X=FVector::ForwardVector,Y=FVector::RightVector;
    S.Faces={
        {{1898.9,-56,6},Y,-X,112,230},
        {{-99,-149.35,0},X,Y,3998,300},
        {{-99,149.35,0},X,-Y,3998,300},
        {{-99.35,-149.35,0},Y,X,298.7,300},
        {{3899.35,-149.35,0},Y,-X,298.7,300}
    };
    for(int K:{-1,1})
    {
        const double D=1900+K*9.12;
        S.Faces.Add({{D,-149.35,0},Y,X*K,81.35,300});
        S.Faces.Add({{D,68,0},Y,X*K,81.35,300});
        S.Faces.Add({{D,-68,247},Y,X*K,136,53});
    }
    FRandomStream R(172);
    auto Add=[&](int Face,double L,double Height,double Radius)
    {
        FMark M{Face,V(L+99,Height),{}};
        double Phase=R.FRand()*6.;
        for(int I=0;I<64;++I)
        {
            double T=I*2*UE_DOUBLE_PI/64.;
            double Rad=Radius*(1.+.145*FMath::Cos(3*T+Phase)+.08*FMath::Sin(7*T-Phase)+R.FRandRange(-.105f,.105f));
            M.Rim.Add(M.Centre+V(FMath::Cos(T),FMath::Sin(T)*1.12)*Rad);
        }
        S.Marks.Add(M);
    };
    Add(1,350,134,23); Add(2,648,161,28); Add(1,905,92,20);
    Add(2,1260,128,26); Add(1,1565,157,31); Add(2,1735,105,20);
    Add(2,2130,151,23); Add(1,2480,114,30); Add(2,2770,93,19);
    Add(1,3120,164,28); Add(2,3500,138,22); Add(1,3690,117,24);
    const V C(149.35,160);
    const double R0=5./FMath::Sqrt(3.);
    S.Marks.Add({3,C,{C+V(0,R0),C+V(2.5,-R0*.5),C+V(-2.5,-R0*.5)},0,INDEX_NONE,true});
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(It->ActorHasTag(TEXT("RotationExit"))) S.Plug=*It;
        if(It->ActorHasTag(TEXT("VentFacing"))) S.Facing=*It;
    }
    if(S.Plug.IsValid())
    {
        const V Centre(S.CentreY,250.);
        // Keep the new walls editable and keep the existing face IDs stable.
        S.Faces.Add({{3920,-149.35,0},X,Y,479.35,300});
        S.Faces.Add({{3920,149.35,0},X,-Y,479.35,300});
        S.Faces.Add({{4399.35,-149.35,0},Y,-X,298.7,300});
        S.Faces.Add({{3920,-149.35,0},Y,X,104.35,300});
        S.Faces.Add({{3920,45,0},Y,X,104.35,300});
        S.Faces.Add({{3920,-45,200},Y,X,90,100});
        const V Half=V(100,45)/S.VentScale;
        S.SlotCorners=Box(Centre-Half,Centre+Half);
        S.Marks.Add({S.ExitFace,Centre,S.SlotCorners,0,INDEX_NONE,false,true});
    }
    for(int32 I=0;I<S.Marks.Num();++I) S.Marks[I].Origin=I;
    S.Original=S.Marks;
    S.Timers.SetNum(S.Marks.Num());
    // Wait once in editor builds, not on every frame of an edit.
#if WITH_EDITOR
    WhiteLight->EnsureIsComplete();
    Print->EnsureIsComplete();
    Ink->EnsureIsComplete();
#endif
    S.Holes=Layer(Door,Ink);
    auto* Warm=Layer(Door,Print);
    FTriangles Warmup;
    Warmup.Tri(FVector(0,0,-30),FVector(1,0,-30),FVector(1,1,-30),FColor::White);
    Warmup.Upload(Warm);
    S.Warmup=Warm;
    Refresh();

}
// Identical chipped rims in the frozen image and in the playable world.
template<class Fn> static void PaintHole(const FMark& M,Fn Draw)
{
    for(int I=0;I<M.Rim.Num();++I)
    {
        V A=M.Rim[I],B=M.Rim[(I+1)%M.Rim.Num()],C=M.Centre;
        if(M.Black){Draw(C,A,B,FColor::Black);continue;}
        V U=C+(A-C)*.81,V1=C+(B-C)*.81;
        V J=C+(A-C)*.94,K=C+(B-C)*.94;
        uint8 Shade=uint8(70+((I*37)%66));
        FColor Rock(Shade,Shade-9,Shade-17);
        Draw(C,U,V1,FColor(12,13,13));
        Draw(U,J,K,Rock); Draw(U,K,V1,FColor(44,39,33));
        Draw(J,A,B,FColor(164,151,126)); Draw(J,B,K,Rock);
    }
}
void ATransferHUD::Refresh()
{
    auto& S=*Scene;
    FTriangles Mesh;
    for(const auto& M:S.Marks)
    {
        const auto& F=S.Faces[M.Face];
        if(M.Slot)
        {
            int LayerIndex=0;
            VentPattern::PaintVent(S.SlotCorners,[&](V A,V B,V C,FColor Color){
                const double Offset=VentPattern::Depth(LayerIndex++);
                Poly Tile=Crop({A,B,C},V::ZeroVector,V(F.W,F.H));
                for(int I=2;I<Tile.Num();++I)
                    Mesh.Tri(F.World(Tile[0],Offset),F.World(Tile[I-1],Offset),F.World(Tile[I],Offset),
                        VentPattern::MeshColor(Color));
            });
            continue;
        }
        PaintHole(M,[&](V A,V B,V C,FColor Color){
            if(S.Slider.IsValid() && M.Face==S.ExitFace &&
                Area(Crop({A,B,C},S.ExitMin,S.ExitMax))>0.) return;
            Mesh.Tri(F.World(A,.26),F.World(B,.26),F.World(C,.26),Color);
        });
    }
    S.Holes->ClearAllMeshSections();
    if(!Mesh.Vertices.IsEmpty()) Mesh.Upload(S.Holes.Get());
}
static void CaptureLab(APlayerController* PC,const FTransferScene& S,UTextureRenderTarget2D* Snapshot,
    FVector Eye,FRotator Aim,float Fov,const TSet<int32>& Hidden)
{
    auto* Capture=NewObject<USceneCaptureComponent2D>(PC);
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->FOVAngle=Fov;
    Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->TextureTarget=Snapshot;
    Capture->SetWorldLocationAndRotation(Eye,Aim);
    Capture->HideComponent(S.Holes.Get());
    for(const auto& Print:S.Stamps)
        if(Hidden.Contains(Print.Id) && Print.Mesh.IsValid()) Capture->HideComponent(Print.Mesh.Get());
    Capture->HideActorComponents(PC->GetPawn());
    Capture->RegisterComponent();
    Capture->CaptureScene();
    Capture->DestroyComponent();
}
void ATransferHUD::Enter()
{
    auto& S=*Scene;
    auto* PC=PlayerOwner.Get();
    int32 W=0,H=0;PC->GetViewportSize(W,H);
    if(W<=0 || H<=0) return;
    auto* Manager=PC->PlayerCameraManager.Get();
    FVector Eye; FRotator Aim;
    Manager->GetCameraViewPoint(Eye,Aim);
    FRotationMatrix Axes(Aim);
    float Fov=Manager->GetFOVAngle();
    S.Cam={Eye,Axes.GetUnitAxis(EAxis::X),Axes.GetUnitAxis(EAxis::Y),Axes.GetUnitAxis(EAxis::Z),V(W,H),W*.5/FMath::Tan(FMath::DegreesToRadians(Fov*.5))};
    // The entrance uses live geometry and light in the frozen camera.
    if(Door)
    {
        const float Fraction=FMath::Min(1.f,1920.f/W);
        Snapshot=UKismetRenderingLibrary::CreateRenderTarget2D(this,FMath::RoundToInt(W*Fraction),FMath::RoundToInt(H*Fraction),RTF_RGBA8);
        if(!Snapshot) return;
        CaptureLab(PC,S,Snapshot,Eye,Aim,Fov,{});
    }
    if(UGameplayStatics::IsGamePaused(this) || !UGameplayStatics::SetGamePaused(this,true))
    {
        Snapshot=nullptr;
        return;
    }
    OwnsPause=true;
    VisorTime=0.f;
    TrayAlpha=0.f;
    S.SnapHold=S.TransformPulse=0;
    S.LastPreview=FEdit{}; S.Edit=FEdit{}; S.History.Reset(); S.Drawing=false; S.Moving=false;
    S.Editing=true;
    if(S.Phase || S.Dual)
    {
        if(S.Phase) S.Phase->Hint.Reset();
        for(auto* Part:{S.Hall->Shield,S.Hall->Hammer,S.Hall->Bot}) Part->SetVisibility(false);
    }
    if(Portal) Portal->Editing=true;
    S.Cursor=S.Cam.Size*.5;
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    PC->bShowMouseCursor=true;
    PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
    PC->SetMouseLocation(W/2,H/2);
    UE_LOG(LogTemp,Display,TEXT("Transfer capture %d x %d"),W,H);
}
void ATransferHUD::ExitEdit(bool Apply)
{
    auto& S=*Scene;
    if(S.Dual)
    {
        S.Dual->Commit(S.Cam,S.Edit,Apply);
        S.Hall->Tick(0.f);
    }
    else if(S.Phase)
    {
        S.Phase->Commit(S.Cam,S.Edit,Apply,S.Entry);
        S.Hall->Tick(0.f);
    }
    else if(S.Hall)
    {
        if(Apply && S.Edit.Valid()) S.Hall->Commit(S.Cam,S.Edit);
    }
    else if(auto* Puzzle=S.Reflection.Get())
    {
        Poly Candidate;
        if(Apply && S.ProjectReflection(Candidate))
        {
            Puzzle->Pose=MoveTemp(Candidate);
            Puzzle->Solved=FReflectionPattern::Score(Puzzle->Pose,Puzzle->Goal)==3;
            S.Entry={S.Entry.Scale*S.Edit.Scale,Puzzle->Solved?0.f:Lifetime};
        }
        Puzzle->Display(Puzzle->Pose);
    }
    else if(Portal)
    {
        Portal->Editing=false;
        if(Apply && S.Edit.Valid())
        {
            Poly Candidate;
            if(S.Entry.Scale*S.Edit.Scale>MaxZoom+1.e-6)
                S.Note(TEXT("光口累计缩放上限为 5 倍"));
            else if(!PortalSelection(Candidate) || !Portal->SetPoints(Candidate))
                S.Note(TEXT("请完整框选三角形并保留在前墙上"));
            else
            {
                S.Entry={S.Entry.Scale*S.Edit.Scale,Lifetime};
                S.MessageTime=0;
                UE_LOG(LogTemp,Display,TEXT("Intro committed edge=%.2f low=%.2f"),(Candidate[0]-Candidate[1]).Size(),
                    FMath::Min3(Candidate[0].Y,Candidate[1].Y,Candidate[2].Y));
            }
        }
        Portal->Preview(Portal->Points(),S.Entry.Scale);
    }
    else if(Apply && S.Edit.Valid()) Commit();
    S.Editing=false;
    S.Drawing=S.Moving=false;
    S.History.Reset();
    Snapshot=nullptr;
    PlayerOwner->SetIgnoreMoveInput(false);
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->bShowMouseCursor=false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    ResumeWorld();
}
void ATransferHUD::ResumeWorld()
{
    if(!OwnsPause) return;
    OwnsPause=false;
    if(GetWorld() && !GetWorld()->bIsTearingDown) UGameplayStatics::SetGamePaused(this,false);
}
void ATransferHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    ResumeWorld();
    Super::EndPlay(Reason);
}
void ATransferHUD::Drag(V Mouse)
{
    auto& S=*Scene;
    S.Cursor=Mouse;
    if(S.Drawing)
    {
        S.Edit.Dest=S.Edit.Source=(Mouse+S.Anchor)*.5;
        S.Edit.Half=V(FMath::Abs(Mouse.X-S.Anchor.X),FMath::Abs(Mouse.Y-S.Anchor.Y))*.5;
    }
    if(S.Moving)
    {
        const V NewDest=Mouse-S.Anchor;
        if(S.Phase && S.Phase->Number==2 && !NewDest.Equals(S.Edit.Dest,.01)) S.Edit.Actions|=1;
        S.Edit.Dest=NewDest;
        if(S.Dual && S.Dual->Stage==3) S.Edit.Dest.Y=S.Edit.Source.Y;
    }
}
bool ATransferHUD::Handle(FKey Key,EInputEvent Event,float Delta)
{
    if(!Scene || (!Door && !Portal && !Scene->Reflection && !Scene->Hall)) return false;
    auto& S=*Scene;
    if(S.Travelling) return Event!=IE_Released;
    if(S.Hall && !S.Editing && S.Hall->Input(Key,Event)) return true;
    if(!S.Editing && S.Slider.IsValid())
    {
        auto* Slide=S.Slider.Get();
        if(Slide->Held())
        {
            if(Key==EKeys::MouseX){Slide->Pull(Delta);return true;}
            if(Key==EKeys::MouseY) return true;
            if(Key==EKeys::LeftMouseButton && Event==IE_Released){Slide->Release();return true;}
            if(Key==EKeys::Tab || Key==EKeys::Escape) Slide->Release();
        }
        else if(Key==EKeys::LeftMouseButton && (Event==IE_Pressed || Event==IE_DoubleClick))
            return Slide->BeginPull(PlayerOwner.Get());
    }
    if(Key==EKeys::LeftControl || Key==EKeys::RightControl)
    {
        S.Ctrl=Event!=IE_Released;
        return false;
    }
    if(Key==EKeys::Tab)
    {
        if(Event==IE_Pressed)
        {
            if(S.Editing) ExitEdit(true);
            else if(S.Dual && S.Dual->ConsumeTab())
            {
                if(S.Dual->Stage==5 && !S.Dual->Merge && !OwnsPause && !UGameplayStatics::IsGamePaused(this))
                {
                    OwnsPause=UGameplayStatics::SetGamePaused(this,true);
                    if(OwnsPause) S.Dual->Scan=.45;
                }
                return true;
            }
            else if(S.Phase && S.Phase->Solved) return true;
            else if(S.Dual || S.Phase || !S.Hall || !S.Hall->Collect())
            {
                if(S.Hall) S.Hall->Blocking=false;
                Enter();
            }
        }
        return true;
    }
    if(!S.Editing) return false;
    if(Key==EKeys::SpaceBar && Event!=IE_Released) return true;
    float X,Y;
    if(PlayerOwner->GetMousePosition(X,Y)) Drag(V(X,Y));
    if(Key==EKeys::LeftMouseButton)
    {
        if(Event==IE_Pressed || Event==IE_DoubleClick)
        {
            if(S.Phase && S.Phase->Number==2 && (S.Edit.Actions&1) && S.Edit.Contains(S.Edit.Undo(S.Cursor))) return true;
            S.History.Add(S.Edit);
            if(S.Edit.Valid() && S.Edit.Contains(S.Edit.Undo(S.Cursor)))
            {
                S.Moving=true; S.Anchor=S.Cursor-S.Edit.Dest;
            }
            else
            {
                S.Edit=FEdit{}; S.Drawing=true; S.Anchor=S.Cursor; Drag(S.Cursor);
            }
        }
        if(Event==IE_Released) S.Drawing=S.Moving=false;
        return true;
    }
    if(Key==EKeys::RightMouseButton && Event==IE_Pressed){ExitEdit(false);return true;}
    if(Event==IE_Pressed || (Event==IE_Repeat && (Key==EKeys::Q || Key==EKeys::E)))
    {
        if(Key==EKeys::Z && (S.Ctrl||PlayerOwner->IsInputKeyDown(EKeys::LeftControl)||PlayerOwner->IsInputKeyDown(EKeys::RightControl)))
        {
            S.Drawing=S.Moving=false;
            if(!S.History.IsEmpty()) S.Edit=S.History.Pop();
            return true;
        }
        if(Key==EKeys::R)
        {
            S.History.Add(S.Edit); S.Edit=FEdit{}; S.Moving=S.Drawing=false;return true;
        }
        if(S.Edit.Valid() && !S.Drawing)
        {
            if(S.Dual && (Key==EKeys::MouseScrollDown || Key==EKeys::MouseScrollUp ||
                (S.Dual->Stage==3 && (Key==EKeys::F || Key==EKeys::Q || Key==EKeys::E)))) return true;
            FEdit Prev=S.Edit;
            if(S.Phase && S.Phase->Number==2)
            {
                if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown) return true;
                if(Key!=EKeys::F && Key!=EKeys::Q && Key!=EKeys::E) return false;
                const int Bit=Key==EKeys::F?4:2;
                if(Event==IE_Repeat || (Prev.Actions&Bit)) return true;
                const V Axis=S.Cam.Project(S.Phase->World(S.Phase->Axis()));
                if(Key==EKeys::F)
                {
                    S.Edit.Dest.X=2*Axis.X-Prev.Dest.X;
                    S.Edit.Mirror=!Prev.Mirror;
                    S.Edit.Angle=-Prev.Angle;
                }
                else
                {
                    const double Angle=Key==EKeys::Q?-90.:90.;
                    S.Edit.Dest=Axis+(Prev.Dest-Axis).GetRotated(Angle);
                    S.Edit.Angle+=Angle;
                }
                S.Edit.Actions|=Bit;
                S.Moving=false;
                S.TransformPulse=.14f;
                S.History.Add(Prev);
                return true;
            }
            if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown)
            {
                const double Limit=MaxZoom/ScaleBase();
                S.Edit.Scale=FMath::Clamp(S.Edit.Scale*(Key==EKeys::MouseScrollUp?S.WheelStep:1./S.WheelStep),.05,Limit);
            }
            else if(Key==EKeys::Q || Key==EKeys::E)
            {
                if(Event==IE_Repeat && S.SnapHold>0) return true;
                S.Edit.Angle=TurnStep(Prev.Angle,Key==EKeys::Q?-1:1);
                S.SnapHold=FMath::Abs(S.Edit.Angle-Prev.Angle)>5. ? .18f : 0.f;
            }
            else if(Key==EKeys::F) S.Edit.Mirror=!S.Edit.Mirror;
            else return false;
            S.TransformPulse=.14f;
            S.History.Add(Prev);
            return true;
        }
    }
    return false;
}

// A wall crop can be selected again from another camera. Keep its world
// outline so that zooming the same pixels repeatedly cannot bypass the cap.
static bool InSource(const FTransferScene& S,const FStamp& Stamp,bool Broken)
{
    const auto& F=S.Faces[Stamp.Face];
    if(((S.Cam.Eye-F.Origin)|F.Normal)<=0) return false;
    const auto& E=S.Edit;
    Poly Part=Crop(Projected(S.Cam,F,Stamp.Outline),E.Source-E.Half,E.Source+E.Half);
    if(Area(Part)<.01) return false;
    V Mid=V::ZeroVector;
    for(V Q:Part) Mid+=Q;
    return S.Target(Mid/Part.Num(),Broken)==Stamp.Face;
}
double ATransferHUD::ScaleBase() const
{
    const auto& S=*Scene;
    if(S.Dual) return 1.;
    if(S.Phase) return S.Entry.Scale;
    if(S.Hall) return S.Hall->Base(S.Cam,S.Edit);
    if(Portal || S.Reflection) return S.Entry.Scale;
    double Smallest=DBL_MAX;
    for(const auto& M:S.Marks)
        if(S.Selected(M,Door->IsShattered()))
            Smallest=FMath::Min(Smallest,S.Timers[M.Origin].Scale);
    for(const auto& A:S.Stamps)
        if(InSource(S,A,Door->IsShattered())) Smallest=FMath::Min(Smallest,A.Clock.Scale);
    return Smallest==DBL_MAX?1.:Smallest;
}
void ATransferHUD::AdvanceTimers(float Dt)
{
    auto& S=*Scene;
    if(S.Editing) return;
    if(S.Hall)
    {
        const double PreviousSwing=S.Hall->Swing;
        S.Hall->Tick(Dt);
        if(S.Dual) S.Dual->Advance(Dt,PreviousSwing);
        else if(S.Phase) S.Phase->Advance(Dt,S.Entry);
        else if(S.Hall->Broken && S.Hall->OnRoad() && PlayerOwner->GetPawn() &&
            PlayerOwner->GetPawn()->GetActorLocation().Y<-725)
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_NegativeSpace"),true,S.Hall->Companion?TEXT("Follower"):TEXT(""));
        return;
    }
    if(auto* Puzzle=S.Reflection.Get())
    {
        Puzzle->Advance(Dt);
        if(S.Entry.Seconds>0 && (S.Entry.Seconds-=Dt)<=0)
        {
            S.Entry={};
            Puzzle->Pose=Puzzle->Initial;
            Puzzle->Display(Puzzle->Pose);
        }
        return;
    }
    if(Portal)
    {
        if(S.Entry.Seconds>0 && (S.Entry.Seconds-=Dt)<=0)
        {
            S.Entry={};
            Portal->Restore();
            S.Note(TEXT("光口已复原，按 Tab 重新调整。"));
        }
        return;
    }
    bool Dirty=false;
    for(int I=0;I<S.Timers.Num();++I)
    {
        auto& T=S.Timers[I];
        if(T.Seconds<=0 || (T.Seconds-=Dt)>0) continue;
        T={};
        if(S.Marks.RemoveAll([I](const FMark& M){return M.Origin==I;}))
        {
            S.Marks.Add(S.Original[I]);
            if(S.Original[I].Slot){S.SlotCorners=S.Original[I].Rim;S.VentAngle=0;S.VentMirrored=false;}
            Dirty=true;
        }
    }
    // A split mark may have printed multiple faces. Keep a shared print
    // until the last object on that face has expired or moved away.
    S.Stamps.RemoveAll([&](FStamp& A){
        const bool Keep=A.Attached ? S.Marks.ContainsByPredicate([&](const FMark& M){
            return M.PrintId==A.Id && M.Face==A.Face;
        }) : (A.Clock.Seconds-=Dt)>0;
        if(Keep) return false;
        if(A.Mesh.IsValid()) A.Mesh->DestroyComponent();
        return true;
    });
    if(Dirty) Refresh();
}

// Test the physical size on the receiving planes before any glass is broken.
// A nearby tiny triangle cannot be made enormous by aiming it at a far wall.
static bool WithinBlackLimit(const FTransferScene& S,const FProjectedHole& Candidate,bool Broken)
{
    auto Check=[&](const FSurface& F,Poly Points)
    {
        for(V& P:Points)
        {
            if(F.Distance(S.Cam,P)<=0) return false;
            P=F.Intersect(S.Cam,P);
        }
        for(int I=0;I<Points.Num();++I)
            for(int J=0;J<I;++J)
                if((Points[I]-Points[J]).SizeSquared()>1600.001) return false;
        return true;
    };
    int Face=S.Target(Candidate.Centre,Broken);
    if(Face>=0 && !Check(S.Faces[Face],Candidate.Rim)) return false;
    if(!Broken && S.Cam.Eye.X<1889)
    {
        for(int I:{0,1,2,5,6,7})
        {
            if(I==Face) continue;
            const auto F=S.WallSurface(I,true);
            if(((S.Cam.Eye-F.Origin)|F.Normal)<=0) continue;
            Poly Part=OnFace(Candidate.Rim,S.Cam,F);
            if(Area(Part)>1.e-6 && !Check(F,MoveTemp(Part))) return false;
        }
    }
    return true;
}

static void GatherTransfers(const FTransferScene& S,bool Broken,TArray<FProjectedHole>& Candidates,bool& Over,bool& TooWide)
{
    const auto& Cam=S.Cam;
    const auto& E=S.Edit;
    for(int32 I=0;I<S.Marks.Num();++I)
    {
        const FMark& M=S.Marks[I];
        const auto& Src=S.Faces[M.Face];
        if(!S.Selected(M,Broken)) continue;
        Poly Rim;
        if(M.Slot) Rim=Projected(Cam,Src,S.SlotCorners);
        else for(V Q:M.Rim) Rim.Add(Cam.Project(Src.World(Q)));
        for(V& Q:Rim) Q=E.Apply(Q);
        if(S.Timers[M.Origin].Scale*E.Scale>MaxZoom+1.e-6){Over=true;continue;}
        FProjectedHole Candidate{I,E.Apply(Cam.Project(Src.World(M.Centre))),MoveTemp(Rim)};
        if(M.Black && !WithinBlackLimit(S,Candidate,Broken)){TooWide=true;continue;}
        Candidates.Add(MoveTemp(Candidate));
    }

}

// Reproject the unmodified source pixels. The clipped grid limits perspective
// interpolation error, and only a cropped texture survives after leaving edit mode.
void ATransferHUD::Commit()
{
    auto& S=*Scene;
    const FEdit& E=S.Edit;
    const FView& Cam=S.Cam;
    if(E.Source.Equals(E.Dest,.01) && E.Scale==1 && E.Angle==0 && !E.Mirror)
    {
        for(const auto& M:S.Marks)
            if(S.Timers[M.Origin].Seconds>0 && S.Selected(M,Door->IsShattered()))
                S.Timers[M.Origin].Seconds=Lifetime;
        for(auto& A:S.Stamps)
            if(!A.Attached && InSource(S,A,Door->IsShattered()) && !A.Outline.ContainsByPredicate([&](V P){
                return !E.Contains(Cam.Project(S.Faces[A.Face].World(P)));
            })) A.Clock.Seconds=Lifetime;
        return;
    }
    Poly Selection=Box(E.Source-E.Half,E.Source+E.Half);
    for(V& Q:Selection) Q=E.Apply(Q);
    TArray<FProjectedHole> Candidates;
    bool Over=false,TooWide=false;
    const bool Broken=Door->IsShattered();
    const bool HasSlot=Broken && S.Marks.ContainsByPredicate([&](const FMark& M){return S.SlotSelected(M);});
    if(HasSlot && !FMath::IsNearlyEqual(E.Scale,1.)) ++S.ZoomMisses;
    bool Solved=false;
    S.Replaced.Reset();
    S.PrintScale=0;
    S.BindPrint=false;
    GatherTransfers(S,Broken,Candidates,Over,TooWide);
    auto Warning=[&](){S.Note(TooWide?TEXT("黑三角超出 40 cm，已撤回该物体。"):TEXT("超过累计 5 倍的物体已撤回。"));};
    // Exclude rejected wall prints from the sampled pixels in a mixed selection.
    // This second capture is only needed when another edit is still valid.
    TSet<int32> Hidden;
    bool ValidPrint=false;
    for(const FStamp& A:S.Stamps)
    {
        if(!InSource(S,A,Broken)) continue;
        if(A.Clock.Scale*E.Scale>MaxZoom+1.e-6)
        {
            Over=true;
            Hidden.Add(A.Id);
            continue;
        }
        ValidPrint=true;
        S.PrintScale=FMath::Max(S.PrintScale,A.Clock.Scale*E.Scale);
        if(!A.Attached && !A.Outline.ContainsByPredicate([&](V P){
            return !E.Contains(Cam.Project(S.Faces[A.Face].World(P)));
        })) S.Replaced.AddUnique(A.Id);
    }
    if(Candidates.IsEmpty() && !ValidPrint && (Over || TooWide)){Warning();return;}
    if(!Hidden.IsEmpty())
        CaptureLab(PlayerOwner.Get(),S,Snapshot,Cam.Eye,Cam.Forward.Rotation(),
            FMath::RadiansToDegrees(2.*FMath::Atan(Cam.Size.X*.5/Cam.Focal)),Hidden);
    if(!ValidPrint && Candidates.IsEmpty()) S.PrintScale=E.Scale;
    // Decide first, before changing any meshes. Glass is never a storage surface.
    const FDoorCheck Check=Door->IsShattered()?FDoorCheck{}:S.CheckGlass(Selection,Candidates);
    const bool Passed=Check.Passes() && Door->Shatter();
    TArray<int32> Targets;
    if(Check.Touch)
    {
        // Include the visible plaster around the opening even when the centre
        // lands on glass. Keep the fixed frame and everything behind it clean.
        for(int32 Face:{1,2,5,6,7})
        {
            const auto F=S.WallSurface(Face,true);
            if(((Cam.Eye-F.Origin)|F.Normal)>0 && Area(OnFace(Selection,Cam,F))>1.e-6)
                Targets.Add(Face);
        }
    }
    else if(Candidates.IsEmpty())
    {
        const int32 Face=S.Target(E.Dest,Door->IsShattered());
        if(Face>0) Targets.Add(Face);
    }
    int32 Moved=0;
    TSet<int32> Old;
    const int32 Id=S.Serial+1;
    TArray<int32> Consumed;
    TSet<int32> Updated;
    for(const FProjectedHole& Candidate:Candidates)
    {
        const auto& Source=S.Marks[Candidate.Source];
        const int32 Origin=Source.Origin;
        TArray<int32> Walls;
        if(Check.Touch) Walls=Targets;
        else
        {
            const int32 Face=S.Target(Candidate.Centre,Door->IsShattered());
            if(Face>0) Walls.Add(Face);
        }
        FTransferScene::FFit Fit;
        if(Source.Slot && S.Plug.IsValid() && S.CanInstall(Source,&Fit))
        {
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            S.Slider=GetWorld()->SpawnActor<AVentSlider>(AVentSlider::StaticClass(),FVector(S.Plug->GetActorLocation().X,Fit.Y,Fit.Size.Y*.5),FRotator::ZeroRotator,Spawn);
            if(!S.Slider.IsValid()) continue;
            S.Slider->ApplyPattern(Ink,S.NewAngle(),S.VentMirrored!=E.Mirror,Fit.Size);
            S.FitWall(Fit);
            // Seal the entire rear plane optically, including oblique sight lines.
            FTriangles White;
            const FVector A(3920,-151,-1),B(3920,151,-1),C(3920,151,301),D(3920,-151,301);
            auto Panel=[&](FVector P,FVector Q,FVector R,FVector T){
                White.Tri(P,Q,R,FColor::White); White.Tri(P,R,T,FColor::White);
                White.Tri(R,Q,P,FColor::White); White.Tri(T,R,P,FColor::White);
            };
            Panel(A,B,C,D);
            // The camera can pass the first plane before the player capsule crosses.
            // Enclose the overshoot and the near clip plane in the same light.
            const FVector L(3919,-148,1),R(3919,148,1),H(0,0,292),Far(468,0,0);
            Panel(L,R,R+Far,L+Far);
            Panel(L+H,R+H,R+H+Far,L+H+Far);
            Panel(L,L+H,L+H+Far,L+Far);
            Panel(R,R+H,R+H+Far,R+Far);
            Panel(L+Far,R+Far,R+H+Far,L+H+Far);
            White.Upload(Layer(S.Slider.Get(),WhiteLight));
            auto* Light=NewObject<UPointLightComponent>(S.Slider.Get());
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(false);
            Light->SetAttenuationRadius(340.f);
            Light->bUseInverseSquaredFalloff=false;
            Light->LightFalloffExponent=3.f;
            Light->SetIntensity(0.f);
            Light->SetWorldLocation(FVector(3860,Fit.Y,FMath::Min(145.,Fit.Size.Y*.5)));
            Light->RegisterComponent();
            S.Spill=Light;
            UE_LOG(LogTemp,Display,TEXT("RotateCheck installed %.2f x %.2f Y=%.2f dir=%d"),Fit.Size.X,Fit.Size.Y,Fit.Y,S.Slider->OpeningDirection());
            if(S.Facing.IsValid()) S.Facing->SetActorHiddenInGame(true);
            S.Plug->SetActorEnableCollision(false);
            S.Plug->SetActorHiddenInGame(true);
            // The grille is permanent. Its surrounding wall pixels are a
            // separate timed print and must not depend on the consumed slot.
            Targets.AddUnique(S.ExitFace);
            S.PrintScale=FMath::Max(S.PrintScale,S.Timers[Origin].Scale*E.Scale);
            Solved=true;
            S.ZoomMisses=0;
            Old.Add(Source.PrintId);
            Consumed.Add(Candidate.Source);
            continue;
        }
        TArray<FMark> Parts;
        for(int32 Face:Walls)
        {
            const auto F=S.WallSurface(Face,Check.Touch);
            Poly Rim=OnFace(Candidate.Rim,Cam,F);
            if(Source.Slot)
            {
                // Preserve corners outside the wall for the next edit. Clipping
                // changes only the paint, never the dimensions used to unlock.
                Poly Full=S.TransformedSlot(Source,Face);
                if(Full.Num()!=4 || Area(Rim)<1.e-6) continue;
                S.SlotCorners=MoveTemp(Full);
                S.VentAngle=S.NewAngle();
                S.VentMirrored^=E.Mirror;
            }
            if(Area(Rim)<1.e-6) continue;
            V Mean=V::ZeroVector;
            for(V& Q:Rim)
            {
                Q=F.Intersect(Cam,Q);
                Mean+=Q;
            }
            // Only the surviving wall fragment needs a new pivot. The door
            // decision above always uses the original transformed centre.
            V Pivot=F.Intersect(Cam,Candidate.Centre);
            if(F.Distance(Cam,Candidate.Centre)<=0 || !F.Inside(Pivot)) Pivot=Mean/Rim.Num();
            Parts.Add({Face,Pivot,MoveTemp(Rim),Id,Origin,Source.Black,Source.Slot});
            Targets.AddUnique(Face);
        }
        if(Parts.IsEmpty())
        {
            // Rejected, glass-only transfers leave the source and its print intact.
            if(Passed && Area(OnFace(Candidate.Rim,Cam,S.Faces[FTransferScene::Pane]))>1.e-6)
            {
                Old.Add(S.Marks[Candidate.Source].PrintId);
                Consumed.Add(Candidate.Source);
            }
            continue;
        }
        Old.Add(S.Marks[Candidate.Source].PrintId);
        if(!Updated.Contains(Origin))
        {
            S.Timers[Origin]={S.Timers[Origin].Scale*E.Scale,Lifetime};
            Updated.Add(Origin);
        }
        S.PrintScale=FMath::Max(S.PrintScale,S.Timers[Origin].Scale);
        S.BindPrint=true;
        S.Marks[Candidate.Source]=MoveTemp(Parts[0]);
        for(int32 J=1;J<Parts.Num();++J) S.Marks.Add(MoveTemp(Parts[J]));
        ++Moved;
    }
    // Candidates were collected in increasing source-index order.
    for(int32 I=Consumed.Num()-1;I>=0;--I)
    {
        const int Origin=S.Marks[Consumed[I]].Origin;
        S.Marks.RemoveAt(Consumed[I]);
        if(!S.Marks.ContainsByPredicate([Origin](const FMark& M){return M.Origin==Origin;})) S.Timers[Origin]={};
    }
    UE_LOG(LogTemp,Display,TEXT("Transfer selected=%d moved=%d touch=%d coverage=%.6f center=%d pass=%d walls=%d"),
        Candidates.Num(),Moved,Check.Touch,Check.Fraction,Check.CenterInside,Passed,Targets.Num());
    S.Stamps.RemoveAll([&](const FStamp& A){
        if(Solved && A.Face==S.ExitFace && Area(Crop(A.Outline,S.ExitMin,S.ExitMax))>0.)
        {
            if(A.Mesh.IsValid()) A.Mesh->DestroyComponent();
            return true;
        }
        if(!Old.Contains(A.Id) && (Targets.IsEmpty() || !S.Replaced.Contains(A.Id))) return false;
        if(S.Marks.ContainsByPredicate([&](const FMark& M){return M.PrintId==A.Id && M.Face==A.Face;})) return false;
        if(A.Mesh.IsValid()) A.Mesh->DestroyComponent();
        return true;
    });
    if(!Targets.IsEmpty())
    {
        S.Serial=Id;
        StampWalls(Targets,Check.Touch);
    }
    if(Moved || Consumed.Num()) Refresh();
    if(Solved)
    {
        S.Note(TEXT("格栅已安装，左键拖动开门。"));
        UE_LOG(LogTemp,Display,TEXT("RotateCheck grille installed closed"));
    }
    else if(HasSlot)
    {
        S.Note(S.ZoomMisses>=2?TEXT("Q / E　旋转选区"):TEXT("调整排气口的大小和方向。"));
    }
    else if(Passed)
    {
        S.BrokenTime=0;
        S.Debris=Layer(Door,Ink);
        Fracture(0);
        S.Note(TEXT("玻璃已碎   穿过门框继续前进"));
    }
    else if(Over || TooWide) Warning();
    else if(Check.Touch)
    {
        if(!Check.CenterInside) S.Note(TEXT("玻璃部分已撤回   请将破洞中心移入玻璃内"));
        else S.Note(FString::Printf(TEXT("玻璃部分已撤回   覆盖 %.1f%%，需要 %d%%"),
            FMath::FloorToDouble(Check.Fraction*1000.)/10.,RequiredPercent));
    }
    else if(Targets.IsEmpty()) S.Note(TEXT("请将选区移到墙面或玻璃上"));
    else if(Candidates.IsEmpty()) S.Note(TEXT("选区已贴合   请完整框住破洞"));
    else S.Note(FString::Printf(TEXT("已移动 %d 个破洞"),Moved));
}

void ATransferHUD::StampWalls(const TArray<int32>& Targets,bool Touch)
{
    auto& S=*Scene;
    const auto& Cam=S.Cam;
    const auto& E=S.Edit;
    const int32 Id=S.Serial;
    const V Extent=E.Half*2;
    const double Ratio=FMath::Min(1.,1024./FMath::Max(Extent.X,Extent.Y));
    auto* CropRT=UKismetRenderingLibrary::CreateRenderTarget2D(this,FMath::Max(8,FMath::RoundToInt(Extent.X*Ratio)),FMath::Max(8,FMath::RoundToInt(Extent.Y*Ratio)),RTF_RGBA8);
    UCanvas* TargetCanvas=nullptr;
    V Size;
    FDrawToRenderTargetContext DrawContext;
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this,CropRT,TargetCanvas,Size,DrawContext);
    TargetCanvas->K2_DrawTexture(Snapshot,V::ZeroVector,Size,(E.Source-E.Half)/Cam.Size,Extent/Cam.Size,FLinearColor::White,BLEND_Opaque);
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this,DrawContext);
    auto* MID=UMaterialInstanceDynamic::Create(Print,Door);
    MID->SetTextureParameterValue(TEXT("Snapshot"),CropRT);
#if WITH_EDITOR
    MID->EnsureIsComplete();
#endif
    for(int Face:Targets)
    {
        const auto F=S.WallSurface(Face,Touch);
        FTriangles Patch;
        auto Dest=[&](V P){return E.Apply(E.Source-E.Half+P*Extent);};
        auto UV=[&](V P){return (E.Undo(P)-E.Source+E.Half)/Extent;};
        // Put successive prints slightly closer to the camera to avoid coplanar flicker.
        int PrintCount=0;
        for(const auto& Existing:S.Stamps) if(Existing.Face==Face) ++PrintCount;
        auto World=[&](V P){return F.World(F.Intersect(Cam,P),.04+.16*PrintCount/(PrintCount+4.));};
        constexpr int Cells=16;
        for(int Y=0;Y<Cells;++Y) for(int X=0;X<Cells;++X)
        {
            Poly Tile=Box(V(X,Y)/Cells,V(X+1,Y+1)/Cells);
            for(V& P:Tile) P=Dest(P);
            Tile=OnFace(Tile,Cam,F);
            auto Emit=[&](const Poly& Piece)
            {
                for(int K=2;K<Piece.Num();++K)
                {
                    V A=Piece[0],B=Piece[K-1],C=Piece[K];
                    Patch.Tri(World(A),World(B),World(C),FColor::White,UV(A),UV(B),UV(C));
                }
            };
            if(S.Slider.IsValid() && Face==S.ExitFace)
            {
                // Partition into both jambs and the lintel. Dropping every
                // intersecting grid cell also erased narrow strips of plaster.
                auto Strip=[&](V Lo,V Hi)
                {
                    if(Hi.X>Lo.X && Hi.Y>Lo.Y)
                        Emit(ClipConvex(Tile,Projected(Cam,F,Box(Lo,Hi))));
                };
                Strip(V::ZeroVector,V(S.ExitMin.X,F.H));
                Strip(V(S.ExitMax.X,0),V(F.W,F.H));
                Strip(V(S.ExitMin.X,S.ExitMax.Y),V(S.ExitMax.X,F.H));
            }
            else Emit(Tile);
        }
        if(Patch.Vertices.Num())
        {
            auto* Mesh=S.Warmup.IsValid()?S.Warmup.Get():Layer(Door,Print);
            S.Warmup.Reset();
            Mesh->SetMaterial(0,MID);
            Patch.Upload(Mesh);
            Mesh->MarkRenderStateDirty();
            UE_LOG(LogTemp,Display,TEXT("Transfer mesh %s base %s vertices=%d"),*GetNameSafe(Mesh->GetMaterial(0)),*GetNameSafe(Print),Patch.Vertices.Num());
            Poly Outline=Box(V::ZeroVector,V(1,1));
            for(V& P:Outline) P=Dest(P);
            Outline=OnFace(Outline,Cam,F);
            for(V& P:Outline) P=F.Intersect(Cam,P);
            const bool Attached=S.BindPrint && S.Marks.ContainsByPredicate([&](const FMark& M){return M.PrintId==Id && M.Face==Face;});
            S.Stamps.Add({Id,Face,Mesh,MoveTemp(Outline),{S.PrintScale>0?S.PrintScale:E.Scale,Lifetime},Attached});
        }
    }
}

void ATransferHUD::Fracture(float Time)
{
    auto& S=*Scene;
    if(Time>1.55f)
    {
        if(S.Debris.IsValid()) S.Debris->DestroyComponent();
        S.BrokenTime=-1;
        return;
    }
    // Triangular cells share corners until separation. The rails splinter too.
    FRandomStream R(9821);
    FTriangles Shards;
    auto Piece=[&](FVector A,FVector B,FVector C,bool Frame)
    {
        FVector Mid=(A+B+C)/3.;
        float T=FMath::Max(0.f,Time-float(FVector::Dist(Mid,FVector(1900,0,124)))*.0008f);
        FVector Speed(R.FRandRange(-95,145),R.FRandRange(-62,62)+Mid.Y*.8,R.FRandRange(8,117));
        FVector P=Mid+Speed*T-FVector(0,0,490*T*T);
        if(P.Z<2) P.Z=2+FMath::Abs(P.Z)*.035*FMath::Exp(-T);
        FQuat Q=FQuat(R.VRand(),R.FRandRange(-12,12)*T);
        float Shrink=FMath::Clamp((1.4f-T)*3.f,0.f,1.f);
        auto Move=[&](FVector U){
            FVector W=P+Q.RotateVector(U-Mid)*Shrink;
            W.Z=FMath::Max(.25,W.Z);return W;
        };
        uint8 C0=R.RandRange(108,214);
        Shards.Tri(Move(A),Move(B),Move(C),Frame?FColor(94,94,88):FColor(C0-38,C0-12,C0));
    };
    double Y[11]={-60,-56,-42,-28,-14,0,14,28,42,56,60};
    FVector Grid[18][11];
    for(int I=0;I<=17;++I) for(int J=0;J<=10;++J)
    {
        double Z=I==0?0:I==17?240:6+(I-1)*230./15;
        Grid[I][J]=FVector(1900,Y[J]+(J>1&&J<9?R.FRandRange(-4,4):0),Z+(I>1&&I<16?R.FRandRange(-5,5):0));
    }
    for(int I=0;I<17;++I) for(int J=0;J<10;++J)
    {
        bool Frame=I==0 || I==16 || J==0 || J==9;
        Piece(Grid[I][J],Grid[I+1][J],Grid[I][J+1],Frame);
        Piece(Grid[I+1][J+1],Grid[I+1][J],Grid[I][J+1],Frame);
    }
    Shards.Upload(S.Debris.Get());
}
void ATransferHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!Scene) return;
    auto& S=*Scene;
    if(S.Travelling)
    {
        S.WhiteTime+=Dt;
#if WITH_DEV_AUTOMATION_TESTS
        if(FParse::Param(FCommandLine::Get(),TEXT("ReflectionCheck")))
        {
            const float Mid=S.Reflection?.75f:.125f;
            if(S.WhiteTime>=Mid && S.WhiteTime-Dt<Mid)
            {
                ensureAlways(PlayerOwner->IsMoveInputIgnored() && PlayerOwner->IsLookInputIgnored());
                FScreenshotRequest::RequestScreenshot(S.Reflection?TEXT("WhiteRecovery.png"):TEXT("WhiteCrossing.png"),false,false);
            }
        }
#endif
        if(!S.Reflection)
        {
            // Present one completely white frame before loading the next world.
            if(S.WhiteTime-Dt>=S.FadeIn)
                UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Circuit"),true,TEXT("WhiteArrival"));
            return;
        }
        if(S.WhiteTime+KINDA_SMALL_NUMBER<S.Recovery) return;
        S.Travelling=false;
        PlayerOwner->SetIgnoreLookInput(false);
        PlayerOwner->SetIgnoreMoveInput(false);
        UE_LOG(LogTemp,Display,TEXT("White recovery done %.3f"),S.WhiteTime);
    }
    if(S.Dual && S.Dual->Scan>0)
    {
        S.Dual->Scan=FMath::Max(0.,S.Dual->Scan-FApp::GetDeltaTime());
        if(!S.Dual->Scan) ResumeWorld();
    }
    if(S.Editing && !UGameplayStatics::IsGamePaused(this)) ExitEdit(false);
    if((Portal || S.Hall) && PlayerOwner->GetCharacter() && HiddenBody.Get()!=PlayerOwner->GetCharacter())
    {
        HiddenBody=PlayerOwner->GetCharacter();
        TInlineComponentArray<USkeletalMeshComponent*> Parts(HiddenBody.Get());
        for(auto* Part:Parts)
        {
            Part->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Part->SetHiddenInGame(true);
        }
    }
    if(!S.Editing && !UGameplayStatics::IsGamePaused(this))
    {
        AdvanceTimers(Dt);
        if(S.Reflection && S.Reflection->Solved && PlayerOwner->GetCharacter() &&
            PlayerOwner->GetCharacter()->GetActorLocation().Y>720)
        {
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Hall"));
            return;
        }
        if(auto* Slider=S.Slider.Get())
        {
            Slider->Advance(Dt);
            S.ExitOpen=Slider->FullyOpen();
            if(S.Spill.IsValid()) S.Spill->SetIntensity(float(4.*Slider->Fraction()));
            auto* Ch=PlayerOwner->GetCharacter();
            if(Ch && !S.Travelling && Ch->GetActorLocation().X>=3920.)
            {
                S.Travelling=true;
                UE_LOG(LogTemp,Display,TEXT("Circuit crossing at %.1f"),Ch->GetActorLocation().X);
                if(Slider->Held()) Slider->Release();
                PlayerOwner->SetIgnoreMoveInput(true);
                PlayerOwner->SetIgnoreLookInput(true);
                Ch->GetCharacterMovement()->StopMovementImmediately();
                return;
            }
        }
    }
    const double PlayerX=PlayerOwner->PlayerCameraManager->GetCameraLocation().X;
    const bool Rotation=Door && Door->IsShattered() && S.Plug.IsValid() && PlayerX>2850 && (PlayerX<3920 || (S.Slider.IsValid() && PlayerX<4120 && PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector().X<0));
    bool ShowGuide=Portal?Portal->DistanceFrom(PlayerOwner->PlayerCameraManager->GetCameraLocation())<=500.:
        (S.Hall || S.Reflection || !Door->IsShattered() || S.MessageTime>0 || S.Editing || Rotation);
    // HUD time is independent of world dilation, physics and paused game time.
    const float UiDt=FApp::GetDeltaTime();
    if(S.Editing) VisorTime+=UiDt;
    GuideAlpha=FMath::FInterpConstantTo(GuideAlpha,ShowGuide?1.f:0.f,UiDt,3.4f);
    TrayAlpha=FMath::FInterpConstantTo(TrayAlpha,S.Editing?1.f:0.f,UiDt,6.f);
    if(!S.Editing && !UGameplayStatics::IsGamePaused(this))
    {
        if(S.BrokenTime>=0) Fracture(S.BrokenTime+=Dt);
        S.MessageTime-=Dt;
    }
    S.SnapHold=FMath::Max(0.f,S.SnapHold-UiDt);
    S.TransformPulse=FMath::Max(0.f,S.TransformPulse-UiDt);
#if WITH_DEV_AUTOMATION_TESTS
#include "DualCheck.inl"
    if(S.Phase && FParse::Param(FCommandLine::Get(),TEXT("PhaseCheck")) && PlayerOwner->GetCharacter())
    {
        auto& P=*S.Phase;
        auto* Ch=PlayerOwner->GetCharacter();
        auto Key=[&](FKey K,EInputEvent Event=IE_Pressed){Handle(K,Event,0);};
        auto Shot=[&](const TCHAR* Label){FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("P%d_%s.png"),P.Number,Label),false,false);};
        auto Select=[&](){
            if(!S.Editing) Key(EKeys::Tab);
            V Lo=S.Cam.Size,Hi(0,0);
            for(V Q:P.Pose)
            {
                V A=S.Cam.Project(P.World(Q));
                Lo.X=FMath::Min(Lo.X,A.X);Lo.Y=FMath::Min(Lo.Y,A.Y);
                Hi.X=FMath::Max(Hi.X,A.X);Hi.Y=FMath::Max(Hi.Y,A.Y);
            }
            S.Drawing=true;S.Anchor=Lo-V(16,16);Drag(Hi+V(16,16));S.Drawing=false;
        };
        auto Move=[&](){
            V Offset(0,0);
            for(int I=0;I<P.Pose.Num();++I)
                Offset+=S.Cam.Project(P.World(P.Goal[I]))-S.Edit.Apply(S.Cam.Project(P.World(P.Pose[I])));
            S.History.Add(S.Edit);
            S.Moving=true;S.Anchor=V::ZeroVector;Drag(S.Edit.Dest+Offset/P.Pose.Num());S.Moving=false;
            P.Preview(S.Cam,S.Edit);
        };
        switch(++TestFrame)
        {
            case 4:PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));break;
            case 34:
                if(P.Number==1)
                {
                    const FVector Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
                    const double Yaw=PlayerOwner->PlayerCameraManager->GetCameraRotation().Yaw;
                    UE_LOG(LogTemp,Display,TEXT("Aperture entry eye=%s yaw=%.1f gap=%.2f"),*Eye.ToString(),Yaw,P.Gap);
                    ensureAlways(Eye.Y<-300 && Yaw>20. && P.Gap>P.ViewTolerance() && !P.Ready);
                }
                Shot(TEXT("Entry"));break;
            case 36:
                Ch->GetCharacterMovement()->StopMovementImmediately();
                Ch->SetActorLocation(FVector(314,0,P.Number==3?331.15:98.15));
                PlayerOwner->SetControlRotation(FRotator(P.Number==3?-24:0,0,0));break;
            case 56:
                Select();
                if(P.Number==2)
                {
                    Key(EKeys::MouseScrollUp);ensureAlways(S.Edit.Scale==1);
                    Key(EKeys::E);Key(EKeys::F);Move();ensureAlways(!P.Ready);
                    Key(EKeys::Tab);ensureAlways(!P.Solved && P.Pose==P.Start);
                }
                else
                {
                    Key(EKeys::F);Key(EKeys::Tab);
                    ensureAlways(!P.Solved && S.Entry.Seconds==Lifetime && P.Pose!=P.Start);
                    AdvanceTimers(9.9f);ensureAlways(P.Pose!=P.Start);
                    AdvanceTimers(.2f);ensureAlways(P.Pose==P.Start);
                }
                break;
            case 62:Select();break;
            case 82:Shot(TEXT("Select"));break;
            case 85:
                if(P.Number==2)
                {
                    Key(EKeys::Q);Key(EKeys::F);Move();ensureAlways(P.Ready);
                    Key(EKeys::LeftControl);Key(EKeys::Z);Key(EKeys::LeftControl,IE_Released);
                    ensureAlways(S.Edit.Actions==6);Key(EKeys::R);Select();
                }
                Key(EKeys::F);
                for(int I=0;I<(P.Number==2?1:17);++I) Key(EKeys::E);
                Move();
                if(P.Number==1)
                {
                    ensureAlways(P.Ready);
                    const V Aligned=S.Edit.Dest;
                    auto OffsetPlate=[&](V Offset){
                        S.Edit.Dest=Aligned+Offset*(S.Cam.Focal/S.Cam.Depth(P.World(V::ZeroVector)));
                        P.Preview(S.Cam,S.Edit);
                        UE_LOG(LogTemp,Display,TEXT("Aperture offset=%s score=%d ready=%d"),*Offset.ToString(),P.Score,P.Ready);
                    };
                    OffsetPlate(V(10,2));
                    ensureAlways(P.Ready && P.Match==0);
                    OffsetPlate(V(24,8));
                    ensureAlways(!P.Ready && P.Score==79);
                    OffsetPlate(V(24,6));
                    ensureAlways(P.Ready && P.Score==80);
                }
                UE_LOG(LogTemp,Display,TEXT("Phase %d ready=%d selected=%d gap=%.2f score=%d matches=%d bot=%d eye=%s"),
                    P.Number,P.Ready,P.Selected,P.Gap,P.Score,P.Match,S.Hall->Companion,*S.Cam.Eye.ToString());
                break;
            case 103:Shot(TEXT("Aligned"));break;
            case 105:Key(EKeys::Tab);ensureAlways(P.Solved);break;
            case 160:
                ensureAlways(P.Progress==1);
                Shot(TEXT("Open"));break;
            case 168:
                if(P.Number==3) Ch->SetActorLocation(FVector(805,0,10));
                else Ch->SetActorLocation(FVector(942,-390,98));
                PlayerOwner->SetControlRotation(FRotator::ZeroRotator);break;
            case 174:
                if(P.Number==3) ensureAlways(Ch->GetActorLocation().X<400);
                PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
                PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
            case 220:
                ensureAlways(P.Number==3 && Ch->GetActorLocation().X>950);
                Shot(TEXT("Walk"));break;
            case 263:
                PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
                UE_LOG(LogTemp,Display,TEXT("Phase finish X=%.2f complete=%d"),Ch->GetActorLocation().X,P.Complete);
                ensureAlways(P.Complete);Shot(TEXT("Finish"));
                if(FParse::Param(FCommandLine::Get(),TEXT("DualCheck"))) PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));
                break;
        }
    }
    if(S.Hall && !S.Phase && !S.Dual && FParse::Param(FCommandLine::Get(),TEXT("HallCheck")) && PlayerOwner->GetCharacter())
    {
        if(TestFrame==760 && FParse::Param(FCommandLine::Get(),TEXT("ExitAfterArtCheck"))) FPlatformMisc::RequestExit(false);
        auto& H=*S.Hall;
        auto* Ch=PlayerOwner->GetCharacter();
        auto Key=[&](FKey K,EInputEvent Event=IE_Pressed){Handle(K,Event,0.f);};
        auto Stand=[&](double X,double Y,double Z=98.,double Pitch=0.,double Yaw=0.){
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(FVector(X,Y,Z));
            PlayerOwner->SetControlRotation(FRotator(Pitch,Yaw,0));
        };
        auto Shot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FString(Name),false,false);};
        ++TestFrame;
        if(!H.Guard && TestFrame>=270 && TestFrame<400)
        {
            int Step=(TestFrame-270)/30;
            int T=(TestFrame-270)%30;
            if(T==0 && Step<4)
            {
                // Keep moving while airborne, as the player does with W.
                UE_LOG(LogTemp,Display,TEXT("Hall takeoff %d gravity %.1f"),Step,Ch->GetCharacterMovement()->GetGravityZ());
                Ch->Jump();
            }
            if(Step<4)
            {
                double TargetX=Step==3?503.:1170.-200.*Step;
                double D=Ch->GetActorLocation().X-TargetX;
                if(D>24) Ch->AddMovementInput(FVector(-1,0,0),FMath::Clamp(D/140.,.2,.66));
                if(T==13) UE_LOG(LogTemp,Display,TEXT("Hall apex %s"),*Ch->GetActorLocation().ToString());
            }
            if(T==8) Ch->StopJumping();
            if(T==28)
            {
                UE_LOG(LogTemp,Display,TEXT("Hall jump %d %s"),Step,*Ch->GetActorLocation().ToString());
                ensureAlways(Ch->GetActorLocation().Z>150+Step*65);
            }
        }
        if(!H.Guard && TestFrame<460)
        {
            switch(TestFrame)
            {
                case 5:PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));break;
                case 35:
                    UE_LOG(LogTemp,Display,TEXT("Hall entry speed %.1f jump %.1f"),Ch->GetCharacterMovement()->MaxWalkSpeed,Ch->GetCharacterMovement()->JumpZVelocity);
                    Shot(TEXT("HallArrival.png"));break;
                case 39:Key(EKeys::Tab);ensureAlways(S.Editing);if(S.Editing)Key(EKeys::RightMouseButton);break;
                case 40:Stand(1540,-680,98,-14,180);break;
                case 58:
                {
                    Key(EKeys::Tab);
                    if(!S.Editing) break;
                    S.Edit.Source=S.Edit.Dest=S.Cam.Size*.5;S.Edit.Half=S.Cam.Size*.49;
                    for(int J=0;J<6;++J) Key(EKeys::MouseScrollUp);
                    Shot(TEXT("HallEdit.png"));break;
                }
                case 59:
                {
                    if(!S.Editing) break;
                    Key(EKeys::Tab);
                    int N=0;
                    for(auto& B:H.Blocks) if(B.Timer.Seconds>0)
                    {
                        ++N;ensureAlways(B.Body->GetComponentsBoundingBox().GetSize().Z>B.Size);
                        B.Timer.Seconds=.1f;
                    }
                    UE_LOG(LogTemp,Display,TEXT("Hall blocks edited %d"),N);
                    ensureAlways(N==3);break;
                }
                case 70:for(auto& B:H.Blocks) ensureAlways(B.Timer.Scale==1.);Stand(520,-145,98,11);break;
                case 90:Shot(TEXT("HallShield.png"));break;
                case 96:case 126:case 156:case 186:
                {
                    int I=(TestFrame-96)/30;
                    UE_LOG(LogTemp,Display,TEXT("Hall target %d best %d eye %s"),I,H.Best,*PlayerOwner->PlayerCameraManager->GetCameraLocation().ToString());
                    Key(EKeys::Tab);
                    ensureAlways(H.Groups[I].Taken);
                    if(S.Editing) Key(EKeys::RightMouseButton);
                    if(I<3) Stand(520,H.Groups[I+1].Eye.Y,98,11);
                    break;
                }
                case 120:Shot(TEXT("HallHammer.png"));break;
                case 210:
                    for(int I:{2,3})
                    {
                        const auto& G=H.Groups[I];
                        ensureAlways(!G.Model->IsVisible() && G.Wreck->IsVisible() && G.Wreck->GetStaticMesh() &&
                            G.Wreck->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                    }
                    Stand(1320,509,98,-36);break;
                case 216:Shot(TEXT("RustWrench.png"));break;
                case 217:Stand(1320,-420,98,-33);break;
                case 224:Shot(TEXT("BrokenBot.png"));break;
                case 225:
                    Stand(1370,-680,98,-10,180);
                    for(auto& B:H.Blocks) if(B.Foot.Y==-680)
                    {
                        double Factor=FMath::Pow(S.WheelStep,B.Size<50?5.:B.Size<65?11.:14.);
                        ensureAlways(H.Clear(B,Factor));
                        B.Resize(Factor);B.Timer={Factor,10.f};
                    }
                    break;
                case 249:Shot(TEXT("HallSteps.png"));break;
                case 390:PlayerOwner->SetControlRotation(FRotator(11,0,0));break;
                case 407:Shot(TEXT("HallReward.png"));break;
                case 410:Key(EKeys::Tab);ensureAlways(H.Companion);if(S.Editing) Key(EKeys::RightMouseButton);break;
                case 415:Stand(2200,0);break;
                case 431:Shot(TEXT("HallExit.png"));break;
                case 438:PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
            }
        }
        else
        {
            if(TestFrame==742 && FParse::Param(FCommandLine::Get(),TEXT("PhaseCheck")))
            {
                Stand(H.RoadX()+1050,-675,98,0,-90);
                Key(EKeys::LeftMouseButton); PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));
            }
            switch(TestFrame-(H.Guard?0:460))
            {
                case 4:
                    PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
                    if(!H.Guard) ensureAlways(H.Companion && H.OnRoad() && Ch->GetActorLocation().X>2560);
                    Stand(H.RoadX()+265,0);break;
                case 26:Shot(TEXT("GuardDoor.png"));Key(EKeys::LeftMouseButton);Key(EKeys::RightMouseButton);ensureAlways(H.Swing==0);break;
                case 40:Key(EKeys::LeftMouseButton,IE_Released);Key(EKeys::RightMouseButton);break;
                case 55:
                    ensureAlways(H.Broken);Shot(TEXT("GuardBreak.png"));
                    PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
                case 98:
                    PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
                    UE_LOG(LogTemp,Display,TEXT("Hall walked through breach X %.1f"),Ch->GetActorLocation().X);
                    ensureAlways(FMath::Abs(Ch->GetActorLocation().X-H.RoadX()-1050)<110);
                    Ch->GetCharacterMovement()->StopMovementImmediately();
                    PlayerOwner->SetControlRotation(FRotator(0,-90,0));break;
                case 101:PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
                case 119:
                    PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
                    UE_LOG(LogTemp,Display,TEXT("Hall turned left Y %.1f"),Ch->GetActorLocation().Y);
                    ensureAlways(Ch->GetActorLocation().Y<-180);
                    Shot(TEXT("GuardTurn.png"));break;
                case 150:
                    UE_LOG(LogTemp,Display,TEXT("Shield reset %.1f broken %d bot %d"),Ch->GetActorLocation().Y,H.Broken,H.Companion);
                    ensureAlways(FMath::Abs(Ch->GetActorLocation().Y)<1);Stand(H.RoadX()+1050,-275,98,0,-90);Key(EKeys::LeftMouseButton);break;
                case 171:Shot(TEXT("GuardShield.png"));break;
                case 193:Shot(TEXT("GuardVolley.png"));break;
                case 220:
                    ensureAlways(Ch->GetActorLocation().Y<-250 && H.Blocking);
                    UE_LOG(LogTemp,Display,TEXT("Shield passed %.2f"),Ch->GetActorLocation().Y);break;
                case 224:
                    if(!H.Guard)
                    {
                        Key(EKeys::LeftMouseButton,IE_Released);
                        Stand(2900,0,98,0,180);
                    }
                    break;
                case 232:if(!H.Guard) PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
                case 275:
                    if(!H.Guard)
                    {
                        PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
                        UE_LOG(LogTemp,Display,TEXT("Hall return X %.1f"),Ch->GetActorLocation().X);
                        ensureAlways(!H.OnRoad() && H.Broken && H.Companion && H.Armed);
                    }
                    break;
            }
        }
    }
    if(Door && FParse::Param(FCommandLine::Get(),TEXT("LabPlate")))
    {
        GuideAlpha=0;
        if(++TestFrame==60) FScreenshotRequest::RequestScreenshot(TEXT("T_LabArrival.png"),false,false);
        if(TestFrame==85 && FParse::Param(FCommandLine::Get(),TEXT("ExitAfterArtCheck"))) FPlatformMisc::RequestExit(false);
    }
    if(S.Reflection && FParse::Param(FCommandLine::Get(),TEXT("CircuitRouteCheck")) && ++TestFrame==25)
    {
        ensureAlways(!PlayerOwner->IsMoveInputIgnored() && !PlayerOwner->IsLookInputIgnored());
        FScreenshotRequest::RequestScreenshot(TEXT("CircuitNext.png"),false,false);
        UE_LOG(LogTemp,Display,TEXT("CIRCUIT_ROUTE_COMPLETE"));
    }
    if(S.Reflection && TestFrame==35 && FParse::Param(FCommandLine::Get(),TEXT("CircuitRouteCheck")))
        FPlatformMisc::RequestExit(false);
    if(S.Reflection && FParse::Param(FCommandLine::Get(),TEXT("ReflectionCheck"))) CheckReflection();
    if(!S.Hall && !S.Reflection && FParse::Param(FCommandLine::Get(),TEXT("LimitCheck"))) CheckLimits();
    if(Door && FParse::Param(FCommandLine::Get(),TEXT("TransferCheck"))) CheckSequence();
    if(Door && FParse::Param(FCommandLine::Get(),TEXT("RotateCheck"))) CheckRotation();
    if(Door && FParse::Param(FCommandLine::Get(),TEXT("IntroCheck")) && ++TestFrame==72)
    {
        UE_LOG(LogTemp,Display,TEXT("Intro reached lab; locked=%d"),Door->IsLocked());
        FScreenshotRequest::RequestScreenshot(TEXT("IntroNext.png"),false,false);
    }
    if(Portal && FParse::Param(FCommandLine::Get(),TEXT("IntroCheck")))
    {
        CheckIntro();
        if(TestFrame>=78 && TestFrame<120 && FParse::Param(FCommandLine::Get(),TEXT("VisorFrames")))
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Visor%03d.png"),TestFrame),false,false);
    }
#endif
    if(S.Editing)
    {
        int W,H; PlayerOwner->GetViewportSize(W,H);
        if(S.Cam.Size!=V(W,H)){ExitEdit(false);S.Note(TEXT("窗口尺寸已变化，请重新取景"));return;}
        float X,Y;
        if(PlayerOwner->GetMousePosition(X,Y)) Drag(V(X,Y));
        if(S.Dual) S.Dual->Preview(S.Cam,S.Edit);
        if(S.Phase) S.Phase->Preview(S.Cam,S.Edit);
        if(auto* Puzzle=S.Reflection.Get())
        {
            const auto& A=S.LastPreview;
            const auto& B=S.Edit;
            if(A.Source!=B.Source || A.Half!=B.Half || A.Dest!=B.Dest ||
                A.Angle!=B.Angle || A.Scale!=B.Scale || A.Mirror!=B.Mirror)
            {
                Poly P;
                Puzzle->Display(S.ProjectReflection(P)?P:Puzzle->Pose);
                S.LastPreview=B;
            }
        }
        if(Portal)
        {
            Poly P;
            const bool Selected=PortalSelection(P);
            Portal->Preview(Selected?P:Portal->Points(),S.Entry.Scale*(Selected?S.Edit.Scale:1.));
        }
    }
}

void ATransferHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!Scene || !Canvas) return;
    auto& S=*Scene;
    if(S.Travelling)
    {
        const float A=S.WhiteAmount();
        DrawRect(FLinearColor(1.f,1.f,1.f,A),0,0,Canvas->SizeX,Canvas->SizeY);
        return;
    }
    if(S.Dual && S.Dual->Scan>0)
    {
        const float Front=Canvas->SizeY*(1.f-S.Dual->Scan/.45);
        for(int I=0;I<24;++I)
            DrawRect(FLinearColor(.02,.57,1.,.38*(1-I/24.)),0,Front-4*I,Canvas->SizeX,4);
        DrawRect(FLinearColor(.3,1,1),0,Front,Canvas->SizeX,2);
    }
    if(!S.Editing) {DrawGlasses();return;}
    if(S.Hall || S.Reflection){DrawVisor();DrawGlasses();return;}
    const auto& E=S.Edit;
    const auto& Cam=S.Cam;
    if(!Portal) Canvas->K2_DrawTexture(Snapshot,V::ZeroVector,Cam.Size,V::ZeroVector,V(1,1),FLinearColor::White,BLEND_Opaque);
    auto Holes=[&](bool Selected)
    {
        TArray<FCanvasUVTri> Tris;
        for(const auto& M:S.Marks)
        {
            const FSurface& F=S.Faces[M.Face];
            if(!S.Visible(M,Door->IsShattered())) continue;
            const bool Inside=S.Selected(M,Door->IsShattered());
            if(Inside!=Selected) continue;
            auto Point=[&](V P){V Q=Cam.Project(F.World(P));return Selected?E.Apply(Q):Q;};
            // A previous edit may have left part of the rectangle above
            // the ceiling. Moving it back into view reveals those corners.
            auto Emit=[&](V A,V B,V C,FColor Color){
                FCanvasUVTri T{};
                T.V0_Pos=Point(A);T.V1_Pos=Point(B);T.V2_Pos=Point(C);
                T.V0_UV=T.V1_UV=T.V2_UV=V::ZeroVector;
                T.V0_Color=T.V1_Color=T.V2_Color=FLinearColor::FromSRGBColor(Color);
                Tris.Add(T);
            };
            if(M.Slot)
            {
                VentPattern::PaintVent(S.SlotCorners,[&](V A,V B,V C,FColor Color){
                    if(Selected){Emit(A,B,C,Color);return;}
                    Poly Tile=Crop({A,B,C},V::ZeroVector,V(F.W,F.H));
                    for(int I=2;I<Tile.Num();++I) Emit(Tile[0],Tile[I-1],Tile[I],Color);
                });
            }
            else PaintHole(M,Emit);
        }
        if(Tris.Num()) Canvas->K2_DrawTriangle(nullptr,Tris);
    };
    if(!Portal && !E.Valid()) Holes(false);
    if(E.Valid())
    {
        V UV=E.Source-E.Half;
        V Size=2*E.Half;
        if(E.Mirror){UV.X+=Size.X;Size.X=-Size.X;}
        if(!Portal) Canvas->K2_DrawTexture(Snapshot,E.Dest-E.Half*E.Scale,E.Half*(2*E.Scale),UV/Cam.Size,Size/Cam.Size,FLinearColor::White,BLEND_Opaque,E.Angle,V(.5,.5));
        // The captured wall has no holes. Unselected contours stay above the patch.
        if(!Portal){Holes(false);Holes(true);}
    }
    DrawVisor();
    DrawGlasses();
}

// Cosmetic passes run above the scene and the selection, never in CaptureLab.
void ATransferHUD::DrawVisor()
{
    auto& S=*Scene;
    const auto& E=S.Edit;
    const V Size=S.Cam.Size,C=Size*.5;
    const double U=FMath::Min(Size.X/1280.,Size.Y/720.);
    const float T=FMath::Clamp(VisorTime/BootDuration,0.f,1.f);
    const float Pulse=T<1?FMath::Sin(UE_PI*T):0.f;
    const FLinearColor Blue(.012f,.31f,1.f),Ice(.13f,.72f,1.f),Red(.95f,.035f,.13f);
    // The canvas line path forces opaque pixels. Batch translucent quads instead.
    TArray<FCanvasUVTri> Lines;
    Lines.Reserve(T<1?360:160);
    auto Flush=[&](){
        if(Lines.IsEmpty()) return;
        FCanvasTriangleItem Batch(Lines,GWhiteTexture);
        Batch.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Batch);
        Lines.Reset();
    };
    auto Line=[&](V A,V B,FLinearColor Tint,float Alpha,float Width=1.f){
        if(Alpha<=.001f) return;
        Tint.A=Alpha;
        const V Dir=(B-A).GetSafeNormal();
        const V W=V(-Dir.Y,Dir.X)*(.5*FMath::Max(1.,U*Width));
        FCanvasUVTri Face{};
        Face.V0_Color=Face.V1_Color=Face.V2_Color=Tint;
        Face.V0_Pos=A-W;Face.V1_Pos=A+W;Face.V2_Pos=B+W;
        Lines.Add(Face);
        Face.V1_Pos=Face.V2_Pos;Face.V2_Pos=B-W;
        Lines.Add(Face);
    };
    auto Readout=[&](V P,const FString& Text,FLinearColor Color,int Height=10){
        FSlateFontInfo Font(GuideTypeface.Get(),FMath::Max(9,FMath::RoundToInt((Height+1)*U)),TEXT("Medium"));
        Font.LetterSpacing=24;
        FCanvasTextItem Item(P,FText::FromString(Text),Font,Color);
        Item.EnableShadow(FLinearColor(.001f,.006f,.02f,.84f),V(1,1));
        Canvas->DrawItem(Item);
    };
    // Lens calibration. A single sweep, with no input lock and no full-screen flash.
    if(T<1)
    {
        const double Y=Size.Y*(1.15*T-.075);
        DrawRect(FLinearColor(.004f,.03f,.10f,.16f*Pulse),0,0,Size.X,Size.Y);
        for(int I=-16;I<=16;++I)
        {
            const double X=C.X+I*42*U;
            Line(V(X,0),V(X,Size.Y),Blue,Pulse*(I%4?.08f:.16f));
        }
        for(int I=-10;I<=10;++I)
        {
            const double H=C.Y+I*42*U;
            Line(V(0,H),V(Size.X,H),Blue,Pulse*(I%4?.08f:.16f));
        }
        for(int I=0;I<22;++I)
        {
            const double H=Y-I*4.*U;
            DrawRect(FLinearColor(.008f,.32f,1.f,.20f*Pulse*FMath::Square(1.f-I/22.f)),0,H-4*U,Size.X,4*U);
            Line(V(0,H),V(Size.X,H),Ice,.085*Pulse*(1.-I/22.));
        }
        Line(V(0,Y),V(Size.X,Y),Ice,.94f*Pulse,1.5);
        Line(V(0,Y+3*U),V(Size.X,Y+3*U),Red,.25f*Pulse);
        // Short coded segments at the sides of the active scan.
        for(int D:{-1,1}) for(int I=0;I<10;++I)
        {
            const int Bits=(I*73+int(T*22)*43+D*19)&127;
            V P(C.X+D*(C.X-38*U),Y-(6+I*6)*U);
            Line(P,P-V(D*(4+Bits%29)*U,0),Ice,.65f*Pulse,I%3?1:2);
        }
        const V Reach=(C-V(43,51)*U)*FMath::InterpEaseOut(.16,1.,double(T),3.);
        for(int I:{-1,1}) for(int J:{-1,1})
        {
            const V Corner=C+Reach*V(I,J);
            for(V Leg:{V(-I*46,0),V(0,-J*29)})
            {
                Line(Corner+V(I*3*U,0),Corner+Leg*U+V(I*3*U,0),Red,.44f*Pulse,2.);
                Line(Corner,Corner+Leg*U,Ice,Pulse,2.);
            }
        }
    }
    Flush();
    // Small world-time indicator stays outside the working area.
    const V Status(52*U,35*U);
    for(int I:{0,1}) DrawRect(Ice,Status.X+(I*5)*U,Status.Y+3*U,2*U,11*U);
    Readout(Status+V(18,0)*U,T<1?FString::Printf(TEXT("同步视野   %02d%%"),int(T*100)):TEXT("时间冻结   /   图像编辑"),Ice);
    if(!E.Valid()) return;
    if(S.Hall && !S.Drawing)
    {
        for(const auto& B:S.Hall->Blocks) if(S.Hall->Selected(B,S.Cam,E))
        {
            const double Factor=B.Timer.Scale*E.Scale;
            const double R=B.Size*Factor*.5;
            const auto Tint=S.Hall->Clear(B,Factor)?Ice:Red;
            FVector Corner[8];
            for(int I=0;I<8;++I)
                Corner[I]=B.Foot+R*FVector(I&1?1:-1,I&2?1:-1,I&4?2:0);
            for(int I=0;I<8;++I) for(int Bit:{1,2,4})
            {
                if(I&Bit || S.Cam.Depth(Corner[I])<1 || S.Cam.Depth(Corner[I|Bit])<1) continue;
                Line(S.Cam.Project(Corner[I]),S.Cam.Project(Corner[I|Bit]),Tint,.88f,1.5);
            }
            const FVector Top=B.Foot+FVector(0,0,R*2);
            if(S.Cam.Depth(Top)>1)
                Readout(S.Cam.Project(Top)-V(20,18)*U,FString::Printf(TEXT("%.0f cm"),2*R),Tint);
        }
    }
    Poly Frame=Box(E.Source-E.Half,E.Source+E.Half);
    for(V& P:Frame) P=E.Apply(P);
    const float Snap=FMath::Clamp(S.SnapHold/.18f,0.f,1.f);
    const float Shift=FMath::Max(Pulse,FMath::Clamp(S.TransformPulse/.14f,0.f,1.f));
    for(int I=0;I<4;++I)
    {
        const V A=Frame[I],B=Frame[(I+1)%4];
        V Tangent=(B-A).GetSafeNormal();
        const double L=(B-A).Size();
        const V Leg=Tangent*FMath::Min(15.*U,L*.24);
        Line(A,B,Blue,.92f,1.);
        if(Shift>.01)
        {
            const V Split=V(2.5*Shift*U,0);
            Line(A+Split,B+Split,Red,.40*Shift);
            Line(A-Split,B-Split,Ice,.45*Shift);
        }
        Line(A,A+Leg,Ice,1,2.2f);
        Line(B,B-Leg,Ice,1,2.2f);
        if(L>86*U)
        {
            V N=V(-Tangent.Y,Tangent.X)*U;
            for(int K=1;K<12;++K)
            {
                V P=A+(B-A)*(K/12.);
                Line(P,P+N*(K%3?3.:6.),Ice,K%3?.48:.90);
            }
        }
        if(I<2 && L>120*U)
        {
            const V Depth=Frame[(I+3)%4]-A;
            for(int K=1;K<=2;++K)
            {
                V P=A+(B-A)*(K/3.);
                Line(P,P+Depth,Blue,.09+.13*Shift);
            }
        }
    }
    if(FMath::Min(E.Half.X,E.Half.Y)*E.Scale<14*U){Flush();return;}
    for(int I=0;I<4;++I)
    {
        V Axis=V(1,0).GetRotated(90.*I+E.Angle)*U;
        Line(E.Dest+Axis*3.,E.Dest+Axis*9.,Ice,.88f,1.25);
    }
    if(FMath::Abs(E.Angle)>.01 && Shift>0)
    {
        for(int I=-8;I<=8;++I)
        {
            const V Axis=V(0,-1).GetRotated(E.Angle+I*5.)*U;
            Line(E.Dest+Axis*24.,E.Dest+Axis*(I%3?27.:31.),Ice,Shift*(I==0?1:.6),I==0?2:1);
        }
    }
    Flush();
    if(Snap>0) Readout(E.Dest+V(36,-9)*U,FString::Printf(TEXT("%.0f°  锁定"),E.Angle),Ice);
}

bool ATransferHUD::PortalSelection(Poly& Proposal) const
{
    const auto& S=*Scene;
    const auto& Cam=S.Cam;
    const auto& E=S.Edit;
    if(!E.Valid() || !Portal || !S.Editing) return false;
    const FSurface Plane{Portal->GetActorLocation(),FVector::RightVector,-FVector::ForwardVector,
        AIntroPortal::HalfWidth,AIntroPortal::Ceiling};
    const Poly& Original=Portal->Points();
    const Poly Visible=Crop(Original,V(-AIntroPortal::HalfWidth,0),V(AIntroPortal::HalfWidth,AIntroPortal::Ceiling));
    for(V Q:Visible)
        if(Cam.Depth(Plane.World(Q))<=5 || !E.Contains(Cam.Project(Plane.World(Q)))) return false;
    for(V Q:Original)
    {
        const V Screen=E.Apply(Cam.Project(Plane.World(Q)));
        if(Plane.Distance(Cam,Screen)<=5) return false;
        Proposal.Add(Plane.Intersect(Cam,Screen));
    }
    return Proposal.Num()==3;
}

#if WITH_DEV_AUTOMATION_TESTS
// Offscreen smoke test: run at the front of the lesson with -TransferCheck.
void ATransferHUD::CheckSequence()
{
    ++TestFrame;
    auto& S=*Scene;
    auto Press=[&](FKey Key,EInputEvent Event=IE_Pressed){
        FInputKeyEventArgs Args;
        Args.Key=Key;Args.Event=Event;
        PlayerOwner->InputKey(Args);
    };
    if(TestFrame>=100 && TestFrame<120)
    {
        // Switch with the real player-controller dispatcher, then restore walking.
        if(TestFrame%2==0) Press(EKeys::Tab);
        else Press(EKeys::RightMouseButton);
        if(TestFrame==119)
        {
            ensureAlways(!S.Editing && !PlayerOwner->IsMoveInputIgnored() && !PlayerOwner->IsLookInputIgnored());
            UE_LOG(LogTemp,Display,TEXT("Transfer 10 cycles complete"));
        }
    }
    auto Shot=[](const TCHAR* File){FScreenshotRequest::RequestScreenshot(FString(File),false,false);};
    auto Select=[&](int Index)
    {
        const auto& M=S.Marks[Index];
        const auto& F=S.Faces[M.Face];
        V Centre=S.Cam.Project(F.World(M.Centre));
        V Radius(0,0);
        for(V P:M.Rim)
        {
            V D=S.Cam.Project(F.World(P))-Centre;
            Radius.X=FMath::Max(Radius.X,FMath::Abs(D.X));
            Radius.Y=FMath::Max(Radius.Y,FMath::Abs(D.Y));
        }
        S.Drawing=true;
        S.Anchor=Centre-Radius-V(6,6);
        Drag(Centre+Radius+V(6,6));
        S.Drawing=false;
        S.Anchor=V::ZeroVector;
        S.Moving=true;
        Drag(S.Cam.Project(S.Faces[0].World(V(56,115))));
        S.Moving=false;
    };
    switch(TestFrame)
    {
        case 6:
        {
            FTransferScene Probe;
            Probe.Cam={FVector(1798.9,0,121),FVector::ForwardVector,FVector::RightVector,FVector::UpVector,V(200,200),100};
            Probe.Faces.Add({{1898.9,-50,71},FVector::RightVector,-FVector::ForwardVector,100,100});
            const Poly Full=Box(V(50,50),V(150,150));
            const FProjectedHole A{0,V(60,100),Box(V(50,50),V(70,150))};
            const FProjectedHole B{1,V(70,100),Box(V(60,50),V(80,150))};
            const FProjectedHole Outside{2,V(49,100),Box(V(0,50),V(98,150))};
            const FProjectedHole Under{3,V(65,100),Box(V(50,50),V(79.99,150))};
            ensureAlways(Probe.CheckGlass(Full,{}).Touch && !Probe.CheckGlass(Full,{}).Passes());
            ensureAlways(!Probe.CheckGlass(Box(V(10,10),V(20,20)),{}).Touch);
            ensureAlways(!Probe.CheckGlass(Full,{A,A}).Passes());
            ensureAlways(!Probe.CheckGlass(Full,{Under}).Passes());
            const auto OffCenter=Probe.CheckGlass(Full,{Outside});
            ensureAlways(!OffCenter.Passes() && !OffCenter.CenterInside && OffCenter.Fraction>.30);
            ensureAlways(Probe.CheckGlass(Full,{Outside,A}).Passes());
            ensureAlways(Probe.CheckGlass(Full,{Under}).Fraction>.2998);
            const auto Boundary=Probe.CheckGlass(Full,{A,B});
            ensureAlways(Boundary.Passes() && FMath::IsNearlyEqual(Boundary.Fraction,.30,1.e-9));
            // A U-shaped clipped hole renders a fan across the notch.
            FProjectedHole Notch{0,V(70,140),{{60,60},{140,60},{140,140},{120,140},{120,80},{80,80},{80,140},{60,140}}};
            const auto Fan=Probe.CheckGlass(Full,{Notch});
            ensureAlways(Fan.Fraction>.4 && Fan.Fraction<=.64 && Fan.Passes());
            ensureAlways(FMath::IsNearlyEqual(Fan.Fraction,Probe.CheckGlass(Full,{Notch,Notch}).Fraction,1.e-8));
            UE_LOG(LogTemp,Display,TEXT("Transfer painted fan=%.6f"),Fan.Fraction);
            // A half-visible pane changes the denominator, not the required fraction.
            Probe.Cam.Size=V(100,200);
            Probe.Cam.Eye.Y=-50;
            const auto Partial=Probe.CheckGlass(Full,{A});
            ensureAlways(Partial.Passes() && FMath::IsNearlyEqual(Partial.Fraction,.4,1.e-9));
            Probe.Cam.Size=V(200,200);
            Probe.Cam.Eye.Y=0;
            UE_LOG(LogTemp,Display,TEXT("Transfer boundary: union=%.6f under=%.6f outside=%.6f"),Boundary.Fraction,
                Probe.CheckGlass(Full,{Under}).Fraction,Probe.CheckGlass(Full,{Outside}).Fraction);
            // Re-select an edge-clipped print after the previous edit put
            // its pivot beyond the viewport. Both surfaces use the same test.
            FTransferScene Edge;
            Edge.Cam=Probe.Cam; Edge.Cam.Eye.X=2000.;
            Edge.Faces.Add(Probe.Faces[0]);
            Edge.Faces.Add({{2100.,-200,-79},FVector::RightVector,-FVector::ForwardVector,400,400});
            for(bool Vent:{false,true})
            {
                FMark Mark{1,V(306,200),Box(V(277,160),V(335,240)),0,0,false,Vent};
                Edge.Edit={V(185,100),V(14,42),V(110,100)};
                ensureAlways(Edge.Selected(Mark,true));
                Edge.Edit.Half.X=9;
                ensureAlways(!Edge.Selected(Mark,true));
            }
            FEdit Check{V(40,40),V(10,10),V(220,90),1.3,35,true};
            ensureAlways(Check.Undo(Check.Apply(V(33,44))).Equals(V(33,44),.001));
            break;
        }
        case 12: Handle(EKeys::Tab,IE_Pressed); break;
        case 13:
            Select(4);
            S.Edit.Source=S.Edit.Dest=S.Cam.Project(S.Faces[1].World(S.Marks[4].Centre));
            S.Edit.Half*=.48;
            ensureAlways(S.PartialHole(false) && !Enclosed(S.Marks[4],S.Faces[1],S.Cam,S.Edit));
            break;
        case 18: Shot(TEXT("LabScan.png"));break;
        case 27: Shot(TEXT("LabPartial.png"));break;
        case 29:
            Select(4);
            Handle(EKeys::R,IE_Pressed);
            ensureAlways(!S.Edit.Valid());
            Handle(EKeys::RightMouseButton,IE_Pressed);
            ensureAlways(!S.Editing && S.Marks[4].Face==1 && S.Stamps.IsEmpty());
            break;
        case 35: Shot(TEXT("LabDecay.png"));break;
        case 45: Press(EKeys::Tab);break;
        case 49:
            Select(4);
            Press(EKeys::E); Press(EKeys::F);
            Handle(EKeys::MouseScrollUp,IE_Pressed);
            break;
        case 51:
        {
            const FEdit Before=S.Edit;
            Handle(EKeys::Q,IE_Pressed);
            ensureAlways(S.Edit.Angle==0);
            Press(EKeys::LeftControl);Press(EKeys::Z);Press(EKeys::LeftControl,IE_Released);
            ensureAlways(S.Edit.Angle==Before.Angle && S.Edit.Mirror);
            break;
        }
        case 53: Shot(TEXT("LabEdit.png"));break;
        case 57:
            Press(EKeys::MouseScrollDown);
            Press(EKeys::Tab);
            ensureAlways(Door->IsLocked() && S.Marks[4].Face==1 && S.Stamps.IsEmpty());
            break;
        case 65: Shot(TEXT("LabEarly.png"));break;
        case 70: Press(EKeys::Tab);break;
        case 73:
            // Texture without a hole may not remain on the glass.
            S.Edit={S.Cam.Size*.3,V(8,8),S.Cam.Project(S.Faces[0].World(V(56,115)))};
            Press(EKeys::Tab);
            ensureAlways(Door->IsLocked() && S.Stamps.IsEmpty());
            break;
        case 78: Press(EKeys::Tab);break;
        case 82:
            // Straddle the right jamb. Retain only the clipped plaster fragment.
            Select(5);
            S.Edit.Dest=S.Cam.Project(S.Faces[6].World(V(10,122)));
            S.Edit.Scale=4.;
            Press(EKeys::Tab);
            ensureAlways(Door->IsLocked() && S.Marks[5].Face==6 && S.Stamps.Num()>0);
            ensureAlways(!S.Stamps.ContainsByPredicate([](const FStamp& P){return P.Face==0;}));
            ensureAlways(!S.Marks.ContainsByPredicate([](const FMark& M){return M.Face==0;}));
            break;
        case 97: Shot(TEXT("LabClipped.png"));break;
        case 125: Press(EKeys::Tab);break;
        case 126:
        {
            const auto& M=S.Marks[5];
            const Poly VisiblePart=ScreenRim(M,S.Faces[M.Face],S.Cam);
            if(!ensureAlways(VisiblePart.Num()>=3)) break;
            V Lo=S.Cam.Size,Hi=V::ZeroVector;
            for(V Q:VisiblePart)
            {
                Lo.X=FMath::Min(Lo.X,Q.X);Lo.Y=FMath::Min(Lo.Y,Q.Y);
                Hi.X=FMath::Max(Hi.X,Q.X);Hi.Y=FMath::Max(Hi.Y,Q.Y);
            }
            Lo=V(FMath::FloorToDouble(Lo.X),FMath::FloorToDouble(Lo.Y));
            Hi=V(FMath::CeilToDouble(Hi.X),FMath::CeilToDouble(Hi.Y));
            S.Edit={(Hi+Lo)*.5,(Hi-Lo)*.5,(Hi+Lo)*.5+V(145,0)};
            ensureAlways(S.Selected(M,false));
            UE_LOG(LogTemp,Display,TEXT("Transfer edge reselected=%d visible=%d pixels=%.1fx%.1f"),S.Selected(M,false),S.Visible(M,false),Hi.X-Lo.X,Hi.Y-Lo.Y);
            break;
        }
        case 143: Shot(TEXT("LabReselected.png"));break;
        case 145: Press(EKeys::RightMouseButton);break;
        case 176:
            ensureAlways(Door->IsLocked() && S.Marks[4].Face==1 && S.Marks[5].Face==6);
            Shot(TEXT("LabPlaced.png"));break;
        case 177:
            // Approach the side wall so the transferred hole projects over
            // at least 30% of the glass at the current fine wheel increment.
            PlayerOwner->GetPawn()->SetActorLocation(FVector(1370,0,98.15));
            break;
        case 182: Handle(EKeys::Tab,IE_Pressed);break;
        case 186:
            Select(4);
            Press(EKeys::MouseScrollUp);
            Press(EKeys::MouseScrollUp);
            break;
        case 189: Shot(TEXT("LabScale.png")); break;
        case 192: Press(EKeys::Tab); break;
        case 204: Shot(TEXT("LabBreak.png"));break;
        case 205:
            S.PauseStamp=S.BrokenTime;
            Press(EKeys::Tab);
            ensureAlways(S.Editing && S.BrokenTime>0.f);
            break;
        case 211:
            ensureAlways(S.BrokenTime==S.PauseStamp);
            Press(EKeys::RightMouseButton);
            ensureAlways(!UGameplayStatics::IsGamePaused(this));
            break;
        case 250:
            ensureAlways(Door->IsShattered() && !S.Stamps.ContainsByPredicate([](const FStamp& P){return P.Face==0;}));
            Shot(TEXT("LabPass.png"));
            UE_LOG(LogTemp,Display,TEXT("Transfer test broken=%d editing=%d"),Door->IsShattered(),S.Editing);
            PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));
            break;
        case 440:
            // This check can run at different benchmark rates, including
            // before ten unpaused seconds have elapsed since frame 192.
            AdvanceTimers(Lifetime);
            ensureAlways(Door->IsShattered() && S.Stamps.IsEmpty());
            UE_LOG(LogTemp,Display,TEXT("Transfer final timer elapsed with door shattered"));
            break;
        case 395: UE_LOG(LogTemp,Display,TEXT("Transfer final position %s"),*PlayerOwner->GetPawn()->GetActorLocation().ToString());break;
    }
}
#endif

// Both panels are screen-space overlays. They never become Slate focus targets
// and are painted only after the image/selection pass.
void ATransferHUD::DrawGlasses()
{
    if(GuideAlpha<=0 && TrayAlpha<=0 && Portal && Scene->Entry.Seconds<=0) return;
    const auto& S=*Scene;
    const auto& E=S.Edit;
    const float U=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    const float Width=Canvas->SizeX/U, Height=Canvas->SizeY/U;
    const FLinearColor Blue(.055f,.83f,1.f),Dim(.49f,.76f,.84f),Bright(.86f,.97f,1.f);
    const FLinearColor Amber(1.f,.48f,.09f);
    float X=0,Y=0,Alpha=1;
    auto Tint=[&](FLinearColor C,float Opacity=1.f){C.A=Opacity*Alpha;return C;};
    auto Stroke=[&](float A,float B,float C,float D,float Opacity,float WidthPx=1.f)
    {
        DrawLine((X+A)*U,(Y+B)*U,(X+C)*U,(Y+D)*U,Tint(Blue,Opacity),FMath::Max(1.f,U*WidthPx));
    };
    auto Plate=[&](float Left,float Top,float W,float H)
    {
        const float R=Left+W,D=Top+H,K=FMath::Min(13.f,H*.27f);
        // Chamfer opposing corners. Keep the outer instruments off the sightline.
        const V Rim[]={{Left+K,Top},{R,Top},{R,D-K},{R-K,D},{Left,D},{Left,Top+K}};
        TArray<FCanvasUVTri> Fill;
        Fill.Reserve(4);
        for(int I=1;I<5;++I)
        {
            FCanvasUVTri Tri{};
            Tri.V0_Pos=(V(X,Y)+Rim[0])*U;
            Tri.V1_Pos=(V(X,Y)+Rim[I])*U;
            Tri.V2_Pos=(V(X,Y)+Rim[I+1])*U;
            Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Tint(FLinearColor(.002f,.016f,.031f),.81f);
            Fill.Add(Tri);
        }
        Canvas->K2_DrawTriangle(nullptr,Fill);
        Stroke(Left,Top+K,Left+K,Top,.94f,1.6f);
        Stroke(Left+K,Top,R,Top,.36f);
        Stroke(Left,Top+K,Left,D,.42f);
        Stroke(Left,D,R-K,D,.24f);
        Stroke(R-K,D,R,D-K,.95f,1.5f);
        Stroke(R,Top,R,D-K,.28f);
        Stroke(Left+K,Top,Left+K+29,Top,1.f,2);
        if(H>60)
        {
            for(int J=0;J<5;++J)
            {
                const float A=R-12-J*6;
                DrawLine((X+A)*U,(Y+Top+6)*U,(X+A-4)*U,(Y+Top+12)*U,
                    Tint(J<2?Amber:Blue,J<2?.96f:.44f),2*U);
            }
            Stroke(R-29,D,R-K,D,.9f,2);
        }
    };
    enum class EMouseHint { Left, Wheel, Right };
    // Draw at canvas resolution, with the same silhouette for the tray and inline hints.
    auto MouseHint=[&](V Center,float H,EMouseHint Part,float Opacity,bool Tray)
    {
        const double K=H/28.;
        const auto Cyan=Tint(Blue,Opacity),Hot=Tint(Amber,Opacity);
        auto Line=[&](V A,V B,FLinearColor C,double Thickness=1.45)
        {
            const V P=Center+A*K,Q=Center+B*K;
            DrawLine(P.X,P.Y,Q.X,Q.Y,C,FMath::Max(1.,Thickness*K));
        };
        for(int Side:{-1,1})
        {
            const bool Active=Part==(Side<0?EMouseHint::Left:EMouseHint::Right);
            auto P=[&](double A,double B){return V(A*Side,B);};
            // Fill the selected switch up to the wheel recess.
            if(Active)
            {
                for(int Row=0;Row<10;++Row)
                {
                    const double Edge=Row<4?4.5+Row*1.15:8.6;
                    Line(P(Row<2?1.:3.2,-12+Row),P(Edge,-12+Row),Hot,1.25);
                }
            }
            const V Cap[]={P(1,-13),P(5,-12.6),P(8,-10.5),P(9.5,-7.5),P(9.5,-2),P(3,-2)};
            for(int J=1;J<6;++J) Line(Cap[J-1],Cap[J],Active?Hot:Cyan);
            Line(P(1,-13),P(1,-10),Active?Hot:Cyan);
            const V Shell[]={P(0,.3),P(9.5,.3),P(9.5,6),P(8,10),P(5,12.5),P(0,13.5)};
            for(int J=1;J<6;++J) Line(Shell[J-1],Shell[J],Cyan);
            if(Tray && Active)
            {
                Line(P(17,-10),P(13,-6),Hot,2);
                Line(P(13,-6),P(17,-2),Hot,2);
            }
        }
        const bool Scroll=Part==EMouseHint::Wheel;
        Line(V(0,-10),V(0,-1.5),Scroll?Hot:Cyan,Scroll?4.5:2.4);
        if(Scroll)
        {
            for(int D:{-1,1})
            {
                const double T=D<0?-6:5;
                Line(V(13,T),V(16,T+D*3),Hot,1.8);
                Line(V(16,T+D*3),V(19,T),Hot,1.8);
            }
        }
    };
    auto Text=[&](float A,float B,const FString& Value,float Size,FLinearColor Color,float Opacity=.94f,int Tracking=0)
    {
        if(Value.IsEmpty()) return;
        FSlateFontInfo Font(GuideTypeface.Get(),FMath::Max(9.f,FMath::RoundToFloat((Size+(Size>=14?2.f:1.f))*U)),
            Size>=14 || Tracking>0 ? TEXT("Vector") : TEXT("Medium"));
        Font.LetterSpacing=Tracking;
        const V Pos(FMath::RoundToFloat((X+A)*U),FMath::RoundToFloat((Y+B)*U));
        FString Display=Value;
        // Decode only the next few glyphs, left to right, with a slight row delay.
        if(S.Editing && VisorTime<BootDuration)
        {
            const float Offset=FMath::Clamp((Y+B)/Height,0.f,1.f)*.165f+.06f*(X+A)/Width;
            const float Reveal=FMath::Clamp((VisorTime-Offset)/.22f,0.f,1.f);
            const int Count=FMath::FloorToInt(Reveal*Value.Len());
            const TCHAR* Symbols=TEXT("01ABCDEF3579#<>/");
            if(Reveal<1.f)
            {
                Display=Value.Left(Count);
                for(int I=Count;I<FMath::Min(Count+3,Value.Len());++I)
                    Display.AppendChar(Symbols[(I*7+int(VisorTime*55)+int(A))&15]);
                Opacity*=FMath::Min(1.f,Reveal*5);
                if(Opacity<.01f) return;
                Color=FLinearColor(.08f,.64f,1.f);
            }
        }
        V Cursor=Pos;
        auto Run=[&](const FString& Span)
        {
            if(Span.IsEmpty()) return;
            FCanvasTextItem Label(Cursor,FText::FromString(Span),Font,Tint(Color,Opacity));
            Label.EnableShadow(Tint(FLinearColor(.001f,.006f,.028f),.94f*Opacity),V(1,1));
            Canvas->DrawItem(Label);
            Cursor.X+=Label.DrawnSize.X;
        };
        // Do this after the visor reveal so icons follow the text animation.
        int32 Start=0;
        for(int32 I=0;I+1<Display.Len();++I)
        {
            EMouseHint Part;
            if(Display[I]==TEXT('左') && Display[I+1]==TEXT('键')) Part=EMouseHint::Left;
            else if(Display[I]==TEXT('右') && Display[I+1]==TEXT('键')) Part=EMouseHint::Right;
            else if(Display[I]==TEXT('滚') && Display[I+1]==TEXT('轮')) Part=EMouseHint::Wheel;
            else continue;
            Run(Display.Mid(Start,I-Start));
            MouseHint(Cursor+V(11,11)*U,21*U,Part,Opacity,false);
            Cursor.X+=(Part==EMouseHint::Wheel?29:22)*U;
            ++I;
            Start=I+1;
        }
        Run(Start?Display.Mid(Start):Display);
    };
    auto Ticks=[&](float A,float B,int Count,int Active)
    {
        for(int J=0;J<Count;++J)
        {
            float K=A+J*5;
            bool Major=J%5==0;
            float L=Major?4.f:1.5f;
            Stroke(K,B-L,K,B+L,J<=Active?(Major?.94f:.54f):.21f);
        }
    };
    float Remaining=S.Entry.Seconds;
    int TimerCount=0;
    auto Earliest=[&](float Time){
        if(Time<=0) return;
        ++TimerCount;
        if(!Remaining || Time<Remaining) Remaining=Time;
    };
    if(S.Dual) for(auto& Band:S.Dual->Bands) Earliest(Band.Time);
    if(S.Hall) for(auto& B:S.Hall->Blocks) Earliest(B.Timer.Seconds);
    for(const FClock& Timer:S.Timers) Earliest(Timer.Seconds);
    for(const auto& Stamp:S.Stamps) if(!Stamp.Attached) Earliest(Stamp.Clock.Seconds);
    if(GuideAlpha>0)
    {
        Alpha=GuideAlpha;
        X=68-(1-Alpha)*18;
        Y=Height*.45f-38;
        int Stage=1;
        FString Title,Line1,Line2;
        const double PlayerX=PlayerOwner->PlayerCameraManager->GetCameraLocation().X;
        const bool Rotation=Door && Door->IsShattered() && S.Plug.IsValid() && PlayerX>2850;
        if(S.Dual)
        {
            const auto& P=*S.Dual;
            Y=Height*.14f;
            Plate(-14,-10,407,98);
            Text(0,3,TEXT("P4"),13,Amber);
            Stroke(48,3,48,70,.75f);
            P.Status(Title,Line1,Line2,S.Editing);
            Text(61,-2,Title,15,Bright,.98f,45);
            Text(61,29,Line1,11,Bright);
            Text(61,55,Line2,11,Blue);
            if(S.Editing && P.Pick>=0 && !P.Ready)
            {
                DrawLine(P.Miss.X-6,P.Miss.Y,P.Miss.X+6,P.Miss.Y,Amber,2);
                DrawLine(P.Miss.X,P.Miss.Y-6,P.Miss.X,P.Miss.Y+6,Amber,2);
            }
            if(!S.Editing && P.Stage>0 && P.Stage<5 && P.Stage!=2)
            {
                // The ground beacon is also visible above the floor at a distance.
                const FVector Goal=P.Site()-FVector(0,0,133);
                const bool Near=(P.Eye()-P.Site()).Size()<65;
                if(!Near || (P.Aim()|P.Direction())<.996)
                {
                    FVector Target=Near?P.Eye()+P.Direction()*1000.:Goal;
                    V Screen;
                    if(PlayerOwner->ProjectWorldLocationToScreen(Target,Screen,true))
                    {
                        Screen.X=FMath::Clamp(Screen.X,25.*U,(Width-25.)*U);
                        Screen.Y=FMath::Clamp(Screen.Y,25.*U,(Height-46.)*U);
                        for(int I=0;I<4;++I)
                        {
                            V L=Screen+V(10,0).GetRotated(I*90.)*U,R=Screen+V(10,0).GetRotated((I+1)*90.)*U;
                            DrawLine(L.X,L.Y,R.X,R.Y,Blue,2*U);
                        }
                    }
                }
            }
            if(S.Hall->Companion && (P.Stage==1 || P.Stage==3))
            {
                X=Width-210;Y=Height*.22f;
                Plate(-8,-6,184,163);
                Text(4,3,P.Stage==1?TEXT("机器人   /   侧面"):TEXT("机器人   /   正面"),10,Blue);
                for(const auto& Band:P.Bands)
                {
                    for(int J=0;J<Band.Show.Num();J+=4)
                    {
                        auto Other=[&](int K){
                            FVector W=P.Point(Band.Show[J+K],Band.Key[J+K].X+Band.Preview);
                            V Q=P.Project(W,P.Stage==1);
                            Q.X=FMath::Clamp(Q.X,-371.,371.);Q.Y=FMath::Clamp(Q.Y,-288.,288.);
                            return (V(X+82,Y+87)+Q*.213)*U;
                        };
                        V L=Other(0),R=Other(1);
                        DrawLine(L.X,L.Y,R.X,R.Y,Band.Locked?Blue:Amber,1.3*U);
                    }
                }
            }
        }
        else if(S.Phase)
        {
            const auto& P=*S.Phase;
            Y=Height*.17f;
            Plate(-14,-10,410,100);
            Text(0,3,FString::Printf(TEXT("P%d"),P.Number),13,Amber);
            Stroke(48,3,48,70,.75f);
            Title=P.Number==1?TEXT("负空间拼图"):P.Number==2?TEXT("变换顺序"):TEXT("不可能的桥梁");
            bool Circuit=P.Number==2;
            Line1=Circuit?FString::Printf(TEXT("触点   %d / 3    每种变换限一次"),P.Match):
                P.Number==1?FString::Printf(TEXT("钥匙孔留白  %d%%    最低 %d%%"),P.Score,P.AperturePassPercent):
                P.Gap>P.ViewTolerance()?TEXT("低头寻找地面光标，观察接缝"):TEXT("视点已对齐，俯视断桥");
            Line2=S.Editing?TEXT("完整框选琥珀色部件"):TEXT("Tab   冻结视野，编辑琥珀色部件");
            if(P.Number==1 && P.Gap>P.ViewTolerance())
                Line2=S.Editing?TEXT("视角未对齐，右键取消后移动"):TEXT("低头寻找地面光标，观察接缝");
            if(S.Editing && P.Selected)
            {
                Line2=!P.Valid?TEXT("超出范围，调整位置"):P.Ready?TEXT("已接通   Tab 确认"):
                    Circuit?FString::Printf(TEXT("平移 %d/1    旋转 %d/1    镜像 %d/1"),int(E.Actions&1),int((E.Actions>>1)&1),int((E.Actions>>2)&1)):
                    P.Gap>P.ViewTolerance()?TEXT("视角未对齐，右键取消后移动"):TEXT("让部件与青色轮廓吻合");
            }
            if(!S.Editing && !P.Solved && P.Gap<=P.ViewTolerance())
            {
                const FVector Aim=PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector();
                if((Aim|P.N)<.998)
                {
                    const V Q=V(Width,Height)*.5;
                    const FVector Dir=P.N;
                    const FRotationMatrix ViewAxes(PlayerOwner->PlayerCameraManager->GetCameraRotation());
                    V Offset(Dir|ViewAxes.GetUnitAxis(EAxis::Y),-(Dir|ViewAxes.GetUnitAxis(EAxis::Z)));
                    Offset=Offset.GetSafeNormal()*FMath::Min(Height*.31,Offset.Size()*Width*.5/FMath::Max(.1,Aim|Dir));
                    const V A=(Q+Offset)*U;
                    DrawLine(A.X-5,A.Y,A.X+5,A.Y,Blue,1.5f);
                    DrawLine(A.X,A.Y-5,A.X,A.Y+5,Blue,1.5f);
                    Line2=TEXT("移动视角，将蓝色光标对准中心");
                }
            }
            if(!P.Hint.IsEmpty() && !S.Editing) Line2=P.Hint;
            if(P.Solved)
            {
                Line1=P.Complete?TEXT("桥梁已通过"):P.Number!=3?TEXT("出口已开启"):P.Progress<1?TEXT("桥面正在归位"):TEXT("桥面已锁定");
                Line2=P.Number!=3?TEXT("从左侧出口进入下一关"):P.Complete?TEXT("穿过光门进入双重投影"):TEXT("沿桥面前往对岸");
            }
            Text(61,-2,Title,15,Bright,.98f,45);
            Text(61,29,Line1,11,Bright);
            Text(61,55,Line2,11,Blue);
            if(S.Editing && !P.Ready && !P.Solved)
            {
                const V Q=S.Cam.Project(P.World(P.Error));
                DrawLine(Q.X-6,Q.Y,Q.X+6,Q.Y,Amber,1.5f);
                DrawLine(Q.X,Q.Y-6,Q.X,Q.Y+6,Amber,1.5f);
            }
        }
        else if(S.Hall)
        {
            auto& H=*S.Hall;
            if(H.Companion) Y=Height*.16f-38;
            Plate(-14,-10,410,100);
            Text(0,3,H.OnRoad()?TEXT("L1-5"):TEXT("L1-4"),10,Amber,.98f,15);
            Stroke(48,3,48,69,.7f);
            if(H.OnRoad())
            {
                Title=H.Broken?TEXT("防御通道"):TEXT("破门");
                Line1=H.Broken?TEXT("左转后面朝弹幕，按住左键举盾"):TEXT("靠近门扇，瞄准后按右键挥锤");
                if(PlayerOwner->GetPawn() && PlayerOwner->GetPawn()->GetActorLocation().Y<-707)
                    Line1=TEXT("已通过弹幕，走到尽头进入 P1");
            }
            else
            {
                if(!H.Companion && !S.Editing)
                {
                    V Marker;
                    if(PlayerOwner->ProjectWorldLocationToScreen(FVector(510,-680,312),Marker) &&
                        Marker.X>95*U && Marker.X<Canvas->SizeX-95*U && Marker.Y>60*U && Marker.Y<Canvas->SizeY-125*U)
                    {
                        float OldX=X,OldY=Y;
                        X=Marker.X/U-40;Y=Marker.Y/U-26;
                        Plate(-8,-3,96,25);
                        Text(0,0,TEXT("奖励观察台"),11,Bright);
                        Stroke(34,23,40,28,.95f);Stroke(40,28,46,23,.95f);
                        X=OldX;Y=OldY;
                    }
                }
                Title=FString::Printf(TEXT("盾 %d   锤 %d   伴随 %d"),int(H.Groups[0].Taken),int(H.Groups[1].Taken),int(H.Companion));
                if(H.Best>=0)
                {
                    auto& G=H.Groups[H.Best];
                    Line1=FString::Printf(TEXT("%s   %.0f%%   %s"),*G.Name,G.Score,H.Locked?TEXT("Tab 获取"):TEXT("接缝未合"));
                    if(!H.Locked && G.Gap>15 && !S.Editing)
                    {
                        V Q=G.BreakAt;
                        DrawLine(Q.X-5,Q.Y,Q.X+5,Q.Y,Blue,1.5f);
                        DrawLine(Q.X,Q.Y-5,Q.X,Q.Y+5,Blue,1.5f);
                    }
                }
                else Line1=H.Armed?TEXT("穿过大厅出口，前往破门区"):TEXT("移动视角，让碎片完整入镜");
                Line2=H.Armed?TEXT("出口已解锁"):TEXT("对齐按 Tab   /   高台可获取伴随机器人");
                if(S.Editing) Line2=TEXT("框全方块，滚轮缩放，Tab 确认");
                else if(PlayerOwner->GetPawn() && PlayerOwner->GetPawn()->GetActorLocation().Y<-530 && !H.Companion)
                    Line2=TEXT("缩放方块搭阶梯，跳上蓝色观察台");
            }
            if(H.Notice>0) Line2=H.Status;
            Text(62,0,Title,15,Bright);Text(62,31,Line1,12,Bright);Text(62,56,Line2,11,Blue);
        }
        else if(S.Reflection)
        {
            Plate(-14,-9,160,72);
            Text(0,3,TEXT("L1-3"),10,Amber,.97f,15);
            Text(0,27,TEXT("匹配"),11,Blue);
            Stroke(48,4,48,49,.75f);
            Text(62,6,FString::Printf(TEXT("%d / 3"),S.Reflection->Matches),20,Bright,.98f,65);
        }
        else if(Rotation)
        {
            if(auto* Slide=S.Slider.Get())
            {
                const bool Back=PlayerX>Slide->GetActorLocation().X;
                const bool Near=Slide->DistanceToFace(PlayerOwner->PlayerCameraManager->GetCameraLocation())<=200.;
                const bool Focus=!S.Editing && Slide->CanGrab(PlayerOwner.Get());
                const bool Pulling=Slide->Held();
                Stage=4;
                Title=Slide->IsBlocked()?TEXT("门扇已停止"):S.ExitOpen?TEXT("通道开启"):TEXT("格栅推拉门");
                Line1=S.Editing?TEXT("退出编辑后可操作门扇。"):
                    Slide->IsBlocked()?TEXT("请让开门口，再拖动格栅。"):
                    Pulling?TEXT("过半后松手，门会继续滑开。"):
                    Focus?TEXT("按住左键，左右拖动。"):
                    S.ExitOpen?TEXT("可穿过门洞，或拖动格栅关门。"):
                    TEXT("两米内瞄准格栅，左键拖动。");
                Line2=S.Editing?TEXT("右键  退出编辑"):
                    Pulling?FString::Printf(TEXT("开度  %.0f%%"),Slide->Fraction()*100.):
                    (Back!=(Slide->OpeningDirection()<0))?TEXT("向左拉开   向右关闭"):TEXT("向右拉开   向左关闭");
                if(!S.Editing && Near && !Pulling)
                {
                    const FLinearColor Dot=Focus?Blue:Bright;
                    const float R=Focus?3.f:1.7f;
                    DrawRect(Tint(FLinearColor::Black,.7f),(Width*.5-R-1)*U,(Height*.5-R-1)*U,(2*R+2)*U,(2*R+2)*U);
                    DrawRect(Tint(Dot,.95f),(Width*.5-R)*U,(Height*.5-R)*U,2*R*U,2*R*U);
                }
            }
            else
            {
                const FMark* M=S.Marks.FindByPredicate([](const FMark& Mark){return Mark.Slot;});
                const bool Selected=M && S.SlotSelected(*M);
                const bool Ready=Selected && S.CanInstall(*M);
                Stage=Ready?4:Selected?3:S.Editing?2:1;
                Title=Ready?TEXT("尺寸合适"):Selected?TEXT("调整格栅"):TEXT("排气口");
                Line1=Ready?TEXT("按 Tab 确认，格栅将贴地安装。"):
                    Selected?TEXT("在尽头墙上放大格栅，转为竖向。"):
                    S.Editing?TEXT("左键框住完整的百叶格栅。"):TEXT("将排气口改造成推拉门。");
                Line2=Ready?TEXT("安装后，拖动格栅开门。"):
                    S.ZoomMisses>=2?TEXT("Q / E　旋转选区"):
                    Selected?TEXT("建议尺寸   90 × 200 cm 或更大"):
                    S.Editing?TEXT("滚轮放大    Q / E 旋转"):TEXT("Tab   打开图像编辑");
                if(!S.Editing && S.MessageTime>0 && S.ZoomMisses<2) Line2=S.Message;
            }
        }
        else if(Portal)
        {
            Poly Proposal;
            const bool Selected=PortalSelection(Proposal);
            const Poly& P=Selected?Proposal:Portal->Points();
            double Left=0,Right=0;
            ACharacter* Ch=PlayerOwner->GetCharacter();
            const bool Passable=Ch && Portal->WalkRange(Ch->GetCapsuleComponent(),Left,Right,&P);
            const double Bottom=FMath::Min3(P[0].Y,P[1].Y,P[2].Y);
            const double Top=FMath::Max3(P[0].Y,P[1].Y,P[2].Y);
            const double Lateral=Ch?Ch->GetActorLocation().Y-Portal->GetActorLocation().Y:0;
            if(S.Editing && !Selected)
            {
                Stage=2; Title=TEXT("框选光口");
                Line1=TEXT("按住左键，框住三个顶点。");
                Line2=E.Valid()?TEXT("请把整个三角形框入选区。"):TEXT("框选后，向上滚动滚轮放大。");
            }
            else if(Passable)
            {
                Stage=4;Title=S.Editing?TEXT("确认入口"):TEXT("穿过光口");
                Line1=S.Editing?TEXT("光口已足够大，可以通过。"):
                    (Lateral<Left?TEXT("按 D 向右移动，对准入口。"):Lateral>Right?TEXT("按 A 向左移动，对准入口。"):TEXT("已对准光口。"));
                Line2=S.Editing?TEXT("按 Tab 确认，再走入光口。"):TEXT("按 W 穿过光口。");
            }
            else if(Selected || S.Entry.Seconds>0)
            {
                Stage=3;
                const bool High=Bottom>2.1 && Top-Bottom>215;
                Title=High?TEXT("下移光口"):TEXT("放大光口");
                Line1=High?TEXT("按住左键下移，让底边贴地。"):TEXT("滚轮向上，放大至 5 倍。");
                Line2=S.Editing?FString::Printf(TEXT("底部离地  %.0f cm    高度  %.0f cm"),FMath::Max(Bottom,0.),Top-Bottom):
                    TEXT("按 Tab 重新框选并调整。");
                if(!High && S.Entry.Scale*(Selected?E.Scale:1.)>=MaxZoom-1.e-6)
                {
                    Title=TEXT("调整光口");
                    Line1=TEXT("已达 5 倍，调整高度或旋转角度。");
                }
            }
            else
            {
                Title=TEXT("接近光口");
                Line1=TEXT("W A S D  移动     鼠标  转向");
                Line2=TEXT("Tab   进入图像编辑");
            }
            if(!S.Editing && S.MessageTime>0) Line2=S.Message;
        }
        else
        {
            Stage=Door->IsShattered()?4:E.Valid()&&S.Editing?3:S.Editing?2:1;
            Title=Stage==4?TEXT("通道已开启"):Stage==3?TEXT("覆盖玻璃"):Stage==2?TEXT("框选破洞"):TEXT("寻找破洞");
            Line1=Stage==4?TEXT("穿过门框，进入下一段甬道。"):Stage==1?TEXT("让破洞和玻璃门同时入镜。"):
                Stage==2?TEXT("左键拖动，完整框住墙上破洞。"):TEXT("滚轮放大，拖动洞心到玻璃上。");
            Line2=Stage==4?TEXT("W A S D  移动"):Stage==1?TEXT("Tab   进入图像编辑"):
                FString::Printf(TEXT("覆盖可见玻璃 %d%% 以上，Tab 确认。"),RequiredPercent);
            if(Stage==3 && !S.Drawing)
            {
                TArray<FProjectedHole> Preview;
                bool Over=false,TooWide=false;
                GatherTransfers(S,false,Preview,Over,TooWide);
                Poly Selection=Box(E.Source-E.Half,E.Source+E.Half);
                for(V& P:Selection) P=E.Apply(P);
                const auto Check=S.CheckGlass(Selection,Preview);
                if(Check.Touch)
                {
                    Title=Check.Passes()?TEXT("可击碎玻璃"):TEXT("覆盖玻璃");
                    Line1=FString::Printf(TEXT("覆盖 %.1f%%  /  %d%%"),FMath::FloorToDouble(Check.Fraction*1000.+1.e-7)/10.,RequiredPercent);
                    Line2=Check.Passes()?TEXT("按 Tab 确认碎门"):!Check.CenterInside?TEXT("将洞心移入可见玻璃"):TEXT("继续放大或调整位置");
                }
            }
            if(Stage!=4 && PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector().X<-.65 && S.Marks.ContainsByPredicate([](const FMark& M){return M.Black && M.Face==3;}))
            {
                Title=TEXT("黑色三角");
                Line1=TEXT("可以搬到玻璃上，与破洞合计。");
                Line2=TEXT("累计最多 5 倍，最长边 40 cm。");
            }
            if(!S.Editing && S.MessageTime>0) Line2=S.Message;
        }
        if(Door && S.PartialHole(Door->IsShattered()))
        {
            Stage=2;
            Title=TEXT("破洞未框全");
            Line1=TEXT("请框住破洞的完整边缘。");
            Line2=TEXT("未框全的洞保留原位。");
        }
        if(!S.Hall && !S.Reflection)
        {
            Plate(-14,-10,410,100);
            Text(0,1,Rotation?TEXT("格栅"):Portal?TEXT("光口"):TEXT("破洞"),10,Bright,.97f,65);
            Text(-2,21,FString::Printf(TEXT("0%d"),Stage),17,Amber,.98f);
            Text(0,55,TEXT("/ 04"),9,Blue,.96f,25);
            Stroke(48,3,48,73,.30f);
            for(int Row=0;Row<4;++Row)
                Stroke(48,3+18*Row,48,16+18*Row,Row==Stage-1?1.f:.46f,Row==Stage-1?2.f:1.f);
            Text(61,-2,Title,15,Bright,.98f,65);
            Text(61,30,Line1,12,Bright,.96f);
            Text(61,56,Line2,11,Blue,.99f);
        }
    }
    if(Remaining>0)
    {
        Alpha=1;
        X=Width-225;
        Y=49;
        Plate(-10,-5,214,36);
        Stroke(58,4,58,21,.58f);
        Ticks(0,13,11,FMath::CeilToInt(Remaining));
        Text(67,3,FString::Printf(TEXT("%s  %.1f s"),S.Editing?TEXT("暂停"):TimerCount>1?TEXT("最早复原"):TEXT("复原"),Remaining),11,Blue,.94f);
    }
    if(TrayAlpha<=0) return;
    Alpha=TrayAlpha;
    X=(Width-1130)*.5f;
    Y=Height-80+(1-Alpha)*16;
    const double BaseScale=E.Valid()?ScaleBase():1.;
    const double Scale=BaseScale*E.Scale;
    Plate(-16,-5,1162,72);
    Ticks(268,12,21,FMath::RoundToInt(Scale*4));
    Text(395,3,FString::Printf(TEXT("缩放  %.2f / 5    旋转  %.0f°    镜像  %s"),Scale,E.Angle,E.Mirror?TEXT("开"):TEXT("关")),10,Bright,.84f);
    Text(692,3,FString::Printf(TEXT("位移  %+.0f   %+.0f  px"),E.Dest.X-E.Source.X,E.Dest.Y-E.Source.Y),10,Dim,.85f);
    auto Key=[&](float Left,float Offset,const TCHAR* Label,const TCHAR* Action)
    {
        if(Left>0) Stroke(Left-22,39,Left-22,54,.55f);
        DrawRect(Tint(Blue,.14f),(X+Left-5)*U,(Y+34)*U,(Offset-3)*U,25*U);
        Stroke(Left-5,59,Left+Offset-8,59,.76f);
        Text(Left,36,Label,11,Blue,1.f,22);
        Text(Left+Offset,36,Action,11,Bright,.83f);
    };
    auto MouseKey=[&](float Left,EMouseHint Part,const TCHAR* Action)
    {
        if(Left>0) Stroke(Left-22,39,Left-22,54,.55f);
        MouseHint(V(X+Left+15,Y+46)*U,31*U,Part,1.f,true);
        Text(Left+46,36,Action,11,Bright,.94f);
    };
    MouseKey(0,EMouseHint::Left,TEXT("框选 / 拖动"));
    if(S.Dual || (S.Phase && S.Phase->Number==2)) Text(186,36,TEXT("缩放锁定"),11,Dim);
    else MouseKey(186,EMouseHint::Wheel,TEXT("缩放"));
    if(S.Dual && S.Dual->Stage==3) Text(325,36,TEXT("左右拖动  /  深度"),11,Blue);
    else
    {
        Key(325,40,TEXT("Q E"),TEXT("旋转"));
        Key(447,26,TEXT("F"),TEXT("镜像"));
    }
    Key(559,78,TEXT("CTRL+Z"),TEXT("撤销"));
    Key(722,28,TEXT("R"),TEXT("复位"));
    MouseKey(841,EMouseHint::Right,TEXT("取消"));
    Key(990,51,TEXT("TAB"),TEXT("确认退出"));
}

#if WITH_DEV_AUTOMATION_TESTS
void ATransferHUD::CheckIntro()
{
    ++TestFrame;
    auto Shot=[](const TCHAR* File){FScreenshotRequest::RequestScreenshot(FString(File),false,false);};
    auto& S=*Scene;
    auto* Ch=PlayerOwner->GetCharacter();
    if(!Ch) return;
    auto Key=[&](FKey Code){FInputKeyEventArgs Args; Args.Key=Code; Args.Event=IE_Pressed; PlayerOwner->InputKey(Args);};
    auto Select=[&](){
        const FVector Wall=Portal->GetActorLocation();
        const V C=S.Cam.Project(Wall+FVector(0,0,160));
        V Radius(0,0);
        for(V P:Portal->Points())
        {
            V D=S.Cam.Project(Wall+FVector(0,P.X,P.Y))-C;
            Radius.X=FMath::Max(Radius.X,FMath::Abs(D.X));
            Radius.Y=FMath::Max(Radius.Y,FMath::Abs(D.Y));
        }
        S.Drawing=true;S.Anchor=C-Radius-V(5,5);Drag(C+Radius+V(5,5));S.Drawing=false;
        Poly Candidate;
        ensureAlways(PortalSelection(Candidate));
    };
    double L=0,R=0;
    auto Fits=[&](){return Portal->WalkRange(Ch->GetCapsuleComponent(),L,R);};
    switch(TestFrame)
    {
        case 24:
            ensureAlways(!Fits() && GuideAlpha==0);
            Shot(TEXT("IntroStart.png")); break;
        case 30: PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
        case 52: PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));break;
        case 76:
            UE_LOG(LogTemp,Display,TEXT("Intro approach %s guide=%.2f"),*Ch->GetActorLocation().ToString(),GuideAlpha);
            ensureAlways(GuideAlpha>.95f && S.Entry.Seconds==0);Shot(TEXT("IntroGuide.png"));break;
        case 83: Key(EKeys::Tab);ensureAlways(UGameplayStatics::IsGamePaused(this));break;
        case 85: S.PauseStamp=GetWorld()->GetTimeSeconds();break;
        case 89:
            ensureAlways(S.PauseStamp==GetWorld()->GetTimeSeconds() && VisorTime>0.f && VisorTime<BootDuration);
            UE_LOG(LogTemp,Display,TEXT("Visor pause world=%.4f HUD=%.4f"),GetWorld()->GetTimeSeconds()-S.PauseStamp,VisorTime);
            Shot(TEXT("IntroActivation.png"));break;
        case 92: Select();Key(EKeys::E);Key(EKeys::F);Key(EKeys::MouseScrollUp);break;
        case 95: Key(EKeys::RightMouseButton);ensureAlways(!S.Editing && !Fits() && !UGameplayStatics::IsGamePaused(this));break;
        case 98:
            ensureAlways(GetWorld()->GetTimeSeconds()>S.PauseStamp);
            Key(EKeys::Tab);
            ensureAlways(VisorTime==0 && S.Editing);
            break;
        case 102:
            ensureAlways(VisorTime<BootDuration && S.Editing);
            Select();
            for(int I=0;I<22;++I) Key(EKeys::MouseScrollUp);
            break;
        case 106: Shot(TEXT("IntroDecode.png"));break;
        case 115:
            ensureAlways(UGameplayStatics::IsGamePaused(this) && VisorTime>=BootDuration);
            Shot(TEXT("IntroZoom.png"));break;
        case 120:
            Key(EKeys::Tab);
            ensureAlways(!Fits() && FMath::IsNearlyEqual(S.Entry.Scale,MaxZoom));
            UE_LOG(LogTemp,Display,TEXT("Intro high aperture fits=%d"),Fits());
            break;
        case 130: Key(EKeys::Tab);break;
        case 135:
            Select();
            S.Moving=true; S.Anchor=V::ZeroVector;
            Drag(S.Cam.Project(Portal->GetActorLocation()+FVector(0,0,87)));
            S.Moving=false;
            break;
        case 146: Shot(TEXT("IntroAligned.png"));break;
        case 155:
            Key(EKeys::Tab);
            ensureAlways(Fits());
            UE_LOG(LogTemp,Display,TEXT("Intro aligned fits=%d"),Fits());
            break;
        case 170: Shot(TEXT("IntroWalk.png"));break;
        case 180: PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
        case 240:
            UE_LOG(LogTemp,Error,TEXT("Intro crossing timed out at %s"),*Ch->GetActorLocation().ToString());
            break;
    }
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
void ATransferHUD::CheckLimits()
{
    auto& S=*Scene;
    ++TestFrame;
    auto Press=[&](FKey K){Handle(K,IE_Pressed);};
    if(Portal)
    {
        if(TestFrame==15)
        {
            Enter();
            S.Edit={S.Cam.Size*.5,V(50,50),S.Cam.Size*.5};
            for(int I=0;I<24;++I) Press(EKeys::MouseScrollUp);
            ExitEdit(true);
            ensureAlways(S.Entry.Scale==MaxZoom && S.Entry.Seconds==Lifetime);
        }
        if(TestFrame==45)
        {
            Enter();
            S.Edit={S.Cam.Size*.5,V(180,180),S.Cam.Size*.5+V(3,0)};
            Press(EKeys::MouseScrollUp);
            ensureAlways(S.Edit.Scale==1.);
            const float T=S.Entry.Seconds;
            AdvanceTimers(20);
            ensureAlways(S.Entry.Seconds==T);
            ExitEdit(true);
            ensureAlways(S.Entry.Seconds==Lifetime);
        }
        if(TestFrame==351)
        {
            ensureAlways(S.Entry.Seconds==0 && S.Entry.Scale==1 && FMath::IsNearlyEqual((Portal->Points()[1]-Portal->Points()[2]).Size(),60.));
            UE_LOG(LogTemp,Display,TEXT("Limits white reset after ten seconds"));
        }
        return;
    }
    auto Black=[&]()->FMark*{return S.Marks.FindByPredicate([](const FMark& M){return M.Black;});};
    if(TestFrame==12) PlayerOwner->SetControlRotation(FRotator(0,180,0));
    if(TestFrame==35) FScreenshotRequest::RequestScreenshot(TEXT("LabReturn.png"),false,false);
    if(TestFrame==40 || TestFrame==90)
    {
        Enter();
        const V C=S.Cam.Project(S.Faces[3].World(Black()->Centre));
        S.Edit={C,TestFrame==40?V(26,26):V(99,99),C+V(52,0)};
        for(int I=0;I<24;++I) Press(EKeys::MouseScrollUp);
        ensureAlways(S.Edit.Scale==(TestFrame==40?5.:1.));
    }
    if(TestFrame==52) FScreenshotRequest::RequestScreenshot(TEXT("LabBlackEdit.png"),false,false);
    if(TestFrame==60 || TestFrame==105)
    {
        ExitEdit(true);
        auto T=S.Timers[Black()->Origin];
        ensureAlways(T.Scale==MaxZoom && T.Seconds==Lifetime && S.Stamps.Num()>0);
        ensureAlways(FMath::IsNearlyEqual((Black()->Rim[1]-Black()->Rim[2]).Size(),25.,.01));
    }
    if(TestFrame==82) FScreenshotRequest::RequestScreenshot(TEXT("LabBlack.png"),false,false);
    if(TestFrame==120)
    {
        Enter();
        S.Edit={V(255,320),V(18,18),V(320,330),5.};
        ExitEdit(true);
        ensureAlways(S.Stamps.Num()==2);
        FProjectedHole Huge{0,S.Cam.Size*.5,Box(S.Cam.Size*.5-V(240,240),S.Cam.Size*.5+V(240,240))};
        ensureAlways(!WithinBlackLimit(S,Huge,false));
    }
    if(TestFrame==430)
    {
        ensureAlways(S.Stamps.IsEmpty() && Black()->PrintId==0 && Black()->Centre==V(149.35,160));
        UE_LOG(LogTemp,Display,TEXT("Limits black and wall reset after ten seconds"));
        // Bring a second mark next to an already magnified black triangle.
        // Only the second mark can take another 2x zoom.
        FMark& Other=S.Marks[0];
        const int OtherId=Other.Origin;
        const V P(161,160);
        Other.Face=3;Other.Centre=P;Other.Rim=Box(P-V(3,3),P+V(3,3));
        S.Timers[Black()->Origin]={5.,4.f};
        Enter();
        const V Screen=S.Cam.Project(S.Faces[3].World(V(154,160)));
        S.Edit={Screen,V(94,70),Screen+V(120,15),2.};
        ExitEdit(true);
        ensureAlways(Black()->PrintId==0 && S.Timers[Black()->Origin].Seconds==4.f);
        ensureAlways(S.Timers[OtherId].Scale==2 && S.Timers[OtherId].Seconds==Lifetime);
        AdvanceTimers(5);
        ensureAlways(S.Timers[OtherId].Seconds==5 && S.Timers[Black()->Origin].Seconds==0);
        AdvanceTimers(5);
        ensureAlways(S.Stamps.IsEmpty());
        UE_LOG(LogTemp,Display,TEXT("Limits mixed selection and independent timers checked"));
        auto WallEdit=[&](V Source,V Half,V Dest,double Zoom)
        {
            Enter();
            S.Edit={Source,Half,Dest,Zoom};
            ExitEdit(true);
        };
        WallEdit(V(190,330),V(10,10),V(325,320),5.);
        WallEdit(V(480,405),V(10,10),V(478,320),1.);
        ensureAlways(S.Stamps.Num()==2);
        WallEdit(V(400,320),V(150,80),V(700,320),2.);
        ensureAlways(S.Stamps.Num()==2 && S.Stamps[0].Clock.Scale==5. && S.Stamps[1].Clock.Scale==2.);
        AdvanceTimers(11);
        ensureAlways(S.Stamps.IsEmpty());
        UE_LOG(LogTemp,Display,TEXT("Limits mixed wall zoom checked"));
    }
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
void ATransferHUD::CheckReflection()
{
    ++TestFrame;
    auto& S=*Scene;
    auto& P=*S.Reflection;
    auto* Ch=PlayerOwner->GetCharacter();
    auto Key=[&](FKey Code){FInputKeyEventArgs Args; Args.Key=Code; Args.Event=IE_Pressed; PlayerOwner->InputKey(Args);};
    auto Shot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FString(Name),false,false);};
    auto Select=[&](){
        Key(EKeys::Tab);
        V Min(DBL_MAX,DBL_MAX),Max(-DBL_MAX,-DBL_MAX);
        for(int I=0;I<4;++I)
        {
            V Q=S.Cam.Project(FVector(P.WallX,P.Pose[I].X,P.Pose[I].Y));
            Min.X=FMath::Min(Min.X,Q.X);Min.Y=FMath::Min(Min.Y,Q.Y);
            Max.X=FMath::Max(Max.X,Q.X);Max.Y=FMath::Max(Max.Y,Q.Y);
        }
        S.Drawing=true;S.Anchor=Min-V(4,4);Drag(Max+V(4,4));S.Drawing=false;
    };
    auto Move=[&](){
        S.Moving=true;S.Anchor=V::ZeroVector;
        Drag(S.Cam.Project(FVector(P.WallX,115,150)));
        S.Moving=false;
    };
    switch(TestFrame)
    {
        case 2: PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));break;
        case 35:
        {
            ensureAlways(P.Matches==0 && !P.Solved);
            Poly Boundary=P.Goal;Boundary[4].X+=5.;
            ensureAlways(P.Score(Boundary,P.Goal)==3);
            Boundary[4].X+=.001;
            ensureAlways(P.Score(Boundary,P.Goal)==2);
            Shot(TEXT("ReflectionStart.png"));break;
        }
        case 36:
            Select();Key(EKeys::F);Move();S.Edit.Half*=.65;
            Key(EKeys::Tab);
            ensureAlways(P.Pose==P.Initial && !P.Solved && S.Entry.Seconds==0);
            break;
        case 37:
            Select();S.Edit.Dest=S.Cam.Project(FVector(P.WallX,280,150));Key(EKeys::Tab);
            ensureAlways(P.Pose==P.Initial && !P.Solved);
            break;
        case 38:
            Select();Key(EKeys::F);Move();break;
        case 39:
            ensureAlways(P.Matches==3 && !P.Solved);
            Key(EKeys::RightMouseButton);
            ensureAlways(P.Matches==0 && !P.Solved && P.Pose==P.Initial);
            break;
        case 40:
            Select();
            for(int I=0;I<17;++I) Key(EKeys::E);
            Move();break;
        case 60: ensureAlways(P.Matches==2 && !P.Solved);Shot(TEXT("ReflectionTwo.png"));break;
        case 65:
            Key(EKeys::Tab);
            ensureAlways(P.Matches==2 && !P.Solved && S.Entry.Seconds==Lifetime);
            UE_LOG(LogTemp,Display,TEXT("Reflection rotated matches=%d"),P.Matches);
            AdvanceTimers(9.99f);ensureAlways(P.Matches==2);
            AdvanceTimers(.02f);ensureAlways(P.Matches==0 && P.Pose==P.Initial);break;
        case 75: Select();Key(EKeys::F);Move();break;
        case 95: ensureAlways(P.Matches==3 && !P.Solved && P.Rise==0);Shot(TEXT("ReflectionFull.png"));break;
        case 100:
            Key(EKeys::Tab);
            ensureAlways(P.Solved && S.Entry.Seconds==0);
            UE_LOG(LogTemp,Display,TEXT("Reflection committed matches=%d"),P.Matches);
            break;
        case 150:
            AdvanceTimers(15);
            Select();Key(EKeys::F);Key(EKeys::Tab);
            ensureAlways(P.Solved && P.Matches==3 && P.Rise==236.);
            Shot(TEXT("ReflectionLocked.png"));
            break;
        case 152:
            ensureAlways(P.Rise==236.);
            Ch->SetActorLocation(FVector(400,0,98.15));
            PlayerOwner->SetControlRotation(FRotator(0,90,0));break;
        case 164: Shot(TEXT("ReflectionOpen.png"));break;
        case 170: PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
        case 245:
            PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
            UE_LOG(LogTemp,Display,TEXT("Reflection walked Y=%.2f"),Ch->GetActorLocation().Y);
            ensureAlwaysMsgf(false,TEXT("Hall travel failed"));
            break;
    }
}

void ATransferHUD::CheckRotation()
{
    // Follow the normal glass-door regression through the exit from section one.
    if(TestFrame<440){CheckSequence();return;}
    ++TestFrame;
    auto& S=*Scene;
    auto Shot=[](const TCHAR* File){FScreenshotRequest::RequestScreenshot(FString(File),false,false);};
    auto Press=[&](FKey Key){
        FInputKeyEventArgs Args; Args.Key=Key; Args.Event=IE_Pressed;
        PlayerOwner->InputKey(Args);
    };
    const auto& Wall=S.Faces[S.ExitFace];
    auto Slot=[&](){return S.Marks.FindByPredicate([](const FMark& M){return M.Slot;});};
    auto Select=[&](){
        Press(EKeys::Tab);
        auto* M=Slot();
        if(!ensureAlways(M && S.Editing)) return;
        V C=S.Cam.Project(Wall.World(M->Centre)),Radius(0,0);
        for(V P:M->Rim)
        {
            const V D=S.Cam.Project(Wall.World(P))-C;
            Radius.X=FMath::Max(Radius.X,FMath::Abs(D.X));
            Radius.Y=FMath::Max(Radius.Y,FMath::Abs(D.Y));
        }
        S.Drawing=true;S.Anchor=C-Radius-V(5,5);Drag(C+Radius+V(5,5));S.Drawing=false;
        ensureAlways(S.SlotSelected(*M));
    };
    auto* Slide=S.Slider.Get();
    APawn* Pawn=PlayerOwner->GetPawn();
    if(TestFrame>585 && !Slide) return;
    auto Place=[&](double X){
        Pawn->SetActorLocation(FVector(X,0,98.15),false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto AimPanel=[&](){
        if(Slide) PlayerOwner->SetControlRotation((Slide->FaceCenter(Pawn->GetActorLocation().X>3909.7)-Pawn->GetActorLocation()-FVector(0,0,62)).Rotation());
    };
    auto Mouse=[&](float DX){
        FInputKeyEventArgs A; A.Key=EKeys::MouseX;A.Event=IE_Axis;A.AmountDepressed=DX*Slide->OpeningDirection();
        PlayerOwner->InputKey(A);
    };
    auto Up=[&](){
        FInputKeyEventArgs A; A.Key=EKeys::LeftMouseButton;A.Event=IE_Released;
        PlayerOwner->InputKey(A);
    };
    switch(TestFrame)
    {
        case 441:
        {
            const double X=PlayerOwner->GetPawn()->GetActorLocation().X;
            ensureAlways(S.Plug.IsValid() && X>3864 && X<3867 && !S.ExitOpen);
            UE_LOG(LogTemp,Display,TEXT("RotateCheck blocked %.2f"),X);
            PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
            PlayerOwner->ConsoleCommand(TEXT("Input.+key S"));
            for(double Target:{90.,180.,270.,-90.,-180.,-270.})
            {
                ensureAlways(TurnStep(Target-10.,1)==Target && TurnStep(Target+10.,-1)==Target);
                ensureAlways(TurnStep(Target,1)==Target+5. && TurnStep(Target,-1)==Target-5.);
            }
            ensureAlways(S.Facing.IsValid());
            break;
        }
        case 470: PlayerOwner->ConsoleCommand(TEXT("Input.-key S")); break;
        case 496: Shot(TEXT("VentStart.png")); break;
        case 500: Select(); Press(EKeys::MouseScrollUp); Press(EKeys::Tab); break;
        case 510:
            ensureAlways(!S.ExitOpen && S.ZoomMisses==1);
            Select();Press(EKeys::MouseScrollDown);Press(EKeys::Tab);break;
        case 526:
            ensureAlways(!S.ExitOpen && S.ZoomMisses==2);
            Shot(TEXT("VentHint.png"));break;
        case 527:
            AdvanceTimers(11);
            Select();
            for(int I=0;I<17;++I) Press(EKeys::E);
            for(int I=0;I<4;++I) Press(EKeys::MouseScrollUp);
            S.Edit.Dest=S.Cam.Project(FVector(S.Cam.Eye.X+300,149.35,150));
            ensureAlways(Slot() && !S.CanInstall(*Slot()) && S.Target(S.Edit.Dest,true)==2);
            Press(EKeys::Tab);
            ensureAlways(Slot() && Slot()->Face==2 && !S.Slider.IsValid());
            AdvanceTimers(9);
            ensureAlways(Slot() && Slot()->Face==2);
            break;
        case 530:
            AdvanceTimers(2);
            ensureAlways(Slot() && Slot()->Face==S.ExitFace && S.VentAngle==0.);
            UE_LOG(LogTemp,Display,TEXT("RotateCheck side wall temporary vent restored"));
            ensureAlways(Slot() && !Slot()->PrintId && S.Stamps.IsEmpty());
            Select();
            for(int I=0;I<17;++I) Press(EKeys::E);
            ensureAlways(S.Edit.Angle==90.);
            Press(EKeys::Tab);break;
        case 535:
            ensureAlways(!S.Slider.IsValid() && S.VentAngle==90.);
            Select();
            for(int I=0;I<3;++I) Press(EKeys::MouseScrollUp);
            ensureAlways(Slot() && !S.CanInstall(*Slot()));
            Press(EKeys::MouseScrollUp);
            ensureAlways(Slot() && S.CanInstall(*Slot()));
            if(FParse::Param(FCommandLine::Get(),TEXT("SplitTurn"))) break;
            Press(EKeys::RightMouseButton);
            AdvanceTimers(11);
            ensureAlways(!S.Slider.IsValid() && !S.Editing && S.VentAngle==0.);
            break;
        case 540:
            if(!S.Editing)
            {
                Select();
                for(int I=0;I<4;++I) Press(EKeys::MouseScrollUp);
                ensureAlways(Slot() && !S.CanInstall(*Slot()));
                for(int I=0;I<17;++I) Press(EKeys::Q);
                ensureAlways(Slot() && S.CanInstall(*Slot()));
            }
            break;
        case 548:
            if(FParse::Param(FCommandLine::Get(),TEXT("WideVent")))
            {
                for(int I=0;I<8;++I) Press(EKeys::MouseScrollUp);
                S.Edit.Dest+=S.Cam.Project(Wall.World(V(S.CentreY+25,250)))-S.Cam.Project(Wall.World(V(S.CentreY,250)));
                FTransferScene::FFit Fit;
                ensureAlways(Slot() && S.CanInstall(*Slot(),&Fit) && Fit.Size.X>160. && Fit.Size.Y>350. && FMath::Abs(Fit.Y-25.)<.01);
            }
            break;
        case 556: Shot(TEXT("VentReady.png"));break;
        case 560: Press(EKeys::Tab);break;
        case 582:
            ensureAlways(S.Stamps.ContainsByPredicate([&](const FStamp& P){return P.Face==S.ExitFace && !P.Attached && P.Clock.Seconds>8;}));
            Shot(TEXT("VentInstalled.png"));break;
        case 585:
            if(!S.Stamps.IsEmpty())
            {
                AdvanceTimers(S.Stamps.Last().Clock.Seconds-.02f);
                ensureAlways(!S.Stamps.IsEmpty() && S.Slider.IsValid());
                AdvanceTimers(.03f);
            }
            ensureAlways(S.Stamps.IsEmpty());
            UE_LOG(LogTemp,Display,TEXT("RotateCheck wall expired=%d slider retained=%d"),S.Stamps.IsEmpty(),S.Slider.IsValid());
            ensureAlways(!S.ExitOpen && S.Slider.IsValid() && !Slot() && S.Plug.IsValid() && !S.Plug->GetActorEnableCollision());
            if(FParse::Param(FCommandLine::Get(),TEXT("WideVent")) && S.Slider.IsValid())
                ensureAlways(S.Slider->OpeningDirection()==-1 && S.ExitMax.Y==300. && S.ExitMax.X-S.ExitMin.X>160.);
            Shot(TEXT("VentDoor.png"));
            AimPanel();
            break;
        case 590:
            Press(EKeys::LeftMouseButton);
            ensureAlways(!Slide->Held());
            PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
            PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
        case 632:
            PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
            ensureAlways(FMath::Abs(Pawn->GetActorLocation().X-3865.)<2.);
            Place(3775.);PlayerOwner->SetControlRotation(FRotator(0,62,0));break;
        case 636:
            Press(EKeys::LeftMouseButton);
            ensureAlways(!Slide->Held());
            AimPanel();break;
        case 638:
            // Top right portion of the grille, well away from the former bar.
            PlayerOwner->SetControlRotation((Slide->FaceCenter(false)+FVector(0,40,78)-Pawn->GetActorLocation()-FVector(0,0,62)).Rotation());
            break;
        case 641:
            Press(EKeys::LeftMouseButton);
            ensureAlways(Slide->Held());
            Up();
            AimPanel();break;
        case 645:
            ensureAlways(Slide->CanGrab(PlayerOwner.Get()));
            Shot(TEXT("VentPanel.png"));break;
        case 650:
            Press(EKeys::LeftMouseButton);
            ensureAlways(Slide->Held() && PlayerOwner->IsLookInputIgnored());
            Mouse(110);break;
        case 662:
            ensureAlways(Slide->Fraction()>.14 && Slide->Fraction()<.18);
            Up();break;
        case 678:
            ensureAlways(Slide->Fraction()==0 && !PlayerOwner->IsLookInputIgnored());
            Press(EKeys::LeftMouseButton);Mouse(520);break;
        case 708:
            ensureAlways(FMath::IsNearlyEqual(Slide->Fraction(),.4,.01));
            Shot(TEXT("SlowDrag.png"));break;
        case 720: Up();break;
        case 752: ensureAlways(!Slide->FullyOpen());break;
        case 754:
            ensureAlways(S.ExitOpen);
            UE_LOG(LogTemp,Display,TEXT("Slow door fully open at 2.5 seconds"));
            PlayerOwner->SetControlRotation(FRotator::ZeroRotator);break;
        case 758: Shot(TEXT("WhitePassage.png"));break;
        case 759: AimPanel();break;
        case 764:
            Press(EKeys::LeftMouseButton);ensureAlways(Slide->Held());Mouse(-520);break;
        case 806: Up();break;
        case 842:
            ensureAlways(Slide->Fraction()==0);
            AimPanel();break;
        case 846:
            Press(EKeys::LeftMouseButton);Mouse(520);break;
        case 890: Up();break;
        case 925: ensureAlways(Slide->FullyOpen());AimPanel();break;
        case 929:
            Press(EKeys::LeftMouseButton);ensureAlways(Slide->Held());
            Place(3909.7);Mouse(-550);break;
        case 980:
            ensureAlways(Slide->IsBlocked() && Slide->Fraction()>0. && Slide->Fraction()<1.);
            UE_LOG(LogTemp,Display,TEXT("Slow safety stop %.3f"),Slide->Fraction());
            Up();Place(3775.);AimPanel();break;
        case 986:
            Press(EKeys::LeftMouseButton);Mouse(520);break;
        case 1040:
            Up();PlayerOwner->SetControlRotation(FRotator::ZeroRotator);break;
        case 1050: PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
        case 1110: ensureAlwaysMsgf(S.Travelling,TEXT("Player did not reach Circuit"));break;
    }
}
#endif
