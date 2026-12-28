#include "SkyRunHUD.h"
#include "ChapterRoute.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "TransferRotation.h"

void ASkyRunHUD::UpdatePlates()
{
    using namespace SkyRun;
    // Each panel is addressed in local mask pixels. Mesh, selection and pointer
    // use the same basis even when the receiver is translating along its rail.
    FVector R(0,1,0),C(-1430,-1335,162);
    double S=124;
    if(Stage==0)
    {
        Plates[0]={C,R,S};
        Plates[1]={C-R*161,R,S};
    }
    if(Stage==1 || Stage==2)
    {
        R=FVector(-1,0,0);
        C=Stage==1?FVector(740,-966,-207):FVector(600,820,-202);
        S=Stage==1?164:190;
        for(int I=0;I<2;++I) Plates[I]={C+R*((I-.5)*S*1.22),R,S};
    }
    if(Stage==3)
    {
        R=FVector(-.70710678,-.70710678,0);
        Plates[0]={NearArc,R,154};
        Plates[1]={NearArc+R*183+FVector(0,Puzzle.Shift,0),R,154};
    }
    if(Stage==4)
    {
        R=FVector(1,0,0);
        // Frame the real ring between the plates, clear of the left wall at X=-1870.
        for(int I=0;I<2;++I) Plates[I]={FVector(I?-1496:-1772,-574,506),R,150};
    }
    for(int I=0;I<2;++I)
    {
        const FPlate& B=Plates[I];
        Panels[I]->SetVisibility(true);
        Panels[I]->SetWorldTransform(FTransform(FRotator(0,B.Right.Rotation().Yaw-90.,0),B.Center,FVector(1,B.Size,B.Size)));
    }
}
void ASkyRunHUD::Refresh()
{
    using namespace SkyRun;
    auto* Ch=PlayerOwner->GetCharacter();
    auto* M=Ch->GetCharacterMovement();
    const FVector Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
    Puzzle.Evaluate(Stage,Eye,Edit);
    UpdatePlates();
    const FVector Feet=Ch->GetActorLocation()-FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    bReach=Stage!=3 || (M->IsFalling() && bHold && PredictCatch(Feet,M->Velocity,M->GetGravityZ(),Puzzle.Shift,Prediction));
    bVisible=true;
    int W,H;PlayerOwner->GetViewportSize(W,H);
    const bool Headless=!FApp::CanEverRender() || W<=0 || H<=0;
    if(Headless){W=1280;H=720;}
    FCollisionQueryParams Q(SCENE_QUERY_STAT(SkyView),false,Ch);
    Q.AddIgnoredActor(this);
    for(auto& B:Plates)
    {
        if(((B.Center-Eye)|FVector::CrossProduct(B.Right,FVector::UpVector))<20.) bVisible=false;
        for(V Offset:{V(-64,-64),V(-64,64),V(64,64),V(64,-64),V(0,0)})
        {
            const FVector Point=B.At(Offset);
            const V P=Screen(&B==&Plates[1]?1:0,Offset);
            if(P.X<0 || P.Y<0 || P.X>W || P.Y>H || GetWorld()->LineTraceTestByChannel(Eye,Point,ECC_Visibility,Q))
                bVisible=false;
        }
    }
    if(Stage==3 || Stage==0)
    {
        const FVector Target=Stage==3?FarArc:FVector(-1030,-1270,162);
        if(GetWorld()->LineTraceTestByChannel(Eye,Target,ECC_Visibility,Q)) bVisible=false;
    }
    if(!FApp::CanEverRender()) return;
    // Silhouette, slashes, crosshatch and stipple remain distinct in monochrome.
    TArray<FColor> Src,Out;
    Src.SetNumUninitialized(PixelCount);Out.SetNumUninitialized(PixelCount);
    auto InkValue=[](uint8 Level){return FColor(Level,Level,Level);};
    for(int I=0;I<PixelCount;++I)
    {
        const int X=I%128,Y=I/128;
        const bool Want=Puzzle.Goal[I]!=0,Has=Puzzle.Result.Pixels[I]!=0;
        const bool Slash=(X+Y)%8<3,Cross=(X-Y+128)%8<3;
        const bool Edge=X<2 || X>=126 || Y<2 || Y>=126;
        const int Grid=(X%16==0 || Y%16==0)?46:17;
        Src[I]=InkValue(Puzzle.Source[I]?244:Edge?140:Grid);
        int Level=Grid;
        if(Puzzle.Fixed[I]) Level=((X%4==0 && Y%4==0)?60:134);
        if(Want) Level=Has?248:(Slash?190:58);
        else if(Has) Level=(Slash || Cross)?218:18;
        // Tick marks make the eight plate boundaries readable even at a distance.
        if(Stage==2 && X%16==0 && ((Y>=31 && Y<39) || (Y>88 && Y<=96))) Level=195;
        if(Edge && !Has && !Want && !Puzzle.Fixed[I]) Level=Puzzle.Safe?250:105;
        Out[I]=InkValue(Level);
    }
    Upload(0,Src);Upload(1,Out);
}
bool ASkyRunHUD::Cursor(V& P) const
{
    float X,Y;
    if(!PlayerOwner->GetMousePosition(X,Y)) return false;
    P=V(X,Y);return true;
}
bool ASkyRunHUD::Local(int Index,V P,V& UV) const
{
    FVector A,D;
    int W,H;PlayerOwner->GetViewportSize(W,H);
    if(!FApp::CanEverRender() || W<=0 || H<=0)
    {
        APlayerCameraManager* Cam=PlayerOwner->PlayerCameraManager;
        const double F=640./FMath::Tan(FMath::DegreesToRadians(Cam->GetFOVAngle()*.5));
        D=Cam->GetCameraRotation().RotateVector(FVector(F,P.X-640,360-P.Y).GetSafeNormal());
        return Plates[Index].Hit(Cam->GetCameraLocation(),D,UV);
    }
    return PlayerOwner->DeprojectScreenPositionToWorld(P.X,P.Y,A,D) && Plates[Index].Hit(A,D,UV);
}
FVector2D ASkyRunHUD::Screen(int Index,V UV) const
{
    V P;
    int W,H;PlayerOwner->GetViewportSize(W,H);
    if(!FApp::CanEverRender() || W<=0 || H<=0)
    {
        APlayerCameraManager* Cam=PlayerOwner->PlayerCameraManager;
        const FVector D=Cam->GetCameraRotation().UnrotateVector(Plates[Index].At(UV)-Cam->GetCameraLocation());
        const double F=640./FMath::Tan(FMath::DegreesToRadians(Cam->GetFOVAngle()*.5));
        return D.X>0?V(640,360)+V(D.Y,-D.Z)*(F/D.X):V(-1000,-1000);
    }
    return PlayerOwner->ProjectWorldLocationToScreen(Plates[Index].At(UV),P,true)?P:V(-1000,-1000);
}
void ASkyRunHUD::Enter()
{
    if(bDone || bEdit || LastTimeout==GFrameCounter || UGameplayStatics::IsGamePaused(this)) return;
    if(Ghost>0) Edit=Trial;
    History.Reset();
    Started=FPlatformTime::Seconds();
    NoteEnd=LastTurn=0;
    bEdit=true;bShift=bCtrl=false;Drag=0;
    OldDilation=UGameplayStatics::GetGlobalTimeDilation(this);
    UGameplayStatics::SetGlobalTimeDilation(this,OldDilation*SkyRun::Slow);
    if(bSolved) return;
    auto* M=PlayerOwner->GetCharacter()->GetCharacterMovement();
    if(Stage==3 && (bHold || (M->IsFalling() && M->Velocity.X<-220)))
    {
        // Look over the left shoulder during the airborne edit only.
        RunLook=PlayerOwner->GetControlRotation();
        bFocus=true;
        PlayerOwner->SetControlRotation(FRotator(0,150,0));
        PlayerOwner->PlayerCameraManager->UpdateCamera(0.f);
    }
    int W,H;PlayerOwner->GetViewportSize(W,H);
    ViewSize=V(W,H);
    PlayerOwner->SetIgnoreLookInput(true);
    PlayerOwner->bShowMouseCursor=true;
    PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
    Refresh();
    V P=Screen(0,V(-74,-74));
    if(!bVisible) P=ViewSize*.5;
    PlayerOwner->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));
}
void ASkyRunHUD::RestoreInput()
{
    bEdit=false;Drag=0;bShift=bCtrl=false;
    if(GetWorld()) UGameplayStatics::SetGlobalTimeDilation(this,OldDilation);
    if(!IsValid(PlayerOwner)) return;
    if(bSolved) return;
    if(bFocus){PlayerOwner->SetControlRotation(RunLook);bFocus=false;}
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->bShowMouseCursor=false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
}

void ASkyRunHUD::Leave(bool Submit)
{
    if(!bEdit) return;
    if(bSolved){RestoreInput();return;}
    bool Apply=Submit && !Drag && Edit.Selected && FPlatformTime::Seconds()-Started<SkyRun::Window;
    if(Apply)
    {
        Refresh();
        if(!bVisible){Say(TEXT("目标被挡或未完整入镜"));return;}
    }
    RestoreInput();
    if(!Apply)
    {
        Edit=Ghost>0?Trial:SkyRun::FEdit{};
        return;
    }
    if(Puzzle.Safe && bReach){Solve();return;}
    Trial=Edit;Ghost=SkyRun::GhostTime;
    Fail();bFault=true;
    if(!Puzzle.Aligned) Say(TEXT("前后层还没有对齐"));
    else if(!bReach) Say(TEXT("轨迹未落在接台内，先起跳再提交"));
    else if(Stage==1) Say(FString::Printf(TEXT("触点 %d / 3   /   对照短分叉的方向"),Puzzle.Result.Matches));
    else if(Stage==2) Say(TEXT("格栅还没嵌合   /   转横，比较齿距和槽宽"));
    else if(Stage==4) Say(TEXT("弧片还没咬合   /   对照外齿和凹口"));
    else Say(TEXT("斜线处缺失，交叉纹处多余   /   再按 Tab 修正"));
}
void ASkyRunHUD::Push()
{
    if(History.Num()>=80) History.RemoveAt(0);
    History.Add(Edit);
}
void ASkyRunHUD::BeginDrag(V P)
{
    if(!bVisible) return;
    V UV;
    if(Edit.Placed && Local(1,P,UV) && UV.GetAbsMax()<=64 &&
       (UV-Edit.Offset).GetRotated(-Edit.Angle).GetAbsMax()<=64*Edit.Scale)
    {
        Push();Drag=2;Grab=UV-Edit.Offset;bGrabFromSource=false;return;
    }
    if(!Local(0,P,UV)) return;
    if(Edit.Selected && UV.GetAbsMax()<=70)
    {
        Push();Drag=2;Grab=UV;bGrabFromSource=true;return;
    }
    Anchor=UV;Drag=1;
}
void ASkyRunHUD::MoveDrag(V P)
{
    Pointer=P;
    if(Drag!=2 || !bVisible) return;
    V UV;
    if(!Local(1,P,UV)) return;
    const V Socket=SkyRun::Socket(Stage);
    V Offset=UV-Grab;
    // Drop anywhere in the inner socket to seat a fresh piece. Re-grabs remain precise.
    if((bGrabFromSource && (UV-Socket).GetAbsMax()<=(Stage==4?32.:45.)) ||
       (Offset-Socket).GetAbsMax()<=5) Offset=Socket;
    Edit.Placed=true;
    Edit.Offset=V(FMath::Clamp(Offset.X,-200.,200.),FMath::Clamp(Offset.Y,-160.,160.));
}
void ASkyRunHUD::EndDrag(V P)
{
    if(Drag==1 && bVisible)
    {
        V B;
        if(Local(0,P,B) && FMath::Min(Anchor.X,B.X)<=-62 && FMath::Max(Anchor.X,B.X)>=62 &&
            FMath::Min(Anchor.Y,B.Y)<=-62 && FMath::Max(Anchor.Y,B.Y)>=62)
        {
            Push();Edit=SkyRun::FEdit{};Edit.Selected=true;
            Say(TEXT("已框选   /   拖进斜线区域"),1.25);
        }
        else Say(TEXT("从一角外侧拖过对角，完整框选"));
    }
    else if(Drag==2) MoveDrag(P);
    Drag=0;
}

bool ASkyRunHUD::Handle(FKey Key,EInputEvent Event)
{
    if(!bReady) return false;
    const bool Press=Event==IE_Pressed;
    if(Key==EKeys::Tab)
    {
        if(Press)
        {
            if(bEdit) Leave(true);
            else Enter();
        }
        return true;
    }
    if(Key==EKeys::SpaceBar && bWall)
    {
        if(Press) Kick();
        return true;
    }
    if(bDone && Key==EKeys::Enter && Press)
    {
        ChapterOne::Restart(this);
        return true;
    }
    if(!bEdit && Key==EKeys::BackSpace && Press)
    {
        if(bDone){UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_SkyRun"));return true;}
        ResetRun();return true;
    }
    if(bSolved)
    {
        if(bEdit && Key==EKeys::RightMouseButton){if(Press) Leave(false);return true;}
        return false;
    }
    if(Stage==3 && Key==EKeys::MiddleMouseButton && Press && !bEdit){bLive=!bLive;return true;}
    if(!bEdit) return false;
    if(FPlatformTime::Seconds()-Started>=SkyRun::Window){Leave(false);return true;}
    if(Key==EKeys::LeftShift || Key==EKeys::RightShift){bShift=Event!=IE_Released;return false;}
    if(Key==EKeys::LeftControl || Key==EKeys::RightControl){bCtrl=Event!=IE_Released;return false;}
    if(bEdit && Key==EKeys::RightMouseButton){if(Press) Leave(false);return true;}
    if(Key==EKeys::LeftMouseButton)
    {
        if(Cursor(Pointer))
        {
            if(Press) BeginDrag(Pointer);
            if(Event==IE_Released) EndDrag(Pointer);
        }
        else if(Event==IE_Released) Drag=0;
        return true;
    }
    const bool Fine=bShift || PlayerOwner->IsInputKeyDown(EKeys::LeftShift) || PlayerOwner->IsInputKeyDown(EKeys::RightShift);
    const bool Turn=Key==EKeys::Q || Key==EKeys::E;
    if(!Press && !(Turn && Fine && Event==IE_Repeat)) return false;
    if(Key==EKeys::Z && bCtrl)
    {
        Drag=0;if(History.Num()) Edit=History.Pop();return true;
    }
    if(Drag) return false;
    auto Next=Edit;
    if(Key==EKeys::R) Next=SkyRun::FEdit{};
    else if(!Edit.Selected) return false;
    else if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown)
    {
        // A fixed four notches per octave makes the doubled and half-size
        // templates reachable in a five-second edit, including after undo.
        const int Sign=Key==EKeys::MouseScrollUp?1:-1;
        const double Step=FMath::RoundToDouble(4*FMath::Log2(Edit.Scale))+Sign;
        Next.Scale=FMath::Clamp(FMath::Pow(2.,Step/4.),.125,5.);
    }
    else if(Key==EKeys::F)
    {
        // Reflect in screen axes; reflecting a rotated piece reverses its turn.
        Next.Flip=!Edit.Flip;Next.Angle=-Edit.Angle;
    }
    else if(Turn)
    {
        const double Now=FPlatformTime::Seconds();
        if(!Press && Now<LastTurn) return true;
        const int Dir=Key==EKeys::Q?-1:1;
        Next.Angle=FRotator::NormalizeAxis(Fine?Transfer::TurnStep(Edit.Angle,Dir):Edit.Angle+90*Dir);
        LastTurn=Now+.045;
    }
    else return false;
    Push();Edit=Next;
    return true;
}
