@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>nul
if errorlevel 1 (
    echo Open an x64 Native Tools Command Prompt for Visual Studio and run build.cmd.
    exit /b 1
)
if not defined VSCMD_ARG_TGT_ARCH (
    echo Cannot verify the target architecture. Use the x64 Native Tools prompt.
    exit /b 1
)
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo The compiler must target x64.
    exit /b 1
)
if not exist build mkdir build
cl /nologo /std:c++20 /EHsc /W4 /MT /utf-8 /Isrc tests\subdivision_test.cpp /Fo:build\subdivision_test.obj /Fe:build\subdivision_test.exe
if errorlevel 1 exit /b 1
build\subdivision_test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHa /O2 /W4 /MT /utf-8 /DNDEBUG /Isdk /LD src\plugin.cpp /Fo:build\plugin.obj /Fe:build\grade_subdivision.dll
if errorlevel 1 exit /b 1
if not exist build\grade_subdivision mkdir build\grade_subdivision
copy /y "mod\mod.toml" "build\grade_subdivision\mod.toml" >nul || exit /b 1
copy /y "build\grade_subdivision.dll" "build\grade_subdivision\grade_subdivision.dll" >nul || exit /b 1
copy /y "LICENSE" "build\grade_subdivision\LICENSE" >nul || exit /b 1
copy /y "sdk\LICENSE" "build\grade_subdivision\SDK-LICENSE.txt" >nul || exit /b 1
echo Built and tested: build\grade_subdivision
