#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

struct FSpectrumStereo
{
    static constexpr int W=960,H=448,Limit=154;
    struct FPlate
    {
        TArray<FColor> Pixels;
        TArray<uint8> Relief;
        TStrongObjectPtr<UTexture2D> Picture;
        int Saved=0, Misses=0;
        double Remaining=0;
    };
    FPlate Plates[3];
    TStrongObjectPtr<UTexture2D> Preview;
    static FVector2D TopLeft(){return FVector2D(640.-W*.5,340.-H*.5);}
    float VisorTime=0.f,Pulse=0.f;
    int Active=-1,Shift=0;
    bool Dragging=false;
    double IoU=0.;
    bool Solved() const {return Shift!=0 && IoU>=.90;}
    bool Make(int Id,class UStaticMesh* Model,UTexture2D* Flow);
    void Begin(int Id);
    bool Finish(bool Commit);
    void Press(double X);
    void Move(double X);
    void Release(double X);
    void Reset();
    void Undo();
    void Tick(double Dt);
private:
    double Anchor=0.;
    int Start=0;
    TArray<int> History;
    TArray<FColor> Out;
    TArray<int> Energy;
    void Rebuild(int Delta);
    void Save(int Previous);
};
