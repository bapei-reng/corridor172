#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CircuitContacts.h"
#include "QuietGuide.inl"
#include "CircuitPreviewHUD.generated.h"

class UProceduralMeshComponent;

// Shared editor for the static fixture and the playable circuit chamber.
UCLASS()
class CORRIDOR_API ACircuitPreviewHUD : public AHUD
{
    GENERATED_BODY()
public:
    ACircuitPreviewHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Handle(FKey Key, EInputEvent Event);

private:
    FQuietGuide Guide;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Source;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Warp;
    UPROPERTY() TObjectPtr<UMaterialInterface> WarpBase;
    UPROPERTY(Transient) TObjectPtr<UFont> Face;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> CaptureTarget;
    UPROPERTY(Transient) TObjectPtr<AActor> Board;
    UPROPERTY(Transient) TObjectPtr<AActor> Guard;
    UPROPERTY(Transient) TArray<TObjectPtr<AActor>> DoorParts;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Signals;
    TArray<FVector> ClosedPositions;
    FVector Corners3D[4];
    Circuit::FQuad Target, Start;
    FVector2D GuideStarts[2];
    bool bRoom=false, bEditing=false, bPowered=false, bLeaving=false;
    float Rise=0, Fade=0, Arrival=0, SuccessTime=0, NoticeTime=0;
    FString Notice;
    void InitRoom();
    void SetSignal(bool On);
    bool TakePhoto();
    void ClosePhoto(bool Apply);
    void EnterEditor();
    void DrawRoom();
    static UTexture2D* BoardImage();
    static UTexture2D* Upload(const TArray<FColor>& Data, int W, int H);

    Circuit::FQuad Points;
    TArray<FColor> Photo;
    FIntPoint PhotoExtent=FIntPoint::ZeroValue;
    Circuit::FContactResult Contacts;
    bool bGuides = false;
    bool bManualGuides = false;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> FrameMesh;
    Circuit::FHomography PanelToPhoto,PhotoToPanel,RectifiedToPhoto;
    using FDepths = TStaticArray<double,4>;
    FDepths Lift{0.,0.,0.,0.};
    struct FHistoryEntry { Circuit::FQuad Quad; FDepths Heights; };
    FHistoryEntry InitialFrame{};
    TArray<FHistoryEntry> History;
    bool bLooking=false, bFrameDirty=false, bDepthAdjusted=false;
    float VisorAge=0;
    FVector2D LookCursor=FVector2D::ZeroVector;
    FVector SurfacePoint(FVector2D UV,double Depth=0.) const;
    FVector HandlePoint(int I) const;
    int PickHandle(FVector2D Cursor) const;
    void GrabHandle(FVector2D Cursor);
    void MoveHandle(FVector2D Cursor,bool Release);
    void AdjustDepth(int I,int Direction);
    void SetLooking(bool Enable);
    bool RoomInput(FKey Key,EInputEvent Event);
    void ResetFrame();
    void BuildFrame();
    void DrawCalibration();
    bool Seated() const;
    FVector2D Left = FVector2D::ZeroVector;
    FVector2D Size = FVector2D::ZeroVector;
    FVector2D Offset = FVector2D::ZeroVector;
    int32 Active = INDEX_NONE;
    bool bRejected = false;
    bool SetPoints(const Circuit::FQuad& Candidate);
    void Remember();
    void Undo();
    void Drag(FVector2D Cursor);
    int32 Hit(FVector2D Cursor) const;
#if WITH_DEV_AUTOMATION_TESTS
    int32 CheckFrame = 0;
    void CheckPreview();
    void CheckRoom();
#endif
};
