@echo off
rem Double-click: opens the Lab 3 window with one button per task.
start "" powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0lab3-buttons.ps1"
