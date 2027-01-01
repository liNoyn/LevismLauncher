# Levism Launcher

[日本語](README.ja.md)

A launcher for Minecraft Bedrock Edition on Windows with the interface of Prism Launcher, running on the engine of LeviLauncher.
It is not an official version of either, and not affiliated with Mojang or Microsoft.

## What it does

- Keeps several Minecraft versions and mod setups apart, each as an instance
- Installs [LeviLamina](https://github.com/LiteLDev/LeviLamina) and its mods from the catalogue; updates them, locks them, turns them on and off
- Manages resource, behavior and skin packs, worlds, servers and screenshots
- Makes backups, brings mods back to how they were before a change, and exports and imports modpacks (`.mcmodpack`)
- Has the themes, groups and languages of Prism Launcher

Java Edition is not supported.

## Using it

1. Download `LevismLauncher-<version>-windows-x64.zip` from [Releases](https://github.com/liNoyn/LevismLauncher/releases) and unpack it where you like.
2. Start `levismlauncher.exe`. It is not signed, so Windows may show a warning the first time.
3. To download Minecraft, sign in with a Microsoft account that owns it.

The launcher looks for a new version once a day and tells you about it. You can also check with Update in the toolbar, and turn the automatic check off in the settings.

Please report problems under [Issues](https://github.com/liNoyn/LevismLauncher/issues). Check logs for personal information before you post them.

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
`powershell -ExecutionPolicy Bypass -File scripts\package.ps1`. It writes the zip, with the Visual C++ runtime and the licences, to `release\`.

Publish a GitHub release whose tag is the version (such as `0.2.0`) and attach the zip under its own name. The update check of the launcher looks for that.

## Translating

The list of languages and most translations are those of Prism Launcher, downloaded when a language is chosen.
Only texts that Prism does not have are here, in `launcher/launcher/levi/lang/<language>.json`, named as in Prism's list (`ja`, `pt_BR`, `zh_TW`).

```
python scripts/translations.py          (finds missing texts and wrong placeholders, rebuilds lang/errors)
python scripts/translations.py it       (adds the missing texts to lang/it.json, empty, to fill in)
```

`lang/errors/` holds the error messages of the engine, made from the translations of LeviLauncher. Do not edit it by hand.

The translations other than Japanese were not checked by native speakers. Corrections are welcome.

## Licence

GPL-3.0-only. This is a modification of [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) (`launcher/COPYING.md`)
and [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) (`engine/COPYING`, `engine/THIRD_PARTY_NOTICES`).
If you pass it on, pass on the source code, too.

CurseForge is not used at present, and the API key of LeviLauncher was removed. To use it, get a key of your own, have
`engine/internal/curseforge/apikey.go` return it, and set `HasCurseForge` in `launcher/launcher/levi/ui/DownloadDialog.h` to `true`.
