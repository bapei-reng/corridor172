@echo off
setlocal
set "UE=D:\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
set "PROJECT=%~dp0Corridor.uproject"
start "Corridor B7" "%UE%" "%PROJECT%" "/Game/Maps/L_RotationCenter" -game -windowed -ResX=1440 -ResY=810 -nosplash
