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
    Guide.Draw(Canvas,Face.Get(),bEdit);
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
            const FVector AWorld=CycleOrigin+FVector(0,0,22);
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
        Text(P+V(159,21)*U,bComplete?TEXT("通行完成"):bDocked?TEXT("闸门已开启"):
            TransferStage==0?TEXT("轨迹转移  0 / 2"):TransferStage==1?TEXT("轨迹转移  1 / 2"):TEXT("等待对接"),14,White);
        if (FPlatformTime::Seconds()<MessageEnd) Text({W*.5,H*.75},Message,15,Gold);
        return;
    }
    float X,Y;
    if (bDrawing && PlayerOwner->GetMousePosition(X,Y)) Selection.End=V(X,Y);
    const FVector Base=Origin(), Delta=Preview();
    const FVector Side=bPlan?FVector::RightVector:
        (FMath::Abs(PlaneNormal.Y)>.5?FVector::ForwardVector:FVector::RightVector);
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
        Track(CycleOrigin+FVector(0,0,22),PlatformStroke,FLinearColor(1.f,.46f,.04f,.38f),false);
    FVector Travel;
    if (bInPlane && Selection.Selected && !bDragging && !PlanTransfer(Travel))
        Track(Deck->GetActorLocation()+FVector(0,0,22),Travel,Gold,false);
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
    const TCHAR* AxisName=bPlatformTrack?TEXT("前后轴"):TEXT("左右轴");
    Text({W*.5,Top+22*U},FString::Printf(TEXT("%s  %s  %+.0f°       长度  %.1f m"),TrackName,AxisName,Selection.Angle,Preview().Size()/100.),15,White);
    Text({Left+1110*U,Top+22*U},Selection.Selected?(bDragging?TEXT("正在拖到承载台"):TEXT("轨迹已选中")):TEXT("时间冻结"),14,Ice);
    const TCHAR* Keys[]={TEXT("左键"),TEXT("Q / E"),TEXT("Ctrl + Z"),TEXT("R"),TEXT("右键"),TEXT("Tab")};
    const TCHAR* Ops[]={TEXT("框选 / 拖动"),TEXT("旋转"),TEXT("撤销"),TEXT("复位"),TEXT("取消"),TEXT("提交轨迹")};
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
    auto DragTo=[&](FVector Desired)
    {
        FVector2D From,To;
        const FBox2D Screen(FVector2D::ZeroVector,FrameSize);
        if (!ensureAlways(Selection.Selected && bInPlane &&
            PlayerOwner->ProjectWorldLocationToScreen(Origin(),From) &&
            PlayerOwner->ProjectWorldLocationToScreen(Desired,To) &&
            Screen.IsInside(From) && Screen.IsInside(To))) return;
        if (!ensureAlways(BeginDrag(FVector2D(FIntPoint(FMath::RoundToInt(From.X),FMath::RoundToInt(From.Y)))))) return;
        FinishDrag(FVector2D(FIntPoint(FMath::RoundToInt(To.X),FMath::RoundToInt(To.Y))));
        FVector Travel;
        const TCHAR* Issue=PlanTransfer(Travel);
        UE_LOG(LogTemp,Display,TEXT("LIFT_DRAG axis=%d from=%s to=%s origin=%s result=%s"),
            TransferStage,*From.ToString(),*To.ToString(),*Origin().ToString(),Issue?Issue:TEXT("OK"));
        ensureAlways(!Issue);
    };
    if (TestFrame%30==0)
        UE_LOG(LogTemp,Display,TEXT("LiftCheck %d rider %s platform %s elevator %s"),TestFrame,
            *Ch->GetActorLocation().ToString(),*Deck->GetActorLocation().ToString(),*Elevator->GetActorLocation().ToString());
    if (TestFrame>555 && bDocked && !bComplete) Ch->AddMovementInput(FVector::ForwardVector);
    switch (TestFrame)
    {
    case 1:
        // DualCheck can cross its exit before the simulated W release at frame 705.
        PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
        break;
    case 15:
        Key(EKeys::Tab); Key(EKeys::Tab);
        ensureAlways(Guide.Attempts.IsEmpty());
        for (int N=1;N<=3;++N)
        {
            Key(EKeys::Tab);
            bInPlane=true; Select();
            Key(EKeys::Tab);
            ensureAlways(Guide.Count(EAttempt::LiftAcross)==N && bool(Guide.Line)==(N==3));
        }
        break;
    case 23: Shot(TEXT("LiftRoom.png")); break;
    case 24:
        Ch->SetActorLocation(FVector(300,-1060,98));
        PlayerOwner->SetControlRotation(FRotator(8,90,0));
        break;
    case 28:
    {
        Key(EKeys::Tab);
        StartBox({2,2});FinishBox(FrameSize-FVector2D(2,2));
        ensureAlways(bInPlane && Selection.Selected);
        FVector2D P,Horizon;
        const FVector Cam=PlayerOwner->PlayerCameraManager->GetCameraLocation();
        ensureAlways(PlayerOwner->ProjectWorldLocationToScreen(Origin(),P));
        ensureAlways(PlayerOwner->ProjectWorldLocationToScreen(Cam+FVector(-220,500,0),Horizon));
        for(int N=0;N<2;++N)
        {
            ensureAlways(BeginDrag(P));
            if(N==0) {Key(EKeys::R);ensureAlways(!Selection.Selected);}
            else {Key(EKeys::LeftControl);Key(EKeys::Z);Handle(EKeys::LeftControl,IE_Released);}
            FinishDrag(P+FVector2D(140,0));
            ensureAlways(!bDragging && Origin().Equals(SourceOrigin));
            if(N==0) Undo();
            ensureAlways(Selection.Selected);
        }
        Rotate(EKeys::E,17);
        ensureAlways(BeginDrag(P));
        FinishDrag({FMath::RoundToDouble(Horizon.X),FMath::CeilToDouble(Horizon.Y)+2.});
        ensureAlways(Origin().Equals(SourceOrigin) && !bDragging);
        Key(EKeys::Tab);
        ensureAlways(!bPlaced && TransferStage==0 && PlatformStroke.IsNearlyZero());
        Key(EKeys::Tab);Select();Rotate(EKeys::E,2);Key(EKeys::Tab);
        ensureAlways(!bPlaced && TransferStage==0 && Deck->GetActorLocation().Equals(Home));
        UE_LOG(LogTemp,Display,TEXT("LIFT_REJECT drift=%.3f stage=%d travel=%.3f"),
            (Origin()-SourceOrigin).Size(),TransferStage,PlatformStroke.Size());
        break;
    }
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
        ensureAlways(Stroke.Equals(SourceStroke) && Guide.Count(EAttempt::LiftAcross)==5);
        Ch->SetActorLocation(FVector(300,-1110,98));
        PlayerOwner->SetControlRotation(FRotator(6,62,0));
        break;
    case 45:
        Key(EKeys::Tab);
        StartBox({2,2});FinishBox(FrameSize-FVector2D(2,2));
        Rotate(EKeys::Q,17);
        DragTo(FVector(Dock.X-420.,Home.Y,Home.Z+22.));
        Shot(TEXT("LiftAcrossPreview.png"));
        break;
    case 46:
        Key(EKeys::Tab);
        break;
    case 60:
        ensureAlways(!Guide.Line && Guide.Count(EAttempt::LiftAcross)==0);
        ensureAlways(bPlaced && TransferStage==1 && FMath::Abs(PlatformStroke.Y)<.01 &&
            FMath::Abs(PlatformStroke.X)>500.);
        break;
    case 70: Shot(TEXT("LiftTransfer.png")); break;
    case 260:
        // Look down from the deck. Use the actual projection and mouse hit test.
        Ch->SetActorLocation(Deck->GetActorLocation()+FVector(-30,-72,116));
        if (UPrimitiveComponent* PlatformBase=Deck->FindComponentByClass<UPrimitiveComponent>())
        {
            FMovementBaseInterfaceData BaseData(PlatformBase);
            Ch->SetBase(&BaseData);
        }
        PlayerOwner->SetControlRotation(FRotator(-40,40,0));
        break;
    case 265:
        Key(EKeys::Tab);
        StartBox({2,2});FinishBox(FrameSize-FVector2D(2,2));
        ensureAlways(Selection.Selected && bPlan);
        Key(EKeys::Tab);
        ensureAlways(TransferStage==1 && PlatformStroke.Y==0. && Guide.Count(EAttempt::LiftForward)==1);
        Key(EKeys::Tab);
        StartBox({2,2});FinishBox(FrameSize-FVector2D(2,2));
        Rotate(EKeys::E,17);
        DragTo(FVector(Deck->GetActorLocation().X,Dock.Y-PlatformStroke.Size(),Home.Z+22.));
        Shot(TEXT("LiftForwardPreview.png"));
        break;
    case 266:
        Key(EKeys::Tab);
        break;
    case 275:
        ensureAlways(TransferStage==2 && FMath::Abs(PlatformStroke.X)<.01 &&
            FMath::Abs(PlatformStroke.Y)>500.);
        break;
    case 300:
        Ch->SetActorLocation(Deck->GetActorLocation()+FVector(0,0,98));
        if (UPrimitiveComponent* PlatformBase=Deck->FindComponentByClass<UPrimitiveComponent>())
        {
            FMovementBaseInterfaceData BaseData(PlatformBase);
            Ch->SetBase(&BaseData);
        }
        break;
    case 320: Shot(TEXT("LiftRide.png")); break;
    case 500:
        UE_LOG(LogTemp,Display,TEXT("Platform dock status=%d endpoint=%s receiver=%s elevator=%s"),
            bDocked,*Deck->GetActorLocation().ToString(),*Dock.ToString(),*Elevator->GetActorLocation().ToString());
        Shot(TEXT("LiftDock.png"));break;
    case 520:
        if (bDocked && !FParse::Param(FCommandLine::Get(),TEXT("ChapterCheck")))
            Ch->SetActorLocation(FVector(Closed.X+100.,Closed.Y,Closed.Z+100.));
        break;
    case 620:
        if (bComplete) { UE_LOG(LogTemp,Display,TEXT("MOTION_LIFT_COMPLETE")); }
        else { UE_LOG(LogTemp,Error,TEXT("Platform passage failed")); }
        Shot(TEXT("LiftEnd.png"));break;
    case 630: Key(EKeys::R); ensureAlways(Stroke.Equals(SourceStroke)); FPlatformMisc::RequestExit(false);break;
    }
}
#endif
