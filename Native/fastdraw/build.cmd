@echo off
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
cd /d "%~dp0"
python -B build.py build || exit /b 1
cl /nologo /std:c++20 /O2 /EHsc /MT /LD /Zi /Ibuild fastdraw.cpp /Fobuild\ /Fdbuild\ /Febuild\Idas3Draw.dll /link /PDBALTPATH:Idas3Draw.pdb /OPT:REF /OPT:ICF d3d11.lib dxguid.lib || exit /b 1
