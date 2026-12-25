@echo off
setlocal
set "Editor=D:\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if defined UE_59_ROOT set "Editor=%UE_59_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%Editor%" (
    echo Set UE_59_ROOT to your UE 5.9 folder, or open Maps/L_CircuitPreview in the editor.
    pause
    exit /b 1
)
start "" "%Editor%" "%~dp0Corridor.uproject" /Game/Maps/L_CircuitPreview -game -windowed -ResX=1280 -ResY=720 -nosplash
