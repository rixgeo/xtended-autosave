@echo off
setlocal EnableDelayedExpansion

:: --- Direct MSVC x86 toolchain setup ---
set "VCTools=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231"
set "CL_EXE=%VCTools%\bin\Hostx86\x86\cl.exe"
if not exist "%CL_EXE%" (
    echo ERROR: cl.exe not found at %CL_EXE%
    exit /b 1
)

set "INCLUDE=%VCTools%\include;%VCTools%\ATLMFC\include;%VCTools%\Auxiliary\VS\include;C:\Program Files (x86)\Windows Kits\10\include\10.0.28000.0\ucrt;C:\Program Files (x86)\Windows Kits\10\include\10.0.28000.0\um;C:\Program Files (x86)\Windows Kits\10\include\10.0.28000.0\shared;C:\Program Files (x86)\Windows Kits\10\include\10.0.28000.0\winrt;C:\Program Files (x86)\Windows Kits\10\include\10.0.28000.0\cppwinrt;C:\Program Files (x86)\Windows Kits\NETFXSDK\4.8.1\include\um"
set "LIB=%VCTools%\ATLMFC\lib\x86;%VCTools%\lib\x86;C:\Program Files (x86)\Windows Kits\NETFXSDK\4.8.1\lib\um\x86;C:\Program Files (x86)\Windows Kits\10\lib\10.0.28000.0\ucrt\x86;C:\Program Files (x86)\Windows Kits\10\lib\10.0.28000.0\um\x86"

set "PLUGIN_SDK_DIR=C:\plugin-sdk"
set "SRC=%~dp0src\main.cpp"
if not exist "%SRC%" (
    echo ERROR: source not found at %SRC%
    exit /b 1
)
if not exist "%PLUGIN_SDK_DIR%\plugin_sa\game_sa\CTheScripts.h" (
    echo ERROR: plugin-sdk not found at %PLUGIN_SDK_DIR%
    exit /b 1
)

set "OUTDIR=%~dp0out\Release"
if not exist "%OUTDIR%" mkdir "%OUTDIR%"

set "WORK=%TEMP%\XtendedAutosave_build"
if not exist "%WORK%" mkdir "%WORK%"

echo Building XtendedAutosave (Win32 x86 Release)...

set "RSP=%WORK%\cl.rsp"
(
    echo /nologo /MT /O2 /Ob2 /Gy /Gm- /EHsc /GS- /GR- /sdl- /std:c++latest
    echo /D "GTASA" /D "PLUGIN_SGV_10US" /D "RW" /D "_CRT_NON_CONFORMING_SWPRINTFS"
    echo /D "_CRT_SECURE_NO_WARNINGS" /D "WIN32" /D "_WIN32" /D "_USRDLL"
    echo /W3 /WX-
    echo /I "%VCTools%\include"
    echo /I "%PLUGIN_SDK_DIR%\plugin_sa"
    echo /I "%PLUGIN_SDK_DIR%\plugin_sa\game_sa"
    echo /I "%PLUGIN_SDK_DIR%\plugin_sa\game_sa\enums"
    echo /I "%PLUGIN_SDK_DIR%\plugin_sa\game_sa\rw"
    echo /I "%PLUGIN_SDK_DIR%\shared"
    echo /I "%PLUGIN_SDK_DIR%\shared\game"
    echo /Fe"%WORK%\XtendedAutosave.dll" /Fo"%WORK%\main.obj"
    echo "%SRC%"
    echo /link /DLL /NOLOGO /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /LIBPATH:"%PLUGIN_SDK_DIR%\output\lib"
    echo Plugin.lib user32.lib kernel32.lib advapi32.lib
) > "%RSP%"

type "%RSP%"

"%CL_EXE%" @%RSP%
set "CL_EXIT=%ERRORLEVEL%"
echo CL_EXIT=%CL_EXIT%
if not "%CL_EXIT%"=="0" (
    echo ERROR: Compilation/link failed - exit %CL_EXIT%.
    exit /b 1
)

if exist "%OUTDIR%\XtendedAutosave.asi" del /f /q "%OUTDIR%\XtendedAutosave.asi"
copy /Y "%WORK%\XtendedAutosave.dll" "%OUTDIR%\XtendedAutosave.asi" >nul

if exist "%OUTDIR%\XtendedAutosave.asi" (
    echo Build complete.
    echo Staged output: %OUTDIR%\XtendedAutosave.asi
    exit /b 0
) else (
    echo ERROR: Expected output %OUTDIR%\XtendedAutosave.asi was not produced.
    exit /b 1
)
