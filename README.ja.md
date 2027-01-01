<div align="center">

<img alt="Levism Launcher" src="docs/images/logo.png" width="128">

# Levism Launcher

**Prism Launcher の使い心地を、統合版 Minecraft に。**

バージョンも Mod も違う統合版を、起動構成ごとに分けていくつでも。<br>
中で動くのは LeviLauncher のエンジン。LeviLamina と Mod もワンクリックで入ります。

<a href="https://www.minecraft.net/"><img alt="Minecraft: 統合版 (Bedrock)" src="https://img.shields.io/badge/Minecraft-%E7%B5%B1%E5%90%88%E7%89%88%20%28Bedrock%29-62B47A?style=flat-square"></a>
<a href="#導入"><img alt="Windows: 10 | 11 (x64)" src="https://img.shields.io/badge/Windows-10%20%7C%2011%20%28x64%29-0078D4?style=flat-square"></a>
<a href="#翻訳"><img alt="言語: 日本語ほか多数" src="https://img.shields.io/badge/%E8%A8%80%E8%AA%9E-%E6%97%A5%E6%9C%AC%E8%AA%9E%E3%81%BB%E3%81%8B%E5%A4%9A%E6%95%B0-8A63D2?style=flat-square"></a>
<a href="LICENSE"><img alt="License: GPL-3.0-only" src="https://img.shields.io/badge/License-GPL--3.0--only-C4282D?style=flat-square&logo=gnu&logoColor=white"></a>

[ダウンロード](https://github.com/liNoyn/LevismLauncher/releases) · [できること](#できること) · [導入](#導入) · [よくある質問](#よくある質問) · [ビルド](docs/development.ja.md)

[English](README.md) | **日本語**

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/main-ja-dark.png">
  <img alt="2つのグループに起動構成が並んだ Levism Launcher のメイン画面" src="docs/images/main-ja-light.png" width="720">
</picture>

</div>

> [!NOTE]
> Levism Launcher は、[Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) と [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) を組み合わせた**派生版**です。どちらの公式版でも**なく**、Mojang や Microsoft とも関係ありません。

## なぜ作ったか

Prism Launcher は使いやすいけれど、Java 版専用です。LeviLauncher は統合版のことなら何でもできます。Levism Launcher はその2つを1つにしました。Prism を使ったことがあれば、そのまま迷わず使えます。

| Prism Launcher から | LeviLauncher から |
| --- | --- |
| 画面、メニュー、操作の流れ | 統合版のダウンロードと導入（GDK / UWP、正式版 / プレビュー版） |
| グループ、アイコン、メモ、プレイ時間 | LeviLamina と LeviMC の Mod カタログ |
| テーマ、アイコンセット、そして猫 | パック、ワールド、サーバー、バックアップ、Modパック (`.mcmodpack`) |
| たくさんの言語への翻訳 | Microsoft アカウントと所有の確認 |

## できること

### Mod がひと目でわかる

<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/mods-ja-dark.png">
  <img alt="アイコン、バージョン、提供元が並んだ起動構成の Mod 画面" src="docs/images/mods-ja-light.png" width="820">
</picture>

</div>

- [LeviLamina](https://github.com/LiteLDev/LeviLamina) の導入もバージョン変更も、同じウィンドウから
- まとめて更新。動いている版のまま固定したい Mod は「更新をロック」
- チェックを付け外しするだけでオンオフ
- **以前の状態に戻す**：Mod を変える前に控えを取るので、更新で壊れてもすぐ元どおり

### ランチャーの中でカタログを検索

<div align="center">
<img alt="LeviLamina の Mod カタログを開いたダウンロード画面" src="docs/images/download-ja.png" width="820">
</div>

- LeviMC のカタログを検索して、説明を読んで、バージョンを選ぶだけ
- 必要な前提 Mod も一緒に入ります

### Modパックにして配る

<div align="center">
<img alt="見られたくない設定が外れた状態の、Modパック書き出し画面" src="docs/images/export-ja.png" width="520">
</div>

- 起動構成を `.mcmodpack` に書き出して、別の PC で取り込めます
- 入れる設定は1ファイルずつ選べます。**サーバーやワールドに関係していそうなもの、PC のフォルダーの場所が入っているものは、最初から外してあります**
- 取り込んでも、すでにある自分の設定は上書きしません

### そのほかにも

- **ワールド**：取り込み、書き出し、複製、ゲームルールの変更、ワールドごとのパック選び
- **パック**：リソースパック、ビヘイビアーパック、スキンパック
- **サーバー、スクリーンショット、ゲーム設定、ログ**も1か所で
- **バックアップ**：ゲームデータと Mod を保存。戻すとき、その後に変わったものはどちらを残すか選べます
- **ごみ箱**：消した起動構成も元に戻せます
- **更新**：新しいバージョンを1日1回確認し、了承すると入れ替えます

## 導入

**必要なもの**

- Windows 10（バージョン 1903 以降）または Windows 11、64 ビット
- 統合版 Minecraft を持っている Microsoft アカウント

**手順**

1. [Releases](https://github.com/liNoyn/LevismLauncher/releases) から `LevismLauncher-<バージョン>-windows-x64-setup.exe` をダウンロードします。
2. 実行して進めます。自分のユーザーにだけ入るので、管理者権限は要りません。
3. 右上の**アカウント**からサインインします。
4. **起動構成を追加**でバージョンを選びます。Mod を使うなら LeviLamina も選びます。
5. **起動**を押します。

インストールしたくないときは、`.zip` のほうをダウンロードして好きな場所に展開し、`levismlauncher.exe` を起動してください。自動更新はどちらでも使えます。

アンインストールで消えるのはランチャーだけです。起動構成、ワールド、Mod は残ります。

> [!IMPORTANT]
> 署名のないプログラムなので、初回は「Windows によって PC が保護されました」と出ることがあります。このリポジトリの Releases からダウンロードしたものだけを実行してください。

Visual C++ の部品など、PC に足りないものがありそうなときは、**設定 → Levi エンジン → 問題を修復**で、Minecraft と Mod に必要なものを確認できます。

## よくある質問

<details>
<summary><b>もう LeviLauncher を使っています。データは消えませんか？</b></summary>
<br>

消えません。同じフォルダー (`%LOCALAPPDATA%\LeviLauncher`) を使うので、起動構成、Mod、ワールド、アカウントがそのまま出てきます。両方を使い続けても大丈夫です。そのため、こちらで起動構成を消すと LeviLauncher からも消えます。

</details>

<details>
<summary><b>Java 版でも使えますか？</b></summary>
<br>

使えません。Java 版には [Prism Launcher](https://prismlauncher.org/) をどうぞ。

</details>

<details>
<summary><b>macOS、Linux、Android、iOS 版はありますか？</b></summary>
<br>

Windows 版だけです。LeviLauncher には macOS 版と [Android 版](https://github.com/LiteLDev/LeviLauncher-Android)があります。

</details>

<details>
<summary><b>CurseForge はどこですか？</b></summary>
<br>

今は入っていません。自分でダウンロードしたパックやアドオンは「ファイルを追加」で入れられます。

</details>

<details>
<summary><b>Minecraft を買わずに遊べますか？</b></summary>
<br>

遊べません。アカウントがゲームを持っているかを確認します。

</details>

## 困ったとき、不具合を見つけたとき

[Issues](https://github.com/liNoyn/LevismLauncher/issues) で教えてください。次のことが書いてあると助かります。

- 何をしたか、どうなるはずが、どうなったか
- ランチャーのバージョン（**ヘルプ → Levism Launcherについて**）と Minecraft のバージョン
- ログ（**ヘルプ → ログを表示**）。個人情報が入っていないか、先に確認してください

## 翻訳

Prism Launcher にある言語はすべて選べます。このランチャーだけの文言も、次の言語ではすべて訳してあります。日本語、English、简体中文、繁體中文、한국어、Deutsch、Français、Español、Português (Brasil)、Русский

すべてを母語話者が確認したわけではありません。おかしな所は [`launcher/launcher/levi/lang`](launcher/launcher/levi/lang) で直せます。1言語1ファイルです。[詳しくはこちら](docs/development.ja.md#翻訳)

## ビルド

ソースコード、ビルド、公開の手順は[開発ガイド](docs/development.ja.md)にまとめてあります。

## 謝辞

Levism Launcher は、次のプロジェクトの上に成り立っています。

- [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) と、その前身の PolyMC、MultiMC：画面
- [LeviLauncher](https://github.com/LiteLDev/LeviLauncher)（LeviMC）：エンジン
- [LeviLamina](https://github.com/LiteLDev/LeviLamina) と、Mod を作っているすべての人

気に入ったら、ぜひ元のプロジェクトも応援してください。

## ライセンス

元のプロジェクトと同じ [GPL-3.0-only](LICENSE) です。それぞれの表示は
[`launcher/COPYING.md`](launcher/COPYING.md) と [`engine/THIRD_PARTY_NOTICES`](engine/THIRD_PARTY_NOTICES) にあります。

Minecraft は Mojang Synergies AB の商標です。
