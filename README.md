# 像素打砖块 · 解压小游戏

一个纯代码实现的像素风打砖块游戏，包含 **C 版（breakout2）** 与 **Java 版（breakout-java）** 两个可独立运行的版本。两者的玩法、关卡配置格式和统计口径一致，均无第三方依赖：程序化合成音效（不依赖音频文件）、12 个像素图案关卡、当局统计、鼠标挡板、水平 / 2D 双模式、关卡编辑器与窗口等比缩放。

Java 版由 C 版完整移植并进一步扩展，是当前功能最全的版本，**推荐直接玩 Java 版**。

## 目录结构

```
打砖块解压小游戏/
├── README.md            # 本文件：项目总览与快速开始
├── breakout-java/       # Java / Swing 版（推荐，功能扩展版）
│   ├── PLAY.bat         # 双击即玩（自动编译 + 启动水平版）
│   ├── PLAY_2D.bat      # 双击即玩（2D 自由挡板版）
│   ├── README.md        # Java 版详细文档
│   ├── src/             # Java 源码与自测程序
│   ├── levels.txt       # 12 关高密度贴顶配置及道具/砖块参数
│   └── out/             # 编译产物（class + levels.txt + 验证截图）
└── breakout2/           # C / Win32 GDI 版（原始增强版）
    ├── breakout.exe     # 水平版可执行文件
    ├── breakout_2d.exe  # 2D 自由挡板版可执行文件
    ├── build.bat        # 一键编译出上述两个 exe（MinGW）
    ├── README.md        # C 版详细文档
    ├── *.c / *.h        # C 源码、头文件与五套逻辑自测
    └── levels.txt       # 12 关配置（须与 exe 同目录）
```

## 快速开始（Windows）

### Java 版（推荐）

双击 `breakout-java\PLAY.bat` 即可开始；想要挡板可上下移动，双击 `breakout-java\PLAY_2D.bat`。脚本会自动查找 JDK（优先 `E:\computer_major\java2\jdk17`，找不到则用 PATH 中的 `javac`/`java`）、重新编译源码、把 `levels.txt` 复制到 `out\` 并启动游戏。游戏中随时按 `M` 切换水平 / 2D 模式。

仅编译不启动：`breakout-java\build.bat`。手动命令：

```bat
cd breakout-java
javac -encoding UTF-8 -d out src\*.java
copy levels.txt out\
cd out
java -Dfile.encoding=UTF-8 BreakoutApp        :: 水平版
java -Dfile.encoding=UTF-8 BreakoutApp free   :: 2D 版
```

### C 版

直接双击 `breakout2\breakout.exe`（水平版）或 `breakout2\breakout_2d.exe`（2D 版）；需要重新编译时运行 `breakout2\build.bat`（优先 `C:\MinGW64\bin\gcc.exe`，否则用 PATH 中的 `gcc`）。`levels.txt` 必须与 exe 放在同一目录，找不到时游戏会用内置关卡兜底启动。

## 两版对比

| 项目 | breakout2（C 版） | breakout-java（Java 版，推荐） |
|---|---|---|
| 技术栈 | C11 + Win32 GDI + `waveOut` | Java 17 + Swing 双缓冲 + `javax.sound.sampled` |
| 启动方式 | 现成 exe 双击 / `build.bat` 编译 | `PLAY.bat` / `PLAY_2D.bat` 双击即玩 |
| 运行依赖 | Windows，重新编译需 MinGW | JDK 17（脚本自动探测） |
| 关卡网格 | 70×24，砖块区顶部 Y=84 | 75×40，砖块贴屏幕顶（Y=0） |
| 砖块种类 | 4 种（含钢砖、奖励砖） | 6 种（新增蓝砖、白银，蓝白铺底） |
| 道具 | 8 种（含加宽挡板、得分） | 14 种（删除加宽/得分，新增球数 +5、×4、²、镜像分裂、辐射、孢子等） |
| 球数上限 | 由对象池容量决定 | 1024 球上限，O(1) 槽位分配 |
| 音效开关 | `N` 键开关 | 默认开启，无开关键（无音频设备时静默降级） |
| 逻辑 / 渲染 | 逻辑 125Hz，渲染限帧 60fps | 逻辑 125Hz，渲染 60fps，BufferedImage 双缓冲 |
| 共同功能 | 12 关、程序化音效、当局统计、鼠标挡板、编辑器、窗口缩放 | 同左 |

## 操作说明

| 场景 | 按键 / 鼠标 |
|---|---|
| 首页 | `↑↓` 或鼠标点击选择，`Enter` 确认（开始游戏 / 关卡自定义 / 退出） |
| 编辑器 | `方向键` 移动，`1~4` 选砖，`0` 擦除，`空格` 放置，鼠标左键画 / 右键擦，`[` `]` 切关，`Enter` 保存到 `levels.txt`，`Esc` 返回 |
| 游戏中 | `鼠标` 控制挡板，`空格` 发球 / 发射激光，`M` 切换水平 / 2D，`P` 暂停，`R` 重开，`Esc` 返回首页；C 版另有 `N` 音效开关 |

水平版挡板固定在底部、只跟随鼠标 X；2D 版挡板跟随鼠标 X+Y，可上下移动。窗口可自由缩放，画面等比缩放居中，布局不会错乱。

## 配置与关卡

两个版本都由 `levels.txt` 数据驱动，改完重开生效，也可以通过首页的编辑器直接修改并保存。配置包含逻辑分辨率（`SCREEN`）、网格与砖块区顶部位置（`GRID`）、生命数、挡板/球参数、道具基础掉落率（`DROP`）、砖块定义（`BRICK`）和道具权重（`POWER`），其后是 12 关的像素字符网格（`.` 为空，数字为砖块类型）。

关卡可用 `gen_levels.py` 重新生成：C 版生成双塔、笑脸、心形、太空侵略者等像素图案；Java 版生成蓝白铺底并挖空出矩形/椭圆/菱形/阶梯的高密度图案。

## 自测与验证

- C 版：`breakout2\` 下的 `test_logic.c`、`test_stats.c`、`test_power.c`、`test_mouse.c`、`test_editor.c` 为五套逻辑自测；`verify.py`、`verify_resize.py` 做截图与缩放验证。具体编译命令见 `breakout2/README.md`。
- Java 版：`breakout-java\out` 下运行 `java -Dfile.encoding=UTF-8 TestLogic` 执行无界面逻辑自测；`verify.py`、`verify_layout.py` 做 GUI 与布局截图验证。详见 `breakout-java/README.md`。
- `shot_*.png`（Java 版）与 `shot2_*.png`（C 版）为菜单、编辑器、道具与缩放效果的验证截图，可直接查看。

---

各版本的完整功能清单、道具表、配置字段与源码结构，请分别参见 `breakout-java/README.md` 与 `breakout2/README.md`。
