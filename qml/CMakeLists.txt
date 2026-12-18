set_source_files_properties(EditorTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(editor_ui STATIC
    URI FFgui
    DEPENDENCIES FFgui.Core FFgui.Timeline
    QML_FILES
        Main.qml
        EditorTheme.qml
        model/Editor.qml
        model/Draft.qml
        model/Filters.js
        components/Glyph.qml
        components/ToolRail.qml
        panels/Histogram.qml
        panels/History.qml
        panels/Viewport.qml
        panels/inspector/InspectorPanel.qml
        panels/inspector/CropSection.qml
        panels/inspector/TransformSection.qml
        panels/inspector/StraightenSection.qml
        panels/inspector/StreamsSection.qml
        panels/inspector/MetadataSection.qml
        panels/inspector/ExportSection.qml
        panels/inspector/ResizeSection.qml
        panels/inspector/FiltersSection.qml
        panels/inspector/CommandSection.qml
)

target_include_directories(editor_ui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(editor_ui
    PUBLIC Qt6::Quick editor_core
    PRIVATE timeline_ui timeline_uiplugin editor_coreplugin Quilt::Docking Quilt::Controls Quilt::Themes::Quilt
)
