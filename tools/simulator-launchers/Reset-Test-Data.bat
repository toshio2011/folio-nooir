@echo off
setlocal
title Folio Nooir — Reset local simulator test data
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Reset-Test-Data.ps1"
echo.
pause
