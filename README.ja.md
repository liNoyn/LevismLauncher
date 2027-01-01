# Levism Launcher

[English](README.md)

Prism Launcher の画面で Minecraft 統合版 (Bedrock, Windows) を管理するランチャーです。中身は LeviLauncher のエンジンです。
Prism Launcher と LeviLauncher のどちらの公式版でもなく、Mojang や Microsoft とも関係ありません。

## できること

- バージョンや Mod の違う Minecraft を、起動構成として分けて管理する
- [LeviLamina](https://github.com/LiteLDev/LeviLamina) と Mod をカタログから入れて、更新・固定・オンオフする
- リソースパック、ビヘイビアーパック、スキンパック、ワールド、サーバー、スクリーンショットを管理する
- バックアップ、Mod を変更前に戻す、Modパック (`.mcmodpack`) の書き出しと取り込み
- Prism Launcher のテーマ、グループ、多言語表示

Java 版には対応していません。

## 使い方

1. [Releases](https://github.com/liNoyn/LevismLauncher/releases) から `LevismLauncher-<バージョン>-windows-x64.zip` をダウンロードして、好きな場所に展開します。
2. `levismlauncher.exe` を起動します。署名がないので、初回は Windows の警告が出ることがあります。
3. Minecraft をダウンロードするには、Minecraft を持っている Microsoft アカウントでのサインインが必要です。

新しいバージョンがあるかを1日1回確認して、あれば知らせます。上のバーの「更新」で自分で確認することもできます。自動の確認は設定で止められます。

不具合は [Issues](https://github.com/liNoyn/LevismLauncher/issues) へお願いします。ログに個人情報が入っていないか、貼る前に確認してください。

## 構成

- `dist/levismlauncher.exe` … 起動するファイル
- `launcher/` … Prism Launcher を改造した Qt/C++ の UI。追加分は `launcher/launcher/levi/`
- `engine/` … LeviLauncher。追加分は `cmd/levi-engine`、`internal/cli/engine.go`、`internal/cli/cmd_instance_clone.go`
- `upstream/` … 比較用の無改造ソース（リポジトリには入っていません。`scripts/translations.py` が `upstream/PrismLauncher` を使います）
- `.toolchain/` … ビルド用ツール（このフォルダの中だけで完結）

## 仕組み

UI は操作のたびに `levi-engine.exe <コマンド> --json` を実行し、結果の JSON を表示します。
進捗は標準エラー出力に JSON で1行ずつ届き、標準入力に `cancel` と書くと中止します。

インスタンス、Mod、ワールド、アカウントは LeviLauncher と同じ場所 (`%LOCALAPPDATA%\LeviLauncher`) を使います。
グループ、アイコン、メモ、プレイ時間だけを `%APPDATA%\LevismLauncher` に保存します。

## ビルド

必要なものは Visual Studio 2022 Build Tools (C++) と、`.toolchain` に置く次のものです。リポジトリには入っていません。

- `.toolchain\Qt\6.10.3\msvc2022_64` … Qt 6.10.3（qtnetworkauth と qtimageformats も）
- `.toolchain\goroot\go` … Go 1.27.3
- `.toolchain\vcpkg` … [vcpkg](https://github.com/microsoft/vcpkg) の `8e3f3fc6`（`bootstrap-vcpkg.bat` を実行しておく）
- `.toolchain\xmake` … xmake（最初に `LeviLauncher.dll` を作るときだけ）

`scripts\deps.bat` で C++ のライブラリを用意してから、次の順に実行します。

```
scripts\build-engine.bat
scripts\configure.bat      (最初の1回)
scripts\build.bat
scripts\install.bat        (dist\ に出力)
```

配布用の zip は `powershell -ExecutionPolicy Bypass -File scripts\package.ps1` で `release\` に作ります。
VC++ の部品とライセンス文も入ります。
公開するときは、タグをバージョン番号（例 `0.2.0`）にした GitHub の Release に、この zip を名前を変えずに付けます。ランチャーの更新確認はこれを見ます。
バージョン番号は `launcher/CMakeLists.txt` の `Launcher_VERSION_*` です。

`scripts/errs.sh` はビルドしてエラーだけを表示します。テストは `scripts\test.bat`、`engine` フォルダで `go test ./internal/cli` です。

環境変数 `LEVISM_ENGINE` で別の `levi-engine.exe` を指定できます。
`APPDATA` と `LOCALAPPDATA` を別のフォルダに向け、`--dir <フォルダ>` を付けて起動すると、本番データに触れずに試せます。

## 翻訳

言語の一覧と本体の翻訳は Prism Launcher のものです（選んだときにダウンロードします）。
Prism にない文言だけを `launcher/launcher/levi/lang/<言語>.json` に置いています。言語名は Prism の一覧と同じ書き方です（`ja`、`pt_BR`、`zh_TW` など）。

```
python scripts/translations.py          (抜けや %1 の数の違いを調べ、lang/errors などを作り直す)
python scripts/translations.py it       (lang/it.json に、足りない文言を空で書き足す)
```

`lang/errors/` は LeviLauncher の翻訳ファイルから作ったエンジンのエラー文です。直接は編集しません。

## ライセンス

GPL-3.0-only。[Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) (`launcher/COPYING.md`) と
[LeviLauncher](https://github.com/LiteLDev/LeviLauncher) (`engine/COPYING`, `engine/THIRD_PARTY_NOTICES`) を改変したものです。
配布するときはソースコードも公開してください。どちらのプロジェクトの公式版でもありません。

CurseForge は今は使っていません。LeviLauncher の API キーは取り除いてあります。使うときは自分のキーを取得し、
`engine/internal/curseforge/apikey.go` から渡るようにして、`launcher/launcher/levi/ui/DownloadDialog.h` の `HasCurseForge` を `true` にします。
