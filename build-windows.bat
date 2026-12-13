@echo off
setlocal

REM Ensure Visual Studio environment is initialized if clang/link is not in PATH.
REM Update "VC_PATH" to your Visual Studio installation
REM or run the script through "x64 Native Tools Command Prompt for VS"
REM set "VC_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC"

where /q clang
if ERRORLEVEL 1 (
    if defined VC_PATH (
        call "%VC_PATH%\Auxiliary\Build\vcvarsall.bat" x64
    )
)

set "MAKE_CMD=make"
where /q make
if ERRORLEVEL 1 (
    where /q mingw32-make
    if ERRORLEVEL 1 (
        echo Error: GNU Make ^(make or mingw32-make^) is not installed or not in PATH.
        echo Please install GNU Make ^(e.g., 'winget install GnuWin32.Make', MSYS2, or MinGW^) and try again.
        exit /b 1
    )
    set "MAKE_CMD=mingw32-make"
)

set "SRC_ROOT=%~dp0"
pushd "%SRC_ROOT%"

echo Building CG Skeleton (Windows)
%MAKE_CMD% PLATFORM=windows %*
set "EXIT_CODE=%ERRORLEVEL%"

popd
exit /b %EXIT_CODE%
