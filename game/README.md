# 鸣坂异闻 1996（暂定名）

[当前设定](docs/当前设定.md) · [经营改版前的设定与地图](docs/归档/经营改版前/README.md)

## 运行 Narusaka

默认进入**北山废神社 0.0.1**。从南侧参道向北走，两侧是尚未开垦的荒地，西北侧有工具架。到神社前向右转，沿旧路走到东侧鸟居，按 E 进入里世界。转身走回出生点背后的鸟居，按 E 返回表世界。里世界沿灯笼向东，再向北穿过雾林山道可到营地。

表世界默认显示小地图，按 **M** 展开或收起，里世界暂不显示。北山东西荒地各有 10 × 12 格，每格 2 米见方。按 **[** / **]** 前后切换八个光照时刻，按 **F4** 恢复默认光照。里世界沿用独立雾景。

表世界按 **N** 在神社石阶、旧值日牌、工具架、修缮簿、借伞架、里世界入口、南侧石阶和关闭导航之间循环。金线显示步行路线，左上角显示剩余距离或到达状态。南侧石阶暂不通往其他关卡。

参道和旧路有猫、狗、狐狸巡游，西侧有两只白兔。靠近旧值日牌、修缮簿、借伞架按 **E**，可按任意顺序调查「雨天的值日生」。往返里世界保留本次调查，退出游戏不存档。开篇只开放三件物品的调查，未开放修缮经营。
这是地形与动线试玩，工具和资源仅展示，尚未开放旧住宅区、采集、修复、种植、建造或战斗。编辑器可分别打开 `kitayama.level.json` 和 `kitayama_inner.level.json`。运行 `python3 game/tools/kitayama.py` 重建两张地图。

**配置传送门**：关卡的 `routes_url` 指向路由表（见 `asset/scripts/kitayama_routes.json`）。每个键配置目标 `level` 和可选的全局渲染配置 `environment`。把触发器的 `target` 设为带 `LuaComponent` 的实例名，脚本可复用 `asset/scripts/portal.lua`。`on_interact(id, open)` 返回字符串选择路由，返回 `nil` 不传送，布尔值仍控制门。每帧只接受首个请求，交互处理结束后切换；加载失败保留原地图。改路由表下次交互即生效，换脚本需重载关卡。表世界的 `play_mode: "exploration"` 使用 `story_url` 指向的探索剧情，其中 `navigation` 按顺序列出触发器 ID 和显示名。

**Lua 游戏状态**：在交互、脚步或每帧回调里查询 `game`，不要在文件加载时缓存结果。`game.ready()` 表示已绑定剧情。探索模式按 `story_url` 保留本次游玩进度；无剧情的里世界继续使用上一张探索地图的状态和时钟。停止试玩即清空探索进度，光照预览不改变时钟。

- `game.quest(id)` 返回 `active`、`completed`、`failed`，未接取或未知为 `nil`。`game.item_count(id)` 查背包而非商店库存。`game.has_clue(id)`、`game.flag(id)`、`game.repaired(id)` 返回布尔值，修复状态对应 `flags` 中的 `repaired.<建筑ID>`。
- `game.money()`、`game.weather()`、`game.date_time()`（年月日和时分）、`game.hour()`（含小数）、`game.is_night()` 读取实际世界。无状态时数值为 0，字符串为空，布尔值为假，任务为 `nil`。
- `game.emit(id)` 仅触发剧情 `rules` 中 `trigger: "script"`、`target` 等于该 ID 的规则，至少执行一条才返回真。条件、扣费、背包、修复标记和频率由规则控制。例如 `{"trigger":"script","target":"repair.bridge","once":"ever","when":{"items":{"wood":2}},"effects":{"items":{"wood":-2},"flags":{"repaired.bridge":true}}}`（先在 `items` 定义 `wood`）。之后可用 `if game.repaired("bridge") then return id end` 选择路线。
- 通用传送门在请求切换前发出同名事件，事件独立于加载结果，不代表已抵达。北山调查旧值日牌后、三条线索集齐前从里世界返回，再按 T 和神社猫交谈，可听到一次铜钩的回声。

游戏的构建目标为 `Narusaka`。Windows 输出 `bin/Narusaka.exe`，macOS 和 Linux 输出 `bin/Narusaka`。游戏启动时读取同目录的 `Narusaka.ini`，编辑器仍使用 `PiccoloEditor.ini`。

### 原港口试玩（`./bin/Narusaka --street`，夜景 `./bin/Narusaka --night`）
鸣坂市分三层，白天和夜晚共用道路。出生点面朝港口，中层商店街约 110 米，沿线 15 栋住宅与店铺有一至五层。面朝屋内时，北街楼梯在右手边，南街在左手边。沿楼梯上到后方平台，再从楼梯旁的过道折返就能继续上楼。沿街看路口的横梁和灯笼，走入坡巷可绕行一圈回到主街。

- 左侧红门：距出生点约 15、45、65、95 米有四条上坡路。高处比商店街高 3.6 米，沿樱花步道可以走到神社、果园旁和东端观海台。
- 右侧蓝门：约 35、55、85 米处下坡至低 1.65 米的海边早市，沿木栈道经过摊位和灯塔。从摊位之间可以走到伸向海面的码头。船只、屋顶和果树梯田是远景。

在仓库根目录使用已配置的 macOS 构建目录运行以下命令。

```sh
cmake --build build-metal --target Narusaka PiccoloEditor
./bin/Narusaka
```

独立程序直接进入游戏，F3 切换性能、坐标与最近交互事件面板，Esc 退出。也可以运行 `./bin/PiccoloEditor`，点击视口右上角的 Editor Mode 进入 Game Mode。WASD 移动，左 Shift 加速，鼠标转向，左 Option 释放鼠标。

商店街和集市的居民靠近时会短暂停下，轮流用头顶气泡闲聊，不需要按键。按 T 与居民交谈时闲聊会让位。可在剧情文件的 `chatter` 数组中指定两位居民 ID `a`、`b` 和至少两句 `lines`，由 `a` 先说。

进入多层建筑后，小地图标题旁显示当前楼层和总楼层，例如 `2/5F`。建筑内的薄荷绿色长条标出楼梯位置。下楼时从楼梯旁的过道走到屋后平台，转身沿楼梯下行。回到一楼后，如果滑门已经自动关上，靠近门内侧再按 **E** 出门。

**周末集市**是独立于商店街和海边早市的方形广场。运行 `./bin/Narusaka --market` 进入白天，`./bin/Narusaka --market --night` 进入夜市。编辑器通过 File → Open Level 打开 `market.level.json` 或 `market_night.level.json`，按 F5 试玩。48 米见方的场地有 6 排共 36 个摊位，36 名摊主留在柜台后，156 名顾客沿通道走动，另有 12 只动物。按 T 交谈、M 查看全图，夜间按 L 切换灯光。广场灯串、摊位和牌坊上的 248 盏灯笼各自照明，开启点光源阴影时，人物经过灯下会投下阴影。昼夜版本分别存档。

集市四周有 32 间店铺，进深从 5.8 米增至 10.8 米。多层店铺从进门左侧上楼，每层都能探索。靠近玻璃滑门按 `E`，在店内也能开门。滑门开始打开时，门口会响一次滑轨声；避开门口后滑门会自动关闭。按 `M` 查看各店入口。东西牌坊外的短街也有店铺，沿两侧树池外缘可以绕行。

试玩或独立运行时，按 `]` 从清晨开始逐档预览，按 `[` 反向切换：清晨 06:15、上午 09:30、午休 12:15、下午 14:30、放学后 16:50、黄昏 18:15、夜晚 20:00、深夜 23:30。预览时隐藏任务和地图，仍可走动观察。按 `F4` 退出并返回当前剧情时间。预览只改变光照，不跳转剧情日期或居民排班。

按 **F7** 在关闭、线框、半透明实体、仅物理实体之间循环，默认关闭。半透明实体只叠加最近的碰撞表面；仅物理实体（Physics only）隐藏场景，在深色背景上显示不透明碰撞体，保留界面和相机操作。青色是场景碰撞体，橙色是居民，绿色是玩家。显示实际参与物理检测的形状，不含调查范围。编辑器也可在 **Debug → Collision shapes** 选择模式，进入试玩后显示人物胶囊和随动物转向的模型碰撞盒。显示开关不改变碰撞行为。

从出生点向前走约 5 米，靠左走到红色「鳴坂商店」招牌下。视口下方出现 [E] Open 后，按 E 滑开门，走入店内。在门内外均可按 E 关门，站在门洞内会触发防夹保护。邮筒、巴士站和码头会显示地点信息。所有滑门默认关闭。门完全打开、门洞连续无人 3 秒后自动关闭。关门中有人进入会重新开门，离开后重新计时。返回编辑模式时恢复关门位置和角色出生点。

### 光照与天气

商店街从 16:50 开始，`--night` 新游戏从 20:00 开始，读档按存档时刻恢复。早晨低处有薄雾，午后太阳转向西侧，傍晚街灯逐渐亮起。按 **F4** 预览一整天的光照（48 秒一圈），再按一次回到剧情时间。预览不快进剧情和居民排班；打开手册或开始交谈时结束预览。

[鸣坂环境曲线](asset/global/narusaka.environment.json) 控制日照、雾、风、街灯和环境遮蔽；[引擎环境参数](../engine/README.md#环境与时段)说明各字段与单位。改变树木、旗帜或门帘的受风范围后，使用街景建模命令重建。

编辑器 **Debug → Navigation areas** 显示小镇主街、室内、坡道、山上步道和海边栈道的通行情况。绿色为可站立区域，红色为当前碰撞阻挡（包括关闭的滑门），金框为居民漫步范围。选中居民可单独查看，取消选择恢复全街区。跨区行程使用 `street/locations.json` 中的地点与双向连接，居民靠近门时会请求开门。

### 小地图

游戏及编辑器试玩时，右上角小地图固定上北下南，向右是港口。按 **M** 在跟随视图和全街区地图间切换，不暂停游戏。青色箭头表示玩家朝向，白点是居民，金色标记会跟随当前目标人物或钢琴；离开视野时，目标标记停在对应方向的边缘。交谈时暂时隐藏地图。

带横纹的通道是坡巷。北侧浅绿步道通往神社，南侧棕色栈道经过早市和灯塔。红色屋顶是店铺，灰蓝屋顶是住宅，朝向街道的白色缺口是入口。全图在视口足够大时显示地名。

`data/street.json` 的 `map_labels` 使用世界坐标 `[x, y, 名称]`。建模命令同时生成 `asset/maps/narusaka.minimap.json`，昼夜共用。剧情配置的 `minimap` 指向底图，状态中的 `target` 跟随居民，`map_trigger` 对应关卡调查点 ID。

### 居民试玩 · 零点以前

出生点左前方穿红衣、围黄围巾的是唱片店的奈绪，戴草帽的是源叔，穿蓝衣的是田径队的秋。上层樱花步道有学生美绪，下层早市有鱼店的阿莲。五位居民昼夜都可以交谈。左上角显示当前目标和目标人物的直线距离。

1. 靠近奈绪，看到姓名后按 **T** 交谈。按 **1** 接下委托，或按 **2** 暂时拒绝，之后可重新交谈。
2. 去出生点右前方的钢琴旁按 **E**。提前弹琴不会完成委托。
3. 找奈绪按 **T**。选择 **1** 直接结束，选择 **2** 去找秋核对证词，再回到奈绪身边。没有选项的对话用 **T** 继续。
4. **J** 打开调查手册，查看任务、已获线索和物品。对话用数字键或上下键选中后按 Enter，长文本用 PgUp / PgDn 翻页。第一条分支记录「空白的另一面」，核对证词后获得「昨天的脚步」和磁带。游戏时钟从 1996-04-06 16:50 开始，每 6 秒走一分钟；17:00 的日程会登记报时线索。对话、手册和失焦期间不走时。

### 继续游戏

独立游戏在剧情变化及正常退出时保存进度。启动时按 **Enter** 继续，按 **N** 重新开始。**F6** 覆盖当前手动档，**F9** 读回，手册中按 **1–3** 选择档位，**F8** 读取自动档。日夜关卡分开存储。空中无法手动存档，自动存档等待落地。编辑器试玩和工作台试演不使用玩家存档。

存档在 macOS 的 `~/Library/Application Support/Narusaka/Saves`、Windows 的 `%LOCALAPPDATA%/Narusaka/Saves`、Linux 的 `$XDG_DATA_HOME/Narusaka/Saves`（默认 `~/.local/share/Narusaka/Saves`）。损坏时会尝试同名 `.bak`。已发布内容应保持关卡路径、角色实例名、门和剧情 ID 稳定，换名或删除会影响旧档。

在编辑模式打开 **Window → Story Studio**。第一次使用建议点「试演草稿」→「奈绪 · 唱片店」→「编辑这句台词」，从一段能亲自试出来的对白开始。见[五分钟上手](../engine/README.md#五分钟上手)、[页面选择](../engine/README.md#该打开哪一页)和[让角色走到指定地点](../engine/README.md#让角色走到指定地点)。

**角色日历**：在「地点与行为」选择已有行为序列和目标地点。「全员日程与冲突」只预演排班，不代替物理寻路试玩。需要新建地点、行为、演出或维护图鉴时，打开 **Window → [Story Resources](../engine/README.md#story-resources)**。两个入口共用一份草稿，保存会一起发布。

**商店和支线**：在街口商店（街道北侧 X=5）的门口按 E 开门，靠近店内货架，08:00 至 19:00 按 B 购物，上下选择，Enter 买一件，B 返回。购买明信片后与美绪交谈，手册中会记录任务、好感和末班车线索。商店库存、余额、天气和事件进度随剧情存档。

**资源管理**：街区入口的 `sections` 按根字段引用 `asset/scripts/street/` 下的 JSON，不要在入口重复定义同一字段。角色档案 `profiles` 用场景实例名作 ID，`appearance` 对应独立人物配方。`schema` 控制属性面板与字段验证；「数据与界面」可设面板颜色、宽度、文案和手册顺序。「资源引用」可用 `locations/shop_inside` 等 ID 查找使用位置。保存发布后，运行中的会话在非对话、非演出、非菜单时检测配置变动；无法恢复进度的配置不会替换当前世界。

在 **角色日历** 选择源叔（`Gen`），点 17:00–17:05 的「听报时」，选「从开局试演到此刻」。还处于开局状态且听到报时的玩家与他交谈，确认后可获得「报时后的琴声」线索，再找奈绪仍能接取主线。过了 17:05 或已离开开局状态就不会触发这段特殊剧情。

秋周一至周六折返训练。接取核对证词任务时，优先级更高的等候时段会让秋停下。17:00 奈绪去门口、阿莲回鱼店；有委托时奈绪优先回店等律。核对秋的证词后向奈绪汇报，进入 `echo` 状态并播放 `tape_return` 演出。**T / Enter** 继续演出台词，**Backspace** 跳过并应用最终走位。

存档是带中文 `_help` 的 UTF-8 JSON，按关卡相对路径分目录，`slot1.json` 至 `slot3.json` 为手动档，`autosave.json` 为自动档。退出游戏后备份手动档再编辑，重进后在手册选对应位置按 **F9**。例如改 `actors.Nao.position.x` 调整位置，`rotation.yaw_degrees` 改朝向，`story.time` 改日期时间。`story.routines` 记录时段 ID、下一路点（从 0 计）和剩余等待秒数；删除该字段可重新排班。`story.timeline` 只在演出中出现，保存播放时间、暂停的台词及走位起点。改剧情状态时应同步处理 `speaker`、演出和相关任务，不会自动执行新状态的进入效果。旧版存档可继续读取，保存时写为版本 2。

[夜景对话实机帧](docs/demo/dialogue.png) · [剧情与行动配置](asset/scripts/street_story.json) · [昼夜回归测试](tests/resident_smoke.cpp)

关卡的 `story_url` 指向剧情配置，例如 `asset/scripts/street_story.json`；`time_of_day` 取 `day` 或 `night`，后者允许用 L 切换灯光。复制或重命名关卡时保留这两个字段即可继续试玩。编辑器与独立程序均随资源部署 Noto Sans SC 中文字体子集和许可。

配置中 residents 的键对应场景实例名，speed 是米每秒，range 是出生点沿街方向的活动半径，wait 是开始游荡前的秒数。states 按当前状态选择人物台词，缺省台词沿用初始状态。choices 和 next 指定下一状态，events 将调查点 ID 映射到下一状态。target 指定距离提示的人物，wait_nearby 让目标靠近玩家时停步。工作台保存直接发布，手改源文件后可构建 PiccoloAssets 同步。

编辑器中打开 **Debug → Navigation areas**，在 Scene 视口查看居民的活动范围。选中居民只看该居民，取消选择恢复全部。金色边框是漫步目标范围，绿色表示胶囊可放置，红色表示碰撞阻挡。按出生楼层采样，不包含居民间临时避让，也不代表已找到可达路径。仅编辑模式显示。
自由漫步和巡逻使用 0.4 米间距的平面网格。居民先检查直线，再用八邻域 A* 和碰撞体扫掠绕开障碍。`center_y` 指定活动中心线，默认是出生点 Y；`width` 指定横向活动半径，默认 2.8 米。跨区行程用「行为序列」的前往指令沿地点连线寻路，按地面高度上下坡，在店门前请求开门。不要把连线穿过墙壁或货架。玩家与居民的碰撞体会互相阻挡。

### 在编辑器里制作动物

北山和昼夜集市里的动物都有碰撞，靠近后按 **T** 互动。北山按 **N** 可在地点、动物和关闭导航之间切换。动物移动时，地图会跟随目标更新路线。

在剧情的 `residents` 中用关卡实例名配置动物，在 `states` 中按同名键填写台词。和人物一样，动物可使用 `routine` 安排日程。`patrol` 路点的可选 `speed` 表示走向该点的速度（米/秒），`pause` 表示到达后停留的秒数；省略时沿用日程设置。北山 `navigation` 可添加 `["KitayamaCat","神社猫"]` 这样的目标。

选择 **Window → Animal Studio**，或右键市场中的动物、双击 `asset/animals/*.animal.json`。内置猫、狗、兔子、狐狸、猪和羊。拖动模型旋转，切换待机、行走、跑步可预览动作，暂停后可拖动时间轴。修改名称再发布可另存新动物；保留原名会更新共用该造型的实例。

以律的 174 cm 身高为参照，体高从脚底量到模型最高点（含耳朵）。白天和夜间市场里的猫、狗、狐狸会走出一段、停留再跑回，分别使用各自的走跑动作。兔子、猪和羊留在原地待机。动物不占用摊主和顾客名额。新动物可用 `asset/objects/narusaka/名字.object.json` 放入关卡。运行 `python3 -B game/tools/quadruped.py` 可从配方重建动物模型、四足骨架和动作，不依赖 Pillow。

### 在编辑器里制作环境

选择 **Window → Environment Studio**，或在 Hierarchy 右键北山杉树、荒地地块、集市樱花树组或街道房屋。街道房屋的 **Environment Studio** 编辑行道树，**Building Studio** 编辑建筑。

拖动模型旋转，按目标调整高度、半径、冠层、配色等。松开滑块更新静态预览；风摆幅度在发布后的场景中生效。可撤销、重做或重置。**保存并发布** 更新所有共用该造型的实例，不移动地块。三种杉树分别编辑，北山表里世界共用；行道树和集市樱花分别同步昼夜场景。

### 在编辑器里制作建筑

选择 **Window → Building Studio**，或在 Hierarchy 右键街道房屋、集市商铺、摊位或神社。拖动模型旋转，切到楼层俯视检查门洞、梯口和平台。编辑器需要 Python 3.9+，预览和发布只使用标准库。

- **建筑预设**：选择一至五层，设置面宽、进深、层高、窗格、墙色和屋顶。保存会更新引用该预设的房屋，已有地块覆盖项优先。填写新名称再另存只创建预设，不替换场景。
- **北街 / 南街**：选一个地块套用预设，保留原招牌和业态。集市按店型或摊型共享，海边摊位按位置单独编辑。地标和北山两座神社可换墙面与屋面。家具、货架和商品由室内系统单独管理。
- **保存并发布**：先保存当前关卡内的修改。街道与集市同步更新昼夜场景；编辑器重新加载受影响的当前关卡。已运行的独立游戏需重新进入关卡。

试玩时靠近推拉门按 **E**，门打开后进入，沿前墙走到楼梯下端，朝屋内走上后平台。要继续上楼，从护栏旁的走道回到前墙，再转向下一段楼梯。下楼从后平台对准梯口，向门口方向走。

### 在编辑器里制作人物

在编辑模式选择 **Window → Character Studio**，人物面板默认停靠在 Scene 旁边的标签页。切回场景会保留人物草稿。也可右键 Hierarchy 中的人物，或在 Assets 双击 `*.person.json`。需要 Python 3.9+，只用标准库，不需要 Pillow。独立游戏不需要 Python。

两份关卡共用六名人物的完整配方。手写新人物时请从 `asset/people` 中复制一份完整配方修改；工具不会为缺失字段补值。常规人物实例的 `scale` 设为 1，直接在人物面板调整身高。

1. 从人物资产列表选择已有造型。拖动模型旋转，可切换正面、背面、全身和特写。切换预览或播放动作不会修改草稿。各面板的修改支持撤销和重做。
   - **体型**：选择中性、女或男，再调节身高（140–205 cm）、体格和肤色。性别不限制穿搭。身高按原始人物 180 cm 的比例调整模型，不含发型和帽子，不改变场景实例缩放、碰撞体或镜头。
   - **五官、发型**：切换到头部特写，修改脸型、脸宽、眉形、眼睛大小与间距、眼睛颜色、鼻子、嘴宽、表情以及发型发色。拖动滑块后松开刷新，右侧 `=` 恢复该项默认值。
   - **衣装、配饰**：可整套替换，也能分别更换上装、下装、鞋款和颜色。套装不改变五官或随身物件，一次撤销可恢复整套搭配。草帽与棒球帽互相替换。
   - **动作**：选择动作组、循环待机表演和播放速度。模型下方切换待机、行走、跑步；拖动时间轴可暂停查看。各组使用独立的走、跑片段。动作速度不改变游戏中的移动速度。律可更换动作，保留玩家控制器和相机。
2. 点击「保存并发布」更新同名人物；要派生新人物，先在「另存名称」填入新名字（英文字母开头，最多 48 位，可含数字和下划线）。另存的造型不带玩家控制器，不会替换原人物。
3. `asset/people/名字.person.json` 保存独立配方，`asset/objects/narusaka/名字.object.json` 是可放入其他关卡的对象。保存同步发布到运行目录，使用该造型的实例会在空闲时更新，不需要重载关卡。已有单独编辑的实例动作不会被覆盖。
4. 在 Assets 双击 `名字.object.json` 添加实例，再调整位置。批量布置鸣坂市居民时，在 `data/street.json` 的 `placements` 中配置实例名、`look`、`at` 和 `scale`，运行下方建模命令。多个实例可引用同一 `look`。需要交谈和漫步时，在 `street_story.json` 按实例名配置行为与初始台词。

### 夜景与街头钢琴

用 `./bin/Narusaka --night` 载入 `NarusakaNight.ini`。默认启动和编辑器仍是白天。夜景中按 **L** 对比灯光，A 层显示街灯、窗灯、招牌和售货机的灯光，B 层保留月光和环境光。两层共用角色、钢琴、门与碰撞体。

两个时段的钢琴都在出生点右前方、刨冰店前。按 W+D 靠近琴键，出现 **[E] Play / Street piano** 后每按一次 E 弹一个音。录音以 MIDI 编号 21–108 命名，覆盖 A0 至 C8。换音会停止上一音，连续两次不会选中同一个琴键。[采样来源与授权](asset/license/piano.md) 随游戏发布。

[钢琴脚本](asset/scripts/piano.lua) 负责选音，[滑门脚本](asset/scripts/sliding_door.lua) 返回按键后希望门处于的开关状态。开门、手动关门和自动关门开始时播放同一段滑门声，防夹阻止关门时不播放。引擎处理距离判定、输入、门运动、防夹、自动关闭和空间音频。修改脚本后构建 `PiccoloAssets` 并重新加载关卡。游戏构建只发布项目关卡和世界，引擎示例仍可独立构建。

## 交互配置与测试

关卡的 `triggers` 是引擎读取的交互数据。每项使用世界坐标 `center`、半径 `radius` 和文本 `prompt`。没有 `target` 时显示提示，按 E 发出 Inspect 事件。目标带有外部交互脚本且没有 DoorComponent 时，按 E 仅触发脚本和 Inspect 事件。对滑门按 E 让目标在 `duration` 秒内沿 `offset` 滑动，再按一次反向移动。用 `reverse_prompt` 指定反向操作文字，`clearance` 是以触发点为中心的防夹区域半尺寸，`blocked_prompt` 是保护提示。每扇门可以用 `auto_close_delay` 覆盖默认等待时间，单位为秒。范围重叠时优先选择最近的触发点。离开触发范围后，门仍会继续运动和计时。

同一扇门可以从多个触发点操作。各侧独立显示提示，共用门的开合进度和自动关闭计时；玩家进入任一有效侧的防夹区域都会阻止关门。

主角和居民的脚步随鞋型和步态略有差异，声音留在落脚处。第三人称下以玩家为中心，听音方向跟随镜头，远处和背后的声音更轻。编辑器 **Debug → Sound sources** 或试玩和独立游戏的 **F10** 可显示正在播放的空间音效，喇叭尖端指向声源，停播即消失。可在角色的 `AudioSourceComponent` 调整音量。六段 `asset/audio/footsteps/Fantozzi-Stone*.flac` 为 Fantozzi 录制、qubodup 整理的[石面脚步录音](https://opengameart.org/content/fantozzis-footsteps-grasssand-stone)，按 [CC0](https://creativecommons.org/publicdomain/zero/1.0/) 使用。

使用开启 PICCOLO_BUILD_TESTS 的构建目录运行以下测试。测试使用真实关卡、角色控制器和物理场景，无需图形窗口。

```sh
cmake --build build-metal --target StreetSmoke DistrictSmoke MinimapSmoke WallCameraSmoke PianoSmoke ResidentSmoke FootstepSmoke PersonEditorSmoke BuildingEditorSmoke BuildingSmoke BuildingWalkSmoke LandmarkSmoke KitayamaBuildingSmoke StorySmoke StoryEditorSmoke StorySavesSmoke StorySessionSmoke
ctest --test-dir build-metal -R 'Story|StreetSmoke|DistrictSmoke|MinimapSmoke|CharacterAssetSmoke|PersonEditorSmoke|Building|LandmarkSmoke|WallCameraSmoke|PianoSmoke|ResidentSmoke|FootstepSmoke' --output-on-failure
```

## 运行时与编辑器

- `PiccoloRuntime` 提供场景、物理、动画、渲染和交互。每帧先采集输入，更新交互与障碍物，再更新主角移动和动画、推进物理，最后分发游戏事件并提交渲染。
- `InteractionSystem` 选择最近目标并收集当帧事件。`DoorComponent` 管理每扇门的运动、计时和防夹。试玩只更新变换缓冲区，退出时从编辑数据恢复。
- `GameRuntime` 由编辑器和独立程序共用。使用 `GameRuntime::subscribe` 注册当前运行期的监听器。Opening 和 Closing 表示开始运动，Inspect 表示玩家调查提示点。
- `game/tests/wall_camera_smoke.cpp` 独立检查沿墙移动、薄墙穿透、脱离重叠、墙角镜头避障和回弹。
- 有 GPU 和窗口环境时，构建 `cmake --build build-metal --target RenderSmoke`，再运行 `./build-metal/game/RenderSmoke "$PWD/bin/Narusaka.ini"`。测试以固定步长渲染 220 帧，主角直走、与奈绪交谈后在远离居民的路段直跑，检查横向偏移不超过 5 厘米，随后分别查看神社、早市和坡巷。配置 `-DNARUSAKA_GPU_TESTS=ON` 可将它加入 CTest。
- `asset/global/narusaka.global.json` 中的 `color_grading_strength` 控制 LUT 强度，范围为 0 至 1，当前采用 0.22。0 关闭调色。查找表使用横向排列的蓝色切片，宽为高度的平方。

## 内容维护

鸣坂市的建筑、道具、海面与角色共用一套风格化 PBR 图集。`paint.png` 是 sRGB 底色，`normal.png` 是切线空间法线，`orm.png` 的红、绿、蓝通道分别表示局部遮蔽、粗糙度、金属度，均按线性值读取。遮蔽只影响环境光；夜间灯窗、招牌继续使用独立的 `night.png` 自发光。街道住宅和商铺的门窗使用淡白色半透明玻璃，边缘略深，纯白斜纹不受阴影影响，夜间可看见室内灯光。玻璃仍阻挡通行。

在 `tools/surfaces.py` 调整表面参数，随后用下方建模命令重新生成。建模时按材质选择色块：例如 `gold` 是金黄色涂层，`brass` 是裸黄铜，`redCloth` 是红色织物。不要仅凭颜色把涂漆、布料或花朵标为金属。

- `asset/world` 选择关卡，`asset/level` 管理实例、主角与出生点，`asset/global` 管理灯光和初始编辑器镜头。
- `asset/objects/narusaka/Ritsu.object.json` 配置角色模型、动作和第三人称镜头。新增角色请使用人物工具另存，不要复制主角控制器。启用 locomotion 时，三个槽位依次对应待机、走、跑。各自指定 blend_clip_file_path 和以秒计的 blend_clip_file_length，使用匹配的骨架、骨骼映射及遮罩。走跑使用相同落脚相位。单动作角色可关闭 locomotion，设置 clip_count 为 1 并保留一组数据。
- `data/street.json` 从西向东排列两侧地块。建筑用 `prefab` 选取 `data/prefabs.json` 模板，`x` 指定中心，`overrides` 局部覆盖层数 `floors`（1 至 5）、面宽 `width`、进深 `depth`、墙色、屋顶和店名。`shops` 选择店名和室内布置，家具、货架、灯具与商品不属于建筑结构。`instances` 可复用带偏移、灯光和触发区域的对象组合。坡巷填写 `lane` 和中心 X。`heights` 为两条步道相对街面的高度，调整时同步修改高低处的交互点与人物坐标。`hints` 定义地点提示。重新生成时自动更新街道实例及 triggers。
- `data/people.json` 的 `parts` 可从基础款派生衣装、发型、配件；`pieces` 绑定骨骼并组合 `box`、`puff`，`$accent` 使用当前配色。脸型、五官定位、表情和眉形分别使用 `profiles`、`anchors`、`expressions`、`browShapes`。新增同类款式时登记 `options` 和 `labels`。自定义动作参考 `gestures.greet`：每个骨骼的关键帧为 `[归一化时间,俯仰,侧倾,转向]`，角度用弧度，首尾同姿势。修改动作后重新烘焙，日历通过 `street/gestures.json` 引用片段。
- `tools/narusaka.py` 是离线建模工具。运行 `uv run --with pillow game/tools/narusaka.py` 重建街景、材质、所有独立人物配方的网格、骨架和共享动作。默认使用 macOS 日文字体，其他平台可在命令末尾传入字体路径。它保留角色配置、出生点、世界和全局光照，并生成商店街与周末集市的昼夜四份关卡、地图和夜间灯具。运行 `python3 game/tools/day_sky.py` 或 `python3 game/tools/night_sky.py` 可分别生成昼夜天空和环境光贴图。太阳方向随时间变化，修改光照曲线不需要重建天空。自定义提示应写在 data/street.json 中。运行游戏无需 Python。
- `configs` 保存启动配置。CMake 先发布引擎共享资源，再覆盖游戏资源。修改 JSON 后可单独构建 PiccoloAssets。`Save Current Level` 只保存到运行目录，后续构建会覆盖它。使用 `Save Level to Project and Publish` 可保存到已有的 `game/asset/level` 源文件并同步到运行目录。试玩中禁用保存。重新生成街道会重建生成器管理的实例和交互配置。通过 CMake 配置参数 `-DPICCOLO_GAME_DIR=` 可切回引擎示例，恢复时传入 game 的绝对路径。
