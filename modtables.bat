@echo off
rem Builds translation tables for English-only mods in your load order (see tools\make_mod_tables.py).
rem Usage: modtables.bat                      (every enabled plugin that isn't localized)
rem        modtables.bat "some mod.esp" ...    (just these)
setlocal
set "ROOT=%~dp0"
set "PY=%ROOT%deps\pyenv\Scripts\python.exe"
if not exist "%PY%" (
  echo Setting up a private Python environment in deps\pyenv ...
  py -3 -m venv "%ROOT%deps\pyenv" || exit /b 1
)
"%PY%" -m pip install --quiet --disable-pip-version-check numpy ctranslate2 sentencepiece || exit /b 1
"%PY%" -I "%ROOT%tools\make_mod_tables.py" %*
