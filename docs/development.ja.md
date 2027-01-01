# 開発ガイド

[English](development.md) | **日本語** | [README に戻る](../README.ja.md)

## 構成

- `dist/levismlauncher.exe` … 起動するファイル
- `launcher/` … Prism Launcher を改造した Qt/C++ の UI。追加分は `launcher/launcher/levi/`
- `engine/` … LeviLauncher。追加分は `cmd/levi-engine`、`internal/cli/engine.go`、`internal/cli/cmd_instance_clone.go`
- `upstream/` … 比較用の無改造ソース（リポジトリには入っていません。`scripts/translations.py` が `upstream/PrismLauncher` を使います）
- `.toolchain/` … ビルド用ツール（このフォルダの中だけで完結）

## 仕組み

UI は操作のたびに `levi-engine.exe <コマンド> --json` を実行し、結果の JSON を表示します。進捗は標準エラー出力に JSON で1行ずつ届き、標準入力に `cancel` と書くと中止します。

インスタンス、Mod、ワールド、アカウントは LeviLauncher と同じ場所 (`%LOCALAPPDATA%\LeviLauncher`) を使います。グループ、アイコン、メモ、プレイ時間だけを `%APPDATA%\LevismLauncher` に保存します。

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

配布用の zip とインストーラーは `powershell -ExecutionPolicy Bypass -File scripts\package.ps1` で `release\` に作ります。VC++ の部品とライセンス文も入ります。インストーラー (`scripts/installer.nsi`) には、`.toolchain\nsis-3.13` に展開した [NSIS](https://nsis.sourceforge.io/) 3.13 が必要です。公開するときは、タグをバージョン番号（例 `0.2.0`）にした GitHub の Release に、zip とインストーラーを名前を変えずに付けます。ランチャーの更新確認は zip を見ます（インストーラーで入れた場合も同じです）。バージョン番号は `launcher/CMakeLists.txt` の `Launcher_VERSION_*` です。

`scripts/errs.sh` はビルドしてエラーだけを表示します。テストは `scripts\test.bat`、`engine` フォルダで `go test ./internal/cli` です。

環境変数 `LEVISM_ENGINE` で別の `levi-engine.exe` を指定できます。
`APPDATA` と `LOCALAPPDATA` を別のフォルダに向け、`--dir <フォルダ>` を付けて起動すると、本番データに触れずに試せます。

## 翻訳

言語の一覧と本体の翻訳は Prism Launcher のものです（選んだときにダウンロードします）。Prism にない文言だけを `launcher/launcher/levi/lang/<言語>.json` に置いています。言語名は Prism の一覧と同じ書き方です（`ja`、`pt_BR`、`zh_TW` など）。

```
python scripts/translations.py          (抜けや %1 の数の違いを調べ、lang/errors などを作り直す)
python scripts/translations.py it       (lang/it.json に、足りない文言を空で書き足す)
```

`lang/errors/` は LeviLauncher の翻訳ファイルから作ったエンジンのエラー文です。直接は編集しません。

## CurseForge

CurseForge は今は使っていません。LeviLauncher の API キーは取り除いてあります。使うときは自分のキーを取得し、
`engine/internal/curseforge/apikey.go` から渡るようにして、`launcher/launcher/levi/ui/DownloadDialog.h` の `HasCurseForge` を `true` にします。
