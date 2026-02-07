# YougineRender ソースコード解説

## 全体アーキテクチャ

```
          main.cpp
             |
        Application         ... アプリ全体のライフサイクル管理
        /    |     \
VulkanContext SwapChain Pipeline   ... Vulkan各機能の抽象化
                      |
              triangle.vert/frag   ... GPU上で実行されるシェーダー
```

### 処理の流れ

```
initWindow()  GLFWウィンドウ作成
     |
initVulkan()  Vulkan初期化（下記の順番で実行）
     |    1. VulkanContext::initialize()  ... インスタンス、デバイス
     |    2. SwapChain::create()          ... 画面バッファ
     |    3. Pipeline::create()           ... 描画パイプライン
     |    4. Pipeline::createFramebuffers()
     |    5. createCommandPool/Buffers()  ... GPUへの命令バッファ
     |    6. createSyncObjects()          ... CPU-GPU同期
     |
mainLoop()    毎フレーム drawFrame() を呼ぶ
     |
cleanup()     作成の逆順で全オブジェクトを破棄
```

---

## ファイル別解説

### `src/main.cpp` - エントリーポイント

```cpp
int main() {
    Application app;
    try {
        app.run();
    } catch (const std::exception& e) { ... }
}
```

- `Application`のインスタンスを作成し `run()` を呼ぶだけ
- Vulkanのエラーは全て `std::runtime_error` で投げられるため、ここで一括キャッチ

---

### `src/Application.h/cpp` - アプリケーション管理

Applicationクラスはアプリ全体のオーケストレーター。4つのフェーズで動作する。

#### メンバ変数

| 変数 | 役割 |
|------|------|
| `m_window` | GLFWウィンドウハンドル |
| `m_vulkanContext` | Vulkanインスタンス・デバイス管理 |
| `m_swapChain` | 画面表示用のイメージバッファ群 |
| `m_pipeline` | グラフィックスパイプライン・レンダーパス |
| `m_commandPool` | コマンドバッファのメモリプール |
| `m_commandBuffers` | GPUに送る描画命令の記録先（2つ） |
| `m_imageAvailableSemaphores` | スワップチェーンのイメージ取得完了を通知するセマフォ |
| `m_renderFinishedSemaphores` | レンダリング完了を通知するセマフォ |
| `m_inFlightFences` | CPUがGPUの完了を待つためのフェンス |
| `m_currentFrame` | 現在のフレームインデックス（0 or 1） |

#### `MAX_FRAMES_IN_FLIGHT = 2`

「ダブルバッファリング」の仕組み。GPUがフレームNを描画中に、CPUはフレームN+1のコマンドを準備できる。これにより、CPUとGPUが並列に動作し効率的になる。

#### `initWindow()`

```cpp
glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);  // OpenGLコンテキストを作らない
glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);     // リサイズ無効（未対応のため）
m_window = glfwCreateWindow(800, 600, "Yougine Render - Vulkan", nullptr, nullptr);
```

`GLFW_NO_API` が重要。GLFWはデフォルトでOpenGLコンテキストを作成するが、Vulkanでは不要。

#### `drawFrame()` - 毎フレーム呼ばれる描画処理

1フレームの描画は以下の5ステップ:

```
1. vkWaitForFences        ... 前フレームのGPU処理完了を待つ
2. vkAcquireNextImageKHR  ... スワップチェーンから次のイメージを取得
3. recordCommandBuffer    ... 描画コマンドを記録
4. vkQueueSubmit          ... コマンドをGPUに送信
5. vkQueuePresentKHR      ... 描画結果を画面に表示
```

**同期の仕組み:**

```
CPU                        GPU
 |                          |
 |-- vkWaitForFences ------>| フレームN-1の完了を待つ
 |                          |
 |-- AcquireNextImage ----->| イメージ取得
 |   (imageAvailable sem)   |   (セマフォで通知)
 |                          |
 |-- recordCommandBuffer    |
 |                          |
 |-- vkQueueSubmit -------->| 描画実行
 |   wait: imageAvailable   |   imageAvailableセマフォを待ってから開始
 |   signal: renderFinished |   完了したらrenderFinishedセマフォを通知
 |   signal: inFlightFence  |   フェンスもシグナル
 |                          |
 |-- vkQueuePresentKHR ---->| 画面表示
 |   wait: renderFinished   |   renderFinishedセマフォを待ってから表示
```

#### `recordCommandBuffer()` - 描画コマンドの記録

```cpp
vkCmdBeginRenderPass(...)   // レンダーパス開始（画面を黒でクリア）
vkCmdBindPipeline(...)      // グラフィックスパイプラインをバインド
vkCmdDraw(3, 1, 0, 0)      // 3頂点を1インスタンス描画
vkCmdEndRenderPass(...)     // レンダーパス終了
```

`vkCmdDraw(3, 1, 0, 0)` の引数:
- `3` = 頂点数（三角形なので3）
- `1` = インスタンス数
- `0` = 最初の頂点のインデックス
- `0` = 最初のインスタンスのインデックス

#### `cleanup()` - リソース破棄

Vulkanでは全オブジェクトを**作成の逆順**で破棄する必要がある:

```
同期オブジェクト → コマンドプール → パイプライン → スワップチェーン
→ 論理デバイス → サーフェス → デバッグメッセンジャー → インスタンス
→ GLFWウィンドウ → GLFW終了
```

---

### `src/VulkanContext.h/cpp` - Vulkan基盤

Vulkanの最も基本的なオブジェクト群を管理するクラス。

#### `createInstance()` - Vulkanインスタンス作成

Vulkanの「入り口」。アプリケーション情報、必要な拡張機能、バリデーションレイヤーを設定して作成する。

```
VkInstance（Vulkanインスタンス）
  ├── アプリ情報: "Yougine Render", API version 1.3
  ├── 拡張機能: GLFWが要求するサーフェス拡張 + デバッグ拡張
  └── バリデーションレイヤー: VK_LAYER_KHRONOS_validation（Debugビルドのみ）
```

**バリデーションレイヤー**は、APIの誤った使用を検出してエラーメッセージを出力する開発支援機能。Releaseビルドでは無効化される（`#ifdef NDEBUG`で切り替え）。

#### `setupDebugMessenger()` - デバッグメッセンジャー

バリデーションレイヤーが検出したエラーを `std::cerr` に出力するコールバック関数を登録。WARNING以上の重要度のメッセージのみ出力する。

`vkCreateDebugUtilsMessengerEXT` はVulkanの拡張関数であり、デフォルトではロードされない。そのため `vkGetInstanceProcAddr` で関数ポインタを手動取得するプロキシ関数を実装している。

#### `createSurface()` - ウィンドウサーフェス

Vulkanがウィンドウに描画するための接続点。GLFWが提供する `glfwCreateWindowSurface()` で、OS固有のサーフェス作成を抽象化している。

#### `pickPhysicalDevice()` - 物理デバイス選択

PCに搭載されているGPUを列挙し、条件を満たす最初のデバイスを選択する。

**適性チェック (`isDeviceSuitable`):**
1. グラフィックスキューファミリーが存在するか
2. プレゼンテーションキューファミリーが存在するか
3. `VK_KHR_swapchain` 拡張をサポートしているか

#### `findQueueFamilies()` - キューファミリー検索

GPUのキューファミリーを調べ、**グラフィックス操作**と**プレゼンテーション（画面表示）**をサポートするものを探す。多くのGPUでは同じキューファミリーが両方をサポートする。

#### `createLogicalDevice()` - 論理デバイス

物理デバイスとのインターフェース。キュー作成、拡張機能の有効化を行い、描画命令を送る `VkQueue` ハンドルを取得する。

---

### `src/SwapChain.h/cpp` - スワップチェーン

**スワップチェーン**は、画面に表示するイメージのキュー。GPUが描画したイメージをディスプレイに順番に表示する仕組み。

```
スワップチェーン（3枚のイメージ）
  Image 0 ──── ImageView 0    画面に表示中
  Image 1 ──── ImageView 1    GPUが描画中
  Image 2 ──── ImageView 2    次の描画待ち
```

#### `create()` での設定選択

**サーフェスフォーマット:**
- 優先: `VK_FORMAT_B8G8R8A8_SRGB` + `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`
- SRGB色空間は人間の視覚に合った色表現を提供する

**プレゼントモード:**
- 優先: `VK_PRESENT_MODE_MAILBOX_KHR`（トリプルバッファリング）
  - 最新のフレームを常に画面に表示。遅延が少ない
- フォールバック: `VK_PRESENT_MODE_FIFO_KHR`（VSync）
  - 画面のリフレッシュレートに同期。常に利用可能

**イメージ共有モード:**
- グラフィックスキューとプレゼンテーションキューが同じ場合: `EXCLUSIVE`（高速）
- 異なる場合: `CONCURRENT`（両方のキューからアクセス可能）

#### `createImageViews()`

`VkImage`はメモリ上の生のイメージデータ。`VkImageView`はそれを「どう解釈するか」を定義する（2Dテクスチャとして、カラーデータとして、など）。

---

### `src/Pipeline.h/cpp` - グラフィックスパイプライン

Vulkanで最も設定が多いオブジェクト。頂点データがどのように最終的なピクセルに変換されるかを定義する。

#### グラフィックスパイプラインの全体像

```
頂点データ（シェーダー内にハードコード）
    │
    ▼
┌─────────────────┐
│ 頂点シェーダー    │  各頂点の位置と色を決定
│ (triangle.vert)  │
└────────┬────────┘
         ▼
┌─────────────────┐
│ ラスタライザー    │  三角形の内部をピクセルに分割
│                  │  （補間処理で色がグラデーションになる）
└────────┬────────┘
         ▼
┌─────────────────┐
│ フラグメント      │  各ピクセルの最終色を決定
│ シェーダー        │
│ (triangle.frag)  │
└────────┬────────┘
         ▼
    フレームバッファ（画面に表示されるイメージ）
```

#### `createRenderPass()` - レンダーパス

レンダーパスは「描画処理の構造」を定義する。

- **カラーアタッチメント**: 描画先のイメージの仕様
  - `loadOp = CLEAR`: 描画開始時に画面をクリア（黒色）
  - `storeOp = STORE`: 描画結果を保存
  - `finalLayout = PRESENT_SRC_KHR`: 描画後、画面表示可能な状態にする
- **サブパス**: 実際の描画処理のステップ（現在は1つのみ）
- **サブパス依存関係**: レンダーパスの外部処理（イメージ取得）と内部処理の同期

#### `createGraphicsPipeline()` - パイプライン設定

各ステージの設定:

| ステージ | 設定 | 説明 |
|---------|------|------|
| 頂点入力 | 空 | 頂点はシェーダー内にハードコード |
| 入力アセンブリ | TRIANGLE_LIST | 3頂点ごとに三角形を構成 |
| ビューポート | 800x600 | 描画領域のサイズ |
| ラスタライザー | FILL, BACK_CULL | 塗りつぶし描画、裏面カリング |
| マルチサンプル | 1サンプル | アンチエイリアシングなし |
| カラーブレンド | 無効 | 透過処理なし（不透明） |
| パイプラインレイアウト | 空 | ユニフォーム変数なし |

シェーダーモジュールはパイプライン作成後に破棄される（パイプライン内にコンパイル済みコードが組み込まれるため）。

#### `createFramebuffers()` - フレームバッファ

フレームバッファはレンダーパスと実際のイメージビューを結びつける。スワップチェーンのイメージビューごとに1つずつ作成される。

```
レンダーパス（描画処理の定義）
     +
イメージビュー（実際の描画先）
     =
フレームバッファ（レンダーパス実行時の描画ターゲット）
```

---

### `shaders/triangle.vert` - 頂点シェーダー

GPU上で**各頂点ごと**に実行されるプログラム。

```glsl
vec2 positions[3] = vec2[](       // 三角形の3頂点の位置（クリップ空間座標）
    vec2(0.0, -0.5),              //   上
    vec2(0.5, 0.5),               //   右下
    vec2(-0.5, 0.5)               //   左下
);

vec3 colors[3] = vec3[](          // 各頂点の色
    vec3(1.0, 0.0, 0.0),          //   赤
    vec3(0.0, 1.0, 0.0),          //   緑
    vec3(0.0, 0.0, 1.0)           //   青
);
```

- `gl_VertexIndex`: Vulkanが自動提供する組み込み変数。現在の頂点番号（0, 1, 2）
- `gl_Position`: 頂点の最終位置（クリップ空間: -1.0 ~ 1.0）
- `fragColor`: フラグメントシェーダーに渡す色（ラスタライザーが自動的に補間する）

**クリップ空間座標系:**
```
        (0, -1)
           |
(-1, 0) ---+--- (1, 0)    画面の中心が(0,0)
           |
        (0, 1)
```

### `shaders/triangle.frag` - フラグメントシェーダー

GPU上で**各ピクセル（フラグメント）ごと**に実行されるプログラム。

```glsl
layout(location = 0) in vec3 fragColor;   // 頂点シェーダーから補間された色
layout(location = 0) out vec4 outColor;   // 最終出力色

void main() {
    outColor = vec4(fragColor, 1.0);      // RGBに不透明度1.0を追加してRGBAに
}
```

ラスタライザーが三角形内部の各ピクセルについて、3頂点の色を距離に応じて**自動補間**する。これにより赤・緑・青のグラデーションが生まれる。

---

### `CMakeLists.txt` - ビルド設定

```cmake
find_package(Vulkan REQUIRED)      # Vulkan SDK
find_package(glfw3 CONFIG REQUIRED) # GLFW（vcpkg経由）
find_package(glm CONFIG REQUIRED)   # GLM（vcpkg経由）
```

- C++20標準を使用
- MSVCでは `/W4` 警告レベル
- `add_subdirectory(shaders)` でシェーダーのビルドを統合

### `shaders/CMakeLists.txt` - シェーダーコンパイル

Vulkan SDKの `glslc` コンパイラを使用して、GLSLシェーダーをSPIR-Vバイトコードにコンパイルする。

```
triangle.vert  --[glslc]--> build/shaders/triangle.vert.spv
triangle.frag  --[glslc]--> build/shaders/triangle.frag.spv
```

SPIR-Vはプラットフォームに依存しない中間表現。GPUドライバが実行時にネイティブコードに変換する。

---

## Vulkanオブジェクトの依存関係

```
VkInstance
├── VkDebugUtilsMessengerEXT
├── VkSurfaceKHR
└── VkPhysicalDevice（列挙のみ、破棄不要）
     └── VkDevice
          ├── VkQueue（取得のみ、破棄不要）
          ├── VkSwapchainKHR
          │    ├── VkImage（スワップチェーンが所有、破棄不要）
          │    └── VkImageView
          ├── VkRenderPass
          ├── VkPipelineLayout
          ├── VkPipeline
          ├── VkFramebuffer
          ├── VkCommandPool
          │    └── VkCommandBuffer（プールが所有）
          ├── VkSemaphore x4
          └── VkFence x2
```

---

## 実行時の出力例

```
Window created successfully
Vulkan instance created
Debug messenger set up
Window surface created
Selected GPU: NVIDIA GeForce RTX 5070 Ti
Logical device created
Vulkan initialized successfully
Using Mailbox present mode (triple buffering)
Image views created (3)
Swap chain created (3 images, 800x600)
Render pass created
Graphics pipeline created
Framebuffers created (3)
Command pool created
Command buffers allocated
Sync objects created
```

各行が初期化の1ステップに対応しており、問題が発生した場合にどこで失敗したか特定しやすい。
