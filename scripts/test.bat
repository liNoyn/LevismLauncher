@echo off
call "%~dp0env.bat"
cd /d "%LEVISM_ROOT%\build"
ctest -j8 %*
