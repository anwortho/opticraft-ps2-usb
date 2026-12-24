@echo off
rem OptiCraft Heritage - Constructor de assets.pak (GUI clasica).
rem Doble clic para abrir la ventana; por consola:
rem   py -3 build_assets_gui.py --cli --out .\salida
py -3 "%~dp0build_assets_gui.py" --gui %*
if errorlevel 1 pause
