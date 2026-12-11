@echo off
setlocal
set "NAME=InvisibleCharacterCleaner"
set "SRC=%~dp0"

if not exist "%SRC%x64\%NAME%.dll" goto :notextracted
if not exist "%SRC%x86\%NAME%.dll" goto :notextracted

rem Copying into Program Files needs administrator rights.
net session >nul 2>&1
if not errorlevel 1 goto :elevated
echo Requesting administrator rights...
powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b

:elevated
rem ProgramW6432 only exists on 64-bit Windows.
set "PF64=%ProgramW6432%"
set "PF32=%ProgramFiles(x86)%"
if not defined PF64 set "PF32=%ProgramFiles%"

set FOUND=0
if defined PF64 if exist "%PF64%\Notepad++\notepad++.exe" call :install "%PF64%\Notepad++" x64
if defined PF32 if exist "%PF32%\Notepad++\notepad++.exe" call :install "%PF32%\Notepad++" x86
if "%FOUND%"=="0" echo Notepad++ was not found in Program Files. See README.md for manual steps.
echo.
pause
exit /b

:install
set FOUND=1
if not exist "%~1\plugins\%NAME%" mkdir "%~1\plugins\%NAME%"
copy /y "%SRC%%~2\%NAME%.dll" "%~1\plugins\%NAME%\" >nul
if errorlevel 1 goto :failed
echo Installed the %~2 build to "%~1\plugins\%NAME%"
exit /b

:failed
echo FAILED to copy the %~2 build to "%~1\plugins\%NAME%"
echo Close Notepad++ and run install.bat again.
exit /b

:notextracted
echo The x64 and x86 folders were not found next to install.bat.
echo Extract the whole zip first, then run install.bat from the extracted folder.
echo.
pause
exit /b
