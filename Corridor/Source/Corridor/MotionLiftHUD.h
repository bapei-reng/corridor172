#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "QuietGuide.inl"
#include "MotionLiftHUD.generated.h"

UCLASS()
class CORRIDOR_API AMotionLiftHUD : public AHUD
{
    GENERATED_BODY()
public:
    AMotionLiftHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Handle(FKey Key,EInputEvent Event);

private:
    FQuietGuide Guide;
    UPROPERTY(Transient) TObjectPtr<AActor> Deck;
    UPROPERTY(Transient) TObjectPtr<AActor> Elevator;
    UPROPERTY(Transient) TObjectPtr<AActor> Gate;
    UPROPERTY(Transient) TObjectPtr<UFont> Face;
    FVector Home, CycleOrigin, Dock, Closed, Entry;
    FVector ElevatorHome, SourceOrigin, SourceStroke=FVector(0,0,420);
    FVector TrackOrigin, Stroke=FVector(0,0,600), PlatformStroke=FVector::ZeroVector;
    double Clock=0, ElevatorClock=4, PathEnd=1, DoorTime=0;
    int32 TransferStage=0;
    bool bReady=false, bPlaced=false, bDocked=false, bComplete=false;
    struct FSelection
    {
        FVector2D Start=FVector2D::ZeroVector, End=FVector2D::ZeroVector;
        FVector Origin=FVector::ZeroVector;
        double Angle=0;
        bool Selected=false;
    };
    FSelection Selection;
    TArray<FSelection> History;
    FVector PlaneNormal=FVector::ZeroVector;
    FVector2D FrameSize;
    bool bEdit=false, bDrawing=false, bDragging=false, bPlan=false, bInPlane=false, bCtrl=false;
    FVector2D DragStartPixel;
    FVector DragStartWorld;
    double SnapUntil=0, MessageEnd=0;
    FString Message;
    FVector Origin() const {return TrackOrigin;}
    FVector Preview() const;
    const TCHAR* PlanTransfer(FVector& Travel) const;
    void RestartCycle(const FVector& Delta);
    void Respawn();
    void EnterEdit();
    void ExitEdit(bool Apply);
    void StartBox(FVector2D Pixel);
    void FinishBox(FVector2D Pixel);
    bool CursorOnTrack(FVector2D Pixel) const;
    bool WorldOnHorizontalPlane(FVector2D Pixel,FVector& World) const;
    bool BeginDrag(FVector2D Pixel);
    void FinishDrag(FVector2D Pixel);
    void Undo();
    void DrawEdit(double Scale);
#if WITH_DEV_AUTOMATION_TESTS
    int TestFrame=0;
    void CheckLift();
#endif
};
