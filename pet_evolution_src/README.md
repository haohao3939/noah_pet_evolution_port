# 宠物创世纪 (Pet Evolution) Windows 移植版源码

原诺亚舟 NP1380 平台游戏《宠物创世纪》的 Windows C++20 逆向移植版源码。

> **声明**：本仓库仅包含引擎与游戏逻辑源码，不包含原版游戏版权资源文件（音视频、词典、图片、存档等）。运行游戏前需自行从原版设备提取资源并放入 `assets/` 目录。

## 目录结构

- `src/`：C++20 源码与 `CMakeLists.txt`
  - `config/`：按键映射加载 (`Keymap`)
  - `formats/`：原版资源与存档格式解析 (`IniParser`、`RessPack`、`NfbiPack`、`CwjlDict`、`SysDict`、`SaveManager`、`NwfPlayer`)
  - `game/`：主游戏逻辑与小游戏 (`App`、`MiniGames`)
  - `ui/`：文本渲染与帮助弹窗 (`TextRenderer`、`HelpPopup`)
  - `video/`：视频播放 (`VideoPlayer`)
  - `resources/`：Windows 图标与资源脚本
- `keymap.yaml`：默认键盘按键映射配置
- `docs/`：逆向分析报告与原版对比审计文档

## 构建要求

- **CMake** >= 3.20
- **MinGW-w64**（支持 C++20 的 GCC）
- 第三方依赖（需放置在项目根目录下的 `third_party/`，路径需与 `src/CMakeLists.txt` 一致）：
  - `third_party/SDL2/x86_64-w64-mingw32`
  - `third_party/SDL2_image/x86_64-w64-mingw32`
  - `third_party/SDL2_mixer/x86_64-w64-mingw32`
  - `third_party/ffmpeg`

## 编译步骤

```powershell
cmake -S src -B build -G "MinGW Makefiles"
cmake --build build
```

编译完成后，可执行文件 `pet_evolution.exe` 及所需运行时 DLL 会生成在 `build/` 目录中。
