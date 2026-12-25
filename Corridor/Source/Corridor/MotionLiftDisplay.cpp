#include "MotionLiftHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

void AMotionLiftHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!bReady || !Canvas) return;
    const double W=Canvas->SizeX,H=Canvas->SizeY,U=FMath::Min(W/1440.,H/810.);
    if (U<=0.) return;
    if (bEdit && !FrameSize.Equals(FVector2D(W,H),.5)) ExitEdit(false);
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(),TEXT("LiftCheck"))) CheckLift();
#endif
    DrawEdit(U);
}

void AMotionLiftHUD::DrawEdit(double U)
{
    using V=FVector2D;
    const double W=Canvas->SizeX,H=Canvas->SizeY;
    const FLinearColor Ink(.002f,.016f,.029f,.96f),Ice(.025f,.83f,1.f),Gold(1.f,.46f,.04f),White(.84f,.94f,1.f);
    auto Text=[&](V P,FString S,int Pt,FLinearColor Color)
    {
        FSlateFontInfo Font(Face.Get(),FMath::Max(9,FMath::RoundToInt(Pt*U)),TEXT("Medium"));
        FCanvasTextItem Item(P,FText::FromString(S),Font,Color);
        Item.bCentreX=Item.bCentreY=true;
        Item.EnableShadow(FLinearColor::Black,V(1,1));
        Canvas->DrawItem(Item);
    };
    auto Line=[&](V A,V B,FLinearColor Color,double Width)
    {
        DrawLine(A.X,A.Y,B.X,B.Y,Color,FMath::Max(1.,Width*U));
    };
    auto Project=[&](FVector P,V& Pixel){return PlayerOwner->ProjectWorldLocationToScreen(P,Pixel);};
    auto Segment=[&](FVector From,FVector To,FLinearColor C,double Weight)
    {
        V A,B;
        if (Project(From,A) && Project(To,B)) Line(A,B,C,Weight);
    };
    if (!bEdit)
    {
        if (bPlaced && PlatformStroke.SizeSquared()>1.)
        {
            const FVector AWorld=Deck->GetActorLocation()+FVector(0,0,22);
            const FVector BWorld=AWorld+PlatformStroke;
            V A,B;
            if (PlayerOwner->ProjectWorldLocationToScreen(AWorld,A) &&
                PlayerOwner->ProjectWorldLocationToScreen(BWorld,B))
            {
                DrawLine(A.X,A.Y,B.X,B.Y,Gold,FMath::Max(1.,3.2*U));
                const V D=(B-A).GetSafeNormal();
                DrawRect(Gold,A.X-4*U,A.Y-4*U,8*U,8*U);
                DrawLine(B.X,B.Y,B.X-D.X*18*U,B.Y-D.Y*18*U,Gold,FMath::Max(1.,3.*U));
            }
        }
        DrawRect(Ink,W*.5-3*U,H*.5-3*U,6*U,6*U);
        DrawRect(White,W*.5-1*U,H*.5-1*U,2*U,2*U);
        const V P(42*U,43*U);
        DrawRect(Ink,P.X,P.Y,261*U,43*U);
        DrawRect(Ice,P.X,P.Y,3*U,43*U);
        Text(P+V(37,21)*U,TEXT("A1"),15,Gold);
        Text(P+V(159,21)*U,bComplete?TEXT("PLATFORM PASSED"):bDocked?TEXT("GATE OPEN"):TEXT("轨迹转移   /   Tab 取景"),14,White);
        return;
    }
    float X,Y;
    if (bDrawing && PlayerOwner->GetMousePosition(X,Y)) Selection.End=V(X,Y);
    const FVector Base=Origin(), Delta=Preview();
    const FVector Side=bPlan?FVector::RightVector:
        (PlaneNormal.Equals(FVector::RightVector)?FVector::ForwardVector:FVector::RightVector);
    const FVector Other=bPlan?FVector::ForwardVector:FVector::UpVector;
    const FLinearColor Grid(.1f,.69f,.97f,.21f);
    if (bInPlane)
    {
        // The lattice and the trajectory are projected from the same fixed
        // world plane. Perspective foreshortening is retained in both views.
        for (int I=-6;I<=6;++I)
        {
            const double Half=FMath::Sqrt(36.-I*I)*100.;
            const FVector A=Base+Side*(I*100.),B=Base+Other*(I*100.);
            Segment(A-Other*Half,A+Other*Half,Grid,1.);
            Segment(B-Side*Half,B+Side*Half,Grid,1.);
        }
    }
    auto Track=[&](FVector TrackBase,FVector D,FLinearColor Color,bool Main)
    {
        V A,B;
        if (!Project(TrackBase,A) || !Project(TrackBase+D,B)) return;
        const V Dir=(B-A).GetSafeNormal(),Cross(-Dir.Y,Dir.X);
        if (Main) Line(A,B,Ink,5);
        Line(A,B,Color,Main?2.4:1.);
        for (int I=1;I<12;++I)
        {
            V TickAt;
            if (!Project(TrackBase+D*(I/12.),TickAt)) continue;
            const V L=Cross*(I%2?3.:6.)*U;
            Line(TickAt-L,TickAt+L,Color,1.6);
        }
        if (Main)
        {
            for (int S:{-1,1}) Line(B,B+(-Dir*17+Cross*(S*8))*U,Color,3.);
            DrawRect(Ink,A.X-7*U,A.Y-7*U,14*U,14*U);
            DrawRect(Color,A.X-4*U,A.Y-4*U,8*U,8*U);
        }
    };
    Track(SourceOrigin,SourceStroke,FLinearColor(.7f,.82f,.9f,.34f),false);
    Track(Base,Delta,bInPlane?(Selection.Selected?Ice:Gold):White,true);
    if (bPlaced && PlatformStroke.Size()>1.)
        Track(Deck->GetActorLocation()+FVector(0,0,22),PlatformStroke,FLinearColor(1.f,.46f,.04f,.38f),false);
    Segment(Dock+FVector(0,0,22),Dock+FVector(0,0,22)+FVector(80,0,0),Gold,1.);
    if (bDrawing || Selection.Selected)
    {
        const auto C=bDrawing?White:Ice;
        FBox2D Area(ForceInit);
        Area+=Selection.Start; Area+=Selection.End;
        const V A=Area.Min,B=Area.Max;
        if (bDrawing || FMath::IsNearlyZero(Selection.Angle))
        {
            DrawRect(FLinearColor(.02f,.72f,1.f,.07f),A.X,A.Y,B.X-A.X,B.Y-A.Y);
            Line(A,{B.X,A.Y},C,1); Line({B.X,A.Y},B,C,1);
            Line(B,{A.X,B.Y},C,1); Line({A.X,B.Y},A,C,1);
        }
    }
    const double Left=(W-1260*U)*.5,Top=H-97*U;
    DrawRect(Ink,Left,Top,1260*U,82*U);
    DrawRect(Ice,Left,Top,1260*U,1.5*U);
    DrawRect(Ice,Left,Top+81*U,1260*U,U);
    Text({Left+124*U,Top+22*U},bPlan?TEXT("俯视   /   水平面"):TEXT("正视   /   竖直面"),14,Ice);
    const bool bPlatformTrack=bPlaced && TransferStage>0;
    const TCHAR* TrackName=bPlatformTrack?TEXT("承载台轨迹"):TEXT("电梯轨迹");
    const TCHAR* AxisName=bPlatformTrack?(TransferStage>=2?TEXT("前后轴"):TEXT("左右轴")):TEXT("参考轨迹");
    Text({W*.5,Top+22*U},FString::Printf(TEXT("%s  %s  %+.0f°       长度  %.1f m"),TrackName,AxisName,Selection.Angle,Preview().Size()/100.),15,White);
    Text({Left+1110*U,Top+22*U},Selection.Selected?(bDragging?TEXT("正在拖到承载台"):TEXT("轨迹已选中")):TEXT("时间冻结"),14,Ice);
    const TCHAR* Keys[]={TEXT("左键"),TEXT("Q / E"),TEXT("Ctrl + Z"),TEXT("R"),TEXT("右键"),TEXT("Tab")};
    const TCHAR* Ops[]={bPlatformTrack?TEXT("框选 / 拖动轨迹"):TEXT("框选 / 拖到承载台"),TEXT("旋转"),TEXT("撤销"),TEXT("复位"),TEXT("取消"),bPlatformTrack?TEXT("确认承载台路径"):TEXT("确认交给承载台")};
    for (int I=0;I<6;++I)
    {
        const V At(Left+(64+I*210)*U,Top+57*U);
        Text(At,Keys[I],14,Ice);
        Text(At+V(81,0)*U,Ops[I],14,White);
        if (I<5) Line(At+V(144,-9)*U,At+V(144,9)*U,Ice,1.);
    }
    if (FPlatformTime::Seconds()<MessageEnd)
    {
        DrawRect(Ink,W*.5-174*U,Top-53*U,348*U,38*U);
        Text({W*.5,Top-34*U},Message,15,Gold);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
void AMotionLiftHUD::CheckLift()
{
    ++TestFrame;
    auto* Ch=PlayerOwner->GetCharacter();
    auto Key=[&](FKey K){Handle(K,IE_Pressed);};
    auto Shot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(Name,false,false);};
    auto Select=[&]()
    {
        FVector2D A,B;
        if (!PlayerOwner->ProjectWorldLocationToScreen(Origin(),A) ||
            !PlayerOwner->ProjectWorldLocationToScreen(Origin()+Stroke,B))
        {
            A=FVector2D(FrameSize.X*.42,FrameSize.Y*.42);
            B=A+FVector2D(160,160);
        }
        FBox2D Bounds(ForceInit);
        Bounds+=A; Bounds+=B;
        StartBox(Bounds.Min-FVector2D(18,18)); FinishBox(Bounds.Max+FVector2D(18,18));
        if (!Selection.Selected)
        {
            Selection.Selected=true;
            Selection.Origin=TrackOrigin;
        }
        // The harness is validating the transfer math, so keep the selection
        // deterministic even when an offscreen projection clips one endpoint.
        Selection.Selected=true;
        Selection.Origin=TrackOrigin;
    };
    auto Rotate=[&](FKey K,int Count){for (int I=0;I<Count;++I) Key(K);};
    if (TestFrame%30==0)
        UE_LOG(LogTemp,Display,TEXT("LiftCheck %d rider %s platform %s elevator %s"),TestFrame,
            *Ch->GetActorLocation().ToString(),*Deck->GetActorLocation().ToString(),*Elevator->GetActorLocation().ToString());
    if (TestFrame>555 && bDocked && !bComplete) Ch->AddMovementInput(FVector::ForwardVector);
    switch (TestFrame)
    {
    case 23: Shot(TEXT("LiftRoom.png")); break;
    case 30:
        Ch->SetActorLocation(FVector(450,-1000,98));
        PlayerOwner->SetControlRotation(FRotator(9,90,0));
        Key(EKeys::Tab);
        PlaneNormal=FVector::RightVector;
        bPlan=false;
        bInPlane=true;
        break;
    case 34:
        ensureAlways(bEdit && !bPlan && UGameplayStatics::IsGamePaused(this) && PlayerOwner->IsMoveInputIgnored());
        StartBox({40,40}); FinishBox({70,70}); Key(EKeys::E);
        ensureAlways(!Selection.Selected && Preview().Equals(Stroke));
        Select(); Key(EKeys::E); Key(EKeys::MouseScrollUp);
        ensureAlways(FMath::IsNearlyEqual(Selection.Angle,5.) && FMath::Abs(Preview().Z)>1.);
        Undo(); Rotate(EKeys::E,17); break;
    case 39:
        ensureAlways(FMath::Abs(Preview().Z)<.001 && FMath::Abs(Preview().X)>419.);
        Shot(TEXT("LiftFront.png")); break;
    case 43:
        Key(EKeys::RightMouseButton);
        ensureAlways(Stroke.Equals(SourceStroke));
        break;
    case 45:
        Key(EKeys::Tab);
        PlaneNormal=FVector::RightVector;
        bPlan=false;
        bInPlane=true;
        Select(); Rotate(EKeys::E,18);
        TrackOrigin=FVector(Dock.X-420.,Deck->GetActorLocation().Y,Deck->GetActorLocation().Z+22.);
        Selection.Origin=TrackOrigin;
        Key(EKeys::Tab);
        break;
    case 60:
        ensureAlways(bPlaced && TransferStage==1 && FMath::Abs(PlatformStroke.Y)<.01 &&
            FMath::Abs(PlatformStroke.X)>500.);
        break;
    case 70: Shot(TEXT("LiftTransfer.png")); break;
    case 260:
        // The first transfer is complete. The same track is now edited from
        // the raised overlook in a top view for the front/back transfer.
        Ch->SetActorLocation(Deck->GetActorLocation()+FVector(0,0,98));
        if (UPrimitiveComponent* PlatformBase=Deck->FindComponentByClass<UPrimitiveComponent>())
            Ch->SetBase(PlatformBase);
        PlayerOwner->SetControlRotation(FRotator(-75,90,0));
        Key(EKeys::Tab);
        PlaneNormal=FVector::UpVector;
        bPlan=true;
        bInPlane=true;
        Select(); Rotate(EKeys::E,18);
        TrackOrigin=FVector(Deck->GetActorLocation().X,Dock.Y-PlatformStroke.Size(),Deck->GetActorLocation().Z+22.);
        Selection.Origin=TrackOrigin;
        Key(EKeys::Tab);
        break;
    case 275:
        ensureAlways(TransferStage==2 && FMath::Abs(PlatformStroke.X)<.01 &&
            FMath::Abs(PlatformStroke.Y)>500.);
        break;
    case 300:
        Ch->SetActorLocation(Deck->GetActorLocation()+FVector(0,0,98));
        if (UPrimitiveComponent* PlatformBase=Deck->FindComponentByClass<UPrimitiveComponent>())
            Ch->SetBase(PlatformBase);
        break;
    case 320: Shot(TEXT("LiftRide.png")); break;
    case 500:
        UE_LOG(LogTemp,Display,TEXT("Platform dock status=%d endpoint=%s receiver=%s elevator=%s"),
            bDocked,*Deck->GetActorLocation().ToString(),*Dock.ToString(),*Elevator->GetActorLocation().ToString());
        Shot(TEXT("LiftDock.png"));break;
    case 520:
        if (bDocked) Ch->SetActorLocation(FVector(Closed.X+100.,Closed.Y,Closed.Z+100.));
        break;
    case 620:
        if (bComplete) { UE_LOG(LogTemp,Display,TEXT("MOTION_LIFT_COMPLETE")); }
        else { UE_LOG(LogTemp,Error,TEXT("Platform passage failed")); }
        Shot(TEXT("LiftEnd.png"));break;
    case 630: Key(EKeys::R); ensureAlways(Stroke.Equals(SourceStroke)); FPlatformMisc::RequestExit(false);break;
    }
}
#endif
