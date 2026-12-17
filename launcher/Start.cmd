@echo off
cd /d "%~dp0" || exit /b 1
"app\python\python.exe" -I import_inputs.py || exit /b 1
"RunAndGun2_Recomp.exe"
