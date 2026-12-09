@echo off
setlocal
cd /d "%~dp0"
if exist "build\rest_server.exe" goto run
if exist "build\Release\rest_server.exe" goto release
if not exist build mkdir build
where cl.exe >nul 2>nul && goto msvc
where g++.exe >nul 2>nul && goto mingw
set "FINDER=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%FINDER%" for /f "usebackq delims=" %%i in (`"%FINDER%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if defined VSPATH if exist "%VSPATH%\Common7\Tools\VsDevCmd.bat" call "%VSPATH%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
where cl.exe >nul 2>nul && goto msvc
where wsl.exe >nul 2>nul || goto missing
wsl.exe --exec sh -c "exit 0" >nul 2>nul || goto missing
echo Open http://127.0.0.1:8080 after the server starts. Stop with Ctrl+C.
wsl.exe --exec sh ./start.sh %*
goto finish
:missing
echo Install Visual Studio Build Tools with Desktop development with C++,
echo or use MinGW-w64 GCC 12+ on PATH, or an installed WSL distribution.
goto failed
:msvc
cl /nologo /std:c++17 /EHsc /utf-8 /bigobj /O2 /D_WIN32_WINNT=0x0A00 /Fobuild\main.obj /Febuild\rest_server.exe main.cpp ws2_32.lib
if errorlevel 1 goto failed
goto run
:mingw
g++ -std=c++17 -O2 -pthread -D_WIN32_WINNT=0x0A00 -Wa,-mbig-obj main.cpp -lws2_32 -o build\rest_server.exe
if errorlevel 1 goto failed
:run
echo Open http://127.0.0.1:8080 in your browser. Stop with Ctrl+C.
"build\rest_server.exe" %*
goto finish
:release
echo Open http://127.0.0.1:8080 in your browser. Stop with Ctrl+C.
"build\Release\rest_server.exe" %*
:finish
if not errorlevel 1 exit /b 0
:failed
pause
exit /b 1
