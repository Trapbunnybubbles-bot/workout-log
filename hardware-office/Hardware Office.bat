@echo off
rem Double-click on Windows to open Hardware Office.
cd /d "%~dp0"
where py >nul 2>nul && (py -3 hardware_office.py) || (python hardware_office.py)
if errorlevel 1 pause
