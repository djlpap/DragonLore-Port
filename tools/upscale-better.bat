@echo off
rem The larger model, much slower without a graphics card: see upscale.py
call "%~dp0upscale.bat" --better %*
