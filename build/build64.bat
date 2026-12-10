@echo off
rem Build cod2rad64.exe. Usage: build64.bat <Visual-Studio-2005-Beta-2-folder>
rem The folder holds the VC and Common7 folders described in build\README.md, e.g. build64.bat C:\tools\vs2005_beta2
if "%~1"=="" (
  echo usage: build64.bat ^<Visual-Studio-2005-Beta-2-folder^>
  exit /b 2
)
python -I "%~dp0build64.py" --vs8 "%~1" --strict-sources --identical
