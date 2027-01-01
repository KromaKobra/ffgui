# FFgui

A desktop editor built with C++, Qt Quick and Quilt. Stack images, video and
audio on a timeline, record what your computer is playing, cut sections out to
the exact frame, apply edits and export selected streams with FFmpeg. Whatever does not change is copied without
loss.

## Run locally

Install CMake 3.21+, a C++17 compiler and Qt 6.12+ with Quick, Quick Controls,
Quick Dialogs, Multimedia, Concurrent, Shader Tools and Qt Test. Put `ffmpeg` and
`ffprobe` on your PATH. The installed FFmpeg build determines which containers and
encoders are available, and how fast video decodes. Install `exiv2` to read and write image metadata
in PNG, JPEG, WebP and TIFF files. Recording needs Linux with PipeWire or
PulseAudio, and an FFmpeg build with PulseAudio support.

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
├── docs/                   User guide, development notes and screenshots
├── qml/                    FFgui module and application window
│   ├── components/         Shared controls
│   ├── model/              Edit state, history and filter graph
│   ├── timeline/           Timeline panel and shared frame renderer
│   └── panels/             Viewport, histogram and history
│       ├── inspector/      Controls for the selected timeline track
│       ├── export/         Output, streams, metadata and command
│       └── record/         Recording of system audio
├── src/                    C++ entry point
│   └── core/               Media library and FFgui.Core QML bridge
├── tests/                  Document, playback and offscreen UI tests
│   └── fixtures/           Test inputs
├── CMakeLists.txt          Dependencies and application target
└── run.sh                  Local build and launch
```

## Documentation

- [Using the editor](docs/usage.md)
- [Architecture, development and tests](docs/development.md)
- [Quilt integration notes](docs/quilt.md)
