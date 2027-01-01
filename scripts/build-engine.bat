@echo off
rem The native loader DLL that the engine embeds (needs xmake) is built only when missing.
call "%~dp0env.bat"
set "XMAKE_GLOBALDIR=%LEVISM_ROOT%\.toolchain\xmake-global"
if not exist "%LEVISM_ROOT%\engine\internal\leviloader\LeviLauncher.dll" (
  pushd "%LEVISM_ROOT%\engine\native\levilauncher"
  "%LEVISM_ROOT%\.toolchain\xmake\xmake\xmake.exe" f -p windows -a x64 -m release --toolchain=msvc --deploy=y -y || exit /b 1
  "%LEVISM_ROOT%\.toolchain\xmake\xmake\xmake.exe" build LeviLauncher || exit /b 1
  popd
)
cd /d "%LEVISM_ROOT%\engine"
go build -tags production -trimpath -buildvcs=false -ldflags "-s -w" -o "%LEVISM_ROOT%\build-engine\levi-engine.exe" ./cmd/levi-engine
