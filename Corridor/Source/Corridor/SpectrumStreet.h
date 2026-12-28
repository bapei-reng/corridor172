#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "SpectrumStereo.h"

class ASpectrumHUD;
class UStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

struct FSpectrumStreet
{
    // Per-map optional optical illusions. No item is needed by the Spectrum gates.
    enum class EMotion : uint8 { Held, Flying, Returning, Spinning, Resting };
    int Focus=-1, Equipped=-1, Owned=0;
    FSpectrumStereo Stereo;
    void Award(int Id);
    EMotion Motion=EMotion::Held;
    static const TCHAR* Label(int Id);
    void Build(ASpectrumHUD* InHUD,APlayerController* InPC,UMaterialInterface* Print,UMaterialInterface* Metal,UStaticMesh* Cube);
    void Scan();
    bool Input(FKey Key);
    void Update(float Dt);
    void Show(bool Visible);
    void Cleanup();
    double Elapsed=0.,Spin=0.;
    int Bounces=0;
    FVector Position=FVector::ZeroVector;
private:
    ASpectrumHUD* HUD=nullptr;
    APlayerController* PC=nullptr;
    UStaticMeshComponent* Items[3]{};
    TArray<TWeakObjectPtr<AActor>> Props;
    FVector Velocity=FVector::ZeroVector;
    FVector Hand() const;
    void Recall(int Id);
    void Throw();
    void Advance(double Dt);
    void Pose();
    double Radius() const;
};
