find_package(Qt6 6.12 REQUIRED COMPONENTS Test)

qt_add_executable(editor-test tst_editor.cpp)
target_link_libraries(editor-test PRIVATE editor_ui editor_uiplugin Qt6::Test)
add_test(NAME editor COMMAND editor-test)
set_tests_properties(editor PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;FFGUI_AUDIO=null"
)

qt_add_executable(document-test tst_document.cpp)
target_link_libraries(document-test PRIVATE editor_core Qt6::Test)
add_test(NAME document COMMAND document-test)

qt_add_executable(composition-test tst_composition.cpp)
target_link_libraries(composition-test PRIVATE media_core Qt6::Test)
add_test(NAME composition COMMAND composition-test)

qt_add_executable(export-test tst_export.cpp)
target_link_libraries(export-test PRIVATE editor_core Qt6::Test)
add_test(NAME export COMMAND export-test)

qt_add_executable(cuts-test tst_cuts.cpp)
target_link_libraries(cuts-test PRIVATE media_core Qt6::Test)
add_test(NAME cuts COMMAND cuts-test)

qt_add_executable(timeline-test tst_timeline.cpp)
target_link_libraries(timeline-test PRIVATE editor_core Qt6::Test)
add_test(NAME timeline COMMAND timeline-test)

qt_add_executable(proxies-test tst_proxies.cpp)
target_link_libraries(proxies-test PRIVATE editor_core Qt6::Test)
add_test(NAME proxies COMMAND proxies-test)
set_tests_properties(proxies PROPERTIES ENVIRONMENT "FFGUI_AUDIO=null")

qt_add_executable(recorder-test tst_recorder.cpp)
target_link_libraries(recorder-test PRIVATE editor_core Qt6::Test)
add_test(NAME recorder COMMAND recorder-test)
set_tests_properties(recorder PROPERTIES ENVIRONMENT "FFGUI_AUDIO=null")

# Checks frames against the clock, so nothing else may run beside it.
qt_add_executable(playback-test tst_playback.cpp)
target_link_libraries(playback-test PRIVATE editor_core Qt6::Test)
add_test(NAME playback COMMAND playback-test)
set_tests_properties(playback PROPERTIES RUN_SERIAL ON ENVIRONMENT "FFGUI_AUDIO=null")
