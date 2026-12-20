#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LabGlassDoor.generated.h"

class USceneComponent;
class UStaticMeshComponent;

/** Origin is the bottom centre of the opening. Local +X points into the next corridor. */
UCLASS(Blueprintable)
class CORRIDOR_API ALabGlassDoor : public AActor
{
    GENERATED_BODY()

public:
    ALabGlassDoor();

    /** Returns false if the door is already opening or open. */
    UFUNCTION(BlueprintCallable, Category="Lab|Door")
    bool UnlockAndOpen();

    /** Immediately restore the locked starting pose, including during a swing. */
    UFUNCTION(BlueprintCallable, Category="Lab|Door")
    void ResetAndLock();

    UFUNCTION(BlueprintPure, Category="Lab|Door")
    bool IsLocked() const { return bLocked; }

    UFUNCTION(BlueprintPure, Category="Lab|Door")
    bool IsFullyOpen() const { return Progress >= 1.f; }

    UFUNCTION(BlueprintCallable, Category="Lab|Door")
    bool Shatter();

    UFUNCTION(BlueprintPure, Category="Lab|Door")
    bool IsShattered() const { return bShattered; }

    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere, Category="Lab|Door")
    TObjectPtr<USceneComponent> Hinge;

    UPROPERTY(VisibleAnywhere, Category="Lab|Door")
    TArray<TObjectPtr<UStaticMeshComponent>> LeafParts;

    UPROPERTY(EditAnywhere, Category="Lab|Door", meta=(ClampMin="0.1", Units="s"))
    float OpenDuration = 1.f;

    bool bLocked = true;
    bool bShattered = false;
    float Progress = 0.f;
};
