@echo off
rem Double-click, beside DRAGON1 and DRAGON2 (or with the CD in its drive): see upscale.py
cd /d "%~dp0"
where py >nul 2>nul || (echo Python is needed: install it from https://www.python.org/downloads/ and start this again. & pause & exit /b 1)
py -m pip install --quiet --disable-pip-version-check numpy pillow ncnn || (echo The parts needed could not be installed. & pause & exit /b 1)
py upscale.py %*
pause
