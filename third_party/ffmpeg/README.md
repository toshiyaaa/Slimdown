# FFmpeg（同梱する ffmpeg.exe）

Slimdown は圧縮に FFmpeg の `ffmpeg.exe` を別プロセスとして使います。Slimdown 本体は FFmpeg のライブラリをリンクしません。

同梱する `ffmpeg.exe` は、Slimdown に必要な機能だけを入れて、このフォルダーの `build-ffmpeg.sh` でソースからビルドしたものです（約 25MB、DLL なし）。サイズが大きいので git には入れていません。x64 版は `ffmpeg.exe` と `licenses/`、ARM64 版は `arm64/` の中にできます。

## 入っているもの

| 部品 | 版 | ライセンス | 用途 |
|---|---|---|---|
| FFmpeg | 9.1 | GPL 2.0 以降（`--enable-gpl`） | 本体。すべてのデコーダーとコンテナー、file / pipe |
| x264 | stable `b35605ac` | GPL 2.0 以降 | CPU での H.264 圧縮 |
| nv-codec-headers | n11.1.5.3 | MIT | NVIDIA NVENC（ドライバー 471.41 以降で動作。ARM64 版はパッチ 1 件：`patches/`） |
| AMF headers（x64 版のみ） | 1.5.3 | MIT | AMD AMF |
| libvpl（x64 版のみ） | 2.17.0 | MIT | Intel Quick Sync（パッチ 1 件：`patches/`） |
| dav1d | 1.5.5 | BSD 2-Clause | AV1 の読み込み |
| zlib | 1.4 | zlib | 一部のコンテナー・画像 |
| MinGW-w64 ランタイム、winpthreads、libgcc、libstdc++ | x64 版：MSYS2 の GCC 16.2 | 各ライセンス（GCC ランタイム例外） | コンパイラーが静的にリンク |
| MinGW-w64 ランタイム、winpthreads、compiler-rt | ARM64 版：MSYS2 の Clang 23.1 | 各ライセンス（LLVM 例外） | コンパイラーが静的にリンク |

エンコーダーは `libx264`、`h264_nvenc`、`h264_qsv`、`h264_amf`（映像。ARM64 版は `libx264` と `h264_nvenc` だけ）と `aac`（コンテナーに入らない音声の変換）、ほかに内部で使う `rawvideo` などだけです。ネットワーク機能、ffprobe、ffplay は入れていません。

## 対応するソース

ソースの URL と SHA-256 は [`sources.txt`](sources.txt) にあります。`build-ffmpeg.sh` はここからダウンロードし、ハッシュを照合してからビルドします。適用する修正は [`patches/`](patches/)、ビルドの設定はすべて `build-ffmpeg.sh` に書いてあります。

## ビルドのしかた

MSYS2（https://www.msys2.org/ ）の UCRT64 シェルで：

```sh
pacman -S --needed make nasm diffutils patch mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-meson
third_party/ffmpeg/build-ffmpeg.sh
```

ARM64 版は、ARM64 の Windows 11 で CLANGARM64 シェルを開いて：

```sh
pacman -S --needed make diffutils patch mingw-w64-clang-aarch64-clang \
  mingw-w64-clang-aarch64-llvm-tools mingw-w64-clang-aarch64-ninja \
  mingw-w64-clang-aarch64-pkgconf mingw-w64-clang-aarch64-meson
third_party/ffmpeg/build-ffmpeg.sh
```

結果は `third_party/ffmpeg/ffmpeg.exe` と、中に入っている部品すべてのライセンス `third_party/ffmpeg/licenses/` です（ARM64 版は `third_party/ffmpeg/arm64/` の中）。`licenses/BUILD-INFO.txt` に、使ったコンパイラーの版・ソースの一覧・`ffmpeg -version` の出力を記録します。`scripts/package.ps1` は両方をインストーラーに同梱します。
