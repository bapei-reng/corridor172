#include "SpectrumHUD.h"
#include "EditOverlay.h"
#include "Misc/App.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

void ASpectrumHUD::DrawHUD()
{
    using namespace Spectrum;
    Super::DrawHUD();
    if(!bReady || !Canvas || !Canvas->SizeX || !Canvas->SizeY) return;
#if WITH_DEV_AUTOMATION_TESTS
    if(FParse::Param(FCommandLine::Get(),TEXT("SpectrumCheck"))) CheckSpectrum();
    if(FParse::Param(FCommandLine::Get(),TEXT("StreetCheck"))) CheckStreet();
#endif
    DrawConsole();
    Guide.Draw(Canvas,Face.Get(),false);
}
void ASpectrumHUD::DrawConsole()
{
    using namespace Spectrum;
    const double U=FMath::Min(Canvas->SizeX/1280.,Canvas->SizeY/720.);
    const V Origin=(V(Canvas->SizeX,Canvas->SizeY)-V(1280,720)*U)*.5;
    const FLinearColor Blue(.025f,.74f,.99f), Pale(.8f,.96f,1),Muted(.37f,.62f,.74f),Gold(1,.48f,.14f),Mint(.18f,1,.64f);
    auto Rect=[&](double X,double Y,double W,double H,FLinearColor Color)
    {
        DrawRect(Color,Origin.X+X*U,Origin.Y+Y*U,W*U,H*U);
    };
    auto Text=[&](double X,double Y,FString Value,double Size,FLinearColor Color,bool Center=false)
    {
        FSlateFontInfo Font(Face.Get(),FMath::Max(9,FMath::RoundToInt(Size*U)),Size>=17?TEXT("Bold"):TEXT("Medium"));
        FCanvasTextItem Item(Origin+V(X,Y)*U,FText::FromString(Value),Font,Color);
        Item.bCentreX=Center;Item.bCentreY=true;
        Item.EnableShadow(FLinearColor::Black,V(1,1));
        Canvas->DrawItem(Item);
    };
    auto Frame=[&](V A,V B,FLinearColor C)
    {
        const V D=B-A;
        Rect(A.X,A.Y,D.X,1,C);Rect(A.X,B.Y,D.X,1,C);
        Rect(A.X,A.Y,1,D.Y,C);Rect(B.X,A.Y,1,D.Y,C);
        for(double X:{A.X,B.X}) for(double Y:{A.Y,B.Y})Rect(X-2,Y-2,5,5,C);
    };
    auto Image=[&](int Index,double X,double Y,double Side)
    {
        Canvas->K2_DrawTexture(Prints[Index],Origin+V(X,Y)*U,V(Side,Side)*U,V::ZeroVector,V(1,1),
            FLinearColor::White,BLEND_Opaque,0,V(.5,.5));
    };
    const double Now=FPlatformTime::Seconds();
    auto& Stereo=Street.Stereo;
    if(Stereo.Active>=0)
    {
        V Pointer;
        if(Stereo.Dragging && ReadCursor(Pointer))
        {
            Cursor=Pointer;
            Stereo.Move(Cursor.X);
        }
        const int Id=Stereo.Active;
        const auto& Plate=Stereo.Plates[Id];
        const int D=Stereo.Shift;
        // The front-on picture uses the exact same bounds as the drag surface.
        const V Size(FSpectrumStereo::W,FSpectrumStereo::H);
        const V A=Origin+Stereo.TopLeft()*U,B=A+Size*U;
        DrawRect(FLinearColor(.002f,.007f,.014f,.68f),0,0,Canvas->SizeX,Canvas->SizeY);
        Canvas->K2_DrawTexture(D?Stereo.Preview.Get():Plate.Picture.Get(),A,Size*U,
            V::ZeroVector,V(1,1),FLinearColor::White,BLEND_Opaque,0,V(.5,.5));

        const float Dt=FApp::GetDeltaTime();
        Stereo.VisorTime+=Dt;
        Stereo.Pulse=FMath::Max(0.f,Stereo.Pulse-Dt);
        FEditOverlay Glass(*this,Canvas,Face.Get(),true,Stereo.VisorTime);
        Glass.Scan(V(Canvas->SizeX,Canvas->SizeY));
        const V Corners[]={A,V(B.X,A.Y),B,V(A.X,B.Y)};
        Glass.Selection(Corners,(A+B)*.5,0.,Size.Y*.5*U,0.f,Stereo.Pulse/.14f);
        Glass.X=48; Glass.Y=Glass.Height*.115f;
        Glass.Stroke(-9,1,-9,19,.9f,2);
        Glass.Text(0,0,TEXT("L2"),11,Glass.Amber,.98f,18);
        Glass.Text(59,-1,FString::Printf(TEXT("立体图   0%d / 03"),Id+1),12,Glass.Bright);
        Glass.Timer(Plate.Remaining,1);
        Glass.Tray(FMath::Min(Stereo.VisorTime*6.f,1.f),FEditOverlay::ETools::Stereo,V(D,0),1.,0.,false,Stereo.IoU);
        if(Now<NoticeEnd) Text(640,54,Notice,14,Gold,true);
        return;
    }
    const auto& E=bEdit?Edit:LiveEdit;
    const TCHAR* Letters[]={TEXT("观察 R"),TEXT("观察 G"),TEXT("观察 B"),TEXT("矩阵输出")};
    const FString MixLabel=FString(Spectrum::Name(E.MixId))+(E.Mix==Preset(E.MixId)?TEXT(""):TEXT("*"));
    const FString FilterLabel=FString(Spectrum::Name(E.FilterId))+(E.Kernel==Preset(E.FilterId)?TEXT(""):TEXT("*"));
    const FString Mode=FString::Printf(TEXT("%s    %s  /  %s"),Letters[E.Channel],*MixLabel,*FilterLabel);
    const TCHAR* Names[]={TEXT("混色分离"),TEXT("一图多用"),TEXT("空间降噪"),TEXT("共同干扰"),TEXT("空间色彩抵消")};
    const FString Title=FString::Printf(TEXT("L2-%d    /    %s"),Lesson(Step),Names[Lesson(Step)]);
    if(bEdit)
    {
        V Pointer;
        const bool HasCursor=ReadCursor(Pointer);
        if(bDragging && HasCursor) Move(Pointer);
        const int Hover=HasCursor && !bDragging?MatrixCell(Pointer):INDEX_NONE;
        DrawRect(FLinearColor(.002f,.009f,.019f,.80f),0,0,Canvas->SizeX,Canvas->SizeY);
        Rect(76,86,1128,1,Blue);
        Text(76,52,TEXT("SPECTRUM    /    光谱分离"),21,Pale);
        Text(640,52,Title,16,Blue,true);
        Text(1030,52,Remaining>0?FString::Printf(TEXT("暂停  %.1f s"),Remaining):TEXT("冻结编辑"),15,Blue);
        Image(15,152,150,384);
        Image(17,744,150,384);
        Frame({152,150},{536,534},Mint);
        Frame({744,150},{1128,534},Result.Pass?Mint:Blue);
        Text(152,122,FString::Printf(TEXT("01   /   %s"),Letters[E.Channel]),16,E.Channel==3?Pale:Gold);
        Text(449,122,E.Channel==3?TEXT("整图已选中"):TEXT("仅供观察"),13,E.Channel==3?Mint:Gold,true);
        Text(744,122,TEXT("02   /   接收面"),16,Pale);
        Text(1016,122,FString::Printf(TEXT("IoU   %.1f%%"),100.*Result.IoU),15,Result.Pass?Mint:Muted);
        Image(14,20,284,112); Image(16,1148,284,112);
        Text(76,260,TEXT("RGB  原图"),13,Blue,true);
        Text(1204,260,TEXT("阈值掩膜"),13,Blue,true);
        Text(1204,418,TEXT("白色保留"),12,Muted,true);
        auto Grid=[&](int Group,const FMatrix3& Matrix,const FString& Label,int Divisor)
        {
            const double Top=GridY+Group*GridGap;
            Text(640,Top-43,Group?TEXT("K   空间滤波"):TEXT("M   RGB 混合"),15,Blue,true);
            Text(640,Top-17,FString::Printf(TEXT("%s    ÷ %d"),*Label,Divisor),13,Pale,true);
            for(int I=0;I<9;++I)
            {
                const int Value=Matrix.W[I];
                const double X=GridX+(I%3)*CellW,Y=Top+(I/3)*CellH;
                const bool Active=Hover==Group*9+I;
                Rect(X+1,Y+1,CellW-2,CellH-2,Active?FLinearColor(.025f,.28f,.42f,.97f):FLinearColor(.016f,.056f,.084f,.92f));
                if(Active) Rect(X+1,Y+CellH-3,CellW-2,2,Blue);
                Text(X+CellW*.5,Y+CellH*.5,FString::FromInt(Value),14,
                     Active?FLinearColor::White:Value<0?Gold:Value>0?Mint:Muted,true);
            }
        };
        Grid(0,E.Mix,MixLabel,MixDivisor);
        Grid(1,E.Kernel,FilterLabel,KernelDivisor);
        Text(640,304,FString::Printf(TEXT("阈值   %d"),Edit.Threshold),14,Blue,true);
        Rect(566,322,148,3,Muted);Rect(566,322,148.*Edit.Threshold/255.,3,Blue);
        Rect(565+148.*Edit.Threshold/255.,317,3,13,Pale);
        if(Hover==INDEX_NONE) Text(640,515,TEXT("悬停格内滚轮调值"),12,Muted,true);
        else
        {
            const double Factor=Hover<9?double(E.Mix.W[Hover])/MixDivisor:double(E.Kernel.W[Hover-9])/KernelDivisor;
            Text(640,515,FString::Printf(TEXT("系数   %+.4f"),Factor),13,Mint,true);
        }
        if(Edit.bPlaced || (bDragging && bSavedDrag))
        {
            const V Mid=V(936,342)+Edit.Offset*3;
            const double Size=384*Edit.Scale;
            if(Edit.Offset.Size()>8 && Mid.X<726)
                Canvas->K2_DrawTexture(Prints[16],Origin+(Mid-V(Size,Size)*.5)*U,V(Size,Size)*U,
                    V(Edit.Flip?1.:0.,0),V(Edit.Flip?-1.:1.,1),FLinearColor(1,1,1,.59f),BLEND_Additive,Edit.Angle,V(.5f,.5f));
            V Corner[4]={{-1,-1},{1,-1},{1,1},{-1,1}};
            for(auto& Point:Corner) Point=Origin+(Mid+Point.GetRotated(Edit.Angle)*(Size*.5))*U;
            for(int I=0;I<4;++I)
                Canvas->K2_DrawLine(Corner[I],Corner[(I+1)%4],1.5*U,Result.Pass?Mint:Pale);
        }
        const FString State=!Edit.bPlaced?TEXT("拖动整图至接收面"):Result.Pass?TEXT("匹配"):!Result.Clean?TEXT("残留亮边"):
            !Result.Lit?TEXT("接收器未匹配"):Result.IoU>=.9 && !Result.Fits?TEXT("净空不足"):TEXT("未匹配");
        Text(745,565,State,15,Result.Pass?Mint:Gold);
        Text(936,565,FString::Printf(TEXT("多余 %d    缺失 %d"),Result.Extra,Result.Missing),13,Muted);
        Text(666,600,FString::Printf(TEXT("缩放   %.2f / 5     旋转   %.0f°     镜像   %s"),Edit.Scale,Edit.Angle,
            Edit.Flip?TEXT("开"):TEXT("关")),13,Pale,true);
        Rect(76,621,1128,1,Muted);
        Text(640,687,TEXT("左键  拖动整图      滚轮  缩放      Q E  旋转      F  镜像      Ctrl+Z  撤销      R  复位      右键  取消      Tab  应用"),14,Pale,true);
        if(Now-StartTime<.45) Rect(75,88+(Now-StartTime)*1180,1130,2,Blue);
    }
    else
    {
        Rect(47,39,3,40,Blue);
        Text(64,47,Title,16,Blue);
        FString Status=bDone?TEXT("光谱分离   /   章节完成"):bWaiting?TEXT("通道已开启"):
            Lesson(Step)==1?FString::Printf(TEXT("取样   %d / 3"),Step-1):TEXT("SPECTRUM");
        Text(64,72,Status,14,bWaiting?Mint:Pale);
        Rect(637,359,6,2,Pale);Rect(639,357,2,6,Pale);
        if(bDone) Text(640,242,TEXT("SPECTRUM    /    章节完成"),26,Mint,true);
        if(!bLive && Street.Equipped>=0)
        {
            Text(64,106,FString::Printf(TEXT("%s    %d / 3"),FSpectrumStreet::Label(Street.Equipped),
                int(FPlatformMath::CountBits(uint64(Street.Owned)))),15,Mint);
            Text(640,651,TEXT("滚轮  切换      左键  使用      右键  收回"),14,Pale,true);
        }
        if(!bLive && Street.Focus>=0)
        {
            Text(640,684,TEXT("Tab  查看立体图"),15,Mint,true);
            const double Seconds=Stereo.Plates[Street.Focus].Remaining;
            if(Seconds>0.) Text(640,70,FString::Printf(TEXT("复原   %.1f s"),Seconds),14,Gold,true);
        }
        else if(!bWaiting)
        {
            if(Remaining>0)
                Text(975,50,FString::Printf(TEXT("IoU  %.1f%%     复原  %.1f s"),100.*Result.IoU,Remaining),15,Gold);
            if(bLive) Text(640,52,FString::Printf(TEXT("%s      T  %d"),*Mode,E.Threshold),15,Blue,true);
            Text(640,684,bLive?TEXT("中键  返回     Tab  冻结编辑"):
                InView()||Remaining>0?TEXT("中键  光谱观察     Tab  冻结编辑"):TEXT("中键  光谱观察"),14,Pale,true);
        }
    }
    if(bEdit || bLive)
    {
        FString Keys=TEXT("1 / 2 / 3  观察 R G B     4  矩阵输出      M  混色预设      K  滤波预设");
        if(Step>=4) Keys+=TEXT("      Shift + 滚轮  阈值");
        if(Step>=5) Keys+=TEXT("      C  红绿差");
        Text(640,650,Keys,15,Blue,true);
    }
    if(Now<NoticeEnd) Text(640,106,Notice,15,Gold,true);
}
