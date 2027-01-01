@echo off
rem Builds the Team Buddies native port.
rem   build.bat            build everything, and the voices' files from the disc image when it is there
rem   build.bat launcher   build only the launcher
rem   build.bat sdl        test build: the SDL3 platform layer and SDL GPU (Vulkan) renderer that Linux runs,
rem                        as build\TeamBuddiesSDL.exe (not shipped)
rem The disc image is looked up next to this folder ("..\Team Buddies.cue") unless DISC is set. GAME (the game's file
rem name, default TeamBuddiesEU, which the launcher starts) can be set too; the build output always goes to build\
rem (docs/BUILDING.md).
setlocal enabledelayedexpansion
set ROOT=%~dp0
if "%DISC%"=="" set "DISC=%ROOT%..\Team Buddies.cue"
if "%GAME%"=="" set "GAME=TeamBuddiesEU"
set "OBJ=%ROOT%build\obj-%GAME%"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools"
if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not exist "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" (echo Visual Studio 2022 Build Tools not found & exit /b 1)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
where cl >nul 2>nul || (echo cl.exe not found & exit /b 1)

if not exist "%ROOT%build" mkdir "%ROOT%build"
if not exist "%OBJ%" mkdir "%OBJ%"

set CFLAGS=/nologo /std:c++17 /EHsc /O2 /Z7 /bigobj /utf-8 /W3 /wd4100 /wd4244 /wd4267 /wd4996 /DNDEBUG /I"%ROOT%."

if /i "%1"=="launcher" goto launcher
if /i "%1"=="sdl" goto sdl

call :shaders || exit /b 1
call :data || exit /b 1
echo === compiling the game
rem with the SDL GPU renderer of Linux and macOS, which draws with Direct3D 12 here, or else Vulkan
call :sources game sdl
rem objects of renamed or removed sources would be linked in too
del /q "%OBJ%\*.obj" 2>nul
cl %CFLAGS% /I"%ROOT%third_party\SDL3\include" /MP /c @"%ROOT%build\sources.rsp" /Fo"%OBJ%\\" || exit /b 1

rc /nologo /fo "%ROOT%build\game.res" "%ROOT%game\platform\windows\game.rc" || exit /b 1

echo === linking
rem /PDBALTPATH: the exe names only its .pdb file, not the folder it was built in
link /nologo /DEBUG /PDBALTPATH:%%_PDB%% /OUT:"%ROOT%build\%GAME%.exe" /STACK:33554432 /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /MANIFEST:EMBED /MANIFESTINPUT:"%ROOT%game\platform\windows\game.manifest" "%OBJ%\*.obj" "%ROOT%build\game.res" "%ROOT%third_party\SDL3\lib\x64\SDL3.lib" || exit /b 1
rem only when newer: the launcher or the game may have the old one open, and copying over it fails
xcopy /d /y /q "%ROOT%third_party\SDL3\lib\x64\SDL3.dll" "%ROOT%build\" >nul || exit /b 1
rem the HD look's own files (the setting hd_graphics) beside the game
xcopy /d /y /q "%ROOT%hd\*.png" "%ROOT%build\hd\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%hd\hd_arms.dat" "%ROOT%build\hd\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%hd\shapes_*.dat" "%ROOT%build\hd\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%hd\*.mp3" "%ROOT%build\hd\" >nul || exit /b 1
rem the port's own sounds
xcopy /d /y /q "%ROOT%sounds\*.*" "%ROOT%build\sounds\" >nul || exit /b 1
rem how the game's maps are laid out
xcopy /d /y /q "%ROOT%levels\*.txt" "%ROOT%build\levels\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%values\*.txt" "%ROOT%build\values\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%animations\*.txt" "%ROOT%build\animations\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%models\*.txt" "%ROOT%build\models\" >nul || exit /b 1
echo === done: %ROOT%build\%GAME%.exe

:launcher
echo === building launcher
if not exist "%ROOT%build\launcher" mkdir "%ROOT%build\launcher"
rem objects of renamed or removed sources would be linked in too
del /q "%ROOT%build\launcher\*.obj" 2>nul
call :sources launcher sdl
cl %CFLAGS% /I"%ROOT%third_party\SDL3\include" /MP /c @"%ROOT%build\sources.rsp" /Fo"%ROOT%build\launcher\\" || exit /b 1
rc /nologo /fo "%ROOT%build\launcher\launcher.res" "%ROOT%launcher\windows\launcher.rc" || exit /b 1
link /nologo /DEBUG /PDBALTPATH:%%_PDB%% /OUT:"%ROOT%build\TeamBuddiesLauncher.exe" /SUBSYSTEM:WINDOWS /MANIFEST:EMBED "%ROOT%build\launcher\*.obj" "%ROOT%build\launcher\launcher.res" "%ROOT%third_party\SDL3\lib\x64\SDL3.lib" user32.lib gdi32.lib || exit /b 1
xcopy /d /y /q "%ROOT%third_party\SDL3\lib\x64\SDL3.dll" "%ROOT%build\" >nul || exit /b 1
echo === done: %ROOT%build\TeamBuddiesLauncher.exe
exit /b 0

:sdl
call :data || exit /b 1
echo === compiling the game (SDL3 platform layer, SDL GPU renderer)
if not exist "%ROOT%build\sdl" mkdir "%ROOT%build\sdl"
del /q "%ROOT%build\sdl\*.obj" 2>nul
call :sources game windows
cl %CFLAGS% /I"%ROOT%third_party\SDL3\include" /MP /c @"%ROOT%build\sources.rsp" /Fo"%ROOT%build\sdl\\" || exit /b 1
rc /nologo /fo "%ROOT%build\game.res" "%ROOT%game\platform\windows\game.rc" || exit /b 1
link /nologo /DEBUG /PDBALTPATH:%%_PDB%% /OUT:"%ROOT%build\TeamBuddiesSDL.exe" /STACK:33554432 /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /MANIFEST:EMBED "%ROOT%build\sdl\*.obj" "%ROOT%build\game.res" "%ROOT%third_party\SDL3\lib\x64\SDL3.lib" user32.lib || exit /b 1
xcopy /d /y /q "%ROOT%third_party\SDL3\lib\x64\SDL3.dll" "%ROOT%build\" >nul || exit /b 1
rem the HD look's own files (the setting hd_graphics) beside the game
xcopy /d /y /q "%ROOT%hd\*.png" "%ROOT%build\hd\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%hd\hd_arms.dat" "%ROOT%build\hd\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%hd\shapes_*.dat" "%ROOT%build\hd\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%hd\*.mp3" "%ROOT%build\hd\" >nul || exit /b 1
rem the port's own sounds
xcopy /d /y /q "%ROOT%sounds\*.*" "%ROOT%build\sounds\" >nul || exit /b 1
rem how the game's maps are laid out
xcopy /d /y /q "%ROOT%levels\*.txt" "%ROOT%build\levels\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%values\*.txt" "%ROOT%build\values\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%animations\*.txt" "%ROOT%build\animations\" >nul || exit /b 1
xcopy /d /y /q "%ROOT%models\*.txt" "%ROOT%build\models\" >nul || exit /b 1
echo === done: %ROOT%build\TeamBuddiesSDL.exe
exit /b 0

rem the voices' files from the disc (converter\), build\game_data\, as the launcher has them made for a player
:data
if not exist "%DISC%" (echo note: no disc image "%DISC%": build\game_data is left as it is & exit /b 0)
echo === making the game's data files from "%DISC%"
if not exist "%ROOT%build\converter" mkdir "%ROOT%build\converter"
cl %CFLAGS% "%ROOT%converter\*.cpp" /Fo"%ROOT%build\converter\\" /Fe"%ROOT%build\convert_disc.exe" || exit /b 1
"%ROOT%build\convert_disc.exe" "%DISC%" "%ROOT%build." || exit /b 1
exit /b 0

rem :sources <game or launcher> <the folders left out: sdl or windows> - writes build\sources.rsp, the sources cl compiles
rem (tools\sources.sh says what the folders called sdl and windows are; launcher\boot holds programs of their own, launcher\phone is for phones)
:sources
del /q "%ROOT%build\sources.rsp" 2>nul
call :add_sources %1 %2
call :add_sources shared %2
exit /b 0
:add_sources
for /r "%ROOT%%1" %%f in (*.cpp) do (
    set "n=%%f"
    set "n=!n:%ROOT%=!"
    if "!n:\%2\=!"=="!n!" if "!n:launcher\boot\=!"=="!n!" if "!n:launcher\phone\=!"=="!n!" echo "%%f">>"%ROOT%build\sources.rsp"
)
exit /b 0

rem the precompiled Direct3D 12 shaders must be made from the HLSL at hand (LF line ends, .gitattributes)
:shaders
for %%s in (gpu present) do (
    set "HS="
    set "DS=none"
    for /f %%h in ('certutil -hashfile "%ROOT%game\renderer\shaders\%%s.hlsl" SHA256 ^| findstr /r /i "^[0-9a-f]*$"') do set "HS=%%h"
    if exist "%ROOT%game\renderer\shaders\shaders_d3d12.inc" for /f "tokens=3" %%h in ('findstr /b /i /c:"#define %%s_D3D12_SHA256 " "%ROOT%game\renderer\shaders\shaders_d3d12.inc"') do set "DS=%%~h"
    if /i not "!DS!"=="!HS!" (
        echo error: game\renderer\shaders\shaders_d3d12.inc is missing or was not made from game\renderer\shaders\%%s.hlsl
        echo        run tools\build_shaders.py ^(it needs fxc.exe from the Windows SDK^), then build again
        exit /b 1
    )
)
exit /b 0
