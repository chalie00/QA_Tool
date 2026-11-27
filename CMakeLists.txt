cmake_minimum_required(VERSION 3.19)
project(TestTool LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Widgets
    Multimedia
    MultimediaWidgets
    Network
    SerialPort
)

qt_standard_project_setup()

qt_add_executable(TestTool
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    streamService.h
    streamService.cpp
    tsmProtocol.h
    tsmProtocol.cpp
    commandService.h
    commandService.cpp
    config.h
    config.cpp
    appPath.h
    appPath.cpp
)

target_compile_features(TestTool PRIVATE cxx_std_17)

target_link_libraries(TestTool
    PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Multimedia
    Qt::MultimediaWidgets
    Qt6::Network
    Qt6::SerialPort
)

# Deploy runtime dependencies beside the executable after linking on Windows.
# Resolve paths from the selected Qt kit and compiler instead of this PC's paths.
if(WIN32)
    target_link_libraries(TestTool PRIVATE crypt32)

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
endif()

option(TESTTOOL_BUILD_UI_TESTS "Build local lens-control UI integration tests" OFF)
if(TESTTOOL_BUILD_UI_TESTS AND WIN32)
    enable_testing()
    add_executable(tsm_lens_ui_tests
        tests/lensUiTests.cpp
        mainwindow.cpp mainwindow.h mainwindow.ui
        config.cpp config.h appPath.cpp appPath.h
        streamService.cpp streamService.h
        commandService.cpp commandService.h tsmProtocol.cpp tsmProtocol.h
    )
    target_include_directories(tsm_lens_ui_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_features(tsm_lens_ui_tests PRIVATE cxx_std_17)
    target_link_libraries(tsm_lens_ui_tests PRIVATE
        Qt6::Core Qt6::Widgets Qt6::Multimedia Qt6::MultimediaWidgets
        Qt6::Network Qt6::SerialPort crypt32
    )
    # Isolate AppPaths' executable-relative data from the user's real settings.
    set_target_properties(tsm_lens_ui_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lens-ui-tests")
    add_test(NAME tsm_lens_ui_tests COMMAND tsm_lens_ui_tests)
    set_tests_properties(tsm_lens_ui_tests PROPERTIES
        TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

install(TARGETS TestTool
    BUNDLE  DESTINATION .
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
if(TESTTOOL_BUILD_PROTOCOL_TESTS)
    enable_testing()

    add_executable(tsm_protocol_tests
        tests/tsmProtocolTests.cpp
        commandService.h
        commandService.cpp
        tsmProtocol.h
        tsmProtocol.cpp
    )

target_include_directories(tsm_protocol_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(tsm_protocol_tests PRIVATE
    Qt6::Core Qt6::Network Qt6::SerialPort
)

target_compile_features(tsm_protocol_tests PRIVATE cxx_std_17)

add_test(NAME tsm_protocol_tests COMMAND tsm_protocol_tests)
set_tests_properties(tsm_protocol_tests PROPERTIES TIMEOUT 15)
endif()
