# Piccolo 游戏引擎与编辑器

本仓库基于 [BoomingTech/Piccolo](https://github.com/BoomingTech/Piccolo)（[GAMES104](https://games104.boomingtech.com) 课程引擎）开发。使用 C++17 和 Vulkan，提供可独立构建的运行时、场景编辑器、示例资源和自动化测试。构建编辑器不需要额外的游戏项目。

[引擎开发指南](engine/README.md) · [反射与代码生成](engine/source/meta_parser/README.md) · [许可证](LICENSE)

## 快速开始

需要 Git、CMake 3.19+、C/C++17 编译器和支持 JSON AST 导出的 `clang++`。即使用其他编译器构建引擎，反射生成器也需要 `clang++`。未自动找到时，在配置命令中添加 `-DPICCOLO_CLANGXX=/path/to/clang++`。

- **macOS**：安装 Xcode。Apple Silicon 可通过 MoltenVK 运行 Vulkan；可用 `VULKAN_SDK` 指定包含 MoltenVK 和 `glslangValidator` 的 SDK。
- **Windows**：安装 Visual Studio 的 C++ 桌面开发工具和 LLVM 工具，或另装 LLVM。运行编辑器需要支持 Vulkan 的显卡驱动。
- **Linux**：准备 Clang、Vulkan 开发库和驱动，以及 GLFW 所需的 X11 开发包。Ubuntu 示例：

```sh
sudo apt install build-essential cmake clang libvulkan-dev libxrandr-dev libxrender-dev libxinerama-dev libxcursor-dev libxi-dev libglvnd-dev libglfw3-dev libglew-dev
```

在仓库根目录执行以下命令，只构建引擎、编辑器和测试。默认不启动窗口。

```sh
cmake -S . -B build-engine -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DPICCOLO_GAME_DIR= -DPICCOLO_BUILD_TESTS=ON -DPICCOLO_EDITOR_GPU_TESTS=OFF
cmake --build build-engine --config Debug --parallel 4
cmake -E chdir build-engine ctest -C Debug --output-on-failure
```

手动启动 `bin/PiccoloEditor`（Windows 为 `bin\PiccoloEditor.exe`）。编辑器读取同目录的 `PiccoloEditor.ini`，从 `DefaultWorld` 加载默认场景。需要窗口和 Vulkan 设备的测试需另行启用 `-DPICCOLO_EDITOR_GPU_TESTS=ON`。

> **重新构建前请备份或发布关卡修改。** 默认共用仓库下的 `bin/` 和生成代码。只保存在运行目录的资源可能被下次部署覆盖。并行维护多个项目或验证构建时，可为各构建目录指定不同的 `-DPICCOLO_OUTPUT_DIR=/absolute/path/to/output`，隔离运行资源和可执行文件。

## 第一次编辑场景

1. 在 **Hierarchy** 选择对象，在 **Scene** 拖动变换工具，或在 **Inspector** 修改属性。
2. 用 `Ctrl+Z` 撤销、`Ctrl+Shift+Z` 重做，macOS 用 `Cmd` 替代 `Ctrl`。打开 **Window → Scene History** 可查看保存点并跳转到某次操作。移动、属性修改、动画实例设置、创建和删除对象共用最近 128 步场景历史。
3. 用 `Ctrl+S`（macOS 为 `Cmd+S`）保存到运行目录。要保留到项目源目录，请按[编辑器指南](engine/README.md)中的发布流程操作。

## 引擎模块

| 模块 | 能力与代码入口 |
| --- | --- |
| [编辑器](engine/source/editor/) | 场景视口、[资产浏览器、Prefab 与材质编辑](engine/README.md#资产与属性编辑)、[行为图](engine/README.md#事件规则)、[渲染图查看器](engine/README.md#查看与导出渲染图)、试玩与编辑历史 |
| [运行时](engine/source/runtime/function/framework/) | EnTT 实体组件、关卡加载与保存、世界层切换、Lua 组件 |
| [渲染](engine/source/runtime/function/render/) | 帧图与 Vulkan 子通道、前向和延迟 PBR、分簇点光源、阴影图集、调色和 FXAA |
| [动画](engine/source/runtime/function/animation/) | 骨骼动画、[状态机与过渡](engine/README.md#动画状态机)、姿态混合、遮罩和动画资源缓存 |
| [回归测试](engine/source/test/) | 场景与编辑历史、反射、渲染图、物理、音频和动画测试 |

## 接入自己的项目

将 `-DPICCOLO_GAME_DIR=` 改为 `-DPICCOLO_GAME_DIR=/path/to/project`，指定包含 `asset/` 和 `configs/` 的项目目录。首次配置时若省略该参数，CMake 会自动检测仓库内的 `game/shared/asset/` 和 `game/shared/configs/`。切回引擎自带示例时，请显式传空值，避免沿用 CMake 缓存中的项目路径。

使用 Ninja 或 Unix Makefiles 时，可添加 `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`，让 clangd 使用构建目录中的 `compile_commands.json`。
