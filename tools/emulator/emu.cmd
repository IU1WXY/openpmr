@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Double-click, or drop a firmware .elf on this file. / Doppio clic, oppure trascina qui sopra un .elf.
title PMR-171 emulator
python "%~dp0emu.py" %1
pause
