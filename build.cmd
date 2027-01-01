@echo off
rem Copyright (C) 2026 iceman50
rem The menu that builds NoxDC++ (build.py), for a double click or a command: build, build check, build test ...
setlocal
set "nox_python="
for %%p in (py.exe python.exe) do if not defined nox_python if not "%%~$PATH:p"=="" set "nox_python=%%~$PATH:p"
if not defined nox_python (
    echo Python 3 is needed: https://www.python.org/downloads/ or: winget install Python.Python.3.14
    if "%~1"=="" pause
    exit /b 1
)
"%nox_python%" -B "%~dp0build.py" %*
