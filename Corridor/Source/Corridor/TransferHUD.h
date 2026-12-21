#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TransferHUD.generated.h"

class UTextureRenderTarget2D;
class UMaterialInterface;
class ALabGlassDoor;
class AIntroPortal;
struct FTransferScene;

UCLASS()
class CORRIDOR_API ATransferHUD : public AHUD
{
    GENERATED_BODY()
public:
    ATransferHUD();
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    bool Handle(FKey Key, EInputEvent Event, float Delta=0.f);
private:
    UPROPERTY(Transient) TObjectPtr<UFont> GuideTypeface;
    UPROPERTY() TObjectPtr<UMaterialInterface> WhiteLight;
    UPROPERTY() TObjectPtr<UMaterialInterface> Ink;
    UPROPERTY() TObjectPtr<UMaterialInterface> Print;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Snapshot;
    UPROPERTY() TObjectPtr<ALabGlassDoor> Door;
    UPROPERTY() TObjectPtr<AIntroPortal> Portal;
    TSharedPtr<FTransferScene> Scene;
    TWeakObjectPtr<ACharacter> HiddenBody;
    float GuideAlpha=0.f;
    float TrayAlpha=0.f;
    bool PortalSelection(TArray<FVector2D>& Proposal) const;
    void DrawGlasses();
    void DrawVisor();
    void ResumeWorld();
    bool OwnsPause=false;
    float VisorTime=0.f;
    static constexpr float BootDuration=.45f;
    double ScaleBase() const;
    void AdvanceTimers(float DeltaSeconds);
#if WITH_DEV_AUTOMATION_TESTS
    void CheckLimits();
#endif
    void Enter();
#if WITH_DEV_AUTOMATION_TESTS
    int32 TestFrame=0;
    void CheckSequence();
    void CheckRotation();
    void CheckIntro();
    void CheckReflection();
#endif
    void ExitEdit(bool Apply);
    void Commit();
    void StampWalls(const TArray<int32>& Targets,bool Touch);
    void Refresh();
    void Fracture(float Time);
    void Drag(FVector2D Mouse);
};

