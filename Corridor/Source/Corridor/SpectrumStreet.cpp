#include "SpectrumStreet.h"
#include "SpectrumHUD.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
using V = FVector2D;
constexpr double Wall=396.;
double Station(int Id){return 450.+1800.*Id;}

UStaticMesh* StreetMesh(const TCHAR* Name)
{
    return LoadObject<UStaticMesh>(nullptr,*FString::Printf(
        TEXT("/Game/Lab/Gear/Street/SM_Street%s/StaticMeshes/SM_Street%s.SM_Street%s"),Name,Name,Name));
}
void Place(UStaticMeshComponent* Mesh,const FVector& At,const FQuat& Rotation,double Span)
{
    const auto Bounds=Mesh->GetStaticMesh()->GetBounds();
    const double Scale=Span/(2.*Bounds.BoxExtent.GetMax());
    Mesh->SetWorldTransform(FTransform(Rotation,At-Rotation.RotateVector(Bounds.Origin*Scale),FVector(Scale)));
}
constexpr double StreetSpanCm[]={16.,24.,18.};
}

const TCHAR* FSpectrumStreet::Label(int Id)
{
    static const TCHAR* Names[]={TEXT("弹跳球"),TEXT("回旋镖"),TEXT("陀螺")};
    return Names[Id];
}
void FSpectrumStreet::Build(ASpectrumHUD* InHUD,APlayerController* InPC,UMaterialInterface* Print,UMaterialInterface* Metal,UStaticMesh* Cube)
{
    HUD=InHUD; PC=InPC;
    auto* Atlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Lab/Gear/Street/T_StreetAtlas.T_StreetAtlas"));
    auto* Ribbon=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Lab/Gear/Street/T_StreetRibbon.T_StreetRibbon"));
    auto* Flow=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Lab/Gear/Street/T_StereoFlow.T_StereoFlow"));
    if(!Atlas) return;
    auto Ink=[&](UTexture2D* T)
    {
        auto* M=UMaterialInstanceDynamic::Create(Print,HUD);
        M->SetTextureParameterValue(TEXT("Snapshot"),T);
        return M;
    };
    auto* Art=Ink(Atlas);
    auto* Strip=Ribbon?Ink(Ribbon):nullptr;
    auto Prop=[&](UStaticMesh* Asset)
    {
        auto* Actor=PC->GetWorld()->SpawnActor<AStaticMeshActor>();
        Props.Add(Actor);
        auto* Mesh=Actor->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->bDisallowNanite=true;
        Mesh->SetStaticMesh(Asset);
        Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Mesh->SetGenerateOverlapEvents(false);
        return Mesh;
    };
    auto Box=[&](FVector Pos,FVector Dim)
    {
        auto* Part=Prop(Cube);
        Part->SetWorldTransform(FTransform(FQuat::Identity,Pos,Dim/100.));
        Part->SetMaterial(0,Metal);
    };
    auto Patch=[&](UMaterialInterface* Material,int Tile,double A,double B,double C,double D,int Rows,auto Point)
    {
        auto* Mesh=NewObject<UProceduralMeshComponent>(HUD);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetMaterial(0,Material);
        TArray<FVector> P; TArray<int32> Tri; TArray<V> UV;
        for(int I=0;I<=Rows;++I)
        {
            const double T=FMath::Lerp(C,D,I/double(Rows));
            for(double U:{A,B})
            {
                P.Add(Point(U,T));
                const V Coord(U,T);
                UV.Add(Tile<0?Coord:(V(Tile%2,Tile/2)+V(.006,.006)+Coord*.988)*.5);
            }
            const int K=2*I;
            if(I) Tri.Append({K-2,K-1,K,K,K-1,K+1});
        }
        Mesh->CreateMeshSection(0,P,Tri,{},UV,{},{},false);
        Mesh->RegisterComponent();
    };
    UStaticMesh* Speaker=StreetMesh(TEXT("Speaker"));
    const TCHAR* Keys[]={TEXT("Ball"),TEXT("Boomerang"),TEXT("Top")};
    for(int Id=0;Id<3;++Id)
    {
        auto* Asset=StreetMesh(Keys[Id]);
        if(!Asset) continue;
        auto* Item=NewObject<UStaticMeshComponent>(HUD);
        Item->bDisallowNanite=true;
        Item->SetStaticMesh(Asset);
        Item->SetMobility(EComponentMobility::Movable);
        Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Item->SetGenerateOverlapEvents(false);
        Item->SetVisibility(false);
        Item->SetCastShadow(false);
        Item->RegisterComponent();
        Items[Id]=Item;
        const double X=Station(Id);
        if(!ensureAlwaysMsgf(Stereo.Make(Id,Asset,Flow),TEXT("STEREO_BUILD id=%d failed"),Id)) continue;
        Box({X,Wall+2.25,165},{431,4,209});
        Patch(Ink(Stereo.Plates[Id].Picture.Get()),-1,0.,1.,0.,1.,1,[X](double U,double T)
        {
            return FVector(X+(.5-U)*420.,Wall,165.+(.5-T)*196.);
        });
        // The spray-painted arrow is a sightline marker, never a trigger.
        Patch(Art,3,0.,1.,0.,1.,1,[X](double U,double T)
        {
            const V Q=V(U-.5,.5-T).GetRotated(45.)*82.;
            return FVector(X-Q.X,-66.55+Q.Y,.83);
        });
        if(Speaker)
        {
            auto* Part=Prop(Speaker);
            Place(Part,{X-268,334,57},FRotator(0,198,0).Quaternion(),114);
        }
        const double Next=X+900;
        if(Strip)
        {
            Box({Next,Wall+2.25,168},{498,4,176});
            Patch(Strip,-1,0.,1.,0.,1.,1,[Next](double U,double T)
            {
                return FVector(Next+(.5-U)*490.,Wall,168.+(.5-T)*164.);
            });
        }
    }
}
void FSpectrumStreet::Cleanup()
{
    for(auto P:Props) if(P.IsValid()) P->Destroy();
    Props.Reset();
}

void FSpectrumStreet::Scan()
{
    Focus=-1;
    FVector Eye; FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    const FVector Ray=Aim.Vector();
    if(Ray.Y<.62 || Eye.Y>=Wall) return;
    const FVector Hit=Eye+Ray*((Wall-Eye.Y)/Ray.Y);
    for(int Id=0;Id<3;++Id)
    {
        if(!Stereo.Plates[Id].Picture.IsValid() || (Owned&(1<<Id)) ||
            FMath::Abs(Hit.X-Station(Id))>210. || FMath::Abs(Hit.Z-165.)>98.) continue;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(StereoView),false,PC->GetPawn());
        if(!PC->GetWorld()->LineTraceTestByChannel(Eye,Hit,ECC_Visibility,Q)) Focus=Id;
        return;
    }
}

void FSpectrumStreet::Award(int Id)
{
    Owned|=1<<Id;
    Recall(Id);
    Focus=-1;
    UE_LOG(LogTemp,Display,TEXT("STREET_GAIN id=%d owned=%d"),Id,Owned);
}

void FSpectrumStreet::Show(bool Visible)
{
    for(int Id=0;Id<3;++Id) if(Items[Id]) Items[Id]->SetVisibility(Visible && Equipped==Id);
}
FVector FSpectrumStreet::Hand() const
{
    FVector Eye; FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    return Eye+Aim.RotateVector(FVector(57,Focus>=0?38.:29.,-15));
}
void FSpectrumStreet::Recall(int Id)
{
    Equipped=Id;
    Motion=EMotion::Held;
    Velocity=FVector::ZeroVector;
    Position=Hand();Spin=Elapsed=0;Bounces=0;
    Show(true);
    Pose();
}
bool FSpectrumStreet::Input(FKey Key)
{
    if(!Owned) return false;
    if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown)
    {
        const int Step=Key==EKeys::MouseScrollUp?1:2;
        for(int D=1;D<=3;++D)
        {
            const int Id=(Equipped+Step*D)%3;
            if(Owned&(1<<Id)){if(Id!=Equipped) Recall(Id);break;}
        }
        return true;
    }
    if(Key==EKeys::RightMouseButton){Recall(Equipped);return true;}
    if(Key==EKeys::LeftMouseButton)
    {
        if(Motion==EMotion::Held) Throw();
        return true;
    }
    return false;
}
double FSpectrumStreet::Radius() const {return Equipped==1?6.:StreetSpanCm[Equipped]*.5;}
void FSpectrumStreet::Throw()
{
    FVector Eye; FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    FHitResult Hit;
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(StreetThrow),false,PC->GetPawn());
    const FVector Target=Eye+Aim.Vector()*46.;
    if(PC->GetWorld()->SweepSingleByChannel(Hit,Eye,Target,FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeSphere(Radius()),Q)) return;
    Position=Target;
    const FVector Forward=Aim.Vector();
    Velocity=Equipped==0?Forward*1020.+FVector(0,0,110):
        Equipped==1?Forward*820.:Forward*245.+FVector(0,0,-30);
    Motion=EMotion::Flying;
    Elapsed=0; Bounces=0;
}
void FSpectrumStreet::Advance(double Dt)
{
    Elapsed+=Dt;
    if(Motion==EMotion::Resting) return;
    if(Equipped==1)
    {
        Spin+=Dt*1160.;
        if(Elapsed>.53) Motion=EMotion::Returning;
        if(Motion==EMotion::Returning)
        {
            const FVector Delta=Hand()-Position;
            if(Delta.Size()<20. || Elapsed>2.25){Recall(1);return;}
            Velocity=Delta.GetSafeNormal()*1030.;
        }
        else Velocity=Velocity.RotateAngleAxis(Dt*86.,FVector::UpVector);
    }
    else if(Equipped==2)
    {
        Spin+=Dt*FMath::Max(0.,1380.-Elapsed*152.);
        if(Motion==EMotion::Spinning)
        {
            if(Elapsed>9.1) Motion=EMotion::Resting;
            return;
        }
    }
    else Spin+=Dt*Velocity.Size()*3.;
    if(Equipped!=1) Velocity.Z+=PC->GetWorld()->GetGravityZ()*Dt;
    FHitResult Hit;
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(StreetFlight),false,PC->GetPawn());
    const FVector Next=Position+Velocity*Dt;
    if(!PC->GetWorld()->SweepSingleByChannel(Hit,Position,Next,FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeSphere(Radius()),Q))
    {
        Position=Next;
        return;
    }
    if(Hit.bStartPenetrating){Recall(Equipped);return;}
    Position=Hit.Location+Hit.Normal*.12;
    ++Bounces;
    if(Equipped==1)
    {
        if(Motion==EMotion::Returning){Recall(1);return;}
        Motion=EMotion::Returning;return;
    }
    const bool Floor=Hit.Normal.Z>.72;
    if(Equipped==2 && Floor)
    {
        Motion=EMotion::Spinning;
        Velocity=FVector::ZeroVector;
        Elapsed=0.;
        return;
    }
    Velocity=Velocity.MirrorByVector(Hit.Normal)*(Equipped==0?.76:.4);
    if(Floor && FMath::Abs(Velocity.Z)<68.)
    {
        Motion=EMotion::Resting;
        Velocity=FVector::ZeroVector;
    }
}
void FSpectrumStreet::Pose()
{
    if(Equipped<0) return;
    FQuat Rot;
    FVector Centre=Position;
    if(Motion==EMotion::Held)
    {
        FVector Eye; FRotator Aim;
        PC->GetPlayerViewPoint(Eye,Aim);
        Position=Hand();
        Rot=Aim.Quaternion()*FRotator(-8.,Equipped==1?116.:12.,-14.).Quaternion();
    }
    else if(Equipped==1) Rot=FRotator(0,Spin,78).Quaternion();
    else if(Equipped==0) Rot=FRotator(Spin,Spin*.33,0).Quaternion();
    else
    {
        // Precession around the tip makes the spin readable on the round cap.
        const double Tilt=Motion==EMotion::Flying?0.:8.+FMath::Clamp(Elapsed-5.,0.,4.)*2.5;
        Rot=FRotator(Tilt,Elapsed*174.,0.).Quaternion()*FRotator(0,Spin,0).Quaternion();
        Centre+=(Rot.GetAxisZ()-FVector::UpVector)*Radius();
    }
    Items[Equipped]->SetCastShadow(Motion!=EMotion::Held);
    Place(Items[Equipped],Centre,Rot,StreetSpanCm[Equipped]);
}
void FSpectrumStreet::Update(float Dt)
{
    Stereo.Tick(Dt);
    Scan();
    if(Equipped<0) return;
    for(double LeftTime=FMath::Min(double(Dt),.15);LeftTime>0 && Motion!=EMotion::Held;)
    {
        const double Sub=FMath::Min(LeftTime,1./120.);
        Advance(Sub);LeftTime-=Sub;
    }
    Pose();
}
