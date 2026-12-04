@echo off
rem Build cod2rad.exe. Usage: build.bat <Vc7-folder> <import-library-folder>
rem Example: build.bat "C:\Program Files\Microsoft Visual Studio .NET 2003\Vc7" C:\sdk\link_sdk
if "%~2"=="" (
  echo usage: build.bat ^<Vc7-folder^> ^<import-library-folder^>
  exit /b 2
)
python -I "%~dp0build.py" --vc7 "%~1" --link-sdk "%~2" --strict-sources --identical
