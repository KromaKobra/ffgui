qt_add_qml_module(editor_core STATIC
    URI FFgui.Core
    SOURCES
        media.cpp
        media.h
        document.cpp
        document.h
        preview.cpp
        preview.h
)

target_include_directories(editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(editor_core PUBLIC Qt6::Gui Qt6::Qml)
