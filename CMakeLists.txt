cmake_minimum_required(VERSION 3.16)
project(QtVideoPlayer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# ---------------------------------------------------------------------------
# 可配置路径（可通过 -DXXX=... 覆盖）
# ---------------------------------------------------------------------------
if(NOT DEFINED FFMPEG_ROOT)
    set(FFMPEG_ROOT "D:/Portable Apps/ffmpeg")
endif()
if(NOT DEFINED QT_ROOT)
    set(QT_ROOT "D:/Applications/QT/6.8.0/mingw_64")
endif()

list(APPEND CMAKE_PREFIX_PATH "${QT_ROOT}")
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

# ---------------------------------------------------------------------------
# 源文件
# ---------------------------------------------------------------------------
set(SOURCES
    src/main.cpp
    src/Segment.cpp
    src/MainWindow.cpp
    src/ui/VideoWidget.cpp
    src/ui/TimelineWidget.cpp
    src/ui/OverlayHud.cpp
    src/ui/PlayerStyle.cpp
    src/ui/ExportDialog.cpp
    src/ffmpeg/DecoderThread.cpp
    src/ffmpeg/AudioRing.cpp
    src/ffmpeg/TimeStretch.cpp
    src/ffmpeg/WasapiSink.cpp
    src/ffmpeg/SegmentExporter.cpp
    src/ffmpeg/FfmpegPath.cpp
)

add_executable(VideoPlayer WIN32 ${SOURCES})

target_include_directories(VideoPlayer PRIVATE
    src
    "${FFMPEG_ROOT}/include"
)

target_link_libraries(VideoPlayer PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    # FFmpeg (MinGW 导入库)
    "${FFMPEG_ROOT}/lib/libavformat.dll.a"
    "${FFMPEG_ROOT}/lib/libavcodec.dll.a"
    "${FFMPEG_ROOT}/lib/libswscale.dll.a"
    "${FFMPEG_ROOT}/lib/libswresample.dll.a"
    "${FFMPEG_ROOT}/lib/libavutil.dll.a"
    # Windows 音频 (WASAPI)
    ole32
    mmdevapi
)

target_compile_definitions(VideoPlayer PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
)

if(MINGW)
    target_link_options(VideoPlayer PRIVATE -static-libgcc -static-libstdc++)
endif()

# ---------------------------------------------------------------------------
# 安装 / 部署：Qt DLL + FFmpeg DLL + ffmpeg.exe
# ---------------------------------------------------------------------------
install(TARGETS VideoPlayer RUNTIME DESTINATION .)
install(CODE "
    include(${QT_ROOT}/bin/windeployqt.cmake)
")

message(STATUS "FFMPEG_ROOT = ${FFMPEG_ROOT}")
message(STATUS "QT_ROOT     = ${QT_ROOT}")
