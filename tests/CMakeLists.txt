find_package(Qt6 REQUIRED COMPONENTS Test)

get_target_property(_qt_core_library Qt6::Core IMPORTED_LOCATION_RELEASE)
if (NOT _qt_core_library)
    get_target_property(_qt_core_library Qt6::Core IMPORTED_LOCATION_DEBUG)
endif()
get_filename_component(_qt_bin_dir "${_qt_core_library}" DIRECTORY)

function(contestide_add_unit_test name)
    qt_add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE contestide_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
    )
endfunction()

contestide_add_unit_test(tst_document tst_document.cpp TestSupport.h)
contestide_add_unit_test(tst_utility tst_utility.cpp)
contestide_add_unit_test(tst_toolchain tst_toolchain.cpp TestSupport.h)
contestide_add_unit_test(tst_compile_run tst_compile_run.cpp TestSupport.h)
contestide_add_unit_test(tst_appcontroller tst_appcontroller.cpp TestSupport.h)
contestide_add_unit_test(tst_smartedit tst_smartedit.cpp)
contestide_add_unit_test(tst_luogu tst_luogu.cpp)
contestide_add_unit_test(tst_captcha tst_captcha.cpp)
contestide_add_unit_test(tst_samplejudge tst_samplejudge.cpp TestSupport.h)

# The real application is also launched once in offscreen mode.  It loads the
# complete QML module, creates the window and writes a screenshot, which catches
# QML syntax/import/type errors that unit tests cannot see.
add_test(NAME ui_smoke
    COMMAND ContestIDE --screenshot "${CMAKE_BINARY_DIR}/ui-smoke.png" --screenshot-delay 1500
)
set_tests_properties(ui_smoke PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)

add_test(NAME oj_access_dialog_smoke
    COMMAND ContestIDE --oj-access-dialog --screenshot "${CMAKE_BINARY_DIR}/oj-access-smoke.png"
            --screenshot-delay 1500
)
set_tests_properties(oj_access_dialog_smoke PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)
