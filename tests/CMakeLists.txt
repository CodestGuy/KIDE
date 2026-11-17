find_package(Qt6 REQUIRED COMPONENTS Test)

get_target_property(_qt_core_library Qt6::Core IMPORTED_LOCATION_RELEASE)
if (NOT _qt_core_library)
    get_target_property(_qt_core_library Qt6::Core IMPORTED_LOCATION_DEBUG)
endif()
get_filename_component(_qt_bin_dir "${_qt_core_library}" DIRECTORY)

# Some managed Windows launches run the test executables at a lower integrity
# level than the process that started CTest.  The system %TEMP% can then be
# unwritable even though the build tree is writable.  Point QTemporaryDir and
# compiler scratch files at a dedicated build-tree directory for every test.
set(_kide_test_temp "${CMAKE_BINARY_DIR}/test-tmp")
file(MAKE_DIRECTORY "${_kide_test_temp}")

function(kide_add_unit_test name)
    qt_add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE kide_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TMP=${_kide_test_temp};TEMP=${_kide_test_temp}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
    )
endfunction()

kide_add_unit_test(tst_document tst_document.cpp TestSupport.h)
kide_add_unit_test(tst_utility tst_utility.cpp)
kide_add_unit_test(tst_toolchain tst_toolchain.cpp TestSupport.h)
kide_add_unit_test(tst_compile_run tst_compile_run.cpp TestSupport.h)
kide_add_unit_test(tst_compile_diagnostics tst_compile_diagnostics.cpp)
kide_add_unit_test(tst_appcontroller tst_appcontroller.cpp TestSupport.h)
kide_add_unit_test(tst_smartedit tst_smartedit.cpp)
kide_add_unit_test(tst_luogu tst_luogu.cpp)
kide_add_unit_test(tst_ojauth tst_ojauth.cpp)
kide_add_unit_test(tst_account tst_account.cpp)
kide_add_unit_test(tst_remoteapiconfig tst_remoteapiconfig.cpp)
kide_add_unit_test(tst_cloud_solved tst_cloud_solved.cpp)
kide_add_unit_test(tst_luogu_practice tst_luogu_practice.cpp)
kide_add_unit_test(tst_luogu_practice_online tst_luogu_practice_online.cpp)
kide_add_unit_test(tst_captcha tst_captcha.cpp)
kide_add_unit_test(tst_samplejudge tst_samplejudge.cpp TestSupport.h)
kide_add_unit_test(tst_submission_verdict tst_submission_verdict.cpp)
kide_add_unit_test(tst_acstarassets tst_acstarassets.cpp)
kide_add_unit_test(tst_kstarcollection tst_kstarcollection.cpp)
kide_add_unit_test(tst_acsettlement tst_acsettlement.cpp)
kide_add_unit_test(tst_confetti tst_confetti.cpp)
kide_add_unit_test(tst_topicgraph tst_topicgraph.cpp)
qt_add_resources(tst_topicgraph "topic_graph_test_data"
    PREFIX "/topics"
    BASE "${CMAKE_SOURCE_DIR}/assets/topics"
    FILES
        "${CMAKE_SOURCE_DIR}/assets/topics/csp-j.json"
)
kide_add_unit_test(tst_topicservice tst_topicservice.cpp)
qt_add_resources(tst_topicservice "topic_test_data"
    PREFIX "/topics"
    BASE "${CMAKE_SOURCE_DIR}/assets/topics"
    FILES
        "${CMAKE_SOURCE_DIR}/assets/topics/csp-j.json"
        "${CMAKE_SOURCE_DIR}/assets/topics/csp-j-debug.json"
)

# The real application is also launched once in offscreen mode.  It loads the
# complete QML module, creates the window and writes a screenshot, which catches
# QML syntax/import/type errors that unit tests cannot see.
add_test(NAME ui_smoke
    COMMAND KIDE --screenshot "${CMAKE_BINARY_DIR}/ui-smoke.png" --screenshot-delay 1500
)
set_tests_properties(ui_smoke PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;TMP=${_kide_test_temp};TEMP=${_kide_test_temp}"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)

add_test(NAME oj_access_dialog_smoke
    COMMAND KIDE --oj-access-dialog --screenshot "${CMAKE_BINARY_DIR}/oj-access-smoke.png"
            --screenshot-delay 1500
)
set_tests_properties(oj_access_dialog_smoke PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;TMP=${_kide_test_temp};TEMP=${_kide_test_temp}"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)
