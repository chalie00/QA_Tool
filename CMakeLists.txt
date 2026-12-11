cmake_minimum_required(VERSION 3.19)
project(TestTool LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS
        Core
        Widgets
        Svg
        Network
        SerialPort
)

qt_standard_project_setup()

set(CMAKE_AUTORCC ON)
qt_add_executable(TestTool
        WIN32 MACOSX_BUNDLE
        main.cpp
        assets/ptz-icons.qrc
        streamRecorder.h
)

#QInfo 활성화
set_target_properties(TestTool PROPERTIES
        WIN32_EXECUTABLE FALSE
)

# FFmpeg 설정
set(FFMPEG_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}/Lib/FFmpeg/FFmpeg-release-7.1/msvc/ffmpeg-lgpl"
)
add_library(testtool_ffmpeg INTERFACE)

target_include_directories(testtool_ffmpeg INTERFACE
        "${FFMPEG_ROOT}/include"
)

target_link_libraries(testtool_ffmpeg INTERFACE
        "${FFMPEG_ROOT}/bin/avformat.lib"
        "${FFMPEG_ROOT}/bin/avcodec.lib"
        "${FFMPEG_ROOT}/bin/avutil.lib"
        "${FFMPEG_ROOT}/bin/swscale.lib"
)

file(GLOB FFMPEG_RUNTIME_DLLS CONFIGURE_DEPENDS
        "${FFMPEG_ROOT}/bin/*.dll"
)

function(testtool_copy_ffmpeg target_name)
    add_custom_command(TARGET ${target_name} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            ${FFMPEG_RUNTIME_DLLS}
            "$<TARGET_FILE_DIR:${target_name}>"
            COMMENT "Copying FFmpeg runtime DLLs"
            VERBATIM
    )
endfunction()

# ---------------------------------------------------------------------------
# 공통 정적 라이브러리
# 소스는 여기서 한 번만 컴파일하고, 앱과 테스트는 라이브러리를 링크만 합니다.
# 새 .cpp 파일은 아래 라이브러리 중 알맞은 곳 한 군데에만 추가하세요.
# ---------------------------------------------------------------------------

# tsm_core: 프로토콜, 통신(TCP/Serial), 설정, 경로 (GUI 의존성 없음)
qt_add_library(tsm_core STATIC
        tsmProtocol.h
        tsmProtocol.cpp
        commandService.h
        commandService.cpp
        config.h
        config.cpp
        appPath.h
        appPath.cpp
)
target_include_directories(tsm_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(tsm_core PUBLIC cxx_std_17)
target_link_libraries(tsm_core PUBLIC
        Qt6::Core
        Qt6::Network
        Qt6::SerialPort
)
if (WIN32)
    # config.cpp uses the Windows CryptoAPI.
    target_link_libraries(tsm_core PUBLIC crypt32)
endif ()

# tsm_video: FFmpeg 디코더, 스트림 서비스, 영상 위젯
qt_add_library(tsm_video STATIC
        ffmpegDecoder.h
        ffmpegDecoder.cpp
        streamService.h
        streamService.cpp
        videoWidget.h
        videoWidget.cpp
)
target_include_directories(tsm_video PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(tsm_video PUBLIC cxx_std_17)
target_link_libraries(tsm_video
        PUBLIC Qt6::Core Qt6::Widgets
        PRIVATE testtool_ffmpeg
)

# tsm_ui: MainWindow와 커스텀 위젯 (앱과 UI 테스트가 함께 사용)
qt_add_library(tsm_ui STATIC
        mainwindow.h
        mainwindow.cpp
        mainwindow.ui
        mainwindow_ui.cpp
        cameraInfo.cpp
        camfunctioncontrol.cpp
        customdesign.h
        customdesign.cpp
)
target_include_directories(tsm_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(tsm_ui PUBLIC cxx_std_17)
target_link_libraries(tsm_ui PUBLIC
        tsm_core
        tsm_video
        Qt6::Widgets
        Qt6::Svg
)


# Build Directory Set
#set_target_properties(TestTool PROPERTIES
#        RUNTIME_OUTPUT_DIRECTORY
#        "E:/00.Source/TestTool/build/Desktop_Qt_6_10_3_MinGW_64_bit_Release")


target_compile_features(TestTool PRIVATE cxx_std_17)

target_link_libraries(TestTool PRIVATE tsm_ui)

# Deploy runtime dependencies beside the executable after linking on Windows.
# Resolve paths from the selected Qt kit and compiler instead of this PC's paths.
if (WIN32)
    get_filename_component(testtool_compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    add_custom_command(TARGET TestTool POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=${testtool_compiler_bin}\;$<TARGET_FILE_DIR:Qt6::qmake>\;$ENV{PATH}"
            "$<TARGET_FILE:Qt6::windeployqt>"
            "$<IF:$<CONFIG:Debug>,--debug,--release>"
            --compiler-runtime
            --no-translations
            "$<TARGET_FILE:TestTool>"
            COMMENT "Deploying Qt and compiler runtime DLLs beside TestTool"
            VERBATIM
    )
endif ()

if (WIN32)
    testtool_copy_ffmpeg(TestTool)
endif ()

option(TESTTOOL_BUILD_UI_TESTS "Build local lens-control UI integration tests" OFF)
if (TESTTOOL_BUILD_UI_TESTS AND WIN32)
    enable_testing()
    add_executable(tsm_lens_ui_tests
            assets/ptz-icons.qrc
            tests/lensUiTests.cpp
    )
    target_link_libraries(tsm_lens_ui_tests PRIVATE tsm_ui)
    # Isolate AppPaths' executable-relative data from the user's real settings.
    set_target_properties(tsm_lens_ui_tests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lens-ui-tests")
    add_test(NAME tsm_lens_ui_tests COMMAND tsm_lens_ui_tests)
    set_tests_properties(tsm_lens_ui_tests PROPERTIES
            TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    testtool_copy_ffmpeg(tsm_lens_ui_tests)
endif ()

install(TARGETS TestTool
        BUNDLE DESTINATION .
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
        TARGET TestTool
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

option(TESTTOOL_BUILD_PROTOCOL_TESTS "Build ICD packet and local TCP tests" OFF)
if (TESTTOOL_BUILD_PROTOCOL_TESTS)
    enable_testing()

    add_executable(tsm_protocol_tests
            tests/tsmProtocolTests.cpp
    )

    target_link_libraries(tsm_protocol_tests PRIVATE tsm_core)

    add_test(NAME tsm_protocol_tests COMMAND tsm_protocol_tests)
    set_tests_properties(tsm_protocol_tests PROPERTIES TIMEOUT 15)
endif ()
