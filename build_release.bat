@echo off
rem Rebuilds dist\DualSubtitles_*.zip from your installed Skyrim SE.
py -3 "%~dp0tools\make_release.py" %*
pause
