#include "EditOverlay.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "GameFramework/HUD.h"
#include "GlobalRenderResources.h"

FEditOverlay::FEditOverlay(AHUD& Owner,UCanvas* Surface,UFont* Font,bool IsEditing,float Seconds)
    : Hud(Owner),Canvas(Surface),Typeface(Font),Editing(IsEditing),VisorTime(Seconds),
      U(FMath::Min(Surface->SizeX/1280.f,Surface->SizeY/720.f)),Width(Surface->SizeX/U),Height(Surface->SizeY/U)
{
}

void FEditOverlay::Flush()
{
    if(Lines.IsEmpty()) return;
    FCanvasTriangleItem Batch(Lines,GWhiteTexture);
    Batch.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Batch);
    Lines.Reset();
}

void FEditOverlay::Line(V A,V B,FLinearColor TintColor,float Opacity,float LineWidth)
{
    if(Opacity<=.001f) return;
    TintColor.A=Opacity;
    const V Dir=(B-A).GetSafeNormal();
    const V W=V(-Dir.Y,Dir.X)*(.5*FMath::Max(1.,U*LineWidth));
    FCanvasUVTri Face{};
    Face.V0_Color=Face.V1_Color=Face.V2_Color=TintColor;
    Face.V0_Pos=A-W;Face.V1_Pos=A+W;Face.V2_Pos=B+W;
    Lines.Add(Face);
    Face.V1_Pos=Face.V2_Pos;Face.V2_Pos=B-W;
    Lines.Add(Face);
}

void FEditOverlay::Readout(V P,const FString& Message,FLinearColor Color,int FontHeight)
{
    FSlateFontInfo Font(Typeface,FMath::Max(9,FMath::RoundToInt((FontHeight+1)*U)),TEXT("Medium"));
    Font.LetterSpacing=24;
    FCanvasTextItem Item(P,FText::FromString(Message),Font,Color);
    Item.EnableShadow(FLinearColor(.001f,.006f,.02f,.84f),V(1,1));
    Canvas->DrawItem(Item);
}


void FEditOverlay::Scan(V Size)
{
    const V C=Size*.5;
    const float T=FMath::Clamp(VisorTime/BootDuration,0.f,1.f);
    Pulse=T<1?FMath::Sin(UE_PI*T):0.f;
    Lines.Reserve(T<1?360:160);
    // Lens calibration. A single sweep, with no input lock and no full-screen flash.
    if(T<1)
    {
        const double ScanY=Size.Y*(1.15*T-.075);
        Hud.DrawRect(FLinearColor(.004f,.03f,.10f,.16f*Pulse),0,0,Size.X,Size.Y);
        for(int I=-16;I<=16;++I)
        {
            const double GridX=C.X+I*42*U;
            Line(V(GridX,0),V(GridX,Size.Y),LensBlue,Pulse*(I%4?.08f:.16f));
        }
        for(int I=-10;I<=10;++I)
        {
            const double H=C.Y+I*42*U;
            Line(V(0,H),V(Size.X,H),LensBlue,Pulse*(I%4?.08f:.16f));
        }
        for(int I=0;I<22;++I)
        {
            const double H=ScanY-I*4.*U;
            Hud.DrawRect(FLinearColor(.008f,.32f,1.f,.20f*Pulse*FMath::Square(1.f-I/22.f)),0,H-4*U,Size.X,4*U);
            Line(V(0,H),V(Size.X,H),Ice,.085*Pulse*(1.-I/22.));
        }
        Line(V(0,ScanY),V(Size.X,ScanY),Ice,.94f*Pulse,1.5);
        Line(V(0,ScanY+3*U),V(Size.X,ScanY+3*U),Red,.25f*Pulse);
        // Short coded segments at the sides of the active scan.
        for(int D:{-1,1}) for(int I=0;I<10;++I)
        {
            const int Bits=(I*73+int(T*22)*43+D*19)&127;
            V P(C.X+D*(C.X-38*U),ScanY-(6+I*6)*U);
            Line(P,P-V(D*(4+Bits%29)*U,0),Ice,.65f*Pulse,I%3?1:2);
        }
        const V Reach=(C-V(43,51)*U)*FMath::InterpEaseOut(.16,1.,double(T),3.);
        for(int I:{-1,1}) for(int J:{-1,1})
        {
            const V Corner=C+Reach*V(I,J);
            for(V Leg:{V(-I*46,0),V(0,-J*29)})
            {
                Line(Corner+V(I*3*U,0),Corner+Leg*U+V(I*3*U,0),Red,.44f*Pulse,2.);
                Line(Corner,Corner+Leg*U,Ice,Pulse,2.);
            }
        }
    }
    Flush();
    // Small world-time indicator stays outside the working area.
    const V Status(52*U,35*U);
    for(int I:{0,1}) Hud.DrawRect(Ice,Status.X+(I*5)*U,Status.Y+3*U,2*U,11*U);
    Readout(Status+V(18,0)*U,T<1?FString::Printf(TEXT("同步视野   %02d%%"),int(T*100)):TEXT("时间冻结   /   图像编辑"),Ice);
}

void FEditOverlay::Selection(TConstArrayView<V> Frame,V Center,double Angle,double MinHalf,float Snap,float Transform)
{
    const float Shift=FMath::Max(Pulse,Transform);
    for(int I=0;I<4;++I)
    {
        const V A=Frame[I],B=Frame[(I+1)%4];
        V Tangent=(B-A).GetSafeNormal();
        const double L=(B-A).Size();
        const V Leg=Tangent*FMath::Min(15.*U,L*.24);
        Line(A,B,LensBlue,.92f,1.);
        if(Shift>.01)
        {
            const V Split=V(2.5*Shift*U,0);
            Line(A+Split,B+Split,Red,.40*Shift);
            Line(A-Split,B-Split,Ice,.45*Shift);
        }
        Line(A,A+Leg,Ice,1,2.2f);
        Line(B,B-Leg,Ice,1,2.2f);
        if(L>86*U)
        {
            V N=V(-Tangent.Y,Tangent.X)*U;
            for(int K=1;K<12;++K)
            {
                V P=A+(B-A)*(K/12.);
                Line(P,P+N*(K%3?3.:6.),Ice,K%3?.48:.90);
            }
        }
        if(I<2 && L>120*U)
        {
            const V Depth=Frame[(I+3)%4]-A;
            for(int K=1;K<=2;++K)
            {
                V P=A+(B-A)*(K/3.);
                Line(P,P+Depth,LensBlue,.09+.13*Shift);
            }
        }
    }
    if(MinHalf<14*U){Flush();return;}
    for(int I=0;I<4;++I)
    {
        V Axis=V(1,0).GetRotated(90.*I+Angle)*U;
        Line(Center+Axis*3.,Center+Axis*9.,Ice,.88f,1.25);
    }
    if(FMath::Abs(Angle)>.01 && Shift>0)
    {
        for(int I=-8;I<=8;++I)
        {
            const V Axis=V(0,-1).GetRotated(Angle+I*5.)*U;
            Line(Center+Axis*24.,Center+Axis*(I%3?27.:31.),Ice,Shift*(I==0?1:.6),I==0?2:1);
        }
    }
    Flush();
    if(Snap>0) Readout(Center+V(36,-9)*U,FString::Printf(TEXT("%.0f°  锁定"),Angle),Ice);
}

void FEditOverlay::Stroke(float A,float B,float C,float D,float Opacity,float WidthPx)
{
    Hud.DrawLine((X+A)*U,(Y+B)*U,(X+C)*U,(Y+D)*U,Tint(Blue,Opacity),FMath::Max(1.f,U*WidthPx));
}

void FEditOverlay::Plate(float Left,float Top,float W,float H)
{
    const float R=Left+W,D=Top+H,K=FMath::Min(13.f,H*.27f);
    // Chamfer opposing corners. Keep the outer instruments off the sightline.
    const V Rim[]={{Left+K,Top},{R,Top},{R,D-K},{R-K,D},{Left,D},{Left,Top+K}};
    TArray<FCanvasUVTri> Fill;
    Fill.Reserve(4);
    for(int I=1;I<5;++I)
    {
        FCanvasUVTri Tri{};
        Tri.V0_Pos=(V(X,Y)+Rim[0])*U;
        Tri.V1_Pos=(V(X,Y)+Rim[I])*U;
        Tri.V2_Pos=(V(X,Y)+Rim[I+1])*U;
        Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Tint(FLinearColor(.002f,.016f,.031f),.81f);
        Fill.Add(Tri);
    }
    Canvas->K2_DrawTriangle(nullptr,Fill);
    Stroke(Left,Top+K,Left+K,Top,.94f,1.6f);
    Stroke(Left+K,Top,R,Top,.36f);
    Stroke(Left,Top+K,Left,D,.42f);
    Stroke(Left,D,R-K,D,.24f);
    Stroke(R-K,D,R,D-K,.95f,1.5f);
    Stroke(R,Top,R,D-K,.28f);
    Stroke(Left+K,Top,Left+K+29,Top,1.f,2);
    if(H>60)
    {
        for(int J=0;J<5;++J)
        {
            const float A=R-12-J*6;
            Hud.DrawLine((X+A)*U,(Y+Top+6)*U,(X+A-4)*U,(Y+Top+12)*U,
                Tint(J<2?Amber:Blue,J<2?.96f:.44f),2*U);
        }
        Stroke(R-29,D,R-K,D,.9f,2);
    }
}

void FEditOverlay::MouseHint(V Center,float H,EMouseHint Part,float Opacity,bool InTray)
{
    const double K=H/28.;
    const auto Cyan=Tint(Blue,Opacity),Hot=Tint(Amber,Opacity);
    auto MouseLine=[&](V A,V B,FLinearColor C,double Thickness=1.45)
    {
        const V P=Center+A*K,Q=Center+B*K;
        Hud.DrawLine(P.X,P.Y,Q.X,Q.Y,C,FMath::Max(1.,Thickness*K));
    };
    for(int Side:{-1,1})
    {
        const bool Active=Part==(Side<0?EMouseHint::Left:EMouseHint::Right);
        auto P=[&](double A,double B){return V(A*Side,B);};
        // Fill the selected switch up to the wheel recess.
        if(Active)
        {
            for(int Row=0;Row<10;++Row)
            {
                const double Edge=Row<4?4.5+Row*1.15:8.6;
                MouseLine(P(Row<2?1.:3.2,-12+Row),P(Edge,-12+Row),Hot,1.25);
            }
        }
        const V Cap[]={P(1,-13),P(5,-12.6),P(8,-10.5),P(9.5,-7.5),P(9.5,-2),P(3,-2)};
        for(int J=1;J<6;++J) MouseLine(Cap[J-1],Cap[J],Active?Hot:Cyan);
        MouseLine(P(1,-13),P(1,-10),Active?Hot:Cyan);
        const V Shell[]={P(0,.3),P(9.5,.3),P(9.5,6),P(8,10),P(5,12.5),P(0,13.5)};
        for(int J=1;J<6;++J) MouseLine(Shell[J-1],Shell[J],Cyan);
        if(InTray && Active)
        {
            MouseLine(P(17,-10),P(13,-6),Hot,2);
            MouseLine(P(13,-6),P(17,-2),Hot,2);
        }
    }
    const bool Scroll=Part==EMouseHint::Wheel;
    MouseLine(V(0,-10),V(0,-1.5),Scroll?Hot:Cyan,Scroll?4.5:2.4);
    if(Scroll)
    {
        for(int D:{-1,1})
        {
            const double T=D<0?-6:5;
            MouseLine(V(13,T),V(16,T+D*3),Hot,1.8);
            MouseLine(V(16,T+D*3),V(19,T),Hot,1.8);
        }
    }
}

void FEditOverlay::Text(float A,float B,const FString& Value,float Size,FLinearColor Color,float Opacity,int Tracking,bool Decode)
{
    if(Value.IsEmpty()) return;
    FSlateFontInfo Font(Typeface,FMath::Max(9.f,FMath::RoundToFloat((Size+(Size>=14?2.f:1.f))*U)),
        Size>=14 || Tracking>0 ? TEXT("Vector") : TEXT("Medium"));
    Font.LetterSpacing=Tracking;
    const V Pos(FMath::RoundToFloat((X+A)*U),FMath::RoundToFloat((Y+B)*U));
    FString Display=Value;
    // Decode only the next few glyphs, left to right, with a slight row delay.
    if(Editing && VisorTime<BootDuration && Decode)
    {
        const float Offset=FMath::Clamp((Y+B)/Height,0.f,1.f)*.165f+.06f*(X+A)/Width;
        const float Reveal=FMath::Clamp((VisorTime-Offset)/.22f,0.f,1.f);
        const int Count=FMath::FloorToInt(Reveal*Value.Len());
        const TCHAR* Symbols=TEXT("01ABCDEF3579#<>/");
        if(Reveal<1.f)
        {
            Display=Value.Left(Count);
            for(int I=Count;I<FMath::Min(Count+3,Value.Len());++I)
                Display.AppendChar(Symbols[(I*7+int(VisorTime*55)+int(A))&15]);
            Opacity*=FMath::Min(1.f,Reveal*5);
            if(Opacity<.01f) return;
            Color=FLinearColor(.08f,.64f,1.f);
        }
    }
    V Cursor=Pos;
    auto Run=[&](const FString& Span)
    {
        if(Span.IsEmpty()) return;
        FCanvasTextItem Label(Cursor,FText::FromString(Span),Font,Tint(Color,Opacity));
        Label.EnableShadow(Tint(FLinearColor(.001f,.006f,.028f),.94f*Opacity),V(1,1));
        Canvas->DrawItem(Label);
        Cursor.X+=Label.DrawnSize.X;
    };
    // Do this after the visor reveal so icons follow the text animation.
    int32 Start=0;
    for(int32 I=0;I+1<Display.Len();++I)
    {
        EMouseHint Part;
        if(Display[I]==TEXT('左') && Display[I+1]==TEXT('键')) Part=EMouseHint::Left;
        else if(Display[I]==TEXT('右') && Display[I+1]==TEXT('键')) Part=EMouseHint::Right;
        else if(Display[I]==TEXT('滚') && Display[I+1]==TEXT('轮')) Part=EMouseHint::Wheel;
        else continue;
        Run(Display.Mid(Start,I-Start));
        MouseHint(Cursor+V(11,11)*U,21*U,Part,Opacity,false);
        Cursor.X+=(Part==EMouseHint::Wheel?29:22)*U;
        ++I;
        Start=I+1;
    }
    Run(Start?Display.Mid(Start):Display);
}

void FEditOverlay::Ticks(float A,float B,int Count,int Active)
{
    for(int J=0;J<Count;++J)
    {
        float K=A+J*5;
        bool Major=J%5==0;
        float L=Major?4.f:1.5f;
        Stroke(K,B-L,K,B+L,J<=Active?(Major?.94f:.54f):.21f);
    }
}

void FEditOverlay::Timer(float Remaining,int TimerCount)
{
    if(Remaining>0)
    {
        Alpha=1;
        X=Width-225;
        Y=49;
        Plate(-10,-5,214,36);
        Stroke(58,4,58,21,.58f);
        Ticks(0,13,11,FMath::CeilToInt(Remaining));
        Text(67,3,FString::Printf(TEXT("%s  %.1f s"),Editing?TEXT("暂停"):TimerCount>1?TEXT("最早复原"):TEXT("复原"),Remaining),11,Blue,.94f);
    }
}

void FEditOverlay::Tray(float TrayAlpha,ETools Tools,V Delta,double Scale,double Angle,bool Mirror,double Match)
{
    if(TrayAlpha<=0) return;
    Alpha=TrayAlpha;
    X=(Width-1130)*.5f;
    Y=Height-80+(1-Alpha)*16;
    Plate(-16,-5,1162,72);
    const bool Stereo=Tools==ETools::Stereo;
    if(Stereo)
    {
        Ticks(268,12,21,FMath::RoundToInt(Match*20));
        Text(395,3,Delta.X==0?TEXT("立体图    /    拖动副本"):Match>=.90?TEXT("立体图    /    轮廓匹配"):TEXT("立体图    /    背景残留"),
            10,Match>=.90?Blue:Bright,.95f);
        Text(567,3,FString::Printf(TEXT("IoU   %.1f%%"),Match*100.),10,Dim);
    }
    else
    {
        Ticks(268,12,21,FMath::RoundToInt(Scale*4));
        Text(395,3,FString::Printf(TEXT("缩放  %.2f / 5    旋转  %.0f°    镜像  %s"),Scale,Angle,Mirror?TEXT("开"):TEXT("关")),10,Bright,.84f);
    }
    Text(692,3,FString::Printf(TEXT("位移  %+.0f   %+.0f  px"),Delta.X,Delta.Y),10,Dim,.85f);
    auto Key=[&](float Left,float Offset,const TCHAR* Label,const TCHAR* Action)
    {
        if(Left>0) Stroke(Left-22,39,Left-22,54,.55f);
        Hud.DrawRect(Tint(Blue,.14f),(X+Left-5)*U,(Y+34)*U,(Offset-3)*U,25*U);
        Stroke(Left-5,59,Left+Offset-8,59,.76f);
        Text(Left,36,Label,11,Blue,1.f,22);
        Text(Left+Offset,36,Action,11,Bright,.83f);
    };
    auto MouseKey=[&](float Left,EMouseHint Part,const TCHAR* Action)
    {
        if(Left>0) Stroke(Left-22,39,Left-22,54,.55f);
        MouseHint(V(X+Left+15,Y+46)*U,31*U,Part,1.f,true);
        Text(Left+46,36,Action,11,Bright,.94f);
    };
    MouseKey(0,EMouseHint::Left,Stereo?TEXT("左右拖动"):TEXT("框选 / 拖动"));
    if(Tools!=ETools::Normal) Text(186,36,TEXT("缩放锁定"),11,Dim);
    else MouseKey(186,EMouseHint::Wheel,TEXT("缩放"));
    if(Stereo) Text(325,36,TEXT("旋转锁定      镜像锁定"),11,Dim);
    else if(Tools==ETools::Depth) Text(325,36,TEXT("左右拖动  /  深度"),11,Blue);
    else
    {
        Key(325,40,TEXT("Q E"),TEXT("旋转"));
        Key(447,26,TEXT("F"),TEXT("镜像"));
    }
    Key(559,78,TEXT("CTRL+Z"),TEXT("撤销"));
    Key(722,28,TEXT("R"),TEXT("复位"));
    MouseKey(841,EMouseHint::Right,TEXT("取消"));
    Key(990,51,TEXT("TAB"),TEXT("确认退出"));
}
