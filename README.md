# FFgui Images

A desktop editor built with C++, Qt Quick and Quilt. Stack images, video and
audio on a timeline, apply edits and export selected streams with FFmpeg.

![FFgui Images with the demo portrait and image overview](docs/images/preview.png)

## Run locally

Install CMake 3.21+, a C++17 compiler and Qt 6.8+ with Quick, Quick Controls,
Quick Dialogs, Concurrent, Shader Tools and Qt Test. Put `ffmpeg` and `ffprobe` on
your PATH. Install `ffplay` for audio monitoring. The installed FFmpeg build determines which containers and
encoders are available. Install `exiv2` to read and write image metadata
in PNG, JPEG, WebP and TIFF files.

Place the Quilt checkout at `../quilt` and run the following from the project root.

```sh
./run.sh
```

The first launch builds Quilt and the editor. If Quilt lives elsewhere, configure
once with `cmake -S . -B build -DQUILT_ROOT=/path/to/quilt` before launching.
Use `-DBUILD_TESTING=OFF` to build without Qt Test.

## Repository layout

```text
.
├── assets/                 Demo image used at startup
├── docs/                   User guide, development notes and screenshots
├── qml/                    FFgui module and application window
│   ├── components/         Shared controls and tool rail
│   ├── model/              Edit state, history and filter graph
│   ├── timeline/           Timeline panel and shared frame renderer
│   └── panels/             Viewport, histogram and history
│       └── inspector/      Inspector layout and individual sections
├── src/                    C++ entry point
│   └── core/               Media library and FFgui.Core QML bridge
├── tests/                  Document and offscreen UI tests
│   └── fixtures/           Test inputs
├── CMakeLists.txt          Dependencies and application target
└── run.sh                  Local build and launch
```

## Documentation

- [Using the editor](docs/usage.md)
- [Architecture, development and tests](docs/development.md)
- [Quilt integration notes](docs/quilt.md)
- [Sample image provenance](docs/portrait.md)
