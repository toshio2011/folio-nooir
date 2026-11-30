@echo off
setlocal
title Folio Nooir — Add 400-book optional library fixture
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-Large-Library.ps1"
echo.
pause
