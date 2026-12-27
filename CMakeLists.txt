cmake_minimum_required(VERSION 3.21)
project(C_Screen VERSION 0.2.0 LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Widgets)
add_library(capture STATIC src/ui/TestWindow.cpp src/ui/Overlay.cpp
    src/app/CaptureSession.cpp src/app/TrayController.cpp
    src/platform/WindowsEntry.cpp src/platform/Desktop.cpp)
set_target_properties(capture PROPERTIES AUTOMOC ON)
target_compile_features(capture PUBLIC cxx_std_17)
target_link_libraries(capture PUBLIC Qt6::Widgets)
if(WIN32)
    target_link_libraries(capture PRIVATE dwmapi)
endif()
target_include_directories(capture PUBLIC src)
qt_add_executable(C_Screen WIN32 src/main.cpp)
target_link_libraries(C_Screen PRIVATE capture)

enable_testing()
add_subdirectory(tests)
