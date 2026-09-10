@echo off
setlocal EnableExtensions

rem Scotty3D Windows build bootstrap.
rem The Visual Studio toolchain is on E:, and the standalone SDK is on E:.
if not defined SCOTTY3D_VSROOT set "SCOTTY3D_VSROOT=E:\Visual Studio\BuildTools"
if not defined SCOTTY3D_SDKROOT set "SCOTTY3D_SDKROOT=E:\SDKs\WindowsSDK\10.0.26100.9169"
if not defined SCOTTY3D_SDKVER set "SCOTTY3D_SDKVER=10.0.26100.0"

set "SCOTTY3D_VCVARS=%SCOTTY3D_VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
set "SCOTTY3D_SDKINCLUDE=%SCOTTY3D_SDKROOT%\base\c\Include\%SCOTTY3D_SDKVER%"
set "SCOTTY3D_SDKLIB=%SCOTTY3D_SDKROOT%\x64\c"
set "SCOTTY3D_SDKBIN=%SCOTTY3D_SDKROOT%\base\c\bin\%SCOTTY3D_SDKVER%\x64"

if not exist "%SCOTTY3D_VCVARS%" (
    echo ERROR: Visual Studio x64 environment script not found:
    echo        %SCOTTY3D_VCVARS%
    exit /b 1
)
if not exist "%SCOTTY3D_SDKINCLUDE%\ucrt\crtdbg.h" (
    echo ERROR: Windows SDK headers not found:
    echo        %SCOTTY3D_SDKINCLUDE%
    exit /b 1
)
if not exist "%SCOTTY3D_SDKLIB%\um\x64\OpenGL32.Lib" (
    echo ERROR: Windows SDK x64 libraries not found:
    echo        %SCOTTY3D_SDKLIB%\um\x64
    exit /b 1
)

call "%SCOTTY3D_VCVARS%" >nul 2>&1
if errorlevel 1 (
    echo ERROR: Could not initialize the Visual Studio x64 environment.
    exit /b 1
)

rem Override the incomplete system SDK with the copy stored on E:.
set "WindowsSdkDir=%SCOTTY3D_SDKROOT%\base\c\"
set "WindowsSDKVersion=%SCOTTY3D_SDKVER%\"
set "WindowsSdkVerBinPath=%SCOTTY3D_SDKROOT%\base\c\bin\%SCOTTY3D_SDKVER%"
set "INCLUDE=%SCOTTY3D_SDKINCLUDE%\ucrt;%SCOTTY3D_SDKINCLUDE%\shared;%SCOTTY3D_SDKINCLUDE%\um;%INCLUDE%"
set "LIB=%SCOTTY3D_SDKLIB%\ucrt\x64;%SCOTTY3D_SDKLIB%\um\x64;%LIB%"
set "LIBPATH=%SCOTTY3D_SDKLIB%\um\x64;%SCOTTY3D_SDKLIB%\ucrt\x64;%LIBPATH%"
set "PATH=%SCOTTY3D_SDKBIN%;%PATH%"

rem Compatibility flags for this course code with current MSVC on a GBK locale.
set "CL=/utf-8 /permissive- /wd4244 /wd4834 %CL%"

where node >nul 2>&1
if errorlevel 1 (
    echo ERROR: Node.js was not found on PATH.
    exit /b 1
)
where cl >nul 2>&1
if errorlevel 1 (
    echo ERROR: MSVC cl.exe was not found after loading the x64 environment.
    exit /b 1
)

node Maekfile.js %*
exit /b %errorlevel%
