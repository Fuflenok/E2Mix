@echo off
cd /d "%~dp0"
if not defined VCToolsInstallDir call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cl /nologo /EHsc /std:c++20 /utf-8 /O2 /MT %* setupapi.lib hid.lib user32.lib gdi32.lib comdlg32.lib
