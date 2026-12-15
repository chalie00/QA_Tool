cmake_minimum_required(VERSION 3.19)

project(TestTool LANGUAGES CXX)

include(GNUInstallDirs)

# ============================================================
# Qt
# ============================================================

find_package(Qt6 6.5 REQUIRED COMPONENTS
        Core
        Widgets
        Svg
        Network
        SerialPort
)

qt_standard_project_setup()

set(CMAKE_AUTORCC ON)

# ============================================================
# 테스트 옵션
# ============================================================

option(TESTTOOL_BUILD_UI_TESTS
        "Build local lens-control UI integration tests"
        OFF
)

option(TESTTOOL_BUILD_PROTOCOL_TESTS
        "Build ICD packet and local TCP tests"
        OFF
)

if (TESTTOOL_BUILD_UI_TESTS OR TESTTOOL_BUILD_PROTOCOL_TESTS)
    enable_testing()
endif ()

# ============================================================
# FFmpeg
# ============================================================

set(FFMPEG_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}/Lib/FFmpeg/FFmpeg-release-7.1/msvc/ffmpeg-lgpl"
        CACHE PATH "FFmpeg installation directory"
)

add_library(testtool_ffmpeg INTERFACE)

target_include_directories(testtool_ffmpeg INTERFACE
        "${FFMPEG_ROOT}/include"
)

# 필요한 라이브러리의 존재 여부를 구성 단계에서 확인
foreach (component IN ITEMS avformat avcodec avutil swscale)
    set(library_path
            "${FFMPEG_ROOT}/bin/${component}.lib"
    )

    if (NOT EXISTS "${library_path}")
        message(FATAL_ERROR
                "FFmpeg library not found: ${library_path}"
        )
    endif ()

    target_link_libraries(testtool_ffmpeg INTERFACE
            "${library_path}"
    )
endforeach ()

file(GLOB FFMPEG_RUNTIME_DLLS CONFIGURE_DEPENDS
        "${FFMPEG_ROOT}/bin/*.dll"
)

if (WIN32 AND NOT FFMPEG_RUNTIME_DLLS)
    message(FATAL_ERROR
            "FFmpeg runtime DLLs not found: ${FFMPEG_ROOT}/bin"
    )
endif ()

# ============================================================
# 공통 코드: 프로토콜·통신·설정·경로
# ============================================================

qt_add_library(testtool_core STATIC
        tsmProtocol.h
        tsmProtocol.cpp
        commandService.h
        commandService.cpp
        config.h
        config.cpp
        appPath.h
        appPath.cpp
)

target_include_directories(testtool_core PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_features(testtool_core PUBLIC
        cxx_std_17
)

target_link_libraries(testtool_core PUBLIC
        Qt6::Core
        Qt6::Network
        Qt6::SerialPort
)

if (WIN32)
    target_link_libraries(testtool_core PRIVATE
            crypt32
    )
endif ()

# ============================================================
# 공통 코드: 화면·카메라 제어·영상·녹화
# ============================================================

qt_add_library(testtool_ui STATIC
        mainwindow.h
        mainwindow.cpp
        mainwindow.ui
        mainwindow_ui.cpp

        cameraInfo.cpp
        camfunctioncontrol.cpp
        customdesign.h
        customdesign.cpp

        streamService.h
        streamService.cpp
        ffmpegDecoder.h
        ffmpegDecoder.cpp
        videoWidget.h
        videoWidget.cpp

        streamRecorder.h
        streamRecorder.cpp
)

target_link_libraries(testtool_ui
        PUBLIC
        testtool_core
        Qt6::Widgets
        Qt6::Svg

        PRIVATE
        testtool_ffmpeg
)

# ============================================================
# 실행 파일
# ============================================================

qt_add_executable(TestTool
        main.cpp
        assets/ptz-icons.qrc
)

target_link_libraries(TestTool PRIVATE
        testtool_ui
)

# 기존 동작 유지: Windows 콘솔 창 사용
# qInfo() 사용 가능 여부와는 별개의 설정
if (WIN32)
    set_target_properties(TestTool PROPERTIES
            WIN32_EXECUTABLE FALSE
    )
endif ()

# ============================================================
# Windows 빌드 후 배포
# ============================================================

function(testtool_deploy_runtime target_name)
    if (NOT WIN32)
        return()
    endif ()

    get_filename_component(
            compiler_bin
            "${CMAKE_CXX_COMPILER}"
            DIRECTORY
    )

    add_custom_command(TARGET ${target_name} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=${compiler_bin}\;$<TARGET_FILE_DIR:Qt6::qmake>\;$ENV{PATH}"
            "$<TARGET_FILE:Qt6::windeployqt>"
            "$<IF:$<CONFIG:Debug>,--debug,--release>"
            --compiler-runtime
            --no-translations
            "$<TARGET_FILE:${target_name}>"

            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            ${FFMPEG_RUNTIME_DLLS}
            "$<TARGET_FILE_DIR:${target_name}>"

            COMMENT "Deploying Qt, compiler runtime and FFmpeg DLLs"
            VERBATIM
    )
endfunction()

testtool_deploy_runtime(TestTool)

# ============================================================
# UI 테스트
# ============================================================

if (TESTTOOL_BUILD_UI_TESTS AND WIN32)
    qt_add_executable(tsm_lens_ui_tests
            tests/lensUiTests.cpp
            assets/ptz-icons.qrc
    )

    target_link_libraries(tsm_lens_ui_tests PRIVATE
            testtool_ui
    )

    # 실제 앱의 데이터와 테스트 데이터를 분리
    set_target_properties(tsm_lens_ui_tests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY
            "${CMAKE_CURRENT_BINARY_DIR}/lens-ui-tests"
    )

    add_test(
            NAME tsm_lens_ui_tests
            COMMAND tsm_lens_ui_tests
    )

    set_tests_properties(tsm_lens_ui_tests PROPERTIES
            TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    testtool_deploy_runtime(tsm_lens_ui_tests)
endif ()

# ============================================================
# 프로토콜 테스트
# ============================================================

if (TESTTOOL_BUILD_PROTOCOL_TESTS)
    add_executable(tsm_protocol_tests
            tests/tsmProtocolTests.cpp
    )

    target_link_libraries(tsm_protocol_tests PRIVATE
            testtool_core
    )

    add_test(
            NAME tsm_protocol_tests
            COMMAND tsm_protocol_tests
    )

    set_tests_properties(tsm_protocol_tests PROPERTIES
            TIMEOUT 15
    )
endif ()

# ============================================================
# 설치
# ============================================================

install(TARGETS TestTool
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

if (WIN32)
    install(FILES ${FFMPEG_RUNTIME_DLLS}
            DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif ()

qt_generate_deploy_app_script(
        TARGET TestTool
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
)

install(SCRIPT "${deploy_script}")