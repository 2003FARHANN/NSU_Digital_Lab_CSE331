@echo off
REM NSU LabMate dashboard - demo mode (no hardware needed)
cd /d "%~dp0"
python -m pip install -q -r requirements.txt
start "" http://127.0.0.1:5000
python app.py --demo
pause
