cmake_minimum_required(VERSION 3.21)
project(FFguiImages LANGUAGES CXX)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 ShaderTools)
qt_standard_project_setup(REQUIRES 6.8)
set(QUILT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../quilt" CACHE PATH "Quilt repository")
add_subdirectory("${QUILT_ROOT}/Quilt" Quilt EXCLUDE_FROM_ALL)
add_subdirectory("${QUILT_ROOT}/themes" Quilt/Themes EXCLUDE_FROM_ALL)

qt_add_executable(ffgui-images main.cpp)
set_source_files_properties(EditorTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(editor_ui STATIC
    URI FFgui
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/FFgui"
    QML_FILES EditorTheme.qml Main.qml Editor.qml Viewport.qml InspectorPanel.qml ToolRail.qml
              Glyph.qml Histogram.qml History.qml
    SOURCES document.cpp document.h
)
target_link_libraries(editor_ui PUBLIC Qt6::Quick Quilt::Docking Quilt::Controls Quilt::Themes::Quilt)
target_link_libraries(ffgui-images PRIVATE editor_ui editor_uiplugin)
configure_file(portrait.png portrait.png COPYONLY)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(editor-test tests.cpp)
    target_link_libraries(editor-test PRIVATE editor_ui editor_uiplugin Qt6::Test)
    add_test(NAME editor COMMAND editor-test)
    set_tests_properties(editor PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
