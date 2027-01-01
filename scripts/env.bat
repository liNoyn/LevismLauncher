@echo off
rem Build environment: MSVC + the tools in .toolchain (nothing is installed system-wide).
set "LEVISM_ROOT=%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
set "VCPKG_ROOT=%LEVISM_ROOT%\.toolchain\vcpkg"
set "PATH=%LEVISM_ROOT%\.toolchain\Qt\6.10.3\msvc2022_64\bin;%LEVISM_ROOT%\.toolchain\goroot\go\bin;%PATH%"
set "GOPATH=%LEVISM_ROOT%\.toolchain\gopath"
set "GOCACHE=%LEVISM_ROOT%\.toolchain\gocache"
set "GOTOOLCHAIN=local"
set "CGO_ENABLED=0"
