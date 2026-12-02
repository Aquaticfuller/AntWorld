@echo off
setlocal
cd /d "%~dp0.."
set "AW_PY=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%AW_PY%" (
  "%AW_PY%" -B -m tools.open_native_renewal_view %*
) else (
  py -3 -B -m tools.open_native_renewal_view %*
)
if errorlevel 1 pause
