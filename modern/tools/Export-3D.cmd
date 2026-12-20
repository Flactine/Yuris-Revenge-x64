@echo off
setlocal
set "PY=python"
if exist "%~dp0..\Depth-Anything-V2\.venv\Scripts\python.exe" set "PY=%~dp0..\Depth-Anything-V2\.venv\Scripts\python.exe"
if defined YR_DEPTH_PYTHON set "PY=%YR_DEPTH_PYTHON%"
"%PY%" -B "%~dp0export_model_depth.py" --auto-merge -o "%~dp03D\YRDepth.bin" %*
if errorlevel 1 (
  if not defined YR_DEPTH_NO_PAUSE pause
  exit /b 1
)
exit /b 0
