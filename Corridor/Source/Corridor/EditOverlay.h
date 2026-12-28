#pragma once
#include "CoreMinimal.h"
#include "CanvasItem.h"

class AHUD;
class UCanvas;
class UFont;

// Common first-person editing instruments. The caller owns input and world state.
class FEditOverlay
{
    using V=FVector2D;
    AHUD& Hud;
    UCanvas* Canvas;
    UFont* Typeface;
    bool Editing;
    float VisorTime;
    float Pulse=0.f;
    TArray<FCanvasUVTri> Lines;
    const FLinearColor LensBlue{.012f,.31f,1.f};
    enum class EMouseHint { Left, Wheel, Right };
    void MouseHint(V Center,float H,EMouseHint Part,float Opacity,bool Tray);
    void Ticks(float A,float B,int Count,int Active);
public:
    static constexpr float BootDuration=.45f;
    const FLinearColor Ice{.13f,.72f,1.f},Red{.95f,.035f,.13f};
    const FLinearColor Blue{.055f,.83f,1.f},Dim{.49f,.76f,.84f},Bright{.86f,.97f,1.f},Amber{1.f,.48f,.09f};
    const float U,Width,Height;
    float X=0,Y=0,Alpha=1;
    FEditOverlay(AHUD& Owner,UCanvas* Surface,UFont* Font,bool IsEditing,float Seconds);
    void Scan(V Size);
    void Line(V A,V B,FLinearColor TintColor,float Opacity,float LineWidth=1.f);
    void Readout(V P,const FString& Text,FLinearColor Color,int FontHeight=10);
    void Flush();
    void Selection(TConstArrayView<V> Frame,V Center,double Angle,double MinHalf,float Snap,float Transform);
    FLinearColor Tint(FLinearColor C,float Opacity=1.f) const {C.A=Opacity*Alpha;return C;}
    void Stroke(float A,float B,float C,float D,float Opacity,float WidthPx=1.f);
    void Plate(float Left,float Top,float W,float H);
    void Text(float A,float B,const FString& Value,float Size,FLinearColor Color,float Opacity=.94f,int Tracking=0,bool Decode=true);
    void Timer(float Remaining,int TimerCount);
    enum class ETools { Normal, NoZoom, Depth, Stereo };
    void Tray(float TrayAlpha,ETools Tools,V Delta,double Scale=1.,double Angle=0.,bool Mirror=false,double Match=0.);
};
