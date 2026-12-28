#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "QuietGuide.inl"
#include "Spectrum.h"
#include "SpectrumStreet.h"
#include "SpectrumHUD.generated.h"

class UProceduralMeshComponent;
UCLASS()
class CORRIDOR_API ASpectrumHUD : public AHUD
{
    GENERATED_BODY()
public:
    ASpectrumHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Handle(FKey Key,EInputEvent Event);
private:
    UPROPERTY() TObjectPtr<UFont> Face;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Beacons;
    UPROPERTY() TObjectPtr<class UPointLightComponent> ReturnPulse;
    UPROPERTY() TArray<TObjectPtr<AActor>> Gates;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Prints;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Screens;
    UPROPERTY() TObjectPtr<UMaterialInterface> ImageMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> FrameMaterial;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    int Step=0;
    bool bDragging=false;
    bool bReady=false,bEdit=false,bLive=false,bWaiting=false,bDone=false;
    bool bShift=false,bCtrl=false,bLiveBefore=false,bSavedDrag=false;
    double Remaining=0,StartTime=0,NoticeEnd=0,TurnAt=0;
    double Radius=34,HalfHeight=96;
    FString Notice;
    FVector Eye=FVector::ZeroVector;
    FVector2D Anchor,Cursor,Grab;
    Spectrum::FEdit Edit,Before,Applied,LiveEdit;
    Spectrum::FSpectrumImage Source,Original,PriorSource;
    Spectrum::FMask Goal,Mask;
    Spectrum::FResult Result;
    TArray<Spectrum::FEdit> History;
    FQuietGuide Guide;
    FSpectrumStreet Street;
    UTexture2D* Texture(const Spectrum::FSpectrumImage& Image);
    void Upload(int Index,const Spectrum::FSpectrumImage& Image);
    UProceduralMeshComponent* Screen(FVector Center,double Size,int Index,bool Back=false);
    void BuildOpening();
    void BeginStep();
    void Refresh();
    void DrawConsole();
    // Coefficient grids use the same logical viewport as selection/dragging.
    static constexpr int GridX=556;
    static constexpr int GridY=180;
    static constexpr int GridGap=213;
    static constexpr int CellW=56;
    static constexpr int CellH=32;
    int MatrixCell(FVector2D P) const;
    bool AdjustAt(FVector2D P,int Delta);
    bool ReadCursor(FVector2D& P) const;
    void Save();
    void Enter(int Plate=-1);
    void Leave(bool Commit);
    const TCHAR* ViewIssue() const;
    bool InView() const {return ViewIssue()==nullptr;}
    void Press(FVector2D At);
    void Move(FVector2D At);
    void Release(FVector2D At);
    void Say(FString Value);
#if WITH_DEV_AUTOMATION_TESTS
    void CheckSpectrum();
    void CheckStreet();
    int CheckFrame=0;
#endif
};
