@echo off
setlocal
for /f "usebackq tokens=*" %%v in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%v"
if not defined VS exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build mkdir build
pushd build
set "CL=/std:c++20 /EHsc /W4 /O2 /MT /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /D_WIN32_WINNT=0x0A00 /permissive- /guard:cf /nologo /I../src"
set "LINK=/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /Brepro /nologo"
if "%1"=="raster" (
 rc /nologo /I ..\art /I ..\src /fo raster.res ..\src\app.rc || exit /b 1
 cl /WX ..\tests\raster.cpp raster.res user32.lib gdi32.lib gdiplus.lib d2d1.lib windowscodecs.lib ole32.lib uuid.lib /Fe:raster.exe /link /manifest:no
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="followup" (
 cl /WX ..\tests\followup.cpp user32.lib uuid.lib /Fe:followup.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="cache" (
 cl ..\tests\cache.cpp ..\src\friends.cpp gdiplus.lib gdi32.lib ole32.lib user32.lib windowscodecs.lib uuid.lib /Fe:cache.exe
 if errorlevel 1 exit /b 1
 cache.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="mac-core" (
 cl /I../tests ..\macos\SharedTests.cpp /Fe:mac-core.exe
 if errorlevel 1 exit /b 1
 mac-core.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="export" (
 cl ..\tools\export.cpp ..\src\friends.cpp gdiplus.lib user32.lib gdi32.lib ole32.lib /Fe:export.exe
 if errorlevel 1 exit /b 1
 export.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="codec" (
 cl ..\tools\codec.cpp windowscodecs.lib ole32.lib cabinet.lib uuid.lib || exit /b 1
 codec.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="compare" (
 cl ..\tools\compare.cpp gdi32.lib user32.lib gdiplus.lib
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="art" (
 cl ..\art\paint.cpp gdi32.lib user32.lib gdiplus.lib ole32.lib || exit /b 1
 paint.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="analyze" (
 cl /analyze:only /analyze:external- /external:W0 /external:anglebrackets /c ..\src\app.cpp
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="inspect" (
 dumpbin /dependents TinyPaws.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="probe" (
 cl ..\tests\probe.cpp advapi32.lib gdi32.lib user32.lib shell32.lib gdiplus.lib ole32.lib
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="scenarios" (
 cl ..\tests\scenarios.cpp user32.lib oleaut32.lib ole32.lib uuid.lib shell32.lib
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="start-check" (
 cl ..\tests\start.cpp user32.lib
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="signal" (
 cl ..\tests\signal.cpp user32.lib uuid.lib
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="display" (
 cl ..\tests\display.cpp user32.lib uuid.lib
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="ownership" (
 rc /nologo /I ..\art /I ..\src /fo ownership.res ..\src\app.rc || exit /b 1
 cl /WX ..\tests\ownership.cpp ..\src\friends.cpp ownership.res user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib windowscodecs.lib dwmapi.lib comctl32.lib msimg32.lib advapi32.lib uuid.lib /link /manifest:no
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="preview" (
 rc /nologo /I ..\art /I ..\src /fo preview.res ..\src\app.rc || exit /b 1
 cl ..\tests\preview.cpp ..\src\friends.cpp preview.res user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib windowscodecs.lib dwmapi.lib comctl32.lib msimg32.lib advapi32.lib uuid.lib /link /manifest:no
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="lab" (
 rc /nologo /I ..\art /I ..\src /fo lab.res ..\src\app.rc || exit /b 1
 cl ..\tests\lab.cpp lab.res gdi32.lib user32.lib windowscodecs.lib ole32.lib uuid.lib /link /manifest:no
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="atlas" (
 rc /nologo /I ..\art /I ..\src /fo review.res ..\src\app.rc || exit /b 1
 cl ..\tests\atlas.cpp ..\src\friends.cpp gdiplus.lib review.res gdi32.lib user32.lib windowscodecs.lib ole32.lib uuid.lib /link /manifest:no || exit /b 1
 if "%~2"=="" (
  atlas.exe "TinyPaws.exe"
 ) else (
  atlas.exe "%~2"
 )
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="test" (
 cl ..\tests\tests.cpp user32.lib shell32.lib || exit /b 1
 tests.exe
 if errorlevel 1 exit /b 1
 exit /b 0
)
rc /nologo /I ..\art /I ..\src /fo TinyPaws.res ..\src\app.rc || exit /b 1
cl ..\src\app.cpp ..\src\friends.cpp TinyPaws.res gdiplus.lib delayimp.lib user32.lib gdi32.lib shell32.lib ole32.lib windowscodecs.lib wtsapi32.lib dwmapi.lib comctl32.lib msimg32.lib advapi32.lib uuid.lib /Fe:TinyPaws.exe /link /delayload:gdiplus.dll /subsystem:windows /manifest:no
if errorlevel 1 exit /b 1
exit /b 0




