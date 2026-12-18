cmake_minimum_required(VERSION 3.21)
project(FFguiImages LANGUAGES CXX)

include(CTest)
find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Quick QuickControls2 ShaderTools)
qt_standard_project_setup(REQUIRES 6.8)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

set(QUILT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../quilt" CACHE PATH "Quilt repository")
if(NOT EXISTS "${QUILT_ROOT}/Quilt/CMakeLists.txt" OR NOT EXISTS "${QUILT_ROOT}/themes/CMakeLists.txt")
    message(FATAL_ERROR "Quilt was not found at ${QUILT_ROOT}. Set -DQUILT_ROOT=/path/to/quilt.")
endif()
add_subdirectory("${QUILT_ROOT}/Quilt" Quilt EXCLUDE_FROM_ALL)
add_subdirectory("${QUILT_ROOT}/themes" Quilt/Themes EXCLUDE_FROM_ALL)

add_subdirectory(src/core)
add_subdirectory(qml/timeline)
add_subdirectory(qml)

qt_add_executable(ffgui-images src/main.cpp)
target_link_libraries(ffgui-images PRIVATE editor_ui editor_uiplugin)

# FFmpeg needs a local input file. Keep the demo beside the app and UI tests.
configure_file(assets/portrait.png portrait.png COPYONLY)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
