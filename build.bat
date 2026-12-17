@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>&1
if not errorlevel 1 goto msvc
where gcc.exe >nul 2>&1
if errorlevel 1 (
    echo Run in an x64 Native Tools Command Prompt for VS 2022 or a MinGW-w64 shell.
    exit /b 1
)
windres.exe -O coff app.rc app.res.o || exit /b 1
gcc.exe -std=c11 -Os -Wall -Wextra -finput-charset=UTF-8 -municode -mwindows -s -Wl,--no-insert-timestamp,--nxcompat,--dynamicbase,--high-entropy-va monitor.c app.res.o -o MiniTask.exe -lgdi32 -luser32 || exit /b 1
goto done
:msvc
rc.exe /nologo /fo app-msvc.res app.rc || exit /b 1
cl.exe /nologo /std:c11 /utf-8 /O1 /W4 /MT monitor.c app-msvc.res /link /OUT:MiniTask.exe /SUBSYSTEM:WINDOWS /MANIFEST:NO /DYNAMICBASE /NXCOMPAT user32.lib gdi32.lib || exit /b 1
:done
echo Built MiniTask.exe
