set_source_files_properties(EditorTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(editor_ui STATIC
    URI FFgui
    DEPENDENCIES FFgui.Core
    QML_FILES
        Main.qml
        EditorTheme.qml
        model/Editor.qml
        components/Glyph.qml
        components/ToolRail.qml
        panels/Histogram.qml
        panels/History.qml
        panels/Viewport.qml
        panels/inspector/InspectorPanel.qml
        panels/inspector/CropSection.qml
        panels/inspector/ResizeSection.qml
        panels/inspector/FiltersSection.qml
        panels/inspector/CommandSection.qml
)

target_link_libraries(editor_ui
    PUBLIC Qt6::Quick editor_core
    PRIVATE editor_coreplugin Quilt::Docking Quilt::Controls Quilt::Themes::Quilt
)
