#include "MotionLiftHUD.h"
#include "ChapterRoute.h"
#include "TransferRotation.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Font.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
namespace
{
constexpr double DockTolerance=10.;

// Inner walls authored in Tools/Lab/motion_lift.py. Never keep a projected
// drag outside the bay, even when the cursor ray nearly grazes the floor.
bool InsideLiftBay(const FVector& Point)
{
    return !Point.ContainsNaN() && Point.X>=-100. && Point.X<=2140. && FMath::Abs(Point.Y)<=1200.;
}
}

AMotionLiftHUD::AMotionLiftHUD()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
}

void AMotionLiftHUD::BeginPlay()
{
    Super::BeginPlay();
    AActor* Receiver=nullptr;
    TArray<AActor*> Details;
    for (TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if (It->ActorHasTag(TEXT("LiftShuttle"))) Deck=*It;
        if (It->ActorHasTag(TEXT("LiftElevator"))) Elevator=*It;
        if (It->ActorHasTag(TEXT("LiftGate"))) Gate=*It;
        if (It->ActorHasTag(TEXT("LiftDock"))) Receiver=*It;
        if (It->ActorHasTag(TEXT("DeckDetail")) || It->ActorHasTag(TEXT("GateDetail")) ||
            It->ActorHasTag(TEXT("ElevatorDetail"))) Details.Add(*It);
    }
    ACharacter* Ch=PlayerOwner->GetCharacter();
    if (!Elevator && Deck)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Elevator=GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
            Deck->GetActorLocation()+FVector(-450,0,0),FRotator::ZeroRotator,Params);
        if (Elevator)
        {
            Elevator->Tags.Add(TEXT("LiftElevator"));
            Elevator->SetActorLabel(TEXT("Lift_Elevator_Runtime"));
            if (UStaticMeshComponent* Mesh=Elevator->FindComponentByClass<UStaticMeshComponent>())
            {
                Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
                Mesh->SetMobility(EComponentMobility::Movable);
                Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                Elevator->SetActorScale3D(FVector(1.2,1.3,.17));
            }
        }
    }
    if (!ensure(Deck && Elevator && Gate && Receiver && Ch)) return;
    for (AActor* A:Details)
    {
        AActor* Parent=A->ActorHasTag(TEXT("DeckDetail"))?Deck.Get():
            A->ActorHasTag(TEXT("ElevatorDetail"))?Elevator.Get():Gate.Get();
        A->AttachToActor(Parent,FAttachmentTransformRules::KeepWorldTransform);
    }
    TInlineComponentArray<USkeletalMeshComponent*> Body(Ch);
    for (auto* Mesh:Body)
    {
        Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Mesh->SetHiddenInGame(true);
    }
    Entry=Ch->GetActorLocation();
    PlayerOwner->SetControlRotation(FRotator(9,0,0));
    Home=Deck->GetActorLocation();
    CycleOrigin=Home;
    ElevatorHome=Elevator->GetActorLocation();
    SourceOrigin=ElevatorHome+FVector(0,0,22);
    TrackOrigin=SourceOrigin;
    Stroke=SourceStroke;
    TransferStage=0;
    Closed=Gate->GetActorLocation();
    Dock=Receiver->GetActorLocation();
    Dock.X-=Deck->GetActorScale3D().X*50.+4.;
    Dock.Z=Home.Z;
    Ch->GetCharacterMovement()->AddTickPrerequisiteActor(this);
    Face=NewObject<UFont>(this);
    Face->FontCacheType=EFontCacheType::Runtime;
    Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Emplace(FName("Medium"),
        FPaths::ProjectContentDir()/TEXT("GuideFonts/NotoSC-Medium.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    PathEnd=1.;
    Clock=0.;
    ElevatorClock=4.;
    bReady=true;
}

const TCHAR* AMotionLiftHUD::PlanTransfer(FVector& Travel) const
{
    Travel=FVector::ZeroVector;
    const bool Across=TransferStage==0;
    const FVector Axis=Across?FVector::ForwardVector:FVector::RightVector;
    const FVector Candidate=Preview();
    const FVector End=TrackOrigin+Candidate;
    const FVector Start=Deck->GetActorLocation();
    if (!InsideLiftBay(TrackOrigin) || !InsideLiftBay(End)) return TEXT("轨迹超出操作范围");
    const double Along=Candidate|Axis;
    if (FMath::Abs(Along)<50. || (Candidate-Axis*Along).Size()>=DockTolerance)
        return TEXT("轨迹方向不符");

    // Only validate the edited axis. The other coordinate comes from the
    // actual carrier and must already be aligned before the second transfer.
    if (!Across && FMath::Abs(Start.X-Dock.X)>=DockTolerance)
        return TEXT("承载台尚未横向到位");
    const double Distance=(Dock-Start)|Axis;
    if (Across ? FMath::Abs(End.X-Dock.X)>=DockTolerance : FMath::Abs(End.Y-Dock.Y)>=DockTolerance)
        return TEXT("轨迹终点未对齐");
    if (Distance*Along<=0. || FMath::Abs(Distance)<50.) return TEXT("轨迹方向不符");

    // Snap the validated endpoint to the receiver so independent tolerances
    // cannot compound. No drag distance is ever passed to the motor.
    Travel=Axis*Distance;
    return nullptr;
}

void AMotionLiftHUD::RestartCycle(const FVector& Delta)
{
    CycleOrigin=Deck->GetActorLocation();
    Clock=0.;
    PlatformStroke=FVector(Delta.X,Delta.Y,0.);
    // The carrier route is the authored puzzle path. Decorative rails and
    // floor trims elsewhere in the bay must not shorten it during the sweep.
    // Physical blocking remains handled by the platform and gate contacts.
    PathEnd=1.;
    bPlaced=true;
    UE_LOG(LogTemp,Display,TEXT("Platform stroke %s length %.2f clearance %.3f"),*PlatformStroke.ToString(),PlatformStroke.Size(),PathEnd);
}

void AMotionLiftHUD::Respawn()
{
    auto* Ch=PlayerOwner->GetCharacter();
    Ch->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    Ch->GetCharacterMovement()->StopMovementImmediately();
    Ch->SetActorLocation(Entry,false,nullptr,ETeleportType::TeleportPhysics);
    PlayerOwner->SetControlRotation(FRotator(9,0,0));
    if (bDocked)
    {
        bDocked=bComplete=false;
        Gate->SetActorLocation(Closed);
        DoorTime=0.;
    }
    Clock=0.;
    Deck->SetActorLocation(Home);
    CycleOrigin=Home;
    Elevator->SetActorLocation(ElevatorHome);
    ElevatorClock=4.;
    TrackOrigin=SourceOrigin;
    Stroke=SourceStroke;
    PlatformStroke=FVector::ZeroVector;
    TransferStage=0;
    bPlaced=bDocked=bComplete=false;
}

void AMotionLiftHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!bReady || bEdit || !PlayerOwner || !PlayerOwner->GetCharacter()) return;
    auto* Ch=PlayerOwner->GetCharacter();
    const FVector P=Ch->GetActorLocation();
    if (P.Z< -125.) { Guide.Miss(EAttempt::LiftRide); Respawn(); return; }
    ElevatorClock=FMath::Fmod(ElevatorClock+Dt,13.);
    const double ElevatorPhase=ElevatorClock;
    const double ElevatorMove=FMath::SmoothStep(3.2,7.2,ElevatorPhase)-FMath::SmoothStep(9.,13.,ElevatorPhase);
    Elevator->SetActorLocation(ElevatorHome+SourceStroke*ElevatorMove);
    if (bDocked)
    {
        DoorTime+=Dt;
        Gate->SetActorLocation(Closed+FVector(0,0,320.*FMath::SmoothStep(0.,1.5,DoorTime)));
        if (!bComplete && P.X>Closed.X+38. && FMath::Abs(P.Y-Closed.Y)<130.)
        {
            bComplete=true;
#if WITH_DEV_AUTOMATION_TESTS
            // The standalone lift regression still needs its reset check after crossing.
            if (FParse::Param(FCommandLine::Get(),TEXT("LiftCheck")) &&
                !FParse::Param(FCommandLine::Get(),TEXT("ChapterCheck"))) return;
#endif
            ChapterOne::Advance(this);
        }
        return;
    }
    if (!bPlaced) return;
    Clock=FMath::Fmod(Clock+Dt,13.);
    const double Phase=FMath::SmoothStep(3.2,7.2,Clock)-FMath::SmoothStep(9.,13.,Clock);
    Deck->SetActorLocation(CycleOrigin+PlatformStroke*(PathEnd*Phase));
    // Only the actual passenger and the actual receiving shoe operate the lock.
    if (Phase>=1. && Ch->GetMovementBaseObject()==Deck->GetRootComponent() &&
        FVector::Dist(Deck->GetActorLocation(),Dock)<DockTolerance)
    {
        Guide.Pass(EAttempt::LiftAcross);
        Guide.Pass(EAttempt::LiftForward);
        Guide.Pass(EAttempt::LiftRide);
        bDocked=true;
        UE_LOG(LogTemp,Display,TEXT("Lift passenger reached receiver"));
    }
}

void AMotionLiftHUD::EnterEdit()
{
    if (bEdit || bDocked || TransferStage>=2 || UGameplayStatics::IsGamePaused(this)) return;
    if (!UGameplayStatics::SetGamePaused(this,true)) return;
    bEdit=true;
    bDrawing=bDragging=bCtrl=false;
    Selection={};
    History.Reset();
    // After the first transfer, edit the persistent trajectory on the
    // carrier. It remains available for the top-view front/back transfer.
    if (bPlaced && PlatformStroke.SizeSquared()>1.)
    {
        TrackOrigin=Deck->GetActorLocation()+FVector(0,0,22);
        Stroke=PlatformStroke;
    }
    else
    {
        TrackOrigin=SourceOrigin;
        Stroke=SourceStroke;
    }
    Selection.Origin=TrackOrigin;
    SnapUntil=MessageEnd=0.;
    int W,H;
    PlayerOwner->GetViewportSize(W,H);
    FrameSize=FVector2D(W,H);
    FVector Eye;
    FRotator View;
    PlayerOwner->PlayerCameraManager->GetCameraViewPoint(Eye,View);
    // Two physical planes share a single hinge line. Choose the visible face
    // at exposure and keep its basis for this entire edit. No depth projection.
    const FVector Sight=View.Vector();
    bPlan=FMath::Abs(Sight.Z)>FMath::Abs(Sight.X) && Sight.Z<0.;
    PlaneNormal=bPlan?FVector::UpVector:
        (FMath::Abs(Sight.Y)>=FMath::Abs(Sight.X)?FVector::RightVector:FVector::ForwardVector);
    if (((Eye-Origin())|PlaneNormal)<0.) PlaneNormal=-PlaneNormal;
    const FVector Middle=Origin()+Stroke*.5;
    const bool Facing=FMath::Abs((Eye-Middle).GetSafeNormal()|PlaneNormal)>.42;
    bInPlane=Facing && FMath::Abs(Stroke|PlaneNormal)<.01;
    PlayerOwner->SetIgnoreMoveInput(true);
    PlayerOwner->SetIgnoreLookInput(true);
    PlayerOwner->bShowMouseCursor=true;
    PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
    PlayerOwner->SetMouseLocation(W/2,H/2);
}

FVector AMotionLiftHUD::Preview() const
{
    if (!Selection.Selected || !bInPlane) return Stroke;
    return FQuat(PlaneNormal,FMath::DegreesToRadians(Selection.Angle)).RotateVector(Stroke);
}

void AMotionLiftHUD::ExitEdit(bool Apply)
{
    if (!bEdit) return;
    if (Apply && !bDrawing && !bDragging && Selection.Selected && bInPlane)
    {
        const auto Step=TransferStage==0?EAttempt::LiftAcross:EAttempt::LiftForward;
        FVector Travel;
        if (const TCHAR* Issue=PlanTransfer(Travel))
        {
            Guide.Miss(Step);
            Message=Issue;
            MessageEnd=FPlatformTime::Seconds()+1.7;
        }
        else
        {
            TrackOrigin=Deck->GetActorLocation()+FVector(0,0,22);
            Stroke=Travel;
            RestartCycle(Travel);
            Guide.Pass(Step);
            ++TransferStage;
            UE_LOG(LogTemp,Display,TEXT("Transferred %s platform path origin=%s stroke=%s target=%s"),
                TransferStage==1?TEXT("left-right"):TEXT("front-back"),
                *TrackOrigin.ToString(),*PlatformStroke.ToString(),*(TrackOrigin+PlatformStroke).ToString());
        }
    }
    bEdit=bDrawing=bDragging=bCtrl=false;
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->SetIgnoreMoveInput(false);
    PlayerOwner->bShowMouseCursor=false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    UGameplayStatics::SetGamePaused(this,false);
}

void AMotionLiftHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bEdit && IsValid(PlayerOwner) && !GetWorld()->bIsTearingDown) ExitEdit(false);
    Super::EndPlay(Reason);
}

void AMotionLiftHUD::StartBox(FVector2D Pixel)
{
    History.Add(Selection);
    bDrawing=true;
    Selection={};
    Selection.Origin=TrackOrigin;
    Selection.Start=Selection.End=Pixel;
    MessageEnd=0;
}

void AMotionLiftHUD::FinishBox(FVector2D Pixel)
{
    if (!bDrawing) return;
    Selection.End=Pixel;
    bDrawing=false;
    FBox2D Bounds(ForceInit);
    Bounds+=Selection.Start;
    Bounds+=Selection.End;
    FVector2D A,B;
    Selection.Selected=bInPlane && Bounds.GetSize().GetMin()>3. &&
        PlayerOwner->ProjectWorldLocationToScreen(Origin(),A) &&
        PlayerOwner->ProjectWorldLocationToScreen(Origin()+Stroke,B) &&
        Bounds.IsInside(A) && Bounds.IsInside(B) && (B-A).Size()>20.;
    if (Selection.Selected) Selection.Origin=TrackOrigin;
    if (!Selection.Selected)
    {
        Message=bInPlane?TEXT("请框住整条轨迹"):TEXT("换个角度，让轨迹落在取景平面上");
        MessageEnd=FPlatformTime::Seconds()+1.7;
    }
}

bool AMotionLiftHUD::CursorOnTrack(FVector2D Pixel) const
{
    FVector2D A,B;
    if (!PlayerOwner->ProjectWorldLocationToScreen(TrackOrigin,A) ||
        !PlayerOwner->ProjectWorldLocationToScreen(TrackOrigin+Preview(),B)) return false;
    const FVector2D D=B-A;
    const double Den=D.SizeSquared();
    const double T=Den>1.?FMath::Clamp(((Pixel-A)|D)/Den,0.,1.):0.;
    return (Pixel-(A+D*T)).SizeSquared()<32.*32.;
}

bool AMotionLiftHUD::WorldOnHorizontalPlane(FVector2D Pixel,FVector& World) const
{
    FVector RayOrigin,RayDirection;
    if (!PlayerOwner->DeprojectScreenPositionToWorld(Pixel.X,Pixel.Y,RayOrigin,RayDirection)) return false;
    if (FMath::Abs(RayDirection.Z)>=.0001)
    {
        const double T=(Deck->GetActorLocation().Z+22.-RayOrigin.Z)/RayDirection.Z;
        if (T>=0.)
        {
            World=RayOrigin+RayDirection*T;
            return true;
        }
    }
    // A side view sends a nearly horizontal ray and cannot hit the deck plane
    // reliably. Intersect the camera-facing plane through the current stroke
    // instead. The resulting delta still gets flattened to the deck plane by
    // FinishDrag, while the drag itself can cross from the elevator to the
    // carrier in world X/Y.
    const FVector ViewNormal=PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector();
    const FVector PlanePoint=TrackOrigin+Preview()*.5;
    const double Den=RayDirection|ViewNormal;
    if (FMath::Abs(Den)<.0001) return false;
    const double T=((PlanePoint-RayOrigin)|ViewNormal)/Den;
    if (T<0.) return false;
    World=RayOrigin+RayDirection*T;
    return true;
}

bool AMotionLiftHUD::BeginDrag(FVector2D Pixel)
{
    if (bDragging || !Selection.Selected || !CursorOnTrack(Pixel) ||
        !WorldOnHorizontalPlane(Pixel,DragStartWorld)) return false;
    History.Add(Selection);
    DragStartPixel=Pixel;
    bDragging=true;
    return true;
}

void AMotionLiftHUD::FinishDrag(FVector2D Pixel)
{
    if (!bDragging) return;
    FVector World;
    if (WorldOnHorizontalPlane(Pixel,World))
    {
        const FVector Delta=World-DragStartWorld;
        const FVector NewOrigin=TrackOrigin+FVector(Delta.X,Delta.Y,0.);
        if (!InsideLiftBay(NewOrigin) || !InsideLiftBay(NewOrigin+Preview()))
        {
            Undo();
            Message=TEXT("轨迹超出操作范围");
            MessageEnd=FPlatformTime::Seconds()+1.7;
            return;
        }
        TrackOrigin=NewOrigin;
        Selection.Origin=TrackOrigin;
        FVector2D A,B;
        if (PlayerOwner->ProjectWorldLocationToScreen(TrackOrigin,A) &&
            PlayerOwner->ProjectWorldLocationToScreen(TrackOrigin+Preview(),B))
        {
            Selection.Start=FVector2D(FMath::Min(A.X,B.X)-18.,FMath::Min(A.Y,B.Y)-18.);
            Selection.End=FVector2D(FMath::Max(A.X,B.X)+18.,FMath::Max(A.Y,B.Y)+18.);
        }
    }
    bDragging=false;
}

void AMotionLiftHUD::Undo()
{
    if (!History.IsEmpty())
    {
        Selection=History.Pop();
        TrackOrigin=Selection.Origin.IsNearlyZero()?TrackOrigin:Selection.Origin;
    }
    bDrawing=bDragging=false;
    SnapUntil=MessageEnd=0.;
}

bool AMotionLiftHUD::Handle(FKey Key,EInputEvent Event)
{
    if (!bReady) return false;
    const bool Press=Event==IE_Pressed;
    if (Key==EKeys::Tab)
    {
        if (Press)
        {
            if (bEdit) ExitEdit(true);
            else EnterEdit();
        }
        return true;
    }
    if (!bEdit)
    {
        if (Press && Key==EKeys::R)
        {
            Respawn();
            return true;
        }
        return false;
    }
    if (Key==EKeys::LeftControl || Key==EKeys::RightControl)
    {
        bCtrl=Event!=IE_Released;
        return false;
    }
    if (Key==EKeys::RightMouseButton || Key==EKeys::Escape)
    {
        if (Press) ExitEdit(false);
        return true;
    }
    if (Key==EKeys::LeftMouseButton)
    {
        float X,Y;
        if (PlayerOwner->GetMousePosition(X,Y))
        {
            const FVector2D Pixel(X,Y);
            if (Press && BeginDrag(Pixel)) return true;
            if ((Press || Event==IE_DoubleClick) && !bDragging) StartBox(Pixel);
            if (Event==IE_Released)
            {
                if (bDragging) FinishDrag(Pixel);
                else FinishBox(Pixel);
            }
        }
        else if (Event==IE_Released && bDragging) FinishDrag(DragStartPixel);
        else if (Event==IE_Released && bDrawing) Undo();
        return true;
    }
    if (Press && Key==EKeys::Z && (bCtrl || PlayerOwner->IsInputKeyDown(EKeys::LeftControl) ||
        PlayerOwner->IsInputKeyDown(EKeys::RightControl))) { Undo(); return true; }
    if (Press && Key==EKeys::R)
    {
        if (bDragging || bDrawing) Undo();
        History.Add(Selection);
        Selection={};
        TrackOrigin=bPlaced?Deck->GetActorLocation()+FVector(0,0,22):SourceOrigin;
        Selection.Origin=TrackOrigin;
        bDrawing=bDragging=false;
        SnapUntil=MessageEnd=0.;
        return true;
    }
    if (Key==EKeys::Q || Key==EKeys::E)
    {
        if (Selection.Selected && !bDrawing && !bDragging && (Press || Event==IE_Repeat))
        {
            const double Now=FPlatformTime::Seconds();
            if (!Press && Now<SnapUntil) return true;
            History.Add(Selection);
            const double Before=Selection.Angle;
            Selection.Angle=Transfer::TurnStep(Before,Key==EKeys::Q?-1:1);
            SnapUntil=FMath::Abs(Before-Selection.Angle)>5.?Now+.18:0.;
        }
        return true;
    }
    if (Event==IE_Released) return false;
    return true;
}
