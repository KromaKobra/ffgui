add_library(media_core STATIC media.h media.cpp composition.cpp)
target_link_libraries(media_core PUBLIC Qt6::Gui)
target_include_directories(media_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

qt_add_qml_module(editor_core STATIC
    URI FFgui.Core
    SOURCES
        timeline.cpp
        timeline.h
        document.cpp
        document.h
        preview.cpp
        preview.h
)

target_include_directories(editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(editor_core PUBLIC media_core Qt6::Qml PRIVATE Qt6::Concurrent)
