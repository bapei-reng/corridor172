#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VentSlider.generated.h"

// Origin is the centre of the installed grille. Either grille face can be dragged.
UCLASS()
class CORRIDOR_API AVentSlider : public AActor
{
    GENERATED_BODY()
public:
    AVentSlider();
    void ApplyPattern(class UMaterialInterface* Ink,double Angle,bool Mirrored,FVector2D Size);
    int OpeningDirection() const {return Direction;}
    FVector FaceCenter(bool Back) const;
    double DistanceToFace(FVector Eye) const;
    bool CanGrab(const APlayerController* PC) const;
    bool BeginPull(APlayerController* PC);
    void Pull(float Pixels);
    void Release();
    void Advance(float Dt);
    bool Held() const { return Holder.IsValid(); }
    bool IsBlocked() const { return Blocked; }
    bool FullyOpen() const { return Travel>=Run-.01; }
    double Fraction() const { return Travel/Run; }
private:
    UPROPERTY() TObjectPtr<class UBoxComponent> Leaf;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Surface;
    TWeakObjectPtr<APlayerController> Holder;
    static constexpr double FaceOffset=10.35;
    int Direction=1;
    double Run=94.;
    double Travel=0,Goal=0,UnitsPerPixel=0;
    bool Blocked=false;
    void MoveLeaf(double Desired);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
