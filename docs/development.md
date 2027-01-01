# Development guide

**English** | [日本語](development.ja.md) | [Back to the README](../README.md)

## Layout

- `launcher/`: the interface, a modified Prism Launcher (Qt/C++). Our additions are in `launcher/launcher/levi/`.
- `engine/`: LeviLauncher (Go). Our additions are `cmd/levi-engine` and parts of `internal/`.
- `scripts/`: build, test and packaging
- `dist/`: where the build is installed (not in the repository)
- `upstream/`: unmodified sources for comparison (not in the repository; `scripts/translations.py` needs `upstream/PrismLauncher`)
- `.toolchain/`: the build tools (not in the repository)

## How it works

For every action the interface runs `levi-engine.exe <command> --json` and shows the resulting JSON.
Progress arrives on standard error, one JSON object per line. Writing `cancel` to standard input stops the command.

Instances, mods, worlds and accounts are in the same place as those of LeviLauncher (`%LOCALAPPDATA%\LeviLauncher`).
Only groups, icons, notes and play time are kept in `%APPDATA%\LevismLauncher`.

## Building

You need the Visual Studio 2022 Build Tools (C++) and, in `.toolchain`:

- `.toolchain\Qt\6.10.3\msvc2022_64`: Qt 6.10.3, with qtnetworkauth and qtimageformats
- `.toolchain\goroot\go`: Go 1.27.3
- `.toolchain\vcpkg`: [vcpkg](https://github.com/microsoft/vcpkg) at `8e3f3fc6`, after running `bootstrap-vcpkg.bat`
- `.toolchain\xmake`: xmake, only for the first build of `LeviLauncher.dll`

Run `scripts\deps.bat` once for the C++ libraries, then:

```
scripts\build-engine.bat
scripts\configure.bat      (the first time)
scripts\build.bat
scripts\install.bat        (into dist\)
```

`scripts/errs.sh` builds and shows only errors. The tests are `scripts\test.bat`, and `go test ./internal/cli` in `engine`.

The environment variable `LEVISM_ENGINE` names another `levi-engine.exe` to use. To try things without touching your own data, point
`APPDATA` and `LOCALAPPDATA` to other folders and start the launcher with `--dir <folder>`.

### Releasing

Set `Launcher_VERSION_*` in `launcher/CMakeLists.txt`, build, and run
`powershell -ExecutionPolicy Bypass -File scripts\package.ps1`. It writes the zip, with the Visual C++ runtime and the licences, and the installer to `release\`.
The installer (`scripts/installer.nsi`) needs [NSIS](https://nsis.sourceforge.io/) 3.13 unpacked to `.toolchain\nsis-3.13`.

Publish a GitHub release whose tag is the version (such as `0.2.0`) and attach the zip and the installer under their own names. The update check of the launcher looks for the zip, also where the installer was used.

## Translating

The list of languages and most translations are those of Prism Launcher, downloaded when a language is chosen.
Only texts that Prism does not have are here, in `launcher/launcher/levi/lang/<language>.json`, named as in Prism's list (`ja`, `pt_BR`, `zh_TW`).

```
python scripts/translations.py          (finds missing texts and wrong placeholders, rebuilds lang/errors)
python scripts/translations.py it       (adds the missing texts to lang/it.json, empty, to fill in)
```

`lang/errors/` holds the error messages of the engine, made from the translations of LeviLauncher. Do not edit it by hand.

The translations other than Japanese were not checked by native speakers. Corrections are welcome.

## CurseForge

CurseForge is not used at present, and the API key of LeviLauncher was removed. To use it, get a key of your own, have
`engine/internal/curseforge/apikey.go` return it, and set `HasCurseForge` in `launcher/launcher/levi/ui/DownloadDialog.h` to `true`.
