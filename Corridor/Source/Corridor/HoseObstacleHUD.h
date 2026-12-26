#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HoseObstacleHUD.generated.h"

UCLASS()
class CORRIDOR_API AHoseObstacleHUD : public AHUD
{
    GENERATED_BODY()

public:
    AHoseObstacleHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Handle(FKey Key, EInputEvent Event);

private:
    UPROPERTY(Transient) TObjectPtr<AActor> Source;
    UPROPERTY(Transient) TObjectPtr<AActor> Receiver;
    UPROPERTY(Transient) TObjectPtr<AActor> Cable;
    UPROPERTY(Transient) TObjectPtr<AActor> Gate;
    UPROPERTY(Transient) TArray<TObjectPtr<AActor>> ControlActors;
    UPROPERTY(Transient) TObjectPtr<UFont> Face;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> TubeMesh;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> TubeMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> CollisionMaterial;

    FVector Start = FVector::ZeroVector;
    FVector End = FVector::ZeroVector;
    FVector CableBottom = FVector::ZeroVector;
    FVector CableTop = FVector::ZeroVector;
    FVector GateHome = FVector::ZeroVector;
    FVector Control[2] = { FVector::ZeroVector, FVector::ZeroVector };
    FVector InitialControl[2] = { FVector::ZeroVector, FVector::ZeroVector };

    TArray<TObjectPtr<AActor>> TubeSegments;
    TArray<FVector> History[2];
    FVector2D FrameSize = FVector2D::ZeroVector;
    FVector2D DragStartPixel = FVector2D::ZeroVector;
    FVector DragStartControl = FVector::ZeroVector;
    FString Message;
    double MessageEnd = 0.;
    int ActiveControl = INDEX_NONE;
    bool bReady = false;
    bool bEdit = false;
    bool bDragging = false;
    bool bComplete = false;
    bool bCollision = true;
    bool bControlDirty = false;
    double TubeRadius = 24.;

    FVector Curve(double T) const;
    void RebuildTube();
    void EvaluateRoute();
    void EnterEdit();
    void ExitEdit(bool Apply);
    void ResetRoute();
    void Undo();
    void StartDrag(FVector2D Pixel);
    void UpdateDrag(FVector2D Pixel);
    void FinishDrag();
    int PickControl(FVector2D Pixel) const;
    bool SetControlFromScreen(int Index, FVector2D Pixel);
    void AdjustDepth(int Direction);
    void Note(const FString& Text, double Seconds = 2.4);
    void OpenGate();
    bool Project(FVector World, FVector2D& Pixel) const;
    void DrawEditor(double Scale);
    void DrawRoute(double Scale);
    void SetActorCylinder(AActor* Actor, FVector A, FVector B, float Radius);
};
