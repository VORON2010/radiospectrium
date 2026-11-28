@echo off
rem build the screen simulator and save screenshots to the screens folder
rem   build.bat         - 320x240 and 160x128
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist out mkdir out
cl /nologo /O2 /EHsc /std:c++17 /utf-8 /W3 /wd4244 /wd4267 /wd4305 /wd4996 /wd4100 /I mock /I "%USERPROFILE%\Documents\Arduino\libraries\TFT_eSPI" sim.cpp /Fo:out\ /Fe:out\sim.exe || exit /b 1
if not exist out\ppm mkdir out\ppm
out\sim.exe out\ppm || exit /b 1
out\sim.exe out\ppm small || exit /b 1
if not exist ..\docs\screens mkdir ..\docs\screens
python shots.py out\ppm ..\docs\screens
