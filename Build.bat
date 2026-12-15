@echo off
setlocal EnableDelayedExpansion
chcp 65001 >nul

rem ============================================================
rem  BabyGarden - Unreal Engine 5.7 build script (single file, progress bar included)
rem
rem  Usage:
rem    Build.bat editor                 compile the Editor target (Development)   [default]
rem    Build.bat game                   compile the Game target (Development)
rem    Build.bat clean                  delete Binaries / Intermediate / autosaves / logs
rem    Build.bat project                regenerate project files (.sln)
rem    Build.bat package [options]      cook + build + stage + archive for Win64
rem
rem  Package options:
rem    -o "D:\Builds\BabyGarden"        output directory (omit = asked in the console,
rem                                     type ? at the prompt to open a folder picker)
rem    -c Development / Shipping / DebugGame    configuration (default Development)
rem
rem  Optional: set UE_ROOT=C:\Program Files\Epic Games\UE_5.7 to force the engine path.
rem  Full log of the last run: Saved\BuildLogs\<mode>.log
rem ============================================================

rem --- No arguments (e.g. double-click): show an interactive menu ---
if not "%~1"=="" goto :after_menu
:menu
cls
echo ============================================
echo   BabyGarden - Build menu
echo ============================================
echo   [1] Build Editor        (compile C++ for the editor)
echo   [2] Build Game
echo   [3] Package a build     (you choose folder + config)
echo   [4] Regenerate project files
echo   [5] Clean               (Binaries / Intermediate)
echo   [Q] Quit
echo.
choice /c 12345Q /n /m "Press 1-5 or Q: "
set "SEL=%errorlevel%"
if "%SEL%"=="6" exit /b 0
if "%SEL%"=="1" call "%~f0" editor
if "%SEL%"=="2" call "%~f0" game
if "%SEL%"=="4" call "%~f0" project
if "%SEL%"=="5" call "%~f0" clean
if "%SEL%"=="3" (
  echo.
  echo   Configuration:  [1] Development   [2] Shipping   [3] DebugGame
  choice /c 123 /n /m "Press 1-3: "
  set "CSEL=!errorlevel!"
  set "CFG=Development"
  if "!CSEL!"=="2" set "CFG=Shipping"
  if "!CSEL!"=="3" set "CFG=DebugGame"
  call "%~f0" package -c !CFG!
)
echo.
pause
goto :menu

:after_menu
set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"
set "PROJECT_NAME=BabyGarden"
set "UPROJECT=%PROJECT_DIR%\%PROJECT_NAME%.uproject"
set "ENGINE_VERSION=5.7"
set "LOG_DIR=%PROJECT_DIR%\Saved\BuildLogs"
set "DEFAULT_OUT=%PROJECT_DIR%\Packaged"
set "OUT_DIR="
set "CONFIG=Development"
if exist "%LOG_DIR%\lastout.txt" set /p DEFAULT_OUT=<"%LOG_DIR%\lastout.txt"

set "MODE=%~1"
if "%MODE%"=="" set "MODE=editor"
shift

:parse_args
if "%~1"=="" goto :args_done
if /I "%~1"=="-o" (set "OUT_DIR=%~2" & shift & shift & goto :parse_args)
if /I "%~1"=="-c" (set "CONFIG=%~2"  & shift & shift & goto :parse_args)
echo [ERROR] Unknown option: %~1
exit /b 1
:args_done

if not exist "%UPROJECT%" (
  echo [ERROR] %UPROJECT% not found. Put this script at the project root.
  exit /b 1
)

rem --- Locate the engine ---
if defined UE_ROOT goto :engine_found
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\%ENGINE_VERSION%" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "UE_ROOT=%%B"
if defined UE_ROOT goto :engine_found
if exist "C:\Program Files\Epic Games\UE_%ENGINE_VERSION%\Engine" set "UE_ROOT=C:\Program Files\Epic Games\UE_%ENGINE_VERSION%"
if defined UE_ROOT goto :engine_found
echo [ERROR] UE %ENGINE_VERSION% not found. Set UE_ROOT and retry.
exit /b 1

:engine_found
set "BUILD_BAT=%UE_ROOT%\Engine\Build\BatchFiles\Build.bat"
set "UAT_BAT=%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat"
set "UBT_EXE=%UE_ROOT%\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe"
set "RUNFILE=%TEMP%\%PROJECT_NAME%_buildcmd.cmd"
set "RCFILE=%TEMP%\%PROJECT_NAME%_buildrc.txt"
echo Engine  : %UE_ROOT%
echo Project : %UPROJECT%
echo Mode    : %MODE%

tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>nul | find /I "UnrealEditor.exe" >nul
if not errorlevel 1 (
  if /I "%MODE%"=="editor" echo [WARNING] UnrealEditor is running: close it ^(or use Live Coding^) before building.& exit /b 1
  if /I "%MODE%"=="clean"  echo [WARNING] UnrealEditor is running: close it before cleaning.& exit /b 1
)

if /I "%MODE%"=="editor"  goto :do_editor
if /I "%MODE%"=="game"    goto :do_game
if /I "%MODE%"=="clean"   goto :do_clean
if /I "%MODE%"=="project" goto :do_project
if /I "%MODE%"=="package" goto :do_package
echo [ERROR] Unknown mode: %MODE%
echo Modes: editor ^| game ^| clean ^| project ^| package
exit /b 1

:do_editor
set "CMDLINE=call "%BUILD_BAT%" %PROJECT_NAME%Editor Win64 Development -Project="%UPROJECT%" -WaitMutex -FromMsBuild"
call :run_tracked build editor
goto :done

:do_game
set "CMDLINE=call "%BUILD_BAT%" %PROJECT_NAME% Win64 Development -Project="%UPROJECT%" -WaitMutex -FromMsBuild"
call :run_tracked build game
goto :done

:do_project
set "CMDLINE="%UBT_EXE%" -projectfiles -project="%UPROJECT%" -game -engine -progress"
call :run_tracked build project
goto :done

:do_clean
for %%D in (Binaries Intermediate "Saved\Autosaves" "Saved\Logs") do (
  if exist "%PROJECT_DIR%\%%~D" (echo Deleting %%~D & rmdir /s /q "%PROJECT_DIR%\%%~D")
)
echo Clean finished. Run "Build.bat project" then "Build.bat editor".
exit /b 0

:do_package
if not defined OUT_DIR (
  set /p "OUT_DIR=Output directory [%DEFAULT_OUT%] (? = browse): "
)
if not defined OUT_DIR set "OUT_DIR=%DEFAULT_OUT%"
set "OUT_DIR=%OUT_DIR:"=%"
if "%OUT_DIR%"=="?" (
  set "OUT_DIR="
  for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "Add-Type -AssemblyName System.Windows.Forms; $d=New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description='Build output directory'; if($d.ShowDialog() -eq 'OK'){$d.SelectedPath}"`) do set "OUT_DIR=%%P"
)
if not defined OUT_DIR (
  echo [CANCELLED] No output directory chosen.
  exit /b 1
)
if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
>"%LOG_DIR%\lastout.txt" echo(%OUT_DIR%
echo Output  : %OUT_DIR%
echo Config  : %CONFIG%
set "CMDLINE=call "%UAT_BAT%" BuildCookRun -project="%UPROJECT%" -noP4 -platform=Win64 -clientconfig=%CONFIG% -build -cook -allmaps -stage -pak -archive -archivedirectory="%OUT_DIR%" -utf8output -unattended"
call :run_tracked package package
goto :done

rem ============================================================
rem  :run_tracked <kind: build|package> <log name>
rem  Runs CMDLINE in the background (output -> log file) and polls the log
rem  every second to draw a progress bar.
rem ============================================================
:run_tracked
set "KIND=%~1"
set "LOG=%LOG_DIR%\%~2.log"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
if exist "%RCFILE%" del "%RCFILE%"
if exist "%LOG%" del "%LOG%"

> "%RUNFILE%" echo @echo off
>> "%RUNFILE%" echo(!CMDLINE!
>> "%RUNFILE%" echo ^> "%RCFILE%" echo %%errorlevel%%

for /f %%a in ('copy /Z "%~f0" nul') do set "CR=%%a"
set "FULL=##############################"
set "EMPTY=------------------------------"
set "SECS=0"
set "PCT=0"
set "PHASE=Build"
set "DETAIL="
echo.
start "" /b cmd /c ""%RUNFILE%" > "%LOG%" 2>&1"

:poll
if exist "%RCFILE%" goto :finished
call :update
call :render
ping -n 2 127.0.0.1 >nul
set /a SECS+=1
goto :poll

:finished
set "RC=1"
for /f "usebackq tokens=1" %%r in ("%RCFILE%") do set "RC=%%r"
call :update
if "%RC%"=="0" set "PCT=100"
if "%RC%"=="0" set "DETAIL=done"
call :render
echo.
echo.
echo Log: %LOG%
if not "%RC%"=="0" (
  echo.
  echo ---- errors found in the log ----
  findstr /i /r /c:"error C[0-9]" /c:"error LNK" /c:"fatal error" /c:"Error: " /c:"BUILD FAILED" "%LOG%"
)
exit /b %RC%

rem ---- compute PCT / PHASE / DETAIL from the log ----
:update
set "CUR=0" & set "TOT=0" & set "FR=0" & set "DETAIL="
set "PHASE=Build"
if /I "%KIND%"=="package" (
  findstr /c:"COOK COMMAND STARTED"    "%LOG%" >nul 2>&1 && set "PHASE=Cook"
  findstr /c:"STAGE COMMAND STARTED"   "%LOG%" >nul 2>&1 && set "PHASE=Stage"
  findstr /c:"PACKAGE COMMAND STARTED" "%LOG%" >nul 2>&1 && set "PHASE=Package"
  findstr /c:"ARCHIVE COMMAND STARTED" "%LOG%" >nul 2>&1 && set "PHASE=Archive"
)
if "%PHASE%"=="Build" (
  for /f "tokens=1,2 delims=[/]" %%a in ('findstr /r /c:"^\[[0-9]*/[0-9]*\] " "%LOG%" 2^>nul') do (set "CUR=%%a" & set "TOT=%%b")
  if !TOT! GTR 0 set /a FR=CUR*100/TOT
  if !TOT! GTR 0 set "DETAIL=step !CUR!/!TOT!"
)
if "%PHASE%"=="Cook" (
  for /f "tokens=3,6" %%a in ('findstr /i /c:"Cooked Packages" "%LOG%" 2^>nul') do (set "CUR=%%a" & set "TOT=%%b")
  set /a TOT=CUR+TOT 2>nul
  if !TOT! GTR 0 set /a FR=CUR*100/TOT
  if !TOT! GTR 0 set "DETAIL=!CUR!/!TOT! packages"
)
set "LO=0" & set "HI=100"
if /I "%KIND%"=="package" (
  if "%PHASE%"=="Build"   (set "LO=0"  & set "HI=35")
  if "%PHASE%"=="Cook"    (set "LO=35" & set "HI=75")
  if "%PHASE%"=="Stage"   (set "LO=75" & set "HI=88")
  if "%PHASE%"=="Package" (set "LO=88" & set "HI=95")
  if "%PHASE%"=="Archive" (set "LO=95" & set "HI=100")
)
set /a PCT=LO+(HI-LO)*FR/100
if %PCT% GTR 100 set "PCT=100"
exit /b 0

rem ---- draw the bar on one line ----
:render
set /a N=PCT*30/100
set "F=!FULL:~0,%N%!"
set /a M=30-N
set "E=!EMPTY:~0,%M%!"
set /a MM=SECS/60, SS=SECS%%60
if %SS% LSS 10 set "SS=0%SS%"
if %MM% LSS 10 set "MM=0%MM%"
<nul set /p "=!CR![!F!!E!] %PCT%%% %PHASE% %MM%:%SS% %DETAIL%                    "
exit /b 0

:done
set "RC=%errorlevel%"
if not "%RC%"=="0" (
  echo.
  echo [FAILED] Exit code %RC%
  exit /b %RC%
)
echo.
echo [OK] Done.
if /I "%MODE%"=="package" echo Build is in: %OUT_DIR%
exit /b 0
