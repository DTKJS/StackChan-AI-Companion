@echo off
setlocal
set "py=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%py%" (
  "%py%" -I -B "%~dp0status.py"
  exit /b 0
)
where py.exe >nul 2>nul
if %errorlevel%==0 (
  py.exe -3 -I -B "%~dp0status.py"
  exit /b 0
)
python.exe -I -B "%~dp0status.py"
exit /b 0
