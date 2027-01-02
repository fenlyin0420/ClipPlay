# ClipPlay

[简体中文](README.md) · [Download](https://github.com/fenlyin0420/ClipPlay/releases/latest) · [Report an issue](https://github.com/fenlyin0420/ClipPlay/issues)

A lightweight, straightforward local video player and clip trimmer. Watch videos at your preferred speed, mark the moments you want to keep, and export them in a few clicks.

![Light theme with video, timeline and clip list](docs/screenshots/editing-light.png)

## Features

- **Playback:** common formats including MP4, MKV, AVI, MOV and WebM; drag and drop, fullscreen and frame stepping.
- **Speed:** 0.1×–16× with pitch-preserving audio time stretching.
- **Trim:** mark multiple clips and adjust their boundaries on the timeline.
- **Export:** fast stream-copy export and optional merging, preserving the source encoding and quality.
- English and Simplified Chinese; light and dark themes.

## Download and use

1. Download the Windows x64 portable ZIP from [Releases](https://github.com/fenlyin0420/ClipPlay/releases/latest).
2. Extract the entire folder and launch `ClipPlay.exe`.
3. Open a file or drag a video into the window.

Optionally run `scripts/register-windows.ps1` to add ClipPlay to the context menu and Open with list. On Windows 11, look under **Show more options**.

A prebuilt Windows x64 package is available. Linux builds from source; macOS build support has not been fully tested.

## Trim a clip

1. Press `[` at the desired start.
2. Press `]` at the end; the clip is added to the list.
3. Drag clips or their edges on the timeline to adjust them.
4. Export selected clips or all clips.

Stream-copy export is fast and preserves quality. Clip starts are constrained by source keyframes, so exported clips may start slightly earlier than the selected in point.

| Shortcut | Action |
| --- | --- |
| `Ctrl+O` | Open video |
| `Space` | Play / pause |
| `←` / `→` | Seek 5 seconds |
| `,` / `.` | Previous / next frame |
| `Ctrl+←` / `Ctrl+→` or `Ctrl+wheel` | Step one actual frame |
| `[` / `]` | Mark in / out |
| `F` / `Esc` | Fullscreen / exit fullscreen |
| `Ctrl+B` | Toggle clip panel |
| `Ctrl+E` | Export all clips |

![Dark theme](docs/screenshots/editing-dark.png)

<img src="docs/screenshots/export.png" alt="Clip export settings" width="460">

## Build from source

C++17, Qt 6 and FFmpeg. See the [build guide](docs/build.md).

## License

[GPL-3.0](LICENSE). Uses [Qt](https://www.qt.io/) and [FFmpeg](https://ffmpeg.org/); see [third-party notices](THIRD_PARTY_NOTICES.md) for components and source references.
