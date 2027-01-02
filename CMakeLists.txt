cmake_minimum_required(VERSION 3.16)
project(ClipPlay VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(QT_ROOT)
    list(APPEND CMAKE_PREFIX_PATH "${QT_ROOT}")
endif()
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets LinguistTools)
set(QT_I18N_SOURCE_LANGUAGE zh_CN)

add_executable(ClipPlay WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/UiLanguage.cpp
    src/Segment.cpp
    src/MainWindow.cpp
    src/resources/player.qrc
    src/ui/VideoWidget.cpp
    src/ui/TimelineWidget.cpp
    src/ui/SeekPreview.cpp
    src/ui/OverlayHud.cpp
    src/ui/PlayerStyle.cpp
    src/ui/ExportDialog.cpp
    src/ffmpeg/DecoderThread.cpp
    src/ffmpeg/ThumbnailThread.cpp
    src/ffmpeg/AudioRing.cpp
    src/ffmpeg/TimeStretch.cpp
    src/ffmpeg/SegmentExporter.cpp
    src/ffmpeg/FfmpegPath.cpp
)
target_include_directories(ClipPlay PRIVATE src)
target_link_libraries(ClipPlay PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
# Compile the catalog without generating a language-dependent lupdate project
# (the Windows resource compiler and C++ compiler have different include paths).
qt_add_lrelease(ClipPlay TS_FILES translations/clipplay_en.ts
    QM_FILES_OUTPUT_VARIABLE CLIPPLAY_QM_FILES OPTIONS -nounfinished)
qt_add_resources(ClipPlay "clipplay_translations"
    PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${CLIPPLAY_QM_FILES})
# The Qt Widgets catalog supplies Chinese standard dialog labels even on
# English installations. Embed the platform's matching catalog when available.
find_file(CLIPPLAY_QT_CHINESE_CATALOG NAMES qtbase_zh_CN.qm
    HINTS "${QT_ROOT}/translations"
          "${Qt6_DIR}/../../../translations"
          "${Qt6_DIR}/../../../../share/qt6/translations"
          "/usr/share/qt6/translations")
if(CLIPPLAY_QT_CHINESE_CATALOG)
    get_filename_component(_qt_catalog_dir "${CLIPPLAY_QT_CHINESE_CATALOG}" DIRECTORY)
    qt_add_resources(ClipPlay "clipplay_qt_chinese"
        PREFIX "/qt/translations" BASE "${_qt_catalog_dir}"
        FILES "${CLIPPLAY_QT_CHINESE_CATALOG}")
else()
    message(WARNING "Qt Chinese catalog not found; install Qt translations for Chinese standard dialogs.")
endif()


if(WIN32)
    enable_language(RC)
    target_sources(ClipPlay PRIVATE
        src/platform/windows/AudioSink.cpp
        src/platform/windows/PlaybackWindow.cpp
        src/resources/ClipPlay.rc
    )
    set_property(SOURCE src/resources/ClipPlay.rc APPEND PROPERTY
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/resources/ClipPlay.ico")
    target_include_directories(ClipPlay PRIVATE src/resources)
    target_compile_definitions(ClipPlay PRIVATE UNICODE _UNICODE NOMINMAX)
    target_link_libraries(ClipPlay PRIVATE ole32 mmdevapi)
    if(MINGW)
        target_link_options(ClipPlay PRIVATE -static-libgcc -static-libstdc++)
    endif()
else()
    find_package(Qt6 6.8 REQUIRED COMPONENTS Multimedia)
    target_sources(ClipPlay PRIVATE
        src/platform/qt/AudioSink.cpp
        src/platform/qt/PlaybackWindow.cpp
    )
    target_link_libraries(ClipPlay PRIVATE Qt6::Multimedia)
endif()

if(WIN32 AND MINGW AND FFMPEG_ROOT)
    target_include_directories(ClipPlay PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${FFMPEG_ROOT}/include>")
    foreach(component avformat avcodec swscale swresample avutil)
        target_link_libraries(ClipPlay PRIVATE "${FFMPEG_ROOT}/lib/lib${component}.dll.a")
    endforeach()
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFmpeg REQUIRED IMPORTED_TARGET
        libavformat>=61 libavcodec>=61 libswscale libswresample libavutil
    )
    target_link_libraries(ClipPlay PRIVATE PkgConfig::FFmpeg)
endif()

set_target_properties(ClipPlay PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "ClipPlay"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

install(TARGETS ClipPlay RUNTIME DESTINATION bin BUNDLE DESTINATION .)
