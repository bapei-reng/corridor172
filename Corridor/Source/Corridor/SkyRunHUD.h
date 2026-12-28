#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SkyRunRules.h"
#include "SkyRunHUD.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;

UCLASS()
class CORRIDOR_API ASkyRunHUD : public AHUD
{
    GENERATED_BODY()
public:
    ASkyRunHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Why) override;
    bool Handle(FKey Key,EInputEvent Event);
private:
    using V=FVector2D;
    UPROPERTY() TObjectPtr<UFont> Face;
    UPROPERTY() TObjectPtr<UMaterialInterface> Ink;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Paint;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Prints;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Panels;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Bands;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Tiles;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Lamps;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Arcs;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Rails;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Fragments;
    UPROPERTY() TArray<TObjectPtr<AActor>> Deck;
    TArray<FTransform> Rest;
    bool bReady=false,bEdit=false,bLive=false,bSolved=false,bDone=false,bCross=false;
    bool bWall=false,bKicked=false,bAttached=false,bFault=false,bRace=false,bCaught=false;
    bool bVisible=false,bReach=false,bHold=false,bFocus=false,bShift=false,bCtrl=false;
    FRotator RunLook=FRotator::ZeroRotator;
    int Stage=0,Misses=0,Drag=0;
    uint64 LastTimeout=MAX_uint64;
    float OldDilation=1,OldBrake=1500,OldAir=.5;
    double Started=0,Ghost=0,NoteEnd=0,GuideEnd=0,WallTime=0,WallSpeed=0;
    double LastReal=0,Sim=0,Stable=0,LastTurn=0;
    FVector Previous=FVector::ZeroVector,Prediction=FVector::ZeroVector;
    double Age[8]{};
    FString Notice,Guide;
    SkyRun::FPuzzle Puzzle;
    SkyRun::FPlate Plates[2]{};
    SkyRun::FEdit Edit,Trial;
    TArray<SkyRun::FEdit> History;
    V Anchor{},Grab{},Pointer{},ViewSize{};
    bool bGrabFromSource=false;
    UStaticMeshComponent* Bar(FVector A,FVector B,double Width,int Color,double H=0);
    void MakeScene();
    void Reveal(int First,int Count,bool Show);
    void UpdateWorld(float Dt);
    void UpdatePlates();
    void Upload(int Index,const TArray<FColor>& Image);
    void Refresh();
    void Enter();
    void Leave(bool Submit);
    void RestoreInput();
    void ClearJump();
    void Checkpoint(int Index);
    void ResetRun();
    void Fail();
    void Solve();
    void Movement(float Dt);
    void Kick();
    void Say(const FString& Text,double Seconds=2.);
    bool Cursor(V& P) const;
    bool Local(int Index,V P,V& UV) const;
    V Screen(int Index,V UV) const;
    void BeginDrag(V P);
    void MoveDrag(V P);
    void EndDrag(V P);
    void Push();
    void Display();
#if WITH_DEV_AUTOMATION_TESTS
    void Playback();
    int Check=0,Frames=0,RateIndex=0;
    double CheckTime=0;
#endif
};
