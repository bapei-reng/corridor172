// Copyright Epic Games, Inc. All Rights Reserved.


#include "CorridorPlayerController.h"
#include "TransferHUD.h"
#include "SpectrumHUD.h"
#include "SkyRunHUD.h"
#include "CircuitPreviewHUD.h"
#include "MotionLiftHUD.h"
#include "HoseObstacleHUD.h"
#include "RotationCenterHUD.h"
#include "LabGlassDoor.h"
#include "IntroPortal.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "CorridorCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Corridor.h"
#include "Widgets/Input/SVirtualJoystick.h"

ACorridorPlayerController::ACorridorPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = ACorridorCameraManager::StaticClass();
}

void ACorridorPlayerController::BeginPlay()
{
	Super::BeginPlay();
    if (IsLocalPlayerController() && GetWorld()->GetMapName().EndsWith(TEXT("L_SkyRun")))
    {
        ClientSetHUD(ASkyRunHUD::StaticClass());
        return;
    }
    if (IsLocalPlayerController() && GetWorld()->GetMapName().EndsWith(TEXT("L_Spectrum")))
    {
        ClientSetHUD(ASpectrumHUD::StaticClass());
        return;
    }
    if (IsLocalPlayerController() && GetWorld()->GetMapName().EndsWith(TEXT("L_MotionLift")))
    {
        ClientSetHUD(AMotionLiftHUD::StaticClass());
        return;
    }
    if (IsLocalPlayerController() && GetWorld()->GetMapName().EndsWith(TEXT("L_HoseObstacle")))
    {
        ClientSetHUD(AHoseObstacleHUD::StaticClass());
        return;
    }
    if (IsLocalPlayerController() && GetWorld()->GetMapName().EndsWith(TEXT("L_RotationCenter")))
    {
        ClientSetHUD(ARotationCenterHUD::StaticClass());
        return;
    }
    if (IsLocalPlayerController() && (GetWorld()->GetMapName().EndsWith(TEXT("L_CircuitPreview")) ||
        GetWorld()->GetMapName().EndsWith(TEXT("L_Circuit"))))
    {
        ClientSetHUD(ACircuitPreviewHUD::StaticClass());
        return;
    }
    if (IsLocalPlayerController() && (GetWorld()->GetMapName().EndsWith(TEXT("L_Reflection")) || GetWorld()->GetMapName().EndsWith(TEXT("L_Hall")) || GetWorld()->GetMapName().EndsWith(TEXT("L_NegativeSpace")) || GetWorld()->GetMapName().EndsWith(TEXT("L_Sequence")) || GetWorld()->GetMapName().EndsWith(TEXT("L_ImpossibleBridge")) || GetWorld()->GetMapName().EndsWith(TEXT("L_DualProjection")) || GetWorld()->GetMapName().EndsWith(TEXT("L_Guard")) || TActorIterator<ALabGlassDoor>(GetWorld()) || TActorIterator<AIntroPortal>(GetWorld())))
    {
        ClientSetHUD(ATransferHUD::StaticClass());
    }

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogCorridor, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ACorridorPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool ACorridorPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

bool ACorridorPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
#if WITH_DEV_AUTOMATION_TESTS
    // Offscreen route playback supplies its own key events. Physical input
    // from the desktop otherwise moves the pawn between scripted shots.
    static const bool bRoutePlayback=(FParse::Param(FCommandLine::Get(),TEXT("CircuitRouteCheck")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SkyCheck")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LiftCheck"))) &&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
    if (bRoutePlayback && Params.Viewport && !Params.IsSimulatedInput()) return true;
#endif
    if (auto* Run=Cast<ASkyRunHUD>(GetHUD()))
    {
        if(Run->Handle(Params.Key,Params.Event)) return true;
    }
    if (auto* Gallery=Cast<ASpectrumHUD>(GetHUD()))
    {
        if(Gallery->Handle(Params.Key,Params.Event)) return true;
    }
    if (auto* Lift = Cast<AMotionLiftHUD>(GetHUD()))
    {
        if (Lift->Handle(Params.Key,Params.Event)) return true;
    }
    if (auto* Preview = Cast<ACircuitPreviewHUD>(GetHUD()))
    {
        if (Preview->Handle(Params.Key, Params.Event)) return true;
    }
    if (auto* Hose = Cast<AHoseObstacleHUD>(GetHUD()))
    {
        if (Hose->Handle(Params.Key, Params.Event)) return true;
    }
    if (auto* Rotation = Cast<ARotationCenterHUD>(GetHUD()))
    {
        if (Rotation->Handle(Params.Key, Params.Event)) return true;
    }
    if (ATransferHUD* Editor = Cast<ATransferHUD>(GetHUD()))
    {
        if (Editor->Handle(Params.Key, Params.Event, Params.Event==IE_Axis?Params.AmountDepressed:0.f)) return true;
    }
    return Super::InputKey(Params);
}
