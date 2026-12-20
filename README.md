# Slimdown

動画を小さく圧縮する Windows アプリです。動画を選んで（またはドラッグして）「圧縮開始」を押すだけで、H.264 の動画にして容量を減らします。

- **GPU を自動で使う**：起動時に、この PC で使える GPU エンコーダーを試し圧縮で調べます。NVIDIA（NVENC）→ Intel（Quick Sync）→ AMD（AMF）の順で使い、どれも使えなければ CPU（x264）で圧縮します。途中で失敗したときは次の方式で自動的にやり直します。
- **画質を3段階から選べる**：高画質・標準・小さめ。どの GPU で圧縮しても、ほぼ同じ基準の画質になるよう値をそろえています。
- **圧縮中のプレビューと残り時間**を表示します。
- **中止しても、そこまでの動画は再生できる形で保存**します。
- 圧縮したほうが元より大きくなった場合は、知らせて削除するか選べます。
- 出力は `元の名前_compressed.拡張子` です。音声はすべてのトラックをそのままコピーします。

インストーラーは https://apps.fhs.co.jp/slimdown/ で配布しています。

## 動作環境

- x64 版：Windows 10 / 11（Intel・AMD の CPU の PC）
- ARM64 版：Windows 11（ARM の CPU の PC）。GPU は NVIDIA（NVENC）だけに対応し、ほかは CPU で圧縮します。

## ビルド

必要なもの：Visual Studio 2022 以降（C++）、CMake 3.21 以上、Ninja、Qt 6.8 以上（MSVC 2022 64-bit または ARM64、Qt SVG を含む）、Inno Setup 6。ARM64 版は ARM64 の Windows 11 の上で作ります。

```bat
scripts\build.cmd
scripts\build.cmd arm64
```

結果は `build-x64` と `build-arm64` に入ります。

`QT_ROOT` を設定すると Qt の場所を変えられます（既定 `C:\Qt-oss\6.8.3\msvc2022_64`、ARM64 は `msvc2022_arm64`）。

インストーラー（`build-x64\installer\Slimdown-<版>-Setup.exe`、`build-arm64\installer\Slimdown-<版>-arm64-Setup.exe`）：

```powershell
# 先に third_party\ffmpeg\ffmpeg.exe を置く（third_party\ffmpeg\README.md 参照。ARM64 版は third_party\ffmpeg\arm64\ffmpeg.exe）
pwsh scripts\package.ps1
pwsh scripts\package.ps1 -Arch arm64
# コード署名する場合
$env:SLIMDOWN_SIGN_THUMBPRINT = '<証明書の拇印>'; pwsh scripts\package.ps1
```

## テスト

実際の ffmpeg を使って、GPU の確認・各方式での圧縮・自動切り替え・中止・エラー表示を確かめます。

```powershell
$env:PATH = "C:\Qt-oss\6.8.3\msvc2022_64\bin;$env:PATH"
build-x64\slimdown_selftest.exe third_party\ffmpeg\ffmpeg.exe $env:TEMP\slimdown-test
# 実際の画面を動かして、圧縮と中止を確かめる（画面の画像も保存する。ffmpeg.exe は PATH から探す）
# 2 つ目の動画は、数秒で終わらない長さ（10 分くらい）のものにする
$env:PATH = "$PWD\third_party\ffmpeg;$env:PATH"
build-x64\slimdown_ui_test.exe $env:TEMP\slimdown-test\short.mp4 $env:TEMP\slimdown-test\long10min.mp4 $env:TEMP\slimdown-test\ui
```

## Issue とプルリクエスト

このリポジトリでは Issue とプルリクエストを受け付けていません。質問・不具合の報告は apps@fhs.fukuoka.jp へメールでご連絡ください。

## ライセンス

Slimdown は GNU General Public License version 3 で提供します（[LICENSE](LICENSE)）。同梱する第三者ソフトウェアは [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) を参照してください。

Copyright (C) 2026 TOSHIYA INOUE

Slimdown は、Python で作った社内向けの「動画圧縮ツール 1.0」を C++ で作り直したものです。
