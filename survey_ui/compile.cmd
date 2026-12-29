@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set CFG=/Ithird_party\imgui-1.92.9-docking /Isdk /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
if not exist build\imgui mkdir build\imgui
set UI=third_party\imgui-1.92.9-docking
cl /nologo /c /std:c++20 /EHa /MT /O2 /DNDEBUG /utf-8 %CFG% %UI%\imgui.cpp %UI%\imgui_draw.cpp %UI%\imgui_tables.cpp %UI%\imgui_widgets.cpp /Fobuild\imgui\ || exit /b 1
cl /nologo /std:c++20 /EHa /MT /utf-8 %CFG% test.cpp build\imgui\*.obj /link user32.lib || exit /b 1
test.exe || exit /b 1
call build_survey.cmd

