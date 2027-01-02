# 剪播

[English](README.en.md) · [下载最新版本](https://github.com/fenlyin0420/ClipPlay/releases/latest) · [反馈问题](https://github.com/fenlyin0420/ClipPlay/issues)

轻量、简单的本地视频播放器与片段剪辑工具。快速浏览视频、倍速回放，找到需要的片段并立即导出。

![深色界面：视频播放、时间线与片段列表](docs/screenshots/editing-dark.png)

## 功能

- **播放**：支持 MP4、MKV、AVI、MOV、WebM 等常见格式，拖放、全屏、逐帧查看。
- **倍速**：0.1×–16× 可调，变速时尽量保留声音音高。
- **剪辑**：标记多个片段，在时间线上拖动调整起止点。
- **导出**：快速无损导出或合并片段，保留源视频的编码与画质。
- 中英文界面，深色和浅色主题。

## 下载与使用

1. 从 [Releases](https://github.com/fenlyin0420/ClipPlay/releases/latest) 下载 Windows x64 便携版 ZIP。
2. 解压整个文件夹，双击 `ClipPlay.exe`。
3. 通过菜单打开视频，或直接拖入窗口。

可选运行 `scripts/register-windows.ps1`，将剪播添加到视频文件右键菜单和“打开方式”。Windows 11 中可在“显示更多选项”里找到。

目前发布 Windows x64 预编译版本。Linux 可从源码构建；macOS 构建支持尚未经过完整验证。

## 快速剪辑

1. 播放到所需起点，按 `[` 标记入点。
2. 到达终点，按 `]` 标记出点，片段自动加入列表。
3. 拖动时间线上的片段或边缘调整位置、长度。
4. 点击片段面板的导出按钮，保存选中片段或一次导出全部。

导出采用流复制，速度快且保留原始画质。切割点受源视频关键帧约束，实际片段起点可能略早于标记位置。

| 快捷键 | 操作 |
| --- | --- |
| `Ctrl+O` | 打开视频 |
| `Space` | 播放 / 暂停 |
| `←` / `→` | 后退 / 前进 5 秒 |
| `,` / `.` | 上一帧 / 下一帧 |
| `Ctrl+←` / `Ctrl+→` 或 `Ctrl+滚轮` | 精确上一帧 / 下一帧 |
| `[` / `]` | 标记入点 / 出点 |
| `F` / `Esc` | 全屏 / 退出全屏 |
| `Ctrl+B` | 显示 / 隐藏片段面板 |
| `Ctrl+E` | 导出全部片段 |

## 界面

![浅色英文界面](docs/screenshots/editing-light.png)

<img src="docs/screenshots/export.png" alt="片段导出设置" width="460">

## 从源码构建

基于 C++17、Qt 6 和 FFmpeg。详见 [构建指南](docs/build.md)。

## 许可证

[GPL-3.0](LICENSE)。使用 [Qt](https://www.qt.io/) 和 [FFmpeg](https://ffmpeg.org/)，第三方组件及源码见 [第三方声明](THIRD_PARTY_NOTICES.md)。
