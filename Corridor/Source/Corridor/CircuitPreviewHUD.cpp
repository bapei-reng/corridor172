#include "CircuitPreviewHUD.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "Misc/App.h"

namespace CircuitPreview
{
using V = FVector2D;
using Circuit::FQuad;
static const V PhotoSize(705,471);
static const FQuad Unit{V(0,0),V(1,0),V(1,1),V(0,1)};
static FQuad Corners(V A,V B,V C,V D)
{
    FQuad P{A,B,C,D};
    for (V& Q : P) Q = (Q + V(.5,.5)) / PhotoSize;
    return P;
}
static const FQuad Initial = Corners({128,116},{624,64},{555,403},{64,340});
static const FQuad Reference = Corners({76,56},{562,119},{597,336},{112,390});
static double CoverDistance(V Pixel) { return Pixel.X-1.2*Pixel.Y-389.; }

// Analytic calibration chart, rasterized once. Independent coefficients from the
// document's pixel example keep the test image independent of the solver under test.
static void Rasterize(TArray<FColor>& Data, bool Flat)
{
    const int W=Flat?1200:1410, H=Flat?800:942;
    Data.SetNumUninitialized(W*H);
    const FColor Ink(26,58,86), Track(34,103,163), Board(231,242,249), Fine(175,210,230);
    // Center lines in the rectified 600 x 400 measurement plane.
    struct FRun { V A,B; double R; };
    const FRun Runs[] = {
        {{116,114},{203,114},4},{{203,114},{260,171},4},{{260,171},{343,171},4},
        {{0,241},{155,241},4},{{155,241},{221,175},4},{{221,175},{235,175},4},
        {{286,296},{286,245},4},{{286,245},{339,192},4},{{339,192},{474,192},4},
        {{474,194},{547,194},4},{{547,194},{599,246},4},
        {{116,114},{116,66},2},{{116,66},{167,15},2},{{23,332},{122,332},2},
        {{122,332},{191,263},2},{{191,263},{267,263},2},{{326,365},{440,251},2},
        {{440,251},{512,251},2},{{512,251},{548,287},2},{{192,80},{284,80},2},
        {{284,80},{323,119},2},{{323,119},{421,119},2},{{421,119},{474,172},2},
        {{10,181},{64,181},2},{{64,181},{101,144},2},{{364,16},{407,59},2},
        {{407,59},{583,59},2},{{160,384},{217,327},2},{{217,327},{260,327},2}
    };
    for (int Y=0;Y<H;++Y) for (int X=0;X<W;++X)
    {
        const double Xp = (X+.5)*.5-.5, Yp = (Y+.5)*.5-.5;
        // A real foreground occluder in the captured photo. No board pixels
        // behind it survive to be recovered by adjusting the homography.
        if (!Flat && CoverDistance(V(Xp,Yp))>=0)
        {
            Data[Y*W+X] = (X+Y*3/4)%42<19 ? FColor(183,190,196) : FColor(206,212,215);
            continue;
        }
        const double Den = 1.-.00070580712408608*Xp+.0001836451350836*Yp;
        const V P=Flat ? V((X+.5)*599/W,(Y+.5)*399/H) : V((.78147208488753*Xp-.084230524119614*Yp-54.674969100754)/Den,
                  (-.15588458023866*Xp+1.2025381904126*Yp-55.494910564964)/Den);
        const double Dx = FMath::Min(P.X,599.-P.X), Dy = FMath::Min(P.Y,399.-P.Y);
        const double Edge = FMath::Min(Dx,Dy);
        FColor C = ((X%88<2)||(Y%88<2)) ? FColor(158,177,192) : FColor(181,198,210);
        if (Edge>=0.)
        {
            C = Board;
            for (auto& Run : Runs)
            {
                const V Diff = Run.B-Run.A;
                const double T = FMath::Clamp(((P-Run.A)|Diff)/Diff.SizeSquared(),0.,1.);
                if ((P-Run.A-Diff*T).SizeSquared() < Run.R*Run.R)
                    C = Run.R>2 ? Track : Fine;
            }
            if (P.X>521 && P.X<556 && P.Y>281 && P.Y<335 && int(P.Y-281)%12<6) C=Track;
            if (P.X>47 && P.X<69 && FMath::Abs(P.Y-42)<(69-P.X)*.58) C=Ink;
            const double Screw = (V(Dx,Dy)-V(29,29)).Size();
            if (Screw<8) C = Screw>6 || FMath::Abs(Dy-29)<1.5 ? Track : Board;
            for (V Pad : Circuit::Sockets)
            {
                const double D = (P-Pad).Size();
                if (D<=31.) C = D<Circuit::ContactRadius ? FColor(241,100,9) : D<27 ? Board : Track;
            }
            if (Edge<7) C=Ink;
            else if (Edge<15) C=Edge<13 ? Board : Track;
        }
        Data[Y*W+X]=C;
    }
}
}

UTexture2D* ACircuitPreviewHUD::Upload(const TArray<FColor>& Data,int W,int H)
{
    UTexture2D* Image = UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*sizeof(FColor)));
    Image->SRGB=true;
    Image->Filter=TF_Bilinear;
    Image->AddressX=Image->AddressY=TA_Clamp;
    Image->UpdateResource();
    return Image;
}

UTexture2D* ACircuitPreviewHUD::BoardImage()
{
    TArray<FColor> Data;
    CircuitPreview::Rasterize(Data,true);
    return Upload(Data,1200,800);
}

ACircuitPreviewHUD::ACircuitPreviewHUD()
{
    PrimaryActorTick.bCanEverTick=true;
}

void ACircuitPreviewHUD::BeginPlay()
{
    Super::BeginPlay();
    Face=NewObject<UFont>(this);
    Face->FontCacheType=EFontCacheType::Runtime;
    auto& Fonts=Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
    for (const TCHAR* Weight : {TEXT("Medium"),TEXT("Bold")})
        Fonts.Emplace(FName(Weight),FPaths::ProjectContentDir()/FString::Printf(TEXT("GuideFonts/NotoSC-%s.ttf"),Weight),
                      EFontHinting::Default,EFontLoadingPolicy::LazyLoad);

    bRoom=GetWorld()->GetMapName().EndsWith(TEXT("L_Circuit"));
    if (bRoom) { InitRoom(); return; }
    // Only the flat preview uses the warp material. Keep it out of mainline startup.
    WarpBase=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Lab/M_CircuitRectify.M_CircuitRectify"));
    if (!ensure(WarpBase)) return;
    Warp=UMaterialInstanceDynamic::Create(WarpBase,this);
    using namespace CircuitPreview;
    Rasterize(Photo,false);
    Source=Upload(Photo,1410,942);
    PhotoExtent=FIntPoint(1410,942);
    Start=Initial;
    Target=Reference;
    for (int I : {0,2})
    {
        const V From=Target[I]*PhotoSize-V(.5,.5);
        const V To=Target[1]*PhotoSize-V(.5,.5);
        const double T=-CoverDistance(From)/(CoverDistance(To)-CoverDistance(From));
        GuideStarts[I/2]=FMath::Lerp(Target[I],Target[1],T);
    }
    EnterEditor();
}

void ACircuitPreviewHUD::EnterEditor()
{
    bEditing=true;
    bManualGuides=bRejected=false;
    SuccessTime=0;
    History.Reset();
    Active=INDEX_NONE;
    if (bRoom)
    {
        ResetFrame();
        InitialFrame={Points,Lift};
    }
    else
    {
        Warp->SetTextureParameterValue(TEXT("Snapshot"),Source);
        SetPoints(Start);
        PlayerOwner->SetIgnoreMoveInput(true);
    }
    PlayerOwner->SetIgnoreLookInput(true);
    PlayerOwner->bShowMouseCursor=true;
    PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways));
}

void ACircuitPreviewHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bEditing && IsValid(PlayerOwner) && !GetWorld()->bIsTearingDown)
    {
        if (!bLooking) PlayerOwner->SetIgnoreLookInput(false);
        if (!bRoom) PlayerOwner->SetIgnoreMoveInput(false);
        PlayerOwner->bShowMouseCursor=false;
        PlayerOwner->SetInputMode(FInputModeGameOnly());
    }
    Super::EndPlay(Reason);
}

bool ACircuitPreviewHUD::SetPoints(const Circuit::FQuad& Candidate)
{
    Circuit::FHomography Forward, Inverse;
    for (int I=0;I<4;++I)
    {
        const auto A=Candidate[(I+1)%4]-Candidate[I];
        const auto B=Candidate[(I+2)%4]-Candidate[(I+1)%4];
        if (A.X*B.Y-A.Y*B.X < .007) return false;
    }
    if (!Circuit::Solve(Candidate,CircuitPreview::Unit,Forward,Inverse)) return false;
    Points=Candidate;
    Contacts=Circuit::MeasureContacts(Photo,PhotoExtent,Inverse);
    // Reveal the construction lines after the three visible corners are placed.
    // This hint does not enter the contact test.
    if (!bManualGuides)
    {
        bGuides=true;
        for (int I : {0,2,3})
            bGuides &= ((Points[I]-Target[I])*CircuitPreview::PhotoSize).Size()<=24.;
    }
    if (bRoom)
    {
        RectifiedToPhoto=Inverse;
        bFrameDirty=true;
        return true;
    }
    static const FName Names[] = {TEXT("Row0"),TEXT("Row1"),TEXT("Row2")};
    for (int I=0;I<3;++I)
    {
        const auto& R=Inverse.Rows[I];
        Warp->SetVectorParameterValue(Names[I], FLinearColor(R.X,R.Y,R.Z,1));
    }
    return true;
}

void ACircuitPreviewHUD::Remember()
{
    if (History.Num()>=64) History.RemoveAt(0);
    History.Add(FHistoryEntry{Points,Lift});
}

void ACircuitPreviewHUD::Undo()
{
    Active=INDEX_NONE;
    bRejected=false;
    if (!History.IsEmpty())
    {
        const auto Last=History.Pop();
        Lift=Last.Heights;
        SetPoints(Last.Quad);
    }
}

int32 ACircuitPreviewHUD::Hit(FVector2D Cursor) const
{
    double Best=FMath::Max(14.,Size.X*.044);
    int Choice=INDEX_NONE;
    for (int I=0;I<4;++I)
    {
        const double D=(Cursor-Left-Points[I]*Size).Size();
        if (D<Best) {Choice=I; Best=D;}
    }
    return Choice;
}

void ACircuitPreviewHUD::Drag(FVector2D Cursor)
{
    if (Active==INDEX_NONE || Size.X<=0 || Size.Y<=0) return;
    auto Next=Points;
    FVector2D P=(Cursor+Offset-Left)/Size;
    P.X=FMath::Clamp(P.X,.5/CircuitPreview::PhotoSize.X,1.-.5/CircuitPreview::PhotoSize.X);
    P.Y=FMath::Clamp(P.Y,.5/CircuitPreview::PhotoSize.Y,1.-.5/CircuitPreview::PhotoSize.Y);
    if (Points[Active].Equals(P,1.e-7)) return;
    Next[Active]=P;
    bRejected=!SetPoints(Next);
}

bool ACircuitPreviewHUD::Handle(FKey Key,EInputEvent Event)
{
    if (bRoom) return RoomInput(Key,Event);
    if (!Warp) return false;
    if (Size.X<=0) return false;
    if (Key==EKeys::LeftMouseButton)
    {
        float X,Y;
        if (PlayerOwner->GetMousePosition(X,Y))
        {
            const FVector2D Cursor(X,Y);
            if (Event==IE_Pressed || Event==IE_DoubleClick)
            {
                Active=Hit(Cursor);
                if (Active!=INDEX_NONE)
                {
                    Remember();
                    Offset=Left+Size*Points[Active]-Cursor;
                }
            }
            if (Event==IE_Released) Drag(Cursor);
        }
        if (Event==IE_Released) { Active=INDEX_NONE; bRejected=false; }
        return true;
    }
    if (Event!=IE_Pressed) return false;
    if (Key==EKeys::SpaceBar)
    {
        bManualGuides=true;
        bGuides=!bGuides;
        return true;
    }
    if (Key==EKeys::R)
    {
        Active=INDEX_NONE; bRejected=false;
        bManualGuides=false;
        Remember();
        SetPoints(Start);
        return true;
    }
    if (Key==EKeys::Z && (PlayerOwner->IsInputKeyDown(EKeys::LeftControl) || PlayerOwner->IsInputKeyDown(EKeys::RightControl)))
    {
        Undo();
        return true;
    }
    return false;
}

void ACircuitPreviewHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || (!bRoom && !Warp)) return;
#if WITH_DEV_AUTOMATION_TESTS
    if (bRoom && (FParse::Param(FCommandLine::Get(),TEXT("CircuitRouteCheck")) ||
        FParse::Param(FCommandLine::Get(),TEXT("ChapterCheck")))) CheckRoom();
#endif
    if (bRoom)
    {
        if (bEditing) DrawCalibration();
        else DrawRoom();
        if (!bLeaving && Arrival<=0) Guide.Draw(Canvas,Face.Get(),bEditing);
        return;
    }
    using namespace CircuitPreview;
    const double W=Canvas->SizeX, H=Canvas->SizeY;
    const double S=FMath::Min(W/1440.,H/780.);
    if (S<=0.) return;
    const V Origin((W-1440*S)*.5,(H-780*S)*.5);
    Left=Origin+V(56,171)*S;
    Size=V(644,644*471./705.)*S;
    const V Right=Origin+V(740,171)*S;
    const V OutputSize=V(644,644*2./3.)*S;
    float X,Y;
    V Cursor(-100,-100);
    if (PlayerOwner->GetMousePosition(X,Y))
    {
        Cursor=V(X,Y);
#if WITH_DEV_AUTOMATION_TESTS
        if (!FParse::Param(FCommandLine::Get(),TEXT("CircuitCheck")))
#endif
        Drag(Cursor);
    }
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(),TEXT("CircuitCheck"))) CheckPreview();
#endif
    auto RGB=[](uint32 Hex) {return FLinearColor::FromSRGBColor(FColor(Hex>>16,Hex>>8,Hex,255));};
    const auto White=RGB(0xeaf4fa), Muted=RGB(0x96b2c7), Cyan=RGB(0x58e1ee), Orange=RGB(0xffab58);
    const auto Slate=RGB(0x263e52), Black=RGB(0x09131f);
    const auto Green=RGB(0x068047), Mint=RGB(0x59ecaf), Blue=RGB(0x278fee);
    const bool Connected=Contacts.Connected();
    auto Line=[&](V A,V B,FLinearColor C,double D=1.)
    {
        DrawLine(A.X,A.Y,B.X,B.Y,C,FMath::Max(1.,D*S));
    };
    auto Label=[&](V At,const FString& Str,int Pt,FLinearColor C,bool Bold=false,bool Center=false)
    {
        FSlateFontInfo Font(Face.Get(),FMath::Max(7,FMath::RoundToInt(Pt*S)),Bold?TEXT("Bold"):TEXT("Medium"));
        FCanvasTextItem Item(At,FText::FromString(Str),Font,C);
        Item.bCentreX=Item.bCentreY=Center;
        Canvas->DrawItem(Item);
    };
    auto P=[&](double A,double B){return Origin+V(A,B)*S;};
    DrawRect(Black,0,0,W,H);
    DrawRect(Connected?Mint:Cyan,P(56,48).X,P(56,48).Y,S*5,S*40);
    Label(P(78,42),TEXT("四点透视矫正"),26,White,true);
    Label(P(315,55),TEXT("PERSPECTIVE"),13,Muted,true);
    Label(P(1210,52),TEXT("CORRIDOR    /    03"),14,Cyan,true);
    Line(P(56,111),P(1384,111),Slate);
    Label(P(56,125),TEXT("原图"),17,White,true);
    Label(P(129,131),TEXT("INPUT"),11,Muted);
    Label(P(740,125),TEXT("正视图"),17,White,true);
    Label(P(837,131),TEXT("LIVE"),11,Cyan,true);
    Label(P(1184,125),Connected?TEXT("电路已接通"):TEXT("触点匹配"),16,Connected?Mint:White,true);
    Label(P(1320,125),FString::Printf(TEXT("%d / 3"),Contacts.Matches()),16,Connected?Mint:Cyan,true);
    Canvas->K2_DrawTexture(Source,Left,Size,V::ZeroVector,V(1,1),FLinearColor::White,BLEND_Opaque);
    Canvas->K2_DrawMaterial(Warp,Right,OutputSize,V::ZeroVector,V(1,1));

    // Socket centers are fixed in template space; only the photo moves.
    for (int I=0;I<Circuit::ContactCount;++I)
    {
        const V Center=Right+OutputSize*(Circuit::Sockets[I]/Circuit::FlatExtent);
        const bool Pass=Contacts.Pass(I);
        const double Radius=36*S;
        auto OnRing=[&](int Step)
        {
            const double A=Step*(2*UE_DOUBLE_PI/96.);
            return Center+V(FMath::Cos(A),FMath::Sin(A))*Radius;
        };
        for (int Layer=0;Layer<2;++Layer)
        {
            const auto Color=Layer==0?FLinearColor::White:Pass?Green:Black;
            for (int Step=0;Step<96;++Step)
                if (Pass || Step%6<3)
                    Line(OnRing(Step),OnRing(Step+1),Color,Layer==0?7:4);
            if (Pass)
            {
                const auto CheckColor=Layer==0?FLinearColor::White:Black;
                const V Mid=Center+V(-3,7)*S;
                Line(Center+V(-11,-1)*S,Mid,CheckColor,Layer==0?8:5);
                Line(Mid,Center+V(11,-9)*S,CheckColor,Layer==0?8:5);
            }
        }
        V Base=P(740+I*155,623);
        Label(Base,FString::Printf(TEXT("%02d"),I+1),13,Pass?Mint:Muted,true);
        // Avoid rounding a just-below-threshold reading up to a passing value.
        const double Percent = FMath::FloorToDouble(Contacts.IoU[I]*1000.)/10.;
        Label(Base+V(33*S,0),FString::Printf(TEXT("%.1f%%"),Percent),13,Pass?Mint:White,true);
    }
    Label(P(1205,623),FString::Printf(TEXT("IoU 阈值  %.0f%%"),Circuit::RequiredIoU*100.),13,Muted);

    const int Hover=Hit(Cursor);
    for (int I=0;I<4;++I)
    {
        const V A=Left+Points[I]*Size, B=Left+Points[(I+1)%4]*Size;
        const double Len=(B-A).Size();
        const V Dir=(B-A).GetSafeNormal();
        for (double D=0;D<Len;D+=16*S)
        {
            V Dash=A+D*Dir, End=A+FMath::Min(D+10*S,Len)*Dir;
            Line(Dash,End,White,4.);
            Line(Dash,End,Black,2.);
        }
    }
    if (bGuides)
    {
        // Start at the cut of each visible edge with the occluder, continue in
        // that edge's direction. Neither line depends on the player's B handle.
        for (int I : {0,2})
        {
            const V Cut=Left+Size*GuideStarts[I/2];
            const V Direction=((Target[1]-Target[I])*Size).GetSafeNormal();
            double Length=(Left+Size*Target[1]-Cut).Size()+86*S;
            for (int Axis=0;Axis<2;++Axis)
                if (FMath::Abs(Direction[Axis])>.0001)
                    Length=FMath::Min(Length,(Left[Axis]+(Direction[Axis]>0?Size[Axis]-3*S:3*S)-Cut[Axis])/Direction[Axis]);
            for (double D=0;D<Length;D+=18*S)
            {
                const V A=Cut+D*Direction, B=Cut+FMath::Min(Length,D+12*S)*Direction;
                Line(A,B,FLinearColor::White,7.);
                Line(A,B,RGB(0xf47b19),4.);
            }
        }
    }
    auto Disk=[&](V At,double Radius,FLinearColor Color)
    {
        for (int D=-FMath::FloorToInt(Radius);D<=Radius;++D)
        {
            const double Range=FMath::Sqrt(FMath::Max(0.,Radius*Radius-D*D));
            DrawRect(Color,At.X-Range,At.Y+D,2*Range,1.1f);
        }
    };
    for (int I=0;I<4;++I)
    {
        const bool Hot=Active==I || Hover==I;
        V At=Left+Points[I]*Size;
        if (Active==I)
        {
            // Keep the edge and the intersection visible under a dragged handle.
            const V Shift(Points[I].X>.5 ? -36 : 36,Points[I].Y>.5 ? -36 : 36);
            Line(At,At+Shift*S,Black,3.);
            Line(At,At+Shift*S,Cyan,1.5);
            Disk(At,5*S,Black);
            Disk(At,3*S,Cyan);
            At+=Shift*S;
        }
        const double Radius=(Active==I?16:Hot?24:21)*S;
        const bool Selected=Hot || Connected;
        Disk(At,Radius+5*S,RGB(0x697782));
        Disk(At,Radius+3*S,Selected?Blue:FLinearColor::White);
        Disk(At,Radius-S,Selected?FLinearColor::White:Blue);
        Label(At,FString::Chr(TCHAR('A'+I)),Active==I?14:18,Selected?Black:FLinearColor::White,true,true);
        const V Coord=Points[I]*PhotoSize-V(.5,.5);
        const auto Base=P(56+I*166,623);
        Label(Base,FString::Chr(TCHAR('A'+I)),13,Hot?Orange:Cyan,true);
        Label(Base+V(24*S,0),FString::Printf(TEXT("%03d , %03d"),FMath::RoundToInt32(Coord.X),FMath::RoundToInt32(Coord.Y)),13,Muted);
    }
    const TCHAR* Hint=bRejected ? TEXT("请分开角点，避免边线交叉") :
        Connected ? TEXT("三个触点均已对齐，机关已解锁") :
        bGuides ? TEXT("将 B 拖至两条橙色延长线的交点") : TEXT("先将 A、C、D 对准可见的三个外角");
    Label(P(720,67),Hint,15,bRejected?Orange:Connected?Mint:White,false,true);
    Line(P(56,676),P(1384,676),Slate);
    auto Key=[&](double Pos,const TCHAR* Name,double Width,const TCHAR* Action)
    {
        const V At=P(Pos,704);
        DrawRect(Slate,At.X,At.Y,Width*S,34*S);
        Label(At+V(Width*.5,17)*S,Name,12,White,true,true);
        Label(At+V(Width+15,3)*S,Action,14,White);
    };
    Key(56,TEXT("左键"),65,TEXT("拖动角点"));
    Key(335,TEXT("CTRL + Z"),97,TEXT("撤销"));
    Key(580,TEXT("R"),38,TEXT("复位"));
    Key(740,TEXT("SPACE"),84,bGuides?TEXT("隐藏延长线"):TEXT("显示延长线"));
    Label(P(1119,709),TEXT("三个触点都对齐就能接通"),14,Connected?Mint:Muted);
}

#if WITH_DEV_AUTOMATION_TESTS
void ACircuitPreviewHUD::CheckPreview()
{
    using namespace CircuitPreview;
    ++CheckFrame;
    auto Shot=[&](const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("Circuit %s : %.4f %.4f %.4f (%d/3)"),Name,
            Contacts.IoU[0],Contacts.IoU[1],Contacts.IoU[2],Contacts.Matches());
        FScreenshotRequest::RequestScreenshot(Name,false,false);
    };
    if (CheckFrame==40)
    {
        ensureAlways(!bGuides && Contacts.Matches()==0);
        Shot(TEXT("CircuitStart.png"));
    }
    if (CheckFrame==50)
    {
        Active=Hit(Left+Points[0]*Size);
        ensureAlways(Active==0);
        Offset=V::ZeroVector;
        Drag(Left+Points[2]*Size);
        ensureAlways(bRejected && Points[0]==Initial[0]);
        for (int I : {0,2,3})
        {
            Active=Hit(Left+Points[I]*Size);
            ensureAlways(Active==I);
            Drag(Left+Reference[I]*Size);
            ensureAlways(!bRejected && Points[I].Equals(Reference[I],1.e-6));
        }
        Active=INDEX_NONE;
        ensureAlways(bGuides && !Contacts.Connected());
        Shot(TEXT("CircuitGuides.png"));
    }
    if (CheckFrame==53)
    {
        Active=1;
        Drag(Left+(Reference[1]+V(30,-18)/PhotoSize)*Size);
        Shot(TEXT("CircuitDragging.png"));
    }
    if (CheckFrame==55 || CheckFrame==60 || CheckFrame==65)
    {
        Active=Hit(Left+Points[1]*Size);
        ensureAlways(Active==1);
        const V Delta=CheckFrame==55 ? V(20,-20) : CheckFrame==60 ? V(15,-8) : V::ZeroVector;
        Drag(Left+(Reference[1]+Delta/PhotoSize)*Size);
        Active=INDEX_NONE;
        ensureAlways(Contacts.Matches()==(CheckFrame-50)/5);
        ensureAlways(Contacts.Connected()==(CheckFrame==65));
        Shot(CheckFrame==55 ? TEXT("CircuitOne.png") : CheckFrame==60 ? TEXT("CircuitPartial.png") : TEXT("CircuitAligned.png"));
    }
    if (CheckFrame==80)
    {
        Handle(EKeys::R,IE_Pressed);
        ensureAlways(Points[0]==Initial[0] && Contacts.Matches()==0 && !bGuides);
        Undo();
        ensureAlways(Points[0].Equals(Reference[0],1.e-6) && Contacts.Connected());
        Handle(EKeys::R,IE_Pressed);
        Handle(EKeys::SpaceBar,IE_Pressed);
        ensureAlways(Points[2]==Initial[2] && bGuides && Contacts.Matches()==0);
        UE_LOG(LogTemp,Display,TEXT("CIRCUIT_PREVIEW_CHECK_COMPLETE"));
        FPlatformMisc::RequestExit(false);
    }
}
#endif
