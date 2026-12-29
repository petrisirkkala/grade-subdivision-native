@echo off
setlocal
cd /d "%~dp0"
if not exist build\imgui\imgui.obj exit /b 1
if not exist grade_survey mkdir grade_survey
set CFG=/Ithird_party\imgui-1.92.9-docking /Isdk /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
cl /nologo /std:c++20 /EHa /O2 /W4 /MT /utf-8 /DNDEBUG %CFG% /LD src\survey.cpp build\imgui\*.obj /Fo:build\survey.obj /Fe:grade_survey\grade_survey.dll /link user32.lib
if errorlevel 1 exit /b 1
copy /y "LICENSE" "grade_survey\LICENSE" >nul || exit /b 1
copy /y "sdk\LICENSE" "grade_survey\SURVEY-SDK-LICENSE.txt" >nul || exit /b 1
copy /y "third_party\imgui-1.92.9-docking\LICENSE.txt" "grade_survey\IMGUI-LICENSE.txt" >nul || exit /b 1
