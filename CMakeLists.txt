cmake_minimum_required(VERSION 3.16)

project(latex2html VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Qml
    Quick
    QuickControls2
    WebEngineCore
    WebEngineWidgets
    WebEngineQuick
    Network
    Test
)

add_library(l2hcore STATIC
    src/core/appcontroller.cpp
    src/core/appcontroller.h
    src/core/backendcatalog.cpp
    src/core/backendcatalog.h
    src/core/conversionoptions.h
    src/core/html_packager.cpp
    src/core/html_packager.h
    src/core/latexhighlighter.cpp
    src/core/latexhighlighter.h
    src/core/preview_server.cpp
    src/core/preview_server.h
    resources/core_resources.qrc
)

target_include_directories(l2hcore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/shared
)
target_link_libraries(l2hcore
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Network
)

enable_testing()

add_executable(l2hcore_tests tests/test_core.cpp)
target_link_libraries(l2hcore_tests PRIVATE l2hcore Qt6::Test)
add_test(NAME l2hcore_tests COMMAND l2hcore_tests)

add_executable(latex2html-widgets WIN32
    src/widgets/main.cpp
    src/widgets/mainwindow.cpp
    src/widgets/mainwindow.h
    src/widgets/codeeditor.cpp
    src/widgets/codeeditor.h
    src/widgets/widgets_selftest.cpp
)
target_link_libraries(latex2html-widgets PRIVATE
    l2hcore
    Qt6::Widgets
    Qt6::WebEngineCore
    Qt6::WebEngineWidgets
)

add_executable(latex2html-quick WIN32
    src/quick/main.cpp
    src/quick/quickbridge.cpp
    src/quick/quickbridge.h
    src/quick/quick_selftest.cpp
    src/quick/quick_selftest.h
    resources/quick_resources.qrc
)
target_link_libraries(latex2html-quick PRIVATE
    l2hcore
    Qt6::Widgets
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::WebEngineCore
    Qt6::WebEngineQuick
    Qt6::Test
)

# MSVC 的发布版默认不带调试信息。这里补上 /Zi 与 /DEBUG，
# 让发布版和调试版都能单独抽出 PDB 作为调试符号分发。
if(MSVC)
    string(APPEND CMAKE_CXX_FLAGS_RELEASE " /Zi")
    string(APPEND CMAKE_EXE_LINKER_FLAGS_RELEASE " /DEBUG /OPT:REF /OPT:ICF")
endif()

# macOS 上按应用包输出，便于 macdeployqt 处理依赖和单独发布 dSYM。
if(APPLE)
    foreach(target latex2html-widgets latex2html-quick)
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_BUNDLE_NAME "${target}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "cn.cream-cn.${target}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        )
    endforeach()
endif()
