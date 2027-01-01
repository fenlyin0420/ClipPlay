# Third-party notices

ClipPlay is distributed under GNU GPL version 3. See [LICENSE](LICENSE).

## FFmpeg

The portable Windows release links to FFmpeg shared libraries and uses its executable for stream-copy export. The bundled unmodified FFmpeg build is `N-116756-gcfe0a36352-20240822`, configured with `--enable-gpl --enable-version3` (GPL version 3 or later), copyright the FFmpeg developers.

- Project: https://ffmpeg.org/
- Exact FFmpeg source: https://github.com/FFmpeg/FFmpeg/tree/cfe0a36352f5439668fc9b5b9e5b985d2958b906
- Source archive: https://github.com/FFmpeg/FFmpeg/archive/cfe0a36352f5439668fc9b5b9e5b985d2958b906.tar.gz
- FFmpeg-Builds dated build recipe: https://github.com/BtbN/FFmpeg-Builds/tree/35cf21f1e13ecfa9c5086db147255403f6894a42 (library source references and build scripts in `scripts.d/`).
- The third-party source asset contains the FFmpeg source snapshot and dated build recipe. The portable package contains the license and actual `ffmpeg -version` configuration.

## Qt

Qt 6.8.0 shared libraries, copyright The Qt Company Ltd. and contributors, are distributed under their applicable LGPL/GPL and third-party licenses. Shared libraries may be replaced by users; reverse engineering to debug modified libraries is not restricted.

- Qt Base source: https://download.qt.io/archive/qt/6.8/6.8.0/submodules/qtbase-everywhere-src-6.8.0.tar.xz
- Qt SVG source: https://download.qt.io/archive/qt/6.8/6.8.0/submodules/qtsvg-everywhere-src-6.8.0.tar.xz
- Qt Translations source: https://download.qt.io/archive/qt/6.8/6.8.0/submodules/qttranslations-everywhere-src-6.8.0.tar.xz
- Qt licensing and obligations: https://www.qt.io/licensing/open-source-lgpl-obligations
- License files: https://github.com/qt/qtbase/tree/v6.8.0/LICENSES

The portable package includes Qt SPDX software bills of materials and applicable license texts.

## Compiler runtime

GCC 13.1 runtime libraries are GPL with the GCC Runtime Library Exception; MinGW-w64 runtime components have their own applicable notices. Source: https://gcc.gnu.org/releases.html and https://www.mingw-w64.org/.

Third-party license terms remain applicable. Complete ClipPlay source is available from the release tag.
