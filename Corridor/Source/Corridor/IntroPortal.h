#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IntroPortal.generated.h"

class UProceduralMeshComponent;
class UCapsuleComponent;

// The actor sits on the front wall at floor level. Its local Y,Z are the editing plane.
UCLASS()
class CORRIDOR_API AIntroPortal : public AActor
{
    GENERATED_BODY()
public:
    AIntroPortal();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    const TArray<FVector2D>& Points() const {return Aperture;}
    bool SetPoints(const TArray<FVector2D>& NewPoints);
    bool WalkRange(const UCapsuleComponent* Body, double& Left, double& Right, const TArray<FVector2D>* Preview=nullptr) const;
    double DistanceFrom(FVector WorldPosition) const;
    void Preview(const TArray<FVector2D>& Shape, double Magnification);
    void Restore();
    bool Editing=false;
    static constexpr double HalfWidth=600.;
    static constexpr double Ceiling=600.;
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Surface;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UPointLightComponent> Spill;
    UPROPERTY() TArray<FVector2D> Aperture;
    UPROPERTY() TObjectPtr<class UMaterialInterface> Glow;
    TArray<FVector2D> Displayed;
    double DisplayScale=-1;
    bool Travelling=false;
    void Rebuild();
};

