set_source_files_properties(EditorTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# The logo lives outside this directory, so give it a path inside the module.
set(logo_files)
foreach(size 64 512)
    set(logo "${PROJECT_SOURCE_DIR}/assets/logo-${size}-transparent.png")
    set_source_files_properties("${logo}" PROPERTIES QT_RESOURCE_ALIAS "assets/logo-${size}.png")
    list(APPEND logo_files "${logo}")
endforeach()

qt_add_qml_module(editor_ui STATIC
    URI FFgui
    DEPENDENCIES FFgui.Core FFgui.Timeline
    QML_FILES
        Main.qml
        EditorTheme.qml
        model/Editor.qml
        model/Draft.qml
        model/Filters.js
        components/EncoderComboBox.qml
        components/LevelMeter.qml
        panels/Histogram.qml
        panels/History.qml
        panels/Viewport.qml
        panels/inspector/InspectorPanel.qml
        panels/inspector/StreamSection.qml
        panels/inspector/ResizeSection.qml
        panels/inspector/TransformSection.qml
        panels/inspector/StraightenSection.qml
        panels/inspector/CropSection.qml
        panels/inspector/DraftActions.qml
        panels/inspector/AdjustmentsSection.qml
        panels/export/ExportPanel.qml
        panels/export/OutputSection.qml
        panels/export/StreamsSection.qml
        panels/export/MetadataSection.qml
        panels/export/CommandSection.qml
        panels/record/RecordPanel.qml
    RESOURCES ${logo_files}
)

target_include_directories(editor_ui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(editor_ui
    PUBLIC Qt6::Quick editor_core
    PRIVATE timeline_ui timeline_uiplugin editor_coreplugin Quilt::Docking Quilt::Controls Quilt::Themes::Quilt
)
