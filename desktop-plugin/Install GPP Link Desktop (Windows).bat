@echo off
rem GPP Link desktop plugin by BeatsbyLonza: puts the VST3 in Windows' shared VST3 folder.
setlocal
net session >nul 2>&1
if not "%errorlevel%"=="0" (
  echo Asking Windows for permission to install into Program Files...
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
set "DEST=%CommonProgramFiles%\VST3"
if not exist "%DEST%" mkdir "%DEST%"
if exist "%DEST%\GPP-Link.vst3" rmdir /s /q "%DEST%\GPP-Link.vst3"
xcopy /e /i /y /q "%~dp0GPP-Link.vst3" "%DEST%\GPP-Link.vst3" >nul
if exist "%DEST%\GPP-Link.vst3" (
  echo.
  echo   GPP Link is installed in %DEST%
  echo   Restart your DAW or rescan plugins. It shows up under BeatsbyLonza.
  echo   Keep the GPP Link hub running on this computer.
) else (
  echo.
  echo   Could not copy the plugin. Copy the GPP-Link.vst3 folder into %DEST% yourself.
)
echo.
pause
