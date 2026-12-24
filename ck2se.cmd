@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Bootstrap shim for the ck2se CLI (tools\Ck2se\Build). Builds the tool once
rem when the executable is missing, and rebuilds when the tool reports that its
rem sources are newer (exit code 42), then runs it and forwards the exit code.
rem Pass --rebuild-tool or set CK2SE_REBUILD_TOOL=1 to force a rebuild.

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "TOOLPROJ=%ROOT%\tools\Ck2se\Build\Ck2se.Build.csproj"
set "TOOLEXE=%ROOT%\tools\Ck2se\Build\bin\Release\net10.0\ck2se.exe"

set "REBUILD="
set "SHIFTED="
set "FORWARD="
if /i "%CK2SE_REBUILD_TOOL%"=="1" set "REBUILD=1"
if /i not "%~1"=="--rebuild-tool" goto args_ready
set "REBUILD=1"
set "SHIFTED=1"
shift
:collect_args
if "%~1"=="" goto args_ready
set "FORWARD=!FORWARD! "%~1""
shift
goto collect_args

:args_ready
set "DOTNET="
if defined CK2SE_DOTNET if exist "%CK2SE_DOTNET%" set "DOTNET=%CK2SE_DOTNET%"
if not defined DOTNET for %%D in (dotnet.exe) do set "DOTNET=%%~$PATH:D"
if not defined DOTNET if defined DOTNET_ROOT if exist "%DOTNET_ROOT%\dotnet.exe" set "DOTNET=%DOTNET_ROOT%\dotnet.exe"
if not defined DOTNET if exist "%ProgramFiles%\dotnet\dotnet.exe" set "DOTNET=%ProgramFiles%\dotnet\dotnet.exe"
if defined DOTNET goto have_dotnet
>&2 echo [ck2se] The .NET SDK was not found: 'dotnet' is not on PATH and there is no dotnet.exe under DOTNET_ROOT or ProgramFiles\dotnet.
>&2 echo [ck2se] Install the .NET 10 SDK [10.0.100 or newer; global.json pins 10.0.100 with rollForward latestFeature]: https://dotnet.microsoft.com/download/dotnet/10.0
exit /b 1
:have_dotnet

if not exist "%TOOLEXE%" set "REBUILD=1"
if defined REBUILD goto build_tool
goto run_tool

:build_tool
call :build
if errorlevel 1 exit /b 1

:run_tool
set "CK2SE_SHIM=1"
if defined SHIFTED goto run_forward
"%TOOLEXE%" %*
set "CODE=%ERRORLEVEL%"
if "%CODE%"=="42" goto stale_rebuild
exit /b %CODE%

:run_forward
"%TOOLEXE%" %FORWARD%
set "CODE=%ERRORLEVEL%"
if "%CODE%"=="42" goto stale_rebuild_forward
exit /b %CODE%

:stale_rebuild
call :build
if errorlevel 1 exit /b 1
"%TOOLEXE%" %*
exit /b %ERRORLEVEL%

:stale_rebuild_forward
call :build
if errorlevel 1 exit /b 1
"%TOOLEXE%" %FORWARD%
exit /b %ERRORLEVEL%

:build
if not exist "%TOOLPROJ%" goto missing_project
"%DOTNET%" build "%TOOLPROJ%" -c Release --nologo -v q
if errorlevel 1 goto build_failed
if not exist "%TOOLEXE%" goto build_missing_exe
exit /b 0

:missing_project
>&2 echo [ck2se] tool project not found: "%TOOLPROJ%"
exit /b 1

:build_failed
>&2 echo [ck2se] failed to build the ck2se tool; see the dotnet output above.
exit /b 1

:build_missing_exe
>&2 echo [ck2se] the ck2se tool build finished but "%TOOLEXE%" is missing.
exit /b 1
