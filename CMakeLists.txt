cmake_minimum_required(VERSION 3.21)

project(KIDE
    VERSION 1.0.0
    DESCRIPTION "A minimal Qt Quick IDE for Chinese informatics contest learners"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32)
    enable_language(RC)
    # KIDE.rc refers to KIDE.ico by a path relative to the resource directory.
    set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -I${CMAKE_CURRENT_SOURCE_DIR}/windows")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 QuickDialogs2 Multimedia)

qt_standard_project_setup()
# Use the documented Qt 6 QML resource prefix and generate qmldir files for
# QML files placed in module subdirectories.
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

# ---------------------------------------------------------------------------
# Core library: all application logic that is independent of the QML entry
# point.  It is a separate target so that tests can link against the same
# implementation that the IDE uses.
# ---------------------------------------------------------------------------
qt_add_library(kide_core STATIC
    src/app/AppController.h
    src/app/AppController.cpp

    src/account/KideAccountController.h
    src/account/KideAccountController.cpp
    src/account/KideAccountSolvedSync.cpp
    src/account/KideCredentialStore.h
    src/account/KideCredentialStore.cpp
    src/account/KideLoginPreferences.h
    src/account/KideLoginPreferences.cpp
    src/account/KideLoginMusicController.h
    src/account/KideLoginMusicController.cpp
    src/account/KideRemoteApiConfig.h
    src/account/KideRemoteApiConfig.cpp
    src/ac/AcStarAssetManager.h
    src/ac/AcStarAssetManager.cpp
    src/ac/AcSettlement.h
    src/ac/AcSettlement.cpp
    src/effects/ConfettiSystem.h
    src/effects/ConfettiSystem.cpp
    src/effects/ConfettiQuickItem.h
    src/effects/ConfettiQuickItem.cpp
    src/solved/SolvedProblemsRepository.h
    src/solved/SolvedProblemsRepository.cpp
    src/kstars/KStarCollectionModel.h
    src/kstars/KStarCollectionModel.cpp
    src/kstars/KStarClient.h
    src/kstars/KStarClient.cpp
    src/kstars/KStarSyncController.h
    src/kstars/KStarSyncController.cpp

    src/topics/TopicTree.h
    src/topics/TopicTree.cpp
    src/topics/TopicGraphModel.h
    src/topics/TopicGraphModel.cpp
    src/topics/TopicSheetService.h
    src/topics/TopicSheetService.cpp

    src/compiler/CompileSettings.h
    src/compiler/CompileDiagnostics.h
    src/compiler/CompilerManager.h
    src/compiler/CompilerManager.cpp

    src/editor/CppHighlighter.h
    src/editor/CppHighlighter.cpp
    src/editor/DocumentManager.h
    src/editor/DocumentManager.cpp
    src/editor/LineNumberGutter.h
    src/editor/LineNumberGutter.cpp
    src/editor/SmartEditController.h
    src/editor/SmartEditController.cpp

    src/oj/ProblemData.h
    src/oj/LuoguDifficultyPalette.h
    src/oj/OJProvider.h
    src/oj/OJAuthStore.h
    src/oj/OJManager.h
    src/oj/OJManager.cpp
    src/oj/ProblemRenderer.h
    src/oj/ProblemRenderer.cpp
    src/oj/SubmissionVerdictModel.h
    src/oj/SubmissionVerdictModel.cpp
    src/luogu/LuoguProvider.h
    src/luogu/LuoguProvider.cpp
    src/luogu/LuoguProblemProvider.h
    src/luogu/LuoguProblemProvider.cpp
    src/luogu/LuoguCaptchaController.h
    src/luogu/LuoguCaptchaController.cpp
    src/luogu/LuoguPracticeReader.h
    src/luogu/LuoguPracticeReader.cpp
    src/judge/SampleExtractor.h
    src/judge/SampleExtractor.cpp
    src/judge/SampleJudge.h
    src/judge/SampleJudge.cpp

    src/web/WebView2Item.h
    src/web/WebView2Item.cpp

    src/runner/ProcessRunner.h
    src/runner/ProcessRunner.cpp

    src/utility/Palette.h
    src/utility/ProcessPlatform.h
    src/utility/ProcessPlatform.cpp
    src/utility/ToolchainLocator.h
    src/utility/ToolchainLocator.cpp
    src/utility/Utf8StreamDecoder.h
    src/utility/Utf8StreamDecoder.cpp
)

target_include_directories(kide_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/include
)
target_link_libraries(kide_core
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::Multimedia
)
if (WIN32)
    target_link_libraries(kide_core PUBLIC Advapi32)
endif()

if (MSVC)
    target_compile_options(kide_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(kide_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
qt_add_executable(KIDE WIN32 src/main.cpp)

if(WIN32)
    target_sources(KIDE PRIVATE windows/KIDE.rc)
endif()

set_source_files_properties(qml/theme/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Application icon used by the runtime window and QGuiApplication.  The same
# artwork is embedded into KIDE.exe as a Windows icon resource via KIDE.rc.
if(WIN32)
    qt_add_resources(KIDE "kide_branding"
        PREFIX "/"
        FILES KIDE.png
    )
endif()

qt_add_resources(KIDE "kstars_catalog"
    PREFIX "/kstars"
    BASE "assets/kstars"
    FILES
        assets/kstars/catalog.json
        assets/kstars/corner_dismiss.frag.qsb
)

set(KIDE_TOPIC_RESOURCES
    assets/topics/csp-j.json
)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    # The fixture tree is only needed by the local UI smoke/demo launches.
    list(APPEND KIDE_TOPIC_RESOURCES assets/topics/csp-j-debug.json)
endif()
qt_add_resources(KIDE "topics_data"
    PREFIX "/topics"
    BASE "assets/topics"
    FILES
        ${KIDE_TOPIC_RESOURCES}
)

qt_add_qml_module(KIDE
    URI KIDE
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/WebView2Probe.qml
        qml/components/ActionButton.qml
        qml/components/CodeEditor.qml
        qml/components/ConfirmDialog.qml
        qml/components/ConsolePanel.qml
        qml/components/EditorPane.qml
        qml/components/editor/AbyssErrorTentacle.qml
        qml/components/editor/AbyssSuccessGlow.qml
        qml/components/LocalJudgePanel.qml
        qml/components/LuoguBrowserDialog.qml
        qml/components/LuoguCaptchaDialog.qml
        qml/components/OJAccessDialog.qml
        qml/components/OJAuthStatusButton.qml
        qml/components/OJLogoutConfirmDialog.qml
        qml/components/OJSelector.qml
        qml/components/ProblemSheet.qml
        qml/components/ProblemSidebar.qml
        qml/components/StatusBar.qml
        qml/components/ThinScrollBar.qml
        qml/components/Toast.qml
        qml/components/TopBar.qml
        qml/components/ac/AcLuckyStarOverlay.qml
        qml/components/ac/AcStatRow.qml
        qml/components/account/KideAccountStatus.qml
        qml/components/kstars/KStarsOverlay.qml
        qml/components/pinnacle/PinnacleRoadPage.qml
        qml/components/login/KideLoginSuccessWatercolor.qml
        qml/components/login/KideParticleNetwork.qml
        qml/components/login/WatercolorDroplet.qml
        qml/components/login/WatercolorSplash.qml
        qml/components/startup/KideLightScan.qml
        qml/components/startup/KideLoginView.qml
        qml/components/startup/KideMaskedSweep.qml
        qml/components/startup/KideStartupOverlay.qml
        qml/theme/Theme.qml
    RESOURCES
        qml/components/ac/assets/plain_gray.png
        qml/components/ac/assets/plain_red.png
        qml/components/ac/assets/plain_orange.png
        qml/components/ac/assets/plain_yellow.png
        qml/components/ac/assets/plain_green.png
        qml/components/ac/assets/plain_cyan.png
        qml/components/ac/assets/plain_blue.png
        qml/components/ac/assets/plain_purple.png
        qml/components/ac/assets/plain_black.png
        qml/components/ac/assets/white_flash.png
        qml/components/login/assets/watercolor/splash_01.png
        qml/components/login/assets/watercolor/splash_02.png
        qml/components/login/assets/watercolor/splash_03.png
        qml/components/login/assets/watercolor/splash_04.png
        qml/components/login/assets/watercolor/splash_05.png
        qml/components/login/assets/watercolor/splash_06.png
        qml/components/login/assets/watercolor/splash_01_satellites.png
        qml/components/login/assets/watercolor/splash_02_satellites.png
        qml/components/login/assets/watercolor/splash_03_satellites.png
        qml/components/login/assets/watercolor/splash_04_satellites.png
        qml/components/login/assets/watercolor/splash_05_satellites.png
        qml/components/login/assets/watercolor/splash_06_satellites.png
        qml/components/login/assets/watercolor/impact_glow.png
        qml/components/login/shaders/watercolor.frag.qsb
        qml/components/startup/assets/k_outline.png
        qml/components/startup/assets/k_glow.png
)

target_link_libraries(KIDE
    PRIVATE
        kide_core
        Qt6::QuickControls2
        Qt6::QuickDialogs2
)

if(WIN32)
    add_custom_command(TARGET KIDE POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/x64/WebView2Loader.dll"
            "$<TARGET_FILE_DIR:KIDE>/WebView2Loader.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/web"
            "$<TARGET_FILE_DIR:KIDE>/assets/web"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio"
            "$<TARGET_FILE_DIR:KIDE>/assets/audio"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/paperstars"
            "$<TARGET_FILE_DIR:KIDE>/assets/paperstars"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/kstars"
            "$<TARGET_FILE_DIR:KIDE>/assets/kstars"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/topics"
            "$<TARGET_FILE_DIR:KIDE>/assets/topics"
        COMMENT "Copying WebView2 runtime, problem renderer, login music, paper-star, K-star and topic assets"
    )
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_custom_command(TARGET KIDE POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E rm -f
                "$<TARGET_FILE_DIR:KIDE>/assets/topics/csp-j-debug.json"
            COMMENT "Removing test-only topic fixture from release assets"
        )
    endif()
endif()

include(CTest)
if (BUILD_TESTING)
    add_subdirectory(tests)
endif()
