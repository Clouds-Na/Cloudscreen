cmake_minimum_required(VERSION 3.21)
project(Cloudscreen VERSION 4.1.0 LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Widgets Svg)
add_executable(render_icons scripts/render_icons.cpp)
target_link_libraries(render_icons PRIVATE Qt6::Svg)
set(icons)
foreach(name move rect ellipse line arrow mosaic text pen eraser undo redo cancel pin save copy done pointer more number crop callout scroll pause resume split)
    list(APPEND icons "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/${name}.svg")
endforeach()
add_custom_command(OUTPUT editor_icons.inc
    COMMAND render_icons editor_icons.inc ${icons}
    DEPENDS render_icons ${icons} VERBATIM)
set(settings_icons)
foreach(name general keys pen folder info rect arrow text copy capture pin)
    list(APPEND settings_icons "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/${name}.svg")
endforeach()
add_custom_command(OUTPUT settings_icons.inc
    COMMAND render_icons settings_icons.inc ${settings_icons}
    DEPENDS render_icons ${settings_icons} VERBATIM)
set(app_svg "${CMAKE_CURRENT_SOURCE_DIR}/resources/C_Screen.svg")
add_custom_command(OUTPUT app_icon.inc Cloudscreen.ico
    COMMAND render_icons --app "${app_svg}" app_icon.inc Cloudscreen.ico
    DEPENDS render_icons "${app_svg}" VERBATIM)
add_library(capture STATIC app_icon.inc editor_icons.inc settings_icons.inc src/ui/SettingsWindow.cpp
    src/core/SplitGrid.cpp src/ui/SplitCanvas.cpp src/ui/SplitDialog.cpp
    src/core/Editor.cpp src/core/ScrollStitch.cpp src/ui/EditorBar.cpp src/ui/ScrollPanel.cpp src/ui/LongEditor.cpp
    src/ui/TestWindow.cpp src/ui/Overlay.cpp src/ui/ObjectEditing.cpp src/ui/SmartSelection.cpp
    src/ui/PinWindow.cpp src/app/PngSaver.cpp
    src/app/CaptureSession.cpp src/app/TrayController.cpp src/app/Settings.cpp
    src/platform/LoginStart.cpp
    src/platform/WindowDetector.cpp src/platform/RegionQuery.cpp
    src/platform/WindowsEntry.cpp src/platform/Desktop.cpp)
set_target_properties(capture PROPERTIES AUTOMOC ON)
target_compile_features(capture PUBLIC cxx_std_17)
target_link_libraries(capture PUBLIC Qt6::Widgets)
if(WIN32)
    target_link_libraries(capture PRIVATE dwmapi gdi32 advapi32 ole32)
endif()
target_include_directories(capture PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
qt_add_executable(Cloudscreen WIN32 src/main.cpp)
target_compile_definitions(Cloudscreen PRIVATE C_SCREEN_BASE_VERSION="${PROJECT_VERSION}")
target_link_libraries(Cloudscreen PRIVATE capture)
qt_add_executable(Cloudscreen_Settings WIN32 src/settings_preview.cpp)
target_link_libraries(Cloudscreen_Settings PRIVATE capture)
if(WIN32)
    configure_file(resources/app.rc.in app.rc @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/app.rc" PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Cloudscreen.ico")
    foreach(target Cloudscreen Cloudscreen_Settings)
        target_sources(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    endforeach()
endif()

enable_testing()
add_subdirectory(tests)
