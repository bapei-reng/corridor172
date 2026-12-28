@echo off
setlocal
set "Root=D:\UE_5.9"
if defined UE_59_ROOT set "Root=%UE_59_ROOT%"
set "Editor=%Root%\Engine\Binaries\Win64\UnrealEditor.exe"
set "Project=%~dp0Corridor.uproject"
if not exist "%Editor%" (
    echo Set UE_59_ROOT to your Unreal Engine 5.9 directory.
    pause
    exit /b 1
)
if not exist "%~dp0Content\Maps\L_SkyRun.umap" (
    echo Missing L_SkyRun. Check your working copy.
    pause
    exit /b 1
)
call "%Root%\Engine\Build\BatchFiles\Build.bat" CorridorEditor Win64 Development -Project="%Project%" -WaitMutex -NoHotReloadFromIDE
if errorlevel 1 (
    echo Build failed. Close the editor and check the compiler output above.
    pause
    exit /b 1
)
start "" "%Editor%" "%Project%" "/Game/Maps/L_SkyRun" -game -windowed -ResX=1440 -ResY=810 -nosplash
