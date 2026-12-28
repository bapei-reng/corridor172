#include "SkyRunHUD.h"
#include "CanvasItem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

void ASkyRunHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!bReady || !Canvas || !Canvas->SizeX || !Canvas->SizeY) return;
    Display();
}

void ASkyRunHUD::Display()
{
    using namespace SkyRun;
    const V Size(Canvas->SizeX,Canvas->SizeY),Mid=Size*.5;
    const double U=FMath::Min(Size.X/1280.,Size.Y/720.);
    const V Origin=Mid-V(640,360)*U;
    const double Now=FPlatformTime::Seconds(),TimeLeft=FMath::Clamp(Window-(Now-Started),0.,Window);
    const FLinearColor Ice(.66f,.78f,.86f),White(1,1,1),GuideInk(.85f,.9f,.92f),ReadyInk(1,1,1);
    auto Text=[&](V P,FString S,int FontSize,FLinearColor C,bool Center=false,bool Digital=false)
    {
        if(P.X<-400 || P.Y<-50 || P.X>Size.X+400 || P.Y>Size.Y+50) return;
        FSlateFontInfo Font(Face.Get(),FMath::Max(9,FMath::RoundToInt(FontSize*U)),Digital?TEXT("Display"):TEXT("Regular"));
        FCanvasTextItem T(P,FText::FromString(S),Font,C);
        T.bCentreX=Center;T.bCentreY=true;
        T.EnableShadow(FLinearColor::Black,V(1.2,1.2));
        T.bOutlined=true;
        T.OutlineColor=FLinearColor(.001f,.008f,.016f,.87f);
        Canvas->DrawItem(T);
    };
    auto Label=[&](double X,double Y,FString S,int F,FLinearColor C,bool Center=false)
    {
        Text(Origin+V(X,Y)*U,S,F,C,Center);
    };
    auto Line=[&](V A,V B,FLinearColor C,double W=1.5)
    {
        DrawLine(A.X,A.Y,B.X,B.Y,C,FMath::Max(1.,W*U));
    };
    auto Corners=[&](V P,double R,double L,FLinearColor C)
    {
        for(int X:{-1,1}) for(int Y:{-1,1})
        {
            const V K=P+V(X,Y)*R*U;
            Line(K,K-V(X*L,0)*U,C,2);
            Line(K,K-V(0,Y*L)*U,C,2);
        }
    };
    auto Locate=[&](FVector Goal,FString S,FLinearColor C)
    {
        V P;
        bool In=PlayerOwner->ProjectWorldLocationToScreen(Goal,P,true);
        if(!In)
        {
            FVector Right=PlayerOwner->PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector);
            P=Mid+V(((Goal-PlayerOwner->GetCharacter()->GetActorLocation())|Right)>0?Size.X:-Size.X,0);
        }
        P.X=FMath::Clamp(P.X,96.*U,Size.X-96.*U);
        P.Y=FMath::Clamp(P.Y,115.*U,Size.Y-140.*U);
        Corners(P,11,7,C);Text(P+V(0,26)*U,S,13,C,true);
    };
    static const TCHAR* Names[]={TEXT("断桥下的第二条路"),TEXT("镜中的三处触点"),TEXT("格栅之下"),TEXT("空中改道"),TEXT("从入口上方穿过去")};
    static const TCHAR* Tasks[]={
        TEXT("站进地面四角标，朝断桥横移，让两截光带接上"),
        TEXT("把圆、三角和短分叉同时对上，接通左墙"),
        TEXT("让格栅的齿嵌进斜纹空隙，铺满八块踏板"),
        TEXT("中键预演   /   沿地面箭头跑跳，离地后立刻按 Tab"),
        TEXT("站进四角标，让三段弧合拢，再补上带齿弧片")};
    static const TCHAR* Runs[]={
        TEXT("跑下斜坡，在末端双线前按空格，跳到对面"),
        TEXT("对准左侧带齿墙的起跳线   /   助跑，跳向墙边"),
        TEXT("沿坡跑到底   /   靠右绕过低梁，别停下"),
        TEXT("跑上斜台，末端起跳，再沿长坡回到上层"),
        TEXT("沿左墙起跳，蹬墙后穿过光环，落稳")};
    if(bDone)
    {
        // Keep the chapter result legible even when the landing rail is behind it.
        auto At=[&](double X,double Y){return Mid+V(X,Y)*U;};
        DrawRect(FLinearColor(.0015f,.008f,.016f,.91f),Mid.X-255*U,Mid.Y-135*U,510*U,270*U);
        for(int X:{-1,1}) for(int Y:{-1,1})
        {
            const V P=At(X*255,Y*135);
            Line(P,P-V(22*X,0)*U,Ice,2);
            Line(P,P-V(0,12*Y)*U,Ice,2);
        }
        Text(At(0,-92),TEXT("05  /  05"),16,Ice,true,true);
        for(int I=0;I<5;++I) Line(At(-91+I*38,-69),At(-61+I*38,-69),Ice,3);
        Text(At(0,-18),TEXT("第一大关完成"),33,White,true);
        Text(At(0,28),TEXT("把路画进空中    /    已安全落地"),16,Ice,true);
        Line(At(-214,65),At(214,65),FLinearColor(.22f,.3f,.34f,.55f),1);
        Text(At(-111,95),TEXT("Backspace   重玩终关"),14,White,true);
        Text(At(111,95),TEXT("Enter   重玩整章"),14,White,true);
        return;
    }
    Text(Origin+V(37,39)*U,FString::Printf(TEXT("0%d   /   05"),Stage+1),17,GuideInk,false,true);
    Label(163,39,Names[Stage],19,White);
    for(int I=0;I<5;++I)
    {
        const V P=Origin+V(38+I*38,64)*U;
        Line(P,P+V(30,0)*U,I<=Stage?Ice:FLinearColor(.16f,.25f,.3f),I==Stage?4:2);
    }
    const FVector P=PlayerOwner->GetCharacter()->GetActorLocation();
    FString Task=bSolved?Runs[Stage]:Tasks[Stage];
    if(!bEdit && !bSolved && Stage==0 && bVisible && Puzzle.Aligned)
        Task=TEXT("两段已对齐   /   按 Tab，框住整块取样板");
    if(!bEdit && !bSolved && Stage==3 && bHold)
        Label(640,222,TEXT("Tab   空中接台"),22,GuideInk,true);
    if(!bEdit && bSolved && !bWall && !bKicked && (Stage==1 || Stage==4))
    {
        const double Side=Stage==1?1000-P.X:P.X+1830;
        const double Ahead=Stage==1?-1080-P.Y:P.Y+400;
        if(Ahead>0 && FMath::Abs(Side)<50)
        {
            Task=TEXT("沿虚线助跑，在双线处按空格，保持向前");
            if(Ahead<130) Label(640,228,TEXT("空格   起跳"),22,GuideInk,true);
        }
    }
    if(bWall)
    {
        const double D=Stage==1?-260-P.Y:1050+P.Y;
        const bool Ready=FMath::Abs(D)<=83;
        Task=Ready?TEXT("现在！  空格蹬墙"):TEXT("沿墙前进   /   看前方双线");
        Label(640,238,Task,25,Ready?GuideInk:Ice,true);
    }
    if(!bEdit || bSolved)
    {
        Label(38,93,Task,15,White);
        Label(38,671,bSolved?TEXT("WASD 移动     空格 跳跃 / 蹬墙     Tab 慢放     Backspace 回检查点"):
            Stage==3?TEXT("Tab 慢放编辑     中键 预演     空格 跳跃     Backspace 回检查点"):
            TEXT("Tab 慢放编辑     空格 跳跃     Backspace 回检查点"),14,Ice);
        if(!bSolved && Stage!=3 && (!bVisible || !Puzzle.Aligned))
            Locate(Sight[Stage]-FVector(0,0,155),TEXT("观察点"),GuideInk);
        if(!bSolved && Stage==3 && !bHold)
        {
            Locate({-78,2110,-853},TEXT("起跳"),GuideInk);
            if(bLive)
            {
                // Dry run at 600 cm/s, starting 90 cm out, on the same two sight planes.
                const double D=90+FMath::Fmod(Now,5.)*60,T=D/600.;
                const FVector Eye(-100-D,2110,-698+420*T-490*T*T);
                const FVector Delta=Eye+(FarArc-Eye)*((NearArc.Y-Eye.Y)/(FarArc.Y-Eye.Y))-NearArc;
                const bool Locked=FMath::Abs(Delta.X)<=20 && FMath::Abs(Delta.Z)<=20;
                V Gauge=Origin+V(1000,185)*U;
                for(int I=0;I<32;++I)
                {
                    const V C=Gauge+(I<16?V(Delta.X,-Delta.Z)*U:V::ZeroVector);
                    Line(C+V(45*U,0).GetRotated(I*11.25),C+V(45*U,0).GetRotated((I+1)*11.25),
                        Locked?ReadyInk:I<16?GuideInk:Ice,5);
                }
                Text(Gauge+V(0,83)*U,Locked?TEXT("预演  /  此时提交"):TEXT("预演  /  等待合拢"),15,Locked?ReadyInk:White,true);
            }
        }
        if(bSolved && !bWall)
        {
            FVector Aim;
            switch(Stage)
            {
                case 0:Aim={500,-1400,-354};break;
                case 1:Aim=bKicked?FVector(634,228,-362):FVector(1000,-1090,-373);break;
                case 2:Aim={545,1970,-834};break;
                case 3:Aim=P.X<-1450?FVector(-1710,-45,396):FVector(-1630,2110,-767);break;
                default:Aim=bKicked?Ring:FVector(-1830,-391,386);
            }
            Locate(Aim,(Stage==1 || Stage==4) && !bKicked?TEXT("沿轨"):TEXT("落点"),Ice);
        }
        Corners(Mid,3,2,White);
        if(Ghost>0) Label(1040,90,FString::Printf(TEXT("残影 %.1fs   /   无碰撞"),Ghost),14,GuideInk);
    }
    if(!bSolved && bVisible)
    {
        for(int I=0;I<2;++I)
        {
            const FLinearColor Col=I?(Puzzle.Safe?ReadyInk:Ice):GuideInk;
            const V UV[]={V(-64,-64),V(64,-64),V(64,64),V(-64,64)};
            for(int K=0;K<4;++K) Line(Screen(I,UV[K]),Screen(I,UV[(K+1)%4]),Col,1.5);
            Text(Screen(I,{0,-64})-V(0,18)*U,I?TEXT("接收面"):TEXT("取样"),14,Col,true);
        }
    }
    if(bSolved && bEdit)
    {
        Label(640,412,FString::Printf(TEXT("慢放  %.1f s    /    Tab 恢复"),TimeLeft),15,Ice,true);
    }
    if(bEdit && !bSolved)
    {
        if(Stage==1 && bVisible && Edit.Selected && Edit.Offset.GetAbsMax()<65)
        {
            const FVector Landing=Puzzle.Safe?FVector(634,228,-377):FVector(710,-495,-847);
            V End;
            if(PlayerOwner->ProjectWorldLocationToScreen(Landing,End,true))
            {
                const V Start=Screen(1,{0,64});
                const V Control=Start+V(-100,100)*U;
                const FLinearColor Path=Puzzle.Safe?ReadyInk:GuideInk;
                auto Point=[&](double T)
                {
                    return Start*FMath::Square(1-T)+Control*(2*T*(1-T))+End*(T*T);
                };
                for(int I=0;I<20;I+=2) Line(Point(I*.05),Point((I+1)*.05),Path,2);
                Corners(End,10,6,Path);
                Text(End+V(0,21)*U,Puzzle.Safe?TEXT("出口台"):TEXT("下方回收台"),13,Path,true);
            }
        }
        if(Stage==1)
            Label(640,109,FString::Printf(TEXT("圆  ·  三角  ·  短分叉      已对齐  %d / 3"),Puzzle.Result.Matches),16,White,true);
        if(Stage==2)
        {
            int Filled=0;
            for(int Cell=0;Cell<8;++Cell)
            {
                bool Fits=true;
                for(int Y=0;Y<128 && Fits;++Y) for(int X=16*Cell;X<16*(Cell+1);++X)
                {
                    const int I=Y*128+X;
                    if(Puzzle.Goal[I]!=Puzzle.Result.Pixels[I]){Fits=false;break;}
                }
                Filled+=Fits;
                const V A=Origin+V(528+28*Cell,134)*U;
                Line(A,A+V(22,0)*U,Fits?White:Ice,Fits?6:1);
            }
            Label(640,109,FString::Printf(TEXT("格栅嵌合    %d / 8"),Filled),16,White,true);
        }
        if(Stage==4) Label(640,109,TEXT("补上右上弧片   /   外齿和凹口要同时吻合"),16,White,true);
        const double Scale=FMath::Clamp((Now-Started)/.45,0.,1.);
        for(int X:{-1,1}) for(int Y:{-1,1})
        {
            V Q=Mid+V(X*605,Y*304)*U*(.77+.23*Scale);
            Line(Q,Q-V(X*36,0)*U,Ice,2);Line(Q,Q-V(0,Y*30)*U,Ice,2);
        }
        const TCHAR* Status=TEXT("斜线处缺失，交叉纹处多余");
        if(!bVisible) Status=TEXT("目标未完整入镜，移动鼠标至边缘转头");
        else if(!Edit.Selected) Status=TEXT("从取样板一角外侧拖到对角，完整框选");
        else if(!Edit.Placed) Status=Stage==4?TEXT("把弧片拖进右上方斜线缺口"):TEXT("从取样板拖到接收面中心");
        else if(!Puzzle.Aligned) Status=Stage==3?TEXT("等待两道弧靠拢"):TEXT("回到四角标内，横移对齐接缝");
        else if(Puzzle.Safe) Status=bReach?TEXT("已接通   /   Tab 确认"):TEXT("已接通，当前轨迹无法落地");
        else if(Stage==1) Status=TEXT("看短分叉朝哪一侧，再调整镜像方向");
        else if(Stage==2) Status=TEXT("旋转格栅，再用滚轮让齿距吻合");
        else if(Stage==4) Status=Edit.Scale>.6?TEXT("弧片太大，用滚轮缩小"):TEXT("对齐两端，再看外齿和凹口的方向");
        Label(640,583,Status,17,Puzzle.Safe && bReach?ReadyInk:White,true);
        Label(640,615,FString::Printf(TEXT("重合 %.1f%%      %.0f°      ×%.2f      %s"),Puzzle.Result.IoU*100,Edit.Angle,Edit.Scale,Edit.Flip?TEXT("镜像"):TEXT("原向")),14,Ice,true);
        Label(640,682,TEXT("左键 框选 / 拖动    Q E 转 90°    Shift + Q E 微调    F 镜像    滚轮 缩放    Ctrl+Z 撤销    R 复位    右键 取消    Tab 提交"),14,White,true);
        const FLinearColor Timer=TimeLeft<1.25?GuideInk:Ice;
        // Keep the dial in the gap instead of obscuring the keyed piece.
        V Dial=Mid;
        if(bVisible)
        {
            const double Side=Stage==0?-64.:64.;
            Dial=(Screen(0,{Side,0})+Screen(1,{-Side,0}))*.5;
        }
        V Last=Dial+V(0,-24)*U;
        for(int J=1;J<=60*TimeLeft/Window;++J)
        {
            V Q=Dial+V(0,-24*U).GetRotated(J*6.);
            Line(Last,Q,Timer,2.3);Last=Q;
        }
        Text(Dial,FString::Printf(TEXT("%.1f"),TimeLeft),12,Timer,true);
        if(Stage==0 || Stage==3 || Stage==4)
        {
            const V A=Origin+V(1036,199)*U;
            Corners(A,30,12,Ice);
            const V Gap=Puzzle.Gap.GetClampedToMaxSize(56);
            Corners(A+Gap*U,30,12,Puzzle.Aligned?ReadyInk:GuideInk);
            Text(A+V(0,67)*U,Puzzle.Aligned?TEXT("视差已对齐"):TEXT("接缝偏移"),14,Ice,true);
        }
        if(Stage==3)
        {
            Label(1036,303,bReach?TEXT("落点有效"):TEXT("落点不可达"),15,bReach?ReadyInk:GuideInk,true);
            if(bReach) Locate(Prediction,TEXT("预计落点"),ReadyInk);
        }
        if(bVisible && Drag==1)
        {
            V B;
            if(Local(0,Pointer,B))
            {
                V UV[]={Anchor,V(B.X,Anchor.Y),B,V(Anchor.X,B.Y)};
                for(int I=0;I<4;++I) Line(Screen(0,UV[I]),Screen(0,UV[(I+1)%4]),White,2);
            }
        }
        if(bVisible && Edit.Selected && Drag!=1)
        {
            // Bracket the occupied geometry, not the empty border of a magnified tile.
            V A(64,64),B(-64,-64);
            for(int I=0;I<PixelCount;++I) if(Puzzle.Source[I])
            {
                const double X=I%128-64.,Y=I/128-64.;
                A.X=FMath::Min(A.X,X);A.Y=FMath::Min(A.Y,Y);
                B.X=FMath::Max(B.X,X+1);B.Y=FMath::Max(B.Y,Y+1);
            }
            if(A.X<B.X && A.Y<B.Y)
            {
                auto Map=[&](V Point){return Edit.Placed?Screen(1,Edit.Transform(Point)):Screen(0,Point);};
                V UV[]={A,V(B.X,A.Y),B,V(A.X,B.Y)};
                for(int I=0;I<4;++I)
                {
                    const V Corner=Map(UV[I]);
                    for(int J:{1,3})
                    {
                        const V Side=Map(UV[(I+J)%4])-Corner;
                        Line(Corner,Corner+Side.GetClampedToMaxSize(11*U),White,2);
                    }
                }
            }
        }
    }
    if(GuideEnd>Now) Label(640,547,Guide,16,Ice,true);
    if(NoteEnd>Now) Label(640,bEdit?162:592,Notice,15,GuideInk,true);
}
