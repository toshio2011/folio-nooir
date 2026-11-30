@echo off
setlocal
title Folio Nooir 1.6.7 X4 Pro — eink-qemu 0.9.2
powershell.exe -NoProfile -ExecutionPolicy Bypass -STA -File "%~dp0Start-X4Pro-QEMU-Window.ps1"
if errorlevel 1 (echo The X4 Pro native QEMU launcher could not start. See tools\simulator-launchers\README.md.& pause)
