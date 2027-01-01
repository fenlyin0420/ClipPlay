# Qt 视频播放器（QtVideoPlayer）

基于 **Qt 6 + FFmpeg** 的 Windows 桌面视频播放器，支持主流视频格式、
0.1x~16x 倍速播放（变速不变调）、多片段标记与**无损剪辑导出**（流复制，不重新编码）。

## 功能

- **视频播放**：FFmpeg 软解码，支持 MP4 / MKV / AVI / MOV / WMV / FLV / WebM / TS / MPG / RMVB 等主流格式
- **音画同步**：解码和界面共用单调媒体时钟，按帧时间戳预解码和显示；
  音频背压入环形缓冲不丢样本；
  实测 1x 倍速下墙钟、时间标签、视频帧时间戳三者一致
- **深色播放工作区**：文件名与媒体信息、统一播放控件、可收起的片段面板和宽幅时间线。
  支持拖放打开和快速重新打开最近的 8 个视频。
- **时间线剪辑**：刻度尺、片段色块和播放头，
  片段块可整体拖动、拖边调整入/出点，入/出点手柄可拖，
  空白处拖动 = scrub 播放头，双击片段 = 跳转
- **倍速播放**：0.1×–16.0×，精度 0.1×（常用倍速菜单、1.0× 常速与自定义输入）
  - 音频采用 WSOL 时域拉伸，**变速不变调**
- **进度控制**：视口进度条、时间线刻度尺和空白轨道均可点击或拖动跳转，
  滚轮 ±5s、方向键 ±5s、`,` / `.` 逐帧步进
- **片段标记**：`[` 设入点、`]` 设出点；**设出点后自动添加片段**；
  时间线上实时显示待定区域与已添加片段
- **多片段管理**：右侧面板列表支持定位 / 删除 / 多选
- **无损导出**：调用 FFmpeg 以 `-c copy` 流复制导出，**不重新编码、画质无损**
  - 一次可导出多个片段（每个片段单独成文件）
  - 可选「合并为一个文件」（concat 流复制，要求各片段编码一致）
  - 可选容器：与源相同 / MP4 / MKV / TS
  - 命名模板：`{name}` `{index}` `{start}` `{end}`
- **全屏播放**：点击控制条右端图标、按 F 或双击画面切换全屏，Esc 退出。
  全屏沿用窗口播放控件，移动鼠标显示控制条，鼠标离开控制条并停止活动后自动隐藏。
- 音量 / 静音、循环播放、拖放打开、窗口布局记忆

> **关于无损剪辑的说明**：流复制不重编码，但切割点只能对齐到**关键帧**
> （这是无损剪辑的固有限制）。导出片段会从入点之前最近的关键帧开始，
> 时长可能与标记值有小幅偏差（通常 ≤ 一个 GOP）。如需帧级精确切割，
> 必须重新编码（本播放器为保持无损不做重编码）。

## 环境要求（开发）

| 组件 | 版本 | 本机路径 |
|---|---|---|
| Qt | 6.8.0 (MinGW) | `D:\Applications\QT\6.8.0\mingw_64` |
| 编译器 | MinGW g++ 13.1 | `D:\Applications\QT\Tools\mingw1310_64` |
| CMake | ≥ 3.16 | `D:\Portable Apps\CMake\bin` |
| FFmpeg 开发库 | 7.x shared (MinGW) | `D:\Portable Apps\ffmpeg`（含 include/lib/bin） |

音频输出使用 **WASAPI**（Windows 原生，无第三方依赖）。

## 构建

```powershell
# 在项目根目录
$env:PATH = "D:\Applications\QT\Tools\mingw1310_64\bin;D:\Portable Apps\CMake\bin;D:\Applications\QT\Tools\Ninja;$env:PATH"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_CXX_COMPILER=g++ `
    -DQT_ROOT="D:/Applications/QT/6.8.0/mingw_64" `
    -DFFMPEG_ROOT="D:/Portable Apps/ffmpeg"
cmake --build build
```

或直接运行 `build.ps1`（自动配置 + 编译 + 拷贝 FFmpeg DLL）。

## 运行 / 部署

- 开发运行：`build\VideoPlayer.exe`。`build.ps1` 会拷贝 FFmpeg DLL。
  另需将 Qt 与 MinGW 的 `bin` 加入当前终端 PATH，或使用完整部署版本。
- 完整部署：运行 `scripts\deploy.ps1`，生成 `dist\` 目录
  （Qt DLL 由 windeployqt 收集 + FFmpeg DLL + ffmpeg.exe），可独立分发。

## 使用说明

1. **打开**：点击「打开文件」、按 `Ctrl+O`，或将本地视频拖到窗口。「最近」可以重新打开已播放的文件。
2. **播放控制**：空格或单击画面播放和暂停；←/→ 快退和快进 5 秒；`,` 和 `.` 逐帧；
   F 或双击画面全屏，Esc 退出。按 F1 查看快捷键。
3. **倍速**：点击当前倍速打开菜单，从常用速度中选择或输入自定义倍速。选择「1.0× 常速」恢复常速。
4. **剪辑**：
   - 播放到目标位置按 `[` 设入点，按 `]` 设出点（**设出点后自动入列表**）；
   - 时间线上可拖动片段块和入点手柄，拖动片段边缘调整入点或出点，也可在空白处拖动播放头；
   - 片段表中按住 Ctrl 多选，按 Enter 定位，按 Delete 删除。按 `Ctrl+B` 收起或显示面板；
   - 点「导出全部片段」或选中若干片段后「导出所选片段」；
   - 在导出对话框选择输出目录 / 容器 / 是否合并，点「开始导出」。
5. **FFmpeg 路径**：导出功能依赖 `ffmpeg.exe`。程序会依次查找：
   用户设置 → 程序目录 → 系统 PATH → 常见安装位置。
   也可在「文件 → 设置 FFmpeg 路径…」手动指定。

## 代码结构

```
src/
  main.cpp               入口
  MainWindow.*           主窗口：文件、播放控制与片段管理
  Segment.*              片段数据结构 + 时间格式化
  ui/VideoWidget.*       画面渲染（等比缩放、双击全屏、滚轮微调）
  ui/OverlayHud.*        窗口与全屏共用的播放控制条
  ui/PlayerStyle.*       Qt 深色主题与播放图标
  ui/TimelineWidget.*    宽幅时间线（刻度尺/片段块拖拽/入出点手柄/播放头/scrub）
  ui/ExportDialog.*      导出参数对话框
  ffmpeg/DecoderThread.* FFmpeg 解复用/解码线程（自 pacing + 帧队列 + 音频重采样）
  ffmpeg/AudioRing.*     线程安全 PCM 环形缓冲
  ffmpeg/TimeStretch.*   WSOL 变速不变调算法
  ffmpeg/WasapiSink.*    WASAPI 轮询填充音频输出
  ffmpeg/SegmentExporter.* 无损片段导出（ffmpeg -c copy + concat 合并 + 进度）
  ffmpeg/FfmpegPath.*    ffmpeg.exe 定位
tools/                   变速和 WASAPI 探测源码
```

### 关键设计

- **媒体时钟**：`basePts + (单调时钟差) × 倍速`，暂停/跳转/变速时重新锚定；
  视频帧按 `pts ≤ 当前时钟` 弹出（B 帧乱序时取已到达帧中 pts 最大者）。
- **解码节奏**：解码线程按同一时钟预取少量帧，每次唤醒重新计算剩余等待时间。
  暂停时跳转会解码到目标位置以更新预览，播放时到达片尾才结束。
- **时间基换算**：`frame->time_base` 可能为 0/1（无效），此时回退到打开时保存的
  AVStream 时间基（本例 1/12800）。早期版本误用 1/1e6 使 pts 缩小 78 倍，
  表现为「1x 倍速画面仍快进、提前 EOF、音画不同步」——已修复并实测验证
  （墙钟 9.1s 时解码 228 帧 ≈ 9.1×25fps）。
- **音频链路**：解码 → swr 重采样(48k/s16/立体声) → TimeStretch 变速 →
  环形缓冲（背压等待，不丢样本）→ WASAPI 轮询填充。
- **无损导出**：`ffmpeg -ss <入点> -i 源 -t <时长> -map 0:v? -map 0:a? -c copy`，
  纯流复制；多片段合并用 concat demuxer 同样流复制。
- **音频输出**：WASAPI 共享模式轮询填充。注意 MinGW 的 `audioclient.h`
  中 `IAudioClient::Start` 缺少 flags 参数（头文件缺陷），故通过 vtable
  槽位 10 调用 `Start(flags=0)`（槽位顺序经 SDK/MinGW/Wine 头文件交叉确认，
  并用 `tools/wasapi_probe2.cpp` 在本机实测：槽位 10 调用后引擎持续消费缓冲）。

## 验证记录

- 构建：Qt 6.8.0 + MinGW 13.1 + FFmpeg 7.x 全量编译通过。
- 播放：本地 H.264/AAC 测试视频启动即自动播放，画面和进度条正常。测试媒体保留在本地。
- 无损导出：`-ss 5 -t 4 -c copy` 实测导出 [入点前关键帧, ≈出点] 片段，
  流内容不变（video h264 / audio aac 原样复制）。
- 多片段合并：两个流复制片段经 concat demuxer 合并成功。
- 变速算法：`tools/timestretch_test.cpp` 验证 rate=1.0/2.0/0.5 长度比例正确、
  2.0x 时 440Hz 音调保持（实测 437.5Hz），16.0x/0.1x 极端倍速稳定。
- 音画同步（第二轮修复后）：调试日志实测 wall=9.1s 时解码 228 帧（≈9.1×25fps）、
  时钟与墙钟一致、视频帧时间戳与时间标签一致（截图复核 00:07.102）。

> 无损剪辑说明：流复制的切割起点会对齐到入点之前最近的关键帧
> （最多超前一个 GOP），这是不重编码的固有限制；结束点精确到出点。
