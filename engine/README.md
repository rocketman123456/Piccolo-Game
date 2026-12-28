# Piccolo 引擎开发指南

> 原版技术资料。文中的构建目录与命令均相对[归档工程根目录](../archive/piccolo/)。[返回游戏设计入口](../README.md)

## 构建和测试

在仓库根目录执行。需要 CMake 3.19+、C++17 和 C 编译器。[反射生成器](source/meta_parser/README.md) 还会调用本机的 `clang++` 导出 JSON 语法树，可用 `-DPICCOLO_CLANGXX=/path/to/clang++` 指定路径。macOS 可直接使用 Xcode 自带的版本，Windows 可安装 Visual Studio 的 LLVM 工具。无需编译 LLVM 或部署 libclang。以下命令只构建引擎、编辑器和引擎测试。

```sh
cmake -S . -B build-engine -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DPICCOLO_GAME_DIR= -DPICCOLO_BUILD_TESTS=ON
cmake --build build-engine --config Debug --parallel 4
cmake -E chdir build-engine ctest -C Debug --output-on-failure
./bin/PiccoloEditor
```

Windows 启动 `bin\PiccoloEditor.exe`。编辑器读取可执行文件旁的 `PiccoloEditor.ini`，从 `DefaultWorld` 进入默认关卡。新配置省略 `-DPICCOLO_GAME_DIR=` 时，若仓库内有 `game/shared/asset` 和 `game/shared/configs`，CMake 默认使用该项目。各构建目录共用仓库的 `bin/` 和生成代码，**重新构建前请保留仅存于运行目录的关卡改动**。

加 `-DPICCOLO_EDITOR_GPU_TESTS=ON` 可注册需要窗口和 Vulkan 设备的 `EditorSmoke`。[Vulkan SDK 配置](../Piccolo.md#快速开始)适用于三个平台。macOS 安装截图层与 Python 3.8+ 后还会注册 `PointLightSmoke` 与 `LevelSwitchSmoke`，使用临时关卡检查第 20 盏灯的投影和切换关卡前后的画面。`-DPICCOLO_JOLT_METAL=ON` 单独启用 Apple 平台的 Jolt Metal 计算测试，编辑器仍使用 Vulkan。

`--smoke-test` 使用隐藏窗口，仍需可用的显示服务。Debug 构建安装验证层后，`EditorSmoke` 会检查 Vulkan 同步错误；验证错误会使测试失败，普通警告保留在日志中。Linux Debug CI 通过 `-DPICCOLO_REQUIRE_VALIDATION=ON` 让无截图层的冒烟测试在缺少验证层时失败。

## 运行时源码阅读路线

第一次读源码，建议先在 [`PiccoloEngine::tickOneFrame`](../archive/piccolo/engine/source/runtime/engine.cpp) 下断点，跟一帧，再回头看启动。`run()` 是引擎自带的循环；宿主也可以自己调用 `tickOneFrame`，传入秒数。两条路径共用同一套更新顺序。

### 一帧里谁先读、谁后写？

1. **窗口和时间。** 先收取窗口事件，再把帧间隔限制在 `0.000001` 到 `0.1` 秒。逻辑、渲染和 FPS 平滑计算用的都是这个值，不能用显示的 FPS 反推一次长卡顿的实际时长。
2. **输入和世界。** `logicalTick` 更新输入，再进入 [`WorldManager::tick`](../archive/piccolo/engine/source/runtime/function/framework/world/world_manager.cpp)。启动时只记下默认世界路径；还没有活动关卡时，才读取世界资源并切到默认关卡。
3. **关卡和组件。** [`Level::tick`](../archive/piccolo/engine/source/runtime/function/framework/level/level.cpp) 先处理编辑／运行模式切换，同步当前层的声音、网格和碰撞，再处理交互。随后按类型更新组件、提交点光源、更新运行中的角色，最后推进物理场景。交互脚本可以立即播放声音，所以层同步必须早于交互。
4. **游戏回调。** `setAfterWorldTick` 注册的回调可以读档或切关。调试绘制在回调之后重新读取活动关卡。需要访问新场景时，不要沿用回调前取得的对象或组件指针。
5. **音频和渲染。** 音频优先读取逻辑侧刚提交的视图；没有新视图时使用渲染相机。随后交换缓冲区，[`RenderSystem::tick`](../archive/piccolo/engine/source/runtime/function/render/render_system.cpp) 消费请求、推进风场，再调用渲染管线。

### 从关卡 JSON 追到运行时对象

以一个覆盖了预制体属性的对象为例：

- **准备。** `Level::load` 在本次加载中按路径复用预制体定义。`stageObject` 创建 EnTT 实体，[`GObject::prepareComponents`](../archive/piccolo/engine/source/runtime/function/framework/object/object.cpp) 合并定义与实例覆盖。此时能查到组件，不代表它已经创建了物理或渲染资源。
- **激活。** 角色和触发器目标校验通过后，关卡创建物理场景，再逐个调用 `activateComponents`。同一对象先初始化 `TransformComponent`，其他组件才能读取它的初始姿态。
- **保存。** `GObject::overrideOf` 比较组件当前值与继承基线。未改动的继承组件不写入实例；局部修改写 `$edit`，完整的实例组件写 `$context`，移除继承组件写 `$remove`。因此被移除的组件仍保留绑定记录，但在 EnTT 中没有实例。

**切关失败时从哪里查？** `WorldManager::switchLevel` 会暂时把候选关卡设为活动关卡，让激活中的组件找到正确的物理场景。旧关卡此时仍在。候选关卡或指定的渲染配置加载失败时，先清理候选场景，再恢复旧关卡、逻辑侧提交队列和粒子发射器编号。只有成功后才卸载旧关卡。

### 资产能找到，为什么读不进组件？

1. 在 [`AssetManager::getFullPath`](../archive/piccolo/engine/source/runtime/resource/asset_manager/asset_manager.cpp) 区分普通路径和 `asset://`。后者通过资产注册表解析，未知 ID 返回空路径。注册表记录资产地址，不缓存反序列化后的对象。
2. 文件能读到时，沿 [`loadAsset`](../archive/piccolo/engine/source/runtime/resource/asset_manager/asset_manager.h) 进入 [`Serializer`](../archive/piccolo/engine/source/runtime/core/meta/serializer/serializer.h)。字段缺失时保留原值；字段存在但类型或数值不合法时，检查加载日志。材质还要经过[模板合并与范围校验](../archive/piccolo/engine/source/runtime/resource/asset_manager/material_asset.cpp)，最终值不一定来自当前文件。
3. 多态对象创建失败时，核对类型名和[反射注册表](../archive/piccolo/engine/source/runtime/core/meta/reflection/reflection.cpp)。访问器借用注册表里的函数表，注销类型后不能继续调用。新增字段时不要手改生成代码，也不要重排 [`reflection.h`](../archive/piccolo/engine/source/runtime/core/meta/reflection/reflection.h) 中生成代码按位置访问的函数表。

写回与移动是两条路径：`writeJson` 先写 `.saving` 再重命名；[资产移动](../archive/piccolo/engine/source/runtime/resource/asset_manager/asset_move.cpp) 则先核对各目录中的资产身份，再按每个位置已完成的链接和删除操作回滚失败的移动。

### 路线可通，角色为什么走不过去？

先对照 [`CharacterController::canTraverse` 和 `move`](../archive/piccolo/engine/source/runtime/function/controller/character_controller.cpp)。前者只检查场景障碍，后者还考虑居民。因此路段可通，不代表当前没有人挡路。角色位置表示脚点，不是胶囊中心；检查台阶和斜坡时，把碰撞扫掠与落脚探测分开看。

再看 [`MotorComponent`](../archive/piccolo/engine/source/runtime/function/framework/component/motor/motor_component.cpp) 如何把输入换成期望位移，以及碰撞修正后如何判定落地。起跳时锁定水平运动，`justLanded()` 只在落地那一帧有效。若编辑后碰撞范围与模型不符，检查 [`PhysicsScene`](../archive/piccolo/engine/source/runtime/function/physics/physics_scene.cpp) 中的形状创建：缩放已写入子形状，只更新位置和旋转不会改变碰撞体大小。

### 动画状态已切换，姿势为什么还没变？

先看 [`AnimationComponent::tick`](../archive/piccolo/engine/source/runtime/function/framework/component/animation/animation_component.cpp)。它先平滑步态、推进状态机，再更新播放相位、采样姿势和处理脚步事件。`advanceMachine` 不会在一次更新中连续穿过多个状态。`samplePose` 优先采用独奏层，其次才是状态机过渡、步态混合和原始权重。排查行走转跑步时的滑步，注意跑步层跟随行走层的步幅相位。

再看[骨架加载](../archive/piccolo/engine/source/runtime/function/animation/animation_loader.cpp)和 [`Skeleton::applyPose`](../archive/piccolo/engine/source/runtime/function/animation/skeleton.cpp)。骨骼存放在扁平数组里，父骨骼必须排在子骨骼之前，才能一次遍历算出世界变换。传给渲染器的关节编号从 1 开始，0 留给无绑定顶点；排查蒙皮错位时不要直接把骨骼数组下标当成关节编号。

### 常用排查入口

| 现象 | 先看哪里 | 要确认的条件 |
| --- | --- | --- |
| 启动或退出时服务不可用 | [`RuntimeGlobalContext`](../archive/piccolo/engine/source/runtime/function/global/global_context.cpp) | 世界最后初始化、最先清理；组件释放资源时物理和渲染服务仍应可用。`hidden` 仍创建窗口和渲染设备，不等同于无 GPU。 |
| 组件存在但没有更新 | [`ComponentMeta::schedule` 和 `tickAll`](../archive/piccolo/engine/source/runtime/function/framework/component/component_meta.cpp) | 先按阶段、再按类型名排序，不按对象逐个跑完所有组件。编辑模式还会检查 `g_editor_tick_component_types`。 |
| 组件更新了，画面却一直不变 | [`RenderSwapContext::isReadyToSwap`](../archive/piccolo/engine/source/runtime/function/render/render_swap_context.cpp) | 两个缓冲区只交换索引。渲染侧的可选请求必须 `reset()`，只清空内部队列仍会阻止下一次交换。 |
| 切层后灯光消失 | [`RenderSwapData`](../archive/piccolo/engine/source/runtime/function/render/render_swap_context.h) 和 `Level::submitPointLights` | 点光源是当前层的完整快照。空列表表示清除全部点光源，不是沿用上一帧。 |

## 环境与时段

全局渲染配置可选 `environment_url`、`start_hour` 和 `secondary_profile`。后者只取另一套天空和辐照贴图，不递归载入场景。`reverse_blend` 适用于互换主、副贴图的入口。未设置环境资源时保留静态光照。游戏用 `RenderSystem::setEnvironmentHour` 提交带小数的小时值，`resetEnvironmentHour` 恢复配置初值。

- [环境资源](../archive/piccolo/engine/source/runtime/resource/res_type/global/global_rendering.h) 的 `keys` 按 `[0,24)` 小时递增，跨午夜循环。`direction` 指向光源，`direct`、`ambient`、`sky_tint`、`fog_color` 为线性 RGB 向量（x/y/z），`blend` 混合两套天空、反射和辐照度，`sun_disk` 控制日晕，`lamps` 缩放点光源。仅当自发光网格均为覆盖层时启用 `fade_emissive_overlays`，它们不投影并随灯光淡入。
- `fog_start` 指定清晰近景距离，`aerial_density` 为远景空气消光系数，`density` 是时段关键帧在 `fog_height` 高度的雾密度，随高度按 `fog_falloff` 指数衰减。距离单位为米。前向与延迟渲染都支持。
- 延迟渲染的 `ao_radius`、`ao_bias` 以米计，`ao_max_pixels` 限制屏幕半径，`ao_strength` 控制间接光遮蔽强度。半径为 0 时关闭 SSAO。
- `wind` 取水平向量，长度表示强度（0–1）。OBJ 中 `o wind` 的第三个 `vt` 分量为局部最大位移：正数摇摆、负数飘动、0 固定。主相机、拾取、日照和点光源投影使用同一风场，不移动碰撞体。

## Render Graph 与阴影

渲染图在管线初始化时编译。游戏和编辑器共用同一套场景渲染与后处理。分离的 Scene 窗口和主窗口都使用最终调色或抗锯齿后的场景图。

- [帧图](../archive/piccolo/engine/source/runtime/function/render/render_pipeline.cpp) 从最终输出回溯，依次安排交换链取图、界面布局、可见性计算、方向光与点光源阴影、主相机、调试绘制、提交和呈现、副窗口、粒子碰撞图复制及模拟。获取图像失败时停止本帧，交换链尺寸变化时按依赖顺序重建。拾取使用单独的按需图，绘制对象 ID 后只读回一个像素。
- [主相机子图](../archive/piccolo/engine/source/runtime/function/render/passes/main_camera_graph.cpp) 将同一帧缓冲内的 G-buffer、延迟光照、前向光照、色调映射、调色、可选 FXAA、UI 和合成编译成 Vulkan 子通道。前向模式在前向光照节点提交不透明几何，沿用前两个子通道的清屏操作。游戏关闭 `enable_fxaa` 时总数从 8 个减至 7 个。编辑器保留 8 个子通道，关闭 FXAA 时直接复制颜色，切关时无需重建 ImGui 后端。
- [阴影子图](../archive/piccolo/engine/source/runtime/function/render/passes/shadow_pass.cpp) 为每类光源各建一个节点，导出 R32 浮点阴影贴图，深度测试附件仅在该通道内使用。方向光默认开启，使用一张 4096×4096 贴图覆盖全场景，包含画面外的投射物。光空间对齐到纹素，写入时按斜率偏移，采样时对四个深度比较结果做双线性过滤。特大场景中近处阴影的精度会受全场景范围影响。

编辑器 **Debug → Directional shadows** 可实时对比投影，仅影响当前会话。要保存默认值，可在 `GlobalRenderingRes` 指向的 JSON 中把 `directional_light.cast_shadows` 设为 `true` 或 `false`。旧文件省略该字段时沿用开启状态。C++ 使用 `RenderSystem::setDirectionalShadowsEnabled(bool)`。

### 从一个网格追到屏幕

**对象移动后为什么没有重新上传网格？** 从 [`RenderSystem::syncObjectPart`](../archive/piccolo/engine/source/runtime/function/render/render_scene_sync.cpp) 看起。渲染实体按对象 ID 和部件序号查找。每次同步都会更新关节数据；如果仍是同一份不可变部件列表，只更新模型矩阵就返回。换了部件列表才重新查找网格和材质 ID。首次上传会移走 CPU 网格数据，缓存里仍保留包围盒，供其他实例计算可见性。

**资源已上传，却没有绘制？** 在 [`RenderPipeline::buildGraphs`](../archive/piccolo/engine/source/runtime/function/render/render_pipeline.cpp) 的 `Visibility` 回调检查可见集合，再跟到 `Main camera`。如果连 `Visibility` 都没进入，先看 `Acquire` 是否中止了本帧。[`FrameGraph::execute`](../archive/piccolo/engine/source/runtime/function/render/frame_graph.cpp) 遇到返回 `false` 的节点会立即停止，拾取也要等下一次主帧完整执行后才可用。

**修改后处理后，为什么输入图像不对？** 区分两组编号：`subpass(id)` 把通道 ID 转成执行序号；[`RenderGraph::compactAttachments`](../archive/piccolo/engine/source/runtime/function/render/render_graph.cpp) 把使用中的逻辑附件槽转成连续的帧缓冲索引。比如裁掉 FXAA 后，后续子通道的序号会变化。查某个输入对应哪张图，用 `input(id, slot)` 取得逻辑附件槽，不要把子通道序号当成附件索引。

### 窗口缩放后，哪一帧能继续画？

从 [`VulkanRHI::initialize`](../archive/piccolo/engine/source/runtime/function/render/interface/vulkan/vulkan_rhi.cpp) 开始，先有窗口表面，才能判断设备的队列能否向它呈现。接着看 [`prepareBeforePass` 和 `submitRendering`](../archive/piccolo/engine/source/runtime/function/render/interface/vulkan/vulkan_rhi_swapchain.cpp)，注意两套独立的编号：

- **帧槽** `m_current_frame_index` 决定用哪个命令池、命令缓冲和栅栏。等上一轮提交完成后才能复用这个槽。栅栏要留到即将提交时才重置，否则跳过本帧后就没有提交能让它重新变为有信号状态。
- **交换链图像** `m_current_swapchain_image_index` 由 Vulkan 返回，决定呈现时等待哪个信号量。图形队列完成不代表呈现队列已经消费信号量，所以它跟图像走，不能用帧槽替代。

`prepareBeforePass()` 返回 `true` 表示**跳过本帧**。取图时遇到 `VK_ERROR_OUT_OF_DATE_KHR` 没有拿到图像，最多重建一次再试；`VK_SUBOPTIMAL_KHR` 则已经拿到可用图像，仍要提交以消费取图信号量，下一帧再重建。

### 热替换后，旧资源何时释放？

- **网格与材质**：看 [`replaceMesh` 和 `clearLevelAssets`](../archive/piccolo/engine/source/runtime/function/render/render_assets.cpp)。替换网格先用保留 ID 暂存新网格，上传成功后才释放旧缓冲。切关时保留编辑器坐标轴网格，网格和材质的描述符集按布局分别回收。完整清理走 `clearCachedAssets()`。
- **纹理**：同一文件可以在线性和 sRGB 缓存中各有一份。`refreshTexture()` 逐份重载，上传失败只恢复当前缓存项。成功后连暂时隐藏的材质也要更新，最后才能销毁旧图像。排查贴图错位时，对照 `uploadMaterial()`：绑定 0 是参数缓冲，绑定 1–5 依次是基础色、金属度与粗糙度、法线、环境遮蔽、自发光。
- **环境**：[`uploadEnvironment`](../archive/piccolo/engine/source/runtime/function/render/render_resource.cpp) 校验 HDR、立方体各面和调色条，再创建新图像。等旧绘制结束后一起交换环境光照和调色资源，保留采样器。若替换失败，先查日志中的文件名和尺寸，原环境仍在使用。

### 查看与导出渲染图

**Debug → Render Graph Viewer** 直接显示编译后的帧图和子通道。在左上角切换主帧、拾取、相机、阴影和叠加图。拖动画布平移、滚轮缩放，点节点或右侧读写条目追踪依赖。**Images** 按逻辑槽和执行序号展示写入、读取、采样、保留与原位更新；同一行多次写入表示复用。**Sync** 显示左侧同步边，**Barriers** 可查外部端点、阶段与访问掩码。已裁剪节点单独列出。

**Live** 每半秒刷新显示。仅在实时面板可见时采集帧图回调的 CPU 耗时（含等待，不是 GPU 时间），跳过的帧不替换上一份完整样本。关闭 Live 可冻结画面，**Capture** 单次采集，**Load** 打开旧版或新版 v1 JSON，失败保留原视图；**Export** 将当前显示的快照写入运行目录的 `render-graph.json`。

编辑器选择 **Debug → Export render graph (JSON)**，在运行资源根目录生成 `render-graph.json`（通常为 `bin/render-graph.json`）。再次导出替换同名快照；需要对比时先另存。也可在渲染线程调用 `RenderSystem::exportRenderGraph(path)` 指定已有目录下的文件，返回值表示是否写入成功。

```sh
python3 engine/tools/render_graph.py bin/render-graph.json | dot -Tsvg -o render-graph.svg
python3 engine/tools/render_graph.py bin/render-graph.json --graph camera --sync | dot -Tsvg -o camera.svg
```

转换脚本只需 Python 3.8+，生成 SVG 需 Graphviz。实线是资源依赖，`--sync` 叠加虚线同步边。快照是已裁剪的执行计划，不是 GPU 计时或当帧实际绘制记录；关闭阴影、旁路 FXAA 或按需拾取时，已编译节点仍可能存在。

版本 1：`settings` 记录管线和开关；`frames.display` 与 `frames.picking` 分别记录主帧、拾取的执行顺序和最终输出。`renderGraphs` 包含 `camera`、`DirectionalShadow`、`PointShadow`、`overlay`、`ids`。每张图的 `edges.from/to` 使用该图的执行序号 `index`，不是符号 `id`；子通道用写入者和逻辑 `slot` 共同标识资源版本。`attachments.index` 是压缩后的帧缓冲索引，`exports` 把帧资源名映射到逻辑槽。`dependencies` 保存 RHI 同步掩码和 `external` 端点。

在 **Assets** 搜索并双击 [point_light.object.json](../archive/piccolo/engine/asset/objects/environment/point_light/point_light.object.json)，在 **Inspector** 调整位置、RGB 光通量与投影开关。也可以在带有 Transform 的对象上配置如下组件。

```json
{"$typeName":"PointLightComponent","$context":{"flux":{"x":250,"y":140,"z":55},"cast_shadows":true}}
```

- 可选 `player_shadow_distance` 以米为单位，默认 `0` 不限距离。设为正数时，只有主角与灯的三维距离不超过该值才允许投影；没有主角时只照明。`cast_shadows: false` 始终关闭投影。
- 点光源按当前层和视锥筛选，前向和延迟管线共用可变长灯光缓冲区。[分簇](../archive/piccolo/engine/source/runtime/function/render/light_clusters.cpp) 将视野划分成 16×9×16 个区域，每个像素只遍历所在区域的灯。索引超出缓冲区范围时遍历所有可见灯。灯表本身仍受每帧上传空间与设备存储缓冲区范围限制。
- [点光源阴影图集](../archive/piccolo/engine/source/runtime/function/render/point_shadow_atlas.h) 大小为 3072×2048，每盏灯绘制六个方向，无需几何着色器。根据投影请求数和预计屏幕覆盖范围分配图块，每面边长 32 至 512 像素。全部使用最小尺寸时可容纳 1024 盏，未分到图块的灯仍参与照明。静态图块可跨帧复用，灯的位置、范围或相关投射物变化时重绘。**Debug → Point light shadows** 可切换投影并查看可见灯数、图块分配和重绘统计。

Vulkan 后端要求同一队列族支持图形和计算，呈现可使用独立队列。macOS 默认用 MoltenVK 直接绑定资源，避免缩放时读取旧的附件。启动前显式设置的 `MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS` 会保留。

### 添加渲染通道

1. 跨帧缓冲的工作在 [FrameResource](../archive/piccolo/engine/source/runtime/function/render/frame_graph.h) 中定义资源版本，在 `RenderPipeline::buildGraphs` 注册输入、输出、执行函数及可选的尺寸重建函数。每个版本只有一个写入者。把输出接入后续节点或加入最终输出列表，否则该节点会被裁剪。
2. 相机内的新效果在 `makeMainCameraGraph` 声明生产者、附件槽位和读取方式。单像素输入用 `Read::Input`，邻域采样用 `Read::Sample`，保留原值并写回同一颜色或深度附件用 `Read::Load`。依赖跨越渲染通道时声明 `Import` 和 `Export`。图会推导子通道依赖、保留附件、存储方式及用途，并移除无用槽位。
3. 通过 `graph.subpass(id)` 创建管线，用 `inputView(id, index)` 绑定输入，在 `MainCameraPass::drawFrame` 注册绘制，并在尺寸重建时刷新描述符。复用槽位前须保证旧值已经读完。当前由开发者指定可复用的槽位，跨提交信号量和独立计算、复制命令的屏障由后端维护。
4. 运行 [RenderGraphSmoke](../archive/piccolo/engine/source/test/render_graph_smoke.cpp) 检查排序、裁剪、读写冲突与导出。macOS 安装 Python 3.8+ 和 Vulkan SDK 截图层后，`EditorSmoke` 会比对缩放前后帧，Debug 构建还会检查同步报错。对默认视角有明显投影的场景，额外启用 `-DPICCOLO_CHECK_SHADOWS=ON`，或执行 `python3 engine/source/test/editor_frames.py ./bin/PiccoloEditor --check-shadows`，验证前向与延迟模式下打开、关闭、再打开阴影的结果。

## 编辑器操作

### 从编辑器操作追到场景变更

- **切关与热重载**：[`requestLevel`](../archive/piccolo/engine/source/editor/source/editor_commands.cpp) 先结束连续编辑，必要时弹出保存确认。真正切关在 [`EditorUI::beforeTick`](../archive/piccolo/engine/source/editor/source/editor_ui.cpp) 中执行，避免绘制界面时使旧组件和描述符失效。切换成功后才清空选择和历史；接着重新取得活动关卡，再消费资产变更。
- **撤销删除后又修改对象**：看 [`SceneHistory::replay`](../archive/piccolo/engine/source/editor/source/scene_history.cpp)。恢复对象可能产生新 ID，因此历史项共享目标，操作成功后才一起更新目标和选择。点击历史列表中的某一行会逐步撤销或重做；中途失败时停在最后一次成功的位置。
- **关卡已保存却不能退出**：`EditorUI::canClose()` 先检查剧情草稿，再检查资产工具草稿，最后检查场景修改。关卡保存点不代表其他工具的草稿也已保存。

### 工作区与快捷键

点击右上角的关卡名或 **File → Open Level...**，按名称或路径搜索运行目录 Assets 下的 `*.level.json`。点击目标行打开，只有一个可切换的匹配项时也可按回车。还可以在 **Assets** 双击关卡文件或右键选择 **Open Level**。试玩时先按 F5 或 Esc 停止。

有未保存的修改时，**Cancel** 保留当前编辑状态，**Discard** 放弃改动后打开目标，**Save and open** 先保存到运行目录。需要写回项目时，请先使用下方的项目发布菜单。切换成功后清空选择及场景历史，聚焦 Scene。关卡加载或环境贴图替换失败时保留原场景和历史。切换不会改写启动关卡。

切关时优先读取启动 INI 中 `ProjectSettings` 指向的项目 JSON。`rendering_profiles` 以关卡路径为键、渲染配置路径为值，两者都在项目资源目录内。未配置时先检查启动配置的 `DefaultWorld`，再按文件名检查同项目的其他 `.ini`。若其世界的 `default_level_url` 或 `level_urls` 包含目标关卡，采用对应的 `GlobalRenderingRes`，同步天空、光照、调色、FXAA 和初始视角。没有匹配项时使用启动配置。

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

场景、剧情、数据表、Prefab、材质和人物草稿分别维护编辑历史，快捷键作用于当前文档，输入时优先交给文本框。删除对象后可恢复实例及原有排序；如果恢复所需的资源缺失，跳转会停在失败操作之前，修复资源后可重试。成功重载关卡会重置场景历史。

**保存范围**仅限编辑模式的当前关卡，包括实例、重力、角色名、触发器以及剧情和时段配置。对象定义文件保持原样。保存和发布前检查组件参数；例如音量超出 0–1 或相机视野不在 0° 与 180° 之间时，状态栏会指出对象与组件，原文件保持不变。停止试玩后，Lua 对浮点和布尔属性的改动会恢复到试玩前的编辑值。

**Reload Current Level** 会重新读取同路径的网格、材质贴图和动画资源。网格为空、索引越界或蒙皮绑定数量不符时，切换或重载会中止并保留原关卡。

- **Save Current Level** 只写运行目录，部署版通常为 `bin/asset/level/`。
- 定义了 `PICCOLO_GAME_SOURCE` 的构建还提供 **File → Save Level to Project and Publish**，先写项目中已存在的 `asset/level/*.json`，再写运行副本。两次写入独立，若第二次失败请检查两处文件。

**Window** 菜单勾选当前打开的窗口，包括停靠在其他标签后的窗口。再次点击可关闭，未保存的修改仍需确认。正常退出时自动记录开关和布局，也可用 **Window → Save layout** 立即保存。下次启动恢复这些窗口，不恢复未保存的草稿；剧情窗口需要启动关卡配置 `story_url`。

### 角色动画

构建鸣坂项目时，可在 **Window → Character Studio** 或 Hierarchy 的人物右键菜单打开[人物工具](../game/README.md#在编辑器里制作人物)，调整外观并保存、另存为可复用的人物资产。

点 **Hierarchy** 搜索框右侧的人形按钮，只列出带动画的对象。双击角色聚焦，在 **Inspector → Animation** 预览和编辑，无需进入试玩。点 **Hide axes** 隐藏遮挡角色的变换轴，点 **Show axes** 或按 T、R、C 恢复。

- **Preview** 不写入关卡。点 **Idle / Walk / Run** 单独看一个动作，或拖 **Gait** 连续混合（0 待机、1 行走、2 跑步）。拖时间轴会暂停，**< / >** 逐帧查看；负倍速倒放。时间轴以独奏层或当前权重最大的层为准。**Reset**、切换对象或进入试玩会结束临时预览。
- **Instance settings** 的改动即时生效，保存关卡后只覆盖当前实例。展开动作可换 **Clip**，调整时长（秒）、相对权重和起始偏移；**Start** 是所有层共用的起始位置，和偏移都按一个周期的比例填写。**Binding** 可选骨骼映射和遮罩。资源加载失败时保留原动作并在状态栏提示。
- 关闭 **Locomotion** 后，各层按各自时长循环，可用 **Duplicate / Remove** 增删层。恰好三层时可启用 **Locomotion**，顺序固定为待机、走、跑；走跑共用行走的起始偏移和步伐相位。

#### 动画状态机

在 **Animation → State machine** 选择 **Create state machine**，为已有层生成状态和双向过渡。点图中状态编辑名称、从 0 开始的层号、目标、比较条件和混合秒数。**Entry** 指定初始状态。按优先级取第一条匹配的过渡；**Earlier** 提高优先级。混合期间不打断，时长为 0 时直接切换。**Return to layer blend** 删除状态机并恢复原权重。状态机只控制各层增益；启用 Locomotion 时仍保留走跑步伐同步。

`animation_res.state_machine` 的 `states` 包含 `name` 和 `layer`，`entry`、过渡的 `from` / `to` 使用状态下标。内置参数 `gait`（0–2）、`grounded`（0/1）、`time`（进入状态后的秒数）。其他参数由过渡声明，初始为 0；可在面板临时调试，或由同一对象的 Lua 调用 `set_animation_parameter("active", 1)`，也可用同名行为动作。保存场景会保留状态和过渡，不保存预览值、当前状态或混合进度。旧资源没有状态机时沿用原有混合逻辑。

### 资产与属性编辑

项目 JSON 的 `editor.commands` 可按 `open`、`save`、`undo`、`redo`、`translate`、`rotate`、`scale`、`focus`、`delete`、`play` 设置 `label` 与 `shortcut`（如 `Primary+Shift+Z`，`Primary` 在 macOS 表示 Cmd）。`editor.panels` 按窗口名设置初始可见性，例如 `{"Scene History":true}`。启动时读取，快捷键冲突会保留原配置。项目可通过 `editor.registerAssetTool` 注册多个文档工具，资源类型和窗口标题不得重复。

在 **Assets** 按名称或类型筛选，拖动资源到匹配类型的选择框。图片显示缩略图。打开 **Dependency inspector** 可点击浏览引用、反向引用和缺失路径；运行中由脚本拼接的路径无法自动推断。**Copy stable reference** 复制 `asset://<id>`。右键 **Move / rename...** 在已存在的目录之间移动项目资源，保留扩展名与身份；旧路径仍被引用时先修改引用，或在选择器里重选以换用稳定 ID。项目文件与运行副本不一致时不会覆盖。分发时需保留 `.asset-registry-*.json`，新部署会从项目复制身份表。外部改名仅在同次扫描能唯一匹配内容时保留 ID。

在 **Inspector** 选择网格、材质或音频，可按路径过滤。网格部件可新增、复制、上移和删除。属性修改、撤销和重做都先校验候选值，资源无效时保留原绑定。编辑模式下，运行目录中的模型、材质、已缓存的材质纹理和动画层文件变化会在扫描后刷新；不写入场景历史。更改骨架结构、外部 Lua 脚本或关卡本身仍需重载关卡。

在 **Inspector → Component composition** 添加、删除、恢复组件或撤销单个字段的覆盖。`ProjectSettings` 内的 `component_presets` 以组件类型、预设名、初始字段对象三层组织；「...」可直接输入初始字段。**Save as new prefab** 将当前组合保存为运行目录 Assets 下的新 `*.object.json`，不改变原实例的来源，不覆盖已有文件。编辑模式下更新对象定义会保留实例覆盖；整组数组和多态指针作为一个字段处理。

双击 `*.table.json` 打开数据表，例如 [inventory.table.json](../archive/piccolo/engine/asset/tables/inventory.table.json)。根对象中的 `schema` 定义表名、显示名和 `fields`，同名对象以记录 ID 为键。支持 `text`、`integer`、`number`、`bool`、`time`、`ref` 和 `asset`；`ref` 用 `table` 指定目标表，`asset` 用 `asset_type` 指定 `Texture`、`Mesh`、`Material` 或 `AudioClip` 等资源类型。`required`、`min`、`max` 定义约束。文本 ID 可附带 `assets` 数组，如 `["asset/people/{value}.person.json"]`，发布时逐行检查对应文件。剧情的「数据与界面」使用相同字段规则。

### Prefab Studio

在 **Assets** 右键 `*.object.json`，或选中对象后点 **Inspector → Edit prefab**。双击文件仍然创建实例。输入新路径并 **Open → Create empty prefab** 可新建。展开组件编辑字段，或用 **Raw JSON** 编辑整个条目。带网格的模板会显示可旋转的绑定姿态几何预览，不执行脚本或模拟物理。**Parent prefab** 设置单父继承，可逐级派生；字段覆盖、完整替换与隐藏组件沿用 `$edit`、`$context`、`$remove`。循环继承不会发布。

要把场景修改写回，选中对应实例，打开 **Apply selected instance overrides → Read current overrides**，用 **Apply field** 或 **Apply component** 暂存到草稿，场景里的变换不会随之写回。**Validate** 校验，**Publish** 同步到项目与运行副本。发布后仍应保存关卡，以保存其他场景修改和重新计算后的实例差异。旧关卡的整组件覆盖仍优先于模板。

### Material Studio

双击 `*.material.json`，或从 **Window → Material Studio** 输入路径，点 **Open / New → New material**。调整基础色、金属度、粗糙度、法线、遮蔽、发光和贴图。球体使用实际纹理和 CPU 光照近似预览，拖动 **Sphere rotation** 查看不同纹理区域；实际场景以发布后的环境与渲染管线为准。

选择 **Use a template** 生成 `template` 和 `overrides`；原有显式字段会成为覆盖。**Revert override** 恢复继承，**Detach** 保留当前值并解除关联。发布前校验贴图与模板链；原文件或部署副本被其他工具修改时会保留草稿而不覆盖文件。父材质变化会刷新使用它的多级实例。

## 编写 EnTT 组件

每个 [Level](../archive/piccolo/engine/source/runtime/function/framework/level/level.h) 持有一份 EnTT registry。`GObject` 提供实体句柄和资源信息，组件由 registry 持有。用 `object.tryGetComponent<T>()` 访问单个组件，用 `level.view<T, U>().each(...)` 批量处理。删除对象或重载关卡后应重新查询，避免沿用旧指针和实体 ID。

在 `engine/source/runtime/function/framework/component/` 下新增独立的 `.h` 文件。构建时 `PiccoloPreCompile` 扫描头文件并生成反射、序列化及 [ComponentMeta](../archive/piccolo/engine/source/runtime/function/framework/component/component_meta.hpp) 注册代码。无需手改 `source/_generated/`。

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

将 `{"$typeName":"TimerComponent","$context":{"duration":2}}` 加入对象定义的 `components` 或关卡对象的 `instanced_components`。同一数组内类型必须唯一。原有 `$context` 仍然覆盖整个组件，省略的字段取 C++ 默认值。修改继承组件后只保存与模板不同的字段；例如 `{"$typeName":"PointLightComponent","$edit":[{"path":["cast_shadows"],"value":false}]}` 保留模板中的光通量。路径使用序列化字段名，数组按整体覆盖。`$remove:true` 隐藏继承组件，恢复模板可取消覆盖。

Inspector 直接读取字段标注。例如 `META(Enable, Label="时长", Category="计时", Unit="s", Widget=Slider, Min=0.1, Max=60, Step=0.1)`。`ReadOnly` 禁止编辑；`AssetType` 选择资产分类；`Widget` 选择控件。需要专用交互时通过 `editor.propertyWidgets().add` 注册具名绘制函数，修改传入的候选值并返回是否改变，不要直接修改组件。

- 白名单模式下，`META(Enable)` 标出可序列化字段和可反射调用的无参方法。示例只保存 `duration`，Lua 可用 `invoke(GameObject, "TimerComponent.restart")` 重置计时。
- `validateResource()` 在反序列化后和保存实例覆盖前执行。可重写 `resourceConstraint()` 说明失败原因。需要变换时声明 `static constexpr bool requires_transform = true;`。关卡校验通过后，每个对象先初始化 Transform，再调用其余组件的 `postLoadResource()`。重写时调用基类方法以保存父对象引用。
- 用 `static constexpr ComponentPhase phase = ComponentPhase::Gameplay;` 选择阶段。全关卡依次运行 **Transform → Movement → Gameplay（默认）→ Animation → Render**，同阶段按类型名排序。编辑模式默认只更新 Transform、Animation 和 Mesh 三类组件。

## Story Studio

在编辑模式打开 **Window → Story Studio**。入口灰色时，先退出试玩，确认关卡的 `story_url` 指向项目 `asset/` 下的剧情文件。打开后先看 Home 页的开局时间和当前目标，确认选对了剧本。不需要先读 JSON。

### 五分钟上手

以街区剧本为例，先改一句台词，确认它在游戏里什么时候出现。**试演不写文件，也不改玩家存档。**

1. 在 Home 页点 **试演草稿**。开局是 1996-04-06 16:50，选「奈绪 · 唱片店」。先别选回答，点 **编辑这句台词**，工作台会打开开场 `start` 并展开奈绪的对白。也可以从首页直接点 **编辑开场**。
2. 把「台词」里的第一句改成自己的版本，点 **试演草稿**，再找奈绪。应该能读到新台词。
3. 选「我去试试」，目标会变成去刨冰店前的钢琴旁。点「重新开始」，再找奈绪选「等会儿吧」，目标会变成准备好后再找她。这两个结果是不同的**剧情状态**，也就是故事现在走到了哪一步。
4. 点「结束试演」。只想练习时，点「撤销」恢复台词；想保留时，先点「校验」，确认没有问题后再点 **保存并发布**。最后进入关卡试玩，检查实际走位和镜头。

### 该打开哪一页？

Story Studio 只做两件事。**故事进展决定说什么**，选「写台词和选项」；**日期和时间决定谁在哪、做什么**，选「安排角色的一天」。点「操作提示」能展开当前页的说明。

| 想做的事 | 操作 |
|---|---|
| 改主线台词和玩家回答 | Dialogue → 搜索一句台词 → 展开人物 → 修改台词或添加选项 |
| 有了线索才允许选择，选完完成任务 | 在选项里展开「出现条件」添加线索，在「选择效果」添加任务并设为已完成 |
| 进入一段剧情时播放已有演出 | Dialogue → 进入设置 → 进入时演出 |
| 安排人物移动或按时交谈 | Calendar → 选人和日期 → 选时段 → Activities、Dialogue 或 Events |

### 让角色走到指定地点

1. 打开「Calendar」，选奈绪，点「午间取货」→「Activities」。目标是「商店货架」，行为序列是「去商店取货」。下方的行动预览依次列出她要做的事。
2. 只想改一天时，选好日期后点「复制到当天」，避免修改整个重复安排。新建时段则点「添加时段」，在「Time」设置起止时间和重复方式。
3. 在「Activities」里选择「行为序列」，再选已有的目标地点和行为序列。只填「地点名称」不会移动。**说话**是走过时听到的环境台词，**对话**是玩家主动交谈时看到的内容。
4. 用「全员日程与冲突」看哪些规则生效、地点是否超员。它预演排班，不验证道路畅通。街区开局是 16:50，想预演午间路线请选择次日的中午。实际移动要进关卡试玩确认。

### 改完没有生效？

- **说的不是刚改的台词**：试演中看人物名下的来源，点「编辑这句台词」打开实际文本。比如选源叔，在开局 16:50 会打开日历的「Dialogue」；重新试演，先推进 10 分钟再找他，会打开「Events」。想改主线目标而不是这句对白，点「编辑此状态」。
- **按钮灰色或查不到角色**：新建要先填写未使用的 ID。下拉框可按名称或 ID 搜索。显示名称可以改；已发布的 ID 可能被其他内容和存档引用，不建议更换。
- **校验失败**：点问题旁的「定位」，从相关状态、时段或资源开始修正。详细路径保留在说明下方。改完重新校验；校验通过不代表所有分支都能走到。
- **撤销和发布**：编辑器聚焦时用 `Ctrl/Cmd + Z` 撤销、`Ctrl/Cmd + Shift + Z` 重做。输入文字时先结束输入。`Ctrl/Cmd + S` 是保存并发布，不是另存草稿。发布会写入项目及运行副本；无项目源目录时仅更新运行副本。若文件已被外部修改，先保留自己的修改内容，再重新打开核对，避免覆盖。

### 剧情状态与数据格式

在「Dialogue」填写新的状态 ID，例如 `april19.phone`，再点「新建状态」或「复制状态」。第一段要「设为起点」。每个选项可以指定「去向」，不填就用台词的「默认去向」；「接话人」让下一位人物立即说话。「地图与事件」将调查点连到目标状态，只在当前状态有效。「分支速览」可沿链接检查结果，「返回上一个状态」回到来源。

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

[StoryRuntime](../archive/piccolo/engine/source/runtime/function/story/story.h) 可脱离窗口和场景独立运行；`snapshot` 和 `restore` 保存剧情进度，不保存剧情正文。游戏在关卡完成首个运行帧后使用 [StorySaves](../archive/piccolo/engine/source/runtime/function/story/story_saves.h) 同步保存当前关卡的玩家、动画角色、门和世界层。恢复后重新规划居民路线，不恢复临时音频、逐帧动画或 Lua 虚拟机内存。

### 角色日历

打开「Story Studio → Calendar」，选择人物、星期栏中的日期，拖动时间条，添加时段。默认仅所选日期生效、持续一小时。重复规则可改为按星期或每天；修改重复规则会影响所有匹配日。要只改某一次，先选中重复规则，再用「复制到当天」建立优先级更高的单日安排。「全部规则」可找回不在当前周的安排。

当日卡片按时间排列，蓝色为常规安排，绿色为专属对话，橙色为带特殊剧情的安排。相同时段按编号从小到大检查，首条满足条件的安排生效，可调整优先级。时间为 `HH:MM`，含开始不含结束，同刻表示从该时刻起的完整一天。跨午夜按开始日判断，例如周六 22:00–02:00 包含周日凌晨 1 点。未命中时按原配置漫步。

- 局部移动可选原地停留、自由漫步、返回出生点、前往定点、循环巡逻。路点使用场景绝对 XY 坐标（米），可从场景物体取点，拖动数字或用 Ctrl 点击精确输入。巡逻停留时间以真实秒计。跨街区、上下坡和进店用「行为序列」与连通的地点锚点。
- 「正在做什么」和「地点名称」用于描述，实际移动由「Activities」中的行为与路点控制。「Dialogue」可沿用剧情、设置专属台词和分支，或禁止普通交谈。专属台词覆盖该时段主线对话；不要覆盖任务所需的交谈。剧情明确指定的接话仍读剧情台词。
- 「Events」限定来源状态（可选）、任务、物品、线索和标记。玩家主动交谈且条件满足时，优先显示特殊台词；确认后才执行效果并进入目标状态，可衔接该状态的演出。条件不满足时回到普通对话。需要定时自动发生的事件请用「Schedule」。
- 时间条只查询，不推进剧情。条件取开局或上次试演结果。「从开局试演到此刻」从头计算定时事件并尝试和所选人物交谈，不模拟玩家此前的任务选择。结束试演后可查看新条件对排班的影响。时段 ID 用于读档，建议不改 ID，只改名称和时间。

## Story Resources

**Window → Story Resources** 和 **Window → Story Studio** 可以同时打开、分别停靠，各自保留当前页。两窗共用一份草稿，撤销、校验和发布都针对整份草稿。打开资源窗口不会结束试演；修改资源后重新开始试演即可使用最新内容。关闭其中一窗不会丢弃修改，关闭最后一窗时才会提示处理未保存的草稿。

- **Routines**：新增地点锚点后点「在场景放置」，在 Scene 单击地面，Esc 取消。连接是单向的，往返要在两端勾选。行为序列中的「前往」选「日历选定的地点」，即可复用到多个时段。商店、天气和档案也在这里维护。
- **Catalog**：先登记居民、任务、线索和物品，居民 ID 要与场景实例名一致。
- **Schedule**：到点自动触发，不需要交谈。每天用 `HH:MM`，仅一次用 `YYYY-MM-DD HH:MM`。每分钟实际秒数为 0 时手动推进。
- **References**：删除前搜索 `locations/shop_inside` 等 ID，检查使用位置。**Data & UI**维护资源表单及游戏手册、颜色和文字。

### 演出时间轴

在「Timeline」新建演出，设置总秒数，点空白定位，按轨道添加片段。拖动色块改起始时间，检查器可精确输入。同一秒按片段顺序执行，上移、下移可调整顺序。回 Story Studio → Dialogue → 进入设置，为状态选择「进入时演出」。静音预览只采样参数；用关卡试玩查看实际场景。进入状态时先结算剧情效果，播放中暂停剧情时钟，读档不会重发奖励。

- **走位**：选择人物或 `$player`，终点为世界 XYZ，按持续秒数直线移动。可取选中物体位置。演出走位不寻路，请用连续片段绕开障碍，落点放在有效地面。
- **镜头**：可复制场景镜头。第一段直接切换，其后可在两个机位、目标与水平视角之间插值。持续 0 秒为硬切。
- **动作**：使用角色已有动画层（从 0 计），在片段期间循环采样；同一角色的动作不能互相重叠，可以和走位同时播放。
- **音效**：填现有 `asset/` 下的音频路径和音量，指定人物时按事件发生位置播放。演出动作不自动重复触发脚步。
- **黑屏**：不透明度从当前值过渡到 0（透明）或 1（黑屏）。**对话**：指定说话人或留空作旁白，停在此处等待确认；字幕显示在黑屏上方。

## 游戏界面

通过 **Window → UI Studio** 或 `bin/PiccoloEditor --ui` 自动打开第一个界面。展开顶部下拉框即可切换 `asset/ui` 及其子目录中的界面、模板和主题，每次展开都会刷新列表。用「新建 / 路径」创建文件或按路径打开。也可从资源浏览器打开 `.ui.json`，或用 `bin/PiccoloEditor --ui asset/ui/light.ui.json` 直接进入。

从左侧拖入控件，在画布移动、调整尺寸，或选中层级节点修改属性和绑定。右侧「Samples」填绑定名到值的 JSON 对象，切换分辨率检查换行与裁剪。「Animation」编辑关键帧，「JSON」可以直接修改资源。

「保存并发布」校验资源并同步项目源文件和运行目录。运行中的游戏自动重载文档、主题和模板；解析失败继续显示上次成功的界面。示例数据只用于预览，游戏逻辑、事件回调和自绘内容由游戏提供。

游戏用 [UIDocument](../archive/piccolo/engine/source/runtime/function/ui/ui_document.h) 加载 `.ui.json`。每个常驻界面保留一份文档，`load(文件绝对路径)` 后用 `set(绑定名, Json值)` 更新数据、`on(事件名, 回调)` 接收动作，在 UI 帧内调用 `draw(视口左上角, 视口大小)`。根文件、主题和模板按各自文件所在目录解析；运行中修改会自动重载。解析失败保留上一次可用画面，`error()` 返回原因。编辑中的内存草稿用 `build(根对象, 文件路径)`，不监视磁盘。

```json
{
  "type":"Panel", "id":"card", "anchor":"bottom-center", "width":"80%", "maxWidth":680,
  "padding":16, "layout":"vertical", "spacing":8, "background":[16,30,40,235],
  "children":[
    {"type":"Text", "id":"title", "bind":"title", "color":[255,210,115]},
    {"type":"Scroll", "id":"view", "maxHeight":180, "children":[
      {"type":"List", "id":"choices", "bind":"items", "onSelect":"choose"}
    ]}
  ]
}
```

- `id` 在文档内应唯一。`theme` 指向样式名到属性对象的 JSON，`style` 引用样式，节点属性优先。`template` 引用可复用控件，列表上表示行模板。属性值 `"$key"` 引用绑定；列表绑定字符串或属性对象数组，`enabled:false` 禁用行，`selected:true` 高亮。`pageSize` 和从 0 开始的 `page` 可按页显示，事件传原数组下标。
- `layout` 选 `overlay`、`vertical`、`horizontal` 或 `grid`（`columns` 列）。宽高用逻辑像素、百分比或 `auto`；默认宽度填满、高度随内容。`anchor` 例如 `top-right`、`center`；`x/y` 向右、向下为正。`padding`、`margin` 可用单值或左上右下四值，根 `safeArea` 用四值。`draw` 第四参数是缩放倍率，`rect(id)` 和 `hit(point)` 使用屏幕绝对逻辑像素。
- `Text`、`Input`、`Button` 支持 `font`、`fontSize`、`wrap`、`align`；`Image` 用 `image` 和九宫格边宽 `slice`。颜色用 RGB 或 RGBA 数组。`Progress` 绑定 0–1 数值。`Scroll` 裁剪内容，支持滚轮、翻页、`scrollTo` 和 `reveal("choices.2")`。`Popup` 阻止同文档下层接收点击和导航。
- `onClick`、`onPress`、`onFocus`、`onChange`、`onDrag` 回调接收 `index`，`onDrop` 接收来源下标，输入框用 `get(绑定名)` 取值。方向键、Tab、手柄方向键移动焦点，回车或手柄确认。`pointerOnly:true` 留给游戏自行处理按键，纯展示用 `draw` 第三个参数 `false`。
- 根 `animations` 按名称保存关键帧数组，`time` 为递增秒数，支持 `x/y`、`scale`、`opacity`、`color` 插值。`show()`、`hide()` 使用 `enter`、`exit`，退出期间继续绘制直到 `visible()` 为假。`selected` 在控件获得焦点或变为选中状态时播放，其他动画用 `play(名称)`。
- `custom(id, 回调)` 在控件位置接入 [GameCanvas](../archive/piccolo/engine/source/runtime/function/ui/game_canvas.h)，用于地图、手绘图标等特殊内容。世界空间标签可用 [projectLabel](../archive/piccolo/engine/source/runtime/function/ui/world_overlay.h) 将世界坐标投影到当前视口，投影不可见时跳过绘制，否则将位置传给气泡控件。

设计画布用滚轮缩放、中键平移，点「适配」复位。Shift 点选多个控件，或按 Alt 拖框；可整体移动、左对齐、顶对齐及沿两轴分布。拖动八个控制点调整大小。「吸附」按 8 个设计单位移动并提示对齐线。「交互」切换到运行时输入；「Animation」可定位时间和填写缓动；「Debug」查看选中节点、裁剪区域和当前帧统计。
### 控件组合

- 在主题的 `variables` 中定义颜色、尺寸等值，用 `"color":"@accent"` 引用。重复使用同一模板时为各实例指定不同 `id`，例如 `header` 模板中的 `caption` 用 `header.caption` 查询。`List` 的 `key` 可指定业务标识字段，默认读取行对象的 `key`，没有时使用数组下标。
- `layout:"flex"` 横向分配空间，固定尺寸之外的剩余宽度按 `flex` 权重分配；`Spacer` 默认权重 1。纵向使用 `vertical` 和 `flex` 权重。`RichText` 的 `spans` 接受字符串或带 `text`、`color`、`fontSize` 的行内片段。
- `Checkbox`、`Toggle` 绑定布尔值；`Radio` 写入 `option`；`Slider`、`Stepper` 使用 `min`、`max`、`step`。`Tabs`、`Dropdown` 绑定 `options` 的下标，可与 `PageView` 共用同一 `bind` 来切页。`Tree` 使用带 `text` 和 `children` 的行，`Table` 接受二维数组。`Dialog`、`ContextMenu` 使用弹窗行为；`Tooltip` 和 `Toast` 由 `visible` 控制显示。
- `Input` 支持 `placeholder`、`numeric`（数字）、`maxLength`（Unicode 码点）、`multiline`。支持鼠标拖选、Shift 扩展选区、平台剪贴板和撤销重做。

### 大列表、输入与动画调试

- 长列表使用固定行高，例如 `{"type":"List","id":"log","bind":"lines","height":240,"virtual":true,"rowHeight":24}`。网格可加 `"layout":"grid","columns":4`。`reveal("log.999")` 可以定位尚未绘制的行；`rect` 只查询已实例化的控件。`stats()` 给出本次绘制的节点、绑定、测量、排列、文本测量、绘制批次和 CPU 毫秒数；`inspect(id)` 显示解析后的属性、裁剪和交互状态。
- 多个界面共用 [UIManager](../archive/piccolo/engine/source/runtime/function/ui/ui_manager.h) 时，每帧依次 `submit(文档, 层, 原点, 尺寸)`，最后 `draw()`。文档由调用方持有。层级从低到高为 `World`、`HUD`、`Window`、`Modal`、`Tooltip`、`Drag`、`Debug`；提示和拖拽图层不接收输入，模态层阻断下层。用 `capturesKeyboard()` 和 `capturesMouse()` 避免同时触发游戏操作。
- `focus(id)` 定位焦点，`focused()` 读取当前控件。`Tab` 按文档顺序，方向键按位置；`"nav":{"right":"confirm"}` 可指定方向目标。`onCancel` 对应取消键；拖动源设置 `payload`，目标设置 `onDrop` 事件名，用文档 `onDrop(事件名, 回调)` 读取源、目标、两个下标、指针位置和载荷。
- 关键帧 `ease` 控制到达此帧的曲线，可用 `linear`、`in`、`out`、`inOut`、`back`、`bounce`。控件可设 `delay`（秒）、`loop`、`pingPong`、`reverse`；`exit` 不循环。子控件的 `selected`、`hover`、`pressed`、`disabled` 可独立设置。`play(名称)` 从头播放，`seek(秒)` 暂停在指定位置，根 `onAnimationEnd` 接收非循环动画完成事件。

## 小地图

[MinimapView 与 MinimapCanvas](../archive/piccolo/engine/source/runtime/function/ui/minimap.h) 在游戏画布上叠加北向地图，无需第二台相机。传入世界 XY 范围、屏幕绝对坐标范围、跟随点和缩放倍数。1 倍显示全图，更高倍数跟随目标并在边界停下。用 `area` 依次绘制地块，`dot` 标地点，`arrow` 标朝向，`beacon` 将远处目标限制在视口边缘。画布离开作用域会恢复外层裁剪。区域、配色和剧情标记由游戏提供。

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

运行时按 E 操作范围内、正前方左右各 45° 且无遮挡的最近触发点。中心点按脚底高度配置，视线在两端上方 1 米处检测，忽略目标自身的碰撞体。未配置外部交互脚本的旧 `target` 对象会自动补上 DoorComponent。省略 `target` 可产生 Inspect 事件，`alternate_only: true` 限制在 B 层。用 `Level::getInteractionEvents()` 读取当前帧事件，下一帧开始时清空。详见 [InteractionSystem](../archive/piccolo/engine/source/runtime/function/interaction/interaction_system.cpp)。

第三人称相机的 `camera_res.parameter` 使用 `ThirdPersonCameraParameter`。在其 `$context` 设置 `occlusion_fade_radius`（默认 1，单位为目标处的世界长度），并在遮挡物的 `MeshComponent.$context` 设置 `fade_when_obstructing` 为 `true`。相机与角色之间的对应网格会局部抖动渐隐，相机探测跳过同实体刚体，角色碰撞仍有效。未标记的实体墙仍会推近镜头。半径设为 0 可关闭渐隐。见 [相机关卡示例](../archive/piccolo/engine/source/test/camera_occlusion_smoke.cpp)。

角色的 `PhysicsControllerConfig.ground_clearance` 默认为 0，沿用平地落点。设为正值后，角色在缓坡上跟随刚体表面，起跳后也按实际地面落地。该值为角色脚底相对碰撞面的间隙，鸣坂市为 0.03 米。

### 事件规则

在 **Behaviour → Behavior graph...** 编辑事件、条件和动作。点节点修改参数，拖背景平移；从步骤左侧输入端拖向新的前驱节点，可在同一规则或不同规则间重排。条件始终先于动作，每条规则至少保留一个动作。**Debug event** 以输入的事件、标志和世界层分别预览每条规则首个 tick 的执行路径，遇到等待、外部动作或项目扩展即停止推演，不改变游戏状态。

给场景中的控制对象添加 `BehaviourComponent`，在 Inspector 用 **Add rule** 添加规则，填写事件名、可选触发器 ID 和目标对象名，在 `when`、`actions` 下添加条件和动作。以下配置监听没有 `target` 的 `bell` 调查点，首次调查后等待 0.25 秒切到 B 层：

```json
{"$typeName":"BehaviourComponent","$context":{"rules":[{
  "on":{"event":"inspect","id":"bell"},
  "when":[{"type":"flag","name":"rung","equals":false}],
  "actions":[{"type":"set_flag","name":"rung","value":true},
             {"type":"wait","seconds":0.25},{"type":"set_layer","alternate":true}]
}]}}
```

`inspect`、`opening`、`closing` 来自当前帧交互。条件全部成立才按顺序执行；`layer` 检查 `alternate`，`play_clip` 使用规则所在对象的音源。等待期间同一规则不重入，动作失败停止本次序列，不回滚之前的动作。标记为组件私有，重新试玩会重置。项目在载入内容前调用 `BehaviorRegistry::registerAction` 或 `registerCondition` 注册处理函数、参数校验和可选的编辑器初值。也可以通过 `BehaviourComponent::enqueue` 投递自定义事件。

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

[AudioSystem](../archive/piccolo/engine/source/runtime/function/audio/audio_system.h) 通过 miniaudio 按需打开系统输出设备。请使用 UTF-8 路径，Windows 内部转为宽字符。设备不可用时不会自动切到静音后端，调用 `clear()` 后可重新尝试。无声卡环境可用 `AudioSystem::Output::Offline` 和 `mix()` 获取 48 kHz 双声道交错浮点采样，参见 [AudioSmoke](../archive/piccolo/engine/source/test/audio_smoke.cpp) 和 [AudioSourceSmoke](../archive/piccolo/engine/source/test/audio_source_smoke.cpp)。
