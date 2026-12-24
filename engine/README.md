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

## 环境与时段

全局渲染配置可选 `environment_url`、`start_hour` 和 `secondary_profile`。后者只取另一套天空和辐照贴图，不递归载入场景。`reverse_blend` 适用于互换主、副贴图的入口。未设置环境资源时保留静态光照。游戏用 `RenderSystem::setEnvironmentHour` 提交带小数的小时值，`resetEnvironmentHour` 恢复配置初值。

- [环境资源](source/runtime/resource/res_type/global/global_rendering.h) 的 `keys` 按 `[0,24)` 小时递增，跨午夜循环。`direction` 指向光源，`direct`、`ambient`、`sky_tint`、`fog_color` 为线性 RGB 向量（x/y/z），`blend` 混合两套天空、反射和辐照度，`sun_disk` 控制日晕，`lamps` 缩放点光源。仅当自发光网格均为覆盖层时启用 `fade_emissive_overlays`，它们不投影并随灯光淡入。
- `fog_start` 指定清晰近景距离，`aerial_density` 为远景空气消光系数，`density` 是时段关键帧在 `fog_height` 高度的雾密度，随高度按 `fog_falloff` 指数衰减。距离单位为米。前向与延迟渲染都支持。
- 延迟渲染的 `ao_radius`、`ao_bias` 以米计，`ao_max_pixels` 限制屏幕半径，`ao_strength` 控制间接光遮蔽强度。半径为 0 时关闭 SSAO。
- `wind` 取水平向量，长度表示强度（0–1）。OBJ 中 `o wind` 的第三个 `vt` 分量为局部最大位移：正数摇摆、负数飘动、0 固定。主相机、拾取、日照和点光源投影使用同一风场，不移动碰撞体。

## Render Graph 与阴影

渲染图在管线初始化时编译。游戏和编辑器共用同一套场景渲染与后处理。分离的 Scene 窗口和主窗口都使用最终调色或抗锯齿后的场景图。

- [帧图](source/runtime/function/render/render_pipeline.cpp) 从最终输出回溯，依次安排交换链取图、界面布局、可见性计算、方向光与点光源阴影、主相机、调试绘制、提交和呈现、副窗口、粒子碰撞图复制及模拟。获取图像失败时停止本帧，交换链尺寸变化时按依赖顺序重建。拾取使用单独的按需图，绘制对象 ID 后只读回一个像素。
- [主相机子图](source/runtime/function/render/passes/main_camera_graph.cpp) 将同一帧缓冲内的 G-buffer、延迟光照、前向光照、色调映射、调色、可选 FXAA、UI 和合成编译成 Vulkan 子通道。前向模式在前向光照节点提交不透明几何，沿用前两个子通道的清屏操作。游戏关闭 `enable_fxaa` 时总数从 8 个减至 7 个。编辑器保留 8 个子通道，关闭 FXAA 时直接复制颜色，切关时无需重建 ImGui 后端。
- [阴影子图](source/runtime/function/render/passes/shadow_pass.cpp) 为每类光源各建一个节点，导出 R32 浮点阴影贴图，深度测试附件仅在该通道内使用。方向光默认开启，使用一张 4096×4096 贴图覆盖全场景，包含画面外的投射物。光空间对齐到纹素，写入时按斜率偏移，采样时对四个深度比较结果做双线性过滤。特大场景中近处阴影的精度会受全场景范围影响。

编辑器 **Debug → Directional shadows** 可实时对比投影，仅影响当前会话。要保存默认值，可在 `GlobalRenderingRes` 指向的 JSON 中把 `directional_light.cast_shadows` 设为 `true` 或 `false`。旧文件省略该字段时沿用开启状态。C++ 使用 `RenderSystem::setDirectionalShadowsEnabled(bool)`。

### 导出渲染图

编辑器选择 **Debug → Export render graph (JSON)**，在运行资源根目录生成 `render-graph.json`（通常为 `bin/render-graph.json`）。再次导出替换同名快照；需要对比时先另存。也可在渲染线程调用 `RenderSystem::exportRenderGraph(path)` 指定已有目录下的文件，返回值表示是否写入成功。

```sh
python3 engine/tools/render_graph.py bin/render-graph.json | dot -Tsvg -o render-graph.svg
python3 engine/tools/render_graph.py bin/render-graph.json --graph camera --sync | dot -Tsvg -o camera.svg
```

转换脚本只需 Python 3.8+，生成 SVG 需 Graphviz。实线是资源依赖，`--sync` 叠加虚线同步边。快照是已裁剪的执行计划，不是 GPU 计时或当帧实际绘制记录；关闭阴影、旁路 FXAA 或按需拾取时，已编译节点仍可能存在。

版本 1：`settings` 记录管线和开关；`frames.display` 与 `frames.picking` 分别记录主帧、拾取的执行顺序和最终输出。`renderGraphs` 包含 `camera`、`DirectionalShadow`、`PointShadow`、`overlay`、`ids`。每张图的 `edges.from/to` 使用该图的执行序号 `index`，不是符号 `id`；子通道用写入者和逻辑 `slot` 共同标识资源版本。`attachments.index` 是压缩后的帧缓冲索引，`exports` 把帧资源名映射到逻辑槽。`dependencies` 保存 RHI 同步掩码和 `external` 端点。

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

构建鸣坂项目时，可在 **Window → Character Studio** 或 Hierarchy 的人物右键菜单打开[人物工具](../game/README.md#在编辑器里制作人物)，调整外观并保存、另存为可复用的人物资产。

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

## 剧情工作台

关卡 `story_url` 指向项目 `asset/` 下的剧情 JSON。编辑模式打开 **Window → Story Studio 剧情工作台**。建议把状态 ID 当作稳定的章节书签，例如 `april19.phone`，显示给玩家的内容写在台词和目标里。

1. 在「人物与图鉴」登记人物、任务、线索和物品。场景居民 ID 使用关卡实例名，图鉴按 ID 引用，名称可以改。
2. 在「剧情」创建或复制状态。设置起点、当前目标、目标人物、进入状态的效果和说话人。可按台词、ID 和目标搜索，查看指向此状态的分支，沿链接跳转并返回。选项条件全部满足才可选；「接续」可让下一位说话人直接开口。无本地台词时仅借用起点的文本，不会重复发奖励。
3. 「地图与事件」将调查点 ID 连到目标状态。交互事件只在当前状态有效，适合防止提前调查跳过委托。在「时间与日程」指定起始日期、每分钟实际秒数（0 为手动推进）和定时事件。`HH:MM` 每日触发，`YYYY-MM-DD HH:MM` 只触发一次；同时到达按列表顺序检查条件。日程及其目标状态禁止再次推进时间。
4. 选「试演草稿」在内存中交谈、选择、触发事件或推进时间，检查不同路线的结果。试演不覆盖玩家进度。校验通过后保存并发布，再重新进入试玩。支持撤销、重做和未保存保护。外部文件已变化时不会覆盖。无游戏源目录的构建仅能写运行副本。

下面是可直接作为 `story_url` 使用的最小示例，场景需放置名为 `Nao` 的居民并配置调查点 `piano_main`：

```json
{
  "clock":{"start":"1996-04-06 16:50","seconds_per_minute":6},
  "residents":{"Nao":{"label":"奈绪"}},
  "quests":{"listen":"去听琴声"}, "clues":{"sound":"一声琴响"}, "items":{"note":"便条"},
  "initial":"meet",
  "states":{
    "meet":{"Nao":{"text":"去试试那架琴吗？","choices":[{"text":"好","next":"look"},{"text":"稍后"}]}},
    "look":{"objective":"调查钢琴","effects":{"quests":{"listen":"active"}},"events":{"piano_main":"return"}},
    "return":{"effects":{"clues":["sound"]},"Nao":{"text":"听到了？","choices":[
      {"text":"是的","when":{"clues":["sound"]},"next":"end"}]}},
    "end":{"effects":{"quests":{"listen":"completed"},"items":{"note":1}},"Nao":{"text":"收好这张纸。"}}
  },
  "schedules":[{"id":"bell","at":"17:00","effects":{"flags":{"after_school":true}}}]
}
```

`when` 支持 `flags` 布尔标记、`quests` 状态（`active`、`completed`、`failed`）、`clues` 列表、`items` 最低数量。`effects` 使用相同分类，物品为增减量，另可用 `minutes` 推进时间。按台词、所选选项、目标状态的顺序结算，余额不足不执行。`continue_with` 指定接续人物。重复进入同一个状态也执行进入效果，一次性奖励应放在单向分支或加标记条件。

[StoryRuntime](source/runtime/function/story/story.h) 可脱离窗口和场景独立运行；`snapshot` 和 `restore` 保存剧情进度，不保存剧情正文。游戏在关卡完成首个运行帧后使用 [StorySaves](source/runtime/function/story/story_saves.h) 同步保存当前关卡的玩家、动画角色、门和世界层。恢复后重新规划居民路线，不恢复临时音频、逐帧动画或 Lua 虚拟机内存。

### 角色日历

打开「剧情工作台 → 角色日历」，选择人物、星期栏中的日期，拖动时间条，添加时段。默认仅所选日期生效、持续一小时。重复规则可改为按星期或每天；修改重复规则会影响所有匹配日。要只改某一次，先选中重复规则，再用「复制到当天」建立优先级更高的单日安排。「全部规则」可找回不在当前周的安排。

当日卡片按时间排列，蓝色为常规安排，绿色为专属对话，橙色为带特殊剧情的安排。相同时段按编号从小到大检查，首条满足条件的安排生效，可调整优先级。时间为 `HH:MM`，含开始不含结束，同刻表示从该时刻起的完整一天。跨午夜按开始日判断，例如周六 22:00–02:00 包含周日凌晨 1 点。未命中时按原配置漫步。

- 原地停留、自由漫步、回出生点、前往指定点、循环巡逻。路点使用场景绝对 XY 坐标（米），可从场景物体取点，拖动数字或用 Ctrl 点击精确输入。检查路线图与顺序，巡逻的停留时间以真实秒计。移动在角色原楼层内寻路，受阻会重新规划；不自动上下坡或切换关卡。
- 「正在做什么」和「地点名称」用于描述，实际移动由「地点与行为」中的行为与路点控制。「对话」可沿用剧情、设置专属台词和分支，或禁止普通交谈。专属台词覆盖该时段主线对话；不要覆盖任务所需的交谈。剧情明确指定的接话仍读剧情台词。
- 「特殊剧情」限定来源状态（可选）、任务、物品、线索和标记。玩家主动交谈且条件满足时，优先显示特殊台词；确认后才执行效果并进入目标状态，可衔接该状态的演出。条件不满足时回到普通对话。需要定时自动发生的事件请用「时间与日程」。
- 时间条只查询，不推进剧情。条件取开局或上次试演结果。「从开局试演到此刻」从头计算定时事件并尝试和所选人物交谈，不模拟玩家此前的任务选择。结束试演后可查看新条件对排班的影响。时段 ID 用于读档，建议不改 ID，只改名称和时间。

### 演出时间轴

在「演出时间轴」新建演出，设置总秒数，点空白定位，按轨道添加片段。拖动色块改起始时间，检查器可精确输入。同一秒按片段顺序执行，上移、下移可调整顺序。回「剧情」为状态指定「进入时演出」。静音预览只采样参数；用关卡试玩查看实际场景。进入状态时先结算剧情效果，播放中暂停剧情时钟，读档不会重发奖励。

- **走位**：选择人物或 `$player`，终点为世界 XYZ，按持续秒数直线移动。可取选中物体位置。演出走位不寻路，请用连续片段绕开障碍，落点放在有效地面。
- **镜头**：可复制场景镜头。第一段直接切换，其后可在两个机位、目标与水平视角之间插值。持续 0 秒为硬切。
- **动作**：使用角色已有动画层（从 0 计），在片段期间循环采样；同一角色的动作不能互相重叠，可以和走位同时播放。
- **音效**：填现有 `asset/` 下的音频路径和音量，指定人物时按事件发生位置播放。演出动作不自动重复触发脚步。
- **黑屏**：不透明度从当前值过渡到 0（透明）或 1（黑屏）。**对话**：指定说话人或留空作旁白，停在此处等待确认；字幕显示在黑屏上方。

## 游戏界面

游戏用 [GameCanvas](source/runtime/function/ui/game_canvas.h) 的逻辑像素、文本测量、图元和作用域裁剪绘制界面。布局、输入和翻页由游戏控制；编辑器仍用 ImGui 控件，当前画布后端复用其字体和绘制列表。

## 小地图

[MinimapView 与 MinimapCanvas](source/runtime/function/ui/minimap.h) 在游戏画布上叠加北向地图，无需第二台相机。传入世界 XY 范围、屏幕绝对坐标范围、跟随点和缩放倍数。1 倍显示全图，更高倍数跟随目标并在边界停下。用 `area` 依次绘制地块，`dot` 标地点，`arrow` 标朝向，`beacon` 将远处目标限制在视口边缘。画布离开作用域会恢复外层裁剪。区域、配色和剧情标记由游戏提供。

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

角色的 `PhysicsControllerConfig.ground_clearance` 默认为 0，沿用平地落点。设为正值后，角色在缓坡上跟随刚体表面，起跳后也按实际地面落地。该值为角色脚底相对碰撞面的间隙，鸣坂市为 0.03 米。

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
