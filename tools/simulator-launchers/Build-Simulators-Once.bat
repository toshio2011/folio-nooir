@echo off
setlocal
title Folio Nooir — Build the Pro and Classic SDL2 simulators once
wsl.exe -d Ubuntu --exec bash /mnt/d/fatiha/side/_worktrees/nooir-hardware-foundation-feasibility-20261127/tools/simulator-launchers/build-simulators-wsl.sh
if errorlevel 1 (echo A simulator build failed. Read D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\logs.& pause)
