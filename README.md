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

Windows 10 / 11（64 ビット）

## ビルド

必要なもの：Visual Studio 2022（C++）、CMake 3.21 以上、Ninja、Qt 6.5 以上（MSVC 2022 64-bit）、Inno Setup 6。

```bat
scripts\build.cmd
```

`QT_ROOT` を設定すると Qt の場所を変えられます（既定 `C:\Qt-oss\6.8.3\msvc2022_64`）。

インストーラー（`build\installer\Slimdown-<版>-Setup.exe`）：

```powershell
# 先に third_party\ffmpeg\ffmpeg.exe を置く（third_party\ffmpeg\README.md 参照）
pwsh scripts\package.ps1
# コード署名する場合
$env:SLIMDOWN_SIGN_THUMBPRINT = '<証明書の拇印>'; pwsh scripts\package.ps1
```

## テスト

実際の ffmpeg を使って、GPU の確認・各方式での圧縮・自動切り替え・中止・エラー表示を確かめます。

```powershell
$env:PATH = "C:\Qt-oss\6.8.3\msvc2022_64\bin;$env:PATH"
build\slimdown_selftest.exe third_party\ffmpeg\ffmpeg.exe $env:TEMP\slimdown-test
```

## Issue とプルリクエスト

このリポジトリでは Issue とプルリクエストを受け付けていません。質問・不具合の報告は apps@fhs.fukuoka.jp へメールでご連絡ください。

## ライセンス

Slimdown は GNU General Public License version 3 で提供します（[LICENSE](LICENSE)）。同梱する第三者ソフトウェアは [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) を参照してください。

Copyright (C) 2026 TOSHIYA INOUE

Slimdown は、Python で作った社内向けの「動画圧縮ツール 1.0」を C++ で作り直したものです。
