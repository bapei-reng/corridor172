#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RotationCenterHUD.generated.h"

UCLASS()
class CORRIDOR_API ARotationCenterHUD : public AHUD
{
    GENERATED_BODY()

public:
    ARotationCenterHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Handle(FKey Key, EInputEvent Event);

private:
    UPROPERTY(Transient) TObjectPtr<AActor> Arm;
    UPROPERTY(Transient) TObjectPtr<AActor> ArmTip;
    UPROPERTY(Transient) TObjectPtr<AActor> PivotMarker;
    UPROPERTY(Transient) TObjectPtr<AActor> FanHub;
    UPROPERTY(Transient) TObjectPtr<AActor> Battery;
    UPROPERTY(Transient) TObjectPtr<AActor> Receiver;
    UPROPERTY(Transient) TObjectPtr<AActor> Gate;
    UPROPERTY(Transient) TObjectPtr<AActor> Pillar;
    UPROPERTY(Transient) TObjectPtr<UFont> Face;

    FVector ArmHome = FVector::ZeroVector;
    FVector TipHome = FVector::ZeroVector;
    FVector BatteryHome = FVector::ZeroVector;
    FVector Pivot = FVector::ZeroVector;
    FVector InitialPivot = FVector::ZeroVector;
    FVector TargetPivot = FVector::ZeroVector;
    FVector ReceiverHome = FVector::ZeroVector;
    FVector GateHome = FVector::ZeroVector;
    double Clock = 0.;
    double PreviewAngle = 0.;
    double MessageEnd = 0.;
    bool bReady = false;
    bool bSynced = false;
    bool bEdit = false;
    bool bDragging = false;
    bool bMirrored = false;
    bool bComplete = false;
    bool bCollision = true;
    FVector2D FrameSize = FVector2D::ZeroVector;
    FVector2D DragStartPixel = FVector2D::ZeroVector;
    FVector DragStartPivot = FVector::ZeroVector;
    FString Message;
    TArray<FVector> History;

    void ApplyTransform(double Angle);
    void EvaluateRoute(double Angle);
    void EnterEdit();
    void ExitEdit(bool Apply);
    void ResetRoute();
    void Undo();
    void StartDrag(FVector2D Pixel);
    void UpdateDrag(FVector2D Pixel);
    void FinishDrag();
    bool Project(FVector World, FVector2D& Pixel) const;
    bool WorldOnHorizontalPlane(FVector2D Pixel, FVector& World) const;
    bool IsTargetPivot() const;
    void Note(const FString& Text, double Seconds = 2.4);
    void OpenGate();
    void DrawEditor(double Scale);
    void DrawRoute(double Scale);
    void DrawFan(double Scale);
    int PickPivot(FVector2D Pixel) const;
};
