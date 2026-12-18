find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

qt_add_executable(editor-test tst_editor.cpp)
target_link_libraries(editor-test PRIVATE editor_ui editor_uiplugin Qt6::Test)
add_test(NAME editor COMMAND editor-test)
set_tests_properties(editor PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy"
)

qt_add_executable(document-test tst_document.cpp)
target_link_libraries(document-test PRIVATE editor_core Qt6::Test)
add_test(NAME document COMMAND document-test)

qt_add_executable(composition-test tst_composition.cpp)
target_link_libraries(composition-test PRIVATE media_core Qt6::Test)
add_test(NAME composition COMMAND composition-test)

qt_add_executable(timeline-test tst_timeline.cpp)
target_link_libraries(timeline-test PRIVATE editor_core Qt6::Test)
add_test(NAME timeline COMMAND timeline-test)
