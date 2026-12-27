@echo off
setlocal
set "Root=D:\Epic\UE_5.8"
if defined UE_58_ROOT set "Root=%UE_58_ROOT%"
set "Editor=%Root%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%Editor%" (
    echo Set UE_58_ROOT to your UE 5.8 directory.
    pause
    exit /b 1
)
start "" "%Editor%" "%~dp0Corridor.uproject" /Game/Maps/L_Spectrum -game -windowed -ResX=1440 -ResY=810 -nosplash
