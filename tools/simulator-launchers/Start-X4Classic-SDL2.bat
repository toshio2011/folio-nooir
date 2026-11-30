@echo off
setlocal
title Folio Nooir 1.6.7 X4 Classic — SDL2 native UI simulator
wsl.exe -d Ubuntu --exec bash /mnt/d/fatiha/side/_worktrees/nooir-hardware-foundation-feasibility-20261127/tools/simulator-launchers/run-sdl2.sh classic
if errorlevel 1 (echo The X4 Classic SDL2 simulator did not start. Check the WSLg and build log paths in tools\simulator-launchers\README.md.& pause)
