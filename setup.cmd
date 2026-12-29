@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "locator=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
call :detect
if defined VSROOT goto build
echo Installing Visual Studio 2022 Build Tools with the recommended C++ components.
winget.exe install --id Microsoft.VisualStudio.2022.BuildTools --exact --source winget --override "--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
set "result=%errorlevel%"
if "%result%"=="3010" (
    echo Restart Windows and run setup.cmd again.
    exit /b 3010
)
if not "%result%"=="0" (
    echo WinGet returned %result%. If Build Tools is already installed, use Visual Studio Installer to add Desktop development with C++.
    exit /b %result%
)
call :detect
if not defined VSROOT (
    echo MSVC was not detected. Check Visual Studio Installer for pending changes.
    exit /b 1
)
:build
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
call build.cmd
exit /b %errorlevel%

:detect
set "VSROOT="
if not exist "%locator%" exit /b 0
for /f "usebackq tokens=*" %%i in (`"%locator%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
exit /b 0
