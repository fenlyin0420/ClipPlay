# Build ClipPlay

Requires CMake 3.16+, a C++17 compiler, Qt 6.8+ (Core, Gui, Widgets, LinguistTools; Multimedia on Linux/macOS), FFmpeg 7+ development libraries and the FFmpeg CLI. Use the compiler/toolchain matching your Qt distribution.

## Windows (MinGW)

Install Qt with MinGW, Qt translations, CMake/Ninja and a shared FFmpeg development build. Set your installation paths:

```powershell
$env:QT_ROOT = 'C:/path/to/Qt/6.8.0/mingw_64'
$env:FFMPEG_ROOT = 'C:/path/to/ffmpeg'
$env:MINGW_BIN = 'C:/path/to/Qt/Tools/mingw1310_64/bin'
.\build.ps1
.\scripts\deploy.ps1
```

CMake and Ninja should be in PATH. The scripts use environment variables, explicit parameters or a configured CMake cache. Run `dist/ClipPlay.exe`.

## Linux / macOS

Install the Qt modules, FFmpeg development libraries and `pkg-config`. On Ubuntu, Qt LinguistTools and catalog packages may include `qt6-l10n-tools qt6-tools-dev qt6-tools-dev-tools qt6-translations-l10n`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Set `-DQT_ROOT=/path/to/Qt` if needed. Linux produces `build/ClipPlay`; macOS produces an app bundle (runtime deployment/playback not fully tested).

## Tests (Windows)

```powershell
.\scripts\test-localization.ps1
.\scripts\test-audio.ps1
```

Tests use synthetic media and check language switching, initial frame, PCM delivery and audio time stretching.
