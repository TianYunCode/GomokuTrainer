# 五子棋训练器（GomokuTrainer）v1.3.8

Qt 6 / C++17 编写的人机对弈五子棋训练工具，AI 使用现成的 Gomocup（pbrain）引擎
（Rapfi、Yixin2018、Tito2014、PentaZen2021、Pela2023、HForbid、HGarden、Hewer12、RenjuSolver）。
引擎以子进程方式通过 stdin/stdout 通信，不读取任何游戏内存。

![主界面](screenshots/main-window.png)
![开局设置](screenshots/setup-dialog.png)

## 功能

- 开局设置：规则（无禁手自由规则 / 有禁手连珠规则）、执黑或执白、引擎选择、
  每手思考时限、坐标显示、禁手是否直接判负。
- 引擎内置：AIEngine 文件夹随程序一起打包，放在 exe 同目录即可自动识别，不需要选目录。
- 连珠禁手判定：黑方长连、四四、三三禁手（含假三、禁手递归判断），黑方恰好五连获胜，
  白方五连及长连获胜；禁手点在棋盘上用红叉标出，点击禁手点会被拒绝并提示原因。
- 对局流程：悔棋（回到自己的回合，可反复重试同一局面）、交换执子、重新开始、认输。
- 菜单栏与工具栏：对局（新对局 Ctrl+N、悔棋 Ctrl+Z、交换执子 Ctrl+T、重新开始 Ctrl+R、
  保存棋谱 Ctrl+S、认输 Ctrl+L、退出 Ctrl+Q）、视图（显示坐标 Ctrl+K）、帮助（关于）。
- 右侧面板：当前状态（含引擎思考计时）、棋谱（黑/白每一手坐标，点击任意一手在棋盘高亮）、
  引擎输出（深度、节点数、速度、每手用时）。
- 棋盘：木质底色、棋子光影、最后一手红点、成五高亮、悬停预览与十字辅助线、A–O / 1–15 坐标、
  状态栏实时显示鼠标所在坐标；对局结束显示“你赢了/你输了”横幅和“再来一局”按钮。
- 应用图标：可执行文件带 PE 图标（资源管理器、任务栏、窗口图标），由 tools/make_icon.py 生成。
- 设置保存在 exe 同目录的 GomokuTrainer/GomokuTrainer.ini（便携）。

## 运行

直接运行打包版：../GomokuTrainer-win64/GomokuTrainer.exe，
或运行安装包 GomokuTrainer_Setup_1.3.8.exe（Inno Setup，开始菜单 / 可选桌面快捷方式）。

## v1.3.8 新增
- 修复五手两打白方第 4 手后黑方双候选阶段未触发的问题
- 修复 Soosorv-8 两次换色、候选数声明、候选选择和后续对局流程

## v1.3.7 新增
- 复盘逻辑拆分为 mainwindow_review.cpp，工程结构更清晰
- 分析面板拆分为 mainwindow_analysis.cpp，对局流程拆分为 mainwindow_game.cpp；禁手判定改为记忆化递归


## v1.3.6 新增
- 保存/载入 SGF / JSON 变招分支；复盘“切换变招…”（Ctrl+B）
- 英文翻译补齐到 281 条，core_extra 测试扩充到 16 项

## v1.3.5 新增
- Soosorv-8 开局（连珠）：26 定式、两次换色、白方声明 1–8 个候选、白方二/多选一
- 英文翻译补齐到 274 条，UI 测试扩充到 11 项

## v1.3.4 新增
- 五手两打 / RIF 开局（连珠）：前三手定式 → 选择执子 → 黑方双候选 → 白方二选一
- 英文翻译补齐到 260 条，UI 测试扩充到 10 项

## v1.3.3 新增
- Swap2 开局（自由规则）：前三手自动摆出，人类执白可在“继续执白 / 换色 / 加两子”之间选择
- 英文翻译补齐到 247 条，并新增开局设置回归测试

## v1.3.2 新增
- 英文界面（视图 → 语言 / Language → English，重启后生效；234 条翻译全部完成）
- 连珠“三手交换”（人类执白时前三手后可选择交换执子）
- 引擎对战新增“循环赛（全部内置引擎两两对战）”
- 棋盘样式：经典木纹 / 素雅浅色 / 墨韵深色
- 引擎线程数 / 哈希内存配置（Rapfi 写入 config.toml 并发送 INFO max_memory）
- 后台思考（ponder，仅 Rapfi）与“催促引擎（STOP）”菜单项
- 对局统计扩展：引擎平均用时、禁手次数、最近对局历史
- 连续失败 3 次自动禁用引擎；悬停禁手说明、首手天元提示
- CI：tag 触发自动生成便携包 + Inno Setup 安装包 + GitHub Release

## v1.3.1 新增
- 引擎对战对话框（Ctrl+M）：任选两个引擎、局数、时限、规则，黑白轮换自动对战，列出每局结果
- F6 提示最佳点；落子后若与引擎推荐不同，状态栏提示“引擎更推荐 …”
- GitHub Actions CI、LICENSE（MIT）、CHANGELOG

## v1.3.0 新增
- 分析面板（F5）：Rapfi / Yixin 多点分析（YXNBEST），棋盘上显示候选点排名与评分
- 复盘：打开 SGF/JSON 棋谱，←/→ 翻手、Home/End 首尾、Ctrl+Enter 从当前手继续
- 连珠 26 种开局识别（状态栏显示开局名）与“指定开局”自动摆前三手
- 我的每手时限（倒计时，超时判负）、对局统计（各引擎胜负记录）
- 视图：坐标从下往上、深色/浅色主题、落子音效、显示协议原文
- 键盘落子：方向键移动光标、回车/空格落子
- 引擎修复：Rapfi 连珠规则码修正为 4（原 5 被当作 Swap1）；RenjuSolver 看门狗放宽到 180 秒

首次启动会弹出“开始新对局”对话框。整个 GomokuTrainer-win64 文件夹可整体拷到其他电脑使用，
引擎在 exe 同目录的 AIEngine 里，下拉框直接显示名称（Rapfi（推荐）、Yixin2018、Tito2014、
HForbid（支持禁手）等）。

## 构建

环境：Qt 6.9.3（MinGW 13.1 64-bit）、CMake、Ninja。

    set PATH=D:\Qt\6.9.3\mingw_64\bin;D:\Qt\Tools\mingw1310_64\bin;D:\Qt\Tools\Ninja;%PATH%
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
          -DCMAKE_PREFIX_PATH=D:/Qt/6.9.3/mingw_64 ^
          -DCMAKE_CXX_COMPILER=D:/Qt/Tools/mingw1310_64/bin/g++.exe
    cmake --build build

## 测试

四个 QtTest 目标，全部在 QT_QPA_PLATFORM=offscreen 下后台运行，不弹窗口：

    set QT_QPA_PLATFORM=offscreen
    set QT_QPA_FONTDIR=C:/Windows/Fonts
    build\test_rules.exe     # 13 项：胜负与禁手规则
    build\test_engine.exe    # 6 项：pbrain 协议（BEGIN / TURN / BOARD）
    build\test_ui.exe        # 7 项：完整人机对局、悔棋、引擎执黑、认输结果、设置框渲染
    build\test_stress.exe    # 9 项：引擎对弈整局、随机人机对局、思考中悔棋/重开、禁手扫描性能

test_ui.exe 设置环境变量 GOMOKU_SHOT_DIR=<目录> 时会把界面截图保存到该目录。

## 引擎兼容性（实测）

| 引擎（下拉框显示名） | 版本 | 位数 | 许可 | 实际文件 |
| --- | --- | --- | --- | --- |
| Rapfi（推荐） | 0.45.2 | 64 位 AVX2 | GPL-3.0 开源 | AIEngine/Rapfi/pbrain-rapfi-windows-avx2.exe |
| Yixin2018 | 0.7.13 | 64 位 | 闭源 | AIEngine/Yixin2018/pbrain-Yixin2018.exe |
| Tito2014 | 1.3.2 | 32 位 | 闭源 | AIEngine/Tito2014/pbrain-Tito2014.exe |
| Tito2010 | 1.3 | 32 位 | 闭源 | AIEngine/Tito2010/pbrain-Tito2010.exe |
| HForbid（支持禁手） | Garden 0.4 (2006) | 32 位 | 闭源 | AIEngine/HForbid(支持禁手)/pbrain-HForbid.exe |
| PentaZen2021 | 0.4.18 | 64 位 | GPL-3.0 开源 | AIEngine/PentaZen2021/pbrain-PentaZen21_15.exe |
| Pela2023 | 7.9 | 64 位 | 闭源 | AIEngine/Pela2023/pbrain-pela.exe |
| Hewer12 | 3.4 | 32 位 | 闭源 | AIEngine/hewer12/pbrain-hewer12.exe |
| HGarden | Garden 0.4 (2006) | 32 位 | 闭源 | AIEngine/HGarden/pbrain-HGarden.exe |
| RenjuSolver | 2008 | 32 位 | 闭源 | AIEngine/renjusolver/pbrain-RenjuSolver.exe |

说明：引擎是否真正遵守禁手取决于引擎自身。本程序在连珠规则下始终按连珠规则判定：
人类执黑时禁止落禁手点；引擎执黑若走出禁手则判黑负。练连珠建议选 HForbid 或 Yixin。

版本来源：以上版本均为 Gomocup 官方下载页（https://gomocup.org/download-gomoku-ai/）
列出的最新版；HForbid / HGarden / RenjuSolver 不在 Gomocup 列表，保持 2006–2008 年的原版。
Hewer 2018（4.0.11.424，64 位）是最新版但实测收到 TURN 后崩溃（0xC0000005），故保留可用的 Hewer12。
Tito 2014 仍只有 32 位版。

Rapfi 说明：64 位、GPL-3.0 开源，源码在 third_party/rapfi（与上游 commit 79f5d56 一致，
https://github.com/dotb1ue/rapfi），AIEngine/Rapfi 下附 Copying.txt 与 SOURCE.txt；
必须与 config.toml、model210901.bin、4 个 mix9svq*.bin.lz4 权重放在同一目录。
PentaZen 2021 同为 GPL-3.0 开源引擎（https://github.com/schibir/PentaZen）。

## 代码结构

    src/core/board.*          棋盘状态、胜负判定、连珠禁手判定
    src/core/engineclient.*   pbrain 协议客户端（QProcess 异步）
    src/core/engineregistry.* 引擎目录扫描
    src/ui/boardwidget.*      棋盘绘制与鼠标交互
    src/ui/setupdialog.*      开局设置对话框
    src/ui/mainwindow.*       对局流程控制
    tests/                    test_rules / test_engine / test_ui

## 协议要点

- START 15、INFO timeout_turn <ms>、INFO rule <mask>（bit0 恰好五连，bit2 连珠）、
  BEGIN（引擎先行）、TURN x,y（人类落子）、BOARD + x,y,1|2 + DONE（1=引擎自己的子，2=对手）。
- 悔棋或同步局面时重启引擎进程并用 BOARD 重放当前局面，保证引擎内部状态与界面一致。
- 引擎回复坐标与 MESSAGE ... 调试信息按行解析。
- 子进程使用自写的 ChildProcess（Win32 匿名管道 + CreateProcessW），不用 QProcess：
  Qt 的命名管道/创建参数会触发 Yixin 加壳保护（“请关闭调试或监控工具后再试”）。

## 致谢与许可

- 棋盘绘制与界面思路参考了 MIT 许可项目 keyu-tian/Cpp-Gomoku-with-AI
  （https://github.com/keyu-tian/Cpp-Gomoku-with-AI），仅借鉴绘制风格，未复制其 AI 代码。
- 各 pbrain 引擎版权归原作者所有，本程序只做进程调用，不修改、不分发引擎文件。
