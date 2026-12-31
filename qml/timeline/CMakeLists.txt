qt_add_qml_module(timeline_ui STATIC
    URI FFgui.Timeline
    DEPENDENCIES FFgui.Core
    SOURCES frameview.h
    QML_FILES
        TimelinePanel.qml
        TimelineToolbar.qml
        TimeAxis.qml
        CutLayer.qml
)
target_include_directories(timeline_ui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(timeline_ui PUBLIC Qt6::Quick editor_core PRIVATE editor_coreplugin Quilt::Controls)
