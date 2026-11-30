@echo off
setlocal
title Folio Nooir 1.6.7 - local simulator menu
set "HERE=%~dp0"
set "DATA=D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator"
:menu
cls
echo Folio Nooir 1.6.7 - Local Simulator
 echo.
echo 1  X4 Pro - 1.6.7 S3 firmware in eink-qemu 0.9.2 (emulator-only image)
echo 2  X4 Pro - 1.6.7 SDL2 native UI simulator (source build)
echo 3  X4 Classic - 1.6.7 SDL2 native UI simulator (source build)
echo 4  Add optional 400-book library fixture
echo 5  Reset simulator test data (keeps dated backups)
echo 6  Open virtual SD cards and personal book folders
echo Q  Quit
choice /c 123456Q /n /m "Select: "
if errorlevel 7 goto done
if errorlevel 6 goto open
if errorlevel 5 goto reset
if errorlevel 4 goto large
if errorlevel 3 goto classic
if errorlevel 2 goto pro_sdl
if errorlevel 1 goto pro_qemu
:pro_qemu
call "%HERE%Start-X4Pro-QEMU.bat"
goto menu
:pro_sdl
call "%HERE%Start-X4Pro-SDL2.bat"
goto menu
:classic
call "%HERE%Start-X4Classic-SDL2.bat"
goto menu
:large
call "%HERE%Install-Large-Library.bat"
goto menu
:reset
call "%HERE%Reset-Test-Data.bat"
goto menu
:open
start "" "%DATA%\virtual-sd"
start "" "%DATA%\qemu-personal-books"
goto menu
:done
exit /b 0
