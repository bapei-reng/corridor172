@echo off
setlocal
set "Editor=D:\Epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
if defined UE_58_ROOT set "Editor=%UE_58_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%Editor%" (
    echo Set UE_58_ROOT to the UE 5.8 folder or open Maps/L_MotionLift in the editor.
    pause
    exit /b 1
)
start "" "%Editor%" "%~dp0Corridor.uproject" /Game/Maps/L_MotionLift -game -windowed -ResX=1440 -ResY=810 -nosplash
