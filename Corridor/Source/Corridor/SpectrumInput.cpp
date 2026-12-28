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
void ASpectrumHUD::Enter(int Plate)
{
    using namespace Spectrum;
    if(bEdit || (Plate<0 && (bWaiting || bDone)) || UGameplayStatics::IsGamePaused(this)) return;
    if(Plate<0 && Remaining<=0)
    {
        if(const TCHAR* Issue=ViewIssue()){Say(Issue);return;}
    }
    if(!UGameplayStatics::SetGamePaused(this,true)) return;
    bEdit=true;bSavedDrag=false;
    Street.Show(false);
    bLiveBefore=bLive;
    Before=Edit;
    StartTime=FPlatformTime::Seconds();NoticeEnd=TurnAt=0;
    History.Reset();bDragging=false;
    if(Plate>=0) Street.Stereo.Begin(Plate);
    else if(Remaining<=0)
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
    if(Plate<0) Refresh();
}
void ASpectrumHUD::Leave(bool Commit)
{
    using namespace Spectrum;
    if(!bEdit) return;
    const bool Submit=Commit && Edit.bPlaced && !bDragging;
    bEdit=false;bDragging=false;bShift=bCtrl=false;
    Street.Show(true);
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->SetIgnoreMoveInput(false);
    PlayerOwner->bShowMouseCursor=false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    UGameplayStatics::SetGamePaused(this,false);
    bLive=bLiveBefore;
    auto& Stereo=Street.Stereo;
    if(Stereo.Active>=0)
    {
        const int Id=Stereo.Active;
        const bool Attempt=Commit && Stereo.Shift && !Stereo.Dragging;
        if(Stereo.Finish(Commit))
        {
            Street.Award(Id);
            Say(FString::Printf(TEXT("已获取  %s"),FSpectrumStreet::Label(Id)));
        }
        else if(Attempt && Stereo.Plates[Id].Misses%3==0)
        {
            Say(TEXT("哼，试着让背景安静一点。"));
            NoticeEnd=FPlatformTime::Seconds()+5.;
        }
        return;
    }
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
    Street.Cleanup();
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
    const V SourceMid(344,342), ReceiverMid(936,342);
    const bool FromSource=(At-SourceMid).GetAbsMax()<=192.;
    const V D=At-(ReceiverMid+Edit.Offset*3);
    const bool FromResult=Edit.bPlaced && D.GetRotated(-Edit.Angle).GetAbsMax()<=192*Edit.Scale;
    if(bDragging || (!FromSource && !FromResult) || MatrixCell(At)!=INDEX_NONE) return;
    Anchor=Cursor=At;
    Grab=FromSource?(SourceMid-ReceiverMid)/3.:Edit.Offset;
    bDragging=true;
}
void ASpectrumHUD::Move(Spectrum::V At)
{
    using namespace Spectrum;
    Cursor=At;
    if(!bDragging || (!bSavedDrag && (At-Anchor).Size()<3.)) return;
    V Delta=Grab+(At-Anchor)/3;
    if(Delta.Size()<5) Delta=V::ZeroVector;
    Delta.X=FMath::Clamp(Delta.X,-224.,120.);
    Delta.Y=FMath::Clamp(Delta.Y,-90.,90.);
    if(bSavedDrag && Edit.Offset.Equals(Delta,.01)) return;
    if(!bSavedDrag){Save();bSavedDrag=true;}
    Edit.Offset=Delta;
    // Overlap of the rotated image and the receiver, including off-centre drops.
    const V Axis=V(1.,0.).GetRotated(Edit.Angle);
    const double Extent=FMath::Abs(Axis.X)+FMath::Abs(Axis.Y);
    const double Half=RasterSize*.5;
    Edit.bPlaced=Delta.GetAbsMax()<Half*(1.+Edit.Scale*Extent)
        && Delta.GetRotated(-Edit.Angle).GetAbsMax()<Half*(Edit.Scale+Extent);
    Refresh();
}
void ASpectrumHUD::Release(Spectrum::V At)
{
    using namespace Spectrum;
    Move(At);
    if(bSavedDrag && !Edit.bPlaced)
    {
        // A missed drop must not destroy a previous placement or count as an attempt.
        Edit=History.Pop();
        Refresh();
    }
    bDragging=false;bSavedDrag=false;
}
bool ASpectrumHUD::Handle(FKey Key,EInputEvent Event)
{
    using namespace Spectrum;
    if(!bReady) return false;
    const bool Pressed=Event==IE_Pressed || Event==IE_DoubleClick;
    if(Key==EKeys::LeftShift || Key==EKeys::RightShift){bShift=Event!=IE_Released;return false;}
    if(Key==EKeys::LeftControl || Key==EKeys::RightControl){bCtrl=Event!=IE_Released;return false;}
    auto& Stereo=Street.Stereo;
    if(Stereo.Active>=0)
    {
        if(Pressed && Key==EKeys::RightMouseButton) Leave(false);
        else if(Pressed && Key==EKeys::Tab && !Stereo.Dragging) Leave(true);
        else if(Pressed && Key==EKeys::R) Stereo.Reset();
        else if(Pressed && Key==EKeys::Z && (bCtrl || PlayerOwner->IsInputKeyDown(EKeys::LeftControl) ||
            PlayerOwner->IsInputKeyDown(EKeys::RightControl))) Stereo.Undo();
        else if(Key==EKeys::LeftMouseButton)
        {
            V P;
            if(ReadCursor(P)) Cursor=P;
            else if(Pressed) return true;
            const V Local=Cursor-Stereo.TopLeft();
            if(Pressed && Local.X>=0 && Local.X<=Stereo.W && Local.Y>=0 && Local.Y<=Stereo.H)
                Stereo.Press(Cursor.X);
            if(Event==IE_Released) Stereo.Release(Cursor.X);
        }
        return Key!=EKeys::Escape;
    }
    if(Pressed && !bEdit && !bLive && Street.Input(Key)) return true;
    if(Key==EKeys::Tab)
    {
        if(Pressed && !bDragging)
        {
            if(bEdit) Leave(true);
            else
            {
                Street.Scan();
                Enter(bLive?-1:Street.Focus);
            }
        }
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
    if(bDragging) return false;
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
        Next.Scale=FMath::Clamp(Next.Scale*(Key==EKeys::MouseScrollUp?1.077:1./1.077),.12,5.);
    }
    else if(bEdit && Key==EKeys::F) Next.Flip=!Next.Flip;
    else if(bEdit && Rotate)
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
