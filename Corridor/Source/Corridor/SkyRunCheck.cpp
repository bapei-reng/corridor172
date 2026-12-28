#include "SkyRunHUD.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

// Development-only executable route. Staging puts the walker at the start of
// each run-up. Movement, contacts, projection, jumps and crossing use gameplay.
void ASkyRunHUD::Playback()
{
    using namespace SkyRun;
    auto* Ch=PlayerOwner->GetCharacter();
    auto* M=Ch->GetCharacterMovement();
    const auto P=Ch->GetActorLocation();
    const bool Clock=FParse::Param(FCommandLine::Get(),TEXT("SkyClock"));
    const bool Continuous=!Clock && FParse::Param(FCommandLine::Get(),TEXT("SkyTraverse"));
    auto Stand=[&](FVector Feet,double Yaw,double Pitch=0.)
    {
        if(Continuous) return;
        M->StopMovementImmediately();
        M->SetMovementMode(MOVE_Walking);
        Ch->SetActorLocation(Feet+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics);
        PlayerOwner->SetControlRotation(FRotator(Pitch,Yaw,0));
    };
    auto Move=[&](double X,double Y){Ch->AddMovementInput(FVector(X,Y,0),1,true);};
    auto Shot=[&](const TCHAR* Name)
    {
        if(FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(Name,false,false);
    };
    auto Next=[&](){CheckTime=Sim; ++Check;Frames=0;};
    auto Key=[&](FKey K){Handle(K,IE_Pressed);};
    const auto Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
    auto Require=[&](bool OK,const TCHAR* What)
    {
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("SKY viewport %s source=%s target=%s facing=%s"),*ViewSize.ToString(),*Screen(0,{}).ToString(),*Screen(1,{}).ToString(),*PlayerOwner->PlayerCameraManager->GetCameraRotation().ToString());
            UE_LOG(LogTemp,Error,TEXT("SKY_FAILURE %s check=%d step=%d eye=%s pos=%s visible=%d selected=%d ready=%d aligned=%d reach=%d iou=%.4f gap=%s"),
                What,Check,Stage,*Eye.ToString(),*P.ToString(),bVisible,Edit.Selected,Puzzle.Safe,Puzzle.Aligned,bReach,Puzzle.Result.IoU,*Puzzle.Gap.ToString());
            FPlatformMisc::RequestExit(false);
        }
        return OK;
    };
    auto EditPiece=[&]()
    {
        if(!bEdit) Key(EKeys::Tab);
        Refresh();
        if(!Require(bVisible,TEXT("view"))) return;
        BeginDrag(Screen(0,{-75,-75}));EndDrag(Screen(0,{75,75}));
        if(!Require(Edit.Selected,TEXT("selection"))) return;
        if(Stage==1)
        {
            for(const FKey& Unused:{EKeys::C,EKeys::M,EKeys::K,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four})
                if(!Require(!Handle(Unused,IE_Pressed),TEXT("unbound key"))) return;
            Key(EKeys::F);Refresh();
            if(!Require(Puzzle.Source==Puzzle.Goal && !Puzzle.Safe,TEXT("held mirror"))) return;
            Key(EKeys::LeftControl);Key(EKeys::Z);Handle(EKeys::LeftControl,IE_Released);
            if(!Require(!Edit.Flip && !Edit.Placed,TEXT("undo mirror"))) return;
        }
        BeginDrag(Screen(0,{}));EndDrag(Screen(1,Socket(Stage)));
        if(Stage==1) Key(EKeys::F);
        if(Stage==2)
        {
            Key(EKeys::E);
            for(int I=0;I<4;++I) Key(EKeys::MouseScrollUp);
        }
        if(Stage==4)
        {
            if(Continuous){Key(EKeys::E);Key(EKeys::F);}
            else {Key(EKeys::F);Key(EKeys::Q);}
            for(int I=0;I<4;++I) Key(EKeys::MouseScrollDown);
        }
        Refresh();
        if(!Require(Puzzle.Safe && bReach,TEXT("mask"))) return;
        Key(EKeys::Tab);
        Require(bSolved,TEXT("commit"));
    };
    if(Continuous && Frames==0)
    {
        // Use normal movement and braking for every transition, including the
        // turn from the collapsing ramp. Never set the pawn transform here.
        FVector Target;
        double Yaw=0;
        bool Approach=true;
        switch(Check)
        {
            case 1:Target=Sight[0];break;
            case 4:Target=Sight[1];Yaw=90;break;
            case 5:Target={1000,-1440,0};Yaw=90;break;
            case 8:Target=Sight[2];Yaw=90;break;
            case 10:Target={255,2110,0};Yaw=180;break;
            case 17:Target=Sight[4];Yaw=-90;break;
            case 18:Target={-1830,0,0};Yaw=-90;break;
            default:Approach=false;
        }
        if(Approach)
        {
            PlayerOwner->SetControlRotation(FRotator(0,Yaw,0));
            const FVector Offset=Target-P;
            const double Distance=Offset.Size2D();
            if(!Require(Sim-CheckTime<5,TEXT("approach"))) return;
            if(Distance>3 || M->Velocity.Size2D()>5 || !M->IsMovingOnGround())
            {
                if(Distance>2) Ch->AddMovementInput(Offset.GetSafeNormal2D(),FMath::Min(1.,Distance/115.),true);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("SKY_WALK %d %s"),Check,*P.ToString());
            CheckTime=Sim;
        }
    }
    ++Frames;
    if(Clock)
    {
        constexpr int Rates[]={30,60,120,30,60,120};
        if(RateIndex>=UE_ARRAY_COUNT(Rates)) return;
        if(Frames==1)
        {
            GEngine->SetMaxFPS(Rates[RateIndex]);
            Stand({-1830,-1400,0},0);
        }
        if(Frames==15)
        {
            Key(EKeys::Tab);
            BeginDrag(Screen(0,{-75,-75}));EndDrag(Screen(0,{75,75}));
            BeginDrag(Screen(0,{}));
            if(RateIndex>=3)
            {
                EndDrag(Screen(1,{}));
                Refresh();
            }
            CheckTime=Sim;
            Require(bEdit && (RateIndex<3?Drag==2:Puzzle.Safe),TEXT("timeout setup"));
        }
        if(Frames>15 && !bEdit)
        {
            const double Real=FPlatformTime::Seconds()-Started;
            Key(EKeys::Tab);
            UE_LOG(LogTemp,Display,TEXT("SKY_CLOCK cap=%d frames=%d real=%.4f sim=%.4f"),
                Rates[RateIndex],Frames-15,Real,Sim-CheckTime);
            if(!Require(Real>=5 && Real<5.15 && FMath::Abs(Sim-CheckTime-.5)<.015 &&
                !bEdit && !Drag && !Edit.Selected && !bSolved && !Misses && !Ghost && !PlayerOwner->bShowMouseCursor &&
                UGameplayStatics::GetGlobalTimeDilation(this)>.99,TEXT("timeout restore"))) return;
            Frames=0;
            if(++RateIndex==UE_ARRAY_COUNT(Rates))
            {
                UE_LOG(LogTemp,Display,TEXT("SKY_CLOCK_OK"));
                FPlatformMisc::RequestExit(false);
            }
        }
        return;
    }
    if(Frames%30==0)
        UE_LOG(LogTemp,Display,TEXT("SKY_TEST %d t=%.2f pos=%s v=%s"),Check,Sim,*P.ToString(),*M->Velocity.ToString());
    if(!Require(Sim-CheckTime<9. && Frames<1350,TEXT("timeout"))) return;
    switch(Check)
    {
        case 0:
            if(Frames==28) Shot(TEXT("SkyIntro.png"));
            if(Frames<32) break;
            {
                FPuzzle F;
                FEdit E;E.Selected=E.Placed=true;
                F.Evaluate(1,Sight[1],E);
                if(!Require(!F.Safe && F.Result.Matches<3,TEXT("wrong wall"))) return;
                E.Flip=true;F.Evaluate(1,Sight[1],E);
                if(!Require(F.Safe && F.Result.Matches==3,TEXT("three contacts"))) return;
                E.Flip=false;E.Angle=90;
                F.Evaluate(2,Sight[2],E);
                if(!Require(!F.Safe,TEXT("short grate"))) return;
                E.Scale=2;
                F.Evaluate(2,Sight[2],E);
                if(!Require(F.Safe && F.Result.IoU==1,TEXT("grate"))) return;
                auto A=F.Result.Pixels;
                for(int I=0;I<PixelCount;++I) A[I]|=F.Fixed[I];
                for(int Y=52;Y<76;++Y) for(int X=16;X<32;++X) A[Y*128+X]=0;
                if(!Require(Connected(A) && !CompleteDeck(A),TEXT("missing tooth"))) return;
                for(int Y=0;Y<128;++Y) A[Y*128+63]=0;
                if(!Require(!Connected(A),TEXT("gap"))) return;
                E.Angle=0;E.Offset=Socket(4);E.Flip=true;E.Scale=1;
                F.Evaluate(4,Sight[4],E);
                if(!Require(!F.Safe,TEXT("mirror only"))) return;
                E.Angle=-90;E.Scale=.5;
                F.Evaluate(4,Sight[4]+FVector(150,0,0),E);
                if(!Require(!F.Safe && !F.Aligned,TEXT("depth mismatch"))) return;
                F.Evaluate(4,Sight[4],E);
                if(!Require(F.Safe && F.Aligned && F.Result.IoU==1,TEXT("keyed arc"))) return;
                E.Flip=false;E.Angle=180;
                F.Evaluate(4,Sight[4],E);
                if(!Require(!F.Safe,TEXT("reversed key"))) return;
                E.Angle=0;E.Scale=1;E.Offset=V::ZeroVector;
                if(!Require(!Crossed(Ring-FVector(0,10,0),Ring+FVector(0,10,0),34,96),TEXT("reverse"))) return;
                for(double Speed:{480.,600.})
                    for(double D:{130.,180.,250.,320.,370.})
                    {
                        const double T=D/Speed;
                        const FVector Q(-100-D,2110,-698+420*T-490*T*T);
                        F.Evaluate(3,Q,E);
                        FVector Hit;
                        if(!Require(F.Safe==(D>=170 && D<=330) && PredictCatch(Q-FVector(0,0,162),{-Speed,0,420-980*T},-980,F.Shift,Hit),TEXT("window"))) return;
                    }
                UE_LOG(LogTemp,Display,TEXT("SKY_RULES_OK"));
            }
            Stand({-1830,-1400,0},0);Next();break;
        case 1:
            if(Frames==4){Key(EKeys::Tab);Shot(TEXT("SkyEdit.png"));}
            if(Frames<10) break;
            Key(EKeys::RightMouseButton);
            if(!Require(!bEdit && UGameplayStatics::GetGlobalTimeDilation(this)>.99,TEXT("cancel"))) return;
            for(int TrialNumber=1;TrialNumber<=3;++TrialNumber)
            {
                Key(EKeys::Tab);
                if(TrialNumber==1)
                {
                    BeginDrag(Screen(0,{-75,-75}));EndDrag(Screen(0,{75,75}));
                    BeginDrag(Screen(0,{}));EndDrag(Screen(1,{51,0}));
                }
                Key(EKeys::Tab);
                if(!Require(!bEdit && !bSolved && Ghost>0 && !Deck[0]->GetActorEnableCollision() &&
                    Misses==TrialNumber,TEXT("wrong edit"))) return;
            }
            Ghost=4;
            Key(EKeys::Tab);Key(EKeys::F);Key(EKeys::RightMouseButton);
            if(!Require(Edit.Selected && !Edit.Flip && Ghost==4 && Misses==3 && GuideEnd>FPlatformTime::Seconds(),TEXT("ghost"))) return;
            EditPiece();Next();break;
        case 2:
            Move(1,0);
            if(Frames==12) Shot(TEXT("SkyRamp.png"));
            if(P.X>=-50 && M->IsMovingOnGround()){Ch->Jump();Next();}
            break;
        case 3:
            Move(1,0);
            if(Stage==1){Ch->StopJumping();Stand({740,-1400,-380},90);Next();}
            break;
        case 4:
            if(Frames==7){Key(EKeys::Tab);Shot(TEXT("SkyWall.png"));}
            if(Frames<12) break;
            EditPiece();Stand({1000,-1440,-380},90);Next();break;
        case 5:
            Move(0,1);
            if(P.Y>=-1110){Ch->Jump();Next();}
            break;
        case 6:
            if(!bWall) Move(0,1);
            if(bWall && P.Y>=-285){Key(EKeys::SpaceBar);Next();}
            break;
        case 7:
            if(Stage==2){Stand({600,338,-380},90);Next();}
            break;
        case 8:
            if(Frames==5){Key(EKeys::Tab);Shot(TEXT("SkyGrate.png"));}
            if(Frames<10) break;
            EditPiece();Next();if(!Continuous) Check=80;break;
        case 80:
            if(P.Y<677) Move(0,1);
            if(Age[0]>.55 && !bEdit) Key(EKeys::Tab);
            if(Age[0]>.83)
            {
                if(!Require(bEdit && !Deck[7]->GetActorEnableCollision() && M->IsFalling(),TEXT("collapse"))) return;
                Key(EKeys::RightMouseButton);ResetRun();
                if(!Require(Age[0]<0 && bSolved && Deck[7]->GetActorEnableCollision(),TEXT("repair"))) return;
                UE_LOG(LogTemp,Display,TEXT("SKY_RETRY_OK"));
                Stand({600,338,-380},90);
                Next();Check=9;
            }
            break;
        case 9:
            Move(0,1);
            if(P.Y>980 && P.Y<1005)
            {
                PlayerOwner->SetControlRotation(FRotator(-24,90,0));
                Shot(TEXT("SkySlope.png"));
            }
            if(Stage==3){Stand({255,2110,-860},180);Next();}
            break;
        case 10:
            Move(-1,0);
            if(P.X<=-68){Ch->Jump();Next();}
            break;
        case 11:
            if(!bHold) Move(-1,0);
            if(P.X<-175)
            {
                Key(EKeys::Tab);Next();
            }
            break;
        case 12:
            if(Frames==8)
            {
                Shot(TEXT("SkyAir.png"));
                BeginDrag(Screen(0,{-75,-75}));
            }
            if(P.X<=-252 && Drag==1)
            {
                EndDrag(Screen(0,{75,75}));
                BeginDrag(Screen(0,{}));EndDrag(Screen(1,{}));
            }
            if(P.X<=-321)
            {
                Key(EKeys::Tab);
                if(!Require(bSolved,TEXT("moving anchor"))) return;
                Ch->StopJumping();Next();
            }
            break;
        case 13:
            if(bCaught) Next();
            break;
        case 14:
            Move(-1,0);
            if(P.X<=-1140){Ch->Jump();Next();}
            break;
        case 15:
            Move(-1,0);
            if(P.X<-1620 && M->IsMovingOnGround()){Ch->StopJumping();PlayerOwner->SetControlRotation(FRotator(20,-90,0));Next();}
            break;
        case 16:
            Move(0,-1);
            if(Stage==4){Stand({-1710,-150,380},-90);Next();}
            break;
        case 17:
            if(Frames==8){Key(EKeys::Tab);Shot(TEXT("SkyRing.png"));}
            if(Frames<15) break;
            EditPiece();Stand({-1830,0,380},-90);Next();break;
        case 18:
            Move(0,-1);
            if(P.Y<=-374){Ch->Jump();Next();}
            break;
        case 19:
            if(!bWall) Move(0,-1);
            if(bWall && P.Y<=-1034){Key(EKeys::SpaceBar);Next();}
            break;
        case 20:
            if(bCross && Frames%7==0) Shot(TEXT("SkyFinish.png"));
            break;
    }
}
#endif
