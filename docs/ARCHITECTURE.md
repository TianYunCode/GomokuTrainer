# 五子棋训练器架构说明

## 模块划分

- src/core/board.*：棋盘状态、五连判定、连珠禁手判定（长连 / 四四 / 三三）。
- src/core/engineclient.*：Gomocup(pbrain) 协议客户端。负责启动/重启引擎、START/INFO/BEGIN/TURN/BOARD、
  看门狗超时、STOP/PONDERING、Rapfi/Yixin 扩展（YXNBEST、YXBOARD）以及原始协议日志信号。
- src/core/childprocess.*：Win32 匿名管道 + CreateProcessW 的子进程封装（避免触发部分加壳引擎的反调试弹窗）。
- src/core/engineregistry.*：扫描 exe 同目录的 AIEngine 文件夹并给出显示名与排序。
- src/core/openings.*：26 种连珠开局识别与定义表。
- src/core/gamerecord.*：SGF / JSON 棋谱序列化与反序列化。
- src/ui/boardwidget.*：棋盘绘制、落子/悬停/键盘交互、禁手红叉、候选点与结果横幅。
- src/ui/setupdialog.*：开局设置对话框（规则、执子、引擎、时限、开局、线程/哈希、ponder 等）。
- src/ui/matchdialog.*：引擎对战 / 循环赛对话框，负责调度黑白轮换并记录结果。
- src/ui/mainwindow.*：主窗口与对局流程（落子、悔棋、复盘、分析、统计、视图选项、限时）。

## 数据流

1. 设置对话框生成 GameSetup；MainWindow::beginGame 重置棋盘与引擎状态，按指定开局摆前三手。
2. 人类落子经 playHumanMove → placeMove → judgeMove（胜负/禁手）→ askEngineMove。
3. EngineClient 通过 stdin 发送 TURN，stdout 解析坐标后发出 moveReady；MainWindow::onEngineMove 再次 judgeMove。
4. 悔棋/同步局面使用 BOARD + DONE 重放当前局面（syncPosition 不发送 BEGIN）。
5. 分析使用独立的 analysisEngine_，发送 YXBOARD + YXNBEST，候选点回填棋盘与表格。

## 线程与进程

引擎全部以子进程运行，不读取任何游戏内存。Rapfi 的线程数/哈希内存在每次启动前写入其
config.toml（default_thread_num、default_tt_size_kb），其余引擎通过 INFO max_memory 收到上限。

## 测试

- test_rules：胜负、禁手边界。
- test_engine：pbrain 协议（BEGIN / TURN / BOARD）。
- test_ui：人机对局、悔棋、引擎执黑、认输、设置框、引擎对战。
- test_stress：引擎对弈整局、随机人机对局、思考中悔棋/重开、禁手扫描性能。
- test_core_extra：开局识别、SGF/JSON 往返。
