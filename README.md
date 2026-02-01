# YougineRender - Vulkan Renderer

Vulkan APIを使用したカラフルな三角形を描画するクロスプラットフォームレンダリングアプリケーション。

## 必要な環境

- **Vulkan SDK 1.3+** - [LunarG Vulkan SDK](https://vulkan.lunarg.com/)からダウンロード
- **CMake 3.15+**
- **C++20対応コンパイラ**
  - Visual Studio 2019以降
  - GCC 10以降
  - Clang 10以降
- **vcpkg** - パッケージ管理ツール

## セットアップ手順

### 1. vcpkgのインストール（未インストールの場合）

```bash
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat
```

### 2. 依存関係のインストール

```bash
vcpkg install glfw3:x64-windows glm:x64-windows
```

### 3. プロジェクトのビルド

```bash
# vcpkg toolchainファイルを指定してCMake設定
cmake -B build -DCMAKE_TOOLCHAIN_FILE=[vcpkgのパス]/scripts/buildsystems/vcpkg.cmake

# ビルド
cmake --build build --config Release
```

### 4. 実行

```bash
.\build\Release\YougineRender.exe
```

## プロジェクト構成

- `src/` - C++ソースファイル
- `shaders/` - GLSLシェーダーファイル
- `build/` - ビルド出力（git除外）

## 開発ロードマップ

- [x] プロジェクトセットアップ
- [ ] Vulkan初期化
- [ ] デバイス選択
- [ ] スワップチェーン作成
- [ ] グラフィックスパイプライン
- [ ] カラフルな三角形の描画
- [ ] ウィンドウリサイズ対応
- [ ] 頂点バッファ実装

## 参考資料

- [Vulkan Tutorial](https://vulkan-tutorial.com/)
- [Khronos Vulkan Documentation](https://docs.vulkan.org/)
- [GLFW Documentation](https://www.glfw.org/documentation.html)
