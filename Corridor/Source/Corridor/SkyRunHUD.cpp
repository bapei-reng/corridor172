#include "SkyRunHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

void ASkyRunHUD::Say(const FString& Text,double Seconds)
{
    Notice=Text;
    NoteEnd=FPlatformTime::Seconds()+Seconds;
}
void ASkyRunHUD::Fail()
{
    static const TCHAR* Lines[]={
        TEXT("喂，往旁边挪两步，近处那截跑得快呀。"),
        TEXT("圆和三角都对了？喂，看看分叉还在哪边。"),
        TEXT("格栅还记得吧？先转横，再让每一齿占满空隙。"),
        TEXT("你还在飞呢，等两道弧靠近了再提交。"),
        TEXT("齿要咬在外沿呀。把弧缩小，再试试镜像和转向。")};
    if(++Misses%3==0){Guide=Lines[Stage];GuideEnd=FPlatformTime::Seconds()+5;}
}

void ASkyRunHUD::Checkpoint(int Index)
{
    if(bEdit) Leave(false);
    ClearJump();
    Stage=Index;bSolved=bLive=bFault=bCross=bCaught=false;
    if(Index!=3) bRace=false;
    Stable=Ghost=GuideEnd=NoteEnd=0;Misses=0;
    Edit=Trial=SkyRun::FEdit{};
    History.Reset();
    if(Stage==2) for(double& Time:Age) Time=-1;
    UE_LOG(LogTemp,Display,TEXT("SKY checkpoint %d"),Stage+1);
}

void ASkyRunHUD::ClearJump()
{
    auto* Ch=PlayerOwner->GetCharacter();
    auto* M=Ch->GetCharacterMovement();
    M->BrakingDecelerationFalling=OldBrake;M->AirControl=OldAir;
    if(bWall) M->SetMovementMode(MOVE_Falling);
    bWall=bKicked=bAttached=bHold=false;
    WallTime=0;
}

void ASkyRunHUD::ResetRun()
{
    if(bEdit) Leave(false);
    ClearJump();
    auto* Ch=PlayerOwner->GetCharacter();
    auto* M=Ch->GetCharacterMovement();
    Ch->StopJumping();
    M->StopMovementImmediately();
    M->ClearAccumulatedForces();
    Ch->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    bCross=bCaught=bFault=false;Stable=0;
    if(Stage==2) bRace=false;
    for(int I=0;Stage==2 && I<8;++I)
    {
        Age[I]=-1;
        Deck[7+I]->SetActorTransform(Rest[7+I],false,nullptr,ETeleportType::TeleportPhysics);
        Deck[7+I]->SetActorEnableCollision(bSolved);
        Lamps[I]->SetMaterial(0,Paint[2]);
        for(int J=0;J<2;++J) Tiles[I*2+J]->SetRelativeLocation(FVector(-39,J?43:-43,50));
    }
    static const FRotator Look[]={{15,52,0},{2,75,0},{0,90,0},{1,180,0},{3,-90,0}};
    const FVector P=SkyRun::Checkpoints[Stage]+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SkySpawn),false,Ch);
    if(!ensure(!GetWorld()->OverlapBlockingTestByChannel(P,FQuat::Identity,ECC_Pawn,
        Ch->GetCapsuleComponent()->GetCollisionShape(-1),Query))) return;
    M->SetMovementMode(MOVE_Walking);
    Ch->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
    PlayerOwner->SetControlRotation(Look[Stage]);
    Previous=P;
}

void ASkyRunHUD::Solve()
{
    bSolved=true;Ghost=0;GuideEnd=0;Misses=0;bFault=false;
    for(auto& P:Panels) P->SetVisibility(false);
    if(Stage==0) Reveal(0,7,true);
    if(Stage==1 || Stage==4)
    {
        const int Start=Stage==1?0:14;
        for(int I=Start;I<Start+14;++I) Rails[I]->SetVisibility(true);
    }
    if(Stage==2) Reveal(7,8,true);
    if(Stage==3)
    {
        for(int I=15;I<19;++I) Deck[I]->SetActorLocation(Rest[I].GetLocation()+FVector(0,Puzzle.Shift,0));
        Reveal(15,4,true);
    }
    if(Stage==4)
    {
        for(auto& A:Arcs) A->SetVisibility(false);
        for(auto& B:Bands)
        {
            B->SetVisibility(true);
            B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            B->SetMaterial(0,Paint[0]);
        }
    }
    if(Stage==0 || Stage==1 || Stage==3)
    {
        int From=Stage==0?0:Stage==1?16:32;
        for(int I=From;I<From+16;++I) Arcs[I]->SetVisibility(true);
    }
    Say(Stage==3?TEXT("接台已锁定   /   保持前进，跳上转向台"):TEXT("接通   /   路线已锁定"),1.4);
    UE_LOG(LogTemp,Display,TEXT("SKY solved %d IoU=%.3f delta=%.2f"),Stage+1,Puzzle.Result.IoU,Puzzle.Shift);
}
void ASkyRunHUD::Kick()
{
    if(!bWall) return;
    auto* Ch=PlayerOwner->GetCharacter();
    auto* M=Ch->GetCharacterMovement();
    const double S=Stage==1?1.:-1.;
    bWall=false;bKicked=true;
    M->SetMovementMode(MOVE_Falling);
    M->BrakingDecelerationFalling=0;M->AirControl=0;
    M->Velocity=FVector(-360*S,480*S,420);
    Ch->StopJumping();
    UE_LOG(LogTemp,Display,TEXT("SKY kick %d at %s"),Stage+1,*Ch->GetActorLocation().ToString());
}

void ASkyRunHUD::Movement(float Dt)
{
    using namespace SkyRun;
    auto* Ch=PlayerOwner->GetCharacter();
    auto* M=Ch->GetCharacterMovement();
    auto* Cap=Ch->GetCapsuleComponent();
    const double H=Cap->GetScaledCapsuleHalfHeight(),R=Cap->GetScaledCapsuleRadius();
    const FVector P=Ch->GetActorLocation(),Feet=P-FVector(0,0,H);
    const bool Ground=M->IsMovingOnGround();
    if(Ground && (bKicked || bHold || bAttached)) ClearJump();
    if(Stage==3 && !bCaught && M->IsFalling() && !bHold && P.X<=-50 && M->Velocity.X<-220)
    {
        // Hands can leave WASD for the edit. Keep takeoff momentum while looking sideways.
        bHold=true;
        M->BrakingDecelerationFalling=0;M->AirControl=0;
        bFault=false;
    }
    if(Stage==3 && bSolved && Ground && P.X<-455 && Feet.Z>-967 && Feet.Z<-775)
        bCaught=true;
    if((Stage==1 || Stage==4) && bSolved)
    {
        const double S=Stage==1?1.:-1.;
        const double X=Stage==1?1040:-1870, Z=Stage==1?-300:460;
        const double Start=Stage==1?-960:505,End=Stage==1?-200:1090;
        const double D=(X-P.X)*S;
        if(!bAttached && M->IsFalling() && P.Y*S>=Start && P.Y*S<End-80 &&
           D>=R-2 && D<=R+12 && FMath::Abs(Feet.Z-Z)<28 && S*M->Velocity.Y>=420 &&
           S*M->Velocity.Y>=.906*M->Velocity.Size2D())
        {
            bWall=bAttached=true;WallTime=0;WallSpeed=FMath::Abs(M->Velocity.Y);
            M->SetMovementMode(MOVE_Flying);
            UE_LOG(LogTemp,Display,TEXT("SKY rail %d"),Stage+1);
        }
        if(bWall)
        {
            WallTime+=Dt;
            if(P.Y*S>=End || WallTime>1.6)
            {
                bWall=false;
                M->SetMovementMode(MOVE_Falling);
                Say(TEXT("错过蹬墙点   /   在双线前按空格"));
            }
            else
            {
                // Only correct the small normal/height error. Tangential motion is continuous.
                M->Velocity=FVector((X-S*40-P.X)*12,WallSpeed*S,(Z-Feet.Z)*12);
                Ch->ConsumeMovementInputVector();
            }
        }
    }
    if(Stage==0 && bSolved && Ground && P.X>350 && P.Y<-1080 && FMath::Abs(Feet.Z+380)<15)
        Checkpoint(1);
    else if(Stage==1 && bSolved && Ground && P.Y>60 && P.Y<620 && FMath::Abs(Feet.Z+380)<15)
        Checkpoint(2);
    else if(Stage==2 && bSolved)
    {
        if(P.Y>=620) bRace=true;
        if(Ground && P.Y>=1900 && FMath::Abs(Feet.Z+860)<15) Checkpoint(3);
    }
    else if(Stage==3 && bSolved && bCaught && Ground && P.X<-1300 && P.Y<100 && FMath::Abs(Feet.Z-380)<15)
        Checkpoint(4);
    else if(Stage==4 && bSolved)
    {
        if(Previous.Y>Ring.Y && P.Y<=Ring.Y) bCross=bKicked && Crossed(Previous,P,R,H);
        if(P.Y>Ring.Y && Previous.Y<=Ring.Y) bCross=false;
        if(bCross && Ground && P.Y<-1370 && P.Y>-1930 && P.X>-1690 && P.X<-1260 && FMath::Abs(Feet.Z-460)<14)
        {
            Stable+=Dt;
            if(Stable>=.2)
            {
                if(bEdit) Leave(false);
                bDone=true;GuideEnd=NoteEnd=0;
                UE_LOG(LogTemp,Display,TEXT("SKY_COMPLETE"));
            }
        }
        else Stable=0;
    }
    // Catch falls before a lower floor can be used to bypass an unsolved room.
    bool Miss=Feet.Z< -1460;
    if(Stage==0) Miss|=Feet.Z< -650 || (Ground && Feet.Z< -500);
    if(Stage==1) Miss|=Feet.Z< -810 || (Ground && Feet.Z< -470);
    if(Stage==2) Miss|=Feet.Z< -1200 || (Ground && Feet.Z< -930);
    if(Stage==3) Miss|=Feet.Z< -1190 || (Ground && P.X<-1200 && P.Y<140 && !bCaught);
    if(Stage==4) Miss|=Feet.Z<200 || (Ground && P.Y<-1330 && !bCross);
    if(Ground && ((Stage==0 && P.X>250 && !bSolved) || (Stage==3 && P.X<-1250 && !bCaught))) Miss=true;
    if(Miss)
    {
        UE_LOG(LogTemp,Display,TEXT("SKY fall at %s"),*P.ToString());
        if(!bFault && !bEdit) Fail();
        ResetRun();
        Say(bSolved?TEXT("回到检查点   /   已接通的路线保留"):TEXT("回到检查点   /   重新观察接缝"));
        return;
    }
    Previous=P;
}

void ASkyRunHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!bReady || !PlayerOwner || !PlayerOwner->GetCharacter()) return;
    const double Now=FPlatformTime::Seconds();
    const double Real=FMath::Max(0.,Now-LastReal);
    LastReal=Now;
    if(bEdit && Now-Started>=SkyRun::Window)
    {
        LastTimeout=GFrameCounter;
        Leave(false);Say(bSolved?TEXT("慢放结束"):TEXT("时限已到   /   本次编辑已取消"));
    }
    else if(!bEdit && Ghost>0 && (Ghost-=Real)<=0)
    {
        Ghost=0;Edit=Trial=SkyRun::FEdit{};bFault=false;
    }
    UpdateWorld(Dt);
    if(bDone)
    {
        Stable+=Dt;
#if WITH_DEV_AUTOMATION_TESTS
        if(FParse::Param(FCommandLine::Get(),TEXT("SkyCheck")) && Stable>1.8)
        {
            if(FParse::Param(FCommandLine::Get(),TEXT("ChapterCheck"))) Handle(EKeys::Enter,IE_Pressed);
            else FPlatformMisc::RequestExit(false);
        }
        else if(Stable>=1.5 && Stable-Dt<1.5 && FApp::CanEverRender() &&
            FParse::Param(FCommandLine::Get(),TEXT("ChapterCheck")))
            FScreenshotRequest::RequestScreenshot(TEXT("ChapterComplete.png"),false,false);
#endif
        return;
    }
    Movement(Dt);
    if(!bSolved)
    {
        if(bEdit)
        {
            int W,H;PlayerOwner->GetViewportSize(W,H);
            if(!ViewSize.Equals(V(W,H),.1)) Leave(false);
            else if(Cursor(Pointer))
            {
                if(Drag) MoveDrag(Pointer);
                else if(Pointer.X<9 || Pointer.X>W-9 || Pointer.Y<9 || Pointer.Y>H-9)
                {
                    auto Look=PlayerOwner->GetControlRotation();
                    Look.Yaw+=FMath::Clamp(Real,0.,.05)*65*((Pointer.X>W-9)-(Pointer.X<9));
                    Look.Pitch=FMath::Clamp(FRotator::NormalizeAxis(Look.Pitch)+FMath::Clamp(Real,0.,.05)*50*((Pointer.Y<9)-(Pointer.Y>H-9)),-80.,80.);
                    PlayerOwner->SetControlRotation(Look);
                }
            }
        }
        Refresh();
    }
#if WITH_DEV_AUTOMATION_TESTS
    if(FParse::Param(FCommandLine::Get(),TEXT("SkyCheck"))) Playback();
#endif
}
void ASkyRunHUD::EndPlay(const EEndPlayReason::Type Why)
{
    if(bEdit) RestoreInput();
    if(bReady && PlayerOwner && PlayerOwner->GetCharacter()) ClearJump();
    Super::EndPlay(Why);
}
