#include "SpectrumHUD.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

void ASpectrumHUD::CheckSpectrum()
{
    using namespace Spectrum;
    auto* Ch=PlayerOwner->GetCharacter();
    if(!Ch) return;
    auto Key=[&](FKey K){Handle(K,IE_Pressed);};
    auto Shot=[&](const TCHAR* Title){FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("SP_%d_%s.png"),Step,Title),false,false);};
    const int Frame=++CheckFrame;
    if(Frame==3)
    {
        FSpectrumImage Probe,Filtered;
        Probe.Init(FColor(80,20,40),SpectrumPixelCount);
        FEdit Tweak;
        Tweak.Adjust(1,-1);Tweak.Adjust(3,2);Tweak.Adjust(8,-2);
        Transform(Probe,Tweak,Filtered);
        ensureAlways(Filtered[0]==FColor(75,60,20));
        Probe.Init(FColor::Black,SpectrumPixelCount);Probe[0]=FColor::White;
        Tweak.Use(EMix::Identity);Tweak.Use(EKernel::Smooth);
        Transform(Probe,Tweak,Filtered);
        ensureAlways(Filtered[0].R==143 && Filtered[1].R==48 && Filtered[RasterSize+1].R==16);
        Tweak.Adjust(13,1);
        Transform(Probe,Tweak,Filtered);
        ensureAlways(Filtered[0].R==159);
        Tweak.Use(EKernel::Sharpen);Transform(Probe,Tweak,Filtered);
        ensureAlways(Filtered[0].R==255 && Filtered[1].R==0);
        Tweak.Use(EKernel::Edges);Probe.Init(FColor::White,SpectrumPixelCount);
        Transform(Probe,Tweak,Filtered);ensureAlways(Filtered[0]==FColor::Black);
        for(int Index=0;Index<18;++Index)
            ensureAlways(MatrixCell({GridX+(Index%3+.5)*CellW,GridY+(Index/9)*GridGap+((Index%9)/3+.5)*CellH})==Index);
        UE_LOG(LogTemp,Display,TEXT("SP_MATRIX_CHECK cells=18"));
        for(int I=0;I<=6;++I)
        {
            FSpectrumImage Data;FMask Target,Ink;
            Sample(I,Focus,Data,Target);
            FEdit Test=FEdit::Default(I);Test.bPlaced=true;
            auto Check=[&](){Extract(Data,Test,Ink);return Evaluate(I,Target,Ink,Test,Radius,HalfHeight);};
            // Check every distinct mask obtainable from a single raw channel
            // or unmodified RGB. A strict threshold only changes at a sample value.
            for(int ChIndex=0;ChIndex<4;++ChIndex)
            {
                bool Levels[256]{};Levels[0]=true;
                auto Level=[ChIndex](FColor P){return ChIndex==0?P.R:ChIndex==1?P.G:ChIndex==2?P.B:FMath::Max3(P.R,P.G,P.B);};
                for(FColor P:Data) Levels[Level(P)]=true;
                Ink.SetNumUninitialized(SpectrumPixelCount);
                for(int T=0;T<256;++T) if(Levels[T])
                {
                    for(int J=0;J<SpectrumPixelCount;++J) Ink[J]=Level(Data[J])>T;
                    ensureAlwaysMsgf(!Evaluate(I,Target,Ink,Test,Radius,HalfHeight).Pass,
                        TEXT("Raw bypass step=%d channel=%d threshold=%d"),I,ChIndex,T);
                }
            }
            if(I<=3) Test.Use(I==2?EMix::Cyan:I==3?EMix::Magenta:EMix::Yellow);
            if(I>=5) Test.Use(EMix::Difference);
            if(I==4 || I==6) Test.Use(EKernel::Smooth);
            if(I>=4) Test.Threshold=I==4?130:I==5?60:150;
            const FResult Reference=Check();
            UE_LOG(LogTemp,Display,TEXT("SP_MATRIX step=%d IoU=%.4f clean=%d fits=%d pass=%d"),I,
                Reference.IoU,Reference.Clean,Reference.Fits,Reference.Pass);
            ensureAlwaysMsgf(Reference.Pass,TEXT("Reference failed step=%d"),I);
            const FMask Baseline=Ink;
            for(int ChIndex=0;ChIndex<3;++ChIndex)
            {
                Test.Channel=ChIndex;
                ensureAlways(Check().Pass && Ink==Baseline);
            }
            Test.Channel=3;
            Test.Scale=5;ensureAlways(!Check().Pass);
            Test.Scale=.12;ensureAlways(!Check().Pass);Test.Scale=1;
            Test.Offset=V(21,16);ensureAlways(!Check().Pass);Test.Offset=V::ZeroVector;
            Ink.Init(0,SpectrumPixelCount);ensureAlways(!Evaluate(I,Target,Ink,Test,Radius,HalfHeight).Pass);
            Ink.Init(1,SpectrumPixelCount);ensureAlways(!Evaluate(I,Target,Ink,Test,Radius,HalfHeight).Pass);
            if(I==4 || I==5)
            {
                Transform(Data,Test,Filtered);
                for(int T=0;T<=255;++T)
                {
                    for(int J=0;J<SpectrumPixelCount;++J)
                    {
                        const FColor P=Filtered[J];
                        Ink[J]=FMath::Max3(P.R,P.G,P.B)>T;
                    }
                    const bool Expected=I==4?(T>=100 && T<170):(T>=40 && T<80);
                    if(!ensureAlwaysMsgf(Evaluate(I,Target,Ink,Test,Radius,HalfHeight).Pass==Expected,
                        TEXT("Threshold %d step %d"),T,I)) break;
                }
            }
            if(I==6)
            {
                for(int Offset:{-120,-10,0,10,120})
                {
                    Sample(I,Focus+FVector(0,Offset,0),Data,Target);
                    const auto R=Check();
                    UE_LOG(LogTemp,Display,TEXT("SP parallax y=%d extra=%d pass=%d"),Offset,R.Extra,R.Pass);
                    ensureAlways(R.Pass==(FMath::Abs(Offset)<=10));
                }
                Sample(I,Focus,Data,Target);
                Test.Use(EKernel::Identity);ensureAlways(!Check().Pass);
                Test.Use(EKernel::Smooth);Test.Use(EMix::Identity);ensureAlways(!Check().Pass);
            }
        }
        UE_LOG(LogTemp,Display,TEXT("SP_MASK_CHECK_END"));
    }
    if(bDone)
    {
        if(Frame%20==0){Shot(TEXT("Done"));UE_LOG(LogTemp,Display,TEXT("SP_CHECK_END"));FPlatformMisc::RequestExit(false);}
        return;
    }
    const int Local=Frame-260*Step;
    if(Local>257)
    {
        UE_LOG(LogTemp,Error,TEXT("SP stuck step %d player %s"),Step,*Ch->GetActorLocation().ToString());
        FPlatformMisc::RequestExit(false);return;
    }
    if(Local==8)
    {
        PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
        Ch->GetCharacterMovement()->StopMovementImmediately();
        const double X=Step==2||Step==3?2400:Step==6?4684:GateX(Step)-650;
        Ch->SetActorLocation(FVector(X,Step==6?Focus.Y:60,98),false,nullptr,ETeleportType::TeleportPhysics);
        PlayerOwner->SetControlRotation(FRotator(0,Step==2||Step==3?-154:Step==6?-8:0,0));
    }
    if(Step==2 && Local==10)
    {
        Ch->SetActorLocation(FVector(1200,60,98),false,nullptr,ETeleportType::TeleportPhysics);
        PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
    }
    if(Step==2 && Local==14)
    {
        Key(EKeys::Tab);
        ensureAlways(!bEdit && Notice.Contains(TEXT("背面")));
        UE_LOG(LogTemp,Display,TEXT("SP_BACKTRACK %s"),*Notice);
        Shot(TEXT("Backtrack"));
    }
    if(Step==2 && Local==17)
    {
        Ch->SetActorLocation(FVector(2400,60,98),false,nullptr,ETeleportType::TeleportPhysics);
        PlayerOwner->SetControlRotation(FRotator(0,-154,0));
        NoticeEnd=0;
    }
    if(Local==21) Shot(TEXT("Room"));
    if(Local==24)
    {
        ensureAlways(InView());
        Key(EKeys::MiddleMouseButton);
        if(Step==6)
        {
            Key(EKeys::C);Key(EKeys::K);
            ensureAlways(LiveEdit.MixId==EMix::Difference && LiveEdit.FilterId==EKernel::Smooth);
        }
    }
    if(Local==30) Shot(TEXT("Live"));
    if(Local==32)
    {
        Key(EKeys::Tab);ensureAlways(bEdit && UGameplayStatics::IsGamePaused(this));
        ensureAlways(!Edit.bPlaced && History.IsEmpty());
        // Click and missed drop do not place anything. A bare Tab cannot submit.
        Press({180,180});Release({180,180});
        Press({180,180});Release({245,250});
        ensureAlways(!Edit.bPlaced && History.IsEmpty());
        Key(EKeys::Tab);
        ensureAlways(!bEdit && !Remaining && !Guide.Count(EAttempt::SpectrumStep,Step));
        Key(EKeys::Tab);Key(EKeys::RightMouseButton);
        ensureAlways(!bEdit && !Remaining);
        Key(EKeys::Tab);
        Key(EKeys::F);ensureAlways(Edit.Flip);
        Key(EKeys::R);ensureAlways(!Edit.bPlaced && !Edit.Flip);
        if(Step==6){Key(EKeys::C);Key(EKeys::K);}
    }
    if(Local==34) Shot(TEXT("AutoBoard"));
    if(Local==36)
    {
        const auto Ready=Edit;
        Press({240,256});Release({832,256});
        ensureAlways(Edit.bPlaced && Edit.Offset.IsNearlyZero());
        Key(EKeys::LeftControl);Key(EKeys::Z);Handle(EKeys::LeftControl,IE_Released);
        ensureAlways(Edit==Ready);
        Press({344,342});Release({936,342});
        ensureAlways(Edit.bPlaced && Edit.Offset.IsNearlyZero());
        const auto Dropped=Edit;
        Press({936,342});Release({344,342});
        ensureAlways(Edit==Dropped);
        UE_LOG(LogTemp,Display,TEXT("SP_AUTOBOARD step=%d placed=%d"),Step,Edit.bPlaced);
        if(Step==0)
        {
            const auto Previous=Edit;
            const int Start=History.Num();
            for(int N=0;N<=80;++N) Key(EKeys::One);
            ensureAlways(History.Num()==Start+1);
            Key(EKeys::LeftControl);Key(EKeys::Z);Handle(EKeys::LeftControl,IE_Released);
            ensureAlways(Edit==Previous && History.Num()==Start);
            UE_LOG(LogTemp,Display,TEXT("SP_UNDO repeated=80 history=%d channel=%d"),History.Num(),Edit.Channel);
        }
        Key(EKeys::F);Key(EKeys::E);Key(EKeys::MouseScrollUp);
        Key(EKeys::LeftControl);
        for(int I=0;I<3;++I) Key(EKeys::Z);
        Handle(EKeys::LeftControl,IE_Released);
        ensureAlways(!Edit.Flip && Edit.Angle==0 && Edit.Scale==1);
        if(Step==6)
        {
            Key(EKeys::C);
            for(int N=1;N<int(EKernel::Count);++N) Key(EKeys::K);
        }
        ensureAlways(!Result.Pass);
    }
    if(Local==50) Shot(TEXT("Wrong"));
    if(Local==52)
    {
        Key(EKeys::Tab);ensureAlways(Remaining==10 && !bEdit);
        ensureAlways(Gates[Bay(Step)]->GetActorEnableCollision());
    }
    if(Local==62) Shot(TEXT("Retained"));
    if((Step==4 || Step==5) && Local==63)
    {
        const auto Failed=Applied;
        Key(Step==4?EKeys::K:EKeys::C);
        Key(EKeys::LeftShift);
        for(int N=0;N<(Step==4?12:8);++N) Key(EKeys::MouseScrollUp);
        Handle(EKeys::LeftShift,IE_Released);
        Key(EKeys::Tab);
        ensureAlways(Edit.bPlaced && Edit.Offset==Failed.Offset && Edit.Threshold==(Step==4?130:60));
        ensureAlways(Result.Pass && (Edit.MixId==EMix::Difference)==(Step==5));
        UE_LOG(LogTemp,Display,TEXT("SP_RETRY step=%d T=%d mix=%d filter=%d pass=%d"),
            Step,Edit.Threshold,int(Edit.MixId),int(Edit.FilterId),Result.Pass);
        Shot(TEXT("Retry"));
    }
    if((Step==4 || Step==5) && Local==65)
    {
        const auto Failed=Applied;
        const double Left=Remaining;
        Key(EKeys::RightMouseButton);
        ensureAlways(!bEdit && Edit==Failed && Left==Remaining && Guide.Count(EAttempt::SpectrumStep,Step)==1);
        Key(EKeys::R); // restore the unsuccessful live settings for the triple-miss test
    }
    if(Local==63 && Step==0)
    {
        // Fast-forward the tail of the same gameplay timer, without waiting 300 frames.
        ensureAlways(Remaining>9. && Remaining<10.);
        Remaining=.01;
    }
    if(Local==65 && Step==0)
    {
        ensureAlways(Remaining==0 && !Edit.bPlaced && Gates[0]->GetActorEnableCollision());
        UE_LOG(LogTemp,Display,TEXT("SP_EXPIRY_CHECK"));
        Key(EKeys::Tab);ensureAlways(!Edit.bPlaced);
        Press({344,342});Release({936,342});Key(EKeys::Tab);
    }
    if(Local==66)
    {
        const double Prior=Remaining;
        Key(EKeys::Tab);ensureAlways(Edit.bPlaced && Remaining==Prior);
        Key(EKeys::RightMouseButton);ensureAlways(Remaining==Prior);
        for(int I=0;I<(Step==0?1:2);++I){Key(EKeys::Tab);Key(EKeys::Tab);}
        ensureAlways(Guide.Count(EAttempt::SpectrumStep,Step)==3 && Guide.Line);
        Key(EKeys::Tab);
        if(Step<=3) for(int N=0;N<FMath::Max(1,Step);++N) Key(EKeys::M);
        if(Step>=5) Key(EKeys::C);
        if(Step==4 || Step==6) Key(EKeys::K);
        if(Step>=4)
        {
            const int Target=Step==4?130:Step==5?60:150;
            Key(EKeys::LeftShift);
            for(int K=0;K<52 && Edit.Threshold<Target;++K) Key(EKeys::MouseScrollUp);
            Handle(EKeys::LeftShift,IE_Released);
            ensureAlways(Edit.Scale==1. && Edit.Threshold==Target);
        }
        ensureAlwaysMsgf(Result.Pass,TEXT("SP invalid step %d extra %d missing %d eye=%s"),Step,Result.Extra,Result.Missing,*Eye.ToString());
        if(Step==0 || Step==4)
        {
            const FEdit Saved=Edit;
            // Tune a signed mix entry or the centre of the spatial kernel.
            const V At=Step==0?V(696,196):V(640,441);
            for(int Tick=0;Tick<4;++Tick) ensureAlways(AdjustAt(At,1));
            ensureAlways(!Result.Pass && Edit.Scale==Saved.Scale);
            Key(EKeys::LeftControl);
            for(int Tick=0;Tick<4;++Tick) Key(EKeys::Z);
            Handle(EKeys::LeftControl,IE_Released);
            ensureAlways(Edit==Saved && Result.Pass);
            ensureAlways(AdjustAt(At,-1) && Result.Pass);
            UE_LOG(LogTemp,Display,TEXT("SP_TUNE step=%d cell=%d pass=%d"),Step,MatrixCell(At),Result.Pass);
        }
    }
    if(Local==79 && (Step==0 || Step==4))
    {
        Shot(TEXT("Tuned"));
    }
    if(Local==82 && (Step==0 || Step==4))
    {
        Key(EKeys::LeftControl);Key(EKeys::Z);Handle(EKeys::LeftControl,IE_Released);
        ensureAlways(Result.Pass);
    }
    if(Local==90) Shot(TEXT("Solved"));
    if(Local==92)
    {
        ensureAlways(Remaining==10);
        Key(EKeys::Tab);
        ensureAlways(!Guide.Line && !Remaining);
        if(Step==3 && !bWaiting) CheckFrame=3*260;
    }
    if(Local==102 && bWaiting)
    {
        if(Step==6) Ch->SetActorLocation(FVector(4684,60,98),false,nullptr,ETeleportType::TeleportPhysics);
        FHitResult Hit;
        const int X=GateX(Step);
        if(GetWorld()->SweepSingleByChannel(Hit,FVector(X-90,60,98),FVector(X+90,60,98),FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(34,96),FCollisionQueryParams(SCENE_QUERY_STAT(SPCheck),false,Ch)))
            UE_LOG(LogTemp,Error,TEXT("SP blocked by %s %s %s"),*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactPoint.ToString());
        PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
        PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));
    }
    if(Local==115 && bWaiting) Shot(TEXT("Pass"));
}
void ASpectrumHUD::CheckStreet()
{
    auto* Ch=PlayerOwner->GetCharacter();
    if(!Ch) return;
    const int N=CheckFrame++;
    const int Id=N/120, T=N%120;
    auto Key=[&](FKey K){Handle(K,IE_Pressed);Handle(K,IE_Released);};
    auto Shot=[&](const TCHAR* Tag)
    {
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Street_%d_%s.png"),Id,Tag),false,false);
    };
    auto View=[&](double X,double Y,double Pitch,double Yaw)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation({X,Y,98},false,nullptr,ETeleportType::TeleportPhysics);
        PlayerOwner->SetControlRotation(FRotator(Pitch,Yaw,0.));
    };
    if(Id==3)
    {
        if(T==1)
        {
            ensureAlways(Street.Owned==7);
            Key(EKeys::MouseScrollUp);ensureAlways(Street.Equipped==0);
            Key(EKeys::MouseScrollDown);ensureAlways(Street.Equipped==2);
            View(245,60,0,0);
        }
        if(T==12)
        {
            Key(EKeys::Tab);ensureAlways(bEdit);
            Key(EKeys::F);Key(EKeys::RightMouseButton);
            ensureAlways(!bEdit && Street.Equipped==2 && Street.Owned==7);
            View(1350,-140,0,90);
        }
        if(T==24) Shot(TEXT("Ribbon"));
        if(T==30)
        {
            UE_LOG(LogTemp,Display,TEXT("STREET_CHECK_END owned=%d"),Street.Owned);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    const double X=450+1800*Id;
    auto& Viewer=Street.Stereo;
    if(T==2) View(X-97,-66.55,-7,78);
    if(T==10) Shot(TEXT("Approach"));
    if(T==12)
    {
        Key(EKeys::Tab);
        ensureAlways(bEdit && Viewer.Active==Id && !(Street.Owned&(1<<Id)));
        if(Viewer.Active!=Id){FPlatformMisc::RequestExit(false);return;}
        Key(EKeys::Tab);
        ensureAlways(!bEdit && !Viewer.Plates[Id].Misses);
        Key(EKeys::Tab);
        Viewer.Press(500);Viewer.Release(535);
        ensureAlways(!Viewer.Solved());
        Key(EKeys::Tab);
        ensureAlways(!bEdit && Viewer.Plates[Id].Remaining==10. && !(Street.Owned&(1<<Id)));
        Key(EKeys::Tab);ensureAlways(Viewer.Shift==35);
        Key(EKeys::R);
        Handle(EKeys::LeftControl,IE_Pressed);Key(EKeys::Z);Handle(EKeys::LeftControl,IE_Released);
        ensureAlways(Viewer.Shift==35);
        Key(EKeys::RightMouseButton);
        ensureAlways(!bEdit && Viewer.Plates[Id].Remaining==10.);
        Viewer.Tick(10.01);
        ensureAlways(!Viewer.Plates[Id].Saved && !Viewer.Plates[Id].Remaining);
    }
    if(T==14){Key(EKeys::Tab);Key(EKeys::R);}
    if(T==18) Shot(TEXT("Pattern"));
    if(T==20)
    {
        Viewer.Press(580);
        Viewer.Move(627);
        ensureAlways(!Viewer.Solved());
        Viewer.Release(627);
    }
    if(T==24) Shot(TEXT("Mismatch"));
    if(T==26)
    {
        Key(EKeys::R);
        const int D=Id==0?86:Id==1?-102:74;
        Viewer.Press(600);Viewer.Release(600-D+2);
        ensureAlways(Viewer.Solved() && Viewer.Shift==-D);
        Viewer.Reset();
        Viewer.Press(600);Viewer.Release(600+D+10);
        ensureAlways(!Viewer.Solved());
        Viewer.Reset();
        Viewer.Press(600);Viewer.Release(600+D);
        UE_LOG(LogTemp,Display,TEXT("STEREO_SOLVE id=%d dx=%d IoU=%.4f"),Id,Viewer.Shift,Viewer.IoU);
        ensureAlways(Viewer.Solved() && !(Street.Owned&(1<<Id)));
    }
    if(T==32) Shot(TEXT("Aligned"));
    if(T==38)
    {
        Key(EKeys::Tab);
        ensureAlways(!bEdit && Street.Equipped==Id && (Street.Owned&(1<<Id)));
    }
    if(T==47) Shot(TEXT("Held"));
    if(T==48) View(X-145,35,Id==2?-38:-14,0);
    if(T==55) Key(EKeys::LeftMouseButton);
    if(T==61)
    {
        ensureAlways(Street.Motion==FSpectrumStreet::EMotion::Flying);
        Shot(TEXT("Throw"));
    }
    if(T==76 && Id==1) ensureAlways(Street.Motion==FSpectrumStreet::EMotion::Returning);
    if(T==87)
    {
        UE_LOG(LogTemp,Display,TEXT("STREET_PLAY id=%d motion=%d bounce=%d spin=%.1f"),
            Id,int(Street.Motion),Street.Bounces,Street.Spin);
        if(Id==0) ensureAlways(Street.Bounces>0);
        if(Id==2) ensureAlways(Street.Motion==FSpectrumStreet::EMotion::Spinning && Street.Spin>0);
        Shot(TEXT("Play"));
    }
    if(T==114)
    {
        if(Id==1) ensureAlways(Street.Motion==FSpectrumStreet::EMotion::Held);
        Key(EKeys::RightMouseButton);
        ensureAlways(Street.Motion==FSpectrumStreet::EMotion::Held);
    }
}
#endif
