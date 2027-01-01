cmake_minimum_required(VERSION 3.21)

project(GomokuTrainer VERSION 1.3.8 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()

if(WIN32)
    enable_language(RC)
endif()

set(GOMOKU_CORE_SOURCES
    src/core/board.h
    src/core/board.cpp
    src/core/engineclient.h
    src/core/engineclient.cpp
    src/core/childprocess.h
    src/core/childprocess.cpp
    src/core/engineregistry.h
    src/core/engineregistry.cpp
    src/core/openings.h
    src/core/openings.cpp
    src/core/gamerecord.h
    src/core/gamerecord.cpp
)

add_library(gomoku_core STATIC ${GOMOKU_CORE_SOURCES})
target_link_libraries(gomoku_core PUBLIC Qt6::Core Qt6::Gui)
target_include_directories(gomoku_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(gomoku_ui STATIC
    src/ui/boardwidget.h
    src/ui/boardwidget.cpp
    src/ui/setupdialog.h
    src/ui/setupdialog.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.cpp
    src/ui/matchdialog.h
    src/ui/matchdialog.cpp
    src/ui/mainwindow_settings.cpp
    src/ui/mainwindow_review.cpp
    src/ui/mainwindow_analysis.cpp
    src/ui/mainwindow_game.cpp
)
target_link_libraries(gomoku_ui PUBLIC gomoku_core Qt6::Widgets)

qt_add_executable(GomokuTrainer WIN32
    src/main.cpp
)
target_link_libraries(GomokuTrainer PRIVATE gomoku_ui)

qt_add_resources(GomokuTrainer "app_resources"
    PREFIX "/"
    BASE "src"
    FILES
        src/icons/app.ico
        src/icons/app.png
        src/translations/gomoku_en.qm
)

if(WIN32)
    set(APP_ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/src/icons/app.ico")
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/app.rc.in
                   ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    target_sources(GomokuTrainer PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
endif()

set_target_properties(GomokuTrainer PROPERTIES
    WIN32_EXECUTABLE TRUE
    OUTPUT_NAME "GomokuTrainer"
)

option(GOMOKU_BUILD_TESTS "Build unit tests" ON)
if(GOMOKU_BUILD_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()

    qt_add_executable(test_rules tests/test_rules.cpp)
    target_link_libraries(test_rules PRIVATE gomoku_core Qt6::Test)
    add_test(NAME rules COMMAND test_rules)
    set_tests_properties(rules PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(test_engine tests/test_engine.cpp)
    target_link_libraries(test_engine PRIVATE gomoku_core Qt6::Test)
    add_test(NAME engine COMMAND test_engine)
    set_tests_properties(engine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(test_ui tests/test_ui.cpp)
    target_link_libraries(test_ui PRIVATE gomoku_ui Qt6::Test)
    add_test(NAME ui COMMAND test_ui)
    set_tests_properties(ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(test_stress tests/test_stress.cpp)
    target_link_libraries(test_stress PRIVATE gomoku_ui Qt6::Test)
    add_test(NAME stress COMMAND test_stress)
    set_tests_properties(stress PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(test_core_extra tests/test_core_extra.cpp)
    target_link_libraries(test_core_extra PRIVATE gomoku_core Qt6::Test)
    add_test(NAME core_extra COMMAND test_core_extra)
    set_tests_properties(core_extra PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
