<div align="center">

<img alt="Levism Launcher" src="docs/images/logo.png" width="128">

# Levism Launcher

**Prism Launcher's interface for Minecraft: Bedrock Edition**

Keep as many versions and mod setups of Bedrock as you like, each in its own instance.<br>
Under the hood runs the engine of LeviLauncher, with LeviLamina and its mods one click away.

<a href="https://www.minecraft.net/"><img alt="Minecraft: Bedrock Edition" src="https://img.shields.io/badge/Minecraft-Bedrock%20Edition-62B47A?style=flat-square"></a>
<a href="#installation"><img alt="Windows: 10 | 11 (x64)" src="https://img.shields.io/badge/Windows-10%20%7C%2011%20%28x64%29-0078D4?style=flat-square"></a>
<a href="#translations"><img alt="Languages: 10 complete, 50+ partly" src="https://img.shields.io/badge/Languages-10%20complete%2C%2050%2B%20partly-8A63D2?style=flat-square"></a>
<a href="LICENSE"><img alt="License: GPL-3.0-only" src="https://img.shields.io/badge/License-GPL--3.0--only-C4282D?style=flat-square&logo=gnu&logoColor=white"></a>

[Download](https://github.com/liNoyn/LevismLauncher/releases) · [Features](#features) · [Installation](#installation) · [FAQ](#faq) · [Building](docs/development.md)

**English** | [日本語](README.ja.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/main-en-dark.png">
  <img alt="The main window of Levism Launcher with instances in two groups" src="docs/images/main-en-light.png" width="720">
</picture>

</div>

> [!NOTE]
> Levism Launcher is a **fork** of [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) combined with [LeviLauncher](https://github.com/LiteLDev/LeviLauncher).
> It is **not** an official version of either, and it is not affiliated with Mojang or Microsoft.

## Why

Prism Launcher is a joy to use, but it is for Java Edition. LeviLauncher knows everything about Bedrock Edition.
Levism Launcher puts the two together: if you know Prism, you already know your way around.

| From Prism Launcher | From LeviLauncher |
| --- | --- |
| The windows, menus and workflow | Downloading and installing Bedrock (GDK and UWP, release and preview) |
| Groups, icons, notes and play time | LeviLamina and the LeviMC mod catalogue |
| Themes, icon sets and the cat | Packs, worlds, servers, backups and `.mcmodpack` modpacks |
| Translations into many languages | Microsoft account and licence check |

## Features

### Mods at a glance

<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/mods-en-dark.png">
  <img alt="The mods page of an instance, with icons, versions and where each mod is from" src="docs/images/mods-en-light.png" width="820">
</picture>

</div>

- Install [LeviLamina](https://github.com/LiteLDev/LeviLamina) and change its version from the same window
- Update everything at once, or lock a mod at the version you trust
- Turn mods on and off with a tick
- **Go Back**: a copy is kept before mods are changed, so a bad update is undone in seconds

### A catalogue without leaving the launcher

<div align="center">
<img alt="The download window with the LeviLamina mod catalogue" src="docs/images/download-en.png" width="820">
</div>

- Search the LeviMC catalogue, read the description, pick a version
- What a mod depends on is installed with it

### Modpacks to share

<div align="center">
<img alt="Exporting a modpack, with the settings that may be private left out" src="docs/images/export-en.png" width="520">
</div>

- Export an instance as `.mcmodpack` and import it on another PC
- Choose every settings file yourself. Files that look like they are about **your servers and worlds, or that contain a folder of your PC, start unticked**
- Importing never overwrites settings you already have

### And everything around it

- **Worlds**: import, export, copy, edit game rules, choose the packs of each world
- **Packs**: resource, behavior and skin packs
- **Servers, screenshots, game settings and logs** in one place
- **Backups** of game data and mods, and you choose which version stays when something changed since
- **Recycle bin**: a deleted instance can be brought back
- **Updates**: the launcher looks for a new version once a day and installs it when you agree

## Installation

**You need**

- Windows 10 (version 1903 or later) or Windows 11, 64-bit
- A Microsoft account that owns Minecraft: Bedrock Edition

**Steps**

1. Download `LevismLauncher-<version>-windows-x64-setup.exe` from [Releases](https://github.com/liNoyn/LevismLauncher/releases).
2. Run it. It installs for you alone and needs no administrator.
3. Sign in under **Accounts**.
4. Choose **Add Instance**, pick a version, and choose a LeviLamina as well if you want mods.
5. Press **Launch**.

Would you rather not install anything? Take the `.zip` instead, unpack it where you like and start `levismlauncher.exe`. Both update themselves.

Uninstalling removes only the launcher. Your instances, worlds and mods stay.

> [!IMPORTANT]
> The program is not signed, so Windows may show *Windows protected your PC* the first time.
> Only run it when you downloaded it from the Releases page of this repository.

Is something missing on your PC, such as the Visual C++ runtime? **Settings → Levi Engine → Fix problems** checks what Minecraft and the mods need.

## FAQ

<details>
<summary><b>I already use LeviLauncher. Do I lose anything?</b></summary>
<br>

No. Both use the same folder (`%LOCALAPPDATA%\LeviLauncher`), so your instances, mods, worlds and account show up right away, and you can go on using both.
This also means that deleting an instance here removes it there.

</details>

<details>
<summary><b>Does it work with Java Edition?</b></summary>
<br>

No. Use [Prism Launcher](https://prismlauncher.org/) for that.

</details>

<details>
<summary><b>Is there a version for macOS, Linux, Android or iOS?</b></summary>
<br>

No, only for Windows. LeviLauncher has a version for macOS and one for [Android](https://github.com/LiteLDev/LeviLauncher-Android).

</details>

<details>
<summary><b>Where is CurseForge?</b></summary>
<br>

It is not included at present. Packs and add-ons that you downloaded yourself can be added with **Add File**.

</details>

<details>
<summary><b>Can I play Minecraft without buying it?</b></summary>
<br>

No. The launcher checks that your account owns the game.

</details>

## Help and bug reports

Found a bug, or have an idea? Open an [issue](https://github.com/liNoyn/LevismLauncher/issues). It helps to include:

- what you did, and what happened instead of what you expected
- the version of the launcher (**Help → About**) and of Minecraft
- the log (**Help → View logs**). Please look through it for personal information first

## Translations

The launcher speaks every language of Prism Launcher. The texts that only exist here are complete in
English, 日本語, 简体中文, 繁體中文, 한국어, Deutsch, Français, Español, Português (Brasil) and Русский.

They were not all checked by native speakers. If something reads oddly, correct it in
[`launcher/launcher/levi/lang`](launcher/launcher/levi/lang); each language is one file. [How it works](docs/development.md#translating)

## Building

Everything about the source code, building and releasing is in the [development guide](docs/development.md).

## Credits

Levism Launcher stands on the work of others:

- [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher), and PolyMC and MultiMC before it: the interface
- [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) by LeviMC: the engine
- [LeviLamina](https://github.com/LiteLDev/LeviLamina) and everyone who writes mods for it

If you like this launcher, please consider supporting those projects.

## License

[GPL-3.0-only](LICENSE), like the projects it is made from. Their notices are in
[`launcher/COPYING.md`](launcher/COPYING.md) and [`engine/THIRD_PARTY_NOTICES`](engine/THIRD_PARTY_NOTICES).

Minecraft is a trademark of Mojang Synergies AB.
