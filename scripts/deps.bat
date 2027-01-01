@echo off
rem Builds the libraries of launcher\vcpkg.json into .toolchain\vcpkg_installed
call "%~dp0env.bat"
"%VCPKG_ROOT%\vcpkg.exe" install --triplet x64-windows-static-md --host-triplet x64-windows-static-md ^
 --x-manifest-root="%LEVISM_ROOT%\launcher" --x-install-root="%LEVISM_ROOT%\.toolchain\vcpkg_installed" ^
 --downloads-root="%LEVISM_ROOT%\.toolchain\vcpkg-dl" --x-buildtrees-root="%LEVISM_ROOT%\.toolchain\bt" --disable-metrics
