#include "VentSlider.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "ProceduralMeshComponent.h"
#include "VentPattern.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

AVentSlider::AVentSlider()
{
    PrimaryActorTick.bCanEverTick=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
    Leaf=CreateDefaultSubobject<UBoxComponent>(TEXT("SlidingLeaf"));
    Leaf->SetupAttachment(RootComponent);
    Leaf->InitBoxExtent(FVector(10,45,100));
    Leaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Leaf->SetGenerateOverlapEvents(false);
    Leaf->CanCharacterStepUpOn=ECB_No;
    Surface=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("VentPattern"));
    Surface->SetupAttachment(Leaf);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetGenerateOverlapEvents(false);
    Surface->SetCastShadow(false);
}

void AVentSlider::ApplyPattern(UMaterialInterface* Ink,double Angle,bool Mirrored,FVector2D Size)
{
    using V=FVector2D;
    const double Y=GetActorLocation().Y;
    Direction=Y>0.01?-1:1;
    // Slide into the side wall, leaving 12 cm reachable from either side.
    const double Half=Size.X*.5, Top=Size.Y*.5;
    const double Start=Direction*Y-Half;
    Run=149.35-12.-Start;
    Leaf->SetBoxExtent(FVector(10,Half,Top));
    // In the editor positive rotation is clockwise in screen coordinates.
    // Keep the louvers' light and dark edges on the submitted sides.
    const double Sign=Angle>0?1.:-1.;
    TArray<V> Corners={{-Top,-Half},{Top,-Half},{Top,Half},{-Top,Half}};
    for(V& P:Corners) P=V(Sign*P.Y,(Mirrored?Sign:-Sign)*P.X);
    TArray<FVector> Vertices;
    TArray<int32> Indices;
    TArray<FColor> Colors;
    auto Tri=[&](FVector A,FVector B,FVector C,FColor Tint)
    {
        const int32 Base=Vertices.Num();
        Vertices.Append({A,B,C});
        Colors.Append({Tint,Tint,Tint});
        Indices.Append({Base,Base+1,Base+2});
    };
    int32 Layer=0;
    VentPattern::PaintVent(Corners,[&](V A,V B,V C,FColor Tint){
        const double Offset=FaceOffset+VentPattern::Depth(Layer++);
        for(double Side:{-1.,1.})
        {
            auto At=[&](V P){return FVector(Side*Offset,P.X,P.Y);};
            Tri(At(A),At(B),At(C),VentPattern::MeshColor(Tint));
        }
    });
    // Close the narrow edge between the two copies using the original rim color.
    const FColor Rim=VentPattern::MeshColor(FColor(13,17,18));
    const double X=FaceOffset+VentPattern::Depth(0);
    for(int I=0;I<4;++I)
    {
        const V A=Corners[I],B=Corners[(I+1)%4];
        const FVector P(-X,A.X,A.Y),Q(-X,B.X,B.Y),R(X,B.X,B.Y),T(X,A.X,A.Y);
        Tri(P,Q,R,Rim);
        Tri(P,R,T,Rim);
    }
    Surface->SetMaterial(0,Ink);
    Surface->CreateMeshSection(0,Vertices,Indices,{}, {},Colors,{},false);
}
FVector AVentSlider::FaceCenter(bool Back) const
{
    const double Offset=FaceOffset+VentPattern::Depth(0);
    const FVector C=Leaf->GetComponentLocation(),E=Leaf->GetUnscaledBoxExtent();
    const double L=FMath::Max(-149.35,C.Y-E.Y),R=FMath::Min(149.35,C.Y+E.Y);
    return FVector(C.X+(Back?Offset:-Offset),(L+R)*.5,FMath::Min(300.,2*E.Z)*.5);
}
double AVentSlider::DistanceToFace(FVector Eye) const
{
    const FVector C=Leaf->GetComponentLocation(),E=Leaf->GetUnscaledBoxExtent();
    const FVector Nearest(FaceCenter(Eye.X>C.X).X,
        FMath::Clamp(Eye.Y,FMath::Max(-149.35,C.Y-E.Y),FMath::Min(149.35,C.Y+E.Y)),
        FMath::Clamp(Eye.Z,0.,FMath::Min(300.,2*E.Z)));
    return FVector::Dist(Nearest,Eye);
}
bool AVentSlider::CanGrab(const APlayerController* PC) const
{
    if(!PC) return false;
    FVector Eye; FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    const bool Back=Eye.X>GetActorLocation().X;
    const FVector Center=FaceCenter(Back);
    const FVector Ray=Aim.Vector();
    if(FMath::Abs(Ray.X)<UE_DOUBLE_SMALL_NUMBER) return false;
    const double D=(Center.X-Eye.X)/Ray.X;
    // Range belongs to the panel, not the ray length to the selected pixel.
    // A player within reach may start a pull at either edge.
    if(D<0 || DistanceToFace(Eye)>200.) return false;
    const FVector Hit=Eye+D*Ray;
    if(FMath::Abs(Hit.Y)>149.35 || Hit.Z<0 || Hit.Z>300.) return false;
    const FVector Delta=Hit-Leaf->GetComponentLocation();
    const FVector E=Leaf->GetUnscaledBoxExtent();
    return FMath::Abs(Delta.Y)<=E.Y && FMath::Abs(Delta.Z)<=E.Z;
}
bool AVentSlider::BeginPull(APlayerController* PC)
{
    if(Held() || !CanGrab(PC)) return false;
    Holder=PC;
    PC->SetIgnoreLookInput(true);
    FVector Eye; FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    int W,H;
    PC->GetViewportSize(W,H);
    UnitsPerPixel=Direction*(Eye.X>GetActorLocation().X?-Run:Run)/FMath::Max(W*.31,1.);
    Goal=Travel;
    Blocked=false;
    return true;
}
void AVentSlider::Pull(float Pixels)
{
    if(Held() && !FMath::IsNearlyZero(Pixels)) Goal=FMath::Clamp(Goal+Pixels*UnitsPerPixel,0.,Run);
}
void AVentSlider::Release()
{
    if(auto* PC=Holder.Get()) PC->SetIgnoreLookInput(false);
    Holder.Reset();
    Goal=Blocked?Travel:(Travel>=Run*.5?Run:0.);
}
void AVentSlider::Advance(float Dt)
{
    if(!FMath::IsNearlyEqual(Goal,Travel))
        MoveLeaf(FMath::FInterpConstantTo(Travel,Goal,double(Dt),Run/2.5));
}
void AVentSlider::MoveLeaf(double Desired)
{
    Desired=FMath::Clamp(Desired,0.,Run);
    Blocked=false;
    const double Dir=Desired-Travel;
    if(FMath::IsNearlyZero(Dir)) return;
    // Sweep the entire requested movement, including large one-frame drags.
    // Only the leading edge can pinch. Motion away from a body remains possible.
    const FVector Extent=Leaf->GetUnscaledBoxExtent();
    for(TActorIterator<ACharacter> It(GetWorld());It;++It)
    {
        auto* Capsule=It->GetCapsuleComponent();
        if(!Capsule || !Capsule->IsCollisionEnabled()) continue;
        FVector P=Capsule->GetComponentLocation()-GetActorLocation();
        P.Y*=Direction;
        if(FMath::Abs(P.Z)>Extent.Z+Capsule->GetScaledCapsuleHalfHeight()) continue;
        const double R=Capsule->GetScaledCapsuleRadius()+1.;
        const double X=FMath::Max(0.,FMath::Abs(P.X)-Extent.X);
        if(X>=R || Dir*(P.Y-Travel)<=0) continue;
        const double Clearance=Extent.Y+FMath::Sqrt(R*R-X*X);
        const double Limit=Dir<0 ? FMath::Max(Desired,FMath::Min(Travel,P.Y+Clearance))
                                 : FMath::Min(Desired,FMath::Max(Travel,P.Y-Clearance));
        if(Limit!=Desired){Blocked=true;Desired=Limit;}
    }
    Travel=Desired;
    Leaf->SetRelativeLocation(FVector(0,Direction*Travel,0));
    if(Blocked) Goal=Travel;
}
void AVentSlider::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Held()) Release();
    Super::EndPlay(Reason);
}
