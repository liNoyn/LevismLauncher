@echo off
call "%~dp0env.bat"
cmake -S "%LEVISM_ROOT%\launcher" -B "%LEVISM_ROOT%\build" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
 -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
 -DVCPKG_TARGET_TRIPLET=x64-windows-static-md -DVCPKG_HOST_TRIPLET=x64-windows-static-md ^
 -DVCPKG_MANIFEST_INSTALL=OFF -DVCPKG_INSTALLED_DIR="%LEVISM_ROOT%\.toolchain\vcpkg_installed" ^
 -DCMAKE_PREFIX_PATH="%LEVISM_ROOT%\.toolchain\Qt\6.10.3\msvc2022_64" ^
 -DCMAKE_INSTALL_PREFIX="%LEVISM_ROOT%\dist" -DENABLE_LTO=OFF -DLauncher_RELEASE=ON -DLauncher_BUILD_PLATFORM=Windows-x64 -DLauncher_BUILD_ARTIFACT=Windows-x64 -DLauncher_ENABLE_JAVA_DOWNLOADER=OFF %*
