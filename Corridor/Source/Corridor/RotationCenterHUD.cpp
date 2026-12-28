#include "RotationCenterHUD.h"
#include "ChapterRoute.h"
#include "TimerManager.h"

#include "CanvasItem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace RotationCenter
{
constexpr float PivotTolerance = 72.f;
constexpr float TipRadius = 410.f;
constexpr float EditMinX = -720.f;
constexpr float EditMaxX = 720.f;
constexpr float EditMinY = -420.f;
constexpr float EditMaxY = 520.f;
}

ARotationCenterHUD::ARotationCenterHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void ARotationCenterHUD::BeginPlay()
{
    Super::BeginPlay();

    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor* Actor = *It;
        if (Actor->ActorHasTag(TEXT("RotationArm"))) Arm = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationArmTip"))) ArmTip = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationCenter"))) PivotMarker = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationFan"))) FanHub = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationBattery"))) Battery = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationReceiver"))) Receiver = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationGate"))) Gate = Actor;
        else if (Actor->ActorHasTag(TEXT("RotationPillar"))) Pillar = Actor;
    }

    if (!ensure(Arm && ArmTip && PivotMarker && FanHub && Battery && Receiver && Gate && PlayerOwner))
        return;

    ArmHome = Arm->GetActorLocation();
    TipHome = ArmTip->GetActorLocation();
    BatteryHome = Battery->GetActorLocation();
    Pivot = PivotMarker->GetActorLocation();
    InitialPivot = Pivot;
    TargetPivot = TipHome;
    ReceiverHome = Receiver->GetActorLocation();
    GateHome = Gate->GetActorLocation();

    Face = NewObject<UFont>(this);
    Face->FontCacheType = EFontCacheType::Runtime;
    auto& Faces = Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
    Faces.Emplace(FName(TEXT("Medium")), FPaths::ProjectContentDir() / TEXT("GuideFonts/NotoSC-Medium.ttf"),
        EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
    Faces.Emplace(FName(TEXT("Bold")), FPaths::ProjectContentDir() / TEXT("GuideFonts/NotoSC-Bold.ttf"),
        EFontHinting::Default, EFontLoadingPolicy::LazyLoad);

    ApplyTransform(0.);
    EvaluateRoute(0.);
    bReady = true;
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(), TEXT("ChapterCheck")))
    {
        FTimerHandle Test;
        GetWorldTimerManager().SetTimer(Test, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            FVector2D A, B;
            EnterEdit();
            ExitEdit(true);
            ensureAlways(!bComplete);
            Handle(EKeys::F, IE_Pressed);
            EnterEdit();
            if (ensureAlways(Project(Pivot, A) && Project(TargetPivot, B)))
            {
                StartDrag(A);
                UpdateDrag(B);
                FinishDrag();
            }
            Handle(EKeys::M, IE_Pressed);
            ExitEdit(true);
            ensureAlways(bComplete && !UGameplayStatics::IsGamePaused(this) &&
                !PlayerOwner->IsMoveInputIgnored() && !PlayerOwner->IsLookInputIgnored());
        }), .55f, false);
    }
#endif
}

void ARotationCenterHUD::ApplyTransform(double Angle)
{
    if (!Arm || !ArmTip || !Battery || !PivotMarker) return;

    const double Direction = bMirrored ? -1. : 1.;
    const double Theta = Angle * Direction;
    const FQuat Rotation(FVector::UpVector, Theta);
    const auto RotateAroundPivot = [&](const FVector& World) -> FVector
    {
        return Pivot + Rotation.RotateVector(World - Pivot);
    };

    Arm->SetActorLocation(RotateAroundPivot(ArmHome));
    Arm->SetActorRotation(FRotator(0., FMath::RadiansToDegrees(Theta), 0.));
    ArmTip->SetActorLocation(RotateAroundPivot(TipHome));
    ArmTip->SetActorRotation(FRotator(0., FMath::RadiansToDegrees(Theta), 0.));
    Battery->SetActorLocation(RotateAroundPivot(BatteryHome));
    Battery->SetActorRotation(FRotator(0., FMath::RadiansToDegrees(Theta), 0.));
    PivotMarker->SetActorLocation(Pivot);
    if (FanHub) FanHub->SetActorRotation(FRotator(0., FMath::RadiansToDegrees(Clock * .75), 0.));
}

void ARotationCenterHUD::EvaluateRoute(double Angle)
{
    if (!Arm || !ArmTip) return;
    const double Direction = bMirrored ? -1. : 1.;
    const FQuat Rotation(FVector::UpVector, Angle * Direction);
    const FVector Tip = Pivot + Rotation.RotateVector(TipHome - Pivot);
    const FVector OppositeHome = ArmHome + (ArmHome - TipHome);
    const FVector Opposite = Pivot + Rotation.RotateVector(OppositeHome - Pivot);
    bCollision = false;
    if (Pillar)
    {
        const FVector PillarCenter = Pillar->GetActorLocation();
        const float Radius = FMath::Max(92.f, Pillar->GetComponentsBoundingBox(true).GetExtent().GetMax() * .34f);
        bCollision = FMath::PointDistToSegment(PillarCenter, Tip, Opposite) < Radius;
    }
}

bool ARotationCenterHUD::Project(FVector World, FVector2D& Pixel) const
{
    return PlayerOwner && PlayerOwner->ProjectWorldLocationToScreen(World, Pixel, true);
}

bool ARotationCenterHUD::WorldOnHorizontalPlane(FVector2D Pixel, FVector& World) const
{
    if (!PlayerOwner || !PlayerOwner->PlayerCameraManager) return false;
    FVector RayOrigin, RayDirection;
    if (!PlayerOwner->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, RayOrigin, RayDirection) ||
        FMath::IsNearlyZero(RayDirection.Z)) return false;
    const double T = (Pivot.Z - RayOrigin.Z) / RayDirection.Z;
    if (T < 0.) return false;
    World = RayOrigin + RayDirection * T;
    return true;
}

bool ARotationCenterHUD::IsTargetPivot() const
{
    return FVector::Dist2D(Pivot, TargetPivot) <= RotationCenter::PivotTolerance;
}

void ARotationCenterHUD::Note(const FString& Text, double Seconds)
{
    Message = Text;
    MessageEnd = FPlatformTime::Seconds() + Seconds;
}

void ARotationCenterHUD::OpenGate()
{
    if (!Gate) return;
    Gate->SetActorLocation(GateHome + FVector(0., 0., 260.));
}

void ARotationCenterHUD::EnterEdit()
{
    if (!bReady || bEdit || bComplete || UGameplayStatics::IsGamePaused(this)) return;
    if (!UGameplayStatics::SetGamePaused(this, true)) return;

    bEdit = true;
    bDragging = false;
    History.Reset();
    int W = 0, H = 0;
    PlayerOwner->GetViewportSize(W, H);
    FrameSize = FVector2D(W, H);
    PlayerOwner->SetIgnoreMoveInput(true);
    PlayerOwner->SetIgnoreLookInput(true);
    PlayerOwner->bShowMouseCursor = true;
    PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
}

void ARotationCenterHUD::ExitEdit(bool Apply)
{
    if (!bEdit) return;

    if (Apply && !bDragging)
    {
        if (!bSynced)
        {
            Note(TEXT("先按 F 同步风扇旋转"));
        }
        else if (!IsTargetPivot())
        {
            Note(TEXT("旋转中心仍在机械臂中点，够不到接收端"));
        }
        else if (!bMirrored)
        {
            Note(TEXT("柱体挡住正向轨迹，用 M 镜像旋转方向"));
        }
        else
        {
            bComplete = true;
            ApplyTransform(.34);
            EvaluateRoute(.34);
            Battery->SetActorLocation(ReceiverHome);
            OpenGate();
            Note(TEXT("旋转中心已改变   /   即将进入终关"), 3.2);
        }
    }

    bEdit = false;
    bDragging = false;
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->SetIgnoreMoveInput(false);
    PlayerOwner->bShowMouseCursor = false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    UGameplayStatics::SetGamePaused(this, false);
    if (bComplete) ChapterOne::FinishStation(this);
}

void ARotationCenterHUD::ResetRoute()
{
    Pivot = InitialPivot;
    bSynced = false;
    bMirrored = false;
    bComplete = false;
    Clock = 0.;
    PreviewAngle = 0.;
    Gate->SetActorLocation(GateHome);
    Battery->SetActorLocation(BatteryHome);
    ApplyTransform(0.);
    EvaluateRoute(0.);
    Note(TEXT("旋转中心已复位"));
}

void ARotationCenterHUD::Undo()
{
    if (History.Num() == 0) return;
    Pivot = History.Last();
    History.Pop();
    ApplyTransform(0.);
    EvaluateRoute(0.);
}

int ARotationCenterHUD::PickPivot(FVector2D Pixel) const
{
    FVector2D Center;
    if (Project(Pivot, Center) && FVector2D::Distance(Center, Pixel) < 46.)
        return 1;
    return 0;
}

void ARotationCenterHUD::StartDrag(FVector2D Pixel)
{
    if (!bEdit || PickPivot(Pixel) == 0) return;
    History.Add(Pivot);
    DragStartPixel = Pixel;
    DragStartPivot = Pivot;
    bDragging = true;
}

void ARotationCenterHUD::UpdateDrag(FVector2D Pixel)
{
    if (!bDragging) return;
    FVector World;
    if (!WorldOnHorizontalPlane(Pixel, World)) return;
    Pivot = World;
    Pivot.X = FMath::Clamp(Pivot.X, RotationCenter::EditMinX, RotationCenter::EditMaxX);
    Pivot.Y = FMath::Clamp(Pivot.Y, RotationCenter::EditMinY, RotationCenter::EditMaxY);
    ApplyTransform(0.);
    EvaluateRoute(0.);
}

void ARotationCenterHUD::FinishDrag()
{
    bDragging = false;
}

bool ARotationCenterHUD::Handle(FKey Key, EInputEvent Event)
{
    const bool Press = Event == IE_Pressed || Event == IE_Repeat;
    if (Key == EKeys::Tab && Press)
    {
        if (bEdit) ExitEdit(true);
        else EnterEdit();
        return true;
    }
    if (Key == EKeys::F && Press && !bEdit && !bComplete)
    {
        bSynced = true;
        Note(TEXT("风扇运动已复制到机械臂   /   可调整旋转中心"));
        return true;
    }
    if (Key == EKeys::M && Press && !bComplete)
    {
        bMirrored = !bMirrored;
        Note(bMirrored ? TEXT("已镜像旋转方向") : TEXT("已恢复正向旋转"));
        return true;
    }
    if (Key == EKeys::R && Press && !bComplete)
    {
        ResetRoute();
        return true;
    }
    if (!bEdit) return false;
    if ((Key == EKeys::RightMouseButton || Key == EKeys::Escape) && Press)
    {
        ExitEdit(false);
        return true;
    }
    if (Key == EKeys::LeftMouseButton)
    {
        float X = 0.f, Y = 0.f;
        if (PlayerOwner->GetMousePosition(X, Y))
        {
            if (Event == IE_Pressed) StartDrag(FVector2D(X, Y));
            else if (Event == IE_Released) FinishDrag();
        }
        return true;
    }
    if (Key == EKeys::Z && Press &&
        (PlayerOwner->IsInputKeyDown(EKeys::LeftControl) || PlayerOwner->IsInputKeyDown(EKeys::RightControl)))
    {
        Undo();
        return true;
    }
    return true;
}

void ARotationCenterHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bReady || !PlayerOwner) return;
    if (!bEdit) ChapterOne::RecoverAtStation(PlayerOwner.Get());

    if (bEdit)
    {
        int W = 0, H = 0;
        PlayerOwner->GetViewportSize(W, H);
        if (FrameSize != FVector2D(W, H))
        {
            ExitEdit(false);
            Note(TEXT("窗口尺寸已变化，请重新取景"), 2.);
            return;
        }
        if (bDragging)
        {
            float X = 0.f, Y = 0.f;
            if (PlayerOwner->GetMousePosition(X, Y)) UpdateDrag(FVector2D(X, Y));
        }
        return;
    }

    if (!bSynced || bComplete) return;
    Clock += DeltaSeconds;
    PreviewAngle = FMath::Sin(Clock * .7) * .42;
    ApplyTransform(PreviewAngle);
    EvaluateRoute(PreviewAngle);
}

void ARotationCenterHUD::DrawRoute(double Scale)
{
    if (!Canvas) return;
    using V = FVector2D;
    FVector2D A, B, C, R;
    if (!Project(ArmTip->GetActorLocation(), A) ||
        !Project(Arm->GetActorLocation() + (Arm->GetActorLocation() - ArmTip->GetActorLocation()), B) ||
        !Project(Pivot, C) || !Project(ReceiverHome, R)) return;

    const FLinearColor Ink(.002f, .014f, .024f, .92f);
    const FLinearColor Route = bCollision ? FLinearColor(1.f, .22f, .08f, .98f) :
        FLinearColor(1.f, .58f, .08f, .98f);
    DrawLine(A.X, A.Y, B.X, B.Y, Ink, FMath::Max(4., 10. * Scale));
    DrawLine(A.X, A.Y, B.X, B.Y, Route, FMath::Max(2., 5. * Scale));
    DrawRect(FLinearColor(.04f, .82f, 1.f, .9f), C.X - 11 * Scale, C.Y - 11 * Scale,
        22 * Scale, 22 * Scale);
    DrawRect(FLinearColor(.8f, .9f, 1.f, .95f), C.X - 5 * Scale, C.Y - 5 * Scale,
        10 * Scale, 10 * Scale);
    DrawRect(FLinearColor(1.f, .56f, .08f, .95f), R.X - 14 * Scale, R.Y - 14 * Scale,
        28 * Scale, 28 * Scale);
    DrawRect(FLinearColor(.02f, .08f, .12f, .88f), R.X - 8 * Scale, R.Y - 8 * Scale,
        16 * Scale, 16 * Scale);
}

void ARotationCenterHUD::DrawEditor(double Scale)
{
    using V = FVector2D;
    const double W = Canvas->SizeX;
    const double H = Canvas->SizeY;
    const FLinearColor Ink(.002f, .012f, .024f, .94f);
    const FLinearColor Ice(.04f, .82f, 1.f, .96f);
    const FLinearColor Gold(1.f, .56f, .08f, .98f);
    const FLinearColor Red(1.f, .18f, .08f, .98f);
    const FLinearColor White(.83f, .93f, 1.f, .96f);
    auto Text = [&](V P, const FString& S, int Pt, FLinearColor Color)
    {
        FSlateFontInfo Font(Face.Get(), FMath::Max(9, FMath::RoundToInt(Pt * Scale)), TEXT("Medium"));
        FCanvasTextItem Item(P, FText::FromString(S), Font, Color);
        Item.bCentreX = true;
        Item.bCentreY = true;
        Item.EnableShadow(FLinearColor::Black, V(1, 1));
        Canvas->DrawItem(Item);
    };

    FVector2D C, T, R;
    Project(Pivot, C);
    Project(TargetPivot, T);
    Project(ReceiverHome, R);
    DrawRect(Gold, T.X - 13 * Scale, T.Y - 13 * Scale, 26 * Scale, 26 * Scale);
    DrawRect(Ice, C.X - 11 * Scale, C.Y - 11 * Scale, 22 * Scale, 22 * Scale);
    Text(C + V(0, -30 * Scale), TEXT("旋转中心"), 13, Ice);
    Text(T + V(0, 30 * Scale), TEXT("机械臂端点"), 12, Gold);
    DrawLine(C.X, C.Y, T.X, T.Y, Ice, 1.5);
    DrawRect(Ink, (W - 1260 * Scale) * .5, H - 100 * Scale, 1260 * Scale, 84 * Scale);
    DrawRect(Ice, (W - 1260 * Scale) * .5, H - 100 * Scale, 1260 * Scale, 1.5 * Scale);
    const double Left = (W - 1260 * Scale) * .5;
    Text(V(Left + 130 * Scale, H - 76 * Scale), TEXT("B7   改变旋转中心"), 14, Gold);
    Text(V(W * .5, H - 76 * Scale),
        bCollision ? TEXT("柱体阻挡   /   需要镜像轨迹") : TEXT("轨迹清晰   /   可确认"),
        14, bCollision ? Red : White);
    Text(V(Left + 1110 * Scale, H - 76 * Scale), bDragging ? TEXT("拖动旋转中心") : TEXT("时间冻结"), 14, Ice);
    Text(V(Left + 140 * Scale, H - 43 * Scale), TEXT("左键拖动中心"), 13, White);
    Text(V(Left + 370 * Scale, H - 43 * Scale), TEXT("Ctrl + Z 撤销"), 13, White);
    Text(V(Left + 600 * Scale, H - 43 * Scale), TEXT("Tab 确认"), 13, White);
    Text(V(Left + 820 * Scale, H - 43 * Scale), TEXT("右键取消"), 13, White);
    Text(V(Left + 1030 * Scale, H - 43 * Scale), TEXT("M 镜像"), 13, White);
    if (FPlatformTime::Seconds() < MessageEnd)
    {
        DrawRect(Ink, W * .5 - 320 * Scale, H - 150 * Scale, 640 * Scale, 38 * Scale);
        Text(V(W * .5, H - 131 * Scale), Message, 15, Gold);
    }
}

void ARotationCenterHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!bReady || !Canvas) return;
    const double Scale = FMath::Min(Canvas->SizeX / 1440., Canvas->SizeY / 810.);
    DrawRoute(Scale);
    if (bEdit) DrawEditor(Scale);

    using V = FVector2D;
    const FLinearColor Ink(.002f, .014f, .024f, .92f);
    const FLinearColor Ice(.04f, .82f, 1.f, .96f);
    const FLinearColor Gold(1.f, .56f, .08f, .98f);
    const FLinearColor Red(1.f, .18f, .08f, .98f);
    const double W = Canvas->SizeX;
    DrawRect(Ink, 42 * Scale, 43 * Scale, 390 * Scale, 43 * Scale);
    DrawRect(Ice, 42 * Scale, 43 * Scale, 3 * Scale, 43 * Scale);
    FSlateFontInfo Font(Face.Get(), FMath::Max(9, FMath::RoundToInt(14 * Scale)), TEXT("Medium"));
    const FString Status = bComplete ? TEXT("B7   ROTATION STABLE") :
        !bSynced ? TEXT("B7   COPY FAN MOTION") :
        bMirrored ? TEXT("B7   MIRRORED ROTATION") : TEXT("B7   CENTER OFFSET");
    FCanvasTextItem Item(V(80 * Scale, 57 * Scale), FText::FromString(Status), Font,
        bComplete ? Ice : bCollision ? Red : Gold);
    Item.EnableShadow(FLinearColor::Black, V(1, 1));
    Canvas->DrawItem(Item);
    FCanvasTextItem Hint(V(W - 300 * Scale, 57 * Scale),
        FText::FromString(bComplete ? TEXT("PATH STABLE") : TEXT("F 同步   Tab 编辑")), Font, Ice);
    Hint.EnableShadow(FLinearColor::Black, V(1, 1));
    Canvas->DrawItem(Hint);
    if (FPlatformTime::Seconds() < MessageEnd)
    {
        DrawRect(Ink, W * .5 - 270 * Scale, Canvas->SizeY - 145 * Scale, 540 * Scale, 38 * Scale);
        FCanvasTextItem Notice(V(W * .5, Canvas->SizeY - 127 * Scale), FText::FromString(Message), Font, Gold);
        Notice.bCentreX = true;
        Notice.EnableShadow(FLinearColor::Black, V(1, 1));
        Canvas->DrawItem(Notice);
    }
}

void ARotationCenterHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bEdit && IsValid(PlayerOwner)) ExitEdit(false);
    Super::EndPlay(Reason);
}
