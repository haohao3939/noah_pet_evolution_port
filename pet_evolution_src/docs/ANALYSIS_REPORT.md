# 诺亚舟 NP1500《宠物创世纪》全系统摸底与 Windows 原生移植评估报告

> **分析对象**：`noah_full_dump`（诺亚舟 NP1500 固件解包，JZ4740 MIPS32 小端，Linux 2.6.24，Qt/Embedded 2.3.10 + Opie/QtPalmtop）  
> **最终目标**：不依赖 QEMU，将《宠物创世纪》（Pet Evolution）逆向重写为 Windows 原生程序，100% 复用原版图片、音频与数据资源。

---

## 一、主程序、启动入口与固件分区挂载拓扑

### 1.1 主程序与 `.desktop` 启动入口
通过检索 `seg06/QtPalmtop/bin/` 与 `seg06/QtPalmtop/apps/`，已精确锁定《宠物创世纪》的主程序与桌面入口：

| 项目 | 路径 / 值 | 说明 |
| :--- | :--- | :--- |
| **可执行主程序** | `seg06/QtPalmtop/bin/engspirit` | 独立 ELF 可执行文件（`3,287,068` 字节 ≈ `3.13 MiB`），非插件模式 |
| **`.desktop` 入口** | `seg06/QtPalmtop/apps/3Study/06peteng.desktop` | `Exec=engspirit`，`Type=Application`，`WifiCheck = 0` |
| **桌面显示名称** | `Name=Words St.` / `Name[zh_CN]=宠物学园` | `Comment=V1.00 20081008`（内部资源代号为 `pe` / 宠物创世纪） |
| **桌面图标** | `Icon=static/desktop/peteng_1` | 焦点图标 `ForcusIcon=static/desktop/f_peteng_1` |
| **`.so` 应用插件** | 无 | `seg06/QtPalmtop/plugins/application/` 下仅 `Desk_top_.ini`，无业务 `.so` |
| **`qpe` 关联性** | `seg06/QtPalmtop/bin/qpe` | 仅在桌面启动器/自动休眠白名单字符串中引用 `engspirit`，不含游戏逻辑 |
| **动态 `dlopen` 模块** | `seg06/QtPalmtop/lib/libmplayer.so` | `engspirit` 通过 `load_mp4_handle()` 动态加载，用于播放片头/演示 AVI |

> **命名差异说明**：NP1500 桌面菜单将其命名为“宠物学园（Words St.）”，而游戏内部路径、存档目录（`/Settings/pe`、`/Settings/np1000/pe`）及 `seg07/pe/` 素材均沿用《宠物创世纪》（Pet Evolution / `pe`）与英文精灵（`engspirit`）代号；`seg06/QtPalmtop/pics/np1000.bak/pe/` 中还残留有早期 `np1000` 时代的资源备份。

### 1.2 固件分区与 Linux 挂载 / 软链接拓扑
综合 `pkg.cfg`、`seg04/etc/fstab`、`seg04/etc/init.d/rcS`、`seg04/etc/runOpie` 与 `symlinks_map.txt`，NP1500 运行时文件系统拓扑如下：

| 分区 / 镜像段 | 设备 / 文件系统 | 运行时挂载点 / 软链接 | 读写 | 内容与作用 |
| :--- | :--- | :--- | :--- | :--- |
| `seg01` (`segment01.bin`) | `dev=0` (`nor`) | NOR Flash | - | Bootloader |
| `seg02` (`segment02.bin`) | `dev=0x400000` (`nor`) | NOR Flash | - | Linux 内核 |
| `seg03` (`segment03.bin`) | `dev=/dev/null` (`none`) | - | - | 非文件系统元数据 / 启动画面 |
| `seg04` (`segment04.bin`) | `/dev/ubi0_0` (`ubifs`) | `/` | rw | 系统 rootfs（`/etc/fstab`、`rcS`、`runOpie`、基础系统库） |
| *(缺失 `seg05`)* | `ubi0:Settings` (`/dev/ubi0_1`) | `/mnt/Settings`（软链 `/Settings -> mnt/Settings/`） | rw | **用户设置与游戏存档分区**（`upgrade.bin` 不包含，以防刷机丢档） |
| `seg06` (`segment06.bin`) | `ubi0:ProgFS` (`/dev/ubi0_2`) | `/mnt/ProgFS`（软链 `/opt -> ./mnt/ProgFS/`） | ro | 程序分区：`/opt/qt-2.3.10` 与 `/opt/QtPalmtop` |
| `seg07` (`segment07.bin`) | `ubi0:Data` (`/dev/ubi0_3`) | `/mnt/Data`（软链 `/opt/QtPalmtop/data -> /mnt/Data`） | ro | 数据分区：`pe/` 游戏素材、词库 `.bin`、真人发音库 |
| `seg08` (`segment08.bin`) | `ubi0:UsrFS` (`/dev/ubi0_4`) | `/mnt/UsrFS` | rw | 用户内置应用数据（`history/`、`program/`） |
| 外部用户盘 / TF 卡 | `/dev/ubiblock5`/`6` (`vfat`), `mmc` | `/mnt/UsrDisk`、`/mnt/mmc`、`/mnt/mmca1..5` | rw | **未包含在本固件包中**；可放扩展词库或可选视频/重置标记 |

**关键运行时环境变量**（来自 `seg04/etc/runOpie`）：
- `QTDIR=/opt/qt-2.3.10`，`OPIEDIR=/opt/QtPalmtop`，`QPEDIR=$OPIEDIR`
- `LD_LIBRARY_PATH=$QTDIR/lib:$OPIEDIR/lib:$OPIEDIR/3rdParty:$LD_LIBRARY_PATH`
- `LD_PRELOAD=$OPIEDIR/lib/preloadable_libiconv.so`
- `QWS_DISPLAY=LinuxFb:0`，`QWS_MOUSE_PROTO=TPanel:/dev/jz_ts`，`QWS_KEYBOARD=TTY:/dev/input/event0`

---

## 二、主程序二进制体检与动态库依赖分析

### 2.1 `engspirit` ELF 体检
| 检查项 | 结果 |
| :--- | :--- |
| **文件路径** | `seg06/QtPalmtop/bin/engspirit` |
| **文件体积** | `3,287,068` 字节（`3.13 MiB`） |
| **架构与格式** | `ELF 32-bit LSB executable, MIPS, MIPS-I (R3000) o32, little-endian, PIC/CPIC` |
| **入口地址 / 解释器** | `0x463b80` / `/lib/ld.so.1`（GNU/Linux 2.4.0 ABI） |
| **编译器 RPATH** | `/home/1500/source/np1500_sdk/qt-2.3.10/lib` |
| **符号表情况** | `file` 显示 `stripped`（`.symtab` 已裁剪），但 **`.dynsym`（`0x145d0` 字节）保留了 `4,625` 个已定义导出符号与 `586` 个未定义导入符号** |
| **C++ 类与函数可读性** | **极高**：`nm -D --defined-only -C` 可直接还原 **271 个 C++ 类/命名空间**与 **129 个全局函数**的完整签名（含 `vtable` / `typeinfo`） |

#### 已识别的核心 C++ 类与模块分布（来自 `.dynsym`）
1. **窗口框架与核心角色**：`QScreenWindows`（56 符号）、`T_start_win`、`T_room`（85 符号，家园主场景）、`T_smart_role`（47 符号，宠物角色与状态机）、`T_pet_status` / `T_pet_status_shape`、`T_head_movie`、`new_create_self` / `new_create_recommend` / `new_create_tip`（建宠流程）、`system_set`、`T_help` / `MainHelpWnd`。
2. **地图、寻路与探索战斗**：`TravelMaze` / `TravelMazeEx` / `InitMaze2`（80×80 迷宫寻路与队列）、`MapItems`、`NpcDialog`、`QPetTaskList`、`random_trigger_fight`（44 符号）、`random_trigger_select` / `answer` / `prize` / `punish`、`CaptureHintWnd`。
3. **商店、背包、装扮与医院**：`MainShop`、`VarietyShop`、`ShoppingArea`、`DepositArea`、`Back_DepositArea`、`Back_Variety`、`Back_ButtonArea`、`DecorateObject`、`EquipmentObject`、`T_hospital_dialog`、`HornorRoomWnd`、`LibraryWnd`。
4. **背单词与学园学习系统**：`WordQueue`（58 符号）、`WordCardWnd`、`StudySelectGradeWnd` / `StudySelectLessonWnd` / `StudyEditWordWnd`、`ReviewSelectLessonWnd` / `ReviewSelectPnumWnd`、`ContestSelectLessonWnd`、`WordQueueSchoolRecordWnd` / `WordQueueContestRecordWnd`、`ExciseResultWnd`、`CWJLDict*` 系列（30+ 个词库读取与相关词查询函数）。
5. **内置小游戏（均以独立窗口类硬编码）**：
   - `BasketGameWindow`（接苹果 / 篮子游戏，`exe_basketgame`）
   - `BaseGameWindow` / `game_base_view` / `game_bas_view` / `baswordview`（棒球游戏，`exe_basegame`）
   - `DrumMainWnd` / `QDrumRoll`（打鼓音游，`exe_drumgame`）
   - `MusicianMainWnd` / `QPianoKey`（钢琴/音乐家音游，`exe_pianogame`）
   - `BalanceWnd`（平衡木，`exeBalance`）
   - `ShotGameWnd`（趣味射击，`exe_shotgame`）
   - `SwimGameWnd`（花样游泳，`exe_swimgame`）
   - `MainLineWindow` / `game_line_view`（连线游戏，`exe_linegame`）
   - `eraser_bas_view` / `eraser_word_view`（橡皮擦猜词，`exe_erasergame`）
6. **专有资源与存档引擎**：`ResPack`（57 符号，含 `loadRessBinFile` / `unloadRessBinFile`）、`NsrFile`（25 符号，学习总记录）、`LsrFile`（19 符号，分课学习进度）。

### 2.2 `NEEDED` 动态库依赖清单与实际导入审计
`engspirit` 共声明 **16 个 `NEEDED` 共享库**（外加 1 个运行时 `dlopen`）：

| 类别 | 库名 | 所在位置（固件内） | 体积 / 符号 / Strip | `engspirit` 实际导入情况 |
| :--- | :--- | :--- | :--- | :--- |
| **标准系统 / C++** | `libc.so.6` | `seg04/lib/libc.so.6` | 1.48 MB / 2,063 / stripped | 标准 C 运行时 |
| | `libm.so.6` | `seg04/lib/libm.so.6` | 514 KB / 313 / stripped | 数学库 |
| | `libpthread.so.0` | `seg04/lib/libpthread.so.0` | 92 KB / 214 / stripped | POSIX 线程 |
| | `libdl.so.2` | `seg04/lib/libdl.so.2` | 11 KB / 16 / stripped | `dlopen` 加载 `libmplayer.so` |
| | `libstdc++.so.6` | `seg04/lib/libstdc++.so.6` | 1.15 MB / 3,183 / stripped | GNU C++ 标准库（STL） |
| | `libgcc_s.so.1` | `seg04/lib/libgcc_s.so.1` | 78 KB / 113 / stripped | GCC 异常 / 软浮点支持 |
| **Qt / Opie / 开源** | `libqte.so.2` | `seg06/qt-2.3.10/lib/libqte.so.2` | **6.34 MB / 12,199 / not stripped** | Qt/Embedded 2.3.10 GUI 核心 |
| | `libqpe.so.1` | `seg06/QtPalmtop/lib/libqpe.so.1` | 1.72 MB / 2,107 / stripped | **导入 23 个符号**：`QPEApplication`、`NMQWidget`、`NMTitleButtonsInterface`、`Global`、`QCopEnvelope`、`AppLnk` |
| | `libopiecore2.so.1` | `seg06/QtPalmtop/lib/libopiecore2.so.1` | 442 KB / 849 / stripped | **导入 0 个符号**（仅链接冗余，无需逆向） |
| | `libfreetype.so.6` | `seg06/qt-2.3.10/lib/libfreetype.so.6` | 524 KB / 348 / stripped | 字体渲染 |
| | `libpcre.so` | `seg06/QtPalmtop/lib/libpcre.so` | 170 KB / 49 / stripped | 正则表达式（被词库等依赖） |
| **诺亚舟私有引擎** | `libnmui.so.1` | `seg06/QtPalmtop/lib/libnmui.so.1` | 252 KB / 294 / stripped | **导入 0 个符号**（无需逆向） |
| | `libmadplayer.so` | `seg06/QtPalmtop/lib/libmadplayer.so` | 324 KB / 266 / stripped | **导入 7 个符号**：`InitMp3`、`playmp3`、`repeatPlaymp3`、`StopMp3`、`IsMp3OnIdle`、`getCurTime`、`setPlayerPostion` |
| | `libDictEngine.so` | `seg06/QtPalmtop/lib/libDictEngine.so` | 318 KB / 401 / stripped | **导入 4 个符号**：`Nkb_DictInit`、`Nkb_DictFinal`、`Nkb_GetEntryByIndex`、`Nkb_GetEntryIndexByHeadword`（读取 `NewKeBiao.bin` 等） |
| | `libdictDataParser.so` | `seg06/QtPalmtop/lib/libdictDataParser.so` | 182 KB / 219 / stripped | **导入 1 个符号**：`ParserBase::ParsePhonetic(char const*)` |
| | `libspeakword.so` | `seg06/QtPalmtop/lib/libspeakword.so` | 14.6 KB / 27 / stripped | **导入 7 个符号**：`Speakword_Init`、`Speakword_Final`、`SpeakwordByMp3Name`、`SpeakwordExistsByMp3Name`、`SpeakwordIsPlaying`、`SpeakwordSetMode`、`SpeakwordStop` |
| **运行时 `dlopen`** | `libmplayer.so` | `seg06/QtPalmtop/lib/libmplayer.so` | 5.71 MB | 通过 `dlsym` 获取 5 个导出：`InitMp4Media`、`PlayMp4MediaFileA`、`StopMp4Media`、`IsMp4OnIdle`、`DestroyMp4Media` |

---

## 三、资源结构盘点与用户空间缺口（缺失文件清单）

### 3.1 `seg07/pe/` 全量资源统计与结构
`seg07/pe/` 共包含 **2,308 个文件，总计 `43,145,506` 字节（`41.15 MiB` / `43.15 MB`）**：

| 扩展名 | 数量 | 总大小 | 用途说明 |
| :--- | ---: | ---: | :--- |
| `.png` | 2,085 | 24.38 MB | 地图背景、UI 控件、宠物/怪物/NPC 帧动画、小游戏素材（其中 `icons/` 根目录有 731 个 `<ID>.png`） |
| `.mp3` | 113 | 9.04 MB | BGM 与音效：`icons/sound/`（95）、`icons/Musician/`（13）、`icons/Drum/`（5） |
| `.ini` | 49 | 0.26 MB | **核心配置与数据表**（GB18030 编码）：地图、道具、家居、怪物、NPC、事件、任务、图片索引等 |
| `.db` | 22 | 2.63 MB | **注意**：全部是 Windows 资源管理器残留的 `Thumbs.db` 缩略图缓存，**不是数据库** |
| `.txt` | 13 | 0.04 MB | `help.txt`、`question.txt`（智力问答库）、`fight/frame_info.txt`、`pet_info/*.txt`、`ini/functions.txt` |
| `.ti` | 10 | 7.6 KB | 音游时间戳谱面：`DrumMusic1..5.ti`（5 个）、`pianomusic1..5.ti`（5 个），纯文本 `HH:MM:SS.mmm\t按键` |
| `.bin` | 5 | 1.80 MB | `icons/ress/` 下的道具/装扮/任务图形包（`RES\0` 格式） |
| `.jpg` | 4 | 0.37 MB | `icons/main_developer.jpg`、`main_hlp.jpg`、`main_playmethod.jpg`、`sysset_back.jpg` |
| 无扩展名 | 3 | 204 B | `ini/loadRess/{chicken,orangutan,pig}/resData`（各 68 B，三大初始宠物的初始背包二进制模板） |
| `.nwf` | 2 | 1.32 MB | `icons/nwf/2.nwf`、`4.nwf`（`NEPLAYERV1.00` 帧动画，分辨率 `320×240`） |
| `.dat` | 1 | 1.28 MB | `icons/nsr/nsr_res.dat`（魔数 `NFBI` v1，学习记录界面资源包） |
| `.bmp` | 1 | 24 KB | `icons/262146.bmp` |

#### `seg07/pe/ini/` 49 个配置文件与 `imageIDset.ini` 对应关系
- **地图配置（37 个）**：`1.ini` ~ `29.ini`（29 张主地图，如 `1.ini` 宠物学校 `640×240`、20×20 网格）、`world.ini`（世界地图 `320×240`）、`forest.ini`、`school.ini`、`sport.ini`、`map1-2.ini` ~ `map1-5.ini`，以及 2 个历史备份 `school(old).ini`、`sport(old).ini`。
- **全局数据表（10 个）**：`Items.ini`（300 件物品）、`Homes.ini`（14 件家具）、`monsters.ini`（40 种怪物与属性成长公式 `L*3+55` 等）、`npcs.ini`（23 个 NPC）、`events.ini`（87 个剧情/掉落事件）、`tasks.ini`（主线任务）、`imageIDset.ini`（1,337 条图片 ID 映射）、`home_dialog.ini`（家园宠物对白）、`index.ini`（场景 ID 映射）、`backup.ini`。
- **图片资源完整性核验**：`imageIDset.ini` 共登记 **1,337** 个 ID：
  - **589 个** 以 `<ID>.png/.bmp` 散文件形式直接存在于 `seg07/pe/icons/`（含全部 29 张地图、44 个 NPC、32 个怪物图标、66 个半身像、414 个怪物战斗/待机动画、4 个物品）；
  - **84 个**“宠物形象”对应 `seg07/pe/icons/walk_animation/` 下的命名序列帧；
  - 其余 **664 个**（物品图标/墙纸/地砖/大图/饰物多视图）打包在 `seg07/pe/icons/ress/*.bin`（`consume.bin`、`decorate.bin`、`equip.bin`、`misson.bin`、`primp.bin`，内部条目数 `49+268+57+10+250 = 634`）。
- **词库与单词发音（位于 `seg07/` 根目录，完整存在）**：
  - `seg07/NewKeBiao.bin`（1,059,441 B，供 `libDictEngine.so` 读取新课标词库）
  - `seg07/realmp3_Sound.bin`（148.68 MB）+ `seg07/longman_mp3_index.bin`（457.6 KB，供 `libspeakword.so` 播放单词真人发音）。

### 3.2 硬编码路径审计与缺口（缺失文件）清单
对 `engspirit` 与私有库中全部路径字符串进行解析映射，区分**运行时自动生成**、**真实缺失**与**路径拼接伪缺失**：

#### A. 运行时自动生成的存档与配置（`/Settings/`，原机位于 `ubi0:Settings`，非缺失素材）
- `/Settings/pe/petData`、`/Settings/pe/homeData`、`/Settings/pe/armsData`、`/Settings/pe/resData`（初始新建宠物时由 `ini/loadRess/<pet>/resData` 模板初始化）
- `/Settings/pe/pettask.db`（任务进度存档）
- `/Settings/pe/engspirit.nsr`（学习进度记录，由 `NsrFile::createNullNsrFile()` 生成）、`/Settings/pe/engspirit.set`（游戏设置）
- `/Settings/np1000/pe/petrundata.ini`（历史/运行时配置）

#### B. 固件 dump 中确实缺失的文件清单
| 缺失路径（硬编码） | 所属区域 | 影响评估 |
| :--- | :--- | :--- |
| `/mnt/UsrDisk/head_movie.avi` | 用户盘（可选） | 片头动画，缺失时跳过，不影响核心玩法 |
| `/mnt/UsrDisk/demo.avi` | 用户盘（可选） | 开发者/宣传演示视频，缺失时跳过 |
| `/mnt/UsrDisk/upgrade_pic.dat` | 用户盘（可选） | 宠物进化动画补丁包，代码内置容错日志 `WARNING : no upgrade_pic.dat !` |
| `/mnt/UsrDisk/noah_pet.reset` | 用户盘（调试标记） | 存在时触发重置 `rm /Settings/pe/pet*`，非游戏资源 |
| `/mnt/Data/pe/icons/sound/bmusic10to17.mp3` | `seg07/pe/icons/sound/` | 10~17 号地图 `.ini` 引用的 BGM（当前仅存 `bmusic1~4.mp3` 与 `bmusic5to9.mp3`） |
| `/mnt/Data/pe/icons/sound/bmusic18to27.mp3` | `seg07/pe/icons/sound/` | 18~27 号地图 `.ini` 引用的 BGM（可用已有 BGM 兜底） |
| `/mnt/Data/pe/icons/sound/bmusic28to29.mp3` | `seg07/pe/icons/sound/` | 28~29 号地图 `.ini` 引用的 BGM（可用已有 BGM 兜底） |
| `/mnt/Data/pe/icons/menu_base_{article,help,status,system,task}_disable.png` | `seg07/pe/icons/` | 5 个禁用态按钮图标（`seg06/np1000.bak/pe/` 中亦无，疑似早期 UI 废弃路径） |
| `/mnt/Data/pe/ini/petrundata.ini` | `seg07/pe/ini/` | 运行时动态/旧版配置路径（与 `/Settings/np1000/pe/petrundata.ini` 对应） |

#### C. “伪缺失”路径（前缀拼接或打包所致，实际资源均完整）
- `/word/big/a.png`..`z.png`、`/word/big_30/a.png`..`z.png`：代码将后缀拼接到 `/mnt/Data/pe/icons/eraser` 与 `/mnt/Data/pe/icons/line` 下，实际文件完整存在于 `icons/eraser/word/big/` 与 `icons/line/word/big_30/`。
- `/mnt/Data/pe/icons/new_create_self_back_`：前缀拼接 `1.png` / `2.png` / `3.png`，实际文件 `new_create_self_back_1..3.png` 完整存在。
- `/mnt/Data/pe/icons/equipment/`、`/mnt/Data/pe/icons/ress/images/`：已打包进 `icons/ress/equip.bin` 等 5 个 `RES\0` 包中。

---

## 四、架构定性、Windows 原生移植路线与 Ghidra 反编译清单

### 4.1 架构定性：**“高度数据驱动的 RPG 主引擎 + 纯 C++ 硬编码小游戏与逻辑”**
- **数据驱动层（直接复用，零逆向逻辑成本）**：
  - 全部 29+ 张地图拓扑与碰撞网格（`lineSet0..N`）、NPC 对话、40 种怪物成长公式（如 `charm=L*3+55`）、300 件物品、14 件家具、87 个事件、任务链、音游 `.ti` 谱面、答题库 `question.txt` 均外置为明文 `.ini` / `.txt` / `.ti`。
- **C++ 硬编码层（需要逆向还原）**：
  - 主循环与 UI 状态机（`T_room`、`T_smart_role`、80×80 迷宫寻路 `TravelMazeEx`、回合战斗与升级公式、公式求值器）；
  - **9 个内置小游戏**（接苹果、棒球、打鼓、钢琴、平衡木、射击、游泳、连线、橡皮擦）完全硬编码在 `engspirit` 的各自 `*Wnd` / `*view` 类中；
  - 专有二进制解包与存档格式：`RES\0`（`loadRessBinFile`）、`NFBI`（`nsr_res.dat`）、`NEPLAYERV1.00`（`.nwf`）、`petData` / `homeData` / `armsData` / `resData` / `pettask.db` / `.nsr` / `.lsr`。

### 4.2 Windows 原生重写技术栈建议
1. **显示与分辨率**：核心画布原生为 **`320×240`（QVGA）**（滚动大地图为 `640×240` / `640×480` / `320×480`）。Windows 端建议以 `320×240` 逻辑离屏缓冲渲染，支持整数倍缩放（2×/3×/4×，如 `960×720` 或 `1280×960`）+ 最近邻/锐利缩放。
2. **输入映射（触屏 + `keymap.yaml` 实体按键双模式）**：
   `engspirit` 同时重载了 84 个 `keyPressEvent` / `mousePressEvent` 等事件，因此 Windows 端需同时支持鼠标点击（模拟电容/电阻触摸屏）与键盘映射（参考 `keymap.yaml`）：

   | NP1380/NP1500 硬件按键 | `keymap.yaml` 键位 | Windows 推荐映射 |
   | :--- | :--- | :--- |
   | 方向键 `UP/DOWN/LEFT/RIGHT` | `up` / `down` / `left` / `right` | `↑` / `↓` / `←` / `→`（或 `WASD`） |
   | `ENTER` / `ESCAPE` | `ret` / `esc` | `Enter` / `Esc` |
   | `MENU` / `SOUND` | `f1` / `f2` | `F1`（菜单） / `F2`（发音/音效） |
   | `PAGE UP` / `PAGE DOWN` | `pgup` / `pgdn` | `PageUp` / `PageDown` |
   | `VOL+` / `VOL-` | `equal` / `minus` | `+` / `-`（音量调节） |

3. **推荐技术栈**：
   - **首选方案：C++20 + SDL2/SDL3 + SDL_image + SDL_mixer + SDL_ttf**（或 **miniaudio** 播 MP3）。轻量、跨平台、原生支持 `320×240` 逻辑分辨率整数缩放、低延迟音频与键盘/鼠标事件，且便于直接移植逆向出的 C++ 结构体与算法（`TravelMazeEx`、公式、`.bin` 解析器）。
   - **备选方案：C++ + Qt 6（`QWidget` / `QPainter`）**。若希望最大程度贴合原版 `QScreenWindows` / `QPixmap` / `QTimer` 信号槽结构，Qt 6 迁移最自然，但安装包体积与音频依赖略重于 SDL。
4. **词库与发音替换策略**：无需移植 `libmadplayer.so` 与 `libspeakword.so` 的音频驱动代码。只需逆向出 `NewKeBiao.bin` 与 `longman_mp3_index.bin` + `realmp3_Sound.bin` 的索引偏移格式（通常 `realmp3_Sound.bin` 内直接拼接了 MP3 片段），Windows 端直接用 `miniaudio` / `SDL_mixer` 解码播放。

### 4.3 下一步送入 Ghidra（MIPS32 LE o32）反编译清单
Ghidra 处理器选择：**`MIPS:LE:32:default`**（`o32` ABI）。利用 `.dynsym` 中保留的完整 C++ 符号，按以下优先级推进：

| 优先级 | 目标二进制文件（相对路径） | 需反编译的关键符号 / 模块 | 目的 |
| :---: | :--- | :--- | :--- |
| **P0** | `seg06/QtPalmtop/bin/engspirit` | `loadRessBinFile`、`ResPack::*`、`NsrFile::*`、`LsrFile::*`、`T_smart_role::*`、`T_room::*` | 还原 `ress/*.bin` (`RES\0`)、`nsr_res.dat` (`NFBI`)、`.nwf`、`resData`/`petData`/`homeData`/`armsData` 存档与动画格式 |
| **P0** | `seg06/QtPalmtop/bin/engspirit` | `TravelMazeEx`、`random_trigger_fight::*`、战斗属性/经验/伤害计算函数 | 还原地图寻路、遇敌、战斗数值与事件触发机制 |
| **P1** | `seg06/QtPalmtop/bin/engspirit` | 9 个小游戏类：`BasketGameWindow`、`BaseGameWindow`、`DrumMainWnd`、`MusicianMainWnd`、`BalanceWnd`、`ShotGameWnd`、`SwimGameWnd`、`MainLineWindow`、`eraser_bas_view` | 逐个还原硬编码小游戏玩法与判定逻辑 |
| **P1** | `seg06/QtPalmtop/lib/libDictEngine.so` | `Nkb_DictInit`、`Nkb_GetEntryByIndex`、`Nkb_GetEntryIndexByHeadword` | 还原 `NewKeBiao.bin` 二进制词库格式（可与 `engspirit` 内置的 `CWJLDict*` 交叉参考） |
| **P1** | `seg06/QtPalmtop/lib/libspeakword.so` | `Speakword_Init`、`SpeakwordByMp3Name`、`SpeakwordExistsByMp3Name` | **仅 14.6 KB / 27 个符号！** 极易反编译，直接拿到 `longman_mp3_index.bin` + `realmp3_Sound.bin` 单词发音提取算法 |
| **P2** | `seg06/QtPalmtop/lib/libdictDataParser.so` | `ParserBase::ParsePhonetic` | 还原音标文本解码规则（仅需看这 1 个函数） |
| **无需** | `libnmui.so.1`、`libopiecore2.so.1`、`libmadplayer.so`、`libqpe.so.1`、`libmplayer.so` | — | 前二者 0 导入；`libmadplayer` 为标准 MP3 播放；`libqpe` 为窗口外壳；`libmplayer` 仅播可选 AVI |
