# Piccolo 引擎开发指南

## 构建和测试

在仓库根目录执行。需要 CMake 3.19+、C++17 和 C 编译器。[反射生成器](source/meta_parser/README.md) 还会调用本机的 `clang++` 导出 JSON 语法树，可用 `-DPICCOLO_CLANGXX=/path/to/clang++` 指定路径。macOS 可直接使用 Xcode 自带的版本，Windows 可安装 Visual Studio 的 LLVM 工具。无需编译 LLVM 或部署 libclang。以下命令只构建引擎、编辑器和引擎测试。

```sh
cmake -S . -B build-engine -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DPICCOLO_GAME_DIR= -DPICCOLO_BUILD_TESTS=ON
cmake --build build-engine --config Debug --parallel 4
cmake -E chdir build-engine ctest -C Debug --output-on-failure
./bin/PiccoloEditor
```

Windows 启动 `bin\PiccoloEditor.exe`。编辑器读取可执行文件旁的 `PiccoloEditor.ini`，从 `DefaultWorld` 进入默认关卡。新配置省略 `-DPICCOLO_GAME_DIR=` 时，若仓库内有 `game/asset` 和 `game/configs`，CMake 默认使用该项目。各构建目录共用仓库的 `bin/` 和生成代码，**重新构建前请保留仅存于运行目录的关卡改动**。

加 `-DPICCOLO_EDITOR_GPU_TESTS=ON` 可注册需要窗口和 Vulkan 设备的 `EditorSmoke`。macOS 可通过 `VULKAN_SDK` 指定含 MoltenVK、验证层和 `glslangValidator` 的 SDK。安装截图层与 Python 3.8+ 后还会注册 `PointLightSmoke` 与 `LevelSwitchSmoke`，使用临时关卡检查第 20 盏灯的投影和切换关卡前后的画面。`-DPICCOLO_JOLT_METAL=ON` 单独启用 Apple 平台的 Jolt Metal 计算测试，编辑器仍使用 Vulkan。

## Render Graph 与阴影

渲染图在管线初始化时编译。游戏和编辑器共用同一套场景渲染与后处理。分离的 Scene 窗口和主窗口都使用最终调色或抗锯齿后的场景图。

- [帧图](source/runtime/function/render/render_pipeline.cpp) 从最终输出回溯，依次安排交换链取图、界面布局、可见性计算、方向光与点光源阴影、主相机、调试绘制、提交和呈现、副窗口、粒子碰撞图复制及模拟。获取图像失败时停止本帧，交换链尺寸变化时按依赖顺序重建。拾取使用单独的按需图，绘制对象 ID 后只读回一个像素。
- [主相机子图](source/runtime/function/render/passes/main_camera_graph.cpp) 将同一帧缓冲内的 G-buffer、延迟光照、前向光照、色调映射、调色、可选 FXAA、UI 和合成编译成 Vulkan 子通道。前向模式在前向光照节点提交不透明几何，沿用前两个子通道的清屏操作。游戏关闭 `enable_fxaa` 时总数从 8 个减至 7 个。编辑器保留 8 个子通道，关闭 FXAA 时直接复制颜色，切关时无需重建 ImGui 后端。
- [阴影子图](source/runtime/function/render/passes/shadow_pass.cpp) 为每类光源各建一个节点，导出 R32 浮点阴影贴图，深度测试附件仅在该通道内使用。方向光默认开启，使用一张 4096×4096 贴图覆盖全场景，包含画面外的投射物。光空间对齐到纹素，写入时按斜率偏移，采样时对四个深度比较结果做双线性过滤。特大场景中近处阴影的精度会受全场景范围影响。

编辑器 **Debug → Directional shadows** 可实时对比投影，仅影响当前会话。要保存默认值，可在 `GlobalRenderingRes` 指向的 JSON 中把 `directional_light.cast_shadows` 设为 `true` 或 `false`。旧文件省略该字段时沿用开启状态。C++ 使用 `RenderSystem::setDirectionalShadowsEnabled(bool)`。

在 **Assets** 搜索并双击 [point_light.object.json](asset/objects/environment/point_light/point_light.object.json)，在 **Inspector** 调整位置、RGB 光通量与投影开关。也可以在带有 Transform 的对象上配置如下组件。

```json
{"$typeName":"PointLightComponent","$context":{"flux":{"x":250,"y":140,"z":55},"cast_shadows":true}}
```

- 点光源按当前层和视锥筛选，前向和延迟管线共用可变长灯光缓冲区。[分簇](source/runtime/function/render/light_clusters.cpp) 将视野划分成 16×9×16 个区域，每个像素只遍历所在区域的灯。索引超出缓冲区范围时遍历所有可见灯。灯表本身仍受每帧上传空间与设备存储缓冲区范围限制。
- [点光源阴影图集](source/runtime/function/render/point_shadow_atlas.h) 大小为 3072×2048，每盏灯绘制六个方向，无需几何着色器。根据投影请求数和预计屏幕覆盖范围分配图块，每面边长 32 至 512 像素。全部使用最小尺寸时可容纳 1024 盏，未分到图块的灯仍参与照明。静态图块可跨帧复用，灯的位置、范围或相关投射物变化时重绘。**Debug → Point light shadows** 可切换投影并查看可见灯数、图块分配和重绘统计。

Vulkan 后端要求同一队列族支持图形和计算，呈现可使用独立队列。macOS 默认用 MoltenVK 直接绑定资源，避免缩放时读取旧的附件。启动前显式设置的 `MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS` 会保留。

### 添加渲染通道

1. 跨帧缓冲的工作在 [FrameResource](source/runtime/function/render/frame_graph.h) 中定义资源版本，在 `RenderPipeline::buildGraphs` 注册输入、输出、执行函数及可选的尺寸重建函数。每个版本只有一个写入者。把输出接入后续节点或加入最终输出列表，否则该节点会被裁剪。
2. 相机内的新效果在 `makeMainCameraGraph` 声明生产者、附件槽位和读取方式。单像素输入用 `Read::Input`，邻域采样用 `Read::Sample`，保留原值并写回同一颜色或深度附件用 `Read::Load`。依赖跨越渲染通道时声明 `Import` 和 `Export`。图会推导子通道依赖、保留附件、存储方式及用途，并移除无用槽位。
3. 通过 `graph.subpass(id)` 创建管线，用 `inputView(id, index)` 绑定输入，在 `MainCameraPass::drawFrame` 注册绘制，并在尺寸重建时刷新描述符。复用槽位前须保证旧值已经读完。当前由开发者指定可复用的槽位，跨提交信号量和独立计算、复制命令的屏障由后端维护。
4. 运行 [RenderGraphSmoke](source/test/render_graph_smoke.cpp) 检查排序、裁剪、读写冲突与导出。macOS 安装 Python 3.8+ 和 Vulkan SDK 截图层后，`EditorSmoke` 会比对缩放前后帧，Debug 构建还会检查同步报错。对默认视角有明显投影的场景，额外启用 `-DPICCOLO_CHECK_SHADOWS=ON`，或执行 `python3 engine/source/test/editor_frames.py ./bin/PiccoloEditor --check-shadows`，验证前向与延迟模式下打开、关闭、再打开阴影的结果。

## 编辑器操作

点击右上角的关卡名或 **File → Open Level...**，按名称或路径搜索运行目录 Assets 下的 `*.level.json`。点击目标行打开，只有一个可切换的匹配项时也可按回车。还可以在 **Assets** 双击关卡文件或右键选择 **Open Level**。试玩时先按 F5 或 Esc 停止。

有未保存的修改时，**Cancel** 保留当前编辑状态，**Discard** 放弃改动后打开目标，**Save and open** 先保存到运行目录。需要写回项目时，请先使用下方的项目发布菜单。切换成功后清空选择及场景历史，聚焦 Scene。关卡加载或环境贴图替换失败时保留原场景和历史。切换不会改写启动关卡。

编辑器通过部署目录中同项目的 `.ini` 匹配渲染配置。先检查启动配置的 `DefaultWorld`，再按文件名检查其他配置。若其世界的 `default_level_url` 或 `level_urls` 包含目标关卡，采用对应的 `GlobalRenderingRes`，同步天空、光照、调色、FXAA 和初始视角。没有匹配项时使用启动配置。

在 **Assets** 双击 `*.object.json` 创建实例，在 **Hierarchy** 双击对象聚焦。选中后在 **Inspector** 编辑属性。取消选择可调整编辑器相机，勾选 **Show interaction points** 查看当前层的触发点。

| 操作 | 快捷键或鼠标 |
| --- | --- |
| 打开关卡 | Ctrl+O，macOS 用 Cmd+O |
| 在 Scene 移动和转向 | W/A/S/D，Q 上升，E 下降，按住右键拖动转向 |
| 调视野或速度 | 滚轮调视野，按住右键滚动调移动速度 |
| 选择、聚焦、取消选择 | 左键、F、Esc |
| 平移、旋转、缩放 | T、R、C 切换工具，左键拖动轴 |
| 请求删除 | Delete 或 Backspace。角色和交互目标受保护 |
| 运行与停止 | F5 切换，运行时左 Alt 切换鼠标捕获，Esc 停止 |
| 保存、撤销、重做 | Ctrl+S、Ctrl+Z、Ctrl+Shift+Z，macOS 用 Cmd |

**Edit** 显示下一条场景撤销或重做操作。**Window → Scene History** 可查看保存点并点击跳转。创建、删除对象、变换、Inspector 可编辑字段和动画实例设置共享场景历史。一次拖动算一步；拖回原值不会丢弃重做分支。保存不清空历史，撤销回保存点会取消未保存标记。试玩和动画预览不记入历史。

场景、剧情和人物草稿各自保留最近 128 步，快捷键作用于当前文档，输入时优先交给文本框。删除对象后可恢复实例及原有排序；如果恢复所需的资源缺失，跳转会停在失败操作之前，修复资源后可重试。成功重载关卡会重置场景历史。资源相关属性改动后仍需保存并用 **File → Reload Current Level** 重建资源。

**保存范围**仅限编辑模式的当前关卡，包括实例、重力、角色名、触发器以及剧情和时段配置。对象定义文件保持原样。保存和发布前检查组件参数；例如音量超出 0–1 或相机视野不在 0° 与 180° 之间时，状态栏会指出对象与组件，原文件保持不变。停止试玩后，Lua 对浮点和布尔属性的改动会恢复到试玩前的编辑值。

**Reload Current Level** 会重新读取同路径的网格、材质贴图和动画资源。网格为空、索引越界或蒙皮绑定数量不符时，切换或重载会中止并保留原关卡。

- **Save Current Level** 只写运行目录，部署版通常为 `bin/asset/level/`。
- 定义了 `PICCOLO_GAME_SOURCE` 的构建还提供 **File → Save Level to Project and Publish**，先写项目中已存在的 `asset/level/*.json`，再写运行副本。两次写入独立，若第二次失败请检查两处文件。

### 角色动画

点 **Hierarchy** 搜索框右侧的人形按钮，只列出带动画的对象。双击角色聚焦，在 **Inspector → Animation** 预览和编辑，无需进入试玩。点 **Hide axes** 隐藏遮挡角色的变换轴，点 **Show axes** 或按 T、R、C 恢复。

- **Preview** 不写入关卡。点 **Idle / Walk / Run** 单独看一个动作，或拖 **Gait** 连续混合（0 待机、1 行走、2 跑步）。拖时间轴会暂停，**< / >** 逐帧查看；负倍速倒放。时间轴以独奏层或当前权重最大的层为准。**Reset**、切换对象或进入试玩会结束临时预览。
- **Instance settings** 的改动即时生效，保存关卡后只覆盖当前实例。展开动作可换 **Clip**，调整时长（秒）、相对权重和起始偏移；**Start** 是所有层共用的起始位置，和偏移都按一个周期的比例填写。**Binding** 可选骨骼映射和遮罩。资源加载失败时保留原动作并在状态栏提示。
- 关闭 **Locomotion** 后，各层按各自时长循环，可用 **Duplicate / Remove** 增删层。恰好三层时可启用 **Locomotion**，顺序固定为待机、走、跑；走跑共用行走的起始偏移和步伐相位。

## 编写 EnTT 组件

每个 [Level](source/runtime/function/framework/level/level.h) 持有一份 EnTT registry。`GObject` 提供实体句柄和资源信息，组件由 registry 持有。用 `object.tryGetComponent<T>()` 访问单个组件，用 `level.view<T, U>().each(...)` 批量处理。删除对象或重载关卡后应重新查询，避免沿用旧指针和实体 ID。

在 `engine/source/runtime/function/framework/component/` 下新增独立的 `.h` 文件。构建时 `PiccoloPreCompile` 扫描头文件并生成反射、序列化及 [ComponentMeta](source/runtime/function/framework/component/component_meta.hpp) 注册代码。无需手改 `source/_generated/`。

```cpp
#pragma once
#include "runtime/function/framework/component/component.h"

namespace Piccolo
{
    REFLECTION_TYPE(TimerComponent)
    CLASS(TimerComponent : public Component, WhiteListFields, WhiteListMethods)
    {
        REFLECTION_BODY(TimerComponent)
    public:
        META(Enable)
        float m_duration {1.f};
        META(Enable)
        void restart() { m_elapsed = 0.f; }
        bool validateResource() const override { return m_duration > 0.f; }
        void tick(float dt) override { if (m_elapsed < m_duration) m_elapsed += dt; }
    private:
        float m_elapsed {0.f};
    };
}
```

将 `{"$typeName":"TimerComponent","$context":{"duration":2}}` 加入对象定义的 `components` 或关卡对象的 `instanced_components`。同一数组内类型必须唯一。实例按类型覆盖整个组件，省略的字段取 C++ 默认值。继承组件发生变化后，保存时变为实例覆盖。

- 白名单模式下，`META(Enable)` 标出可序列化字段和可反射调用的无参方法。示例只保存 `duration`，Lua 可用 `invoke(GameObject, "TimerComponent.restart")` 重置计时。
- `validateResource()` 在反序列化后和保存实例覆盖前执行。可重写 `resourceConstraint()` 说明失败原因。需要变换时声明 `static constexpr bool requires_transform = true;`。关卡校验通过后，每个对象先初始化 Transform，再调用其余组件的 `postLoadResource()`。重写时调用基类方法以保存父对象引用。
- 用 `static constexpr ComponentPhase phase = ComponentPhase::Gameplay;` 选择阶段。全关卡依次运行 **Transform → Movement → Gameplay（默认）→ Animation → Render**，同阶段按类型名排序。编辑模式默认只更新 Transform、Animation 和 Mesh 三类组件。

## 层、交互和相机

给对象添加 `{"$typeName":"WorldLayerComponent","$context":{"alternate":true}}` 即归入 B 层，`false` 归入 A 层，无此组件则两层共享。Scene 的 **Side A / Side B** 或 `Level::setAlternateLayer(bool)` 可切换层。隐藏层会关闭网格、刚体和音源，暂停目标门的运动与计时。自定义脚本仍会执行，需要自行判断层。停止运行后恢复 A 层。

在关卡中指定 `character_name`，并将下例加入 `triggers` 数组。角色和目标都应有唯一名称及 Transform。

```json
{
  "id": "gate", "center": {"x": 2}, "radius": 1.8,
  "prompt": "开门", "reverse_prompt": "关门", "target": "Gate",
  "offset": {"z": 2}, "duration": 0.45, "auto_close_delay": 3
}
```

运行时按 E 操作范围内最近的有效触发点。未配置外部交互脚本的旧 `target` 对象会自动补上 DoorComponent。省略 `target` 可产生 Inspect 事件，`alternate_only: true` 限制在 B 层。用 `Level::getInteractionEvents()` 读取当前帧事件，下一帧开始时清空。详见 [InteractionSystem](source/runtime/function/interaction/interaction_system.cpp)。

第三人称相机的 `camera_res.parameter` 使用 `ThirdPersonCameraParameter`。在其 `$context` 设置 `occlusion_fade_radius`（默认 1，单位为目标处的世界长度），并在遮挡物的 `MeshComponent.$context` 设置 `fade_when_obstructing` 为 `true`。相机与角色之间的对应网格会局部抖动渐隐，相机探测跳过同实体刚体，角色碰撞仍有效。未标记的实体墙仍会推近镜头。半径设为 0 可关闭渐隐。见 [相机关卡示例](source/test/camera_occlusion_smoke.cpp)。

### Lua 交互

目标对象可添加 `{"$typeName":"LuaComponent","$context":{"script_file":"asset/scripts/piano.lua"}}`。关卡加载时执行一次脚本，靠近并按 E 时调用 `on_interact(id, open)`。脚本可以通过 `play_clip(path)` 在本对象的 AudioSourceComponent 播放指定片段。音源建议设置 `play_on_start: false`。片段路径只用于本次播放。原有内联 `lua_script` 仍每帧执行。

没有 DoorComponent 的脚本目标会发出 Inspect 事件。带 DoorComponent 的脚本目标通过返回布尔值请求开门或关门，保留当前状态可以拒绝操作，防夹和自动关闭由引擎处理。没有外部脚本的滑门仍按 E 切换。

### Lua 落脚事件

启用 **Locomotion** 的角色可在 `script_file` 中定义 `on_footstep(side, gait, landed)`，不必实现 `on_interact`。`side` 为 `"left"` 或 `"right"`，分别对应走跑共用周期的 0 和 0.5；`gait` 从 0（待机）到 2（跑步）；`landed` 仅在跳跃着地时为真。用 `play_clip(path)` 在当前角色的音源上播放，关闭 `play_on_start`，需要距离衰减时开启 `spatial`。

只在运行时正向播放时触发，静止、腾空、暂停、拖动时间轴和倒放不会产生步伐声。单帧跨过多个落脚点时只通知最近一次，不补播积压的音效。

## 音频

将下列组件加入带 Transform 的对象，音频路径相对 `BinaryRootFolder`。项目中的 `asset/` 会随编辑器构建复制到运行目录。

```json
{
  "$typeName": "AudioSourceComponent",
  "$context": {
    "clip": "asset/audio/wind.wav", "play_on_start": true,
    "loop": true, "volume": 0.5, "spatial": true
  }
}
```

音源在运行模式激活，音量范围为 0–1。`spatial` 默认关闭，开启时跟随 Transform，监听点跟随相机。C++ 可调用组件的 `play()`、`stop()`、`setVolume()` 和 `isPlaying()`。Lua 可用 `invoke(GameObject, "AudioSourceComponent.play")` 或对应的 `stop`，请按事件调用，每帧重播会从头开始。

独立音效可在游戏线程调用 `g_runtime_global_context.m_audio_system->play(path, loop, volume, position)`，省略位置可播放二维音效。用返回的句柄调节音量、位置或停止，0 表示失败。

[AudioSystem](source/runtime/function/audio/audio_system.h) 通过 miniaudio 按需打开系统输出设备。请使用 UTF-8 路径，Windows 内部转为宽字符。设备不可用时不会自动切到静音后端，调用 `clear()` 后可重新尝试。无声卡环境可用 `AudioSystem::Output::Offline` 和 `mix()` 获取 48 kHz 双声道交错浮点采样，参见 [AudioSmoke](source/test/audio_smoke.cpp) 和 [AudioSourceSmoke](source/test/audio_source_smoke.cpp)。
