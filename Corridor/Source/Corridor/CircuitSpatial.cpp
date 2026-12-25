#include "CircuitPreviewHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"

namespace CircuitSpace
{
using V=FVector2D;
constexpr double Skin=1.6; // Clearance between the light frame and the printed surface, cm.
static V TagOffset(int I,double Scale)
{
    return V(I==0||I==3?-25:25,I<2?-25:25)*Scale;
}
struct FBeams
{
    TArray<FVector> Vertices;
    TArray<int32> Indices;
    TArray<FColor> Colors;

    void Tube(FVector A,FVector B,double Radius,FColor Color)
    {
        if (A.Equals(B,.001)) return;
        FVector X,Y;
        (B-A).GetSafeNormal().FindBestAxisVectors(X,Y);
        const int Base=Vertices.Num();
        constexpr int N=6;
        for (int J=0;J<N;++J)
        {
            const double T=2.*PI*J/N;
            const FVector R=Radius*(X*FMath::Cos(T)+Y*FMath::Sin(T));
            Vertices.Add(A+R); Vertices.Add(B+R);
            Colors.Add(Color); Colors.Add(Color);
            const int L=Base+2*J, K=Base+2*((J+1)%N);
            Indices.Append({L,K,L+1,L+1,K,K+1});
        }
    }

    void Ring(FVector Center,FVector X,FVector Y,double R,double Width,FColor Color)
    {
        FVector Prev=Center+R*X;
        for (int J=1;J<=24;++J)
        {
            const double T=2.*PI*J/24;
            const FVector Next=Center+R*(X*FMath::Cos(T)+Y*FMath::Sin(T));
            Tube(Prev,Next,Width,Color);
            Prev=Next;
        }
    }
};
}

FVector ACircuitPreviewHUD::SurfacePoint(FVector2D UV,double Depth) const
{
    FVector2D Local;
    if (!PhotoToPanel.Project(UV,Local)) return Corners3D[0];
    return Corners3D[0]+(Corners3D[1]-Corners3D[0])*Local.X+
        (Corners3D[3]-Corners3D[0])*Local.Y-Board->GetActorForwardVector()*Depth;
}

FVector ACircuitPreviewHUD::HandlePoint(int I) const
{
    return SurfacePoint(Points[I],Lift[I]+CircuitSpace::Skin);
}

void ACircuitPreviewHUD::ResetFrame()
{
    bManualGuides=bRejected=false;
    Active=INDEX_NONE;
    Lift={24.,36.,18.,30.};
    if (!SetPoints(Start)) SetPoints(Target);
}

bool ACircuitPreviewHUD::Seated() const
{
    for (double H:Lift) if (H>.01) return false;
    return true;
}

void ACircuitPreviewHUD::BuildFrame()
{
    using namespace CircuitSpace;
    FBeams Mesh;
    const FVector X=Board->GetActorRightVector(), Y=Board->GetActorUpVector();
    const FVector N=-Board->GetActorForwardVector();
    const FColor Blue(0,180,255), Green(0,255,92), Gold(255,150,5), Ink(1,12,28);
    for (int I=0;I<4;++I)
    {
        const FVector Tip=HandlePoint(I), Foot=SurfacePoint(Points[I],Skin);
        const FColor Tint=I==Active ? Gold : Lift[I]>0 ? Blue : Green;
        if (Lift[I]>0)
        {
            Mesh.Ring(Foot,X,Y,3.,.8,Ink);
            for (double D=0;D<Lift[I];D+=5.)
                Mesh.Tube(Foot+D*N,Foot+FMath::Min(D+2.8,Lift[I])*N,.64,Gold);
        }
        Mesh.Ring(Tip,X,Y,6.,1.5,Tint);
        Mesh.Ring(Tip,X,N,4.6,.9,Tint);
        Mesh.Ring(Tip,Y,N,4.6,.9,Tint);
        const FVector End=HandlePoint((I+1)%4);
        Mesh.Tube(Tip,End,.85,Seated()?Green:Blue);
    }

    // Rectified contact -> captured image -> board in world space. Interpolate
    // stand-off between the four handles so the rings ride on the movable frame.
    for (int I=0;I<Circuit::ContactCount;++I)
    {
        auto At=[&](double T)
        {
            const V P=(Circuit::Sockets[I]+V(FMath::Cos(T),FMath::Sin(T))*27.)/Circuit::FlatExtent;
            V UV;
            if (!RectifiedToPhoto.Project(P,UV)) return Corners3D[0];
            const double H=FMath::Lerp(FMath::Lerp(Lift[0],Lift[1],P.X),FMath::Lerp(Lift[3],Lift[2],P.X),P.Y);
            return SurfacePoint(UV,Skin+H);
        };
        FVector Prev=At(0.);
        for (int J=1;J<=32;++J)
        {
            const FVector Next=At(2.*PI*J/32);
            Mesh.Tube(Prev,Next,1.48,Ink);
            Mesh.Tube(Prev+1.05*N,Next+1.05*N,1.12,Contacts.Pass(I)?Green:Blue);
            Prev=Next;
        }
    }
    FrameMesh->CreateMeshSection(0,Mesh.Vertices,Mesh.Indices,{}, {},Mesh.Colors,{},false);
    bFrameDirty=false;
}

int ACircuitPreviewHUD::PickHandle(FVector2D Cursor) const
{
    const FVector Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
    if (((Corners3D[0]-Eye)|Board->GetActorForwardVector())<=0.) return INDEX_NONE;
    int W,H;
    PlayerOwner->GetViewportSize(W,H);
    double Best=FMath::Max(19.,H*.034);
    int Choice=INDEX_NONE;
    for (int I=0;I<4;++I)
    {
        FVector2D Screen;
        if (!PlayerOwner->ProjectWorldLocationToScreen(HandlePoint(I),Screen)) continue;
        const FVector2D Tag=Screen+CircuitSpace::TagOffset(I,FMath::Min(W/1440.,H/810.));
        const double D=FMath::Min((Cursor-Screen).Size(),(Cursor-Tag).Size()+6.);
        if (D<Best) { Choice=I; Best=D; }
    }
    return Choice;
}

void ACircuitPreviewHUD::GrabHandle(FVector2D Cursor)
{
    Active=PickHandle(Cursor);
    if (Active==INDEX_NONE) return;
    Remember();
    bDepthAdjusted=bRejected=false;
    FVector2D Screen;
    PlayerOwner->ProjectWorldLocationToScreen(HandlePoint(Active),Screen);
    Offset=Screen-Cursor;
    bFrameDirty=true;
}

void ACircuitPreviewHUD::MoveHandle(FVector2D Cursor,bool Release)
{
    if (Active==INDEX_NONE) return;
    const int I=Active;
    if (Release) { Active=INDEX_NONE; bFrameDirty=true; }
    const FVector2D Screen=Cursor+Offset;
    const bool Land=Release && !bDepthAdjusted;
    // A stationary mouse after a wheel step must only change depth. Avoid
    // a round trip through the view's pixel grid and the capture transform.
    FVector2D Current;
    if (!Land && PlayerOwner->ProjectWorldLocationToScreen(HandlePoint(I),Current) &&
        Screen.Equals(Current,.05)) return;
    FVector Eye,Ray;
    if (!PlayerOwner->DeprojectScreenPositionToWorld(Screen.X,Screen.Y,Eye,Ray)) return;
    const FVector N=-Board->GetActorForwardVector();
    if ((Ray|N)>-.08) return;
    // An explicit wheel adjustment keeps the chosen depth on release.
    // An ordinary drop intersects the panel from the current viewpoint.
    const FVector Origin=Corners3D[0]+N*(CircuitSpace::Skin+(Land?0.:Lift[I]));
    const double T=((Origin-Eye)|N)/(Ray|N);
    if (T<=0.) return;
    const FVector Delta=Eye+Ray*T-Origin;
    const FVector X=Corners3D[1]-Corners3D[0], Y=Corners3D[3]-Corners3D[0];
    FVector2D P((Delta|X)/X.SizeSquared(),(Delta|Y)/Y.SizeSquared());
    P.X=FMath::Clamp(P.X,0.,1.);
    P.Y=FMath::Clamp(P.Y,0.,1.);
    auto Next=Points;
    if (!PanelToPhoto.Project(P,Next[I])) return;
    if (Release && (Land || Lift[I]==0.) && (SurfacePoint(Next[I])-Corners3D[I]).Size()<7.) Next[I]=Target[I];
    if (!Release && Points[I].Equals(Next[I],1.e-6)) return;
    bRejected=!SetPoints(Next);
    if (!bRejected && Land) Lift[I]=0.;
}

void ACircuitPreviewHUD::AdjustDepth(int I,int Direction)
{
    if (I==INDEX_NONE) return;
    const double Depth=FMath::Clamp(Lift[I]-Direction*6.,0.,54.);
    if (Depth==Lift[I]) return;
    if (Active==INDEX_NONE) Remember();
    else bDepthAdjusted=true;
    FVector2D Before,After;
    const bool Visible=PlayerOwner->ProjectWorldLocationToScreen(HandlePoint(I),Before);
    Lift[I]=Depth;
    if (Active==I && Visible && PlayerOwner->ProjectWorldLocationToScreen(HandlePoint(I),After))
        Offset+=After-Before;
    bFrameDirty=true;
}

void ACircuitPreviewHUD::SetLooking(bool Enable)
{
    if (bLooking==Enable) return;
    bLooking=Enable;
    PlayerOwner->SetIgnoreLookInput(!Enable);
    PlayerOwner->bShowMouseCursor=!Enable;
    if (Enable)
    {
        float X=0,Y=0;
        PlayerOwner->GetMousePosition(X,Y);
        LookCursor={X,Y};
        PlayerOwner->SetInputMode(FInputModeGameOnly());
    }
    else
    {
        PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
            .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
        PlayerOwner->SetMouseLocation(FMath::RoundToInt(LookCursor.X),FMath::RoundToInt(LookCursor.Y));
    }
}

bool ACircuitPreviewHUD::RoomInput(FKey Key,EInputEvent Event)
{
    if (bLeaving || Arrival>0) return Event!=IE_Released;
    const bool Press=Event==IE_Pressed || Event==IE_DoubleClick;
    if (Key==EKeys::Tab)
    {
        if (Press && !bPowered)
        {
            if (bEditing) ClosePhoto(true);
            else TakePhoto();
        }
        return true;
    }
    if (!bEditing) return false;
    if (Key==EKeys::Escape) { if (Press) ClosePhoto(false); return true; }
    if (Key==EKeys::RightMouseButton)
    {
        if (Press && Active==INDEX_NONE) SetLooking(true);
        if (Event==IE_Released) SetLooking(false);
        return true;
    }
    if (bLooking) return false;
    if (Key==EKeys::LeftMouseButton || Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown)
    {
        float X,Y;
        if (PlayerOwner->GetMousePosition(X,Y))
        {
            const FVector2D Cursor(X,Y);
            if (Key==EKeys::LeftMouseButton)
            {
                if (Press) GrabHandle(Cursor);
                if (Event==IE_Released) MoveHandle(Cursor,true);
            }
            else if (Press) AdjustDepth(Active==INDEX_NONE?PickHandle(Cursor):Active,Key==EKeys::MouseScrollUp?1:-1);
        }
        else if (Key==EKeys::LeftMouseButton && Event==IE_Released) { Active=INDEX_NONE; bFrameDirty=true; }
        return true;
    }
    if (Key==EKeys::SpaceBar)
    {
        if (Press) { bManualGuides=true; bGuides=!bGuides; }
        return true;
    }
    if (Press && Key==EKeys::R) { Remember(); ResetFrame(); return true; }
    if (Press && Key==EKeys::Z && (PlayerOwner->IsInputKeyDown(EKeys::LeftControl) || PlayerOwner->IsInputKeyDown(EKeys::RightControl)))
    {
        Undo();
        return true;
    }
    return false;
}

void ACircuitPreviewHUD::DrawCalibration()
{
    using namespace CircuitSpace;
    float MX,MY;
    int Hovered=INDEX_NONE;
    if (!bLooking && PlayerOwner->GetMousePosition(MX,MY))
    {
        const V Cursor(MX,MY);
        if (Active!=INDEX_NONE) MoveHandle(Cursor,false);
        else Hovered=PickHandle(Cursor);
    }
    if (bFrameDirty) BuildFrame();
    const float Dt=FApp::GetDeltaTime();
    VisorAge+=Dt;
    SuccessTime=Contacts.Connected() && Seated() && Active==INDEX_NONE && !bLooking ? SuccessTime+Dt : 0.f;
    if (SuccessTime>=1.15f) { ClosePhoto(true); DrawRoom(); return; }

    const double W=Canvas->SizeX,H=Canvas->SizeY,U=FMath::Min(W/1440.,H/810.);
    if (U<=0.) return;
    const FLinearColor Ink(.003f,.012f,.024f,.88f), Blue(.045f,.82f,1), Gold(1,.63f,.08f), Green(.06f,1,.48f);
    const auto White=FLinearColor::White;
    auto Label=[&](V P,FString Text,int Pt,FLinearColor Color)
    {
        FSlateFontInfo Font(Face.Get(),FMath::Max(9,FMath::RoundToInt(Pt*U)),TEXT("Medium"));
        FCanvasTextItem Item(P,FText::FromString(Text),Font,Color);
        Item.bCentreX=Item.bCentreY=true;
        Canvas->DrawItem(Item);
    };
    auto Line=[&](V A,V B,FLinearColor Tint,double Thickness)
    {
        DrawLine(A.X,A.Y,B.X,B.Y,Tint,FMath::Max(1.,Thickness*U));
    };
    for (int X:{-1,1}) for (int Y:{-1,1})
    {
        const V P(W*.5+X*(W*.5-28*U),H*.5+Y*(H*.5-28*U));
        Line(P,P-V(X*32*U,0),Blue,2);
        Line(P,P-V(0,Y*32*U),Blue,2);
    }
    if (VisorAge<.55f)
    {
        const double Scan=H*VisorAge/.55;
        DrawRect(FLinearColor(.03f,.8f,1,.32f),28*U,Scan,W-56*U,2*U);
    }
    auto Project=[&](FVector World,V& P) { return PlayerOwner->ProjectWorldLocationToScreen(World,P); };
    if (bGuides)
    {
        V End;
        if (Project(Corners3D[1],End)) for (int I:{0,2})
        {
            V From;
            if (!Project(SurfacePoint(GuideStarts[I/2]),From)) continue;
            const V Dir=(End-From).GetSafeNormal();
            const double Len=FMath::Min((End-From).Size()+36*U,2.*W);
            for (double D=0;D<Len;D+=14*U)
            {
                const V A=From+D*Dir, B=A+8*U*Dir;
                Line(A,B,Ink,5); Line(A,B,Gold,2.4);
            }
        }
    }
    int Visible=0;
    for (int I=0;I<4;++I)
    {
        V P;
        if (!Project(HandlePoint(I),P) || P.X<0 || P.Y<0 || P.X>W || P.Y>H) continue;
        ++Visible;
        const bool Focus=I==Active || I==Hovered;
        const auto Tint=Focus?Gold:Lift[I]>0?Blue:Green;
        const V At=P+TagOffset(I,U);
        Line(P,At,Ink,4); Line(P,At,Tint,1.6);
        DrawRect(Ink,At.X-13*U,At.Y-13*U,26*U,26*U);
        Label(At,FString::Chr('A'+I),14,Tint);
        if (Focus || I==1)
        {
            for (int J=0;J<4;++J)
            {
                const V D=V(FMath::Cos(J*PI/2),FMath::Sin(J*PI/2))*U;
                Line(P+D*6,P+D*13,Ink,4); Line(P+D*6,P+D*13,Tint,2);
            }
        }
    }
    DrawRect(Ink,48*U,48*U,186*U,155*U);
    DrawRect(Blue,48*U,48*U,3*U,155*U);
    Label(V(141,73)*U,FString::Printf(TEXT("触点  %d / 3     IoU"),Contacts.Matches()),16,Blue);
    for (int I=0;I<3;++I)
    {
        const auto Tint=Contacts.Pass(I)?Green:White;
        const double Row=110+34*I;
        Label(V(78,Row)*U,FString::Printf(TEXT("0%d"),I+1),12,Tint);
        DrawRect(FLinearColor(.08f,.14f,.18f),99*U,(Row-2)*U,65*U,4*U);
        DrawRect(Contacts.Pass(I)?Green:Blue,99*U,(Row-2)*U,65*U*Contacts.IoU[I],4*U);
        Label(V(197,Row)*U,FString::Printf(TEXT("%d%%"),int32(Contacts.IoU[I]*100)),13,Tint);
    }
    FString Hint=TEXT("把 A、B、C、D 拖到板的四角，让光环套住橙色触点");
    if (SuccessTime>0) Hint=TEXT("三个触点已对齐，正在通电");
    else if (bRejected) Hint=TEXT("边线不能交叉，请把角点往回拖");
    else if (Visible<4) Hint=TEXT("移动或转动视角，找到电路板的四角");
    else if (Active!=INDEX_NONE) Hint=FString::Printf(TEXT("正在拖动 %c    离板 %.0f cm    %s"),'A'+Active,Lift[Active],
        bDepthAdjusted?TEXT("松开左键保留深度"):TEXT("松开左键贴合板面"));
    else if (Contacts.Connected() && !Seated()) Hint=TEXT("将滚轮向上滚动，让悬空的角点贴合板面");
    else if (bGuides) Hint=TEXT("沿两条虚线找到被挡住的 B 角，每个触点需达到 70%");
    const double Mid=W*.5;
    DrawRect(Ink,Mid-390*U,H-104*U,780*U,72*U);
    Label({Mid,H-82*U},Hint,15,SuccessTime>0?Green:White);
    Label({Mid,H-52*U},TEXT("左键 拖拽    滚轮 调深度    WASD 移动    右键 转头    空格 辅助线    Ctrl+Z 撤销    R 重置    Tab 退出"),12,Blue);
}
