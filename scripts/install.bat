@echo off
rem Puts a runnable copy in dist\, or in the folder given
call "%~dp0env.bat"
set "LEVISM_TO=%LEVISM_ROOT%\dist"
if not "%~1"=="" set "LEVISM_TO=%~1"
cmake --install "%LEVISM_ROOT%\build" --prefix "%LEVISM_TO%" || exit /b 1
cmake --install "%LEVISM_ROOT%\build" --prefix "%LEVISM_TO%" --component bundle
