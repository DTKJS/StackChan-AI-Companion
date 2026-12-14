@echo off
setlocal
set "py=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%py%" (
  "%py%" -I -B "%~dp0status.py"
) else (
  py.exe -3 -I -B "%~dp0status.py"
)
