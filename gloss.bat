@echo off
rem Builds the word-by-word dictionaries with Claude. See tools\make_gloss.py for the steps.
rem Only "pilot --yes" and "submit --yes" send paid requests.
setlocal
set "ROOT=%~dp0"
set "PY=%ROOT%deps\pyenv\Scripts\python.exe"
if not exist "%PY%" (
  echo Setting up a private Python environment in deps\pyenv ...
  py -3 -m venv "%ROOT%deps\pyenv" || exit /b 1
  "%PY%" -m pip install --quiet --disable-pip-version-check anthropic || exit /b 1
)
"%PY%" -I "%ROOT%tools\make_gloss.py" %*
