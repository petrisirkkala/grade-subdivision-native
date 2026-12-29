@echo off
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cl /nologo /std:c++20 /MT /EHa /W4 /DTRIAL_TEST trial.cpp /Fe:test.exe || exit /b 1
test.exe || exit /b 1
cl /nologo /std:c++20 /MT /EHa /W4 /O2 /LD trial.cpp /Fe:plant_trial.dll
