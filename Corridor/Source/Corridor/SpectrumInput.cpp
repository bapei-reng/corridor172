#include "SpectrumHUD.h"
#include "ProceduralMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TransferRotation.h"


void ASpectrumHUD::Save()
{
    using namespace Spectrum;
    if(History.Num()>=80) History.RemoveAt(0);
    History.Add(Edit);
}
void ASpectrumHUD::Say(FString Value)
{
    using namespace Spectrum;
    Notice=MoveTemp(Value);
    NoticeEnd=FPlatformTime::Seconds()+1.7;
}
const TCHAR* ASpectrumHUD::ViewIssue() const
{
    using namespace Spectrum;
    const FVector Now=PlayerOwner->PlayerCameraManager->GetCameraLocation();
    if(Step==6 && Now.X>=NearX-10) return TEXT("已越过近层取样范围");
    const bool Back=Step==2 || Step==3;
    const double Distance=(SourceX(Step)-Now.X)*(Back?-1.:1.);
    if(Distance<1) return Back?TEXT("当前需从取样板背面取样"):TEXT("请面向取样板正面");
    if(Distance>925) return TEXT("距取样板过远");
    int W,H;
    PlayerOwner->GetViewportSize(W,H);
    for(int Y:{-339,-119}) for(int Z:{45,265})
    {
        V P;
        if(!PlayerOwner->ProjectWorldLocationToScreen(FVector(SourceX(Step),Y,Z),P) ||
            P.X<0 || P.Y<0 || P.X>=W || P.Y>=H) return TEXT("取样板未完整入镜");
    }
    return nullptr;
}
void ASpectrumHUD::Enter()
{
    using namespace Spectrum;
    if(bEdit || bWaiting || bDone || UGameplayStatics::IsGamePaused(this)) return;
    if(Remaining<=0)
    {
        if(const TCHAR* Issue=ViewIssue()){Say(Issue);return;}
    }
    if(!UGameplayStatics::SetGamePaused(this,true)) return;
    bEdit=true;bSavedDrag=false;
    bLiveBefore=bLive;
    Before=Edit;
    StartTime=FPlatformTime::Seconds();NoticeEnd=TurnAt=0;
    History.Reset();DragMode=0;
    if(Remaining<=0)
    {
        Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
        Sample(Step,Eye,Source,Goal);
        Original=Source;
        Edit=LiveEdit;
    }
    else
    {
        Edit=Applied;
        // Resume the placement, but freeze the most recent observation.
        Edit.CopySpectrum(LiveEdit);
        if(Step==6 && InView())
        {
            Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
            Sample(Step,Eye,Source,Goal);
            Original=Source;
        }
    }
    PlayerOwner->SetIgnoreMoveInput(true);
    PlayerOwner->SetIgnoreLookInput(true);
    PlayerOwner->bShowMouseCursor=true;
    PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
    int W,H;
    PlayerOwner->GetViewportSize(W,H);
    PlayerOwner->SetMouseLocation(W/2,H/2);
    Refresh();
}
void ASpectrumHUD::Leave(bool Commit)
{
    using namespace Spectrum;
    if(!bEdit) return;
    const bool Submit=Commit && Edit.Selected && !DragMode;
    bEdit=false;DragMode=0;bShift=bCtrl=false;
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->SetIgnoreMoveInput(false);
    PlayerOwner->bShowMouseCursor=false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    UGameplayStatics::SetGamePaused(this,false);
    bLive=bLiveBefore;
    if(!Submit)
    {
        Edit=Before;
        if(Remaining>0) Source=Original=PriorSource;
        Refresh();
        return;
    }
    LiveEdit=FEdit::Default(Step);
    LiveEdit.CopySpectrum(Edit);
    UE_LOG(LogTemp,Display,TEXT("SP apply step=%d T=%d mix=%d filter=%d IoU=%.4f lit=%d fits=%d clean=%d pass=%d"),
        Step,Edit.Threshold,int(Edit.MixId),int(Edit.FilterId),Result.IoU,Result.Lit,Result.Fits,Result.Clean,Result.Pass);
    if(Result.Pass)
    {
        Guide.Pass(EAttempt::SpectrumStep,Step);
        for(auto& LightSource:Beacons) LightSource->SetVisibility(false);
        bLive=false;Remaining=0;
        Upload(Step==2||Step==3?1:Step,Original);
        if(Step==2)
        {
            Screens[9]->SetVisibility(false);
            Screen(FVector(GateX(2)-13,298,245),92,9);
            ++Step;BeginStep();
            Say(TEXT("光缝已接通   2 / 3"));
        }
        else
        {
            BuildOpening();
            bWaiting=true;
        }
    }
    else
    {
        Applied=Edit;PriorSource=Source;
        Remaining=10.;
        Guide.Miss(EAttempt::SpectrumStep,Step);
        Refresh();
    }
}
void ASpectrumHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    using namespace Spectrum;
    if(bEdit && IsValid(PlayerOwner) && !GetWorld()->bIsTearingDown) Leave(false);
    Super::EndPlay(Reason);
}

// All pointer math is in the 1280 x 720 safe area used by the console.
bool ASpectrumHUD::ReadCursor(FVector2D& P) const
{
    int W,H;PlayerOwner->GetViewportSize(W,H);
    float X,Y;
    if(W<=0 || H<=0 || !PlayerOwner->GetMousePosition(X,Y)) return false;
    P=(FVector2D(X,Y)-FVector2D(W,H)*.5)/FMath::Min(W/1280.,H/720.)+FVector2D(640,360);
    return true;
}
int ASpectrumHUD::MatrixCell(FVector2D P) const
{
    if(P.X<GridX || P.X>=GridX+3*CellW) return INDEX_NONE;
    const int Group=P.Y>=GridY+GridGap?1:0;
    const double Y=P.Y-GridY-Group*GridGap;
    if(Y<0 || Y>=3*CellH) return INDEX_NONE;
    return Group*9+int(Y/CellH)*3+int((P.X-GridX)/CellW);
}
bool ASpectrumHUD::AdjustAt(FVector2D P,int Delta)
{
    const int Index=MatrixCell(P);
    if(Index==INDEX_NONE) return false;
    auto Next=Edit;
    Next.Adjust(Index,Delta);
    if(Next!=Edit)
    {
        Save();
        Edit=Next;
        Refresh();
    }
    return true;
}

void ASpectrumHUD::Press(Spectrum::V At)
{
    using namespace Spectrum;
    Anchor=Cursor=At;
    if(Edit.Selected)
    {
        const V D=At-(V(936,342)+Edit.Offset*3);
        if(D.GetRotated(-Edit.Angle).GetAbsMax()<=192*Edit.Scale)
        {
            DragMode=2;Grab=Edit.Offset;
            return;
        }
    }
    DragMode=1;
}
void ASpectrumHUD::Move(Spectrum::V At)
{
    using namespace Spectrum;
    Cursor=At;
    if(DragMode!=2) return;
    V Delta=Grab+(At-Anchor)/3;
    if(Delta.Size()<5) Delta=V::ZeroVector;
    Delta.X=FMath::Clamp(Delta.X,-224.,120.);
    Delta.Y=FMath::Clamp(Delta.Y,-90.,90.);
    if(Edit.Offset.Equals(Delta,.01)) return;
    if(Edit.Offset.Equals(Grab,.01) && !bSavedDrag){Save();bSavedDrag=true;}
    Edit.Offset=Delta;Refresh();
}
void ASpectrumHUD::Release(Spectrum::V At)
{
    using namespace Spectrum;
    Move(At);
    if(DragMode==1)
    {
        const V Low(FMath::Min(At.X,Anchor.X),FMath::Min(At.Y,Anchor.Y));
        const V High(FMath::Max(At.X,Anchor.X),FMath::Max(At.Y,Anchor.Y));
        if(Low.X<=152 && Low.Y<=150 && High.X>=536 && High.Y>=534)
        {
            Save();
            Edit.Selected=true;
            Edit.Offset=V((344.-936.)/3.,0);Edit.Angle=0;Edit.Scale=1;Edit.Flip=false;
            Refresh();
        }
        else Say(TEXT("选区未包含完整取样板"));
    }
    DragMode=0;bSavedDrag=false;
}
bool ASpectrumHUD::Handle(FKey Key,EInputEvent Event)
{
    using namespace Spectrum;
    if(!bReady) return false;
    const bool Pressed=Event==IE_Pressed || Event==IE_DoubleClick;
    if(Key==EKeys::LeftShift || Key==EKeys::RightShift){bShift=Event!=IE_Released;return false;}
    if(Key==EKeys::LeftControl || Key==EKeys::RightControl){bCtrl=Event!=IE_Released;return false;}
    if(Key==EKeys::Tab)
    {
        if(Pressed && !DragMode){if(bEdit) Leave(true);else Enter();}
        return true;
    }
    if(bWaiting || bDone) return false;
    if(!bEdit && Key==EKeys::MiddleMouseButton)
    {
        if(Pressed){bLive=!bLive;Refresh();}
        return true;
    }
    if(!bEdit && !bLive) return false;
    if(bEdit && Key==EKeys::RightMouseButton)
    {
        if(Pressed) Leave(false);
        return true;
    }
    if(bEdit && Key==EKeys::LeftMouseButton)
    {
        V P;
        if(ReadCursor(P))
        {
            if(Pressed) Press(P);
            else if(Event==IE_Released) Release(P);
        }
        else if(Event==IE_Released) Release(Cursor);
        return true;
    }
    const bool Wheel=Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown;
    const bool Rotate=Key==EKeys::Q || Key==EKeys::E;
    if(!Pressed && !(Rotate && Event==IE_Repeat)) return false;
    if(DragMode) return false;
    if(bEdit && Key==EKeys::Z && (bCtrl||PlayerOwner->IsInputKeyDown(EKeys::LeftControl)||PlayerOwner->IsInputKeyDown(EKeys::RightControl)))
    {
        if(!History.IsEmpty()){Edit=History.Pop();Refresh();}
        return true;
    }
    auto Next=bEdit?Edit:LiveEdit;
    const int Channel=Key==EKeys::One?0:Key==EKeys::Two?1:Key==EKeys::Three?2:Key==EKeys::Four?3:-1;
    if(Key==EKeys::R) Next=FEdit::Default(Step);
    else if(Channel>=0) Next.Channel=Channel;
    else if(Key==EKeys::M) Next.Use(EMix((int(Next.MixId)+1)%int(EMix::Count)));
    else if(Key==EKeys::K) Next.Use(EKernel((int(Next.FilterId)+1)%int(EKernel::Count)));
    else if(Key==EKeys::C && Step>=5)
        Next.Use(Next.MixId==EMix::Difference?EMix::Identity:EMix::Difference);
    else if(Wheel && (bShift||PlayerOwner->IsInputKeyDown(EKeys::LeftShift)||PlayerOwner->IsInputKeyDown(EKeys::RightShift)))
    {
        if(Step>=4) Next.Threshold=FMath::Clamp(Next.Threshold+(Key==EKeys::MouseScrollUp?5:-5),0,255);
        else Say(TEXT("阈值已锁定"));
    }
    else if(bEdit && Wheel)
    {
        V Point;
        if(ReadCursor(Point) && AdjustAt(Point,Key==EKeys::MouseScrollUp?1:-1)) return true;
        if(!Edit.Selected) return false;
        Next.Scale=FMath::Clamp(Next.Scale*(Key==EKeys::MouseScrollUp?1.077:1./1.077),.12,5.);
    }
    else if(bEdit && Edit.Selected && Key==EKeys::F) Next.Flip=!Next.Flip;
    else if(bEdit && Edit.Selected && Rotate)
    {
        if(!Pressed && FPlatformTime::Seconds()<TurnAt) return true;
        Next.Angle=Transfer::TurnStep(Edit.Angle,Key==EKeys::Q?-1:1);
        TurnAt=FPlatformTime::Seconds()+(FMath::Abs(Next.Angle-Edit.Angle)>5.?.18:0.);
    }
    else return false;
    if(Next==(bEdit?Edit:LiveEdit)) return true;
    if(bEdit){Save();Edit=Next;}
    else
    {
        LiveEdit=Next;
        if(Remaining<=0) Edit=Next;
    }
    Refresh();
    return true;
}
