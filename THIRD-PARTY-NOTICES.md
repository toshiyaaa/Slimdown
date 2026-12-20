# 第三者ソフトウェアの表示

Slimdown（Copyright (C) 2026 TOSHIYA INOUE）は GNU General Public License version 3 で提供します（`Slimdown-LICENSE-GPL-3.0.txt`）。インストーラーには、次の第三者ソフトウェアを同梱しています。

## FFmpeg と、ffmpeg.exe に組み込んだライブラリ

- 同梱ファイル：`ffmpeg.exe`（Slimdown に必要な機能だけを入れてソースからビルドしたもの。DLL なし）
- FFmpeg 9.1 — Copyright (c) 2000-2026 the FFmpeg developers。x264 を組み込んでいるため、`ffmpeg.exe` 全体は GNU General Public License version 2 以降で提供されます（`ffmpeg/FFmpeg-COPYING.GPLv2.txt`、`ffmpeg/FFmpeg-LICENSE.md`）。
- x64 版と ARM64 版では、組み込んだものが一部違います（下に「x64 版のみ」「ARM64 版のみ」と書いたもの）。
- 組み込んだライブラリと各ライセンス（すべて `ffmpeg/` に原文）：
  - x264 — GPL 2.0 以降（`x264-COPYING.txt`）
  - dav1d — BSD 2-Clause、Copyright © 2018-2025 VideoLAN and dav1d authors（`dav1d-COPYING.txt`）
  - libvpl（x64 版のみ） — MIT、Copyright (C) Intel Corporation（`libvpl-LICENSE.txt`）
  - nv-codec-headers — MIT、Copyright (c) 2010-2021 NVIDIA Corporation（`nv-codec-headers-LICENSE.txt`）
  - AMF headers（x64 版のみ） — MIT、Copyright (c) Advanced Micro Devices, Inc.（`AMF-headers-LICENSE.txt`）
  - zlib — zlib ライセンス、Copyright (C) Jean-loup Gailly and Mark Adler（`zlib-LICENSE.txt`）
  - MinGW-w64 ランタイム、winpthreads — 各ライセンス（`mingw-*`）
  - libgcc、libstdc++（x64 版のみ） — GPL 3.0 と GCC Runtime Library Exception（`mingw-libgcc`、`mingw-libstdc++`）
  - LLVM compiler-rt（ARM64 版のみ） — Apache License 2.0 と LLVM Exceptions（`mingw-compiler-rt`）
- 版・構成・ソースの SHA-256：`ffmpeg/BUILD-INFO.txt`
- ソースの入手先とビルド方法：`ffmpeg/SOURCE.md`
- FFmpeg は別の実行ファイルとして起動しており、Slimdown にはリンクしていません。

## Qt 6.8.3

- 同梱ファイル：`Qt6Core.dll`、`Qt6Gui.dll`、`Qt6Svg.dll`、`Qt6Widgets.dll` と `platforms/`・`styles/`・`imageformats/` などのプラグイン。Qt の日本語訳（qtbase）は `Slimdown.exe` に入れています
- Copyright (C) The Qt Company Ltd. and other contributors.
- ライセンス：LGPL 3.0 を選択（`qt/LGPL-3.0-only.txt`、その条件が参照する `qt/GPL-3.0-only.txt`）。Qt の EntryPoint は BSD-3-Clause（`qt/BSD-3-Clause.txt`）
- Qt が内部に含むコード（FreeType、HarfBuzz、libpng、PCRE2 など）の著作権と原文：`qt/ATTRIBUTIONS.md`
- ソース：https://download.qt.io/archive/qt/6.8/6.8.3/single/
- Qt は共有ライブラリとして使っています。インストール先の DLL を、互換性のある改変版に置き換えて使うことができます。

## Microsoft Visual C++ ランタイム

- 同梱ファイル：`msvcp140*.dll`、`vcruntime140*.dll`
- Microsoft Visual Studio のライセンス条項で再頒布が認められているファイルを、アプリと同じフォルダーに置いています。

## Inno Setup

- インストーラーとアンインストーラーは Inno Setup で作っています（Copyright (C) 1997-2025 Jordan Russell, Martijn Laan）。Inno Setup License に従います。

## ソースの提供

Slimdown のソースは https://github.com/toshiyaaa/Slimdown で公開します。配布した版に対応するソースは、版ごとのタグ（例 `v1.0.0`）です。`BUILD-INFO.txt` にも記録しています。`ffmpeg.exe` のソース（版固定の URL と SHA-256）、修正パッチ、ビルドスクリプトは同じリポジトリの `third_party/ffmpeg/` にあります。

配布した版に同梱した GPL / LGPL のソフトウェアについて、対応するソースを請求に応じて提供します。この申し出は、その版を最後に配布した日から少なくとも3年間有効です。製品名・版・必要なソフトウェア名を添えて、配布者（株式会社福岡市民ホールサービス）`apps@fhs.fukuoka.jp` へご連絡ください。電子的な提供は無償です。
