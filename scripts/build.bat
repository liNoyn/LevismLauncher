@echo off
call "%~dp0env.bat"
cmake --build "%LEVISM_ROOT%\build" -j 10 %*
