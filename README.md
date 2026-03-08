# YougineRender

Vulkan を使った HDR レンダラー。Rec.2020 / HDR10 (PQ) 出力に対応。

## 必要な環境

- Windows 10/11 (HDR対応ディスプレイ推奨)
- [Vulkan SDK](https://vulkan.lunarg.com/) 1.3以上
- [vcpkg](https://github.com/microsoft/vcpkg)
- CMake 3.15以上
- Visual Studio 2019/2022 (MSVC)

## セットアップ

### 1. vcpkg のインストール

```bat
git clone https://github.com/microsoft/vcpkg.git C:\tools\vcpkg
cd C:\tools\vcpkg
bootstrap-vcpkg.bat
```

### 2. 依存ライブラリのインストール

```bat
vcpkg install glfw3:x64-windows glm:x64-windows stb:x64-windows
```

### 3. リポジトリのクローン

```bat
git clone <repository-url>
cd YougineRender
```

### 4. ビルド

```bat
cmake -B build -DCMAKE_TOOLCHAIN_FILE=C:\tools\vcpkg\scripts\buildsystems\vcpkg.cmake
cmake --build build --config Release
```

### 5. 実行

```bat
cd build
Release\YougineRender.exe
```

> **注意**: `build/` ディレクトリから実行してください。`shaders/` と `textures/` への相対パスを参照するためです。

## HDR 出力について

HDR10 (ST.2084 PQ) + Rec.2020 で出力します。HDR を有効にするには Windows の設定でディスプレイの HDR をオンにしてください。

HDR 非対応環境では自動的に sRGB にフォールバックします。

## プロジェクト構成

```
src/         - C++ソースファイル
shaders/     - GLSLシェーダーファイル
textures/    - テクスチャ
build/       - ビルド出力（git除外）
```
