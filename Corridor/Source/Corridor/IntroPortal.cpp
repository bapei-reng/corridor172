#include "IntroPortal.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace IntroGeometry
{
using Point=FVector2D;
using Loop=TArray<Point>;
static Point Inward(const Loop& P,int I)
{
    Point D=P[(I+1)%3]-P[I];
    Point N=Point(-D.Y,D.X).GetSafeNormal();
    return ((P[(I+2)%3]-P[I])|N)<0?-N:N;
}
static Loop Rectangle()
{
    const double W=AIntroPortal::HalfWidth,H=AIntroPortal::Ceiling;
    return {{-W,0},{W,0},{W,H},{-W,H}};
}
static Loop Cut(const Loop& P,Point A,Point N)
{
    Loop Out;
    if(P.IsEmpty()) return Out;
    Point From=P.Last();
    double D=(From-A)|N;
    for(Point To:P)
    {
        const double E=(To-A)|N;
        if((D<0)!=(E<0)) Out.Add(From+(To-From)*(D/(D-E)));
        if(E>=0) Out.Add(To);
        From=To;
        D=E;
    }
    return Out;
}
}
using namespace IntroGeometry;
AIntroPortal::AIntroPortal()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    Surface=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Aperture"));
    SetRootComponent(Surface);
    Surface->bUseComplexAsSimpleCollision=false;
    Surface->bUseAsyncCooking=false;
    Surface->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Surface->CanCharacterStepUpOn=ECB_No;
    Surface->SetCastShadow(false);
    Spill=CreateDefaultSubobject<UPointLightComponent>(TEXT("ApertureSpill"));
    Spill->SetupAttachment(Surface);
    Spill->SetMobility(EComponentMobility::Movable);
    Spill->SetCastShadows(false);
    Spill->SetLightColor(FLinearColor(.74f,.87f,1.f));
    Spill->bUseInverseSquaredFalloff=false;
    Spill->LightFalloffExponent=5.f;
    Spill->SetAttenuationRadius(580.f);
    Spill->SetIntensity(1.5f);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/Intro/M_ArrivalGlow.M_ArrivalGlow"));
    Glow=Material.Object;
}
void AIntroPortal::Restore()
{
    const double R=60./FMath::Sqrt(3.);
    Aperture={{0.,160.+R},{30.,160.-R/2},{-30.,160.-R/2}};
    Surface->SetMaterial(0,Glow);
    Rebuild();
}
void AIntroPortal::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Restore();
}
void AIntroPortal::BeginPlay()
{
    Super::BeginPlay();
    Restore();
}
bool AIntroPortal::SetPoints(const Loop& P)
{
    if(P.Num()!=3) return false;
    for(Point Q:P) if(Q.ContainsNaN()) return false;
    if(FMath::Abs((P[1]-P[0])^(P[2]-P[0]))<1.) return false;
    Loop Visible=Rectangle();
    for(int I=0;I<3;++I) Visible=Cut(Visible,P[I],Inward(P,I));
    double TwiceArea=0;
    for(int I=2;I<Visible.Num();++I) TwiceArea+=FMath::Abs((Visible[I-1]-Visible[0])^(Visible[I]-Visible[0]));
    if(TwiceArea<1.) return false;
    Aperture=P;
    Rebuild();
    return true;
}
void AIntroPortal::Rebuild()
{
    if(Aperture.Num()!=3) return;
    // One solid prism on the outside of each edge. The triangle itself is clear.
    TArray<TArray<FVector>> Hulls;
    for(int I=0;I<3;++I)
    {
        Loop Outer=Cut(Rectangle(),Aperture[I],-Inward(Aperture,I));
        if(Outer.Num()<3) continue;
        TArray<FVector> Hull;
        for(Point Q:Outer)
        {
            Hull.Add(FVector(0,Q.X,Q.Y));
            Hull.Add(FVector(10,Q.X,Q.Y));
        }
        Hulls.Add(MoveTemp(Hull));
    }
    Surface->SetCollisionConvexMeshes(Hulls);
    Displayed.Reset();
    Preview(Aperture,1.);
}

// The vertex channels mix the photograph, white veil and bright rim. The
// outer bands soften the transition into the light on the wall, independent of project bloom settings.
void AIntroPortal::Preview(const Loop& Shape,double Scale)
{
    if(Shape.Num()!=3 || (Displayed==Shape && DisplayScale==Scale)) return;
    Displayed=Shape;
    DisplayScale=Scale;
    TArray<FVector> Vertices;
    TArray<Point> UVs;
    TArray<FColor> Colors;
    TArray<int32> Indices;
    const Point C=(Shape[0]+Shape[1]+Shape[2])/3.;
    const double Clarity=FMath::Clamp((Scale-1.)/4.,0.,1.);
    const double Image=.29+.59*Clarity, White=.35-.25*Clarity;
    Spill->SetRelativeLocation(FVector(-84.,FMath::Clamp(C.X,-HalfWidth,HalfWidth),FMath::Clamp(C.Y,45.,Ceiling-45.)));
    Spill->SetIntensity(float(1.5+.4*Clarity));
    auto Band=[&](double K,double Photo,double Veil,double Shine,double Alpha=1.)
    {
        const int32 Base=Vertices.Num();
        const Point Atlas[]={{.5,.012},{.817,.988},{.183,.988}};
        auto Byte=[](double Value){return uint8(FMath::RoundToInt(Value*255.));};
        for(int I=0;I<3;++I)
        {
            const Point P=C+(Shape[I]-C)*K;
            Vertices.Add(FVector(0,P.X,P.Y));
            UVs.Add(Point(.5,.663)+(Atlas[I]-Point(.5,.663))*FMath::Min(K,1.));
            Colors.Add(FColor(Byte(Photo),Byte(Veil),Byte(Shine),Byte(Alpha)));
        }
        if(Base==0) Indices.Append({0,1,2});
        else for(int I=0;I<3;++I)
        {
            int A=Base+I,B=Base+(I+1)%3;
            Indices.Append({A-3,B-3,B,A-3,B,A});
        }
    };
    Band(.76,Image,White,0);
    Band(.935,Image,White+.03,0);
    Band(.985,Image*.7,.47,.015);
    Band(1.,0,.65,.055);
    Band(1.012,0,.43,0,.62);
    Band(1.035,0,.38,0,.23);
    Band(1.08,0,.33,0,.075);
    Band(1.18,0,.29,0,.022);
    Band(1.32,0,.25,0,0);
    if(Surface->GetNumSections() && Surface->GetProcMeshSection(0)->ProcVertexBuffer.Num()==Vertices.Num())
        Surface->UpdateMeshSection(0,Vertices,{},UVs,Colors,{});
    else Surface->CreateMeshSection(0,Vertices,Indices,{},UVs,Colors,{},false);
}
bool AIntroPortal::WalkRange(const UCapsuleComponent* Body,double& Left,double& Right,const Loop* Preview) const
{
    const Loop& Shape=Preview?*Preview:Aperture;
    const double Radius=Body->GetScaledCapsuleRadius();
    const double Axis=Body->GetScaledCapsuleHalfHeight()-Radius;
    const double Z=Body->GetComponentLocation().Z-GetActorLocation().Z;
    Left=-HalfWidth+Radius;
    Right=HalfWidth-Radius;
    for(int I=0;I<3;++I)
    {
        // The support of the upright capsule along each edge normal is the
        // circular cap plus the projected half length of the axis segment.
        const Point N=Inward(Shape,I);
        double MinDot=(N|Shape[I])+Radius+Axis*FMath::Abs(N.Y)-N.Y*Z;
        if(N.X>1.e-8) Left=FMath::Max(Left,MinDot/N.X);
        else if(N.X< -1.e-8) Right=FMath::Min(Right,MinDot/N.X);
        else if(MinDot>1.e-5) return false;
    }
    return Left<=Right;
}
double AIntroPortal::DistanceFrom(FVector WorldPosition) const
{
    const FVector L=WorldPosition-GetActorLocation();
    Point P(L.Y,L.Z);
    double Closest=DBL_MAX;
    bool Inside=true;
    for(int I=0;I<3;++I)
    {
        const Point D=Aperture[(I+1)%3]-Aperture[I],V=P-Aperture[I];
        Inside&=(V|Inward(Aperture,I))>=0;
        Closest=FMath::Min(Closest,(V-D*FMath::Clamp((V|D)/D.SizeSquared(),0.,1.)).SizeSquared());
    }
    return FMath::Sqrt(L.X*L.X+(Inside?0.:Closest));
}
void AIntroPortal::Tick(float Dt)
{
    Super::Tick(Dt);
    if(Travelling || Editing) return;
    auto* Ch=UGameplayStatics::GetPlayerCharacter(this,0);
    if(!Ch) return;
    FVector L=Ch->GetActorLocation()-GetActorLocation();
    if(L.X<0) return;
    double Left,Right;
    if(WalkRange(Ch->GetCapsuleComponent(),Left,Right) && L.Y>=Left-.01 && L.Y<=Right+.01)
    {
        Travelling=true;
        UE_LOG(LogTemp,Display,TEXT("Intro crossed at %.2f, valid range %.2f .. %.2f"),L.Y,Left,Right);
        UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_LabCorridor"));
    }
}
