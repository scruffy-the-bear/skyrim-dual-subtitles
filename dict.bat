@echo off
rem Builds the free, offline word lists for the Gloss / Word for word styles (see tools\make_dict.py).
setlocal
set "ROOT=%~dp0"
set "PY=%ROOT%deps\pyenv\Scripts\python.exe"
if not exist "%PY%" (
  echo Setting up a private Python environment in deps\pyenv ...
  py -3 -m venv "%ROOT%deps\pyenv" || exit /b 1
)
"%PY%" -m pip install --quiet --disable-pip-version-check numpy ctranslate2 sentencepiece || exit /b 1
"%PY%" -I "%ROOT%tools\make_dict.py" %*
