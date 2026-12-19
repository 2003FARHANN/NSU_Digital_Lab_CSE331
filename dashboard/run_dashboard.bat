@echo off
REM NSU LabMate dashboard - Windows launcher
REM Double-click, type the COM port of the FT232 adapter (Device Manager > Ports), press Enter.
cd /d "%~dp0"
python -m pip install -q -r requirements.txt
set /p PORT="COM port of the locker [COM13]: "
if "%PORT%"=="" set PORT=COM13
start "" http://127.0.0.1:5000
python app.py --port %PORT%
pause
