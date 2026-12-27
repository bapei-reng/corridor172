#include "CircuitPreviewHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

void ACircuitPreviewHUD::InitRoom()
{
    for (TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if (It->ActorHasTag(TEXT("CircuitBoard"))) Board=*It;
        if (It->ActorHasTag(TEXT("CircuitGuard"))) Guard=*It;
        if (It->ActorHasTag(TEXT("CircuitSignal")))
            Signals.Add(It->FindComponentByClass<UStaticMeshComponent>());
        if (It->ActorHasTag(TEXT("CircuitLeaf")))
        {
            DoorParts.Add(*It);
            ClosedPositions.Add(It->GetActorLocation());
        }
    }
    if (!ensure(Board && Guard && !DoorParts.IsEmpty())) return;
    if (APawn* Pawn=PlayerOwner->GetPawn())
    {
        TInlineComponentArray<USkeletalMeshComponent*> Body(Pawn);
        for (auto* Mesh:Body)
        {
            Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Mesh->SetHiddenInGame(true);
        }
    }
    // Same 3:2 circuit chart as the calibration fixture, mounted in world space.
    // Only this plane uses the flat chart. The editor gets the camera pixels.
    const FVector Center=Board->GetActorLocation()-Board->GetActorForwardVector()*6.35;
    const FVector Right=Board->GetActorRightVector()*120., Up=Board->GetActorUpVector()*80.;
    Corners3D[0]=Center-Right+Up; Corners3D[1]=Center+Right+Up;
    Corners3D[2]=Center+Right-Up; Corners3D[3]=Center-Right-Up;
    auto* Panel=NewObject<UProceduralMeshComponent>(GetWorld()->SpawnActor<AActor>());
    Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panel->SetCastShadow(false);
    Panel->RegisterComponent();
    auto* Print=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Lab/M_TutorialImage.M_TutorialImage"));
    if (!ensure(Print)) return;
    auto* Surface=UMaterialInstanceDynamic::Create(Print,this);
    Surface->SetTextureParameterValue(TEXT("Snapshot"),BoardImage());
    Panel->SetMaterial(0,Surface);
    Panel->CreateMeshSection(0,{Corners3D[0],Corners3D[1],Corners3D[2],Corners3D[3]},
        {0,1,2,0,2,3},{},{{0,0},{1,0},{1,1},{0,1}},{},{},false);
    auto* Color=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Lab/M_TutorialColor.M_TutorialColor"));
    if (!ensure(Color)) return;
    FrameMesh=NewObject<UProceduralMeshComponent>(Panel->GetOwner());
    FrameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FrameMesh->SetCastShadow(false);
    FrameMesh->SetVisibility(false);
    FrameMesh->RegisterComponent();
    FrameMesh->SetMaterial(0,Color);
    SetSignal(false);
    if (GetWorld()->URL.HasOption(TEXT("WhiteArrival")))
    {
        Arrival=.85f;
        PlayerOwner->SetIgnoreLookInput(true);
        PlayerOwner->SetIgnoreMoveInput(true);
    }
}

void ACircuitPreviewHUD::SetSignal(bool On)
{
    auto* Print=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Lab/M_TutorialImage.M_TutorialImage"));
    if (!Print) return;
    auto* Lamp=UMaterialInstanceDynamic::Create(Print,this);
    Lamp->SetTextureParameterValue(TEXT("Snapshot"),Upload({On?FColor(20,255,132):FColor(255,82,5)},1,1));
    for (UStaticMeshComponent* Signal:Signals) if (Signal) Signal->SetMaterial(0,Lamp);
}

bool ACircuitPreviewHUD::TakePhoto()
{
    if (!Board || !Guard || !FrameMesh || bEditing || bPowered || UGameplayStatics::IsGamePaused(this)) return false;
    const auto Reject=[&](const TCHAR* Text)
    {
        Notice=Text; NoticeTime=2.5f; return false;
    };
    using V=FVector2D;
    FVector Eye; FRotator Aim;
    auto* Camera=PlayerOwner->PlayerCameraManager.Get();
    Camera->GetCameraViewPoint(Eye,Aim);
    const FVector ToPanel=Board->GetActorLocation()-Eye;
    if ((ToPanel.GetSafeNormal()|Board->GetActorForwardVector())<.45)
        return Reject(TEXT("请站到电路板正面"));
    int W,H;
    PlayerOwner->GetViewportSize(W,H);
    const FRotationMatrix Axes(Aim);
    // Capture with the current eye, yaw, pitch and horizontal lens. Reserve
    // extra vertical margin around the region sampled for contact scoring.
    constexpr int Width=2115, Height=1413;
    const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle()*.5));
    auto Project=[&](FVector World)
    {
        const FVector D=Axes.GetTransposed().TransformVector(World-Eye);
        return V(Width*.5,Height*.5)+V(D.Y,-D.Z)*(Focal/FMath::Max(1.,D.X));
    };
    V Min(Width,Height),Max(0,0);
    for (auto Corner:Corners3D)
    {
        V Screen;
        if (!PlayerOwner->ProjectWorldLocationToScreen(Corner,Screen) ||
            Screen.X<2 || Screen.X>W-2 || Screen.Y<2 || Screen.Y>H-2)
            return Reject(TEXT("后退几步或转动视角，拍全电路板"));
        const V P=Project(Corner);
        Min.X=FMath::Min(Min.X,P.X); Min.Y=FMath::Min(Min.Y,P.Y);
        Max.X=FMath::Max(Max.X,P.X); Max.Y=FMath::Max(Max.Y,P.Y);
    }
    const double Span=FMath::Max((Max.X-Min.X)/Width,(Max.Y-Min.Y)/Height);
    if (Span>.97 || Min.X<0 || Max.X>Width || Min.Y<0 || Max.Y>Height)
        return Reject(TEXT("让电路板位于画面中央"));
    if (Span<.16) return Reject(TEXT("请靠近电路板再拍摄"));
    const double Scale=FMath::Min(1.,1.28*Span);
    const FIntPoint Extent(FMath::RoundToInt32(Scale*Width),FMath::RoundToInt32(Scale*Height));
    const FIntPoint Origin(FMath::Clamp(FMath::RoundToInt32((Min.X+Max.X-Extent.X)*.5),0,Width-Extent.X),
        FMath::Clamp(FMath::RoundToInt32((Min.Y+Max.Y-Extent.Y)*.5),0,Height-Extent.Y));
    auto UV=[&](FVector Point){return (Project(Point)-V(Origin))/V(Extent);};
    Circuit::FQuad Projected;
    for (int I=0;I<4;++I) Projected[I]=UV(Corners3D[I]);
    // Find where each projected edge disappears behind the solid corner guard.
    auto* Plate=Guard->FindComponentByClass<UStaticMeshComponent>();
    for (int I : {0,2})
    {
        double Lo=0.,Hi=1.;
        for (int Step=0;Step<12;++Step)
        {
            const double T=(Lo+Hi)*.5;
            FHitResult Hit;
            if (Plate && Plate->LineTraceComponent(Hit,Eye,FMath::Lerp(Corners3D[I],Corners3D[1],T),FCollisionQueryParams::DefaultQueryParam))
                Hi=T;
            else Lo=T;
        }
        GuideStarts[I/2]=UV(FMath::Lerp(Corners3D[I],Corners3D[1],FMath::Min(Lo,.88)));
    }
    if (!CaptureTarget)
    {
        CaptureTarget=NewObject<UTextureRenderTarget2D>(this);
        CaptureTarget->InitCustomFormat(Width,Height,PF_B8G8R8A8,false);
        CaptureTarget->TargetGamma=2.2f;
        CaptureTarget->UpdateResourceImmediate(true);
    }
    auto* Capture=NewObject<USceneCaptureComponent2D>(PlayerOwner.Get());
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->FOVAngle=Camera->GetFOVAngle();
    Capture->TextureTarget=CaptureTarget;
    Capture->SetWorldLocationAndRotation(Eye,Aim);
    Capture->HideActorComponents(PlayerOwner->GetPawn());
    Capture->RegisterComponent();
    Capture->CaptureScene();
    FReadSurfaceDataFlags Read(RCM_UNorm);
    Read.SetLinearToGamma(false);
    const bool ReadOK=CaptureTarget->GameThread_GetRenderTargetResource()->ReadPixels(Photo,Read,FIntRect(Origin,Origin+Extent));
    Capture->DestroyComponent();
    if (!ReadOK || Photo.Num()!=Extent.X*Extent.Y)
        return Reject(TEXT("拍摄失败，请重新取景"));
    // Reject unusable, clipped or obscured photos instead of trapping the player.
    // This feasibility check never unlocks the door; scoring uses the user's quad.
    Circuit::FHomography Forward,Inverse;
    const Circuit::FQuad Unit{V(0,0),V(1,0),V(1,1),V(0,1)};
    if (!Circuit::Solve(Projected,Unit,Forward,Inverse)) return Reject(TEXT("请调整视角后重拍"));
    const auto Visible=Circuit::MeasureContacts(Photo,Extent,Inverse);
    UE_LOG(LogTemp,Display,TEXT("Circuit photo %dx%d eye %s : %.3f %.3f %.3f"),Extent.X,Extent.Y,
        *Eye.ToString(),Visible.IoU[0],Visible.IoU[1],Visible.IoU[2]);
    if (!Visible.Connected()) return Reject(TEXT("触点不清晰，请调整视角后重拍"));
    PanelToPhoto=Inverse;
    PhotoToPanel=Forward;
    PhotoExtent=Extent;
    Target=Projected;
    const Circuit::FQuad Local{V(.14,.19),V(.76,.21),V(.83,.86),V(.08,.78)};
    for (int I=0;I<4;++I) PanelToPhoto.Project(Local[I],Start[I]);
    VisorAge=0;
    FrameMesh->SetVisibility(true);
    EnterEditor();
    PlayerOwner->SetMouseLocation(W/2,H/2);
    NoticeTime=0;
    return true;
}

void ACircuitPreviewHUD::ClosePhoto(bool Apply)
{
    if (!bEditing) return;
    SetLooking(false);
    FrameMesh->SetVisibility(false);
    bEditing=false;
    Active=INDEX_NONE;
    PlayerOwner->bShowMouseCursor=false;
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    PlayerOwner->SetIgnoreLookInput(false);
    if (Apply && Contacts.Connected() && Seated())
    {
        Guide.Pass(EAttempt::Calibration);
        bPowered=true;
        SetSignal(true);
        UE_LOG(LogTemp,Display,TEXT("Circuit power restored"));
    }
    else if (Apply)
    {
        for (int I=0;I<4;++I)
            if (!Points[I].Equals(InitialFrame.Quad[I],1.e-6) ||
                !FMath::IsNearlyEqual(Lift[I],InitialFrame.Heights[I],.01))
            {
                Guide.Miss(EAttempt::Calibration);
                break;
            }
    }
    Photo.Reset();
}

void ACircuitPreviewHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!bRoom || bEditing || !PlayerOwner || !PlayerOwner->GetPawn()) return;
    if (Arrival>0)
    {
        Arrival-=Dt;
        if (Arrival<=0)
        {
            PlayerOwner->SetIgnoreLookInput(false);
            PlayerOwner->SetIgnoreMoveInput(false);
        }
        return;
    }
    NoticeTime-=Dt;
    if (!bPowered) return;
    if (Rise<1)
    {
        Rise=FMath::Min(1.f,Rise+Dt/1.65f);
        const FVector OffsetZ(0,0,249.*FMath::SmoothStep(0.f,1.f,Rise));
        for (int I=0;I<DoorParts.Num();++I)
            DoorParts[I]->SetActorLocation(ClosedPositions[I]+OffsetZ);
    }
    const FVector P=PlayerOwner->GetPawn()->GetActorLocation();
    if (!bLeaving && Rise>=1 && P.X>923 && FMath::Abs(P.Y-175)<80)
    {
        bLeaving=true;
        PlayerOwner->SetIgnoreMoveInput(true);
        PlayerOwner->SetIgnoreLookInput(true);
        if (auto* C=PlayerOwner->GetCharacter()) C->GetCharacterMovement()->StopMovementImmediately();
    }
    if (bLeaving && (Fade+=Dt)>.38f)
        UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Reflection"),true,TEXT("WhiteArrival"));
}

void ACircuitPreviewHUD::DrawRoom()
{
    const float W=Canvas->SizeX,H=Canvas->SizeY,U=FMath::Min(W/1440.f,H/810.f);
    if (Arrival>0 || bLeaving)
    {
        DrawRect(FLinearColor(1,1,1,Arrival>0?FMath::SmoothStep(0.f,.85f,Arrival):FMath::SmoothStep(0.f,.32f,Fade)),0,0,W,H);
        return;
    }
    const auto White=FLinearColor::White;
    const auto Accent=bPowered?FLinearColor(.09f,1.f,.49f):FLinearColor(.18f,.85f,1.f);
    auto Label=[&](FVector2D At,FString Text,int Pt,FLinearColor Color)
    {
        FSlateFontInfo Font(Face.Get(),FMath::Max(9,FMath::RoundToInt(Pt*U)),TEXT("Medium"));
        FCanvasTextItem Item(At,FText::FromString(Text),Font,Color);
        Item.bCentreX=Item.bCentreY=true;
        Canvas->DrawItem(Item);
    };
    const FString Hint=NoticeTime>0 ? Notice : bPowered ?
        (Rise<1 ? TEXT("电路已接通") : TEXT("闸门已开启")) : TEXT("触点  0 / 3");
    const float X=W*.5f,Y=H-74*U;
    DrawRect(FLinearColor(.005f,.014f,.024f,.91f),X-255*U,Y-27*U,510*U,54*U);
    DrawRect(Accent,X-255*U,Y-27*U,4*U,54*U);
    Label({X-192*U,Y},TEXT("03   /   A"),14,Accent);
    Label({X+47*U,Y},Hint,15,White);
    DrawRect(FLinearColor(.002f,.004f,.007f,.8f),X-3*U,H*.5f-3*U,6*U,6*U);
    DrawRect(White,X-1.5f*U,H*.5f-1.5f*U,3*U,3*U);
}

#if WITH_DEV_AUTOMATION_TESTS
void ACircuitPreviewHUD::CheckRoom()
{
    if (Arrival>0 || bLeaving) return;
    auto* Pawn=PlayerOwner->GetCharacter();
    if (!Pawn) return;
    auto Shot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(Name,false,false);};
    auto Key=[&](FKey K){ Handle(K,IE_Pressed); };
    auto Place=[&](int I)
    {
        FVector2D From,To;
        if (!ensureAlways(PlayerOwner->ProjectWorldLocationToScreen(HandlePoint(I),From) &&
            PlayerOwner->ProjectWorldLocationToScreen(Corners3D[I],To))) return;
        GrabHandle(From);
        ensureAlways(Active==I);
        MoveHandle((From+To)*.5,false);
        MoveHandle(To,true);
        ensureAlways(Points[I].Equals(Target[I],.001) && Lift[I]==0.);
    };
    auto Blocked=[&]()
    {
        return GetWorld()->LineTraceTestByChannel(FVector(700,175,100),FVector(865,175,100),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(CircuitDoor),false,Pawn));
    };
    switch (++CheckFrame)
    {
    case 1: PlayerOwner->ConsoleCommand(TEXT("Input.-key W")); break;
    case 25: ensureAlways(Blocked()); Shot(TEXT("CircuitRoom.png")); break;
    case 32:
        Key(EKeys::Tab);
        if (!bEditing) { Shot(TEXT("CircuitCaptureFailed.png")); UE_LOG(LogTemp,Error,TEXT("Circuit capture failed")); break; }
        ensureAlways(!UGameplayStatics::IsGamePaused(this) && !PlayerOwner->IsMoveInputIgnored() && !bPowered && !Contacts.Connected());
        break;
    case 38: Shot(TEXT("CircuitPhoto.png")); break;
    case 40:
        if (bEditing)
        {
            Key(EKeys::Tab); // previous wheel movement was undone
            Key(EKeys::Tab); Place(0); Key(EKeys::Escape);
            ensureAlways(Guide.Attempts.IsEmpty());
            for (int N=1;N<=2;++N)
            {
                Key(EKeys::Tab);
                if (!ensureAlways(bEditing)) break;
                Place(0); Key(EKeys::Tab);
                ensureAlways(Guide.Count(EAttempt::Calibration)==N && !Guide.Line);
            }
            Key(EKeys::Tab);
        }
        break;
    case 39:
        if (bEditing)
        {
            const auto A=HandlePoint(0);
            FVector2D Cursor;
            PlayerOwner->ProjectWorldLocationToScreen(A,Cursor);
            GrabHandle(Cursor);
            AdjustDepth(0,1);
            MoveHandle(Cursor,true);
            ensureAlways((HandlePoint(0)-A).Equals(Board->GetActorForwardVector()*6.,.01));
            UE_LOG(LogTemp,Display,TEXT("Circuit wheel displacement %s"),*(HandlePoint(0)-A).ToString());
            Undo();
            ensureAlways(A.Equals(HandlePoint(0),.01));
            Key(EKeys::RightMouseButton);
            ensureAlways(!PlayerOwner->IsLookInputIgnored() && bEditing);
            Pawn->SetActorLocation(FVector(170,-216,98));
            PlayerOwner->SetControlRotation(FRotator(0,16,0));
            Handle(EKeys::RightMouseButton,IE_Released);
            ensureAlways(PlayerOwner->IsLookInputIgnored());
        }
        break;
    case 45:
        if (bEditing) { Shot(TEXT("CircuitSide.png")); }
        break;
    case 46: if (bEditing) Place(0); break;
    case 49:
        if (bEditing)
        {
            Key(EKeys::Tab);
            ensureAlways(!UGameplayStatics::IsGamePaused(this) && !bPowered && Blocked());
        }
        Pawn->SetActorLocation(FVector(175,0,98));
        PlayerOwner->SetControlRotation(FRotator(0,-12,0)); break;
    case 61:
    {
        const FVector2D Previous=Target[0];
        Key(EKeys::Tab);
        if (!bEditing) { UE_LOG(LogTemp,Error,TEXT("Second capture failed")); break; }
        ensureAlways(!Target[0].Equals(Previous,.005));
        for (int I : {0,2,3}) Place(I);
        ensureAlways(bGuides && !bPowered);
        ensureAlways(Guide.Count(EAttempt::Calibration)==3 && Guide.Line);
        break;
    }
    case 70: Shot(TEXT("CircuitLiveGuides.png")); break;
    case 73:
        if (bEditing)
        {
            Place(1);
            UE_LOG(LogTemp,Display,TEXT("Live sockets %.4f %.4f %.4f"),Contacts.IoU[0],Contacts.IoU[1],Contacts.IoU[2]);
            ensureAlways(Contacts.Connected() && Seated());
        }
        break;
    case 90: Shot(TEXT("CircuitLiveSolved.png")); break;
    case 155:
        if (!bPowered) {UE_LOG(LogTemp,Error,TEXT("Circuit power did not engage")); FPlatformMisc::RequestExit(false); break;}
        ensureAlways(!Guide.Line && Guide.Attempts.IsEmpty());
        ensureAlways(!bEditing && !PlayerOwner->IsLookInputIgnored() && !PlayerOwner->IsMoveInputIgnored());
        PlayerOwner->SetControlRotation(FRotator(0,22,0));
        break;
    case 164: Shot(TEXT("CircuitLifting.png")); break;
    case 245:
        ensureAlways(Rise>=1 && !Blocked());
        Pawn->SetActorLocation(FVector(428,175,98));
        PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
        break;
    case 254: Shot(TEXT("CircuitOpen.png")); break;
    case 260: PlayerOwner->ConsoleCommand(TEXT("Input.+key W")); break;
    case 415:
        UE_LOG(LogTemp,Error,TEXT("Circuit passage failed, location %s"),*Pawn->GetActorLocation().ToString());
        FPlatformMisc::RequestExit(false); break;
    }
}
#endif
