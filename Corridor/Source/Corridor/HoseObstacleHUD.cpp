#include "HoseObstacleHUD.h"
#include "ChapterRoute.h"
#include "TimerManager.h"

#include "CanvasItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace HoseObstacle
{
constexpr int Samples = 48;
constexpr float MinControlX = 120.f;
constexpr float MaxControlZ = 520.f;
constexpr float MinControlZ = 48.f;
constexpr float DepthStep = 18.f;
}

AHoseObstacleHUD::AHoseObstacleHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AHoseObstacleHUD::BeginPlay()
{
    Super::BeginPlay();

    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor* Actor = *It;
        if (Actor->ActorHasTag(TEXT("HoseSource"))) Source = Actor;
        else if (Actor->ActorHasTag(TEXT("HoseReceiver"))) Receiver = Actor;
        else if (Actor->ActorHasTag(TEXT("HoseCable"))) Cable = Actor;
        else if (Actor->ActorHasTag(TEXT("HoseGate"))) Gate = Actor;
        else if (Actor->ActorHasTag(TEXT("HoseControl"))) ControlActors.Add(Actor);
    }

    ControlActors.Sort([](const AActor& A, const AActor& B)
    {
        return A.GetActorLocation().X < B.GetActorLocation().X;
    });

    if (!ensure(Source && Receiver && Cable && ControlActors.Num() >= 2 && PlayerOwner)) return;

    Start = Source->GetActorLocation();
    End = Receiver->GetActorLocation();
    Control[0] = ControlActors[0]->GetActorLocation();
    Control[1] = ControlActors[1]->GetActorLocation();
    InitialControl[0] = Control[0];
    InitialControl[1] = Control[1];

    const FBox CableBounds = Cable->GetComponentsBoundingBox(true);
    CableBottom = FVector(CableBounds.GetCenter().X, CableBounds.GetCenter().Y, CableBounds.Min.Z);
    CableTop = FVector(CableBounds.GetCenter().X, CableBounds.GetCenter().Y, CableBounds.Max.Z);
    if (Gate) GateHome = Gate->GetActorLocation();

    TubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    TubeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lab/M_AgedAmber.M_AgedAmber"));
    CollisionMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lab/M_Oxide.M_Oxide"));
    if (!TubeMaterial) TubeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lab/M_LabGuide.M_LabGuide"));
    if (!CollisionMaterial) CollisionMaterial = TubeMaterial;

    Face = NewObject<UFont>(this);
    Face->FontCacheType = EFontCacheType::Runtime;
    auto& Faces = Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
    Faces.Emplace(FName(TEXT("Medium")), FPaths::ProjectContentDir() / TEXT("GuideFonts/NotoSC-Medium.ttf"),
        EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
    Faces.Emplace(FName(TEXT("Bold")), FPaths::ProjectContentDir() / TEXT("GuideFonts/NotoSC-Bold.ttf"),
        EFontHinting::Default, EFontLoadingPolicy::LazyLoad);

    RebuildTube();
    bReady = true;
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(), TEXT("ChapterCheck")))
    {
        FTimerHandle Test;
        GetWorldTimerManager().SetTimer(Test, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            FVector2D A;
            EnterEdit();
            ExitEdit(true);
            ensureAlways(!bComplete && bCollision);
            EnterEdit();
            if (ensureAlways(Project(Control[0], A))) StartDrag(A);
            for (int32 I = 0; I < 10; ++I) Handle(EKeys::MouseScrollDown, IE_Pressed);
            FinishDrag();
            ExitEdit(true);
            ensureAlways(bComplete && !UGameplayStatics::IsGamePaused(this) &&
                !PlayerOwner->IsMoveInputIgnored() && !PlayerOwner->IsLookInputIgnored());
        }), .55f, false);
    }
#endif
}

FVector AHoseObstacleHUD::Curve(double T) const
{
    const double U = 1. - T;
    return Start * (U * U * U) + Control[0] * (3. * U * U * T) +
        Control[1] * (3. * U * T * T) + End * (T * T * T);
}

void AHoseObstacleHUD::SetActorCylinder(AActor* Actor, FVector A, FVector B, float Radius)
{
    if (!Actor) return;
    const FVector Delta = B - A;
    const double Length = Delta.Size();
    if (Length < .01) return;
    Actor->SetActorLocation((A + B) * .5);
    Actor->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector, Delta / Length));
    Actor->SetActorScale3D(FVector(Radius / 50.f, Radius / 50.f, Length / 100.f));
}

void AHoseObstacleHUD::EvaluateRoute()
{
    bCollision = false;
    TArray<FVector> Points;
    Points.Reserve(HoseObstacle::Samples + 1);
    for (int I = 0; I <= HoseObstacle::Samples; ++I)
    {
        Points.Add(Curve(double(I) / HoseObstacle::Samples));
    }

    const FVector CableSegment = CableTop - CableBottom;
    for (const FVector& Point : Points)
    {
        if (FMath::PointDistToSegment(Point, CableBottom, CableTop) < TubeRadius + 16.)
        {
            bCollision = true;
            break;
        }
    }

    // A second pass catches a folded hose whose screen projection looks fine
    // while two non-neighbouring pieces occupy the same three-dimensional space.
    if (!bCollision)
    {
        for (int I = 0; I <= HoseObstacle::Samples && !bCollision; ++I)
        {
            for (int J = I + 5; J <= HoseObstacle::Samples; ++J)
            {
                if (FVector::DistSquared(Points[I], Points[J]) < FMath::Square(TubeRadius * 1.65))
                {
                    bCollision = true;
                    break;
                }
            }
        }
    }

    if (TubeSegments.Num() != HoseObstacle::Samples)
    {
        TubeSegments.Reset();
        for (int I = 0; I < HoseObstacle::Samples; ++I)
        {
            FActorSpawnParameters Params;
            Params.Owner = this;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AStaticMeshActor* Segment = GetWorld()->SpawnActor<AStaticMeshActor>(
                AStaticMeshActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
            if (!Segment) continue;
            Segment->SetActorLabel(FString::Printf(TEXT("Hose_Runtime_%02d"), I));
            Segment->Tags.Add(TEXT("HoseRuntime"));
            UStaticMeshComponent* Mesh = Segment->GetStaticMeshComponent();
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetStaticMesh(TubeMesh);
            Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            TubeSegments.Add(Segment);
        }
    }

    for (int I = 0; I < TubeSegments.Num(); ++I)
    {
        AActor* Segment = TubeSegments[I];
        const FVector A = Points[FMath::Min(I, Points.Num() - 1)];
        const FVector B = Points[FMath::Min(I + 1, Points.Num() - 1)];
        SetActorCylinder(Segment, A, B, TubeRadius);
        if (UStaticMeshComponent* Mesh = Segment->FindComponentByClass<UStaticMeshComponent>())
        {
            Mesh->SetMaterial(0, bCollision ? CollisionMaterial : TubeMaterial);
            Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        }
    }

    for (int I = 0; I < 2 && I < ControlActors.Num(); ++I)
    {
        ControlActors[I]->SetActorLocation(Control[I]);
    }
}

void AHoseObstacleHUD::RebuildTube()
{
    EvaluateRoute();
}

void AHoseObstacleHUD::Note(const FString& Text, double Seconds)
{
    Message = Text;
    MessageEnd = FPlatformTime::Seconds() + Seconds;
}

void AHoseObstacleHUD::EnterEdit()
{
    if (!bReady || bEdit || bComplete || UGameplayStatics::IsGamePaused(this)) return;
    if (!UGameplayStatics::SetGamePaused(this, true)) return;

    bEdit = true;
    bDragging = false;
    ActiveControl = INDEX_NONE;
    bControlDirty = false;
    History[0].Reset();
    History[1].Reset();
    History[0].Add(Control[0]);
    History[1].Add(Control[1]);

    int W = 0, H = 0;
    PlayerOwner->GetViewportSize(W, H);
    FrameSize = FVector2D(W, H);
    PlayerOwner->SetIgnoreMoveInput(true);
    PlayerOwner->SetIgnoreLookInput(true);
    PlayerOwner->bShowMouseCursor = true;
    PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
    PlayerOwner->SetMouseLocation(W / 2, H / 2);
    Note(TEXT("时间冻结   /   选择控制点后拖动"), 1.8);
}

void AHoseObstacleHUD::ExitEdit(bool Apply)
{
    if (!bEdit) return;
    if (!Apply && History[0].Num() > 0 && History[1].Num() > 0)
    {
        Control[0] = History[0][0];
        Control[1] = History[1][0];
        RebuildTube();
    }
    else if (Apply)
    {
        RebuildTube();
        if (bCollision)
        {
            Note(TEXT("碰撞仍存在   /   从侧面检查深度并用滚轮调整"), 3.2);
        }
        else
        {
            bComplete = true;
            OpenGate();
            Note(TEXT("连接稳定   /   即将进入旋转中心"), 3.2);
        }
    }

    bEdit = false;
    bDragging = false;
    ActiveControl = INDEX_NONE;
    PlayerOwner->SetIgnoreMoveInput(false);
    PlayerOwner->SetIgnoreLookInput(false);
    PlayerOwner->bShowMouseCursor = false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    UGameplayStatics::SetGamePaused(this, false);
    if (bComplete) ChapterOne::FinishStation(this);
}

void AHoseObstacleHUD::OpenGate()
{
    if (Gate) Gate->SetActorLocation(GateHome + FVector(0, 0, 230));
}

void AHoseObstacleHUD::ResetRoute()
{
    Control[0] = InitialControl[0];
    Control[1] = InitialControl[1];
    RebuildTube();
    Note(TEXT("软管已复位"), 1.5);
}

void AHoseObstacleHUD::Undo()
{
    if (History[0].Num() <= 1 || History[1].Num() <= 1) return;
    History[0].Pop();
    History[1].Pop();
    Control[0] = History[0].Last();
    Control[1] = History[1].Last();
    RebuildTube();
    Note(TEXT("已撤销上一次控制点调整"), 1.5);
}

bool AHoseObstacleHUD::Project(FVector World, FVector2D& Pixel) const
{
    return PlayerOwner && PlayerOwner->ProjectWorldLocationToScreen(World, Pixel);
}

int AHoseObstacleHUD::PickControl(FVector2D Pixel) const
{
    int Best = INDEX_NONE;
    double Distance = 34.;
    for (int I = 0; I < 2; ++I)
    {
        FVector2D Screen;
        if (!Project(Control[I], Screen)) continue;
        const double D = FVector2D::Distance(Pixel, Screen);
        if (D < Distance)
        {
            Distance = D;
            Best = I;
        }
    }
    return Best;
}

bool AHoseObstacleHUD::SetControlFromScreen(int Index, FVector2D Pixel)
{
    if (Index < 0 || Index > 1) return false;
    FVector Eye, Ray;
    if (!PlayerOwner->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Eye, Ray)) return false;
    if (FMath::Abs(Ray.Y) < .02) return false;
    const double T = (Control[Index].Y - Eye.Y) / Ray.Y;
    if (T < 0. || T > 100000.) return false;
    FVector Candidate = Eye + Ray * T;
    Candidate.X = FMath::Clamp(Candidate.X, Start.X + HoseObstacle::MinControlX, End.X - HoseObstacle::MinControlX);
    Candidate.Z = FMath::Clamp(Candidate.Z, HoseObstacle::MinControlZ, HoseObstacle::MaxControlZ);
    Control[Index] = Candidate;
    bControlDirty = true;
    RebuildTube();
    return true;
}

void AHoseObstacleHUD::StartDrag(FVector2D Pixel)
{
    ActiveControl = PickControl(Pixel);
    if (ActiveControl == INDEX_NONE) return;
    History[0].Add(Control[0]);
    History[1].Add(Control[1]);
    DragStartPixel = Pixel;
    DragStartControl = Control[ActiveControl];
    bDragging = true;
}

void AHoseObstacleHUD::UpdateDrag(FVector2D Pixel)
{
    if (!bDragging || ActiveControl == INDEX_NONE) return;
    SetControlFromScreen(ActiveControl, Pixel);
}

void AHoseObstacleHUD::FinishDrag()
{
    bDragging = false;
}

void AHoseObstacleHUD::AdjustDepth(int Direction)
{
    if (ActiveControl == INDEX_NONE) return;
    Control[ActiveControl].Y = FMath::Clamp(
        Control[ActiveControl].Y + (Direction > 0 ? -HoseObstacle::DepthStep : HoseObstacle::DepthStep),
        Start.Y - 240., Start.Y + 240.);
    bControlDirty = true;
    RebuildTube();
    Note(FString::Printf(TEXT("控制点 %c   深度 %+.0f cm"), TCHAR('A' + ActiveControl), Control[ActiveControl].Y), 1.2);
}

bool AHoseObstacleHUD::Handle(FKey Key, EInputEvent Event)
{
    const bool Press = Event == IE_Pressed || Event == IE_Repeat;
    if (Key == EKeys::Tab && Press)
    {
        if (bEdit) ExitEdit(true);
        else EnterEdit();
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
    if (Key == EKeys::MouseScrollUp && Press) { AdjustDepth(1); return true; }
    if (Key == EKeys::MouseScrollDown && Press) { AdjustDepth(-1); return true; }
    if (Key == EKeys::R && Press) { ResetRoute(); return true; }
    if (Key == EKeys::Z && Press &&
        (PlayerOwner->IsInputKeyDown(EKeys::LeftControl) || PlayerOwner->IsInputKeyDown(EKeys::RightControl)))
    {
        Undo();
        return true;
    }
    return true;
}

void AHoseObstacleHUD::Tick(float DeltaSeconds)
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
    }
}

void AHoseObstacleHUD::DrawRoute(double Scale)
{
    if (!Canvas || !PlayerOwner) return;
    using V = FVector2D;
    const FLinearColor Ink(.002f, .014f, .024f, .92f);
    const FLinearColor Route = bCollision ? FLinearColor(1.f, .22f, .08f, .98f) : FLinearColor(1.f, .58f, .08f, .98f);
    V Previous = V::ZeroVector;
    bool bHasPrevious = false;
    for (int I = 0; I <= HoseObstacle::Samples; ++I)
    {
        V Current;
        if (!Project(Curve(double(I) / HoseObstacle::Samples), Current))
        {
            bHasPrevious = false;
            continue;
        }
        if (bHasPrevious)
        {
            DrawLine(Previous.X, Previous.Y, Current.X, Current.Y, Ink, FMath::Max(2., 5. * Scale));
            DrawLine(Previous.X, Previous.Y, Current.X, Current.Y, Route, FMath::Max(1., 2.6 * Scale));
        }
        Previous = Current;
        bHasPrevious = true;
    }
}

void AHoseObstacleHUD::DrawEditor(double Scale)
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
    auto Line = [&](V A, V B, FLinearColor Color, double Width)
    {
        DrawLine(A.X, A.Y, B.X, B.Y, Color, FMath::Max(1., Width * Scale));
    };

    DrawRect(FLinearColor(.001f, .008f, .018f, .28f), 0, 0, W, H);
    V CableA, CableB;
    if (Project(CableBottom, CableA) && Project(CableTop, CableB))
    {
        Line(CableA, CableB, Ink, 8);
        Line(CableA, CableB, Red, 3);
    }
    DrawRoute(Scale);

    for (int I = 0; I < 2; ++I)
    {
        V P;
        if (!Project(Control[I], P)) continue;
        const bool Selected = I == ActiveControl;
        const FLinearColor Tint = Selected ? Ice : White;
        DrawRect(Ink, P.X - 13 * Scale, P.Y - 13 * Scale, 26 * Scale, 26 * Scale);
        DrawRect(Tint, P.X - 8 * Scale, P.Y - 8 * Scale, 16 * Scale, 16 * Scale);
        Text(P + V(0, -26 * Scale), FString::Chr(TCHAR('A' + I)), 13, Tint);
        Text(P + V(0, 28 * Scale), FString::Printf(TEXT("Y %+.0f"), Control[I].Y), 11, Tint);
    }

    const double Left = (W - 1260 * Scale) * .5;
    const double Top = H - 98 * Scale;
    DrawRect(Ink, Left, Top, 1260 * Scale, 82 * Scale);
    DrawRect(Ice, Left, Top, 1260 * Scale, 1.5 * Scale);
    DrawRect(Ice, Left, Top + 81 * Scale, 1260 * Scale, Scale);
    Text(V(Left + 130 * Scale, Top + 22 * Scale), TEXT("B6   软管绕障"), 14, Gold);
    Text(V(W * .5, Top + 22 * Scale), bCollision ? TEXT("碰撞检测   /   深度未通过") : TEXT("三维路径   /   已清除障碍"), 15,
        bCollision ? Red : White);
    Text(V(Left + 1115 * Scale, Top + 22 * Scale), bDragging ? TEXT("正在拖动控制点") : TEXT("时间冻结"), 14, Ice);

    const TCHAR* Keys[] = { TEXT("左键"), TEXT("滚轮"), TEXT("Ctrl + Z"), TEXT("R"), TEXT("右键"), TEXT("Tab") };
    const TCHAR* Ops[] = { TEXT("拖动 A / B"), TEXT("调整深度"), TEXT("撤销"), TEXT("复位"), TEXT("取消"), TEXT("确认") };
    for (int I = 0; I < 6; ++I)
    {
        const V At(Left + (64 + I * 210) * Scale, Top + 57 * Scale);
        Text(At, Keys[I], 14, Ice);
        Text(At + V(81 * Scale, 0), Ops[I], 14, White);
        if (I < 5) Line(At + V(144 * Scale, -9 * Scale), At + V(144 * Scale, 9 * Scale), Ice, 1);
    }
    if (FPlatformTime::Seconds() < MessageEnd)
    {
        DrawRect(Ink, W * .5 - 250 * Scale, Top - 54 * Scale, 500 * Scale, 38 * Scale);
        Text(V(W * .5, Top - 35 * Scale), Message, 15, Gold);
    }
}

void AHoseObstacleHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!bReady || !Canvas) return;
    const double Scale = FMath::Min(Canvas->SizeX / 1440., Canvas->SizeY / 810.);
    if (Scale <= 0.) return;
    if (bEdit) DrawEditor(Scale);
    else
    {
        DrawRoute(Scale);
        using V = FVector2D;
        const FLinearColor Ink(.002f, .014f, .024f, .92f);
        const FLinearColor Ice(.04f, .82f, 1.f, .96f);
        const FLinearColor Gold(1.f, .56f, .08f, .98f);
        const FLinearColor Red(1.f, .18f, .08f, .98f);
        const double W = Canvas->SizeX;
        DrawRect(Ink, 42 * Scale, 43 * Scale, 355 * Scale, 43 * Scale);
        DrawRect(Ice, 42 * Scale, 43 * Scale, 3 * Scale, 43 * Scale);
        FSlateFontInfo Font(Face.Get(), FMath::Max(9, FMath::RoundToInt(14 * Scale)), TEXT("Medium"));
        FCanvasTextItem Item(V(80 * Scale, 57 * Scale),
            FText::FromString(bComplete ? TEXT("B6   PATH STABLE") : bCollision ? TEXT("B6   COLLISION") : TEXT("B6   HOSE ROUTE")),
            Font, bComplete ? Ice : bCollision ? Red : Gold);
        Item.EnableShadow(FLinearColor::Black, V(1, 1));
        Canvas->DrawItem(Item);
        FCanvasTextItem Hint(V(W - 280 * Scale, 57 * Scale), FText::FromString(bComplete ? TEXT("PATH STABLE") : TEXT("Tab   空间操作")), Font, Ice);
        Hint.EnableShadow(FLinearColor::Black, V(1, 1));
        Canvas->DrawItem(Hint);
        if (FPlatformTime::Seconds() < MessageEnd)
        {
            DrawRect(Ink, W * .5 - 250 * Scale, Canvas->SizeY - 145 * Scale, 500 * Scale, 38 * Scale);
            FCanvasTextItem Notice(V(W * .5, Canvas->SizeY - 127 * Scale), FText::FromString(Message), Font, Gold);
            Notice.bCentreX = true;
            Notice.EnableShadow(FLinearColor::Black, V(1, 1));
            Canvas->DrawItem(Notice);
        }
    }
}

void AHoseObstacleHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    for (AActor* Segment : TubeSegments)
    {
        if (IsValid(Segment)) Segment->Destroy();
    }
    TubeSegments.Reset();
    if (bEdit) UGameplayStatics::SetGamePaused(this, false);
    Super::EndPlay(Reason);
}
